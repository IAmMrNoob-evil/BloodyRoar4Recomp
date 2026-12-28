# All functions

They are all members of the `api` table that `ps2x_mod_init` gets. **Version** is the `api->version` a function needs; this
page is for version 20.

**Where** says when it works:

- **init**: only while `ps2x_mod_init` runs
- **any**: in `ps2x_mod_init` and in every function the game calls
- **game**: on the game's thread, not in `ps2x_mod_init`
- **draw**: only inside `on_draw` and `on_menu`
- **picture**: only inside `on_gs_draw`
- **hooks**: only inside the functions of `hook_before` and `hook_after`

Functions that return `int` give 0 when it did not work, unless it says something else.

## Basics

| Version | Where | Member | |
|---|---|---|---|
| 1 | any | `uint32_t size` | Size of the table |
| 1 | any | `uint32_t version` | Version of the API |
| 1 | any | `const char *game_id` | `SLUS_207.95` |
| 1 | any | `const char *mod_dir` | Your mod's folder, with a `\` at the end |
| 10 | any | `const char *memory_card_dir` | The folder of memory card 1 |
| 1 | any | `void log(const char *text)` | Writes to the log |
| 1 | init | `int on_vblank(ps2x_vblank_fn fn, void *user)` | Runs `fn` 60 times a second |

## Hooks and memory

[More about these](hooks-and-memory.md)

| Version | Where | Member | |
|---|---|---|---|
| 1 | any | `uint8_t *ram` | The PS2's memory |
| 1 | any | `uint32_t ram_size` | Its size |
| 9 | any | `int read_memory(uint32_t address, void *buffer, uint32_t size)` | Copies from the memory |
| 9 | any | `int write_memory(uint32_t address, const void *buffer, uint32_t size)` | Copies into it. Not from `on_draw` or `on_menu` |
| 2 | init | `int hook_before(uint32_t address, ps2x_before_fn fn, void *user)` | Runs `fn` before a function of the game |
| 2 | init | `int hook_after(uint32_t address, ps2x_after_fn fn, void *user)` | Runs `fn` after it |
| 2 | hooks | `uint64_t get_reg(const ps2x_call *call, int reg)` | Reads a register |
| 2 | hooks | `void set_reg(ps2x_call *call, int reg, uint64_t value)` | Changes one |
| 2 | hooks | `uint32_t call_address(const ps2x_call *call)` | Which function was called |
| 3 | game | `int call_game(uint32_t address, const uint64_t *args, int arg_count, ps2x_call_done_fn done, void *user)` | Calls a function of the game |
| 18 | game | `int call_now(uint32_t address, const uint64_t *numbers, int number_count, const float *floats, int float_count, uint64_t *result, float *float_result)` | Calls a function of the game right away. 1 if it ran to its end. Never one that waits for something |
| 18 | hooks | `float get_float(const ps2x_call *call, int reg)` | In a hook: a decimal register, f0 to f31. Arguments start at f12 |
| 18 | hooks | `void set_float(ps2x_call *call, int reg, float value)` | Changes it. f0 is what the function gives back |
| 18 | game | `uint32_t mod_memory(uint32_t size)` | Memory of the PS2 that the game does not use, yours until it closes. 0 if there is none left: all mods share 256 KB |

## Drawing and settings

[More about these](drawing-and-settings.md)

| Version | Where | Member | |
|---|---|---|---|
| 4 | init | `int on_draw(ps2x_draw_fn fn, void *user)` | Runs `fn` to draw over the game |
| 4 | init | `int on_menu(ps2x_draw_fn fn, void *user)` | Runs `fn` for the settings in F2 > Mods |
| 4 | draw | `void screen_size(float *width, float *height)` | Size of the window's picture |
| 4 | draw | `void draw_rect(float x, float y, float width, float height, uint32_t color, float thickness)` | A box; thickness 0 fills it |
| 4 | draw | `void draw_line(float x1, float y1, float x2, float y2, uint32_t color, float thickness)` | A line |
| 4 | draw | `void draw_text(float x, float y, uint32_t color, float size, const char *text)` | Text; size 0 is normal |
| 4 | draw | `int panel_begin(const char *title, float x, float y)` | Starts a movable panel; 1 if it is open |
| 4 | draw | `void panel_end(void)` | Ends it, always needed |
| 4 | draw | `void ui_text(const char *text)` | A line of text |
| 4 | draw | `int ui_button(const char *label)` | 1 when clicked |
| 4 | draw | `int ui_checkbox(const char *label, int *value)` | 1 when changed |
| 4 | draw | `int ui_slider_int(const char *label, int *value, int min, int max)` | 1 when changed |
| 4 | draw | `int ui_slider_float(const char *label, float *value, float min, float max)` | 1 when changed |
| 4 | draw | `void ui_same_line(void)` | The next item goes beside the last one |
| 8 | draw | `int ui_input_text(const char *label, char *buffer, uint32_t size)` | A text box; 1 when changed |
| 5 | init | `int on_gs_draw(ps2x_gs_draw_fn fn, void *user)` | Runs `fn` to draw into the game's picture |
| 5 | picture | `void gs_rect(float x, float y, float width, float height, uint32_t color)` | A filled box |
| 5 | picture | `void gs_line(float x1, float y1, float x2, float y2, uint32_t color)` | A line |
| 5 | picture | `void gs_triangle(float x1, float y1, uint32_t color1, float x2, float y2, uint32_t color2, float x3, float y3, uint32_t color3)` | A triangle |

## Fights and the HUD

[More about these](fights-and-hud.md)

| Version | Where | Member | |
|---|---|---|---|
| 6 | any | `int get_match(ps2x_match *match, uint32_t size)` | The fight; 1 during one |
| 6 | any | `int get_fighter(int player, ps2x_fighter *fighter, uint32_t size)` | Player 0 or 1; 1 during a fight |
| 6 | init | `int on_match_state(ps2x_match_fn fn, void *user)` | Runs `fn` when the state or the round changes |
| 16 | any | `int fighter_set(int player, int which, int value)` | Changes health or beast gauge now. Not from `on_draw` or `on_menu` |
| 16 | any | `int fighter_set_health(int fighter, int health, int beast)` | How much a fighter has, whoever plays them |
| 7 | any | `int hud_move(int part, float dx, float dy)` | Moves a part of the HUD |
| 7 | any | `int hud_show(int part, int visible)` | Hides or shows it |
| 7 | any | `int hud_scale(int part, float scale)` | Makes it bigger or smaller |
| 7 | any | `int hud_position(int part, float *x, float *y)` | Where it is; 0 if it is not drawn |

## Screens and menus

[More about these](screens-and-menus.md)

| Version | Where | Member | |
|---|---|---|---|
| 9 | any | `int get_screen(ps2x_screen *screen, uint32_t size)` | The screen the game is on |
| 9 | init | `int on_screen(ps2x_screen_fn fn, void *user)` | Runs `fn` when it changes |
| 11 | any | `int menu_add(int menu, const char *label, const char *help, ps2x_menu_fn fn, void *user)` | Adds an item, returns its number |
| 11 | any | `int menu_find(int menu, const char *label)` | Finds an item, returns its number |
| 11 | any | `int menu_set_text(int menu, int item, const char *label, const char *help)` | Another label or help text |
| 11 | any | `int menu_show(int menu, int item, int visible)` | Removes an item or brings it back |
| 11 | any | `int menu_place(int menu, int item, int before)` | Moves an item |
| 11 | any | `int menu_on_select(int menu, int item, ps2x_menu_fn fn, void *user)` | Runs `fn` when it is chosen |
| 12 | any | `int menu_create(const char *name, const char *title)` | Makes or finds a submenu, returns its number |
| 12 | any | `int menu_link(int menu, int item, int submenu)` | Makes an item open a submenu; 0 takes that off |

## Character select

[More about these](character-select.md)

| Version | Where | Member | |
|---|---|---|---|
| 13 | any | `int grid_set_fighter(int item, int fighter, int costume)` | Who a slot is |
| 13 | any | `int grid_set_color(int item, uint32_t color)` | Tints it |
| 13 | any | `int grid_unlock(int fighter, int state)` | Unlocks or locks a secret fighter |
| 13 | any | `int grid_columns(int columns)` | Portraits in a row |
| 13 | any | `int grid_cursor(int player, int *fighter, int *costume)` | The slot a player's cursor is on |
| 15 | any | `int grid_set_picture(int item, int which, const char *path)` | A picture of its own; path 0 takes it back |
| 15 | any | `int grid_set_name(int item, const char *name)` | A name of its own; 0 takes it back |
| 16 | any | `int grid_add_costume(int item, int costume)` | A costume only this slot has |
| 16 | any | `int grid_set_health(int item, int health, int beast)` | Health and beast gauge of its own |

## Costumes

[More about these](costumes.md)

| Version | Where | Member | |
|---|---|---|---|
| 14 | any | `int costume_add(int fighter, const char *name, int base)` | Adds a costume, returns its number |
| 14 | any | `int costume_find(int fighter, int number)` | Finds one, returns its number |
| 14 | any | `int costume_picture(int costume, const char *texture, const char *path)` | Another texture |
| 14 | any | `int costume_file(int costume, const char *file, const char *path)` | Another file, such as a model |
| 14 | any | `int costume_recolor(int costume, const char *texture, int from, int to, int hue, int saturation, int brightness)` | New colours |
| 14 | any | `int costume_count(int fighter)` | How many a fighter has, at most 100 |
| 15 | any | `int costume_portrait(int costume, const char *path)` | Its big picture |

## Stages and files

[More about these](stages.md)

| Version | Where | Member | |
|---|---|---|---|
| 17 | any | `int stage_add(const char *name, int base)` | Adds a stage, returns its number |
| 17 | any | `int stage_picture(int stage, const char *texture, const char *path)` | Another texture |
| 17 | any | `int stage_file(int stage, const char *file, const char *path)` | Another file, such as a model |
| 17 | any | `int stage_recolor(int stage, const char *texture, int from, int to, int hue, int saturation, int brightness)` | New colours |
| 17 | any | `int stage_preview(int stage, const char *path)` | Its picture on stage select |
| 17 | any | `int stage_number(int stage)` | The game's stage it is or was made from |
| 17 | any | `int stage_current(void)` | The stage of the fight |
| 17 | any | `int game_file(const char *name, const char *path)` | Another file for one of the game's, or a picture for a texture |

## Models

[More about it](stages.md#models-of-your-own)

| Version | Where | Member | |
|---|---|---|---|
| 19 | game | `const void *model_file(const char *path, int bone, int what, uint32_t *size)` | An `.obj` in the form the game loads: `what` 0 is the model, 1 its textures. `NULL` if it did not work |
| 20 | init | `int slot_files(int item, const char *folder)` | Gives a slot of character select a folder of files, see [characters](../characters.md) |
| 20 | game | `int slot_in_fight(int player)` | The item of the slot that player 0 or 1 was chosen with, or 0. Since 21 also 2 and 3, their partners |
| 20 | game | `int slot_choose(int player, int item, int *fighter, int *costume)` | As if player 0 or 1 had chosen the slot; gives what to set the fight up with. Item 0 forgets the choice |
| 21 | init | `int slot_partner(int item, int partner, int fighter, int costume)` | Who always fights at a slot's side: another slot, or if `partner` is 0 a fighter. Both 0 is nobody |
| 22 | any | `int slot_next(int item, int *fighter, char *name, uint32_t size)` | The character of a mod after that item, 0 for the first. Returns its item, or 0 after the last |
| 22 | any | `int slot_costume(int item, int index, char *name, uint32_t size)` | The number of a costume that the slot can be chosen with, or -1 after the last |
| 22 | draw | `int ui_dropdown(const char *label, int *value, const char *const *names, int count)` | A list that folds open; 1 when changed |
| 22 | game | `int characters_look(void)` | Looks for new characters and files in the mods' folders; returns how many characters have something new |
| 22 | any | `uint64_t slot_saved(int item)` | Changes when a file of the slot's character is saved |
| 22 | draw | `int ui_tabs(const char *id, int *value, const char *const *names, int count)` | A row of tabs; 1 when another one was clicked |
| 22 | draw | `int ui_mouse(ps2x_mouse *mouse)` | The mouse over the picture. 0 while it is on a window |
| 21 | init | `int game_memory(int megabytes)` | Gives the game more than 32 MB, 256 at most. 0 only asks. Returns how much it has |

## Recording

[More about these](recording.md)

| Version | Where | Member | |
|---|---|---|---|
| 10 | init | `int record_log(const char *path)` | Saves the log to a file |
| 10 | init | `int record_inputs(const char *path)` | Saves both players' buttons to a file |

## The functions you write

[What each one is for, with examples](your-functions.md)

| You write | Register it with | It runs |
|---|---|---|
| `int ps2x_mod_init(const ps2x_mod_api *api)` | - (needs exactly this name) | once, before the game starts |
| `void ps2x_mod_shutdown(void)` | - (needs exactly this name) | once, when the game closes; optional |
| `void fn(uint64_t vblank, void *user)` | `on_vblank` | 60 times a second |
| `void fn(const ps2x_match *match, int previous_state, void *user)` | `on_match_state` | when a round starts or ends, or the match is won |
| `void fn(const ps2x_screen *screen, int previous_screen, void *user)` | `on_screen` | when the screen or mode changes, or the game is paused |
| `int fn(int menu, int item, void *user)` | `menu_add`, `menu_on_select` | when the player picks that menu item |
| `void fn(void *user)` | `on_draw` | for every picture the window shows |
| `void fn(void *user)` | `on_menu` | while your settings are open in F2 > Mods |
| `void fn(const ps2x_gs_frame *frame, void *user)` | `on_gs_draw` | 60 times a second, to draw into the game's picture |
| `int fn(ps2x_call *call, void *user)` | `hook_before` | just before the game runs the hooked function |
| `void fn(ps2x_call *call, void *user)` | `hook_after` | just after it |
| `void fn(uint64_t result, void *user)` | `call_game` | once, when the called function is done |

`fn` stands for any name you like.
