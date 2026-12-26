/* Own character: KAI starts from Nagi, but has an own slot and own moves. How KAI looks is in chr/kai/character.ini.
 * Build: drop this folder onto BuildMod.cmd. */
#include "br4.h"

void start()
{
    Slot kai = characterSelect.find("KAI");   /* the name in character.ini */

    /* An attack of KAI's own, on back, back, kick. Only KAI has it, Nagi does not. */
    Attack kick;
    kick.animation = 163;                     /* one of Nagi's; change it in Blender (chr/kai/0000.mot) for a look of KAI's own */
    kick.recovery = 25;
    Hit &hit = kick.addHit();
    hit.windup = 17;
    hit.damage = 30;
    hit.reaction = HitReaction::Launch;
    hit.addHitBox(17);                        /* the right foot */
    kai.addSpecialMove("44K", [kick](Player &player) { player.startAttack(kick); });

    /* A string of KAI's own: down, down, kick, then punch. */
    Combo combo = kai.addCombo();
    combo.add("22K", 19);
    combo.add("P", 1).latest = 30;
}
