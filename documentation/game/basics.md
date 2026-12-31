# Basics

## The screens

The main program is `0x100228`. The number at `0x3EE764` says which screen runs, and when one ends the next one starts.

| Number | Screen |
|---|---|
| 0 | start, or the START MENU of the developers |
| 1 | first video, the logo |
| 2 | second video, the intro |
| 3 | title |
| 4 | demo: two computers fight when nobody presses anything |
| 5 | story |
| 7 | career |
| 8 | **a game**: choosing fighters, fights, results |
| 12 | [test programs](developers.md#test-programs) |
| 13 | ends the program |

6 and 9 to 11 are only names in the developers' menu: demo view, arcade, action test, watch.

## One frame

In a fight, a loop in `0x101D38` does this 60 times a second:

1. It reads the controllers (`0x106CB8`).
2. It runs all tasks (`0x104948`). This is the whole game: fighters, camera, effects, menus.
3. It draws the picture, see [Drawing](drawing.md).

## Tasks

Everything that lives for a while is a **task**: a fighter's script, a menu, a flash, a train. A task is a function that is called every
frame, and some memory of its own. There are 30 rows of them at `0x3EDEE8`, and they run in that order.

Tasks also get **messages**:

| Message | What it means |
|---|---|
| 1 | end yourself |
| 2 | a player quit |
| 16 | draw yourself, for what is in the stage: scenery, fighters, effects |
| 64 | draw yourself, for what lies flat over it: life bars, menus, texts |
| 2048 | the fight ends |
| 16384 | a new part begins |

`0x104B38` tells all tasks something, `0x104E78` only one row.

**Most tasks run a script.** That is why most of the game is not in the program but in [scripts](scripts.md).

## Memory

The PlayStation 2 has 32 MB. The game makes two stores out of what is free:

| Store | For |
|---|---|
| `0x3EDED0`, 15 MB | the graphics library |
| `0x3EDEB8`, the rest | everything else |

`0x103B08` gets a piece, `0x103A30` gives it back. In a fight about 2.3 MB are left. When a fighter does not fit, `NOW LOADING` never ends.

## Random numbers

They come from one number at `0x3EDE90`. Each new one is worked out from the last (`0x102598`), so the same start always gives the same row.
The computer opponents have rows of their own that start from it. See [The same fight again](same-fight.md).

## Pause and slow motion

The pause is at `0x3EFDE0`. Scripts that have the mark for it stop while it is on. After a knock-out the game uses the same place for the
slow motion: it stands still for some of the frames.

More functions: [the basics of the runner](../runner/basics.md).
