#ifndef PS2_VU1_RECOMPILER_H
#define PS2_VU1_RECOMPILER_H

#include <cstdint>
#include <memory>

struct VU1State;

// One decoded instruction pair, with everything the scheduler has to know about it.
struct Vu1Pair
{
    struct Vf
    {
        uint8_t reg = 0;
        uint8_t lanes = 0; // x = 8, y = 4, z = 2, w = 1
        uint8_t latency = 0;
    };
    enum Unit : uint8_t
    {
        Other,
        Fdiv,
        Efu,
        Branch,
        Xgkick
    };
    uint32_t lower = 0;
    uint32_t upper = 0;
    Vf reads[4];
    Vf lowerWrite;
    Vf upperWrite;
    uint16_t viRead = 0;
    uint16_t viWrite = 0;
    uint8_t viLatency = 0;
    uint8_t latency = 0; // Of the lower instruction.
    Unit unit = Other;
    bool waitQ = false;
    bool waitP = false;
    bool delaysNextBranchRead = false;
    bool iBit = false;
    bool eBit = false;
    bool reserved = false;
};

// What VU1State does not hold between two instructions. Times are the cycles left from now on.
struct Vu1Pipelines
{
    uint64_t cycle = 0;
    uint8_t vf[32][4]{};
    uint8_t vi[16]{};
    uint8_t q = 0;
    uint8_t p = 0;
    uint8_t mac = 0; // Bit n: a MAC value becomes visible in n + 1 cycles.
    uint8_t clip = 0;
    float qValue = 0.0f;
    float pValue = 0.0f;
    uint32_t macValue[3]{};
    uint32_t clipValue[3]{};
    uint32_t workingClip = 0;
    int32_t branchBackupValue = 0;
    uint8_t branchBackupReg = 0;
    bool ebit = false;
    int32_t branchTarget = -1; // Taken after the next pair.
    bool kickActive = false;   // A packet that was not submitted yet.
    uint32_t kickAddress = 0;
    uint64_t kickIssueCycle = 0;
};

// Translates VU1 programs to x86-64 code. A block is compiled for the pipeline state it is entered with, so every
// stall and the visibility of Q, P and the flags are resolved at compile time.
// Differences from the interpreter: the status register is not kept (programs that read it are left to the
// interpreter), MAC has no overflow and underflow bits, and XGKICK copies its packet when it issues.
class Vu1Recompiler
{
public:
    struct Host
    {
        void *vu = nullptr;
        VU1State *state = nullptr;
        const uint8_t *code = nullptr;
        // Changes whenever the code memory may have changed (PS2Memory::getVU1CodeGeneration).
        uint64_t codeGeneration = 0;
        uint8_t *data = nullptr;
        uint8_t *packet = nullptr; // 64 KiB
        Vu1Pair (*decode)(void *vu, const uint8_t *code, uint32_t pc) = nullptr;
        // Runs a rare lower instruction in the interpreter and returns the result of an EFU instruction.
        float (*executeLower)(void *vu, uint32_t instruction) = nullptr;
        void (*submit)(void *vu, uint32_t bytes) = nullptr;
    };

    static constexpr uint32_t kMemorySize = 0x4000u; // Both code and data.

    // Null when this CPU is not supported or PS2X_VU1_JIT=0 is set.
    static Vu1Recompiler *instance();
    ~Vu1Recompiler();

    // Runs from state->pc until the program ends (returns true) or until the interpreter has to take over.
    bool run(const Host &host, Vu1Pipelines &pipelines, uint64_t cycleLimit);

private:
    struct Impl;
    Vu1Recompiler();
    std::unique_ptr<Impl> m_impl;
};

#endif
