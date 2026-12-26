#include "ps2_game_br4_fight.h"
#include "ps2_game_br4_letters.h"
#include "ps2_game_br4_pictures.h"
#include "ps2_game_br4_script.h"
#include "ps2x_mod_api.h"

#include <algorithm>
#include <cctype>
#include <iostream>
#include <iterator>
#include <mutex>
#include <vector>

namespace fs = std::filesystem;
namespace assets = ps2_game_br4_assets;
namespace grids = ps2_game_br4_grid;

namespace ps2_game_br4_fight
{
    namespace
    {
        using namespace ps2_game_br4_script;

        struct Health
        {
            size_t layer;
            int fighter, health, beast;
        };
        // A name in the file the game got last: the picture's number, and where in it.
        struct Bar
        {
            int item, number, top, width;
        };

        std::mutex s_lock;
        std::vector<Health> s_health;
        std::array<Chosen, 2> s_chosen;
        bool s_begun = false;
        std::vector<Bar> s_bars;
        size_t s_files = 0; // the number of pictures with them
        // The file they are in. The game asks for it twice and reads from the first answer, so it has to stay the same
        // one as long as nothing in it changes.
        std::shared_ptr<const Bytes> s_made;
        std::string s_madeFrom;
        uint32_t s_base = 0;

        // ---- A fighter in the game's memory (as in ps2_game_br4.cpp).
        constexpr uint32_t kPlayer = 0x04, kCharacter = 0x18, kScale = 0x28, kAmount = 0x4A4;
        constexpr uint32_t kLifeMax = 0x4BC, kLife = 0x4C0, kLifeShown = 0x4C4, kBeastMax = 0x4C8, kBeast = 0x4CC, kBeastShown = 0x4D0;
        constexpr uint32_t kFighterSize = 0x4E0;
        constexpr int kMost = 9999;
        // The session (as in ps2_game_br4_costumes.cpp): what each side keeps between fights.
        constexpr uint32_t kSession = 0x003FEED0u, kMode = 0x10, kSide = 0x3AC, kKeptLife = 0xD2, kKeptBeast = 0xD6;

        int half(const Memory &memory, uint32_t address)
        {
            int16_t value = 0;
            if (memory.fits(address, 2))
                std::memcpy(&value, memory.ram + (address & 0x1FFFFFFFu), 2);
            return value;
        }
        bool teams(const Memory &memory)
        {
            const uint32_t mode = memory.get(kSession + kMode);
            return mode == 9 || mode == 10;
        }

        // The portrait a side has in this fight.
        grids::Cell portrait(int side, int fighter)
        {
            Chosen chosen;
            {
                std::lock_guard<std::mutex> lock(s_lock);
                chosen = s_chosen[static_cast<size_t>(side)];
            }
            return chosen.fighter && chosen.fighter == fighter ? grids::chosen(side, chosen.fighter, chosen.number) : grids::Cell{};
        }

        // ---- The names' pictures: 14 high each, one under another. Text has the 16 colours of the game's own
        // names, pictures of the mods get one with 256.
        constexpr const char *kFile = "FPACK/GAME/0002.FPK";
        constexpr const char *kNames = "name.png", *kTextPattern = "hit.png", *kPicturePattern = "gauge03.png"; // both 256x128
        constexpr int kSheetWidth = 256, kSheetHeight = 128, kRow = ps2_game_br4_letters::kHeight, kRows = kSheetHeight / kRow;
        constexpr int kWidest = 200; // up to the marks for the rounds won
        constexpr uint32_t kDictionary = 15; // of the 16 for loaded .txd files; the scripts of the fight have the first ones
        constexpr int kFirstNumber = 128;
        std::string sheetName(size_t which) { return "bar" + std::to_string(kFirstNumber + which); }

        struct Sheet
        {
            assets::Image image{kSheetWidth, kSheetHeight, std::vector<uint32_t>(static_cast<size_t>(kSheetWidth) * kSheetHeight)};
            const char *pattern;
            int rows = 0;
        };

        // ---- The script, and where it gets an instruction of ours.
        enum Role : uint8_t
        {
            kLoaded, // the fight's pictures have their numbers
            kLeft,   // the name of a side is there and gets its place, then its piece of the picture
            kRight,
            kRoles
        };
        struct Hook
        {
            uint32_t offset, bytes, expected;
        };
        constexpr uint32_t kScriptSize = 64080;
        constexpr std::array<Hook, kRoles> kHooks{{
            {0x0670, 16, op(0x04, 0x11, 0x7C)},
            {0x12FC, 16, kPosition},
            {0x15E4, 16, kPosition},
        }};
        constexpr uint32_t kStubs = 0x000EFD00u; // after the grid's
        static_assert(kStubs + kRoles * 0x40u <= 0x000F0000u);
        constexpr uint32_t kName = 0x26; // the variable with the name's element
        constexpr int kMiddle[2] = {80, 560}, kNameY = 88, kLeftEdge = 24, kRightEdge = 616;
    }

    void begin(const std::array<Chosen, 2> &chosen)
    {
        std::lock_guard<std::mutex> lock(s_lock);
        s_chosen = chosen;
        s_begun = true;
    }

    void loading()
    {
        std::lock_guard<std::mutex> lock(s_lock);
        if (!s_begun)
            s_chosen = {};
        s_begun = false;
    }

    int slotOf(int side)
    {
        int fighter;
        {
            std::lock_guard<std::mutex> lock(s_lock);
            fighter = s_chosen[static_cast<size_t>(side & 1)].fighter;
        }
        return fighter ? portrait(side & 1, fighter).item : 0;
    }

    bool setHealth(size_t layer, int fighter, int health, int beast)
    {
        if (ps2_game_br4_costumes::count(fighter) == 0 || health < 0 || beast < 0)
            return false;
        std::lock_guard<std::mutex> lock(s_lock);
        s_health.erase(std::remove_if(s_health.begin(), s_health.end(), [&](const Health &one) { return one.layer == layer && one.fighter == fighter; }), s_health.end());
        const auto at = std::find_if(s_health.begin(), s_health.end(), [&](const Health &one) { return one.layer > layer; });
        s_health.insert(at, {layer, fighter, health, beast});
        return true;
    }

    void dropLayer(size_t layer)
    {
        std::lock_guard<std::mutex> lock(s_lock);
        s_health.erase(std::remove_if(s_health.begin(), s_health.end(), [&](const Health &one) { return one.layer == layer; }), s_health.end());
    }

    void reset()
    {
        std::lock_guard<std::mutex> lock(s_lock);
        s_health.clear();
        s_chosen = {};
        s_begun = false;
        s_bars.clear();
        s_files = 0;
        s_made.reset();
        s_madeFrom.clear();
        s_base = 0;
    }

    Round healthBefore(const uint8_t *ram, uint32_t ramSize, uint32_t fighter)
    {
        const Memory memory{const_cast<uint8_t *>(ram), ramSize};
        Round round;
        if (!memory.fits(fighter, kFighterSize))
            return round;
        round.fighter = fighter & 0x1FFFFFFFu;
        const uint32_t side = kSession + (memory.get(round.fighter + kPlayer) & 3u) * kSide;
        round.life = half(memory, side + kKeptLife);
        round.beast = half(memory, side + kKeptBeast);
        return round;
    }

    void healthAfter(uint8_t *ram, uint32_t ramSize, const Round &round)
    {
        const Memory memory{ram, ramSize};
        if (!round.fighter)
            return;
        const auto get = [&](uint32_t at) { return static_cast<int>(memory.get(round.fighter + at)); };
        const auto put = [&](uint32_t at, int value) { memory.put(round.fighter + at, static_cast<uint32_t>(value)); };
        const int who = get(kCharacter), player = get(kPlayer) & 3;
        int health = 0, beast = 0;
        {
            std::lock_guard<std::mutex> lock(s_lock);
            for (const Health &one : s_health)
                if (one.fighter == who)
                    health = one.health ? one.health : health, beast = one.beast ? one.beast : beast;
        }
        if (player < 2)
        {
            const grids::Cell cell = portrait(player, who);
            health = cell.health ? cell.health : health, beast = cell.beast ? cell.beast : beast;
        }
        if (!health && !beast)
            return;

        // The game gives as much of both: amount * scale (the handicap, 100) / 200. Without beasts life is double,
        // and one opponent has a double beast gauge. Those stay as they are.
        const int scale = get(kScale), usual = get(kAmount) * scale / 200;
        if (usual <= 0 || scale <= 0)
            return;
        const auto scaled = [&](int amount, int now) { return std::clamp(amount * scale / 100 * std::max(1, now / usual), 1, kMost); };
        const int lifeMax = health ? scaled(health, get(kLifeMax)) : get(kLifeMax);
        const int beastMax = beast ? scaled(beast, get(kBeastMax)) : get(kBeastMax);
        const auto fill = [](int now, int kept, int most) { return now <= 0 ? now : kept > 0 ? std::min(kept, most) : most; };
        // In a team the beast gauge goes on from fight to fight. Full by the game's count is full here too.
        const int kept = teams(memory) && round.beast < usual ? round.beast : 0;
        const int life = fill(get(kLife), round.life, lifeMax), gauge = fill(get(kBeast), kept, beastMax);
        put(kLifeMax, lifeMax), put(kBeastMax, beastMax);
        put(kLife, life), put(kLifeShown, life);
        put(kBeast, gauge), put(kBeastShown, gauge);
    }

    bool set(uint8_t *ram, uint32_t ramSize, uint32_t address, int which, int value)
    {
        const Memory memory{ram, ramSize};
        if (!memory.fits(address, kFighterSize) || value < 0 || value > kMost)
            return false;
        const bool beast = which == PS2X_VALUE_BEAST || which == PS2X_VALUE_BEAST_MAX;
        const uint32_t most = address + (beast ? kBeastMax : kLifeMax), now = address + (beast ? kBeast : kLife), shown = address + (beast ? kBeastShown : kLifeShown);
        if (which == PS2X_VALUE_HEALTH || which == PS2X_VALUE_BEAST)
        {
            value = std::min(value, static_cast<int>(memory.get(most)));
            memory.put(now, static_cast<uint32_t>(value)), memory.put(shown, static_cast<uint32_t>(value));
            return true;
        }
        if ((which != PS2X_VALUE_HEALTH_MAX && which != PS2X_VALUE_BEAST_MAX) || value == 0)
            return false;
        memory.put(most, static_cast<uint32_t>(value));
        for (const uint32_t at : {now, shown})
            if (static_cast<int>(memory.get(at)) > value)
                memory.put(at, static_cast<uint32_t>(value));
        return true;
    }

    std::shared_ptr<const Bytes> file(const std::string &name, const Read &read, const Log &log)
    {
        const std::string wanted = kFile;
        if (name.size() != wanted.size() || !std::equal(name.begin(), name.end(), wanted.begin(), [](char a, char b)
                                                        { return std::toupper(static_cast<unsigned char>(a)) == b; }))
            return nullptr;
        std::vector<grids::Cell> cells = grids::allChosen();
        cells.erase(std::remove_if(cells.begin(), cells.end(), [](const grids::Cell &cell) { return !cell.bar && cell.name.empty(); }), cells.end());
        std::string from;
        for (const grids::Cell &cell : cells)
        {
            const fs::path path = cell.bar ? ps2_game_br4_pictures::pathOf(cell.bar) : fs::path();
            std::error_code failed;
            const auto changed = path.empty() ? fs::file_time_type() : fs::last_write_time(path, failed);
            from += std::to_string(cell.item) + '|' + cell.name + '|' + path.generic_string() + '|' + std::to_string(changed.time_since_epoch().count()) + '\n';
        }
        {
            std::lock_guard<std::mutex> lock(s_lock);
            if (s_made && s_madeFrom == from)
                return s_made;
        }
        std::vector<Bar> bars;
        std::vector<Sheet> sheets;
        assets::Archive archive;
        std::shared_ptr<const Bytes> contents;
        Bytes disc, game;
        if (!cells.empty() && read(kFile, disc) && assets::readArchive(disc, archive) && !archive.empty() && assets::unpack(archive[0], game))
        {
            assets::Image names;
            for (const assets::Texture &texture : assets::textures(game))
                if (texture.name == kNames)
                    names = assets::readTexture(game, texture);
            for (const grids::Cell &cell : cells)
            {
                assets::Image image;
                const fs::path path = cell.bar ? ps2_game_br4_pictures::pathOf(cell.bar) : fs::path();
                const bool picture = !path.empty() && assets::loadImage(path, image) && image.height > 0;
                if (picture)
                    image = assets::resized(image, std::clamp(image.width * kRow / image.height, 1, kWidest), kRow);
                else if (!cell.name.empty())
                    image = ps2_game_br4_letters::draw(names, cell.name, kWidest);
                else
                    continue;
                const char *const pattern = picture ? kPicturePattern : kTextPattern;
                auto sheet = std::find_if(sheets.begin(), sheets.end(), [&](const Sheet &one) { return one.pattern == pattern && one.rows < kRows; });
                if (sheet == sheets.end())
                {
                    sheets.emplace_back();
                    sheet = std::prev(sheets.end());
                    sheet->pattern = pattern;
                }
                const int top = sheet->rows++ * kRow;
                for (int y = 0; y < kRow; ++y)
                    std::copy_n(image.pixels.begin() + static_cast<size_t>(y) * image.width, image.width,
                                sheet->image.pixels.begin() + static_cast<size_t>(top + y) * kSheetWidth);
                bars.push_back({cell.item, static_cast<int>(sheet - sheets.begin()), top, image.width});
            }
            Bytes txd = assets::emptyTextures(game);
            bool made = !sheets.empty();
            for (size_t i = 0; i < sheets.size(); ++i)
                made = made && assets::addTexture(txd, game, sheets[i].pattern, sheetName(i), sheets[i].image);
            if (made)
            {
                assets::PackedFile packed;
                packed.name = "game/bars_ps2.txd";
                assets::pack(packed, txd);
                archive.push_back(std::move(packed));
                contents = std::make_shared<const Bytes>(assets::writeArchive(archive));
            }
            else if (!sheets.empty())
                log("the fight's pictures are not as expected: no names of slots in it");
        }
        std::lock_guard<std::mutex> lock(s_lock);
        s_bars = contents ? bars : std::vector<Bar>();
        s_files = contents ? sheets.size() : 0;
        s_made = contents;
        s_madeFrom = from;
        return contents;
    }

    bool attach(uint8_t *ram, uint32_t ramSize, uint32_t base, uint32_t size)
    {
        const Memory memory{ram, ramSize};
        base &= 0x1FFFFFFFu;
        if (size != kScriptSize || !memory.fits(base, size) || ramSize < ps2_game_br4_menus::kArenaEnd)
            return false;
        for (const Hook &hook : kHooks)
            if (memory.get(base + hook.offset) != hook.expected)
                return false;
        for (uint32_t i = 0; i < kRoles; ++i)
        {
            // What the game's own instruction does, then on after it.
            const Hook &hook = kHooks[i];
            Code code;
            for (uint32_t at = 0; at < hook.bytes; at += 4)
                code({memory.get(base + hook.offset + at)});
            code({kJump, hook.offset + hook.bytes});
            std::memcpy(ram + kStubs + i * 0x40u, code.words.data(), code.words.size() * 4);
            memory.put(base + hook.offset, op(kOurs, kFightOps, static_cast<uint8_t>(i)));
        }
        std::lock_guard<std::mutex> lock(s_lock);
        s_base = base;
        std::cerr << "[menus] fight screen ready for mods" << std::endl;
        return true;
    }

    bool isOurs(const uint8_t *ram, uint32_t ramSize, uint32_t pc)
    {
        pc &= 0x1FFFFFFFu;
        return pc + 4 <= ramSize && ram[pc] == kOurs && ram[pc + 1] >= kFightOps && ram[pc + 1] < kStageOps;
    }

    uint32_t run(uint8_t *ram, uint32_t ramSize, uint32_t pc)
    {
        const Memory memory{ram, ramSize};
        const uint32_t role = (memory.get(pc) >> 16) & 0xFF;
        if (role >= kRoles)
            return 0;
        const uint32_t stub = kStubs + role * 0x40u;
        Code code;
        if (role == kLoaded)
        {
            std::lock_guard<std::mutex> lock(s_lock);
            if (!s_files || !s_base)
                return stub;
            ps2_game_br4_pictures::freeNumbers(ram, ramSize);
            code({kLoadPictures, kDictionary});
            code.name("bars.txd", 3);
            for (size_t i = 0; i < s_files; ++i)
            {
                code({kNumberPicture, kDictionary, static_cast<uint32_t>(kFirstNumber + i)});
                code.name(sheetName(i), 2);
            }
            code({kJump, stub - s_base});
        }
        else
        {
            const int side = role == kLeft ? 0 : 1;
            Chosen chosen;
            {
                std::lock_guard<std::mutex> lock(s_lock);
                chosen = s_chosen[static_cast<size_t>(side)];
            }
            const int item = portrait(side, chosen.fighter).item;
            std::lock_guard<std::mutex> lock(s_lock);
            const auto bar = std::find_if(s_bars.begin(), s_bars.end(), [&](const Bar &one) { return item && one.item == item; });
            if (bar == s_bars.end())
                return stub;
            // The middle of the game's names, as far as there is room for a long one.
            const int middle = side == 0 ? std::max(kMiddle[0], kLeftEdge + bar->width / 2) : std::min(kMiddle[1], kRightEdge - bar->width / 2);
            code({kUse, var(kName), static_cast<uint32_t>(kFirstNumber + bar->number)});
            code({kPicture, var(kName), 0, static_cast<uint32_t>(bar->top), static_cast<uint32_t>(bar->width), kRow});
            code({kPosition, var(kName), static_cast<uint32_t>(middle), kNameY, kReturn});
        }
        const uint32_t at = emit(memory, code);
        return at ? at : stub;
    }
}
