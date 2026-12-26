/* Example: a mod written with br4.h, where everything in the game is an object: match.players[0].health = 100.
 * It adds EASY MOD to the pause menu, shows both players' health at the bottom of the window, and has settings in
 * F2 > Mods.
 * Build: drop this folder onto BuildMod.cmd. */
#include "br4.h"

static bool showHealth = true;
static bool neverLose = false;
static int least = 20;

/* Runs once, before the game starts: say here what should happen when. */
void start()
{
    Menu easy = menus.pause.addSubmenu("EASY MOD", "An example made with br4.h");
    menus.pause.find("EASY MOD").moveBefore(menus.pause.find("QUIT"));

    easy.add("REFILL HEALTH", "Both players get full health", [] {
        for (Player &player : match.players)
            player.health = player.maxHealth;
        return After::Close; /* back to the fight */
    });
    easy.add("ALMOST OUT", "Player 2 has 1 health left", [] {
        match.players[1].health = 1;
        return After::Close;
    });

    events.everyFrame([] {
        if (neverLose && match.players[0].health < least)
            match.players[0].health = least;
    });

    events.roundStart([] {
        print("round ", match.round, ": ", match.players[0].name, " against ", match.players[1].name);
    });
    events.matchEnd([] {
        if (match.winner)
            print("player ", match.winner, " wins with ", match.player(match.winner).health, " health left");
    });

    events.draw([] {
        if (!showHealth || !match.running)
            return;
        float y = draw.height - 150;
        draw.box(20, y, 260, 44, colors.shade);
        for (Player &player : match.players)
        {
            draw.text(30, y + 4, player.name + ": " + std::to_string(player.health) + " of " + std::to_string(player.maxHealth),
                      player.health < 30 ? colors.red : colors.white);
            y += 18;
        }
    });

    events.settings([] {
        ui.checkbox("Show the health", showHealth);
        ui.checkbox("Player 1 never loses", neverLose);
        ui.slider("Least health", least, 1, 95);
    });
}
