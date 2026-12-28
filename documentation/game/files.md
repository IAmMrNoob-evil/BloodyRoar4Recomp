# Files

## The disc

| Folder | What is in it |
|---|---|
| `FPACK/SEQ0000.FPK` | all [scripts](scripts.md) |
| `FPACK/CHR/XXX` | a fighter |
| `FPACK/STG/nnn` | a stage |
| `FPACK/GAME`, `FPACK/CMN` | menus, health bars, letters |
| `FPACK/DEMO`, `FPACK/ENDING` | story scenes, endings |
| `STR` | music, voices, videos |

A `.FPK` is a pack: many files in one, made smaller. A pack starts with the number of files. Then come 48 bytes for each: name, place, packed
size, real size. `tools/br4/fpk.py` unpacks them, and the installer has already done that for all: they are in `extracted/files`.

## The files of a fighter

| File | What it is |
|---|---|
| `0000`, `0100`, `0200` `.dff`, `.txd` | the human, one for each costume |
| `0010`, `0110`, `0210` `.dff` | the beast |
| `0000.mot` | animations |
| `0000.seq`, `0010.seq` | moves, computer opponent |
| `1000` and up | effects |
| `2000.par` | particles |
| `3000`, `3100` | sounds |

`chr/cmn` has what all fighters share.

## How a file is found

`0x1089E8` looks in this order:

1. the packs that are open,
2. a store of 3 MB for packs that shall stay: the fighters, the stage, and what all share,
3. the disc.

For models and textures it tries the name with `_ps2` first, so `0100.dff` is really `0100_ps2.dff`.

What is loaded once is remembered by its name (`0x10E8E8`). Whoever asks for the same name again gets what is there already.

## Loading for a fight

`0x130540` loads the stage and the fighters, but **only what changed**. That is why a second fight with the same fighters starts faster.

| Place | What is loaded now |
|---|---|
| `0x3FFEBC` | stage |
| `0x3FFEC0`, `0x3FFEC4` | the two fighters |
| `0x3FFED8`, `0x3FFEDC` | their costumes |

A model is only read while a fight loads. So a changed model shows in the next fight that loads it, not in the one that runs.

To use your own files, see [the game's files](../moddingapi/game-files.md). More functions: [files in the runner](../runner/files.md).
