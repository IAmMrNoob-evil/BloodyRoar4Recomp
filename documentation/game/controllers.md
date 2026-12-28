# Controllers

## The way of a button

1. `0x106CB8` reads both controllers, once per frame. Menus use this directly.
2. A fighter asks its controller, or its [computer player](computer.md) (`0x12FDD8`).
3. The buttons are turned into **fight buttons** (`0x13EDA8`).
4. If the fighter looks to the left, left and right change places (`0x13F3D8`). So "forward" is always the same number.
5. The game keeps how long each button is held, and the last 16 inputs, for [special moves](fighters.md#special-moves).

**The computer presses the same buttons.** From step 3 on the game does not know who plays.

## A controller

Four times 76 bytes from `0x3EE140`, but only the first two are used.

| Place | What it is |
|---|---|
| `+0x08`, `+0x0C` | held in the last frame, held now |
| `+0x10`, `+0x14` | pressed in this frame, let go in this frame |
| `+0x18` | pressed, and again and again while held. Menus use it |
| `+0x1E` to `+0x24` | the sticks |

| Number | Button | Number | Button |
|---|---|---|---|
| 1, 2 | L2, R2 | 256, 2048 | SELECT, START |
| 4, 8 | L1, R1 | 512, 1024 | L3, R3 |
| 16, 32 | triangle, circle | 4096, 8192 | ↑ → |
| 64, 128 | X, square | 16384, 32768 | ↓ ← |

Several at once are added together: L1 and R1 is 12.

## Fight buttons

A fighter does not know square or X, only these:

| Number | Fight button |
|---|---|
| 1, 2 | forward, back |
| 4, 8 | up, down |
| 16, 32, 64 | punch, kick, beast |
| 640 | guard |
| 2048, 4096 | S STEP, B STEP |

The button setup in the options says which button is which. It is at `0x3FEE8C`, 16 bytes for each player.

## Written inputs

The [modding API](../moddingapi/inputs.md) writes them like this:

| Input | Stick |
|---|---|
| `236P` | ↓ ↘ → + punch |
| `214P` | ↓ ↙ ← + punch |
| `5P` | • + punch, the stick in the middle |

## Vibration

`0x125A80` and `0x125B18` shake the controller of a fighter, more for more damage. Nothing happens for a computer fighter.

More functions: [controllers in the runner](../runner/controllers.md).
