# stage

The stage of the fight that runs: its walls, light, fog, wind and moving things. The list of stages, and new ones, are in
[`stages`](stages.md).

```cpp
events.matchStart([] {
    stage.fog.color = colors.red;
    stage.fog.start = 5;
    stage.fog.full = 25;
});
```

| Name | Type | | |
|---|---|---|---|
| `wind` | `float` | read, change | Moves hair and clothes. The stages use 0.4 to 1, and it goes up and down by itself |
| `ceiling` | `float` | read, change | The height nobody gets above, in meters. Mostly 6 over the floor. 0 until a fighter has jumped or you set it. What you set lasts until the match is left |
| `floorHeight` | `float` | read | |

| Method | |
|---|---|
| `floorAt(x, z)` | The height of the floor at one place, 0 if there is none. Not in drawing functions |
| `hideThings()`, `showThings()` | What moves or stands around: trains, cars, steam, glows, and on some stages nearly everything you see |

## stage.light

| Name | Type | | |
|---|---|---|---|
| `color` | `Color` | read, change | The main light on the fighters |
| `shadow` | `float` | read, change | How dark the shadows are, 0.3 is normal |

`stage.light.add(place, color, reach)` adds a light. `reach` is how many meters it goes, 8 without it:

```cpp
AddedLight lamp = stage.light.add({0, 2, 0}, colors.red, 5);
lamp.place = match.players[0].position;
lamp.remove();
```

`place`, `color` and `reach` can be changed. It lights **the fighters only**: the light on the scenery is painted on. Up to 3 count for one
fighter. They stay until you remove them or the match is left.

## stage.fog

| Name | Type | | |
|---|---|---|---|
| `color` | `Color` | read, change | |
| `start` | `float` | read, change | How many meters from the camera it starts |
| `full` | `float` | read, change | Where you see nothing else any more |

## Walls

`stage.walls`:

| Name | Type | | |
|---|---|---|---|
| `list` | list of `Wall` | read | `stage.walls.list[0]` and so on. Those of both parts of the stage |
| `count` | `int` | read | 0 outside a fight |
| `part` | `int` | read | 1 where the fight starts, 2 behind the broken wall |
| `hasOtherPart` | `bool` | read | Stages 2, 3, 5, 6 and 8, and copies of them |

| Method | |
|---|---|
| `breakOut()` | To the other part of the stage, as if a wall had broken. `false` if there is none |
| `reset()` | Makes damaged and broken walls whole again |

### Wall

| Name | Type | | |
|---|---|---|---|
| `health` | `int` | read, change | 256 in the game |
| `damage` | `int` | read, change | What it has taken so far |
| `type` | `WallType` | read, change | See below |
| `broken` | `bool` | read | |

| | |
|---|---|
| `WallType::Solid` | Takes damage, but never breaks |
| `WallType::Breakable` | Breaks when a strong hit brings the damage to its health. Only use it on a stage with another part |
| `WallType::Untouchable` | Takes no damage |

In training no wall breaks.

Only a **strong** hit breaks a wall, one that sends a fighter flying into it. Light ones stop 1 short.

```cpp
// every hit into a wall counts ten times
events.wallHit([](WallHit &hit) { hit.damage *= 10; });
events.wallBreak([] { print("through the wall!"); });
```

Where the walls are is in the stage's file `0000.seq`. The [Blender plugin](../../tools/blender/README.md#walls) can move them.

**Example:** `weak_walls`.
