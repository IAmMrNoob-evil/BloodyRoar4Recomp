/* Example: a slot of its own on character select. It has its own pictures, name, costumes, health and beast
 * gauge, and nothing of it shows on the game's Xion; the fighter behind it (model and moves) is still him.
 * Build: drop this folder onto BuildMod.cmd. */
#include "br4.h"

void start()
{
    /* Xion's first costume with its reds turned to violet, everything a bit darker */
    Costume violet = fighters.get(Fighter::Xion).addCostume("Shadow Xion", 0);
    violet.recolor("*", {.hue = 280, .saturation = 90, .brightness = 80, .from = 330, .to = 20});
    /* and his second one, only much darker */
    Costume dark = fighters.get(Fighter::Xion).addCostume("Shadow 2P", 1);
    dark.recolor("*", {.brightness = 40});

    /* the slot: at the end of the grid; triangle goes through these two costumes there, and nowhere else */
    Slot shadow = characterSelect.add("SHADOW XION", Fighter::Xion);
    shadow.addCostume(violet).addCostume(dark);

    /* less health than the 95 of the game's Xion, but more beast gauge */
    shadow.health(80, 130);

    /* what it looks like; a picture that is missing leaves Xion's */
    shadow.smallPicture("pictures/small.png");
    shadow.bigPicture("pictures/big.png");
    shadow.namePicture("pictures/name.png");
}
