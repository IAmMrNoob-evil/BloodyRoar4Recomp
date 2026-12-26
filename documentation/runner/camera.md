# The runner: the camera

How the game moves the camera in a fight. What the runner is, and how the comments get into its files, is on
[the menus page](menus.md). Addresses are for the US version, `SLUS_207.95`.

In a mod, use [`camera`](../moddingapi/camera.md).

There are two cameras on top of each other. The fight camera decides where to stand and where to look. The real camera
goes there and hands it over to the graphics.

## The fight camera

It is made and moved by scripts, with the commands of group `0x32` (`0x2033F0`). `0x148AB0` does one step per frame, in
one of these modes:

| Mode | Function | What it does |
| --- | --- | --- |
| 0 | `0x146270` | moved with the controller, for the developers |
| 1 | `0x1462A0` | stands still |
| 2 | `0x1466B8` | moves from one point to another, turned with the bones of a fighter |
| 3 | `0x147FB8` | the normal camera of a fight |
| 4 | `0x147398` | follows a recorded path out of a script |

`0x148A70` sets the mode.

### The normal camera

- It looks at the middle between both fighters.
- It stands to the side of the line between them, at least 1.9 meters away, and goes back when they move apart.
- It goes up when they are far apart.
- `0x147B18` picks a special view for throws, when one fighter has the bit `THROW` and the other `TDOWN`: lower or higher,
  and 30 or 60 degrees to one side. Which one is left to chance.

### Its numbers

| Place | What it is |
| --- | --- |
| `+0x04` | mode |
| `+0x30` | distance, 1 is normal |
| `+0x38` | height, 1 is normal |
| `+0x40` | tilt |
| `+0x48` | turned to the side |
| `+0x4C` | turn per frame |
| `+0x84`, `+0x88` | the two fighters it watches |
| `+0x9C` | opening angle |
| `+0xC0` | place, x y z |
| `+0xD0` | target, x y z |
| `+0x100` | shake |

Angles go from 0 to 65536 for once around. Lengths are meters.

## Shake

`0x149080` shakes the camera: to the side for a hit, up and down for a hard fall. More damage shakes it more. Every few
frames the camera goes to the other side, and each time it gets a fifth weaker.

## The real camera

Its address is kept at `0x3FFEFC` for the fight camera, and at `0x2FD970` for everything else.

| Place | What it is |
| --- | --- |
| `+0x20`, `+0x30` | wanted place and target |
| `+0x40`, `+0x44` | wanted opening angle in degrees, and tilt |
| `+0x4C` | how fast it gets there, 0 to 1; 1 is at once |
| `+0x50`, `+0x60` | place and target now |
| `+0x70`, `+0x74` | opening angle and tilt now |

`0x115858` does one step, `0x117090` hands it over to the graphics. It draws nothing that is farther than 200 meters away.

## How sure is this?

It was found by reading the code and the script `camera00.seq`. Distance, height, the modes 1 and 3 and both kinds of shake
were tried in the game and do what is written here. The modes 0, 2 and 4 and the view for throws were not.
