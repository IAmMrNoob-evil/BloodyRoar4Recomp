# Frame data

What each attack does, frame by frame, and what the game does in every frame of a fight. 60 frames are a second.

## The numbers

```
python -I tools/br4/framedata.py nag nagi.csv
```

writes a table with every attack of a fighter (`nag` is the name of the folder in `extracted/files/chr`). It opens in Excel.

| Column | |
|---|---|
| `action` | The number of the attack. The game has no names for them |
| `hit` | 1 is the first hit of the attack, 2 the second, and so on. In a mod that is `hits[0]`, `hits[1]`, see [Changing attacks](moddingapi/fighters.md#changing-the-games-attacks) |
| `first frame`, `last frame` | When it can hit |
| `damage` | What it takes, before anything that makes it stronger or weaker |
| `second damage` | How strong the hit is. The hit reaction lasts this number + 6 frames, at least 16. It also sets how far they get pushed. See [Fights](runner/fights.md) |
| `body parts` | The bones that hit |
| `animation` | The number of its move in Blender, see [Animations and moves](animations.md) |
| `animation frames` | How long the whole move is |
| `frames after the last hit` | How long until the move is over. Empty if the animation repeats or changes before that |
| `depends on conditions` | The attack can go another way, for example into the next one of a combo |

**Example:** Nagi's action 149 hits from frame 17 to 20 for 17 damage, and takes 60 frames.

- Only attacks with frames of their own are in it. Throws take health another way and are missing.
- The table shows the plain way through a move. A combo or a cancel ends it earlier.

In a mod, [`player.attack`](moddingapi/player.md#attack) has the numbers of the attack that runs, `player.startAttack(number)` starts one
(the number is `action` - 144), and `match.showBoxes = true` shows what hits.

## The game's own frame data display

The game can show frame data by itself (`0x128528`). It is in the developers' menu: DEBUG PAUSE, page GAME, line `DISP`,
value `ATK2`. The mod `dev_menus_fixed` opens that menu. It should show the last 10 attacks of a fighter:

| Column | |
|---|---|
| `H` | frames until it can hit |
| `J` | frames in which it can hit |
| `K` | frames after that, until the move is over |
| `Pw` | damage, and in brackets how strong the hit is |
| `NG` | how long a guard holds the other one: half the strength + 5, from 10 to 24 |
| `BG` | the same for the heavy guard: 3/4 of the strength + 6, from 13 to 120 |
| `DM` | how long the hit reaction lasts: strength + 6, at least 16 |
| `CT` | the same for a counter: 1.2 x strength + 6, at least 16 |

This was read in the code and not tried in the game yet.

## Where they are

A fighter's file `chr/<fighter>/0000.seq` has a table with about 700 actions at 0x30. Each is a small script, in the same language as
the stages' ones:

| Command | |
|---|---|
| `04.02 t2, N`, then `call 0xDD4` | Plays animation N: the fighter's own, or the shared one from `chr/cmn/0000.mot` |
| `31.07 first, last` | The frames in which it can hit, counted from this command |
| `31.04 bone, size` | A body part that hits |
| `31.05 damage, second` | The damage |
| `01.00 N` | Waits N frames |
| `13.06` | Waits until the animation is over |

## What the game does each frame

1. Reads the controllers (`0x106CB8`).
2. For each fighter, takes the buttons: from the controller, or from the computer (`0x12FDD8`). Then it works out what was pressed and held (`0x13F3D8`, `0x13F0B8`).
3. Runs the scripts of the fighters' actions, and counts their timers (`0x126C20`).
4. Checks hits, draws, and counts the frame.

In a fighter's memory, 256 is one frame:

| Place | |
|---|---|
| `+0x4DC` | How long the action has been going |
| `+0x4E4` | Time until the attack can hit, 0 from then on |
| `+0x4E0` | Time until it stops |
| `+0x46C` | How much one frame counts. 256 is normal speed |
| `+0x4F0`, `+0x4F8` | Damage, and how strong the hit is |

## Replays

There is no replay mod yet, but the game can do it. A fight between two computer fighters was recorded and played back in another
run, and all 4,322 frames were the same: places, health and timer. A replay needs, from the first frame of the fight on:

- the same fighters, stage and settings
- the buttons of both fighters in every frame, as they go into `0x13F3D8` (first number the fighter, second the buttons). The
  computer's come through there too
- the same random number (`0x3EDE90`) in every frame, set again before each fighter's turn (`0x1416B0`, `0x141800`, `0x142280`).
  Sparks and smoke use up random numbers as well, so setting it once at the start is not enough

Starting in the middle of a fight has not been tried. It needs everything about the fight at that moment, not only the buttons.
