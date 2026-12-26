# Your first mod in C

This makes a mod that writes text over the game. You need the C++ compiler from the main README, and a game that was made
with `Install.cmd`.

## 1. Make the folder

Make a folder `my_mod` anywhere, with two files in it.

`mod.ini` says what the mod is:

```ini
name=My mod
version=1.0
author=me
description=Says hello.
dll=my_mod.dll
```

`my_mod.c` is the mod:

```c
#include "ps2x_mod_api.h"

static const ps2x_mod_api *g_api; /* all functions are in here */

/* Runs for every picture the window shows. */
static void draw(void *user)
{
    (void)user;
    g_api->draw_text(20, 20, PS2X_RGBA(255, 255, 255, 255), 0, "Hello from my mod!");
}

/* Runs once, before the game starts. */
PS2X_MOD_EXPORT int ps2x_mod_init(const ps2x_mod_api *api)
{
    g_api = api;
    api->log("my mod is here");
    api->on_draw(draw, 0);
    return 1; /* 1: started. 0: do not use this mod */
}
```

## 2. Build it

Drop the folder onto `documentation\moddingexamples\BuildMod.cmd`. It builds the mod and puts it into `mods`.

## 3. Look at it

Start the game with `Play.cmd`. The text is in the top left corner. **F2 > Mods** lists your mod, says whether it runs, and
shows what it logged.

Changed the code? Close the game, drop the folder onto `BuildMod.cmd` again and start the game.

## What the parts do

- `ps2x_mod_init` is the one function every mod must have. The game calls it once and gives it the `api` table.
- Keep `api` in a variable. It stays valid until the game closes.
- `on_draw` asks the game to call your function `draw` later, again and again. Most of the API works like that: in
  `ps2x_mod_init` you say what you want to be called for.
- `ps2x_mod_shutdown` is optional. If your mod has it, it runs when the game closes normally:

```c
PS2X_MOD_EXPORT void ps2x_mod_shutdown(void)
{
    g_api->log("goodbye");
}
```

## In C++

C++ mods are easier with [`br4.h`](../first-mod.md). To use these functions without it, name the file `.cpp` and put `extern "C"` in front of the two exported functions:

```cpp
extern "C" PS2X_MOD_EXPORT int ps2x_mod_init(const ps2x_mod_api *api)
```

Do not let exceptions out of your functions: catch them inside.

## mod.ini

| Line | |
|---|---|
| `name` | Shown in F2 > Mods. Without it, the folder's name |
| `version`, `author`, `description` | Shown there too |
| `dll` | The mod's file. Without it, the first `.dll` in the folder |

Next: [the functions you write](your-functions.md).
