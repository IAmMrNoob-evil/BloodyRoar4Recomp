#ifndef PS2_WINDOW_CLOCK_H
#define PS2_WINDOW_CLOCK_H

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>

// When the window redraws: as soon as the renderer has finished a picture, so that no picture waits for the window.
// Without new pictures (loading, a renderer that does not report them) it redraws at its normal rate, for the menus.
namespace ps2_window_clock
{
    using Clock = std::chrono::steady_clock;

    constexpr int kMostRedraws = 240;                        // per second
    constexpr std::chrono::milliseconds kControlsEvery{2};   // how often the controls are read while waiting

    struct Pictures
    {
        std::mutex lock;
        std::condition_variable finished;
        uint64_t count = 0;
        Clock::time_point at{}; // when the newest one was finished
    };
    inline Pictures g_pictures;

    // Renderer's thread: a new picture can be shown.
    inline void pictureFinished()
    {
        {
            std::lock_guard<std::mutex> hold(g_pictures.lock);
            ++g_pictures.count;
            g_pictures.at = Clock::now();
        }
        g_pictures.finished.notify_one();
    }

    // Window thread only.
    struct Waiting
    {
        Clock::time_point drawn = Clock::now(); // the last redraw
        uint64_t seen = 0;                      // pictures finished until then
        bool pictures = false;                  // that redraw was for a new picture
        bool timer = false;                     // to compare with: redraw at the normal rate only, controls read once
        uint64_t shown = 0;                     // for PS2X_PERF_LOG: redraws for a new picture
        Clock::duration waited{};               //   and how long those pictures waited, together

        // The latest time for the next redraw. A picture that is a little late is waited for: redrawing just before it
        // comes would only show the old one again.
        Clock::time_point latest(int rate) const
        {
            const Clock::duration normal = std::chrono::nanoseconds(1000000000LL / std::max(rate, 1));
            return drawn + (pictures && !timer ? normal * 3 / 2 : normal);
        }

        // Returns when it is time to redraw. readControls runs every kControlsEvery until then.
        template <typename ReadControls>
        void wait(int rate, ReadControls &&readControls)
        {
            const Clock::time_point soonest = drawn + std::chrono::nanoseconds(1000000000LL / kMostRedraws);
            const Clock::time_point last = std::max(latest(rate), soonest);
            for (;;)
            {
                if (!timer)
                    readControls();
                std::unique_lock<std::mutex> hold(g_pictures.lock);
                Clock::time_point now = Clock::now();
                const bool fresh = g_pictures.count != seen;
                if ((fresh && !timer && now >= soonest) || now >= last)
                {
                    seen = g_pictures.count;
                    pictures = fresh;
                    drawn = now;
                    if (fresh)
                        ++shown, waited += now - g_pictures.at;
                    return;
                }
                const Clock::time_point next = timer ? last : std::min(now + kControlsEvery, fresh ? soonest : last);
                if (fresh || timer)
                    g_pictures.finished.wait_until(hold, next);
                else
                    g_pictures.finished.wait_until(hold, next, [this] { return g_pictures.count != seen; });
            }
        }
    };
    inline Waiting g_window;
}

#endif
