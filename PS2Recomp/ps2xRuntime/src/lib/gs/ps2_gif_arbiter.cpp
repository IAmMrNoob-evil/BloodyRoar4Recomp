#include "runtime/gs/ps2_gif_arbiter.h"
#include "runtime/gs/gs_vulkan.h"
#include "runtime/gs/ps2_gif_buffer.h"
#include <algorithm>
#include <chrono>
#include <cstring>
#include <functional>
#include <map>
#include <mutex>
#include <vector>

namespace ps2_gif_buffer
{
    namespace
    {
        thread_local const Owner *t_owner = nullptr;
        thread_local bool t_drainedAtOnce = false;
        std::mutex s_heldLock;
        std::map<const PS2Memory *, std::deque<Held>> s_held;
    }

    Scope::Scope(const Owner &owner) : m_before(t_owner) { t_owner = &owner; }
    Scope::~Scope() { t_owner = m_before; }

    Owner find(const uint8_t *data, size_t size)
    {
        if (!t_owner || !*t_owner)
            return {};
        const std::vector<uint8_t> &buffer = **t_owner;
        const std::less_equal<const uint8_t *> notAfter;
        if (notAfter(buffer.data(), data) && notAfter(data + size, buffer.data() + buffer.size()))
            return *t_owner;
        return {};
    }

    DrainedAtOnce::DrainedAtOnce(bool now) : m_before(t_drainedAtOnce) { t_drainedAtOnce = now; }
    DrainedAtOnce::~DrainedAtOnce() { t_drainedAtOnce = m_before; }
    bool drainedAtOnce() { return t_drainedAtOnce; }

    std::deque<Held> &held(const PS2Memory *memory)
    {
        std::lock_guard<std::mutex> lock(s_heldLock);
        return s_held[memory];
    }

    void forgetHeld(const PS2Memory *memory)
    {
        std::lock_guard<std::mutex> lock(s_heldLock);
        s_held.erase(memory);
    }
}

namespace
{
    // Packet copies are reused instead of allocated per packet.
    std::mutex s_poolLock;
    std::vector<std::vector<uint8_t>> s_pool;

    std::vector<uint8_t> takeBuffer()
    {
        std::lock_guard<std::mutex> lock(s_poolLock);
        if (s_pool.empty())
            return {};
        std::vector<uint8_t> buffer = std::move(s_pool.back());
        s_pool.pop_back();
        return buffer;
    }

    void processPacket(const GifArbiter::ProcessPacketFn &process, GifPathId pathId, const uint8_t *data, uint32_t sizeBytes)
    {
        ps2x_vk::setCurrentPath(static_cast<int>(pathId));
        static const bool s_timed = ps2x_vk::perfLogEnabled();
        if (s_timed && ps2x_vk::active())
        {
            const auto start = std::chrono::steady_clock::now();
            process(data, sizeBytes);
            ps2x_vk::noteParseTime(static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                                                             std::chrono::steady_clock::now() - start)
                                                             .count()));
        }
        else
        {
            process(data, sizeBytes);
        }
    }

    void recycleBuffer(std::vector<uint8_t> &buffer)
    {
        if (buffer.capacity() == 0u || buffer.capacity() > (4u << 20))
            return;
        std::lock_guard<std::mutex> lock(s_poolLock);
        if (s_pool.size() < 256u)
            s_pool.push_back(std::move(buffer));
    }
}

GifArbiter::GifArbiter(ProcessPacketFn processFn)
    : m_processFn(std::move(processFn))
{
}

bool GifArbiter::isImagePacket(const uint8_t *data, uint32_t sizeBytes)
{
    if (!data || sizeBytes < 16u)
        return false;

    uint64_t tagLo = 0;
    std::memcpy(&tagLo, data, sizeof(tagLo));
    const uint8_t flg = static_cast<uint8_t>((tagLo >> 58) & 0x3u);
    // FLG=3 ("disabled" in the GS manual) behaves exactly like IMAGE: NLOOP qwords of image data.
    return flg == 2u || flg == 3u;
}

void GifArbiter::submit(GifPathId pathId, const uint8_t *data, uint32_t sizeBytes, bool path2DirectHl)
{
    if (!data || sizeBytes < 16 || !m_processFn)
        return;

    // PATH1 and PATH2 packets are always drained as soon as they are submitted, PATH3 ones often. With nothing else
    // waiting there is nothing to order them against, so they are processed where they lie instead
    // of being copied into the queue first.
    if ((pathId != GifPathId::Path3 || ps2_gif_buffer::drainedAtOnce()) && m_queue.empty())
    {
        processPacket(m_processFn, pathId, data, sizeBytes);
        ps2x_vk::setCurrentPath(3);
        return;
    }

    GifArbiterPacket pkt;
    pkt.pathId = pathId;
    pkt.path2DirectHl = (pathId == GifPathId::Path2) && path2DirectHl;
    pkt.path3Image = (pathId == GifPathId::Path3) && isImagePacket(data, sizeBytes);
    pkt.data = takeBuffer();
    pkt.data.assign(data, data + sizeBytes);
    m_queue.push_back(std::move(pkt));
}

void GifArbiter::drain()
{
    if (!m_processFn)
        return;

    std::stable_sort(m_queue.begin(), m_queue.end(),
                     [](const GifArbiterPacket &a, const GifArbiterPacket &b)
                     {
                         // DIRECTHL cannot preempt PATH3 IMAGE transfers.
                         if (a.path2DirectHl != b.path2DirectHl || a.path3Image != b.path3Image)
                         {
                             if (a.path3Image && b.path2DirectHl)
                                 return true;
                             if (a.path2DirectHl && b.path3Image)
                                 return false;
                         }
                         return pathPriority(a.pathId) < pathPriority(b.pathId);
                     });

    for (size_t i = 0; i < m_queue.size(); ++i)
    {
        auto &pkt = m_queue[i];
        if (!pkt.data.empty())
            processPacket(m_processFn, pkt.pathId, pkt.data.data(), static_cast<uint32_t>(pkt.data.size()));
    }
    for (auto &pkt : m_queue)
        recycleBuffer(pkt.data);
    m_queue.clear();
    ps2x_vk::setCurrentPath(3);
}

uint8_t GifArbiter::pathPriority(GifPathId id)
{
    return static_cast<uint8_t>(id);
}
