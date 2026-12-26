# The functions you write

A mod does not run from top to bottom like a script. You write functions, and tell the game **when** to run each one. If you
know C#, these are event handlers. If you know Lua, it is like handing a function to `event:Connect(...)` or a hook.

It is always the same two steps:

```c
/* 1. write a function */
static void every_frame(uint64_t vblank, void *user)
{
    (void)vblank;
    (void)user;
}

/* 2. in ps2x_mod_init, tell the game when to run it */
PS2X_MOD_EXPORT int ps2x_mod_init(const ps2x_mod_api *api)
{
    api->on_vblank(every_frame, 0);
    return 1;
}
```

The name is up to you. What has to match is what goes in and what comes out, because the game fills in the values. A line
like `(void)user;` only tells the compiler that you do not need that value.

| I want to run something... | Use |
|---|---|
| [once, when the game starts](#when-the-game-starts-and-closes) | `ps2x_mod_init` |
| [all the time](#all-the-time-on_vblank) | `on_vblank` |
| [when a round starts or ends, or somebody wins](#when-the-fight-changes-on_match_state) | `on_match_state` |
| [when the player goes to another screen or pauses](#when-the-screen-changes-on_screen) | `on_screen` |
| [when the player picks a menu item](#when-a-menu-item-is-chosen-menu_add) | `menu_add`, `menu_on_select` |
| [to draw something, or show settings](#to-draw-on_draw-on_menu-on_gs_draw) | `on_draw`, `on_menu`, `on_gs_draw` |
| [when the game runs one of its own functions](#when-the-game-runs-a-function-hook_before-hook_after) | `hook_before`, `hook_after` |
| [when a function of the game I called is done](#when-a-call-is-done-call_game) | `call_game` |

In the examples, `g_api` is the `api` you got in `ps2x_mod_init`, kept in a variable.

## When the game starts and closes

`ps2x_mod_init` runs once, before the game starts. Every mod with code needs it. Register everything here.

- **You get** `api`: the table with all functions.
- **You return** 1 to run, or 0 if your mod should not be used.

`ps2x_mod_shutdown` runs once when the game closes normally. You only need it to save or clean up something.

## All the time: on_vblank

Runs 60 times a second in the game's time, in menus and fights. For things you want to check or change constantly.

- **You get** `vblank`: which frame it is, counted from the start. 60 is one second.
- **You return** nothing.

```c
/* player 1 never drops below 20 health */
static void every_frame(uint64_t vblank, void *user)
{
    ps2x_fighter p1;
    (void)vblank;
    (void)user;
    if (g_api->get_fighter(0, &p1, sizeof p1) && !p1.knocked_out && p1.health < 20)
        g_api->fighter_set(0, PS2X_VALUE_HEALTH, 20);
}
```

To do something only once a second: `if (vblank % 60 == 0)`.

## When the fight changes: on_match_state

Runs when a round is about to start, starts or ends, when the match is won, and when the fight is left.

- **You get** `match`: the round, timer and wins right now, see [fights](fights-and-hud.md).
- **You get** `previous_state`: what `match->state` was before.
- **You return** nothing.

```c
/* both start every round with a full beast gauge */
static void fight_changed(const ps2x_match *match, int previous_state, void *user)
{
    int player;
    (void)previous_state;
    (void)user;
    if (match->state != PS2X_MATCH_FIGHTING)
        return;
    for (player = 0; player < 2; ++player)
    {
        ps2x_fighter fighter;
        if (g_api->get_fighter(player, &fighter, sizeof fighter))
            g_api->fighter_set(player, PS2X_VALUE_BEAST, fighter.beast_max);
    }
}
```

## When the screen changes: on_screen

Runs when the game goes to another screen or mode, and when it is paused or goes on.

- **You get** `screen`: where the game is now, see [screens](screens-and-menus.md).
- **You get** `previous_screen`: which screen it was before. When only pausing changed, it is the same one.
- **You return** nothing.

```c
static void screen_changed(const ps2x_screen *screen, int previous_screen, void *user)
{
    (void)previous_screen;
    (void)user;
    if (screen->paused)
        g_api->log("paused");
    else if (screen->screen == PS2X_SCREEN_TITLE)
        g_api->log("on the title screen");
}
```

## When a menu item is chosen: menu_add

Runs when the player picks the item. `menu_on_select` does the same for an item that is already there.

- **You get** `menu` and `item`: which one it was. Useful if one function is for several items.
- **You return** what happens next: `PS2X_MENU_STAY`, `PS2X_MENU_CLOSE` or `PS2X_MENU_DEFAULT`, see [menus](screens-and-menus.md).

```c
/* an item of the pause menu that knocks player 2 down to 1 health */
static int almost_out(int menu, int item, void *user)
{
    (void)menu;
    (void)item;
    (void)user;
    g_api->fighter_set(1, PS2X_VALUE_HEALTH, 1);
    return PS2X_MENU_CLOSE; /* back to the fight */
}
```

## To draw: on_draw, on_menu, on_gs_draw

| | Runs | For |
|---|---|---|
| `on_draw` | for every picture the window shows | Text and boxes over the game |
| `on_menu` | while your mod's settings are open in F2 > Mods | Checkboxes, sliders, buttons |
| `on_gs_draw` | 60 times a second | Shapes in the game's own picture |

- **You get** nothing in `on_draw` and `on_menu`. In `on_gs_draw` you get `frame`, with the `width` and `height` of the picture.
- **You return** nothing.

What you draw is gone in the next picture, so draw it again each time. Use `on_draw` and `on_menu` only to show things and to read
settings; change the game in `on_vblank`. [Drawing and settings](drawing-and-settings.md) has examples.

## When the game runs a function: hook_before, hook_after

Runs each time the game calls the function you hooked: just before it, or just after it.

- **You get** `call`: use it with `get_reg` and `set_reg` to see and change what goes in and what comes out.
- **You return** in `hook_before`: `PS2X_HOOK_CONTINUE` to let the game's function run, `PS2X_HOOK_SKIP` to leave it out. In
  `hook_after`: nothing.

[Hooks and memory](hooks-and-memory.md) has examples. You need these only for things the API has no function for.

## When a call is done: call_game

Runs once, when the function of the game that you called has finished.

- **You get** `result`: what it returned.
- **You return** nothing.

## What is user for?

You can leave it at 0. It is a value of your own that you hand over when you register a function, and get back each time it
runs. That way one function can do several jobs:

```c
static int g_players[2] = {0, 1};

static int refill(int menu, int item, void *user)
{
    int player = *(int *)user; /* 0 or 1, from below */
    ps2x_fighter fighter;
    (void)menu;
    (void)item;
    if (g_api->get_fighter(player, &fighter, sizeof fighter))
        g_api->fighter_set(player, PS2X_VALUE_HEALTH, fighter.health_max);
    return PS2X_MENU_CLOSE;
}

PS2X_MOD_EXPORT int ps2x_mod_init(const ps2x_mod_api *api)
{
    g_api = api;
    api->menu_add(PS2X_MENU_PAUSE, "REFILL PLAYER 1", 0, refill, &g_players[0]);
    api->menu_add(PS2X_MENU_PAUSE, "REFILL PLAYER 2", 0, refill, &g_players[1]);
    return 1;
}
```
