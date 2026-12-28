# Stages and camera

## Files of a stage

| File | What it is |
|---|---|
| `stg/nnn/0000.seq` | the script that builds the stage: walls, light, fog, music |
| `stg/nnn/0100.seq` | things that move in it |
| `stg/nnn/*.bsp`, `*.dff`, `*.txd` | world, models, pictures |
| `stg/nnn/2000.par` | particles |
| `stg/nnn/3000.cfg`, `.wfp` | sounds |

There are eleven stages, 1 to 11.

## A stage in memory

Its address is at match `+0x30`.

| Place | What it is |
|---|---|
| `+0x7C` | the walls, 4 or 8, 64 bytes each |
| `+0x88` | the floor |

**Walls** have 256 points of health. `0x14A8E0` takes some when somebody touches one. A normal hit stops one point before the wall breaks:
**only a strong hit can break it**. Some walls cannot break, and some lead to another part of the stage. The program only says that such a
wall broke, and the script of the stage does the rest: the fall, the camera, the new walls. In training walls do not break.

**The floor** is not the ground you see. It is flat boxes that nobody sees, and past their edge a fighter falls.

**Hidden parts:** behind the arena you would see the back of the scenery. So the game hides those parts, by the direction the camera looks
in (`0x14AFF8`).

In a mod, use [`stage`](../moddingapi/stage.md) for walls, light and fog, and [stages](../moddingapi/stages.md) for a stage of your own.

## Things that move

`0100.seq` makes them, one command each: the train of stage 8, the cars of stage 4, the huge fish of stage 6, lanterns, steam, paper that
flies away. Each one is a task. The whole list is on [effects in the runner](../runner/effects.md#things-in-the-stages).

## Light and fog

The script of the stage sets them with group `0x1A` (`0x1FD4F0`).

- **Light** only colors fighters and loose things like crates. The scenery keeps its own colors.
- **Fog** has a color, a distance where it starts and one where it is full.
- **A shadow** is a picture: the fighter is drawn in one color as seen from the light (`0x1228E8`), and that is laid on the floor.

## The camera

There are two, one behind the other. The **fight camera** decides where to stand. The **real camera** follows it, at once or more slowly,
and is used for drawing.

`0x148AB0` runs the fight camera every frame. It has five kinds:

| Kind | What it does | Function |
|---|---|---|
| 0 | moved with the controllers, for the developers | `0x146270` |
| 1 | stands still | `0x1462A0` |
| 2 | goes from one point to another, turned with the bones of a fighter | `0x1466B8` |
| 3 | **follows the fight** | `0x147FB8` |
| 4 | follows a path out of a script | `0x147398` |

Kind 3 looks at the middle between both fighters and stands to the side, at least 1.9 meters away. The further apart they are, the further
back and up it goes. For throws it picks one of several special views by chance (`0x147B18`).

| Place in the fight camera | What it is |
|---|---|
| `+0x04` | kind |
| `+0x30`, `+0x38` | distance and height, 1 is normal |
| `+0x9C` | angle of view |
| `+0xC0`, `+0xD0` | where it is, what it looks at |

`0x149080` shakes it: to the side for a hit, up and down for a hard fall, more for more damage.

In a mod, use [`camera`](../moddingapi/camera.md). More functions: [camera](../runner/camera.md) and
[stages](../runner/stages.md) in the runner.
