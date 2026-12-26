# Animations and moves

Where the fighters' animations are, which number is which move, and how to watch and change them in Blender. You need the plugin from
`tools/blender`; its [readme](../tools/blender/README.md) says how to install it.

## Which file has what

They are in `extracted/files` after [unpacking the game](moddingapi/game-files.md).

| File | What is in it |
|---|---|
| `chr/nag/0000.mot` | **Everything Nagi does in a fight**: walking, running, attacks. One file for each fighter |
| `chr/cmn/0000.mot` | The moves all fighters share. When a fighter has no move of their own for a number, the game takes it from here |
| `demo/nag/1020_cmp.anm` | A scene of the story |
| `demo/nag/0000_02_cmp.anm`, `0000_03_cmp.anm` | The hands in scenes. Most are one pose that is held |
| `chr/nag/0000.anm` | One frame with the model's own pose. **Nothing moves in it** |

About half of the game's `.anm` files are a pose without movement. That is how they are in the game, nothing went wrong.

## Which number is which move

The game has no names for the moves, only numbers. Up to 143 they mean the same for every fighter:

| Number | Move |
|---|---|
| 0 | Fighting stance |
| 1, 2 | Walk forward, walk back |
| 3, 5, 6 | Run: start, running, stop |
| 4 | Stop right after starting to run |
| 7 | Hop back |
| 8 | Turn around |
| 14, 16, 15 | Crouch: down, stay down, stand up |
| 17, 18, 19 | While crouching: walk forward, walk back, turn around |
| 24, 25, 23 | Low on the ground: down, stay there, up |
| 30, 31 | Get up from the front, from the back |
| 46, 104 | Fall on the front, lie there |
| 102, 103 | Fall on the back, lie there |
| 48, 50, 51, 49 | Jump: start, up, down, land |
| 64 to 78 | Getting hit, it seems. From 73 on while crouching |

From 144 on they are mostly the fighter's own attacks, different for each. To find out when one hits, look for the same number in the
[frame data](frame-data.md), in the column `animation`.

In a mod, `player.animation.play(5)` plays one, see [player](moddingapi/player.md#animation).

## Watch them in Blender

1. **Import model**: `chr/nag/0000_ps2.dff`.
2. **Import fight moves**: `chr/nag/0000.mot`. In the box **Moves**, write which ones, like `0-7, 144-170`, or leave it on `all`.
   Scenes come in with **Import animation**.
3. Click the skeleton, `nag_0000`, in the list at the top right.
4. Open the **Action Editor**: a mode of the Dope Sheet. Pick a move there, like `nag_move_005 run`.
5. Press space over the 3D view.

With one fighter in the scene, nothing has to be selected for the import. With more, click on any part of the right one first.

Is a move missing? Import `chr/cmn/0000.mot` onto the same fighter. Gado, for example, runs with the shared move 5.

## Change a move

Change its keys in Blender, then use **Export fight moves** and put the file into a mod.
[Fight moves from Blender](moddingapi/game-files.md#fight-moves-from-blender) has the steps. One frame is 1/60 second.

- Turn the bones of the body. The head and hands follow it. Fight moves have no fingers in them, so changes to those are not saved.
- How far a step goes is in the move itself, in the bone `bone_0`. So a walk goes forward and jumps back when it repeats in Blender.
- The scripts that say when an attack hits do not change with it. A move that you make faster still hits on the old frame.

## Good to know

- **"It was made for ..."** The file is for another body. Scenes with two fighters have the other one's animations in the same folder.
- **Small bones that float around** belong to the head and hands. Those are files of their own, and each needs a bone to start from.
  Nothing hangs on them. Leave them there, the game needs them.
- **The fighter is gone after an import:** in scenes they often stand a few steps away. Zoom out.
- **Long bones that stick out, or a head that does not turn with the body:** the model came in with an old version of the plugin.
  Install the new one and import the model again. The BR4 tab shows the version.
