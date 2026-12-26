# camera

The camera of the fight.

```cpp
camera.distance = 1.5f;   // further away
```

| Name | Type | | |
|---|---|---|---|
| `distance` | `float` | read, change | 1 is normal, 2 twice as far |
| `height` | `float` | read, change | 1 is normal |
| `tilt` | `float` | read, change | Leans the picture to one side, in degrees |
| `angle` | `float` | read, change | How much you see, in degrees. A normal fight has 47.5 |
| `point` | `CameraPoint` | read | Where it is now and what it looks at |
| `mode` | `int` | read, change | The game's own: 0 moved with the controller, 1 stands still, 2 from point to point, 3 normal, 4 a recorded path |

What you set stays until the match is left. Outside a fight all of them are 0.

| Method | |
|---|---|
| `shake()` | Like at a hard hit |
| `playPath(points, frames)` | Your own camera move, then back to normal |
| `look(point)` | It stands there until the next `look`, `playPath` or `release` |
| `release()` | Back to the normal camera |

Each point of a path is a `CameraPoint`: `place`, `target` (what it looks at), and if you want `angle` and `tilt`.

```cpp
events.roundStart([] {
    camera.playPath({{{-4, 1, 3}, {0, 1, 0}},
                     {{ 0, 3, 5}, {0, 1, 0}},
                     {{ 4, 1, 3}, {0, 1, 0}}}, 180);
});
```

Call `look` every frame with a new place and you fly the camera yourself.

**Example:** `freecam`.
