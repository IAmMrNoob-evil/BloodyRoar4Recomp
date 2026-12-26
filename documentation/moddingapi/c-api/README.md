# The C API

These are the plain functions that everything else is built on. **For most mods [the objects](../README.md) are much easier**:
`match.players[0].health = 100;` instead of `fighter_set(0, PS2X_VALUE_HEALTH, 100);`.

Use these if you write your mod in C. In a mod with `br4.h` they are there as well, as `hooks.api()`. The [example mods](../../moddingexamples/README.md)
that the pages here mention use the objects; what they do is the same.

| Page | What is in it |
|---|---|
| [Your first mod](first-mod.md) | Make a mod, build it and see it in the game |
| [The functions you write](your-functions.md) | How to run your code at the right moment: each frame, when a round starts, when a menu item is picked |
| [How mods run](how-mods-run.md) | When your code runs, versions, what happens when a mod crashes |
| [Drawing and settings](drawing-and-settings.md) | Text and boxes over the game, settings in the F2 menu, drawing into the game's picture |
| [Fights and the HUD](fights-and-hud.md) | Round, timer, health, beast gauge; move or hide parts of the HUD |
| [Screens and menus](screens-and-menus.md) | Which screen the game is on; add, change and remove menu items, make submenus |
| [Character select](character-select.md) | New slots, pictures, names, secret fighters, a slot's own health |
| [Costumes](costumes.md) | New costumes |
| [Stages and files](stages.md) | New stages, fight moves, any other file of the game, models of your own |
| [Hooks and memory](hooks-and-memory.md) | Change what the game's own functions do, call them, read, write and get memory |
| [Recording](recording.md) | Save the log and the player's buttons |
| [All functions](reference.md) | Every function on one page |

The functions themselves are declared in one file:
[`ps2x_mod_api.h`](../../../PS2Recomp/ps2xRuntime/src/lib/modding_framework/ps2x_mod_api.h).
