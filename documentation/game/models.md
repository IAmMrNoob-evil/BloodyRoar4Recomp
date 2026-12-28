# Models and animations

## Files

| Ending | What it is |
|---|---|
| `.dff` | model |
| `.txd` | its pictures (textures) |
| `.bsp` | world, the solid part of a stage |
| `.mot` | many animations in one file, for fights |
| `.anm` | one animation: a scene, or only a pose |
| `.bone` | bones |

These are files of RenderWare, the graphics library that the game uses. Only `.mot` is the game's own.

The easiest way to look at them or change them is [Blender](../animations.md).

## A model in memory

`0x110828` makes a copy of a loaded model for the game:

| Place | What it is |
|---|---|
| `+0x4C` | skeleton |
| `+0x58` | table of the bone numbers |
| `+0x60`, `+0x64` | how many bones, and the bones, 224 bytes each |
| `+0xF0` | direction |
| `+0x120` | place |

`0x113020` works out all bones, from the middle of the body outwards. `0x114DB0` draws the model.

**Bones have numbers.** 3 is the hip, 6 the head and 10 the right hand, for every fighter. That is why one animation, one hit box or one
effect works with all of them. **If you change a skeleton, keep the numbers.** The list is on
[the developers' names](../runner/fighter-bits.md#bones).

## Playing an animation

A player (`0x119290`) plays animations on a model:

| Place | What it is |
|---|---|
| `+0x00` | switches: 1 stopped, 2 has ended, 4 mirrored, 8 again and again |
| `+0x08` | time in seconds |
| `+0x0C` | how much is added each frame, normally 1/60. **Change this for faster or slower** |
| `+0x10` | when the mixing with the pose before ends |
| `+0x1C` | number of the animation |

1. `0x1194C8` starts one by its number. It looks in the fighter's own file first, then in the shared one, `chr/cmn/0000.mot`.
2. For a few frames it mixes from the old pose into the new one, so nothing jumps.
3. `0x11ACC8` goes on for one frame. Between two keys it works out what lies in between.

**No animation is in the game twice.** A fighter on the other side plays the same one mirrored: left and right bones change places.

## Hair, clothes and eyes

Bones from number 90 on are loose: hair, clothes and tails. Every frame `0x1BFE38` turns the head and eyes to the other fighter, makes the
fighter blink and lets the loose bones swing. The wind of the stage moves them too (`0x1C1590`).

Each fighter has code of its own for this, for each costume, with the bone numbers written into it.

## Shapes that touch

Fights do not use the model you see. The game tests simple shapes that nobody sees and that are tied to the bones: balls, boxes, and
balls drawn out from their last place. Hits, walls and the floor all work like this (`0x11D840`).

`match.showBoxes = true` in a mod shows them.

More functions: [models in the runner](../runner/models.md).
