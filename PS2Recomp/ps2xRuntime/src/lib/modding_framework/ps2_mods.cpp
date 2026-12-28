#include "ps2_mods.h"
#include "ps2x_mod_api.h"
#include "ps2_runtime.h"
#include "runtime/ee_scheduler.h"
#include "runtime/ps2_input_script.h"
#include "runtime/ps2_log_capture.h"
#include "ps2_game_br4.h"
#include "../Kernel/Stubs/CD.h"
#include "ps2_game_br4_menus.h"
#include "ps2_game_br4_models.h"
#include "ps2_game_br4_grid.h"
#include "ps2_game_br4_characters.h"
#include "ps2_game_br4_costumes.h"
#include "ps2_game_br4_stages.h"
#include "ps2_game_br4_files.h"
#include "ps2_game_br4_fight.h"
#include "runtime/gs/gs_vulkan.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>
#include <atomic>
#include <mutex>
#include <thread>
#include <unordered_map>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shobjidl.h>
#else
#include <dlfcn.h>
#endif

namespace fs = std::filesystem;

namespace ps2_mods
{
    namespace
    {
        struct Mod
        {
            Info info;
            fs::path dll;
            void *handle = nullptr;
            ps2x_mod_shutdown_fn shutdown = nullptr;
            std::string dirUtf8;
            ps2x_mod_api api{};
            bool onlyFiles = false; // nothing but a folder "files": can be switched while the game runs
            std::atomic<bool> drawCrashed{false}; // set by the window's thread, taken back by the game's
        };

        struct Callback
        {
            ps2x_vblank_fn fn;
            void *user;
            size_t mod;
        };

        // Hooks on one game function. Built while mods start, then only read (game thread).
        struct Hook
        {
            struct Before
            {
                ps2x_before_fn fn;
                void *user;
                size_t mod;
            };
            struct After
            {
                ps2x_after_fn fn;
                void *user;
                size_t mod;
            };
            PS2Runtime::RecompiledFunction original = nullptr;
            uint8_t hud = 0; // HudRole: the runtime's own handling of the game's HUD on this function
            std::vector<Before> before;
            std::vector<After> after;
            uint64_t calls = 0;
            uint64_t lateReturns = 0;  // returns caught by the scheduler after an interruption
            uint64_t lostReturns = 0;  // interrupted calls given up on (their thread never came back)
        };

        // A hooked call that was interrupted: it returns when its thread resumes at returnAddress with
        // the stack pointer it was called with.
        struct Pending
        {
            uint32_t address;
            uint32_t returnAddress;
            uint32_t stack;
        };

        std::mutex s_lock; // the mod list and the enabled states
        std::atomic<bool> s_hotSwap{true};
        std::atomic<bool> s_switched{false}; // a mod was switched since the last fight was loaded
        void swapMods();
        std::atomic<bool> s_anyDrawCrashed{false}; // some mod's drawCrashed is set
        std::vector<std::unique_ptr<Mod>> s_mods;
        std::vector<Callback> s_vblank; // fixed once loading is done; read on the game thread only
        struct DrawCallback
        {
            ps2x_draw_fn fn;
            void *user;
            size_t mod;
        };
        std::vector<DrawCallback> s_draw; // fixed once loading is done; window thread
        std::vector<DrawCallback> s_menu;
        std::atomic<const DrawApi *> s_drawApi{nullptr};
        struct GsCallback
        {
            ps2x_gs_draw_fn fn;
            void *user;
            size_t mod;
        };
        std::vector<GsCallback> s_gsDraw; // fixed once loading is done; game thread
        struct MatchCallback
        {
            ps2x_match_fn fn;
            void *user;
            size_t mod;
        };
        std::vector<MatchCallback> s_matchState; // fixed once loading is done; game thread
        struct ScreenCallback
        {
            ps2x_screen_fn fn;
            void *user;
            size_t mod;
        };
        std::vector<ScreenCallback> s_screenChange; // fixed once loading is done; game thread
        ps2x_screen s_lastScreen{};                 // game thread
        int s_lastMatchState = PS2X_MATCH_NONE;    // game thread
        int s_lastMatchRound = 0;
        bool s_isBr4 = false;
        // While on_gs_draw callbacks run: A+D writes (value, register) for the picture being finished.
        std::vector<uint64_t> *t_gsPacket = nullptr;
        // The picture's top left in GS memory coordinates (the display's DBX, DBY).
        float s_gsOriginX = 0.0f, s_gsOriginY = 0.0f;
        std::string s_gameId;
        PS2Runtime *s_runtime = nullptr;
        std::unordered_map<uint32_t, Hook> s_hooks;
        std::vector<Pending> s_pending; // game thread only
        constexpr size_t kMaxPending = 256;
        bool s_loading = false;
        std::string s_cardDir;
        bool s_scanned = false;

        std::mutex s_logLock;
        std::deque<std::string> s_log;
        constexpr size_t kLogLines = 300;

        thread_local Mod *t_current = nullptr; // the mod whose code is running on this thread

        std::string utf8(const fs::path &path)
        {
            const auto text = path.u8string();
            return std::string(reinterpret_cast<const char *>(text.data()), text.size());
        }

        fs::path fromUtf8(const char *text);
        void addLog(const std::string &line);

        fs::path programDir()
        {
#if defined(_WIN32)
            wchar_t exe[MAX_PATH] = {};
            const DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH);
            return fs::path(std::wstring(exe, n)).parent_path();
#else
            return fs::current_path();
#endif
        }

        // The mods folder when the player has not chosen one.
        fs::path normalDir()
        {
            if (const char *dir = std::getenv("PS2X_MODS_DIR"); dir && *dir)
                return fs::path(dir);
            return programDir() / "mods";
        }

        std::string s_chosenDir;  // the player's choice, UTF-8; empty = the normal folder
        fs::path s_dir;           // the folder this run took its mods from; a new choice counts from the next start
        std::string s_dirProblem; // why that is not the folder it should be

        fs::path chosenOrNormalDir()
        {
            return s_chosenDir.empty() ? normalDir() : programDir() / fromUtf8(s_chosenDir.c_str()); // an absolute path stays as it is
        }

        bool makeDir(const fs::path &dir)
        {
            std::error_code ec;
            if (fs::is_directory(dir, ec))
                return true;
            fs::create_directories(dir, ec);
            if (!fs::is_directory(dir, ec))
                return false;
            addLog("[mods] made the folder " + utf8(dir));
            return true;
        }

        // At the start: the folder to use, made when it is not there. A chosen folder that cannot be made (its drive
        // is not plugged in, for example) is left for the normal one.
        fs::path startDir()
        {
            const fs::path wanted = chosenOrNormalDir(), normal = normalDir();
            s_dirProblem.clear();
            if (makeDir(wanted))
                return wanted;
            s_dirProblem = utf8(wanted) + " is not there and could not be made.";
            if (wanted != normal && makeDir(normal))
                s_dirProblem += " Using the normal folder this time.";
            addLog("[mods] " + s_dirProblem);
            return normal;
        }

        std::map<std::string, std::string> readIni(const fs::path &path)
        {
            std::map<std::string, std::string> values;
            std::ifstream in(path);
            std::string line;
            while (std::getline(in, line))
            {
                if (!line.empty() && line.back() == '\r')
                    line.pop_back();
                if (line.empty() || line[0] == '#' || line[0] == ';' || line[0] == '[')
                    continue;
                const size_t eq = line.find('=');
                if (eq == std::string::npos)
                    continue;
                auto trim = [](std::string text)
                {
                    const size_t a = text.find_first_not_of(" \t");
                    const size_t b = text.find_last_not_of(" \t");
                    return a == std::string::npos ? std::string() : text.substr(a, b - a + 1);
                };
                values[trim(line.substr(0, eq))] = trim(line.substr(eq + 1));
            }
            return values;
        }

        void addLog(const std::string &line)
        {
            std::cerr << line << std::endl;
            std::lock_guard<std::mutex> lock(s_logLock);
            s_log.push_back(line);
            while (s_log.size() > kLogLines)
                s_log.pop_front();
        }

        void apiLog(const char *text)
        {
            const std::string who = t_current ? t_current->info.name : std::string("mod");
            addLog("[" + who + "] " + (text ? text : ""));
        }

        fs::path fromUtf8(const char *text)
        {
            const std::string bytes(text);
            return fs::path(std::u8string(bytes.begin(), bytes.end()));
        }

        int apiRecordLog(const char *path)
        {
            return s_loading && t_current && path && *path && ps2_log_capture::toFile(fromUtf8(path)) ? 1 : 0;
        }

        int apiRecordInputs(const char *path)
        {
            return s_loading && t_current && path && *path && ps2_input_script::recordTo(fromUtf8(path)) ? 1 : 0;
        }

        size_t currentIndex();

        int apiMenuAdd(int menu, const char *label, const char *help, ps2x_menu_fn fn, void *user)
        {
            return t_current && s_isBr4 ? ps2_game_br4_menus::add(currentIndex(), menu, label, help, fn, user) : 0;
        }

        int apiMenuFind(int menu, const char *label)
        {
            return s_isBr4 ? ps2_game_br4_menus::find(menu, label) : 0;
        }

        int apiMenuSetText(int menu, int item, const char *label, const char *help)
        {
            return t_current && ps2_game_br4_menus::setText(currentIndex(), menu, item, label, help) ? 1 : 0;
        }

        int apiMenuShow(int menu, int item, int visible)
        {
            return t_current && ps2_game_br4_menus::show(currentIndex(), menu, item, visible != 0) ? 1 : 0;
        }

        int apiMenuPlace(int menu, int item, int before)
        {
            return t_current && ps2_game_br4_menus::place(currentIndex(), menu, item, before) ? 1 : 0;
        }

        int apiMenuOnSelect(int menu, int item, ps2x_menu_fn fn, void *user)
        {
            return t_current && ps2_game_br4_menus::onSelect(currentIndex(), menu, item, fn, user) ? 1 : 0;
        }

        int apiMenuCreate(const char *name, const char *title)
        {
            return t_current && s_isBr4 ? ps2_game_br4_menus::create(name, title) : 0;
        }

        int apiMenuLink(int menu, int item, int submenu)
        {
            return t_current && ps2_game_br4_menus::link(currentIndex(), menu, item, submenu) ? 1 : 0;
        }

        int apiGridSetFighter(int item, int fighter, int costume)
        {
            return t_current && s_isBr4 && ps2_game_br4_grid::setFighter(currentIndex(), item, fighter, costume) ? 1 : 0;
        }

        int apiGridSetColor(int item, uint32_t color)
        {
            return t_current && s_isBr4 && ps2_game_br4_grid::setColor(currentIndex(), item, color) ? 1 : 0;
        }

        fs::path inModFolder(const char *path);
        int apiGetFighter(int player, ps2x_fighter *fighter, uint32_t size);

        int apiGridSetPicture(int item, int which, const char *path)
        {
            return t_current && s_isBr4 && which >= PS2X_PICTURE_SMALL && which <= PS2X_PICTURE_BAR &&
                           ps2_game_br4_grid::setPicture(currentIndex(), item, static_cast<ps2_game_br4_pictures::Kind>(which), path ? inModFolder(path) : fs::path())
                       ? 1
                       : 0;
        }

        int apiGridSetName(int item, const char *name)
        {
            return t_current && s_isBr4 && ps2_game_br4_grid::setName(currentIndex(), item, name ? name : "") ? 1 : 0;
        }

        int apiGridAddCostume(int item, int costume)
        {
            return t_current && s_isBr4 && ps2_game_br4_grid::addCostume(currentIndex(), item, costume) ? 1 : 0;
        }

        int apiGridSetHealth(int item, int health, int beast)
        {
            return t_current && s_isBr4 && ps2_game_br4_grid::setHealth(currentIndex(), item, health, beast) ? 1 : 0;
        }

        int apiFighterSetHealth(int fighter, int health, int beast)
        {
            return t_current && s_isBr4 && ps2_game_br4_fight::setHealth(currentIndex(), fighter, health, beast) ? 1 : 0;
        }

        int apiFighterSet(int player, int which, int value)
        {
            ps2x_fighter fighter{};
            return t_current && s_isBr4 && apiGetFighter(player, &fighter, sizeof fighter) &&
                           ps2_game_br4_fight::set(s_runtime->memory().getRDRAM(), PS2_RAM_SIZE, fighter.address, which, value)
                       ? 1
                       : 0;
        }

        int apiGridUnlock(int fighter, int state)
        {
            return t_current && s_isBr4 && ps2_game_br4_grid::unlock(currentIndex(), fighter, state) ? 1 : 0;
        }

        int apiGridColumns(int columns)
        {
            return t_current && s_isBr4 && ps2_game_br4_grid::setColumns(currentIndex(), columns) ? 1 : 0;
        }

        int apiGridCursor(int player, int *fighter, int *costume)
        {
            return ps2_game_br4_grid::cursor(player, fighter, costume);
        }

        // A path a mod gave: from its own folder.
        fs::path inModFolder(const char *path) { return fromUtf8(t_current->dirUtf8.c_str()) / fromUtf8(path); }

        int apiSlotFiles(int item, const char *folder)
        {
            int fighter = 0, costume = 0;
            const auto say = [](const std::string &line) { addLog("[characters] " + line); };
            return t_current && s_isBr4 && folder && ps2_game_br4_grid::fighterIn(item, fighter, costume) &&
                           ps2_game_br4_characters::add(currentIndex(), item, fighter, inModFolder(folder), PS2Runtime::getIoPaths().cdRoot, say)
                       ? 1
                       : 0;
        }

        // The partners that slots bring along in this fight.
        struct InFight
        {
            int item = 0, fighter = 0, costume = 0; // the costume's number in this fight
        };
        InFight s_partners[2];
        bool s_partnersChosen = false, s_partnerFiles = false;
        void choosePartners();
        void dropPartnerFiles();

        int apiSlotInFight(int player)
        {
            if (!s_isBr4 || player < 0 || player > 3)
                return 0;
            return player < 2 ? ps2_game_br4_fight::slotOf(player) : s_partners[player - 2].item;
        }

        int apiSlotNext(int item, int *fighter, char *name, uint32_t size)
        {
            if (!s_isBr4)
                return 0;
            for (item = ps2_game_br4_characters::next(item); item; item = ps2_game_br4_characters::next(item))
            {
                int who = 0, costume = 0;
                if (!ps2_game_br4_grid::fighterIn(item, who, costume)) // hidden
                    continue;
                if (fighter)
                    *fighter = who;
                if (name && size)
                    std::snprintf(name, size, "%s", ps2_game_br4_menus::label(PS2X_MENU_FIGHTERS, item).c_str());
                return item;
            }
            return 0;
        }

        int apiCharactersLook(void)
        {
            if (!s_isBr4 || !t_current)
                return 0;
            int found = 0;
            for (size_t i = 0; i < s_mods.size(); ++i)
            {
                const Mod &mod = *s_mods[i];
                if (mod.info.loaded)
                    found += ps2_game_br4_characters::lookAgain(i, fromUtf8(mod.dirUtf8.c_str()) / "chr", PS2Runtime::getIoPaths().cdRoot,
                                                                [&](const std::string &line) { addLog("[" + mod.info.name + "] " + line); });
            }
            return found;
        }

        uint64_t apiSlotSaved(int item) { return s_isBr4 ? ps2_game_br4_characters::savedStamp(item) : 0; }

        int apiSlotCostume(int item, int index, char *name, uint32_t size)
        {
            if (name && size)
                *name = 0;
            int fighter = 0, costume = 0;
            if (!s_isBr4 || index < 0 || !ps2_game_br4_grid::fighterIn(item, fighter, costume))
                return -1;
            const std::vector<int> numbers = ps2_game_br4_grid::costumesIn(item);
            if (index >= static_cast<int>(numbers.size()))
                return -1;
            if (name && size)
                std::snprintf(name, size, "%s", ps2_game_br4_costumes::name(fighter, numbers[index]).c_str());
            return numbers[index];
        }

        int apiSlotChoose(int player, int item, int *fighter, int *costume)
        {
            int who = 0, number = 0;
            if (!s_isBr4 || !s_runtime || player < 0 || player > 1)
                return 0;
            // The numbers of the last fight's costumes go back now: later that would undo the new choice.
            ps2_game_br4_costumes::choosing(s_runtime->memory().getRDRAM(), PS2_RAM_SIZE);
            if (!ps2_game_br4_grid::choose(player, item, who, number))
                return 0;
            if (fighter)
                *fighter = who;
            if (costume)
                *costume = number;
            return 1;
        }

        int apiCostumeAdd(int fighter, const char *name, int base)
        {
            return t_current && s_isBr4 ? ps2_game_br4_costumes::add(currentIndex(), fighter, name ? name : t_current->info.name, base) : 0;
        }

        int apiCostumeFind(int fighter, int number)
        {
            return s_isBr4 ? ps2_game_br4_costumes::find(fighter, number) : 0;
        }

        int apiCostumePicture(int costume, const char *texture, const char *path)
        {
            return t_current && s_isBr4 && texture && path && ps2_game_br4_costumes::setPicture(currentIndex(), costume, texture, inModFolder(path)) ? 1 : 0;
        }

        int apiCostumeFile(int costume, const char *file, const char *path)
        {
            return t_current && s_isBr4 && file && path && ps2_game_br4_costumes::setFile(currentIndex(), costume, file, inModFolder(path)) ? 1 : 0;
        }

        int apiCostumeRecolor(int costume, const char *texture, int from, int to, int hue, int saturation, int brightness)
        {
            const ps2_game_br4_assets::Recolor how{hue, std::clamp(saturation, 0, 1000), std::clamp(brightness, 0, 1000), from, to};
            return t_current && s_isBr4 && ps2_game_br4_costumes::recolor(currentIndex(), costume, texture ? texture : "*", how) ? 1 : 0;
        }

        int apiCostumePortrait(int costume, const char *path)
        {
            return t_current && s_isBr4 && path && ps2_game_br4_costumes::setPortrait(currentIndex(), costume, inModFolder(path)) ? 1 : 0;
        }

        int apiCostumeCount(int fighter)
        {
            return s_isBr4 ? ps2_game_br4_costumes::count(fighter) : 0;
        }

        int apiStageAdd(const char *name, int base)
        {
            return t_current && s_isBr4 ? ps2_game_br4_stages::add(currentIndex(), name ? name : t_current->info.name, base) : 0;
        }

        int apiStagePicture(int stage, const char *texture, const char *path)
        {
            return t_current && s_isBr4 && texture && path && ps2_game_br4_stages::setPicture(currentIndex(), stage, texture, inModFolder(path)) ? 1 : 0;
        }

        int apiStageFile(int stage, const char *file, const char *path)
        {
            return t_current && s_isBr4 && file && path && ps2_game_br4_stages::setFile(currentIndex(), stage, file, inModFolder(path)) ? 1 : 0;
        }

        int apiStageRecolor(int stage, const char *texture, int from, int to, int hue, int saturation, int brightness)
        {
            const ps2_game_br4_assets::Recolor how{hue, saturation, brightness, from, to};
            return t_current && s_isBr4 && ps2_game_br4_stages::recolor(currentIndex(), stage, texture ? texture : "*", how) ? 1 : 0;
        }

        int apiStagePreview(int stage, const char *path)
        {
            return t_current && s_isBr4 && path && ps2_game_br4_stages::setPreview(currentIndex(), stage, inModFolder(path)) ? 1 : 0;
        }

        int apiStageNumber(int stage) { return s_isBr4 ? ps2_game_br4_stages::numberOf(stage) : 0; }
        int apiGameFile(const char *name, const char *path)
        {
            return t_current && s_isBr4 && name && path && ps2_game_br4_files::put(currentIndex(), name, inModFolder(path), PS2Runtime::getIoPaths().cdRoot) ? 1 : 0;
        }

        int apiStageCurrent() { return s_isBr4 ? ps2_game_br4_stages::current() : 0; }

        // One of the game's own files.
        bool readDiscFile(const std::string &name, std::vector<uint8_t> &out)
        {
            std::ifstream in(PS2Runtime::getIoPaths().cdRoot / name, std::ios::binary);
            out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
            return !out.empty();
        }

        // The same with the files that mods put in: what costumes, stages and pictures are made from.
        bool readGameFile(const std::string &name, std::vector<uint8_t> &out)
        {
            return ps2_game_br4_files::read(name, out, &readDiscFile, [](const std::string &line) { addLog("[files] " + line); });
        }

        const void *apiModelFile(const char *path, int bone, int what, uint32_t *size)
        {
            struct Made
            {
                std::filesystem::file_time_type time{};
                ps2_game_br4_models::Model model{};
            };
            static std::map<std::pair<std::string, int>, Made> all;
            if (!t_current || !s_isBr4 || !path || !size || bone < 0 || bone > 255)
                return nullptr;
            const std::filesystem::path file = inModFolder(path);
            const std::string name = file.string();
            std::error_code ec;
            const auto time = std::filesystem::last_write_time(file, ec);
            const auto [found, isNew] = all.try_emplace({name, bone});
            Made &made = found->second;
            if (isNew || made.time != time)
            {
                char tag[16];
                std::snprintf(tag, sizeof tag, "m%08x", static_cast<unsigned>(std::hash<std::string>{}(name)));
                std::string problem;
                made.time = time;
                if (!ps2_game_br4_models::make(file, bone, tag, &readDiscFile, made.model, problem))
                    addLog("[" + t_current->info.name + "] model " + path + ": " + problem);
                else
                    addLog("[" + t_current->info.name + "] model " + path + ": " + std::to_string(made.model.triangles) + " triangles, " +
                           std::to_string((made.model.shape.size() + made.model.textures.size()) / 1024) + " KB");
            }
            const auto &bytes = what == 1 ? made.model.textures : made.model.shape;
            *size = static_cast<uint32_t>(bytes.size());
            return bytes.empty() ? nullptr : bytes.data();
        }

        int apiOnVBlank(ps2x_vblank_fn fn, void *user)
        {
            if (!s_loading || !t_current || !fn)
                return 0;
            for (size_t i = 0; i < s_mods.size(); ++i)
                if (s_mods[i].get() == t_current)
                {
                    s_vblank.push_back({fn, user, i});
                    return 1;
                }
            return 0;
        }

        int apiGetMatch(ps2x_match *match, uint32_t size)
        {
            ps2x_match value{};
            value.winner = -1;
            const bool ok = s_isBr4 && s_runtime &&
                            ps2_game_br4::readMatch(s_runtime->memory().getRDRAM(), PS2_RAM_SIZE, value);
            if (match)
                std::memcpy(match, &value, std::min<size_t>(size, sizeof(value)));
            return ok ? 1 : 0;
        }

        int apiGetFighter(int player, ps2x_fighter *fighter, uint32_t size)
        {
            ps2x_fighter value{};
            const bool ok = s_isBr4 && s_runtime &&
                            ps2_game_br4::readFighter(s_runtime->memory().getRDRAM(), PS2_RAM_SIZE, player, value);
            if (fighter)
                std::memcpy(fighter, &value, std::min<size_t>(size, sizeof(value)));
            return ok ? 1 : 0;
        }

        size_t currentIndex()
        {
            for (size_t i = 0; i < s_mods.size(); ++i)
                if (s_mods[i].get() == t_current)
                    return i;
            return SIZE_MAX;
        }

        bool canHook(uint32_t address)
        {
            return s_loading && t_current && s_runtime && s_runtime->hasFunction(address);
        }

        int addDrawCallback(std::vector<DrawCallback> &list, ps2x_draw_fn fn, void *user)
        {
            if (!s_loading || !t_current || !fn)
                return 0;
            list.push_back({fn, user, currentIndex()});
            return 1;
        }
        int apiOnDraw(ps2x_draw_fn fn, void *user) { return addDrawCallback(s_draw, fn, user); }
        int apiOnMenu(ps2x_draw_fn fn, void *user) { return addDrawCallback(s_menu, fn, user); }

        // The draw functions do nothing outside a draw callback or without the menu's ImGui.
        thread_local bool t_drawing = false;
        const DrawApi *drawApi() { return t_drawing ? s_drawApi.load(std::memory_order_acquire) : nullptr; }
        void apiScreenSize(float *width, float *height)
        {
            float w = 0.0f, h = 0.0f;
            if (const DrawApi *d = drawApi())
                d->screenSize(&w, &h);
            if (width)
                *width = w;
            if (height)
                *height = h;
        }
        void apiDrawRect(float x, float y, float w, float h, uint32_t color, float thickness)
        {
            if (const DrawApi *d = drawApi())
                d->rect(x, y, w, h, color, thickness);
        }
        void apiDrawLine(float x1, float y1, float x2, float y2, uint32_t color, float thickness)
        {
            if (const DrawApi *d = drawApi())
                d->line(x1, y1, x2, y2, color, thickness);
        }
        void apiDrawText(float x, float y, uint32_t color, float size, const char *text)
        {
            if (const DrawApi *d = drawApi(); d && text)
                d->text(x, y, color, size, text);
        }
        int apiPanelBegin(const char *title, float x, float y)
        {
            const DrawApi *d = drawApi();
            return d && title ? d->panelBegin(title, x, y) : 0;
        }
        void apiPanelEnd()
        {
            if (const DrawApi *d = drawApi())
                d->panelEnd();
        }
        void apiUiText(const char *text)
        {
            if (const DrawApi *d = drawApi(); d && text)
                d->uiText(text);
        }
        int apiUiButton(const char *label)
        {
            const DrawApi *d = drawApi();
            return d && label ? d->uiButton(label) : 0;
        }
        int apiUiCheckbox(const char *label, int *value)
        {
            const DrawApi *d = drawApi();
            return d && label && value ? d->uiCheckbox(label, value) : 0;
        }
        int apiUiSliderInt(const char *label, int *value, int min, int max)
        {
            const DrawApi *d = drawApi();
            return d && label && value ? d->uiSliderInt(label, value, min, max) : 0;
        }
        int apiUiSliderFloat(const char *label, float *value, float min, float max)
        {
            const DrawApi *d = drawApi();
            return d && label && value ? d->uiSliderFloat(label, value, min, max) : 0;
        }
        int apiUiInputText(const char *label, char *buffer, uint32_t size)
        {
            const DrawApi *d = drawApi();
            return d && label && buffer && size > 0 ? d->uiInputText(label, buffer, size) : 0;
        }
        void apiUiSameLine()
        {
            if (const DrawApi *d = drawApi())
                d->uiSameLine();
        }

        int apiOnGsDraw(ps2x_gs_draw_fn fn, void *user)
        {
            if (!s_loading || !t_current || !fn)
                return 0;
            s_gsDraw.push_back({fn, user, currentIndex()});
            return 1;
        }

        int apiGetScreen(ps2x_screen *screen, uint32_t size)
        {
            ps2x_screen value{};
            const bool ok = s_isBr4 && s_runtime &&
                            ps2_game_br4::readScreen(s_runtime->memory().getRDRAM(), PS2_RAM_SIZE, value);
            if (screen)
                std::memcpy(screen, &value, std::min<size_t>(size, sizeof(value)));
            return ok ? 1 : 0;
        }

        uint8_t *guestRange(uint32_t address, uint32_t size)
        {
            if (!s_runtime)
                return nullptr;
            const uint32_t physical = address & 0x1FFFFFFFu;
            if (physical >= PS2_RAM_SIZE || size > PS2_RAM_SIZE - physical)
                return nullptr;
            return s_runtime->memory().getRDRAM() + physical;
        }

        int apiReadMemory(uint32_t address, void *buffer, uint32_t size)
        {
            uint8_t *source = guestRange(address, size);
            if (!source || (!buffer && size))
                return 0;
            std::memcpy(buffer, source, size);
            return 1;
        }

        int apiWriteMemory(uint32_t address, const void *buffer, uint32_t size)
        {
            uint8_t *target = guestRange(address, size);
            if (!target || (!buffer && size))
                return 0;
            std::memcpy(target, buffer, size);
            return 1;
        }

        int apiOnScreen(ps2x_screen_fn fn, void *user)
        {
            if (!s_loading || !t_current || !fn)
                return 0;
            s_screenChange.push_back({fn, user, currentIndex()});
            return 1;
        }

        int apiOnMatchState(ps2x_match_fn fn, void *user)
        {
            if (!s_loading || !t_current || !fn)
                return 0;
            s_matchState.push_back({fn, user, currentIndex()});
            return 1;
        }

        int apiUiMouse(ps2x_mouse *mouse)
        {
            if (!mouse)
                return 0;
            *mouse = {};
            const DrawApi *d = drawApi();
            return d ? d->mouse(mouse) : 0;
        }

        int apiUiDropdown(const char *label, int *value, const char *const *names, int count)
        {
            const DrawApi *d = drawApi();
            return d && label && value && names && count > 0 ? d->uiDropdown(label, value, names, count) : 0;
        }

        int apiUiTabs(const char *id, int *value, const char *const *names, int count)
        {
            const DrawApi *d = drawApi();
            return d && id && value && names && count > 0 ? d->uiTabs(id, value, names, count) : 0;
        }

        // Bloody Roar 4's fight HUD. Mods set where each piece goes; the runtime hooks the function that
        // animates and draws a UI context and the drawing calls it makes, and changes where (and whether)
        // the pieces' pictures and text are drawn. The game's own data is left alone, so its animations
        // carry on and nothing needs undoing.
        enum HudRole : uint8_t
        {
            kHudNone,
            kHudAnimateRole,
            kHudSpriteRole,
            kHudSpriteScaleRole,
            kHudTextRole,
            kUnpackRole, // not the HUD: a file was unpacked, maybe a menu script
            kStartRole,  // nor this: the main menu starts the chosen mode
            kPrepareRole, // nor these: a fight is set up, and its files are loaded
            kLoadRole,
            kHealthRole, // nor this: a fighter gets its health for a round
            kPackNameRole, // nor these: the name of a file is written
            kFileNameRole,
            kFileCommandRole,
            kMemoryRole, // nor this: the game takes its memory at the start
            kBuildRole,  // nor this: the fighters of a fight are built
        };

        struct HudSetting
        {
            std::atomic<float> dx{0.0f}, dy{0.0f}, scale{1.0f};
            std::atomic<bool> hidden{false};
            std::atomic<size_t> owner{SIZE_MAX}; // the mod that set it last
        };
        HudSetting s_hudSettings[PS2X_HUD_PARTS];
        std::atomic<bool> s_hudChanged{false}; // a piece was ever moved, scaled or hidden
        std::atomic<uint64_t> s_hudFrame{0};   // the vblank count
        std::atomic<uint32_t> s_hudRoot[PS2X_HUD_PARTS];
        std::atomic<uint64_t> s_hudSeen[PS2X_HUD_PARTS]; // vblank count + 1 when the piece was last drawn

        // Game thread: the context being drawn.
        constexpr uint32_t kHudMaxElements = 256;
        bool s_hudActive = false;
        uint32_t s_hudTable = 0, s_hudCount = 0;
        int8_t s_hudPartOf[kHudMaxElements];     // the piece each element belongs to, or -1
        uint8_t s_hudRootOf[kHudMaxElements];    // and the index of that piece's top element
        float s_hudSpriteScale = 1.0f;           // to apply once the picture being set up is reset

        uint32_t ramWord(const uint8_t *ram, uint32_t address)
        {
            uint32_t value;
            std::memcpy(&value, ram + (address & (PS2_RAM_SIZE - 1u)), sizeof(value));
            return value;
        }

        float ramFloat(const uint8_t *ram, uint32_t address)
        {
            float value;
            std::memcpy(&value, ram + (address & (PS2_RAM_SIZE - 1u)), sizeof(value));
            return value;
        }

        bool hudPartValid(int part)
        {
            return s_isBr4 && part >= 0 && part < PS2X_HUD_PARTS;
        }

        void hudReset(HudSetting &setting)
        {
            setting.dx.store(0.0f);
            setting.dy.store(0.0f);
            setting.scale.store(1.0f);
            setting.hidden.store(false);
            setting.owner.store(SIZE_MAX);
        }

        int apiHudMove(int part, float dx, float dy)
        {
            if (!hudPartValid(part) || !std::isfinite(dx) || !std::isfinite(dy))
                return 0;
            HudSetting &setting = s_hudSettings[part];
            setting.dx.store(std::clamp(dx, -4000.0f, 4000.0f), std::memory_order_relaxed);
            setting.dy.store(std::clamp(dy, -4000.0f, 4000.0f), std::memory_order_relaxed);
            setting.owner.store(currentIndex(), std::memory_order_relaxed);
            s_hudChanged.store(true, std::memory_order_release);
            return 1;
        }

        int apiHudShow(int part, int visible)
        {
            if (!hudPartValid(part))
                return 0;
            HudSetting &setting = s_hudSettings[part];
            setting.hidden.store(visible == 0, std::memory_order_relaxed);
            setting.owner.store(currentIndex(), std::memory_order_relaxed);
            s_hudChanged.store(true, std::memory_order_release);
            return 1;
        }

        int apiHudScale(int part, float scale)
        {
            if (!hudPartValid(part) || !std::isfinite(scale))
                return 0;
            HudSetting &setting = s_hudSettings[part];
            setting.scale.store(std::clamp(scale, 0.05f, 10.0f), std::memory_order_relaxed);
            setting.owner.store(currentIndex(), std::memory_order_relaxed);
            s_hudChanged.store(true, std::memory_order_release);
            return 1;
        }

        int apiHudPosition(int part, float *x, float *y)
        {
            if (!hudPartValid(part) || !s_runtime)
                return 0;
            // Drawn at this vblank or the one before.
            const uint64_t seen = s_hudSeen[part].load(std::memory_order_acquire);
            if (seen == 0 || seen + 1 < s_hudFrame.load(std::memory_order_relaxed))
                return 0;
            const uint8_t *ram = s_runtime->memory().getRDRAM();
            const uint32_t root = s_hudRoot[part].load(std::memory_order_relaxed);
            const HudSetting &setting = s_hudSettings[part];
            if (x)
                *x = ramFloat(ram, root + ps2_game_br4::kElementScreenX) + setting.dx.load(std::memory_order_relaxed);
            if (y)
                *y = ramFloat(ram, root + ps2_game_br4::kElementScreenY) + setting.dy.load(std::memory_order_relaxed);
            return 1;
        }

        // The game is about to draw the context at kHudContextPointer: note which HUD pieces it holds
        // and which element belongs to which.
        void hudBeginContext(const uint8_t *ram)
        {
            s_hudActive = false;
            const uint32_t context = ramWord(ram, ps2_game_br4::kHudContextPointer) & 0x1FFFFFFFu;
            ps2_game_br4::HudRoot roots[2];
            const int found = ps2_game_br4::hudRoots(ram, PS2_RAM_SIZE, context, roots);
            if (found == 0)
                return;
            const uint64_t frame = s_hudFrame.load(std::memory_order_relaxed);
            for (int i = 0; i < found; ++i)
            {
                s_hudRoot[roots[i].part].store(roots[i].element, std::memory_order_relaxed);
                s_hudSeen[roots[i].part].store(frame + 1, std::memory_order_release);
            }
            if (!s_hudChanged.load(std::memory_order_acquire))
                return;
            const uint32_t table = ramWord(ram, context + 8u) & 0x1FFFFFFFu;
            const uint32_t count = std::min<uint32_t>(ramWord(ram, context + 0xCu), kHudMaxElements);
            uint32_t rootIndex[2];
            for (int i = 0; i < found; ++i)
                rootIndex[i] = (roots[i].element - table) / ps2_game_br4::kElementSize;
            for (uint32_t i = 0; i < count; ++i)
            {
                if (roots[0].whole)
                {
                    s_hudPartOf[i] = static_cast<int8_t>(roots[0].part);
                    s_hudRootOf[i] = 0;
                    continue;
                }
                s_hudPartOf[i] = -1;
                uint32_t at = i;
                for (int depth = 0; depth < 16; ++depth)
                {
                    int root = -1;
                    for (int r = 0; r < found; ++r)
                        if (rootIndex[r] == at)
                            root = r;
                    if (root >= 0)
                    {
                        s_hudPartOf[i] = static_cast<int8_t>(roots[root].part);
                        s_hudRootOf[i] = static_cast<uint8_t>(at);
                        break;
                    }
                    const int32_t parent = static_cast<int32_t>(
                        ramWord(ram, table + at * ps2_game_br4::kElementSize + ps2_game_br4::kElementParent));
                    if (parent < 0 || static_cast<uint32_t>(parent) >= count)
                        break;
                    at = static_cast<uint32_t>(parent);
                }
            }
            s_hudTable = table;
            s_hudCount = count;
            s_hudActive = true;
        }

        // The HUD piece of the element the game is drawing ($s2 inside kHudAnimate), or -1.
        int hudPartDrawn(const R5900Context *ctx, uint32_t &index)
        {
            if (!s_hudActive)
                return -1;
            uint32_t element;
            std::memcpy(&element, &ctx->r[18], sizeof(element));
            element &= 0x1FFFFFFFu;
            if (element < s_hudTable)
                return -1;
            const uint32_t offset = element - s_hudTable;
            if (offset % ps2_game_br4::kElementSize != 0 || offset / ps2_game_br4::kElementSize >= s_hudCount)
                return -1;
            index = offset / ps2_game_br4::kElementSize;
            return s_hudPartOf[index];
        }

        // Moves a point of the piece: scaled around the piece's top element, then shifted.
        void hudPlace(const uint8_t *ram, const HudSetting &setting, uint32_t index, float &x, float &y)
        {
            const float scale = setting.scale.load(std::memory_order_relaxed);
            if (scale != 1.0f)
            {
                const uint32_t root = s_hudTable + s_hudRootOf[index] * ps2_game_br4::kElementSize;
                const float anchorX = ramFloat(ram, root + ps2_game_br4::kElementScreenX);
                const float anchorY = ramFloat(ram, root + ps2_game_br4::kElementScreenY);
                x = anchorX + (x - anchorX) * scale;
                y = anchorY + (y - anchorY) * scale;
            }
            x += setting.dx.load(std::memory_order_relaxed);
            y += setting.dy.load(std::memory_order_relaxed);
        }

        // Before a function with a HUD role; false to skip it.
        uint64_t apiGetReg(const ps2x_call *call, int reg);
        // Files being unpacked, by the caller's stack pointer: where to and how large. The game may switch
        // threads in the middle, so several can be under way.
        std::map<uint32_t, std::pair<uint32_t, uint32_t>> s_unpacking;
        std::map<uint32_t, ps2_game_br4_fight::Round> s_rounds; // the same for a fighter's health
        int menuInvoke(size_t mod, ps2x_menu_fn fn, int menu, int item, void *user);

        bool hudBefore(uint8_t role, const uint8_t *ram, R5900Context *ctx)
        {
            if (role == kHudAnimateRole)
            {
                hudBeginContext(ram);
                return true;
            }
            if (role == kPrepareRole)
            {
                swapMods();
                ps2_game_br4_stages::prepare();
                ps2_game_br4_fight::begin(ps2_game_br4_costumes::prepare(s_runtime->memory().getRDRAM(), PS2_RAM_SIZE));
                choosePartners();
                s_partnersChosen = true;
                return true;
            }
            if (role == kHealthRole)
            {
                const ps2x_call *const call = reinterpret_cast<const ps2x_call *>(ctx);
                s_rounds[static_cast<uint32_t>(apiGetReg(call, PS2X_REG_SP))] =
                    ps2_game_br4_fight::healthBefore(ram, PS2_RAM_SIZE, static_cast<uint32_t>(apiGetReg(call, 4)));
                return true;
            }
            if (role == kLoadRole)
            {
                swapMods();
                ps2_game_br4_fight::loading();
                const auto argument = [&](int reg) { return static_cast<int>(static_cast<uint32_t>(apiGetReg(reinterpret_cast<const ps2x_call *>(ctx), reg))); };
                ps2_game_br4_costumes::load(s_runtime->memory().getRDRAM(), PS2_RAM_SIZE, {argument(5), argument(7)}, {argument(6), argument(8)});
                if (!std::exchange(s_partnersChosen, false)) // a demo: nobody chose
                    s_partners[0] = s_partners[1] = {};
                dropPartnerFiles();
                ps2_game_br4_characters::load(s_runtime->memory().getRDRAM(), PS2_RAM_SIZE,
                                              {ps2_game_br4_fight::slotOf(0), ps2_game_br4_fight::slotOf(1), s_partners[0].item, s_partners[1].item},
                                              {argument(5), argument(7), s_partners[0].fighter, s_partners[1].fighter});
                ps2_game_br4_stages::load(s_runtime->memory().getRDRAM(), PS2_RAM_SIZE, argument(4));
                ps2_game_br4_files::updatePlaces(s_runtime->memory().getRDRAM(), PS2_RAM_SIZE, argument(4), &ps2_stubs::findCdFile);
                return true;
            }
            if (role == kFileCommandRole || role == kPackNameRole || role == kFileNameRole)
            {
                const auto reg = [&](int number) { return static_cast<uint32_t>(apiGetReg(reinterpret_cast<const ps2x_call *>(ctx), number)); };
                if (role == kFileCommandRole)
                    ps2_game_br4_characters::command(ram, PS2_RAM_SIZE, reg(4));
                else
                    ps2_game_br4_characters::before(ram, PS2_RAM_SIZE, role == kPackNameRole, {reg(4), reg(5), reg(6), reg(7), reg(8), reg(PS2X_REG_RA), reg(16), reg(18)});
                return true;
            }
            if (role == kStartRole)
                return !ps2_game_br4_menus::startStopped(s_runtime->memory().getRDRAM(), PS2_RAM_SIZE,
                                                         static_cast<uint32_t>(apiGetReg(reinterpret_cast<const ps2x_call *>(ctx), 4)), menuInvoke);
            if (role == kUnpackRole)
            {
                const ps2x_call *const call = reinterpret_cast<const ps2x_call *>(ctx);
                s_unpacking[static_cast<uint32_t>(apiGetReg(call, PS2X_REG_SP))] = {
                    static_cast<uint32_t>(apiGetReg(call, 4)), static_cast<uint32_t>(apiGetReg(call, 7))};
                return true;
            }
            if (role == kHudSpriteRole)
                s_hudSpriteScale = 1.0f;
            uint32_t index = 0;
            const int part = hudPartDrawn(ctx, index);
            if (part < 0)
                return true;
            const HudSetting &setting = s_hudSettings[part];
            const bool hidden = setting.hidden.load(std::memory_order_relaxed);
            const float scale = setting.scale.load(std::memory_order_relaxed);
            switch (role)
            {
            case kHudSpriteRole:
                if (hidden)
                {
                    ctx->f[12] = -4096.0f; // off screen: the game then skips drawing it
                    return true;
                }
                hudPlace(ram, setting, index, ctx->f[12], ctx->f[13]);
                s_hudSpriteScale = scale;
                return true;
            case kHudSpriteScaleRole:
                ctx->f[12] *= scale;
                ctx->f[13] *= scale;
                return true;
            case kHudTextRole:
                if (hidden)
                    return false;
                hudPlace(ram, setting, index, ctx->f[12], ctx->f[13]);
                ctx->f[15] *= scale;
                ctx->f[16] *= scale;
                return true;
            default:
                return true;
            }
        }

        // The partners that slots of character select bring along, as the game does it with Mana.
        constexpr uint32_t kBuildFighters = 0x00130D00u, kBuildPartner = 0x001412C8u, kThrowOut = 0x0010AB38u;
        int callGame(uint32_t address, const uint64_t *numbers, int numberCount, const float *floats, int floatCount, uint64_t *result, float *floatResult);

        void choosePartners()
        {
            for (int side = 0; side < 2; ++side)
            {
                const ps2_game_br4_characters::Partner one = ps2_game_br4_characters::partnerOf(ps2_game_br4_fight::slotOf(side));
                s_partners[side] = {};
                if (one.fighter)
                    s_partners[side] = {one.item, one.fighter, std::max(ps2_game_br4_costumes::wear(one.costume), 0)};
            }
        }

        // The game keeps the packed files of partners. The same name can stand for other files in the next fight.
        void dropPartnerFiles()
        {
            const uint64_t which[] = {0x30000000u, 0u};
            if (std::exchange(s_partnerFiles, s_partners[0].fighter || s_partners[1].fighter))
                callGame(kThrowOut, which, 2, nullptr, 0, nullptr, nullptr);
        }

        // About how much memory a fighter takes, in KB, and how much stays free with these. Measured; without enough the
        // game loads forever. (br4.h has the same for setPartner of its own.)
        int fighterSize(int fighter)
        {
            static constexpr int kSizes[] = {2704, 2419, 2063, 2379, 2704, 2571, 2054, 2704, 2265, 2259, 2101, 2234, 1850, 2425, 2626, 1897, 2704, 2482, 2674, 2250, 1255, 1163, 1163};
            return fighter >= 0 && fighter < 23 ? kSizes[fighter] : 2704;
        }
        int roomLeft(const uint8_t *ram, const std::vector<int> &fighters)
        {
            static constexpr int kStages[] = {3018, 1664, 2476, 1447, 2179, 2999, 3018, 1743, 1242, 1467, 1710, 603};
            const uint32_t stage = ramWord(ram, 0x3FEF14), first = ramWord(ram, 0x3EDEB8);
            uint32_t biggest = 0, at = first;
            for (int i = 0; i < 100000 && at >= 0x100000 && at < PS2_RAM_SIZE - 16 && (i == 0 || at != first); ++i, at = ramWord(ram, at))
                if (!ramWord(ram, at + 12))
                    biggest = std::max(biggest, ramWord(ram, at + 8));
            int left = static_cast<int>(biggest / 1024) - kStages[stage < 12 ? stage : 0] * 3 / 4 - 1290;
            for (const int fighter : fighters)
                left -= fighterSize(fighter) * 3 / 8;
            return left;
        }

        void buildPartners(uint8_t *ram)
        {
            constexpr uint32_t kList = 0x3FFE28; // the two fighters, then their partners
            std::vector<int> all;
            std::vector<uint32_t> sides;
            int partners = 0;
            for (uint32_t i = 0; i < 4; ++i)
                if (const uint32_t fighter = ramWord(ram, kList + 4 * i))
                    all.push_back(static_cast<int>(ramWord(ram, (fighter & PS2_RAM_MASK) + 0x18))), partners += i > 1;
            for (uint32_t side = 0; side < 2; ++side)
                if (s_partners[side].fighter && ramWord(ram, kList + 4 * side) && !ramWord(ram, kList + 8 + 4 * side))
                    sides.push_back(side), all.push_back(s_partners[side].fighter), ++partners;
            if (sides.empty())
                return;
            // One for each side or none at all: a fight should be fair.
            // Every different fighter has its own packed files, and the store for those is full after two.
            std::set<std::pair<int, int>> different;
            for (uint32_t side = 0; side < 2; ++side)
            {
                const int slot = ps2_game_br4_fight::slotOf(static_cast<int>(side));
                if (const uint32_t fighter = ramWord(ram, kList + 4 * side))
                    different.emplace(static_cast<int>(ramWord(ram, (fighter & PS2_RAM_MASK) + 0x18)), slot > 18 ? slot : 0);
                if (s_partners[side].fighter)
                    different.emplace(s_partners[side].fighter, s_partners[side].item > 18 ? s_partners[side].item : 0);
            }
            const int left = roomLeft(ram, all) - (different.size() > 2 ? 1750 : 750);
            const int needed = partners > 1 ? 100 + fighterSize(all.back()) * 3 / 10 : 100;
            if (left < needed)
            {
                addLog("[characters] no partners in this fight: about " + std::to_string(needed - left) + " KB more memory are needed (the mod more_memory gives the game more)");
                return;
            }
            for (const uint32_t side : sides)
            {
                const uint32_t fighter = ramWord(ram, kList + 4 * side) & PS2_RAM_MASK;
                const uint64_t arguments[] = {ramWord(ram, fighter + 0x30), static_cast<uint64_t>(s_partners[side].fighter), static_cast<uint64_t>(s_partners[side].costume), 0};
                uint64_t made = 0;
                if (!callGame(kBuildPartner, arguments, 4, nullptr, 0, &made, nullptr) || !made)
                    addLog("[characters] the partner of player " + std::to_string(side + 1) + " could not be built");
            }
        }

        int apiSlotPartner(int item, int partner, int fighter, int costume)
        {
            if (!s_isBr4 || !t_current || !ps2_game_br4_menus::exists(PS2X_MENU_FIGHTERS, item) || (partner && !ps2_game_br4_menus::exists(PS2X_MENU_FIGHTERS, partner)) ||
                (fighter && ps2_game_br4_costumes::count(fighter) == 0) || costume < 0)
                return 0;
            ps2_game_br4_characters::setPartner(currentIndex(), item, partner, fighter, costume);
            return 1;
        }

        // More memory than the console has. The game takes all of its memory once and makes two stores in it, one for the
        // graphics library and one for the rest. A store is a ring of pieces (next, last, size, in use). The memory from
        // 32 MB on becomes a free piece of each; what lies between counts as one that is always in use.
        constexpr uint32_t kMakeStores = 0x00102080u, kGraphicsStore = 0x003EDED0u, kGameStore = 0x003EDEB8u;
        int s_memory = static_cast<int>(PS2_CONSOLE_RAM_SIZE >> 20);

        int apiGameMemory(int megabytes)
        {
            if (megabytes == 0)
                return s_memory;
            if (!s_loading || !t_current || !s_isBr4 || megabytes < 0)
                return 0;
            s_memory = std::max(s_memory, std::clamp(megabytes, static_cast<int>(PS2_CONSOLE_RAM_SIZE >> 20), static_cast<int>(PS2_RAM_SIZE >> 20)));
            return s_memory;
        }

        void addMemory(uint8_t *ram)
        {
            const uint32_t extra = (static_cast<uint32_t>(s_memory) << 20) - PS2_CONSOLE_RAM_SIZE;
            if (!extra)
                return;
            const auto put = [&](uint32_t at, std::initializer_list<uint32_t> words)
            {
                for (const uint32_t word : words)
                    std::memcpy(ram + at, &word, 4), at += 4;
            };
            uint32_t from = PS2_CONSOLE_RAM_SIZE;
            for (const uint32_t store : {kGraphicsStore, kGameStore})
            {
                const uint32_t ring = store + 4, first = ramWord(ram, store), size = ramWord(ram, first + 8);
                if (first < 0x00100000u || first >= PS2_CONSOLE_RAM_SIZE || size < 0x1000u || ramWord(ram, first) != ring || ramWord(ram, first + 12))
                {
                    addLog("[mods] the game's memory is not as expected, so it gets no more");
                    return;
                }
                const uint32_t between = first + size - 32, part = extra / 2;
                put(first + 8, {size - 32});
                put(first, {between});
                // The game wants some addresses to be divisible by 64. If the next one is not, it frees and enlarges the piece
                // before it, and that may never be the one in between: so here the first address (16 further on) already is.
                const uint32_t start = from + 48;
                put(between, {start, first, 32, 1});
                put(start, {ring, between, part - 64, 0});
                put(ring + 4, {start}); // the last piece
                from += part;
            }
            addLog("[mods] the game has " + std::to_string(s_memory) + " MB of memory");
        }

        void hudAfter(uint8_t role, uint8_t *ram)
        {
            if (role == kHudAnimateRole)
            {
                s_hudActive = false;
            }
            else if (role == kPackNameRole || role == kFileNameRole)
            {
                ps2_game_br4_characters::after(ram, PS2_RAM_SIZE);
            }
            else if (role == kHudSpriteRole && s_hudSpriteScale != 1.0f)
            {
                // The set-up just reset the picture's size to 1; a later kHudSpriteScale call multiplies its own.
                const uint32_t sprite = ramWord(ram, ps2_game_br4::kHudSpriteState) & 0x1FFFFFFFu;
                if (sprite >= 0x00100000u && sprite <= PS2_RAM_SIZE - 0x80u)
                {
                    std::memcpy(ram + sprite + ps2_game_br4::kSpriteScaleX, &s_hudSpriteScale, sizeof(float));
                    std::memcpy(ram + sprite + ps2_game_br4::kSpriteScaleY, &s_hudSpriteScale, sizeof(float));
                }
                s_hudSpriteScale = 1.0f;
            }
        }

        // GS registers (A+D addresses) and drawing helpers for on_gs_draw.
        constexpr uint8_t kPrim = 0x00, kRgbaq = 0x01, kXyz2 = 0x05, kXyoffset1 = 0x18, kPrmodecont = 0x1A,
                          kScanmsk = 0x22, kScissor1 = 0x40, kAlpha1 = 0x42, kDthe = 0x45, kColclamp = 0x46,
                          kTest1 = 0x47, kPabe = 0x49, kFba1 = 0x4A, kFrame1 = 0x4C, kZbuf1 = 0x4E;

        void gsWrite(uint8_t reg, uint64_t value)
        {
            t_gsPacket->push_back(value);
            t_gsPacket->push_back(reg);
        }

        void gsColor(uint32_t color)
        {
            // PS2 alpha runs 0-128 (128 opaque); Q stays 1.0 for untextured drawing.
            const uint64_t a = ((color >> 24) * 128u + 127u) / 255u;
            const uint64_t rgba = (color & 0xFFFFFFu) | (a << 24);
            gsWrite(kRgbaq, rgba | (uint64_t{0x3F800000u} << 32));
        }

        void gsVertex(float x, float y)
        {
            auto fixed = [](float v, float origin)
            {
                const float clamped = std::clamp(v + origin, 0.0f, 4095.0f);
                return static_cast<uint64_t>(clamped * 16.0f + 0.5f) & 0xFFFFu; // 12.4 fixed point
            };
            gsWrite(kXyz2, fixed(x, s_gsOriginX) | (fixed(y, s_gsOriginY) << 16));
        }

        constexpr uint64_t kAbe = 1u << 6, kIip = 1u << 3;

        void apiGsRect(float x, float y, float w, float h, uint32_t color)
        {
            if (!t_gsPacket || w <= 0.0f || h <= 0.0f)
                return;
            gsWrite(kPrim, 6u | kAbe); // sprite
            gsColor(color);
            gsVertex(x, y);
            gsVertex(x + w, y + h);
        }

        void apiGsLine(float x1, float y1, float x2, float y2, uint32_t color)
        {
            if (!t_gsPacket)
                return;
            gsWrite(kPrim, 1u | kAbe); // line
            gsColor(color);
            gsVertex(x1, y1);
            gsVertex(x2, y2);
        }

        void apiGsTriangle(float x1, float y1, uint32_t c1, float x2, float y2, uint32_t c2, float x3, float y3, uint32_t c3)
        {
            if (!t_gsPacket)
                return;
            gsWrite(kPrim, 3u | kIip | kAbe); // gouraud-shaded triangle
            gsColor(c1);
            gsVertex(x1, y1);
            gsColor(c2);
            gsVertex(x2, y2);
            gsColor(c3);
            gsVertex(x3, y3);
        }

        int apiHookBefore(uint32_t address, ps2x_before_fn fn, void *user)
        {
            if (!fn || !canHook(address))
                return 0;
            s_hooks[address].before.push_back({fn, user, currentIndex()});
            return 1;
        }

        int apiHookAfter(uint32_t address, ps2x_after_fn fn, void *user)
        {
            if (!fn || !canHook(address))
                return 0;
            s_hooks[address].after.push_back({fn, user, currentIndex()});
            return 1;
        }

        // A ps2x_call is the game's CPU state; mods only reach it through these.
        R5900Context *context(const ps2x_call *call)
        {
            return reinterpret_cast<R5900Context *>(const_cast<ps2x_call *>(call));
        }

        uint64_t apiGetReg(const ps2x_call *call, int reg)
        {
            if (!call || reg <= 0 || reg >= 32)
                return 0;
            uint64_t value = 0;
            std::memcpy(&value, &context(call)->r[reg], sizeof(value));
            return value;
        }

        void apiSetReg(ps2x_call *call, int reg, uint64_t value)
        {
            if (!call || reg <= 0 || reg >= 32)
                return;
            std::memcpy(&context(call)->r[reg], &value, sizeof(value)); // the upper 64 bits stay
        }

        uint32_t apiCallAddress(const ps2x_call *call)
        {
            return call ? context(call)->pc : 0;
        }

        bool guardedDone(ps2x_call_done_fn fn, uint64_t result, void *user);
        void stopMod(size_t index, const std::string &why);

        int apiCallGame(uint32_t address, const uint64_t *args, int argCount, ps2x_call_done_fn done, void *user)
        {
            // The game thread only (vblank callbacks and hooks): the scheduler is not shared.
            if (s_loading || !t_current || !s_runtime || !s_runtime->hasFunction(address) ||
                argCount < 0 || argCount > 8 || (argCount > 0 && !args))
                return 0;
            EeScheduler &scheduler = s_runtime->eeScheduler();
            GuestInvocation invocation{};
            invocation.kind = GuestInvocationKind::HleCall;
            invocation.context.pc = address;
            ps2x_call *const call = reinterpret_cast<ps2x_call *>(&invocation.context);
            // The game's global pointer, as its main thread has it; sp 0 asks for the scheduler's call
            // stack, ra 0 marks the end of the call.
            const GuestThread *main = scheduler.thread(EeScheduler::kMainThreadId);
            const R5900Context *source = main ? &main->context : scheduler.currentContext();
            if (source)
                apiSetReg(call, 28, apiGetReg(reinterpret_cast<const ps2x_call *>(source), 28));
            for (int i = 0; i < argCount; ++i)
                apiSetReg(call, 4 + i, args[i]); // a0-a3 are 4-7, t0-t3 8-11
            const size_t mod = currentIndex();
            invocation.onComplete = [done, user, mod](const R5900Context &finished, R5900Context &)
            {
                if (!done || (mod < s_mods.size() && !s_mods[mod]->info.loaded))
                    return;
                const uint64_t result = apiGetReg(reinterpret_cast<const ps2x_call *>(&finished), PS2X_REG_V0);
                t_current = mod < s_mods.size() ? s_mods[mod].get() : nullptr;
                const bool ok = guardedDone(done, result, user);
                t_current = nullptr;
                if (!ok && mod < s_mods.size())
                    stopMod(mod, "crashed in a call_game callback");
            };
            scheduler.queueInvocation(std::move(invocation));
            return 1;
        }

        float apiGetFloat(const ps2x_call *call, int reg)
        {
            return call && reg >= 0 && reg < 32 ? context(call)->f[reg] : 0.0f;
        }

        void apiSetFloat(ps2x_call *call, int reg, float value)
        {
            if (call && reg >= 0 && reg < 32)
                context(call)->f[reg] = value;
        }

        // The thread the game's code runs on; 0 before its first vblank.
        std::atomic<std::thread::id> s_gameThread{};

        bool onGameThread()
        {
            return s_gameThread.load(std::memory_order_acquire) == std::this_thread::get_id();
        }

        constexpr uint32_t kCallStack = 0x4000u; // for each call_now inside another
        constexpr int kCallDepth = 4;
        int s_callDepth = 0;

        int callGame(uint32_t address, const uint64_t *numbers, int numberCount, const float *floats, int floatCount,
                     uint64_t *result, float *floatResult)
        {
            if (s_loading || !s_runtime || !onGameThread() || !s_runtime->hasFunction(address) ||
                numberCount < 0 || numberCount > 8 || (numberCount > 0 && !numbers) ||
                floatCount < 0 || floatCount > 8 || (floatCount > 0 && !floats) || s_callDepth >= kCallDepth)
                return 0;
            static uint32_t stackTop = 0;
            if (stackTop == 0u)
                stackTop = s_runtime->reserveAsyncCallbackStack(kCallStack * kCallDepth, 16u);
            const GuestThread *main = s_runtime->eeScheduler().thread(EeScheduler::kMainThreadId);
            if (stackTop == 0u || !main)
                return 0;
            // Everything as the main thread has it (gp, the constants of the vector unit), then the call.
            R5900Context ctx = main->context;
            ps2x_call *const call = reinterpret_cast<ps2x_call *>(&ctx);
            for (int i = 0; i < numberCount; ++i)
                apiSetReg(call, 4 + i, numbers[i]);
            for (int i = 0; i < floatCount; ++i)
                ctx.f[12 + i] = floats[i];
            apiSetReg(call, PS2X_REG_SP, stackTop - kCallStack * static_cast<uint32_t>(s_callDepth));
            apiSetReg(call, PS2X_REG_RA, 0);
            ctx.in_delay_slot = false;
            ctx.pc = address;

            Mod *const caller = t_current; // hooks on the way set it to their own mod
            ++s_callDepth;
            const char *problem = nullptr;
            const auto start = std::chrono::steady_clock::now();
            try
            {
                // A function comes back early at every checkpoint, with the PC where it goes on.
                for (uint32_t turn = 0; ctx.pc != 0u && !problem; ++turn)
                {
                    if (s_runtime->isStopRequested())
                        problem = "stopped with the game";
                    else if (!s_runtime->hasFunction(ctx.pc))
                        problem = "went to a place without code";
                    else if ((turn & 0xFFFu) == 0xFFFu && std::chrono::steady_clock::now() - start > std::chrono::seconds(1))
                        problem = "did not come to an end";
                    else
                    {
                        if (g_pendingReturns != 0u)
                            onResume(&ctx);
                        s_runtime->lookupFunction(ctx.pc)(s_runtime->memory().getRDRAM(), &ctx, s_runtime);
                    }
                }
            }
            catch (const EeDispatcherTransfer &)
            {
                problem = "waits for something, so it cannot be called like this";
            }
            --s_callDepth;
            t_current = caller;
            if (problem)
            {
                char text[128];
                std::snprintf(text, sizeof text, "the game's function 0x%08X %s", address, problem);
                if (t_current)
                    apiLog(text);
                else
                    addLog(std::string("[mods] ") + text);
                return 0;
            }
            if (result)
                *result = apiGetReg(call, PS2X_REG_V0);
            if (floatResult)
                *floatResult = ctx.f[0];
            return 1;
        }

        int apiCallNow(uint32_t address, const uint64_t *numbers, int numberCount, const float *floats, int floatCount,
                       uint64_t *result, float *floatResult)
        {
            return t_current ? callGame(address, numbers, numberCount, floats, floatCount, result, floatResult) : 0;
        }

        uint32_t apiModMemory(uint32_t size)
        {
            constexpr uint32_t kAll = 256u * 1024u;
            static uint32_t used = 0;
            const uint32_t rounded = (size + 15u) & ~15u;
            if (s_loading || !t_current || !s_runtime || !onGameThread() || size == 0u || size > kAll || used + rounded > kAll)
                return 0;
            const uint32_t top = s_runtime->reserveAsyncCallbackStack(rounded, 16u);
            if (top == 0u)
                return 0;
            used += rounded;
            const uint32_t base = top + 0x10u - rounded; // it answers with the first stack pointer, 16 below the end
            std::memset(s_runtime->memory().getRDRAM() + base, 0, rounded);
            return base;
        }

        // Builds the list from the folders on disk; keeps nothing loaded. Caller holds s_lock.
        void scanLocked()
        {
            s_scanned = true;
            s_mods.clear();
            const fs::path dir = s_dir = startDir();
            std::error_code ec;
            if (!fs::is_directory(dir, ec))
                return;
            const auto states = readIni(dir / "mods.ini");
            std::vector<fs::path> folders;
            for (const auto &entry : fs::directory_iterator(dir, ec))
                if (entry.is_directory(ec))
                    folders.push_back(entry.path());
            std::sort(folders.begin(), folders.end());
            for (const auto &folder : folders)
            {
                auto mod = std::make_unique<Mod>();
                mod->info.folder = utf8(folder.filename());
                const auto ini = readIni(folder / "mod.ini");
                auto get = [&](const char *key, const std::string &fallback)
                {
                    const auto it = ini.find(key);
                    return it == ini.end() || it->second.empty() ? fallback : it->second;
                };
                mod->info.name = get("name", mod->info.folder);
                mod->info.version = get("version", "");
                mod->info.author = get("author", "");
                mod->info.description = get("description", "");
                if (const auto it = states.find(mod->info.folder); it != states.end())
                    mod->info.enabled = it->second != "0";
                if (const std::string dll = get("dll", ""); !dll.empty())
                    mod->dll = folder / fs::u8path(dll);
                else
                    for (const auto &file : fs::directory_iterator(folder, ec))
                        if (file.is_regular_file(ec) && file.path().extension() == ".dll")
                        {
                            mod->dll = file.path();
                            break;
                        }
                mod->dirUtf8 = utf8(folder / ""); // ends in a separator
                mod->onlyFiles = mod->dll.empty() && fs::is_directory(folder / "files", ec) &&
                                 !fs::exists(folder / "costumes", ec) && !fs::exists(folder / "stages", ec) && !fs::exists(folder / "chr", ec);
                mod->info.status = mod->info.enabled ? "not started" : "switched off";
                s_mods.push_back(std::move(mod));
            }
        }

        // On the game's thread, before a fight is loaded: starts and stops the mods that were switched in the menu.
        void swapMods()
        {
            if (!s_hotSwap || !s_switched.exchange(false))
                return;
            std::lock_guard<std::mutex> lock(s_lock);
            for (size_t index = 0; index < s_mods.size(); ++index)
            {
                Mod &mod = *s_mods[index];
                if (!mod.onlyFiles || mod.info.enabled == mod.info.loaded)
                    continue;
                ps2_game_br4_files::dropLayer(index);
                int files = 0;
                if (mod.info.enabled)
                    files = ps2_game_br4_files::loadFolder(index, fromUtf8(mod.dirUtf8.c_str()) / "files", PS2Runtime::getIoPaths().cdRoot,
                                                           [&](const std::string &line) { addLog("[" + mod.info.name + "] " + line); });
                mod.info.loaded = files > 0;
                mod.info.status = files > 0 ? "running" : mod.info.enabled ? "no files of the game in its folder" : "switched off";
                addLog("[mods] " + mod.info.name + " switched " + (mod.info.enabled ? "on, " + std::to_string(files) + (files == 1 ? " file" : " files") : std::string("off")));
            }
        }

        void saveStatesLocked()
        {
            const fs::path &dir = s_dir;
            std::error_code ec;
            fs::create_directories(dir, ec);
            std::ofstream out(dir / "mods.ini", std::ios::trunc);
            out << "# 1 = load at start, 0 = switched off (changed from the F2 menu's Mods tab)\n";
            for (const auto &mod : s_mods)
                out << mod->info.folder << "=" << (mod->info.enabled ? 1 : 0) << "\n";
        }

#if defined(_WIN32)
        // A mod that crashes is stopped instead of taking the game with it where Windows lets us catch it.
        int guardedInit(ps2x_mod_init_fn init, const ps2x_mod_api *api, bool *crashed)
        {
            __try
            {
                return init(api);
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                *crashed = true;
                return 0;
            }
        }

        bool guardedCall(ps2x_vblank_fn fn, uint64_t tick, void *user)
        {
            __try
            {
                fn(tick, user);
                return true;
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                return false;
            }
        }

        int guardedMenu(ps2x_menu_fn fn, int menu, int item, void *user, bool *crashed)
        {
            __try
            {
                return fn(menu, item, user);
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                *crashed = true;
                return PS2X_MENU_DEFAULT;
            }
        }

        int guardedBefore(ps2x_before_fn fn, ps2x_call *call, void *user, bool *crashed)
        {
            __try
            {
                return fn(call, user);
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                *crashed = true;
                return PS2X_HOOK_CONTINUE;
            }
        }

        bool guardedAfter(ps2x_after_fn fn, ps2x_call *call, void *user)
        {
            __try
            {
                fn(call, user);
                return true;
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                return false;
            }
        }

        bool guardedGsDraw(ps2x_gs_draw_fn fn, const ps2x_gs_frame *frame, void *user)
        {
            __try
            {
                fn(frame, user);
                return true;
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                return false;
            }
        }

        bool guardedMatch(ps2x_match_fn fn, const ps2x_match *match, int previous, void *user)
        {
            __try
            {
                fn(match, previous, user);
                return true;
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                return false;
            }
        }

        bool guardedScreen(ps2x_screen_fn fn, const ps2x_screen *screen, int previous, void *user)
        {
            __try
            {
                fn(screen, previous, user);
                return true;
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                return false;
            }
        }

        bool guardedDraw(ps2x_draw_fn fn, void *user)
        {
            __try
            {
                fn(user);
                return true;
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                return false;
            }
        }

        bool guardedDone(ps2x_call_done_fn fn, uint64_t result, void *user)
        {
            __try
            {
                fn(result, user);
                return true;
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                return false;
            }
        }
#else
        bool guardedGsDraw(ps2x_gs_draw_fn fn, const ps2x_gs_frame *frame, void *user)
        {
            fn(frame, user);
            return true;
        }

        bool guardedMatch(ps2x_match_fn fn, const ps2x_match *match, int previous, void *user)
        {
            fn(match, previous, user);
            return true;
        }

        bool guardedScreen(ps2x_screen_fn fn, const ps2x_screen *screen, int previous, void *user)
        {
            fn(screen, previous, user);
            return true;
        }

        bool guardedDraw(ps2x_draw_fn fn, void *user)
        {
            fn(user);
            return true;
        }

        bool guardedDone(ps2x_call_done_fn fn, uint64_t result, void *user)
        {
            fn(result, user);
            return true;
        }

        int guardedMenu(ps2x_menu_fn fn, int menu, int item, void *user, bool *)
        {
            return fn(menu, item, user);
        }

        int guardedBefore(ps2x_before_fn fn, ps2x_call *call, void *user, bool *)
        {
            return fn(call, user);
        }

        bool guardedAfter(ps2x_after_fn fn, ps2x_call *call, void *user)
        {
            fn(call, user);
            return true;
        }

        int guardedInit(ps2x_mod_init_fn init, const ps2x_mod_api *api, bool *)
        {
            return init(api);
        }

        bool guardedCall(ps2x_vblank_fn fn, uint64_t tick, void *user)
        {
            fn(tick, user);
            return true;
        }
#endif

        void *openLibrary(const fs::path &path)
        {
#if defined(_WIN32)
            // The mod's own folder is searched for the DLLs it needs.
            return LoadLibraryExW(path.wstring().c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
#else
            return dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
#endif
        }

        void *symbol(void *handle, const char *name)
        {
#if defined(_WIN32)
            return reinterpret_cast<void *>(GetProcAddress(static_cast<HMODULE>(handle), name));
#else
            return dlsym(handle, name);
#endif
        }

        void closeLibrary(void *handle)
        {
#if defined(_WIN32)
            FreeLibrary(static_cast<HMODULE>(handle));
#else
            dlclose(handle);
#endif
        }
    }

    namespace
    {
        // Switches off everything a crashed mod registered. Game thread.
        void takeBack(size_t index)
        {
            for (auto &callback : s_vblank)
                if (callback.mod == index)
                    callback.fn = nullptr;
            for (auto &callback : s_matchState)
                if (callback.mod == index)
                    callback.fn = nullptr;
            for (auto &callback : s_screenChange)
                if (callback.mod == index)
                    callback.fn = nullptr;
            for (auto &setting : s_hudSettings)
                if (setting.owner.load() == index)
                    hudReset(setting);
            for (auto &[address, hook] : s_hooks)
            {
                for (auto &before : hook.before)
                    if (before.mod == index)
                        before.fn = nullptr;
                for (auto &after : hook.after)
                    if (after.mod == index)
                        after.fn = nullptr;
            }
            ps2_game_br4_menus::dropLayer(index);
            ps2_game_br4_grid::dropLayer(index);
            ps2_game_br4_costumes::dropLayer(index);
            ps2_game_br4_characters::dropLayer(index);
            ps2_game_br4_stages::dropLayer(index);
            ps2_game_br4_files::dropLayer(index);
            ps2_game_br4_pictures::dropLayer(index);
            ps2_game_br4_fight::dropLayer(index);
        }

        void stopMod(size_t index, const std::string &why)
        {
            takeBack(index);
            Mod *mod = s_mods[index].get();
            std::lock_guard<std::mutex> lock(s_lock); // the menu reads info
            mod->info.loaded = false;
            mod->info.status = "stopped: " + why;
            addLog("[mods] " + mod->info.name + " " + mod->info.status);
        }

        void runAfter(Hook &hook, uint32_t address, ps2x_call *call)
        {
            if (hook.hud == kUnpackRole)
            {
                const auto file = s_unpacking.find(static_cast<uint32_t>(apiGetReg(call, PS2X_REG_SP)));
                if (file != s_unpacking.end())
                {
                    if (ps2_game_br4_menus::patchScript(s_runtime->memory().getRDRAM(), PS2_RAM_SIZE, file->second.first, file->second.second))
                    {
                        ps2_game_br4_grid::attach(s_runtime->memory().getRDRAM(), PS2_RAM_SIZE, file->second.first, file->second.second);
                        ps2_game_br4_stages::attach(s_runtime->memory().getRDRAM(), PS2_RAM_SIZE, file->second.first, file->second.second);
                    }
                    ps2_game_br4_fight::attach(s_runtime->memory().getRDRAM(), PS2_RAM_SIZE, file->second.first, file->second.second);
                    s_unpacking.erase(file);
                }
            }
            if (hook.hud == kBuildRole)
                buildPartners(s_runtime->memory().getRDRAM());
            if (hook.hud == kMemoryRole)
                addMemory(s_runtime->memory().getRDRAM());
            if (hook.hud == kHealthRole)
            {
                const auto round = s_rounds.find(static_cast<uint32_t>(apiGetReg(call, PS2X_REG_SP)));
                if (round != s_rounds.end())
                {
                    ps2_game_br4_fight::healthAfter(s_runtime->memory().getRDRAM(), PS2_RAM_SIZE, round->second);
                    s_rounds.erase(round);
                }
            }
            for (auto it = hook.after.rbegin(); it != hook.after.rend(); ++it)
            {
                if (!it->fn)
                    continue;
                t_current = s_mods[it->mod].get();
                const bool ok = guardedAfter(it->fn, call, it->user);
                t_current = nullptr;
                if (!ok)
                {
                    char where[64];
                    std::snprintf(where, sizeof where, "crashed in its after-hook on 0x%08X", address);
                    stopMod(it->mod, where);
                }
            }
        }

        // Stands in for every hooked game function in the function table.
        int menuInvoke(size_t mod, ps2x_menu_fn fn, int menu, int item, void *user)
        {
            if (mod >= s_mods.size() || !s_mods[mod]->info.loaded)
                return PS2X_MENU_DEFAULT;
            bool crashed = false;
            t_current = s_mods[mod].get();
            const int answer = guardedMenu(fn, menu, item, user, &crashed);
            t_current = nullptr;
            if (crashed)
                stopMod(mod, "crashed in its menu function");
            return answer;
        }

        // The game's script interpreter reached an instruction of ours in a menu script.
        void menuInstruction(uint8_t *rdram, R5900Context *ctx, PS2Runtime *)
        {
            ps2x_call *const call = reinterpret_cast<ps2x_call *>(ctx);
            const uint32_t pc = static_cast<uint32_t>(apiGetReg(call, PS2X_REG_A2)), thread = static_cast<uint32_t>(apiGetReg(call, PS2X_REG_A1));
            const uint32_t next = ps2_game_br4_grid::isOurs(rdram, PS2_RAM_SIZE, pc)
                                      ? ps2_game_br4_grid::run(rdram, PS2_RAM_SIZE, pc, thread, menuInvoke)
                                  : ps2_game_br4_fight::isOurs(rdram, PS2_RAM_SIZE, pc)
                                      ? ps2_game_br4_fight::run(rdram, PS2_RAM_SIZE, pc)
                                  : ps2_game_br4_stages::isOurs(rdram, PS2_RAM_SIZE, pc)
                                      ? ps2_game_br4_stages::run(rdram, PS2_RAM_SIZE, pc)
                                      : ps2_game_br4_menus::run(rdram, PS2_RAM_SIZE, pc, menuInvoke);
            apiSetReg(call, PS2X_REG_V0, next);
            ctx->pc = static_cast<uint32_t>(apiGetReg(call, PS2X_REG_RA));
        }

        void hookedFunction(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
        {
            const uint32_t address = ctx->pc;
            const auto found = s_hooks.find(address);
            if (found == s_hooks.end())
            {
                // Only hooked addresses lead here, with the PC on the function's first instruction.
                std::cerr << "[mods] hook called for unhooked address 0x" << std::hex << address << std::dec << std::endl;
                return;
            }
            Hook &hook = found->second;
            ++hook.calls;
            ps2x_call *const call = reinterpret_cast<ps2x_call *>(ctx);
            if (hook.hud && !hudBefore(hook.hud, rdram, ctx))
            {
                ctx->pc = static_cast<uint32_t>(apiGetReg(call, PS2X_REG_RA));
                return;
            }
            for (const auto &before : hook.before)
            {
                if (!before.fn)
                    continue;
                bool crashed = false;
                t_current = s_mods[before.mod].get();
                const int what = guardedBefore(before.fn, call, before.user, &crashed);
                t_current = nullptr;
                if (crashed)
                {
                    char where[64];
                    std::snprintf(where, sizeof where, "crashed in its hook on 0x%08X", address);
                    stopMod(before.mod, where);
                    continue;
                }
                if (what == PS2X_HOOK_SKIP)
                {
                    // As if the function ran "jr $ra" straight away.
                    ctx->pc = static_cast<uint32_t>(apiGetReg(call, PS2X_REG_RA));
                    return;
                }
            }

            if (hook.after.empty() && hook.hud != kUnpackRole && hook.hud != kHealthRole && hook.hud != kMemoryRole && hook.hud != kBuildRole)
            {
                hook.original(rdram, ctx, runtime);
                if (hook.hud)
                    hudAfter(hook.hud, rdram);
                return;
            }
            const uint32_t returnAddress = static_cast<uint32_t>(apiGetReg(call, PS2X_REG_RA));
            const uint32_t stack = static_cast<uint32_t>(apiGetReg(call, PS2X_REG_SP));
            hook.original(rdram, ctx, runtime);
            if (hook.hud)
                hudAfter(hook.hud, rdram);
            if (runtime->isStopRequested())
                return;
            // A normal return leaves the PC on the return address (a host stub may leave it on its own
            // entry). Anything else means the game switched threads inside the function: the scheduler
            // finishes it later and onResume catches the return.
            if (ctx->pc != returnAddress && ctx->pc != address)
            {
                if (s_pending.size() >= kMaxPending)
                {
                    ++s_hooks[s_pending.front().address].lostReturns;
                    s_pending.erase(s_pending.begin());
                }
                s_pending.push_back({address, returnAddress, stack});
                g_pendingReturns = static_cast<uint32_t>(s_pending.size());
                return;
            }
            runAfter(hook, address, call);
        }

        void dropHooksOf(size_t index)
        {
            for (auto it = s_hooks.begin(); it != s_hooks.end();)
            {
                auto &hook = it->second;
                hook.before.erase(std::remove_if(hook.before.begin(), hook.before.end(),
                                                 [&](const Hook::Before &b) { return b.mod == index; }),
                                  hook.before.end());
                hook.after.erase(std::remove_if(hook.after.begin(), hook.after.end(),
                                                [&](const Hook::After &a) { return a.mod == index; }),
                                 hook.after.end());
                it = hook.before.empty() && hook.after.empty() && !hook.hud ? s_hooks.erase(it) : std::next(it);
            }
        }
    }

    std::shared_ptr<const std::vector<uint8_t>> discFile(const std::string &name)
    {
        if (!s_isBr4)
            return nullptr;
        const auto start = std::chrono::steady_clock::now();
        std::string what = "[costumes] ";
        const auto say = [&](const std::string &line) { addLog(what + line); };
        auto contents = ps2_game_br4_costumes::file(name, &readGameFile, say);
        if (!contents)
        {
            what = "[characters] ";
            contents = ps2_game_br4_characters::file(name, &readGameFile, say);
        }
        if (!contents)
        {
            what = "[stages] ";
            contents = ps2_game_br4_stages::file(name, &readGameFile, say);
        }
        if (!contents)
        {
            what = "[pictures] ";
            std::vector<int> pictures = ps2_game_br4_grid::pictures();
            const std::vector<int> stages = ps2_game_br4_stages::previews();
            pictures.insert(pictures.end(), stages.begin(), stages.end());
            contents = ps2_game_br4_pictures::file(name, pictures, &readGameFile, say);
            if (!contents)
                contents = ps2_game_br4_fight::file(name, &readGameFile, say);
        }
        if (!contents)
        {
            what = "[files] ";
            contents = ps2_game_br4_files::file(name, &readDiscFile, say);
        }
        const auto took = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
        if (contents && took > 5) // made just now
            addLog(what + "made " + name + " in " + std::to_string(took) + " ms, " + std::to_string(contents->size() / 1024) + " KB");
        return contents;
    }

    void loadAll(PS2Runtime &runtime, const std::string &gameId)
    {
        uint8_t *const ram = runtime.memory().getRDRAM();
        const uint32_t ramSize = PS2_RAM_SIZE;
        std::lock_guard<std::mutex> lock(s_lock);
        s_runtime = &runtime;
        s_gameId = gameId;
        s_isBr4 = ps2_game_br4::matches(gameId);
        scanLocked();
        if (s_mods.empty())
            return;
        s_cardDir = utf8(PS2Runtime::getIoPaths().mcRoot);
        s_loading = true;
        size_t running = 0;
        for (auto &modPtr : s_mods)
        {
            Mod &mod = *modPtr;
            if (!mod.info.enabled)
                continue;
            // What a mod brings without any code: its folders "costumes", "stages", "files" and "chr".
            // Its characters are there before its code runs, so that can find them and give them moves.
            const auto tell = [&](const std::string &line) { addLog("[" + mod.info.name + "] " + line); };
            const int characters = s_isBr4 ? ps2_game_br4_characters::loadFolder(static_cast<size_t>(&modPtr - &s_mods[0]), fromUtf8(mod.dirUtf8.c_str()) / "chr", PS2Runtime::getIoPaths().cdRoot, tell) : 0;
            const auto folders = [&]()
            {
                const std::string who = "[" + mod.info.name + "] ";
                const auto say = [&](const std::string &line) { addLog(who + line); };
                const size_t layer = static_cast<size_t>(&modPtr - &s_mods[0]);
                const fs::path folder = fromUtf8(mod.dirUtf8.c_str());
                const auto some = [&](int number, const char *what)
                {
                    if (number > 0)
                        say(std::to_string(number) + what + (number == 1 ? "" : "s"));
                    return number > 0;
                };
                const bool costumes = s_isBr4 && some(ps2_game_br4_costumes::loadFolder(layer, folder / "costumes", &readGameFile, say), " costume");
                const bool stages = s_isBr4 && some(ps2_game_br4_stages::loadFolder(layer, folder / "stages", &readGameFile, say), " stage");
                const bool files = s_isBr4 && some(ps2_game_br4_files::loadFolder(layer, folder / "files", PS2Runtime::getIoPaths().cdRoot, say), " file");
                return some(characters, " character") || costumes || stages || files;
            };
            if (mod.dll.empty() && folders())
            {
                mod.info.loaded = true;
                mod.info.status = "running";
                ++running;
                continue;
            }
            if (mod.dll.empty())
            {
                mod.info.status = "no .dll, costumes, stages, files or characters in its folder";
                addLog("[mods] " + mod.info.folder + ": " + mod.info.status);
                continue;
            }
            mod.handle = openLibrary(mod.dll);
            if (!mod.handle)
            {
#if defined(_WIN32)
                mod.info.status = "could not load " + utf8(mod.dll.filename()) + " (error " + std::to_string(GetLastError()) + ")";
#else
                mod.info.status = std::string("could not load: ") + dlerror();
#endif
                addLog("[mods] " + mod.info.folder + ": " + mod.info.status);
                continue;
            }
            const auto init = reinterpret_cast<ps2x_mod_init_fn>(symbol(mod.handle, "ps2x_mod_init"));
            if (!init)
            {
                mod.info.status = "its .dll has no ps2x_mod_init";
                addLog("[mods] " + mod.info.folder + ": " + mod.info.status);
                closeLibrary(mod.handle);
                mod.handle = nullptr;
                continue;
            }
            mod.shutdown = reinterpret_cast<ps2x_mod_shutdown_fn>(symbol(mod.handle, "ps2x_mod_shutdown"));
            mod.api.size = sizeof(ps2x_mod_api);
            mod.api.version = PS2X_MOD_API_VERSION;
            mod.api.game_id = s_gameId.c_str();
            mod.api.mod_dir = mod.dirUtf8.c_str();
            mod.api.log = &apiLog;
            mod.api.ram = ram;
            mod.api.ram_size = ramSize;
            mod.api.on_vblank = &apiOnVBlank;
            mod.api.hook_before = &apiHookBefore;
            mod.api.hook_after = &apiHookAfter;
            mod.api.get_reg = &apiGetReg;
            mod.api.set_reg = &apiSetReg;
            mod.api.call_address = &apiCallAddress;
            mod.api.call_game = &apiCallGame;
            mod.api.on_draw = &apiOnDraw;
            mod.api.on_menu = &apiOnMenu;
            mod.api.screen_size = &apiScreenSize;
            mod.api.draw_rect = &apiDrawRect;
            mod.api.draw_line = &apiDrawLine;
            mod.api.draw_text = &apiDrawText;
            mod.api.panel_begin = &apiPanelBegin;
            mod.api.panel_end = &apiPanelEnd;
            mod.api.ui_text = &apiUiText;
            mod.api.ui_button = &apiUiButton;
            mod.api.ui_checkbox = &apiUiCheckbox;
            mod.api.ui_slider_int = &apiUiSliderInt;
            mod.api.ui_slider_float = &apiUiSliderFloat;
            mod.api.ui_same_line = &apiUiSameLine;
            mod.api.on_gs_draw = &apiOnGsDraw;
            mod.api.gs_rect = &apiGsRect;
            mod.api.gs_line = &apiGsLine;
            mod.api.gs_triangle = &apiGsTriangle;
            mod.api.get_match = &apiGetMatch;
            mod.api.get_fighter = &apiGetFighter;
            mod.api.on_match_state = &apiOnMatchState;
            mod.api.hud_move = &apiHudMove;
            mod.api.hud_show = &apiHudShow;
            mod.api.hud_scale = &apiHudScale;
            mod.api.hud_position = &apiHudPosition;
            mod.api.ui_input_text = &apiUiInputText;
            mod.api.get_screen = &apiGetScreen;
            mod.api.on_screen = &apiOnScreen;
            mod.api.read_memory = &apiReadMemory;
            mod.api.write_memory = &apiWriteMemory;
            mod.api.record_log = &apiRecordLog;
            mod.api.record_inputs = &apiRecordInputs;
            mod.api.memory_card_dir = s_cardDir.c_str();
            mod.api.menu_add = &apiMenuAdd;
            mod.api.menu_find = &apiMenuFind;
            mod.api.menu_set_text = &apiMenuSetText;
            mod.api.menu_show = &apiMenuShow;
            mod.api.menu_place = &apiMenuPlace;
            mod.api.menu_on_select = &apiMenuOnSelect;
            mod.api.menu_create = &apiMenuCreate;
            mod.api.menu_link = &apiMenuLink;
            mod.api.grid_set_fighter = &apiGridSetFighter;
            mod.api.grid_set_color = &apiGridSetColor;
            mod.api.grid_unlock = &apiGridUnlock;
            mod.api.grid_columns = &apiGridColumns;
            mod.api.grid_cursor = &apiGridCursor;
            mod.api.costume_add = &apiCostumeAdd;
            mod.api.costume_find = &apiCostumeFind;
            mod.api.costume_picture = &apiCostumePicture;
            mod.api.costume_file = &apiCostumeFile;
            mod.api.costume_recolor = &apiCostumeRecolor;
            mod.api.costume_count = &apiCostumeCount;
            mod.api.grid_set_picture = &apiGridSetPicture;
            mod.api.grid_set_name = &apiGridSetName;
            mod.api.costume_portrait = &apiCostumePortrait;
            mod.api.grid_add_costume = &apiGridAddCostume;
            mod.api.grid_set_health = &apiGridSetHealth;
            mod.api.fighter_set_health = &apiFighterSetHealth;
            mod.api.fighter_set = &apiFighterSet;
            mod.api.stage_add = &apiStageAdd;
            mod.api.stage_picture = &apiStagePicture;
            mod.api.stage_file = &apiStageFile;
            mod.api.stage_recolor = &apiStageRecolor;
            mod.api.stage_preview = &apiStagePreview;
            mod.api.stage_number = &apiStageNumber;
            mod.api.stage_current = &apiStageCurrent;
            mod.api.game_file = &apiGameFile;
            mod.api.get_float = &apiGetFloat;
            mod.api.set_float = &apiSetFloat;
            mod.api.call_now = &apiCallNow;
            mod.api.mod_memory = &apiModMemory;
            mod.api.model_file = &apiModelFile;
            mod.api.slot_files = &apiSlotFiles;
            mod.api.slot_in_fight = &apiSlotInFight;
            mod.api.slot_choose = &apiSlotChoose;
            mod.api.game_memory = &apiGameMemory;
            mod.api.slot_partner = &apiSlotPartner;
            mod.api.slot_next = &apiSlotNext;
            mod.api.ui_mouse = &apiUiMouse;
            mod.api.slot_costume = &apiSlotCostume;
            mod.api.ui_dropdown = &apiUiDropdown;
            mod.api.ui_tabs = &apiUiTabs;
            mod.api.characters_look = &apiCharactersLook;
            mod.api.slot_saved = &apiSlotSaved;

            const size_t callbacksBefore = s_vblank.size();
            bool crashed = false;
            t_current = &mod;
            const int ok = guardedInit(init, &mod.api, &crashed);
            t_current = nullptr;
            if (!ok)
            {
                // Drop whatever it registered before it gave up.
                s_vblank.resize(callbacksBefore);
                const size_t index = static_cast<size_t>(&modPtr - &s_mods[0]);
                s_gsDraw.erase(std::remove_if(s_gsDraw.begin(), s_gsDraw.end(),
                                              [&](const GsCallback &c) { return c.mod == index; }),
                               s_gsDraw.end());
                s_matchState.erase(std::remove_if(s_matchState.begin(), s_matchState.end(),
                                                  [&](const MatchCallback &c) { return c.mod == index; }),
                                   s_matchState.end());
                s_screenChange.erase(std::remove_if(s_screenChange.begin(), s_screenChange.end(),
                                                    [&](const ScreenCallback &c) { return c.mod == index; }),
                                     s_screenChange.end());
                for (auto *list : {&s_draw, &s_menu})
                    list->erase(std::remove_if(list->begin(), list->end(),
                                               [&](const DrawCallback &c) { return c.mod == index; }),
                                list->end());
                dropHooksOf(static_cast<size_t>(&modPtr - &s_mods[0]));
                ps2_game_br4_menus::dropLayer(static_cast<size_t>(&modPtr - &s_mods[0]));
                ps2_game_br4_grid::dropLayer(static_cast<size_t>(&modPtr - &s_mods[0]));
                ps2_game_br4_costumes::dropLayer(static_cast<size_t>(&modPtr - &s_mods[0]));
                ps2_game_br4_characters::dropLayer(static_cast<size_t>(&modPtr - &s_mods[0]));
                ps2_game_br4_stages::dropLayer(static_cast<size_t>(&modPtr - &s_mods[0]));
                ps2_game_br4_files::dropLayer(static_cast<size_t>(&modPtr - &s_mods[0]));
                ps2_game_br4_pictures::dropLayer(static_cast<size_t>(&modPtr - &s_mods[0]));
                ps2_game_br4_fight::dropLayer(static_cast<size_t>(&modPtr - &s_mods[0]));
                mod.info.status = crashed ? "crashed while starting" : "chose not to start";
                addLog("[mods] " + mod.info.name + ": " + mod.info.status);
                if (!crashed)
                    closeLibrary(mod.handle); // a crashed one may have left threads behind: keep it mapped
                mod.handle = nullptr;
                mod.shutdown = nullptr;
                continue;
            }
            folders();
            mod.info.loaded = true;
            mod.info.status = "running";
            ++running;
            addLog("[mods] started " + mod.info.name + (mod.info.version.empty() ? "" : " " + mod.info.version));
        }
        s_loading = false;
        size_t modHooks = s_hooks.size();
        // A mod can also be switched on later.
        const bool later = std::any_of(s_mods.begin(), s_mods.end(), [](const auto &mod) { return mod->onlyFiles; });
        if (s_isBr4 && (running > 0 || later))
        {
            // So mods can move the fight HUD (hud_move and the rest).
            std::vector<std::pair<uint32_t, uint8_t>> roles = {
                {ps2_game_br4::kHudAnimate, kHudAnimateRole},
                {ps2_game_br4::kHudSprite, kHudSpriteRole},
                {ps2_game_br4::kHudSpriteScale, kHudSpriteScaleRole},
                {ps2_game_br4_menus::kUnpack, kUnpackRole},
                {ps2_game_br4_menus::kStart, kStartRole},
                {ps2_game_br4_costumes::kPrepare, kPrepareRole},
                {ps2_game_br4_costumes::kLoad, kLoadRole},
                {ps2_game_br4_fight::kHealth, kHealthRole},
                {ps2_game_br4_characters::kPackName, kPackNameRole},
                {ps2_game_br4_characters::kFileName, kFileNameRole},
                {ps2_game_br4_characters::kFileCommand, kFileCommandRole},
                {kMakeStores, kMemoryRole},
                {kBuildFighters, kBuildRole}};
            for (const uint32_t text : ps2_game_br4::kHudText)
                roles.push_back({text, kHudTextRole});
            for (const auto &[address, role] : roles)
                if (runtime.hasFunction(address))
                    s_hooks[address].hud = role;
        }
        // So mods can change the menus (menu_add and the rest).
        if (s_isBr4 && (running > 0 || later) && runtime.replaceFunction(ps2_game_br4_menus::kHandler, &menuInstruction))
            std::memcpy(ram + ps2_game_br4_menus::kHandlerEntry, &ps2_game_br4_menus::kHandler, sizeof(uint32_t));
        // Point the hooked functions' table entries at the hook runner.
        for (auto &[address, hook] : s_hooks)
        {
            hook.original = runtime.lookupFunction(address);
            runtime.replaceFunction(address, &hookedFunction);
        }
        addLog("[mods] " + std::to_string(running) + " of " + std::to_string(s_mods.size()) + " mods running" +
               (modHooks == 0 ? std::string() : ", " + std::to_string(modHooks) + " game functions hooked"));
    }

    uint32_t g_pendingReturns = 0;

    void onResume(R5900Context *ctx)
    {
        ps2x_call *const call = reinterpret_cast<ps2x_call *>(ctx);
        const uint32_t stack = static_cast<uint32_t>(apiGetReg(call, PS2X_REG_SP));
        // Newest first: a recursive call returns before the one that called it.
        for (size_t i = s_pending.size(); i-- > 0;)
        {
            const Pending pending = s_pending[i];
            if (pending.returnAddress != ctx->pc || pending.stack != stack)
                continue;
            s_pending.erase(s_pending.begin() + static_cast<std::ptrdiff_t>(i));
            g_pendingReturns = static_cast<uint32_t>(s_pending.size());
            const auto found = s_hooks.find(pending.address);
            if (found != s_hooks.end())
            {
                ++found->second.lateReturns;
                runAfter(found->second, pending.address, call);
            }
            return;
        }
    }

    namespace
    {
        // The shapes the mods drew at the last vblank, in GS coordinates, waiting for the renderer to end
        // the frame (buildFramePacket).
        std::mutex s_frameLock;
        std::vector<uint64_t> s_readyShapes;
    }

    void onFrameEnd()
    {
        if (s_gsDraw.empty() || !s_runtime)
            return;
        const GSRegisters &display = s_runtime->memory().gs();
        // The read circuit that is on: 2 if PMODE enables it, else 1.
        const bool second = (display.pmode & 2u) != 0u;
        const uint64_t dispfb = second ? display.dispfb2 : display.dispfb1;
        const uint64_t area = second ? display.display2 : display.display1;
        const uint32_t magh = static_cast<uint32_t>((area >> 23) & 0xFu);
        const uint32_t magv = static_cast<uint32_t>((area >> 27) & 0x3u);
        const uint32_t dw = static_cast<uint32_t>((area >> 32) & 0xFFFu);
        const uint32_t dh = static_cast<uint32_t>((area >> 44) & 0x7FFu);
        std::vector<uint64_t> shapes;
        if (((dispfb >> 9) & 0x3Fu) != 0u && dw != 0u && dh != 0u)
        {
            ps2x_gs_frame frame{};
            frame.width = (dw + 1u) / (magh + 1u);
            frame.height = (dh + 1u) / (magv + 1u);
            // Interlaced frame mode with field reading (SMODE2 INT and FFMD) shows a half-height buffer.
            if ((display.smode2 & 3u) == 3u)
                frame.height /= 2u;
            s_gsOriginX = static_cast<float>((dispfb >> 32) & 0x7FFu);
            s_gsOriginY = static_cast<float>((dispfb >> 43) & 0x7FFu);
            t_gsPacket = &shapes;
            for (const auto &callback : s_gsDraw)
            {
                Mod *mod = s_mods[callback.mod].get();
                if (!callback.fn || !mod->info.loaded)
                    continue;
                const size_t before = shapes.size();
                t_current = mod;
                const bool ok = guardedGsDraw(callback.fn, &frame, callback.user);
                t_current = nullptr;
                if (!ok)
                {
                    shapes.resize(before);
                    stopMod(callback.mod, "crashed while drawing into the picture");
                }
            }
            t_gsPacket = nullptr;
        }
        std::lock_guard<std::mutex> lock(s_frameLock);
        s_readyShapes.swap(shapes);
    }

    bool buildFramePacket(uint64_t pmode, uint64_t dispfb1, uint64_t dispfb2, std::vector<uint64_t> &packet)
    {
        std::vector<uint64_t> shapes;
        {
            std::lock_guard<std::mutex> lock(s_frameLock);
            if (s_readyShapes.empty())
                return false;
            shapes = s_readyShapes; // kept: a picture shown again gets them again
        }
        const uint64_t dispfb = (pmode & 2u) != 0u ? dispfb2 : dispfb1;
        const uint32_t fbp = static_cast<uint32_t>(dispfb & 0x1FFu);
        const uint32_t fbw = static_cast<uint32_t>((dispfb >> 9) & 0x3Fu);
        const uint32_t psm = static_cast<uint32_t>((dispfb >> 15) & 0x1Fu);
        if (fbw == 0u)
            return false;

        // Context 1 set up for plain blended shapes over the shown buffer, then put back as the game had it.
        static constexpr uint8_t kSaved[] = {kPrmodecont, kXyoffset1, kScissor1, kFrame1, kZbuf1, kTest1, kAlpha1,
                                             kPabe, kFba1, kDthe, kColclamp, kScanmsk, kPrim, kRgbaq};
        std::vector<uint64_t> writes;
        writes.reserve(shapes.size() + 64u);
        auto put = [&](uint8_t reg, uint64_t value)
        {
            writes.push_back(value);
            writes.push_back(reg);
        };
        put(kPrmodecont, 1u);
        put(kXyoffset1, 0u);
        put(kScissor1, (uint64_t{2047} << 16) | (uint64_t{2047} << 48));
        put(kFrame1, fbp | (uint64_t{fbw} << 16) | (uint64_t{psm} << 24));
        put(kZbuf1, uint64_t{1} << 32);            // depth writes off
        put(kTest1, (1u << 16) | (1u << 17));      // depth test on, always passes; alpha test off
        put(kAlpha1, (1u << 2) | (1u << 6));       // (source - dest) * source alpha + dest
        put(kPabe, 0u);
        put(kFba1, 0u);
        put(kDthe, 0u);
        put(kColclamp, 1u);
        put(kScanmsk, 0u);
        writes.insert(writes.end(), shapes.begin(), shapes.end());
        for (const uint8_t reg : kSaved)
            put(reg, ps2x_vk::lastRegister(reg));

        // GIF packets of A+D writes (PACKED, one register per loop), at most 32767 loops each.
        const size_t total = writes.size() / 2u;
        packet.clear();
        packet.reserve(writes.size() + 8u);
        for (size_t first = 0; first < total; first += 32767u)
        {
            const size_t count = std::min<size_t>(32767u, total - first);
            const bool last = first + count == total;
            packet.push_back(static_cast<uint64_t>(count) | (last ? (uint64_t{1} << 15) : 0u) | (uint64_t{1} << 60));
            packet.push_back(0xEu); // A+D
            packet.insert(packet.end(), writes.begin() + static_cast<std::ptrdiff_t>(first * 2u),
                          writes.begin() + static_cast<std::ptrdiff_t>((first + count) * 2u));
        }
        return true;
    }

    void setDrawApi(const DrawApi *api)
    {
        s_drawApi.store(api, std::memory_order_release);
    }

    namespace
    {
        void runDraw(const DrawCallback &callback)
        {
            Mod *mod = s_mods[callback.mod].get();
            if (!mod->info.loaded)
                return;
            const DrawApi *d = s_drawApi.load(std::memory_order_acquire);
            d->pushId(mod->info.folder.c_str());
            t_current = mod;
            t_drawing = true;
            const bool ok = guardedDraw(callback.fn, callback.user);
            t_drawing = false;
            t_current = nullptr;
            d->popId();
            if (!ok)
            {
                // ImGui may be left mid-window; the menu's frame recovers from that at its end.
                {
                    std::lock_guard<std::mutex> lock(s_lock);
                    mod->info.loaded = false;
                    mod->info.status = "stopped: crashed while drawing";
                    addLog("[mods] " + mod->info.name + " " + mod->info.status);
                }
                // The rest of it (hooks, menu items...) belongs to the game's thread: onVBlank takes it back.
                mod->drawCrashed.store(true, std::memory_order_relaxed);
                s_anyDrawCrashed.store(true, std::memory_order_release);
            }
        }
    }

    void drawOverlays()
    {
        if (!s_drawApi.load(std::memory_order_acquire))
            return;
        for (const auto &callback : s_draw)
            runDraw(callback);
    }

    bool hasMenu(const std::string &folder)
    {
        for (const auto &callback : s_menu)
            if (s_mods[callback.mod]->info.folder == folder && s_mods[callback.mod]->info.loaded)
                return true;
        return false;
    }

    void drawMenu(const std::string &folder)
    {
        if (!s_drawApi.load(std::memory_order_acquire))
            return;
        for (const auto &callback : s_menu)
            if (s_mods[callback.mod]->info.folder == folder)
                runDraw(callback);
    }

    void onVBlank(uint64_t tick)
    {
        s_gameThread.store(std::this_thread::get_id(), std::memory_order_release);
        s_hudFrame.store(tick, std::memory_order_relaxed);
        if (s_anyDrawCrashed.exchange(false, std::memory_order_acquire))
            for (size_t i = 0; i < s_mods.size(); ++i)
                if (s_mods[i]->drawCrashed.exchange(false, std::memory_order_relaxed))
                    takeBack(i);
        ps2_game_br4_menus::newFrame();
        ps2_game_br4_grid::newFrame();
        // s_vblank and s_mods' entries do not change once loading is done, so no lock here.
        if (!s_screenChange.empty())
        {
            ps2x_screen screen{};
            apiGetScreen(&screen, sizeof(screen));
            if (screen.screen != s_lastScreen.screen || screen.mode != s_lastScreen.mode ||
                screen.paused != s_lastScreen.paused)
            {
                const int previous = s_lastScreen.screen;
                s_lastScreen = screen;
                for (size_t i = 0; i < s_screenChange.size(); ++i)
                {
                    ScreenCallback &callback = s_screenChange[i];
                    if (!callback.fn)
                        continue;
                    t_current = s_mods[callback.mod].get();
                    const bool ok = guardedScreen(callback.fn, &screen, previous, callback.user);
                    t_current = nullptr;
                    if (!ok)
                        stopMod(callback.mod, "crashed in its screen callback");
                }
            }
        }
        if (!s_matchState.empty())
        {
            ps2x_match match{};
            apiGetMatch(&match, sizeof(match));
            const int round = match.state == PS2X_MATCH_NONE ? 0 : match.round;
            if (match.state != s_lastMatchState || round != s_lastMatchRound)
            {
                const int previous = s_lastMatchState;
                s_lastMatchState = match.state;
                s_lastMatchRound = round;
                for (size_t i = 0; i < s_matchState.size(); ++i)
                {
                    MatchCallback &callback = s_matchState[i];
                    if (!callback.fn)
                        continue;
                    t_current = s_mods[callback.mod].get();
                    const bool ok = guardedMatch(callback.fn, &match, previous, callback.user);
                    t_current = nullptr;
                    if (!ok)
                        stopMod(callback.mod, "crashed in its match callback");
                }
            }
        }
        for (size_t i = 0; i < s_vblank.size(); ++i)
        {
            Callback &callback = s_vblank[i];
            if (!callback.fn)
                continue;
            Mod *mod = s_mods[callback.mod].get();
            t_current = mod;
            const bool ok = guardedCall(callback.fn, tick, callback.user);
            t_current = nullptr;
            if (!ok)
                stopMod(callback.mod, "crashed at vblank " + std::to_string(tick));
        }
    }

    void shutdownAll()
    {
        for (auto &[address, hook] : s_hooks)
        {
            if (hook.lostReturns)
            {
                char line[160];
                std::snprintf(line, sizeof line, "[mods] 0x%08X: %llu calls, %llu never returned (after-hooks not run)",
                              address, static_cast<unsigned long long>(hook.calls),
                              static_cast<unsigned long long>(hook.lostReturns));
                addLog(line);
            }
            if (s_runtime && hook.original)
                s_runtime->replaceFunction(address, hook.original);
        }
        s_hooks.clear();
        s_unpacking.clear();
        ps2_game_br4_grid::reset();
        ps2_game_br4_menus::reset();
        s_gsDraw.clear();
        s_matchState.clear();
        s_screenChange.clear();
        s_lastScreen = ps2x_screen{};
        s_lastMatchState = PS2X_MATCH_NONE;
        s_lastMatchRound = 0;
        for (auto &setting : s_hudSettings)
            hudReset(setting);
        s_hudChanged.store(false);
        s_hudActive = false;
        for (auto &seen : s_hudSeen)
            seen.store(0);
        {
            std::lock_guard<std::mutex> frameLock(s_frameLock);
            s_readyShapes.clear();
        }
        s_pending.clear();
        g_pendingReturns = 0;
        std::lock_guard<std::mutex> lock(s_lock);
        s_vblank.clear();
        for (auto it = s_mods.rbegin(); it != s_mods.rend(); ++it)
        {
            Mod &mod = **it;
            if (mod.info.loaded && mod.shutdown)
            {
                t_current = &mod;
                mod.shutdown();
                t_current = nullptr;
            }
            mod.info.loaded = false;
        }
    }

    std::string folder()
    {
        std::lock_guard<std::mutex> lock(s_lock);
        if (!s_scanned)
            scanLocked();
        return utf8(s_dir);
    }

    std::string folderProblem()
    {
        std::lock_guard<std::mutex> lock(s_lock);
        return s_dirProblem;
    }

    std::string nextFolder()
    {
        std::lock_guard<std::mutex> lock(s_lock);
        return utf8(chosenOrNormalDir());
    }

    std::string chosenFolder()
    {
        std::lock_guard<std::mutex> lock(s_lock);
        return s_chosenDir;
    }

    void setChosenFolder(const std::string &folder)
    {
        std::lock_guard<std::mutex> lock(s_lock);
        s_chosenDir = folder;
    }

    bool chooseFolder(const std::string &folder)
    {
        std::lock_guard<std::mutex> lock(s_lock);
        const fs::path dir = fromUtf8(folder.c_str());
        std::error_code ec;
        if (folder.empty() || fs::equivalent(dir, normalDir(), ec))
        {
            s_chosenDir.clear();
            return true;
        }
        if (!dir.is_absolute() || !makeDir(dir))
            return false;
        s_chosenDir = utf8(dir);
        return true;
    }

    std::string askForFolder()
    {
        std::string answer;
#if defined(_WIN32)
        const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
        IFileOpenDialog *dialog = nullptr;
        if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog))))
        {
            FILEOPENDIALOGOPTIONS options = 0;
            dialog->GetOptions(&options);
            dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR);
            dialog->SetTitle(L"Choose the folder for your mods");
            IShellItem *item = nullptr;
            if (SUCCEEDED(SHCreateItemFromParsingName(fromUtf8(nextFolder().c_str()).c_str(), nullptr, IID_PPV_ARGS(&item))))
            {
                dialog->SetFolder(item);
                item->Release();
            }
            item = nullptr;
            if (SUCCEEDED(dialog->Show(GetActiveWindow())) && SUCCEEDED(dialog->GetResult(&item)))
            {
                PWSTR path = nullptr;
                if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)))
                {
                    answer = utf8(fs::path(path));
                    CoTaskMemFree(path);
                }
                item->Release();
            }
            dialog->Release();
        }
        if (SUCCEEDED(com))
            CoUninitialize();
#endif
        return answer;
    }

    std::vector<Info> list()
    {
        std::lock_guard<std::mutex> lock(s_lock);
        if (!s_scanned)
            scanLocked();
        std::vector<Info> out;
        out.reserve(s_mods.size());
        for (const auto &mod : s_mods)
            out.push_back(mod->info);
        return out;
    }

    void setEnabled(const std::string &folder, bool enabled)
    {
        std::lock_guard<std::mutex> lock(s_lock);
        if (!s_scanned)
            scanLocked();
        for (auto &mod : s_mods)
            if (mod->info.folder == folder)
            {
                mod->info.enabled = enabled;
                if (mod->onlyFiles && s_isBr4 && s_hotSwap)
                {
                    s_switched = true;
                    mod->info.status = enabled == mod->info.loaded ? (enabled ? "running" : "switched off")
                                       : enabled                  ? "starts with the next fight that is loaded"
                                                                  : "stops with the next fight that is loaded";
                }
                else if (!mod->info.loaded)
                    mod->info.status = enabled ? "starts at the next start" : "switched off";
            }
        saveStatesLocked();
    }

    bool hotSwap() { return s_hotSwap; }
    void setHotSwap(bool on) { s_hotSwap = on; }

    std::vector<std::string> logLines()
    {
        std::lock_guard<std::mutex> lock(s_logLock);
        return std::vector<std::string>(s_log.begin(), s_log.end());
    }
}
