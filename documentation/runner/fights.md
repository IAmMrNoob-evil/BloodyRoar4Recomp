# The runner: fights

What the runner is, and how the comments get into its files, is on [the menus page](menus.md). Addresses are for the US
version, `SLUS_207.95`. What a fighter does before it hits is on [What a fighter does](moves.md).

## Hits

`0x1373F0` tests two fighters against each other once per frame:

1. `0x135568` moves the boxes to the bones they belong to.
2. `0x134F20` tells if the attack can hit this opponent now.
3. `0x135838` tests the boxes.
4. `0x135AE0` does everything of the hit.

Both fighters can hit in the same frame.

## Damage

`0x135AE0` starts with the damage of the attack (fighter `+0x4F0`) and changes it in this order:

| Step | Damage |
| --- | --- |
| not from the front | x 1.2 |
| into an attack of the opponent | x 1.2 |
| abilities: on the ground, in the air, punch, kick, beast | x 1.5 each |
| from the second hit of a combo on | x (100 - n) / 100 |
| strength of the attacker, `+0xB00` | x strength / 256 |
| defense of the other one, `+0xB04` | x defense / 256 |
| the other one lies on the floor | x 3/4, but not for attacks made for that |

**Combos:** n is kept at `+0x4FC`. The first hit sets it to its own damage, and each later hit adds its strength. It counts up
to 80, so a long combo still does a fifth of its normal damage. The strength gets smaller the same way, so the reactions get
shorter too. At least 1 point is always taken.

**How strong the hit is** is a second number, at `+0x4F8`. The hit reaction lasts this number + 6 frames, at
least 16. Thrown into the air, the opponent can recover 5 frames earlier than that. The number also sets the size of the
reaction, how far the opponent is pushed, and how much the camera shakes. The names of all bits of a hit are on
[the developers' names](fighter-bits.md).

**Weight:** heavy fighters are thrown less far, by 4800 / (weight + 4000).

**Guard:** it holds a fighter for half the strength of the hit + 5 frames, from 10 to 24. The heavy guard holds for 3/4 of the
strength + 6, from 13 to 120.

**ATTACK LEVEL** in the options does not change the damage. It is how much health the fighters get: its 8 steps are 125, 115, 105, 100, 95,
90, 85 and 80 (`0x12FF88`). Tried in the game: 125 for both in arcade at level 1, 95 in COM battle at levels 1 and 8. In training only the
computer gets it.

**HANDICAP** before a match has 9 steps and sets it for each player: 125 and 80, 115 and 85, 105 and 90, 100 and 95, 95 for both, and then
the same the other way round. This is in the script `g_select`, at `0xB65C`.

## Thrown into a wall

A crash into a wall costs health of its own (`0x138060`): weight x speed / 100. For some moves it is weight / 20, at least 5. The
weight is at fighter `+0xAF8`. So heavy fighters fly less far, but a wall hurts them more. When the angle is small, the fighter
only slides along the wall.

## Things that fighters fire

They do not belong to the body, so they have functions of their own, from `0x151BB0` to `0x156550`. There are five kinds and
room for 200 of them. The scripts make them with group `0x3D` (`0x200ED0`). `0x153188` moves them, and `0x154C90` does their
hits, much like `0x135AE0`.

## Rounds and matches

The rules are group `0x2F` (`0x2021B0`). The scripts in `game/game00` call them in this order:

| Step | Function |
| --- | --- |
| match gets ready, with the rules of the first round | `0x132E78`, `0x132B78` |
| is the round over | `0x133138` |
| count it | `0x133EB8` |
| is the match over | `0x1343A0` |
| next round, with its rules | `0x134020`, `0x132B78` |
| end of the match | `0x134580` |

**Time over:** the side with more health and beast gauge together wins, compared to what it can have at most (`0x133810`).

**Perfect:** the winner took no damage at all.

**Rounds:** fighter `+0x24` counts the rounds it has **lost**.

## Two fighters on one side

Ryoho and Mana are two fighters on one side. The game can do that with any fighter, and
[`setPartner`](../moddingapi/player.md#partner) uses it.

`0x130D00` builds the match and the two fighters. `0x1412C8` then builds the second one of a side. It takes the task of the first one
(fighter `+0x30`), who it is, and the costume.

| Address | Who |
| --- | --- |
| `0x3FFE28`, `0x3FFE2C` | the fighters of player 1 and 2 |
| `0x3FFE30`, `0x3FFE34` | their partners, 0 if there is none |

| Place in a fighter | What it is |
| --- | --- |
| `+0x3C` | the partner's: the main fighter |
| `+0x40` | the main fighter's: the partner |
| `+0x44` | what the computer thinks. A partner always has it, so it plays by itself |

Both share one set of gauges, those of the main fighter.

## Modes

| Mode | Opponents | Function |
| --- | --- | --- |
| Arcade | mixed, the last ones are always the same | `0x143150` |
| Survival | mixed, the computer gets 12 points stronger with each win | `0x143CA0` |
| Time attack | mixed, the last two are always the same | `0x143DA8` |
| Career | from the map | `0x1442C0` |

In survival the next fight starts with health and beast gauge added together (`0x133DB8`).

## How sure is this?

Two fights were recorded with a mod, about 100 hits, and compared with this page:

| What | Result |
| --- | --- |
| damage: attack, strength of the attacker, defense, counter hit, combo | right |
| hit reaction: strength + 6 frames, at least 16 | right, the animation is seen for one frame less |
| guard and heavy guard | right. `+0x514` holds less than that: the last 2 frames, or 12 for the heavy guard, are not in it |
| time over | right, the side with more health and beast gauge won |
| order of a round | right. Two seconds after the end it looks if the match is over, 1.5 seconds later the next round starts |

Partners were tried with Yugo, Xion and Uriko next to Nagi, in fights between two computer fighters. The rest comes from reading the code. The
least sure is what some of the numbers of fired things are for. A place in the list of
opponents can have mark 64. Nothing was found that sets it.

Many small functions here do nothing and always give the same number, like `0x143130`. Something was taken out of the game
there. What it was can not be seen any more.
