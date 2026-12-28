/* Changed attacks: other damage for each hit, another reaction, other times, and a move that is gone. All on Nagi.
 * Build: drop this folder onto BuildMod.cmd. */
#include "br4.h"

void start()
{
    const FighterInfo nagi = fighters.get(Fighter::Nagi);

    /* 128 is quarter circle forward + punch. It hits twice: the first hit gets weak, the second one strong. */
    AttackChange &upper = nagi.attack(128);
    upper.hits[0].damage = 2;
    upper.hits[1].damage = 30;
    upper.hits[1].reaction = HitReaction::Launch;

    /* 5 is a crouching punch, with the stick held diagonally back. It takes longer until it hits, and then it can hit for longer and further away. */
    AttackChange &punch = nagi.attack(5);
    punch.hits[0].later = 10;
    punch.hits[0].active = 8;
    punch.hits[0].boxSize = 2;

    /* 129 is quarter circle forward + kick. No button leads to it any more. */
    nagi.attack(129).remove();
}
