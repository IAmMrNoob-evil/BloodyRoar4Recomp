# Computer opponent

**The computer plays by pressing buttons, like you.** Its fighter follows the same rules as yours. It does not get more health or damage
from being strong, it only reacts faster and more often.

Every fighter has a script of its own for this, `chr/xxx/0010.seq`.

## How strong it is

One number from 0 to 255, at match `+0x20`:

| Kind of game | Strength |
|---|---|
| COM battle | always 255 |
| survival | 12 more for each win |
| arcade | goes up from opponent to opponent, by the difficulty |

Arcade also adapts to you (`0x133CF0`, `0x1407D0`):

| What happens | Strength |
|---|---|
| you win a round | + 10, sometimes + 15 |
| you lose a round | - 10 |
| you continue | - 20 |

## What the strength changes

**To make the computer stronger or weaker, these tables are the easiest place.** They start at `0x3086C8`, have a value for every 16 points,
and are the same for all fighters.

| Table | Weakest | Strongest |
|---|---|---|
| frames it waits before it acts | 25 to 60 | 3 to 5 |
| reacts to an attack | 6% | 100% |
| guards | 0% | 91% |
| uses the heavy guard | 25% | 92% |
| lands on its feet | 0% | 88% |
| escapes | 0% | 11% to 25% |
| answers in the air | 0% | 19% |

In a mod, [`match.comStrength`](../moddingapi/match.md) changes the strength.

## How it thinks

`0x209B18` runs once per frame:

1. It **waits** for some frames and looks at what the opponent does.
2. If an attack comes, it may **react**: guard or escape.
3. If not, its script picks a move. It looks at what the opponent does and how far away they are: up to 1.5 meters, 2.5, 3.5, or further.
   There are several moves for each case, and each has its own chance.
4. It **presses the buttons** for that move.

What it thinks is kept at fighter `+0x44`:

| Place | What it is |
|---|---|
| `+0x08` | what it is doing: waiting, guarding, attacking, lying, flying |
| `+0x10` | its own row of random numbers |
| `+0x14` | the buttons it wants to press |

More: [the computer opponent in the runner](../runner/computer.md), with the table of the difficulties.
