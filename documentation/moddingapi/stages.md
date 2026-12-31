# Stages

A new stage starts as a copy of one of the game's 11, and you only say what is different. It shows on stage select after STAGE 11.

## Without code

```
mods\my_stages\
    mod.ini
    stages\
        red_sea\
            stage.ini
            preview.png     (if you want)
            wall01.png      (if you want: a texture)
```

There can be several folders in `stages`. `mod.ini` only needs a `name`. `stage.ini`:

```ini
name = RED SEA
base = 6
recolor = 165 120 100 140-260
```

| Line | |
|---|---|
| `name` | What stage select shows, up to 29 letters. Up to 18 are large |
| `base` | The game's stage it starts from, 1 to 11 |
| `change` | Instead of `base`: changes the game's stage with that number, and adds none |
| `before` | Puts it before the stage with that number. `0` is the end |
| `hide` | 1, together with `change`: takes the game's stage out of the list |
| `recolor` | New colours, the same as for [costumes](costumes.md#new-colours) |
| `export` | 1 saves all textures and `preview.png` into the folder at the next start, for painting |

A `recolor` without a texture is for the whole stage and for its picture on stage select. `recolor preview = ...` is only for that
picture.

### Pictures

- A picture with the name of a texture (`wall01.png`) takes its place. It works like
  [painting a costume](costumes.md#painting-textures).
- `preview.png` is the picture on stage select, 256 x 183.

### Models and the rest

A file with the name of one in the stage's archive takes its place. It has to be in the game's own format:

| File | What it is |
|---|---|
| `0000_ps2.bsp` | What you see. Some stages have a second area, `0001_ps2.bsp` |
| `0100_ps2.bsp` | A hidden floor. The game's code uses it for the shadows. Changing it did nothing to the fighters on stage 1 |
| `0000.seq` | The script of the stage. The walls are in it, as boxes in centimeters. How to change them is [further down](#walls-fog-and-lights-without-code) |
| `0100_ps2.dff` | The floor |
| `0400_ps2.dff` and up, with an `.anm` each | What moves or breaks, the sky, lights |
| `3000.cfg`, `3000.wfp` | The sounds |

The plugin in `tools/blender` opens these, and saves the `.dff` files, both `.bsp` files (**Export stage**) and the walls in `0000.seq`
(**Export walls**). [Why the walls are separate](../../tools/blender/README.md#the-files-of-a-stage).

A copy keeps the walls, sounds and moving parts of the stage it was made from. The game has them written into its code, so choose a
`base` whose shape fits what you want.

**Do not share pictures or models you exported or changed.** They are still the game's. Share your `recolor` lines, or things you
made yourself.

## Walls, fog and lights, without code

> **Unfinished.** Changed walls, fog and lights work in the game. The text you edit is still hard to follow: its names and comments
> are ours, some are guesses, and new lines, walls or parts cannot be added yet.

They are in the stage's script, `stg/NNN/0000.seq`. For stage 6:

1. `python -I tools/br4/seqread.py extracted/files/stg/006/0000.seq my_stage.txt` writes it down as text.
2. Change numbers in `my_stage.txt`: `4: BREAKABLE, 50` in the list of walls, `fog_color(fog(0), #c01010)` in `set_look`.
3. `python -I tools/br4/seqwrite.py extracted/files/stg/006/0000.seq my_stage.txt mods/my_mod/files/stg/006/0000.seq`

Where the mod goes is as with any other file: a `files` folder in it is enough. Only stages 2, 3, 5, 6 and 8 have a second part, so
only make walls breakable there.

> **Not possible yet:** a stage that changes more than once. The game's stages have two parts at most, and there is no way back to the
> first one.

The walls can also be moved in [Blender](../../tools/blender/README.md#walls).

## With code

This is about the list of stages. Walls, fog, light and wind of the fight that runs are in [`stage`](stage.md).

```cpp
Stage dusk = stages.add("DUSK HARBOUR", 5);                // a copy of stage 5
dusk.recolor("*", {.hue = 200, .brightness = 60});
dusk.moveBefore(stages.find(1));                           // the first in the list

stages.find(9).hide();                                     // no stage 9
stages.find(4).rename("HIGHWAY");

events.matchStart([dusk] {
    if (stages.current == dusk)
        print("fighting at dusk");
});
```

### stages

| | Gives you | |
|---|---|---|
| `add(name, copyOf)` | `Stage` | A new one, as a copy of the game's stage with that number, 1 to 11 |
| `find(number)` | `Stage` | One of the game's, 1 to 11 |
| `find(name)` | `Stage` | A mod's, by its name |
| `current` | `Stage` | The stage of the fight |
| `random` | `Stage` | RANDOM on stage select, which you can hide, move and rename too |

### Stage

| Method | |
|---|---|
| `recolor(texture, colors)` | New colours, as with [costumes](costumes.md#costume). `"*"` is all of it, `"preview"` only the picture on stage select |
| `picture(texture, path)` | A picture in the place of a texture |
| `file(name, path)` | A file in the place of one in the stage's archive |
| `preview(path)` | The picture on stage select |
| `rename(name)`, `hide()`, `show()` | |
| `moveBefore(stage)`, `moveToEnd()` | |
| `copyOf()` | The game's stage it is or was made from, 1 to 11 |
| `item()` | The same stage as a menu [`Item`](menus.md#item) |

`id` is its number.

Paths start in your mod's folder. Changes show the next time the stage loads, pictures on stage select when character select opens.

**Example:** `red_sea`, without code.
