# world

3D shapes and models of your own at places in the stage. They stay where they are when the camera moves, and a fighter or a wall that is
nearer covers them.

```cpp
events.drawInWorld([] {
    const Position place = match.players[0].position;
    world.ring({place.x, 0.02f, place.z}, 0.6f, colors.blue);        // a ring on the floor around player 1
    world.box({0, 0.5f, -2}, 1, colors.orange);                      // a box of one meter
});
```

It works with every renderer, and only in a fight. The life bars and texts are always in front.

## Places

A `Position` is `{x, y, z}` in meters. **y goes up**, and the floor is at 0 on most stages ([`stage.floorAt`](stage.md) tells you). The
fighters start at `{-1, 0, 0}` and `{1, 0, 0}`, and `{0, 0, -3}` is behind them as the camera sees it at the start.

## Shapes

They only work in `events.drawInWorld`, which runs for every picture of a fight. What you draw is gone in the next picture.

| Method | |
|---|---|
| `line(from, to, color)` | A thin line |
| `box(place, size, color, turn)` | A box. `place` is its middle. `size` is one number, or `{wide, high, deep}`. `turn`: how far it is turned around, in degrees |
| `outline(place, size, color, turn)` | Only the edges of a box |
| `ball(place, radius, color)` | A ball |
| `disc(place, radius, color)` | A round spot that lies flat, for marks on the floor |
| `ring(place, radius, color, width)` | Only the edge of a disc. `width` is 0.05 if you leave it out |
| `triangle(a, b, c, color)` | A triangle, to be seen from both sides. Everything else can be made out of them |

- **See-through:** give the [color](drawing.md#colours) an opacity, like `Color{255, 0, 0, 100}`.
- **On the floor:** put `disc`, `ring` and `line` a little higher than the floor, 0.02 is enough. At the same height the two mix and flicker.
- The color can be left out, then it is white. So can everything after it.

| Property | Type | |
|---|---|---|
| `world.inFront` | `bool` | Set it to `true`, and nothing covers the shapes that come after it in this function |

```cpp
events.drawInWorld([] {
    world.inFront = true;
    world.outline({0, 1, -3}, {1, 2, 1}, colors.green);              // to be seen through everything
});
```

**How many?** Roughly 20 balls, 300 boxes or 3000 lines at a time. When the picture is full, the rest is left out and the log says so once.

## Models

```cpp
static WorldModel crate;

void start()
{
    events.matchStart([] {
        crate = world.addModel("crate.obj", {2, 0, -3});
        crate.turn = {0, 45, 0};
    });
}
```

`world.addModel(path, place)` puts a model from your mod's folder into the stage. It is an `.obj` with its `.mtl` and pictures, made the same
way as for [`attachModel`](player.md#attachmodel): one unit is a meter, up is Y, at most 4000 triangles. You get a `WorldModel`:

| Name | Type | | |
|---|---|---|---|
| `place` | `Position` | read, change | Where the middle of its file (0, 0, 0) is |
| `turn` | `Position` | read, change | In degrees: `x` nods forward, `y` turns around, `z` leans to the side |
| `size` | `float` | read, change | 1 is as big as in its file |
| `shown` | `bool` | read, change | `false` hides it. Also `false` when it is gone |
| `remove()` | | | Takes it away for good |

- Add it once, in `events.matchStart` for example, and not in `drawInWorld`. It stays until the match is left.
- To move it, set `place` or `turn` in `events.everyFrame`.
- The same file can be there many times. It is loaded only once.
- **It is only to look at:** fighters walk through it, and it has no shadow. What stops fighters are the [walls](stage.md) of the stage.

**Example:** `stage_shapes`.

Messages in the log are in [when something goes wrong](problems.md).
