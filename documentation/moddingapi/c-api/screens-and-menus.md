# Screens and menus

## Which screen the game is on

```c
static void on_screen(const ps2x_screen *screen, int previous, void *user)
{
    (void)previous;
    (void)user;
    if (screen->screen == PS2X_SCREEN_CHARACTER_SELECT)
        g_api->log("choosing fighters");
    if (screen->screen == PS2X_SCREEN_FIGHT && screen->mode == PS2X_GAME_MODE_TRAINING)
        g_api->log("training");
}
```

Register it with `api->on_screen(on_screen, 0);`. It runs when the screen or the mode changes, and when the game is paused or
goes on. `get_screen(&screen, sizeof screen)` asks at any time.

| `screen` | |
|---|---|
| `PS2X_SCREEN_BOOT` | Memory card check |
| `PS2X_SCREEN_LOGO` | The Hudson logo, after the memory card check |
| `PS2X_SCREEN_INTRO`, `PS2X_SCREEN_TITLE` | The intro video, the start screen |
| `PS2X_SCREEN_DEMO` | The fight that plays when nobody presses anything |
| `PS2X_SCREEN_MENU` | Main menu and options |
| `PS2X_SCREEN_CAREER_MENU`, `PS2X_SCREEN_MISSION_SELECT` | Career |
| `PS2X_SCREEN_CHARACTER_SELECT`, `PS2X_SCREEN_STAGE_SELECT` | |
| `PS2X_SCREEN_LOADING` | Between choosing and the fight |
| `PS2X_SCREEN_FIGHT` | The fight and its results |
| `PS2X_SCREEN_UNKNOWN` | Something else |

`mode` is `PS2X_GAME_MODE_ARCADE`, `_VERSUS`, `_TRAINING`, `_SPARRING`, `_SURVIVAL`, `_TIME_ATTACK`, `_COM_BATTLE` or `_CAREER`
while choosing fighters and fighting, else `PS2X_GAME_MODE_NONE`. `paused` is 1 while the pause menu is open.

## Adding a menu item

```c
static int say_hello(int menu, int item, void *user)
{
    (void)menu;
    (void)item;
    (void)user;
    g_api->log("hello!");
    return PS2X_MENU_STAY;
}
```

and in `ps2x_mod_init`:

```c
int item = api->menu_add(PS2X_MENU_PAUSE, "SAY HELLO", "Writes hello to the log", say_hello, 0);
api->menu_place(PS2X_MENU_PAUSE, item, api->menu_find(PS2X_MENU_PAUSE, "QUIT")); /* above QUIT */
```

Your function runs when the player chooses the item. What it returns decides what happens next:

| | |
|---|---|
| `PS2X_MENU_STAY` | Stay in the menu |
| `PS2X_MENU_CLOSE` | Pause menu: close it and fight on. Other menus: leave the submenus |
| `PS2X_MENU_DEFAULT` | One of the game's items: do what it always does. Your own: stay |

Labels can have up to 31 plain letters. About 20 fit into the pause menu and 12 into the main menu. The help text is the line at
the bottom of the pause menu, up to 95 letters; 0 for none.

## The menus

| | |
|---|---|
| `PS2X_MENU_MAIN` | Main menu |
| `PS2X_MENU_PAUSE` | Pause menu of every kind of fight |
| `PS2X_MENU_QUIT` | Its YES / NO question |
| `PS2X_MENU_OPTIONS` | Options |
| `PS2X_MENU_GAME_SETTINGS`, `PS2X_MENU_AUDIO_SETTINGS`, `PS2X_MENU_PLAYER_DATA`, `PS2X_MENU_MEMORY_CARD` | The pages of the options |
| `PS2X_MENU_TRAINING_ACTIONS`, `PS2X_MENU_TRAINING_DISPLAY` | Training's pages in the pause menu |
| `PS2X_MENU_RULES` | START, STAGE, TIME, ROUNDS and HANDICAP |
| `PS2X_MENU_CAREER`, `PS2X_MENU_CAREER_HELP` | Career |
| `PS2X_MENU_FIGHTERS` | The portraits of [character select](character-select.md) |
| `PS2X_MENU_STAGES` | The [stages](stages.md) of stage select |

## Changing what is there

Everything works on the game's own items as well as on yours and other mods':

```c
int versus = api->menu_find(PS2X_MENU_MAIN, "VERSUS");
api->menu_set_text(PS2X_MENU_MAIN, versus, "FIGHT A FRIEND", 0); /* 0: leave the help text alone */
api->menu_show(PS2X_MENU_MAIN, versus, 0);                       /* remove it; 1 brings it back */
api->menu_place(PS2X_MENU_MAIN, versus, 0);                      /* 0: to the end */
```

| Function | |
|---|---|
| `menu_add(menu, label, help, fn, user)` | Adds an item at the end and returns its number |
| `menu_find(menu, label)` | The number of an item, by the label it had first |
| `menu_set_text(menu, item, label, help)` | Another label or help text |
| `menu_show(menu, item, visible)` | Removes an item or brings it back |
| `menu_place(menu, item, before)` | Moves it in front of another one, or to the end |
| `menu_on_select(menu, item, fn, user)` | Runs your function when any item is chosen, before the game does something |
| `menu_create(name, title)` | Makes a submenu, or finds the one with that name |
| `menu_link(menu, item, submenu)` | Makes an item open a submenu |

They return 0 if there is no such menu or item. They work at any time, and an open menu changes at once.

## Submenus

```c
int extras = api->menu_create("my extras", "EXTRAS");
api->menu_add(extras, "SAY HELLO", 0, say_hello, 0);
api->menu_link(PS2X_MENU_MAIN, api->menu_add(PS2X_MENU_MAIN, "EXTRAS", 0, 0, 0), extras);
```

A submenu gets a BACK item by itself. Submenus can have submenus, and mods that use the same name share one: with
`menu_create("extras", 0)` you can add to the EXTRAS of the example `pause_extras`.

**Examples:** `pause_extras` for the pause menu, `team_battle` for the main menu, `screen_info` for screens.
