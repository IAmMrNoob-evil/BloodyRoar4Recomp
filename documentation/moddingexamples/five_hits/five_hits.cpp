/* Five hits: three ways to hit five times in a row, all on Nagi.
 * Build: drop this folder onto BuildMod.cmd. */
#include "br4.h"

void start()
{
    const FighterInfo nagi = fighters.get(Fighter::Nagi);

    /* 1. One attack of your own that hits five times: quarter circle forward + kick.
     * It is built like the game's attack 390, with the same animation, frames and damage. */
    Attack rush;
    rush.animation = 525;
    rush.recovery = 29;
    const int windup[] = {13, 1, 2, 2, 2};    /* frames before each hit, counted from the end of the one before */
    const int active[] = {3, 3, 4, 3, 4};     /* frames in which it can hit */
    const int damage[] = {8, 4, 3, 4, 8};
    const float size[] = {0.76f, 0.76f, 0.89f, 0.89f, 1.02f}; /* of the left hand's hit box, in meters */
    for (int i = 0; i < 5; ++i)
    {
        Hit &hit = rush.addHit();
        hit.windup = windup[i];
        hit.active = active[i];
        hit.damage = damage[i];
        hit.strength = i < 4 ? damage[i] : 15; /* small until the last one, or they are pushed out of reach */
        hit.addHitBox(14, size[i]).addHitBox(13, 0.76f);
    }
    nagi.addSpecialMove("236K", [rush](Player &player) { player.startAttack(rush); });

    /* 2. The game's own attack 390, which has no command in the game. Here it gets one: quarter circle back + kick. */
    nagi.addSpecialMove("214K", [](Player &player) { player.startAttack(390); });

    /* 3. Five presses, five attacks: down, down, punch, then punch four times. It stops when you stop pressing.
     * The stun has to be longer than the time until the next hit, or the other one can guard in between. */
    Attack punch;
    punch.animation = 144;
    punch.recovery = 20;
    Hit &hit = punch.addHit();
    hit.windup = 10;
    hit.damage = 5;
    hit.strength = 5;
    hit.hitStun = 24;
    hit.addHitBox(10, 0.3f).addHitBox(14, 0.3f);
    Attack last = punch;
    last.hits[0].reaction = HitReaction::Launch;

    Combo combo = nagi.addCombo();
    combo.add("22P", punch);
    for (int i = 0; i < 3; ++i)
        combo.add("P", punch).latest = 15;
    combo.add("P", last).latest = 15;
}
