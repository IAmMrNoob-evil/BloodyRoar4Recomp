#include "ps2_vu1_recompiler.h"
#include "runtime/ps2_vu1.h"

#if defined(_M_X64) || defined(__x86_64__)

#include "ps2_vu1_detail.h"
#include "ps2_vu1_x64.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <unordered_map>
#include <vector>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <intrin.h>
#define VU1_JIT_ABI
#else
#include <sys/mman.h>
#include <x86intrin.h>
#define VU1_JIT_ABI __attribute__((ms_abi))
#endif

using namespace vu1x64;

namespace
{
    constexpr uint32_t kCodeMask = Vu1Recompiler::kMemorySize - 1u;
    constexpr uint32_t kQwordMask = Vu1Recompiler::kMemorySize - 16u;
    constexpr size_t kArenaSize = 32u << 20;
    constexpr size_t kMaxBlockBytes = 64u << 10;
    constexpr size_t kMaxBlockPairs = 64u;
    constexpr size_t kMaxImages = 64u;
    constexpr uint16_t kNoTarget = 0xFFFFu;
    constexpr uint8_t kNoKick = 0xFFu;

    // Register use of the generated code: RCX = VU1State, RDX = VU data, R8 = Context; RAX, R9-R11 and XMM0-XMM5
    // are temporary. All of them are volatile, so blocks need no prologue.
    constexpr int S = RCX;
    constexpr int D = RDX;
    constexpr int C = R8;
    constexpr int kUpperResult = 5;

    struct alignas(16) Context
    {
        uint32_t clampHigh[4] = {0x7F7FFFFFu, 0x7F7FFFFFu, 0x7F7FFFFFu, 0x7F7FFFFFu};
        uint32_t clampLow[4] = {0xFF7FFFFFu, 0xFF7FFFFFu, 0xFF7FFFFFu, 0xFF7FFFFFu};
        uint32_t magnitude[4] = {0x7FFFFFFFu, 0x7FFFFFFFu, 0x7FFFFFFFu, 0x7FFFFFFFu};
        uint32_t sign[4] = {0x80000000u, 0x80000000u, 0x80000000u, 0x80000000u};
        uint32_t maxDenormal[4] = {0x007FFFFFu, 0x007FFFFFu, 0x007FFFFFu, 0x007FFFFFu};
        float one[4] = {1.0f, 1.0f, 1.0f, 1.0f};
        float intLimit[4] = {2147483648.0f, 2147483648.0f, 2147483648.0f, 2147483648.0f};
        float toInt[4][4] = {{1, 1, 1, 1}, {16, 16, 16, 16}, {4096, 4096, 4096, 4096}, {32768, 32768, 32768, 32768}};
        float fromInt[4][4] = {{1, 1, 1, 1},
                               {1 / 16.0f, 1 / 16.0f, 1 / 16.0f, 1 / 16.0f},
                               {1 / 4096.0f, 1 / 4096.0f, 1 / 4096.0f, 1 / 4096.0f},
                               {1 / 32768.0f, 1 / 32768.0f, 1 / 32768.0f, 1 / 32768.0f}};
        float spill[4]{};
        void *vu = nullptr;
        VU1State *state = nullptr;
        uint8_t *data = nullptr;
        float (*executeLower)(void *, uint32_t) = nullptr;
        float q = 0.0f; // Results that are not visible yet.
        float p = 0.0f;
        uint32_t mac[4]{}; // Indexed by the cycles left.
        uint32_t clip[4]{};
        uint32_t macRing[8]{}; // Results of the running block.
        uint32_t clipRing[8]{};
        uint32_t workingClip = 0;
        int32_t branchBackup = 0;
        uint32_t jumpPc = 0;
    };

    Operand contextField(size_t offset) { return mem(C, static_cast<int32_t>(offset)); }
    Operand stateField(size_t offset) { return mem(S, static_cast<int32_t>(offset)); }
    Operand vf(uint32_t number, uint32_t lane = 0) { return stateField(offsetof(VU1State, vf) + number * 16u + lane * 4u); }
    Operand vi(uint32_t number) { return stateField(offsetof(VU1State, vi) + number * 4u); }
#define CTX(member) contextField(offsetof(Context, member))
#define STATE(member) stateField(offsetof(VU1State, member))

    // Destination fields have x in bit 3, x86 lane masks in bit 0.
    uint32_t reversed(uint32_t lanes) { return ((lanes & 1u) << 3) | ((lanes & 2u) << 1) | ((lanes & 4u) >> 1) | ((lanes & 8u) >> 3); }

    // The pipeline state a block is entered with. The index into the arrays is the cycles left, minus one.
    struct Key
    {
        uint16_t pc = 0;
        uint16_t branchTarget = kNoTarget; // Taken after the first pair.
        uint8_t vf[3][2][2]{};             // Register and lanes.
        uint8_t vi[3]{};
        uint8_t q = 0;
        uint8_t p = 0;
        uint8_t mac = 0;
        uint8_t clip = 0;
        uint8_t branchBackupReg = 0;
        uint8_t ebit = 0;
        uint8_t unused = 0;

        bool operator==(const Key &other) const { return std::memcmp(this, &other, sizeof(Key)) == 0; }
    };
    static_assert(sizeof(Key) == 26u);

    struct KeyHash
    {
        size_t operator()(const Key &key) const
        {
            uint64_t words[4]{};
            std::memcpy(words, &key, sizeof(key));
            uint64_t hash = 0;
            for (const uint64_t word : words)
            {
                hash = (hash ^ word) * 0x9E3779B97F4A7C15ull;
                hash ^= hash >> 29;
            }
            return static_cast<size_t>(hash);
        }
    };

    using BlockFunction = uint32_t(VU1_JIT_ABI *)(VU1State *, uint8_t *, Context *);

    struct Block;
    struct Exit
    {
        enum Kind : uint8_t
        {
            Continue,
            JumpRegister,      // Continue at Context::jumpPc.
            JumpRegisterDelay, // Continue at key.pc, then at Context::jumpPc after one pair.
            End,
            EndJumpRegister // The program ends, and a later resume starts at Context::jumpPc.
        };
        Kind kind = Continue;
        Key key;
        uint32_t linkedPc = 0; // The jump register value that next belongs to.
        Block *next = nullptr;
    };

    struct Block
    {
        BlockFunction function = nullptr; // Null: the interpreter has to run this.
        uint32_t cycles = 0;
        uint16_t pairs = 0;
        uint16_t interpreterCalls = 0;
        uint8_t kickReg = kNoKick; // A block with an XGKICK holds nothing else.
        Key key;
        std::array<Exit, 2> exits;
    };

    struct Image
    {
        std::array<uint8_t, Vu1Recompiler::kMemorySize> code{};
        std::unordered_map<Key, Block *, KeyHash> blocks;
        bool readsStatus = false;
    };

    struct FmacOp
    {
        enum Kind : uint8_t
        {
            None,
            Add,
            Sub,
            Mul,
            Madd,
            Msub,
            CrossMul,
            CrossMsub
        };
        enum Source : uint8_t
        {
            Broadcast,
            Vector,
            Q,
            I
        };
        Kind kind = None;
        Source source = Vector;
        bool toAcc = false;
        uint8_t lane = 0;
    };

    uint32_t specialOp(uint32_t instruction) { return (instruction & 3u) | ((instruction >> 4) & 0x7Cu); }

    FmacOp decodeFmac(uint32_t upper)
    {
        FmacOp fmac;
        fmac.toAcc = (upper & 0x3Fu) >= 0x3Cu;
        const uint32_t op = fmac.toAcc ? specialOp(upper) : upper & 0x3Fu;
        fmac.lane = static_cast<uint8_t>(op & 3u);
        constexpr FmacOp::Kind kinds[4] = {FmacOp::Add, FmacOp::Sub, FmacOp::Madd, FmacOp::Msub};
        if (op < 0x10u)
        {
            fmac.kind = kinds[op >> 2];
            fmac.source = FmacOp::Broadcast;
        }
        else if (op >= 0x18u && op < 0x1Cu)
        {
            fmac.kind = FmacOp::Mul;
            fmac.source = FmacOp::Broadcast;
        }
        else if (op == 0x1Cu || op == 0x1Eu)
        {
            fmac.kind = FmacOp::Mul;
            fmac.source = op == 0x1Cu ? FmacOp::Q : FmacOp::I;
        }
        else if (op >= 0x20u && op < 0x28u)
        {
            fmac.kind = kinds[((op >> 2) & 1u) | ((op & 1u) << 1)];
            fmac.source = (op & 2u) == 0u ? FmacOp::Q : FmacOp::I;
        }
        else if (op == 0x28u)
            fmac.kind = FmacOp::Add;
        else if (op == 0x29u)
            fmac.kind = FmacOp::Madd;
        else if (op == 0x2Au)
            fmac.kind = FmacOp::Mul;
        else if (op == 0x2Cu)
            fmac.kind = FmacOp::Sub;
        else if (op == 0x2Du)
            fmac.kind = FmacOp::Msub;
        else if (op == 0x2Eu)
            fmac.kind = fmac.toAcc ? FmacOp::CrossMul : FmacOp::CrossMsub;
        return fmac;
    }

    bool isClip(uint32_t upper) { return (upper & 0x3Fu) >= 0x3Cu && specialOp(upper) == 0x1Fu; }
    uint32_t lowerOp(const Vu1Pair &pair) { return pair.iBit ? 0x100u : pair.lower >> 25; }

    bool envSet(const char *name)
    {
        const char *const value = std::getenv(name);
        return value != nullptr && value[0] != '\0' && value[0] != '0';
    }

    // PS2X_VU1_JIT_MAP=path lists every compiled block, for tools/jitmap.py to match profiler samples to.
    FILE *jitMap()
    {
        static FILE *const file = []() -> FILE *
        {
            const char *const path = std::getenv("PS2X_VU1_JIT_MAP");
            return path != nullptr && path[0] != '\0' ? std::fopen(path, "w") : nullptr;
        }();
        return file;
    }

    // Compiles one block into the arena.
    class Compiler
    {
    public:
        Compiler(const Vu1Recompiler::Host &host, Image &image, Assembler &assembler, Context &context)
            : m_host(host), m_image(image), a(assembler), m_context(context)
        {
            m_clean[0] = 15u;
        }

        void compile(Block &block)
        {
            schedule(block);
            if (m_pairs.empty())
                return;
            markUsedFlags();
            a.align(16u, 0xCCu);
            uint8_t *const entry = a.at();
            FILE *const map = jitMap();
            std::vector<uint32_t> offsets;
            for (size_t index = 0; index < m_pairs.size(); ++index)
            {
                if (map != nullptr)
                    offsets.push_back(static_cast<uint32_t>(a.at() - entry));
                emitPair(index);
            }
            emitExit();
            std::memcpy(&block.function, &entry, sizeof(entry));
            block.cycles = static_cast<uint32_t>(m_time);
            block.pairs = static_cast<uint16_t>(m_pairs.size());
            block.interpreterCalls = static_cast<uint16_t>(m_interpreterCalls);
            if (map != nullptr)
            {
                std::fprintf(map, "B %llx %llx %x %zu %d\n", static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(entry)),
                             static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(a.at())), m_pairs.front().pc,
                             m_pairs.size(), m_time);
                for (size_t index = 0; index < m_pairs.size(); ++index)
                    std::fprintf(map, "P %x %x %x %x\n", offsets[index], m_pairs[index].pc, m_pairs[index].pair.upper,
                                 m_pairs[index].pair.lower);
                std::fflush(map);
            }
        }

    private:
        struct ScheduledPair
        {
            Vu1Pair pair;
            uint32_t pc = 0;
            int issue = 0;
            FmacOp fmac;
            int macSlot = -1; // Index into m_mac / m_clip of the value this pair produces.
            int clipSlot = -1;
            int macRead = -1; // Index of the value this pair sees, -1 for VU1State.
            int clipRead = -1;
            int backupReg = 0; // A branch sees the value this register had before the previous pair.
        };
        struct FlagValue
        {
            int ready = 0;
            Operand location;
            bool used = false;
        };

        static int visible(const std::vector<FlagValue> &values, int time)
        {
            int found = -1;
            for (size_t index = 0; index < values.size(); ++index)
                if (values[index].ready <= time)
                    found = static_cast<int>(index);
            return found;
        }

        // Follows the program from the entry point and gives every pair its issue cycle.
        void schedule(Block &block)
        {
            const Key &key = block.key;
            uint32_t pc = key.pc;
            int target = key.branchTarget == kNoTarget ? -1 : key.branchTarget;
            bool ending = key.ebit != 0u;
            bool jumpRegister = false;
            int backupReg = key.branchBackupReg;
            for (int left = 1; left <= 3; ++left)
            {
                for (const auto &write : key.vf[left - 1])
                    setReady(m_vfReady[write[0]], write[1], left);
                if (key.vi[left - 1] != 0u)
                    m_viReady[key.vi[left - 1]] = left;
                if ((key.mac >> (left - 1)) & 1u)
                    m_mac.push_back({left, contextField(offsetof(Context, mac) + left * 4u)});
                if ((key.clip >> (left - 1)) & 1u)
                    m_clip.push_back({left, contextField(offsetof(Context, clip) + left * 4u)});
            }
            m_qReady = m_pendingQ = key.q;
            m_pReady = m_pendingP = key.p;

            Exit &exit = block.exits[0];
            while (true)
            {
                const ScheduledPair *const previous = m_pairs.empty() ? nullptr : &m_pairs.back();
                ScheduledPair item;
                item.pair = m_host.decode(m_host.vu, m_image.code.data(), pc);
                item.pc = pc;
                const Vu1Pair pair = item.pair;
                const uint32_t op = lowerOp(pair);
                const bool isBranch = pair.unit == Vu1Pair::Branch;
                const bool inDelaySlot = target >= 0 || jumpRegister;
                if (op == 0x14u || op == 0x16u || op == 0x17u)
                    m_image.readsStatus = true;
                // Rare combinations are left to the interpreter: they become the start of a block without code.
                const bool unsupported = pair.reserved || m_image.readsStatus || (isBranch && (inDelaySlot || ending)) ||
                                         (runsInInterpreter(pair) && pair.lowerWrite.reg != 0u && pair.lowerWrite.reg == pair.upperWrite.reg);
                if (unsupported || m_pairs.size() >= kMaxBlockPairs || (pair.unit == Vu1Pair::Xgkick && previous != nullptr))
                {
                    exit.kind = jumpRegister ? Exit::JumpRegisterDelay : Exit::Continue;
                    exit.key = exitKey(pc, target, ending, backupReg);
                    return;
                }

                item.issue = issueCycle(pair);
                item.backupReg = backupReg;
                item.fmac = decodeFmac(pair.upper);
                if (op == 0x18u || op == 0x1Au || op == 0x1Bu)
                    item.macRead = visible(m_mac, item.issue);
                if (op == 0x10u || op == 0x12u || op == 0x13u || op == 0x1Cu)
                    item.clipRead = visible(m_clip, item.issue);
                if (item.fmac.kind != FmacOp::None && DEST(pair.upper) != 0u)
                {
                    item.macSlot = static_cast<int>(m_mac.size());
                    m_mac.push_back({item.issue + 4, contextField(offsetof(Context, macRing) + (m_macCount++ & 7u) * 4u)});
                }
                if (isClip(pair.upper) || op == 0x11u)
                {
                    item.clipSlot = static_cast<int>(m_clip.size());
                    m_clip.push_back({item.issue + 4, contextField(offsetof(Context, clipRing) + (m_clipCount++ & 7u) * 4u)});
                }
                markWrites(pair, item.issue);
                m_time = item.issue + 1;
                backupReg = pair.delaysNextBranchRead ? firstVi(pair.viWrite) : 0;
                m_pairs.push_back(item);
                if (pair.unit == Vu1Pair::Xgkick)
                    block.kickReg = VIS(pair.lower);

                // Where execution continues after this pair.
                const uint32_t following = (pc + 8u) & kCodeMask;
                const bool jumpsToRegister = jumpRegister;
                const uint32_t next = target >= 0 ? static_cast<uint32_t>(target) : following;
                target = -1;
                jumpRegister = false;
                if (ending)
                {
                    exit.kind = jumpsToRegister ? Exit::EndJumpRegister : Exit::End;
                    exit.key = exitKey(next, -1, false, backupReg);
                    return;
                }
                ending = pair.eBit;
                if (jumpsToRegister)
                {
                    exit.kind = Exit::JumpRegister;
                    exit.key = exitKey(0u, -1, ending, backupReg);
                    return;
                }
                pc = next;
                if (isBranch)
                {
                    const int branchTarget = static_cast<int>((following + IMM11(pair.lower) * 8) & kCodeMask);
                    if (op == 0x20u || op == 0x21u)
                        target = branchTarget;
                    else if (op == 0x24u || op == 0x25u)
                        jumpRegister = true;
                    else
                    {
                        m_conditional = true;
                        exit.key = exitKey(pc, -1, ending, backupReg);
                        block.exits[1].key = exitKey(pc, branchTarget, ending, backupReg);
                        return;
                    }
                }
                if (pair.unit == Vu1Pair::Xgkick)
                {
                    exit.key = exitKey(pc, target, ending, backupReg);
                    return;
                }
            }
        }

        static void setReady(std::array<int, 4> &ready, uint32_t lanes, int time)
        {
            for (uint32_t lane = 0; lane < 4u; ++lane)
                if ((lanes & (8u >> lane)) != 0u)
                    ready[lane] = time;
        }

        static int firstVi(uint32_t mask)
        {
            for (int number = 1; number < 16; ++number)
                if ((mask >> number) & 1u)
                    return number;
            return 0;
        }

        int issueCycle(const Vu1Pair &pair) const
        {
            int ready = m_time;
            for (const Vu1Pair::Vf &read : pair.reads)
                for (uint32_t lane = 0; lane < 4u; ++lane)
                    if ((read.lanes & (8u >> lane)) != 0u)
                        ready = std::max(ready, m_vfReady[read.reg][lane]);
            for (uint32_t number = 1; number < 16u; ++number)
                if ((pair.viRead >> number) & 1u)
                    ready = std::max(ready, m_viReady[number]);
            if (pair.unit == Vu1Pair::Fdiv)
                ready = std::max(ready, m_qReady);
            if (pair.unit == Vu1Pair::Efu) // The unit is free one cycle before P is visible.
                ready = std::max(ready, pair.waitP ? m_pReady : m_pReady - 1);
            return ready;
        }

        void markWrites(const Vu1Pair &pair, int issue)
        {
            if (pair.lowerWrite.reg != 0u && pair.lowerWrite.reg != pair.upperWrite.reg)
                setReady(m_vfReady[pair.lowerWrite.reg], pair.lowerWrite.lanes, issue + pair.lowerWrite.latency);
            if (pair.upperWrite.reg != 0u)
                setReady(m_vfReady[pair.upperWrite.reg], pair.upperWrite.lanes, issue + pair.upperWrite.latency);
            for (uint32_t number = 1; number < 16u; ++number)
                if ((pair.viWrite >> number) & 1u)
                    m_viReady[number] = issue + pair.viLatency;
            if (pair.unit == Vu1Pair::Fdiv && !pair.waitQ)
                m_qReady = issue + pair.latency;
            if (pair.unit == Vu1Pair::Efu && !pair.waitP)
                m_pReady = issue + pair.latency;
        }

        Key exitKey(uint32_t pc, int target, bool ending, int backupReg) const
        {
            Key key;
            key.pc = static_cast<uint16_t>(pc);
            key.branchTarget = target < 0 ? kNoTarget : static_cast<uint16_t>(target);
            uint32_t count[3]{};
            for (uint32_t number = 1; number < 32u; ++number)
            {
                uint8_t lanes[3]{};
                for (uint32_t lane = 0; lane < 4u; ++lane)
                    if (const int left = m_vfReady[number][lane] - m_time; left > 0)
                        lanes[left - 1] |= static_cast<uint8_t>(8u >> lane);
                for (uint32_t index = 0; index < 3u; ++index)
                    if (lanes[index] != 0u)
                    {
                        key.vf[index][count[index]][0] = static_cast<uint8_t>(number);
                        key.vf[index][count[index]++][1] = lanes[index];
                    }
            }
            for (uint32_t number = 1; number < 16u; ++number)
                if (const int left = m_viReady[number] - m_time; left > 0)
                    key.vi[left - 1] = static_cast<uint8_t>(number);
            key.q = static_cast<uint8_t>(std::max(0, m_qReady - m_time));
            key.p = static_cast<uint8_t>(std::max(0, m_pReady - m_time));
            for (const FlagValue &value : m_mac)
                if (value.ready > m_time)
                    key.mac |= static_cast<uint8_t>(1u << (value.ready - m_time - 1));
            for (const FlagValue &value : m_clip)
                if (value.ready > m_time)
                    key.clip |= static_cast<uint8_t>(1u << (value.ready - m_time - 1));
            key.branchBackupReg = static_cast<uint8_t>(backupReg);
            key.ebit = ending ? 1u : 0u;
            return key;
        }

        // MAC flags are only worth computing when the block reads them or leaves them behind.
        void markUsedFlags()
        {
            for (const ScheduledPair &item : m_pairs)
                if (item.macRead >= 0)
                    m_mac[item.macRead].used = true;
            if (const int last = visible(m_mac, m_time); last >= 0)
                m_mac[last].used = true;
            for (FlagValue &value : m_mac)
                value.used |= value.ready > m_time;
        }

        // ---- Code generation ----

        // Loads lanes of a VF register as arithmetic sees them: infinity and NaN count as the largest number.
        // Denormals count as zero in every operation, so they only have to be replaced (flush) when the value
        // itself is passed on.
        void loadOperand(int xmm, uint32_t number, uint32_t lanes, bool flush = false)
        {
            a.loadVector(xmm, vf(number));
            normalize(xmm, number, lanes, flush);
        }
        void broadcastOperand(int xmm, uint32_t number, uint32_t lane, bool flush = false)
        {
            a.broadcast(xmm, vf(number, lane));
            normalize(xmm, number, 8u >> lane, flush);
        }
        void normalize(int xmm, uint32_t number, uint32_t lanes, bool flush)
        {
            if ((lanes & ~static_cast<uint32_t>(m_clean[number])) == 0u)
                return;
            a.pminud(xmm, xmm, CTX(clampLow));
            a.pminsd(xmm, xmm, CTX(clampHigh));
            if (flush)
                a.mulps(xmm, xmm, CTX(one));
        }

        void mergeStore(const Operand &target, int xmm, uint32_t lanes)
        {
            if (lanes == 0u)
                return;
            if (lanes != 15u)
                a.blendps(xmm, xmm, target, reversed(~lanes & 15u));
            a.storeVector(target, xmm);
        }

        void writeVf(const Vu1Pair::Vf &target, int xmm, uint32_t cleanLanes)
        {
            mergeStore(vf(target.reg), xmm, target.lanes);
            m_clean[target.reg] = static_cast<uint8_t>((m_clean[target.reg] & ~target.lanes) | (cleanLanes & target.lanes));
        }

        void emitPair(size_t index)
        {
            const ScheduledPair &item = m_pairs[index];
            const Vu1Pair &pair = item.pair;
            if (m_pendingQ != 0 && m_pendingQ <= item.issue)
                commitQ();
            if (m_pendingP != 0 && m_pendingP <= item.issue)
                commitP();

            // Both instructions see the registers as they were before the pair, so the upper result is stored last.
            uint32_t upperClean = 15u;
            const bool upperWrites = emitUpper(item, upperClean);
            if (pair.iBit)
            {
                uint32_t value = pair.lower;
                if ((value & 0x7F800000u) == 0u)
                    value &= 0x80000000u;
                else if ((value & 0x7F800000u) == 0x7F800000u)
                    value = (value & 0x80000000u) | 0x7F7FFFFFu;
                a.storeImm(STATE(i), value);
            }
            else if (pair.lower != 0u && pair.lower != 0x8000033Cu)
            {
                const int written = firstVi(pair.viWrite);
                const bool last = index + 1u == m_pairs.size();
                if (pair.delaysNextBranchRead && written != 0 && (last || m_pairs[index + 1u].pair.unit == Vu1Pair::Branch))
                {
                    a.mov(RAX, vi(written));
                    a.store(CTX(branchBackup), RAX);
                }
                emitLower(item, upperWrites);
            }
            if (upperWrites)
                writeVf(pair.upperWrite, kUpperResult, upperClean);
        }

        void commitQ()
        {
            a.mov(RAX, CTX(q));
            a.store(STATE(q), RAX);
            m_pendingQ = 0;
        }

        void commitP()
        {
            a.mov(RAX, CTX(p));
            a.store(STATE(p), RAX);
            m_pendingP = 0;
        }

        // Leaves a result for a VF register in kUpperResult and returns true if there is one.
        bool emitUpper(const ScheduledPair &item, uint32_t &cleanLanes)
        {
            const uint32_t upper = item.pair.upper;
            const uint32_t lanes = DEST(upper);
            const uint32_t fs = FS(upper);
            const uint32_t ft = FT(upper);
            const int r = kUpperResult;
            if (item.fmac.kind != FmacOp::None)
            {
                emitFmac(item, fs, ft, lanes);
                if (!item.fmac.toAcc)
                    return item.pair.upperWrite.reg != 0u;
                mergeStore(STATE(acc), r, lanes);
                return false;
            }
            if (isClip(upper))
            {
                emitClip(item, fs, ft);
                return false;
            }
            if (item.pair.upperWrite.reg == 0u)
                return false;

            const uint32_t op = upper & 0x3Fu;
            if (op < 0x3Cu) // MAX and MINI
            {
                loadOperand(0, fs, lanes, true);
                if (op < 0x18u)
                    broadcastOperand(1, ft, op & 3u, true);
                else if (op == 0x1Du || op == 0x1Fu)
                    a.broadcast(1, STATE(i));
                else
                    loadOperand(1, ft, lanes, true);
                if (op < 0x14u || op == 0x1Du || op == 0x2Bu)
                    a.maxps(r, 0, reg(1));
                else
                    a.minps(r, 0, reg(1));
                return true;
            }
            const uint32_t special = specialOp(upper);
            if (special == 0x1Du) // ABS
            {
                loadOperand(r, fs, lanes, true);
                a.andps(r, r, CTX(magnitude));
            }
            else if (special < 0x14u) // ITOF
            {
                a.cvtdq2ps(r, vf(fs));
                if (special != 0x10u)
                    a.mulps(r, r, contextField(offsetof(Context, fromInt) + (special & 3u) * 16u));
            }
            else // FTOI
            {
                loadOperand(0, fs, lanes);
                if (special != 0x14u)
                    a.mulps(0, 0, contextField(offsetof(Context, toInt) + (special & 3u) * 16u));
                // Positive overflow converts to 0x80000000; flipping it gives the largest integer.
                a.cvttps2dq(r, reg(0));
                a.cmpps(1, 0, CTX(intLimit), 13u);
                a.pxor(r, r, reg(1));
                cleanLanes = 0u;
            }
            return true;
        }

        void emitFmac(const ScheduledPair &item, uint32_t fs, uint32_t ft, uint32_t lanes)
        {
            const FmacOp &fmac = item.fmac;
            const int r = kUpperResult;
            if (fmac.kind == FmacOp::CrossMul || fmac.kind == FmacOp::CrossMsub)
            {
                loadOperand(0, fs, 14u);
                loadOperand(1, ft, 14u);
                a.shufps(0, 0, reg(0), 0xC9u); // y z x
                a.shufps(1, 1, reg(1), 0xD2u); // z x y
                a.mulps(r, 0, reg(1));
                if (fmac.kind == FmacOp::CrossMsub)
                {
                    a.loadVector(2, STATE(acc));
                    a.subps(r, 2, reg(r));
                }
                if ((lanes & 1u) != 0u)
                {
                    a.xorps(2, 2, reg(2));
                    a.blendps(r, r, reg(2), 8u);
                }
            }
            else
            {
                loadOperand(0, fs, lanes);
                if (fmac.source == FmacOp::Broadcast)
                    broadcastOperand(1, ft, fmac.lane);
                else if (fmac.source == FmacOp::Vector)
                    loadOperand(1, ft, lanes);
                else
                    a.broadcast(1, fmac.source == FmacOp::Q ? STATE(q) : STATE(i));
                switch (fmac.kind)
                {
                case FmacOp::Add:
                    a.addps(r, 0, reg(1));
                    break;
                case FmacOp::Sub:
                    a.subps(r, 0, reg(1));
                    break;
                case FmacOp::Mul:
                    a.mulps(r, 0, reg(1));
                    break;
                default:
                    a.mulps(r, 0, reg(1));
                    a.loadVector(2, STATE(acc));
                    if (fmac.kind == FmacOp::Madd)
                        a.addps(r, 2, reg(r));
                    else
                        a.subps(r, 2, reg(r));
                    break;
                }
            }
            if (item.macSlot < 0 || !m_mac[item.macSlot].used)
                return;
            a.shufps(0, r, reg(r), 0x1Bu);
            a.movmskps(RAX, 0);
            a.xorps(1, 1, reg(1));
            a.cmpps(0, 0, reg(1), 0u);
            a.movmskps(R9, 0);
            a.shlImm(RAX, 4u);
            a.or_(RAX, reg(R9));
            if (lanes != 15u)
                a.andImm(RAX, static_cast<int32_t>(lanes * 0x11u));
            a.store(m_mac[item.macSlot].location, RAX);
        }

        void emitClip(const ScheduledPair &item, uint32_t fs, uint32_t ft)
        {
            a.loadVector(0, vf(fs));
            a.broadcast(1, vf(ft, 3u));
            a.andps(1, 1, CTX(magnitude));
            a.pmaxsd(1, 1, CTX(maxDenormal));
            a.pxor(2, 0, CTX(sign));
            a.pcmpgtd(0, 0, reg(1));
            a.pcmpgtd(2, 2, reg(1));
            a.unpcklps(1, 0, reg(2)); // +x -x +y -y
            a.unpckhps(0, 0, reg(2)); // +z -z
            a.movmskps(RAX, 1);
            a.movmskps(R9, 0);
            a.andImm(R9, 3);
            a.shlImm(R9, 4u);
            a.or_(RAX, reg(R9));
            a.mov(R9, CTX(workingClip));
            a.shlImm(R9, 6u);
            a.or_(RAX, reg(R9));
            a.andImm(RAX, 0xFFFFFF);
            a.store(CTX(workingClip), RAX);
            a.store(m_clip[item.clipSlot].location, RAX);
        }

        // The address of a byte in a quadword of VU data. May use RAX.
        Operand address(uint32_t base, int32_t offset, uint32_t byte = 0)
        {
            if (base == 0u)
                return mem(D, static_cast<int32_t>(((static_cast<uint32_t>(offset) * 16u) & kQwordMask) + byte));
            a.mov(RAX, vi(base));
            if (offset != 0)
                a.addImm(RAX, offset);
            a.shlImm(RAX, 4u);
            a.andImm(RAX, static_cast<int32_t>(kQwordMask));
            return mem(D, static_cast<int32_t>(byte), RAX);
        }

        void writeLowerVf(const Vu1Pair &pair, int xmm, uint32_t cleanLanes)
        {
            // The upper instruction wins when both write the same register.
            if (pair.lowerWrite.reg != 0u && pair.lowerWrite.reg != pair.upperWrite.reg)
                writeVf(pair.lowerWrite, xmm, cleanLanes);
        }

        void writeVi(uint32_t number, int source)
        {
            if (number != 0u)
                a.store(vi(number), source);
        }

        void addToVi(uint32_t target, uint32_t source, int32_t value)
        {
            if (target == 0u)
                return;
            a.mov(RAX, vi(source));
            a.addImm(RAX, value);
            a.movsx16(RAX, reg(RAX));
            writeVi(target, RAX);
        }

        void storeVf(uint32_t source, uint32_t base, int32_t offset, uint32_t lanes)
        {
            a.loadVector(0, vf(source));
            mergeStore(address(base, offset), 0, lanes);
        }

        void storeVi(uint32_t source, uint32_t base, int32_t offset, uint32_t lanes)
        {
            a.movzx16(R9, vi(source));
            Operand word = address(base, offset);
            for (uint32_t lane = 0; lane < 4u; ++lane, word.disp += 4)
                if ((lanes & (8u >> lane)) != 0u)
                    a.store(word, R9);
        }

        static uint32_t firstLane(uint32_t lanes) { return (lanes & 8u) != 0u ? 0u : (lanes & 4u) != 0u ? 1u : (lanes & 2u) != 0u ? 2u : 3u; }

        static bool runsInInterpreter(const Vu1Pair &pair)
        {
            if (lowerOp(pair) != 0x40u || (pair.lower & 0x3Fu) < 0x3Cu)
                return false;
            const uint32_t special = specialOp(pair.lower);
            return (special >= 0x40u && special <= 0x43u) || (special >= 0x70u && special != 0x7Bu);
        }

        Operand branchVi(const ScheduledPair &item, uint32_t number) const
        {
            return number != 0u && static_cast<int>(number) == item.backupReg ? CTX(branchBackup) : vi(number);
        }

        // Loads the flags a pair sees into RAX.
        void loadMac(const ScheduledPair &item) { a.mov(RAX, item.macRead >= 0 ? m_mac[item.macRead].location : STATE(mac)); }
        void loadClip(const ScheduledPair &item) { a.mov(RAX, item.clipRead >= 0 ? m_clip[item.clipRead].location : STATE(clip)); }

        void writeCondition(uint32_t number, Condition condition)
        {
            a.setcc(condition, RAX);
            writeVi(number, RAX);
        }

        void emitLower(const ScheduledPair &item, bool upperWrites)
        {
            const Vu1Pair &pair = item.pair;
            const uint32_t lower = pair.lower;
            const uint32_t lanes = DEST(lower);
            const uint32_t it = VIT(lower);
            const uint32_t is = VIS(lower);
            const uint32_t op = lower >> 25;
            const int32_t imm15 = static_cast<int32_t>((lower & 0x7FFu) | ((lower >> 10) & 0x7800u));
            const uint32_t imm24 = lower & 0xFFFFFFu;
            switch (op)
            {
            case 0x00: // LQ
                a.loadVector(0, address(is, IMM11(lower)));
                writeLowerVf(pair, 0, 0u);
                return;
            case 0x01: // SQ
                storeVf(FS(lower), it, IMM11(lower), lanes);
                return;
            case 0x04: // ILW
                a.movsx16(RAX, address(is, IMM11(lower), firstLane(lanes) * 4u));
                writeVi(it, RAX);
                return;
            case 0x05: // ISW
                storeVi(it, is, IMM11(lower), lanes);
                return;
            case 0x08: // IADDIU
                addToVi(it, is, imm15);
                return;
            case 0x09: // ISUBIU
                addToVi(it, is, -imm15);
                return;
            case 0x10: // FCEQ
                loadClip(item);
                a.cmpImm(RAX, static_cast<int32_t>(imm24));
                writeCondition(1u, CondE);
                return;
            case 0x11: // FCSET
                a.storeImm(CTX(workingClip), imm24);
                a.storeImm(m_clip[item.clipSlot].location, imm24);
                return;
            case 0x12: // FCAND
                loadClip(item);
                a.testImm(RAX, imm24);
                writeCondition(1u, CondNE);
                return;
            case 0x13: // FCOR
                loadClip(item);
                a.orImm(RAX, static_cast<int32_t>(imm24));
                a.cmpImm(RAX, 0xFFFFFF);
                writeCondition(1u, CondE);
                return;
            case 0x18: // FMEQ
                loadMac(item);
                a.movzx16(R9, vi(is));
                a.movzx16(RAX, reg(RAX));
                a.cmp(RAX, reg(R9));
                writeCondition(it, CondE);
                return;
            case 0x1A: // FMAND
                loadMac(item);
                a.movzx16(R9, vi(is));
                a.and_(RAX, reg(R9));
                writeVi(it, RAX);
                return;
            case 0x1B: // FMOR
                loadMac(item);
                a.movzx16(R9, vi(is));
                a.or_(RAX, reg(R9));
                writeVi(it, RAX);
                return;
            case 0x1C: // FCGET
                loadClip(item);
                a.andImm(RAX, 0xFFF);
                writeVi(it, RAX);
                return;
            case 0x24: // JR
            case 0x25: // JALR
                a.movzx16(RAX, branchVi(item, is));
                a.shlImm(RAX, 3u);
                a.andImm(RAX, static_cast<int32_t>(kCodeMask));
                a.store(CTX(jumpPc), RAX);
                if (op == 0x25u && it != 0u)
                    a.storeImm(vi(it), (item.pc + 16u) / 8u);
                return;
            case 0x21: // BAL
                if (it != 0u)
                    a.storeImm(vi(it), (item.pc + 16u) / 8u);
                return;
            case 0x40:
                break;
            default: // FSSET only changes the status. B does nothing here, and emitExit evaluates conditions.
                return;
            }

            switch (lower & 0x3Fu)
            {
            case 0x30: // IADD
            case 0x31: // ISUB
                a.mov(RAX, vi(is));
                a.alu((lower & 1u) == 0u ? 0x03 : 0x2B, RAX, vi(it));
                a.movsx16(RAX, reg(RAX));
                writeVi(VID(lower), RAX);
                return;
            case 0x32: // IADDI
                addToVi(it, is, static_cast<int32_t>(lower << 21) >> 27);
                return;
            case 0x34: // IAND
            case 0x35: // IOR
                a.mov(RAX, vi(is));
                a.alu((lower & 1u) == 0u ? 0x23 : 0x0B, RAX, vi(it));
                writeVi(VID(lower), RAX);
                return;
            default:
                break;
            }

            const uint32_t fs = FS(lower);
            const uint32_t special = specialOp(lower);
            switch (special)
            {
            case 0x30: // MOVE
                a.loadVector(0, vf(fs));
                writeLowerVf(pair, 0, m_clean[fs]);
                return;
            case 0x31: // MR32
                a.pshufd(0, vf(fs), 0x39u);
                writeLowerVf(pair, 0, ((m_clean[fs] << 1) | (m_clean[fs] >> 3)) & 15u);
                return;
            case 0x34: // LQI
                a.loadVector(0, address(is, 0));
                writeLowerVf(pair, 0, 0u);
                addToVi(is, is, 1);
                return;
            case 0x35: // SQI
                storeVf(fs, it, 0, lanes);
                addToVi(it, it, 1);
                return;
            case 0x36: // LQD
                addToVi(is, is, -1);
                a.loadVector(0, address(is, 0));
                writeLowerVf(pair, 0, 0u);
                return;
            case 0x37: // SQD
                addToVi(it, it, -1);
                storeVf(fs, it, 0, lanes);
                return;
            case 0x38: // DIV
            case 0x39: // SQRT
            case 0x3A: // RSQRT
                emitDivide(special, fs, FT(lower), (lower >> 21) & 3u, (lower >> 23) & 3u);
                m_pendingQ = item.issue + pair.latency;
                return;
            case 0x3C: // MTIR
                a.movsx16(RAX, vf(fs, (lower >> 21) & 3u));
                writeVi(it, RAX);
                return;
            case 0x3D: // MFIR
                a.movsx16(RAX, vi(is));
                a.movdToVector(0, RAX);
                a.shufps(0, 0, reg(0), 0u);
                writeLowerVf(pair, 0, 0u);
                return;
            case 0x3E: // ILWR
                a.movsx16(RAX, address(is, 0, firstLane(lanes) * 4u));
                writeVi(it, RAX);
                return;
            case 0x3F: // ISWR
                storeVi(it, is, 0, lanes);
                return;
            case 0x64: // MFP
                a.broadcast(0, STATE(p));
                writeLowerVf(pair, 0, 15u);
                return;
            case 0x68: // XTOP
            case 0x69: // XITOP
                a.mov(RAX, special == 0x68u ? STATE(top) : STATE(itop));
                a.andImm(RAX, 0x3FF);
                writeVi(it, RAX);
                return;
            default: // WAITQ and WAITP only stall. XGKICK is started by the dispatcher.
                if (runsInInterpreter(pair))
                    emitInterpreterCall(item, special >= 0x70u, upperWrites);
                return;
            }
        }

        // The EFU and the random number generator are too rare to translate.
        void emitInterpreterCall(const ScheduledPair &item, bool efu, bool upperWrites)
        {
            ++m_interpreterCalls;
            if (efu && m_pendingP != 0)
                commitP(); // At most one cycle early, which no instruction can notice.
            if (upperWrites)
                a.storeVector(CTX(spill), kUpperResult);
            a.mov64(RAX, CTX(executeLower));
            a.mov64(RCX, CTX(vu));
            a.movImm(RDX, item.pair.lower);
            a.addRsp(-40);
            a.callReg(RAX);
            a.addRsp(40);
            a.movImm64(C, reinterpret_cast<uintptr_t>(&m_context));
            a.mov64(S, CTX(state));
            a.mov64(D, CTX(data));
            if (efu)
            {
                a.storeScalar(CTX(p), 0);
                m_pendingP = item.issue + item.pair.latency;
            }
            if (upperWrites)
                a.loadVector(kUpperResult, CTX(spill));
            const Vu1Pair::Vf &written = item.pair.lowerWrite;
            if (written.reg != 0u)
                m_clean[written.reg] &= static_cast<uint8_t>(~written.lanes);
        }

        void emitDivide(uint32_t special, uint32_t fs, uint32_t ft, uint32_t fsf, uint32_t ftf)
        {
            broadcastOperand(1, ft, ftf);
            if (special != 0x38u)
            {
                a.andps(1, 1, CTX(magnitude));
                a.sqrtss(1, 1, reg(1));
            }
            if (special == 0x39u)
            {
                a.storeScalar(CTX(q), 1);
                return;
            }
            broadcastOperand(0, fs, fsf);
            // Division by zero gives infinity or NaN, and both become the largest number. The sign is put back after.
            a.divss(2, 0, reg(1));
            a.andps(2, 2, CTX(magnitude));
            a.minps(2, 2, CTX(clampHigh));
            a.xorps(0, 0, reg(1));
            a.andps(0, 0, CTX(sign));
            a.orps(2, 2, reg(0));
            a.storeScalar(CTX(q), 2);
        }

        // Puts the visible value and the pending ones where the next block expects them.
        void emitFlagExit(const std::vector<FlagValue> &values, const Operand &current, size_t pendingOffset)
        {
            constexpr int temporaries[4] = {RAX, R9, R10, R11};
            std::array<Operand, 4> targets;
            uint32_t count = 0;
            const int last = visible(values, m_time);
            for (int index = std::max(last, 0); index < static_cast<int>(values.size()); ++index)
            {
                const int left = values[index].ready - m_time;
                a.mov(temporaries[count], values[index].location);
                targets[count++] = left <= 0 ? current : contextField(pendingOffset + static_cast<size_t>(left) * 4u);
            }
            for (uint32_t index = 0; index < count; ++index)
                a.store(targets[index], temporaries[index]);
        }

        // The block returns the index of the exit it leaves through.
        void emitExit()
        {
            if (m_pendingQ != 0 && m_pendingQ <= m_time)
                commitQ();
            if (m_pendingP != 0 && m_pendingP <= m_time)
                commitP();
            emitFlagExit(m_mac, STATE(mac), offsetof(Context, mac));
            emitFlagExit(m_clip, STATE(clip), offsetof(Context, clip));
            if (!m_conditional)
            {
                a.movImm(RAX, 0u);
                a.ret();
                return;
            }
            const ScheduledPair &item = m_pairs.back();
            const uint32_t op = item.pair.lower >> 25;
            Condition condition = op == 0x28u ? CondE : CondNE;
            if (op == 0x28u || op == 0x29u)
            {
                a.mov(RAX, branchVi(item, VIS(item.pair.lower)));
                a.mov(R9, branchVi(item, VIT(item.pair.lower)));
                a.cmp16(RAX, R9);
            }
            else
            {
                a.movsx16(RAX, branchVi(item, VIS(item.pair.lower)));
                a.cmpImm(RAX, 0);
                condition = op == 0x2Cu ? CondL : op == 0x2Du ? CondG : op == 0x2Eu ? CondLE : CondGE;
            }
            a.setcc(condition, RAX);
            a.ret();
        }

        const Vu1Recompiler::Host &m_host;
        Image &m_image;
        Assembler &a;
        Context &m_context;
        std::vector<ScheduledPair> m_pairs;
        std::vector<FlagValue> m_mac; // In the order they become visible.
        std::vector<FlagValue> m_clip;
        std::array<std::array<int, 4>, 32> m_vfReady{};
        std::array<int, 16> m_viReady{};
        int m_time = 0; // The earliest cycle the next pair can issue in, relative to the start of the block.
        int m_qReady = 0;
        int m_pReady = 0;
        int m_pendingQ = 0; // While generating code: when Context::q and Context::p become visible, 0 if never.
        int m_pendingP = 0;
        uint32_t m_macCount = 0;
        uint32_t m_clipCount = 0;
        uint32_t m_interpreterCalls = 0;
        bool m_conditional = false;
        std::array<uint8_t, 32> m_clean{}; // Lanes known to hold neither infinity, NaN nor a denormal.
    };
}

struct Vu1Recompiler::Impl
{
    Context context;
    uint8_t *arena = nullptr;
    Assembler assembler;
    std::deque<Block> blocks;
    std::deque<Image> images;
    Image *current = nullptr;
    const uint8_t *currentCode = nullptr; // What current was last matched against, and when.
    uint64_t currentGeneration = 0;
    unsigned int callerMode = 0u; // MXCSR outside of VU1 programs.

    // PS2X_VU1_STATS=1 prints every five seconds what the generated code did.
    struct Stats
    {
        uint64_t runs = 0, ended = 0, refused = 0, blocks = 0, pairs = 0, cycles = 0, interpreterCalls = 0;
        uint64_t ticks = 0, stopLimit = 0, stopInterpreter = 0, stopKick = 0, compiled = 0;
    };
    const bool collect = envSet("PS2X_VU1_STATS");
    Stats stats;
    uint64_t statsTick = 0;
    std::chrono::steady_clock::time_point statsTime{};

    static uint64_t ticksNow() { return __rdtsc(); }

    void account(uint64_t startTick, uint64_t cycles, bool ended)
    {
        const uint64_t now = ticksNow();
        stats.ticks += now - startTick;
        ++stats.runs;
        stats.cycles += cycles;
        stats.ended += ended ? 1u : 0u;
        if ((stats.runs & 1023u) != 0u)
            return;
        const auto time = std::chrono::steady_clock::now();
        if (statsTick == 0u)
        {
            statsTick = now;
            statsTime = time;
            stats = {};
            return;
        }
        const double seconds = std::chrono::duration<double>(time - statsTime).count();
        if (seconds < 5.0)
            return;
        const double ticks = static_cast<double>(now - statsTick);
        const double nsPerTick = seconds * 1e9 / ticks;
        const Stats &s = stats;
        std::fprintf(stderr,
                     "[vu1] per s: runs %.0f (ended %.0f%%, refused %.0f) blocks %.0f, pairs/block %.1f, VU cycles %.2fM, "
                     "interpreter calls %.0f; generated code + dispatch %.1f%% of the thread, %.0f ns/run, %.2f ns/pair; "
                     "stops: limit %.0f, interpreter %.0f, kick %.0f; compiled %llu\n",
                     s.runs / seconds, s.runs ? 100.0 * s.ended / s.runs : 0.0, s.refused / seconds, s.blocks / seconds,
                     s.blocks ? double(s.pairs) / s.blocks : 0.0, s.cycles / seconds / 1e6, s.interpreterCalls / seconds,
                     100.0 * s.ticks / ticks, s.runs ? s.ticks * nsPerTick / s.runs : 0.0,
                     s.pairs ? s.ticks * nsPerTick / s.pairs : 0.0, s.stopLimit / seconds, s.stopInterpreter / seconds,
                     s.stopKick / seconds, static_cast<unsigned long long>(s.compiled));
        statsTick = now;
        statsTime = time;
        stats = {};
    }

    bool allocate()
    {
#if defined(_WIN32)
        arena = static_cast<uint8_t *>(VirtualAlloc(nullptr, kArenaSize, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
#else
        void *const memory = mmap(nullptr, kArenaSize, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        arena = memory == MAP_FAILED ? nullptr : static_cast<uint8_t *>(memory);
#endif
        if (arena == nullptr)
            return false;
        assembler.setRange(arena, arena + kArenaSize);
        return true;
    }

    ~Impl()
    {
        if (arena == nullptr)
            return;
#if defined(_WIN32)
        VirtualFree(arena, 0, MEM_RELEASE);
#else
        munmap(arena, kArenaSize);
#endif
    }

    void clear()
    {
        if (FILE *const map = jitMap())
        {
            std::fputs("CLEAR\n", map);
            std::fflush(map);
        }
        blocks.clear();
        images.clear();
        current = nullptr;
        assembler.setAt(arena);
    }

    // Games keep reloading the same few programs, so the blocks of each are kept.
    void selectImage(const uint8_t *code, uint64_t generation)
    {
        if (assembler.room() < kArenaSize / 8u)
            clear();
        // Comparing all 16 KiB before each of the thousands of runs a frame is wasted while the code
        // memory has not been written since it last matched.
        if (current != nullptr && code == currentCode && generation == currentGeneration)
            return;
        currentCode = code;
        currentGeneration = generation;
        if (current != nullptr && std::memcmp(current->code.data(), code, kMemorySize) == 0)
            return;
        for (Image &image : images)
        {
            if (std::memcmp(image.code.data(), code, kMemorySize) == 0)
            {
                current = &image;
                return;
            }
        }
        if (images.size() >= kMaxImages)
            clear();
        current = &images.emplace_back();
        std::memcpy(current->code.data(), code, kMemorySize);
    }

    Block *find(const Host &host, Key key)
    {
        if (key.branchBackupReg != 0u)
        {
            const Vu1Pair first = host.decode(host.vu, current->code.data(), key.pc);
            if (first.unit != Vu1Pair::Branch || ((first.viRead >> key.branchBackupReg) & 1u) == 0u)
                key.branchBackupReg = 0u;
        }
        Block *&block = current->blocks[key];
        if (block == nullptr)
        {
            block = &blocks.emplace_back();
            block->key = key;
            ++stats.compiled;
            if (assembler.room() >= kMaxBlockBytes)
                Compiler(host, *current, assembler, context).compile(*block);
        }
        return block;
    }

    Block *follow(const Host &host, Exit &exit)
    {
        if (exit.kind == Exit::Continue)
        {
            if (exit.next == nullptr)
                exit.next = find(host, exit.key);
            return exit.next;
        }
        if (exit.next == nullptr || exit.linkedPc != context.jumpPc)
        {
            Key key = exit.key;
            (exit.kind == Exit::JumpRegister ? key.pc : key.branchTarget) = static_cast<uint16_t>(context.jumpPc);
            exit.next = find(host, key);
            exit.linkedPc = context.jumpPc;
        }
        return exit.next;
    }

    // Lets time pass without issuing anything.
    Key advance(Key key, VU1State &state, uint32_t cycles)
    {
        const auto pass = [cycles](uint8_t &left, float &target, float value)
        {
            if (left != 0u && left <= cycles)
                target = value;
            left = left > cycles ? static_cast<uint8_t>(left - cycles) : uint8_t{0};
        };
        pass(key.q, state.q, context.q);
        pass(key.p, state.p, context.p);
        for (uint32_t step = 0; step < std::min(cycles, 3u); ++step)
        {
            if ((key.mac & 1u) != 0u)
                state.mac = context.mac[1];
            if ((key.clip & 1u) != 0u)
                state.clip = context.clip[1];
            key.mac >>= 1;
            key.clip >>= 1;
            for (uint32_t left = 1; left < 3u; ++left)
            {
                context.mac[left] = context.mac[left + 1u];
                context.clip[left] = context.clip[left + 1u];
                std::memcpy(key.vf[left - 1u], key.vf[left], sizeof(key.vf[0]));
                key.vi[left - 1u] = key.vi[left];
            }
            std::memset(key.vf[2], 0, sizeof(key.vf[2]));
            key.vi[2] = 0u;
        }
        return key;
    }

    static bool importKey(const Vu1Pipelines &pipelines, uint32_t pc, Key &key)
    {
        key.pc = static_cast<uint16_t>(pc);
        uint32_t count[3]{};
        for (uint32_t number = 1; number < 32u; ++number)
        {
            uint32_t any = 0;
            std::memcpy(&any, pipelines.vf[number], sizeof(any));
            if (any == 0u)
                continue;
            for (uint32_t index = 0; index < 3u; ++index)
            {
                uint8_t lanes = 0;
                for (uint32_t lane = 0; lane < 4u; ++lane)
                    if (pipelines.vf[number][lane] == index + 1u)
                        lanes |= static_cast<uint8_t>(8u >> lane);
                if (lanes == 0u)
                    continue;
                if (count[index] == 2u)
                    return false;
                uint8_t(&entry)[2] = key.vf[index][count[index]++];
                entry[0] = static_cast<uint8_t>(number);
                entry[1] = lanes;
            }
        }
        for (uint32_t number = 1; number < 16u; ++number)
            if (const uint8_t left = pipelines.vi[number]; left != 0u)
                key.vi[left - 1u] = static_cast<uint8_t>(number);
        key.q = pipelines.q;
        key.p = pipelines.p;
        key.mac = pipelines.mac;
        key.clip = pipelines.clip;
        key.branchBackupReg = pipelines.branchBackupReg;
        key.ebit = pipelines.ebit ? 1u : 0u;
        if (pipelines.branchTarget >= 0)
            key.branchTarget = static_cast<uint16_t>(pipelines.branchTarget);
        return true;
    }

    void exportKey(const Key &key, Vu1Pipelines &pipelines) const
    {
        std::memset(pipelines.vf, 0, sizeof(pipelines.vf));
        std::memset(pipelines.vi, 0, sizeof(pipelines.vi));
        for (uint32_t index = 0; index < 3u; ++index)
        {
            for (const auto &entry : key.vf[index])
                for (uint32_t lane = 0; lane < 4u; ++lane)
                    if ((entry[1] & (8u >> lane)) != 0u)
                        pipelines.vf[entry[0]][lane] = static_cast<uint8_t>(index + 1u);
            if (key.vi[index] != 0u)
                pipelines.vi[key.vi[index]] = static_cast<uint8_t>(index + 1u);
            pipelines.macValue[index] = context.mac[index + 1u];
            pipelines.clipValue[index] = context.clip[index + 1u];
        }
        pipelines.q = key.q;
        pipelines.p = key.p;
        pipelines.qValue = context.q;
        pipelines.pValue = context.p;
        pipelines.mac = key.mac;
        pipelines.clip = key.clip;
        pipelines.workingClip = context.workingClip;
        pipelines.branchBackupReg = key.branchBackupReg;
        pipelines.branchBackupValue = context.branchBackup;
        pipelines.ebit = key.ebit != 0u;
        pipelines.branchTarget = key.branchTarget == kNoTarget ? -1 : key.branchTarget;
    }

    // Copies the GIF packet at address and returns its size, or 0 if it does not end within the buffer.
    static uint32_t copyPacket(const Host &host, uint32_t address)
    {
        constexpr uint32_t kBufferSize = 0x10000u;
        uint32_t size = 0;
        while (size < kBufferSize)
        {
            uint64_t tag = 0;
            std::memcpy(&tag, host.data + ((address + size) & kQwordMask), sizeof(tag));
            const uint64_t loops = tag & 0x7FFFu;
            const uint32_t format = static_cast<uint32_t>(tag >> 58) & 3u;
            const uint64_t registers = (tag >> 60) == 0u ? 16u : tag >> 60;
            const uint64_t bytes = 16u + (format == 0u   ? loops * registers * 16u
                                          : format == 1u ? ((loops * registers + 1u) & ~1ull) * 8u
                                                         : loops * 16u);
            if (bytes > kBufferSize - size)
                return 0u;
            for (uint32_t done = 0; done < bytes;)
            {
                const uint32_t source = (address + size + done) & kQwordMask;
                const uint32_t part = std::min(static_cast<uint32_t>(bytes) - done, kMemorySize - source);
                std::memcpy(host.packet + size + done, host.data + source, part);
                done += part;
            }
            size += static_cast<uint32_t>(bytes);
            if ((tag >> 15) & 1u)
                return size;
        }
        return 0u;
    }

    bool execute(const Host &host, Vu1Pipelines &pipelines, uint64_t cycleLimit)
    {
        VU1State &state = *host.state;
        Key key;
        if (current->readsStatus || !importKey(pipelines, state.pc, key))
        {
            ++stats.refused;
            return false;
        }
        context.vu = host.vu;
        context.state = host.state;
        context.data = host.data;
        context.executeLower = host.executeLower;
        context.q = pipelines.qValue;
        context.p = pipelines.pValue;
        for (uint32_t index = 0; index < 3u; ++index)
        {
            context.mac[index + 1u] = pipelines.macValue[index];
            context.clip[index + 1u] = pipelines.clipValue[index];
        }
        context.workingClip = pipelines.workingClip;
        context.branchBackup = pipelines.branchBackupValue;

        uint64_t cycle = pipelines.cycle;
        uint64_t kickEnd = 0;
        uint32_t kickBytes = 0; // Of the packet being transferred.
        const auto finishKick = [&]
        {
            if (kickBytes != 0u)
            {
                const unsigned int vuMode = _mm_getcsr();
                _mm_setcsr(callerMode);
                host.submit(host.vu, kickBytes);
                _mm_setcsr(vuMode);
            }
            kickBytes = 0u;
        };

        Block *block = find(host, key);
        bool ended = false;
        while (true)
        {
            const bool kicks = block->kickReg != kNoKick;
            if (kicks && kickEnd > cycle && kickEnd + block->cycles + 4u <= cycleLimit)
            {
                // XGKICK waits for the previous transfer.
                block = find(host, advance(block->key, state, static_cast<uint32_t>(kickEnd - cycle)));
                cycle = kickEnd;
            }
            key = block->key;
            if (block->function == nullptr || cycle + block->cycles + 4u > cycleLimit || (kicks && kickEnd > cycle))
            {
                ++(block->function == nullptr ? stats.stopInterpreter : kicks && kickEnd > cycle ? stats.stopKick : stats.stopLimit);
                break;
            }
            uint32_t address = 0;
            if (kicks)
            {
                finishKick();
                address = (static_cast<uint32_t>(state.vi[block->kickReg]) * 16u) & kQwordMask;
                kickBytes = copyPacket(host, address);
                if (kickBytes == 0u)
                    break;
            }
            const uint32_t taken = block->function(&state, host.data, &context);
            cycle += block->cycles;
            ++stats.blocks;
            stats.pairs += block->pairs;
            stats.interpreterCalls += block->interpreterCalls;
            if (kicks)
            {
                pipelines.kickAddress = address;
                pipelines.kickIssueCycle = cycle - 1u;
                kickEnd = pipelines.kickIssueCycle + kickBytes / 8u - 1u; // One quadword every two cycles.
            }
            Exit &exit = block->exits[taken];
            if (exit.kind == Exit::End || exit.kind == Exit::EndJumpRegister)
            {
                key = exit.key;
                if (exit.kind == Exit::EndJumpRegister)
                    key.pc = static_cast<uint16_t>(context.jumpPc);
                ended = true;
                break;
            }
            block = follow(host, exit);
        }

        if (ended)
        {
            // The program is over when every pipeline except the register writes has drained.
            uint32_t wait = std::max<uint32_t>(key.q, key.p);
            for (uint32_t left = 1; left <= 3u; ++left)
                if (((key.mac | key.clip) >> (left - 1u)) & 1u)
                    wait = std::max(wait, left);
            if (kickEnd > cycle + wait)
                wait = static_cast<uint32_t>(kickEnd - cycle);
            key = advance(key, state, wait);
            cycle += wait;
        }
        if (kickEnd <= cycle)
            finishKick();
        pipelines.kickActive = kickBytes != 0u;
        pipelines.cycle = cycle;
        state.pc = key.pc;
        exportKey(key, pipelines);
        return ended;
    }
};

Vu1Recompiler::Vu1Recompiler()
    : m_impl(std::make_unique<Impl>())
{
}

Vu1Recompiler::~Vu1Recompiler() = default;

Vu1Recompiler *Vu1Recompiler::instance()
{
    static const bool supported = []
    {
        const char *const setting = std::getenv("PS2X_VU1_JIT");
        if (setting != nullptr && setting[0] == '0')
            return false;
#if defined(_MSC_VER)
        int registers[4]{};
        __cpuid(registers, 1);
        const bool avx = (registers[2] & (1 << 27)) != 0 && (registers[2] & (1 << 28)) != 0;
        return avx && (_xgetbv(0) & 6u) == 6u;
#else
        return __builtin_cpu_supports("avx") != 0;
#endif
    }();
    if (!supported)
        return nullptr;
    // Programs run on the EE thread. Should there be several, each gets its own code.
    static thread_local const std::unique_ptr<Vu1Recompiler> recompiler = []
    {
        std::unique_ptr<Vu1Recompiler> created(new Vu1Recompiler());
        if (!created->m_impl->allocate())
            created.reset();
        return created;
    }();
    return recompiler.get();
}

bool Vu1Recompiler::run(const Host &host, Vu1Pipelines &pipelines, uint64_t cycleLimit)
{
    const uint64_t startTick = m_impl->collect ? Impl::ticksNow() : 0u;
    const uint64_t startCycle = pipelines.cycle;
    m_impl->selectImage(host.code, host.codeGeneration);
    m_impl->callerMode = _mm_getcsr();
    _mm_setcsr(0xFFC0u); // Exceptions masked, round toward zero, denormal inputs and results are zero.
    const bool ended = m_impl->execute(host, pipelines, cycleLimit);
    _mm_setcsr(m_impl->callerMode);
    if (m_impl->collect)
        m_impl->account(startTick, pipelines.cycle - startCycle, ended);
    return ended;
}

#else

struct Vu1Recompiler::Impl
{
};
Vu1Recompiler::Vu1Recompiler() = default;
Vu1Recompiler::~Vu1Recompiler() = default;
Vu1Recompiler *Vu1Recompiler::instance() { return nullptr; }
bool Vu1Recompiler::run(const Host &, Vu1Pipelines &, uint64_t) { return false; }

#endif
