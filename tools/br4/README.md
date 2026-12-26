# Bloody Roar 4 tools

Small scripts to look inside the game: its archives, pictures, menus and code. They never change your copy
of the game. What they find goes into the folder `extracted`, or onto the screen.

You do not need them to play or to use mods.

## Before you start

- You need [Python 3](https://www.python.org/downloads/). Nothing else has to be installed for it.
- Run every command from the main folder, not from this one.
- Addresses are for the US version, `SLUS_207.95`.

## Which one do I need?

| I want to | Tool |
| --- | --- |
| unpack everything at once | `unpack_all.py` |
| get the music, voices and sound effects as WAV | `sounds.py` |
| see what is in one archive, or unpack only that one | `fpk.py` |
| look at a texture | `txd.py` |
| get the character select pictures as PNG, to paint on | `select_pictures.py` |
| read a menu or HUD script | `seqdis.py`, then `lst.sh` |
| read a stage's script like code (unfinished) | `seqread.py` |
| change numbers in a stage's script (unfinished) | `seqread.py`, then `seqwrite.py` |
| list when each attack of a fighter hits | `framedata.py` |
| find the menus in a script | `menus.py`, `menutable.py` |
| read the PS2 code of a game function | `asm.py` |
| read a game function as short lines, almost like C | `readfn.py` |
| write what we know about the game's functions into the runner files | `annotate.py` |
| find out what uses an address | `xref.py` |
| make the mod support's list of menus again | `menugen.py` |

`seqvm.py` is not a tool of its own. `seqdis.py` needs it to understand the scripts.

## Where things are in the game

The game keeps its files in archives that end in `.FPK`.

| Archive in `game/FPACK` | What is in it |
| --- | --- |
| `SEQ0000.FPK` | all menu, HUD and move scripts (`.seq`) |
| `GAME` | pictures of the menus, character select and the HUD |
| `CHR/<fighter>` | models, textures and animations of a fighter |
| `STG/<number>` | stages |

The music and voices are in `game/STR`. The movies there (`.PSS`) are normal files already.

| File | What it is |
| --- | --- |
| `.txd` | textures |
| `.dff` | a model |
| `.bsp` | the world of a stage |
| `.anm` | an animation |
| `.seq` | a script of the game |
| `.cfg` and `.wfp` | sound settings and the sound effects that go with them |

## Everything at once

### unpack_all.py

Unpacks all archives into `extracted/files`, in the folders the game itself uses. It takes about a minute and makes 3290 files
(253 MB). Many files are in several archives, but always the same ones, so each is saved once.

```
python -I tools/br4/unpack_all.py
```

### sounds.py

Saves the music, voices and sound effects as WAV into `extracted/sounds`. It reads the archives itself, so nothing has to be
unpacked before.

```
python -I tools/br4/sounds.py
python -I tools/br4/sounds.py music
```

The second line only saves the music. `voices` and `effects` work the same way. The names of the files are the numbers the
game uses. There are two sets of voices, because the game has two voice packs, `3000.AFP` and `3100.AFP`.

## Archives and pictures

### fpk.py

Lists or unpacks an archive. It cannot make new ones.

```
python -I tools/br4/fpk.py list game/FPACK/GAME/0002.FPK
python -I tools/br4/fpk.py unpack game/FPACK/GAME/0002.FPK extracted/txd
```

The list shows the name, the packed size and the real size.

### txd.py

Lists the textures in a `.txd`, or saves one of them.

```
python -I tools/br4/txd.py extracted/txd/game/1005_ps2.txd
python -I tools/br4/txd.py extracted/txd/game/1005_ps2.txd rank_moji.png extracted/rank_moji.ppm
```

The second line makes two files: the colors (`.ppm`) and how see-through each spot is (`.ppm.alpha.pgm`). GIMP opens both.

### select_pictures.py

Saves the big picture, the small picture and the name of every fighter on character select as PNG. Paint on them and use
them in a mod.

```
python -I tools/br4/select_pictures.py
```

They go to `extracted/select`. Write another folder behind the command to put them there.

## Menus and scripts

The game's menus and HUD are scripts. Unpack them once, the tools below need them:

```
python -I tools/br4/fpk.py unpack game/FPACK/SEQ0000.FPK extracted/seq
```

| Script in `extracted/seq/game` | What it does |
| --- | --- |
| `g_title.seq` | title screen, main menu, options |
| `g_select.seq` | character select and rules |
| `g_game2d.seq` | everything flat in a fight: health bars, timer, pause menus |
| `g_practice.seq` | training |
| `g_ikusei.seq` | career |

### seqread.py

**Unfinished.** It works, but some names and comments are guesses and some parts are not understood yet.

Turns a stage's script into something that reads like code: what happens when a wall breaks, the walls and their health, lights,
fog, boxes and camera. Make the folder `extracted/scripts` first.

```
python -I tools/br4/seqread.py extracted/files/stg/008/0000.seq extracted/scripts/stage_008.txt
```

The names are ours. Commands nobody has named yet are written as `cmd_3816(...)`. The text starts with how to read it.

### seqwrite.py

**Unfinished**, like `seqread.py`. A text only fits the version of `seqread.py` that made it.

Saves what you changed in that text into a new script.

```
python -I tools/br4/seqwrite.py extracted/files/stg/008/0000.seq my_stage.txt mods/my_mod/files/stg/008/0000.seq
```

You can change numbers, colors and the wall types `SOLID`, `BREAKABLE` and `UNTOUCHABLE`. Work on a copy of the text. Lines and
names have to stay as they are: it cannot add commands, walls or parts. If something does not fit, it says which line and saves nothing.

### seqdis.py

Turns a script into text you can read. Make the folder `extracted/seqdis` first, the tool does not do that itself.

```
python -I tools/br4/seqdis.py extracted/seq/game/g_title.seq extracted/seqdis/g_title.txt
```

Each line has its place in the script, the instruction and its values. `t0` to `t23` and `o0` to `o23` are the script's own
variables. `@2cbc` is another place in the same script. Instructions nobody has named yet show up as numbers, like `18.09`.

### lst.sh

Shows a part of such a text file in a shorter form. It needs the text file from `seqdis.py`, and Git Bash on Windows.

```
bash tools/br4/lst.sh g_title 07e58 07f20
```

### framedata.py

Writes a table with every attack of a fighter: when it hits, for how much, and how long it takes. See
[Frame data](../../documentation/frame-data.md).

```
python -I tools/br4/framedata.py nag nagi.csv
```

### menus.py

Finds the list menus in a script. For each one it shows where the script moves the cursor down and up, which variable holds
the cursor, and where each row goes when you confirm.

```
python -I tools/br4/menus.py extracted/seq/game/g_title.seq
```

### menutable.py

The same with more detail, down to the parts each row is made of. Add `-v` for even more.

```
python -I tools/br4/menutable.py extracted/seq/game/g_title.seq
```

### menugen.py

Writes the table that tells the mod support where the game's menus are. You only need it when a menu is added to the list at
the top of `menugen.py`. It overwrites the old table, and the game has to be built again afterwards.

```
python -I tools/br4/menugen.py PS2Recomp/ps2xRuntime/src/lib/modding_framework/ps2_game_br4_menu_table.inc
```

## Game code

### readfn.py

Prints a function of the game as short lines: numbers put together, the cases of a table, and the texts it uses.
It reads the runner, the C++ files in `PS2Recomp/ps2xRuntime/src/runner` that were made from your copy of the game.

```
python -I tools/br4/readfn.py 0x20E830
```

`[x+0x10]` means the number in memory at x + 0x10. It is for reading only and leaves small things out.

### annotate.py

Writes the notes in `runner_notes` into the runner files, as comments that start with `//|`. Run it again after
the runner was made again. The code is not touched and the files keep their dates, so nothing is built again.

```
python -I tools/br4/annotate.py
python -I tools/br4/annotate.py --check
python -I tools/br4/annotate.py --remove
```

`--check` changes nothing, `--remove` takes the comments out. To add a note, write it into a file in `runner_notes`;
the top of `annotate.py` shows how. What the notes say about the menus is also on
[the menus page](../../documentation/runner/menus.md).

### asm.py

Shows a game function in PS2 instructions. It reads them from the translated code, so the game has to be installed first.
`;ds` marks an instruction that runs together with the jump before it.

```
python -I tools/br4/asm.py 2DBC18
python -I tools/br4/asm.py 2DBC18 2DBC18 2DBC1C
```

The second line only shows the part between two addresses. The address has to be the start of a function.

### xref.py

Finds the code and data that use an address, to see who calls a function or who changes a value. It takes several addresses
at once and shows up to 40 places for each.

```
python -I tools/br4/xref.py 2DBC18 3EE710
```

`jal` is a call, `addr` is code that takes the address, `load/store` reads or writes it, and `data` is a stored pointer. Code
that works the address out in another way is not found.

## Blender

[tools/blender](../blender/README.md) has a plugin that opens the unpacked fighters, stages, animations and fight moves in
Blender and saves them back.

## Adding a tool

Write what it does and how to use it in its first lines, and add it to the table at the top of this page.
