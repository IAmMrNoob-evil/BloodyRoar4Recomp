/* Team battle: starts two modes that are still in Bloody Roar 4's code but that no menu starts: number 9 (two
 * players, teams) and 10 (one player, teams). It only gives the game the mode's number, the way the main menu does
 * for the others. Everything after that is the game's own, unfinished as it may be: nothing is fixed or added.
 * Build: drop this folder onto BuildMod.cmd. */
#include "br4.h"

/* Where the game keeps these. No object has them, so they are read and written with memory. */
constexpr uint32_t SessionFlags = 0x003FEED0; /* 1: the main menu starts nothing */
constexpr uint32_t SessionMode = 0x003FEEE0;
constexpr uint32_t SessionFade = 0x003FFE80;
constexpr uint32_t FirstSide = 0x003FEF74;
constexpr uint32_t GameState = 0x003EE764; /* 8: fights, with choosing fighters */
constexpr uint32_t PadPressed = 0x003EE150;
constexpr int Cross = 0x40;

constexpr uint32_t UpdateSide = 0x00140B10; /* every frame for both sides; in the main menu it starts the mode on cross */

static int modeToStart = 0; /* once */

void start()
{
    Menu teams = menus.main.addSubmenu("TEAM BATTLE");
    teams.add("2 PLAYERS", [] { modeToStart = 9; });
    teams.add("1 PLAYER", [] { modeToStart = 10; });

    hooks.before(UpdateSide, [](Call &call) {
        if (!modeToStart || (call.arg1 & 0xFFFFFFF) != FirstSide)
            return;
        memory.write<int>(SessionMode, modeToStart);
        memory.write<int>(GameState, 8);
        memory.write<int>(SessionFade, 0);
        memory.write<int>(SessionFlags, memory.read<int>(SessionFlags) & ~1);
        memory.write<int>(PadPressed, memory.read<int>(PadPressed) | Cross); /* as if the player had pressed it */
        print("starting the game's mode ", modeToStart);
        modeToStart = 0;
    });
}
