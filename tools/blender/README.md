# Bloody Roar 4 for Blender

Brings the game's fighters, stages, textures, animations and fight moves into Blender, and back into the game's own files.
Needs Blender 4.2 or newer. Made and tested with 5.3.

## Install

1. In Blender: Edit > Preferences > Add-ons, the arrow at the top right, **Install from Disk**.
2. Pick `io_bloody_roar_4.zip` from this folder.

For a newer version do the same again. The BR4 tab says which version is running. Models that are already in your scene stay as the old version
made them, so import them again.

Everything is in the **BR4** tab at the side of the 3D view (press N), and in File > Import and File > Export.

You need the game's files unpacked first:

```
python tools/br4/unpack_all.py
```

They are in `extracted/files` then. Leave them there and never save over them: each export starts from the original.

## Import

| Button | File | |
|---|---|---|
| Import model | `chr/nag/0000_ps2.dff` | A fighter, with head and hands. `0000` is the first costume, `0100` the second, `0010` the beast |
| Import stage | `stg/001/0000_ps2.bsp` | A stage with its floor and its [walls](#walls). A few stages have a second area, `0001` |
| Import stage, Export hidden floor | `stg/001/0100_ps2.bsp` | A hidden floor mesh. Changing it did nothing to the fighters in our tests |
| Import walls, Export walls | `stg/001/0000.seq` | The [walls](#walls) as boxes |
| Import animation | `demo/nag/1020_cmp.anm` | Scenes outside of fights. `0000_02_cmp.anm` and `0000_03_cmp.anm` are the two hands |
| Import fight moves | `chr/nag/0000.mot` | Everything the fighter does in a fight. `all`, or numbers like `0, 23-30` |

With several fighters in the scene, click on any part of the right one first. With one there is no need to. The plugin puts each
animation where it belongs: on the body, the head or a hand.

Each animation and each move becomes an action. Pick them in the Action Editor. Move 1 is walking and 5 running, for example.
[Animations and moves](../../documentation/animations.md) has the other numbers, and how to watch and change them.

When an animation is for another body, the plugin says for which one. Scenes with two fighters have the other fighter's
animations in the same folder.

Fighters: `ali` Alice, `bak` Bakuryu, `bus` Busuzima, `dra` Dragon, `gad` Gado, `jen` Jenny, `koh` Kohryu, `lon` Long,
`man` Mana, `mar` Shina, `nag` Nagi, `rei` Reiji, `ryo` Ryoho, `she` Shenlong, `stu` Stun, `uli` Uriko, `ura` Uranus,
`xio` Xion, `yug` Yugo.

## Export

Select the model and save into a new folder, under the same file name.

| Button | |
|---|---|
| Export model | The shape, texture places and bone weights. Changed heads, hands and textures are saved next to it. What you did not touch stays exactly as it was |
| Export stage | The stage's main model, the scenery you changed |
| Export animation | The action that is on the skeleton |
| Export fight moves | The whole file again, with the moves you changed |
| Export textures | All textures of the model as PNG |

To see it in the game, make a mod out of it. That needs no code:

- to change what is there (models, textures, fight moves, animations): put the files into the mod's folder `files`, in the same
  folders as in `extracted/files`, for example `files/chr/nag/0000_ps2.dff` and `files/chr/nag/mune.png`.
  [This page](../../documentation/moddingapi/game-files.md) has more
- to add an outfit next to the others: into the folder of a [costume](../../documentation/moddingapi/costumes.md)
- to add a stage: into the folder of a [stage](../../documentation/moddingapi/stages.md)

## Walls

The walls and the floor of a stage are boxes that the game does not show. The plugin shows them:

| Color | |
|---|---|
| Red | Stops the fighters |
| Orange | Where a wall takes hits |
| Blue | The floor they stand on |

Move them or change their size, then **Export walls** into your mod as `files/stg/001/0000.seq`. Good to know:

- Move the red and the orange box of a wall **together**.
- A wall that is further out than the blue floor lets fighters fall off. Make the blue boxes bigger too, or do that on purpose.
- Only the boxes move. The scenery stays, and so do the red line and the flying pieces when a wall breaks.
- Boxes cannot be turned.

## Good to know

- **Removing a part:** hide it with the eye in the list of the scene, or delete it. The game gets a file without it then. To
  keep hidden parts, switch off **Leave out hidden parts** when you export. Hiding points in Edit Mode does
  nothing; delete them there instead.
- **Editing a mesh:** you can move, add and delete points. New points need a weight on at least one bone. Use only the
  materials the part already has.
- **Animating:** one frame is 1/60 second. Bones have to turn with quaternions, which is how they come in.
- **A few parts can only be looked at:** those that change their shape in the game.
- **Everything else in it** (stage import, on by default) brings buildings, sky, lights, smoke and breaking things. **Animations** gives
  each its own animation, which also puts it in its place. Press play to see them move. A few have none that fits.
- **White parts:** a few textures are in another fighter's files or not on the disc at all. The plugin lists them.

## Changing the plugin

The code is in `io_bloody_roar_4`. `dff.py` (models and stages), `anm.py` (animations), `mot.py` (fight moves) and `txd.py`
(textures) read and write the game's files and work without Blender. `convert.py` turns them into Blender's things and back.

```
python tools/blender/pack.py
```

makes the zip again.
