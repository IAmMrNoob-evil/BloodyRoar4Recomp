# The runner: menus

The **runner** is the game's own program, turned into C++: one file per function, in
`PS2Recomp/ps2xRuntime/src/runner`. The file name ends with the function's address, so `0x20CA78` is
`sub_0020CA78_0x20ca78.cpp`. This page says which of those files are behind the menus.

The comments in the files themselves start with `//|`. They come from
`tools/br4/runner_notes/menus.txt`; `python -I tools/br4/annotate.py` writes them in
(see [the tools page](../../tools/br4/README.md)). Addresses are for the US version, `SLUS_207.95`.

## Menus are scripts, not C++

Nearly every menu is a **script** (`.seq`) from the disc. The runner has no "main menu" function. It has a reader for
scripts, and a function for each group of commands that scripts can use. So:

- to change **what a menu shows**, change the menu itself with [the menu API](../moddingapi/menus.md);
- to change **what a command does** for all menus, look at the functions below.

| Menu | Script |
| --- | --- |
| Title, main menu, options, records | `game/g_title` |
| Character and stage select | `game/g_select` |
| Health bars and the pause menus in a fight | `game/g_game2d` |
| Button setup | `game/g_controller` |
| Training menu | `game/g_practice` |
| Career menus | `game/g_ikusei` |
| Staff roll | `game/g_staff` |
| Memory card screens (9) | `cmn/mcard_*` |

These are in the program itself, without a script:

| Menu | Functions |
| --- | --- |
| START MENU of the developers | `0x100628`, `0x1007D0`, lines: `0x100950` |
| GAME MENU of the developers | `0x13B620`, lines: `0x13BAD8`, `0x13BFD0` |
| DEBUG PAUSE of the developers | `0x14C088`, `0x14C0D0`, lines: `0x14C548` |
| Name entry after arcade, survival and time attack | `0x1A6530`, the name: `0x1A8788` |
| An old fighter select; no menu script uses it. Started from a mod, it works | `0x14F4D0`, `0x1505A0`, `0x150D70`, `0x14FCE0` |

## One frame of a menu

1. `0x100228` is the main program. It runs the screen whose number is at `0x3EE764`.
2. Every menu is a task with the function `0x211558`. It is called once per frame.
3. `0x1F4940` reads the script. For each command it calls the function of the command's group.
4. The commands only store numbers: "go to this place in 20 frames".
5. `0x20CA78` moves every piece of the menu one step and draws it.

**Which menu a task is:** the task has the script file at `+0x38` and the script's threads at `+0x28`. The first command of a menu
stores the place that gets its messages at `+0x14` of the threads. For stage select that is `0xB9E0` in `game/g_select`, and no other
menu has the same one, so it tells when stage select is open. Several character selects share theirs (`0x77F8`).

A **piece** is one picture or text, 440 bytes. The comment at the top of `0x20CA78` lists what is in it.

## Commands and their functions

A command starts with its group and its number in the group. The files have a comment above each number.

| Group | Function | What it is for |
| --- | --- | --- |
| `0x00` | `0x1F4ED8` | end, stop, print |
| `0x01` | `0x1F50F8` | wait, jump, call, loops, several things at once |
| `0x02` | `0x1F59A8` | start other scripts, send messages to tasks |
| `0x03` | `0x1F6078` | copy numbers |
| `0x04` | `0x1F61F0` | sums, 4 bytes |
| `0x06` | `0x1F6DD8` | sums, 2 bytes |
| `0x08` | `0x1F7420` | sums with numbers with a point |
| `0x09` | `0x1F7920` | addresses |
| `0x0F` | `0x1F97F0` | files |
| `0x12` | `0x1FA390` | models; only the two commands that the training menu uses |
| `0x15` | `0x1FC440` | pause and vibration |
| `0x16` | `0x1FC608` | sound |
| `0x18` | `0x1FCB18` | fades and background colour |
| `0x1D` | `0x20DE10` | variables, picture files, fonts, other menus |
| `0x1E` | `0x20E830` | pieces: picture, place, text, numbers, records |
| `0x1F` | `0x210130` | movement |
| `0x20` | `0x210710` | size, turning, wobble, picture animation |
| `0x21` | `0x211370` | colours and fades of a piece |
| `0x22` | `0x210F88` | compare and jump |
| `0x23` | `0x211100` | sums with menu variables |
| `0x2D` | `0x201280` | the session and the players |
| `0x2E` | `0x2015A8` | sides, opponents, saved career fighters |
| `0x43` | `0x2116A8` | memory card |
| `0x38` | `0x1FE1F0` | hair, clothes and eyes of the fighters, see [effects](effects.md); the menus use one command, for the moving background |

## Functions the commands use

| For | Functions |
| --- | --- |
| Pictures: load, find, free | `0x19FC70`, `0x19FD00`, `0x19F778`, `0x19F870` |
| Pictures: get ready and draw | `0x1A0D60`, `0x1A0E70`, `0x1A0E88`, `0x1A0120`, `0x1A0438` |
| Text and numbers | `0x1A0F70`, `0x1A0FD0`, `0x1A1378`, `0x1A1760`, `0x1A1B30` |
| Japanese text | `0x1A1CD8`, `0x1A2078`, `0x1A2338` |
| Sound and fades | `0x2153F0`, `0x214830`, `0x214850`, `0x125068` |
| Pause | `0x107990`, `0x107A40`, `0x107928`, `0x107938` |
| Vibration | `0x106DC0` |
| Moving background of the title and main menu | `0x1BDAB8`, `0x1BDBC8` |
| Joining and dropping out | `0x140B10`, `0x1406E8`, `0x1407D0`, `0x1409B8` |
| Order of the arcade opponents | `0x143150`, `0x143B48`, `0x143A78`, `0x1446B0` |
| Next phase after a menu or a fight | `0x132AE0`, `0x132808`, `0x131848`, `0x131B08` |
| Options into the fight and into the save | `0x130010`, `0x12E8B0`, `0x12EB68` |

## How sure is this?

It was found by reading the code, not by trying every command in the game. The guesses about letters, lines and fades were
checked again and are gone.

## The options in memory

16-bit numbers from `0x3EFD10` on. The options pages work on a copy and write them when you leave the page.

| Address | What it is |
| --- | --- |
| `0x3EFD14` | difficulty, 0 to 7 (shown as 1 to 8) |
| `0x3EFD16` | 1 stereo, 0 mono |
| `0x3EFD1A` | volume of the effects in percent |
| `0x3EFD1C` | volume of the music in percent |
| `0x3EFDB0` | attack level, 0 to 7 (shown as 1 to 8): the health of the fighters, see [fights](fights.md#damage) |
| `0x3EFDB2` | rounds to win, 1 to 5 |
| `0x3EFDB6` | round time: 0 to 3 are 20, 40, 60 and 90 seconds, 4 is no limit |

## The save file

2984 bytes, in `BASLUS-20795game`. The first 4 are the sum of all the 32-bit numbers after them; the rest is kept at `0x3FE328`.
`0x12EB68` puts it into use. The career save (18372 bytes) has such a sum too, then 8 fighters, see [career](career.md).

| Place in the file | What it is |
| --- | --- |
| `0x028` | the settings of the developers' GAME MENU (`0x3EFCA0`), 108 bytes |
| `0x094` | the options (`0x3EFD10`), 204 bytes |
| `0x0B4` | arcade finished, one bit for each fighter |
| `0x0C4` | unlocked: Kohryu, Uranus, Shina, Long, Ryoho & Dragon, 4 bytes each |
| `0x0D8` | how many movies of each of 16 fighters, 4 bytes each |
| `0x160` | 4 rankings (arcade by time, arcade by wins in a row, time attack, survival) of 10 places, 28 bytes each |
| `0x5C0` | what each of 23 fighters did, 60 bytes each |
| `0xB44` | 8 counters of the developers' PLAY DATA page (`0x12EE18`) |
| `0xB68` | the button setup of 4 players, 16 bytes each |
