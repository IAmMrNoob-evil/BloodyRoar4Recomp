#ifndef PS2_GIF_BUFFER_H
#define PS2_GIF_BUFFER_H

// Textures reach the GS through PATH3 in big DMA chains, and a frame can hold megabytes of them. The chain is copied
// out of the game's memory once, because the game may write there again at once. From then on everybody who has to keep
// a packet for later (the list for a masked PATH3, the renderer's thread) keeps a share of that copy, not one of their own.
//
// Only included from .cpp files.

#include <cstdint>
#include <deque>
#include <memory>
#include <vector>

class PS2Memory;

namespace ps2_gif_buffer
{
    using Owner = std::shared_ptr<const std::vector<uint8_t>>;

    // While it lives, this thread hands out packets that lie in this buffer.
    class Scope
    {
    public:
        explicit Scope(const Owner &owner);
        ~Scope();
        Scope(const Scope &) = delete;
        Scope &operator=(const Scope &) = delete;

    private:
        const Owner *m_before;
    };
    // The buffer that these bytes lie in, or nothing if they are not in the one handed out: then they have to be copied.
    Owner find(const uint8_t *data, size_t size);

    // While it lives with now = true, the arbiter's queue is drained right after each packet of this thread, so a packet
    // does not have to go into it when it is empty.
    class DrainedAtOnce
    {
    public:
        explicit DrainedAtOnce(bool now);
        ~DrainedAtOnce();
        DrainedAtOnce(const DrainedAtOnce &) = delete;
        DrainedAtOnce &operator=(const DrainedAtOnce &) = delete;

    private:
        bool m_before;
    };
    bool drainedAtOnce();

    // PATH3 packets that wait until MSKPATH3 lets them through.
    struct Held
    {
        Owner owner;
        size_t offset = 0u;
        size_t size = 0u;
        const uint8_t *data() const { return owner->data() + offset; }
    };
    std::deque<Held> &held(const PS2Memory *memory);
    void forgetHeld(const PS2Memory *memory);
}

#endif
