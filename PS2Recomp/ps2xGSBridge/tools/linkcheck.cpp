#include "ps2x_gsbridge.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
// Argument: 0 Vulkan (default), 1 Direct3D 11, 2 Direct3D 12.
int main(int argc, char **argv)
{
    std::string err;
    const auto renderer = static_cast<ps2x_gsbridge::Renderer>(argc > 1 ? std::atoi(argv[1]) : 0);
    std::printf("renderer=%s\n", ps2x_gsbridge::RendererName(renderer));
    const bool ok = ps2x_gsbridge::Open(renderer, &err);
    std::printf("open=%d %s\n", ok ? 1 : 0, err.c_str());
    if (!ok)
        return 1;
    // SMODE2 interlaced, DISPLAY1 640x448, PMODE enables circuit 1.
    uint64_t regs[ps2x_gsbridge::kDisplayRegCount] = {};
    regs[0] = 0x0001;                                                // PMODE EN1
    regs[2] = 0x0001;                                                // SMODE2 INT
    regs[7] = (10ull << 9);                                          // DISPFB1 FBW=10
    regs[8] = (447ull << 44) | (2559ull << 32) | (3ull << 23) | (50ull << 12) | 636; // DISPLAY1
    // One full-screen red sprite into frame buffer 0 (A+D packet, PATH3).
    const uint64_t ad[][2] = {
        {(10ull << 16), 0x4C},                                   // FRAME_1: FBP 0, FBW 10, PSMCT32
        {(447ull << 48) | (639ull << 16), 0x40},                // SCISSOR_1
        {0, 0x18},                                              // XYOFFSET_1
        {0, 0x47},                                              // TEST_1
        {6, 0x00},                                              // PRIM: sprite
        {0x800000FFull, 0x01},                                  // RGBAQ: red
        {0, 0x05},                                              // XYZ2 (0,0)
        {(448ull * 16 << 16) | (640ull * 16), 0x05},            // XYZ2 (640,448)
    };
    std::vector<uint64_t> pkt;
    pkt.push_back((1ull << 15) | 8ull | (1ull << 60));          // NLOOP 8, EOP, NREG 1
    pkt.push_back(0xE);                                         // REGS: A+D
    for (auto &r : ad) { pkt.push_back(r[0]); pkt.push_back(r[1]); }
    ps2x_gsbridge::Transfer(3, reinterpret_cast<const uint8_t *>(pkt.data()), static_cast<uint32_t>(pkt.size() * 8));
    for (int f = 0; f < 3; f++)
        ps2x_gsbridge::VSync(regs, f & 1);
    std::vector<uint8_t> px; uint32_t w = 0, h = 0; uint64_t serial = 0;
    const bool got = ps2x_gsbridge::TakeFrame(px, w, h, serial);
    std::printf("frame=%d %ux%u serial=%llu\n", got ? 1 : 0, w, h, (unsigned long long)serial);
    size_t red = 0, any = 0;
    for (size_t i = 0; i + 3 < px.size(); i += 4) { red += (px[i] > 200 && px[i + 1] < 50); any += (px[i] | px[i + 1] | px[i + 2]) != 0; }
    std::printf("red pixels=%zu non-black=%zu of %zu\n", red, any, px.size() / 4);
    if (!px.empty())
        std::printf("centre pixel rgba=%u,%u,%u,%u\n", px[(h / 2 * w + w / 2) * 4], px[(h / 2 * w + w / 2) * 4 + 1], px[(h / 2 * w + w / 2) * 4 + 2], px[(h / 2 * w + w / 2) * 4 + 3]);
    ps2x_gsbridge::Close();
    return 0;
}
