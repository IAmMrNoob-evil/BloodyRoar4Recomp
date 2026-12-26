#include "ps2_game_br4_stages.h"
#include "ps2_game_br4_files.h"
#include "ps2_game_br4_menus.h"
#include "ps2_game_br4_pictures.h"
#include "ps2_game_br4_script.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <map>
#include <mutex>
#include <random>
#include <set>

namespace fs = std::filesystem;
namespace assets = ps2_game_br4_assets;
namespace menus = ps2_game_br4_menus;

namespace ps2_game_br4_stages
{
    namespace
    {
        using namespace ps2_game_br4_changes;
        using namespace ps2_game_br4_script;

        struct Added
        {
            int item;
            size_t layer;
            int base;
        };
        struct Preview
        {
            size_t layer;
            int item, picture;
        };
        struct Made
        {
            uint64_t stamp;
            std::shared_ptr<const Bytes> contents;
        };
        // The game's picture of a stage in new colours, made again when those change.
        struct Tinted
        {
            std::vector<assets::Recolor> colors;
            int picture = 0;
        };

        // The session: the kind of fight, the stage, its place on stage select (12: RANDOM), the stage whose
        // files are loaded.
        constexpr uint32_t kSession = 0x003FEED0u, kMode = 0x10, kStage = 0x44, kPlace = 0xFA8, kLoadedStage = 0xFEC;

        // Stage select, entry 10 of character select's script.
        enum Role : uint8_t
        {
            kHighest, // the row STAGE: how far left and right go
            kOpen,    // puts the pictures in their places when the screen opens
            kMove,    // the same after left or right
            kShade,   // the chosen one bright, the others dark
            kRoles
        };
        struct Hook
        {
            uint32_t offset, bytes, expected;
        };
        constexpr uint32_t kScriptSize = 47776;
        constexpr std::array<Hook, kRoles> kHooks{{
            {0x889C, 12, op(0x23, 0x00)},
            {0x8B34, 8, op(0x1D, 0x11)},
            {0x9A00, 8, op(0x1D, 0x11)},
            {0xA86C, 8, op(0x1D, 0x11)},
        }};
        constexpr uint32_t kStubs = kRingEnd; // 0x40 bytes per role
        constexpr uint32_t kName = kStubs + kRoles * 0x40u, kNameRoom = 0x20u;
        static_assert(kName + kNameRoom <= kStageEnd);

        // Variables: the row's highest value, the chosen place, the pictures (RANDOM, then 1 to 11), the light over
        // the chosen one, the name beside STAGE.
        constexpr uint32_t kLast = 0x03, kChosen = 0x05, kFirst = 0x25, kLight = 0x31, kLabel = 0x37;
        constexpr uint32_t kFade = op(0x21, 0x00);
        constexpr int kRing = 12, kLeftOf = 6; // elements; how many of them are left of the chosen one
        constexpr int kMiddle = 320, kY = 160, kStep = 272, kFrames = 15;
        constexpr uint32_t kBright = 0xFFFFFFFFu, kDark = 0xC0A0A0A0u;
        constexpr uint32_t kRandomPicture = 59; // the next 11 are the stages'
        constexpr uint32_t kWidth = 256, kHeight = 183;
        constexpr size_t kLargeName = 18; // letters in the large font

        struct Screen
        {
            uint32_t base = 0;
            bool ours = false; // since it opened
            int item = 0;      // chosen
            int place = 0;     // of that in the list
            int middle = 0;    // the element there
        };
        struct Choice
        {
            int stage = 0;     // that the fight is on
            uint32_t mode = 0; // the kind of fight it was chosen for
        };

        std::recursive_mutex s_lock;
        std::vector<Added> s_added;
        Changes s_changes; // the owner is the stage's item
        std::vector<Preview> s_previews;
        std::map<int, Tinted> s_tinted; // by item
        std::map<int, Made> s_made;     // by the stage's number
        uint64_t s_revision = 0;
        Screen s_screen;
        Choice s_choice;
        int s_last = 0;             // the item chosen last, to open with
        uint32_t s_lastPlace = 0;   // and what the game has for it
        bool s_prepared = false;
        int s_inUse = 0;            // the stage in the fight
        uint64_t s_loaded = 0;

        const Added *addedAt(int item)
        {
            const auto found = std::find_if(s_added.begin(), s_added.end(), [item](const Added &one) { return one.item == item; });
            return found == s_added.end() ? nullptr : &*found;
        }

        bool isOwn(int item) { return item >= 1 && item <= kOwn; }
        bool isStage(int item) { return isOwn(item) || addedAt(item); }
        int baseOf(int item)
        {
            const Added *const added = addedAt(item);
            return added ? added->base : isOwn(item) ? item : 0;
        }

        bool change(Change made)
        {
            std::lock_guard<std::recursive_mutex> lock(s_lock);
            if (!isStage(made.owner) || !put(s_changes, std::move(made)))
                return false;
            ++s_revision;
            return true;
        }

        bool forPreview(const Change &one) { return one.kind == Change::Recolor && (one.target == "*" || one.target == "preview"); }

        std::string textureOf(int number)
        {
            char name[24];
            std::snprintf(name, sizeof name, "csel_stg%02d.png", number);
            return name;
        }

        int previewOf(int item)
        {
            const Preview *found = nullptr;
            for (const Preview &one : s_previews)
                if (one.item == item && (!found || one.layer >= found->layer))
                    found = &one;
            if (found)
                return found->picture;
            std::vector<assets::Recolor> colors;
            size_t layer = 0;
            for (const Change &one : s_changes)
                if (one.owner == item && forPreview(one))
                    colors.push_back(one.recolor), layer = one.layer;
            Tinted &tinted = s_tinted[item];
            if (colors != tinted.colors)
            {
                ps2_game_br4_pictures::drop(tinted.picture);
                tinted = {colors, colors.empty() ? 0 : ps2_game_br4_pictures::add(layer, ps2_game_br4_pictures::Kind::Stage, textureOf(baseOf(item)), colors)};
            }
            return tinted.picture;
        }

        // What changes when the files of a stage do; those that mods put in for the game's stage count too.
        uint64_t stampOfStage(const Changes &changes, int stage, int number)
        {
            char folder[16];
            std::snprintf(folder, sizeof folder, "stg/%03d", number);
            return (stampOf(changes, s_revision) * 1099511628211ull + static_cast<uint64_t>(stage)) ^ ps2_game_br4_files::stampOf(folder);
        }

        std::string fileOf(int number)
        {
            char name[40];
            std::snprintf(name, sizeof name, "FPACK/STG/%03d/0000.FPK", number);
            return name;
        }

        bool make(int number, const Changes &changes, const Read &read, const Log &log, std::set<const Change *> &used, assets::Archive &archive)
        {
            Bytes original;
            if (!read(fileOf(number), original) || !assets::readArchive(original, archive))
            {
                log("could not read the game's " + fileOf(number));
                return false;
            }
            apply(archive, "", changes, used, log);
            return true;
        }

        // The files beside a stage.ini: pictures by the texture's name, others by the name in the archive.
        void loadFiles(size_t layer, int stage, const fs::path &folder)
        {
            static const std::set<std::string> kKinds{"bsp", "dff", "txd", "anm", "par", "cfg", "wfp"};
            for (const fs::path &file : filesIn(folder))
            {
                const std::string name = utf8(file.filename());
                if (lower(name) == "preview.png")
                    setPreview(layer, stage, file);
                else if (isPicture(file))
                    setPicture(layer, stage, utf8(file.stem()), file);
                else if (kKinds.count(extensionOf(name)))
                    setFile(layer, stage, name, file);
            }
        }

        // The textures as they are now and the picture on stage select, for painting.
        void exportPictures(int stage, const fs::path &folder, const Read &read, const Log &log)
        {
            Changes changes;
            {
                std::lock_guard<std::recursive_mutex> lock(s_lock);
                changes = of(s_changes, stage);
            }
            assets::Archive archive;
            std::set<const Change *> used;
            if (!make(baseOf(stage), changes, read, log, used, archive))
                return;
            int written = exportTextures(archive, folder);
            const fs::path preview = folder / "preview.png";
            assets::Image image;
            std::error_code ec;
            if (!fs::exists(preview, ec) && ps2_game_br4_pictures::original(textureOf(baseOf(stage)), read, image))
            {
                image.pixels.resize(static_cast<size_t>(image.width) * std::min<int>(image.height, kHeight));
                image.height = std::min<int>(image.height, kHeight);
                written += assets::savePng(preview, image);
            }
            if (written > 0)
                log("wrote " + std::to_string(written) + " pictures to " + utf8(folder));
        }

        int32_t variable(const Memory &memory, uint32_t number)
        {
            return static_cast<int32_t>(memory.get(memory.get(memory.get(kCurrentContext)) + number * 4));
        }
        void setVariable(const Memory &memory, uint32_t number, int value)
        {
            memory.put(memory.get(memory.get(kCurrentContext)) + number * 4, static_cast<uint32_t>(value));
        }

        int round(int value, int count) { return (value % count + count) % count; }

        int placeOf(const std::vector<Stage> &list, int item)
        {
            for (size_t i = 0; i < list.size(); ++i)
                if (list[i].item == item)
                    return static_cast<int>(i);
            return -1;
        }

        uint32_t pictureOf(const Stage &stage)
        {
            const int own = ps2_game_br4_pictures::number(stage.preview);
            return own ? static_cast<uint32_t>(own) : kRandomPicture + static_cast<uint32_t>(stage.number);
        }

        // Any of the list but the one chosen before, as the game does it.
        int atRandom(const std::vector<Stage> &list, int before)
        {
            static std::mt19937 s_random{std::random_device{}()};
            std::vector<int> stages;
            for (const Stage &one : list)
                if (one.number)
                    stages.push_back(one.item);
            if (stages.size() > 1)
                stages.erase(std::remove(stages.begin(), stages.end(), before), stages.end());
            return stages.empty() ? 1 : stages[std::uniform_int_distribution<size_t>(0, stages.size() - 1)(s_random)];
        }

        // The fight is on this one now; what the game knows of it, and its name on the screen.
        void choose(const Memory &memory, Code &code, const std::vector<Stage> &list, const Stage &stage)
        {
            s_choice.stage = stage.number ? stage.item : atRandom(list, s_choice.stage);
            s_choice.mode = memory.get(kSession + kMode);
            s_last = stage.item;
            s_lastPlace = stage.number ? static_cast<uint32_t>(stage.number) : static_cast<uint32_t>(kRandom);
            memory.put(kSession + kStage, static_cast<uint32_t>(baseOf(s_choice.stage)));
            memory.put(kSession + kPlace, s_lastPlace);
            char own[16];
            std::snprintf(own, sizeof own, stage.number ? "STAGE %2d" : "RANDOM", stage.number);
            const std::string name = stage.name.empty() ? own : stage.name;
            memory.text(kName, name, kNameRoom);
            code({kFont, var(kLabel), name.size() > kLargeName ? 2u : 0u, kSetText, var(kLabel), kName - s_screen.base});
        }

        // The pictures in their places; step: which way they go (0: from anywhere).
        void arrange(Code &code, const std::vector<Stage> &list, int step)
        {
            const int count = static_cast<int>(list.size());
            for (int i = 0; i < kRing; ++i)
            {
                const int away = round(i - s_screen.middle + kLeftOf, kRing) - kLeftOf; // from the chosen one
                const uint32_t element = var(kFirst + static_cast<uint32_t>(i)), x = static_cast<uint32_t>(kMiddle + away * kStep);
                // One of them goes from one end to the other, out of sight, and is another stage's from there on.
                const bool turned = (step > 0 && away == kRing - kLeftOf - 1) || (step < 0 && away == -kLeftOf);
                if (step == 0 || turned)
                {
                    code({kUse, element, pictureOf(list[static_cast<size_t>(round(s_screen.place + away, count))])});
                    code({kPicture, element, 0, 0, kWidth, kHeight});
                }
                if (turned)
                    code({kPosition, element, x, kY});
                else
                    code({kMoveTo, element, x, kY, kFrames});
            }
            code({kParent, var(kLight), var(kFirst + static_cast<uint32_t>(s_screen.middle))});
        }
    }

    std::vector<std::string> names()
    {
        std::vector<std::string> out;
        for (int number = 1; number <= kOwn; ++number)
            out.push_back("STAGE " + std::to_string(number));
        out.emplace_back("RANDOM");
        return out;
    }

    int add(size_t layer, const std::string &name, int base)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        if (!isOwn(base))
            return 0;
        const int item = menus::add(layer, PS2X_MENU_STAGES, name.c_str(), nullptr, nullptr, nullptr);
        if (item)
            s_added.push_back({item, layer, base}), ++s_revision;
        return item;
    }

    bool setPicture(size_t layer, int stage, const std::string &texture, const fs::path &file)
    {
        return change({layer, stage, Change::Picture, texture, file});
    }

    bool setFile(size_t layer, int stage, const std::string &name, const fs::path &file)
    {
        return change({layer, stage, Change::File, name, file});
    }

    bool recolor(size_t layer, int stage, const std::string &texture, const assets::Recolor &how)
    {
        return change({layer, stage, Change::Recolor, texture, {}, how});
    }

    bool setPreview(size_t layer, int stage, const fs::path &file)
    {
        const int picture = ps2_game_br4_pictures::add(layer, ps2_game_br4_pictures::Kind::Stage, file);
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        if (!picture || (!isStage(stage) && stage != kRandom))
            return false;
        s_previews.push_back({layer, stage, picture});
        return true;
    }

    void dropLayer(size_t layer)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        const auto gone = [&](const auto &one) { return one.layer == layer; };
        s_added.erase(std::remove_if(s_added.begin(), s_added.end(), gone), s_added.end());
        s_previews.erase(std::remove_if(s_previews.begin(), s_previews.end(), gone), s_previews.end());
        s_changes.erase(std::remove_if(s_changes.begin(), s_changes.end(), [&](const Change &one) { return gone(one) || !isStage(one.owner); }), s_changes.end());
        s_tinted.clear(); // their pictures can be the layer's
        ++s_revision;
    }

    void reset()
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        s_added.clear();
        s_changes.clear();
        s_previews.clear();
        s_tinted.clear();
        s_made.clear();
        s_screen = {};
        s_choice = {};
        s_last = 0, s_lastPlace = 0;
        s_prepared = false;
        s_inUse = 0, s_loaded = 0;
        ++s_revision;
    }

    int loadFolder(size_t layer, const fs::path &folder, const Read &read, const Log &log)
    {
        int loaded = 0;
        for (const fs::path &one : foldersWith(folder, "stage.ini"))
        {
            const std::string where = utf8(one.filename()) + "/stage.ini: ";
            std::string name;
            int base = 0, changes = 0, before = -1;
            bool pictures = false, hidden = false;
            std::vector<std::pair<std::string, assets::Recolor>> recolors;
            for (const auto &[key, value] : readIni(one / "stage.ini"))
            {
                const int number = std::atoi(value.c_str());
                if (key == "name")
                    name = value;
                else if (key == "base")
                    base = number;
                else if (key == "change")
                    changes = number;
                else if (key == "before")
                    before = number;
                else if (key == "hide")
                    hidden = number != 0;
                else if (key == "export")
                    pictures = number != 0;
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
            if (!isOwn(changes ? changes : base))
            {
                log(where + "needs base (the stage it starts from) or change (the one it changes), 1 to " + std::to_string(kOwn));
                continue;
            }
            const int stage = changes ? changes : add(layer, name.empty() ? utf8(one.filename()) : name, base);
            if (!stage)
            {
                log(where + "there is no room for more stages");
                continue;
            }
            if (changes && !name.empty())
                menus::setText(layer, PS2X_MENU_STAGES, stage, name.c_str(), nullptr);
            if (hidden)
                menus::show(layer, PS2X_MENU_STAGES, stage, false);
            if (before >= 0 && !menus::place(layer, PS2X_MENU_STAGES, stage, before))
                log(where + "before needs the number of another stage, or 0 for the end");
            for (const auto &[texture, how] : recolors)
                recolor(layer, stage, texture, how);
            loadFiles(layer, stage, one);
            if (pictures)
            {
                exportPictures(stage, one, read, log);
                loadFiles(layer, stage, one);
            }
            ++loaded;
        }
        return loaded;
    }

    std::vector<Stage> shown()
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        const std::vector<std::string> game = names();
        std::vector<Stage> out;
        for (const menus::Shown &one : menus::shown(PS2X_MENU_STAGES))
        {
            Stage stage{one.item, baseOf(one.item), one.own < 0, menus::label(PS2X_MENU_STAGES, one.item), 0};
            if (stage.added && !stage.number)
                continue; // an item that no stage was made for
            if (!stage.added && stage.name == game[static_cast<size_t>(one.own)])
                stage.name.clear();
            stage.preview = previewOf(one.item);
            out.push_back(std::move(stage));
        }
        return out;
    }

    bool changed()
    {
        const std::vector<Stage> list = shown();
        if (list.size() != static_cast<size_t>(kOwn) + 1)
            return !list.empty(); // with every stage hidden the game's own list stays
        for (size_t i = 0; i < list.size(); ++i)
            if (list[i].item != static_cast<int>(i) + 1 || list[i].preview || !list[i].name.empty())
                return true;
        return false;
    }

    std::vector<int> previews()
    {
        std::vector<int> out;
        for (const Stage &one : shown())
            if (one.preview)
                out.push_back(one.preview);
        return out;
    }

    int numberOf(int stage)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        return baseOf(stage);
    }

    int current()
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        return s_inUse;
    }

    void choosing()
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        s_choice = {};
        s_screen.ours = false;
    }

    void prepare()
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        s_prepared = true;
    }

    void load(uint8_t *ram, uint32_t ramSize, int number)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        const Memory memory{ram, ramSize};
        const bool chosen = s_prepared; // or a fight that nobody chose for, like the one before the title
        s_prepared = false;
        if (!isOwn(number) || !memory.fits(kSession, kLoadedStage + 4))
            return;
        const Added *const added = addedAt(s_choice.stage);
        s_inUse = chosen && added && added->base == number && s_choice.mode == memory.get(kSession + kMode) ? added->item : number;
        // The game keeps the files while the number stays the same.
        const uint64_t now = stampOfStage(of(s_changes, s_inUse), s_inUse, number);
        if (now != s_loaded)
            memory.put(kSession + kLoadedStage, 0xFFFFFFFFu);
        s_loaded = now;
    }

    std::shared_ptr<const Bytes> file(const std::string &name, const Read &read, const Log &log)
    {
        // fpack/stg/007/0000.fpk
        const std::string path = upper(name);
        int number = path.size() == fileOf(1).size() ? std::atoi(path.c_str() + 10) : 0;
        if (!isOwn(number) || path != fileOf(number))
            return nullptr;
        Changes changes;
        std::string called = "stage " + std::to_string(number);
        uint64_t stamp = 0;
        {
            std::lock_guard<std::recursive_mutex> lock(s_lock);
            const Added *const added = addedAt(s_inUse);
            const int stage = added && added->base == number ? added->item : number;
            changes = of(s_changes, stage);
            changes.erase(std::remove_if(changes.begin(), changes.end(), [](const Change &one) { return one.target == "preview"; }), changes.end());
            if (changes.empty())
                return nullptr;
            if (stage != number)
                called = menus::label(PS2X_MENU_STAGES, stage);
            stamp = stampOfStage(changes, stage, number);
            if (const auto made = s_made.find(number); made != s_made.end() && made->second.stamp == stamp)
                return made->second.contents;
        }
        const Log say = [&](const std::string &line) { log(called + ": " + line); };
        assets::Archive archive;
        std::set<const Change *> used;
        if (!make(number, changes, read, say, used, archive))
            return nullptr;
        for (const Change &one : changes)
            if (!used.count(&one))
                say(std::string("the game's stage has no ") + (one.kind == Change::File ? "file" : "texture") + " called " + one.target);
        const auto contents = std::make_shared<const Bytes>(assets::writeArchive(archive));
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        s_made.clear(); // they are large: only the last one
        s_made[number] = {stamp, contents};
        return contents;
    }

    bool attach(uint8_t *ram, uint32_t ramSize, uint32_t base, uint32_t size)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        const Memory memory{ram, ramSize};
        base &= 0x1FFFFFFFu;
        if (size != kScriptSize || !memory.fits(base, size) || ramSize < menus::kArenaEnd)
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
            memory.put(base + hook.offset, op(kOurs, kStageOps, static_cast<uint8_t>(i)));
        }
        s_screen = {};
        s_screen.base = base;
        choosing();
        std::cerr << "[menus] stage select ready for mods" << std::endl;
        return true;
    }

    bool isOurs(const uint8_t *ram, uint32_t ramSize, uint32_t pc)
    {
        pc &= 0x1FFFFFFFu;
        return pc + 4 <= ramSize && ram[pc] == kOurs && ram[pc + 1] == kStageOps;
    }

    uint32_t run(uint8_t *ram, uint32_t ramSize, uint32_t pc)
    {
        std::lock_guard<std::recursive_mutex> lock(s_lock);
        const Memory memory{ram, ramSize};
        const Role role = static_cast<Role>((memory.get(pc) >> 16) & 0xFF);
        if (role >= kRoles || !s_screen.base)
            return 0;
        const uint32_t game = kStubs + role * 0x40u;
        const std::vector<Stage> list = shown();
        if (role == kOpen && !(s_screen.ours = changed()))
            s_choice = {};
        if (!s_screen.ours || list.empty())
            return game;
        const int count = static_cast<int>(list.size());
        Code code;
        if (role == kHighest)
            code({kSetVar, static_cast<uint32_t>(count - 1), var(kLast), kJump, kHooks[kHighest].offset + kHooks[kHighest].bytes});
        else if (role == kShade)
        {
            for (int i = 0; i < kRing; ++i)
                code({kFade, var(kFirst + static_cast<uint32_t>(i)), 0, 256, kFrames, i == s_screen.middle ? kBright : kDark});
            code({kReturn});
        }
        else
        {
            int place = std::clamp(variable(memory, kChosen), 0, count - 1), step = 0;
            const int before = role == kOpen ? -1 : placeOf(list, s_screen.item);
            if (role == kOpen)
            {
                // Where it was the last time, or else the stage that the game has.
                const uint32_t there = memory.get(kSession + kPlace);
                place = there == s_lastPlace ? placeOf(list, s_last) : -1;
                if (place < 0)
                    place = std::max(0, placeOf(list, static_cast<int>(there)));
                s_screen.middle = kLeftOf;
            }
            else if (before >= 0 && place != before)
                step = place == round(before + 1, count) ? 1 : place == round(before - 1, count) ? -1 : 0;
            s_screen.item = list[static_cast<size_t>(place)].item;
            s_screen.place = place;
            s_screen.middle = round(s_screen.middle + step, kRing);
            setVariable(memory, kChosen, place);
            arrange(code, list, step);
            choose(memory, code, list, list[static_cast<size_t>(place)]);
            code({kReturn});
        }
        const uint32_t at = emit(memory, code);
        return at ? at : game;
    }
}
