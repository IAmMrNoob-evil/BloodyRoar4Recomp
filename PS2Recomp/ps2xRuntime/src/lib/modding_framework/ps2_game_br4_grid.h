#ifndef PS2_GAME_BR4_GRID_H
#define PS2_GAME_BR4_GRID_H

#include "ps2_game_br4_menus.h"
#include "ps2_game_br4_pictures.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Bloody Roar 4's character select grid, changed by mods. The portraits are the items of the menu
// PS2X_MENU_FIGHTERS, so adding, hiding, moving and choosing them goes through ps2_game_br4_menus like
// everything else; here is what only portraits have, and the code that puts them on the screen.
//
// The game numbers its 18 portraits and every lookup it does (costumes, big picture, sounds, the other
// player's costume) goes by that number. It keeps doing so: the cursor's number stays the one of the fighter
// shown, and which portrait of that fighter the cursor is on is remembered here.
namespace ps2_game_br4_grid
{
    // The game's portraits in its own order, by name; for the menu's items.
    std::vector<std::string> names();

    // Changes to the grid; layer is the mod's number. Of two mods' settings the later mod's counts.
    bool setFighter(size_t layer, int item, int fighter, int costume);
    bool setColor(size_t layer, int item, uint32_t color);
    // Its own small picture, big picture or name as a picture (an empty path takes that back), and its name as
    // text, which shows where there is no picture of one.
    bool setPicture(size_t layer, int item, ps2_game_br4_pictures::Kind kind, const std::filesystem::path &file);
    bool setName(size_t layer, int item, const std::string &name);
    // A costume (its id) of this portrait's own: triangle then goes through these only, and the other portraits of
    // the fighter leave them out.
    bool addCostume(size_t layer, int item, int costume);
    // How much health and beast gauge its fighter has; 0: as much as the game gives.
    bool setHealth(size_t layer, int item, int health, int beast);
    bool unlock(size_t layer, int fighter, int state);
    bool setColumns(size_t layer, int columns);
    void dropLayer(size_t layer);
    void reset();

    // The portrait under a player's cursor (-1: of the player choosing just now); 0 while there is none.
    int cursor(int player, int *fighter, int *costume);

    struct Cell
    {
        int item;       // in PS2X_MENU_FIGHTERS
        int slot;       // the game's number for its fighter (-1: no fighter, a button)
        int costume;    // to start with (-1: as it was)
        uint32_t color; // as the game has it: opacity, blue, green, red
        int x, y;       // centre
        int small = 0, big = 0, logo = 0; // its own pictures (ps2_game_br4_pictures; 0: the fighter's)
        std::string name = {};            // its own name, as text
        int bar = 0;                      // and as a picture for the fight
        std::vector<int> costumes = {};   // of its own, by id
        int health = 0, beast = 0;        // 0: the fighter's
    };
    struct Grid
    {
        std::vector<Cell> cells;
        int percent = 100; // size
        bool changed = false;
    };
    // The portraits as they show, with every mod's changes.
    Grid grid();
    // The pictures (ps2_game_br4_pictures) the screen needs: the small ones, the big ones and names, the costumes'.
    std::vector<int> pictures();

    // The portrait a side chose this fighter with, in the costume of that number; as in grid(). item 0: none.
    Cell chosen(int side, int fighter, int costume);
    // As if a side had chosen this portrait. Gives its fighter and the number of the costume it starts with; false: it has none.
    bool fighterIn(int item, int &fighter, int &costume);
    // The numbers of the costumes that a portrait can be chosen with, as triangle goes through them.
    std::vector<int> costumesIn(int item);
    bool choose(int side, int item, int &fighter, int &costume);
    // Those both sides chose since the grid opened last.
    std::vector<Cell> allChosen();

    // After the menus prepared the script that has the grid: prepares that too. False if this is another
    // script or not as expected.
    bool attach(uint8_t *ram, uint32_t ramSize, uint32_t base, uint32_t size);
    // Whether the instruction of ours at pc is one of the grid's; and running it (like ps2_game_br4_menus::run;
    // thread is the script thread's registers).
    bool isOurs(const uint8_t *ram, uint32_t ramSize, uint32_t pc);
    uint32_t run(uint8_t *ram, uint32_t ramSize, uint32_t pc, uint32_t thread, const ps2_game_br4_menus::Invoke &invoke);
    // Once per vblank.
    void newFrame();
}

#endif
