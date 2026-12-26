# The runner: stages and walls

What happens in a stage: walls that break, the floor, light, fog and shadows. What the runner is, and how the comments
get into its files, is on [the menus page](menus.md). Addresses are for the US version, `SLUS_207.95`.

The things that move in a stage, like cars and the train, are on [effects](effects.md).

To change walls in a mod, use [stage.walls](../moddingapi/stage.md#walls). To add a stage, see [stages](../moddingapi/stages.md).

## Who does what

Each stage has its own script, `stg/<stage>/0000.seq`. The script says where the walls are, which music plays and what
happens when a wall breaks. The runner has the parts that all stages share. The scripts call them with the commands of
group `0x33` (`0x203BB0`).

## Walls

A stage has 4 or 8 walls, 64 bytes each. The stage object is at `[0x3FFE24]+0x30`, its walls are at `+0x7C`.

| Place in a wall | What it is |
| --- | --- |
| `+0x00` | kind, see below |
| `+0x0C` | health, 256 in all stages |
| `+0x0E` | damage so far, -1 is broken |
| `+0x30` | how far it swings after a hit |

| Bit in the kind | What it means |
| --- | --- |
| `0x8` | cannot be hurt |
| `0x40` | takes damage, but never breaks |
| `0x800` | leads to the other part of the stage |

`0x14A8E0` gives damage to the walls that are touched. A normal hit stops one point before the wall breaks. Only a
strong hit can break it. When a wall breaks that leads to the other part, the runner only tells everybody about it. The
script of the stage does the rest: the fall, the camera, the new walls.

A fighter who is thrown into a wall loses health too, see [fights](fights.md).

Bits in the stage object (`[0x3FFE24]+0x30`): `0x1000` walls cannot break, `0x2000` walls take no damage. Training sets both.

## Boxes

The game finds out what touches what with simple shapes tied to bones: balls, boxes, and balls that are drawn out from
where they were in the last frame, so that a fast punch cannot jump over something. Walls, floor and hits all use them.

| Function | What it does |
| --- | --- |
| `0x11C4F8` | makes a set of shapes |
| `0x11C890` | ties them to the bones of a model |
| `0x11D018` | moves them to where the bones are now |
| `0x11D840` | tests one shape against a whole list |
| `0x11D190` | adds up all touches, to push a fighter out |
| `0x11D520` | finds the floor below a place |

## Floor and ceiling

The floor is not the ground you see. It is flat boxes nobody sees, in the set of shapes at `+0x88` of the stage object. Past their edge a fighter falls.

| Function | What it gets |
| --- | --- |
| `0x14A5B0` | height of the floor of the stage |
| `0x14A5F8` | height of the floor at one place |
| `0x14A550` | the height nobody can jump above |
| `0x14A5D0` | center of the stage |

## Light, fog and shadows

They are set by the stage scripts with group `0x1A` (`0x1FD4F0`).

- Lights come from one direction, from all sides, or from a point. There is also a flash that gets weaker. They only color
  fighters and loose things like crates, not the scenery.
- Fog has a color (`0xAARRGGBB`), a distance where it starts and one where it is full.
- A shadow is a picture: the model is drawn in one color as seen from the light (`0x1228E8`), and that picture is laid on
  the floor (`0x1229F8`).

## Parts that hide

A camera behind the arena would see the back of the scenery. `0x14AFF8`, `0x14B5E0` and `0x14B9A8` hide such parts, by
the direction the camera looks in.

## How sure is this?

The walls were tried in the game: health, damage and kind can be read and changed. So were the color of the lights, the color
and distance of the fog, and how dark the shadows are (`0x2FDD10`, normal is 0.3), all in stage 1. The rest was found by reading the
code and the scripts.
