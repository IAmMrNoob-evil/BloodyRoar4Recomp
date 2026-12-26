/* Sidekick: gives player 1 a second fighter, the way the game gives Mana to Ryoho.
 * Build: drop this folder onto BuildMod.cmd. */
#include "br4.h"

static const Fighter all[] = {Fighter::None, Fighter::Alice, Fighter::Bakuryu, Fighter::Busuzima, Fighter::Gado, Fighter::Jenny, Fighter::Kohryu,
                              Fighter::Long, Fighter::Nagi, Fighter::Reiji, Fighter::Shenlong, Fighter::Shina, Fighter::Stun, Fighter::Uranus,
                              Fighter::Uriko, Fighter::Xion, Fighter::Yugo};
static int who = 16;       /* Yugo */
static bool copies = false; /* does what you press, instead of fighting on its own */

void start()
{
    match.players[0].setPartner(all[who]);

    events.matchStart([] {
        if (match.players[0].partner)
            match.players[0].partner.input.copy(copies);
    });

    events.settings([] {
        ui.slider("Who", who, 0, 16);
        ui.text(who ? nameOf(all[who]) : "nobody");
        ui.checkbox("Does what you press", copies);
        ui.text("Changes count from the next fight on.");
        match.players[0].setPartner(all[who]);
    });
}
