# Your first mod

You need the C++ compiler from the main README, and a game that was made with `Install.cmd`.

## 1. Make the folder

Make a folder `my_mod` anywhere, with two files in it.

`mod.ini` says what the mod is:

```ini
name=My mod
version=1.0
author=me
description=Shows player 1's health.
dll=my_mod.dll
```

`my_mod.cpp` is the mod:

```cpp
#include "br4.h"

void start()
{
    print("my mod is here");

    events.draw([] {
        if (match.running)
            draw.text(20, 20, "Health: " + std::to_string(match.players[0].health));
    });
}
```

## 2. Build it

Drop the folder onto `documentation\moddingexamples\BuildMod.cmd`. It builds the mod and puts it into `mods`.

## 3. Look at it

Start the game with `Play.cmd` and start a fight: player 1's health is in the top left corner. **F2 > Mods** lists your mod, says
whether it runs, and shows what it printed.

Changed the code? Close the game, drop the folder onto `BuildMod.cmd` again and start the game.

## How to read it

`start()` runs once, before the game starts. In it you say **what should happen when**. The game runs those parts later.

`[] { ... }` is a function without a name:

| C++ | C# | Lua |
|---|---|---|
| `events.draw([] { ... });` | `events.Draw += () => { ... };` | `events.draw(function() ... end)` |
| `print("a ", b);` | `Console.WriteLine($"a {b}");` | `print("a ", b)` |
| `Fighter::Nagi` | `Fighter.Nagi` | |
| `for (Player &player : match.players)` | `foreach (var player in match.Players)` | `for _, player in ipairs(match.players) do` |

To remember something from one time to the next, put a variable outside, at the top of the file:

```cpp
#include "br4.h"

static int rounds = 0;

void start()
{
    events.roundStart([] {
        rounds++;
        print("rounds so far: ", rounds);
    });
}
```

A variable that you make inside `start()` is gone when `start()` is done. To use its value in an event anyway, put `[=]` in place of
`[]`.

## mod.ini

| Line | |
|---|---|
| `name` | Shown in F2 > Mods. Without it, the folder's name |
| `version`, `author`, `description` | Shown there too |
| `dll` | The mod's file. Without it, the first `.dll` in the folder |

Next: [events](events.md), or look for what you want to change in the [list of objects](README.md#the-objects).
