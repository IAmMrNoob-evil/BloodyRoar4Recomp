/* Freecam: fly the camera around in a fight. F7, or L3 and R3 together, switches it on and off.
 * While it is on, the buttons of player 1 move the camera and not the fighter:
 *   directions: forward, back, left, right    R1 up, L1 down    R2 fast, L2 slow
 *   look around: right stick, I J K L, or the mouse with its right button held
 * Build: drop this folder onto BuildMod.cmd. */
#include "br4.h"

#include <cmath>
#include <fstream>
#include <windows.h>
#pragma comment(lib, "user32.lib") /* the keyboard and the mouse */

static bool on = false, freezeFight = false, showHelp = true;
static int speed = 5;                       /* 1 to 20 */
static Position place;                      /* where the camera is */
static float turn = 0, tip = 0;             /* where it looks: around, and up or down */
static float angle = 47.5f;

static void save() { std::ofstream(global.modFolder + "freecam.txt") << speed << " " << freezeFight << " " << showHelp << "\n"; }

/* Keys of the keyboard, only while the game's window is in front. */
static bool key(int code)
{
    DWORD program = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &program);
    return program == GetCurrentProcessId() && (GetAsyncKeyState(code) & 0x8000);
}

/* A stick from -1 to 1, and 0 near its middle. */
static float stick(int value)
{
    const float part = std::clamp(value / (std::abs(value) > 128 ? 32767.0f : 128.0f), -1.0f, 1.0f);
    return std::fabs(part) < 0.2f ? 0 : part;
}

static void switchTo(bool wanted)
{
    if (wanted && !match.running)
        return;
    if (wanted)
    {
        const CameraPoint now = camera.point;
        const float x = now.target.x - now.place.x, y = now.target.y - now.place.y, z = now.target.z - now.place.z;
        place = now.place;
        turn = std::atan2(x, z), tip = std::atan2(y, std::sqrt(x * x + z * z));
        angle = now.angle;
    }
    else if (on)
        camera.release();
    if (on != wanted)
        match.players[0].input.block(wanted);
    on = wanted;
}

static void fly()
{
    const Controller &pad = controllers.players[0];
    const float step = 0.01f * static_cast<float>(speed) * (pad.held(Button::R2) ? 3.0f : 1.0f) * (pad.held(Button::L2) ? 0.3f : 1.0f);
    const float ahead = static_cast<float>(pad.held(Button::Up) - pad.held(Button::Down));
    const float side = static_cast<float>(pad.held(Button::Right) - pad.held(Button::Left));
    const float up = static_cast<float>(pad.held(Button::R1) - pad.held(Button::L1));

    float lookSide = stick(pad.rightStickX) + static_cast<float>(key('L') - key('J'));
    float lookUp = -stick(pad.rightStickY) + static_cast<float>(key('I') - key('K'));
    static POINT last{};
    POINT mouse{};
    GetCursorPos(&mouse);
    if (key(VK_RBUTTON))
        lookSide += static_cast<float>(mouse.x - last.x) * 0.12f, lookUp -= static_cast<float>(mouse.y - last.y) * 0.12f;
    last = mouse;

    turn -= lookSide * 0.03f;
    tip = std::clamp(tip + lookUp * 0.03f, -1.5f, 1.5f);

    const Position front{std::sin(turn) * std::cos(tip), std::sin(tip), std::cos(turn) * std::cos(tip)};
    const Position right{-std::cos(turn), 0, std::sin(turn)};
    place.x += (front.x * ahead + right.x * side) * step;
    place.y += (front.y * ahead + up) * step;
    place.z += (front.z * ahead + right.z * side) * step;
    camera.look({place, {place.x + front.x, place.y + front.y, place.z + front.z}, angle});
}

void start()
{
    std::ifstream(global.modFolder + "freecam.txt") >> speed >> freezeFight >> showHelp;
    speed = std::clamp(speed, 1, 20);

    events.everyFrame([] {
        static bool before = false;
        const Controller &pad = controllers.players[0];
        const bool asked = key(VK_F7) || (pad.held(Button::L3) && pad.held(Button::R3));
        if (asked && !before)
            switchTo(!on);
        before = asked;
        if (!on || !match.running)
            return;
        fly();
        if (freezeFight)
            match.speed.freeze(2);
    });
    events.matchLeft([] { on = false; });

    events.draw([] {
        if (on && showHelp)
            draw.text(20, draw.height - 40, "FREECAM   F7: back", colors.white);
    });

    events.settings([] {
        bool wanted = on;
        if (ui.checkbox("Freecam (F7, or L3 and R3 together)", wanted))
            switchTo(wanted);
        if (ui.slider("Speed", speed, 1, 20))
            save();
        if (ui.checkbox("The fighters stand still", freezeFight))
            save();
        if (ui.checkbox("Show the small text", showHelp))
            save();
        ui.text("Directions: fly. R1, L1: up, down. R2, L2: fast, slow.");
        ui.text("Look around: right stick, I J K L, or the mouse with its right button held.");
    });
}
