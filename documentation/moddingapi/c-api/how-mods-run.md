# How mods run

## From start to end

1. Before the game starts, every folder in `mods` that is not switched off is loaded, in the order of the names.
2. Each mod's `ps2x_mod_init` runs. It returns 1 if the mod wants to run, 0 if not.
3. While the game runs, the functions the mod asked for are called.
4. When the game closes normally, `ps2x_mod_shutdown` runs, if there is one.

Switching a mod on or off in **F2 > Mods** counts from the next start. A new mod is on.
Mods that only have a `files` folder (no .dll, costumes or stages) can be switched while the game runs: the next fight that is loaded has the change. **Swap mods between fights** in the same tab turns that off.

## Only in ps2x_mod_init

These work only while `ps2x_mod_init` runs. Later they do nothing and return 0:

`on_vblank`, `on_draw`, `on_menu`, `on_gs_draw`, `on_match_state`, `on_screen`, `hook_before`, `hook_after`, `record_log`,
`record_inputs`

`call_game`, `call_now` and `mod_memory` are the other way round: they do not work in `ps2x_mod_init`, because the game is not running yet.

## Two threads

Your functions are called from two places that run at the same time:

| Runs on | Which functions | Good for |
|---|---|---|
| **the game's thread** | `on_vblank`, `on_gs_draw`, `on_screen`, `on_match_state`, menu functions, hooks, `call_game` answers | Changing the game |
| **the window's thread** | `on_draw`, `on_menu` | Showing things and settings |

Reading the game's memory for display is fine in `on_draw`. **Write to it only on the game's thread**, or the game may be in the
middle of using it. The usual way is to remember what the player clicked and do it at the next vblank:

```c
#include "ps2x_mod_api.h"

static const ps2x_mod_api *g_api;
static volatile int g_refill; /* set in the menu, done in the game */

static void settings(void *user)
{
    (void)user;
    if (g_api->ui_button("Fill player 1's health"))
        g_refill = 1;
}

static void every_vblank(uint64_t vblank, void *user)
{
    ps2x_fighter p1;
    (void)vblank;
    (void)user;
    if (g_refill && g_api->get_fighter(0, &p1, sizeof p1))
        g_api->fighter_set(0, PS2X_VALUE_HEALTH, p1.health_max);
    g_refill = 0;
}

PS2X_MOD_EXPORT int ps2x_mod_init(const ps2x_mod_api *api)
{
    if (api->version < 16)
        return 0;
    g_api = api;
    api->on_menu(settings, 0);
    api->on_vblank(every_vblank, 0);
    return 1;
}
```

`on_vblank` runs 60 times a second in the game's time. Do not do slow things in it, such as reading big files: the game
waits for you.

## user

Every function you hand over comes with a `user` pointer. The game does not look at it; it only gives it back to you. Use it
to have one function for several things, or pass 0.

## Versions

The API only grows. What is there keeps working, and new functions get a higher version number. [All
functions](reference.md) says which version each one needs. Check it first, so that your mod does not crash in an older
build of the game:

```c
if (api->version < 12)
{
    api->log("this mod needs a newer version of the game");
    return 0;
}
```

The structs can grow as well. That is why `get_match`, `get_fighter` and `get_screen` want `sizeof` of yours.

## When something goes wrong

Most functions return 1 if it worked and 0 if not. A 0 never crashes the game, so check it while you are making a mod.

If a mod crashes in one of its functions, the game stops that mod and goes on without it, where Windows makes that possible.
Its menu items, hooks and HUD changes are taken back. **F2 > Mods** says where it was, for example `stopped: crashed in its
menu function`. A mod that writes to wrong places in memory can still take the game down.

| It says | Which means |
|---|---|
| `running` | All good |
| `switched off` | Turn it on, then start the game again (a mod with only `files`: start the next fight) |
| `chose not to start` | `ps2x_mod_init` returned 0; the log usually says why |
| `crashed while starting` | It crashed in `ps2x_mod_init` |
| `its .dll has no ps2x_mod_init` | The function is missing, or `PS2X_MOD_EXPORT` in front of it (in C++ also `extern "C"`) |
| `could not load ...` | Windows could not open the `.dll`; often another file it needs is missing |
| `no .dll, costumes, stages or files in its folder` | `mod.ini` is there, but nothing to load |

`log` is your best friend. It works everywhere and shows up in **F2 > Mods** and in the game's console window:

```c
char line[100];
snprintf(line, sizeof line, "health is now %d", fighter.health);
g_api->log(line);
```

## Your own files

`api->mod_dir` is your mod's folder, with a `\` at the end. Keep settings there, the way the examples `hud_layout` and
`secret_fighters` do. `api->game_id` is the game's name, `SLUS_207.95`.
