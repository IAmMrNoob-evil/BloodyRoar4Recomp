/* Top hat: a model of your own on a fighter's head. top_hat.obj is from a modelling program, in meters.
 * Build: drop this folder onto BuildMod.cmd. */
#include "br4.h"

void start()
{
    events.matchStart([] {
        for (Player &player : match.players)
            player.looks.attachModel("top_hat.obj", 6)   /* 6 is the head */
                .move(0, 0.12f, 0)                       /* a bit up, so it sits on the hair */
                .turn(-8, 0, 0)
                .onBeast(false);
    });
}
