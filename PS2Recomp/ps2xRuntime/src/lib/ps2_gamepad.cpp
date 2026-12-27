#include "runtime/ps2_gamepad.h"
#include "ps2_host_backend.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <iostream>
#include <utility>
#include <vector>

#if defined(PS2X_HAS_SDL3)
#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#endif

namespace
{
    using ps2_gamepad::kPlayers;

    struct PlayerState
    {
        std::atomic<uint32_t> buttons{0u}; // bit n: button code n is down
        std::array<std::atomic<uint8_t>, ps2_gamepad::kAxisCount> sticks{{0x80, 0x80, 0x80, 0x80}};
        uint32_t wentDown = 0u; // since the last update()
        uint32_t pressed = 0u;
    };
    std::array<PlayerState, kPlayers> g_players;

    int playerIndex(int player) { return player >= 0 && player < kPlayers ? player : 0; }

    void publish(int player, uint32_t buttons, const std::array<float, ps2_gamepad::kAxisCount> &sticks, bool sameController)
    {
        PlayerState &state = g_players[player];
        // Buttons already held on a controller that was just picked up still count as pressed.
        state.wentDown |= buttons & ~(sameController ? state.buttons.load(std::memory_order_relaxed) : 0u);
        state.buttons.store(buttons, std::memory_order_relaxed);
        for (size_t i = 0; i < sticks.size(); ++i)
            state.sticks[i].store(static_cast<uint8_t>(128.0f + std::clamp(sticks[i], -1.0f, 1.0f) * 127.0f), std::memory_order_relaxed);
    }

#if defined(PS2X_HAS_SDL3)
    std::vector<SDL_Gamepad *> g_open;               // in the order they were connected
    std::array<SDL_Gamepad *, kPlayers> g_assigned{}; // each player's controller
    bool g_started = false;

    struct ButtonMap
    {
        SDL_GamepadButton sdl;
        int code;
    };
    constexpr ButtonMap kButtons[] = {
        {SDL_GAMEPAD_BUTTON_DPAD_UP, GAMEPAD_BUTTON_LEFT_FACE_UP},
        {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, GAMEPAD_BUTTON_LEFT_FACE_RIGHT},
        {SDL_GAMEPAD_BUTTON_DPAD_DOWN, GAMEPAD_BUTTON_LEFT_FACE_DOWN},
        {SDL_GAMEPAD_BUTTON_DPAD_LEFT, GAMEPAD_BUTTON_LEFT_FACE_LEFT},
        {SDL_GAMEPAD_BUTTON_NORTH, GAMEPAD_BUTTON_RIGHT_FACE_UP},
        {SDL_GAMEPAD_BUTTON_EAST, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT},
        {SDL_GAMEPAD_BUTTON_SOUTH, GAMEPAD_BUTTON_RIGHT_FACE_DOWN},
        {SDL_GAMEPAD_BUTTON_WEST, GAMEPAD_BUTTON_RIGHT_FACE_LEFT},
        {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, GAMEPAD_BUTTON_LEFT_TRIGGER_1},
        {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, GAMEPAD_BUTTON_RIGHT_TRIGGER_1},
        {SDL_GAMEPAD_BUTTON_BACK, GAMEPAD_BUTTON_MIDDLE_LEFT},
        {SDL_GAMEPAD_BUTTON_GUIDE, GAMEPAD_BUTTON_MIDDLE},
        {SDL_GAMEPAD_BUTTON_START, GAMEPAD_BUTTON_MIDDLE_RIGHT},
        {SDL_GAMEPAD_BUTTON_LEFT_STICK, GAMEPAD_BUTTON_LEFT_THUMB},
        {SDL_GAMEPAD_BUTTON_RIGHT_STICK, GAMEPAD_BUTTON_RIGHT_THUMB},
        {SDL_GAMEPAD_BUTTON_MISC1, ps2_gamepad::kButtonMisc},
        {SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1, ps2_gamepad::kButtonPaddle1},
        {SDL_GAMEPAD_BUTTON_LEFT_PADDLE1, ps2_gamepad::kButtonPaddle1 + 1},
        {SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2, ps2_gamepad::kButtonPaddle1 + 2},
        {SDL_GAMEPAD_BUTTON_LEFT_PADDLE2, ps2_gamepad::kButtonPaddle4},
        {SDL_GAMEPAD_BUTTON_TOUCHPAD, ps2_gamepad::kButtonTouchpad},
    };

    uint32_t readButtons(SDL_Gamepad *pad)
    {
        constexpr Sint16 kTriggerDown = 8000; // of 32767
        uint32_t down = 0u;
        for (const ButtonMap &button : kButtons)
            if (SDL_GetGamepadButton(pad, button.sdl))
                down |= 1u << button.code;
        if (SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > kTriggerDown)
            down |= 1u << GAMEPAD_BUTTON_LEFT_TRIGGER_2;
        if (SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > kTriggerDown)
            down |= 1u << GAMEPAD_BUTTON_RIGHT_TRIGGER_2;
        return down;
    }

    enum class Style
    {
        Generic,
        Xbox,
        PlayStation,
        Nintendo
    };

    Style padStyle(SDL_Gamepad *pad)
    {
        switch (pad ? SDL_GetGamepadType(pad) : SDL_GAMEPAD_TYPE_UNKNOWN)
        {
        case SDL_GAMEPAD_TYPE_XBOX360:
        case SDL_GAMEPAD_TYPE_XBOXONE:
            return Style::Xbox;
        case SDL_GAMEPAD_TYPE_PS3:
        case SDL_GAMEPAD_TYPE_PS4:
        case SDL_GAMEPAD_TYPE_PS5:
            return Style::PlayStation;
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO:
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
            return Style::Nintendo;
        default:
            return Style::Generic;
        }
    }

    const char *faceLabel(SDL_Gamepad *pad, int code)
    {
        if (!pad)
            return nullptr;
        for (const ButtonMap &button : kButtons)
        {
            if (button.code != code)
                continue;
            switch (SDL_GetGamepadButtonLabel(pad, button.sdl))
            {
            case SDL_GAMEPAD_BUTTON_LABEL_A: return "A";
            case SDL_GAMEPAD_BUTTON_LABEL_B: return "B";
            case SDL_GAMEPAD_BUTTON_LABEL_X: return "X";
            case SDL_GAMEPAD_BUTTON_LABEL_Y: return "Y";
            case SDL_GAMEPAD_BUTTON_LABEL_CROSS: return "Cross";
            case SDL_GAMEPAD_BUTTON_LABEL_CIRCLE: return "Circle";
            case SDL_GAMEPAD_BUTTON_LABEL_SQUARE: return "Square";
            case SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE: return "Triangle";
            default: return nullptr;
            }
        }
        return nullptr;
    }
#endif
}

void ps2_gamepad::update()
{
    refresh();
    for (PlayerState &state : g_players)
        state.pressed = std::exchange(state.wentDown, 0u);
}

#if defined(PS2X_HAS_SDL3)
void ps2_gamepad::initialize()
{
    SDL_SetMainReady();
    // SDL has no window here to hear about devices through, so it watches for them on its own thread.
    SDL_SetHint(SDL_HINT_JOYSTICK_THREAD, "1");
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    g_started = SDL_Init(SDL_INIT_GAMEPAD);
    if (!g_started)
        std::cerr << "[gamepad] SDL3 could not start: " << SDL_GetError() << std::endl;
}

void ps2_gamepad::refresh()
{
    if (!g_started)
        return;

    const std::array<SDL_Gamepad *, kPlayers> previous = g_assigned;
    SDL_Event event;
    while (SDL_PollEvent(&event))
    {
        if (event.type == SDL_EVENT_GAMEPAD_ADDED)
        {
            if (SDL_GetGamepadFromID(event.gdevice.which))
                continue;
            if (SDL_Gamepad *pad = SDL_OpenGamepad(event.gdevice.which))
            {
                g_open.push_back(pad);
                const char *padName = SDL_GetGamepadName(pad);
                std::cerr << "[gamepad] connected: " << (padName ? padName : "unnamed") << std::endl;
            }
            else
            {
                std::cerr << "[gamepad] could not open a controller: " << SDL_GetError() << std::endl;
            }
        }
        else if (event.type == SDL_EVENT_GAMEPAD_REMOVED)
        {
            SDL_Gamepad *pad = SDL_GetGamepadFromID(event.gdevice.which);
            const auto it = std::find(g_open.begin(), g_open.end(), pad);
            if (!pad || it == g_open.end())
                continue;
            g_open.erase(it);
            for (SDL_Gamepad *&assigned : g_assigned)
                if (assigned == pad)
                    assigned = nullptr;
            SDL_CloseGamepad(pad);
            std::cerr << "[gamepad] disconnected" << std::endl;
        }
    }

    // A player without a controller gets the first connected one nobody has.
    for (SDL_Gamepad *&assigned : g_assigned)
    {
        if (assigned)
            continue;
        for (SDL_Gamepad *pad : g_open)
        {
            if (std::find(g_assigned.begin(), g_assigned.end(), pad) == g_assigned.end())
            {
                assigned = pad;
                break;
            }
        }
    }

    for (int player = 0; player < kPlayers; ++player)
    {
        SDL_Gamepad *const pad = g_assigned[player];
        std::array<float, kAxisCount> sticks{};
        uint32_t buttons = 0u;
        if (pad)
        {
            buttons = readButtons(pad);
            const auto axis = [pad](SDL_GamepadAxis which)
            { return static_cast<float>(SDL_GetGamepadAxis(pad, which)) / 32767.0f; };
            sticks = {axis(SDL_GAMEPAD_AXIS_LEFTX), axis(SDL_GAMEPAD_AXIS_LEFTY),
                      axis(SDL_GAMEPAD_AXIS_RIGHTX), axis(SDL_GAMEPAD_AXIS_RIGHTY)};
        }
        publish(player, buttons, sticks, pad == previous[player]);
    }
}

void ps2_gamepad::shutdown()
{
    for (SDL_Gamepad *pad : g_open)
        SDL_CloseGamepad(pad);
    g_open.clear();
    g_assigned = {};
    if (g_started)
        SDL_Quit();
    g_started = false;
}

std::string ps2_gamepad::name(int player)
{
    SDL_Gamepad *const pad = g_assigned[playerIndex(player)];
    const char *padName = pad ? SDL_GetGamepadName(pad) : nullptr;
    return padName ? padName : (pad ? "Controller" : "");
}

void ps2_gamepad::swapPlayers()
{
    std::swap(g_assigned[0], g_assigned[1]);
}
#else
void ps2_gamepad::initialize() {}
void ps2_gamepad::shutdown() {}

namespace
{
    bool g_swapped = false;

    // The player's controller: the first or second one connected.
    int connectedGamepad(int player)
    {
        int wanted = g_swapped ? 1 - player : player;
        for (int i = 0; i < 4; ++i)
            if (IsGamepadAvailable(i) && wanted-- == 0)
                return i;
        return -1;
    }
}

void ps2_gamepad::refresh()
{
    for (int player = 0; player < kPlayers; ++player)
    {
        const int pad = connectedGamepad(player);
        uint32_t buttons = 0u;
        std::array<float, kAxisCount> sticks{};
        if (pad >= 0)
        {
            for (int i = GAMEPAD_BUTTON_LEFT_FACE_UP; i <= GAMEPAD_BUTTON_RIGHT_THUMB; ++i)
                if (IsGamepadButtonDown(pad, i))
                    buttons |= 1u << i;
            sticks = {GetGamepadAxisMovement(pad, GAMEPAD_AXIS_LEFT_X), GetGamepadAxisMovement(pad, GAMEPAD_AXIS_LEFT_Y),
                      GetGamepadAxisMovement(pad, GAMEPAD_AXIS_RIGHT_X), GetGamepadAxisMovement(pad, GAMEPAD_AXIS_RIGHT_Y)};
        }
        publish(player, buttons, sticks, true);
    }
}

std::string ps2_gamepad::name(int player)
{
    const int pad = connectedGamepad(playerIndex(player));
    return pad >= 0 ? GetGamepadName(pad) : "";
}

void ps2_gamepad::swapPlayers()
{
    g_swapped = !g_swapped;
}
#endif

bool ps2_gamepad::down(int button, int player)
{
    return button > 0 && button < kButtonEnd &&
           ((g_players[playerIndex(player)].buttons.load(std::memory_order_relaxed) >> button) & 1u) != 0u;
}

uint8_t ps2_gamepad::stick(Axis axis, int player)
{
    return g_players[playerIndex(player)].sticks[axis].load(std::memory_order_relaxed);
}

int ps2_gamepad::pressedNow(int player)
{
    const uint32_t pressed = g_players[playerIndex(player)].pressed;
    for (int i = 1; i < kButtonEnd; ++i)
        if ((pressed >> i) & 1u)
            return i;
    return 0;
}

std::string ps2_gamepad::buttonName(int button, int player)
{
    int style = 0;
#if defined(PS2X_HAS_SDL3)
    SDL_Gamepad *const pad = g_assigned[playerIndex(player)];
    style = static_cast<int>(padStyle(pad));
    if (const char *label = faceLabel(pad, button))
        return label;
#else
    (void)player;
#endif
    // Generic, Xbox, PlayStation, Nintendo
    using Names = std::array<const char *, 4>;
    const auto pick = [style](const Names &names)
    { return std::string(names[static_cast<size_t>(style)]); };
    switch (button)
    {
    case GAMEPAD_BUTTON_UNKNOWN: return "-";
    case GAMEPAD_BUTTON_LEFT_FACE_UP: return "D-pad Up";
    case GAMEPAD_BUTTON_LEFT_FACE_RIGHT: return "D-pad Right";
    case GAMEPAD_BUTTON_LEFT_FACE_DOWN: return "D-pad Down";
    case GAMEPAD_BUTTON_LEFT_FACE_LEFT: return "D-pad Left";
    case GAMEPAD_BUTTON_RIGHT_FACE_UP: return pick({"Top button", "Y", "Triangle", "X"});
    case GAMEPAD_BUTTON_RIGHT_FACE_RIGHT: return pick({"Right button", "B", "Circle", "A"});
    case GAMEPAD_BUTTON_RIGHT_FACE_DOWN: return pick({"Bottom button", "A", "Cross", "B"});
    case GAMEPAD_BUTTON_RIGHT_FACE_LEFT: return pick({"Left button", "X", "Square", "Y"});
    case GAMEPAD_BUTTON_LEFT_TRIGGER_1: return pick({"L1 / LB", "LB", "L1", "L"});
    case GAMEPAD_BUTTON_LEFT_TRIGGER_2: return pick({"L2 / LT", "LT", "L2", "ZL"});
    case GAMEPAD_BUTTON_RIGHT_TRIGGER_1: return pick({"R1 / RB", "RB", "R1", "R"});
    case GAMEPAD_BUTTON_RIGHT_TRIGGER_2: return pick({"R2 / RT", "RT", "R2", "ZR"});
    case GAMEPAD_BUTTON_MIDDLE_LEFT: return pick({"Select", "View", "Share", "Minus"});
    case GAMEPAD_BUTTON_MIDDLE: return pick({"Guide", "Xbox", "PS", "Home"});
    case GAMEPAD_BUTTON_MIDDLE_RIGHT: return pick({"Start", "Menu", "Options", "Plus"});
    case GAMEPAD_BUTTON_LEFT_THUMB: return "Left stick click";
    case GAMEPAD_BUTTON_RIGHT_THUMB: return "Right stick click";
    case kButtonMisc: return pick({"Extra button", "Share", "Mute", "Capture"});
    case kButtonTouchpad: return "Touchpad click";
    default:
        if (button >= kButtonPaddle1 && button <= kButtonPaddle4)
            return "Paddle " + std::to_string(button - kButtonPaddle1 + 1);
        return "?";
    }
}
