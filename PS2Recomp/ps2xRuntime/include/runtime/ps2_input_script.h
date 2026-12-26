#ifndef PS2_INPUT_SCRIPT_H
#define PS2_INPUT_SCRIPT_H

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

// Pad input recorded or replayed by game frame (vblank count), for test runs that must do the same thing
// every time whatever the PC is doing. Both are opt-in:
//   PS2X_INPUT_RECORD=file  writes "TICK =HEX" each time player 1's buttons change (HEX: pressed buttons).
//   PS2X_INPUT_SCRIPT=file  replays such a file. It may also hold, one per line, after the tick:
//       CROSS+UP [FRAMES]   press for FRAMES vblanks (default 6); names as in the controls menu
//       SHOT path.png       save the game's picture (needs PS2X_SHOT_REQUEST, which tools/play.ps1 sets)
//       TURBO on|off        run as fast as the PC can instead of at 60 vblanks a second
//       MOD folder on|off   switch a mod, as in the F2 menu's Mods tab
//       RENDERER 0..4       switch the renderer, as in the F2 menu (its place in that list)
//       SET name=value      change a setting, as in the settings file the F2 menu writes; also SET window=WIDTHxHEIGHT and SET menu=1
//       MARK text           write "[input] text" to the log
//       DUMP path           save the PS2's 32 MiB of main memory to path (read it with tools/rdram.py)
//       QUIT                close the game
// Scripted buttons go to player 1 only, on top of the real controls.
namespace ps2_input_script
{
    // Called by the EE scheduler at each vblank. Returns true when the script says to close the game.
    // memory is the PS2's main RAM, for DUMP.
    bool onVSync(uint64_t tick, const uint8_t *memory = nullptr, uint32_t memorySize = 0);
    // Player 1's buttons (active low, as the pad reports them) with scripted presses added; records them.
    uint16_t apply(int port, uint16_t buttons);
    // Also records player 1's buttons to this file, like PS2X_INPUT_RECORD. Before the game starts.
    bool recordTo(const std::filesystem::path &path);
    // True while the script asks for full speed.
    bool turbo();
    // The renderer the script asked for since the last call, or -1. For the window's thread.
    int takeRenderer();
    // The "name=value" of the SET lines since the last call. For the window's thread.
    std::vector<std::string> takeSettings();
}

#endif
