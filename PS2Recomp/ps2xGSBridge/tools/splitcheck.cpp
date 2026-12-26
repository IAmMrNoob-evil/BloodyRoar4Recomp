// Sends one drawing command cut into two pieces at every place, as a DMA transfer can do, and one in single
// quadwords. PCSX2's reader has to be given whole loops: on a cut inside one it runs past the end of the data.
// Argument: 0 Vulkan (default), 1 Direct3D 11, 2 Direct3D 12. Prints "all right" at the end.
#include "ps2x_gsbridge.h"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    using Words = std::vector<uint64_t>;

    // A copy of its own for each piece, right-sized, like the runtime's queue: nothing readable is promised after it.
    void send(int path, const Words &words, size_t from, size_t to)
    {
        if (from == to)
            return;
        const size_t bytes = (to - from) * 16;
        auto *piece = static_cast<uint8_t *>(std::malloc(bytes));
        std::memcpy(piece, words.data() + from * 2, bytes);
        ps2x_gsbridge::Transfer(path, piece, static_cast<uint32_t>(bytes));
        std::free(piece);
    }
}

int main(int argc, char **argv)
{
    std::string error;
    if (!ps2x_gsbridge::Open(static_cast<ps2x_gsbridge::Renderer>(argc > 1 ? std::atoi(argv[1]) : 0), &error))
    {
        std::printf("no renderer: %s\n", error.c_str());
        return 1;
    }
    // PRIM, RGBAQ, XYZ2 three times (packed), then two registers by address.
    Words mixed{(1ull << 60) * 3 | 3ull, 0x510};
    for (int i = 0; i < 3; ++i)
        for (const uint64_t word : {uint64_t{6}, uint64_t{0}, uint64_t{255}, uint64_t{128}, uint64_t{0}, uint64_t{0}})
            mixed.push_back(word);
    for (const uint64_t word : {(1ull << 60) | (1ull << 15) | 2ull, uint64_t{0xE}, uint64_t{0}, uint64_t{0x47}, uint64_t{6}, uint64_t{0}})
        mixed.push_back(word);
    const size_t size = mixed.size() / 2;

    // A red sprite over a black one: whatever the cut, the memory has to be the same afterwards.
    const Words black{(1ull << 60) | (1ull << 15) | 8ull, 0xE, 10ull << 16, 0x4C, (63ull << 48) | (63ull << 16), 0x40, 0, 0x18, 0, 0x47,
                      6, 0x00, 0x80000000ull, 0x01, 0, 0x05, (64ull * 16 << 16) | (64ull * 16), 0x05};
    const Words red{(4ull << 60) | (1ull << 15) | 1ull, 0x5510, 6, 0, 255, 0, 0, 0, (64ull * 16) | ((64ull * 16) << 32), 0};
    const auto drawn = [&](int path, size_t cut)
    {
        std::vector<uint8_t> memory(4u << 20);
        send(1, black, 0, black.size() / 2);
        send(path, red, 0, cut), send(path, red, cut, red.size() / 2);
        ps2x_gsbridge::SaveLocalMemory(memory.data(), static_cast<uint32_t>(memory.size()));
        return memory;
    };
    // A command that says it has 100 loops but ends after 2: the next whole one has to draw all the same.
    const Words damaged{(3ull << 60) | 100ull, 0x510, 6, 0, 0, 0, 0, 0, 6, 0};
    const auto drawnAfterDamage = [&](int path)
    {
        send(path, damaged, 0, damaged.size() / 2);
        return drawn(path, 0);
    };
    const std::vector<uint8_t> whole = drawn(1, 0);
    uint32_t pixel = 0;
    std::memcpy(&pixel, whole.data(), 4);
    std::printf("whole: first pixel %08x\n", pixel);
    bool same = (pixel & 0xFFFFFF) == 255;
    for (const int path : {2, 3})
        if (drawnAfterDamage(path) != whole)
        {
            std::printf("path %d does not get over a damaged command\n", path);
            same = false;
        }
    for (const int path : {2, 3})
        for (size_t cut = 0; cut <= red.size() / 2; ++cut)
            if (drawn(path, cut) != whole)
            {
                std::printf("path %d cut at %zu draws something else\n", path, cut);
                same = false;
            }
    for (const int path : {2, 3})
    {
        for (size_t cut = 0; cut <= size; ++cut)
        {
            std::printf("path %d cut at %zu of %zu\n", path, cut, size);
            std::fflush(stdout);
            send(path, mixed, 0, cut), send(path, mixed, cut, size);
        }
        std::printf("path %d in single quadwords\n", path);
        std::fflush(stdout);
        for (size_t at = 0; at < size; ++at)
            send(path, mixed, at, at + 1);
    }
    ps2x_gsbridge::Close();
    std::printf(same ? "all right\n" : "FAILED\n");
    return same ? 0 : 1;
}
