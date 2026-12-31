/* The easy way to write a Bloody Roar 4 mod, in C++:
 *
 *     #include "br4.h"
 *
 *     void start()
 *     {
 *         events.everyFrame([] {
 *             if (match.players[0].health < 20)
 *                 match.players[0].health = 100;
 *         });
 *     }
 *
 * This one file is all of it: a layer over ps2x_mod_api.h (the functions underneath, for mods in C). It needs a game that has
 * version 18 of those, 19 for looks.attachModel and world.addModel. documentation/moddingapi explains everything in here with examples. */
#ifndef BR4_H
#define BR4_H

#ifndef __cplusplus
#error "br4.h is for C++. Give your file a name that ends in .cpp, or use ps2x_mod_api.h."
#endif
#ifndef _MSC_VER
#error "br4.h needs Microsoft's C++ compiler (or clang-cl), which BuildMod.cmd uses."
#endif

#include "ps2x_mod_api.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <compare>
#include <concepts>
#include <cstring>
#include <deque>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <optional>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <ostream>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

/* The one function you have to write. It runs once, before the game starts. */
void start();

namespace br4
{
    /* ---------------------------------------------------------------- names for the game's numbers */

    enum class Fighter
    {
        None = 0,
        Alice = PS2X_FIGHTER_ALICE,
        Bakuryu = PS2X_FIGHTER_BAKURYU,
        Busuzima = PS2X_FIGHTER_BUSUZIMA,
        Gado = PS2X_FIGHTER_GADO,
        Jenny = PS2X_FIGHTER_JENNY,
        Kohryu = PS2X_FIGHTER_KOHRYU,
        Long = PS2X_FIGHTER_LONG,
        Shina = PS2X_FIGHTER_SHINA,
        Shenlong = PS2X_FIGHTER_SHENLONG,
        Stun = PS2X_FIGHTER_STUN,
        Uriko = PS2X_FIGHTER_URIKO,
        Uranus = PS2X_FIGHTER_URANUS,
        Xion = PS2X_FIGHTER_XION,
        Yugo = PS2X_FIGHTER_YUGO,
        Nagi = PS2X_FIGHTER_NAGI,
        Reiji = PS2X_FIGHTER_REIJI,
        RyohoMana = PS2X_FIGHTER_RYOHO_MANA,
        RyohoDragon = PS2X_FIGHTER_RYOHO_DRAGON,
    };

    enum class Screen
    {
        Unknown = PS2X_SCREEN_UNKNOWN,
        MemoryCardCheck = PS2X_SCREEN_BOOT,
        Logo = PS2X_SCREEN_LOGO, /* the Hudson logo */
        Intro = PS2X_SCREEN_INTRO,
        Title = PS2X_SCREEN_TITLE,
        Demo = PS2X_SCREEN_DEMO,
        Menu = PS2X_SCREEN_MENU,
        CareerMenu = PS2X_SCREEN_CAREER_MENU,
        MissionSelect = PS2X_SCREEN_MISSION_SELECT,
        CharacterSelect = PS2X_SCREEN_CHARACTER_SELECT,
        StageSelect = PS2X_SCREEN_STAGE_SELECT,
        Fight = PS2X_SCREEN_FIGHT,
        Loading = PS2X_SCREEN_LOADING,
    };

    enum class Mode
    {
        None = PS2X_GAME_MODE_NONE,
        Arcade = PS2X_GAME_MODE_ARCADE,
        Versus = PS2X_GAME_MODE_VERSUS,
        Training = PS2X_GAME_MODE_TRAINING,
        Sparring = PS2X_GAME_MODE_SPARRING,
        Survival = PS2X_GAME_MODE_SURVIVAL,
        TimeAttack = PS2X_GAME_MODE_TIME_ATTACK,
        ComBattle = PS2X_GAME_MODE_COM_BATTLE,
        Career = PS2X_GAME_MODE_CAREER,
    };

    enum class MatchState
    {
        None = PS2X_MATCH_NONE,
        Intro = PS2X_MATCH_INTRO,
        Fighting = PS2X_MATCH_FIGHTING,
        RoundOver = PS2X_MATCH_ROUND_OVER,
        MatchOver = PS2X_MATCH_OVER,
    };

    /* What a menu item's function can return. Returning nothing is Default. */
    enum class After
    {
        Default = PS2X_MENU_DEFAULT, /* your own item: stay in the menu; the game's: do what it always does */
        Stay = PS2X_MENU_STAY,
        Close = PS2X_MENU_CLOSE,
    };

    /* What a fighter does (player.getState). The first one that is true counts, so the order matters. */
    /* How an attack has to be guarded: High and Middle while standing, Low while crouching; High goes over somebody who crouches. */
    enum class AttackHeight
    {
        High,
        Middle,
        Low
    };

    /* What a hit does to the other one. */
    enum class HitReaction
    {
        Normal,
        Stagger,
        Launch,    /* up into the air */
        KnockAway, /* far away */
        Slam       /* down to the floor */
    };

    enum class PlayerState
    {
        None,
        Thrown,         /* is being thrown */
        Throwing,
        Lying,          /* on the front or on the back */
        GettingUp,
        SafeLanding,    /* lands on its feet after a hit */
        Flying,         /* flies after a hit */
        Hurt,           /* is hit, until it gets up */
        Dodging,
        Guarding,       /* guards a hit */
        Attacking,
        SideStepping,
        Running,
        WalkingForward,
        WalkingBack,
        Falling,        /* comes down from a jump */
        Jumping,
        InAir,          /* is off the ground */
        Crouching,
        Standing,
        AttackHit,      /* its attack hit */
        AttackGuarded,  /* its attack was guarded */
    };

    /* What a button means in a fight, whatever the button setup is. Forward is always towards the opponent. */
    enum class FightButton
    {
        Forward = 1,
        Back = 2,
        Up = 4,
        Down = 8,
        Punch = 16,
        Kick = 32,
        Beast = 64,
        Guard = 128 | 512,
        SStep = 2048,
        BStep = 4096,
    };

    /* The buttons of the controller itself. */
    enum class Button
    {
        L2 = 0x1,
        R2 = 0x2,
        L1 = 0x4,
        R1 = 0x8,
        Triangle = 0x10,
        Circle = 0x20,
        Cross = 0x40,
        Square = 0x80,
        Select = 0x100,
        L3 = 0x200,
        R3 = 0x400,
        Start = 0x800,
        Up = 0x1000,
        Right = 0x2000,
        Down = 0x4000,
        Left = 0x8000,
    };

    /* Where a text starts (picture.text). */
    enum class Align
    {
        Left,   /* the text starts at x */
        Center, /* the middle of the text is at x */
        Right,  /* the text ends at x */
    };

    enum class ColorFormat
    {
        RGB,  /* red, green, blue */
        RGBA, /* red, green, blue, opacity */
        HSV,  /* hue, saturation, value */
    };

    inline const char *nameOf(Fighter fighter)
    {
        switch (fighter)
        {
        case Fighter::Alice: return "Alice";
        case Fighter::Bakuryu: return "Bakuryu";
        case Fighter::Busuzima: return "Busuzima";
        case Fighter::Gado: return "Gado";
        case Fighter::Jenny: return "Jenny";
        case Fighter::Kohryu: return "Kohryu";
        case Fighter::Long: return "Long";
        case Fighter::Shina: return "Shina";
        case Fighter::Shenlong: return "Shenlong";
        case Fighter::Stun: return "Stun";
        case Fighter::Uriko: return "Uriko";
        case Fighter::Uranus: return "Uranus";
        case Fighter::Xion: return "Xion";
        case Fighter::Yugo: return "Yugo";
        case Fighter::Nagi: return "Nagi";
        case Fighter::Reiji: return "Reiji";
        case Fighter::RyohoMana: return "Ryoho & Mana";
        case Fighter::RyohoDragon: return "Ryoho & Dragon";
        default: return "";
        }
    }

    inline const char *nameOf(Screen screen)
    {
        switch (screen)
        {
        case Screen::MemoryCardCheck: return "memory card check";
        case Screen::Logo: return "Hudson logo";
        case Screen::Intro: return "intro";
        case Screen::Title: return "title";
        case Screen::Demo: return "demo fight";
        case Screen::Menu: return "menu";
        case Screen::CareerMenu: return "career menu";
        case Screen::MissionSelect: return "mission select";
        case Screen::CharacterSelect: return "character select";
        case Screen::StageSelect: return "stage select";
        case Screen::Fight: return "fight";
        case Screen::Loading: return "loading";
        default: return "unknown";
        }
    }

    inline const char *nameOf(Mode mode)
    {
        switch (mode)
        {
        case Mode::Arcade: return "arcade";
        case Mode::Versus: return "versus";
        case Mode::Training: return "training";
        case Mode::Sparring: return "sparring";
        case Mode::Survival: return "survival";
        case Mode::TimeAttack: return "time attack";
        case Mode::ComBattle: return "COM battle";
        case Mode::Career: return "career";
        default: return "none";
        }
    }

    inline std::ostream &operator<<(std::ostream &out, Fighter one) { return out << nameOf(one); }
    inline std::ostream &operator<<(std::ostream &out, Screen one) { return out << nameOf(one); }
    inline std::ostream &operator<<(std::ostream &out, Mode one) { return out << nameOf(one); }
    /* Red, green, blue and opacity, 0 to 255 each. */
    struct Color
    {
        int red = 255, green = 255, blue = 255, opacity = 255;

        static constexpr Color rgb(int red, int green, int blue) { return {red, green, blue, 255}; }
        static constexpr Color rgba(int red, int green, int blue, int opacity) { return {red, green, blue, opacity}; }
        /* hue 0 to 360, saturation and value 0 to 100 */
        static Color hsv(int hue, int saturation, int value)
        {
            const float top = std::clamp(value, 0, 100) * 2.55f, size = top * std::clamp(saturation, 0, 100) / 100.0f;
            const float place = static_cast<float>(((hue % 360) + 360) % 360) / 60.0f;
            const auto part = [&](float shift) {
                const float k = std::fmod(shift + place, 6.0f);
                return static_cast<int>(std::lround(top - size * std::clamp((std::min)(k, 4.0f - k), 0.0f, 1.0f)));
            };
            return {part(5), part(3), part(1), 255};
        }
        uint32_t packed() const
        {
            const auto part = [](int value) { return static_cast<uint32_t>(std::clamp(value, 0, 255)); };
            return PS2X_RGBA(part(red), part(green), part(blue), part(opacity));
        }
        /* The numbers of this color in a format: 3 of them, 4 for RGBA. */
        std::vector<int> convert(ColorFormat format) const
        {
            if (format == ColorFormat::RGB)
                return {red, green, blue};
            if (format == ColorFormat::RGBA)
                return {red, green, blue, opacity};
            const int most = (std::max)({red, green, blue}), range = most - (std::min)({red, green, blue});
            float hue = 0;
            if (range > 0)
                hue = most == red     ? std::fmod(static_cast<float>(green - blue) / range + 6.0f, 6.0f)
                      : most == green ? static_cast<float>(blue - red) / range + 2.0f
                                      : static_cast<float>(red - green) / range + 4.0f;
            return {static_cast<int>(std::lround(hue * 60)) % 360, most ? static_cast<int>(std::lround(range * 100.0f / most)) : 0,
                    static_cast<int>(std::lround(most / 2.55f))};
        }
    };

    struct Colors
    {
        Color white{255, 255, 255}, black{0, 0, 0}, grey{128, 128, 128}, red{255, 60, 60}, green{80, 220, 80}, blue{80, 140, 255},
            yellow{255, 220, 60}, orange{255, 150, 40}, shade{0, 0, 0, 160};
    };
    inline constexpr Colors colors;

    /* A place in the stage, in meters; y goes up. */
    struct Position
    {
        float x = 0, y = 0, z = 0;
    };

    /* ---------------------------------------------------------------- behind the scenes */

    namespace detail
    {
        using Function = std::function<void()>;

        inline const ps2x_mod_api *api = nullptr;
        inline bool starting = false;          /* start() is running */
        inline thread_local bool drawing = false; /* in a function that runs on the window's thread */
        inline std::mutex waitingLock;
        inline std::vector<Function> waiting; /* changes made while drawing, for the game's thread */
        inline std::vector<Function> later;   /* changes that wait for a safe moment */
        inline uint64_t frames = 0;

        inline std::vector<Function> everyFrame, matchStart, matchEnd, matchLeft, roundIntro, roundStart, roundEnd, screenChange, paused, resumed,
            draw, settings, picture, closing;

        /* The game's memory is only changed on the game's thread: from a drawing function, at its next frame. */
        inline void change(Function what)
        {
            if (!drawing)
                return what();
            const std::lock_guard<std::mutex> hold(waitingLock);
            waiting.push_back(std::move(what));
        }

        /* For functions of yours that the game calls one at a time: says what went wrong, then lets the game stop the mod. */
        template <class Run>
        auto careful(const char *what, Run run)
        {
            try
            {
                return run();
            }
            catch (const std::exception &problem)
            {
                api->log((std::string("error in ") + what + ": " + problem.what()).c_str());
                throw;
            }
        }

        inline void run(const std::vector<Function> &all, const char *what)
        {
            careful(what, [&] {
                for (const Function &one : all)
                    one();
            });
        }

        inline bool worked(int answer, const char *what, const std::string &about = {})
        {
            if (!answer)
                api->log((std::string(what) + (about.empty() ? "" : " \"" + about + "\"") + " did not work").c_str());
            return answer != 0;
        }

        inline void add(std::vector<Function> &to, Function one, const char *what)
        {
            if (starting)
                to.push_back(std::move(one));
            else
                api->log((std::string("events.") + what + " only works in start()").c_str());
        }

        inline const char *orNull(const std::string &text) { return text.empty() ? nullptr : text.c_str(); }

        /* The functions, for what came with a later version than the rest needs. */
        inline const ps2x_mod_api *since(uint32_t version)
        {
            if (api->version < version)
                throw std::runtime_error("this needs a newer version of the game (mod API " + std::to_string(version) + ")");
            return api;
        }

        /* ---- calling the game's own functions ----
         * The game may be in the middle of something when a mod's code runs. So calls that change something wait for the
         * next moment when it is not: right before it runs its tasks, once per frame. events.everyFrame runs there too. */
        inline bool safe = false;      /* now is such a moment */
        inline bool ranFrame = false;  /* everyFrame ran since the last vblank */

        inline uint64_t bits(float value) { return static_cast<uint64_t>(std::bit_cast<uint32_t>(value)); }

        struct Answer
        {
            bool worked = false;
            int number = 0;
            float decimal = 0;
            explicit operator bool() const { return worked; }
        };

        /* Right away. In drawing functions it does nothing. */
        inline Answer callNow(uint32_t address, std::initializer_list<int64_t> numbers = {}, std::initializer_list<float> decimals = {})
        {
            uint64_t given[8]{}, whole = 0;
            float parts[8]{};
            int count = 0, partCount = 0;
            for (const int64_t one : numbers)
                if (count < 8)
                    given[count++] = static_cast<uint64_t>(one);
            for (const float one : decimals)
                if (partCount < 8)
                    parts[partCount++] = one;
            Answer answer;
            answer.worked = !drawing && since(18)->call_now(address, given, count, parts, partCount, &whole, &answer.decimal) != 0;
            answer.number = static_cast<int>(whole);
            return answer;
        }

        /* Memory for what the game's functions want by address; only in functions that run at a safe moment. */
        inline uint32_t scratch(uint32_t place = 0)
        {
            static uint32_t block = 0;
            if (!block)
                block = since(18)->mod_memory(1024);
            return block + place;
        }

        /* At a safe moment: now if it is one, or else at the next. */
        inline void soon(Function what)
        {
            since(18);
            if (safe)
                return what();
            const std::lock_guard<std::mutex> hold(waitingLock);
            later.push_back(std::move(what));
        }

        inline void call(uint32_t address, std::vector<int64_t> numbers = {}, std::vector<float> decimals = {})
        {
            soon([address, numbers = std::move(numbers), decimals = std::move(decimals)] {
                uint64_t given[8]{};
                const int count = static_cast<int>((std::min)(numbers.size(), size_t{8}));
                for (int i = 0; i < count; ++i)
                    given[i] = static_cast<uint64_t>(numbers[i]);
                api->call_now(address, given, count, decimals.data(), static_cast<int>((std::min)(decimals.size(), size_t{8})), nullptr, nullptr);
            });
        }

        template <class Value>
        Value peek(uint32_t address)
        {
            Value value{};
            api->read_memory(address, &value, sizeof value);
            return value;
        }
        template <class Value>
        void poke(uint32_t address, Value value)
        {
            if (address)
                change([address, value] { api->write_memory(address, &value, sizeof value); });
        }
        /* Turns bits of a whole number on or off. */
        inline void mark(uint32_t address, uint32_t which, bool on)
        {
            if (address)
                change([address, which, on] {
                    const uint32_t now = peek<uint32_t>(address), then = on ? now | which : now & ~which;
                    api->write_memory(address, &then, sizeof then);
                });
        }

        struct Safely /* marks a safe moment until the end of the block */
        {
            bool before = std::exchange(safe, true);
            Safely() = default;
            Safely(const Safely &) = delete;
            Safely &operator=(const Safely &) = delete;
            ~Safely() { safe = before; }
        };

        inline void runWaiting()
        {
            std::vector<Function> now;
            {
                const std::lock_guard<std::mutex> hold(waitingLock);
                now.swap(later);
            }
            run(now, "a change that had to wait");
        }

        /* Hooks of br4.h itself: each is put in once, and only if the mod uses what needs it. */
        using Raw = std::function<void(ps2x_call *)>;
        inline bool hookOnce(uint32_t address, bool after, Raw run, int part = 0) /* part: another one at the same place */
        {
            struct Kept
            {
                uint32_t address;
                bool after;
                int part;
                Raw run;
            };
            static std::deque<Kept> all; /* they stay where they are */
            for (const Kept &one : all)
                if (one.address == address && one.after == after && one.part == part)
                    return true;
            if (!starting)
                return false;
            all.push_back({address, after, part, std::move(run)});
            void *const kept = &all.back();
            return after ? api->hook_after(address, [](ps2x_call *call, void *user) { const Safely now; static_cast<Kept *>(user)->run(call); }, kept) != 0
                         : api->hook_before(address, [](ps2x_call *call, void *user) { const Safely now; static_cast<Kept *>(user)->run(call); return PS2X_HOOK_CONTINUE; }, kept) != 0;
        }
        inline uint32_t reg(const ps2x_call *call, int number) { return static_cast<uint32_t>(api->get_reg(call, number)); }

        /* Games built before the logo had its name call it unknown. */
        inline ps2x_screen named(ps2x_screen now)
        {
            if (now.screen == PS2X_SCREEN_UNKNOWN && now.raw_state == 1)
                now.screen = PS2X_SCREEN_LOGO;
            return now;
        }
        inline ps2x_screen readScreen()
        {
            ps2x_screen now{};
            api->get_screen(&now, sizeof now);
            return named(now);
        }
        inline float pictureWidth = 640, pictureHeight = 448;
    }

    /* print("health: ", match.players[0].health): writes to the log in F2 > Mods. */
    template <class... Parts>
    void print(const Parts &...parts)
    {
        std::ostringstream line;
        line << std::boolalpha;
        ((line << parts), ...);
        detail::api->log(line.str().c_str());
    }

    /* ---------------------------------------------------------------- a fighter in a fight */

    /* Everything here is 0 or empty outside a fight, and changing it does nothing there. */
    class Player;

    namespace detail
    {
        /* Which fighter: one of the two players, or the partner that fights on the same side (Mana with Ryoho). */
        struct Who
        {
            int index = 0;
            bool second = false;
            uint32_t at() const
            {
                ps2x_fighter now{};
                if (!api->get_fighter(index, &now, sizeof now))
                    return 0;
                return second ? peek<uint32_t>(now.address + 0x40) : now.address;
            }
            uint32_t model() const { return part(0x100); }
            uint32_t moves() const { return part(0x104); }
            uint32_t part(uint32_t place) const
            {
                const uint32_t fighter = at();
                return fighter ? peek<uint32_t>(fighter + place) : 0;
            }
            template <class Value = int>
            Value get(uint32_t place) const
            {
                const uint32_t fighter = at();
                return fighter ? peek<Value>(fighter + place) : Value{};
            }
            template <class Value>
            void set(uint32_t place, Value value) const
            {
                if (const uint32_t fighter = at())
                    poke<Value>(fighter + place, value);
            }
        };

        /* Where the numbers of a bone in the world are: three directions, then the place at +0x30. 0 if there is none. */
        inline uint32_t boneRecord(uint32_t model, int number)
        {
            const uint32_t list = model ? peek<uint32_t>(model + 0x58) : 0;
            if (!list || number < 0 || number >= peek<int16_t>(list))
                return 0;
            const int place = peek<int16_t>(list + 2 + 2 * number);
            const uint32_t bones = peek<uint32_t>(model + 0x64);
            return place < 0 || !bones ? 0 : bones + 0xE0 * place;
        }
        inline uint32_t boneAt(uint32_t model, int number)
        {
            const uint32_t bone = boneRecord(model, number);
            if (!bone)
                return 0;
            const uint32_t part = peek<uint32_t>(bone + 0xD8), frame = part ? peek<uint32_t>(part + 0xC) : 0;
            return frame ? frame + 0x50 : 0;
        }

        struct PartnerWish
        {
            Fighter fighter = Fighter::None;
            int costume = 0;
        };
        inline PartnerWish sidePartners[2];
        inline std::map<int, PartnerWish> fighterPartners;

        /* For changes that need a hook of their own: what the mods want of each of the two players. */
        struct Wish
        {
            struct Step
            {
                int frames;
                uint32_t buttons;
            };
            std::vector<Step> press; /* all at once */
            std::deque<Step> play;   /* one after the other */
            bool block = false;
            bool copy = false; /* a partner presses what the player presses */
            int action = -1;
        };
        inline Wish wishes[4]; /* the players, then their partners */
        inline Wish *wishOf(uint32_t fighter)
        {
            for (int i = 0; i < 4 && fighter; ++i)
                if (Who{i & 1, i > 1}.at() == fighter)
                    return &wishes[i];
            return nullptr;
        }
    }

    /* The raw numbers behind getState: each bit is one mark, documentation/runner/fighter-bits.md has their names. */
    class RawState
    {
    public:
        explicit RawState(detail::Who who) : m_who(who) {}
        __declspec(property(get = getAction)) int action;         /* what the fighter does */
        __declspec(property(get = getAllowed)) int allowed;       /* what is allowed or true now */
        __declspec(property(get = getActionMore)) int actionMore; /* more about what it does */
        __declspec(property(get = getAttack)) int attack;         /* what its attack is, stays until the next attack */
        __declspec(property(get = getHit)) int hit;               /* what the hit is, stays until the next hit */
        __declspec(property(get = getOther)) int other;           /* walls, throws and the rest */
        __declspec(property(get = getLast)) int last;             /* no names yet */
        int getAction() const { return m_who.get(0x118); }
        int getAllowed() const { return m_who.get(0x11C); }
        int getActionMore() const { return m_who.get(0x120); }
        int getAttack() const { return m_who.get(0x124); }
        int getHit() const { return m_who.get(0x128); }
        int getOther() const { return m_who.get(0x12C); }
        int getLast() const { return m_who.get(0x130); }

    private:
        detail::Who m_who;
    };

    /* What was held or pressed together. */
    struct Input
    {
        std::vector<FightButton> buttons;
        bool has(FightButton button) const { return std::find(buttons.begin(), buttons.end(), button) != buttons.end(); }
    };

    /* For player.input.play: these buttons for that many frames. */
    struct InputStep
    {
        int frames = 1;
        std::vector<FightButton> buttons;
    };

    namespace detail
    {
        inline constexpr FightButton fightButtons[] = {FightButton::Forward, FightButton::Back, FightButton::Up, FightButton::Down, FightButton::Punch,
                                                       FightButton::Kick, FightButton::Beast, FightButton::Guard, FightButton::SStep, FightButton::BStep};
        inline std::vector<FightButton> buttonsOf(uint32_t bits)
        {
            std::vector<FightButton> all;
            for (const FightButton one : fightButtons)
                if (bits & static_cast<uint32_t>(one))
                    all.push_back(one);
            return all;
        }
        inline uint32_t bitsOf(const std::vector<FightButton> &all)
        {
            uint32_t bits = 0;
            for (const FightButton one : all)
                bits |= static_cast<uint32_t>(one);
            return bits;
        }
    }

    /* The buttons of a fighter, also of the computer's. */
    class PlayerInput
    {
    public:
        explicit PlayerInput(detail::Who who) : m_who(who) {}
        bool held(FightButton button) const { return has(0x5FA, button); }
        bool pressed(FightButton button) const { return has(0x5FC, button); }  /* in this frame */
        bool released(FightButton button) const { return has(0x600, button); } /* in this frame */
        bool justPressed(FightButton button) const { return has(0x602, button); }  /* in the last 5 frames */
        bool doubleTapped(FightButton button) const { return has(0x604, button); } /* twice within 12 frames */

        /* The last inputs, up to 16, the oldest first. The game forgets them after a second without a new one. */
        __declspec(property(get = getLast)) std::vector<Input> last;
        std::vector<Input> getLast() const
        {
            std::vector<Input> all;
            const auto list = m_who.get<std::array<uint16_t, 16>>(0x5D0);
            const int next = m_who.get<int16_t>(0x5F2) & 15;
            for (int i = 0; i < 16; ++i)
                if (const uint16_t one = list[(next + i) & 15])
                    all.push_back({detail::buttonsOf(one)});
            return all;
        }

        /* Presses a button for the fighter, on top of what the player or the computer presses. */
        void press(FightButton button, int frames = 1) const
        {
            change([frames, button](detail::Wish &wish) { wish.press.push_back({(std::max)(frames, 1), static_cast<uint32_t>(button)}); });
        }
        /* Presses a list of buttons, one step after the other. The fighter listens to nothing else until it is done. */
        void play(std::vector<InputStep> steps) const
        {
            change([steps = std::move(steps)](detail::Wish &wish) {
                wish.play.clear();
                for (const InputStep &step : steps)
                    wish.play.push_back({(std::max)(step.frames, 1), detail::bitsOf(step.buttons)});
            });
        }
        /* The fighter ignores its buttons until block(false); press and play still work. */
        void block(bool blocked = true) const
        {
            change([blocked](detail::Wish &wish) { wish.block = blocked; });
        }
        /* Only for a partner: it presses what its player presses, instead of fighting on its own. */
        void copy(bool on = true) const
        {
            change([on](detail::Wish &wish) { wish.copy = on; });
        }
        /* What a button of the controller does in a fight. The game changes it when the player changes the button setup. */
        void setup(Button button, FightButton does) const
        {
            constexpr Button order[] = {Button::Square, Button::Cross, Button::Circle, Button::Triangle, Button::L1, Button::L2, Button::R1, Button::R2};
            for (uint32_t i = 0; i < 8; ++i)
                if (order[i] == button)
                    return detail::poke<uint16_t>(0x3FEE8C + 16 * m_who.index + 2 * i, static_cast<uint16_t>(does));
            detail::api->log("input.setup: only square, cross, circle, triangle, L1, L2, R1 and R2 can be changed");
        }
        /* Shakes the controller. motor: 0 small, 1 big. Not for the computer. */
        void vibrate(int motor, int frames, int strength) const
        {
            if (const uint32_t fighter = m_who.at())
                detail::call(0x125A80, {fighter, motor, frames, strength});
        }

    private:
        bool has(uint32_t place, FightButton button) const { return (m_who.get<uint16_t>(place) & static_cast<uint32_t>(button)) != 0; }
        template <class Run>
        void change(Run run) const
        {
            detail::change([index = m_who.index + (m_who.second ? 2 : 0), run = std::move(run)] { run(detail::wishes[index]); });
        }
        detail::Who m_who;
    };

    /* The animation that runs. */
    class Animation
    {
    public:
        explicit Animation(detail::Who who) : m_who(who) {}
        __declspec(property(get = getNumber)) int number;
        __declspec(property(get = getTime, put = setTime)) float time;    /* how far it is, in seconds */
        __declspec(property(get = getLength)) float length;               /* of all of it, in seconds; only to read */
        __declspec(property(get = getSpeed, put = setSpeed)) float speed; /* 1 is normal, 0.5 half; of an attack too, its hits come later then. Until the next attack */
        __declspec(property(get = getPaused, put = setPaused)) bool paused;
        __declspec(property(get = getMirrored, put = setMirrored)) bool mirrored;
        __declspec(property(get = getLoops, put = setLoops)) bool loops;
        /* Any animation of the fighter, also ones no move uses. It only moves the body. mixTime: how many seconds it goes
         * over from the old pose, 0 is what the animation itself says. */
        void play(int number, float mixTime = 0) const
        {
            if (const uint32_t moves = m_who.moves())
                detail::call(0x1194C8, {moves, number}, {mixTime});
        }

        int getNumber() const { return get<int>(0x1C); }
        float getTime() const { return get<float>(0x8); }
        float getSpeed() const { return get<float>(0xC) * 60.0f; }
        bool getPaused() const { return (get<int>(0) & 1) != 0; }
        bool getMirrored() const { return (get<int>(0) & 4) != 0; }
        bool getLoops() const { return (get<int>(0) & 8) != 0; }
        float getLength() const
        {
            const uint32_t now = get<uint32_t>(0x18);
            return now ? detail::peek<float>(now + 0xC) : 0.0f;
        }
        /* Does the fighter have an animation with this number? */
        bool has(int number) const { return find(number) != 0; }
        /* How long that one is, in seconds; 0 if the fighter does not have it. */
        float lengthOf(int number) const
        {
            const uint32_t one = find(number);
            return one ? detail::peek<float>(one + 0xC) : 0.0f;
        }
        void setTime(float value) const { set<float>(0x8, value); }
        void setSpeed(float value) const
        {
            const uint32_t fighter = m_who.at();
            if (!fighter)
                return;
            const int speed = static_cast<int>(std::clamp(value, 0.0f, 10.0f) * 256);
            detail::poke<int>(fighter + 0x46C, speed);
            if (const uint32_t script = detail::peek<uint32_t>(fighter + 0x30))
                if (const uint32_t thread = detail::peek<uint32_t>(script + 0x18))
                    detail::poke<int>(thread + 0x2C, speed); /* so the attack hits at the right moment too */
        }
        void setPaused(bool on) const { mark(1, on); }
        void setMirrored(bool on) const { mark(4, on); }
        void setLoops(bool on) const { mark(8, on); }

    private:
        uint32_t find(int number) const
        {
            const uint32_t moves = m_who.moves(), lists = moves ? detail::peek<uint32_t>(moves + 0x2C) : 0;
            for (int i = 0; lists && i < std::clamp(detail::peek<int>(moves + 0x30), 0, 16); ++i)
                if (const uint32_t list = detail::peek<uint32_t>(lists + 4 * i))
                    if (const int place = number - detail::peek<int16_t>(list + 4); place >= 0 && place < detail::peek<int16_t>(list + 6))
                        if (const uint32_t one = detail::peek<uint32_t>(detail::peek<uint32_t>(list + 8) + 4 * place))
                            return one;
            return 0;
        }
        template <class Value>
        Value get(uint32_t place) const
        {
            const uint32_t moves = m_who.moves();
            return moves ? detail::peek<Value>(moves + place) : Value{};
        }
        template <class Value>
        void set(uint32_t place, Value value) const
        {
            if (const uint32_t moves = m_who.moves())
                detail::poke<Value>(moves + place, value);
        }
        void mark(uint32_t bit, bool on) const { detail::mark(m_who.moves(), bit, on); }
        detail::Who m_who;
    };

    /* A part of the body that hits, and how big it is, in meters. */
    struct HitBox
    {
        int bone;
        float size;
        Position offset{}; /* how far away from the bone, in meters; it turns with the bone */
    };
    /* A part of the body that can be hit, or that keeps the fighters apart: player.hurtBoxes and player.collisionBoxes. What you
     * change stays until the fight is left. The beast has boxes of its own. */
    class BodyBox
    {
    public:
        explicit BodyBox(uint32_t address) : m_at(address) {}
        __declspec(property(get = getBone)) int bone;                         /* -1: the whole fighter */
        __declspec(property(get = getSize, put = setSize)) float size;        /* in meters */
        __declspec(property(get = getOffset, put = setOffset)) Position offset; /* from the bone, in meters; it turns with the bone */
        __declspec(property(get = getOn, put = setOn)) bool on;
        explicit operator bool() const { return m_at != 0; }

        int getBone() const { return m_at ? detail::peek<int>(m_at + 8) : -1; }
        float getSize() const { return m_at ? detail::peek<float>(m_at + 0x2C) : 0.0f; }
        Position getOffset() const { return m_at ? detail::peek<Position>(m_at + 0x20) : Position{}; }
        bool getOn() const { return m_at && !(detail::peek<uint32_t>(m_at) & 3); }
        void setSize(float value) const
        {
            if (m_at)
                detail::change([at = m_at, value] { detail::poke<float>(at + 0x2C, (std::max)(value, 0.0f)); });
        }
        void setOffset(Position to) const
        {
            if (!m_at)
                return;
            detail::change([at = m_at, to] {
                if (detail::peek<uint32_t>(at) & 8) /* a long one: its other end comes along */
                {
                    const Position from = detail::peek<Position>(at + 0x20), end = detail::peek<Position>(at + 0x30);
                    detail::poke(at + 0x30, std::array<float, 3>{end.x + to.x - from.x, end.y + to.y - from.y, end.z + to.z - from.z});
                }
                detail::poke(at + 0x20, std::array<float, 3>{to.x, to.y, to.z}); /* the size is right behind it */
                detail::poke<uint32_t>(at, detail::peek<uint32_t>(at) & ~0x800u);  /* the mark for "right on the bone" */
            });
        }
        void setOn(bool value) const
        {
            if (m_at)
                detail::change([at = m_at, value] { detail::poke<uint32_t>(at, (detail::peek<uint32_t>(at) & ~1u) | (value ? 0u : 1u)); });
        }

    private:
        uint32_t m_at;
    };
    namespace detail
    {
        inline int hitNumber(uint32_t fighter);
    }

    /* The attack a fighter does now. */
    class CurrentAttack
    {
    public:
        explicit CurrentAttack(detail::Who who) : m_who(who) {}
        __declspec(property(get = getDamage, put = setDamage)) int damage;
        __declspec(property(get = getStrength, put = setStrength)) int strength; /* how far it pushes and how long it stuns */
        __declspec(property(get = getFramesUntilHit)) int framesUntilHit;       /* 0 from the moment it can hit */
        __declspec(property(get = getFramesHitting)) int framesHitting;         /* until it stops hitting */
        /* The hit that is on: 0 is the first one, -1 there was none yet. Only for attacks you called attack(number) for before they started. */
        __declspec(property(get = getHit)) int hit;
        __declspec(property(get = getHeight)) AttackHeight height;
        __declspec(property(get = getReaction)) HitReaction reaction;
        __declspec(property(get = getBoxes)) std::vector<HitBox> boxes; /* what hits */
        int getHit() const { return detail::hitNumber(m_who.at() & 0xFFFFFFF); }
        AttackHeight getHeight() const
        {
            const int marks = m_who.get(0x124);
            return marks & 0x100 ? AttackHeight::High : marks & 0x40 ? AttackHeight::Low : AttackHeight::Middle;
        }
        HitReaction getReaction() const
        {
            const int marks = m_who.get(0x124);
            return marks & 0x4000000 ? HitReaction::Slam : marks & 0x400000 ? HitReaction::Launch : marks & 0x200000 ? HitReaction::KnockAway
                 : marks & 0x100000  ? HitReaction::Stagger : HitReaction::Normal;
        }
        std::vector<HitBox> getBoxes() const
        {
            std::vector<HitBox> all;
            const uint32_t set = m_who.get<uint32_t>(0x37C), list = set ? detail::peek<uint32_t>(set + 0x3C) : 0;
            for (uint32_t i = 0; list && i < 20; ++i) /* room for 20 */
                if (const uint32_t box = list + 64 * i, marks = detail::peek<uint32_t>(box); marks && !(marks & 3))
                {
                    Position offset = detail::peek<Position>(box + 0x10);
                    if (detail::peek<int>(m_who.moves()) & 4) /* mirrored: the game has turned it around */
                        offset.z = -offset.z;
                    all.push_back({detail::peek<int>(box + 8), detail::peek<float>(box + 0x2C), offset});
                }
            return all;
        }
        int getDamage() const { return m_who.get(0x4F0); }
        int getStrength() const { return m_who.get(0x4F8); }
        int getFramesUntilHit() const { return (std::max)(0, m_who.get(0x4E4)) / 256; }
        int getFramesHitting() const { return (std::max)(0, m_who.get(0x4E0)) / 256; }
        void setDamage(int value) const { m_who.set<int>(0x4F0, value); }
        void setStrength(int value) const { m_who.set<int>(0x4F8, value); }

    private:
        detail::Who m_who;
    };

    /* Things that are seen on a fighter. */
    class PlayerEffects
    {
    public:
        explicit PlayerEffects(detail::Who who) : m_who(who) {}
        /* All of the world lights up in one color, without the bars, like at some special moves. */
        void flash(Color color, int frames = 20) const
        {
            detail::soon([who = m_who, color, frames] {
                const uint32_t fighter = who.at();
                const auto made = fighter ? detail::callNow(0x177730, {fighter}) : detail::Answer{};
                if (!made || !made.number)
                    return;
                const uint32_t at = static_cast<uint32_t>(made.number);
                detail::poke<int16_t>(at + 0xC, static_cast<int16_t>(std::clamp(frames / 4, 1, 300))); /* comes, stays, goes */
                detail::poke<int>(at + 8, std::clamp(frames / 2, 1, 600));
                detail::poke<int16_t>(at + 0xE, static_cast<int16_t>(std::clamp(frames / 4, 1, 300)));
                detail::poke<uint32_t>(at + 0x14, color.packed());
            });
        }
        /* A round picture that breaks into small pieces, which fly off. from, to: its color at the start and at the end.
         * size in meters, frames: how long a piece flies at most. */
        void aura(Color from, Color to, float size = 1.5f, int frames = 24) const
        {
            detail::soon([who = m_who, from, to, size, frames] {
                const uint32_t model = who.model(), first = detail::boneAt(model, 0), middle = detail::boneAt(model, 3);
                const auto made = first && middle ? detail::callNow(0x181748, {0x200}) : detail::Answer{};
                if (!made || !made.number)
                    return;
                const uint32_t at = static_cast<uint32_t>(made.number);
                using Three = std::array<float, 3>;
                detail::poke(at + 0x10, detail::peek<Three>(first + 0x20)); /* the way it lies */
                detail::poke(at + 0x20, detail::peek<Three>(first));
                detail::poke(at + 0x30, detail::peek<Three>(first + 0x10));
                detail::poke(at + 0x40, detail::peek<Three>(middle + 0x30));
                detail::poke(at + 0x50, Three{0, 0, 0});
                detail::poke<float>(at + 0x68, -0.0014f);
                detail::poke<float>(at + 0x6C, size);
                detail::poke<int16_t>(at + 0x70, 12); /* corners around, rings */
                detail::poke<int16_t>(at + 0x72, 4);
                detail::poke<int16_t>(at + 0x74, 0);
                detail::poke<int16_t>(at + 0x76, static_cast<int16_t>(std::clamp(frames, 1, 600)));
                detail::poke<int16_t>(at + 0x78, 7);
                detail::poke<float>(at + 0x7C, 0.08f); /* slowest and fastest piece */
                detail::poke<float>(at + 0x80, 0.3f);
                detail::poke<float>(at + 0x8C, 40.0f);
                detail::poke<int>(at + 0x90, 0);
                detail::poke<int16_t>(at + 0x96, 1);
                detail::poke<int>(at + 0x9C, detail::callNow(0x169F20, {0, 0, 6}).number); /* its picture */
                detail::poke<uint32_t>(at + 0xA0, from.packed());
                detail::poke<uint32_t>(at + 0xA4, to.packed());
                detail::callNow(0x104AF8, {at + 4});
            });
        }
        /* Turns invisible over that many frames. Attacking and getting hit make a fighter visible again. */
        void vanish(int frames = 30) const { fade(255 / std::clamp(frames, 1, 255), 0); }
        void appear(int frames = 30, int wait = 0) const { fade(-255 / std::clamp(frames, 1, 255), wait); }

    private:
        void fade(int perFrame, int wait) const
        {
            if (const uint32_t fighter = m_who.at())
                detail::call(0x1269A0, {fighter, perFrame, wait});
        }
        detail::Who m_who;
    };

    /* One hit of your own attack. What stands behind the = is what you get if you don't set it. */
    struct Hit
    {
        int windup = 10;    /* frames before it can hit; from the second hit on, counted from the end of the hit before */
        int active = 3;     /* frames in which it can hit */
        float hitsAt = -1;  /* the moment in the animation where it should hit, in frames: it gets faster or slower to be there
                             * right after the windup. -1: the animation plays at its normal speed */
        int damage = 10;
        int strength = 10;  /* how far it pushes, and the default for the two stuns */
        int hitStun = -1;   /* frames the other one can't move after a hit; -1: strength + 6, at least 16 */
        int guardStun = -1; /* the same after a guard; -1: strength / 2 + 5, from 10 to 24 */
        AttackHeight height = AttackHeight::Middle;
        HitReaction reaction = HitReaction::Normal;
        int opponentAnimation = -1; /* what the other one does when it gets hit, a number of its own animations; -1: as the game has it */

        using Box = HitBox;
        std::vector<Box> boxes;
        /* The body part that hits, like 10 for the right hand, and how big it is, in meters. Every hit needs at least one.
         * 0: what the game's own attacks use most: hands, arms and lower legs 0.15, head 0.25, the rest 0.2. */
        Hit &addHitBox(int bone, float size = 0, Position offset = {})
        {
            boxes.push_back({bone, size > 0 ? size : usualSize(bone), offset});
            return *this;
        }
        static float usualSize(int bone)
        {
            const bool thin = (bone >= 7 && bone <= 14) || bone == 16 || bone == 19;
            return thin ? 0.15f : bone == 6 ? 0.25f : 0.2f;
        }
    };

    /* Something a fighter shoots, for player.shoot. It hits, gets guarded and pushes like an attack, and it is gone when it
     * touches the other fighter, a wall or the floor. */
    struct Projectile
    {
        int damage = 10;
        int strength = 10;      /* how far it pushes */
        float speed = 0.12f;    /* meters per frame */
        float faster = 1;       /* the speed times this each frame; 1 stays the same */
        float slowest = 0, fastest = 1;
        float up = 0;           /* where it starts to: -90 down, 0 straight at the other fighter, 90 up */
        float falls = 0;        /* how much it is pulled down each frame, in meters; 0.004 is like a thrown ball */
        float follows = 0;      /* 0 flies straight, 1 always turns to the other fighter; 0.05 is a soft curve */
        int startsHitting = 0;  /* frames before it can hit */
        int hitsFor = 120;      /* frames after that until it is gone */
        float size = 0.2f;      /* in meters */
        AttackHeight height = AttackHeight::Middle;
        HitReaction reaction = HitReaction::Normal;
        Color color;            /* its glow; opacity 0 shows nothing, for a look of your own */
        std::function<void(Position place)> onFrame; /* runs each frame it flies, to draw something there */
    };

    /* Your own attack, for player.startAttack. */
    struct Attack
    {
        int animation = -1; /* the number of the animation it plays, always set this one */
        int recovery = 20;  /* frames after the last hit until the fighter can move again */
        std::deque<Hit> hits; /* none: it plays the whole animation once and hits nobody */
        Hit &addHit() { return hits.emplace_back(); }
    };

    namespace detail
    {
        inline std::recursive_mutex attackLock; /* the changes below can come from events.settings while the game reads them */
    }

    /* What you change in one hit of one of the game's attacks. What you don't set stays like it is. */
    struct HitChange
    {
        std::optional<int> damage;
        std::optional<int> strength;  /* how far it pushes, and how long it stuns */
        int later = 0;                /* it hits that many frames later, below 0 earlier; the hits after it move too */
        std::optional<int> active;    /* frames in which it can hit */
        std::optional<int> hitStun;   /* frames the other one can't move after a hit */
        std::optional<int> guardStun; /* the same after a guard */
        std::optional<AttackHeight> height;
        std::optional<HitReaction> reaction;
        std::optional<int> opponentAnimation; /* what the other one does when it gets hit, a number of its own animations */
        float boxSize = 1;            /* the hit boxes of the game times this */
        Position boxOffset{};         /* and moved by this, in meters */
        std::vector<Hit::Box> boxes;  /* if there is one, they are used instead of the game's */
        /* Like in Hit. The first one takes away the hit boxes of the game. */
        HitChange &addHitBox(int bone, float size = 0, Position offset = {})
        {
            const std::lock_guard<std::recursive_mutex> hold(detail::attackLock);
            boxes.push_back({bone, size > 0 ? size : Hit::usualSize(bone), offset});
            return *this;
        }
    };

    /* What you change in one of the game's attacks: fighters.get(Fighter::Nagi).attack(390).hits[2].damage = 20.
     * It counts from the next time the attack starts. */
    struct AttackChange
    {
        AttackChange() = default;
        AttackChange(const AttackChange &) = delete; /* write AttackChange &kick = ..., with the & */
        AttackChange &operator=(const AttackChange &) = delete;

        std::optional<int> animation; /* plays another one */
        float speed = 1;              /* 2 is twice as fast, with its hits and the time after them */
        struct Hits
        {
            /* The first hit is 0. */
            HitChange &operator[](int number)
            {
                const std::lock_guard<std::recursive_mutex> hold(detail::attackLock);
                return all[(std::max)(number, 0)];
            }
            std::map<int, HitChange> all;
        } hits;
        bool removed = false;
        void remove() { removed = true; } /* no button leads to it any more; player.startAttack still does it */
        void restore()                    /* everything like the game has it */
        {
            const std::lock_guard<std::recursive_mutex> hold(detail::attackLock);
            animation.reset(), speed = 1, removed = false, hits.all.clear();
        }
    };

    namespace detail
    {
        struct AttackPlace
        {
            int slot, fighter, number;
            auto operator<=>(const AttackPlace &) const = default;
        };
        inline std::map<AttackPlace, AttackChange> attackChanges;
        inline bool hookAttacks();
    }

    namespace detail
    {
        /* The sizes of a fighter's bones; the game gives them back when it changes the model, so they are set every frame. */
        struct Sizes
        {
            struct One
            {
                float now = 1, wanted = 1, step = 0;
            };
            std::map<int, One> bones;
            int look = 0; /* 1 big head, 2 small, 3 big hands */
        };
        inline Sizes sizes[4];
        inline Sizes &sizesOf(const Who &who) { return sizes[who.index + (who.second ? 2 : 0)]; }

        inline void resize(const Who &who, int bone, float size, int frames)
        {
            Sizes::One &one = sizesOf(who).bones[bone];
            one.wanted = std::clamp(size, 0.01f, 20.0f);
            one.step = (one.wanted - one.now) / static_cast<float>((std::max)(frames, 1));
        }
        /* The numbers of the game's own switches for it, out of the fighters' scripts. */
        inline void setLook(const Who &who, int look, bool on)
        {
            static const std::vector<std::pair<int, float>> looks[] = {
                {},
                {{3, 0.9f}, {6, 2.0f}, {10, 1.75f}, {14, 1.75f}, {17, 1.5f}, {20, 1.5f}, {21, 1.5f}},
                {{3, 0.5f}, {5, 1.5f}, {6, 2.5f}, {10, 2.5f}, {14, 2.5f}, {17, 2.5f}, {20, 2.5f}, {21, 1.5f}},
                {{5, 1.4f}, {6, 0.8f}, {8, 1.2f}, {9, 0.6f}, {10, 2.0f}, {12, 1.2f}, {13, 0.6f}, {14, 2.0f}}};
            Sizes &all = sizesOf(who);
            if (!on && all.look != look)
                return;
            for (const auto &[bone, size] : looks[all.look])
                resize(who, bone, 1, 1);
            all.look = on ? look : 0;
            for (const auto &[bone, size] : looks[all.look])
                resize(who, bone, size, 1);
        }
        inline void keepSizes()
        {
            for (int i = 0; i < 4; ++i)
            {
                const Who who{i & 1, i > 1};
                if (sizes[i].bones.empty())
                    continue;
                const uint32_t model = who.model();
                for (auto one = sizes[i].bones.begin(); one != sizes[i].bones.end();)
                {
                    Sizes::One &size = one->second;
                    size.now = std::abs(size.wanted - size.now) <= std::abs(size.step) + 0.0001f ? size.wanted : size.now + size.step;
                    if (const uint32_t at = boneRecord(model, one->first))
                        poke(at + 0x20, std::array<float, 3>{size.now, size.now, size.now});
                    one = size.now == 1 && size.wanted == 1 ? sizes[i].bones.erase(one) : std::next(one);
                }
            }
        }
    }

    /* The size of a fighter's body. bigHead, small and bigHands: one at a time. */
    namespace detail
    {
        /* A model of the mod's on a bone. The game keeps it as one more piece of the fighter's model. */
        struct Hat
        {
            Who who;
            std::string path;
            int bone = 6;
            Position place, turn;
            float size = 1;
            bool shown = true, onBeast = true, gone = false, changed = true;
            int number = 0;     /* of the piece */
            uint32_t body = 0;  /* the fighter's model it hangs on, and the model itself; both only for this frame */
            uint32_t model = 0;
            uint32_t failed = 0; /* the fighter's model it could not be put on */
        };
        inline std::deque<std::shared_ptr<Hat>> hats;
        constexpr uint32_t kHeap = 0x3EDEB8;

        inline uint32_t pieceOf(uint32_t body, int number)
        {
            uint32_t at = peek<uint32_t>(body + 0x28);
            for (int i = 0; i < 64 && at >= 0x100000 && at < 0x10000000; ++i, at = peek<uint32_t>(at + 8))
            {
                const uint32_t piece = peek<uint32_t>(at);
                if (piece < 0x100000)
                    return 0;
                if (peek<int>(piece + 0x2C) == number)
                    return piece;
            }
            return 0;
        }
        /* Bytes from the PC into the game's own memory; 0 if there is no room. */
        inline uint32_t toHeap(const void *bytes, uint32_t size)
        {
            const uint32_t place = static_cast<uint32_t>(callNow(0x103B08, {kHeap, size}).number);
            return place && api->write_memory(place, bytes, size) ? place : 0;
        }

        using Turned = std::array<std::array<float, 3>, 3>; /* right, up and forward */
        inline Turned times(const Turned &a, const Turned &b)
        {
            Turned made{};
            for (size_t i = 0; i < 3; ++i)
                for (size_t k = 0; k < 3; ++k)
                    for (size_t n = 0; n < 3; ++n)
                        made[i][k] += a[i][n] * b[n][k];
            return made;
        }
        /* How a bone lies when the fighter stands straight, as in its file. */
        inline Turned restOf(uint32_t body, int bone)
        {
            Turned all{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
            const uint32_t bones = peek<uint32_t>(body + 0x64), record = boneRecord(body, bone), part = record ? peek<uint32_t>(record + 0xD8) : 0;
            std::map<uint32_t, uint32_t> records; /* by frame */
            for (int i = 0; i < peek<int>(body + 0x60) && i < 256; ++i)
                if (const uint32_t one = peek<uint32_t>(bones + 0xE0 * i + 0xD8))
                    records[peek<uint32_t>(one + 0xC)] = bones + 0xE0 * i;
            uint32_t frame = part ? peek<uint32_t>(part + 0xC) : 0;
            for (int i = 0; i < 64 && records.count(frame); ++i, frame = peek<uint32_t>(frame + 4))
            {
                Turned own{};
                for (uint32_t row = 0; row < 3; ++row)
                    own[row] = peek<std::array<float, 3>>(records[frame] + 0x90 + 0x10 * row);
                all = times(all, own);
            }
            return all;
        }
        /* In degrees: nods forward, turns around, leans to the side. */
        inline Turned turnedBy(Position turn)
        {
            const auto rad = [](float degrees) { return degrees * 3.14159265f / 180; };
            const float sx = std::sin(rad(turn.x)), cx = std::cos(rad(turn.x)), sy = std::sin(rad(turn.y)), cy = std::cos(rad(turn.y)),
                        sz = std::sin(rad(turn.z)), cz = std::cos(rad(turn.z));
            const Turned x{{{1, 0, 0}, {0, cx, sx}, {0, -sx, cx}}}, y{{{cy, 0, -sy}, {0, 1, 0}, {sy, 0, cy}}}, z{{{cz, sz, 0}, {-sz, cz, 0}, {0, 0, 1}}};
            return times(times(x, z), y);
        }
        inline void placeHat(const Hat &hat)
        {
            const uint32_t clump = peek<uint32_t>(hat.model + 0x38), frame = clump ? peek<uint32_t>(clump + 4) : 0;
            if (!frame)
                return;
            const Turned rest = restOf(hat.body, hat.bone);
            Turned back{}; /* the other way round */
            for (size_t i = 0; i < 3; ++i)
                for (size_t k = 0; k < 3; ++k)
                    back[i][k] = rest[k][i];
            const Turned way = times(turnedBy(hat.turn), back);
            /* the fighter's right is on the left of its file */
            const Turned place = times({{{-hat.place.x, hat.place.y, hat.place.z}, {}, {}}}, back);
            std::array<float, 16> made{};
            for (size_t i = 0; i < 3; ++i)
                for (size_t k = 0; k < 3; ++k)
                    made[i * 4 + k] = way[i][k] * hat.size;
            made[12] = place[0][0], made[13] = place[0][1], made[14] = place[0][2];
            poke(frame + 0x10, made); /* the zeros next to the directions say that it is no plain matrix */
            callNow(0x2931C8, {frame});
        }
        /* A number for a model of the mod's, out of the mod, the file and the bone. */
        inline int modelNumber(const std::string &path, int bone)
        {
            uint32_t sum = 2166136261u;
            for (const char letter : std::string(api->mod_dir) + "|" + path + "|" + std::to_string(bone))
                sum = (sum ^ static_cast<uint8_t>(letter)) * 16777619u;
            return static_cast<int>((sum & 0x3FFFFFFF) | 0x20000000);
        }
        /* Loads the model, if that is not done yet, and makes a copy for the caller; 0 if that did not work. what: for the log. */
        inline uint32_t loadModel(const std::string &path, int bone, int number, const std::string &what)
        {
            const std::string name = "h" + [&] { char text[12]; std::snprintf(text, sizeof text, "%08x", static_cast<unsigned>(number)); return std::string(text); }();
            static const uint32_t shortName = since(19)->mod_memory(64), longName = shortName + 32;
            const std::string file = name + ".dff";
            api->write_memory(shortName, name.c_str(), static_cast<uint32_t>(name.size() + 1));
            api->write_memory(longName, file.c_str(), static_cast<uint32_t>(file.size() + 1));
            const auto call = [](uint32_t address, std::initializer_list<int64_t> numbers) { return static_cast<uint32_t>(callNow(address, numbers).number); };
            if (!call(0x10E278, {longName}))
            {
                uint32_t size = 0, textureSize = 0;
                const void *const shape = since(19)->model_file(path.c_str(), bone, 0, &size);
                if (!shape)
                    return 0;
                const void *const textures = api->model_file(path.c_str(), bone, 1, &textureSize);
                uint32_t collection = 0;
                if (const uint32_t raw = textures ? toHeap(textures, textureSize) : 0)
                {
                    collection = call(0x10F1C8, {0, raw});
                    callNow(0x103A30, {kHeap, raw});
                }
                const uint32_t raw = toHeap(shape, size), before = call(0x299F80, {});
                if (!raw)
                    return worked(0, (what + ": no room in the PS2's memory,").c_str(), path);
                if (collection)
                    callNow(0x299F98, {collection});
                const uint32_t made = call(0x10F368, {0, raw});
                callNow(0x299F98, {before});
                callNow(0x103A30, {kHeap, raw});
                const uint32_t entry = made ? call(0x10E1B0, {longName}) : 0;
                if (!entry)
                    return worked(0, (what + ": the game could not read").c_str(), path);
                poke<uint32_t>(entry, 1); /* a model */
                poke<uint32_t>(entry + 0x24, made);
                poke<uint32_t>(entry + 0x38, collection);
            }
            const uint32_t marks = peek<uint32_t>(0x3F0018); /* for the files that get loaded now */
            poke<uint32_t>(0x3F0018, 0);
            const uint32_t model = call(0x110828, {shortName, 0, 1});
            poke<uint32_t>(0x3F0018, marks);
            if (!model)
                return worked(0, (what + ": the game could not make").c_str(), path);
            /* what the game does for models that have an animation: ties the bone to its place, and lists it again */
            callNow(0x25BBA8, {peek<uint32_t>(model + 0x4C)});
            callNow(0x103A30, {kHeap, peek<uint32_t>(model + 0x58)});
            callNow(0x10FBB0, {model, 0});
            callNow(0x111BE8, {model, 0});
            return model;
        }
        /* Hangs a copy of the model on the fighter. */
        inline bool hang(Hat &hat)
        {
            const uint32_t model = loadModel(hat.path, hat.bone, hat.number, "attachModel");
            if (!model)
                return false;
            callNow(0x110D28, {hat.body, model, hat.number});
            callNow(0x1113F0, {hat.body, hat.bone, model});
            hat.model = model;
            return true;
        }
    }

    /* A model that hangs on a fighter's bone. Right, up and forward are those of the fighter when it stands straight;
     * the model moves and turns with the bone. */
    class Attached
    {
    public:
        explicit Attached(std::shared_ptr<detail::Hat> hat) : m_hat(std::move(hat)) {}
        /* How far it is away from the bone, in meters: to the fighter's right, up and forward. */
        const Attached &move(float right, float up, float forward) const { return set([=](detail::Hat &hat) { hat.place = {right, up, forward}; }); }
        /* In degrees: nods forward, turns around, leans to the side. */
        const Attached &turn(float x, float y, float z) const { return set([=](detail::Hat &hat) { hat.turn = {x, y, z}; }); }
        /* 1 is as big as in its file. */
        const Attached &size(float times) const { return set([=](detail::Hat &hat) { hat.size = times; }); }
        const Attached &hide() const { return set([](detail::Hat &hat) { hat.shown = false; }); }
        const Attached &show() const { return set([](detail::Hat &hat) { hat.shown = true; }); }
        /* false: not while the fighter is a beast. */
        const Attached &onBeast(bool shown) const { return set([=](detail::Hat &hat) { hat.onBeast = shown; }); }
        /* Takes it off for good. */
        void remove() const { set([](detail::Hat &hat) { hat.gone = true; }); }

    private:
        template <class Change>
        const Attached &set(Change how) const
        {
            detail::change([hat = m_hat, how] { how(*hat), hat->changed = true; });
            return *this;
        }
        std::shared_ptr<detail::Hat> m_hat;
    };

    class Looks
    {
    public:
        explicit Looks(detail::Who who) : m_who(who) {}
        __declspec(property(get = getBigHead, put = setBigHead)) bool bigHead;    /* big head, hands and feet */
        __declspec(property(get = getSmall, put = setSmall)) bool small;          /* half the body, big head, hands and feet */
        __declspec(property(get = getBigHands, put = setBigHands)) bool bigHands; /* and thin lower arms */
        /* Makes a part of the body bigger or smaller: 6 head, 10 right hand, 14 left hand and so on. 1 is normal. */
        void boneSize(int bone, float size, int frames = 1) const
        {
            detail::since(18);
            detail::change([who = m_who, bone, size, frames] { detail::resize(who, bone, size, frames); });
        }
        /* Hangs a model from your mod's folder on a bone (6 head, 10 right hand, 14 left hand): hats, weapons, wings. An
         * .obj with its .mtl and pictures. It stays until the match is left. */
        Attached attachModel(const std::string &path, int bone) const
        {
            detail::since(19);
            const auto hat = std::make_shared<detail::Hat>();
            hat->who = m_who, hat->path = path, hat->bone = bone;
            detail::change([hat] { detail::hats.push_back(hat); });
            return Attached(hat);
        }
        /* Turns the movement of a loose part (hair, a tail, clothes) on or off. It stays visible. */
        void loosePart(int part, bool moves) const
        {
            if (const uint32_t fighter = m_who.at())
                detail::call(moves ? 0x1C0F30 : 0x1C0F90, {m_who.model(), fighter, part, 1});
        }

        bool getBigHead() const { return detail::sizesOf(m_who).look == 1; }
        bool getSmall() const { return detail::sizesOf(m_who).look == 2; }
        bool getBigHands() const { return detail::sizesOf(m_who).look == 3; }
        void setBigHead(bool on) const { set(1, on); }
        void setSmall(bool on) const { set(2, on); }
        void setBigHands(bool on) const { set(3, on); }

    private:
        void set(int look, bool on) const
        {
            detail::since(18);
            detail::change([who = m_who, look, on] { detail::setLook(who, look, on); });
        }
        detail::Who m_who;
    };

    /* The abilities of career, in any fight. The game sets them again at the start of each round. */
    class Abilities
    {
    public:
        explicit Abilities(detail::Who who) : m_who(who) {}
        __declspec(property(get = getGround, put = setGround)) bool groundDamage; /* these five: 1.5 times the damage */
        __declspec(property(get = getAir, put = setAir)) bool airDamage;
        __declspec(property(get = getPunch, put = setPunch)) bool punchDamage;
        __declspec(property(get = getKick, put = setKick)) bool kickDamage;
        __declspec(property(get = getBeast, put = setBeast)) bool beastDamage;
        __declspec(property(get = getScratch, put = setScratch)) bool scratchDamage; /* 2 times */
        __declspec(property(get = getThrows, put = setThrows)) bool widerThrows;
        __declspec(property(get = getCancel, put = setCancel)) bool throwAtCancel;
        __declspec(property(get = getHyperJump, put = setHyperJump)) bool hyperJump;
        __declspec(property(get = getAirCancel, put = setAirCancel)) bool airCancel;
        __declspec(property(get = getWeightUp, put = setWeightUp)) bool weightUp;       /* 2 times */
        __declspec(property(get = getWeightDown, put = setWeightDown)) bool weightDown; /* half */
        __declspec(property(get = getHuman, put = setHuman)) bool fasterHuman;          /* these three: 1.5 times the speed */
        __declspec(property(get = getFasterBeast, put = setFasterBeast)) bool fasterBeast;
        __declspec(property(get = getHyper, put = setHyper)) bool fasterHyperBeast;

#define BR4_ABILITY(name, place, value)                              \
    bool get##name() const { return m_who.get(place) != 0; }         \
    void set##name(bool on) const { m_who.set<int>(place, on ? value : 0); }
        BR4_ABILITY(Ground, 0x1C0, 384)
        BR4_ABILITY(Air, 0x1C4, 384)
        BR4_ABILITY(Punch, 0x1C8, 384)
        BR4_ABILITY(Kick, 0x1CC, 384)
        BR4_ABILITY(Beast, 0x1D0, 384)
        BR4_ABILITY(Scratch, 0x1E8, 512)
        BR4_ABILITY(Throws, 0x23C, 512)
        BR4_ABILITY(Cancel, 0x240, 1)
        BR4_ABILITY(HyperJump, 0x2D0, 1)
        BR4_ABILITY(AirCancel, 0x2D4, 1)
        BR4_ABILITY(WeightUp, 0x2D8, 1)
        BR4_ABILITY(WeightDown, 0x2DC, 1)
        BR4_ABILITY(Human, 0x2E0, 1)
        BR4_ABILITY(FasterBeast, 0x2E4, 1)
        BR4_ABILITY(Hyper, 0x2E8, 1)
#undef BR4_ABILITY

    private:
        detail::Who m_who;
    };

    /* ---------------------------------------------------------------- your own inputs and strings */

    namespace detail
    {
        /* One part of a written input: directions one after the other, then the buttons that are pressed together with the last. */
        struct Press
        {
            std::vector<int> ways; /* as on a number pad */
            uint32_t buttons = 0;
        };

        /* "22P+K" or "6PP" as such parts; throws if it is not an input. */
        inline std::vector<Press> parseInput(const std::string &text)
        {
            std::vector<Press> all(1);
            bool together = false;
            for (const char letter : text)
            {
                if (letter == ' ' || letter == ',')
                {
                    if (all.back().buttons)
                        all.emplace_back();
                    together = false;
                    continue;
                }
                if (letter == '+')
                {
                    together = true;
                    continue;
                }
                if (letter >= '1' && letter <= '9')
                {
                    if (all.back().buttons)
                        all.emplace_back();
                    all.back().ways.push_back(letter - '0');
                    together = false;
                    continue;
                }
                const uint32_t button = letter == 'P' || letter == 'p'   ? static_cast<uint32_t>(FightButton::Punch)
                                        : letter == 'K' || letter == 'k' ? static_cast<uint32_t>(FightButton::Kick)
                                        : letter == 'B' || letter == 'b' ? static_cast<uint32_t>(FightButton::Beast)
                                        : letter == 'G' || letter == 'g' ? static_cast<uint32_t>(FightButton::Guard)
                                                                         : 0u;
                if (!button)
                    throw std::runtime_error("the input \"" + text + "\" has a letter that is not P, K, B or G");
                if (all.back().buttons && !together)
                    all.emplace_back();
                all.back().buttons |= button;
                together = false;
            }
            if (!all.back().buttons && all.back().ways.empty())
                all.pop_back();
            if (all.empty())
                throw std::runtime_error("an input is empty");
            return all;
        }

        /* What a fighter held and pressed in the last two seconds, 0 is now. */
        class History
        {
        public:
            void add(uint32_t held, uint32_t pressed)
            {
                m_last.push_front({way(held), held, pressed});
                if (m_last.size() > 120)
                    m_last.pop_back();
            }
            void clear() { m_last.clear(); }

            /* Did this input end in this frame, all of it within that many frames? */
            bool ends(const std::vector<Press> &input, int frames) const
            {
                int at = 0;
                const int size = static_cast<int>((std::min)(m_last.size(), static_cast<size_t>((std::max)(frames, 1))));
                for (size_t part = input.size(); part-- > 0;)
                {
                    const Press &want = input[part];
                    const bool last = part + 1 == input.size();
                    if (want.buttons)
                    {
                        while (at < size && !pressedAt(want.buttons, at))
                        {
                            if (last)
                                return false; /* it has to end now */
                            ++at;
                        }
                        if (at >= size)
                            return false;
                    }
                    for (size_t i = want.ways.size(); i-- > 0;)
                    {
                        const bool first = i + 1 == want.ways.size();
                        const int from = at;
                        /* the direction next to the button may be let go up to 5 frames before it */
                        while (at < size && m_last[at].way != want.ways[i])
                            if (++at - from > 5 && first && want.buttons)
                                return false;
                        if (at >= size || (first && last && !want.buttons && at != 0))
                            return false;
                        while (at < size && m_last[at].way == want.ways[i])
                            ++at; /* to where it began */
                        if (first && last && !want.buttons && at != 1)
                            return false;
                    }
                    if (want.ways.empty())
                        ++at;
                }
                return true;
            }

        private:
            struct Frame
            {
                int way;
                uint32_t held, pressed;
            };
            static int way(uint32_t held)
            {
                const int side = (held & 1 ? 1 : 0) - (held & 2 ? 1 : 0), height = (held & 4 ? 1 : 0) - (held & 8 ? 1 : 0);
                return 5 + side + 3 * height;
            }
            /* All of them held, and each pressed in the last 3 frames, one of them right then. */
            bool pressedAt(uint32_t buttons, int at) const
            {
                uint32_t open = 0;
                for (const uint32_t one : {16u, 32u, 64u, static_cast<uint32_t>(FightButton::Guard)})
                    if (buttons & one)
                        open |= one;
                bool now = false;
                for (const uint32_t one : {16u, 32u, 64u, static_cast<uint32_t>(FightButton::Guard)})
                {
                    if (!(open & one))
                        continue;
                    now = now || (m_last[at].pressed & one);
                    bool found = false;
                    for (int i = at; i < at + 3 && i < static_cast<int>(m_last.size()); ++i)
                        found = found || (m_last[i].pressed & one);
                    if (!found || !(m_last[at].held & one))
                        return false;
                }
                return now;
            }
            std::deque<Frame> m_last;
        };

        inline int length(const std::vector<Press> &input)
        {
            int steps = 0;
            for (const Press &one : input)
                steps += static_cast<int>(one.ways.size()) + 1;
            return steps;
        }

        struct OwnMove
        {
            Fighter fighter;
            int slot = 0; /* only for who was chosen with this slot of character select, whoever the fighter is */
            std::string text;
            std::vector<Press> input;
            int frames;
            bool needsBeast = false;
            std::function<void(Player &)> run;
            std::function<void(Player &, bool)> ended;
        };
        inline constexpr int kCarrier = 0; /* the game's attack that own attacks run in: the normal punch */
        inline void startOwn(int index, const Attack &attack);
        inline void shootFrom(Who who, const Projectile &what, int bone);
        struct OwnStep
        {
            std::string text;
            std::vector<Press> input;
            int attack, latest = 10, earliest = 1;
            std::shared_ptr<Attack> own; /* or this one, then attack is the one it runs in */
        };
        struct OwnCombo
        {
            Fighter fighter;
            int slot = 0; /* only for who was chosen with this slot of character select, whoever the fighter is */
            std::vector<std::shared_ptr<OwnStep>> steps;
        };
        inline std::vector<std::shared_ptr<OwnMove>> ownMoves;
        inline std::vector<std::shared_ptr<OwnCombo>> ownCombos;

        /* What of that one player does now. */
        struct Doing
        {
            History history;
            uint32_t fighter = 0;

            std::shared_ptr<OwnMove> move;
            int moveAction = 0, movePose = 0, poseBefore = 0, still = 0, age = 0;
            float poseTime = 0;

            std::vector<std::shared_ptr<OwnCombo>> combos; /* those that still fit */
            size_t step = 0;
            int attack = -1, since = 0, after = -1; /* after: frames after its last hit, -1 before */
            bool hitting = false, started = false;
            std::shared_ptr<OwnStep> next; /* pressed, waits for its time */
        };
        inline Doing doing[2];
    }

    /* One of a fighter's special moves, or one that you added. */
    class SpecialMove
    {
    public:
        __declspec(property(get = getAttack)) int attack;                          /* the attack it starts, its action is this + 144; -1 for one of yours */
        __declspec(property(get = getInput, put = setInput)) std::string input;     /* like 236P, see documentation/moddingapi/inputs.md */
        __declspec(property(get = getFrames, put = setFrames)) int frames;          /* how many you have for all of it */
        __declspec(property(get = getNeedsBeast, put = setNeedsBeast)) bool needsBeast; /* only as a beast */
        /* Runs when a move of yours is over. finished: false if something cut it off, like getting hit. */
        const SpecialMove &onEnd(std::function<void(Player &player, bool finished)> run) const
        {
            m_own->ended = std::move(run);
            return *this;
        }

        SpecialMove() : m_own(std::make_shared<detail::OwnMove>()) {}
        SpecialMove(int attack, std::string input, int frames, bool needsBeast) : m_attack(attack), m_own(std::make_shared<detail::OwnMove>())
        {
            m_own->text = std::move(input), m_own->frames = frames, m_own->needsBeast = needsBeast;
        }
        explicit SpecialMove(std::shared_ptr<detail::OwnMove> own) : m_own(std::move(own)) {}
        int getAttack() const { return m_attack; }
        std::string getInput() const { return m_own->text; }
        int getFrames() const { return m_own->frames; }
        bool getNeedsBeast() const { return m_own->needsBeast; }
        void setInput(const std::string &text) const { m_own->input = detail::parseInput(text), m_own->text = text; }
        void setFrames(int count) const { m_own->frames = count; }
        void setNeedsBeast(bool needs) const { m_own->needsBeast = needs; }

    private:
        int m_attack = -1;
        std::shared_ptr<detail::OwnMove> m_own;
    };

    /* One step of a string. The first one does not use latest and earliest. */
    class ComboStep
    {
    public:
        explicit ComboStep(std::shared_ptr<detail::OwnStep> own) : m_own(std::move(own)) {}
        __declspec(property(get = getInput)) std::string input;
        __declspec(property(get = getAttack)) int attack;
        /* How many frames after the last hit of the attack before you can still press it; -1: until that attack is over. */
        __declspec(property(get = getLatest, put = setLatest)) int latest;
        /* How many frames after that last hit this attack starts at the earliest. Pressing sooner is fine, it waits. */
        __declspec(property(get = getEarliest, put = setEarliest)) int earliest;
        std::string getInput() const { return m_own->text; }
        int getAttack() const { return m_own->attack; }
        int getLatest() const { return m_own->latest; }
        int getEarliest() const { return m_own->earliest; }
        void setLatest(int frames) const { m_own->latest = frames; }
        void setEarliest(int frames) const { m_own->earliest = (std::max)(frames, 0); }

    private:
        std::shared_ptr<detail::OwnStep> m_own;
    };

    /* A string of your own: every press is its own attack, and it stops when you stop pressing. */
    class Combo
    {
    public:
        explicit Combo(std::shared_ptr<detail::OwnCombo> own) : m_own(std::move(own)) {}
        /* What to press and your own attack it does. The first step is how the string starts. */
        ComboStep add(const std::string &input, const Attack &attack) const
        {
            const ComboStep step = add(input, detail::kCarrier);
            m_own->steps.back()->own = std::make_shared<Attack>(attack);
            return step;
        }
        /* The same with one of the game's attacks, by its number. */
        ComboStep add(const std::string &input, int attack) const
        {
            auto step = std::make_shared<detail::OwnStep>();
            step->text = input, step->input = detail::parseInput(input), step->attack = attack;
            m_own->steps.push_back(step);
            return ComboStep(step);
        }
        __declspec(property(get = getSteps)) std::vector<ComboStep> steps;
        std::vector<ComboStep> getSteps() const
        {
            std::vector<ComboStep> all;
            for (const auto &one : m_own->steps)
                all.emplace_back(one);
            return all;
        }

    private:
        std::shared_ptr<detail::OwnCombo> m_own;
    };

    namespace detail
    {
        /* An input list of the game, as numbers and letters. */
        inline std::string inputText(uint32_t steps)
        {
            struct Step
            {
                int16_t need, allowed, kind;
                uint16_t mask, value;
            };
            std::string text;
            for (int i = 0; i < 16 && steps; ++i)
            {
                const Step step = peek<Step>(steps + 10 * i);
                if (step.kind == 0)
                    break;
                if (step.kind == 99) /* only asks for an ability */
                    continue;
                static constexpr std::pair<int, char> way[] = {{1, '6'}, {2, '4'}, {4, '8'}, {8, '2'}, {5, '9'}, {6, '7'}, {9, '3'}, {10, '1'}};
                for (const auto &[bits, digit] : way)
                    if ((step.value & 15) == bits)
                        text += digit;
                std::string letters;
                for (const auto &[bit, letter] : {std::pair{16, 'P'}, {32, 'K'}, {64, 'B'}, {512, 'G'}})
                    if (step.value & bit)
                        letters += (letters.empty() ? "" : "+") + std::string(1, letter);
                text += letters;
            }
            return text;
        }
        /* Those of a fighter; attack is only that one, or -1 for all. */
        inline std::vector<SpecialMove> specialMoves(uint32_t fighter, int attack = -1)
        {
            std::vector<SpecialMove> all;
            uint32_t list = fighter ? peek<uint32_t>(fighter + 0x788) : 0;
            const uint32_t script = list ? peek<uint32_t>(fighter + 0x30) : 0, file = script ? peek<uint32_t>(script + 0x18) : 0;
            const uint32_t base = file ? peek<uint32_t>(file + 0x5C) : 0; /* the inputs are places in 0000.seq */
            if (!base)
                return all;
            for (int i = 0; i < 128 && list; ++i, list += 20)
            {
                const uint32_t flags = peek<uint32_t>(list);
                if (!flags)
                    break;
                const int number = peek<int16_t>(list + 4);
                if (attack < 0 || number == attack)
                    all.push_back({number, inputText(base + peek<uint32_t>(list + 0x10)), peek<int16_t>(list + 8), (flags & 0x80000) != 0});
            }
            return all;
        }
    }

    class Player
    {
    public:
        explicit Player(int index, bool second = false) : m_who{index, second} {}
        Player(const Player &) = delete;
        Player &operator=(const Player &) = delete;
        explicit operator bool() const { return m_who.at() != 0; } /* false: not there */

        /* Its parts. */
        const detail::Who m_who;
        const RawState rawState{m_who};
        const PlayerInput input{m_who};
        const Animation animation{m_who};
        const CurrentAttack attack{m_who};
        const PlayerEffects effects{m_who};
        const Looks looks{m_who};
        const Abilities abilities{m_who};

        /* Who it is; only to read. */
        __declspec(property(get = getId)) int id; /* 1 or 2 */
        __declspec(property(get = getFighter)) Fighter fighter;
        __declspec(property(get = getName)) std::string name;
        __declspec(property(get = getSlot)) int slot; /* the id of the slot it was chosen with: tells your character from the fighter it is based on */
        __declspec(property(get = getIsComputer)) bool isComputer;
        __declspec(property(get = getPartner)) Player &partner; /* the second fighter on the same side; if (player.partner) asks if there is one */

        /* Read and change them like normal numbers. Changing them does nothing once the player is knocked out. */
        __declspec(property(get = getHealth, put = setHealth)) int health;
        __declspec(property(get = getMaxHealth, put = setMaxHealth)) int maxHealth; /* until the next round */
        __declspec(property(get = getBeast, put = setBeast)) int beast;
        __declspec(property(get = getMaxBeast, put = setMaxBeast)) int maxBeast; /* until the next round */
        __declspec(property(get = getLastDamage)) int lastDamage;
        __declspec(property(get = getKnockedOut)) bool knockedOut;
        __declspec(property(get = getRoundsWon)) int roundsWon;
        __declspec(property(get = getIsBeast)) bool isBeast;

        void heal(int amount) const { act(0x13A650, amount); }
        void hurt(int amount) const { act(0x13AA28, amount); }
        void addBeast(int amount) const { act(0x13A538, amount); }     /* or takes it, with a minus */
        void healthToBeast(int amount) const { act(0x13AD50, amount); } /* bit by bit: every frame */
        void knockOut() const
        {
            if (const uint32_t fighter = m_who.at())
                detail::call(0x13ABB8, {fighter});
        }
        /* Into the beast, or back to human. quiet: going back without the effect and the sound; into it is always quiet. */
        void beastMode(bool on = true, bool quiet = false) const
        {
            detail::soon([who = m_who, on, quiet] {
                const uint32_t fighter = who.at();
                const bool now = fighter && (detail::peek<int>(fighter + 0x20) & 0xF0) != 0;
                if (!fighter || now == on)
                    return;
                if (on)
                    detail::callNow(0x129ED8, {fighter, 0x11});
                else
                    detail::callNow(0x12A2F8, {fighter, quiet ? 23 : 20, 0});
            });
        }

        __declspec(property(get = getStrength, put = setStrength)) int strength; /* damage it deals x strength / 256; each fighter has an own number */
        __declspec(property(get = getDefense, put = setDefense)) int defense;    /* damage it takes x defense / 256; the same */
        __declspec(property(get = getWeight, put = setWeight)) int weight;       /* heavy ones fly less far, but walls hurt them more */

        __declspec(property(get = getPosition, put = setPosition)) Position position;
        __declspec(property(get = getDirection, put = setDirection)) int direction; /* 0 to 65535 is once around */
        __declspec(property(get = getDistance)) float distance;                     /* to the other fighter */
        __declspec(property(get = getFallSpeed, put = setFallSpeed)) float fallSpeed;
        /* Where a bone is: 6 head, 10 right hand, 14 left hand and so on. */
        Position bone(int number) const
        {
            const uint32_t at = detail::boneAt(m_who.model(), number);
            return at ? detail::peek<Position>(at + 0x30) : Position{};
        }
        void launch(float up, float forward = 0) const
        {
            m_who.set<float>(0x410, up);
            m_who.set<float>(0x41C, forward);
        }

        /* What it does now. If several are true at once, the one that comes first in PlayerState. */
        PlayerState getState() const
        {
            for (int one = 1; one <= static_cast<int>(PlayerState::AttackGuarded); ++one)
                if (getState(static_cast<PlayerState>(one)))
                    return static_cast<PlayerState>(one);
            return PlayerState::None;
        }
        /* Is this one true now, whatever else is. */
        bool getState(PlayerState state) const
        {
            const uint32_t now = m_who.get<uint32_t>(0x118), more = m_who.get<uint32_t>(0x11C);
            switch (state)
            {
            case PlayerState::Thrown: return (now & 0x100000) != 0;
            case PlayerState::Throwing: return (now & 0x40000000) != 0;
            case PlayerState::Lying: return (now & 0x30000) != 0;
            case PlayerState::GettingUp: return (now & 0x40000) != 0;
            case PlayerState::SafeLanding: return (now & 0x40) != 0;
            case PlayerState::Flying: return (now & 0x2000080) != 0;
            case PlayerState::Hurt: return (now & 0x8000) != 0;
            case PlayerState::Dodging: return (now & 0x400000) != 0;
            case PlayerState::Guarding: return (now & 0x10000000) != 0;
            case PlayerState::Attacking: return (now & 0x80000000) != 0;
            case PlayerState::SideStepping: return (now & 0x200) != 0;
            case PlayerState::Running: return (now & 0x8) != 0;
            case PlayerState::WalkingForward: return (now & 0x2) != 0;
            case PlayerState::WalkingBack: return (now & 0x4) != 0;
            case PlayerState::Falling: return (now & 0x2000) != 0;
            case PlayerState::Jumping: return (now & 0x1000) != 0;
            case PlayerState::InAir: return (more & 0x80) != 0;
            case PlayerState::Crouching: return (now & 0x10) != 0;
            case PlayerState::Standing: return (now & 0x1) != 0;
            case PlayerState::AttackHit: return (more & 0x8) != 0;
            case PlayerState::AttackGuarded: return (more & 0x20) != 0;
            default: return false;
            }
        }
        __declspec(property(get = getAction)) int action;         /* 144 and up are attacks */
        __declspec(property(get = getLastAction)) int lastAction; /* the one before */
        /* An attack by its number, also ones no button leads to; any other action: a jump, getting up. */
        void startAttack(int attack) const { startAction(attack + 144); }
        /* Where it can be hit, a list. */
        __declspec(property(get = getHurtBoxes)) std::vector<BodyBox> hurtBoxes;
        /* What keeps it from walking through the other fighter while both stand. */
        __declspec(property(get = getCollisionBoxes)) std::vector<BodyBox> collisionBoxes;
        std::vector<BodyBox> getHurtBoxes() const { return bodyBoxes(0x380, 0); }
        std::vector<BodyBox> getCollisionBoxes() const { return bodyBoxes(0x384, 6); } /* the first six are for walls, the floor and the air */
        std::vector<BodyBox> bodyBoxes(uint32_t place, int first) const
        {
            std::vector<BodyBox> all;
            const uint32_t set = m_who.get<uint32_t>(place), list = set ? detail::peek<uint32_t>(set + 0x3C) : 0;
            for (int i = first; list && i < std::clamp(detail::peek<int>(set + 0x34), 0, 64); ++i)
                if (detail::peek<uint32_t>(list + 64 * i) & 0x3C) /* the others are empty places */
                    all.emplace_back(list + 64 * i);
            return all;
        }
        /* The numbers of all attacks its script has something for, throws and parts of strings too. Empty outside a fight. */
        __declspec(property(get = getAttacks)) std::vector<int> attacks;
        std::vector<int> getAttacks() const
        {
            const uint32_t script = m_who.get<uint32_t>(0x30), thread = script ? detail::peek<uint32_t>(script + 0x18) : 0;
            const uint32_t file = thread ? detail::peek<uint32_t>(thread + 0x5C) : 0;
            std::vector<int> all;
            if (!file)
                return all;
            const auto places = detail::peek<std::array<uint32_t, 576>>(file + 0x30 + 4 * 144);
            for (int i = 0; i < 576; ++i)
                if (std::count(places.begin(), places.end(), places[i]) < 20) /* unused numbers all share the same few */
                    all.push_back(i);
            return all;
        }
        /* Shoots something out of a body part, like 10 for the right hand. No animation comes with it. */
        void shoot(const Projectile &what, int bone = 10) const { detail::shootFrom(m_who, what, bone); }
        /* Your own attack. */
        void startAttack(const Attack &attack) const
        {
            if (!m_who.second)
                detail::change([index = m_who.index, attack] { detail::startOwn(index, attack); });
        }
        void startAction(int action) const
        {
            if (action >= 0)
                detail::change([index = m_who.index + (m_who.second ? 2 : 0), action] { detail::wishes[index].action = action; });
        }
        /* A second fighter on this side, like Mana with Ryoho. It fights on its own; health and beast gauge are shared. From
         * the next fight on, whoever the player chooses. Fighter::None: no one any more. costume: 0 to 3. */
        void setPartner(Fighter who, int costume = 0) const { detail::sidePartners[m_who.index] = {who, costume}; }
        __declspec(property(get = getCanThrow)) bool canThrow; /* could the other fighter be thrown now */
        __declspec(property(get = getComboCount, put = setComboCount)) int comboCount; /* up to 80: makes later hits of a combo weaker */
        __declspec(property(get = getHitStun, put = setHitStun)) int hitStun;       /* length of the hit reaction */
        __declspec(property(get = getGuardStun, put = setGuardStun)) int guardStun; /* still to run */
        __declspec(property(get = getSpecialMoves)) std::vector<SpecialMove> specialMoves;

        __declspec(property(get = getAddress)) uint32_t address; /* in the game's memory */
        __declspec(property(get = getBrain)) uint32_t brain;     /* the computer's thoughts, 0 for a human */

        int getId() const { return m_who.index + 1; }
        Fighter getFighter() const { return static_cast<Fighter>(m_who.second ? m_who.get(0x18) : read().character); }
        std::string getName() const { return nameOf(getFighter()); }
        int getSlot() const { return detail::since(20)->slot_in_fight(m_who.index + (m_who.second ? 2 : 0)); }
        bool getIsComputer() const { return m_who.get(0x10) != 0; }
        Player &getPartner() const;
        int getHealth() const { return read().health; }
        int getMaxHealth() const { return read().health_max; }
        int getBeast() const { return read().beast; }
        int getMaxBeast() const { return read().beast_max; }
        void setHealth(int value) const { set(PS2X_VALUE_HEALTH, value, 0); }
        void setMaxHealth(int value) const { set(PS2X_VALUE_HEALTH_MAX, value, 1); }
        void setBeast(int value) const { set(PS2X_VALUE_BEAST, value, 0); }
        void setMaxBeast(int value) const { set(PS2X_VALUE_BEAST_MAX, value, 1); }
        int getLastDamage() const { return read().last_damage; }
        bool getKnockedOut() const { return read().knocked_out != 0; }
        int getRoundsWon() const { return read().rounds_won; }
        bool getIsBeast() const { return (m_who.get(0x20) & 0xF0) != 0; }
        int getStrength() const { return m_who.get(0xB00); }
        int getDefense() const { return m_who.get(0xB04); }
        int getWeight() const { return m_who.get(0xAF8); }
        void setStrength(int value) const { m_who.set<int>(0xB00, value); }
        void setDefense(int value) const { m_who.set<int>(0xB04, value); }
        void setWeight(int value) const { m_who.set<int>(0xAF8, value); }
        Position getPosition() const { return m_who.get<Position>(0x3C0); }
        void setPosition(Position place) const
        {
            detail::soon([who = m_who, place] {
                if (const uint32_t model = who.model())
                {
                    detail::poke(detail::scratch(), place);
                    detail::callNow(0x113BC0, {model, detail::scratch()});
                }
            });
        }
        int getDirection() const { return m_who.get(0x3E0) & 0xFFFF; }
        void setDirection(int value) const
        {
            if (const uint32_t model = m_who.model())
                detail::call(0x113420, {model, value & 0xFFFF});
        }
        float getDistance() const { return m_who.get<float>(0x3F8); }
        float getFallSpeed() const { return m_who.get<float>(0x414); }
        void setFallSpeed(float value) const { m_who.set<float>(0x414, value); }
        int getAction() const { return m_who.get(0x470); }
        int getLastAction() const { return m_who.get(0x474); }
        bool getCanThrow() const
        {
            const uint32_t other = m_who.part(0x38);
            return other && (detail::peek<int>(other + 0x11C) & 0x4000) != 0;
        }
        int getComboCount() const { return m_who.get(0x4FC); }
        int getHitStun() const { return m_who.get(0x51C); }
        int getGuardStun() const { return m_who.get(0x514); }
        void setComboCount(int value) const { m_who.set<int>(0x4FC, value); }
        void setHitStun(int value) const { m_who.set<int>(0x51C, value); }
        void setGuardStun(int value) const { m_who.set<int>(0x514, value); }
        std::vector<SpecialMove> getSpecialMoves() const { return detail::specialMoves(m_who.at()); }
        uint32_t getAddress() const { return m_who.at(); }
        uint32_t getBrain() const { return m_who.get<uint32_t>(0x44); }

    private:
        ps2x_fighter read() const /* a pair has one set of gauges */
        {
            ps2x_fighter now{};
            detail::api->get_fighter(m_who.index, &now, sizeof now);
            return now;
        }
        void set(int which, int value, int least) const
        {
            detail::change([index = m_who.index, which, value = std::clamp(value, least, 9999)] {
                ps2x_fighter now{};
                if (detail::api->get_fighter(index, &now, sizeof now) && !now.knocked_out)
                    detail::api->fighter_set(index, which, value);
            });
        }
        void act(uint32_t function, int amount) const
        {
            if (const uint32_t fighter = m_who.at())
                detail::call(function, {fighter, amount});
        }
    };

    namespace detail
    {
        inline Player partners[2]{Player(0, true), Player(1, true)};
    }
    inline Player &Player::getPartner() const { return detail::partners[m_who.index]; }

    /* ---------------------------------------------------------------- the match */

    namespace detail
    {
        inline ps2x_match readMatch()
        {
            ps2x_match now{};
            now.winner = -1;
            api->get_match(&now, sizeof now);
            return now;
        }
        inline float slow = 1, slowSum = 0; /* match.speed.slowMotion */
        inline int slowFrames = 0;
        inline bool showBoxes = false, showCollision = false;
        inline bool quits = false; /* the match quits as soon as it is not paused */
        inline bool ownFog = false; /* a mod changed the fog: the game only takes its color while a camera is on */
        inline uint32_t arcadeList = 0;

        /* Game functions that wait for something (a disc, a video) have to run on the game's own thread: instead of its tasks
         * once, by sending it there. */
        struct Trip
        {
            uint32_t address;
            std::vector<int64_t> numbers;
        };
        inline std::deque<Trip> trips;
        inline uint32_t tripBack = 0;
        inline void travel(uint32_t address, std::vector<int64_t> numbers)
        {
            since(18);
            change([trip = Trip{address, std::move(numbers)}] { trips.push_back(trip); });
        }
        inline constexpr uint32_t kVideo = 0x2191A0;
    }

    /* The time of the round. */
    struct Timer
    {
        __declspec(property(get = getSeconds)) int seconds; /* left */
        __declspec(property(get = getFrames)) int frames;   /* the same in frames, 60 a second */
        __declspec(property(get = getStopped, put = setStopped)) bool stopped; /* the time stands still */
        int getSeconds() const { return detail::readMatch().timer_seconds; }
        int getFrames() const { return detail::readMatch().timer_frames; }
        bool getStopped() const
        {
            const uint32_t at = detail::readMatch().address;
            return at && (detail::peek<uint32_t>(at) & 0x2000000) != 0;
        }
        void setStopped(bool on) const { detail::mark(detail::readMatch().address, 0x2000000, on); }
    };

    struct Speed
    {
        /* Stands the whole fight still for that many frames. */
        void freeze(int frames) const
        {
            if (frames > 0)
                detail::change([frames] { detail::callNow(0x107938, {frames + 1}); });
        }
        /* 1 is normal, 0.5 is half. It freezes the fight in between. frames: how long, 0 is until stopSlowMotion. */
        void slowMotion(float speed = 0.5f, int frames = 0) const
        {
            detail::since(18);
            detail::change([speed, frames] { detail::slow = std::clamp(speed, 0.02f, 1.0f), detail::slowSum = 0, detail::slowFrames = frames; });
        }
        void stopSlowMotion() const
        {
            detail::change([] { detail::slow = 1, detail::callNow(0x107938, {0}); });
        }
    };

    /* One of the opponents of arcade. */
    class Opponent
    {
    public:
        explicit Opponent(uint32_t address) : m_at(address) {}
        __declspec(property(get = getFighter, put = setFighter)) Fighter fighter;
        __declspec(property(get = getStage, put = setStage)) int stage;
        Fighter getFighter() const { return static_cast<Fighter>(detail::peek<int16_t>(m_at)); }
        int getStage() const { return detail::peek<int16_t>(m_at + 2); }
        void setFighter(Fighter who) const { detail::poke<int16_t>(m_at, static_cast<int16_t>(who)); }
        void setStage(int number) const { detail::poke<int16_t>(m_at + 2, static_cast<int16_t>(number)); }

    private:
        uint32_t m_at;
    };

    struct Arcade
    {
        /* Who comes next, in order; the game makes the list when arcade starts. Empty before. */
        __declspec(property(get = getOpponents)) std::vector<Opponent> opponents;
        __declspec(property(get = getCurrent, put = setCurrent)) int current; /* the place in the list, 0 for the first */
        std::vector<Opponent> getOpponents() const
        {
            std::vector<Opponent> all;
            const int count = detail::arcadeList ? std::clamp(detail::peek<int>(0x3FEF10), 0, 32) : 0;
            for (int i = 0; i < count; ++i)
                all.emplace_back(detail::arcadeList + 0xB0 + 12 * i);
            return all;
        }
        int getCurrent() const { return detail::peek<int>(0x3FEF18); }
        void setCurrent(int place) const { detail::poke<int>(0x3FEF18, place); }
    };

    /* A fight for match.loadFight. What you leave out stays as it is here. */
    struct MatchSetup
    {
        int stage = 1;
        Fighter fighters[2] = {Fighter::Nagi, Fighter::Xion}; /* player 1 and player 2 */
        int costumes[2] = {0, 0};
        bool computer[2] = {false, true}; /* true: the computer plays it */
        int comStrength = 128;            /* how strong the computer plays, 0 to 255 */
        int handicap[2] = {95, 95};       /* the health of both; the game's own menu goes from 80 to 125 */
        int rounds = 2;                   /* to win, 1 to 5 */
        int time = 60;                    /* 20, 40, 60 or 90 seconds, 0 is no limit */
        int slots[2] = {0, 0};            /* the id of a slot of character select, instead of fighters: slot.id. costumes: a number of slot.costumes, 0 is its main one */
        Mode mode = Mode::Versus;         /* the game's mode it runs in, with the rules of that mode; not Career */
    };

    namespace detail
    {
        inline std::optional<MatchSetup> nextFight; /* match.loadFight, until it starts */
        inline bool ownFight = false;               /* the fight that is on came from it */
        inline bool leaves = false;                 /* it is over: back to the start of the game */
        inline bool loadsAtOnce = false;            /* the files of the next fight, not in the background */
    }

    class Match
    {
    public:
        Player players[2]{Player(0), Player(1)}; /* for (Player &player : match.players) */
        Player &player(int id) { return players[id == 2 ? 1 : 0]; }

        const Timer timer;
        const Speed speed;
        const Arcade arcade;

        /* Only to read. */
        __declspec(property(get = getRunning)) bool running;   /* there is a fight, its intro and end included */
        __declspec(property(get = getFighting)) bool fighting; /* a round is on right now */
        __declspec(property(get = getPaused)) bool paused;     /* the pause menu is open */
        __declspec(property(get = getState)) MatchState state;
        __declspec(property(get = getRound)) int round; /* 1 for the first */
        __declspec(property(get = getRoundsToWin)) int roundsToWin;
        __declspec(property(get = getPhase)) int phase;   /* the game's own number for the moment, finer than state */
        __declspec(property(get = getWinner)) int winner; /* 1 or 2 once the match is won, else 0 */
        __declspec(property(get = getAddress)) uint32_t address;

        __declspec(property(get = getComStrength, put = setComStrength)) int comStrength; /* 0 to 255; the game sets it again each round */
        /* Draws the boxes that hit and get hit, with the code of the game's developers. */
        __declspec(property(get = getShowBoxes, put = setShowBoxes)) bool showBoxes;
        /* Draws what the fighters bump into each other with (player.collisionBoxes), in yellow. */
        __declspec(property(get = getShowCollision, put = setShowCollision)) bool showCollision;

        /* Loads this fight and starts it, without the menus. In the main menu, in character select or in a fight, which ends
         * then; in events.matchEnd it comes after the winner's pose, and anywhere else it waits for one of them. After it the game goes to its start, unless there is a next one. */
        bool loadFight(const MatchSetup &setup) const
        {
            detail::since(18);
            if (setup.stage < 1 || setup.fighters[0] == Fighter::None || setup.fighters[1] == Fighter::None)
            {
                detail::api->log("match.loadFight: it needs a stage and two fighters");
                return false;
            }
            if (setup.mode == Mode::None || setup.mode == Mode::Career)
            {
                detail::api->log("match.loadFight: this mode has no fight of its own to start");
                return false;
            }
            detail::change([setup] { detail::nextFight = setup; });
            return true;
        }
        /* Quits the match, back to the start of the game. In a pause it waits until that is over. */
        void quit() const { detail::since(18), detail::change([] { detail::quits = true; }); }

        bool getRunning() const { return detail::readMatch().state != PS2X_MATCH_NONE; }
        bool getFighting() const { return detail::readMatch().state == PS2X_MATCH_FIGHTING; }
        bool getPaused() const { return detail::readScreen().paused != 0; }
        MatchState getState() const { return static_cast<MatchState>(detail::readMatch().state); }
        int getRound() const { return detail::readMatch().round; }
        int getRoundsToWin() const { return detail::readMatch().rounds_to_win; }
        int getPhase() const { return detail::readMatch().phase; }
        int getWinner() const { return detail::readMatch().winner + 1; }
        uint32_t getAddress() const { return detail::readMatch().address; }
        int getComStrength() const { return getRunning() ? detail::peek<int>(getAddress() + 0x20) : 0; }
        void setComStrength(int value) const
        {
            if (getRunning())
                detail::poke<int>(getAddress() + 0x20, std::clamp(value, 0, 255));
        }
        bool getShowBoxes() const { return detail::showBoxes; }
        void setShowBoxes(bool on) const { detail::since(18), detail::showBoxes = on; }
        bool getShowCollision() const { return detail::showCollision; }
        void setShowCollision(bool on) const { detail::since(18), detail::showCollision = on; }
    };
    inline Match match;

    namespace detail
    {
        /* The player that a fighter in the game's memory is, also for the partner of a side; nullptr if it is none. */
        inline Player *playerAt(uint32_t fighter)
        {
            fighter &= 0xFFFFFFF;
            if (!fighter)
                return nullptr;
            for (Player &one : match.players)
                if (one.m_who.at() == fighter)
                    return &one;
            for (Player &one : partners)
                if (one.m_who.at() == fighter)
                    return &one;
            return nullptr;
        }
        inline Player &otherOf(const Player &one) { return match.players[1 - one.m_who.index]; }
    }

    /* ---------------------------------------------------------------- where you are, and the game itself */

    /* All only to read. */
    struct Global
    {
        __declspec(property(get = getScreen)) Screen screen;
        __declspec(property(get = getMode)) Mode mode;
        __declspec(property(get = getModFolder)) std::string modFolder;               /* your mod's folder, with a \ at the end */
        __declspec(property(get = getMemoryCardFolder)) std::string memoryCardFolder; /* the folder that is memory card 1 */
        __declspec(property(get = getGameId)) std::string gameId;                     /* SLUS_207.95 */
        Screen getScreen() const { return static_cast<Screen>(detail::readScreen().screen); }
        Mode getMode() const { return static_cast<Mode>(detail::readScreen().mode); }
        std::string getModFolder() const { return detail::api->mod_dir; }
        std::string getMemoryCardFolder() const { return detail::api->memory_card_dir; }
        std::string getGameId() const { return detail::api->game_id; }
    };
    inline Global global;

    namespace detail
    {
        inline int volumeOr(int given, uint32_t option) { return given >= 0 ? given : peek<int16_t>(option); }
        inline int musicVolume = -1, effectVolume = -1; /* what the mod set with sound.music.volume and so on */
        inline constexpr std::array<int, 5> kRoundTimes{20, 40, 60, 90, 0};
        /* The place in there of the nearest time. */
        inline int roundTimeNumber(int seconds)
        {
            int best = seconds > 0 ? 0 : 4;
            for (int i = 1; seconds > 0 && i < 4; ++i)
                if (std::abs(kRoundTimes[i] - seconds) < std::abs(kRoundTimes[best] - seconds))
                    best = i;
            return best;
        }
    }

    /* What the player set on the game's options pages. The game reads its save after start(), so change them later, for example
     * when global.screen turns to Screen::Menu. A fight takes them when it is chosen in the main menu. */
    struct Options
    {
        __declspec(property(get = getDifficulty, put = setDifficulty)) int difficulty;       /* 1 to 8, as the menu shows it */
        __declspec(property(get = getAttackLevel, put = setAttackLevel)) int attackLevel;    /* 1 to 8: the fighters have less health the higher it is, 125 to 80 */
        __declspec(property(get = getRounds, put = setRounds)) int rounds;                   /* to win, 1 to 5 */
        __declspec(property(get = getRoundTime, put = setRoundTime)) int roundTime;          /* 20, 40, 60 or 90 seconds, 0 is no limit */
        __declspec(property(get = getMusicVolume, put = setMusicVolume)) int musicVolume;    /* 0 to 100 */
        __declspec(property(get = getEffectVolume, put = setEffectVolume)) int effectVolume; /* 0 to 100 */
        __declspec(property(get = getStereo, put = setStereo)) bool stereo;

        int getDifficulty() const { return read(0x3EFD14) + 1; }
        int getAttackLevel() const { return read(0x3EFDB0) + 1; }
        int getRounds() const { return read(0x3EFDB2); }
        int getRoundTime() const { return detail::kRoundTimes[std::clamp(read(0x3EFDB6), 0, 4)]; }
        int getMusicVolume() const { return read(0x3EFD1C); }
        int getEffectVolume() const { return read(0x3EFD1A); }
        bool getStereo() const { return read(0x3EFD16) != 0; }

        void setDifficulty(int level) const { write(0x3EFD14, std::clamp(level, 1, 8) - 1); }
        void setAttackLevel(int level) const { write(0x3EFDB0, std::clamp(level, 1, 8) - 1); }
        void setRounds(int count) const { write(0x3EFDB2, std::clamp(count, 1, 5)); }
        /* Another number takes the nearest of the game's times. */
        void setRoundTime(int seconds) const { write(0x3EFDB6, detail::roundTimeNumber(seconds)); }
        /* Heard at once, unless the mod set sound.music.volume or sound.effects.volume. */
        void setMusicVolume(int percent) const { write(0x3EFD1C, std::clamp(percent, 0, 100)), detail::call(0x2143C8, {detail::musicVolume}); }
        void setEffectVolume(int percent) const { write(0x3EFD1A, std::clamp(percent, 0, 100)), detail::call(0x214428, {detail::effectVolume}); }
        void setStereo(bool on) const { write(0x3EFD16, on), detail::call(0x214488, {on ? 1 : 0}); }

    private:
        static int read(uint32_t at) { return detail::peek<int16_t>(at); }
        static void write(uint32_t at, int value) { detail::poke<int16_t>(at, static_cast<int16_t>(value)); }
    };

    struct Game
    {
        const Options options;
        /* How much memory the PS2 has for the game, in MB: 32 in the real one, 256 at most. Only set it in start(). */
        __declspec(property(get = getMemory, put = setMemory)) int memory;
        /* How much of it is free now, in MB. */
        __declspec(property(get = getFreeMemory)) float freeMemory;
        __declspec(property(get = getFrames)) uint64_t frames; /* since the start, 60 a second */
        /* The game's own numbers behind global.screen and global.mode. */
        __declspec(property(get = getRawState)) int rawState;
        __declspec(property(get = getRawPhase)) int rawPhase;
        __declspec(property(get = getRawMode)) int rawMode;

        /* A game file out of your mod's folder: replaceGFiles("chr/nag/0000.mot", "my_moves.mot"). The name is as in the
         * folder of tools/br4/unpack_all.py. It shows the next time the game loads that file. */
        void replaceGFiles(const std::string &name, const std::string &path) const { detail::worked(detail::since(17)->game_file(name.c_str(), path.c_str()), "game.replaceGFiles", name); }
        /* The game's own random number, from and to included. Not in start() and drawing functions, it gives from there. */
        int random(int from, int to) const
        {
            const detail::Answer answer = detail::callNow(0x1025E8, {from, to + 1});
            return answer ? answer.number : from;
        }
        /* The same number gives the same "random" numbers after it. */
        void randomSeed(int number) const { detail::call(0x102788, {number}); }

        int getMemory() const { return detail::since(21)->game_memory(0); }
        void setMemory(int megabytes) const { detail::worked(detail::since(21)->game_memory(std::max(megabytes, 1)), "game.memory", std::to_string(megabytes)); }
        float getFreeMemory() const
        {
            uint64_t all = 0;
            for (const uint32_t store : {detail::kHeap, 0x3EDED0u}) /* the game's, and the graphics library's */
            {
                uint32_t at = detail::peek<uint32_t>(store);
                const uint32_t first = at;
                for (int i = 0; i < 100000 && at >= 0x100000 && at < 0x10000000 && (i == 0 || at != first); ++i, at = detail::peek<uint32_t>(at))
                    all += detail::peek<uint32_t>(at + 12) ? 0 : detail::peek<uint32_t>(at + 8);
            }
            return static_cast<float>(all) / 1048576;
        }
        uint64_t getFrames() const { return detail::frames; }
        int getRawState() const { return detail::readScreen().raw_state; }
        int getRawPhase() const { return detail::readScreen().raw_phase; }
        int getRawMode() const { return detail::readScreen().raw_mode; }
    };
    inline Game game;

    struct Misc
    {
        /* 0 the logo, 1 the intro; the game waits until it is over. */
        void playVideo(int number) const { detail::travel(detail::kVideo, {number}); }
    };
    inline Misc misc;

    /* The PS2's memory, for what nothing else here has. */
    struct Memory
    {
        template <class Value>
        Value read(uint32_t address) const
        {
            static_assert(std::is_trivially_copyable_v<Value>);
            Value value{};
            detail::api->read_memory(address, &value, sizeof value);
            return value;
        }
        /* Text that ends in a 0, as the game keeps it; empty if there is none. */
        std::string text(uint32_t address, uint32_t longest = 127) const
        {
            std::string letters(longest, '\0');
            detail::api->read_memory(address, letters.data(), longest);
            return letters.substr(0, letters.find('\0'));
        }
        template <class Value>
        void write(uint32_t address, Value value) const
        {
            static_assert(std::is_trivially_copyable_v<Value>);
            detail::change([address, value] { detail::api->write_memory(address, &value, sizeof value); });
        }
    };
    inline Memory memory;

    /* ---------------------------------------------------------------- the memory card */

    namespace detail
    {
        /* The two files the game saves. Both start with the sum of all the numbers after it. */
        constexpr size_t kMainSave = 2984, kCareerSave = 18372, kCareerSlot = 2296;
        constexpr std::array<Fighter, 16> kMovies{Fighter::Alice, Fighter::Bakuryu, Fighter::Busuzima, Fighter::Gado, Fighter::Jenny, Fighter::Long,
                                                  Fighter::Shina, Fighter::Shenlong, Fighter::Stun, Fighter::Uriko, Fighter::Xion, Fighter::Yugo,
                                                  Fighter::Nagi, Fighter::Reiji, Fighter::RyohoMana, Fighter::RyohoDragon};
        constexpr std::array<Fighter, 5> kSecretFighters{Fighter::Kohryu, Fighter::Uranus, Fighter::Shina, Fighter::Long, Fighter::RyohoDragon};

        /* Goes through a save once to read it and once to write it, so that both always fit together. */
        struct SaveBytes
        {
            std::vector<uint8_t> &bytes;
            bool writes;

            template <class Stored, class Value>
            void number(size_t at, Value &value, int more = 0) const
            {
                Stored stored{};
                std::memcpy(&stored, &bytes[at], sizeof stored);
                if (!writes)
                    value = static_cast<Value>(static_cast<int>(stored) + more);
                else
                    stored = static_cast<Stored>(static_cast<int>(value) - more), std::memcpy(&bytes[at], &stored, sizeof stored);
            }
            template <class Stored>
            void flag(size_t at, bool &value) const
            {
                Stored stored{};
                std::memcpy(&stored, &bytes[at], sizeof stored);
                if (!writes)
                    value = stored != 0;
                else if (value != (stored != 0))
                    stored = value ? 1 : 0, std::memcpy(&bytes[at], &stored, sizeof stored);
            }
        };

        inline uint32_t saveSum(const std::vector<uint8_t> &bytes)
        {
            uint32_t sum = 0, one = 0;
            for (size_t at = 4; at + 4 <= bytes.size(); at += 4)
                std::memcpy(&one, &bytes[at], 4), sum += one;
            return sum;
        }
        inline bool saveIsWhole(const std::vector<uint8_t> &bytes, size_t size)
        {
            uint32_t sum = 0;
            if (bytes.size() != size)
                return false;
            std::memcpy(&sum, bytes.data(), 4);
            return sum == saveSum(bytes);
        }
        inline std::filesystem::path pathOf(const std::string &utf8) { return std::filesystem::path(std::u8string(utf8.begin(), utf8.end())); }
        inline std::vector<uint8_t> readFile(const std::filesystem::path &path)
        {
            std::ifstream in(path, std::ios::binary);
            return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
        }
        /* Into a new file first, so that a save is never half written. */
        inline bool writeFile(const std::filesystem::path &path, const std::vector<uint8_t> &bytes)
        {
            std::filesystem::path fresh = path;
            fresh += ".new";
            {
                std::ofstream out(fresh, std::ios::binary | std::ios::trunc);
                out.write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
                out.close();
                if (!out)
                    return false;
            }
            std::error_code problem;
            std::filesystem::rename(fresh, path, problem);
            if (problem)
                std::filesystem::remove(fresh, problem);
            return !problem && std::filesystem::exists(path);
        }
        inline std::filesystem::path saveFile(int slot, bool career)
        {
            std::string folder = api->memory_card_dir;
            while (!folder.empty() && (folder.back() == '\\' || folder.back() == '/'))
                folder.pop_back();
            std::filesystem::path card = pathOf(folder);
            if (slot == 2)
                card = card.parent_path() / "mc1";
            const char *name = career ? "BASLUS-20795ikusei" : "BASLUS-20795game";
            return card / name / name;
        }
    }

    /* The game's options as they are on a card; game.options are the ones in use. */
    struct CardOptions
    {
        int difficulty = 4, attackLevel = 4;       /* 1 to 8 */
        int rounds = 2;                            /* to win, 1 to 5 */
        int roundTime = 60;                        /* 20, 40, 60 or 90 seconds, 0 is no limit */
        int musicVolume = 100, effectVolume = 100; /* 0 to 100 */
        bool stereo = true;
        bool vibration[2]{true, true}; /* of controller 1 and 2 */
        bool autoSave = false;
    };

    struct RankingEntry
    {
        std::string name; /* 3 letters */
        Fighter fighter = Fighter::None;
        Mode mode = Mode::None;
        int frames = 0; /* the time, 60 a second */
        int streak = 0; /* wins in a row */
        int wins = 0;
    };
    struct Rankings
    {
        std::array<RankingEntry, 10> arcadeTime, arcadeStreak, timeAttack, survival; /* [0] is the best */
    };

    struct FightCount
    {
        int wins = 0, fights = 0;
    };
    /* How one fighter did. COM battle and training do not count. */
    struct FighterStats
    {
        int picked = 0, wins = 0;
        int longestStreak = 0; /* against people */
        FightCount vsCom, vsHuman;
        std::array<int, 23> winsAgainst{}; /* against people: winsAgainst[static_cast<int>(Fighter::Nagi)] */
    };

    /* What each button does in a fight. More than one: static_cast<FightButton>(16 + 32). */
    struct ButtonSetup
    {
        FightButton square{}, cross{}, circle{}, triangle{}, l1{}, l2{}, r1{}, r2{};
    };

    /* The game counts these, but only a page of the developers shows them. */
    struct PlayCounters
    {
        int framesOn = 0, framesPlayed = 0;                                     /* 60 a second */
        int endingsWithoutContinue = 0, endingsWithFew = 0, endingsWithMany = 0; /* 1 coin, 2 to 5, 6 and more */
        int endings = 0, endingFrames = 0, endingCoins = 0;                     /* all together */
    };

    /* One saved fighter of career. */
    struct CareerSlot
    {
        Fighter fighter = Fighter::None; /* None: the slot is empty */
        int costume = -1;
        int dna = 0;      /* points left to spend */
        int totalDna = 0; /* all it ever got; unlocks the secret fighters */
        int place = 0;    /* on the map */
        std::array<int, 143> abilities{};              /* the number on documentation/runner/career.md + 15; 0 is off */
        std::array<std::array<int, 5>, 50> mapState{}; /* these two are for the map and not worked out */
        std::array<std::array<int, 12>, 50> mapPlaces{};
        bool empty() const { return static_cast<int>(fighter) <= 0; }
        void clear() { *this = CareerSlot{}; }

    private:
        friend class MemoryCard;
        int m_first = -1, m_last = 0;
    };

    /* What only the developers used: the lines of their GAME MENU. The game saves them with everything else. */
    struct CardDebug
    {
        struct Side
        {
            int fighter = 0, costume = 0, life = 100;
            int computer = 0; /* who controls it, in the game's own bits */
        };
        bool on = false; /* the game turns it off when it loads a save */
        Side sides[4];   /* the test fight */
        int stage = 0, computerStrength = 128;
        int escapeKey = 13, escapeTime = 10, escapeAuto = 12, escapeCancel = 8, hyperCancel = 10;
        int walls = 1; /* 0 break in the final round, 1 at full health, 2 at low health, 3 off, 4 and 5 kinds of 0, 6 all off, 7 never */
        int blood = 128, teamRounds = 3;
        int sound = 3; /* 1 effects, 2 music, 3 both */
    };

    /* Everything on a memory card. It is a copy: change it, then memoryCard.write(card). What has no name in here stays as it was. */
    class MemoryCard
    {
    public:
        CardOptions options;
        Rankings rankings;
        std::array<ButtonSetup, 4> buttons;
        PlayCounters counters;
        std::array<CareerSlot, 8> career;
        CardDebug debug;

        bool hasSave() const { return !m_main.empty(); }     /* there is a main save that is not broken */
        bool hasCareer() const { return !m_career.empty(); } /* the same for career */
        explicit operator bool() const { return hasSave() || hasCareer(); }

        FighterStats &stats(Fighter fighter) { return m_stats[place(fighter)]; }

        /* Long, Shina, Uranus, Kohryu and RyohoDragon; everybody else always is. */
        bool isUnlocked(Fighter fighter) const
        {
            for (size_t i = 0; i < detail::kSecretFighters.size(); ++i)
                if (detail::kSecretFighters[i] == fighter)
                    return m_unlocked[i];
            return true;
        }
        void unlock(Fighter fighter, bool on = true)
        {
            for (size_t i = 0; i < detail::kSecretFighters.size(); ++i)
                if (detail::kSecretFighters[i] == fighter)
                    m_unlocked[i] = on;
        }
        std::vector<Fighter> unlockedFighters() const
        {
            std::vector<Fighter> all;
            for (size_t i = 0; i < detail::kSecretFighters.size(); ++i)
                if (m_unlocked[i])
                    all.push_back(detail::kSecretFighters[i]);
            return all;
        }

        /* How many movie scenes of a fighter can be watched in OPTIONS, VISUAL. Kohryu and Uranus have none. */
        int movies(Fighter fighter) const
        {
            for (size_t i = 0; i < detail::kMovies.size(); ++i)
                if (detail::kMovies[i] == fighter)
                    return m_movies[i];
            return 0;
        }
        void setMovies(Fighter fighter, int scenes)
        {
            for (size_t i = 0; i < detail::kMovies.size(); ++i)
                if (detail::kMovies[i] == fighter)
                    m_movies[i] = std::clamp(scenes, 0, 9);
        }

        bool arcadeCleared(Fighter fighter) const { return (m_cleared >> place(fighter) & 1) != 0; }
        void setArcadeCleared(Fighter fighter, bool on = true)
        {
            const int bit = 1 << place(fighter);
            m_cleared = on ? m_cleared | bit : m_cleared & ~bit;
        }

        /* One file with both saves. A name without a folder is in your mod's folder. */
        bool exportTo(const std::string &file) const
        {
            MemoryCard copy = *this;
            std::vector<uint8_t> all(kMark, kMark + 8);
            for (std::vector<uint8_t> *part : {&copy.m_main, &copy.m_career})
            {
                const uint32_t size = static_cast<uint32_t>(part->size());
                const uint8_t *from = reinterpret_cast<const uint8_t *>(&size);
                all.insert(all.end(), from, from + 4);
            }
            copy.pack();
            all.insert(all.end(), copy.m_main.begin(), copy.m_main.end());
            all.insert(all.end(), copy.m_career.begin(), copy.m_career.end());
            return detail::worked(*this && detail::writeFile(inMod(file), all), "MemoryCard.exportTo", file);
        }
        /* Takes over everything from such a file; false and no change if it is none. Then write it to put it on a card. */
        bool importFrom(const std::string &file)
        {
            const std::vector<uint8_t> all = detail::readFile(inMod(file));
            uint32_t sizes[2]{};
            bool good = all.size() >= 16 && std::equal(kMark, kMark + 8, all.begin());
            if (good)
            {
                std::memcpy(sizes, &all[8], 8);
                good = (sizes[0] == 0 || sizes[0] == detail::kMainSave) && (sizes[1] == 0 || sizes[1] == detail::kCareerSave) &&
                       all.size() == 16 + sizes[0] + sizes[1];
            }
            MemoryCard fresh;
            if (good)
            {
                fresh.take({all.begin() + 16, all.begin() + 16 + sizes[0]}, {all.begin() + 16 + sizes[0], all.end()});
                good = fresh.m_main.size() == sizes[0] && fresh.m_career.size() == sizes[1] && fresh;
            }
            if (good)
                *this = fresh;
            return detail::worked(good, "MemoryCard.importFrom", file);
        }

    private:
        friend struct MemoryCards;
        static constexpr char kMark[9] = "BR4CARD1";

        static size_t place(Fighter fighter) { return static_cast<size_t>(std::clamp(static_cast<int>(fighter), 0, 22)); }
        static std::filesystem::path inMod(const std::string &file)
        {
            const std::filesystem::path path = detail::pathOf(file);
            return path.is_absolute() ? path : detail::pathOf(detail::api->mod_dir) / path;
        }

        /* A part that is missing or broken is left empty. */
        void take(std::vector<uint8_t> main, std::vector<uint8_t> careerSave)
        {
            if (detail::saveIsWhole(main, detail::kMainSave))
                m_main = std::move(main), goThrough({m_main, false});
            if (detail::saveIsWhole(careerSave, detail::kCareerSave))
                m_career = std::move(careerSave), goThroughCareer({m_career, false});
        }
        void pack()
        {
            if (hasSave())
                goThrough({m_main, true});
            if (hasCareer())
                goThroughCareer({m_career, true});
            for (std::vector<uint8_t> *part : {&m_main, &m_career})
                if (!part->empty())
                {
                    const uint32_t sum = detail::saveSum(*part);
                    std::memcpy(part->data(), &sum, 4);
                }
        }

        void goThrough(detail::SaveBytes at)
        {
            using Short = int16_t;
            constexpr size_t kDebug = 0x28, kOptions = 0x94, kRankings = 0x160, kStats = 0x5C0, kCounters = 0xB44, kButtons = 0xB68;

            at.flag<Short>(kDebug, debug.on);
            for (size_t i = 0; i < 4; ++i)
            {
                CardDebug::Side &side = debug.sides[i];
                at.number<Short>(kDebug + 0x0C + 2 * i, side.computer);
                at.number<Short>(kDebug + 0x36 + 2 * i, side.fighter);
                at.number<Short>(kDebug + 0x3E + 2 * i, side.costume);
                at.number<Short>(kDebug + 0x46 + 2 * i, side.life);
            }
            at.number<Short>(kDebug + 0x32, debug.stage), at.number<Short>(kDebug + 0x34, debug.computerStrength);
            at.number<Short>(kDebug + 0x62, debug.escapeKey), at.number<Short>(kDebug + 0x64, debug.escapeTime);
            at.number<Short>(kDebug + 0x66, debug.escapeAuto), at.number<Short>(kDebug + 0x68, debug.escapeCancel);
            at.number<Short>(kDebug + 0x6A, debug.hyperCancel);
            at.number<Short>(kOptions + 0xA4, debug.teamRounds), at.number<Short>(kOptions + 0xA8, debug.sound);
            at.number<Short>(kOptions + 0xAA, debug.walls), at.number<Short>(kOptions + 0xAC, debug.blood);

            if (at.writes)
            {
                options.difficulty = std::clamp(options.difficulty, 1, 8), options.attackLevel = std::clamp(options.attackLevel, 1, 8);
                options.rounds = std::clamp(options.rounds, 1, 5);
                options.musicVolume = std::clamp(options.musicVolume, 0, 100), options.effectVolume = std::clamp(options.effectVolume, 0, 100);
            }
            at.number<Short>(kOptions + 0x04, options.difficulty, 1), at.number<Short>(kOptions + 0xA0, options.attackLevel, 1);
            at.number<Short>(kOptions + 0xA2, options.rounds);
            at.number<Short>(kOptions + 0x0C, options.musicVolume), at.number<Short>(kOptions + 0x0A, options.effectVolume);
            at.flag<Short>(kOptions + 0x06, options.stereo), at.flag<int>(kOptions + 0x1C, options.autoSave);
            at.flag<Short>(kOptions + 0xB8, options.vibration[0]), at.flag<Short>(kOptions + 0xBA, options.vibration[1]);
            int time = detail::roundTimeNumber(options.roundTime);
            at.number<Short>(kOptions + 0xA6, time);
            options.roundTime = detail::kRoundTimes[std::clamp(time, 0, 4)];

            at.number<int>(kOptions + 0x20, m_cleared);
            for (size_t i = 0; i < m_unlocked.size(); ++i)
                at.flag<int>(kOptions + 0x30 + 4 * i, m_unlocked[i]);
            for (size_t i = 0; i < m_movies.size(); ++i)
                at.number<int>(kOptions + 0x44 + 4 * i, m_movies[i]);

            size_t next = kRankings;
            for (std::array<RankingEntry, 10> *list : {&rankings.arcadeTime, &rankings.arcadeStreak, &rankings.timeAttack, &rankings.survival})
                for (RankingEntry &one : *list)
                {
                    if (at.writes)
                        for (size_t i = 0; i < 4; ++i)
                            at.bytes[next + i] = i < 3 && i < one.name.size() ? static_cast<uint8_t>(one.name[i]) : 0;
                    else
                        for (size_t i = 0; i < 3 && at.bytes[next + i]; ++i)
                            one.name += static_cast<char>(at.bytes[next + i]);
                    at.number<int>(next + 0x0C, one.frames), at.number<int>(next + 0x10, one.streak), at.number<int>(next + 0x14, one.wins);
                    at.number<uint16_t>(next + 0x18, one.fighter), at.number<uint16_t>(next + 0x1A, one.mode);
                    next += 28;
                }

            for (size_t i = 0; i < m_stats.size(); ++i)
            {
                FighterStats &one = m_stats[i];
                const size_t from = kStats + 60 * i;
                at.number<uint16_t>(from, one.picked), at.number<uint16_t>(from + 2, one.wins);
                at.number<uint16_t>(from + 4, one.vsCom.wins), at.number<uint16_t>(from + 6, one.vsCom.fights);
                at.number<uint16_t>(from + 8, one.vsHuman.wins), at.number<uint16_t>(from + 10, one.vsHuman.fights);
                at.number<uint16_t>(from + 12, one.longestStreak);
                for (size_t k = 0; k < one.winsAgainst.size(); ++k)
                    at.number<uint16_t>(from + 14 + 2 * k, one.winsAgainst[k]);
            }

            next = kCounters;
            for (int *one : {&counters.framesOn, &counters.framesPlayed, &counters.endingsWithoutContinue, &counters.endingsWithFew, &counters.endingsWithMany,
                             &counters.endings, &counters.endingFrames, &counters.endingCoins})
                at.number<int>(next, *one), next += 4;

            next = kButtons;
            for (ButtonSetup &one : buttons)
                for (FightButton *button : {&one.square, &one.cross, &one.circle, &one.triangle, &one.l1, &one.l2, &one.r1, &one.r2})
                    at.number<uint16_t>(next, *button), next += 2;
        }

        void goThroughCareer(detail::SaveBytes at)
        {
            for (size_t i = 0; i < career.size(); ++i)
            {
                CareerSlot &one = career[i];
                const size_t from = 4 + detail::kCareerSlot * i;
                int fighter = one.empty() ? -1 : static_cast<int>(one.fighter);
                if (at.writes && fighter > 0 && one.m_first < 0)
                    one.m_first = static_cast<int>(i);
                at.number<int16_t>(from, one.m_first), at.number<int16_t>(from + 2, fighter), at.number<int16_t>(from + 4, one.costume);
                one.fighter = fighter > 0 ? static_cast<Fighter>(fighter) : Fighter::None;
                at.number<int>(from + 0x08, one.dna), at.number<int>(from + 0x0C, one.totalDna);
                at.number<int>(from + 0x10, one.place), at.number<int>(from + 0x14, one.m_last);
                for (size_t k = 0; k < one.abilities.size(); ++k)
                    at.number<int>(from + 0x18 + 4 * k, one.abilities[k]);
                for (size_t k = 0; k < 50; ++k)
                {
                    for (size_t n = 0; n < 5; ++n)
                        at.number<int16_t>(from + 0x254 + 10 * k + 2 * n, one.mapState[k][n]);
                    for (size_t n = 0; n < 12; ++n)
                        at.number<int16_t>(from + 0x448 + 24 * k + 2 * n, one.mapPlaces[k][n]);
                }
            }
        }

        std::vector<uint8_t> m_main, m_career; /* the saves as they were, for everything without a name */
        std::array<FighterStats, 23> m_stats;
        std::array<bool, 5> m_unlocked{};
        std::array<int, 16> m_movies{};
        int m_cleared = 0;
    };

    struct MemoryCards
    {
        /* The saves on card 1 or 2. Without a save the card is false: if (MemoryCard card = memoryCard.read()) */
        MemoryCard read(int slot = 1) const
        {
            MemoryCard card;
            card.take(detail::readFile(detail::saveFile(slot, false)), detail::readFile(detail::saveFile(slot, true)));
            return card;
        }
        /* Puts it on the card, and for card 1 into the running game. What was there goes to card_backups in your mod's folder first.
         * The game has to have made its save on that card before; a part it has not made is left out. */
        bool write(const MemoryCard &from, int slot = 1) const
        {
            MemoryCard card = from;
            card.pack();
            bool wroteMain = false, wroteCareer = false;
            for (const bool career : {false, true})
            {
                const std::vector<uint8_t> &bytes = career ? card.m_career : card.m_main;
                const std::filesystem::path file = detail::saveFile(slot, career);
                std::error_code problem;
                if (bytes.empty())
                    continue;
                if (!std::filesystem::exists(file, problem))
                {
                    detail::api->log(career ? "memoryCard.write: this card has no career save yet, so career was left out"
                                            : "memoryCard.write: this card has no save yet, so the main save was left out");
                    continue;
                }
                if (!keepOld(file) || !detail::writeFile(file, bytes))
                    return detail::worked(false, "memoryCard.write", file.filename().string());
                (career ? wroteCareer : wroteMain) = true;
            }
            if ((wroteMain || wroteCareer) && slot != 2)
                detail::soon([card, wroteMain, wroteCareer] {
                    constexpr uint32_t kInUse = 0x3FE328, kCareerAt = 0x4007AC;
                    if (wroteMain && detail::api->write_memory(kInUse, card.m_main.data() + 4, static_cast<uint32_t>(card.m_main.size() - 4)))
                        detail::callNow(0x12EB68, {kInUse});
                    if (const uint32_t at = detail::peek<uint32_t>(kCareerAt); at && wroteCareer)
                        detail::api->write_memory(at, card.m_career.data() + 4, static_cast<uint32_t>(card.m_career.size() - 4));
                });
            return detail::worked(wroteMain || wroteCareer, "memoryCard.write");
        }

    private:
        static bool keepOld(const std::filesystem::path &file)
        {
            const std::vector<uint8_t> old = detail::readFile(file);
            if (old.empty())
                return true;
            const std::filesystem::path folder = detail::pathOf(detail::api->mod_dir) / "card_backups";
            std::error_code problem;
            std::filesystem::create_directories(folder, problem);
            for (int number = 1; number < 100000; ++number)
            {
                const std::filesystem::path to = folder / (file.filename().string() + "_" + std::to_string(number));
                if (std::filesystem::exists(to, problem))
                    continue;
                return detail::writeFile(to, old);
            }
            return false;
        }
    };
    inline MemoryCards memoryCard;

    /* ---------------------------------------------------------------- hooks: your code when the game runs one of its functions */

    /* The call you hooked. */
    class Call
    {
    public:
        explicit Call(ps2x_call *call) : m_call(call) {}
        Call(const Call &) = delete;
        Call &operator=(const Call &) = delete;

        /* What the game hands to its function, and what the function returns. */
        __declspec(property(get = getArg1, put = setArg1)) int arg1;
        __declspec(property(get = getArg2, put = setArg2)) int arg2;
        __declspec(property(get = getArg3, put = setArg3)) int arg3;
        __declspec(property(get = getArg4, put = setArg4)) int arg4;
        __declspec(property(get = getResult, put = setResult)) int result;
        __declspec(property(get = getAddress)) uint32_t address;                       /* the hooked function */
        __declspec(property(get = getReturnsTo, put = setReturnsTo)) uint32_t returnsTo; /* where the game goes on after it */
        __declspec(property(get = getStack, put = setStack)) uint32_t stack;

        /* In hooks.before: the game's function does not run at all. With a number, that is what it returns. */
        void skip() { m_skip = true; }
        void skip(int value) { result = value, m_skip = true; }
        bool skipped() const { return m_skip; }

        /* Any register of the PS2's processor by its number, 64 bits. */
        uint64_t reg(int number) const { return detail::api->get_reg(m_call, number); }
        void setReg(int number, uint64_t value) const { detail::api->set_reg(m_call, number, value); }

        int getArg1() const { return get(PS2X_REG_A0); }
        int getArg2() const { return get(PS2X_REG_A1); }
        int getArg3() const { return get(PS2X_REG_A2); }
        int getArg4() const { return get(PS2X_REG_A3); }
        int getResult() const { return get(PS2X_REG_V0); }
        uint32_t getAddress() const { return detail::api->call_address(m_call); }
        uint32_t getReturnsTo() const { return static_cast<uint32_t>(get(PS2X_REG_RA)); }
        uint32_t getStack() const { return static_cast<uint32_t>(get(PS2X_REG_SP)); }
        void setArg1(int value) const { set(PS2X_REG_A0, value); }
        void setArg2(int value) const { set(PS2X_REG_A1, value); }
        void setArg3(int value) const { set(PS2X_REG_A2, value); }
        void setArg4(int value) const { set(PS2X_REG_A3, value); }
        void setResult(int value) const { set(PS2X_REG_V0, value); }
        void setReturnsTo(uint32_t value) const { set(PS2X_REG_RA, static_cast<int>(value)); }
        void setStack(uint32_t value) const { set(PS2X_REG_SP, static_cast<int>(value)); }

    private:
        int get(int number) const { return static_cast<int>(reg(number)); }
        void set(int number, int value) const { setReg(number, static_cast<uint64_t>(static_cast<int64_t>(value))); }
        ps2x_call *m_call;
        bool m_skip = false;
    };

    template <class Run>
    concept HookFunction = std::is_invocable_v<Run &> || std::is_invocable_v<Run &, Call &>;

    /* Only in start(). address is where the function starts, as in the names of the files in src/runner; run takes nothing or
     * a Call &. */
    class Hooks
    {
    public:
        /* Runs a function of the game with up to 8 whole numbers, at its next safe moment; done gets what it returned.
         * Only functions that do not wait for something. */
        void call(uint32_t address, std::initializer_list<int64_t> numbers = {}, std::function<void(int)> done = {}) const
        {
            detail::soon([address, given = std::vector<int64_t>(numbers), done = std::move(done)] {
                uint64_t all[8]{}, result = 0;
                const int count = static_cast<int>((std::min)(given.size(), size_t{8}));
                for (int i = 0; i < count; ++i)
                    all[i] = static_cast<uint64_t>(given[i]);
                if (detail::api->call_now(address, all, count, nullptr, 0, &result, nullptr) && done)
                    done(static_cast<int>(result));
            });
        }
        /* The functions underneath (ps2x_mod_api.h), if you ever want them. */
        const ps2x_mod_api *api() const { return detail::api; }

        template <HookFunction Run>
        bool before(uint32_t address, Run run) const { return done(detail::api->hook_before(address, runBefore, keep(std::move(run))), "hooks.before", address); }
        template <HookFunction Run>
        bool after(uint32_t address, Run run) const { return done(detail::api->hook_after(address, runAfter, keep(std::move(run))), "hooks.after", address); }

    private:
        using Hooked = std::function<void(Call &)>;
        static int runBefore(ps2x_call *raw, void *user)
        {
            Call call(raw);
            detail::careful("a hook", [&] { (*static_cast<Hooked *>(user))(call); });
            return call.skipped() ? PS2X_HOOK_SKIP : PS2X_HOOK_CONTINUE;
        }
        static void runAfter(ps2x_call *raw, void *user)
        {
            Call call(raw);
            detail::careful("a hook", [&] { (*static_cast<Hooked *>(user))(call); });
        }
        template <class Run>
        static Hooked *keep(Run run)
        {
            static std::deque<Hooked> all; /* they stay where they are */
            all.push_back([run = std::move(run)]([[maybe_unused]] Call &call) mutable {
                if constexpr (std::is_invocable_v<Run &, Call &>)
                    run(call);
                else
                    run();
            });
            return &all.back();
        }
        static bool done(int answer, const char *what, uint32_t address)
        {
            std::ostringstream where;
            where << "0x" << std::hex << address;
            return detail::worked(answer, what, where.str());
        }
    };
    inline Hooks hooks;

    /* Saves what happens to a file; only in start(). */
    struct Record
    {
        bool log(const std::string &path) const { return detail::worked(detail::api->record_log(path.c_str()), "record.log", path); }             /* everything the game logs */
        bool buttons(const std::string &path) const { return detail::worked(detail::api->record_inputs(path.c_str()), "record.buttons", path); } /* of both players */
    };
    inline Record record;

    /* ---------------------------------------------------------------- menus */

    class Menu;

    class Item
    {
    public:
        Item() = default;
        Item(int menu, int item) : m_menu(menu), m_item(item) {}
        explicit operator bool() const { return m_item != 0; } /* false: there is no such item */

        const Item &rename(const std::string &label) const { return done(detail::api->menu_set_text(m_menu, m_item, label.c_str(), nullptr), "rename"); }
        const Item &help(const std::string &text) const { return done(detail::api->menu_set_text(m_menu, m_item, nullptr, text.c_str()), "help"); }
        const Item &hide() const { return done(detail::api->menu_show(m_menu, m_item, 0), "hide"); }
        const Item &show() const { return done(detail::api->menu_show(m_menu, m_item, 1), "show"); }
        const Item &moveBefore(const Item &other) const { return done(other && detail::api->menu_place(m_menu, m_item, other.m_item), "moveBefore"); }
        const Item &moveToEnd() const { return done(detail::api->menu_place(m_menu, m_item, 0), "moveToEnd"); }
        const Item &opens(const Menu &submenu) const;
        /* run: a function that takes nothing or the Item, and returns nothing or an After */
        template <class Run>
        const Item &onSelect(Run run) const
        {
            return done(detail::api->menu_on_select(m_menu, m_item, chosen, keep(std::move(run))), "onSelect");
        }

        __declspec(property(get = getId)) int id;
        int getId() const { return m_item; }

        using Chosen = std::function<int(Item)>;
        static int chosen(int menu, int item, void *user)
        {
            return detail::careful("a menu function", [&] { return (*static_cast<Chosen *>(user))(Item(menu, item)); });
        }
        template <class Run>
        static Chosen *keep(Run run)
        {
            static_assert(std::is_invocable_v<Run &> || std::is_invocable_v<Run &, Item>, "a menu function takes nothing or an Item");
            static std::deque<Chosen> all; /* they stay where they are */
            all.push_back([run = std::move(run)]([[maybe_unused]] Item item) mutable -> int {
                const auto call = [&] {
                    if constexpr (std::is_invocable_v<Run &, Item>)
                        return run(item);
                    else
                        return run();
                };
                if constexpr (std::is_void_v<decltype(call())>)
                    return call(), PS2X_MENU_DEFAULT;
                else
                    return static_cast<int>(static_cast<After>(call()));
            });
            return &all.back();
        }

    private:
        const Item &done(int answer, const char *what) const
        {
            detail::worked(answer, what);
            return *this;
        }
        int m_menu = 0, m_item = 0;
    };

    template <class Run>
    concept MenuFunction = std::is_invocable_v<Run &> || std::is_invocable_v<Run &, Item>;

    class Menu
    {
    public:
        explicit Menu(int id = 0) : m_number(id) {}
        __declspec(property(get = getId)) int id;

        Item add(const std::string &label, const std::string &help = {}) const { return make(label, help, nullptr, nullptr); }
        template <MenuFunction Run>
        Item add(const std::string &label, Run run) const { return make(label, {}, Item::chosen, Item::keep(std::move(run))); }
        template <MenuFunction Run>
        Item add(const std::string &label, const std::string &help, Run run) const { return make(label, help, Item::chosen, Item::keep(std::move(run))); }

        /* An item that opens a new menu, which it returns. */
        Menu addSubmenu(const std::string &label, const std::string &help = {}) const
        {
            const std::string name = std::string(detail::api->mod_dir) + std::to_string(m_number) + "/" + label;
            const Menu made(detail::api->menu_create(name.c_str(), label.c_str()));
            add(label, help).opens(made);
            return made;
        }

        /* The item with that label: the game's or another mod's, by the label it had first. */
        Item find(const std::string &label) const { return Item(m_number, detail::api->menu_find(m_number, label.c_str())); }
        int getId() const { return m_number; }

    private:
        Item make(const std::string &label, const std::string &help, ps2x_menu_fn run, void *user) const
        {
            const int item = detail::api->menu_add(m_number, label.c_str(), detail::orNull(help), run, user);
            detail::worked(item, "adding the menu item", label);
            return Item(m_number, item);
        }
        int m_number;
    };

    inline const Item &Item::opens(const Menu &submenu) const { return done(submenu.id && detail::api->menu_link(m_menu, m_item, submenu.id), "opens"); }

    struct Menus
    {
        Menu main{PS2X_MENU_MAIN}, pause{PS2X_MENU_PAUSE}, options{PS2X_MENU_OPTIONS}, gameSettings{PS2X_MENU_GAME_SETTINGS},
            audioSettings{PS2X_MENU_AUDIO_SETTINGS}, playerData{PS2X_MENU_PLAYER_DATA}, memoryCard{PS2X_MENU_MEMORY_CARD}, quit{PS2X_MENU_QUIT},
            trainingActions{PS2X_MENU_TRAINING_ACTIONS}, trainingDisplay{PS2X_MENU_TRAINING_DISPLAY}, rules{PS2X_MENU_RULES},
            career{PS2X_MENU_CAREER}, careerHelp{PS2X_MENU_CAREER_HELP};
        /* A submenu that other mods can add to as well: the same name is the same menu. */
        Menu shared(const std::string &name, const std::string &title = {}) const { return Menu(detail::api->menu_create(name.c_str(), detail::orNull(title))); }
    };
    inline Menus menus;

    /* ---------------------------------------------------------------- the fight's HUD, in the game's 640x448 picture */

    class HudPart
    {
    public:
        explicit constexpr HudPart(int part) : m_part(part) {}
        const HudPart &move(float right, float down) const { return detail::api->hud_move(m_part, right, down), *this; } /* from where it normally is */
        const HudPart &size(float times) const { return detail::api->hud_scale(m_part, times), *this; }
        const HudPart &hide() const { return detail::api->hud_show(m_part, 0), *this; }
        const HudPart &show() const { return detail::api->hud_show(m_part, 1), *this; }
        const HudPart &reset() const { return move(0, 0).size(1).show(); }
        /* Where it is now; false while the game is not drawing it. */
        bool position(float &x, float &y) const { return detail::api->hud_position(m_part, &x, &y) != 0; }

    private:
        int m_part;
    };

    struct HudSide
    {
        HudPart bars, name, rounds, hits;
        void hide() const { bars.hide(), name.hide(), rounds.hide(), hits.hide(); }
        void show() const { bars.show(), name.show(), rounds.show(), hits.show(); }
    };

    struct Hud
    {
        HudPart timer{PS2X_HUD_TIMER}, roundCall{PS2X_HUD_ROUND_CALL};
        HudSide player1{HudPart(PS2X_HUD_P1_BARS), HudPart(PS2X_HUD_P1_NAME), HudPart(PS2X_HUD_P1_ROUNDS), HudPart(PS2X_HUD_P1_HITS)};
        HudSide player2{HudPart(PS2X_HUD_P2_BARS), HudPart(PS2X_HUD_P2_NAME), HudPart(PS2X_HUD_P2_ROUNDS), HudPart(PS2X_HUD_P2_HITS)};
        void hide() const { timer.hide(), roundCall.hide(), player1.hide(), player2.hide(); }
        void show() const { timer.show(), roundCall.show(), player1.show(), player2.show(); }
    };
    inline Hud hud;

    /* ---------------------------------------------------------------- costumes */

    struct Recolor
    {
        int hue = 0;                          /* turns the colours, in degrees: 120 is red to green, 240 red to blue */
        int saturation = 100, brightness = 100; /* percent */
        int from = 0, to = 360;               /* which colours: 340 to 12 are the reds, 0 to 360 all */
    };

    class Costume
    {
    public:
        explicit Costume(int number = 0) : m_number(number) {}
        explicit operator bool() const { return m_number != 0; }
        /* texture: its name, with * for any letters; "*" is all of them */
        const Costume &recolor(const std::string &texture, Recolor how) const
        {
            return done(detail::api->costume_recolor(m_number, texture.c_str(), how.from, how.to, how.hue, how.saturation, how.brightness), "recolor", texture);
        }
        const Costume &picture(const std::string &texture, const std::string &path) const { return done(detail::api->costume_picture(m_number, texture.c_str(), path.c_str()), "picture", path); }
        const Costume &file(const std::string &name, const std::string &path) const { return done(detail::api->costume_file(m_number, name.c_str(), path.c_str()), "file", path); }
        const Costume &portrait(const std::string &path) const { return done(detail::api->costume_portrait(m_number, path.c_str()), "portrait", path); }
        __declspec(property(get = getId)) int id;
        int getId() const { return m_number; }

    private:
        const Costume &done(int answer, const char *what, const std::string &about) const
        {
            detail::worked(answer, what, about);
            return *this;
        }
        int m_number;
    };

    /* Everything you can change or add for one fighter: fighters.get(Fighter::Long).addCombo(). */
    class FighterInfo
    {
    public:
        explicit FighterInfo(Fighter fighter, int slot = 0) : m_fighter(fighter), m_slot(slot) {}
        /* How much the fighter has in every fight, whoever plays it; 0 is the game's own. From the next round on. */
        bool setHealth(int health, int beast = 0) const
        {
            return detail::worked(detail::api->fighter_set_health(static_cast<int>(m_fighter), health, beast), "setHealth", nameOf(m_fighter));
        }
        /* This fighter always has that one at its side, like Ryoho has Mana. From the next fight on. Fighter::None: no one. */
        void setPartner(Fighter who, int costume = 0) const { detail::fighterPartners[static_cast<int>(m_fighter)] = {who, costume}; }
        /* An input of your own, like "22P+K": run is called instead of the normal punch or kick. The fighter takes no other
         * buttons until the animation or attack that run started is over. */
        SpecialMove addSpecialMove(const std::string &input, std::function<void(Player &)> run) const
        {
            detail::since(18);
            auto move = std::make_shared<detail::OwnMove>();
            move->fighter = m_fighter, move->slot = m_slot, move->text = input, move->input = detail::parseInput(input), move->run = std::move(run);
            move->frames = 10 + 10 * detail::length(move->input);
            detail::ownMoves.push_back(move);
            return SpecialMove(move);
        }
        /* A string: every press is its own attack, and it stops when you stop pressing. */
        Combo addCombo() const
        {
            detail::since(18);
            auto combo = std::make_shared<detail::OwnCombo>();
            combo->fighter = m_fighter, combo->slot = m_slot;
            detail::ownCombos.push_back(combo);
            return Combo(combo);
        }
        /* One of the game's attacks, by its number (action - 144), to change or remove it. Use it in start() the first time. */
        AttackChange &attack(int number) const
        {
            if (!detail::hookAttacks())
                detail::api->log("attack: use it in start() at least once, or its changes do nothing");
            const std::lock_guard<std::recursive_mutex> hold(detail::attackLock);
            return detail::attackChanges[{m_slot, m_slot ? 0 : static_cast<int>(m_fighter), number}];
        }
        /* A new costume that starts as a copy of the game's costume with the number copyOf. */
        Costume addCostume(const std::string &name, int copyOf = 0) const
        {
            const Costume made(detail::api->costume_add(static_cast<int>(m_fighter), name.c_str(), copyOf));
            detail::worked(made.id, "addCostume", name);
            return made;
        }
        Costume findCostume(int number) const { return Costume(detail::api->costume_find(static_cast<int>(m_fighter), number)); }
        int costumeCount() const { return detail::api->costume_count(static_cast<int>(m_fighter)); }

    private:
        Fighter m_fighter;
        int m_slot;
    };

    struct Fighters
    {
        FighterInfo get(Fighter fighter) const { return FighterInfo(fighter); }
    };
    inline Fighters fighters;

    /* ---------------------------------------------------------------- stages */

    class Stage
    {
    public:
        explicit Stage(int item = 0) : m_item(item) {}
        explicit operator bool() const { return m_item != 0; }
        bool operator==(const Stage &other) const { return m_item == other.m_item; }
        /* texture: its name, with * for any letters; "*" is all of them and the picture on stage select, "preview" only that one */
        const Stage &recolor(const std::string &texture, Recolor how) const
        {
            return done(detail::since(17)->stage_recolor(m_item, texture.c_str(), how.from, how.to, how.hue, how.saturation, how.brightness), "recolor", texture);
        }
        const Stage &picture(const std::string &texture, const std::string &path) const { return done(detail::since(17)->stage_picture(m_item, texture.c_str(), path.c_str()), "picture", path); }
        const Stage &file(const std::string &name, const std::string &path) const { return done(detail::since(17)->stage_file(m_item, name.c_str(), path.c_str()), "file", path); }
        const Stage &preview(const std::string &path) const { return done(detail::since(17)->stage_preview(m_item, path.c_str()), "preview", path); } /* 256x183, on stage select */
        const Stage &rename(const std::string &name) const { return item().rename(name), *this; }
        const Stage &hide() const { return item().hide(), *this; }
        const Stage &show() const { return item().show(), *this; }
        const Stage &moveBefore(const Stage &other) const { return item().moveBefore(other.item()), *this; }
        const Stage &moveToEnd() const { return item().moveToEnd(), *this; }
        int copyOf() const { return detail::since(17)->stage_number(m_item); } /* the game's stage it is or was made from, 1 to 11 */
        Item item() const { return Item(PS2X_MENU_STAGES, m_item); }
        __declspec(property(get = getId)) int id;
        int getId() const { return m_item; }

    private:
        const Stage &done(int answer, const char *what, const std::string &about) const
        {
            detail::worked(answer, what, about);
            return *this;
        }
        int m_item;
    };

    struct Stages
    {
        __declspec(property(get = getCurrent)) Stage current; /* of the fight, the last one loaded; false before the first */
        __declspec(property(get = getRandom)) Stage random;   /* stage select's RANDOM */
        /* A new one that starts as a copy of the game's stage with the number copyOf, 1 to 11. */
        Stage add(const std::string &name, int copyOf) const
        {
            const Stage made(detail::since(17)->stage_add(name.c_str(), copyOf));
            detail::worked(made.id, "stages.add", name);
            return made;
        }
        Stage find(int number) const { return Stage(number >= 1 && number <= 11 ? number : 0); } /* one of the game's */
        Stage find(const std::string &name) const { return Stage(detail::api->menu_find(PS2X_MENU_STAGES, name.c_str())); } /* or a mod's */
        Stage getCurrent() const { return Stage(detail::since(17)->stage_current()); }
        Stage getRandom() const { return Stage(PS2X_STAGE_RANDOM); }
    };
    inline Stages stages;

    /* ---------------------------------------------------------------- the stage of the fight */

    enum class WallType
    {
        Solid = 0x42,       /* takes damage, never breaks */
        Breakable = 0x802,  /* breaks when a strong hit brings the damage to its health, and leads to the stage's other part */
        Untouchable = 0x0A, /* takes no damage */
    };

    namespace detail
    {
        /* The game's own "stage" object; 0 outside a fight. */
        inline uint32_t stageObject()
        {
            if (global.screen != Screen::Fight)
                return 0;
            const uint32_t place = peek<uint32_t>(0x3FFE24);
            return place ? peek<uint32_t>(place + 0x30) : 0;
        }
        /* Number N of one of the game's lists (lights 0x3F0550, fogs 0x3F0588), 0 if there is none. */
        inline uint32_t listed(uint32_t list, int number)
        {
            const int count = std::clamp(peek<int>(list + 0x10), 0, 64);
            uint32_t node = peek<uint32_t>(list + 0xC);
            for (int i = 0; i < count && node; ++i, node = peek<uint32_t>(node + 8))
            {
                const uint32_t at = peek<uint32_t>(node);
                if (at == 1)
                    return 0;
                if (i == number)
                    return at;
            }
            return 0;
        }
        inline Color colorOf(uint32_t packed)
        {
            return {static_cast<int>(packed & 255), static_cast<int>(packed >> 8 & 255), static_cast<int>(packed >> 16 & 255), 255};
        }
        inline float ceiling = 0, ceilingNow = 0; /* wished, and what the game says */
        inline uint64_t lastBreak = 0;
        inline constexpr uint32_t kWallHit = 0x14A8E0, kEvent = 0x3EE780;
        inline constexpr int kBroken = 14;
    }

    /* One wall. The numbers are those of the stage's script (0000.seq); they last until the stage is loaded again. */
    class Wall
    {
    public:
        explicit Wall(uint32_t address = 0) : m_at(address) {}
        explicit operator bool() const { return m_at != 0; }

        __declspec(property(get = getHealth, put = setHealth)) int health; /* 256 in the game */
        __declspec(property(get = getDamage, put = setDamage)) int damage; /* what it has taken so far */
        __declspec(property(get = getType, put = setType)) WallType type;
        __declspec(property(get = getBroken)) bool broken;

        int getHealth() const { return m_at ? detail::peek<int16_t>(m_at + 0xC) : 0; }
        int getDamage() const { return m_at ? (std::max)(0, static_cast<int>(detail::peek<int16_t>(m_at + 0xE))) : 0; }
        bool getBroken() const { return m_at && detail::peek<int16_t>(m_at + 0xE) < 0; }
        WallType getType() const
        {
            const uint32_t bits = m_at ? detail::peek<uint32_t>(m_at) : 0x40;
            return bits & 8 ? WallType::Untouchable : (bits & 0x800) && !(bits & 0x40) ? WallType::Breakable : WallType::Solid;
        }
        void setHealth(int value) const { store(0xC, value, 1); }
        void setDamage(int value) const { store(0xE, value, 0); }
        void setType(WallType value) const
        {
            if (m_at)
                detail::poke<uint32_t>(m_at, (detail::peek<uint32_t>(m_at) & ~0x784Au) | static_cast<uint32_t>(value));
        }

    private:
        void store(int place, int value, int least) const
        {
            if (m_at)
                detail::poke<int16_t>(m_at + place, static_cast<int16_t>(std::clamp(value, least, 32000)));
        }
        uint32_t m_at;
    };

    /* Something hit the walls. Change damage in events.wallHit, and the game takes the new number. */
    struct WallHit
    {
        int damage;
        bool strong; /* only a strong hit can break a wall */
    };

    struct Walls
    {
        __declspec(property(get = getList)) std::vector<Wall> list; /* walls.list[0] and so on */
        __declspec(property(get = getCount)) int count;           /* of both parts of the stage; 0 outside a fight */
        __declspec(property(get = getPart)) int part;             /* 1 where the fight starts, 2 behind the broken wall */
        __declspec(property(get = getHasOtherPart)) bool hasOtherPart; /* stages 2, 3, 5, 6 and 8, and copies of them */

        /* To the stage's other part as if a wall had broken. False where there is none, or outside part 1. */
        bool breakOut() const
        {
            if (!getHasOtherPart() || getPart() != 1)
                return false;
            detail::poke<int>(detail::kEvent, detail::kBroken);
            detail::poke<int>(detail::kEvent + 4, 0);
            detail::call(0x104B38, {0x200}); /* tells every script that listens */
            return true;
        }
        /* Makes damaged and broken walls whole again. */
        void reset() const
        {
            if (const uint32_t at = object())
                detail::call(0x149D28, {at, 0});
        }

        std::vector<Wall> getList() const
        {
            std::vector<Wall> all;
            const int count = getCount();
            const uint32_t first = count ? detail::peek<uint32_t>(object() + 0x7C) : 0;
            for (int i = 0; i < count; ++i)
                all.emplace_back(first + 64 * i);
            return all;
        }
        int getCount() const
        {
            const uint32_t at = object();
            const int count = at ? detail::peek<int>(at + 0x78) : 0;
            return count > 0 && count <= 64 ? count : 0;
        }
        bool getHasOtherPart() const
        {
            const int stage = stages.current.copyOf();
            return getCount() && (stage == 2 || stage == 3 || stage == 5 || stage == 6 || stage == 8);
        }
        int getPart() const
        {
            const bool other = getCount() && (detail::peek<uint32_t>(object()) & 0x8000);
            return getHasOtherPart() && other != (stages.current.copyOf() == 8) ? 2 : 1; /* stage 8 starts with the bit on */
        }
        /* The game's own "stage" object, for hooks and memory; 0 outside a fight. */
        uint32_t object() const { return detail::stageObject(); }
    };

    /* The light on the fighters, not on the scenery. */
    namespace detail
    {
        struct Lamp
        {
            Position place;
            Color color;
            float reach = 8;
            uint32_t light = 0; /* the game's own, made when it is first needed */
        };
        inline std::vector<std::shared_ptr<Lamp>> lamps;
        inline uint32_t litModel = 0, litSlots = 0;

        /* A model is about to be drawn. The game gives it one light with a direction and has four more places for lights from
         * all sides, most of them empty. A light with a direction works there too: it gets the direction and strength it has
         * at this model. */
        inline void lightModel()
        {
            if (lamps.empty() || !litModel || !litSlots)
                return;
            const uint32_t clump = peek<uint32_t>(litModel + 0x38), frame = clump ? peek<uint32_t>(clump + 4) : 0;
            const auto matrix = frame ? callNow(0x293188, {frame}) : Answer{};
            if (!matrix || !matrix.number)
                return;
            Position middle = peek<Position>(static_cast<uint32_t>(matrix.number) + 0x30);
            middle.y += 0.9f;
            std::vector<std::pair<float, Lamp *>> closest;
            for (const auto &lamp : lamps)
            {
                const float x = middle.x - lamp->place.x, y = middle.y - lamp->place.y, z = middle.z - lamp->place.z;
                const float part = 1 - std::sqrt(x * x + y * y + z * z) / std::max(lamp->reach, 0.01f);
                if (part > 0)
                    closest.push_back({part, lamp.get()});
            }
            std::sort(closest.begin(), closest.end(), [](const auto &one, const auto &other) { return one.first > other.first; });
            const uint32_t empty = peek<uint32_t>(0x2FDA00), numbers = scratch(0x300);
            size_t next = 0;
            for (uint32_t slot = 0; slot < 4 && next < closest.size(); ++slot)
            {
                if (peek<uint32_t>(litSlots + slot * 4) != empty)
                    continue;
                const auto [part, lamp] = closest[next++];
                if (!lamp->light)
                {
                    const auto made = callNow(0x117B00, {0, 0});
                    if (!made || !made.number)
                        return;
                    lamp->light = static_cast<uint32_t>(made.number);
                    callNow(0x1181F0, {lamp->light, 8}); /* one direction */
                }
                const uint32_t light = peek<uint32_t>(lamp->light + 0x14);
                if (!light)
                    return;
                if (!peek<uint32_t>(light + 4))
                    if (const auto bone = callNow(0x293238); bone && bone.number)
                        callNow(0x29A300, {light, bone.number});
                const float strength = part / 255.0f;
                poke(numbers, std::array<float, 4>{lamp->color.red * strength, lamp->color.green * strength, lamp->color.blue * strength, 1});
                callNow(0x26AB40, {light, numbers});
                const auto turned = callNow(0x293188, {peek<uint32_t>(light + 4)});
                if (!turned || !turned.number)
                    return;
                Position way{middle.x - lamp->place.x, middle.y - lamp->place.y, middle.z - lamp->place.z};
                const float length = std::max(std::sqrt(way.x * way.x + way.y * way.y + way.z * way.z), 0.001f);
                poke(static_cast<uint32_t>(turned.number) + 0x20, Position{way.x / length, way.y / length, way.z / length});
                poke<uint32_t>(litSlots + slot * 4, light);
            }
        }
    }

    /* A light of your own, from stage.light.add. */
    class AddedLight
    {
    public:
        AddedLight() = default;
        explicit AddedLight(std::shared_ptr<detail::Lamp> lamp) : m_lamp(std::move(lamp)) {}
        explicit operator bool() const { return m_lamp && std::find(detail::lamps.begin(), detail::lamps.end(), m_lamp) != detail::lamps.end(); }
        __declspec(property(get = getPlace, put = setPlace)) Position place;
        __declspec(property(get = getColor, put = setColor)) Color color;
        __declspec(property(get = getReach, put = setReach)) float reach; /* in meters; it gets weaker up to there */
        Position getPlace() const { return m_lamp ? m_lamp->place : Position{}; }
        Color getColor() const { return m_lamp ? m_lamp->color : Color{}; }
        float getReach() const { return m_lamp ? m_lamp->reach : 0; }
        void setPlace(Position value) const { if (m_lamp) m_lamp->place = value; }
        void setColor(Color value) const { if (m_lamp) m_lamp->color = value; }
        void setReach(float value) const { if (m_lamp) m_lamp->reach = value; }
        void remove() const
        {
            if (std::erase(detail::lamps, m_lamp) && m_lamp->light)
                detail::call(0x117C18, {std::exchange(m_lamp->light, 0)});
        }

    private:
        std::shared_ptr<detail::Lamp> m_lamp;
    };

    struct Light
    {
        /* A light at a place, for the fighters and what they wear; the scenery has its light painted on. reach in meters.
         * Until the match is left. Up to 3 shine on one fighter at a time, the strongest ones. */
        AddedLight add(Position place, Color color, float reach = 8) const
        {
            detail::since(18);
            if (!match.running)
            {
                detail::api->log("stage.light.add only works during a match");
                return {};
            }
            detail::lamps.push_back(std::make_shared<detail::Lamp>(detail::Lamp{place, color, reach}));
            return AddedLight(detail::lamps.back());
        }
        __declspec(property(get = getColor, put = setColor)) Color color;
        __declspec(property(get = getShadow, put = setShadow)) float shadow; /* how dark the shadows are, 0.3 is normal */
        Color getColor() const
        {
            const uint32_t at = detail::listed(0x3F0550, 1);
            return at ? detail::colorOf(detail::peek<uint32_t>(at + 0x30)) : Color{};
        }
        void setColor(Color color) const
        {
            if (const uint32_t at = detail::listed(0x3F0550, 1))
                detail::call(0x118528, {at, color.red, color.green, color.blue});
        }
        float getShadow() const { return detail::peek<float>(0x2FDD10); }
        void setShadow(float value) const { detail::poke<float>(0x2FDD10, value); }
    };

    struct Fog
    {
        __declspec(property(get = getColor, put = setColor)) Color color;
        __declspec(property(get = getStart, put = setStart)) float start; /* the distance where it starts */
        __declspec(property(get = getFull, put = setFull)) float full;    /* the distance where nothing else is seen */
        Color getColor() const { return at() ? detail::colorOf(detail::peek<uint32_t>(at() + 0x18)) : Color{}; }
        float getStart() const { return at() ? detail::peek<float>(at() + 0x1C) : 0; }
        float getFull() const { return at() ? detail::peek<float>(at() + 0x20) : 0; }
        void setColor(Color color) const
        {
            if (const uint32_t place = at())
                set<uint32_t>(0x18, (detail::peek<uint32_t>(place + 0x18) & 0xFF000000) | static_cast<uint32_t>((color.red & 255) << 16 | (color.green & 255) << 8 | (color.blue & 255))); /* not the order of the others */
        }
        void setStart(float value) const { set<float>(0x1C, value); }
        void setFull(float value) const { set<float>(0x20, value); }

    private:
        static uint32_t at() { return detail::listed(0x3F0588, 0); }
        template <class Value>
        static void set(uint32_t place, Value value)
        {
            const uint32_t fog = at();
            if (!fog)
                return;
            detail::poke<Value>(fog + place, value);
            detail::mark(fog, 1, true); /* changed */
            detail::ownFog = true;
        }
    };

    /* The stage of the fight; the ones to choose from are in stages. */
    class FightStage
    {
    public:
        const Light light;
        const Walls walls;
        const Fog fog;
        __declspec(property(get = getWind, put = setWind)) float wind; /* moves hair and clothes, the stages use 0.4 to 1 */
        __declspec(property(get = getFloorHeight)) float floorHeight;
        /* The height nobody can jump above, for the whole stage: 6 meters over the floor, or 100 on some. Until the match is left. */
        __declspec(property(get = getCeiling, put = setCeiling)) float ceiling;
        /* The height of the floor at one place, 0 if there is none. Not in drawing functions. */
        float floorAt(float x, float z) const
        {
            const uint32_t at = detail::stageObject() ? detail::scratch(0x40) : 0;
            if (!at)
                return 0;
            detail::poke(at, Position{x, 0, z});
            detail::poke<float>(at + 16, 0);
            return detail::callNow(0x14A5F8, {at, at + 16, 0}) ? detail::peek<float>(at + 16) : 0;
        }
        /* The things that move: trains, cars, steam, glows. */
        void hideThings() const { things(false); }
        void showThings() const { things(true); }

        float getWind() const { return detail::peek<float>(0x406DD0); }
        void setWind(float value) const { detail::poke<float>(0x406DD0, value); }
        float getFloorHeight() const
        {
            const uint32_t at = detail::stageObject();
            return at ? detail::peek<float>(at + 0xA0) : 0;
        }
        float getCeiling() const { return detail::ceiling > 0 ? detail::ceiling : detail::ceilingNow; }
        void setCeiling(float value) const { detail::since(18), detail::ceiling = value; }

    private:
        static void things(bool shown)
        {
            if (const uint32_t at = detail::stageObject() ? detail::peek<uint32_t>(0x406C84) : 0)
            {
                detail::mark(at + 4, 0x20, !shown);
                detail::poke<int16_t>(0x3EFCCE, shown ? 1 : 0);
            }
        }
    };
    inline FightStage stage;

    /* ---------------------------------------------------------------- the camera of the fight */

    /* A point of camera.playPath. */
    struct CameraPoint
    {
        Position place;
        Position target; /* what the camera looks at */
        float angle = 0; /* 0: as it is */
        float tilt = 0;
    };

    namespace detail
    {
        inline uint32_t fightCamera = 0;
        /* What the mod wants of the camera; NaN: nothing. The game sets its own numbers again and again, so do we. */
        inline constexpr float kNothing = std::numeric_limits<float>::quiet_NaN();
        struct CameraWish
        {
            float distance = kNothing, height = kNothing, tilt = kNothing, angle = kNothing;
            std::vector<CameraPoint> path;
            int frame = 0, frames = 0;
            bool stay = false; /* on the one point of the path */
        };
        inline CameraWish cameraWish;

        inline float between(float a, float b, float c, float d, float part) /* a smooth line through b and c */
        {
            return b + 0.5f * part * (c - a + part * (2 * a - 5 * b + 4 * c - d + part * (3 * (b - c) + d - a)));
        }
        inline Position between(Position a, Position b, Position c, Position d, float part)
        {
            return {between(a.x, b.x, c.x, d.x, part), between(a.y, b.y, c.y, d.y, part), between(a.z, b.z, c.z, d.z, part)};
        }

        /* Before the fight camera's step of this frame. */
        inline void beforeCamera(ps2x_call *call)
        {
            fightCamera = reg(call, PS2X_REG_A0) & 0xFFFFFFF;
            CameraWish &wish = cameraWish;
            if (!std::isnan(wish.distance))
                poke<float>(fightCamera + 0x30, wish.distance);
            if (!std::isnan(wish.height))
                poke<float>(fightCamera + 0x38, wish.height);
            if (!std::isnan(wish.tilt))
                poke<int>(fightCamera + 0x40, static_cast<int>(std::lround(wish.tilt * 65536 / 360)));
            if (!std::isnan(wish.angle))
                poke<int>(fightCamera + 0x9C, static_cast<int>(std::lround(wish.angle * 65536 / 180)));
            if (wish.path.empty())
                return;
            if (wish.frame > wish.frames)
            {
                wish.path.clear();
                callNow(0x148A70, {fightCamera, 3});
                return;
            }
            poke<int>(fightCamera + 4, 1);
            const int last = static_cast<int>(wish.path.size()) - 1;
            const float place = wish.frames ? static_cast<float>(wish.frame) * last / wish.frames : 0;
            const int first = (std::min)(static_cast<int>(place), (std::max)(last - 1, 0));
            const auto point = [&](int number) -> const CameraPoint & { return wish.path[std::clamp(number, 0, last)]; };
            const CameraPoint &a = point(first - 1), &b = point(first), &c = point(first + 1), &d = point(first + 2);
            const float part = place - static_cast<float>(first);
            poke(fightCamera + 0xC0, between(a.place, b.place, c.place, d.place, part));
            poke(fightCamera + 0xD0, between(a.target, b.target, c.target, d.target, part));
            if (b.angle > 0 && c.angle > 0)
                poke<int>(fightCamera + 0x9C, static_cast<int>(std::lround((b.angle + (c.angle - b.angle) * part) * 65536 / 180)));
            poke<int>(fightCamera + 0x40, static_cast<int>(std::lround((b.tilt + (c.tilt - b.tilt) * part) * 65536 / 360)));
            if (!wish.stay)
                ++wish.frame;
        }
    }

    /* What you set stays until the match is left. All 0 outside a fight. */
    class Camera
    {
    public:
        __declspec(property(get = getDistance, put = setDistance)) float distance; /* 1 is normal */
        __declspec(property(get = getHeight, put = setHeight)) float height;       /* 1 is normal */
        __declspec(property(get = getTilt, put = setTilt)) float tilt;             /* leans the picture to one side, in degrees */
        __declspec(property(get = getAngle, put = setAngle)) float angle;          /* opening angle, in degrees: how much you see */
        __declspec(property(get = getMode, put = setMode)) int mode; /* 0 moved with the controller, 1 stands still, 2 from point to point, 3 normal, 4 recorded path */
        /* Shakes the camera like a hit does. */
        void shake() const { detail::call(0x149080, {100, 0}); }
        /* Your own camera move through all points, then back to the normal camera. */
        void playPath(std::vector<CameraPoint> points, int frames) const
        {
            detail::since(18);
            detail::change([points = std::move(points), frames] {
                detail::cameraWish.path = points, detail::cameraWish.frame = 0, detail::cameraWish.frames = (std::max)(frames, 1), detail::cameraWish.stay = false;
            });
        }

        /* The camera stands there until the next look, playPath or release. */
        void look(CameraPoint from) const
        {
            detail::since(18);
            detail::change([from] { detail::cameraWish.path = {from}, detail::cameraWish.frame = 0, detail::cameraWish.frames = 1, detail::cameraWish.stay = true; });
        }
        /* Back to the normal camera, after look or in the middle of a playPath. */
        void release() const
        {
            detail::since(18);
            detail::change([] {
                detail::cameraWish.stay = false;
                if (!detail::cameraWish.path.empty())
                    detail::cameraWish.frame = detail::cameraWish.frames + 1;
            });
        }
        __declspec(property(get = getPoint)) CameraPoint point; /* where it is and what it looks at */
        CameraPoint getPoint() const { return {get<Position>(0xC0), get<Position>(0xD0), getAngle(), getTilt()}; }

        float getDistance() const { return get<float>(0x30); }
        float getHeight() const { return get<float>(0x38); }
        float getTilt() const { return static_cast<float>(get<int>(0x40)) * 360 / 65536; }
        float getAngle() const { return static_cast<float>(get<int>(0x9C)) * 180 / 65536; }
        int getMode() const { return get<int>(4); }
        void setDistance(float value) const { wish(&detail::CameraWish::distance, value); }
        void setHeight(float value) const { wish(&detail::CameraWish::height, value); }
        void setTilt(float value) const { wish(&detail::CameraWish::tilt, value); }
        void setAngle(float value) const { wish(&detail::CameraWish::angle, value); }
        void setMode(int value) const
        {
            if (detail::fightCamera && match.running)
                detail::call(0x148A70, {detail::fightCamera, std::clamp(value, 0, 4)});
        }

    private:
        template <class Value>
        static Value get(uint32_t place)
        {
            return detail::fightCamera && match.running ? detail::peek<Value>(detail::fightCamera + place) : Value{};
        }
        static void wish(float detail::CameraWish::*which, float value)
        {
            detail::since(18);
            detail::change([which, value] { detail::cameraWish.*which = value; });
        }
    };
    inline Camera camera;

    /* ---------------------------------------------------------------- 3D in the stage */

    namespace detail
    {
        /* Shapes go through the game's own graphics library (RwIm3D), which moves them into the picture, cuts off what is
         * outside and compares how far away they are. So it is the same with every renderer. */
        struct WorldPoint /* as the library wants it */
        {
            Position place;
            uint32_t color = 0xFFFFFFFF;
            Position normal{0, 1, 0};
            float u = 0, v = 0;
        };
        static_assert(sizeof(WorldPoint) == 36);
        struct WorldShapes
        {
            std::vector<WorldPoint> solid, clear, lines; /* three points a triangle, two a line; clear: one can look through */
        };
        inline WorldShapes worldShapes[2]; /* 1: in front of everything */
        inline std::vector<Function> drawInWorld;
        inline bool worldOpen = false, worldInFront = false;
        constexpr size_t kMostWorldPoints = 30000;

        inline Position plus(Position a, Position b, float times = 1) { return {a.x + b.x * times, a.y + b.y * times, a.z + b.z * times}; }
        inline float dot(Position a, Position b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
        inline Position cameraPlace()
        {
            const uint32_t real = peek<uint32_t>(0x3FFEFC);
            return real ? peek<Position>(real + 0x50) : Position{};
        }
        inline bool worldRoom(size_t points)
        {
            static bool said = false;
            if (!worldOpen)
                return false;
            size_t all = points;
            for (const WorldShapes &one : worldShapes)
                all += one.solid.size() + one.clear.size() + one.lines.size();
            if (all <= kMostWorldPoints)
                return true;
            if (!std::exchange(said, true))
                api->log("world: too many shapes in one picture, the rest is left out");
            return false;
        }
        inline void worldTriangle(Position a, Position b, Position c, uint32_t color)
        {
            WorldShapes &to = worldShapes[worldInFront];
            for (const Position &one : {a, b, c})
                (color >> 24 < 255 ? to.clear : to.solid).push_back({one, color});
        }
        /* A side of a body: darker or lighter by where it looks, and left out when it looks away. */
        inline void worldSide(std::initializer_list<Position> corners, Position normal, Color color, Position eye)
        {
            const std::vector<Position> all(corners);
            if (dot(plus(eye, all[0], -1), normal) <= 0)
                return;
            const float light = std::clamp(0.72f + 0.28f * normal.y + 0.1f * std::abs(normal.x), 0.0f, 1.0f);
            const auto part = [&](int value) { return static_cast<int>(static_cast<float>(value) * light); };
            const uint32_t packed = Color{part(color.red), part(color.green), part(color.blue), color.opacity}.packed();
            for (size_t i = 2; i < all.size(); ++i)
                worldTriangle(all[0], all[i - 1], all[i], packed);
        }

        /* All drawing of a picture goes into one list for the graphics chip. When it is full, the library waits until the chip is
         * done, and that never comes while a mod's call runs. So we stop before, and leave room for the life bars. */
        inline uint32_t worldNumbers = 0; /* the library's own numbers, around gp */
        inline uint32_t worldListRoom()
        {
            const uint32_t from = peek<uint32_t>(worldNumbers - 0x701C), to = peek<uint32_t>(worldNumbers - 0x7020);
            return to > from ? to - from : 0;
        }
        constexpr uint32_t kWorldKeepFree = 96 * 1024;
        inline bool worldListFull(uint32_t bytes)
        {
            static bool said = false;
            if (worldListRoom() >= kWorldKeepFree + bytes)
                return false;
            if (!std::exchange(said, true))
                api->log("world: the picture is full, some shapes are left out");
            return true;
        }
        inline void sendWorld(int kind, const std::vector<WorldPoint> &points)
        {
            constexpr size_t kAtOnce = 288; /* whole lines and whole triangles */
            static uint32_t block = 0;
            if (points.empty() || (!block && !(block = since(18)->mod_memory(kAtOnce * sizeof(WorldPoint)))))
                return;
            for (size_t start = 0; start < points.size(); start += kAtOnce)
            {
                const auto count = static_cast<uint32_t>((std::min)(kAtOnce, points.size() - start));
                if (worldListFull(count * 96 + 4096))
                    return;
                api->write_memory(block, points.data() + start, count * sizeof(WorldPoint));
                if (callNow(0x2B94C8, {block, count, 0x3EE710, 0}).number) /* places that are already in the world */
                    callNow(0x2B8F70, {kind}), callNow(0x2B9570);
            }
        }
        inline void sendWorldShapes()
        {
            if (std::all_of(std::begin(worldShapes), std::end(worldShapes), [](const WorldShapes &one) { return one.solid.empty() && one.clear.empty() && one.lines.empty(); }))
                return;
            /* What is behind has to be drawn first when one can look through it. */
            const Position eye = cameraPlace();
            for (WorldShapes &one : worldShapes)
            {
                std::vector<std::pair<float, size_t>> order;
                for (size_t i = 0; i + 2 < one.clear.size(); i += 3)
                {
                    const Position way = plus(plus(plus(one.clear[i].place, one.clear[i + 1].place), one.clear[i + 2].place), eye, -3);
                    order.emplace_back(-dot(way, way), i);
                }
                std::stable_sort(order.begin(), order.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
                std::vector<WorldPoint> sorted;
                for (const auto &[distance, at] : order)
                    sorted.insert(sorted.end(), one.clear.begin() + static_cast<std::ptrdiff_t>(at), one.clear.begin() + static_cast<std::ptrdiff_t>(at) + 3);
                one.clear.swap(sorted);
            }
            const uint32_t at = scratch(0x100);
            if (!at)
                return;
            /* picture, compare depth, keep depth, mixing (3), fog, which sides */
            constexpr std::array<uint32_t, 8> kSettings{1, 6, 8, 10, 11, 12, 14, 20};
            std::array<uint32_t, 8> before{};
            for (size_t i = 0; i < kSettings.size(); ++i)
                callNow(0x287920, {kSettings[i], at}), before[i] = peek<uint32_t>(at);
            const auto set = [](uint32_t which, uint32_t value) { callNow(0x287948, {which, value}); };
            set(1, 0), set(10, 5), set(11, 6), set(12, 1), set(14, 0), set(20, 1);
            for (int front = 0; front < 2; ++front)
            {
                const WorldShapes &one = worldShapes[front];
                set(6, !front), set(8, !front);
                sendWorld(3, one.solid);
                sendWorld(1, one.lines);
                set(8, 0);
                sendWorld(3, one.clear);
            }
            for (size_t i = 0; i < kSettings.size(); ++i)
                set(kSettings[i], before[i]);
        }

        /* A model that stands in the stage. The game has it on its list, and throws it out with the fight; we draw it. */
        struct Thing
        {
            std::string path;
            Position place, turn;
            float size = 1;
            bool shown = true, gone = false, failed = false, changed = true;
            uint32_t model = 0;
        };
        inline std::vector<std::shared_ptr<Thing>> things;

        inline bool modelThere(uint32_t model)
        {
            uint32_t at = peek<uint32_t>(0x3F003C);
            for (int i = 0; i < 1024 && at >= 0x100000 && at < 0x10000000; ++i, at = peek<uint32_t>(at + 8))
            {
                const uint32_t one = peek<uint32_t>(at);
                if (one < 0x100000)
                    return false;
                if (one == model)
                    return true;
            }
            return false;
        }
        inline void forgetThings() /* the match is left */
        {
            for (const std::shared_ptr<Thing> &one : things)
                one->gone = true;
            things.clear();
        }
        inline void keepThings() /* before the tasks of a frame */
        {
            for (const std::shared_ptr<Thing> &one : things)
            {
                Thing &thing = *one;
                if (thing.model && !modelThere(thing.model))
                    thing.model = 0, thing.changed = true;
                if (thing.gone)
                {
                    if (thing.model)
                        callNow(0x110BC0, {std::exchange(thing.model, 0u)});
                    continue;
                }
                if (thing.failed || !match.running)
                    continue;
                if (!thing.model)
                {
                    thing.model = loadModel(thing.path, 0, modelNumber(thing.path, 0), "world.addModel");
                    if (!thing.model)
                    {
                        thing.failed = true;
                        api->log(("world.addModel: could not put " + thing.path + " into the stage").c_str());
                        continue;
                    }
                }
                if (!std::exchange(thing.changed, false))
                    continue;
                const uint32_t clump = peek<uint32_t>(thing.model + 0x38), frame = clump ? peek<uint32_t>(clump + 4) : 0;
                if (!frame)
                    continue;
                const Turned way = turnedBy(thing.turn);
                std::array<float, 16> made{};
                for (size_t i = 0; i < 3; ++i)
                    for (size_t k = 0; k < 3; ++k)
                        made[i * 4 + k] = way[i][k] * thing.size;
                made[12] = thing.place.x, made[13] = thing.place.y, made[14] = thing.place.z;
                poke(frame + 0x10, made);
                callNow(0x2931C8, {frame});
                callNow(0x113020, {thing.model}); /* the bones follow */
            }
            std::erase_if(things, [](const auto &one) { return one->gone; });
        }

        /* Everything in the stage is drawn, the life bars and texts are not. */
        inline void drawWorld()
        {
            if (!match.running)
                return;
            for (const std::shared_ptr<Thing> &one : things)
                if (one->shown && one->model && modelThere(one->model) && !worldListFull(16384))
                    callNow(0x114DB0, {one->model, 0});
            if (drawInWorld.empty())
                return;
            for (WorldShapes &one : worldShapes)
                one.solid.clear(), one.clear.clear(), one.lines.clear();
            careful("events.drawInWorld", [] {
                worldOpen = true;
                for (const Function &one : drawInWorld)
                    worldInFront = false, one();
                worldOpen = false;
            });
            sendWorldShapes();
        }
    }

    /* A model of yours in the stage, from world.addModel. It stays until the match is left. */
    class WorldModel
    {
    public:
        WorldModel() = default;
        explicit WorldModel(std::shared_ptr<detail::Thing> thing) : m_thing(std::move(thing)) {}
        __declspec(property(get = getPlace, put = setPlace)) Position place; /* where its middle is, in meters */
        __declspec(property(get = getTurn, put = setTurn)) Position turn;    /* in degrees: nods forward, turns around, leans to the side */
        __declspec(property(get = getSize, put = setSize)) float size;       /* 1 is as big as in its file */
        __declspec(property(get = getShown, put = setShown)) bool shown;       /* false too when it is gone */
        /* Takes it away for good. */
        void remove() const { set([](detail::Thing &thing) { thing.gone = true; }); }

        Position getPlace() const { return m_thing ? m_thing->place : Position{}; }
        Position getTurn() const { return m_thing ? m_thing->turn : Position{}; }
        float getSize() const { return m_thing ? m_thing->size : 0; }
        bool getShown() const { return m_thing && m_thing->shown && !m_thing->gone; }
        void setPlace(Position value) const { set([=](detail::Thing &thing) { thing.place = value; }); }
        void setTurn(Position value) const { set([=](detail::Thing &thing) { thing.turn = value; }); }
        void setSize(float value) const { set([=](detail::Thing &thing) { thing.size = value; }); }
        void setShown(bool value) const { set([=](detail::Thing &thing) { thing.shown = value; }); }

    private:
        template <class Change>
        void set(Change how) const
        {
            if (m_thing)
                detail::change([thing = m_thing, how] { how(*thing), thing->changed = true; });
        }
        std::shared_ptr<detail::Thing> m_thing;
    };

    /* Shapes and models at places in the stage, in meters. Fighters and scenery that are nearer cover them. The shapes only
     * work in events.drawInWorld, and are gone in the next picture. */
    class World
    {
    public:
        /* true: the shapes after this are never covered. false again at the start of each drawInWorld function. */
        __declspec(property(get = getInFront, put = setInFront)) bool inFront;
        void line(Position from, Position to, Color color = {}) const
        {
            if (!detail::worldRoom(2))
                return;
            auto &lines = detail::worldShapes[detail::worldInFront].lines;
            lines.push_back({from, color.packed()}), lines.push_back({to, color.packed()});
        }
        void triangle(Position a, Position b, Position c, Color color = {}) const
        {
            if (detail::worldRoom(3))
                detail::worldTriangle(a, b, c, color.packed());
        }
        /* place is the middle; size: how wide (x), high (y) and deep (z); turn: around, in degrees. */
        void box(Position place, Position size, Color color = {}, float turn = 0) const
        {
            if (!detail::worldRoom(36))
                return;
            const auto at = corners(place, size, turn);
            const auto way = detail::turnedBy({0, turn, 0});
            const Position eye = detail::cameraPlace(), right{way[0][0], way[0][1], way[0][2]}, forward{way[2][0], way[2][1], way[2][2]};
            const auto back = [](Position one) { return Position{-one.x, -one.y, -one.z}; };
            detail::worldSide({at[0], at[2], at[6], at[4]}, back(right), color, eye);
            detail::worldSide({at[1], at[3], at[7], at[5]}, right, color, eye);
            detail::worldSide({at[0], at[1], at[5], at[4]}, {0, -1, 0}, color, eye);
            detail::worldSide({at[2], at[3], at[7], at[6]}, {0, 1, 0}, color, eye);
            detail::worldSide({at[0], at[1], at[3], at[2]}, back(forward), color, eye);
            detail::worldSide({at[4], at[5], at[7], at[6]}, forward, color, eye);
        }
        void box(Position place, float size, Color color = {}, float turn = 0) const { box(place, Position{size, size, size}, color, turn); }
        /* Only the edges of a box. */
        void outline(Position place, Position size, Color color = {}, float turn = 0) const
        {
            const auto at = corners(place, size, turn);
            for (int i = 0; i < 8; ++i)
                for (const int side : {1, 2, 4})
                    if (!(i & side))
                        line(at[i], at[i | side], color);
        }
        void outline(Position place, float size, Color color = {}, float turn = 0) const { outline(place, Position{size, size, size}, color, turn); }
        void ball(Position place, float radius, Color color = {}) const
        {
            constexpr int kAround = 16, kUp = 8;
            if (!detail::worldRoom(kAround * kUp * 6))
                return;
            const Position eye = detail::cameraPlace();
            const auto way = [](float around, float up) {
                const float a = around * 6.28318531f / kAround, b = up * 3.14159265f / kUp;
                return Position{std::sin(b) * std::cos(a), std::cos(b), std::sin(b) * std::sin(a)};
            };
            const auto at = [&](int around, int up) { return detail::plus(place, way(static_cast<float>(around % kAround), static_cast<float>(up)), radius); };
            for (int up = 0; up < kUp; ++up)
                for (int around = 0; around < kAround; ++around)
                {
                    const Position normal = way(around + 0.5f, up + 0.5f);
                    if (up == 0)
                        detail::worldSide({at(around, 1), at(around, 0), at(around + 1, 1)}, normal, color, eye);
                    else if (up == kUp - 1)
                        detail::worldSide({at(around, up), at(around + 1, up), at(around, kUp)}, normal, color, eye);
                    else
                        detail::worldSide({at(around, up), at(around + 1, up), at(around + 1, up + 1), at(around, up + 1)}, normal, color, eye);
                }
        }
        /* A round spot that lies flat, for marks on the floor. y a little over the floor (0.02), or the two mix. */
        void disc(Position place, float radius, Color color = {}) const { ring(place, radius, color, radius); }
        /* Only the edge of a disc; width goes inwards. */
        void ring(Position place, float radius, Color color = {}, float width = 0.05f) const
        {
            constexpr int kAround = 40;
            if (!detail::worldRoom(kAround * 6))
                return;
            const float inside = (std::max)(radius - width, 0.0f);
            const auto at = [&](int number, float out) {
                const float a = static_cast<float>(number) * 6.28318531f / kAround;
                return Position{place.x + std::cos(a) * out, place.y, place.z + std::sin(a) * out};
            };
            for (int i = 0; i < kAround; ++i)
            {
                detail::worldTriangle(at(i, radius), at(i + 1, radius), at(i, inside), color.packed());
                if (inside > 0)
                    detail::worldTriangle(at(i + 1, radius), at(i + 1, inside), at(i, inside), color.packed());
            }
        }
        /* Puts a model from your mod's folder into the stage: an .obj with its .mtl and pictures. In any function of yours
         * during a match. Fighters walk through it. */
        WorldModel addModel(const std::string &path, Position place = {}) const
        {
            detail::since(19);
            const auto thing = std::make_shared<detail::Thing>();
            thing->path = path, thing->place = place;
            detail::change([thing] { detail::things.push_back(thing); });
            return WorldModel(thing);
        }

        bool getInFront() const { return detail::worldInFront; }
        void setInFront(bool on) const { detail::worldInFront = on; }

    private:
        static std::array<Position, 8> corners(Position place, Position size, float turn)
        {
            const auto way = detail::turnedBy({0, turn, 0});
            std::array<Position, 8> made;
            for (int i = 0; i < 8; ++i)
            {
                const float x = (i & 1 ? size.x : -size.x) / 2, y = (i & 2 ? size.y : -size.y) / 2, z = (i & 4 ? size.z : -size.z) / 2;
                made[i] = {place.x + x * way[0][0] + z * way[2][0], place.y + y, place.z + x * way[0][2] + z * way[2][2]};
            }
            return made;
        }
    };
    inline World world;

    namespace detail
    {
        /* Round waves of mods: the game draws them, they grow and get weaker here. */
        struct Wave
        {
            uint32_t at;
            float size;
            int frames, age;
            Color color;
        };
        inline std::vector<Wave> waves;
        inline void growWaves()
        {
            std::erase_if(waves, [](Wave &one) {
                const float part = static_cast<float>(++one.age) / static_cast<float>(one.frames);
                if (part >= 1)
                    return true;
                Color color = one.color;
                color.opacity = static_cast<int>(static_cast<float>(color.opacity) * (1 - part));
                poke<float>(one.at + 0x7C, one.size * part);
                poke<uint32_t>(one.at + 0x58, color.packed());
                return false;
            });
        }
    }

    namespace detail
    {
        /* effects.lightning: the game's jagged line, which only knows a start and a direction. So its corners are put where
         * they lead to the end. */
        struct Bolt
        {
            uint32_t at;
            Position from, to;
            Color color;
            int frames, age, old;       /* age: its steps; old: frames since it was made */
            std::array<Position, 16> corners;
            uint32_t branch = 0;        /* what is drawn; it fades after the bolt itself is gone */
        };
        inline std::vector<Bolt> bolts;
        inline uint32_t boltStep = 0;
        inline const Bolt *drawnBolt = nullptr;

        inline Bolt *boltAt(uint32_t at)
        {
            for (Bolt &one : bolts)
                if (one.at == at)
                    return &one;
            return nullptr;
        }
        inline void placeCorners()
        {
            Bolt *const bolt = bolts.empty() ? nullptr : boltAt(boltStep);
            if (!bolt || (peek<uint32_t>(bolt->at + 0x50) & 0x400) == 0x400)
                return;
            const float x = bolt->to.x - bolt->from.x, y = bolt->to.y - bolt->from.y, z = bolt->to.z - bolt->from.z;
            const float wide = std::sqrt(x * x + y * y + z * z) * 0.09f;
            if (bolt->age++ % 3 == 0)
                for (Position &corner : bolt->corners)
                {
                    static std::minstd_rand numbers{1};
                    std::uniform_real_distribution<float> any(-wide, wide);
                    corner = {any(numbers), any(numbers), any(numbers)};
                }
            const uint32_t branch = peek<uint32_t>(peek<uint32_t>(bolt->at + 0xC));
            if (branch < 0x1000)
                return;
            if (bolt->branch != branch)
            {
                for (Bolt &one : bolts)
                    if (one.branch == branch)
                        one.branch = 0;
                bolt->branch = branch;
            }
            const int count = std::clamp<int>(peek<int16_t>(branch + 0x68), 2, 16);
            uint32_t node = peek<uint32_t>(branch + 0x64);
            for (int i = 0; i < count && node; ++i, node = peek<uint32_t>(node + 8))
            {
                const uint32_t point = peek<uint32_t>(node);
                if (point <= 1)
                    break;
                const float part = static_cast<float>(i) / static_cast<float>(count - 1), bend = i == 0 || i == count - 1 ? 0.0f : 1.0f;
                const Position &corner = bolt->corners[static_cast<size_t>(i)];
                poke(point + 0x10, Position{bolt->from.x + x * part + corner.x * bend, bolt->from.y + y * part + corner.y * bend, bolt->from.z + z * part + corner.z * bend});
            }
        }
        inline void colorBolt(uint32_t points, int count)
        {
            if (!drawnBolt)
                return;
            for (int i = 0; i < count && i < 256; ++i)
                poke(points + 0x24 * static_cast<uint32_t>(i) + 0xC,
                     std::array<uint8_t, 3>{static_cast<uint8_t>(drawnBolt->color.red), static_cast<uint8_t>(drawnBolt->color.green), static_cast<uint8_t>(drawnBolt->color.blue)});
        }
    }

    /* Things that are seen for a moment. */
    struct Effects
    {
        /* The sparks and the light of a hit; strength up to 60. */
        void spark(Position place, int strength) const
        {
            detail::soon([place, strength] {
                const uint32_t one = match.players[0].address, two = match.players[1].address, at = detail::scratch(0x80);
                if (!one || !two || !at)
                    return;
                detail::poke(at, place);
                detail::poke(at + 16, Position{0, 1, 0});
                detail::callNow(0x18FFB8, {one, two, at, at + 16, std::clamp(strength, 1, 60), 0, -1, 0});
            });
        }
        /* A flash of lightning between two places; its corners jump around. width in meters. */
        void lightning(Position from, Position to, Color color = {}, int frames = 10, float width = 0.15f) const
        {
            detail::soon([=] {
                if (!match.running)
                    return;
                if (detail::bolts.size() >= 200)
                    return;
                const auto made = detail::callNow(0x18A350, {0});
                const auto picture = detail::callNow(0x169F20, {0, 0, 0});
                if (!made || !made.number || !picture || !picture.number)
                    return;
                const uint32_t at = static_cast<uint32_t>(made.number);
                const Position way{to.x - from.x, to.y - from.y, to.z - from.z};
                const int life = std::clamp(frames, 1, 3600);
                detail::poke<uint32_t>(at + 0x50, 0x480210); /* it stands in the world, not on a bone */
                detail::poke(at + 0x30, from);
                detail::poke(at + 0x40, way);
                detail::poke<int>(at + 0x54, picture.number);
                detail::poke<int16_t>(at + 0x60, static_cast<int16_t>(life));
                detail::poke<int16_t>(at + 0x62, static_cast<int16_t>(life + 10)); /* one branch for its whole life */
                detail::poke<int16_t>(at + 0x64, 0);
                detail::poke<int16_t>(at + 0x68, 1);
                detail::poke<int16_t>(at + 0x6C, 16);
                detail::poke<int>(at + 0x70, 16);
                detail::poke<float>(at + 0x74, width);
                detail::poke<float>(at + 0x78, std::sqrt(way.x * way.x + way.y * way.y + way.z * way.z) / 12);
                detail::poke<float>(at + 0x7C, 0);
                detail::poke(at + 0x88, std::array<int, 3>{0, 0, 0});
                for (detail::Bolt &one : detail::bolts)
                    if (one.at == at)
                        one.at = 0;
                detail::bolts.push_back({at, from, to, color, life, 0, 0, {}});
            });
        }
        /* Particles out of the files that are loaded: file 0 to 63, number: the one in it. */
        void particles(int file, int number, Position place) const
        {
            detail::soon([=] {
                if (file < 0 || file > 63 || number < 0)
                    return;
                const auto made = detail::callNow(0x161190, {0, file, number});
                if (made && made.number)
                    detail::poke(static_cast<uint32_t>(made.number) + 0x20, place);
            });
        }
        /* A glow that a body part leaves behind when it moves, like the one of a fist or a foot. size in meters. */
        void trail(const Player &player, int bone, Color color = {}, int frames = 20, float size = 0.7f) const
        {
            detail::soon([who = player.m_who, bone, color, frames, size] {
                const uint32_t fighter = who.at();
                const auto made = fighter ? detail::callNow(0x179278, {0x40200, 1, fighter}) : detail::Answer{};
                if (!made || !made.number)
                    return;
                const uint32_t at = static_cast<uint32_t>(made.number), first = detail::peek<uint32_t>(at + 0x10);
                detail::poke(at + 0x20, std::array<float, 2>{0.99f, 0.99f}); /* how fast it gets weaker */
                detail::poke<uint32_t>(at + 0x28, color.packed());
                detail::poke<uint32_t>(at + 0x2C, color.packed() & 0xFFFFFF);
                detail::poke<int>(at + 0x30, std::clamp(frames, 1, 3600));
                detail::poke<int>(at + 0x34, 0);
                detail::poke<uint32_t>(at + 0x38, 8u << 16); /* it remembers 8 places */
                detail::poke(at + 0x44, std::array<int, 3>{0, 0, 0});
                if (const uint32_t point = detail::peek<uint32_t>(first))
                {
                    detail::poke<int>(point + 0x10, 1);
                    detail::poke<int>(point + 0x14, bone);
                    detail::poke<float>(point + 0x1C, size);
                }
            });
        }
        /* A round wave that grows, like the one when an attack breaks a guard. */
        void wave(Position place, Color color = {}, float size = 1, int frames = 20) const
        {
            detail::soon([=] {
                static uint32_t next = 0; /* each wave keeps looking at its place */
                const uint32_t matrix = detail::scratch(0x100 + 64 * (next++ % 8));
                const auto made = detail::callNow(0x187328, {0, 4, 3});
                if (!made || !made.number)
                    return;
                const uint32_t at = static_cast<uint32_t>(made.number);
                detail::poke(matrix, std::array<float, 16>{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, place.x, place.y, place.z, 1});
                detail::poke<uint32_t>(at + 4, detail::peek<uint32_t>(at + 4) | 0x600010);
                detail::poke<uint32_t>(at + 0x40, matrix);
                detail::poke<uint32_t>(at + 0x54, color.packed() & 0xFFFFFF); /* the middle and the edge */
                detail::poke<uint32_t>(at + 0x58, color.packed());
                detail::poke<int>(at + 0x70, 1);
                detail::poke<int>(at + 0x74, std::clamp(frames, 1, 600));
                detail::poke<float>(at + 0x7C, 0.01f);
                detail::poke<float>(at + 0x80, 0);
                detail::poke<int>(at + 0x8C, 1);
                detail::waves.push_back({at, size, std::clamp(frames, 1, 600), 0, color});
            });
        }
    };
    inline Effects effects;

    /* ---------------------------------------------------------------- character select */

    class Slot
    {
    public:
        explicit Slot(int item = 0) : m_item(item) {}
        explicit operator bool() const { return m_item != 0; }

        const Slot &fighter(Fighter who, int costume = 0) const { return done(detail::api->grid_set_fighter(m_item, static_cast<int>(who), costume), "fighter"); }
        const Slot &name(const std::string &text) const { return done(detail::api->grid_set_name(m_item, detail::orNull(text)), "name", text); }
        const Slot &smallPicture(const std::string &path) const { return picture(PS2X_PICTURE_SMALL, path); } /* 56x76, in the grid */
        const Slot &bigPicture(const std::string &path) const { return picture(PS2X_PICTURE_BIG, path); }     /* 256x256, looking left */
        const Slot &namePicture(const std::string &path) const { return picture(PS2X_PICTURE_NAME, path); }   /* 256x64 */
        const Slot &barPicture(const std::string &path) const { return picture(PS2X_PICTURE_BAR, path); }     /* up to 200x14, under the health bar */
        const Slot &tint(Color color) const { return done(detail::api->grid_set_color(m_item, color.packed()), "tint"); }
        const Slot &health(int most, int beast = 0) const { return done(detail::api->grid_set_health(m_item, most, beast), "health"); }
        const Slot &addCostume(const Costume &costume) const { return done(detail::api->grid_add_costume(m_item, costume.id), "addCostume"); }
        /* A folder of the mod like the game's chr/nag, "chr/kai": the slot is a character of its own then. See characterSelect.addCharacter. */
        const Slot &files(const std::string &folder) const { return done(detail::since(20)->slot_files(m_item, folder.c_str()), "files", folder); }
        /* This slot always brings another one along, like Ryoho has Mana: a character of your own, or a fighter of the game. If
         * both players would have one and the memory is not enough for two, nobody gets one. */
        const Slot &setPartner(const Slot &who) const { return done(detail::since(21)->slot_partner(m_item, who.id, 0, 0), "setPartner"); }
        const Slot &setPartner(Fighter who, int costume = 0) const { return done(detail::since(21)->slot_partner(m_item, 0, static_cast<int>(who), costume), "setPartner"); }
        /* Moves that only the character of this slot has, as in fighters.get(...). */
        SpecialMove addSpecialMove(const std::string &input, std::function<void(Player &)> run) const { return FighterInfo(Fighter::None, m_item).addSpecialMove(input, std::move(run)); }
        Combo addCombo() const { return FighterInfo(Fighter::None, m_item).addCombo(); }
        AttackChange &attack(int number) const { return FighterInfo(Fighter::None, m_item).attack(number); }
        const Slot &hide() const { return item().hide(), *this; }
        const Slot &show() const { return item().show(), *this; }
        const Slot &moveBefore(const Slot &other) const { return item().moveBefore(other.item()), *this; }
        const Slot &moveToEnd() const { return item().moveToEnd(), *this; }
        /* Return After::Stay to refuse the choice. */
        template <class Run>
        const Slot &onSelect(Run run) const { return item().onSelect(std::move(run)), *this; }
        /* What triangle goes through on this slot. */
        struct Choice
        {
            int number = 0;   /* for MatchSetup and addCostume's fighter */
            std::string name; /* empty for the game's own */
        };
        __declspec(property(get = getCostumes)) std::vector<Choice> costumes;
        std::vector<Choice> getCostumes() const
        {
            std::vector<Choice> all;
            char name[128];
            for (int number; (number = detail::since(22)->slot_costume(m_item, static_cast<int>(all.size()), name, sizeof name)) >= 0;)
                all.push_back({number, name});
            return all;
        }
        /* Another number each time a file in the character's folder is saved; 0 without a folder. Look at it now and then, not in
         * every frame. */
        __declspec(property(get = getSaved)) uint64_t saved;
        uint64_t getSaved() const { return detail::since(22)->slot_saved(m_item); }
        Item item() const { return Item(PS2X_MENU_FIGHTERS, m_item); }
        __declspec(property(get = getId)) int id;
        int getId() const { return m_item; }

    private:
        const Slot &picture(int which, const std::string &path) const { return done(detail::api->grid_set_picture(m_item, which, detail::orNull(path)), "picture", path); }
        const Slot &done(int answer, const char *what, const std::string &about = {}) const
        {
            detail::worked(answer, what, about);
            return *this;
        }
        int m_item;
    };

    struct Cursor
    {
        Slot slot; /* false if the player is not choosing */
        Fighter fighter = Fighter::None;
        int costume = 0;
    };

    namespace detail
    {
        /* The screen with START, STAGE, TIME, ROUNDS and HANDICAP: a part of the script game/g_select. Its variables 5 to 8 are
         * the choices, 0 is the line and 1 the choice in it. */
        inline constexpr uint32_t kRulesBegin = 0x84D0, kRulesEnd = 0xB9E0;
        inline uint32_t rulesScript = 0, rulesFile = 0, rulesThread = 0;
        inline std::array<std::optional<int>, 4> rulesWish; /* stage, handicap, time, rounds; for when it opens */
        inline uint32_t rulesVariable(int number) { return peek<uint32_t>(rulesScript + 0x24) + 4 * static_cast<uint32_t>(number); }
        inline bool rulesOpen()
        {
            if (!rulesScript || peek<int>(0x3FEEDC) != 7)
                return false;
            const uint32_t threads = peek<uint32_t>(rulesScript + 0x10);
            if (!threads || peek<uint32_t>(threads + 0x5C) != rulesFile)
                return false;
            const uint32_t place = peek<uint32_t>(threads + rulesThread + 0x58) - rulesFile;
            return place >= kRulesBegin && place < kRulesEnd && (place < 0x8A50 || place >= 0x8A90);
        }
        /* It is opening: its variables have their first values, only the handicap comes with this command. */
        inline void rulesOpening(ps2x_call *call)
        {
            const uint32_t command = reg(call, PS2X_REG_A2) & 0xFFFFFFF;
            if (peek<uint32_t>(command) != 0x23 || peek<uint32_t>(command + 8) != 0x7FFFFF06)
                return;
            const uint32_t script = reg(call, PS2X_REG_A0) & 0xFFFFFFF, threads = peek<uint32_t>(script + 0x10);
            if (peek<uint32_t>(threads + 0x5C) != command - kRulesBegin)
                return;
            rulesScript = script, rulesFile = command - kRulesBegin, rulesThread = (reg(call, PS2X_REG_A1) & 0xFFFFFFF) - threads;
            poke<int>(command + 4, rulesWish[1].value_or(4));
            for (const int which : {0, 2, 3})
                if (rulesWish[static_cast<size_t>(which)])
                    poke<int>(rulesVariable(5 + which), *rulesWish[static_cast<size_t>(which)]);
            rulesWish = {};
        }
        /* which: 0 stage, 1 handicap, 2 time, 3 rounds */
        inline void setRule(int which, int value)
        {
            if (!rulesOpen())
            {
                rulesWish[static_cast<size_t>(which)] = value;
                return;
            }
            poke<int>(rulesVariable(5 + which), value);
            constexpr std::array<int, 4> lines{1, 4, 2, 3};
            if (peek<int>(rulesVariable(0)) == lines[static_cast<size_t>(which)])
                poke<int>(rulesVariable(1), value);
            /* a small script of our own runs the parts of the menu that show the choices and hand them to the game */
            const uint32_t own = scratch(0x3C0), threads = peek<uint32_t>(rulesScript + 0x10);
            poke(own, std::array<uint32_t, 11>{0x3C01, 0x9A00, 0x3C01, 0xA86C, 0x3C01, 0xB65C, 0x3C01, 0xB840, 0x3C01, 0xB91C, 0});
            const int count = peek<int>(rulesScript + 4);
            for (int i = count - 1; i > 3; --i)
            {
                const uint32_t thread = threads + 0x60 * static_cast<uint32_t>(i);
                if (peek<uint32_t>(thread + 0x58))
                    continue;
                poke<uint32_t>(thread + 0x5C, peek<uint32_t>(rulesScript + 0x18) + static_cast<uint32_t>((count - i) * peek<int>(rulesScript + 0xC)) * 4);
                poke<uint32_t>(thread, 0);
                poke<uint32_t>(thread + 0x58, own + (which == 0 ? 0 : 16));
                break;
            }
        }
    }

    /* What the players pick before a match: the screen with START, STAGE, TIME, ROUNDS and HANDICAP. Set something before it is
     * open, and it starts with that; set it while it is open, and it changes there. The players can still change it. */
    struct Rules
    {
        __declspec(property(get = getOpen)) bool open; /* only to read: the screen is there */
        __declspec(property(get = getStage, put = setStage)) int stage;          /* 1 to 11, 0 is RANDOM */
        __declspec(property(get = getTime, put = setTime)) int time;             /* 20, 40, 60 or 90 seconds, 0 is no limit */
        __declspec(property(get = getRounds, put = setRounds)) int rounds;       /* to win, 1 to 5 */
        __declspec(property(get = getHandicap, put = setHandicap)) int handicap; /* -4 to 4: 0 is even, above it player 1 has more health */
        bool getOpen() const { return detail::rulesOpen(); }
        int getStage() const { return detail::rulesOpen() && detail::peek<int>(detail::rulesVariable(5)) == 11 ? 0 : detail::peek<int>(0x3FEF14); }
        int getTime() const { return detail::kRoundTimes[std::clamp(detail::rulesOpen() ? detail::peek<int>(detail::rulesVariable(7)) : detail::peek<int>(0x3FEF30), 0, 4)]; }
        int getRounds() const { return detail::rulesOpen() ? detail::peek<int>(detail::rulesVariable(8)) + 1 : detail::peek<int>(0x3FEF28); }
        int getHandicap() const
        {
            if (detail::rulesOpen())
                return 4 - detail::peek<int>(detail::rulesVariable(6));
            constexpr std::array<int, 9> health{125, 115, 105, 100, 95, 95, 90, 85, 80};
            const int one = detail::peek<int16_t>(0x3FEFA0), two = detail::peek<int16_t>(0x3FF34C);
            for (int i = 0; i < 9; ++i)
                if (health[static_cast<size_t>(i)] == one && health[static_cast<size_t>(8 - i)] == two)
                    return 4 - i;
            return 0;
        }
        void setStage(int number) const { detail::change([number] { detail::setRule(0, number >= 1 && number <= 11 ? number - 1 : 11); }); }
        void setTime(int seconds) const { detail::change([seconds] { detail::setRule(2, detail::roundTimeNumber(seconds)); }); }
        void setRounds(int count) const { detail::change([count] { detail::setRule(3, std::clamp(count, 1, 5) - 1); }); }
        void setHandicap(int steps) const { detail::change([steps] { detail::setRule(1, 4 - std::clamp(steps, -4, 4)); }); }
    };

    /* A character that a mod has added. */
    struct Character
    {
        Slot slot;
        std::string name; /* what characterSelect.find finds it by */
        Fighter base = Fighter::None;
    };

    struct CharacterSelect
    {
        const Rules rules;

        /* A new slot with that fighter behind it. */
        Slot add(const std::string &name, Fighter fighter, int costume = 0) const
        {
            const Slot made(Menu(PS2X_MENU_FIGHTERS).add(name).id);
            if (made)
                made.fighter(fighter, costume).name(name);
            return made;
        }
        /* A character of your own. Its files are in the mod's folder chr/NAME (small letters, "SHADOW KAI" is chr/shadow_kai) with the
         * game's names: 0000_ps2.dff, 0000_ps2.txd... What is not there comes from the fighter it is based on, which stays as it is. */
        Slot addCharacter(const std::string &name, Fighter base, std::string folder = {}) const
        {
            if (folder.empty())
            {
                folder = "chr/";
                for (const char letter : name)
                    folder += letter == ' ' ? '_' : letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter - 'A' + 'a') : letter;
            }
            const Slot made = add(name, base, -1);
            return made ? made.files(folder) : made;
        }
        /* A slot that shows "?" and only runs your function. */
        template <MenuFunction Run>
        Slot addButton(const std::string &name, Run run) const { return Slot(Menu(PS2X_MENU_FIGHTERS).add(name, std::move(run)).id); }

        Slot find(const std::string &name) const { return Slot(detail::api->menu_find(PS2X_MENU_FIGHTERS, name.c_str())); }
        /* The characters of all mods, without the hidden ones. In start() the ones of later mods are still missing. */
        __declspec(property(get = getCharacters)) std::vector<Character> characters;
        std::vector<Character> getCharacters() const
        {
            std::vector<Character> all;
            char name[128];
            int base = 0;
            for (int item = 0; (item = detail::since(22)->slot_next(item, &base, name, sizeof name)) != 0;)
                all.push_back({Slot(item), name, static_cast<Fighter>(base)});
            return all;
        }
        /* Looks through the folders chr of the running mods again, for new characters and new files. Gives how many characters
         * have something new; the next fight shows it. In events of the game, not in draw, and not while this screen is open. */
        int lookForNew() const { return detail::since(22)->characters_look(); }
        Slot find(Fighter fighter) const
        {
            std::string label;
            for (const char letter : std::string(nameOf(fighter)))
                if (letter != ' ')
                    label += letter >= 'a' && letter <= 'z' ? static_cast<char>(letter - 'a' + 'A') : letter;
            return find(label);
        }
        /* The five secret fighters, on this screen only: nothing is saved. */
        void unlock(Fighter fighter) const { detail::worked(detail::api->grid_unlock(static_cast<int>(fighter), 1), "unlock", nameOf(fighter)); }
        void lock(Fighter fighter) const { detail::worked(detail::api->grid_unlock(static_cast<int>(fighter), 0), "lock", nameOf(fighter)); }
        /* Undoes both: shown or hidden like in the player's save. */
        void resetLock(Fighter fighter) const { detail::worked(detail::api->grid_unlock(static_cast<int>(fighter), -1), "resetLock", nameOf(fighter)); }
        void columns(int count) const { detail::worked(detail::api->grid_columns(count), "columns"); } /* 0: automatic */
        /* player 1 or 2; in a slot's onSelect, 0 is the one who chose */
        Cursor cursor(int player) const
        {
            Cursor found;
            int fighter = 0;
            found.slot = Slot(detail::api->grid_cursor(player - 1, &fighter, &found.costume));
            found.fighter = static_cast<Fighter>(fighter);
            return found;
        }
    };
    inline CharacterSelect characterSelect;

    /* ---------------------------------------------------------------- sound and controllers */

    namespace detail
    {
        inline void play(int what, int number) { call(0x2153F0, {what, number, 0x7F00, 0}); }
    }

    struct Music
    {
        void play(int number) const { detail::play(256, number); } /* from the disc */
        void stop() const { detail::play(256 + 3, 0); }
        void pause() const { detail::call(0x214830); }
        void resume() const { detail::call(0x214850); }
        void fade() const { detail::call(0x214870); }
        /* In percent; below 0 is what the player set in the options. */
        __declspec(property(get = getVolume, put = setVolume)) int volume;
        int getVolume() const { return detail::volumeOr(detail::musicVolume, 0x3EFD1C); }
        void setVolume(int percent) const { detail::musicVolume = (std::min)(percent, 100), detail::call(0x2143C8, {detail::musicVolume}); }
    };

    /* The first digit of a number (hexadecimal) says where the sound is from: 0 menus, 1 fight, 2 first fighter, 3 second
     * fighter, 4 stage. Only sounds that are loaded play. */
    struct SoundEffects
    {
        void play(int number) const { detail::play(768, number); }
        void stop(int number = -1) const { detail::call(0x215270, {number}); } /* below 0 stops all */
        bool isPlaying(int number) const { return detail::callNow(0x215308, {number}).number != 0; } /* not in drawing functions */
        __declspec(property(get = getVolume, put = setVolume)) int volume;
        int getVolume() const { return detail::volumeOr(detail::effectVolume, 0x3EFD1A); }
        void setVolume(int percent) const { detail::effectVolume = (std::min)(percent, 100), detail::call(0x214428, {detail::effectVolume}); }
    };

    struct Voices
    {
        void play(int number) const { detail::play(512, number); } /* from the disc */
        void stop() const { detail::call(0x214C48); }
    };

    struct Echo
    {
        void start(int kind, int strength) const { detail::call(0x214500, {std::clamp(kind, 0, 9), std::clamp(strength, 0, 127), 0, 0}); }
        void stop() const { detail::call(0x2144D0); }
    };

    struct Sound
    {
        Music music;
        SoundEffects effects;
        Voices voices;
        Echo echo;
    };
    inline Sound sound;

    /* A controller, whatever screen it is on. player.input knows what the buttons mean in a fight. */
    namespace detail
    {
        inline std::atomic<uint32_t> pressesNext[3]; /* player 1, player 2, both as one */
    }

    class Controller
    {
    public:
        explicit constexpr Controller(uint32_t address) : m_at(address) {}
        bool held(Button button) const { return has(0xC, button); }
        bool pressed(Button button) const { return has(0x10, button); }  /* in this frame */
        bool released(Button button) const { return has(0x14, button); } /* in this frame */
        /* As if it was pressed for one frame, the next one. For a fighter's attacks use player.press. */
        void press(Button button) const { detail::pressesNext[m_at == 0x3EE140 ? 0 : m_at == 0x3EE18C ? 1 : 2] |= static_cast<uint32_t>(button); }
        bool repeated(Button button) const { return has(0x18, button); } /* again and again while held, like in menus */
        /* How hard it is pressed, 0 to 255; not for Start, Select, L3 and R3. */
        int pressure(Button button) const
        {
            constexpr Button order[] = {Button::Right, Button::Left, Button::Up, Button::Down, Button::Triangle, Button::Circle,
                                        Button::Cross, Button::Square, Button::L1, Button::R1, Button::L2, Button::R2};
            for (uint32_t i = 0; i < 12; ++i)
                if (order[i] == button)
                    return detail::peek<uint8_t>(m_at + 0x32 + i);
            return 0;
        }
        __declspec(property(get = getConnected)) bool connected;
        /* 0 is in the middle. */
        __declspec(property(get = getLeftStickX)) int leftStickX;
        __declspec(property(get = getLeftStickY)) int leftStickY;
        __declspec(property(get = getRightStickX)) int rightStickX;
        __declspec(property(get = getRightStickY)) int rightStickY;
        bool getConnected() const { return detail::peek<int16_t>(m_at) == 99; }
        int getLeftStickX() const { return detail::peek<int16_t>(m_at + 0x1E); }
        int getLeftStickY() const { return detail::peek<int16_t>(m_at + 0x20); }
        int getRightStickX() const { return detail::peek<int16_t>(m_at + 0x22); }
        int getRightStickY() const { return detail::peek<int16_t>(m_at + 0x24); }

    private:
        bool has(uint32_t place, Button button) const { return (detail::peek<uint32_t>(m_at + place) & static_cast<uint32_t>(button)) != 0; }
        uint32_t m_at;
    };

    struct Controllers
    {
        Controller players[2]{Controller(0x3EE140), Controller(0x3EE18C)};
        Controller any{0x3EE270}; /* both as one */
    };
    inline Controllers controllers;

    /* ---------------------------------------------------------------- what the parts of br4.h do in the game's functions */

    namespace detail
    {
        using PlayerEvent = std::function<void(Player &)>;
        using TwoEvent = std::function<void(Player &, Player &)>;
        inline std::vector<std::function<void(Player &, Player &, int)>> hit;
        inline std::vector<TwoEvent> guard, throwStart;
        inline std::vector<PlayerEvent> knockOut, beastChange;
        inline std::vector<std::function<void(Player &, int)>> attackStart, actionChange;
        inline std::vector<std::function<void(Player &, SpecialMove)>> specialMove;
        inline std::vector<std::function<void(Player &, FightButton)>> buttonPressed;

        template <class All, class... Given>
        void tell(const All &all, const char *what, Given &&...given)
        {
            careful(what, [&] {
                for (const auto &one : all)
                    one(given...);
            });
        }

        inline constexpr uint32_t kAttackButtons = 16 | 32 | 64;

        inline bool cutOff(const Player &player)
        {
            return player.knockedOut || player.getState(PlayerState::Hurt) || player.getState(PlayerState::Thrown) || player.getState(PlayerState::Flying) ||
                   player.getState(PlayerState::Lying);
        }
        inline void startStep(const Player &player, const OwnStep &step)
        {
            if (step.own)
                player.startAttack(*step.own);
            else
                player.startAttack(step.attack);
        }

        /* An own attack runs inside one of the game's: that one's script stands still, and everything it had set gets replaced. */
        struct OwnAttack
        {
            std::shared_ptr<Attack> attack;
            size_t hit = 0;
            bool runs = false;
            int waits = 0, over = -1; /* over: when the last hit was over, in the time of the action */
        };
        inline OwnAttack ownAttacks[2];

        inline void startOwn(int index, const Attack &attack)
        {
            if (attack.animation < 0)
                return api->log("startAttack: your attack needs an animation");
            for (const Hit &hit : attack.hits)
                if (hit.boxes.empty())
                    api->log("startAttack: a hit without a hit box never hits (addHitBox)");
            ownAttacks[index] = {std::make_shared<Attack>(attack)};
            if (attack.hits.empty()) /* only the animation: a hit without a box that waits until it is over */
            {
                Attack &all = *ownAttacks[index].attack;
                const float length = match.players[index].animation.lengthOf(attack.animation);
                if (length <= 0)
                {
                    ownAttacks[index] = {};
                    return api->log("startAttack: the fighter has no animation with this number");
                }
                Hit &none = all.addHit();
                none.windup = (std::max)(static_cast<int>(std::lround(length * 60)) - 1, 1), none.active = 1;
                none.damage = none.strength = 0, all.recovery = 0;
            }
            wishes[index].action = kCarrier + 144;
        }
        inline uint32_t scriptOf(uint32_t fighter)
        {
            const uint32_t script = peek<uint32_t>(fighter + 0x30);
            return script ? peek<uint32_t>(script + 0x18) : 0;
        }
        inline void beginHit(uint32_t fighter, const Hit &hit)
        {
            const int windup = (std::max)(hit.windup, 1);
            callNow(0x1275E0, {fighter, 0, windup, windup + (std::max)(hit.active, 1)});
            callNow(0x127388, {fighter, 0, hit.damage, hit.strength});
            callNow(0x126A50, {fighter, hit.hitStun});
            callNow(0x126A40, {fighter, (std::max)(hit.guardStun, 0)});
            const int bone = hit.boxes.empty() ? 10 : hit.boxes[0].bone;
            uint32_t marks = hit.strength > 20 ? 0x20 : hit.strength > 15 ? 0x10 : 0x8;
            marks |= bone >= 15 && bone <= 20 ? 0x400 : 0x200; /* a kick or a punch */
            marks |= hit.height == AttackHeight::High ? 0x100 : hit.height == AttackHeight::Low ? 0x40 : 0x80;
            switch (hit.reaction)
            {
            case HitReaction::Stagger: marks |= 0x100000; break;
            case HitReaction::KnockAway: marks |= 0x200000; break;
            case HitReaction::Launch: marks |= 0x400000; break;
            case HitReaction::Slam: marks |= 0x4000000; break;
            default: break;
            }
            poke<uint32_t>(fighter + 0x124, marks);
            for (const Hit::Box &box : hit.boxes)
            {
                poke(scratch(0x60), std::array<float, 4>{box.offset.x, box.offset.y, box.offset.z, box.size});
                callNow(0x135020, {fighter, 0, box.bone, scratch(0x60)});
            }
            const uint32_t moves = peek<uint32_t>(fighter + 0x104);
            const float now = moves ? peek<float>(moves + 8) : 0;
            std::array<float, 3> part{0, 0, 0}; /* from, to and the speed between them */
            if (hit.hitsAt >= 0 && hit.hitsAt / 60.0f > now)
                part = {now, hit.hitsAt / 60.0f, (hit.hitsAt / 60.0f - now) * 60.0f / static_cast<float>(windup)};
            poke(fighter + 0x108, part);
        }
        inline void runOwnAttacks()
        {
            for (int index = 0; index < 2; ++index)
            {
                OwnAttack &own = ownAttacks[index];
                if (!own.attack)
                    continue;
                const Who who{index, false};
                const uint32_t fighter = who.at(), script = fighter ? scriptOf(fighter) : 0;
                const bool carrier = script && peek<int>(fighter + 0x470) == kCarrier + 144;
                if (!own.runs)
                {
                    if (!script || ++own.waits > 60)
                        own = {};
                    else if (carrier && wishes[index].action < 0)
                    {
                        own.runs = true;
                        poke<int>(script + 0x2C, 0);
                        callNow(0x1194C8, {who.moves(), own.attack->animation}, {5 / 60.0f}); /* mixes for 5 frames, like the game's */
                        beginHit(fighter, own.attack->hits[0]);
                    }
                    continue;
                }
                if (!carrier || wishes[index].action >= 0 || cutOff(*playerAt(fighter)))
                {
                    if (script && peek<int>(script + 0x2C) == 0)
                        poke<int>(script + 0x2C, 256); /* something else came: the script goes on */
                    own = {};
                    continue;
                }
                if (peek<int>(fighter + 0x4E4) > 0 || peek<int>(fighter + 0x4E0) > 0)
                    continue;
                if (own.hit + 1 < own.attack->hits.size())
                    beginHit(fighter, own.attack->hits[++own.hit]);
                else if (const int time = peek<int>(fighter + 0x4DC); own.over < 0)
                    own.over = time;
                else if (time - own.over >= own.attack->recovery * 256)
                {
                    poke<int>(script + 0x2C, 256);
                    wishes[index].action = 1;
                    own = {};
                }
            }
        }

        /* player.shoot: the game still has its code for things that fighters shoot, but no fighter uses it. */
        struct Shot
        {
            Who who;
            uint32_t fighter, at;
            Projectile what;
            Position speed; /* where it goes, meters per frame */
        };
        inline std::vector<Shot> shots;
        inline Position chestOf(uint32_t fighter)
        {
            Position place = peek<Position>(fighter + 0x3C0);
            return {place.x, place.y + 1.0f, place.z};
        }
        inline float lengthOf(Position way) { return std::max(std::sqrt(way.x * way.x + way.y * way.y + way.z * way.z), 0.0001f); }

        inline void shootFrom(Who who, const Projectile &what, int bone)
        {
            soon([who, what, bone] {
                const uint32_t fighter = who.at(), from = boneAt(who.model(), bone), other = fighter ? peek<uint32_t>(fighter + 0x38) : 0;
                if (!match.running || !from || !other || !peek<uint32_t>(0x4007C0) || shots.size() >= 60)
                    return;
                uint32_t marks = what.strength > 20 ? 0x20 : what.strength > 15 ? 0x10 : 0x8;
                marks |= 0x200 | (what.height == AttackHeight::High ? 0x100 : what.height == AttackHeight::Low ? 0x40 : 0x80);
                marks |= what.reaction == HitReaction::Stagger ? 0x100000 : what.reaction == HitReaction::KnockAway ? 0x200000
                       : what.reaction == HitReaction::Launch ? 0x400000 : what.reaction == HitReaction::Slam ? 0x4000000 : 0;
                const uint32_t table = scratch(0x340);
                poke(table, std::array<int, 24>{0x61, static_cast<int>(marks), 0, what.damage, 0, 0, std::max(what.startsHitting, 0),
                                                std::max(what.hitsFor, 1), 0x8, static_cast<int>(what.size * 100), 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                                                std::max(what.startsHitting, 0) + std::max(what.hitsFor, 1), 0, 0});
                callNow(0x151BB0, {fighter, 0, table});
                const uint32_t at = peek<uint32_t>(0x4007CC);
                if (!at || peek<uint32_t>(at + 0x18) != fighter || !peek<uint32_t>(at + 0x4C))
                    return;
                const Position place = peek<Position>(from + 0x30), goal = chestOf(other);
                Position way{goal.x - place.x, 0, goal.z - place.z};
                const float distance = lengthOf(way), turn = what.up * 3.14159265f / 180;
                way = {way.x / distance * std::cos(turn) * what.speed, std::sin(turn) * what.speed, way.z / distance * std::cos(turn) * what.speed};
                poke(at + 0x50, place), poke(at + 0x60, place), poke(at + 0xA0, place), poke(at + 0xB0, place);
                poke<float>(peek<uint32_t>(at + 0x4C) + 8, 0); /* we move it ourselves */
                std::erase_if(shots, [at](const Shot &one) { return one.at == at; });
                shots.push_back({who, fighter, at, what, way});
            });
        }

        /* A frame of everything that was shot. The game tests what it touches and takes it away. */
        inline void moveShots()
        {
            if (shots.empty() || match.paused)
                return;
            std::erase_if(shots, [](const Shot &one) {
                if (one.who.at() != one.fighter)
                    return true;
                uint32_t node = peek<uint32_t>(one.fighter + 0x508);
                for (int i = 0; i < 200 && node; ++i, node = peek<uint32_t>(node + 8))
                {
                    const uint32_t shot = peek<uint32_t>(node);
                    if (shot <= 1)
                        break;
                    if (shot == one.at)
                        return false;
                }
                return true;
            });
            for (Shot &one : shots)
            {
                if (peek<uint32_t>(one.at + 0x10) & 0x1E) /* it touched something: this is its last step */
                    continue;
                if (const uint32_t other = peek<uint32_t>(one.fighter + 0x38); one.what.follows > 0 && other)
                {
                    const Position place = peek<Position>(one.at + 0x50), goal = chestOf(other);
                    const Position way{goal.x - place.x, goal.y - place.y, goal.z - place.z};
                    const float fast = lengthOf(one.speed), distance = lengthOf(way), part = std::min(one.what.follows, 1.0f);
                    Position mixed{one.speed.x / fast * (1 - part) + way.x / distance * part, one.speed.y / fast * (1 - part) + way.y / distance * part, one.speed.z / fast * (1 - part) + way.z / distance * part};
                    const float length = lengthOf(mixed);
                    one.speed = {mixed.x / length * fast, mixed.y / length * fast, mixed.z / length * fast};
                }
                const float fast = lengthOf(one.speed), next = std::clamp(fast * one.what.faster, one.what.slowest, std::max(one.what.slowest, one.what.fastest)) / fast;
                one.speed = {one.speed.x * next, one.speed.y * next - one.what.falls, one.speed.z * next};
                const float now = lengthOf(one.speed);
                poke(one.at + 0x70, std::array<float, 4>{one.speed.x / now, one.speed.y / now, one.speed.z / now, 0});
                const uint32_t moves = peek<uint32_t>(one.at + 0x4C);
                poke(moves + 8, std::array<float, 4>{now, 1, now, now});
            }
            const std::vector<Shot> all = shots; /* onFrame may shoot again */
            for (const Shot &one : all)
            {
                const Position place = peek<Position>(one.at + 0x50);
                if (one.what.color.opacity > 0)
                {
                    const float now = lengthOf(one.speed), half = one.what.size * 1.2f / now;
                    const Position part{one.speed.x * half, one.speed.y * half, one.speed.z * half};
                    effects.lightning({place.x - part.x, place.y - part.y, place.z - part.z}, {place.x + part.x, place.y + part.y, place.z + part.z}, one.what.color, 2, one.what.size * 2);
                }
                if (one.what.onFrame)
                    careful("a projectile's onFrame", [&] { one.what.onFrame(place); return 0; });
            }
        }

        /* Can a move start now? */
        inline bool ready(const Player &player)
        {
            if (!match.fighting || cutOff(player))
                return false;
            for (const PlayerState one : {PlayerState::Throwing, PlayerState::GettingUp, PlayerState::SafeLanding, PlayerState::Dodging, PlayerState::Guarding,
                                          PlayerState::Attacking, PlayerState::InAir})
                if (player.getState(one))
                    return false;
            return true;
        }

        inline void endMove(Player &player, Doing &now, bool finished)
        {
            const std::shared_ptr<OwnMove> move = std::exchange(now.move, nullptr);
            /* an animation that ran to its end stays there: back to the one before */
            if (finished && now.movePose >= 0 && player.animation.number == now.movePose && now.poseBefore != now.movePose)
                player.animation.play(now.poseBefore, 0.1f);
            if (move->ended)
                careful("the end of a special move", [&] { move->ended(player, finished); });
        }

        /* Once per frame for each player that has moves of yours: starts them, goes on with them. Returns the buttons the game
         * may not see. */
        inline uint32_t ownStep(Player &player, uint32_t held, uint32_t pressed)
        {
            Doing &now = doing[player.m_who.index];
            const uint32_t at = player.address;
            if (now.fighter != at)
                now = Doing{}, now.fighter = at;
            now.history.add(held, pressed);
            const Fighter who = player.fighter;

            if (now.move)
            {
                ++now.age;
                if (cutOff(player))
                    endMove(player, now, false);
                else if (now.age > 2)
                {
                    const int action = player.action, pose = player.animation.number;
                    const float time = player.animation.time;
                    const bool acting = now.moveAction >= 144 ? action == now.moveAction && (now.age < 10 || player.getState(PlayerState::Attacking)) : false;
                    now.still = pose == now.movePose && time != now.poseTime ? 0 : now.still + (player.animation.paused ? 0 : 1);
                    now.poseTime = time;
                    if (now.age == 3 && now.moveAction < 144 && action >= 144)
                        now.moveAction = action; /* it started an attack */
                    else if (!acting && now.still > 2)
                        endMove(player, now, true);
                }
                if (now.move)
                    return ~0u;
            }

            if (now.attack >= 0)
            {
                ++now.since;
                const bool runs = player.action == now.attack + 144;
                now.started = now.started || runs;
                if (cutOff(player) || (!runs && (now.started || now.since > 30)))
                    now.attack = -1, now.combos.clear(), now.next = nullptr;
                else if (runs)
                {
                    const bool hits = player.attack.framesUntilHit == 0 && player.attack.framesHitting > 0;
                    now.hitting = now.hitting || hits;
                    now.after = hits || !now.hitting ? -1 : now.after + 1;
                    if (!now.next)
                        for (const auto &combo : now.combos)
                            if (combo->steps.size() > now.step + 1)
                            {
                                const auto &step = combo->steps[now.step + 1];
                                if ((step->latest < 0 || now.after <= step->latest) && now.history.ends(step->input, (std::min)(now.since, 12 + 8 * length(step->input))))
                                {
                                    now.next = step;
                                    break;
                                }
                            }
                    if (now.next && now.after >= now.next->earliest)
                    {
                        const std::shared_ptr<OwnStep> next = std::exchange(now.next, nullptr);
                        ++now.step;
                        std::erase_if(now.combos, [&](const auto &combo) {
                            return combo->steps.size() <= now.step || combo->steps[now.step]->text != next->text || combo->steps[now.step]->attack != next->attack || combo->steps[now.step]->own != next->own;
                        });
                        now.attack = next->attack, now.since = 0, now.after = -1, now.hitting = false, now.started = false;
                        startStep(player, *next);
                    }
                }
                if (now.attack >= 0)
                    return kAttackButtons;
            }

            if (!pressed || !ready(player))
                return 0;
            int slot = -1; /* asked for once, and only if a move wants to know */
            const auto his = [&](const auto &one) { return one->slot ? one->slot == (slot < 0 ? slot = player.slot : slot) : one->fighter == who; };
            const std::shared_ptr<OwnMove> *best = nullptr;
            for (const auto &one : ownMoves) /* the longest input wins, then the one added last */
                if (his(one) && (!one->needsBeast || player.isBeast) && now.history.ends(one->input, one->frames) &&
                    (!best || length(one->input) >= length((*best)->input)))
                    best = &one;
            const std::shared_ptr<OwnStep> *first = nullptr;
            for (const auto &combo : ownCombos)
                if (his(combo) && !combo->steps.empty() && now.history.ends(combo->steps[0]->input, 8 + 8 * length(combo->steps[0]->input)) &&
                    (!first || length(combo->steps[0]->input) >= length((*first)->input)))
                    first = &combo->steps[0];
            if (first && (!best || length((*first)->input) > length((*best)->input)))
            {
                const std::shared_ptr<OwnStep> step = *first;
                now.combos.clear();
                for (const auto &combo : ownCombos)
                    if (his(combo) && !combo->steps.empty() && combo->steps[0]->text == step->text && combo->steps[0]->attack == step->attack && combo->steps[0]->own == step->own)
                        now.combos.push_back(combo);
                now.step = 0, now.attack = step->attack, now.since = 0, now.after = -1, now.hitting = false, now.started = false, now.next = nullptr;
                startStep(player, *step);
                return kAttackButtons;
            }
            if (!best)
                return 0;
            now.move = *best;
            now.age = 0, now.still = 0, now.moveAction = 0, now.poseTime = -1;
            now.poseBefore = player.animation.number;
            careful("a special move", [&] { now.move->run(player); });
            now.movePose = player.animation.number != now.poseBefore ? player.animation.number : -1;
            now.history.clear();
            return ~0u;
        }

        inline uint32_t takesButtons = 0; /* the fighter that gets its buttons right now */

        /* The fighter has its buttons for this frame: now ours. */
        inline void afterButtons()
        {
            const uint32_t fighter = std::exchange(takesButtons, 0);
            Player *const player = playerAt(fighter);
            if (!player)
                return;
            static uint32_t lastHeld[4] = {}; /* the players, then their partners */
            static uint64_t lastFrame[4] = {};
            const int side = player->id == 2, mine = side + (player->m_who.second ? 2 : 0);
            const uint64_t frame = detail::frames;
            const uint32_t before = peek<uint16_t>(fighter + 0x5F8); /* what the game got, own moves can keep some back */
            const uint32_t last = lastFrame[mine] + 1 == frame ? lastHeld[mine] : before;
            uint32_t held = peek<uint16_t>(fighter + 0x5FA);
            const uint32_t given = held;
            if (Wish *const wish = wishOf(fighter))
            {
                if (wish->copy && mine > 1)
                    held = lastHeld[side];
                if (wish->block)
                    held = 0;
                if (!wish->play.empty())
                {
                    held = wish->play.front().buttons;
                    if (--wish->play.front().frames <= 0)
                        wish->play.pop_front();
                }
                for (Wish::Step &one : wish->press)
                    held |= one.buttons, --one.frames;
                std::erase_if(wish->press, [](const Wish::Step &one) { return one.frames <= 0; });
            }
            const uint32_t all = held, pressed = held & ~last;
            for (const FightButton one : fightButtons)
                if (pressed & static_cast<uint32_t>(one))
                    tell(buttonPressed, "events.buttonPressed", *player, one);
            if (!player->m_who.second && (!ownMoves.empty() || !ownCombos.empty()))
                held &= ~ownStep(*player, held, pressed);
            lastHeld[mine] = all, lastFrame[mine] = frame;
            if (held == given)
                return;
            poke<uint16_t>(fighter + 0x5FA, static_cast<uint16_t>(held));
            poke<uint16_t>(fighter + 0x5FC, static_cast<uint16_t>(held & ~before));
            poke<uint16_t>(fighter + 0x5FE, static_cast<uint16_t>(held & ~before));
            poke<uint16_t>(fighter + 0x600, static_cast<uint16_t>(before & ~held));
        }

        /* About how many KB stay free in a fight with these fighters; measured, it comes out within a few KB. When there
         * is not enough, the game loads forever. */
        inline int fightersSize(int fighter)
        {
            static constexpr int kSizes[] = {2704, 2419, 2063, 2379, 2704, 2571, 2054, 2704, 2265, 2259, 2101, 2234, 1850, 2425, 2626, 1897, 2704, 2482, 2674, 2250, 1255, 1163, 1163};
            return fighter >= 0 && fighter < 23 ? kSizes[fighter] : 2704;
        }
        inline int roomLeft(const std::vector<int> &fighters)
        {
            static constexpr int kStages[] = {3018, 1664, 2476, 1447, 2179, 2999, 3018, 1743, 1242, 1467, 1710, 603};
            const int stage = peek<int>(0x3FEF14);
            uint32_t biggest = 0;
            uint32_t at = peek<uint32_t>(kHeap);
            const uint32_t first = at;
            for (int i = 0; i < 100000 && at >= 0x100000 && at < 0x10000000 && (i == 0 || at != first); ++i)
            {
                const auto block = peek<std::array<uint32_t, 4>>(at); /* next, before, size, used */
                biggest = block[3] ? biggest : (std::max)(biggest, block[2]);
                at = block[0];
            }
            int left = static_cast<int>(biggest / 1024) - (stage >= 1 && stage <= 11 ? kStages[stage] : kStages[0]) * 3 / 4 - 1290;
            for (const int fighter : fighters)
                left -= fightersSize(fighter) * 3 / 8;
            return left;
        }

        /* The fight's two fighters are built: now the partners that mods want, in the way the game builds Mana. */
        inline void buildPartners()
        {
            constexpr uint32_t kList = 0x3FFE28; /* the two fighters, then their partners */
            std::vector<int> all;
            int partners = 0;
            for (uint32_t i = 0; i < 4; ++i)
                if (const uint32_t fighter = peek<uint32_t>(kList + 4 * i))
                    all.push_back(peek<int>(fighter + 0x18)), partners += i > 1;
            for (uint32_t side = 0; side < 2; ++side)
            {
                const uint32_t list = kList + 4 * side, fighter = peek<uint32_t>(list);
                if (!fighter || peek<uint32_t>(list + 8))
                    continue; /* there is one, of the game's or another mod's */
                PartnerWish wish = sidePartners[side];
                if (wish.fighter == Fighter::None)
                    if (const auto found = fighterPartners.find(peek<int>(fighter + 0x18)); found != fighterPartners.end())
                        wish = found->second;
                const int who = static_cast<int>(wish.fighter);
                if (wish.fighter == Fighter::None)
                    continue;
                all.push_back(who);
                /* the packed files of three fighters are kept in a place of their own, those of a fourth need room too */
                if (roomLeft(all) < (partners ? 100 + fightersSize(who) * 3 / 10 : 100))
                {
                    api->log((std::string("setPartner: no room in the PS2's memory for ") + nameOf(wish.fighter) + " in this fight").c_str());
                    all.pop_back();
                    continue;
                }
                if (worked(callNow(0x1412C8, {peek<uint32_t>(fighter + 0x30), who, wish.costume, 0}).number, "setPartner", nameOf(wish.fighter)))
                    ++partners;
            }
        }

        inline uint32_t choosesAction = 0; /* the fighter that picks its next move right now */

        /* The game picked the next move of a fighter: a wished one instead. */
        inline AttackChange *changeOf(const Player &player, int attack)
        {
            const std::lock_guard<std::recursive_mutex> hold(attackLock);
            if (attackChanges.empty())
                return nullptr;
            auto found = attackChanges.end();
            if (attackChanges.rbegin()->first.slot > 0) /* somebody changed the attacks of a slot */
                if (const int slot = player.slot)
                    found = attackChanges.find({slot, 0, attack});
            if (found == attackChanges.end())
                found = attackChanges.find({0, static_cast<int>(player.fighter), attack});
            return found == attackChanges.end() ? nullptr : &found->second;
        }
        inline bool isRemoved(uint32_t fighter, int attack)
        {
            if (attackChanges.empty())
                return false;
            const Player *const player = playerAt(fighter);
            const AttackChange *const change = player ? changeOf(*player, attack) : nullptr;
            return change && change->removed;
        }

        inline void afterChoice(ps2x_call *call)
        {
            const uint32_t fighter = std::exchange(choosesAction, 0);
            Wish *const wish = wishOf(fighter);
            if (!wish || wish->action < 0)
            {
                const int chosen = static_cast<int>(reg(call, PS2X_REG_V0));
                if (chosen >= 144 && isRemoved(fighter, (chosen & 0xFFF) - 144))
                    api->set_reg(call, PS2X_REG_V0, static_cast<uint64_t>(int64_t{-1})); /* nothing new */
                return;
            }
            const int action = std::exchange(wish->action, -1);
            if (peek<int>(fighter + 0x470) == action)
                poke(fighter + 0x470, std::array<int, 2>{0, -1}); /* the same one again: 0x126710 starts it if the one before (+0x474) is another */
            api->set_reg(call, PS2X_REG_V0, static_cast<uint64_t>(action));
        }

        /* What changed since the last frame, for the events that need no hook. */
        inline void watchPlayers()
        {
            struct Before
            {
                uint32_t at = 0;
                bool out = false, beast = false, throwing = false;
            };
            static Before last[2];
            if (knockOut.empty() && beastChange.empty() && throwStart.empty())
                return;
            for (int i = 0; i < 2; ++i)
            {
                Player &player = match.players[i];
                const Before before = last[i];
                last[i] = {player.address, player.knockedOut, player.isBeast, player.getState(PlayerState::Throwing)};
                if (!last[i].at || last[i].at != before.at)
                    continue;
                if (last[i].out && !before.out)
                    tell(knockOut, "events.knockOut", player);
                if (last[i].beast != before.beast)
                    tell(beastChange, "events.beastChange", player);
                if (last[i].throwing && !before.throwing)
                    tell(throwStart, "events.throwStart", player, otherOf(player));
            }
        }

        inline void keepHats()
        {
            for (const std::shared_ptr<Hat> &one : hats)
            {
                Hat &hat = *one;
                if (!hat.number)
                {
                    for (hat.number = modelNumber(hat.path, hat.bone);
                         std::any_of(hats.begin(), hats.end(), [&](const auto &other) { return other != one && other->number == hat.number && other->who.index == hat.who.index && other->who.second == hat.who.second; });)
                        ++hat.number;
                }
                hat.body = match.running ? hat.who.model() : 0;
                hat.model = hat.body ? pieceOf(hat.body, hat.number) : 0;
                if (hat.gone)
                {
                    if (hat.model)
                        callNow(0x1116B8, {hat.model}), callNow(0x110BC0, {hat.model});
                    hat.model = 0;
                    continue;
                }
                if (hat.model) /* the mark for: not drawn */
                    mark(hat.model, 0x400000, !hat.shown || (!hat.onBeast && (hat.who.get(0x20) & 0xF0)));
                if (!hat.body || hat.failed == hat.body || (hat.model && !hat.changed))
                    continue;
                if (!hat.model && (!boneRecord(hat.body, hat.bone) || !hang(hat)))
                {
                    hat.failed = hat.body;
                    api->log(("attachModel: could not hang " + hat.path + " on bone " + std::to_string(hat.bone)).c_str());
                    continue;
                }
                placeHat(hat);
                hat.changed = false;
            }
            std::erase_if(hats, [](const auto &one) { return one->gone; });
        }

        inline void slowDown()
        {
            if (slow >= 1)
                return;
            if (!match.running || (slowFrames > 0 && --slowFrames == 0))
            {
                slow = 1;
                return;
            }
            slowSum += slow;
            if (slowSum >= 1)
                slowSum -= 1;
            else
                callNow(0x107938, {2});
        }
    }

    /* ---------------------------------------------------------------- when things happen; all of them only in start() */

    namespace detail
    {
        template <class Run>
        void addTo(std::vector<Run> &to, Run one, const char *what)
        {
            if (starting)
                to.push_back(std::move(one));
            else
                api->log((std::string("events.") + what + " only works in start()").c_str());
        }

        /* Who hits whom right now. */
        struct Landing
        {
            Player *attacker = nullptr, *victim = nullptr;
        };
        inline Landing landing;
        inline void hookHits()
        {
            hookOnce(0x135AE0, false, [](ps2x_call *call) {
                landing = {playerAt(reg(call, PS2X_REG_A0)), playerAt(reg(call, PS2X_REG_A1))};
            });
            hookOnce(0x135AE0, true, [](ps2x_call *) {
                const Landing now = std::exchange(landing, {});
                if (!now.attacker || !now.victim)
                    return;
                if (now.attacker->getState(PlayerState::AttackGuarded))
                    tell(guard, "events.guard", *now.attacker, *now.victim);
                else
                {
                    /* the damage of this frame, until the game takes it off; of a pair the first one has it */
                    const auto owner = callNow(0x139C38, {now.victim->address});
                    tell(hit, "events.hit", *now.attacker, *now.victim, owner && owner.number ? peek<int>(static_cast<uint32_t>(owner.number) + 0x4A8) : now.victim->lastDamage);
                }
            });
            /* the same for things that were shot */
            hookOnce(0x154C90, false, [](ps2x_call *call) {
                landing = {playerAt(reg(call, PS2X_REG_A0)), playerAt(reg(call, PS2X_REG_A1))};
            });
            hookOnce(0x154C90, true, [](ps2x_call *) {
                const Landing now = std::exchange(landing, {});
                if (!now.attacker || !now.victim)
                    return;
                const auto owner = callNow(0x139C38, {now.victim->address});
                const int damage = owner && owner.number ? peek<int>(static_cast<uint32_t>(owner.number) + 0x4A8) : now.victim->lastDamage;
                if (now.victim->getState(PlayerState::Guarding))
                    tell(guard, "events.guard", *now.attacker, *now.victim);
                else
                    tell(hit, "events.hit", *now.attacker, *now.victim, damage);
            });
        }
        inline void hookActions()
        {
            hookOnce(0x126710, false, [](ps2x_call *call) {
                const uint32_t fighter = reg(call, PS2X_REG_A0);
                Player *const player = playerAt(fighter);
                if (!player)
                    return;
                /* It runs every frame. A new action is another one, or the same from its start again. */
                struct Last
                {
                    uint32_t fighter;
                    int action, time;
                };
                static Last all[4]{};
                Last &last = all[player->m_who.index + (player->m_who.second ? 2 : 0)];
                const uint32_t at = fighter & 0xFFFFFFF;
                const int action = peek<int>(at + 0x470);
                const int time = peek<int>(at + 0x4DC);
                const bool same = last.fighter == at && last.action == action && time >= last.time;
                last = {at, action, same ? time : 0};
                if (same)
                    return;
                tell(actionChange, "events.actionChange", *player, action);
                if (action >= 144)
                    tell(attackStart, "events.attackStart", *player, (action & 0xFFF) - 144); /* 0x1000 is a mark */
            });
        }
        /* An attack of the game that a mod changed, while it runs. The game's script of the attack stays as it is: what it
         * hands to the game's functions gets changed on the way, so changes of several mods fit together. */
        struct AttackRun
        {
            uint32_t fighter = 0, moves = 0;
            AttackChange *change = nullptr;
            int action = 0, hit = -1;
            bool fresh = true, animated = false; /* fresh: its first frame */
            std::optional<HitChange> now;        /* of the hit that is on */
            bool pending = false;                /* the script set the hit up in this frame */
            int first = 0, newFirst = 0, frames = 0, newFrames = 0;
            bool stretch = false;                /* the animation has to fit the new time of hitting */
            int hold = 0;                        /* how long the script has to wait, below 0 to hurry; 256 is a frame */
            bool holding = false;
            std::optional<std::array<uint32_t, 2>> marks; /* before and after our change */
            std::optional<int> hitStun, guardStun;        /* before our change */
        };
        inline AttackRun attackRuns[4]; /* the players, then their partners */
        inline uint32_t startsAction = 0, readsInputs = 0;

        inline AttackRun *runOf(uint32_t fighter)
        {
            for (AttackRun &one : attackRuns)
                if (one.change && one.fighter == (fighter & 0xFFFFFFF))
                    return &one;
            return nullptr;
        }
        inline int hitNumber(uint32_t fighter)
        {
            const AttackRun *const run = runOf(fighter);
            return run ? run->hit : -1;
        }
        inline bool comesFrom(const ps2x_call *call, uint32_t from, uint32_t to)
        {
            const uint32_t back = reg(call, PS2X_REG_RA) & 0xFFFFFFF;
            return back >= from && back < to;
        }
        inline bool fromAttackScript(const ps2x_call *call) { return comesFrom(call, 0x202938, 0x2033F0); }
        inline std::optional<HitChange> hitOf(const AttackRun &run, int hit)
        {
            const std::lock_guard<std::recursive_mutex> hold(attackLock);
            const auto found = run.change->hits.all.find(hit);
            return found == run.change->hits.all.end() ? std::nullopt : std::optional<HitChange>(found->second);
        }
        inline void setAttackSpeed(uint32_t fighter, int speed) /* 256 is normal */
        {
            poke<int>(fighter + 0x46C, speed);
            if (const uint32_t script = scriptOf(fighter))
                poke<int>(script + 0x2C, speed);
        }
        /* The script goes on at the fighter's speed. */
        inline void letGo(AttackRun &run)
        {
            if (const uint32_t script = run.holding ? scriptOf(run.fighter) : 0)
                poke<int>(script + 0x2C, peek<int>(run.fighter + 0x46C));
            run.holding = false, run.hold = 0;
        }
        inline void attackStarts(uint32_t fighter)
        {
            const Player *const player = playerAt(fighter);
            if (!player)
                return;
            const Who who = player->m_who;
            AttackRun &run = attackRuns[who.index + (who.second ? 2 : 0)];
            if (run.fighter == fighter)
                letGo(run);
            run = {};
            const int action = peek<int>(fighter + 0x470);
            if (action < 144 || (!who.second && action == kCarrier + 144 && ownAttacks[who.index].attack))
                return;
            run.fighter = fighter, run.moves = peek<uint32_t>(fighter + 0x104) & 0xFFFFFFF, run.action = action;
            run.change = changeOf(*player, (action & 0xFFF) - 144); /* 0x1000 is a mark */
        }
        /* The script says when the next hit can hit. */
        inline void hitBegins(ps2x_call *call)
        {
            AttackRun *const run = runOf(reg(call, PS2X_REG_A0));
            if (!run || !fromAttackScript(call))
                return;
            /* what the hit before changed must not stay */
            if (run->marks && peek<uint32_t>(run->fighter + 0x124) == (*run->marks)[1])
                poke<uint32_t>(run->fighter + 0x124, (*run->marks)[0]);
            if (run->hitStun)
                poke<int>(run->fighter + 0x510, *run->hitStun);
            if (run->guardStun)
                poke<int>(run->fighter + 0x50C, *run->guardStun);
            run->marks.reset(), run->hitStun.reset(), run->guardStun.reset(), run->stretch = false;
            run->now = hitOf(*run, ++run->hit);
            run->pending = run->now.has_value();
            const int first = static_cast<int>(reg(call, PS2X_REG_A2)), last = static_cast<int>(reg(call, PS2X_REG_A3));
            run->first = run->newFirst = run->frames = run->newFrames = 0;
            if (!run->now || first < 0 || last < first)
                return;
            const bool wait = run->now->later != 0 || !run->now->boxes.empty(); /* own boxes come at the end of this frame */
            run->first = first, run->frames = last - first;
            run->newFirst = (std::max)(first + run->now->later, wait ? 1 : 0);
            run->newFrames = run->now->active ? (std::max)(*run->now->active, 1) : run->frames;
            const int newLast = run->newFirst + run->newFrames;
            api->set_reg(call, PS2X_REG_A2, static_cast<uint64_t>(run->newFirst));
            api->set_reg(call, PS2X_REG_A3, static_cast<uint64_t>(newLast));
            run->hold += (newLast - last) * 256;
        }
        inline void damageComes(ps2x_call *call)
        {
            const AttackRun *const run = runOf(reg(call, PS2X_REG_A0));
            if (!run || !fromAttackScript(call))
                return;
            const std::optional<HitChange> change = run->hit < 0 ? hitOf(*run, 0) : run->now;
            if (!change)
                return;
            const bool adds = reg(call, PS2X_REG_A1) == 1;
            if (change->damage)
            {
                api->set_reg(call, PS2X_REG_A1, 0); /* exactly this much, not by the beast gauge */
                api->set_reg(call, PS2X_REG_A2, static_cast<uint64_t>((std::max)(*change->damage, 0)));
            }
            if (change->strength && (change->damage || !adds))
                api->set_reg(call, PS2X_REG_A3, static_cast<uint64_t>((std::max)(*change->strength, 0)));
        }
        inline void boxComes(ps2x_call *call)
        {
            const AttackRun *const run = runOf(reg(call, PS2X_REG_A0));
            if (!run || !run->now || !fromAttackScript(call))
                return;
            const uint32_t at = reg(call, PS2X_REG_A3) & 0xFFFFFFF; /* x, y, z, size */
            const Position by = run->now->boxOffset;
            if (by.x != 0 || by.y != 0 || by.z != 0)
            {
                const Position from = peek<Position>(at);
                poke(at, std::array<float, 3>{from.x + by.x, from.y + by.y, from.z + by.z});
            }
            if (const float before = peek<float>(at + 0xC); run->now->boxSize != 1 && before > 0)
                poke<float>(at + 0xC, before * (std::max)(run->now->boxSize, 0.0f));
        }
        inline void animationComes(ps2x_call *call, bool starts) /* the script asks for its number first, then it starts it */
        {
            if (!comesFrom(call, 0x1FAF08, 0x1FB680))
                return;
            const uint32_t moves = reg(call, PS2X_REG_A0) & 0xFFFFFFF;
            for (AttackRun &run : attackRuns)
                if (run.change && run.moves == moves && !run.animated)
                {
                    run.animated = starts; /* only its first one is the attack */
                    const std::lock_guard<std::recursive_mutex> hold(attackLock);
                    if (run.change->animation)
                        api->set_reg(call, PS2X_REG_A1, static_cast<uint64_t>((std::max)(*run.change->animation, 0)));
                }
        }
        /* The animation runs from now on for that many frames as if it were length frames long. */
        inline void stretchAnimation(const AttackRun &run, int frames, int length)
        {
            const float now = peek<float>(run.moves + 8);
            poke(run.fighter + 0x108, std::array<float, 3>{now, now + static_cast<float>(frames) / 60.0f, static_cast<float>(frames) / static_cast<float>(length)});
        }
        inline void setUpHit(AttackRun &run)
        {
            const HitChange &change = *run.now;
            const uint32_t fighter = run.fighter;
            if (change.height || change.reaction)
            {
                const uint32_t before = peek<uint32_t>(fighter + 0x124);
                uint32_t marks = before;
                if (change.height)
                    marks = (marks & ~0x1C0u) | (*change.height == AttackHeight::High ? 0x100 : *change.height == AttackHeight::Low ? 0x40 : 0x80);
                if (change.reaction)
                {
                    marks &= ~0x4700000u;
                    marks |= *change.reaction == HitReaction::Stagger ? 0x100000 : *change.reaction == HitReaction::KnockAway ? 0x200000
                           : *change.reaction == HitReaction::Launch ? 0x400000 : *change.reaction == HitReaction::Slam ? 0x4000000 : 0;
                }
                poke<uint32_t>(fighter + 0x124, marks);
                run.marks = {before, marks};
            }
            if (change.hitStun)
                run.hitStun = peek<int>(fighter + 0x510), callNow(0x126A50, {fighter, *change.hitStun});
            if (change.guardStun)
                run.guardStun = peek<int>(fighter + 0x50C), callNow(0x126A40, {fighter, (std::max)(*change.guardStun, 0)});
            if (!change.boxes.empty())
            {
                callNow(0x137368, {fighter}); /* the game's boxes off */
                for (const Hit::Box &box : change.boxes)
                {
                    poke(scratch(0x60), std::array<float, 4>{box.offset.x, box.offset.y, box.offset.z, box.size});
                    callNow(0x135020, {fighter, 0, box.bone, scratch(0x60)});
                }
            }
            if (run.first > 0 && run.newFirst != run.first)
                stretchAnimation(run, run.first, run.newFirst);
            run.stretch = run.frames > 0 && run.newFrames != run.frames;
        }
        /* Once per frame, right before the game counts the times of a fighter. */
        inline void attackFrame(uint32_t fighter)
        {
            AttackRun *const run = runOf(fighter);
            if (!run)
                return;
            if (peek<int>(run->fighter + 0x470) != run->action) /* something else comes */
            {
                letGo(*run);
                *run = {};
                return;
            }
            if (std::exchange(run->fresh, false) && run->change->speed != 1)
                setAttackSpeed(run->fighter, static_cast<int>(static_cast<float>(peek<int>(run->fighter + 0x46C)) * std::clamp(run->change->speed, 0.05f, 10.0f)));
            if (std::exchange(run->pending, false))
                setUpHit(*run);
            else if (run->stretch && peek<int>(run->fighter + 0x4E4) == 0)
                run->stretch = false, stretchAnimation(*run, run->frames, run->newFrames);
            const uint32_t script = scriptOf(run->fighter);
            if (!script)
                return;
            if (run->hold)
            {
                const int speed = (std::max)(peek<int>(run->fighter + 0x46C), 1);
                const int part = (std::min)(speed, std::abs(run->hold)); /* what is made up for in this frame */
                poke<int>(script + 0x2C, run->hold > 0 ? speed - part : speed + part);
                run->hold += run->hold > 0 ? -part : part, run->holding = true;
            }
            else
                letGo(*run);
        }
        /* What a fighter does when it gets hit: the next animation that its script starts becomes this one. */
        struct Flinch
        {
            uint32_t fighter = 0, moves = 0;
            int number = -1;
            uint32_t until = 0; /* a number of frames counted below */
        };
        inline Flinch flinches[4];
        inline uint32_t flinchFrames = 0;
        inline void flinchWith(const Player &victim, int number)
        {
            if (number < 0 || !victim.animation.has(number))
                return;
            const Who who = victim.m_who;
            const uint32_t fighter = who.at();
            if (fighter)
                flinches[who.index + (who.second ? 2 : 0)] = {fighter & 0xFFFFFFF, peek<uint32_t>(fighter + 0x104) & 0xFFFFFFF, number, flinchFrames + 10};
        }
        inline void flinchComes(ps2x_call *call, bool starts)
        {
            if (!comesFrom(call, 0x1FAF08, 0x1FB680))
                return;
            const uint32_t moves = reg(call, PS2X_REG_A0) & 0xFFFFFFF;
            for (Flinch &one : flinches)
                if (one.number >= 0 && one.moves == moves)
                {
                    if (const int action = peek<int>(one.fighter + 0x470) & 0xFFF; flinchFrames <= one.until && action > 3 && action < 144)
                        api->set_reg(call, PS2X_REG_A1, static_cast<uint64_t>(one.number));
                    else if (flinchFrames <= one.until)
                        continue; /* it still does what it did before the hit */
                    if (starts || flinchFrames > one.until)
                        one.number = -1;
                }
        }
        inline void hookFlinches()
        {
            static uint32_t from = 0, to = 0;
            hookOnce(0x135AE0, false, [](ps2x_call *call) { from = reg(call, PS2X_REG_A0), to = reg(call, PS2X_REG_A1); }, 3);
            hookOnce(0x135AE0, true, [](ps2x_call *) {
                Player *const attacker = playerAt(std::exchange(from, 0)), *const victim = playerAt(std::exchange(to, 0));
                if (!attacker || !victim || attacker->getState(PlayerState::AttackGuarded))
                    return;
                const Who who = attacker->m_who;
                if (const AttackRun *const run = runOf(attacker->address); run && run->now && run->now->opponentAnimation)
                    flinchWith(*victim, *run->now->opponentAnimation);
                else if (!who.second && ownAttacks[who.index].runs)
                    flinchWith(*victim, ownAttacks[who.index].attack->hits[ownAttacks[who.index].hit].opponentAnimation);
            }, 3);
            hookOnce(0x1194C8, false, [](ps2x_call *call) { flinchComes(call, true); }, 3);
            hookOnce(0x119448, false, [](ps2x_call *call) { flinchComes(call, false); }, 3);
        }
        inline bool hookAttacks()
        {
            const bool in = hookOnce(0x126710, false, [](ps2x_call *call) { startsAction = reg(call, PS2X_REG_A0) & 0xFFFFFFF; }, 1);
            hookOnce(0x126710, true, [](ps2x_call *call) {
                if (const uint32_t fighter = std::exchange(startsAction, 0); reg(call, PS2X_REG_V0) == 1)
                    attackStarts(fighter);
            }, 1);
            hookOnce(0x1275E0, false, hitBegins, 1);
            hookOnce(0x127388, false, damageComes, 1);
            hookOnce(0x135020, false, boxComes, 1);
            hookOnce(0x1351E8, false, boxComes, 1);
            hookOnce(0x1194C8, false, [](ps2x_call *call) { animationComes(call, true); }, 1);
            hookOnce(0x119448, false, [](ps2x_call *call) { animationComes(call, false); }, 1);
            hookOnce(0x126BA8, false, [](ps2x_call *call) { /* the attack changes its speed itself */
                const AttackRun *const run = runOf(reg(call, PS2X_REG_A0));
                if (!run || run->fresh || run->change->speed == 1 || !fromAttackScript(call))
                    return;
                const int speed = static_cast<int>(reg(call, PS2X_REG_A1));
                api->set_reg(call, PS2X_REG_A1, static_cast<uint64_t>(static_cast<int>(static_cast<float>(speed ? speed : 256) * std::clamp(run->change->speed, 0.05f, 10.0f))));
            }, 1);
            hookOnce(0x126C20, false, [](ps2x_call *call) { attackFrame(reg(call, PS2X_REG_A0)); }, 1);
            /* a removed special move is forgotten at once, so that a simpler one can come instead */
            hookOnce(0x144A88, false, [](ps2x_call *call) { readsInputs = reg(call, PS2X_REG_A0) & 0xFFFFFFF; }, 1);
            hookOnce(0x144A88, true, [](ps2x_call *) {
                const uint32_t fighter = std::exchange(readsInputs, 0);
                if (const int attack = fighter ? peek<int16_t>(fighter + 0x790) : 0; attack > 0 && isRemoved(fighter, attack))
                    callNow(0x144A20, {fighter});
            }, 1);
            return in;
        }

        inline void hookSpecials()
        {
            struct Last
            {
                uint32_t fighter = 0;
                int attack = 0, frames = 0;
            };
            static Last last;
            hookOnce(0x144A88, false, [](ps2x_call *call) {
                const uint32_t fighter = reg(call, PS2X_REG_A0) & 0xFFFFFFF;
                last = {fighter, peek<int16_t>(fighter + 0x790), peek<int16_t>(fighter + 0x792)};
            });
            hookOnce(0x144A88, true, [](ps2x_call *) {
                const Last before = std::exchange(last, {});
                Player *const player = playerAt(before.fighter);
                const int attack = player ? peek<int16_t>(before.fighter + 0x790) : 0;
                if (attack <= 0 || (attack == before.attack && peek<int16_t>(before.fighter + 0x792) <= before.frames))
                    return;
                const std::vector<SpecialMove> found = specialMoves(before.fighter, attack);
                tell(specialMove, "events.specialMove", *player, found.empty() ? SpecialMove(attack, "", 0, false) : found.front());
            });
        }
    }

    struct Events
    {
        using Function = detail::Function;
        void everyFrame(Function run) const { detail::add(detail::everyFrame, std::move(run), "everyFrame"); }       /* 60 times a second */
        void screenChange(Function run) const { detail::add(detail::screenChange, std::move(run), "screenChange"); } /* global.screen or global.mode */
        void draw(Function run) const { detail::add(detail::draw, std::move(run), "draw"); }                         /* use draw and ui in it */
        void drawInPicture(Function run) const { detail::add(detail::picture, std::move(run), "drawInPicture"); }    /* use picture in it */
        void drawInWorld(Function run) const { detail::add(detail::drawInWorld, std::move(run), "drawInWorld"); }    /* in a match; use world in it */
        void settings(Function run) const { detail::add(detail::settings, std::move(run), "settings"); }             /* F2 > Mods; use ui in it */
        void closing(Function run) const { detail::add(detail::closing, std::move(run), "closing"); }                /* the game closes normally */
        /* match and rounds */
        void matchStart(Function run) const { detail::add(detail::matchStart, std::move(run), "matchStart"); }       /* a fight has loaded */
        void roundIntro(Function run) const { detail::add(detail::roundIntro, std::move(run), "roundIntro"); }       /* "ROUND 1" */
        void roundStart(Function run) const { detail::add(detail::roundStart, std::move(run), "roundStart"); }       /* "FIGHT" */
        void roundEnd(Function run) const { detail::add(detail::roundEnd, std::move(run), "roundEnd"); }             /* knock-out or time up */
        void matchEnd(Function run) const { detail::add(detail::matchEnd, std::move(run), "matchEnd"); }             /* somebody has won */
        void matchLeft(Function run) const { detail::add(detail::matchLeft, std::move(run), "matchLeft"); }          /* back to the menus */
        void paused(Function run) const { detail::add(detail::paused, std::move(run), "paused"); }
        void resumed(Function run) const { detail::add(detail::resumed, std::move(run), "resumed"); }
        /* fighting */
        /* A hit lands; not for things that fighters fire. */
        void hit(std::function<void(Player &attacker, Player &victim, int damage)> run) const { detail::addTo(detail::hit, std::move(run), "hit"), detail::hookHits(); }
        void guard(std::function<void(Player &attacker, Player &victim)> run) const { detail::addTo(detail::guard, std::move(run), "guard"), detail::hookHits(); }
        void knockOut(std::function<void(Player &)> run) const { detail::addTo(detail::knockOut, std::move(run), "knockOut"); }
        void throwStart(std::function<void(Player &attacker, Player &victim)> run) const { detail::addTo(detail::throwStart, std::move(run), "throwStart"); }
        void attackStart(std::function<void(Player &, int attack)> run) const { detail::addTo(detail::attackStart, std::move(run), "attackStart"), detail::hookActions(); }
        void actionChange(std::function<void(Player &, int action)> run) const { detail::addTo(detail::actionChange, std::move(run), "actionChange"), detail::hookActions(); }
        void beastChange(std::function<void(Player &)> run) const { detail::addTo(detail::beastChange, std::move(run), "beastChange"); } /* player.isBeast is the new form */
        /* A special move input is complete, like down, forward, punch. */
        void specialMove(std::function<void(Player &, SpecialMove)> run) const { detail::addTo(detail::specialMove, std::move(run), "specialMove"), detail::hookSpecials(); }
        void buttonPressed(std::function<void(Player &, FightButton)> run) const { detail::addTo(detail::buttonPressed, std::move(run), "buttonPressed"); }

        /* stage and sound */
        void wallHit(std::function<void(WallHit &)> run) const
        {
            hooks.before(detail::kWallHit, [run = std::move(run)](Call &call) {
                WallHit hit{call.arg2, call.arg3 >= 2};
                run(hit);
                call.arg2 = hit.damage;
            });
        }
        /* A wall broke; the stage changes to its other part right after. */
        void wallBreak(Function run) const
        {
            hooks.after(detail::kWallHit, [run = std::move(run), last = uint64_t{0}](Call &) mutable {
                if (detail::peek<int>(detail::kEvent) != detail::kBroken || detail::peek<int>(detail::kEvent + 4) < 0)
                    return;
                if (last == 0 || detail::frames - last > 60)
                    last = detail::frames, run();
            });
        }
        /* The game plays a sound, music or voice. */
        void sound(std::function<void(int number)> run) const
        {
            hooks.before(0x2153F0, [run = std::move(run)](Call &call) {
                if ((call.arg1 & 0x1007) == 0)
                    run(call.arg2);
            });
        }
    };
    inline Events events;

    /* ---------------------------------------------------------------- drawing */

    /* Over the game, in events.draw. In the window's pixels, from the top left. */
    class Draw
    {
    public:
        __declspec(property(get = getWidth)) float width;
        __declspec(property(get = getHeight)) float height;
        void text(float x, float y, const std::string &text, Color color = {}, float size = 0) const { detail::api->draw_text(x, y, color.packed(), size, text.c_str()); }
        void box(float x, float y, float width, float height, Color color = {}) const { detail::api->draw_rect(x, y, width, height, color.packed(), 0); }
        void outline(float x, float y, float width, float height, Color color = {}, float thickness = 1) const { detail::api->draw_rect(x, y, width, height, color.packed(), thickness); }
        void line(float x1, float y1, float x2, float y2, Color color = {}, float thickness = 1) const { detail::api->draw_line(x1, y1, x2, y2, color.packed(), thickness); }

        float getWidth() const { return size().first; }
        float getHeight() const { return size().second; }

    private:
        static std::pair<float, float> size()
        {
            std::pair<float, float> size{0.0f, 0.0f};
            detail::api->screen_size(&size.first, &size.second);
            return size;
        }
    };
    inline Draw draw;

    /* Settings, in events.settings; in events.draw inside ui.panel. Two items with the same label: "Size##1", "Size##2". */
    struct Mouse
    {
        bool onPicture = false; /* false: it is on a window, or another program is in front; the rest is 0 then */
        float x = 0, y = 0;     /* as in draw */
        float movedX = 0, movedY = 0, wheel = 0; /* since the last picture */
        bool left = false, right = false, middle = false; /* held */
    };

    struct Ui
    {
        /* Only in events.draw. */
        __declspec(property(get = getMouse)) Mouse mouse;
        Mouse getMouse() const
        {
            ps2x_mouse now{};
            const bool on = detail::since(22)->ui_mouse(&now) != 0;
            return {on, now.x, now.y, now.moved_x, now.moved_y, now.wheel, (now.buttons & 1) != 0, (now.buttons & 2) != 0, (now.buttons & 4) != 0};
        }
        void text(const std::string &text) const { detail::api->ui_text(text.c_str()); }
        bool button(const std::string &label) const { return detail::api->ui_button(label.c_str()) != 0; } /* true when clicked */
        bool checkbox(const std::string &label, bool &value) const                                         /* these: true when changed */
        {
            int now = value;
            const bool changed = detail::api->ui_checkbox(label.c_str(), &now) != 0;
            value = now != 0;
            return changed;
        }
        bool slider(const std::string &label, int &value, int least, int most) const { return detail::api->ui_slider_int(label.c_str(), &value, least, most) != 0; }
        bool slider(const std::string &label, float &value, float least, float most) const { return detail::api->ui_slider_float(label.c_str(), &value, least, most) != 0; }
        bool textBox(const std::string &label, std::string &value) const
        {
            char text[256];
            const size_t length = std::min(value.size(), sizeof text - 1);
            value.copy(text, length), text[length] = 0;
            const bool changed = detail::api->ui_input_text(label.c_str(), text, sizeof text) != 0;
            if (changed)
                value = text;
            return changed;
        }
        /* A list that folds open; value is the place of the chosen name, from 0. */
        bool dropdown(const std::string &label, int &value, const std::vector<std::string> &names) const
        {
            std::vector<const char *> all;
            for (const std::string &name : names)
                all.push_back(name.c_str());
            return detail::since(22)->ui_dropdown(label.c_str(), &value, all.data(), static_cast<int>(all.size())) != 0;
        }
        /* A row of tabs; open is the place of the open one, from 0. Draw what belongs to it after this. */
        bool tabs(const std::string &id, int &open, const std::vector<std::string> &names) const
        {
            std::vector<const char *> all;
            for (const std::string &name : names)
                all.push_back(name.c_str());
            return detail::since(22)->ui_tabs(id.c_str(), &open, all.data(), static_cast<int>(all.size())) != 0;
        }
        void sameLine() const { detail::api->ui_same_line(); } /* the next item goes beside the last one */
        /* A window the player can move; x and y are where it is at first. */
        template <class Inside>
        void panel(const std::string &title, float x, float y, Inside inside) const
        {
            if (detail::api->panel_begin(title.c_str(), x, y))
                inside();
            detail::api->panel_end();
        }
    };
    inline Ui ui;

    /* ---- the game's own letters and full-screen effects, drawn when the game draws ---- */

    namespace detail
    {
        struct Letters
        {
            std::string text;
            float x, y, size;
            uint32_t color;
            bool shadow;
            Align align;
            uint64_t frame;
        };
        inline std::vector<Letters> letters;
        inline std::vector<std::pair<uint32_t, uint64_t>> tints;
        inline std::mutex lettersLock;
        inline std::atomic<float> letterWidth = 0;

        inline float widthOf(const std::string &text, float size)
        {
            size_t most = 0, line = 0;
            for (const char one : text)
                line = one == '\n' ? 0 : line + 1, most = (std::max)(most, line);
            return static_cast<float>(most) * letterWidth * size;
        }

        /* The game draws its fades now, once per frame on every screen: ours under them. */
        inline void drawLetters()
        {
            std::vector<Letters> all;
            std::vector<std::pair<uint32_t, uint64_t>> colors;
            {
                const std::lock_guard<std::mutex> hold(lettersLock);
                all.swap(letters), colors.swap(tints);
            }
            for (const auto &[color, frame] : colors)
                if (frame + 3 > frames)
                    callNow(0x124AF8, {color, 1});
            std::erase_if(all, [](const Letters &one) { return one.frame + 3 <= frames; });
            if (all.empty())
                return;
            const uint32_t at = scratch(0x100);
            if (!at)
                return;
            letterWidth = callNow(0x1A1BE8, {1}).decimal;
            /* Flat pictures: this changes six drawing settings, one of them the smooth light on models. They have to be as
             * before afterwards, or the fighters of the next frame show every triangle. */
            constexpr std::array<uint32_t, 6> kSettings{2, 6, 7, 8, 9, 12};
            std::array<uint32_t, 6> before{};
            for (size_t i = 0; i < kSettings.size(); ++i)
                callNow(0x287920, {kSettings[i], at}), before[i] = peek<uint32_t>(at);
            callNow(0x19F960);
            callNow(0x1A1B00, {1});
            callNow(0x1A1B10, {0});
            for (const Letters &one : all)
            {
                std::array<char, 256> text{};
                one.text.copy(text.data(), text.size() - 1);
                poke(at, text);
                const float x = one.x - (one.align == Align::Left ? 0 : widthOf(one.text, one.size) / (one.align == Align::Center ? 2 : 1));
                if (one.shadow)
                    callNow(0x1A0FD0, {1, at, static_cast<int64_t>(one.color & 0xFF000000)}, {x + 1, one.y + 1, 0, one.size, one.size});
                callNow(0x1A0FD0, {1, at, static_cast<int64_t>(one.color)}, {x, one.y, 0, one.size, one.size});
            }
            for (size_t i = 0; i < kSettings.size(); ++i)
                callNow(0x287948, {kSettings[i], before[i]});
        }
    }

    /* Fades, flashes and colors over the whole picture of the game. */
    struct PictureEffects
    {
        /* Lays a color over the picture, for one frame: call it again every frame to keep it. */
        void tint(Color color) const
        {
            detail::since(18);
            const std::lock_guard<std::mutex> hold(detail::lettersLock);
            if (detail::tints.size() < 16)
                detail::tints.emplace_back((color.packed() & 0xFFFFFF) | static_cast<uint32_t>(std::clamp(color.opacity, 0, 255) * 128 / 255) << 24, detail::frames);
        }
        /* The picture slowly turns into one color and stays like that until fadeIn. */
        void fadeOut(int frames = 30, Color color = {0, 0, 0}) const
        {
            detail::call(0x125118, {color.packed() & 0xFFFFFF});
            detail::call(0x125068, {0, (std::max)(frames, 1)});
        }
        /* The other way round: starts with the whole picture in that color. */
        void fadeIn(int frames = 30, Color color = {0, 0, 0}) const
        {
            detail::call(0x125118, {color.packed() & 0xFFFFFF});
            detail::call(0x124FD8, {0, (std::max)(frames, 1)});
        }
        /* Does nothing while a fade runs. Both are numbers of frames. */
        void flash(int startAfter = 0, int goneAfter = 5, Color color = {255, 255, 255}) const
        {
            detail::call(0x125168, {color.packed() & 0xFFFFFF});
            detail::call(0x125180, {startAfter, goneAfter});
        }
        /* Draws the last picture over the new one, getting weaker: everything that moves leaves a trail. */
        void afterimage(int startAfter = 0, int goneAfter = 30) const { detail::call(0x1251F8, {startAfter, goneAfter}); }
    };

    /* Into the game's own picture. In the game's pixels. box, line and triangle only work in events.drawInPicture, and not with
     * the PS2Recomp software renderer; text and effects work in any function of yours. */
    class Picture
    {
    public:
        __declspec(property(get = getWidth)) float width;
        __declspec(property(get = getHeight)) float height;
        void box(float x, float y, float width, float height, Color color = {}) const { detail::api->gs_rect(x, y, width, height, color.packed()); }
        void line(float x1, float y1, float x2, float y2, Color color = {}) const { detail::api->gs_line(x1, y1, x2, y2, color.packed()); }
        void triangle(float x1, float y1, Color color1, float x2, float y2, Color color2, float x3, float y3, Color color3) const
        {
            detail::api->gs_triangle(x1, y1, color1.packed(), x2, y2, color2.packed(), x3, y3, color3.packed());
        }
        /* With the game's own letters, for one frame: call it again every frame. size: 1 is normal; shadow: a black one behind
         * it, like the game does. Returns how wide the text is (0 before the first one was drawn). */
        float text(float x, float y, const std::string &text, Color color = {}, float size = 1, bool shadow = true, Align align = Align::Left) const
        {
            detail::since(18);
            const std::lock_guard<std::mutex> hold(detail::lettersLock);
            if (detail::letters.size() < 256)
                detail::letters.push_back({text, x, y, size, color.packed(), shadow, align, detail::frames});
            return detail::widthOf(text, size);
        }
        const PictureEffects effects{};

        float getWidth() const { return detail::pictureWidth; }
        float getHeight() const { return detail::pictureHeight; }
    };
    inline Picture picture;

    /* ---------------------------------------------------------------- how the game reaches all this */

    namespace detail
    {
        /* Before the game runs its tasks, once per frame: nothing is half done. */
        /* ---- match.loadFight: one of the game's modes, with the choices of the menus already made ---- */
        inline constexpr uint32_t kSession = 0x3FEED0, kSessionPhase = kSession + 0xC, kSessionMode = kSession + 0x10;
        inline constexpr uint32_t kFirstSide = kSession + 0xA4, kSideSize = 0x3AC;
        inline constexpr int kPhaseFight = 3, kPhaseSelect = 7;

        /* In the main menu: the same as choosing the mode there. */
        inline void chooseVersus(ps2x_call *call)
        {
            if (!nextFight || (reg(call, PS2X_REG_A0) & 0xFFFFFFF) != kFirstSide || peek<int>(kSessionPhase) || global.screen != Screen::Menu)
                return;
            poke<int>(kSessionMode, static_cast<int>(nextFight->mode));
            poke<int>(0x3EE764, 8);  /* the screen with the fights */
            poke<int>(0x3FFE80, 0);
            poke<uint32_t>(kSession, peek<uint32_t>(kSession) & ~1u);
            poke<uint32_t>(0x3EE150, peek<uint32_t>(0x3EE150) | 0x40); /* as if cross was pressed */
        }

        /* In character select or in a fight: ends that part, and the versus mode goes on to its next one. */
        inline void leadToFight()
        {
            const int phase = peek<int>(kSessionPhase);
            if (!nextFight || peek<int16_t>(0x3EFDE0) || peek<int>(0x3EE764) != 8 || (phase != kPhaseFight && phase != kPhaseSelect) ||
                (peek<uint32_t>(kSession) & 0x40))
                return;
            if (match.state == MatchState::MatchOver && global.mode == Mode::Versus)
                return; /* the winner is shown first, then versus goes on by itself */
            poke<int>(kSessionMode, static_cast<int>(nextFight->mode));
            poke<uint32_t>(kSession, 0x40); /* this part is over */
            callNow(0x104B38, {1});
        }

        /* Character select would start now. */
        inline int onSelect(ps2x_call *, void *)
        {
            if (!nextFight && !ownFight)
                return PS2X_HOOK_CONTINUE;
            if (nextFight)
                poke<uint32_t>(kSession, (peek<uint32_t>(kSession) & ~1u) | 0x40);
            else
                ownFight = false, leaves = true;
            return PS2X_HOOK_SKIP;
        }

        /* The session starts its next fight. */
        inline void fillFight()
        {
            if (!nextFight)
                return;
            MatchSetup setup = *std::exchange(nextFight, std::nullopt);
            for (int i = 0; i < 2; ++i)
            {
                const int wanted = setup.costumes[i];
                if (int who = 0; api->version >= 20 && api->slot_choose(i, setup.slots[i], &who, &setup.costumes[i]))
                {
                    setup.fighters[i] = static_cast<Fighter>(who);
                    if (wanted > 0 && api->version >= 22)
                        for (int n = 0, number; (number = api->slot_costume(setup.slots[i], n, nullptr, 0)) >= 0; ++n)
                            if (number == wanted)
                                setup.costumes[i] = wanted;
                }
                const uint32_t side = kFirstSide + i * kSideSize;
                poke<uint16_t>(side, peek<uint16_t>(side) | 0x42); /* plays, and has chosen */
                poke<int16_t>(side + 0x6, 2);
                poke<int16_t>(side + 0xA, static_cast<int16_t>(setup.fighters[i]));
                poke<int16_t>(side + 0xC, static_cast<int16_t>(std::max(setup.costumes[i], 0)));
                poke<int16_t>(side + 0xE, setup.computer[i] ? 0x10 : 0);
                poke<int16_t>(side + 0x2C, static_cast<int16_t>(std::clamp(setup.handicap[i], 1, 9999)));
            }
            poke<int>(kSession + 0x44, setup.stage);
            poke<int>(kSession + 0x98, setup.stage);
            poke<int>(kSession + 0x50, std::clamp(setup.comStrength, 0, 255));
            poke<int>(kSession + 0x58, std::clamp(setup.rounds, 1, 5));
            poke<int>(kSession + 0x60, roundTimeNumber(setup.time));
            callNow(0x10AB38, {0x2000, 0}); /* the health bars' pictures again, for the names of slots */
            ownFight = loadsAtOnce = true;
        }

        inline int onTasks(ps2x_call *call, void *)
        {
            if (ranFrame)
                return PS2X_HOOK_CONTINUE;
            ranFrame = true;
            const Safely now;
            runWaiting();
            watchPlayers();
            keepSizes();
            keepHats();
            ++flinchFrames;
            runOwnAttacks();
            growWaves();
            std::erase_if(bolts, [](Bolt &one) { return ++one.old > one.frames + 60; });
            moveShots();
            quits = quits && match.running;
            leadToFight();
            if (std::exchange(leaves, false)) /* as when a player leaves character select */
            {
                poke<int>(0x3EE764, 3);                                       /* the start screen is next */
                poke<uint32_t>(0x3EFC90, peek<uint32_t>(0x3EFC90) | 0x20);    /* a player quit */
                callNow(0x104B38, {1});
                callNow(0x1322E8, {4});
            }
            if (quits && !peek<int16_t>(0x3EFDE0))
            {
                quits = false;
                callNow(0x1322E8, {3});         /* a player quit */
                callNow(0x131B08, {0});         /* the session goes back to the menus */
                poke<uint32_t>(0x3FEED0, 0x40); /* this part is over */
                callNow(0x104B38, {1});         /* everything of the fight ends */
            }
            run(everyFrame, "events.everyFrame");
            keepThings();
            if (trips.empty() || tripBack)
                return PS2X_HOOK_CONTINUE;
            /* instead of the tasks, the game goes to the function and from there to where it would have gone on */
            tripBack = reg(call, PS2X_REG_RA);
            api->set_reg(call, PS2X_REG_RA, trips.front().address);
            return PS2X_HOOK_SKIP;
        }
        inline int onTrip(ps2x_call *call, void *)
        {
            if (!tripBack || trips.empty() || trips.front().address != api->call_address(call))
                return PS2X_HOOK_CONTINUE;
            const Trip trip = trips.front();
            trips.pop_front();
            for (size_t i = 0; i < trip.numbers.size() && i < 8; ++i)
                api->set_reg(call, 4 + static_cast<int>(i), static_cast<uint64_t>(trip.numbers[i]));
            api->set_reg(call, PS2X_REG_RA, std::exchange(tripBack, 0));
            return PS2X_HOOK_CONTINUE;
        }

        /* All that lasts until the match is left. */
        inline void forgetMatch()
        {
            static bool before = false;
            const bool now = match.running;
            if (before && !now)
                cameraWish = {}, ceiling = 0, fightCamera = 0, wishes[0] = {}, wishes[1] = {}, wishes[2] = {}, wishes[3] = {}, hats.clear(), forgetThings(), lamps.clear(), bolts.clear(), shots.clear(), doing[0] = {}, doing[1] = {}, ownAttacks[0] = {}, ownAttacks[1] = {}, waves.clear(), sizes[0] = {}, sizes[1] = {}, sizes[2] = {}, sizes[3] = {};
            before = now;
        }

        inline void onVblank(uint64_t, void *)
        {
            ++frames;
            std::vector<Function> now;
            {
                const std::lock_guard<std::mutex> hold(waitingLock);
                now.swap(waiting);
            }
            run(now, "a change from a drawing function");
            forgetMatch();
            slowDown();
            if (!ranFrame) /* a screen that runs no tasks: loading, a video */
                run(everyFrame, "events.everyFrame");
            ranFrame = false;
        }

        inline void onMatch(const ps2x_match *match, int before, void *)
        {
            const int now = match->state;
            if (now == before)
                return;
            if (before == PS2X_MATCH_NONE)
                run(matchStart, "events.matchStart");
            if (now == PS2X_MATCH_INTRO)
                run(roundIntro, "events.roundIntro");
            if (now == PS2X_MATCH_FIGHTING)
                run(roundStart, "events.roundStart");
            if (before == PS2X_MATCH_FIGHTING && (now == PS2X_MATCH_ROUND_OVER || now == PS2X_MATCH_OVER))
                run(roundEnd, "events.roundEnd");
            if (now == PS2X_MATCH_OVER)
                run(matchEnd, "events.matchEnd");
            if (now == PS2X_MATCH_NONE)
                run(matchLeft, "events.matchLeft");
        }

        inline void onScreen(const ps2x_screen *given, int, void *)
        {
            static ps2x_screen last{};
            const ps2x_screen now = named(*given), before = std::exchange(last, now);
            if (now.screen != before.screen || now.mode != before.mode)
                run(screenChange, "events.screenChange");
            if (now.paused && !before.paused)
                run(paused, "events.paused");
            if (!now.paused && before.paused && now.screen == before.screen)
                run(resumed, "events.resumed");
        }

        inline void onDraw(void *) { drawing = true, run(draw, "events.draw"), drawing = false; }
        inline void onSettings(void *) { drawing = true, run(settings, "events.settings"), drawing = false; }
        inline void onPicture(const ps2x_gs_frame *frame, void *)
        {
            pictureWidth = static_cast<float>(frame->width), pictureHeight = static_cast<float>(frame->height);
            run(picture, "events.drawInPicture");
        }

        /* The places in the game that the parts above need. */
        inline void hookParts()
        {
            api->hook_before(0x104948, onTasks, nullptr);
            hookFlinches();
            hookOnce(0x106CB8, true, [](ps2x_call *) { /* the game has read the controllers */
                constexpr uint32_t places[] = {0x3EE140, 0x3EE18C, 0x3EE270};
                for (int i = 0; i < 3; ++i)
                    if (const uint32_t buttons = pressesNext[i].exchange(0))
                        for (const uint32_t at : {places[i], places[2]})
                            for (const uint32_t place : {0xCu, 0x10u, 0x18u})
                                poke<uint32_t>(at + place, peek<uint32_t>(at + place) | buttons);
            }, 1);
            api->hook_before(kVideo, onTrip, nullptr);
            hookOnce(0x140B10, false, chooseVersus);
            hookOnce(0x211100, false, rulesOpening);
            hookOnce(0x114818, false, [](ps2x_call *call) { litModel = reg(call, PS2X_REG_A0) & 0xFFFFFFF; });
            hookOnce(0x1183D8, false, [](ps2x_call *call) { litSlots = reg(call, PS2X_REG_A1) & 0xFFFFFFF; });
            hookOnce(0x1183D8, true, [](ps2x_call *) { lightModel(), litModel = 0; });
            hookOnce(0x18A520, false, [](ps2x_call *call) { boltStep = (reg(call, PS2X_REG_A0) & 0xFFFFFFF) - 4; });
            hookOnce(0x18A520, true, [](ps2x_call *) { placeCorners(); });
            hookOnce(0x18B0C8, false, [](ps2x_call *call) { drawnBolt = nullptr;
                const uint32_t branch = reg(call, PS2X_REG_A0) & 0xFFFFFFF;
                for (const Bolt &one : bolts)
                    if (one.branch == branch)
                        drawnBolt = &one;
            });
            hookOnce(0x18B0C8, true, [](ps2x_call *) { drawnBolt = nullptr; });
            hookOnce(0x2B94C8, false, [](ps2x_call *call) { colorBolt(reg(call, PS2X_REG_A0) & 0xFFFFFFF, static_cast<int>(reg(call, PS2X_REG_A1))); });
            api->hook_before(0x14EFA8, onSelect, nullptr);
            hookOnce(0x131848, false, [](ps2x_call *) { fillFight(); });
            hookOnce(0x130540, false, [](ps2x_call *call) {
                if (std::exchange(loadsAtOnce, false))
                    api->set_reg(call, PS2X_REG_A0 + 5, 0);
            });
            hookOnce(0x125338, false, [](ps2x_call *) { drawLetters(); });
            hookOnce(0x104B38, false, [](ps2x_call *call) { /* the tasks get a message; 64: draw the flat things */
                if (reg(call, PS2X_REG_A0) == 64)
                    worldNumbers = reg(call, 28), drawWorld();
            });
            hookOnce(0x148AB0, false, beforeCamera);
            hookOnce(0x13F3D8, false, [](ps2x_call *call) { takesButtons = reg(call, PS2X_REG_A0) & 0xFFFFFFF; });
            hookOnce(0x13F3D8, true, [](ps2x_call *) { afterButtons(); });
            hookOnce(0x12DD58, false, [](ps2x_call *call) { choosesAction = reg(call, PS2X_REG_A0) & 0xFFFFFFF; });
            hookOnce(0x12DD58, true, afterChoice);
            hookOnce(0x143150, false, [](ps2x_call *call) { arcadeList = reg(call, PS2X_REG_A0) & 0xFFFFFFF; });
            hookOnce(0x14A550, true, [](ps2x_call *call) {
                ceilingNow = api->get_float(call, 0);
                if (ceiling > 0)
                    api->set_float(call, 0, ceiling);
            });
            hookOnce(0x130D00, true, [](ps2x_call *) { buildPartners(); });
            hookOnce(0x105990, false, [](ps2x_call *) { /* developer texts: a camera is on, so lines can be drawn too */
                if (std::exchange(ownFog, false))
                    if (const uint32_t fog = listed(0x3F0588, 0))
                        callNow(0x118E20, {fog});
                if (!match.running)
                    return;
                for (int i = 0; showCollision && i < 4; ++i)
                {
                    const uint32_t fighter = Who{i & 1, i > 1}.at(), set = fighter ? peek<uint32_t>(fighter + 0x384) : 0;
                    const uint32_t list = set ? peek<uint32_t>(set + 0x3C) : 0;
                    if (!list || peek<int>(set + 0x34) <= 6)
                        continue;
                    std::array<uint32_t, 6> kinds; /* the first six are for walls, the floor and the air: off while it draws */
                    for (int n = 0; n < 6; ++n)
                        kinds[n] = peek<uint32_t>(list + 64 * n), poke<uint32_t>(list + 64 * n, kinds[n] | 2);
                    callNow(0x11CB50, {set, 0xC840FFFF});
                    for (int n = 0; n < 6; ++n)
                        poke<uint32_t>(list + 64 * n, kinds[n]);
                }
                if (!showBoxes)
                    return;
                const auto fighters = peek<std::array<int16_t, 4>>(0x3EFCBC);
                const auto stage = peek<uint16_t>(0x3EFCD0);
                poke(0x3EFCBC, std::array<int16_t, 4>{3, 3, 3, 3}); /* 1 attacks, 2 what can be hit */
                poke<uint16_t>(0x3EFCD0, 1);                        /* the walls */
                for (int i = 0; i < 4; ++i)
                    if (const uint32_t fighter = Who{i & 1, i > 1}.at())
                        callNow(0x1393E0, {fighter});
                poke(0x3EFCBC, fighters);
                poke<uint16_t>(0x3EFCD0, stage);
            });
        }

        inline int begin(const ps2x_mod_api *table)
        {
            api = table;
            if (table->version < 18)
            {
                table->log("needs a newer version of the game (mod API 18)");
                return 0;
            }
            starting = true;
            try
            {
                hookParts();
                ::start();
            }
            catch (const std::exception &problem)
            {
                table->log((std::string("error in start(): ") + problem.what()).c_str());
                return 0;
            }
            starting = false;
            table->on_vblank(onVblank, nullptr);
            if (!matchStart.empty() || !matchEnd.empty() || !matchLeft.empty() || !roundIntro.empty() || !roundStart.empty() || !roundEnd.empty())
                table->on_match_state(onMatch, nullptr);
            if (!screenChange.empty() || !paused.empty() || !resumed.empty())
                table->on_screen(onScreen, nullptr);
            if (!draw.empty())
                table->on_draw(onDraw, nullptr);
            if (!settings.empty())
                table->on_menu(onSettings, nullptr);
            if (!picture.empty())
                table->on_gs_draw(onPicture, nullptr);
            return 1;
        }
    }
}

extern "C" PS2X_MOD_EXPORT inline int ps2x_mod_init(const ps2x_mod_api *table) { return br4::detail::begin(table); }
extern "C" PS2X_MOD_EXPORT inline void ps2x_mod_shutdown() { br4::detail::run(br4::detail::closing, "events.closing"); }

/* So that you can write match instead of br4::match. */
#ifndef BR4_NO_USING
using namespace br4;
#endif

#endif
