# Effects

## The kinds

`0x1692D8` gets memory for all of them when a fight starts, for a fixed number of each:

| Kind | At once |
|---|---|
| particles, like dust and sparks | 1280, from 120 sources |
| effects made of several parts | 60 |
| trails behind arms and legs | 32 |
| bands and trails with a picture | 24 each |
| jagged lines | 20 |
| auras | 14 |

**When all places of a kind are taken, a new one just does not appear.** The game does not stop.

## Where they come from

| What | Where it is |
|---|---|
| effects that all fighters share | `chr/cmn/1000.seq`, `1100.seq` |
| those of one fighter | `chr/xxx/1000.seq` |
| particles | `2000.par` of the fighter, the stage or `chr/cmn` |

The script of a move starts most of them. The sparks of a hit are made by the program, in the same frame as the hit (`0x18FFB8`).

Effects made of several parts have a small language of their own, in 19 groups. The table at `0x2FF260` says which function does which
group.

## Things that fighters fire

They do not belong to the body, so they have functions of their own. There is room for 200, in five kinds:

| Kind | What it is |
|---|---|
| 0, 1, 2 | flies |
| 3 | falls, and can bounce |
| 4 | only an effect of the fighter |

The script of the fighter makes one with group `0x3D` (`0x200ED0`) and sets its speed, size, direction and how long it can hit.
`0x153188` moves them, and `0x154C90` does their hits, much like [those of a fist](hits.md).

## Flashes and trails of the picture

| Function | What it does |
|---|---|
| `0x124FD8`, `0x125068` | fades in, fades out |
| `0x125180` | flashes the screen |
| `0x1251D0` | leaves the last picture on the screen, so everything that moves has a trail |

In a mod, use [`effects`](../moddingapi/effects.md). More functions: [effects in the runner](../runner/effects.md).
