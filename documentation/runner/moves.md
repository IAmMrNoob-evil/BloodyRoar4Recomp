# The runner: what a fighter does

What the runner is, and how the comments get into its files, is on [the menus page](menus.md). Addresses are for the US
version, `SLUS_207.95`. For the numbers of each attack see [Frame data](../frame-data.md), for the animations see
[Animations and moves](../animations.md).

## One frame of a fighter

| Step | Function |
| --- | --- |
| take the buttons | `0x13F3D8` |
| decide what to do next | `0x141760` |
| run the script of the action | the fighter's `0000.seq` |
| count its times, work out how it moves | `0x141800` |
| work out where all bones are | `0x1418B0` |
| floor, hits, walls | `0x141920` |

## How the next move is picked

`0x12DD58` asks one function after the other. The first one that knows a move wins.

| Order | What | Function |
| --- | --- | --- |
| 1 | forced: throws | `0x12ABF8` |
| 2 | getting hit | `0x12B0B8` |
| 3 | guard | `0x12B778`, `0x12BDB0` |
| 4 | thrown into the air by a hit | `0x12C010` |
| 5 | on the floor | `0x12C578` |
| 6 | during a jump | `0x12C8F8` |
| 7 | side step | `0x12C9E8` |
| 8 | running | `0x12CB58` |
| 9 | crouching | `0x12CCF0` |
| 10 | standing, walking | `0x12CD10` |
| last | attacks, they can stop most of the others | `0x12D198` |

The number of the action goes to fighter `+0x470`, the one before it is at `+0x474`. `0x126710` then starts it.

**Attacks start at 144.** Attack number N is action 144 + N.

**Action numbers are not animation numbers.** Action 30 is a side step, but animation 30 is getting up. The script of the
action says which animation it plays.

## The first actions

Seen in two recorded fights, together with the marks of the fighter:

| Action | What |
| --- | --- |
| 1 | stands |
| 2, 3 | walks forward, back |
| 4, 5, 6 | run: start, running, stop |
| 7 | hops back |
| 11 | crouches |
| 13, 14 | crouches and walks forward, back |
| 19 | gets ready for a jump or a side step |
| 20, 29 | in the air, lands |
| 30, 31 | side step |
| 35, 36 | dodge, the developers call it `ESCAPE` |
| 41, 42, 46 | poses before and after a round |
| 54, 55, 56 | guards a hit: high, middle, while crouching |
| 61 | lands on its feet |
| 64 to 69 | small and middle hit reactions |
| 79 | staggers |
| 88, 90, 91 | flies after a hit |
| 102 to 105 | lies on the floor |
| 113 to 123 | gets up |
| 126, 127 | gets out of a throw |
| 128 to 140 | big hit reactions |
| 144 and up | attacks |

## Combos and special moves

| What | Where the list is | Function |
| --- | --- | --- |
| combos: move, wait, button | fighter `+0xA64` | `0x12F630` |
| special moves: directions, then a button | fighter `+0x788` | `0x144A88` |
| throws | fighter `+0xAB4` | `0x145900` |

If both fighters throw at once, nobody is thrown.

In a mod, [`player.specialMoves`](../moddingapi/player.md#more-about-moves) lists the special moves, and
[fighters](../moddingapi/fighters.md) says how to add moves and combos of your own.

## Health and beast gauge

| Place | What |
| --- | --- |
| `+0x4C0`, `+0x4BC` | health, longest health |
| `+0x4CC`, `+0x4C8` | beast gauge, longest beast gauge |
| `+0x4A8` | damage of this frame |

`0x139DA0` takes the damage once per frame. A human fighter loses health, and the same amount goes into the beast gauge.
A fighter and its [partner](fights.md#two-fighters-on-one-side) have one set of gauges, so `0x139C38` finds out who has them.

## Changing into the beast

`0x129698` tells if the fighter changes into the beast now, `0x129ED8` puts the other model in place (0 human, 0x11 beast), and
`0x12A2F8` changes back to human, with the sound and the effect. The human, the
beast and the strongest beast each have their own model, speed, weight and boxes. The pose goes on where it was.

## The scripts of the moves

They use mostly these three groups of commands. All commands are listed in the comments of the functions.

| Group | Function | For |
| --- | --- | --- |
| `0x30` | `0x202460` | the steps of a frame |
| `0x31` | `0x202938` | attacks: boxes that hit, damage, when it can hit |
| `0x34` | `0x204108` | everything else: moving, turning, waiting, sounds, animation speed, turning invisible |

`0x204108` is so long that the runner has it in three files: `0x204108`, `0x206310` and `0x206B50`.

## How sure is this?

Two recorded fights fit this page: the order of a frame, which function picks which move, and that attacks start at 144.
After hits, floor and walls the bones are worked out a second time. The rest comes from reading the code and the scripts. The
marks at `+0x118` to `+0x130` are on [the developers' names](fighter-bits.md).
