#ifndef PS2_GAMEPAD_H
#define PS2_GAMEPAD_H

#include <cstdint>
#include <string>

// The host controllers. The window thread keeps them up to date; any thread may read them.
// Button codes are positions: 1-17 are raylib's GamepadButton values, followed by a few only SDL3 reports.
// Controllers go to the players in the order they were connected; swapPlayers() trades them.
namespace ps2_gamepad
{
    constexpr int kPlayers = 2;

    enum ExtraButton : int
    {
        kButtonMisc = 18, // Capture, Share, mute...
        kButtonPaddle1 = 19,
        kButtonPaddle4 = 22,
        kButtonTouchpad = 23,
        kButtonEnd = 24
    };
    enum Axis : int
    {
        LeftX,
        LeftY,
        RightX,
        RightY,
        kAxisCount
    };

    void initialize();
    void update();  // once per redraw of the window
    void refresh(); // reads them in between, so that the game gets a button sooner
    void shutdown();

    bool down(int button, int player = 0);
    uint8_t stick(Axis axis, int player = 0); // as a PS2 pad reports it: 0x80 is centred

    // Window thread only.
    int pressedNow(int player = 0);   // a button that went down in the last update, or 0
    std::string name(int player = 0); // of the player's controller; empty if none
    std::string buttonName(int button, int player = 0); // as printed on that controller
    void swapPlayers();
}

#endif
