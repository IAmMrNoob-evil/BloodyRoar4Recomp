#include "runtime/ps2_pad.h"
#include "runtime/ps2_gamepad.h"
#include "runtime/ps2_input_config.h"
#include "runtime/ps2_input_script.h"
#include "ps2_host_backend.h"
#include "modding_framework/ps2_mods.h"
#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <mutex>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace
{
    constexpr uint8_t kPadAnalogMarker = 0x73;
    constexpr uint8_t kPadStickCenter = 0x80;
}

namespace ps2_input_script
{
    namespace
    {
        enum class Kind
        {
            State,
            Press,
            Shot,
            Turbo,
            Mod,
            Mark,
            Set,
            Quit,
            Dump,
            Renderer
        };

        struct Event
        {
            uint64_t tick = 0;
            Kind kind = Kind::State;
            uint16_t buttons = 0; // pressed (active high)
            int player = 0;       // 0 player 1, 1 player 2
            uint32_t frames = 0;
            std::string text;
        };

        struct Press
        {
            uint64_t until = 0;
            uint16_t buttons = 0;
            int player = 0;
        };

        struct Script
        {
            std::vector<Event> events;
            size_t next = 0;
            uint16_t state[2]{};
            std::vector<Press> presses;
            bool loaded = false;
        };

        std::mutex s_lock;
        Script s_script;
        std::atomic<uint64_t> s_tick{0};
        std::atomic<uint16_t> s_scripted[2]{};
        std::atomic<bool> s_turbo{false};
        std::atomic<int> s_renderer{-1};
        std::vector<std::string> s_settings; // of SET lines, for the window's thread; under s_lock
        std::vector<std::ofstream> s_records; // added to before the game starts reading its pads
        uint16_t s_recorded[2]{};
        bool s_started = false;

        uint16_t buttonMask(std::string name)
        {
            for (char &c : name)
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            for (const auto &button : PS2InputConfig::buttons())
                if (name == button.id)
                    return button.mask;
            return 0;
        }

        void load(const char *path)
        {
            std::ifstream in(path);
            if (!in)
            {
                std::cerr << "[input] cannot read script " << path << std::endl;
                return;
            }
            std::string line;
            while (std::getline(in, line))
            {
                if (!line.empty() && line.back() == '\r')
                    line.pop_back();
                std::istringstream words(line);
                std::string tickText;
                std::string what;
                if (!(words >> tickText) || tickText[0] == '#' || !(words >> what))
                    continue;
                Event event;
                event.tick = std::strtoull(tickText.c_str(), nullptr, 10);
                if (what == "P2") // the rest of the line is player 2's
                {
                    event.player = 1;
                    if (!(words >> what))
                        continue;
                }
                if (what[0] == '=')
                {
                    event.kind = Kind::State;
                    event.buttons = static_cast<uint16_t>(std::strtoul(what.c_str() + 1, nullptr, 16));
                }
                else if (what == "SHOT" || what == "MARK")
                {
                    event.kind = what == "SHOT" ? Kind::Shot : Kind::Mark;
                    std::getline(words >> std::ws, event.text);
                }
                else if (what == "MOD")
                {
                    event.kind = Kind::Mod;
                    std::string onOff;
                    words >> event.text >> onOff;
                    event.frames = onOff == "on" ? 1u : 0u;
                }
                else if (what == "TURBO")
                {
                    std::string onOff;
                    words >> onOff;
                    event.kind = Kind::Turbo;
                    event.frames = onOff == "on" ? 1u : 0u;
                }
                else if (what == "RENDERER")
                {
                    event.kind = Kind::Renderer;
                    words >> event.frames;
                }
                else if (what == "SET")
                {
                    event.kind = Kind::Set;
                    std::getline(words >> std::ws, event.text);
                }
                else if (what == "QUIT")
                    event.kind = Kind::Quit;
                else if (what == "DUMP")
                {
                    event.kind = Kind::Dump;
                    std::getline(words >> std::ws, event.text);
                }
                else
                {
                    event.kind = Kind::Press;
                    std::stringstream names(what);
                    std::string name;
                    while (std::getline(names, name, '+'))
                    {
                        const uint16_t mask = buttonMask(name);
                        if (mask == 0)
                            std::cerr << "[input] unknown button '" << name << "' in: " << line << std::endl;
                        event.buttons |= mask;
                    }
                    uint32_t frames = 6;
                    words >> frames;
                    event.frames = std::max<uint32_t>(1u, frames);
                }
                s_script.events.push_back(std::move(event));
            }
            std::stable_sort(s_script.events.begin(), s_script.events.end(),
                             [](const Event &a, const Event &b) { return a.tick < b.tick; });
            s_script.loaded = true;
            std::cerr << "[input] script " << path << ": " << s_script.events.size() << " steps" << std::endl;
        }

        bool openRecord(const std::filesystem::path &path)
        {
            std::ofstream file(path, std::ios::trunc);
            if (!file)
            {
                std::cerr << "[input] cannot write " << path.string() << std::endl;
                return false;
            }
            file << "# buttons by vblank, player 2's with P2; replay with PS2X_INPUT_SCRIPT" << std::endl;
            std::cerr << "[input] recording to " << path.string() << std::endl;
            s_records.push_back(std::move(file));
            return true;
        }

        void start()
        {
            if (s_started)
                return;
            s_started = true;
            if (const char *path = std::getenv("PS2X_INPUT_SCRIPT"); path && *path)
                load(path);
            if (const char *path = std::getenv("PS2X_INPUT_RECORD"); path && *path)
                openRecord(path);
        }
    }

    bool recordTo(const std::filesystem::path &path)
    {
        std::lock_guard<std::mutex> lock(s_lock);
        return openRecord(path);
    }

    bool onVSync(uint64_t tick, const uint8_t *memory, uint32_t memorySize)
    {
        std::lock_guard<std::mutex> lock(s_lock);
        start();
        s_tick.store(tick, std::memory_order_relaxed);
        if (!s_script.loaded)
            return false;
        bool quit = false;
        while (s_script.next < s_script.events.size() && s_script.events[s_script.next].tick <= tick)
        {
            const Event &event = s_script.events[s_script.next++];
            switch (event.kind)
            {
            case Kind::State:
                s_script.state[event.player] = event.buttons;
                break;
            case Kind::Press:
                s_script.presses.push_back({tick + event.frames, event.buttons, event.player});
                break;
            case Kind::Shot:
                if (const char *request = std::getenv("PS2X_SHOT_REQUEST"); request && *request)
                {
                    std::ofstream out(request, std::ios::trunc);
                    out << event.text;
                }
                break;
            case Kind::Mod:
                ps2_mods::setEnabled(event.text, event.frames != 0u);
                break;
            case Kind::Turbo:
                s_turbo.store(event.frames != 0u, std::memory_order_relaxed);
                std::cerr << "[input] turbo " << (event.frames ? "on" : "off") << " at vblank " << tick << std::endl;
                break;
            case Kind::Renderer:
                s_renderer.store(static_cast<int>(event.frames), std::memory_order_relaxed);
                break;
            case Kind::Set:
                s_settings.push_back(event.text);
                std::cerr << "[input] set " << event.text << " (vblank " << tick << ")" << std::endl;
                break;
            case Kind::Mark:
                std::cerr << "[input] " << event.text << " (vblank " << tick << ")" << std::endl;
                break;
            case Kind::Dump:
                if (memory)
                {
                    std::ofstream out(event.text, std::ios::binary | std::ios::trunc);
                    out.write(reinterpret_cast<const char *>(memory), memorySize);
                    std::cerr << "[input] memory saved to " << event.text << " (vblank " << tick << ")" << std::endl;
                }
                break;
            case Kind::Quit:
                quit = true;
                break;
            }
        }
        uint16_t held[2] = {s_script.state[0], s_script.state[1]};
        s_script.presses.erase(std::remove_if(s_script.presses.begin(), s_script.presses.end(),
                                              [tick](const Press &press) { return press.until <= tick; }),
                               s_script.presses.end());
        for (const Press &press : s_script.presses)
            held[press.player] |= press.buttons;
        for (int player = 0; player < 2; ++player)
            s_scripted[player].store(held[player], std::memory_order_relaxed);
        return quit;
    }

    uint16_t apply(int port, uint16_t buttons)
    {
        if (port != 0 && port != 1)
            return buttons;
        if (!s_records.empty())
        {
            // what the game gets, a script's buttons too
            const uint16_t pressed = static_cast<uint16_t>(~buttons | s_scripted[port].load(std::memory_order_relaxed));
            std::lock_guard<std::mutex> lock(s_lock);
            if (pressed != s_recorded[port])
            {
                s_recorded[port] = pressed;
                char line[48];
                std::snprintf(line, sizeof line, "%llu %s=%04X\n", static_cast<unsigned long long>(s_tick.load(std::memory_order_relaxed)), port ? "P2 " : "",
                              static_cast<unsigned>(pressed));
                for (std::ofstream &file : s_records)
                    file << line << std::flush;
            }
        }
        return static_cast<uint16_t>(buttons & ~s_scripted[port].load(std::memory_order_relaxed));
    }

    bool turbo()
    {
        return s_turbo.load(std::memory_order_relaxed);
    }

    int takeRenderer()
    {
        return s_renderer.exchange(-1, std::memory_order_relaxed);
    }

    std::vector<std::string> takeSettings()
    {
        std::lock_guard<std::mutex> lock(s_lock);
        return std::exchange(s_settings, {});
    }
}

bool PSPadBackend::readState(int port, int /*slot*/, uint8_t *data, size_t size)
{
    if (!data || size < 32)
        return false;

    std::memset(data, 0, 32);
    data[0] = 0x01;
    data[1] = kPadAnalogMarker;
    data[2] = 0xFF;
    data[3] = 0xFF;
    data[4] = data[5] = data[6] = data[7] = kPadStickCenter;

    if (ps2InputConfig().blocked())
        return true;
    // Port 1 is player 1, port 2 player 2; each has its own keys and controller.
    if (port < 0 || port >= ps2_gamepad::kPlayers)
        return true;
    const int player = port;
    const PS2InputConfig &config = ps2InputConfig(player);

    // The keyboard works alongside a connected gamepad.
    uint16_t btns = 0xFFFFu;
    const bool ignored = ps2InputConfig().away() || !config.enabled();
    for (size_t i = 0; i < PS2InputConfig::kButtonCount && !ignored; ++i)
    {
        const int key1 = config.get(i, PS2InputConfig::Key1);
        const int key2 = config.get(i, PS2InputConfig::Key2);
        const int button = config.get(i, PS2InputConfig::Gamepad);
        if ((key1 != KEY_NULL && IsKeyDown(key1)) || (key2 != KEY_NULL && IsKeyDown(key2)) ||
            ps2_gamepad::down(button, player))
            btns &= static_cast<uint16_t>(~PS2InputConfig::buttons()[i].mask);
    }

    if (!ignored)
    {
        data[4] = ps2_gamepad::stick(ps2_gamepad::RightX, player);
        data[5] = ps2_gamepad::stick(ps2_gamepad::RightY, player);
        data[6] = ps2_gamepad::stick(ps2_gamepad::LeftX, player);
        data[7] = ps2_gamepad::stick(ps2_gamepad::LeftY, player);
    }

    btns = ps2_input_script::apply(port, btns);
    data[2] = static_cast<uint8_t>(btns & 0xFF);
    data[3] = static_cast<uint8_t>(btns >> 8);
    return true;
}
