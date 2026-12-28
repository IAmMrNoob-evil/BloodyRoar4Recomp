#include "ps2_game_br4_costumes.h"
#include "ps2_game_br4_changes.h"
#include "ps2_game_br4_files.h"
#include "ps2_game_br4_pictures.h"
#include "ps2x_mod_api.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <set>

namespace fs = std::filesystem;
namespace assets = ps2_game_br4_assets;

namespace ps2_game_br4_costumes
{
    namespace
    {
        using namespace ps2_game_br4_changes;

        // The fighters: how many costumes the game has for each, and the folders their files are in.
        struct Fighter
        {
            int id;
            const char *name;
            int costumes;
            const char *folder, *second; // the other half of a pair that is in two files
        };
        constexpr std::array<Fighter, 18> kFighters{{
            {PS2X_FIGHTER_NAGI, "nagi", 3, "nag", ""},
            {PS2X_FIGHTER_YUGO, "yugo", 2, "yug", ""},
            {PS2X_FIGHTER_BAKURYU, "bakuryu", 3, "bak", ""},
            {PS2X_FIGHTER_GADO, "gado", 2, "gad", ""},
            {PS2X_FIGHTER_SHENLONG, "shenlong", 3, "she", ""},
            {PS2X_FIGHTER_STUN, "stun", 2, "stu", ""},
            {PS2X_FIGHTER_URIKO, "uriko", 3, "uli", ""},
            {PS2X_FIGHTER_ALICE, "alice", 3, "ali", ""},
            {PS2X_FIGHTER_XION, "xion", 3, "xio", ""},
            {PS2X_FIGHTER_RYOHO_MANA, "ryohomana", 2, "ryo", "man"},
            {PS2X_FIGHTER_BUSUZIMA, "busuzima", 2, "bus", ""},
            {PS2X_FIGHTER_LONG, "long", 2, "lon", ""},
            {PS2X_FIGHTER_SHINA, "shina", 2, "mar", ""},
            {PS2X_FIGHTER_RYOHO_DRAGON, "ryohodragon", 2, "dra", ""},
            {PS2X_FIGHTER_URANUS, "uranus", 2, "ura", ""},
            {PS2X_FIGHTER_KOHRYU, "kohryu", 2, "koh", ""},
            {PS2X_FIGHTER_JENNY, "jenny", 3, "jen", ""},
            {PS2X_FIGHTER_REIJI, "reiji", 3, "rei", ""},
        }};

        constexpr int kFirstAdded = 1000; // ids below are the game's own: fighter * 10 + number + 1

        struct Costume
        {
            int id;
            size_t layer;
            const Fighter *fighter;
            std::string name;
            int base;
        };
        struct Portrait
        {
            size_t layer;
            int costume, picture;
        };
        struct Made
        {
            uint64_t stamp;
            std::shared_ptr<const Bytes> contents;
        };

        // A costume in the fight under a number that is not its own.
        struct Worn
        {
            const Fighter *fighter;
            int shown;   // the number the game has for it
            int costume; // its id
        };
        // Where a number in the game's memory was changed for that.
        struct Swap
        {
            uint32_t address;
            int real, shown;
        };

        // The game's session (0x3FEED0): the mode, the computer's fighter and costume, what is loaded for each
        // side, and the two players' blocks with status, fighter, costume and the lists of a team.
        constexpr uint32_t kSession = 0x003FEED0u, kMode = 0x10, kComputer = 0x30, kLoadedWho = 0xFF0, kLoadedNumber = 0x1008;
        constexpr uint32_t kBlocks[2] = {0xA4, 0x450};
        constexpr uint32_t kStatus = 0x06, kWho = 0x0A, kNumber = 0x0C, kTurn = 0x60, kTeam = 0x64, kTeamNumbers = 0x88;
        constexpr uint32_t kPlaying = 2, kTeamSize = 9;

        std::mutex s_lock;
        std::vector<Worn> s_worn;
        std::vector<Worn> s_shown; // all that are in the fight, with the numbers they have there
        std::vector<Swap> s_swaps;
        bool s_prepared = false;
        uint64_t s_loaded[2]{}, s_loadedFiles[2]{};
        std::vector<Costume> s_costumes; // in the order of the mods
        Changes s_changes;               // too; the owner is the costume's id
        std::vector<Portrait> s_portraits;
        std::map<std::string, Made> s_made;
        int s_nextId = kFirstAdded;
        uint64_t s_revision = 0;

        const Fighter *fighterOf(int id)
        {
            const auto found = std::find_if(kFighters.begin(), kFighters.end(), [id](const Fighter &one) { return one.id == id; });
            return found == kFighters.end() ? nullptr : &*found;
        }

        // The added costume with a number, by the order the mods load in.
        const Costume *numbered(const Fighter &fighter, int number)
        {
            int at = fighter.costumes;
            for (const Costume &costume : s_costumes)
                if (costume.fighter == &fighter && at++ == number)
                    return &costume;
            return nullptr;
        }

        int countOf(const Fighter &fighter)
        {
            return fighter.costumes + static_cast<int>(std::count_if(s_costumes.begin(), s_costumes.end(),
                                                                     [&](const Costume &one) { return one.fighter == &fighter; }));
        }

        const Fighter *ownerOf(int costume)
        {
            for (const Costume &one : s_costumes)
                if (one.id == costume)
                    return one.fighter;
            if (costume <= 0 || costume >= kFirstAdded)
                return nullptr;
            const Fighter *const fighter = fighterOf((costume - 1) / 10);
            return fighter && (costume - 1) % 10 < fighter->costumes ? fighter : nullptr;
        }

        bool change(Change made)
        {
            std::lock_guard<std::mutex> lock(s_lock);
            if (!ownerOf(made.owner) || !put(s_changes, std::move(made)))
                return false;
            ++s_revision;
            return true;
        }

        std::string twoDigits(int number) { return {static_cast<char>('0' + number / 10), static_cast<char>('0' + number % 10)}; }

        // The archive of a costume, from the game's one with the number base.
        bool make(const std::string &folder, int base, int number, const Changes &changes, const Read &read, const Log &log,
                  std::set<const Change *> &used, assets::Archive &archive)
        {
            Bytes original;
            const std::string file = upper("FPACK/CHR/" + folder + "/" + twoDigits(base) + "00.FPK");
            if (!read(file, original) || !assets::readArchive(original, archive))
            {
                log("could not read the game's " + file);
                return false;
            }
            apply(archive, folder, changes, used, log);
            // The names in it have the costume's number too, but for the bones: those are always costume 0's.
            for (assets::PackedFile &packed : archive)
                if (const std::string name = leaf(packed.name); number != base && extensionOf(name) != "bone" && name.compare(0, 2, twoDigits(base)) == 0)
                    packed.name.replace(packed.name.size() - name.size(), 2, twoDigits(number));
            return true;
        }

        Changes changesOf(int costume) { return of(s_changes, costume); }

        // Of the files that mods put in for a fighter as such, not for a costume.
        uint64_t filesOf(const Fighter &fighter)
        {
            return ps2_game_br4_files::stampOf(std::string("chr/") + fighter.folder) + (*fighter.second ? ps2_game_br4_files::stampOf(std::string("chr/") + fighter.second) : 0);
        }

        int ownId(const Fighter &fighter, int number) { return fighter.id * 10 + number + 1; }

        // What a number stands for in the fight: a costume's id.
        int wornAs(const Fighter &fighter, int number)
        {
            for (const Worn &one : s_worn)
                if (one.fighter == &fighter && one.shown == number)
                    return one.costume;
            return ownId(fighter, number < fighter.costumes ? number : 0);
        }

        uint32_t half(const uint8_t *ram, uint32_t address)
        {
            uint16_t value;
            std::memcpy(&value, ram + address, 2);
            return value;
        }
        uint32_t word(const uint8_t *ram, uint32_t address)
        {
            uint32_t value;
            std::memcpy(&value, ram + address, 4);
            return value;
        }
        // Costumes are in 16 or 32 bits; for these small numbers the first 16 are enough.
        void setNumber(uint8_t *ram, uint32_t address, int value)
        {
            const uint16_t small = static_cast<uint16_t>(value);
            std::memcpy(ram + address, &small, 2);
        }

        void undoSwaps(uint8_t *ram)
        {
            for (const Swap &swap : s_swaps)
                if (static_cast<int>(half(ram, swap.address)) == swap.shown)
                    setNumber(ram, swap.address, swap.real);
            s_swaps.clear();
            s_worn.clear();
            s_shown.clear();
        }

        // The files beside a costume.ini: pictures by the texture's name, others by the name in the archive.
        void loadFiles(size_t layer, int costume, const fs::path &folder, const std::string &prefix)
        {
            std::error_code ec;
            for (const fs::path &file : filesIn(folder))
            {
                const std::string extension = extensionOf(utf8(file.filename()));
                if (prefix.empty() && fs::is_directory(file, ec))
                    loadFiles(layer, costume, file, lower(utf8(file.filename())) + "/");
                else if (prefix.empty() && lower(utf8(file.filename())) == "portrait.png")
                    setPortrait(layer, costume, file);
                else if (isPicture(file))
                    setPicture(layer, costume, prefix + utf8(file.stem()), file);
                else if (extension == "dff" || extension == "txd" || extension == "anm" || extension == "bone")
                    setFile(layer, costume, prefix + utf8(file.filename()), file);
            }
        }

        // Writes the textures as they are now, for painting; never over a picture that is there.
        void exportPictures(int costume, const Fighter &fighter, int base, const fs::path &folder, const Read &read, const Log &log)
        {
            Changes changes;
            {
                std::lock_guard<std::mutex> lock(s_lock);
                changes = changesOf(costume);
            }
            int written = 0;
            for (const char *const part : {fighter.folder, fighter.second})
            {
                assets::Archive archive;
                std::set<const Change *> used;
                if (!*part || !make(part, base, base, changes, read, log, used, archive))
                    continue;
                written += exportTextures(archive, *fighter.second ? folder / part : folder);
            }
            const fs::path portrait = folder / "portrait.png";
            assets::Image image;
            std::error_code ec;
            if (!fs::exists(portrait, ec) && ps2_game_br4_pictures::original(fighter.id, read, image) && assets::savePng(portrait, image))
                ++written;
            if (written > 0)
                log("wrote " + std::to_string(written) + " pictures to " + utf8(folder));
        }
    }

    void clear(size_t layer, int costume)
    {
        std::lock_guard<std::mutex> lock(s_lock);
        s_changes.erase(std::remove_if(s_changes.begin(), s_changes.end(), [&](const Change &one) { return one.layer == layer && one.owner == costume; }), s_changes.end());
        ++s_revision;
    }

    int add(size_t layer, int fighter, const std::string &name, int base, bool last)
    {
        std::lock_guard<std::mutex> lock(s_lock);
        const Fighter *const who = fighterOf(fighter);
        if (!who || base < 0 || base >= who->costumes || countOf(*who) >= kMost)
            return 0;
        const Costume costume{s_nextId++, layer, who, name, base};
        const auto place = last ? s_costumes.end() : std::find_if(s_costumes.begin(), s_costumes.end(), [&](const Costume &one) { return one.layer > layer; });
        s_costumes.insert(place, costume);
        ++s_revision;
        return costume.id;
    }

    int find(int fighter, int number)
    {
        std::lock_guard<std::mutex> lock(s_lock);
        const Fighter *const who = fighterOf(fighter);
        if (!who || number < 0)
            return 0;
        if (number < who->costumes)
            return who->id * 10 + number + 1;
        const Costume *const costume = numbered(*who, number);
        return costume ? costume->id : 0;
    }

    bool setPicture(size_t layer, int costume, const std::string &texture, const fs::path &file)
    {
        return change({layer, costume, Change::Picture, texture, file});
    }

    bool setFile(size_t layer, int costume, const std::string &name, const fs::path &file)
    {
        return change({layer, costume, Change::File, name, file});
    }

    bool setFile(size_t layer, int costume, const std::string &name, std::shared_ptr<const Bytes> contents)
    {
        return change({layer, costume, Change::File, name, {}, {}, std::move(contents)});
    }

    bool recolor(size_t layer, int costume, const std::string &texture, const assets::Recolor &how)
    {
        return change({layer, costume, Change::Recolor, texture, {}, how});
    }

    bool setPortrait(size_t layer, int costume, const fs::path &file)
    {
        const int picture = ps2_game_br4_pictures::add(layer, ps2_game_br4_pictures::Kind::Big, file);
        std::lock_guard<std::mutex> lock(s_lock);
        if (!picture || !ownerOf(costume))
            return false;
        s_portraits.push_back({layer, costume, picture});
        return true;
    }

    void dropLayer(size_t layer)
    {
        std::lock_guard<std::mutex> lock(s_lock);
        s_portraits.erase(std::remove_if(s_portraits.begin(), s_portraits.end(), [&](const Portrait &one) { return one.layer == layer; }), s_portraits.end());
        s_costumes.erase(std::remove_if(s_costumes.begin(), s_costumes.end(), [&](const Costume &one) { return one.layer == layer; }), s_costumes.end());
        s_changes.erase(std::remove_if(s_changes.begin(), s_changes.end(), [&](const Change &one) { return one.layer == layer || !ownerOf(one.owner); }),
                        s_changes.end());
        ++s_revision;
    }

    void reset()
    {
        std::lock_guard<std::mutex> lock(s_lock);
        s_costumes.clear();
        s_changes.clear();
        s_portraits.clear();
        s_made.clear();
        s_worn.clear();
        s_swaps.clear();
        s_prepared = false;
        s_loaded[0] = s_loaded[1] = s_loadedFiles[0] = s_loadedFiles[1] = 0;
        ++s_revision;
    }

    std::array<Chosen, 2> prepare(uint8_t *ram, uint32_t ramSize)
    {
        std::lock_guard<std::mutex> lock(s_lock);
        std::array<Chosen, 2> chosen;
        if (ramSize < kSession + 0x1100)
            return chosen;
        undoSwaps(ram);
        s_prepared = true;

        // Who fights in what.
        struct Wearer
        {
            const Fighter *fighter;
            uint32_t address;
            int real, costume;
            int shown = -1;
        };
        std::vector<Wearer> wearers;
        const auto add = [&](size_t side, uint32_t who, uint32_t address)
        {
            const Fighter *const fighter = fighterOf(static_cast<int>(half(ram, who)));
            const int real = static_cast<int>(half(ram, address));
            if (!fighter)
                return;
            const Costume *const costume = numbered(*fighter, real);
            chosen[side] = {fighter->id, real};
            wearers.push_back({fighter, address, real, costume ? costume->id : ownId(*fighter, real < fighter->costumes ? real : 0)});
        };
        const uint32_t mode = word(ram, kSession + kMode);
        bool alone = false;
        size_t computer = 1;
        for (size_t side = 0; side < 2; ++side)
        {
            const uint32_t at = kSession + kBlocks[side], turn = word(ram, at + kTurn);
            const bool playing = half(ram, at + kStatus) == kPlaying;
            if (!playing)
                alone = true, computer = side;
            if ((mode == 9 || mode == 10) && playing && turn < kTeamSize)
                add(side, at + kTeam + turn * 4, at + kTeamNumbers + turn * 4);
            else if (mode == 8 || playing)
                add(side, at + kWho, at + kNumber);
        }
        if (alone && (mode == 4 || mode == 5)) // in the other modes the game gives the computer 0 or 1
            add(computer, kSession + kComputer, kSession + kComputer + 4);

        // The game's own costumes keep their numbers; an added one takes what is left. Both sides in the same added
        // one get two numbers for it: the game never has them in the same.
        const auto taken = [&](const Wearer &by, int number)
        {
            return std::any_of(wearers.begin(), wearers.end(), [&](const Wearer &one)
                               { return one.fighter == by.fighter && one.shown == number; });
        };
        for (Wearer &one : wearers)
            if (one.costume < kFirstAdded)
                one.shown = (one.costume - 1) % 10;
        for (Wearer &one : wearers)
        {
            if (one.shown < 0)
            {
                const auto costume = std::find_if(s_costumes.begin(), s_costumes.end(), [&](const Costume &made) { return made.id == one.costume; });
                for (const int number : {costume->base, kFightNumbers - 1, 0, 1})
                    if (one.shown < 0 && !taken(one, number))
                        one.shown = number;
                s_worn.push_back({one.fighter, one.shown, one.costume});
            }
            s_shown.push_back({one.fighter, one.shown, one.costume});
            if (one.shown != one.real)
            {
                setNumber(ram, one.address, one.shown);
                s_swaps.push_back({one.address, one.real, one.shown});
            }
        }
        return chosen;
    }

    void load(uint8_t *ram, uint32_t ramSize, const int (&fighters)[2], const int (&numbers)[2])
    {
        std::lock_guard<std::mutex> lock(s_lock);
        if (ramSize < kSession + 0x1100)
            return;
        if (!s_prepared) // not a fight the players chose for, like the one before the title
            s_worn.clear(), s_shown.clear();
        s_prepared = false;
        for (uint32_t side = 0; side < 2; ++side)
        {
            const Fighter *const fighter = fighterOf(fighters[side]);
            if (!fighter)
                continue;
            // The game keeps the files while the fighter and the number stay the same.
            const int costume = wornAs(*fighter, numbers[side]);
            const uint64_t now = stampOf(changesOf(costume), s_revision) * 1099511628211ull + static_cast<uint64_t>(costume);
            if (now != s_loaded[side])
                std::memset(ram + kSession + kLoadedNumber + side * 4, 0xFF, 4);
            s_loaded[side] = now;
            // The same for the moves and what else is not the costume's.
            const uint64_t files = filesOf(*fighter);
            if (files != s_loadedFiles[side])
                std::memset(ram + kSession + kLoadedWho + side * 4, 0xFF, 4);
            s_loadedFiles[side] = files;
        }
    }

    int wear(int costume)
    {
        std::lock_guard<std::mutex> lock(s_lock);
        const Fighter *const fighter = ownerOf(costume);
        if (!fighter || !s_prepared)
            return -1;
        for (const Worn &one : s_shown)
            if (one.costume == costume)
                return one.shown;
        int base = (costume - 1) % 10;
        for (const Costume &one : s_costumes)
            if (one.id == costume)
                base = one.base;
        for (const int number : {base, kFightNumbers - 1, 0, 1, 2})
            if ((number < fighter->costumes || number == kFightNumbers - 1) &&
                std::none_of(s_shown.begin(), s_shown.end(), [&](const Worn &one) { return one.fighter == fighter && one.shown == number; }))
            {
                s_shown.push_back({fighter, number, costume});
                if (costume != ownId(*fighter, number))
                    s_worn.push_back({fighter, number, costume});
                return number;
            }
        return -1;
    }

    void choosing(uint8_t *ram, uint32_t ramSize)
    {
        std::lock_guard<std::mutex> lock(s_lock);
        if (ramSize >= kSession + 0x1100)
            undoSwaps(ram);
    }

    int loadFolder(size_t layer, const fs::path &folder, const Read &read, const Log &log)
    {
        int loaded = 0;
        for (const fs::path &one : foldersWith(folder, "costume.ini"))
        {
            const std::string where = utf8(one.filename()) + "/costume.ini: ";
            std::string name = utf8(one.filename());
            int fighter = 0, base = 0, changes = -1;
            bool pictures = false;
            std::vector<std::pair<std::string, assets::Recolor>> recolors;
            for (const auto &[key, value] : readIni(one / "costume.ini"))
            {
                const auto number = [&text = value]() { return std::atoi(text.c_str()); };
                if (key == "fighter")
                {
                    if ((fighter = fighterCalled(value)) == 0)
                        log(where + "no fighter is called " + value);
                }
                else if (key == "name")
                    name = value;
                else if (key == "base")
                    base = number();
                else if (key == "change")
                    changes = number();
                else if (key == "export")
                    pictures = number() != 0;
                else if (key == "recolor" || key.rfind("recolor ", 0) == 0)
                {
                    assets::Recolor made;
                    if (!readRecolor(value, made))
                        log(where + "recolor needs numbers: hue saturation brightness from-to");
                    else
                        recolors.emplace_back(key == "recolor" ? "*" : trimmed(key.substr(8)), made);
                }
                else
                    log(where + "does not know " + key);
            }
            const int costume = fighter == 0 ? 0 : changes >= 0 ? find(fighter, changes)
                                                               : add(layer, fighter, name, base);
            if (costume == 0)
            {
                if (fighter != 0)
                    log(where + (changes >= 0 || countOf(*fighterOf(fighter)) < kMost ? "the fighter has no costume with that number"
                                                                                      : "the fighter has all the costumes there is room for"));
                continue;
            }
            for (const auto &[texture, how] : recolors)
                recolor(layer, costume, texture, how);
            loadFiles(layer, costume, one, "");
            if (pictures)
            {
                exportPictures(costume, *fighterOf(fighter), changes >= 0 ? changes : base, one, read, log);
                loadFiles(layer, costume, one, "");
            }
            ++loaded;
        }
        return loaded;
    }

    int count(int fighter)
    {
        std::lock_guard<std::mutex> lock(s_lock);
        const Fighter *const who = fighterOf(fighter);
        return who ? countOf(*who) : 0;
    }

    int numberOf(int costume)
    {
        std::lock_guard<std::mutex> lock(s_lock);
        if (costume > 0 && costume < kFirstAdded)
            return ownerOf(costume) ? (costume - 1) % 10 : -1;
        const auto found = std::find_if(s_costumes.begin(), s_costumes.end(), [costume](const Costume &one) { return one.id == costume; });
        if (found == s_costumes.end())
            return -1;
        return found->fighter->costumes + static_cast<int>(std::count_if(s_costumes.begin(), found, [&](const Costume &one) { return one.fighter == found->fighter; }));
    }

    bool added(int fighter, int number)
    {
        std::lock_guard<std::mutex> lock(s_lock);
        const Fighter *const who = fighterOf(fighter);
        return who && numbered(*who, number);
    }

    std::string name(int fighter, int number)
    {
        std::lock_guard<std::mutex> lock(s_lock);
        const Fighter *const who = fighterOf(fighter);
        const Costume *const costume = who ? numbered(*who, number) : nullptr;
        return costume ? costume->name : std::string();
    }

    bool any()
    {
        std::lock_guard<std::mutex> lock(s_lock);
        return !s_costumes.empty();
    }

    int portrait(int fighter, int number)
    {
        const int costume = find(fighter, number);
        std::lock_guard<std::mutex> lock(s_lock);
        const Portrait *found = nullptr;
        for (const Portrait &one : s_portraits)
            if (costume && one.costume == costume && (!found || one.layer >= found->layer))
                found = &one;
        return found ? found->picture : 0;
    }

    std::vector<int> portraits()
    {
        std::lock_guard<std::mutex> lock(s_lock);
        std::map<int, const Portrait *> last; // by costume
        for (const Portrait &one : s_portraits)
            if (const Portrait *&found = last[one.costume]; ownerOf(one.costume) && (!found || one.layer >= found->layer))
                found = &one;
        std::vector<int> out;
        for (const auto &[costume, one] : last)
            if (one)
                out.push_back(one->picture);
        return out;
    }

    int fighterCalled(const std::string &name)
    {
        std::string plain;
        for (const char c : lower(name))
            if (std::isalnum(static_cast<unsigned char>(c)))
                plain += c;
        for (const Fighter &fighter : kFighters)
            if (plain == fighter.name)
                return fighter.id;
        return 0;
    }

    std::shared_ptr<const Bytes> file(const std::string &name, const Read &read, const Log &log)
    {
        // fpack/chr/nag/0300.fpk
        static const std::string start = "fpack/chr/";
        const std::string path = lower(name);
        if (path.size() != start.size() + 12 || path.compare(0, start.size(), start) != 0 || path.compare(path.size() - 6, 6, "00.fpk") != 0)
            return nullptr;
        const std::string folder = path.substr(start.size(), 3);
        const int number = (path[start.size() + 4] - '0') * 10 + path[start.size() + 5] - '0';
        const auto fighter = std::find_if(kFighters.begin(), kFighters.end(), [&](const Fighter &one) { return folder == one.folder || folder == one.second; });
        if (fighter == kFighters.end() || number < 0 || number >= kFightNumbers)
            return nullptr;

        int base = number;
        std::string called;
        Changes changes;
        uint64_t stamp = 0;
        {
            std::lock_guard<std::mutex> lock(s_lock);
            const int id = number < fighter->costumes || number == kFightNumbers - 1 ? wornAs(*fighter, number) : 0;
            if (id == 0) // the few files the game has for a costume that is not there
                return nullptr;
            changes = changesOf(id);
            base = (id - 1) % 10;
            for (const Costume &costume : s_costumes)
                if (costume.id == id)
                    base = costume.base, called = costume.name;
            if (base == number && changes.empty())
                return nullptr;
            stamp = (stampOf(changes, s_revision) * 1099511628211ull + static_cast<uint64_t>(id)) ^ filesOf(*fighter);
            if (const auto made = s_made.find(path); made != s_made.end() && made->second.stamp == stamp)
                return made->second.contents;
        }
        const Log say = [&](const std::string &line) { log((called.empty() ? "costume " + std::to_string(number) : called) + ": " + line); };
        assets::Archive archive;
        std::set<const Change *> used;
        if (!make(folder, base, number, changes, read, say, used, archive))
            return nullptr;
        if (!*fighter->second) // of a pair, it can be in the other file
            for (const Change &one : changes)
                if (!used.count(&one))
                    say(std::string("the game's costume has no ") + (one.kind == Change::File ? "file" : "texture") + " called " + one.target);
        const auto contents = std::make_shared<const Bytes>(assets::writeArchive(archive));
        std::lock_guard<std::mutex> lock(s_lock);
        s_made[path] = {stamp, contents};
        return contents;
    }
}
