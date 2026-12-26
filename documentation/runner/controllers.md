# The runner: controllers

How a button press gets from the controller to a fighter, and which of the game's functions do it. What the runner is,
and how the comments get into its files, is on [the menus page](menus.md). Addresses are for the US version, `SLUS_207.95`.

In a mod, use [`controllers`](../moddingapi/controllers.md) for the controllers and [`player.input`](../moddingapi/player.md#input) for a
fighter's buttons. To save the button presses, see [recording](../moddingapi/recording.md).

## The way of a button

| Step | Function |
| --- | --- |
| 1. Read both controllers, once per frame | `0x106CB8`, `0x106850`, `0x1061F8` |
| 2. Fighter: ask the controller, or the computer player | `0x12FDD8` |
| 3. Turn controller buttons into fight buttons | `0x13EDA8` |
| 4. Change left and right if the fighter looks the other way, then work out pressed and let go | `0x13F3D8` |
| 5. Keep how long each button is held | `0x13F0B8` |
| 6. Keep the last 16 inputs, for moves with several directions | `0x13F280` |

`0x1416B0` does steps 2 to 6 for one fighter. Menus stop after step 1.

## One controller in memory

Four times 76 bytes, from `0x3EE140`. Only the first two are used. At `0x3EE270` is the sum of all.

| Offset | What |
| --- | --- |
| `+0x08`, `+0x0C` | held in the last frame, held now |
| `+0x10`, `+0x14` | pressed in this frame, let go in this frame |
| `+0x18` | pressed, and again and again while held (menus) |
| `+0x1E` to `+0x24` | left stick x, y, right stick x, y; 0 = in the middle |
| `+0x26`, `+0x27` | small motor, big motor |
| `+0x44` | 0 fine, -1 just pulled out, 1 still out |

| Number | Button | Number | Button |
| --- | --- | --- | --- |
| 1 | L2 | 256 | SELECT |
| 2 | R2 | 512 | L3 |
| 4 | L1 | 1024 | R3 |
| 8 | R1 | 2048 | START |
| 16 | triangle | 4096 | up |
| 32 | circle | 8192 | right |
| 64 | X | 16384 | down |
| 128 | square | 32768 | left |

## Fight buttons and the button setup

A fighter does not know square or X. It only knows these:

| Number | Fight button |
| --- | --- |
| 1, 2 | right, left (change places when the fighter looks the other way) |
| 4, 8 | up, down |
| 16 | punch |
| 32 | kick |
| 64 | beast |
| 640 (128 + 512) | guard |
| 2048 | S STEP |
| 4096 | B STEP |

The button setup says what each of the 8 buttons stands for. It is at `0x3FEE8C`, 16 bytes for each player, 2 bytes
for each button. `DEFAULT` in the menu sets this:

| Button | Stands for |
| --- | --- |
| square | punch (16) |
| X | guard (640) |
| circle | beast (64) |
| triangle | kick (32) |
| L1 | nothing (0) |
| L2 | S STEP (2048) |
| R1 | guard (640) |
| R2 | B STEP (4096) |

Numbers can be added: P+K is 48, P+K+B is 112.

## Vibration

| Function | What it does |
| --- | --- |
| `0x106DC0` | on, off, stop, or a test |
| `0x106EB0` | runs one motor for some frames |
| `0x106F08` | runs both |
| `0x125A80`, `0x125B18` | the same for a fighter; nothing for computer fighters |

## How sure is this?

It was found by reading the code, not by trying every part in the game.
