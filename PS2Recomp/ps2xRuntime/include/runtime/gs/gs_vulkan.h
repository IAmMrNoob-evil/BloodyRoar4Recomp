#pragma once

// Drawing through PCSX2's GS on the graphics card (ps2xGSBridge). While it is active the
// runtime's own GS front end keeps parsing the GIF stream (SIGNAL, FINISH, transfers) but
// draws nothing; every packet is also handed to PCSX2's GS, and the window shows its picture.
// Only included from .cpp files.

#include "runtime/gs/gs_backend.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

struct GSRegisters;
class GS;

namespace ps2x_vk
{
    // Renderers, in the F2 menu's order. All but kCpu draw through PCSX2's GS:
    // kSoftware on the processor, the others on the graphics card.
    constexpr int kCpu = 0;
    constexpr int kVulkan = 1;
    constexpr int kD3D11 = 2;
    constexpr int kD3D12 = 3;
    constexpr int kSoftware = 4;
    constexpr int kDefault = kSoftware; // when none was chosen yet, and what "Reset to default" switches to
    const char *rendererName(int renderer);

    // Reads "renderer=" from the settings file the F2 menu writes.
    int settingRenderer();

    // Switches drawing to the given renderer at once, handing the PS2's video memory and drawing
    // registers over. Safe while the game runs. On failure the CPU renderer is used and error says why.
    bool switchTo(GS &gs, const GSRegisters *displayRegs, int renderer, std::string *error);
    // How big the game is drawn, see ps2x_gsbridge::SetOutput. Any thread; costs nothing when it is what it was.
    void setOutput(float scale, uint32_t halvings, uint32_t showHeight);

    // True while a graphics-card renderer draws; activeRenderer says which.
    bool active();
    int activeRenderer();

    // The runtime's GS reports every register write so the other renderer can be set up the same.
    void noteRegister(uint8_t reg, uint64_t value);
    // The last value written to a GS register through A+D or a register write (0 if never written).
    uint64_t lastRegister(uint8_t reg);

    // The GIF path the next packets come from (1, 2 or 3), set by the arbiter.
    void setCurrentPath(int path);

    void forwardPacket(const uint8_t *data, uint32_t sizeBytes);
    void forwardRegister(uint8_t reg, uint64_t value);
    void forwardImage(uint64_t bitbltbuf, uint64_t trxpos, uint64_t trxreg, uint64_t trxdir,
                      const uint8_t *data, uint32_t sizeBytes);

    // Main (window) thread, OpenGL context current: copies the newest frame shared by Vulkan into the RGBA8 texture
    // that texture(width, height) gives, which has to be at least that big. False when frames are not shared; then
    // takeFrame gives them instead. width/height: the size of the shown frame, 0 before the first one.
    bool presentShared(const std::function<unsigned int(uint32_t, uint32_t)> &texture, uint32_t &width, uint32_t &height);
    // The window made itself a new texture for the frames.
    void newWindowTexture();

    // Shows a hidden window minimized, without activating it (Windows; elsewhere does nothing).
    void showMinimizedWithoutFocus(void *nativeWindow);
    void showMaximized(void *nativeWindow);

    // Speed log (PS2X_PERF_LOG=1): one summary of where the time went, per report period.
    bool perfLogEnabled();
    void noteParseTime(uint64_t nanoseconds);
    void reportPerf(double elapsedSeconds);

    // The newest picture and its frame number; rgba only changes when serial was not that number already.
    bool takeFrame(std::vector<uint8_t> &rgba, uint32_t &width, uint32_t &height, uint64_t &serial);
}
