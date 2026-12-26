# The runner: models and animation

What the runner is, and how the comments get into its files, is on [the menus page](menus.md). Addresses are for the US
version, `SLUS_207.95`. To look at models and moves, or change them, use [Blender](../animations.md) instead.

## Models

`0x110828` loads a model file (`.dff`) and makes a copy for the game. The most useful places in that copy:

| Place | What is there |
| --- | --- |
| `+0x38` | the model as the graphics library knows it |
| `+0x4C` | the skeleton |
| `+0x58` | the table of bone numbers |
| `+0x60`, `+0x64` | how many bones, and the bones (224 bytes each) |
| `+0xF0` | which way it is turned |
| `+0x120` | its place: three numbers |

The model of a fighter is at fighter `+0x100`.

**Bone numbers** are the same for all fighters. That is why shared moves, hit boxes and effects work with everyone. The
table in the model says which bone has which number. If you change a skeleton, keep the numbers. Their names are on
[the developers' names](fighter-bits.md).

| To do this | Function |
| --- | --- |
| put a model at a place, move it by a distance | `0x113BC0`, `0x113D30` |
| set the direction it looks in, turn it further | `0x113420`, `0x113758` |
| get its place, its direction | `0x113F10`, `0x113E40` |
| find a bone, get the place of a bone | `0x110EA8`, `0x111058` |
| hang a model on a bone of another one, take it off | `0x1113F0`, `0x1116B8` |
| draw it | `0x114DB0` |

`0x113020` works out where all bones are, from the middle of the body outwards. Hair, eyes and hit reactions add their own
turns there.

### A model of your own on a fighter

This is how [`attachModel`](../moddingapi/player.md#attachmodel) does it. It works in the game:

| Step | Function |
| --- | --- |
| look if the file is loaded already | `0x10E278` |
| make the textures out of the `.txd` | `0x10F1C8` |
| make the model out of the `.dff`, with those textures in use (`0x299F98`) | `0x10F368` |
| put it on the list of loaded files | `0x10E1B0` |
| make a copy for the game | `0x110828` |
| tie its bone, and make the table of bone numbers again | `0x25BBA8`, `0x10FBB0`, `0x111BE8` |
| add it to the fighter's model as a piece, with a number | `0x110D28` |
| hang it on the bone | `0x1113F0` |

- **The bone needs a number in the file:** a note `BONETAG=6` in the bone's user data. Without it the table stays empty and the game
  crashes.
- **`0x1113F0` puts the bone of the model exactly onto the other one.** To move the model away from it, change the matrix of its topmost
  bone.
- **There are two kinds of model files.** Bodies have no colours at their points, models with only one bone (the weapons) have them.
  A mix of both falls apart on the screen.

## Moves

A `.mot` file is a list of moves. Each move has lines of keys. A line belongs to one bone, and says where it is or how it is
turned at certain times. Times are in seconds, and one frame is 1/60.

`0x119290` makes a player for the moves of a model:

| Place | What is there |
| --- | --- |
| `+0x0` | bits: 1 stopped, 2 at the end, 4 mirrored, 8 again and again |
| `+0x8` | time now |
| `+0xC` | speed. 1/60 is normal, half of it is slow motion |
| `+0x10` | when the mixing with the old pose ends |
| `+0x1C` | number of the move |
| `+0x2C` | the lists it looks through |

What happens:

1. `0x1194C8` starts a move by its number. It looks in the fighter's own list first, then in the shared one (`chr/cmn`).
2. It keeps the pose of that moment. Over a few frames it mixes from there into the new move, so nothing jumps.
3. `0x11ACC8` plays one frame. Between two keys it works out the values in between (`0x11B370`).

A fighter who stands on the other side uses the same moves **mirrored**. Left and right bones change places
(`0x119BF8`), so no move is in the game twice.

When a fighter changes into the beast, the model is a different one. `0x114290` and `0x119B08` copy pose and move over, so
the beast starts exactly where the human stopped.

## Scenes

The story scenes use `.anm` files. They belong to the graphics library and run by themselves (`0x118F30`, `0x112238`).

## Textures

Models know their textures only by name. `0x121030` loads a `.txd` file and makes it the one in use, `0x121518` finds a
texture in it. The rest of the name can hold extra letters that say how to draw it.

## Fades and flashes

`0x125338` draws them once per frame:

| Function | What it does |
| --- | --- |
| `0x124FD8`, `0x125068` | fades in, fades out |
| `0x125180` | flashes the screen |
| `0x1251D0`, `0x1251F8` | leaves the last picture on the screen, so everything that moves has a trail |

## How sure is this?

This comes from reading the code. The bone numbers, the `.mot` format and the mirrored bones also work in the Blender
plugin. Hanging a model on a bone and taking it off was tried from a mod.
`0x111758` and `0x111988` set the ball around each piece of a model: the middle is a bone, the size is given. The graphics
library uses that ball to tell if the camera sees the piece.
