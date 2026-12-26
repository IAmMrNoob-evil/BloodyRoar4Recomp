# The runner: files and loading

How the game finds its files, unpacks them and keeps them in memory. What the runner is, and how the comments get into
its files, is on [the menus page](menus.md). Addresses are for the US version, `SLUS_207.95`.

To use your own files in a mod, you do not need these functions: see [the game's files](../moddingapi/game-files.md).

## Where a file comes from

Almost everything is in packs that end in `.fpk`. When the game wants a file, `0x1089E8` looks in this order:

1. the packs that are open (`0x10CC30`),
2. the big store of kept packs (`0x10B0F8`),
3. the disc (`0x10A5D8`).

The functions can also read from a PC of the developers. The finished game never does.

## Packs

| Function | What it does |
| --- | --- |
| `0x10C5A0` | opens a pack; it is loaded whole, its files stay packed |
| `0x10C818` | closes it |
| `0x10CAD8` | finds a file in all open packs |
| `0x10CDA0` | unpacks the bytes |

A pack starts with the number of files. Then come 48 bytes for each: name, place, packed size, real size.

## The big store

A place of 3 MB for packs that shall stay: the two fighters, the stage, and what all of them share. A second fight with
the same fighters starts faster because they are still there.

| Function | What it does |
| --- | --- |
| `0x10AD38` | loads a pack into the store |
| `0x10AB38` | throws out one kind: stage, first fighter or second fighter |
| `0x10B1A8` | moves the rest together, so the free room is in one piece |

## Loading for a fight

`0x130B58` works out who fights where, then `0x130540` loads it. It only loads what changed. It can do that in the
background: `0x10B3F8` does one small step per frame, so the menu keeps moving.

| Memory | What is loaded now |
| --- | --- |
| `0x3FFEBC` | stage |
| `0x3FFEC0`, `0x3FFEC4` | the two fighters |
| `0x3FFED8`, `0x3FFEDC` | their costumes |

## Models, textures and the rest

`0x10E8E8` loads one thing and remembers it by its name. If something asks for the same name again, it gets what is
already there.

| Ending | What it is |
| --- | --- |
| `.dff` | model |
| `.bsp` | world |
| `.txd` | textures |
| `.anm` | animation |
| `.bone` | bones |
| `.mot` | moves of a fighter |
| `.par` | particles |
| `.seq` | script |
| `.cfg`, `.wfp` | sounds |

For models, worlds and textures it tries the name with `_ps2` first, for example `0100_ps2.dff` before `0100.dff`.
When a screen ends, `0x10DED0` frees what it loaded.

## Memory

The game has one big store for itself, at `0x3EDEB8`. The graphics library has its own, 15 MB at `0x3EDED0`.

| Function | What it does |
| --- | --- |
| `0x103B08` | gets a piece from the front |
| `0x103D18` | gets a piece from the back, for things that stay long |
| `0x103A30` | gives a piece back |

A function that gets 0 has no memory left. Many of them do not check that. When a fighter does not fit, the game tries to load it again
and again, and `NOW LOADING` never ends.

**How much is free** in the game's own store, measured in fights of Nagi against Xion:

| When | Free |
| --- | --- |
| before the stage and the fighters are loaded | 6.9 MB |
| in the fight, stage 1 | 2.3 MB |
| the same with Uriko as a third fighter | 1.4 MB |
| the same three on stage 6, which is one of the two biggest stages | 0.3 MB |

So a third fighter fits, and a fourth mostly does not.

## How sure is this?

It was found by reading the code. The free memory was measured in the game. The format of the packs is tested: `tools/br4/fpk.py` unpacks them all.
