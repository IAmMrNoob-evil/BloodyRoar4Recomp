// Checks the whole Vulkan picture path the game uses, in a hidden window: a red full-screen
// sprite goes through the runtime's GS to PCSX2's Vulkan renderer, is shared with OpenGL and
// copied into a window texture, which is then read back and counted. Then switches back to
// the CPU renderer, to check that does not hang. Not part of the game.
#include "raylib.h"
#include "runtime/gs/gs_frontend.h"
#include "runtime/gs/gs_vulkan.h"
#include "runtime/ps2_memory.h"
#include "ps2_runtime.h"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

// The runtime expects the game's function table; this program has no game code.
extern const uint32_t g_ps2RecompiledFunctionTableBase = 0u;
extern const uint32_t g_ps2RecompiledFunctionTableEnd = 4u;
extern const uint32_t g_ps2RecompiledFunctionTableSlotCount = 1u;
PS2Runtime::RecompiledFunction g_ps2RecompiledFunctionTable[1] = {};

int main(int argc, char **argv)
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    SetConfigFlags(FLAG_WINDOW_HIDDEN);
    SetTraceLogLevel(LOG_WARNING);
    InitWindow(64, 64, "sharecheck");
    Image blank = GenImageColor(640, 512, BLACK);
    Texture2D tex = LoadTextureFromImage(blank);
    UnloadImage(blank);

    std::vector<uint8_t> vram(4u * 1024u * 1024u, 0u);
    static GSRegisters regs;
    GS gs;
    gs.init(vram.data(), static_cast<uint32_t>(vram.size()), nullptr);
    regs.pmode = 0x0001;
    regs.smode2 = 0x0001;
    regs.dispfb1 = (10ull << 9);
    regs.display1 = (447ull << 44) | (2559ull << 32) | (3ull << 23) | (50ull << 12) | 636;

    // Arguments: the renderers to check in turn (1 Vulkan, 2 Direct3D 11, 3 Direct3D 12, 4 Software); default 1.
    // Each switch goes straight from the previous renderer, as the F2 menu does.
    std::vector<int> renderers;
    for (int i = 1; i < argc; i++)
        renderers.push_back(std::atoi(argv[i]));
    if (renderers.empty())
        renderers.push_back(ps2x_vk::kVulkan);

    const uint64_t ad[][2] = {
        {(10ull << 16), 0x4C}, {(447ull << 48) | (639ull << 16), 0x40}, {0, 0x18}, {0, 0x47},
        {6, 0x00}, {0x800000FFull, 0x01}, {0, 0x05}, {(448ull * 16 << 16) | (640ull * 16), 0x05}};
    alignas(16) uint64_t draw[2 + 16] = {(1ull << 15) | 8ull | (1ull << 60), 0xE};
    for (int i = 0; i < 8; i++)
    {
        draw[2 + i * 2] = ad[i][0];
        draw[3 + i * 2] = ad[i][1];
    }
    alignas(16) const uint64_t nop[4] = {(1ull << 15) | 1ull | (1ull << 60), 0xE, 0, 0x7F};

    std::string error;
    bool allRed = true;
    for (const int renderer : renderers)
    {
        if (!ps2x_vk::switchTo(gs, &regs, renderer, &error))
        {
            std::printf("%s=0 (%s)\n", ps2x_vk::rendererName(renderer), error.c_str());
            return 1;
        }
        std::printf("%s=1 active=%d\n", ps2x_vk::rendererName(renderer), ps2x_vk::activeRenderer());

        // Black first, so a picture left from the previous renderer does not count.
        Image black = GenImageColor(640, 512, BLACK);
        UpdateTexture(tex, black.data);
        UnloadImage(black);

        bool shared = false;
        uint32_t w = 0, h = 0;
        std::vector<uint8_t> rgba;
        uint64_t serial = 0;
        for (int frame = 0; frame < 6; frame++)
        {
            ps2x_vk::forwardPacket(reinterpret_cast<const uint8_t *>(draw), sizeof(draw));
            regs.vsyncTick.fetch_add(1);
            ps2x_vk::forwardPacket(reinterpret_cast<const uint8_t *>(nop), sizeof(nop));
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            shared = ps2x_vk::presentShared(tex.id, 640, 512, w, h);
            // Without sharing the window copies read-back frames, as UploadFrame does.
            if (!shared && ps2x_vk::takeFrame(rgba, w, h, serial) && w <= 640u && h <= 512u)
            {
                Image frameImage = GenImageColor(640, 512, BLACK);
                auto *dst = static_cast<uint8_t *>(frameImage.data);
                for (uint32_t y = 0; y < h; y++)
                    std::memcpy(dst + static_cast<size_t>(y) * 640u * 4u, rgba.data() + static_cast<size_t>(y) * w * 4u, w * 4u);
                UpdateTexture(tex, frameImage.data);
                UnloadImage(frameImage);
            }
            BeginDrawing();
            DrawTexture(tex, 0, 0, WHITE);
            EndDrawing();
        }
        ps2x_vk::reportPerf(0.6);
        std::printf("shared=%d frame=%ux%u\n", shared ? 1 : 0, w, h);

        Image img = LoadImageFromTexture(tex);
        const auto *px = static_cast<const uint8_t *>(img.data);
        uint32_t red = 0;
        for (uint32_t y = 0; y < 448; y++)
            for (uint32_t x = 0; x < 640; x++)
            {
                const uint8_t *p = px + (static_cast<size_t>(y) * img.width + x) * 4;
                if (p[0] == 255 && p[1] == 0 && p[2] == 0)
                    ++red;
            }
        std::printf("red pixels=%u of %u\n", red, 640u * 448u);
        allRed = allRed && red == 640u * 448u;
        UnloadImage(img);
    }

    const auto t0 = std::chrono::steady_clock::now();
    ps2x_vk::switchTo(gs, &regs, ps2x_vk::kCpu, &error);
    std::printf("switched back to CPU in %lld ms, vulkan active=%d\n",
                static_cast<long long>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count()),
                ps2x_vk::active() ? 1 : 0);
    // The last picture must have come along in the PS2's video memory.
    uint32_t kept = 0;
    for (size_t i = 0; i + 4 <= vram.size(); i += 4)
    {
        uint32_t pixel;
        std::memcpy(&pixel, vram.data() + i, 4);
        kept += pixel == 0x800000FFu ? 1u : 0u;
    }
    std::printf("red pixels handed over in video memory=%u of %u\n", kept, 640u * 448u);
    allRed = allRed && kept == 640u * 448u;
    UnloadTexture(tex);
    CloseWindow();
    return allRed ? 0 : 2;
}
