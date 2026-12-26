# The runner: what the developers left behind

Test programs, viewers and menus that are still in the game but cannot be opened. What the runner is, and how the
comments get into its files, is on [the menus page](menus.md). Addresses are for the US version, `SLUS_207.95`.

The mod `dev_menus_fixed` opens most of this, and repairs what does not work with the files on the disc.

## Test programs

The number of the main screen is at `0x3EE764`. Screen 12 is for the test programs, and `0x3EE768` picks one of 14:

| Number | Name | What it does |
| --- | --- | --- |
| 0, 11, 12 | GAME | two menus with rules, then a fight |
| 1 | ISSHI | empty |
| 2 | SAHO | looks at effects |
| 3 | FUMI | name entry |
| 4 | TOMO | empty |
| 5 | TAGA | memory card |
| 6 to 10 | VIEWER | looks at a model, an animation, a stage, pictures, or makes picture files |
| 13 | SOUND | plays sounds by number |

The viewers (`0x156AE0`) look for loose files. The disc only has packs, so they wait forever. A mod has to open the pack
first.

## DEBUG PAUSE

With the setting DEBUG (`0x3EFCA0`) on, START in a fight opens a different pause menu (`0x14C0D0`). Its pages:

| Page | What you can do |
| --- | --- |
| GAME | shows text about the fight and the boxes that touch each other; turns gauge, effects, shadows, light, fog or computer off |
| CAMERA | changes the camera |
| LIGHT | changes the lights |
| FOG | changes the fog |
| ETC | nothing |
| OBJECT | hides, moves and turns any model in the fight |

The page GAME is the best one for making mods. Its line `TOUCH` shows which parts of a fighter can hit and be hit.

Its line `DISP` writes numbers about a fighter on the picture. It has 14 values. The most useful ones:

| Value | What it writes |
| --- | --- |
| `FLAG` | the names of all bits that are on, see [the developers' names](fighter-bits.md) |
| `ATK2` | frame data of the last 10 attacks, see [Frame data](../frame-data.md) |
| `COMBO` | the hits of a combo and its damage |
| `CPU` | what the computer opponent thinks |

## Smaller leftovers

| What | Function |
| --- | --- |
| a crash screen, see [the basics](basics.md) | `0x19ECB8` |
| a memory card test: format, remove the format, fill the card | `0x1BB778` |
| "Milk Shake Debug Menu", for the loose parts of a fighter | `0x1BC460`, `0x1BC588` |
| a model that drives around and shows its speed in km/h | `0x1A3008` |
| a row of 10 buttons on any controller while a stage runs: up, up, down, down, left, right, left, right, cross, circle | `0x1AB3D0` |

The row of buttons turns a bit on, but no function was found that looks at it. It was tried in training on two stages, one of
them stage 8: nothing changed.

## Files for the developers' own computer

Some lines save files, for example the lights as text for a script (`0x118980`). They were made for the computer the
console was connected to. They do not work on a normal PlayStation 2.

## How sure is this?

The test programs, the viewers and DEBUG PAUSE were opened in the game with that mod. Not every line in them was
tried: `FLAG`, `ATK2` and the smaller leftovers except the row of buttons were not. The rest comes from reading the code.
