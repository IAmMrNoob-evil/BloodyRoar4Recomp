#include "ps2_game_br4.h"

#include <algorithm>
#include <cctype>
#include <cstring>

namespace ps2_game_br4
{
    namespace
    {
        // Fixed addresses in the game's data.
        constexpr uint32_t kBattleActive = 0x002FF21C; // 1 from "start battle" (0x1692D8) to "end battle" (0x169368)
        constexpr uint32_t kMatchPointer = 0x003FFE24; // then player 1 and player 2 fighters at +4 and +8

        // The match object.
        constexpr uint32_t kMatchPhase = 0x08;
        constexpr uint32_t kMatchTimer = 0x10;  // frames left
        constexpr uint32_t kMatchRound = 0x18;  // 0 for the first round
        constexpr uint32_t kMatchToWin = 0x1C;
        constexpr uint32_t kMatchSize = 0x40;

        // The fighter object; the game's own names (from its debug print, 0x13AE98) in quotes.
        constexpr uint32_t kFighterPlayer = 0x004;
        constexpr uint32_t kFighterCharacter = 0x018;
        constexpr uint32_t kFighterRoundsLost = 0x024;
        constexpr uint32_t kFighterLastDamage = 0x4B0; // "LAST"
        constexpr uint32_t kFighterHealthMax = 0x4BC;  // "H MAX"
        constexpr uint32_t kFighterHealth = 0x4C0;     // "H LIFE"; -2 once knocked out
        constexpr uint32_t kFighterBeastMax = 0x4C8;   // "B MAX"
        constexpr uint32_t kFighterBeast = 0x4CC;      // "B LIFE"
        constexpr uint32_t kFighterSize = 0x500;

        int32_t read32(const uint8_t *ram, uint32_t address)
        {
            int32_t value;
            std::memcpy(&value, ram + address, sizeof(value));
            return value;
        }

        // A pointer the game stored, as an offset into ram, or 0 if it does not point at an object of
        // that size.
        uint32_t object(const uint8_t *ram, uint32_t ramSize, uint32_t pointerAddress, uint32_t size)
        {
            const uint32_t address = static_cast<uint32_t>(read32(ram, pointerAddress)) & 0x1FFFFFFFu;
            if (address < 0x00100000u || (address & 3u) != 0 || address > ramSize - size)
                return 0;
            return address;
        }

        bool inBattle(const uint8_t *ram, uint32_t ramSize)
        {
            return ram && ramSize > kMatchPointer + 12 && read32(ram, kBattleActive) != 0;
        }

        int stateOf(int32_t phase)
        {
            if (phase < 4)
                return PS2X_MATCH_INTRO;
            if (phase == 4)
                return PS2X_MATCH_FIGHTING;
            if (phase < 9)
                return PS2X_MATCH_ROUND_OVER;
            return PS2X_MATCH_OVER;
        }
    }

    bool matches(const std::string &gameId)
    {
        std::string id = gameId;
        std::transform(id.begin(), id.end(), id.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
        return id.rfind("SLUS_207.95", 0) == 0;
    }

    void setWidescreen(uint8_t *ram, uint32_t ramSize, bool on)
    {
        constexpr uint32_t kCameraPointer = 0x002FD970, kNear = 0x10, kFar = 0x14, kShape = 0x48, kCameraSize = 0x80;
        constexpr int32_t kGame = 0x3FAAAAAB, kWide = 0x3FE3AAAB; // 1.333 and 1.779
        if (!ram || ramSize <= kCameraPointer + 4)
            return;
        const uint32_t camera = object(ram, ramSize, kCameraPointer, kCameraSize);
        // The pointer stays after the camera is gone: these two never change while it is there.
        if (camera == 0 || read32(ram, camera + kNear) != 0x3DCCCCCC || read32(ram, camera + kFar) != 0x43480000)
            return;
        const int32_t now = read32(ram, camera + kShape), wanted = on ? kWide : kGame;
        if (now != wanted && (now == kGame || now == kWide))
            std::memcpy(ram + camera + kShape, &wanted, sizeof(wanted));
    }

    bool readMatch(const uint8_t *ram, uint32_t ramSize, ps2x_match &match)
    {
        match = ps2x_match{};
        match.winner = -1;
        if (!inBattle(ram, ramSize))
            return false;
        const uint32_t m = object(ram, ramSize, kMatchPointer, kMatchSize);
        if (!m)
            return false;
        match.address = m;
        match.phase = read32(ram, m + kMatchPhase);
        match.state = stateOf(match.phase);
        match.round = read32(ram, m + kMatchRound) + 1;
        match.rounds_to_win = read32(ram, m + kMatchToWin);
        match.timer_frames = read32(ram, m + kMatchTimer);
        match.timer_seconds = std::max(0, match.timer_frames) / 60;
        // A round a player loses is one the other wins.
        for (int player = 0; player < 2; ++player)
        {
            const uint32_t f = object(ram, ramSize, kMatchPointer + 4u + 4u * static_cast<uint32_t>(player), kFighterSize);
            if (f)
                match.wins[1 - player] = read32(ram, f + kFighterRoundsLost);
        }
        if (match.state == PS2X_MATCH_OVER)
        {
            if (match.wins[0] >= match.rounds_to_win && match.wins[1] < match.rounds_to_win)
                match.winner = 0;
            else if (match.wins[1] >= match.rounds_to_win && match.wins[0] < match.rounds_to_win)
                match.winner = 1;
        }
        return true;
    }

    bool readFighter(const uint8_t *ram, uint32_t ramSize, int player, ps2x_fighter &fighter)
    {
        fighter = ps2x_fighter{};
        if ((player != 0 && player != 1) || !inBattle(ram, ramSize))
            return false;
        const uint32_t f = object(ram, ramSize, kMatchPointer + 4u + 4u * static_cast<uint32_t>(player), kFighterSize);
        if (!f)
            return false;
        fighter.address = f;
        fighter.player = read32(ram, f + kFighterPlayer);
        fighter.character = read32(ram, f + kFighterCharacter);
        const int32_t health = read32(ram, f + kFighterHealth);
        fighter.health = std::max(0, health);
        fighter.health_max = read32(ram, f + kFighterHealthMax);
        fighter.beast = std::max(0, read32(ram, f + kFighterBeast));
        fighter.beast_max = read32(ram, f + kFighterBeastMax);
        fighter.knocked_out = health < 0 ? 1 : 0;
        fighter.last_damage = read32(ram, f + kFighterLastDamage);
        const uint32_t other = object(ram, ramSize, kMatchPointer + 4u + 4u * static_cast<uint32_t>(1 - player), kFighterSize);
        fighter.rounds_won = other ? read32(ram, other + kFighterRoundsLost) : 0;
        return true;
    }

    namespace
    {
        constexpr uint32_t kElementId = 0x08; // which picture of the HUD's texture; -1 for a free slot

        uint32_t element(uint32_t table, uint32_t index)
        {
            return table + index * kElementSize;
        }

        float readFloat(const uint8_t *ram, uint32_t address)
        {
            float value;
            std::memcpy(&value, ram + address, sizeof(value));
            return value;
        }
    }

    int hudRoots(const uint8_t *ram, uint32_t ramSize, uint32_t context, HudRoot roots[2])
    {
        if (!inBattle(ram, ramSize) || context < 0x00100000u || context > ramSize - 0x10u || (context & 3u) != 0)
            return 0;
        const uint32_t table = static_cast<uint32_t>(read32(ram, context + 8u)) & 0x1FFFFFFFu;
        const int32_t count = read32(ram, context + 0xCu);
        if (count < 3 || count > 256 || table < 0x00100000u || (table & 3u) != 0 ||
            table > ramSize - kElementSize * static_cast<uint32_t>(count))
            return 0;
        int32_t id[6] = {-1, -1, -1, -1, -1, -1};
        int32_t parent[6] = {-1, -1, -1, -1, -1, -1};
        for (int i = 0; i < 6 && i < count; ++i)
        {
            id[i] = read32(ram, element(table, static_cast<uint32_t>(i)) + kElementId);
            parent[i] = read32(ram, element(table, static_cast<uint32_t>(i)) + kElementParent);
        }
        if (parent[0] != -1)
            return 0;
        const uint32_t first = element(table, 0);
        const bool left = readFloat(ram, first + kElementX) < 320.0f;
        // The timer: a dial and two digits.
        if (id[0] == 4 && id[1] == 0xD && id[2] == 0xD && parent[1] == 0 && parent[2] == 0)
        {
            roots[0] = {PS2X_HUD_TIMER, first};
            return 1;
        }
        // A fighter's bars: the frame, two backgrounds, the health and beast bars, and the name on its own.
        if (count >= 6 && id[0] == 4 && id[1] == 6 && id[2] == 6 && id[3] == 5 && id[4] == 5 && id[5] != -1 &&
            parent[1] == 0 && parent[3] == 0 && parent[5] == -1)
        {
            const uint32_t name = element(table, 5);
            const bool p1 = readFloat(ram, name + kElementX) < 320.0f;
            roots[0] = {p1 ? PS2X_HUD_P1_BARS : PS2X_HUD_P2_BARS, first};
            roots[1] = {p1 ? PS2X_HUD_P1_NAME : PS2X_HUD_P2_NAME, name};
            return 2;
        }
        // A hit counter: the word and two digits, each on its own, slid in from the player's side.
        if (id[0] == 0xC && id[1] == 0xC && id[2] == 0xC && parent[1] == -1 && parent[2] == -1)
        {
            roots[0] = {left ? PS2X_HUD_P1_HITS : PS2X_HUD_P2_HITS, first, true};
            return 1;
        }
        // The round call: 200 strips of one picture that fly together into it.
        if (count >= 100)
        {
            roots[0] = {PS2X_HUD_ROUND_CALL, first, true};
            return 1;
        }
        // A fighter's round markers: five pieces of one picture.
        if (count >= 5 && id[0] == 4 && id[1] == 4 && id[2] == 4 && id[3] == 4 && id[4] == 4 && parent[1] == 0)
        {
            roots[0] = {left ? PS2X_HUD_P1_ROUNDS : PS2X_HUD_P2_ROUNDS, first};
            return 1;
        }
        return 0;
    }

    const char *hudPartName(int part)
    {
        switch (part)
        {
        case PS2X_HUD_TIMER: return "timer";
        case PS2X_HUD_P1_BARS: return "player 1 bars";
        case PS2X_HUD_P2_BARS: return "player 2 bars";
        case PS2X_HUD_P1_NAME: return "player 1 name";
        case PS2X_HUD_P2_NAME: return "player 2 name";
        case PS2X_HUD_P1_ROUNDS: return "player 1 round markers";
        case PS2X_HUD_P2_ROUNDS: return "player 2 round markers";
        case PS2X_HUD_P1_HITS: return "player 1 hit counter";
        case PS2X_HUD_P2_HITS: return "player 2 hit counter";
        case PS2X_HUD_ROUND_CALL: return "round call";
        default: return "?";
        }
    }

    namespace
    {
        // The UI panels that tell the choosing screens apart (task ring, UI tasks, context at +0x3C).
        enum ChoosingPanel : unsigned
        {
            kPortraitGrid = 1, // character select: the grid of 56x76 portraits (picture 8)
            kStagePanel = 2,   // stage select: runs its part of character select's script
            kLoadingPanel = 4, // loading: a 128x92 picture at 0,264 beside a 512x92 one (the names bar)
        };

        bool near(float value, float target)
        {
            return value > target - 1.0f && value < target + 1.0f;
        }

        // Stage select says itself what it is: the first command of its script (entry 10 of game/g_select.seq) stores the
        // place that gets its messages, and no other menu has that one. It stays until the menu's task is gone.
        bool isStageSelect(const uint8_t *ram, uint32_t ramSize, uint32_t task)
        {
            const auto fits = [ramSize](uint32_t address, uint32_t bytes)
            { return address >= 0x00100000u && (address & 3u) == 0 && address <= ramSize - bytes; };
            const uint32_t script = static_cast<uint32_t>(read32(ram, task + kUiTaskScript)) & 0x1FFFFFFFu;
            const uint32_t threads = static_cast<uint32_t>(read32(ram, task + kUiTaskThreads)) & 0x1FFFFFFFu;
            if (!fits(script, kStageSelectMessages + 4) || !fits(threads, kScriptMessages + 4))
                return false;
            return (static_cast<uint32_t>(read32(ram, threads + kScriptMessages)) & 0x1FFFFFFFu) == script + kStageSelectMessages &&
                   static_cast<uint32_t>(read32(ram, script + kStageSelectStart)) == kStoreMessages &&
                   static_cast<uint32_t>(read32(ram, script + kStageSelectStart + 4)) == kStageSelectMessages;
        }

        unsigned choosingPanels(const uint8_t *ram, uint32_t ramSize)
        {
            unsigned found = 0;
            uint32_t node = static_cast<uint32_t>(read32(ram, kTaskRing)) & 0x1FFFFFFFu;
            for (int i = 0; i < 512 && node != kTaskRing; ++i)
            {
                if (node < 0x00100000u || node > ramSize - 0x100u || (node & 3u) != 0)
                    break;
                if (static_cast<uint32_t>(read32(ram, node + 8)) == kUiTask)
                {
                    if (isStageSelect(ram, ramSize, node))
                        found |= kStagePanel;
                    const uint32_t context = node + kUiTaskContext;
                    const uint32_t table = static_cast<uint32_t>(read32(ram, context + 8)) & 0x1FFFFFFFu;
                    const int32_t count = read32(ram, context + 0xC);
                    if (count >= 3 && count <= 256 && table >= 0x00100000u && (table & 3u) == 0 &&
                        table <= ramSize - kElementSize * static_cast<uint32_t>(count))
                    {
                        const uint32_t first = table, second = table + kElementSize;
                        const int32_t id = read32(ram, first + 8);
                        if (id == 8 && near(readFloat(ram, first + 0x4C), 56.0f) && near(readFloat(ram, first + 0x50), 76.0f))
                            found |= kPortraitGrid;
                        if (id == 2 && read32(ram, second + 8) == 3 && near(readFloat(ram, first + kElementX), 0.0f) &&
                            near(readFloat(ram, first + kElementY), 264.0f) && near(readFloat(ram, first + 0x4C), 128.0f) &&
                            near(readFloat(ram, second + 0x4C), 512.0f))
                            found |= kLoadingPanel;
                    }
                }
                node = static_cast<uint32_t>(read32(ram, node)) & 0x1FFFFFFFu;
            }
            return found;
        }
    }

    bool readScreen(const uint8_t *ram, uint32_t ramSize, ps2x_screen &screen)
    {
        screen = ps2x_screen{};
        if (!ram || ramSize < 0x00400000u)
            return false;
        const int32_t top = read32(ram, kTopState);
        const int32_t phase = read32(ram, kSessionPhase);
        const int32_t mode = read32(ram, kSessionMode);
        screen.raw_state = top;
        screen.raw_phase = phase;
        screen.raw_mode = mode;
        switch (top)
        {
        case 0: screen.screen = PS2X_SCREEN_BOOT; break;
        case 1: screen.screen = PS2X_SCREEN_LOGO; break;
        case 2: screen.screen = PS2X_SCREEN_INTRO; break;
        case 3: screen.screen = PS2X_SCREEN_TITLE; break;
        case 4: screen.screen = PS2X_SCREEN_DEMO; break;
        case 7: screen.screen = PS2X_SCREEN_CAREER_MENU; break;
        case 8:
            if (phase == 7)
            {
                // Stage select lies over character select; once both are gone the fight is loading.
                const unsigned panels = choosingPanels(ram, ramSize);
                screen.screen = (panels & kStagePanel)     ? PS2X_SCREEN_STAGE_SELECT
                                : (panels & kPortraitGrid) ? PS2X_SCREEN_CHARACTER_SELECT
                                                           : PS2X_SCREEN_LOADING;
            }
            else if (phase == 3)
                // The fight's phase starts under the loading screen; the battle flag comes with the fight.
                screen.screen = inBattle(ram, ramSize) ? PS2X_SCREEN_FIGHT : PS2X_SCREEN_LOADING;
            else if (mode == PS2X_GAME_MODE_CAREER)
                screen.screen = PS2X_SCREEN_MISSION_SELECT;
            else
                screen.screen = PS2X_SCREEN_MENU;
            break;
        default: screen.screen = PS2X_SCREEN_UNKNOWN; break;
        }
        if (top == 8 && (phase == 3 || phase == 7) && mode >= PS2X_GAME_MODE_ARCADE && mode <= PS2X_GAME_MODE_CAREER &&
            (mode <= PS2X_GAME_MODE_COM_BATTLE || mode == PS2X_GAME_MODE_CAREER))
            screen.mode = mode;
        screen.paused = screen.screen == PS2X_SCREEN_FIGHT && (read32(ram, kPaused) & 7) != 0 ? 1 : 0;
        return true;
    }
}
