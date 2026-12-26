#ifndef PS2_GAME_BR4_MENUS_H
#define PS2_GAME_BR4_MENUS_H

#include "ps2x_mod_api.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

// Bloody Roar 4's menus, changed by mods. The menus are scripts (.seq): each has code that creates its
// rows, moves the cursor, draws the highlight and acts on the choice. When such a script is unpacked,
// patchScript puts an instruction of our own at each of those points. The game's script interpreter then
// calls run(), which answers with script code made on the spot from one list of items per menu.
//
// Every mod's changes are kept apart, as its own layer on that list, and merged when the code is made: added
// items all appear, a removed item stays away while any mod removes it, and of two new labels the later mod's
// shows. Taking a mod's layer out (dropLayer) leaves the others' as they were.
namespace ps2_game_br4_menus
{
    // The interpreter's handler table; group 0x24 is unused by the game and becomes ours.
    constexpr uint32_t kHandlerEntry = 0x00308460u + 0x24u * 4u;
    // Where that entry points: a padding instruction between two functions, which nothing else calls.
    constexpr uint32_t kHandler = 0x001F433Cu;
    // Unpacks a file: a0 to, a1 from, a2 packed size, a3 size.
    constexpr uint32_t kUnpack = 0x0010CDA0u;
    // Free memory (the first megabyte belongs to the PS2's kernel, which does not run here).
    constexpr uint32_t kArena = 0x000C0000u;
    constexpr uint32_t kArenaEnd = 0x00100000u;

    // Changes to a menu. layer is the mod's number, item what add or find returned. All are safe to call
    // from any thread; an open menu follows at its next frame.
    int add(size_t layer, int menu, const char *label, const char *help, ps2x_menu_fn fn, void *user);
    int find(int menu, const char *label);
    bool setText(size_t layer, int menu, int item, const char *label, const char *help);
    bool show(size_t layer, int menu, int item, bool visible);
    bool place(size_t layer, int menu, int item, int before);
    bool onSelect(size_t layer, int menu, int item, ps2x_menu_fn fn, void *user);
    // Submenus: the number of the one with that name, made if there is none; and an item that opens it.
    int create(const char *name, const char *title);
    bool link(size_t layer, int menu, int item, int submenu);
    void dropLayer(size_t layer);
    void reset();

    // For the character grid (ps2_game_br4_grid), whose portraits are the items of PS2X_MENU_FIGHTERS, and stage
    // select (ps2_game_br4_stages, PS2X_MENU_STAGES): what shows, in order (own: the place among the game's
    // items, -1 for an added one); whether an item exists; its label; and asking the mods about a choice.
    struct Shown
    {
        int item, own;
    };
    std::vector<Shown> shown(int menu);
    bool exists(int menu, int item);
    std::string label(int menu, int item);
    uint32_t revision(); // goes up with every change

    // The game's menus this knows (ps2_game_br4_menu_table.inc); the pause menu has a variant per kind of fight.
    size_t variants();
    int variantMenu(size_t variant);
    // The labels a variant shows, top to bottom, with every mod's changes.
    std::vector<std::string> labels(size_t variant);
    std::vector<std::string> submenuLabels(int submenu);

    // Runs a mod's function for a chosen item; returns its PS2X_MENU_* answer.
    using Invoke = std::function<int(size_t layer, ps2x_menu_fn fn, int menu, int item, void *user)>;
    int choose(int menu, int item, const Invoke &invoke);

    // After a file was unpacked to address: if it is one of the menu scripts, unchanged, prepares it.
    bool patchScript(uint8_t *ram, uint32_t ramSize, uint32_t address, uint32_t size);
    // Prepares one variant in a script at base; false if the script is not as expected. For patchScript and tests.
    bool attach(uint8_t *ram, uint32_t ramSize, uint32_t base, size_t variant);
    // The same for a help window, which shows the text for a number.
    void attachHelp(uint8_t *ram, uint32_t ramSize, uint32_t base, size_t window);
    // The game's routine that starts the mode chosen in the main menu when a player (a0) presses start or
    // cross. It does not wait for the menu's script, so mods are asked here.
    constexpr uint32_t kStart = 0x00140B10u;
    // Before that routine: true if a mod dealt with the choice, and the routine must not run.
    bool startStopped(uint8_t *ram, uint32_t ramSize, uint32_t player, const Invoke &invoke);
    // Once per vblank.
    void newFrame();
    // Our instruction at pc: returns where the script goes on.
    uint32_t run(uint8_t *ram, uint32_t ramSize, uint32_t pc, const Invoke &invoke);
}

#endif
