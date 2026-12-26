#ifndef PS2_SPEED_H
#define PS2_SPEED_H

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>

// How fast the game runs (VPS), set in the F2 menu.
namespace ps2_speed
{
    constexpr int kNormal = 60; // the PS2's own speed
    constexpr int kMinVps = 10;
    constexpr int kMax = 1000000; // only so that the sums below work: no PC gets there

    inline std::atomic<int> s_vps{kNormal};

    // Vblanks per second the game is held to; 60 is full speed.
    inline int vps() { return s_vps.load(std::memory_order_relaxed); }
    inline void setVps(int value) { s_vps.store(std::clamp(value, kMinVps, kMax), std::memory_order_relaxed); }

    // Real time for something that takes `normal` at 60 VPS.
    inline std::chrono::nanoseconds hostTime(std::chrono::nanoseconds normal)
    {
        const int now = vps();
        return now == kNormal ? normal : std::chrono::nanoseconds(normal.count() / now * kNormal);
    }

    // Refreshes per second for the window: enough for every picture, and never below 60 so that the menus and the
    // controllers stay quick.
    inline int windowRate() { return std::clamp(vps(), kNormal, 240); }
}

#endif
