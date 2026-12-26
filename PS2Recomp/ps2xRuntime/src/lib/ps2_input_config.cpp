#include "runtime/ps2_input_config.h"
#include "runtime/ps2_gamepad.h"
#include "ps2_host_backend.h"
#include <ostream>
#include <sstream>

namespace
{
    constexpr int kMaxKey = 512;

    bool validCode(size_t slot, int code)
    {
        return code >= 0 && (slot == PS2InputConfig::Gamepad ? code < ps2_gamepad::kButtonEnd : code < kMaxKey);
    }
}

const std::array<PS2InputConfig::ButtonInfo, PS2InputConfig::kButtonCount> &PS2InputConfig::buttons()
{
    static const std::array<ButtonInfo, kButtonCount> list{{
        {"up", "D-pad Up", 0x0010u, {KEY_UP, KEY_W, GAMEPAD_BUTTON_LEFT_FACE_UP}},
        {"down", "D-pad Down", 0x0040u, {KEY_DOWN, KEY_S, GAMEPAD_BUTTON_LEFT_FACE_DOWN}},
        {"left", "D-pad Left", 0x0080u, {KEY_LEFT, KEY_A, GAMEPAD_BUTTON_LEFT_FACE_LEFT}},
        {"right", "D-pad Right", 0x0020u, {KEY_RIGHT, KEY_D, GAMEPAD_BUTTON_LEFT_FACE_RIGHT}},
        {"cross", "Cross", 0x4000u, {KEY_X, KEY_SPACE, GAMEPAD_BUTTON_RIGHT_FACE_DOWN}},
        {"circle", "Circle", 0x2000u, {KEY_C, KEY_ESCAPE, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT}},
        {"square", "Square", 0x8000u, {KEY_Z, KEY_KP_0, GAMEPAD_BUTTON_RIGHT_FACE_LEFT}},
        {"triangle", "Triangle", 0x1000u, {KEY_V, KEY_KP_1, GAMEPAD_BUTTON_RIGHT_FACE_UP}},
        {"l1", "L1", 0x0400u, {KEY_Q, KEY_NULL, GAMEPAD_BUTTON_LEFT_TRIGGER_1}},
        {"r1", "R1", 0x0800u, {KEY_E, KEY_NULL, GAMEPAD_BUTTON_RIGHT_TRIGGER_1}},
        {"l2", "L2", 0x0100u, {KEY_LEFT_SHIFT, KEY_NULL, GAMEPAD_BUTTON_LEFT_TRIGGER_2}},
        {"r2", "R2", 0x0200u, {KEY_RIGHT_SHIFT, KEY_NULL, GAMEPAD_BUTTON_RIGHT_TRIGGER_2}},
        {"l3", "L3", 0x0002u, {KEY_NULL, KEY_NULL, GAMEPAD_BUTTON_LEFT_THUMB}},
        {"r3", "R3", 0x0004u, {KEY_NULL, KEY_NULL, GAMEPAD_BUTTON_RIGHT_THUMB}},
        {"start", "Start", 0x0008u, {KEY_ENTER, KEY_NULL, GAMEPAD_BUTTON_MIDDLE_RIGHT}},
        {"select", "Select", 0x0001u, {KEY_TAB, KEY_NULL, GAMEPAD_BUTTON_MIDDLE_LEFT}},
    }};
    return list;
}

PS2InputConfig::PS2InputConfig()
{
    resetToDefaults();
}

PS2InputConfig::PS2InputConfig(bool keyboardDefaults)
    : m_keyboardDefaults(keyboardDefaults)
{
    resetToDefaults();
}

int PS2InputConfig::removeKey(int key)
{
    int owner = -1;
    if (key == 0)
        return owner;
    for (size_t b = 0; b < kButtonCount; ++b)
        for (size_t s : {static_cast<size_t>(Key1), static_cast<size_t>(Key2)})
            if (m_codes[b][s].load(std::memory_order_relaxed) == key)
            {
                m_codes[b][s].store(0, std::memory_order_relaxed);
                owner = static_cast<int>(b);
            }
    return owner;
}

int PS2InputConfig::assign(size_t button, Slot slot, int code)
{
    if (button >= kButtonCount || code == 0 || !validCode(slot, code))
        return -1;

    int previousOwner = -1;
    for (size_t b = 0; b < kButtonCount; ++b)
    {
        for (size_t s = 0; s < kSlotCount; ++s)
        {
            // Key codes and controller button codes overlap; only compare like with like.
            if ((s == Gamepad) != (slot == Gamepad) || m_codes[b][s].load(std::memory_order_relaxed) != code)
                continue;
            m_codes[b][s].store(0, std::memory_order_relaxed);
            if (b != button)
                previousOwner = static_cast<int>(b);
        }
    }
    m_codes[button][slot].store(code, std::memory_order_relaxed);
    return previousOwner;
}

void PS2InputConfig::clear(size_t button, Slot slot)
{
    if (button < kButtonCount)
        m_codes[button][slot].store(0, std::memory_order_relaxed);
}

void PS2InputConfig::resetToDefaults()
{
    for (size_t b = 0; b < kButtonCount; ++b)
        for (size_t s = 0; s < kSlotCount; ++s)
            m_codes[b][s].store(m_keyboardDefaults || s == Gamepad ? buttons()[b].defaults[s] : 0, std::memory_order_relaxed);
}

void PS2InputConfig::write(std::ostream &out, const char *prefix) const
{
    for (size_t b = 0; b < kButtonCount; ++b)
        out << prefix << buttons()[b].id << '=' << get(b, Key1) << ',' << get(b, Key2) << ',' << get(b, Gamepad) << '\n';
}

bool PS2InputConfig::readEntry(const std::string &id, const std::string &value)
{
    for (size_t b = 0; b < kButtonCount; ++b)
    {
        if (id != buttons()[b].id)
            continue;
        std::istringstream in(value);
        std::array<int, kSlotCount> codes{};
        for (size_t s = 0; s < kSlotCount; ++s)
        {
            char comma = ',';
            if ((s != 0 && !(in >> comma)) || comma != ',' || !(in >> codes[s]) || !validCode(s, codes[s]))
                return false;
        }
        for (size_t s = 0; s < kSlotCount; ++s)
            m_codes[b][s].store(codes[s], std::memory_order_relaxed);
        return true;
    }
    return false;
}

std::string PS2InputConfig::keyName(int key)
{
    if (key == KEY_NULL)
        return "-";
    if (key > KEY_SPACE && key <= KEY_GRAVE)
        return std::string(1, static_cast<char>(key));
    if (key >= KEY_F1 && key <= KEY_F12)
        return "F" + std::to_string(key - KEY_F1 + 1);
    if (key >= KEY_KP_0 && key <= KEY_KP_9)
        return "Numpad " + std::to_string(key - KEY_KP_0);
    switch (key)
    {
    case KEY_SPACE: return "Space";
    case KEY_ESCAPE: return "Esc";
    case KEY_ENTER: return "Enter";
    case KEY_TAB: return "Tab";
    case KEY_BACKSPACE: return "Backspace";
    case KEY_INSERT: return "Insert";
    case KEY_DELETE: return "Delete";
    case KEY_RIGHT: return "Right arrow";
    case KEY_LEFT: return "Left arrow";
    case KEY_DOWN: return "Down arrow";
    case KEY_UP: return "Up arrow";
    case KEY_PAGE_UP: return "Page Up";
    case KEY_PAGE_DOWN: return "Page Down";
    case KEY_HOME: return "Home";
    case KEY_END: return "End";
    case KEY_CAPS_LOCK: return "Caps Lock";
    case KEY_SCROLL_LOCK: return "Scroll Lock";
    case KEY_NUM_LOCK: return "Num Lock";
    case KEY_PRINT_SCREEN: return "Print Screen";
    case KEY_PAUSE: return "Pause";
    case KEY_LEFT_SHIFT: return "Left Shift";
    case KEY_LEFT_CONTROL: return "Left Ctrl";
    case KEY_LEFT_ALT: return "Left Alt";
    case KEY_LEFT_SUPER: return "Left Win";
    case KEY_RIGHT_SHIFT: return "Right Shift";
    case KEY_RIGHT_CONTROL: return "Right Ctrl";
    case KEY_RIGHT_ALT: return "Right Alt";
    case KEY_RIGHT_SUPER: return "Right Win";
    case KEY_KB_MENU: return "Menu";
    case KEY_KP_DECIMAL: return "Numpad .";
    case KEY_KP_DIVIDE: return "Numpad /";
    case KEY_KP_MULTIPLY: return "Numpad *";
    case KEY_KP_SUBTRACT: return "Numpad -";
    case KEY_KP_ADD: return "Numpad +";
    case KEY_KP_ENTER: return "Numpad Enter";
    case KEY_KP_EQUAL: return "Numpad =";
    default: return "Key " + std::to_string(key);
    }
}

PS2InputConfig &ps2InputConfig(int player)
{
    static PS2InputConfig player1;
    static PS2InputConfig player2(false);
    return player == 1 ? player2 : player1;
}
