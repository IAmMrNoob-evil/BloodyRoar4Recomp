# The runner: the computer opponent

What the runner is, and how the comments get into its files, is on [the menus page](menus.md). Addresses are for the US
version, `SLUS_207.95`.

## The short version

- The computer plays by pressing buttons, like a player. Its fighter follows the same rules as yours.
- Every fighter has its own script for this: `chr/<fighter>/0010.seq`.
- One number from 0 to 255 says how strong the computer is. It is at `0x3FEF20`, the fight's copy is at match `+0x20`.
- The strength does not change health or damage. It changes how fast and how often the computer reacts.

## Where the strength comes from

| Mode | Strength |
| --- | --- |
| COM battle | always 255 |
| survival | 12 more for each win |
| arcade | its own start number for each opponent, see below |

In arcade the difficulty option picks a row (table at `0x2FE988`):

| Difficulty | Opponent 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 and later |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | 0 | 16 | 32 | 48 | 64 | 80 | 96 | 112 | 128 |
| 2 | 0 | 16 | 48 | 64 | 80 | 96 | 112 | 128 | 144 |
| 3 | 0 | 32 | 48 | 64 | 96 | 112 | 128 | 144 | 160 |
| 4 | 0 | 32 | 64 | 96 | 112 | 128 | 144 | 160 | 176 |
| 5 | 0 | 48 | 80 | 112 | 128 | 144 | 160 | 176 | 192 |
| 6 | 0 | 64 | 96 | 128 | 144 | 160 | 176 | 192 | 208 |
| 7 | 48 | 96 | 128 | 144 | 160 | 176 | 192 | 224 | 240 |
| 8 | 64 | 128 | 160 | 192 | 224 | 240 | 240 | 240 | 240 |

The game also adapts to you (`0x133CF0`, `0x1407D0`):

- You win a round: 10 more, or 15 more after one kind of win.
- You lose a round: 10 less.
- You continue: 20 less.

At the start of a fight the strength is put back between the opponent's start number and 31 above it. After a continue
it may also be up to 50 below it.

## What the strength changes

Every 16 points of strength are one step in these tables (from `0x3086C8`). They are the same for all fighters.

| Table | Strength 0 | Strength 128 | Strength 255 |
| --- | --- | --- | --- |
| frames it waits before it acts | 25 to 60 | 6 to 21 | 3 to 5 |
| reacts to an attack | 6% | 75% | 100% |
| guards | 0% | 63% | 91% |
| uses the heavy guard | 25% | 69% | 92% |
| lands on its feet | 0% | 56% | 88% |
| escapes | 0% | 1% to 2% | 11% to 25% |
| answers in the air | 0% | 8% | 19% |

These chances are checked again and again while something happens, so the real numbers in a fight are higher.

## How it thinks

`0x209B18` runs once per frame. It keeps its state at brain `+0x8`, and the brain is at fighter `+0x44`:

| State | What it does |
| --- | --- |
| 0, 1 | waits, and looks at what the opponent does |
| 2, 3 | does nothing for now, or guards |
| 4 | a last short wait |
| 5 | the script picks a move and presses its buttons |
| 6, 7 | thrown, on the floor or about to fall |
| 8 | flying after a hit |

In state 5 the script looks at two things: what the opponent does, and how far away it is. The distances end at 1.5, 2.5
and 3.5. Then it picks one of several moves at random, and each move has its own chance.

It also sees things that you fire: `0x1568C0` finds the nearest one, up to 100 meters away.

**Its random numbers** come from a row of its own, at brain `+0x10` (`0x12FE38`, `0x12FE90`). It takes the start of that row
once from the game's random number, when it is made for a match (`0x12FD08`), and keeps only 8 bits of it. So there are 256
possible rows. With the same start and the same [random numbers of the game](basics.md), a fight between two computers goes the same way
again; the example mod `unrandomizer` does that.

The commands of these scripts are group `0x37` (`0x207B58`). They ask for distance, height, health and beast gauge, wait,
and hold or press buttons. All known ones are listed in the comments of that file.

## Ideas for mods

- [`match.comStrength`](../moddingapi/match.md) makes the computer weaker or stronger in any mode. Set it again after each round, the
  game sets it back. It is match `+0x20`.
- The tables from `0x3086C8` can be changed too, for example for a computer that never guards.
- The buttons the computer wants to press are at brain `+0x14`.

## How sure is this?

The first idea was tried in a COM battle. With strength 255 the computer guarded 6 of 8 attacks, with 0 none of 3. It also
waited more: 60% of the time in the states 0, 1 and 4, against 44%. That is one short fight, so the numbers are only rough. The
random numbers were tried too: the same COM battle six times, equal in all of its 5,580 frames. A COM battle does start with 255. The states 6 and 8 were not seen.

The rest comes from reading the code and the scripts. The tables are copied from the game. The names of the tables are the
developers' own, from text that is still in `0x209B18`. About 80 of the 241 commands are questions about flags of a fighter. The
names of those flags are on [the developers' names](fighter-bits.md).
