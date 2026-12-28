# Developer leftovers

A lot of what the developers used is still in the game. You cannot open it, but **the mod `dev_menus_fixed` does**, and it repairs what does
not work with the files on the disc.

## Test programs

Screen 12 runs them. The number at `0x3EE768` picks one:

| Number | Name | What it does |
|---|---|---|
| 0, 11, 12 | GAME | two menus with rules, then a fight |
| 2 | SAHO | looks at effects |
| 3 | FUMI | name entry |
| 5 | TAGA | memory card |
| 6 to 10 | VIEWER | looks at models, animations, stages and pictures |
| 13 | SOUND | plays sounds by number |

ISSHI (1) and TOMO (4) are empty. The names of the first six look like names of people.

## DEBUG PAUSE

With the switch at `0x3EFCA0` on, START in a fight opens another pause menu (`0x14C0D0`). It can show and change nearly everything: camera,
light, fog, effects, and every model in the fight.

**The most useful page for making mods is GAME:**

- `TOUCH` shows the boxes that can hit and be hit.
- `DISP` writes numbers about a fighter on the picture.

## Numbers of a fighter

`DISP` has 14 values. The most useful ones:

| Value | What it writes |
|---|---|
| `FLAG` | the names of [everything a fighter is doing](fighters.md#what-it-is-doing) |
| `ATK2` | [frame data](../frame-data.md) of the last 10 attacks |
| `COMBO` | the hits of a combo and its damage |
| `CPU` | what the computer opponent thinks |

## The crash screen

If the program does something forbidden, a screen for the developers comes up (`0x19ECB8`). It writes what happened, where, and the last 16
lines that the program wrote. We never saw it in this port.

## Things that were taken out

- **Commands** of the scripts: several groups only stop the game with an error.
- **Functions** that always give the same answer, like `0x143130`. What they did cannot be seen any more.
- **Fighters:** Cronos and Ganesha are in the list of the old fighter select, but have no files on the disc.
- **Big heads:** every fighter still has lists for bigger and smaller body parts, `DEKA`, `TIBI` and `UDE`. We found nothing that turns them
  on.

More finds are in [Hidden things](../../self/HIDDEN-THINGS.md), more functions on
[the developers' page of the runner](../runner/developers.md).
