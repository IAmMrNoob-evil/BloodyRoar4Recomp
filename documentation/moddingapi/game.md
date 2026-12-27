# global, game, misc

Where the player is in the game, and things of the game as a whole.

```cpp
events.screenChange([] {
    if (global.screen == Screen::CharacterSelect)
        print("choosing fighters for ", global.mode);
});
```

## global

| Name | Type | | |
|---|---|---|---|
| `screen` | [`Screen`](#screen) | read | The screen the game is on |
| `mode` | [`Mode`](#mode) | read | The mode, while choosing fighters and fighting |
| `modFolder` | `std::string` | read | Your mod's folder, with a `\` at the end. Keep your own files there |
| `memoryCardFolder` | `std::string` | read | The folder that is memory card 1 |
| `gameId` | `std::string` | read | `SLUS_207.95` |

## game

| Name | Type | | |
|---|---|---|---|
| `options` | [`Options`](#gameoptions) | read, change | What the player set on the game's options pages |
| `frames` | `uint64_t` | read | Counts up all the time, 60 a second |
| `memory` | `int` | read, change | How much memory the game has, in MB, see [below](#more-memory) |
| `freeMemory` | `float` | read | How much of it is free, in MB |
| `rawState`, `rawPhase`, `rawMode` | `int` | read | The game's own numbers behind `global.screen` and `global.mode` |

| Method | |
|---|---|
| `random(from, to)` | A random number, `from` and `to` included. Not in `start()` and drawing functions, there it only gives `from` |
| `randomSeed(number)` | The same number gives the same "random" numbers after it |
| `replaceGFiles(name, path)` | One of the game's files out of your mod's folder, see [game files](game-files.md) |

## More memory

A PS2 has 32 MB, and the game loads forever when a fight does not fit. Give it more for big models, big textures or partners:

```cpp
void start()
{
    game.memory = 128;
}
```

- Only in `start()`. The most is 256: the addresses above that belong to other parts of the PS2. If several mods ask, the biggest number counts.
- It gives **room**, not speed. Big textures and many triangles still take time to draw.
- The graphics chip has 4 MB of its own, and this does not change them.
- Mods with code that were built before this was added only know the first 32 MB. Build them again.

**Example:** `more_memory`, with a slider and a box for the player.

## game.options

The game's own settings, the ones on its GAME SETTINGS and AUDIO SETTINGS pages:

```cpp
events.screenChange([] {
    if (global.screen == Screen::Menu)
        game.options.difficulty = 8;
});
```

| Name | Type | |
|---|---|---|
| `difficulty` | `int` | 1 to 8, how strong the computer is |
| `attackLevel` | `int` | 1 to 8. It changes health, not damage: 125, 115, 105, 100, 95, 90, 85 and 80. So hits count more at a high level. In arcade it is for both fighters, in training only for the computer. Versus goes by HANDICAP instead, and COM battle had 95 at every level we tried |
| `rounds` | `int` | 1 to 5, how many rounds a player needs to win |
| `roundTime` | `int` | 20, 40, 60 or 90 seconds, 0 is no limit. Another number takes the nearest one |
| `musicVolume`, `effectVolume` | `int` | 0 to 100 |
| `stereo` | `bool` | `false` is mono |

You can read and change all of them. A number that is too big or too small becomes the nearest one that works.

- Not in `start()`: the game loads its own values after it. Use the main menu, like in the example.
- Difficulty, attack level, rounds and time count for the next fight, not for the one that is on.
- They are the player's real settings: the game shows them on its pages and saves them with its save data. To change the volume only
  while your mod runs, use [`sound.music.volume`](sound.md).

The page itself is [`menus.gameSettings`](menus.md), the fight that is on is [`match`](match.md).

## misc

| Method | |
|---|---|
| `playVideo(number)` | 0 the logo, 1 the intro. The game waits until it is over, then goes on where it was |

## Screen

`Screen::` and:

| | |
|---|---|
| `MemoryCardCheck` | At the very start |
| `Logo` | The Hudson logo, after the memory card check |
| `Intro` | The intro video |
| `Title` | The start screen: "press start" |
| `Menu` | Main menu and options |
| `CharacterSelect` | |
| `StageSelect` | From the moment stage select opens until it is gone |
| `Loading` | Between choosing and the fight |
| `Fight` | The fight and its results |
| `CareerMenu`, `MissionSelect` | Career |
| `Demo` | The fight that plays when nobody presses anything |
| `Unknown` | Something else |

## Mode

`Mode::Arcade`, `Versus`, `Training`, `Sparring`, `Survival`, `TimeAttack`, `ComBattle`, `Career`, or `None` in the menus.

## print

Writes a line to the log, which is in **F2 > Mods** and in the game's console window. Put in as much as you want:

```cpp
print("player 1 has ", match.players[0].health, " health on the screen ", global.screen);
```

## Keeping something for the next time

Files in your mod's folder stay. This counts how often player 1 has won:

```cpp
#include "br4.h"
#include <fstream>

static int wins = 0;

void start()
{
    std::ifstream(global.modFolder + "wins.txt") >> wins;

    events.matchEnd([] {
        if (match.winner == 1)
            std::ofstream(global.modFolder + "wins.txt") << ++wins;
    });
}
```
