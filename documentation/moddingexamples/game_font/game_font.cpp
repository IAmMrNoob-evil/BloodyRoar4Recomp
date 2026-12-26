/* Game font: writes with the game's own letters during a fight, with picture.text.
 * Build: drop this folder onto BuildMod.cmd. */
#include "br4.h"

void start()
{
    events.everyFrame([] {
        if (!match.running)
            return;
        picture.text(40, 120, "BLOODY ROAR 4", {192, 192, 64}, 2);
        picture.text(40, 160, "THIS IS THE GAME'S OWN FONT");
        picture.text(40, 190, "HEALTH " + std::to_string(match.players[0].health), colors.red);
        picture.text(picture.width / 2, 220, "in the middle", colors.green, 1, true, Align::Center);
    });
}
