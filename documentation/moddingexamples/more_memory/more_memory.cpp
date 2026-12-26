/* More memory: gives the game more than the 32 MB of a PS2. The slider and the box are for the same number.
 * Build: drop this folder onto BuildMod.cmd. */
#include "br4.h"

#include <cstdlib>
#include <fstream>

static const int least = 32, most = 256;   /* what a PS2 has, and the most the game's addresses reach */
static int wanted = 128;                   /* what is typed, can be any number */
static bool noLimit = false;               /* all there can be */
static std::string typed;

static int used() { return noLimit ? most : std::clamp(wanted, least, most); }

static void save()
{
    std::ofstream(global.modFolder + "memory.txt") << wanted << " " << noLimit << "\n";
}

void start()
{
    std::ifstream(global.modFolder + "memory.txt") >> wanted >> noLimit;
    typed = std::to_string(wanted);
    game.memory = used();

    events.settings([] {
        if (ui.checkbox("No limit: all the game can use", noLimit))
            save();
        if (!noLimit)
        {
            int slider = std::clamp(wanted, least, most);
            if (ui.slider("MB", slider, least, most))
                wanted = slider, typed = std::to_string(wanted), save();
            if (ui.textBox("MB, typed", typed) && std::atoi(typed.c_str()) > 0)
                wanted = std::atoi(typed.c_str()), save();
            if (wanted > most)
                ui.text("The game uses 256 MB of that: a PS2 address can't reach more.");
            if (wanted < least)
                ui.text("The game needs 32 MB at least, so it gets that.");
        }
        char text[96];
        std::snprintf(text, sizeof text, "Now: %d MB, %.1f MB of it free", game.memory, game.freeMemory);
        ui.text(text);
        if (used() != game.memory)
            ui.text("Start the game again to use " + std::to_string(used()) + " MB.");
    });
}
