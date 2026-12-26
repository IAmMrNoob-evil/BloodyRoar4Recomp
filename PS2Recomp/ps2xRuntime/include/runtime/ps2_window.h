#ifndef PS2_WINDOW_H
#define PS2_WINDOW_H

#include "raylib.h"
#include "runtime/gs/gs_vulkan.h"

#include <algorithm>
#include <cstdio>
#include <string>

// Where the game's window is, so that the next start opens it there again: its place and size, and whether it was
// maximized or fullscreen. Window thread only.
namespace ps2_window
{
    enum Mode : int
    {
        Windowed = 0,
        WindowedFullscreen = 1 // a window without a border that covers the screen
    };

    // No real (exclusive) fullscreen: right after switching to it, Windows itself crashed (2026-12-26, blue screen 0xD1 in
    // dxgmms2.sys, its graphics memory manager, on an AMD Radeon).

    struct Place
    {
        int x = 0, y = 0, width = 0, height = 0; // when neither maximized nor fullscreen; width 0 = not known
        bool maximized = false;                  // stays set in fullscreen, for leaving it
        int mode = Windowed;
        int screenX = 0, screenY = 0; // a point on the screen (monitor) it is on
        bool operator==(const Place &) const = default;
    };

    inline bool g_keptSize = false; // this run opened with the size of the last one

    inline Place &place()
    {
        static Place now;
        return now;
    }

    inline std::string write(const Place &p)
    {
        char text[128];
        std::snprintf(text, sizeof text, "%d,%d,%d,%d,%d,%d,%d,%d", p.x, p.y, p.width, p.height, p.maximized ? 1 : 0, p.mode, p.screenX, p.screenY);
        return text;
    }

    inline bool read(const std::string &text, Place &p)
    {
        Place in;
        int maximized = 0;
        if (std::sscanf(text.c_str(), "%d,%d,%d,%d,%d,%d,%d,%d", &in.x, &in.y, &in.width, &in.height, &maximized, &in.mode, &in.screenX, &in.screenY) != 8 ||
            in.width < 0 || in.height < 0 || in.mode < Windowed || in.mode > WindowedFullscreen)
            return false;
        in.maximized = maximized != 0;
        p = in;
        return true;
    }

    inline int monitorAt(int x, int y)
    {
        for (int m = 0; m < GetMonitorCount(); ++m)
        {
            const Vector2 at = GetMonitorPosition(m);
            if (x >= at.x && y >= at.y && x < at.x + GetMonitorWidth(m) && y < at.y + GetMonitorHeight(m))
                return m;
        }
        return -1;
    }

    constexpr int kWidth = 640, kHeight = 448; // the default size
    constexpr int kLeastWidth = 160, kLeastHeight = 112;

    inline void middleOf(int monitor, int width, int height)
    {
        const Vector2 at = GetMonitorPosition(monitor);
        SetWindowSize(width, height);
        SetWindowPosition(static_cast<int>(at.x) + (GetMonitorWidth(monitor) - width) / 2,
                          static_cast<int>(at.y) + std::max(40, (GetMonitorHeight(monitor) - height) / 2)); // 40: the title bar stays visible
    }

    // Whether the screens there are now have room for this size; a window may lie over two of them.
    inline bool sizeFits(const Place &p)
    {
        float left = 0, top = 0, right = 0, bottom = 0;
        for (int m = 0; m < GetMonitorCount(); ++m)
        {
            const Vector2 at = GetMonitorPosition(m);
            left = std::min(left, at.x), top = std::min(top, at.y);
            right = std::max(right, at.x + GetMonitorWidth(m)), bottom = std::max(bottom, at.y + GetMonitorHeight(m));
        }
        return p.width >= kLeastWidth && p.height >= kLeastHeight && p.width <= right - left && p.height <= bottom - top;
    }

    // The window at its normal place and size on this monitor. What is not valid there becomes the default: the
    // default size, the middle of the screen. False when the size was not valid.
    inline bool putOn(int monitor, const Place &p)
    {
        const bool fits = sizeFits(p);
        const int width = fits ? p.width : kWidth, height = fits ? p.height : kHeight;
        if (monitorAt(p.x + width / 2, p.y) != monitor)
            middleOf(monitor, width, height);
        else
        {
            SetWindowSize(width, height);
            SetWindowPosition(p.x, p.y);
        }
        return fits;
    }

    inline int mode()
    {
        return IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE) ? WindowedFullscreen : Windowed;
    }

    // Every frame: remembers where the window is now. Its normal place counts once it stayed the same for some frames
    // (or with now): while a window is being maximized it has moved already but does not say so yet.
    inline void follow(bool now)
    {
        if (IsWindowMinimized() || IsWindowHidden())
            return;
        Place &p = place();
        const Vector2 at = GetWindowPosition();
        const int x = static_cast<int>(at.x), y = static_cast<int>(at.y);
        const int middleX = x + GetScreenWidth() / 2, middleY = y + GetScreenHeight() / 2;
        if (monitorAt(middleX, middleY) >= 0) // not while it is being minimized
            p.screenX = middleX, p.screenY = middleY;
        p.mode = mode();
        if (p.mode != Windowed)
            return;
        p.maximized = IsWindowMaximized();
        static Place seen;
        static int same = 0;
        const Place here{x, y, GetScreenWidth(), GetScreenHeight()};
        same = here == seen ? same + 1 : 0;
        seen = here;
        if (!p.maximized && (now || same >= 10))
            p.x = x, p.y = y, p.width = here.width, p.height = here.height;
    }

    inline void setMode(int wanted)
    {
        const int now = mode();
        if (wanted == now || IsWindowMinimized())
            return;
        const int monitor = GetCurrentMonitor();
        if (now != Windowed)
        {
            ToggleBorderlessWindowed();
            if (place().width > 0)
                putOn(monitor, place());
            if (wanted == Windowed && place().maximized)
                MaximizeWindow();
        }
        else if (IsWindowMaximized())
        {
            RestoreWindow();
            if (GetCurrentMonitor() != monitor)
                middleOf(monitor, GetScreenWidth(), GetScreenHeight());
        }
        if (wanted == WindowedFullscreen)
        {
            ToggleBorderlessWindowed();
            ClearWindowState(FLAG_WINDOW_TOPMOST); // raylib keeps it above everything, also after Alt+Tab
        }
        place().mode = wanted;
    }

    // At the start: puts the window where place() says. A screen that is gone means the one it is on now.
    // True when it has the size it was closed with.
    inline bool restore()
    {
        const Place p = place();
        if (p.width <= 0)
            return false;
        int monitor = p.maximized || p.mode != Windowed ? monitorAt(p.screenX, p.screenY) : monitorAt(p.x + p.width / 2, p.y);
        if (monitor < 0)
            monitor = GetCurrentMonitor();
        const bool kept = putOn(monitor, p);
        place() = Place{};
        const Vector2 at = GetWindowPosition();
        place().x = static_cast<int>(at.x), place().y = static_cast<int>(at.y);
        place().width = GetScreenWidth(), place().height = GetScreenHeight();
        place().maximized = p.maximized;
        if (p.mode != Windowed)
            setMode(p.mode);
        else if (p.maximized)
            ps2x_vk::showMaximized(GetWindowHandle()); // GLFW forgets the normal size when it does this to a hidden window
        return kept;
    }

    // A size typed into the menu.
    inline void resize(int width, int height)
    {
        place().maximized = false;
        setMode(Windowed);
        if (IsWindowMaximized())
            RestoreWindow();
        const int monitor = GetCurrentMonitor();
        width = std::clamp(width, kLeastWidth, std::max(kLeastWidth, GetMonitorWidth(monitor)));
        height = std::clamp(height, kLeastHeight, std::max(kLeastHeight, GetMonitorHeight(monitor)));
        const Vector2 at = GetWindowPosition(), screen = GetMonitorPosition(monitor);
        if (at.x + width > screen.x + GetMonitorWidth(monitor) || at.y + height > screen.y + GetMonitorHeight(monitor))
            middleOf(monitor, width, height);
        else
            SetWindowSize(width, height);
    }
}

#endif
