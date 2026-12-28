# Scripts

The developers wrote their own small language. Its files end in `.seq`, and there are 109 of them. All are in one pack,
`FPACK/SEQ0000.FPK`, that stays in memory.

| File | What it runs |
|---|---|
| `game/game00` | the course of a match |
| `game/camera00` | the camera of a fight |
| `game/g_title` | title, main menu, options, records |
| `game/g_select` | character and stage select |
| `game/g_game2d` | health bars and pause menus |
| `game/g_practice`, `g_controller`, `g_ikusei`, `g_staff` | training menu, button setup, career, staff roll |
| `chr/xxx/0000` | a fighter: what each move does, special moves, strings |
| `chr/xxx/0010` | the computer opponent for that fighter |
| `chr/xxx/1000` | the fighter's own effects |
| `chr/cmn/1000`, `1100` | effects that all fighters share |
| `stg/nnn/0000`, `0100` | a stage, and the moving things in it |
| `cmn/mcard_*` | the memory card |

## How they run

- `0x1F3EC8` loads a script and starts it as a [task](basics.md#tasks).
- A script can do several things at once. Each of them is a **thread**, 96 bytes long.
- `0x1F4940` runs a script for one frame: each thread goes on until it waits.
- A script can have a part for messages and a part for its end.

| Place in a thread | What it is |
|---|---|
| `+0x00` | how long it still waits, 256 is one frame |
| `+0x58` | where it is in the script, 0 when it has ended |

## A command

A command begins with 4 bytes:

| Byte | What it is |
|---|---|
| 0 | the group |
| 1 | the number inside the group |
| 2, 3 | which values it works with |

Longer commands have more data behind that. A value (`0x1F4340`) can be:

| Value | Where it comes from |
|---|---|
| 0 to 23 | the thread |
| 24 to 47 | the whole script |
| 48 and up | the game itself (`0x1F4270`) |
| + 64, + 128 | what lies at that address, plus a distance |

## The groups

The table at `0x308460` says which function does which group.

| Groups | What they are for |
|---|---|
| `0x00` to `0x02` | end, wait, threads, jumps, other scripts, messages |
| `0x03` to `0x0C` | numbers, addresses, places, directions, matrices |
| `0x0E`, `0x0F`, `0x11` | memory and files |
| `0x12`, `0x13`, `0x1C`, `0x3E` | models and animations |
| `0x14` | shapes that touch each other |
| `0x15`, `0x16` | pause, controllers, sound |
| `0x18`, `0x1A`, `0x1B` | fades, light, fog, shadows, background |
| `0x1D` to `0x23` | menus |
| `0x2D` to `0x2F` | players, opponents, rules of a fight |
| `0x30`, `0x31`, `0x34` | **fighters, attacks, moves** |
| `0x32`, `0x33` | camera, stage |
| `0x37` | computer opponent |
| `0x38` | hair, clothes, eyes |
| `0x3A` to `0x3D`, `0x3F` | effects, fired things, things in a stage |
| `0x43` | memory card |

The full list with the function of each group is on [the basics of the runner](../runner/basics.md#scripts). What each number inside a group
does is written above the function itself.

## The commands that make a move

Groups `0x31` (`0x202938`) and `0x34` (`0x204108`) are the ones to know for changing moves. In group `0x31`:

| Number | What it does |
|---|---|
| 4, 17 | puts a box that hits on a bone |
| 5 | damage, and how strong the hit is |
| 6 | direction of the push |
| 7 | first and last frame in which it hits |
| 8, 9 | puts the model of a form in place, changes back to human |
| 18 | speed during an attack |
| 19 | puts a box that hits between two bones |

A move sets the times of a hit first, then its boxes, then its damage.

**You do not have to change the script for that.** A mod can change the numbers while the game runs, see
[Changing the game's attacks](../moddingapi/fighters.md#changing-the-games-attacks).

`python -I tools/br4/seqdis.py` shows a script as a list of commands. There is no tool yet that makes a script out of readable text.
