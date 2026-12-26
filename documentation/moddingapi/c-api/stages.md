# Stages and the game's files

How stages work, and how to make them without code, is on [this page](../stages.md). For fight moves and other files it is
[this one](../game-files.md). These are the functions for doing it from C. They came with version 17.

```c
int dusk = api->stage_add("DUSK HARBOUR", 5); /* a copy of stage 5 */
api->stage_recolor(dusk, "*", 0, 360, 200, 100, 60);
api->menu_place(PS2X_MENU_STAGES, dusk, 1);   /* before stage 1 */
api->menu_show(PS2X_MENU_STAGES, 9, 0);       /* no stage 9 */

api->game_file("chr/nag/0000.mot", "nagi.mot");
api->game_file("chr/nag/0000_ps2/mune.png", "top.png");    /* a texture of her first outfit */
```

The stages are the items of the menu `PS2X_MENU_STAGES`: 1 to 11 are the game's, `PS2X_STAGE_RANDOM` is RANDOM. `menu_show`,
`menu_place`, `menu_set_text` and `menu_find` [work on them](screens-and-menus.md) like on any menu.

| Function | |
|---|---|
| `stage_add(name, base)` | Adds a stage and returns its number for the functions here |
| `stage_recolor(stage, texture, from, to, hue, saturation, brightness)` | New colours. `"*"` also counts for the picture on stage select, `"preview"` is only that one |
| `stage_picture(stage, texture, path)` | A picture in the place of a texture |
| `stage_file(stage, file, path)` | A file in the place of one in the stage's archive |
| `stage_preview(stage, path)` | The picture on stage select, 256 x 183 |
| `stage_number(stage)` | The game's stage it is or was made from, 1 to 11 |
| `stage_current()` | The stage of the fight; 0 before the first |
| `game_file(name, path)` | A file in the place of any other of the game's, or a picture for a texture: `"chr/nag/mune.png"` in all her outfits, `"chr/nag/0000_ps2/mune.png"` only in the first |

Paths start in your mod's folder.

## Models of your own

`model_file(path, bone, what, &size)` (version 19) turns an `.obj` with its `.mtl` and pictures into the game's own form. `what` 0 is the
model, 1 its textures. The bytes are on the PC. To see the model, the game has to load them and hang it on a fighter, which takes about a
dozen of its functions. In C++ [`attachModel`](../player.md#attachmodel) does all of that.

**Example:** `red_sea`, without code.
