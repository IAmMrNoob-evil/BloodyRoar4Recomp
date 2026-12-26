/* Pause menu extras: adds EXTRAS to the pause menu of every fight, a submenu with "HIDE HUD" and "REFILL HEALTH".
 * Shows how a mod makes a submenu, changes labels while a menu is open, and closes the menu.
 * Another mod can put items into the same submenu: menus.shared("extras").add(...).
 * Build: drop this folder onto BuildMod.cmd. */
#include "br4.h"

static bool hudHidden = false;

void start()
{
    Menu extras = menus.shared("extras", "EXTRAS");

    extras.add("HIDE HUD", "Show or hide the bars, timer and names", [](Item item) {
        hudHidden = !hudHidden;
        if (hudHidden)
            hud.hide();
        else
            hud.show();
        item.rename(hudHidden ? "SHOW HUD" : "HIDE HUD");
        return After::Stay;
    });

    extras.add("REFILL HEALTH", "Fill both health bars and go on", [] {
        for (Player &player : match.players)
        {
            if (!match.running || player.knockedOut)
                continue;
            print("player ", player.id, ": health ", player.health, " to ", player.maxHealth);
            player.health = player.maxHealth; /* each to their own maximum: it depends on the character */
        }
        return After::Close; /* back to the fight */
    });

    Item item = menus.pause.add("EXTRAS", "More, added by mods");
    item.opens(extras);
    item.moveBefore(menus.pause.find("QUIT")); /* keep QUIT at the bottom */
}
