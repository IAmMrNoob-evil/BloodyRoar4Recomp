#include "ps2_audio_stream.h"

#include "ps2_host_backend.h"
#include "runtime/ps2_speed.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <condition_variable>
#include <thread>

Spu2FrameRing::Spu2FrameRing(size_t capacityFrames, size_t prebufferFrames, size_t maxLatencyFrames, size_t targetLatencyFrames)
    : m_samples((capacityFrames + 1u) * 2u),
      m_capacity(capacityFrames + 1u),
      m_prebuffer(std::min(prebufferFrames, capacityFrames)),
      m_maxLatency(std::min(maxLatencyFrames, capacityFrames)),
      m_targetLatency(std::min(targetLatencyFrames, capacityFrames))
{
}

size_t Spu2FrameRing::available() const noexcept
{
    const size_t write = m_writeIndex.load(std::memory_order_acquire);
    const size_t read = m_readIndex.load(std::memory_order_acquire);
    return (write + m_capacity - read) % m_capacity;
}

size_t Spu2FrameRing::push(const int16_t *samples, size_t frames)
{
    const size_t write = m_writeIndex.load(std::memory_order_relaxed);
    const size_t read = m_readIndex.load(std::memory_order_acquire);
    const size_t free = m_capacity - 1u - (write + m_capacity - read) % m_capacity;
    const size_t count = std::min(frames, free);
    for (size_t i = 0; i < count;)
    {
        const size_t index = (write + i) % m_capacity;
        const size_t run = std::min(count - i, m_capacity - index);
        std::memcpy(&m_samples[index * 2u], samples + i * 2u, run * 2u * sizeof(int16_t));
        i += run;
    }
    m_writeIndex.store((write + count) % m_capacity, std::memory_order_release);
    return count;
}

size_t Spu2FrameRing::pop(int16_t *out, size_t frames)
{
    size_t read = m_readIndex.load(std::memory_order_relaxed);
    const size_t write = m_writeIndex.load(std::memory_order_acquire);
    size_t queued = (write + m_capacity - read) % m_capacity;

    // A faster game fills and empties the queue faster: the same time then takes more frames.
    const double speed = m_speed.load(std::memory_order_relaxed);
    const auto scaled = [&](size_t length)
    { return speed <= 1.0 ? length : std::min(static_cast<size_t>(static_cast<double>(length) * speed), m_capacity - 1u); };
    const size_t maxLatency = scaled(m_maxLatency);
    const size_t targetLatency = scaled(m_targetLatency);

    if (m_starving && queued < scaled(m_prebuffer))
    {
        std::memset(out, 0, frames * 2u * sizeof(int16_t));
        return 0u;
    }
    m_starving = false;

    if (queued > maxLatency)
    {
        m_latencyDroppedFrames.fetch_add(queued - maxLatency, std::memory_order_relaxed);
        read = (read + queued - maxLatency) % m_capacity;
        queued = maxLatency;
    }

    // Playback rate: 1.0 within 10% of the target, otherwise up to 5% faster (queue long) or slower
    // (queue short). The rate only moves with the fill level, so steady producers converge quietly.
    double ratio = speed;
    if (targetLatency != 0u)
    {
        constexpr double kDeadBand = 0.1;
        constexpr double kMaxDeviation = 0.05;
        const double deviation = (static_cast<double>(queued) - static_cast<double>(targetLatency)) /
                                 static_cast<double>(targetLatency);
        if (deviation > kDeadBand || deviation < -kDeadBand)
            ratio = speed * (1.0 + std::clamp(deviation, -1.0, 1.0) * kMaxDeviation);
    }

    size_t produced = 0u;
    double phase = (ratio == 1.0) ? 0.0 : m_phase;
    while (produced < frames)
    {
        const size_t base = static_cast<size_t>(phase);
        const double frac = phase - static_cast<double>(base);
        if (base >= queued || (frac > 0.0 && base + 1u >= queued))
            break;
        const size_t index0 = (read + base) % m_capacity;
        const size_t index1 = (read + base + 1u) % m_capacity;
        for (size_t channel = 0; channel < 2u; ++channel)
        {
            const int16_t s0 = m_samples[index0 * 2u + channel];
            const int16_t s1 = (frac > 0.0) ? m_samples[index1 * 2u + channel] : s0;
            out[produced * 2u + channel] = static_cast<int16_t>(std::lrint(s0 + (s1 - s0) * frac));
        }
        ++produced;
        phase += ratio;
    }
    size_t consumed = static_cast<size_t>(phase);
    if (consumed > queued)
        consumed = queued;
    m_phase = (ratio == 1.0) ? 0.0 : phase - static_cast<double>(consumed);
    m_readIndex.store((read + consumed) % m_capacity, std::memory_order_release);

    if (produced < frames)
    {
        std::memset(out + produced * 2u, 0, (frames - produced) * 2u * sizeof(int16_t));
        m_starving = true;
        m_phase = 0.0;
        m_underruns.fetch_add(1u, std::memory_order_relaxed);
    }
    return produced;
}

namespace
{
    constexpr unsigned int kSpu2SampleRate = 48000u;
    // Room for 250 ms at up to four times the speed, 40 ms to (re)start, playback rate held around 100 ms of queue, and never more
    // than 200 ms behind the game. A 5% rate swing covers the few percent the IOP's emulated 48 kHz
    // drifts from the device (fast at the title, slow when the EE misses vblanks) without cutting audio.
    constexpr size_t kRingFrames = kSpu2SampleRate;
    constexpr size_t kPrebufferFrames = kSpu2SampleRate / 25u;
    constexpr size_t kTargetLatencyFrames = kSpu2SampleRate / 10u;
    constexpr size_t kMaxLatencyFrames = kSpu2SampleRate / 5u;

    // raylib audio callbacks carry no user pointer.
    std::atomic<Spu2FrameRing *> g_activeRing{nullptr};

#if !defined(PLATFORM_VITA)
    void fillHostAudio(void *buffer, unsigned int frames)
    {
        Spu2FrameRing *ring = g_activeRing.load(std::memory_order_acquire);
        if (!ring)
        {
            std::memset(buffer, 0, static_cast<size_t>(frames) * 2u * sizeof(int16_t));
            return;
        }
        ring->pop(static_cast<int16_t *>(buffer), frames);
    }
#endif
}

namespace
{
    std::atomic<uint64_t> g_pushedFrames{0};
}

uint64_t spu2AudioPushedFrames()
{
    return g_pushedFrames.load(std::memory_order_relaxed);
}

uint64_t spu2AudioUnderruns()
{
    const Spu2FrameRing *ring = g_activeRing.load(std::memory_order_acquire);
    return ring ? ring->underruns() : 0u;
}

uint64_t spu2AudioLatencyDroppedFrames()
{
    const Spu2FrameRing *ring = g_activeRing.load(std::memory_order_acquire);
    return ring ? ring->latencyDroppedFrames() : 0u;
}

namespace ps2_audio_device
{
#if defined(PLATFORM_VITA)
    void open() {}
    bool ready() { return false; }
    void close() {}
#else
    namespace
    {
        enum class State
        {
            Closed,
            Opening,
            Ready
        };
        // Never destroyed: the thread may still wait for Windows when the program ends.
        struct Device
        {
            std::mutex lock;
            std::condition_variable changed;
            std::atomic<State> state{State::Closed};
            bool closing = false;
        };
        Device &device()
        {
            static Device *const one = new Device;
            return *one;
        }
        void set(State state)
        {
            {
                std::lock_guard<std::mutex> hold(device().lock);
                device().state.store(state, std::memory_order_release);
            }
            device().changed.notify_all();
        }
    }

    void open()
    {
        if (device().state.load() != State::Closed)
            return;
        device().closing = false;
        set(State::Opening);
        std::thread([]
                    {
            const auto start = std::chrono::steady_clock::now();
            // PS2X_AUDIO_DELAY=<seconds>: as if Windows took that long, for tests.
            if (const char *delay = std::getenv("PS2X_AUDIO_DELAY"))
                std::this_thread::sleep_for(std::chrono::seconds(std::clamp(std::atoi(delay), 0, 3600)));
            // Windows may say no at first, or have no sound device yet: again every 10 seconds.
            for (bool told = false;; told = true)
            {
                InitAudioDevice();
                std::unique_lock<std::mutex> hold(device().lock);
                if (IsAudioDeviceReady() || device().closing)
                    break;
                if (!told)
                    std::fprintf(stderr, "[audio] no sound yet: Windows did not open the sound device. Trying again every 10 seconds\n");
                if (device().changed.wait_for(hold, std::chrono::seconds(10), [] { return device().closing; }))
                    break;
            }
            const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
            const bool works = IsAudioDeviceReady();
            if (works && seconds > 2.0)
                std::fprintf(stderr, "[audio] the sound came after %.0f seconds, Windows took that long\n", seconds);
            set(works ? State::Ready : State::Closed); })
            .detach();
    }

    bool ready() { return device().state.load(std::memory_order_acquire) == State::Ready; }

    void close()
    {
        {
            std::unique_lock<std::mutex> hold(device().lock);
            device().closing = true;
            device().changed.notify_all();
            if (!device().changed.wait_for(hold, std::chrono::seconds(1), [] { return device().state.load() != State::Opening; }))
                return; // still stuck: it ends with the program
        }
        if (!ready())
            return;
        CloseAudioDevice();
        set(State::Closed);
    }
#endif
}

struct Spu2AudioOutput::Impl
{
    Spu2FrameRing ring{kRingFrames, kPrebufferFrames, kMaxLatencyFrames, kTargetLatencyFrames};
    bool started = false;
    bool unavailable = false;
    int speedVps = ps2_speed::kNormal;
    uint64_t rateFrames = 0u;
    std::chrono::steady_clock::time_point rateSince{};

    // Playback follows the game's speed. A PC too slow for the chosen VPS makes less sound than that, so
    // away from 60 the speed is what really arrives, measured every quarter second.
    void followSpeed(size_t frames)
    {
        constexpr double kFastest = 4.0;
        const int vps = ps2_speed::vps();
        const auto now = std::chrono::steady_clock::now();
        const double wanted = static_cast<double>(vps) / ps2_speed::kNormal;
        if (vps != speedVps)
        {
            speedVps = vps;
            rateFrames = 0u;
            rateSince = now;
            ring.setSpeed(std::min(wanted, kFastest));
            return;
        }
        if (vps == ps2_speed::kNormal)
            return;
        rateFrames += frames;
        const double seconds = std::chrono::duration<double>(now - rateSince).count();
        if (seconds < 0.25)
            return;
        const double arriving = static_cast<double>(rateFrames) / seconds / kSpu2SampleRate;
        if (arriving < wanted * 0.95)
            ring.setSpeed(std::clamp(arriving, 0.1, kFastest));
        else
            ring.setSpeed(std::min(wanted, kFastest));
        rateFrames = 0u;
        rateSince = now;
    }
#if !defined(PLATFORM_VITA)
    AudioStream stream{};
#endif

    void start()
    {
#if defined(PLATFORM_VITA)
        unavailable = true;
#else
        // Until the device is there, audio is dropped, like on a muted TV.
        if (!ps2_audio_device::ready())
            return;
        stream = LoadAudioStream(kSpu2SampleRate, 16u, 2u);
        if (!IsAudioStreamValid(stream))
        {
            unavailable = true;
            return;
        }
        g_activeRing.store(&ring, std::memory_order_release);
        SetAudioStreamCallback(stream, &fillHostAudio);
        PlayAudioStream(stream);
        started = true;
#endif
    }

    ~Impl()
    {
#if !defined(PLATFORM_VITA)
        if (started)
        {
            StopAudioStream(stream);
            g_activeRing.store(nullptr, std::memory_order_release);
            UnloadAudioStream(stream);
        }
#endif
    }
};

Spu2AudioOutput::Spu2AudioOutput() : m_impl(std::make_unique<Impl>())
{
}

Spu2AudioOutput::~Spu2AudioOutput() = default;

namespace
{
    // PS2X_AUDIO_CAPTURE=<file.wav> records the SPU2 mix as the runtime produces it, independent
    // of the host device, so audio regressions can be compared offline.
    class Spu2WavCapture
    {
    public:
        Spu2WavCapture()
        {
            const char *path = std::getenv("PS2X_AUDIO_CAPTURE");
            if (!path || !*path)
                return;
            m_file = std::fopen(path, "wb");
            if (!m_file)
            {
                std::fprintf(stderr, "[audio] PS2X_AUDIO_CAPTURE: cannot open '%s' for writing\n", path);
                return;
            }
            writeHeader();
        }

        ~Spu2WavCapture()
        {
            if (m_file)
                std::fclose(m_file);
        }

        void append(const int16_t *samples, size_t frames)
        {
            if (!m_file || frames == 0u)
                return;
            std::fwrite(samples, sizeof(int16_t) * 2u, frames, m_file);
            m_dataBytes += static_cast<uint32_t>(frames * sizeof(int16_t) * 2u);
            // Keep the header valid so a killed process still leaves a playable file.
            writeHeader();
            std::fseek(m_file, 0, SEEK_END);
        }

    private:
        static void put32(uint8_t *p, uint32_t v)
        {
            p[0] = static_cast<uint8_t>(v);
            p[1] = static_cast<uint8_t>(v >> 8u);
            p[2] = static_cast<uint8_t>(v >> 16u);
            p[3] = static_cast<uint8_t>(v >> 24u);
        }

        void writeHeader()
        {
            uint8_t h[44] = {'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ',
                             16, 0, 0, 0, 1, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 0, 16, 0,
                             'd', 'a', 't', 'a', 0, 0, 0, 0};
            put32(h + 4, 36u + m_dataBytes);
            put32(h + 24, kSpu2SampleRate);
            put32(h + 28, kSpu2SampleRate * 4u);
            put32(h + 40, m_dataBytes);
            std::fseek(m_file, 0, SEEK_SET);
            std::fwrite(h, 1, sizeof(h), m_file);
        }

        std::FILE *m_file = nullptr;
        uint32_t m_dataBytes = 0u;
    };
}

void Spu2AudioOutput::submit(const int16_t *samples, size_t frames)
{
    static Spu2WavCapture capture;
    capture.append(samples, frames);
    if (!m_impl->started && !m_impl->unavailable)
        m_impl->start();
    if (m_impl->started)
    {
        g_pushedFrames.fetch_add(frames, std::memory_order_relaxed);
        m_impl->followSpeed(frames);
        m_impl->ring.push(samples, frames);
    }
}
