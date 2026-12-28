# Fights

## Kinds of game

The number is at `0x3FEEE0`.

| Number | Kind | Opponents |
|---|---|---|
| 2 | arcade | mixed, the last ones are always the same |
| 3 | versus | the other player |
| 4 | training | no rounds |
| 5 | sparring | no rounds |
| 6 | survival | mixed. The computer gets 12 points stronger with each win. It ends after 1000 won fights |
| 7 | time attack | mixed, the last two are always the same |
| 8 | COM battle | two computers |
| 13 | career | from the map |

There is a team battle too. The game cannot start it any more, but the mod `team_battle` can.

## From the menu to the fight

The number at `0x3FEEDC` says which part of a game runs: 0 menus, 7 choosing fighters and stage, 3 playing.

1. `0x130A00` works out fighters, costumes and stage.
2. `0x130540` loads what is not loaded yet, see [Files](files.md#loading-for-a-fight).
3. `0x130D00` builds the match and both fighters.
4. `0x1692D8` gets the effects ready. From now on `0x2FF21C` is 1, which means that a fight is on.

## A match

Its address is at `0x3FFE24`.

| Place | What it is |
|---|---|
| `+0x08` | what is going on, see below |
| `+0x10` | time that is left, in frames |
| `+0x18` | round, 0 is the first |
| `+0x1C` | rounds needed to win |
| `+0x20` | strength of the computer |
| `+0x30` | the [stage](stages.md) |

| `+0x08` | What is going on |
|---|---|
| 0, 1 | poses before the match, before the round |
| 2, 3 | READY, FIGHT |
| 4 | **the fight** |
| 5, 8 | the round is over |
| 9 | the match is over |

## A round

The script `game/game00` asks the program step by step:

1. **Is it over?** (`0x133138`) Somebody is knocked out, or the time is up.
2. **Who won?** When the time is up, health and beast gauge are added together. The side that has more of what it can have wins
   (`0x133810`). If both are even, it is a draw.
3. **Count it** (`0x133EB8`). The game counts the rounds a fighter has **lost**, at fighter `+0x24`. No damage at all is a perfect.
4. **Is the match over?** (`0x1343A0`) It looks two seconds after the end of the round. If not, the next round starts 1.5 seconds later
   (`0x134020`).

A draw counts as lost for both. In the last round only one side loses.

In survival the health and the beast gauge that are left become the health of the next fight.

## Health of a fighter

It is not the same in every fight:

- **Attack level** in the options does not change the damage. It is how much health the fighters get, from 125 at level 1 to 80 at level 8
  (`0x12FF88`).
- **Handicap** before a match sets it for each player.
- COM battle always gives 95.
- In training only the computer gets the number of the option.

## Two fighters on one side

Ryoho and Mana are two fighters on one side. The second one is built by `0x1412C8`. The computer plays it, and both share one set of
gauges. The game can do this with any fighter, and [`setPartner`](../moddingapi/player.md#partner) uses it.

More functions: [fights in the runner](../runner/fights.md).
