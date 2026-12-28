# Menus and saving

## What a menu is made of

**Nearly every menu is a script**, for example `game/g_title`. The program has no "main menu" function. It gives the scripts their pieces:

| What | Function |
|---|---|
| pictures, texts and numbers | group `0x1E`, `0x20E830` |
| moving, turning, blinking, colors | groups `0x1F` to `0x21` |
| variables, jumps, sums | groups `0x1D`, `0x22`, `0x23` |

A piece is 440 bytes. The script only says "go to this place in 20 frames", and `0x20CA78` moves and draws all pieces in every frame. The
health bars in a fight are made the same way.

These menus are in the program itself:

| Menu | Function |
|---|---|
| name entry | `0x1A6530` |
| START MENU, GAME MENU, DEBUG PAUSE of the developers | `0x100628`, `0x13B620`, `0x14C0D0` |
| an old fighter select that nothing starts any more | `0x14F4D0` |

In a mod, use [`menus`](../moddingapi/menus.md).

## Options

They start at `0x3EFD10`:

| Place | What it is |
|---|---|
| `+0x04` | difficulty, 0 to 7 |
| `+0x06` | 1 stereo, 0 mono |
| `+0x0A`, `+0x0C` | volume of effects and music |
| `+0xA0` | attack level, 0 to 7: [the health of the fighters](fights.md#health-of-a-fighter) |
| `+0xA2` | rounds to win |
| `+0xA6` | time: 0 to 3 are 20, 40, 60 and 90 seconds, 4 is no limit |

## Hidden fighters

What is unlocked is kept from `0x3FFE58` on, 4 bytes each: Kohryu, Uranus, Shina, Long, Ryoho & Dragon.

In career mode they are unlocked by all the DNA points you ever got:

| DNA points | Fighter |
|---|---|
| 5,000 | Long |
| 10,000 | Shina |
| 30,000 | Kohryu |
| 50,000 | Uranus |
| 100,000 | Ryoho & Dragon |

## Career

The map, the shop, the texts and the prices are all in the script `game/g_ikusei`. The program only keeps the saved fighters and turns what
you bought into [abilities](fighters.md#abilities) (`0x151010`). More: [career in the runner](../runner/career.md).

## The memory card

There are two saves:

| Save | Size | What is in it |
|---|---|---|
| `BASLUS-20795game` | 2,984 bytes | options, button setup, unlocked fighters, movies, 4 rankings of 10 places, what each fighter did |
| `BASLUS-20795ikusei` | 18,372 bytes | career: 8 fighters |

Each one begins with the sum of all the numbers after it. If the sum is wrong, the game says that the data is damaged. **So somebody who
changes a save by hand has to work out the sum again.**

The scripts `cmn/mcard_*` ask the questions and do the saving. What is where in the save is on
[menus in the runner](../runner/menus.md#the-save-file).
