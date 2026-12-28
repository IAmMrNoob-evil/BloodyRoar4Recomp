#include "ps2_game_br4_characters.h"
#include "ps2_game_br4_costumes.h"
#include "ps2_game_br4_files.h"
#include "ps2_game_br4_grid.h"
#include "ps2_game_br4_menus.h"
#include "ps2_game_br4_pictures.h"
#include "ps2x_mod_api.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <map>
#include <mutex>
#include <vector>

namespace fs = std::filesystem;
namespace assets = ps2_game_br4_assets;

namespace ps2_game_br4_characters
{
    namespace
    {
        using namespace ps2_game_br4_changes;

        struct Character
        {
            size_t layer;
            int item, fighter;
            std::string name;
            Changes shared; // the files that all costumes have together
            bool voice = false;
            std::vector<int> costumes{}; // their ids, the main one first
        };
        // Who a slot brings along: another slot, or a fighter of the game.
        struct Link
        {
            size_t layer;
            int item, partner, fighter, costume;
        };
        struct Side
        {
            int item = 0, fighter = 0; // 0: not a character of a mod
            uint64_t stamp = 0;
        };
        struct Made
        {
            uint64_t stamp;
            std::shared_ptr<const Bytes> contents;
        };

        std::mutex s_lock;
        std::vector<Character> s_characters;
        std::vector<Link> s_links;
        // Where a character's files come from, to look there again.
        struct Source
        {
            size_t layer;
            int item, fighter;
            fs::path folder, root;
            uint64_t list;               // which files there were
            std::map<int, int> costumes; // their ids, by the number in the files' names
        };
        std::vector<Source> s_sources;
        Side s_sides[4]; // the two players, then their partners
        std::map<std::string, Made> s_made;
        uint64_t s_revision = 0;
        uint32_t s_script = 0;  // the script that runs a file command
        uint32_t s_written = 0; // the name being written, for which side
        int s_writtenSide = 0;

        // The folders of the sides. Partners get one for each character, because the game keeps their files from fight to fight.
        std::string s_folders[4] = {"fan", "gan", "", ""};
        std::map<uint64_t, std::string> s_partnerFolders;

        const std::string &partnerFolder(uint64_t stamp)
        {
            std::string &folder = s_partnerFolders[stamp];
            if (folder.empty())
            {
                static const char kSigns[] = "0123456789abcdefghijklmnopqrstuvwxyz";
                const size_t number = s_partnerFolders.size() % 1296;
                folder = {'q', kSigns[number / 36], kSigns[number % 36]};
            }
            return folder;
        }
        constexpr uint32_t kSession = 0x003FEED0u, kLoadedWho = 0xFF0;

        // The game's folder of a fighter.
        const char *folderOf(int fighter)
        {
            switch (fighter)
            {
            case PS2X_FIGHTER_ALICE: return "ali";
            case PS2X_FIGHTER_BAKURYU: return "bak";
            case PS2X_FIGHTER_BUSUZIMA: return "bus";
            case PS2X_FIGHTER_GADO: return "gad";
            case PS2X_FIGHTER_JENNY: return "jen";
            case PS2X_FIGHTER_KOHRYU: return "koh";
            case PS2X_FIGHTER_LONG: return "lon";
            case PS2X_FIGHTER_SHINA: return "mar";
            case PS2X_FIGHTER_SHENLONG: return "she";
            case PS2X_FIGHTER_STUN: return "stu";
            case PS2X_FIGHTER_URIKO: return "uli";
            case PS2X_FIGHTER_URANUS: return "ura";
            case PS2X_FIGHTER_XION: return "xio";
            case PS2X_FIGHTER_YUGO: return "yug";
            case PS2X_FIGHTER_NAGI: return "nag";
            case PS2X_FIGHTER_REIJI: return "rei";
            case PS2X_FIGHTER_RYOHO_MANA: return "ryo";
            case PS2X_FIGHTER_RYOHO_DRAGON: return "dra";
            }
            return nullptr;
        }

        const Character *characterOf(int item)
        {
            const Character *found = nullptr;
            for (const Character &one : s_characters)
                if (item && one.item == item && (!found || one.layer >= found->layer))
                    found = &one;
            return found;
        }

        uint32_t word(const uint8_t *ram, uint32_t ramSize, uint32_t address)
        {
            uint32_t value = 0;
            address &= 0x1FFFFFFFu;
            if (address <= ramSize - 4)
                std::memcpy(&value, ram + address, 4);
            return value;
        }

        bool number(const std::string &name, int &value) // the first four digits
        {
            if (name.size() < 4 || !std::all_of(name.begin(), name.begin() + 4, [](unsigned char c) { return std::isdigit(c) != 0; }))
                return false;
            value = std::stoi(name.substr(0, 4));
            return true;
        }

        void rename(assets::PackedFile &packed, const std::string &folder)
        {
            packed.name = "chr/" + folder + "/" + leaf(packed.name);
        }

        // A number for the files in a character's folder; times: also for when they were saved.
        uint64_t listOf(const fs::path &folder, bool times)
        {
            std::vector<std::pair<std::string, uint64_t>> all;
            std::error_code failed;
            for (fs::recursive_directory_iterator at(folder, failed), end; !failed && at != end; at.increment(failed))
            {
                std::error_code gone;
                const std::string name = lower(utf8(at->path().filename()));
                int of = 0;
                if (!at->is_regular_file(gone) || !(number(name, of) || isPicture(at->path()) || name == "character.ini"))
                    continue;
                uint64_t saved = 0;
                if (times || name == "character.ini")
                {
                    saved = static_cast<uint64_t>(at->last_write_time(gone).time_since_epoch().count());
                    saved = saved * 31 + static_cast<uint64_t>(at->file_size(gone));
                }
                all.emplace_back(lower(utf8(at->path())), saved);
            }
            std::sort(all.begin(), all.end());
            uint64_t stamp = 1469598103934665603ull;
            for (const auto &[name, saved] : all)
                stamp = (stamp ^ std::hash<std::string>()(name) ^ saved) * 1099511628211ull;
            return stamp | 1;
        }
    }

    bool add(size_t layer, int item, int fighter, const fs::path &folder, const fs::path &root, const Log &log, bool again)
    {
        Source source{layer, item, fighter, folder, root, listOf(folder, false)};
        {
            std::lock_guard<std::mutex> lock(s_lock);
            for (const Source &one : s_sources)
                if (one.layer == layer && one.item == item && one.fighter == fighter)
                    source.costumes = one.costumes; // it keeps them
        }
        const char *const base = folderOf(fighter);
        std::error_code failed;
        if (!base || !fs::is_directory(folder, failed))
        {
            log("no folder " + utf8(folder));
            return false;
        }
        Character made{layer, item, fighter, utf8(folder.filename()), {}, false};
        struct Own
        {
            std::string target;
            fs::path file;
            bool picture;
            std::shared_ptr<const Bytes> contents{};
        };
        std::map<int, std::vector<Own>> costumes;
        std::vector<Own> everywhere;
        costumes[0];
        // A file by its number: a costume's own, or one that all costumes have together.
        const auto take = [&](const std::string &name, const fs::path &file, std::shared_ptr<const Bytes> contents)
        {
            int of = 0;
            const std::string kind = extensionOf(name);
            if (!number(name, of))
                return;
            if (of < 1000 && (kind == "dff" || kind == "txd" || kind == "anm" || kind == "bone"))
                costumes[of / 100].push_back({"00" + name.substr(2), file, false, std::move(contents)});
            else
            {
                made.voice = made.voice || of >= 3000;
                put(made.shared, {layer, item, Change::File, name, file, {}, std::move(contents)});
            }
        };
        for (const auto &[key, value] : readIni(folder / "character.ini")) // borrowed ones first: a file in the folder wins
        {
            const std::string name = lower(key), from = lower(value);
            int of = 0;
            if (!number(name, of))
                continue;
            if (name.size() > 4)
            {
                if (auto contents = ps2_game_br4_files::original(from, root))
                    take(name, {}, std::move(contents));
                else
                    log(made.name + ": the game has no file " + value);
                continue;
            }
            const std::vector<std::string> all = from.size() == 12 ? ps2_game_br4_files::startingWith(from, root) : std::vector<std::string>();
            for (const std::string &one : all)
                if (const std::string kind = extensionOf(one); kind != "mot" && kind != "seq")
                    take(name + leaf(one).substr(4), {}, ps2_game_br4_files::original(one, root));
            if (all.empty())
                log(made.name + ": the game has no files " + value);
        }
        for (const fs::path &file : filesIn(folder))
        {
            const std::string name = lower(utf8(file.filename()));
            int of = 0;
            if (name == "small.png" || name == "big.png" || name == "name.png" || name == "bar.png") // of its slot
                continue;
            if (fs::is_directory(file, failed))
            {
                // the pictures of one .txd: 0000_ps2/mune.png
                if (!number(name, of))
                    continue;
                for (const fs::path &picture : filesIn(file))
                    if (isPicture(picture))
                    {
                        const std::string texture = lower(utf8(picture.stem()));
                        if (of < 1000)
                            costumes[of / 100].push_back({texture, picture, true});
                        else
                            put(made.shared, {layer, item, Change::Picture, texture, picture});
                    }
                continue;
            }
            if (isPicture(file))
            {
                everywhere.push_back({lower(utf8(file.stem())), file, true});
                continue;
            }
            take(name, file, nullptr);
        }
        for (const Own &one : everywhere)
            put(made.shared, {layer, item, Change::Picture, one.target, one.file});
        for (const auto &[which, files] : costumes)
        {
            int &costume = source.costumes[which];
            if (costume)
                ps2_game_br4_costumes::clear(layer, costume);
            else
                costume = ps2_game_br4_costumes::add(layer, fighter, made.name + (which ? " " + std::to_string(which + 1) : ""), 0, again);
            if (!costume)
            {
                log("no room for another costume");
                continue;
            }
            for (const Own &one : files)
                if (one.picture)
                    ps2_game_br4_costumes::setPicture(layer, costume, one.target, one.file);
                else if (one.contents)
                    ps2_game_br4_costumes::setFile(layer, costume, one.target, one.contents);
                else
                    ps2_game_br4_costumes::setFile(layer, costume, one.target, one.file);
            for (const Own &one : everywhere)
                ps2_game_br4_costumes::setPicture(layer, costume, one.target, one.file);
            ps2_game_br4_grid::addCostume(layer, item, costume);
            made.costumes.push_back(costume);
        }
        const size_t own = made.shared.size();
        log(made.name + ": " + std::to_string(costumes.size()) + (costumes.size() == 1 ? " costume, " : " costumes, ") + std::to_string(own) + " files for moves, effects and voice");
        std::lock_guard<std::mutex> lock(s_lock);
        s_characters.erase(std::remove_if(s_characters.begin(), s_characters.end(), [&](const Character &one) { return one.layer == layer && one.item == item; }), s_characters.end());
        s_characters.push_back(std::move(made));
        s_sources.erase(std::remove_if(s_sources.begin(), s_sources.end(), [&](const Source &one) { return one.layer == layer && one.item == item; }), s_sources.end());
        s_sources.push_back(std::move(source));
        ++s_revision;
        return true;
    }

    int next(int item)
    {
        std::lock_guard<std::mutex> lock(s_lock);
        int found = 0;
        for (const Character &one : s_characters)
            if (one.item > item && (!found || one.item < found))
                found = one.item;
        return found;
    }

    int lookAgain(size_t layer, const fs::path &folder, const fs::path &root, const Log &log)
    {
        std::vector<Source> known;
        {
            std::lock_guard<std::mutex> lock(s_lock);
            std::copy_if(s_sources.begin(), s_sources.end(), std::back_inserter(known), [&](const Source &one) { return one.layer == layer; });
        }
        int found = 0;
        std::error_code failed;
        for (const Source &one : known)
            if (fs::is_directory(one.folder, failed) && listOf(one.folder, false) != one.list && add(layer, one.item, one.fighter, one.folder, one.root, log, true))
                ++found;
        return found + loadFolder(layer, folder, root, log, true);
    }

    uint64_t savedStamp(int item)
    {
        fs::path folder;
        {
            std::lock_guard<std::mutex> lock(s_lock);
            const Character *const one = characterOf(item);
            for (const Source &source : s_sources)
                if (one && source.item == item && source.layer == one->layer)
                    folder = source.folder;
        }
        return folder.empty() ? 0 : listOf(folder, true);
    }

    int loadFolder(size_t layer, const fs::path &folder, const fs::path &root, const Log &log, bool again)
    {
        int loaded = 0;
        std::map<std::string, int> items;            // by the folder's name
        std::vector<std::pair<int, std::string>> partners;
        for (const fs::path &one : foldersWith(folder, "character.ini"))
        {
            if (again)
            {
                std::lock_guard<std::mutex> lock(s_lock);
                const auto known = std::find_if(s_sources.begin(), s_sources.end(), [&](const Source &source) { return source.layer == layer && source.folder == one; });
                if (known != s_sources.end())
                {
                    items[lower(utf8(one.filename()))] = known->item;
                    continue;
                }
            }
            const std::string where = utf8(one.filename()) + "/character.ini: ";
            std::string name = upper(utf8(one.filename()));
            int fighter = 0, health = 0, beast = 0;
            bool hidden = false;
            std::string partner;
            for (const auto &[key, value] : readIni(one / "character.ini"))
            {
                int of = 0;
                if (key == "name")
                    name = value;
                else if (key == "base")
                {
                    if ((fighter = ps2_game_br4_costumes::fighterCalled(value)) == 0)
                        log(where + "no fighter is called " + value);
                }
                else if (key == "health")
                    health = std::atoi(value.c_str());
                else if (key == "beast")
                    beast = std::atoi(value.c_str());
                else if (key == "partner")
                    partner = value;
                else if (key == "hidden")
                    hidden = std::atoi(value.c_str()) != 0;
                else if (!number(key, of))
                    log(where + "does not know " + key);
            }
            if (!fighter) // for a mod with code: slot.files
                continue;
            const int item = ps2_game_br4_menus::add(layer, PS2X_MENU_FIGHTERS, name.c_str(), "", nullptr, nullptr);
            if (!item || !ps2_game_br4_grid::setFighter(layer, item, fighter, -1))
            {
                log(where + "no room for another slot");
                continue;
            }
            ps2_game_br4_grid::setName(layer, item, name);
            ps2_game_br4_grid::setHealth(layer, item, std::max(health, 0), std::max(beast, 0));
            using Kind = ps2_game_br4_pictures::Kind;
            std::error_code failed;
            for (const auto &[picture, kind] : {std::pair{"small.png", Kind::Small}, {"big.png", Kind::Big}, {"name.png", Kind::Name}, {"bar.png", Kind::Bar}})
                if (fs::exists(one / picture, failed))
                    ps2_game_br4_grid::setPicture(layer, item, kind, one / picture);
            if (add(layer, item, fighter, one, root, log, again))
                ++loaded;
            if (hidden) // only as somebody's partner
                ps2_game_br4_menus::show(layer, PS2X_MENU_FIGHTERS, item, false);
            items[lower(utf8(one.filename()))] = item;
            if (!partner.empty())
                partners.emplace_back(item, partner);
        }
        for (const auto &[item, partner] : partners)
        {
            const auto own = items.find(lower(partner));
            const int fighter = own == items.end() ? ps2_game_br4_costumes::fighterCalled(partner) : 0;
            if (own == items.end() && !fighter)
                log("partner = " + partner + ": there is no such folder and no fighter called that");
            else
                setPartner(layer, item, own == items.end() ? 0 : own->second, fighter, 0);
        }
        return loaded;
    }

    void setPartner(size_t layer, int item, int partner, int fighter, int costume)
    {
        std::lock_guard<std::mutex> lock(s_lock);
        s_links.erase(std::remove_if(s_links.begin(), s_links.end(), [&](const Link &one) { return one.layer == layer && one.item == item; }), s_links.end());
        s_links.push_back({layer, item, partner, fighter, costume});
    }

    Partner partnerOf(int item)
    {
        std::lock_guard<std::mutex> lock(s_lock);
        const Link *found = nullptr;
        for (const Link &one : s_links)
            if (item && one.item == item && (!found || one.layer >= found->layer))
                found = &one;
        if (!found)
            return {};
        if (const Character *const one = characterOf(found->partner))
            return {one->item, one->fighter, one->costumes.empty() ? 0 : one->costumes.front()};
        return found->fighter ? Partner{0, found->fighter, ps2_game_br4_costumes::find(found->fighter, found->costume)} : Partner{};
    }

    void dropLayer(size_t layer)
    {
        std::lock_guard<std::mutex> lock(s_lock);
        s_links.erase(std::remove_if(s_links.begin(), s_links.end(), [&](const Link &one) { return one.layer == layer; }), s_links.end());
        s_characters.erase(std::remove_if(s_characters.begin(), s_characters.end(), [&](const Character &one) { return one.layer == layer; }), s_characters.end());
        s_sources.erase(std::remove_if(s_sources.begin(), s_sources.end(), [&](const Source &one) { return one.layer == layer; }), s_sources.end());
        ++s_revision;
    }

    void reset()
    {
        std::lock_guard<std::mutex> lock(s_lock);
        s_characters.clear();
        s_sources.clear();
        s_made.clear();
        s_links.clear();
        for (Side &side : s_sides)
            side = {};
        s_script = s_written = 0;
        ++s_revision;
    }

    void load(uint8_t *ram, uint32_t ramSize, const std::array<int, 4> &items, const std::array<int, 4> &fighters)
    {
        std::lock_guard<std::mutex> lock(s_lock);
        for (size_t side = 0; side < 4; ++side)
        {
            const Character *const one = characterOf(items[side]);
            Side now;
            if (one && one->fighter == fighters[side])
                now = {one->item, one->fighter, (stampOf(one->shared, s_revision) * 1099511628211ull + static_cast<uint64_t>(one->item)) | 1};
            if (side >= 2)
                s_folders[side] = now.item ? partnerFolder(now.stamp) : std::string();
            else if (now.stamp != s_sides[side].stamp && ramSize > kSession + kLoadedWho + 8) // so that the game loads them again
                std::memset(ram + kSession + kLoadedWho + side * 4, 0xFF, 4);
            s_sides[side] = now;
        }
    }

    void command(const uint8_t *, uint32_t, uint32_t script) { s_script = script; }

    void before(const uint8_t *ram, uint32_t ramSize, bool pack, const Call &call)
    {
        s_written = 0;
        std::lock_guard<std::mutex> lock(s_lock);
        if (std::none_of(std::begin(s_sides), std::end(s_sides), [](const Side &one) { return one.item != 0; }) || (call.a1 != 1 && call.a1 != 3))
            return;
        // Only what all costumes share: the costumes already have numbers of their own.
        int side = -1;
        const uint32_t from = call.ra;
        bool script = false;
        if (pack && from >= 0x130700 && from < 0x1309D4) // the loading of a fight: first one side, then the other
            side = (from >= 0x130788 && from < 0x130818) || from >= 0x13094C ? 1 : 0;
        else if (from >= 0x140FE8 && from < 0x141130) // builds the fighter of a side (s2), with its script
            side = static_cast<int>(word(ram, ramSize, call.s2 + 4) & 0xFFFF), script = true;
        else if (from >= 0x1412C8 && from < 0x141478) // builds a partner (s2 is 2 or 3), with its script
            side = static_cast<int>(call.s2), script = true;
        else if (from >= 0x12FD08 && from < 0x12FDE0) // the script of the computer's fighter (s0)
            side = static_cast<int>(word(ram, ramSize, call.s0 + 4)), script = true;
        else if (from >= 0x1F97F0 && from < 0x1FA060) // a script of a fighter asks
        {
            const uint32_t fighter = word(ram, ramSize, s_script + 0x14);
            if (fighter && word(ram, ramSize, fighter + 0x18) == call.a2)
                side = static_cast<int>(word(ram, ramSize, fighter + 4));
        }
        if (side < 0 || side > 3 || !s_sides[side].item || static_cast<uint32_t>(s_sides[side].fighter) != call.a2)
            return;
        const Character *const one = characterOf(s_sides[side].item);
        if (!one || (!script && call.a1 == 1 && call.a3 < 10) || (pack && call.a3 >= 30 && !one->voice))
            return;
        s_written = call.a0 & 0x1FFFFFFFu;
        s_writtenSide = side;
    }

    void after(uint8_t *ram, uint32_t ramSize)
    {
        const uint32_t at = s_written;
        s_written = 0;
        if (!at || at > ramSize - 64)
            return;
        std::string name(reinterpret_cast<const char *>(ram + at), strnlen(reinterpret_cast<const char *>(ram + at), 63));
        const size_t start = name.find("chr/");
        if (start != std::string::npos && name.size() >= start + 7)
            std::memcpy(ram + at + start + 4, s_folders[s_writtenSide].data(), 3);
    }

    std::shared_ptr<const Bytes> file(const std::string &name, const Read &read, const Log &log)
    {
        // fpack/chr/fan/1000.fpk
        // Or a script, chr/fan/0000.seq: the game wants it before the pack is open, and looks for it on the disc.
        const std::string path = lower(name);
        const bool script = extensionOf(path) == "seq";
        const std::string start = script ? "chr/" : "fpack/chr/";
        if (path.size() != start.size() + 12 || path.compare(0, start.size(), start) != 0)
            return nullptr;
        const std::string folder = path.substr(start.size(), 3), pack = upper(path.substr(start.size() + 4));
        Character character;
        uint64_t stamp = 0;
        {
            std::lock_guard<std::mutex> lock(s_lock);
            size_t side = 0;
            while (side < 4 && s_folders[side] != folder)
                ++side;
            const Character *const one = side < 4 ? characterOf(s_sides[side].item) : nullptr;
            if (!one)
                return nullptr;
            character = *one;
            stamp = s_sides[side].stamp;
            if (const auto made = s_made.find(path); made != s_made.end() && made->second.stamp == stamp)
                return made->second.contents;
        }
        const std::string base = folderOf(character.fighter);
        const Log say = [&](const std::string &line) { log(character.name + ": " + line); };
        Bytes original;
        assets::Archive archive;
        if (script)
        {
            Bytes contents;
            for (const Change &one : character.shared)
                if (one.kind == Change::File && one.target == lower(pack) && !contentsOf(one, contents))
                    say("could not read " + utf8(one.file));
            if (contents.empty() && read("FPACK/SEQ0000.FPK", original) && assets::readArchive(original, archive))
                for (const assets::PackedFile &one : archive)
                    if (lower(one.name) == "chr/" + base + "/" + lower(pack))
                        assets::unpack(one, contents);
            if (contents.empty())
                return nullptr;
            // Scripts have some names written out, "chr/nag/1000". Those of the costumes stay.
            const std::string own = "chr/" + base + "/";
            for (auto at = contents.begin(); (at = std::search(at, contents.end(), own.begin(), own.end())) != contents.end(); at += 4)
                if (contents.end() - at > 8 && (at[8] == '1' || at[8] == '2'))
                    std::copy(folder.begin(), folder.end(), at + 4);
            const auto made = std::make_shared<const Bytes>(std::move(contents));
            std::lock_guard<std::mutex> lock(s_lock);
            s_made[path] = {stamp, made};
            return made;
        }
        if (!read("FPACK/CHR/" + upper(base) + "/" + pack, original) || !assets::readArchive(original, archive))
        {
            say("could not read the game's " + base + "/" + pack);
            return nullptr;
        }
        const bool voice = pack[0] == '3';
        std::set<const Change *> used;
        apply(archive, base, character.shared, used, say);
        for (const Change &one : character.shared) // files that the fighter has none of
        {
            int of = 0;
            if (one.kind != Change::File || used.count(&one) || extensionOf(one.target) == "seq" || !number(one.target, of) || (of >= 3000) != voice)
                continue;
            if (Bytes contents; contentsOf(one, contents))
            {
                assets::PackedFile packed;
                packed.name = one.target;
                assets::pack(packed, contents);
                archive.push_back(std::move(packed));
            }
        }
        for (assets::PackedFile &one : archive)
            rename(one, voice ? base : folder); // the game finds a voice by its fighter's name
        const auto contents = std::make_shared<const Bytes>(assets::writeArchive(archive));
        std::lock_guard<std::mutex> lock(s_lock);
        s_made[path] = {stamp, contents};
        return contents;
    }
}
