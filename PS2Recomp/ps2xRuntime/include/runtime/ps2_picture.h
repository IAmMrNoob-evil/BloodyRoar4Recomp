#ifndef PS2_PICTURE_H
#define PS2_PICTURE_H

#include <algorithm>
#include <atomic>

// How big the game is drawn and which shape its picture has. The F2 menu sets both.
namespace ps2_picture
{
    constexpr int kWidth = 640, kHeight = 448; // the PS2's own picture
    constexpr int kMost = 8;                   // times as wide and high at most; 5120 x 3584

    inline std::atomic<int> s_resolution{1};
    inline std::atomic<bool> s_widescreen{false};

    // Times as wide and high as the PS2 draws. For the renderers on the graphics card.
    inline int resolution() { return s_resolution.load(std::memory_order_relaxed); }
    inline void setResolution(int times) { s_resolution.store(std::clamp(times, 1, kMost), std::memory_order_relaxed); }

    // 16:9: the camera sees more to the left and right, and the picture is shown that wide.
    inline bool widescreen() { return s_widescreen.load(std::memory_order_relaxed); }
    inline void setWidescreen(bool on) { s_widescreen.store(on, std::memory_order_relaxed); }
}

#endif
