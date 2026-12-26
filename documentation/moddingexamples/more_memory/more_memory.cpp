/* More memory: gives the game more than the 32 MB of a PS2.
 * Build: drop this folder onto BuildMod.cmd. */
#include "br4.h"

#include <fstream>

static const int least = 32, most = 256, normal = 128; /* what a PS2 has, the most the game's addresses reach, and the default */
static int wanted = normal;

static void save() { std::ofstream(global.modFolder + "memory.txt") << wanted << "\n"; }

void start()
{
    int all = 0; /* files from before had a second number: 1 for all there can be */
    std::ifstream file(global.modFolder + "memory.txt");
    if (file >> wanted)
        file >> all;
    else
        wanted = normal;
    wanted = all ? most : std::clamp(wanted, least, most);
    game.memory = wanted;

    events.settings([] {
        if (ui.slider("MB", wanted, least, most))
            save();
        char text[96];
        std::snprintf(text, sizeof text, "Now: %d MB, %.1f MB of it free", game.memory, game.freeMemory);
        ui.text(text);
        if (wanted != game.memory)
            ui.text("Start the game again to use " + std::to_string(wanted) + " MB.");
        if (ui.button("Reset to default (128 MB)"))
            wanted = normal, save();
    });
}
