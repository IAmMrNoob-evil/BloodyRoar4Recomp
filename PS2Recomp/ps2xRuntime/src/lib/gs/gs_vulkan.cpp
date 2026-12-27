#include "runtime/gs/gs_vulkan.h"
#include "runtime/gs/ps2_gif_buffer.h"
#include "../modding_framework/ps2_mods.h"
#include "../ps2_window_clock.h"

#include "runtime/ps2_memory.h"
#include "runtime/gs/gs_frontend.h"
#include "runtime/gs/gs_cpu_backend.h"

#if defined(PS2X_HAS_GS_BRIDGE)
#include "ps2x_gsbridge.h"
#endif

#include <algorithm>
#include <chrono>
#include <map>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <condition_variable>
#include <mutex>
#include <thread>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace ps2x_vk
{
    namespace
    {
        std::atomic<bool> s_active{false};
        std::atomic<int> s_renderer{kCpu}; // the graphics-card renderer the worker runs
        // Last value written to each GS register (addresses 0x00..0x63).
        uint64_t s_regValue[0x64] = {};
        bool s_regSeen[0x64] = {};
        const GSRegisters *s_displayRegs = nullptr;
        uint64_t s_lastTick = 0;
        bool s_haveTick = false;
        thread_local int t_path = 3;
        std::mutex s_streamLock; // keeps packets and vblanks in one order

        // Speed log counters (PS2X_PERF_LOG=1), in nanoseconds where timed.
        struct Counters
        {
            std::atomic<uint64_t> gameWaitFrameNs{0}; // game thread held back: drawing 2 frames behind
            std::atomic<uint64_t> gameWaitSyncNs{0};  // game thread waiting for a picture read or hand-over
            std::atomic<uint64_t> gameSyncs{0};
            std::atomic<uint64_t> gameParseNs{0};     // game thread in the runtime's own GS (parsing + forwarding)
            std::atomic<uint64_t> gsBusyNs{0};        // Vulkan thread working (not idle)
            std::atomic<uint64_t> gsPacketNs{0};      //   of which drawing packets
            std::atomic<uint64_t> gsVSyncNs{0};       //   of which finishing frames
            std::atomic<uint64_t> packetBytes{0};
            std::atomic<uint64_t> vsyncs{0};
            std::atomic<uint64_t> displayOff{0};      // vblanks with the display switched off (picture kept)
            std::atomic<uint64_t> windowFrames{0};    // frames the window copied in
        } s_count;
        struct OutputSize
        {
            float scale = 1.0f;
            uint32_t halvings = 0u, showHeight = 0u;
            bool operator==(const OutputSize &) const = default;
        };
        std::mutex s_outputLock;
        OutputSize s_output;

        const bool s_perfLogOn = std::getenv("PS2X_PERF_LOG") != nullptr;
        std::mutex s_fbpLock;
        std::map<uint32_t, uint32_t> s_fbpCounts; // shown DISPFB1 FBP -> vblanks, for the log

        inline uint64_t nanosSince(std::chrono::steady_clock::time_point start)
        {
            return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                                             std::chrono::steady_clock::now() - start)
                                             .count());
        }

        std::string settingsPath()
        {
            if (const char *path = std::getenv("PS2X_SETTINGS"); path && *path)
                return path;
#if defined(_WIN32)
            char exe[MAX_PATH] = {};
            const DWORD n = GetModuleFileNameA(nullptr, exe, MAX_PATH);
            std::string dir(exe, n);
            const size_t slash = dir.find_last_of("\\/");
            dir = (slash == std::string::npos) ? std::string() : dir.substr(0, slash + 1);
            return dir + "ps2x_settings.ini";
#else
            return "ps2x_settings.ini";
#endif
        }

#if defined(PS2X_HAS_GS_BRIDGE)
        // PCSX2's GS runs on its own thread, like PCSX2's MTGS: the game thread only queues packets
        // and vblanks and carries on. It waits only to read video memory back, and when it gets more
        // than kMaxQueuedFrames frames ahead of the drawing.
        class GsWorker
        {
        public:
            enum Type : uint32_t
            {
                Open,
                Close,
                Packet,
                VSync,
                LoadMemory,
                SaveMemory,
                ReadFifo,
                Output, // ptr: an Output that this thread deletes
                SharedPacket, // a packet that stays where it is; ptr: a Shared, pad: its size
            };

            ~GsWorker()
            {
                // The game is exiting with Vulkan still on: let the thread end with the process.
                if (m_thread.joinable())
                {
                    {
                        std::lock_guard<std::mutex> lock(m_lock);
                        m_quit = true;
                    }
                    m_wake.notify_one();
                    m_thread.detach();
                }
            }

            bool start(int renderer, std::string *error)
            {
                m_thread = std::thread([this] { run(); });
                OpenResult result{error, false};
                postAndWait(Open, static_cast<uint32_t>(renderer), nullptr, 0u, &result);
                if (!result.ok)
                    stop();
                return result.ok;
            }

            void stop()
            {
                if (!m_thread.joinable())
                    return;
                postAndWait(Close, 0u, nullptr, 0u, nullptr);
                {
                    std::lock_guard<std::mutex> lock(m_lock);
                    m_quit = true;
                }
                m_wake.notify_one();
                m_thread.join();
                m_quit = false;
            }

            uint64_t post(Type type, uint32_t arg, const void *data, uint32_t size, void *ptr)
            {
                std::unique_lock<std::mutex> lock(m_lock);
                if (type == VSync)
                {
                    // Keep the game at most a couple of frames ahead of what has been drawn.
                    if (m_queuedFrames >= kMaxQueuedFrames)
                    {
                        const auto start = std::chrono::steady_clock::now();
                        m_done.wait(lock, [this] { return m_queuedFrames < kMaxQueuedFrames; });
                        s_count.gameWaitFrameNs.fetch_add(nanosSince(start), std::memory_order_relaxed);
                    }
                    ++m_queuedFrames;
                }
                Header header{type, arg, size, 0u, reinterpret_cast<uint64_t>(ptr)};
                const size_t queuedBefore = m_queue.size() + m_sharedBytes;
                // Appended without zero-filling first; only the alignment padding is cleared.
                const auto *headerBytes = reinterpret_cast<const uint8_t *>(&header);
                m_queue.insert(m_queue.end(), headerBytes, headerBytes + sizeof(header));
                if (size != 0u)
                {
                    const auto *bytes = static_cast<const uint8_t *>(data);
                    m_queue.insert(m_queue.end(), bytes, bytes + size);
                    m_queue.insert(m_queue.end(), ((size + 15u) & ~15u) - size, uint8_t{0});
                }
                const uint64_t seq = ++m_posted;
                // Waking the Vulkan thread for every packet (tens of thousands a second) cost the game
                // thread a system call each time. Packets wake it once a batch has built up; anything
                // else (frame end, reads, open and close) wakes it at once. Every place the game thread
                // waits for the Vulkan thread first posts one of those, so nothing is left waiting.
                const bool wake = type != Packet ||
                                  (queuedBefore < kWakeBatchBytes && m_queue.size() + m_sharedBytes >= kWakeBatchBytes);
                lock.unlock();
                if (wake)
                    m_wake.notify_one();
                return seq;
            }

            // A packet in a buffer that is shared: only its place goes into the queue.
            void postShared(uint32_t path, ps2_gif_buffer::Owner owner, const uint8_t *data, uint32_t size)
            {
                const Header header{SharedPacket, path, 0u, size, reinterpret_cast<uint64_t>(new Shared{std::move(owner), data})};
                bool wake = false;
                {
                    std::lock_guard<std::mutex> lock(m_lock);
                    const size_t before = m_queue.size() + m_sharedBytes;
                    const auto *headerBytes = reinterpret_cast<const uint8_t *>(&header);
                    m_queue.insert(m_queue.end(), headerBytes, headerBytes + sizeof(header));
                    m_sharedBytes += size;
                    ++m_posted;
                    wake = before < kWakeBatchBytes && m_queue.size() + m_sharedBytes >= kWakeBatchBytes;
                }
                if (wake)
                    m_wake.notify_one();
            }

            void postAndWait(Type type, uint32_t arg, const void *data, uint32_t size, void *ptr)
            {
                const auto start = std::chrono::steady_clock::now();
                const uint64_t seq = post(type, arg, data, size, ptr);
                std::unique_lock<std::mutex> lock(m_lock);
                m_done.wait(lock, [&] { return m_finished >= seq; });
                if (type == ReadFifo || type == SaveMemory)
                {
                    s_count.gameWaitSyncNs.fetch_add(nanosSince(start), std::memory_order_relaxed);
                    s_count.gameSyncs.fetch_add(1, std::memory_order_relaxed);
                }
            }

        private:
            struct Header
            {
                uint32_t type;
                uint32_t arg;
                uint32_t size;
                uint32_t pad;
                uint64_t ptr;
                uint64_t pad2;
            };
            static_assert(sizeof(Header) % 16u == 0u, "payloads stay 16-byte aligned");
            struct Shared
            {
                ps2_gif_buffer::Owner owner;
                const uint8_t *data;
            };
            struct OpenResult
            {
                std::string *error;
                bool ok;
            };
            static constexpr uint32_t kMaxQueuedFrames = 2u;
            static constexpr size_t kWakeBatchBytes = 256u * 1024u;

            void run()
            {
#if defined(_WIN32)
                SetThreadDescription(GetCurrentThread(), L"GS Vulkan");
#endif
                std::vector<uint8_t> work;
                for (;;)
                {
                    uint64_t upTo = 0;
                    {
                        std::unique_lock<std::mutex> lock(m_lock);
                        m_wake.wait(lock, [this] { return m_quit || !m_queue.empty(); });
                        if (m_queue.empty() && m_quit)
                            return;
                        work.swap(m_queue);
                        m_sharedBytes = 0u;
                        upTo = m_posted;
                    }

                    uint32_t frames = 0u;
                    const auto batchStart = std::chrono::steady_clock::now();
                    for (size_t at = 0; at < work.size();)
                    {
                        Header header;
                        std::memcpy(&header, work.data() + at, sizeof(header));
                        const uint8_t *payload = work.data() + at + sizeof(Header);
                        at += sizeof(Header) + ((header.size + 15u) & ~15u);
                        void *ptr = reinterpret_cast<void *>(header.ptr);
                        switch (header.type)
                        {
                            case Open:
                            {
                                auto *result = static_cast<OpenResult *>(ptr);
                                {
                                    std::lock_guard<std::mutex> lock(s_outputLock);
                                    ps2x_gsbridge::SetOutput(s_output.scale, s_output.halvings, s_output.showHeight);
                                }
                                const auto api = header.arg == kD3D11   ? ps2x_gsbridge::Renderer::D3D11
                                                 : header.arg == kD3D12 ? ps2x_gsbridge::Renderer::D3D12
                                                 : header.arg == kSoftware ? ps2x_gsbridge::Renderer::Software
                                                                        : ps2x_gsbridge::Renderer::Vulkan;
                                result->ok = ps2x_gsbridge::Open(api, result->error);
                                if (!result->ok)
                                    ps2x_gsbridge::Close();
                                break;
                            }
                            case Close:
                                ps2x_gsbridge::Close();
                                break;
                            case Packet:
                            {
                                const auto start = std::chrono::steady_clock::now();
                                ps2x_gsbridge::Transfer(static_cast<int>(header.arg), payload, header.size);
                                s_count.gsPacketNs.fetch_add(nanosSince(start), std::memory_order_relaxed);
                                s_count.packetBytes.fetch_add(header.size, std::memory_order_relaxed);
                                break;
                            }
                            case SharedPacket:
                            {
                                const auto start = std::chrono::steady_clock::now();
                                const std::unique_ptr<Shared> shared(static_cast<Shared *>(ptr));
                                ps2x_gsbridge::Transfer(static_cast<int>(header.arg), shared->data, header.pad);
                                s_count.gsPacketNs.fetch_add(nanosSince(start), std::memory_order_relaxed);
                                s_count.packetBytes.fetch_add(header.pad, std::memory_order_relaxed);
                                break;
                            }
                            case VSync:
                            {
                                const auto start = std::chrono::steady_clock::now();
                                uint64_t regs[ps2x_gsbridge::kDisplayRegCount];
                                std::memcpy(regs, payload, sizeof(regs));
                                // arg bit 0: field; bit 1: the display is off, keep the previous picture.
                                ps2x_gsbridge::VSync(regs, header.arg & 1u, (header.arg & 2u) == 0u);
                                if ((header.arg & 2u) == 0u)
                                    ps2_window_clock::pictureFinished();
                                s_count.gsVSyncNs.fetch_add(nanosSince(start), std::memory_order_relaxed);
                                ++frames;
                                break;
                            }
                            case Output:
                            {
                                const std::unique_ptr<OutputSize> output(static_cast<OutputSize *>(ptr));
                                ps2x_gsbridge::SetOutput(output->scale, output->halvings, output->showHeight);
                                break;
                            }
                            case LoadMemory:
                                ps2x_gsbridge::LoadLocalMemory(payload, header.size);
                                break;
                            case SaveMemory:
                                ps2x_gsbridge::SaveLocalMemory(static_cast<uint8_t *>(ptr), header.arg);
                                break;
                            case ReadFifo:
                                ps2x_gsbridge::ReadFIFO(static_cast<uint8_t *>(ptr), header.arg);
                                break;
                        }
                    }
                    s_count.gsBusyNs.fetch_add(nanosSince(batchStart), std::memory_order_relaxed);
                    work.clear();
                    if (work.capacity() > (64u << 20))
                        work.shrink_to_fit();

                    {
                        std::lock_guard<std::mutex> lock(m_lock);
                        m_finished = upTo;
                        m_queuedFrames -= std::min(m_queuedFrames, frames);
                    }
                    m_done.notify_all();
                }
            }

            std::thread m_thread;
            std::mutex m_lock;
            std::condition_variable m_wake;
            std::condition_variable m_done;
            size_t m_sharedBytes = 0u; // of the shared packets in the queue
            std::vector<uint8_t> m_queue;
            uint64_t m_posted = 0;
            uint64_t m_finished = 0;
            uint32_t m_queuedFrames = 0;
            bool m_quit = false;
        };

        GsWorker s_worker;

        // A new vblank since the last packet ends the GS frame before the packet is drawn,
        // the same point at which the CPU renderer captures its frame.
        void vsyncIfNeededLocked()
        {
            if (!s_displayRegs)
                return;
            const uint64_t tick = s_displayRegs->vsyncTick.load(std::memory_order_acquire);
            if (!s_haveTick)
            {
                s_haveTick = true;
                s_lastTick = tick;
                return;
            }
            if (tick == s_lastTick)
                return;
            s_lastTick = tick;

            const GSRegisters &r = *s_displayRegs;
            // Mods' shapes go into the picture just before it is shown.
            {
                static std::vector<uint64_t> s_modPacket;
                if (ps2_mods::buildFramePacket(r.pmode, r.dispfb1, r.dispfb2, s_modPacket))
                    s_worker.post(GsWorker::Packet, 4u, s_modPacket.data(),
                                  static_cast<uint32_t>(s_modPacket.size() * sizeof(uint64_t)), nullptr);
            }
            const uint64_t regs[ps2x_gsbridge::kDisplayRegCount] = {
                r.pmode, r.smode1, r.smode2, r.srfsh, r.synch1, r.synch2, r.syncv,
                r.dispfb1, r.display1, r.dispfb2, r.display2, r.extbuf, r.extdata, r.extwrite, r.bgcolor};
            // Like the CPU renderer, keep the last picture while the game has the display switched off
            // (both read circuits disabled or not set up) instead of showing a black frame.
            auto circuitOn = [](uint64_t dispfb, uint64_t display) {
                const uint32_t fbw = static_cast<uint32_t>((dispfb >> 9) & 0x3Fu);
                const uint32_t dw = static_cast<uint32_t>((display >> 32) & 0x0FFFu);
                const uint32_t dh = static_cast<uint32_t>((display >> 44) & 0x07FFu);
                const uint32_t magh = static_cast<uint32_t>((display >> 23) & 0x0Fu);
                return fbw != 0u || dw != 0u || dh != 0u || magh != 0u;
            };
            const bool on1 = (r.pmode & 1u) != 0u && circuitOn(r.dispfb1, r.display1);
            const bool on2 = (r.pmode & 2u) != 0u && circuitOn(r.dispfb2, r.display2);
            const bool displayOn = on1 || on2;
            s_count.vsyncs.fetch_add(1, std::memory_order_relaxed);
            if (!displayOn)
                s_count.displayOff.fetch_add(1, std::memory_order_relaxed);
            else if (s_perfLogOn)
            {
                std::lock_guard<std::mutex> fbpLock(s_fbpLock);
                ++s_fbpCounts[static_cast<uint32_t>((on1 ? r.dispfb1 : r.dispfb2) & 0x1FFu)];
            }
            const uint32_t arg = static_cast<uint32_t>(tick & 1u) | (displayOn ? 0u : 2u);
            s_worker.post(GsWorker::VSync, arg, regs, sizeof(regs), nullptr);
        }

        void sendLocked(int path, const uint8_t *data, uint32_t sizeBytes)
        {
            vsyncIfNeededLocked();
            sizeBytes &= ~15u;
            constexpr uint32_t kWorthSharing = 2048u; // smaller ones are copied faster than shared
            if (sizeBytes >= kWorthSharing && (reinterpret_cast<uintptr_t>(data) & 15u) == 0u)
            {
                if (ps2_gif_buffer::Owner owner = ps2_gif_buffer::find(data, sizeBytes))
                {
                    s_worker.postShared(static_cast<uint32_t>(path), std::move(owner), data, sizeBytes);
                    return;
                }
            }
            s_worker.post(GsWorker::Packet, static_cast<uint32_t>(path), data, sizeBytes, nullptr);
        }

        // Sends the drawing state the runtime's GS has seen, so a GS started mid-game draws the same.
        void replayRegistersLocked()
        {
            static constexpr uint8_t kRegs[] = {
                0x00, 0x01, 0x02, 0x03, 0x08, 0x09, 0x0A, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B,
                0x22, 0x34, 0x35, 0x36, 0x37, 0x3B, 0x3D, 0x40, 0x41, 0x42, 0x43, 0x44, 0x45, 0x46,
                0x47, 0x48, 0x49, 0x4A, 0x4B, 0x4C, 0x4D, 0x4E, 0x4F, 0x50, 0x51, 0x52,
                0x1C, 0x06, 0x07}; // TEXCLUT, then TEX0 (which may load the CLUT) last
            std::vector<uint64_t> packet;
            packet.push_back(0);
            packet.push_back(0xEull);
            uint32_t count = 0u;
            for (const uint8_t reg : kRegs)
            {
                if (!s_regSeen[reg])
                    continue;
                packet.push_back(s_regValue[reg]);
                packet.push_back(reg);
                ++count;
            }
            if (count == 0u)
                return;
            packet[0] = static_cast<uint64_t>(count) | (1ull << 15) | (1ull << 60);
            s_worker.post(GsWorker::Packet, 4u, packet.data(), static_cast<uint32_t>(packet.size() * 8u), nullptr);
        }

        // The runtime's GS keeps parsing the stream but leaves drawing to the graphics card.
        class FrontEndBackend final : public GSRasterBackend
        {
        public:
            ~FrontEndBackend() override
            {
                std::lock_guard<std::mutex> lock(s_streamLock);
                s_active.store(false, std::memory_order_release);
                s_worker.stop();
            }

            // Takes over the PS2's video memory and drawing state from the previous renderer.
            void Initialize(uint8_t *vram, uint32_t vramSize) override
            {
                std::lock_guard<std::mutex> lock(s_streamLock);
                if (vram && vramSize != 0u)
                    s_worker.post(GsWorker::LoadMemory, 0u, vram, vramSize, nullptr);
                replayRegistersLocked();
                s_haveTick = false;
                s_active.store(true, std::memory_order_release);
            }
            void Reset() override {}
            void Submit(const GSPrimitiveBatch &) override {}
            void LoadClut(const GSTex0Reg &, const GSTexClutReg &) override {}
            void BeginTransfer(const GSTransferCommand &command) override { m_direction = command.direction; }
            void UploadImage(const uint8_t *, uint32_t) override {}
            void Flush() override {}
            void TextureFlush() override {}
            void Sync(GSSyncReason) override {}
            PresentationFrame Present(const GSPresentationRequest &) override { return {}; }
            bool ClearFramebuffer(const GSContext &, uint32_t) override { return false; }

            uint32_t ConsumeLocalToHostBytes(uint8_t *dst, uint32_t maxBytes) override
            {
                if (!dst || maxBytes < 16u)
                    return 0u;
                std::lock_guard<std::mutex> lock(s_streamLock);
                s_worker.postAndWait(GsWorker::ReadFifo, maxBytes / 16u, nullptr, 0u, dst);
                return maxBytes & ~15u;
            }

            uint32_t ReadVram(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) const override { return 0u; }
            void WriteVram(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) override {}
            void SnapshotVram(std::vector<uint8_t> &out) const override
            {
                std::lock_guard<std::mutex> lock(s_streamLock);
                out.assign(4u * 1024u * 1024u, 0u);
                s_worker.postAndWait(GsWorker::SaveMemory, static_cast<uint32_t>(out.size()), nullptr, 0u, out.data());
            }
            GSTransferSnapshot GetTransferSnapshot() const override
            {
                GSTransferSnapshot snapshot;
                snapshot.direction = m_direction;
                return snapshot;
            }

        private:
            uint32_t m_direction = 3;
        };
#endif
    }

#if defined(PS2X_HAS_GS_BRIDGE) && defined(_WIN32)
    // OpenGL side of frame sharing (GL_EXT_memory_object_win32 + GL_EXT_semaphore_win32). The
    // functions are looked up by hand so this file needs no OpenGL headers.
    namespace
    {
        namespace gl
        {
            using GLuint = unsigned int;
            using GLenum = unsigned int;
            using GLint = int;
            using GLsizei = int;
            using GLuint64 = uint64_t;
            constexpr GLenum kTexture2D = 0x0DE1;
            constexpr GLenum kRgba8 = 0x8058;
            constexpr GLenum kExtensions = 0x1F03;
            constexpr GLenum kNumExtensions = 0x821D;
            constexpr GLenum kTextureBinding2D = 0x8069;
            constexpr GLenum kTextureSwizzleA = 0x8E45;
            constexpr GLenum kOne = 1;
            constexpr GLenum kTextureTiling = 0x9580;
            constexpr GLenum kOptimalTiling = 0x9584;
            constexpr GLenum kDedicatedMemoryObject = 0x9581;
            constexpr GLenum kHandleTypeOpaqueWin32 = 0x9587;
            constexpr GLenum kLayoutShaderReadOnly = 0x958F;

            GLenum(__stdcall *GetError)();
            void(__stdcall *GetIntegerv)(GLenum, GLint *);
            const unsigned char *(__stdcall *GetStringi)(GLenum, GLuint);
            void(__stdcall *GenTextures)(GLsizei, GLuint *);
            void(__stdcall *DeleteTextures)(GLsizei, const GLuint *);
            void(__stdcall *BindTexture)(GLenum, GLuint);
            void(__stdcall *TexParameteri)(GLenum, GLenum, GLint);
            void(__stdcall *Flush)();
            void(__stdcall *CreateMemoryObjectsEXT)(GLsizei, GLuint *);
            void(__stdcall *DeleteMemoryObjectsEXT)(GLsizei, const GLuint *);
            void(__stdcall *MemoryObjectParameterivEXT)(GLuint, GLenum, const GLint *);
            void(__stdcall *ImportMemoryWin32HandleEXT)(GLuint, GLuint64, GLenum, void *);
            void(__stdcall *TexStorageMem2DEXT)(GLenum, GLsizei, GLenum, GLsizei, GLsizei, GLuint, GLuint64);
            void(__stdcall *GenSemaphoresEXT)(GLsizei, GLuint *);
            void(__stdcall *DeleteSemaphoresEXT)(GLsizei, const GLuint *);
            void(__stdcall *ImportSemaphoreWin32HandleEXT)(GLuint, GLenum, void *);
            void(__stdcall *WaitSemaphoreEXT)(GLuint, GLuint, const GLuint *, GLuint, const GLuint *, const GLenum *);
            void(__stdcall *SignalSemaphoreEXT)(GLuint, GLuint, const GLuint *, GLuint, const GLuint *, const GLenum *);
            void(__stdcall *CopyImageSubData)(GLuint, GLenum, GLint, GLint, GLint, GLint, GLuint, GLenum, GLint, GLint,
                                              GLint, GLint, GLsizei, GLsizei, GLsizei);

            template <typename F>
            bool load(F &fn, const char *name)
            {
                using WglGet = PROC(WINAPI *)(LPCSTR);
                static HMODULE s_opengl = GetModuleHandleA("opengl32.dll");
                static WglGet s_wglGet = s_opengl ? reinterpret_cast<WglGet>(GetProcAddress(s_opengl, "wglGetProcAddress")) : nullptr;
                void *p = s_wglGet ? reinterpret_cast<void *>(s_wglGet(name)) : nullptr;
                const auto bad = reinterpret_cast<uintptr_t>(p);
                if (bad <= 3u || bad == static_cast<uintptr_t>(-1))
                    p = s_opengl ? reinterpret_cast<void *>(GetProcAddress(s_opengl, name)) : nullptr;
                fn = reinterpret_cast<F>(p);
                return fn != nullptr;
            }

            bool hasExtension(const char *name)
            {
                GLint count = 0;
                GetIntegerv(kNumExtensions, &count);
                for (GLint i = 0; i < count; ++i)
                {
                    const unsigned char *ext = GetStringi(kExtensions, static_cast<GLuint>(i));
                    if (ext && std::strcmp(reinterpret_cast<const char *>(ext), name) == 0)
                        return true;
                }
                return false;
            }

            bool loadAll()
            {
                const bool core = load(GetError, "glGetError") && load(GetIntegerv, "glGetIntegerv") &&
                                  load(GetStringi, "glGetStringi") && load(GenTextures, "glGenTextures") &&
                                  load(DeleteTextures, "glDeleteTextures") && load(BindTexture, "glBindTexture") &&
                                  load(TexParameteri, "glTexParameteri") && load(Flush, "glFlush");
                if (!core)
                    return false;
                if (!hasExtension("GL_EXT_memory_object") || !hasExtension("GL_EXT_memory_object_win32") ||
                    !hasExtension("GL_EXT_semaphore") || !hasExtension("GL_EXT_semaphore_win32"))
                    return false;
                return load(CreateMemoryObjectsEXT, "glCreateMemoryObjectsEXT") &&
                       load(DeleteMemoryObjectsEXT, "glDeleteMemoryObjectsEXT") &&
                       load(MemoryObjectParameterivEXT, "glMemoryObjectParameterivEXT") &&
                       load(ImportMemoryWin32HandleEXT, "glImportMemoryWin32HandleEXT") &&
                       load(TexStorageMem2DEXT, "glTexStorageMem2DEXT") &&
                       load(GenSemaphoresEXT, "glGenSemaphoresEXT") &&
                       load(DeleteSemaphoresEXT, "glDeleteSemaphoresEXT") &&
                       load(ImportSemaphoreWin32HandleEXT, "glImportSemaphoreWin32HandleEXT") &&
                       load(WaitSemaphoreEXT, "glWaitSemaphoreEXT") &&
                       load(SignalSemaphoreEXT, "glSignalSemaphoreEXT") &&
                       (load(CopyImageSubData, "glCopyImageSubData") || load(CopyImageSubData, "glCopyImageSubDataARB"));
            }
        }

        constexpr uint32_t kSlots = ps2x_gsbridge::kSharedSlots;
        struct GlShared
        {
            int loaded = 0; // 0 not tried, 1 usable, -1 not supported
            bool imported = false;
            uint64_t generation = 0;
            gl::GLuint memory[kSlots] = {};
            gl::GLuint texture[kSlots] = {};
            gl::GLuint ready[kSlots] = {};
            gl::GLuint release[kSlots] = {};
            uint32_t lastWidth = 0;
            uint32_t lastHeight = 0;
            unsigned int swizzled = 0;
            void *handles[kSlots * 3] = {};
        } s_gl;

        void freeGlShared()
        {
            if (!s_gl.imported)
                return;
            gl::DeleteTextures(static_cast<gl::GLsizei>(kSlots), s_gl.texture);
            gl::DeleteMemoryObjectsEXT(static_cast<gl::GLsizei>(kSlots), s_gl.memory);
            gl::DeleteSemaphoresEXT(static_cast<gl::GLsizei>(kSlots), s_gl.ready);
            gl::DeleteSemaphoresEXT(static_cast<gl::GLsizei>(kSlots), s_gl.release);
            s_gl.imported = false;
            std::fill(std::begin(s_gl.texture), std::end(s_gl.texture), 0u);
            for (void *&h : s_gl.handles)
            {
                if (h)
                    CloseHandle(static_cast<HANDLE>(h));
                h = nullptr;
            }
        }

        bool importGlShared()
        {
            ps2x_gsbridge::SharedSlotInfo info[kSlots];
            uint64_t generation = 0;
            if (!ps2x_gsbridge::GetSharedSlots(info, generation))
                return false;
            while (gl::GetError() != 0)
            {
            }
            gl::GLint previous = 0;
            gl::GetIntegerv(gl::kTextureBinding2D, &previous);
            gl::CreateMemoryObjectsEXT(static_cast<gl::GLsizei>(kSlots), s_gl.memory);
            gl::GenTextures(static_cast<gl::GLsizei>(kSlots), s_gl.texture);
            gl::GenSemaphoresEXT(static_cast<gl::GLsizei>(kSlots), s_gl.ready);
            gl::GenSemaphoresEXT(static_cast<gl::GLsizei>(kSlots), s_gl.release);
            s_gl.imported = true;
            for (uint32_t i = 0; i < kSlots; ++i)
            {
                const gl::GLint dedicated = 1;
                gl::MemoryObjectParameterivEXT(s_gl.memory[i], gl::kDedicatedMemoryObject, &dedicated);
                gl::ImportMemoryWin32HandleEXT(s_gl.memory[i], info[i].memorySize, gl::kHandleTypeOpaqueWin32, info[i].memoryHandle);
                gl::BindTexture(gl::kTexture2D, s_gl.texture[i]);
                gl::TexParameteri(gl::kTexture2D, gl::kTextureTiling, static_cast<gl::GLint>(gl::kOptimalTiling));
                gl::TexStorageMem2DEXT(gl::kTexture2D, 1, gl::kRgba8, static_cast<gl::GLsizei>(info[i].width),
                                       static_cast<gl::GLsizei>(info[i].height), s_gl.memory[i], 0);
                gl::ImportSemaphoreWin32HandleEXT(s_gl.ready[i], gl::kHandleTypeOpaqueWin32, info[i].readySemaphore);
                gl::ImportSemaphoreWin32HandleEXT(s_gl.release[i], gl::kHandleTypeOpaqueWin32, info[i].releaseSemaphore);
            }
            gl::BindTexture(gl::kTexture2D, static_cast<gl::GLuint>(previous));
            // Some drivers keep using the handles after importing them: close them with the objects.
            for (uint32_t i = 0; i < kSlots; ++i)
            {
                s_gl.handles[i * 3 + 0] = info[i].memoryHandle;
                s_gl.handles[i * 3 + 1] = info[i].readySemaphore;
                s_gl.handles[i * 3 + 2] = info[i].releaseSemaphore;
            }
            if (gl::GetError() != 0)
            {
                std::fprintf(stderr, "[gs-vulkan] the window cannot use Vulkan's frames directly; reading them back instead\n");
                freeGlShared();
                return false;
            }
            s_gl.generation = generation;
            return true;
        }
    }

    void newWindowTexture() { s_gl.swizzled = 0; }

    bool presentShared(const std::function<unsigned int(uint32_t, uint32_t)> &texture, uint32_t &width, uint32_t &height)
    {
        if (!active() || s_gl.loaded < 0)
            return false;
        if (s_gl.loaded == 0)
        {
            s_gl.loaded = gl::loadAll() ? 1 : -1;
            if (s_gl.loaded < 0)
            {
                std::fprintf(stderr, "[gs-vulkan] OpenGL cannot share frames with Vulkan here; reading them back instead\n");
                ps2x_gsbridge::DisableSharedFrames();
                return false;
            }
        }

        std::vector<ps2x_gsbridge::SharedFrame> frames;
        uint64_t generation = 0;
        if (!ps2x_gsbridge::TakeSharedFrames(frames, generation))
            return false;
        if (!s_gl.imported || generation != s_gl.generation)
        {
            freeGlShared();
            if (!importGlShared())
            {
                ps2x_gsbridge::DisableSharedFrames();
                return false;
            }
        }
        if (generation != s_gl.generation)
            return true; // these frames belong to images that are already gone

        const gl::GLuint glTexture = frames.empty() ? 0u : texture(frames.back().width, frames.back().height);
        if (glTexture != 0u && s_gl.swizzled != glTexture)
        {
            // The PS2's alpha is not transparency on the TV: show the picture solid.
            gl::GLint previous = 0;
            gl::GetIntegerv(gl::kTextureBinding2D, &previous);
            gl::BindTexture(gl::kTexture2D, glTexture);
            gl::TexParameteri(gl::kTexture2D, gl::kTextureSwizzleA, static_cast<gl::GLint>(gl::kOne));
            gl::BindTexture(gl::kTexture2D, static_cast<gl::GLuint>(previous));
            s_gl.swizzled = glTexture;
        }

        const gl::GLenum layout = gl::kLayoutShaderReadOnly;
        for (size_t i = 0; i < frames.size(); ++i)
        {
            const ps2x_gsbridge::SharedFrame &f = frames[i];
            const gl::GLuint tex = s_gl.texture[f.slot];
            gl::WaitSemaphoreEXT(s_gl.ready[f.slot], 0, nullptr, 1, &tex, &layout);
            if (i + 1 == frames.size())
            {
                // Only the newest one is shown; older ones are handed straight back.
                const uint32_t w = f.width, h = f.height;
                gl::CopyImageSubData(tex, gl::kTexture2D, 0, 0, 0, 0, glTexture, gl::kTexture2D, 0, 0, 0, 0,
                                     static_cast<gl::GLsizei>(w), static_cast<gl::GLsizei>(h), 1);
                s_gl.lastWidth = w;
                s_gl.lastHeight = h;
                s_count.windowFrames.fetch_add(1, std::memory_order_relaxed);
            }
            gl::SignalSemaphoreEXT(s_gl.release[f.slot], 0, nullptr, 1, &tex, &layout);
        }
        if (!frames.empty())
        {
            gl::Flush(); // the release signals must reach the driver before Vulkan waits on them
            for (const auto &f : frames)
                ps2x_gsbridge::ReleaseSharedSlot(generation, f.slot);
        }
        width = s_gl.lastWidth;
        height = s_gl.lastHeight;
        return true;
    }
#else
    void newWindowTexture() {}
    bool presentShared(const std::function<unsigned int(uint32_t, uint32_t)> &, uint32_t &, uint32_t &)
    {
        return false;
    }
#endif

    void showMaximized(void *nativeWindow)
    {
#if defined(_WIN32)
        if (nativeWindow)
            ShowWindow(static_cast<HWND>(nativeWindow), SW_SHOWMAXIMIZED);
#else
        (void)nativeWindow;
#endif
    }

    void showMinimizedWithoutFocus(void *nativeWindow)
    {
#if defined(_WIN32)
        if (nativeWindow)
            ShowWindow(static_cast<HWND>(nativeWindow), SW_SHOWMINNOACTIVE);
#else
        (void)nativeWindow;
#endif
    }

    bool perfLogEnabled()
    {
        return s_perfLogOn;
    }

    void noteParseTime(uint64_t nanoseconds)
    {
        s_count.gameParseNs.fetch_add(nanoseconds, std::memory_order_relaxed);
    }

    void reportPerf(double elapsedSeconds)
    {
        if (!active() || elapsedSeconds <= 0.0)
            return;
        struct Snapshot
        {
            uint64_t v[11];
            ps2x_gsbridge::Stats gs;
        };
        static Snapshot s_last{};
        Snapshot now{};
        const std::atomic<uint64_t> *fields[11] = {
            &s_count.gameWaitFrameNs, &s_count.gameWaitSyncNs, &s_count.gameSyncs, &s_count.gameParseNs,
            &s_count.gsBusyNs, &s_count.gsPacketNs, &s_count.gsVSyncNs, &s_count.packetBytes,
            &s_count.vsyncs, &s_count.displayOff, &s_count.windowFrames};
        for (int i = 0; i < 11; ++i)
            now.v[i] = fields[i]->load(std::memory_order_relaxed);
#if defined(PS2X_HAS_GS_BRIDGE)
        now.gs = ps2x_gsbridge::GetStats();
#endif
        uint64_t d[11];
        for (int i = 0; i < 11; ++i)
            d[i] = now.v[i] - s_last.v[i];
        // Per-second shares: milliseconds of each second spent there (1000 = all the time).
        const double perSec = 1.0 / elapsedSeconds;
        auto ms = [&](uint64_t ns) { return static_cast<double>(ns) / 1e6 * perSec; };
        std::fprintf(stderr,
                     "[vulkan] per second: game thread waits for drawing %.0f ms, for reads %.0f ms (%.1f reads), "
                     "in runtime GS %.0f ms | Vulkan thread busy %.0f ms (packets %.0f, frame ends %.0f) %.1f MB | "
                     "vblanks %.1f (display off %.1f) | frames shared %.1f dropped %.1f read back %.1f window %.1f | "
                     "card waits %.0f ms, picture reads %.1f (%.0f ms)\n",
                     ms(d[0]), ms(d[1]), static_cast<double>(d[2]) * perSec, ms(d[3]),
                     ms(d[4]), ms(d[5]), ms(d[6]), static_cast<double>(d[7]) / 1048576.0 * perSec,
                     static_cast<double>(d[8]) * perSec, static_cast<double>(d[9]) * perSec,
                     static_cast<double>(now.gs.framesShared - s_last.gs.framesShared) * perSec,
                     static_cast<double>(now.gs.framesDropped - s_last.gs.framesDropped) * perSec,
                     static_cast<double>(now.gs.framesReadBack - s_last.gs.framesReadBack) * perSec,
                     static_cast<double>(d[10]) * perSec,
                     ms(now.gs.gpuWaitNs - s_last.gs.gpuWaitNs),
                     static_cast<double>(now.gs.fifoReads - s_last.gs.fifoReads) * perSec,
                     ms(now.gs.fifoReadNs - s_last.gs.fifoReadNs));
        {
            std::lock_guard<std::mutex> lock(s_fbpLock);
            std::string line;
            for (const auto &[fbp, count] : s_fbpCounts)
                line += " 0x" + [](uint32_t v) { char b[16]; std::snprintf(b, sizeof(b), "%x", v); return std::string(b); }(fbp) +
                        "=" + std::to_string(count);
            std::fprintf(stderr, "[vulkan] shown buffers (FBP=vblanks):%s\n", line.c_str());
            s_fbpCounts.clear();
        }
        s_last = now;
    }

    const char *rendererName(int renderer)
    {
        switch (renderer)
        {
        case kVulkan:
            return "Vulkan";
        case kD3D11:
            return "Direct3D 11";
        case kD3D12:
            return "Direct3D 12";
        case kSoftware:
            return "Software";
        default:
            return "PS2Recomp software";
        }
    }

    int settingRenderer()
    {
        std::ifstream in(settingsPath());
        std::string line;
        int renderer = kDefault;
        while (std::getline(in, line))
        {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            if (line.rfind("renderer=", 0) == 0)
            {
                const std::string value = line.substr(9);
                renderer = value == "vulkan" ? kVulkan : value == "dx11" ? kD3D11 : value == "dx12" ? kD3D12
                           : value == "software" ? kCpu : value == "pcsx2_software" ? kSoftware : kDefault;
            }
        }
        return renderer;
    }

    int activeRenderer()
    {
        return active() ? s_renderer.load(std::memory_order_acquire) : kCpu;
    }

    bool switchTo(GS &gs, const GSRegisters *displayRegs, int renderer, std::string *error)
    {
        if (renderer == activeRenderer())
            return true;
        // From one graphics-card renderer to another: through the CPU renderer, which takes the
        // video memory back from the first before the second takes it over.
        if (renderer != kCpu && active() && !switchTo(gs, displayRegs, kCpu, error))
            return false;
        if (renderer == kCpu)
        {
#if defined(PS2X_HAS_GS_BRIDGE) && defined(_WIN32)
            freeGlShared(); // main thread: the window's OpenGL objects go before Vulkan's images
#endif
            // The Vulkan backend hands its video memory over and shuts down when it is replaced.
            auto backend = std::make_unique<GSCpuBackend>();
            const char *asyncSetting = std::getenv("PS2X_GS_ASYNC");
            if (!asyncSetting || asyncSetting[0] != '0')
            {
                backend->SetAsync(true);
                backend->SetDisplayRegisters(displayRegs);
            }
            gs.setRasterBackend(std::move(backend));
            return true;
        }
#if defined(PS2X_HAS_GS_BRIDGE)
        if (!s_worker.start(renderer, error))
            return false;
        s_renderer.store(renderer, std::memory_order_release);
        s_displayRegs = displayRegs;
        // Initialize() takes the video memory over and starts forwarding, under the GS's lock.
        gs.setRasterBackend(std::make_unique<FrontEndBackend>());
        return true;
#else
        if (error)
            *error = "this build has no Vulkan renderer";
        return false;
#endif
    }

    void setOutput(float scale, uint32_t halvings, uint32_t showHeight)
    {
#if defined(PS2X_HAS_GS_BRIDGE)
        const OutputSize wanted{scale, halvings, showHeight};
        {
            std::lock_guard<std::mutex> lock(s_outputLock);
            if (s_output == wanted)
                return;
            s_output = wanted;
        }
        // The next renderer reads it when it opens; one that is open is told.
        if (active())
            s_worker.post(GsWorker::Output, 0u, nullptr, 0u, new OutputSize(wanted));
#else
        (void)scale, (void)halvings, (void)showHeight;
#endif
    }

    bool active()
    {
        return s_active.load(std::memory_order_acquire);
    }

    void noteRegister(uint8_t reg, uint64_t value)
    {
        if (reg < 0x64u)
        {
            s_regValue[reg] = value;
            s_regSeen[reg] = true;
        }
    }

    uint64_t lastRegister(uint8_t reg)
    {
        return reg < 0x64u ? s_regValue[reg] : 0u;
    }

    void setCurrentPath(int path)
    {
        t_path = (path >= 1 && path <= 3) ? path : 3;
    }

    void forwardPacket(const uint8_t *data, uint32_t sizeBytes)
    {
#if defined(PS2X_HAS_GS_BRIDGE)
        if (!active() || !data || sizeBytes < 16u)
            return;
        std::lock_guard<std::mutex> lock(s_streamLock);
        sendLocked(t_path, data, sizeBytes);
#else
        (void)data;
        (void)sizeBytes;
#endif
    }

    void forwardRegister(uint8_t reg, uint64_t value)
    {
        // One A+D register write: GIF tag (NLOOP 1, EOP, NREG 1, REGS = A+D), then data and address.
        alignas(16) uint64_t packet[4] = {1ull | (1ull << 15) | (1ull << 60), 0xEull, value, reg};
#if defined(PS2X_HAS_GS_BRIDGE)
        if (!active())
            return;
        std::lock_guard<std::mutex> lock(s_streamLock);
        sendLocked(4, reinterpret_cast<const uint8_t *>(packet), sizeof(packet)); // not the game's: a path of its own
#else
        (void)packet;
#endif
    }

    void forwardImage(uint64_t bitbltbuf, uint64_t trxpos, uint64_t trxreg, uint64_t trxdir,
                      const uint8_t *data, uint32_t sizeBytes)
    {
#if defined(PS2X_HAS_GS_BRIDGE)
        if (!active() || !data || sizeBytes == 0u)
            return;
        const uint32_t qwc = (sizeBytes + 15u) / 16u;
        constexpr uint32_t kMaxNloop = 0x7FFFu;
        const uint32_t imageTags = (qwc + kMaxNloop - 1u) / kMaxNloop;
        std::vector<uint64_t> packet;
        packet.reserve(10u + static_cast<size_t>(imageTags) * 2u + static_cast<size_t>(qwc) * 2u);
        // A+D (NLOOP 4, NREG 1): BITBLTBUF, TRXPOS, TRXREG, TRXDIR.
        packet.push_back(4ull | (1ull << 60));
        packet.push_back(0xEull);
        const uint64_t setup[4][2] = {{bitbltbuf, 0x50}, {trxpos, 0x51}, {trxreg, 0x52}, {trxdir, 0x53}};
        for (const auto &r : setup)
        {
            packet.push_back(r[0]);
            packet.push_back(r[1]);
        }
        // IMAGE tags of at most 0x7FFF qwords each; the last one ends the packet.
        uint32_t copied = 0u;
        for (uint32_t done = 0u; done < qwc;)
        {
            const uint32_t n = std::min(kMaxNloop, qwc - done);
            const bool last = done + n == qwc;
            packet.push_back(static_cast<uint64_t>(n) | (last ? (1ull << 15) : 0ull) | (2ull << 58));
            packet.push_back(0);
            const size_t at = packet.size();
            packet.resize(at + static_cast<size_t>(n) * 2u, 0ull);
            const uint32_t bytes = std::min(sizeBytes - copied, n * 16u);
            std::memcpy(packet.data() + at, data + copied, bytes);
            copied += bytes;
            done += n;
        }

        std::lock_guard<std::mutex> lock(s_streamLock);
        sendLocked(3, reinterpret_cast<const uint8_t *>(packet.data()), static_cast<uint32_t>(packet.size() * 8u));
#else
        (void)bitbltbuf;
        (void)trxpos;
        (void)trxreg;
        (void)trxdir;
        (void)data;
        (void)sizeBytes;
#endif
    }

    bool takeFrame(std::vector<uint8_t> &rgba, uint32_t &width, uint32_t &height, uint64_t &serial)
    {
#if defined(PS2X_HAS_GS_BRIDGE)
        return active() && ps2x_gsbridge::TakeFrame(rgba, width, height, serial);
#else
        (void)rgba;
        (void)width;
        (void)height;
        (void)serial;
        return false;
#endif
    }
}
