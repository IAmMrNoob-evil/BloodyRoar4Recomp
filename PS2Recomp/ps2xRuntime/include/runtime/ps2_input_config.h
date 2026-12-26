#ifndef PS2_INPUT_CONFIG_H
#define PS2_INPUT_CONFIG_H

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <string>

// Which keyboard keys and controller buttons press each PS2 button. The menu edits this on the window
// thread while the game thread reads it, so every slot is atomic. 0 means "not set" in all slots
// (raylib's KEY_NULL and GAMEPAD_BUTTON_UNKNOWN). Controller codes are the ones in ps2_gamepad.h.
class PS2InputConfig
{
public:
    static constexpr size_t kButtonCount = 16;
    enum Slot : size_t
    {
        Key1 = 0,
        Key2 = 1,
        Gamepad = 2,
        kSlotCount = 3
    };

    struct ButtonInfo
    {
        const char *id;    // name in the settings file
        const char *label; // name in the menu
        uint16_t mask;     // bit in the pad's button word
        std::array<int, kSlotCount> defaults;
    };
    static const std::array<ButtonInfo, kButtonCount> &buttons();

    PS2InputConfig();
    // Player 2's defaults have no keys, only the controller buttons.
    explicit PS2InputConfig(bool keyboardDefaults);

    int get(size_t button, Slot slot) const { return m_codes[button][slot].load(std::memory_order_relaxed); }
    // Gives a key or controller button to one PS2 button. If another one had it, it is taken away there
    // and that button's index is returned; otherwise -1.
    int assign(size_t button, Slot slot, int code);
    void clear(size_t button, Slot slot);
    // Takes a keyboard key away from whichever button has it; returns that button's index, or -1.
    int removeKey(int key);
    void resetToDefaults();

    // While the menu is open the game sees an untouched pad.
    void setBlocked(bool blocked) { m_blocked.store(blocked, std::memory_order_relaxed); }
    bool blocked() const { return m_blocked.load(std::memory_order_relaxed); }

    // While another window is in front the keyboard and controllers do nothing here; scripts and mods still can.
    void setAway(bool away) { m_away.store(away, std::memory_order_relaxed); }
    bool away() const { return m_away.load(std::memory_order_relaxed); }

    // A player who is switched off: neither their keys nor their controller do anything. Scripts and mods still can.
    void setEnabled(bool on) { m_enabled.store(on, std::memory_order_relaxed); }
    bool enabled() const { return m_enabled.load(std::memory_order_relaxed); }

    // Lines are "<prefix><id>=key1,key2,gamepad".
    void write(std::ostream &out, const char *prefix = "") const;
    // Reads one "id=key1,key2,gamepad" entry; false (and no change) if it is not a valid one.
    bool readEntry(const std::string &id, const std::string &value);

    static std::string keyName(int key);

private:
    std::array<std::array<std::atomic<int>, kSlotCount>, kButtonCount> m_codes{};
    std::atomic<bool> m_blocked{false};
    std::atomic<bool> m_away{false};
    std::atomic<bool> m_enabled{true};
    bool m_keyboardDefaults = true;
};

// Player 1's (the pad in port 1) or player 2's buttons. Player 1's also say whether the menu or another window blocks the pads.
PS2InputConfig &ps2InputConfig(int player = 0);
#endif
