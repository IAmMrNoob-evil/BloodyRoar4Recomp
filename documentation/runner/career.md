# The runner: career mode

How the abilities of career mode work in a fight, and how a career is saved. What the runner is, and how the comments
get into its files, is on [the menus page](menus.md). Addresses are for the US version, `SLUS_207.95`.

## Who does what

The map, the shop and all the texts are one script, `game/g_ikusei.seq`. The names, the texts and the prices in DNA
points are in there, not in the runner. The runner does two things: it keeps the saved fighters, and it turns abilities
into settings that the fight understands (`0x151010`).

## Abilities in a fight

Every fighter has 572 bytes of settings at `+0x134`, **in every mode**. Career mode fills them with what you bought. The
other modes fill them with what every fighter has (`0x150F78`). They are filled again at the start of each round
(`0x125668`).

| Fighter | Ability | Value |
| --- | --- | --- |
| `+0x1C0` | Ground Damage Bonus | 384, is 1.5 times |
| `+0x1C4` | Air Damage Bonus | 384 |
| `+0x1C8` | Punch Damage Bonus | 384 |
| `+0x1CC` | Kick Damage Bonus | 384 |
| `+0x1D0` | Beast Damage Bonus | 384 |
| `+0x1D4` to `+0x1E4` | Stall Increase: ground, air, punch, kick, beast | 320, is 1.25 times |
| `+0x1E8` | Scratch Damage Bonus | 512, is 2 times |
| `+0x23C` | Wider Throw Window | 512 |
| `+0x240` | Throw at Cancel Point | 1 |
| `+0x2B0` | Human Mode | 1 |
| `+0x2B4` | Beast Mode | 1 |
| `+0x2B8` | Hyper Beast Mode | 1 |
| `+0x2D0` | Hyper Jump | 1 |
| `+0x2D4` | Air Cancel | 1 |
| `+0x2D8` | Weight Up, 2 times | 1 |
| `+0x2DC` | Weight Down, half | 1 |
| `+0x2E0` | Faster Human Form, 1.5 times | 1 |
| `+0x2E4` | Faster Beast Form, 1.5 times | 1 |
| `+0x2E8` | Faster Hyper Beast Form, 1.5 times | 1 |

0 is off for all of them.

A mod can give a fighter an ability in a normal fight with [`player.abilities`](../moddingapi/player.md#abilities). To write the
settings yourself, do it after the round has started, because the start of a round sets them again. Weight and speed are the exception: the fighter takes them when
it gets its form (`0x129ED8`), so write those right after `0x125668`.

In a normal fight this was tried: weight up made 500 into 1000, weight down 650 into 325, and the faster human form made 256
into 384, only as a human. The damage bonuses took more health away.

The number of an ability is its place in this list: `+0x170` + number x 4. So 80 is Human Mode and 81 is Beast Mode.

## Saved fighters

The saved fighters are in one block, its address is at `[0x4007AC]`. Each one is 2296 bytes:

| Place | What it is |
| --- | --- |
| `+0x00` to `+0x04` | three small numbers, -1 is empty; the second is the fighter |
| `+0x08` | DNA points that are left |
| `+0x0C` | all DNA points so far: 5000 unlock Long, 10000 Shina, 30000 Kohryu, 50000 Uranus, 100000 Ryoho & Dragon |
| `+0x10` | the place on the map |
| `+0x18` | the settings of the table above, 572 bytes |
| `+0x254` | 50 rows of 5 numbers, for the map |
| `+0x448` | 50 rows of 12 numbers, for the map |

The career that is being played is in the session, from `0x3FFE84` on.

## How sure is this?

Weight up and down, the faster human form and the damage bonuses on the ground were tried in a normal fight. The rest was not. The numbers and places come from the code. The code has no names for the settings:
the names come from the list in the script, which has the same order. Weight, speed and scratch damage are certain,
because the code shows what they change. The first ten rows are certain too: `0x135AE0`, which does
everything of one hit, uses them in just these cases.
