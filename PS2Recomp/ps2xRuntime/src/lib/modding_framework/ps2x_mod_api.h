/* PS2Recomp mod API. The one header a mod needs; plain C, so a mod can be written in C, C++ or
 * anything that can build a Windows DLL with C exports.
 *
 * A mod is a folder in "mods" next to the game:
 *     mods/my_mod/mod.ini      name=, version=, author=, description=, dll= (optional; else the folder's first .dll)
 *     mods/my_mod/my_mod.dll   exports ps2x_mod_init and, optionally, ps2x_mod_shutdown
 *
 * Mods are loaded once, before the game starts, in folder name order. Each one can be switched off
 * in the F2 menu's Mods tab; that takes effect at the next start.
 *
 * The api table only grows: new members are added at the end and version goes up. Check
 * api->version (or api->size) before using a member newer than version 1 (members are marked with the
 * version that added them).
 */
#ifndef PS2X_MOD_API_H
#define PS2X_MOD_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PS2X_MOD_API_VERSION 22

#if defined(_WIN32)
#define PS2X_MOD_EXPORT __declspec(dllexport)
#else
#define PS2X_MOD_EXPORT __attribute__((visibility("default")))
#endif

typedef void (*ps2x_vblank_fn)(uint64_t vblank, void *user);

/* A call of a game function, as a hook sees it: the PS2 CPU's registers at that moment. Read and change
 * them with get_reg / set_reg. MIPS register numbers: arguments a0-a3 are 4-7, the return value v0 is 2,
 * the stack pointer sp is 29, the return address ra is 31. */
typedef struct ps2x_call ps2x_call;

#define PS2X_REG_V0 2
#define PS2X_REG_V1 3
#define PS2X_REG_A0 4
#define PS2X_REG_A1 5
#define PS2X_REG_A2 6
#define PS2X_REG_A3 7
#define PS2X_REG_SP 29
#define PS2X_REG_RA 31

/* What a before-hook tells the game to do next. */
#define PS2X_HOOK_CONTINUE 0 /* run the game's function as normal */
#define PS2X_HOOK_SKIP 1     /* don't run it: return straight to its caller (set v0 first for a return value) */

/* Runs when the game calls the function, before its first instruction. */
typedef int (*ps2x_before_fn)(ps2x_call *call, void *user);
/* Runs when the function returns to its caller; v0 holds its return value and can be changed. */
typedef void (*ps2x_after_fn)(ps2x_call *call, void *user);

/* Draws the mod's overlay or its settings; see on_draw and on_menu. */
typedef void (*ps2x_draw_fn)(void *user);

/* Colours for the draw functions: red, green, blue and opacity, 0-255 each. */
#define PS2X_RGBA(r, g, b, a) \
    ((uint32_t)(r) | ((uint32_t)(g) << 8) | ((uint32_t)(b) << 16) | ((uint32_t)(a) << 24))

/* The picture the game is about to show, for on_gs_draw: its size in the game's own pixels. */
typedef struct ps2x_gs_frame
{
    uint32_t width;
    uint32_t height;
} ps2x_gs_frame;
typedef void (*ps2x_gs_draw_fn)(const ps2x_gs_frame *frame, void *user);

/* Bloody Roar 4's fights (get_match, get_fighter, on_match_state). Other games have none: get_match
 * says PS2X_MATCH_NONE and get_fighter returns 0. */
#define PS2X_MATCH_NONE 0       /* no fight: menus, movies, loading */
#define PS2X_MATCH_INTRO 1      /* a round is about to start: fighters' intros, "ROUND 1", "FIGHT" */
#define PS2X_MATCH_FIGHTING 2   /* the round is on */
#define PS2X_MATCH_ROUND_OVER 3 /* knock-out or time up, before the next round */
#define PS2X_MATCH_OVER 4       /* the match is won ("1P WIN"), until the fight is left */

typedef struct ps2x_match
{
    int32_t state;         /* PS2X_MATCH_* */
    int32_t phase;         /* the game's own number for that moment (finer than state) */
    int32_t round;         /* 1 for the first round */
    int32_t rounds_to_win; /* rounds a player needs to win the match */
    int32_t timer_frames;  /* round time left, 60 a second */
    int32_t timer_seconds; /* as the timer on screen shows it */
    int32_t wins[2];       /* rounds won by player 1 and player 2 */
    int32_t winner;        /* 0 or 1 once the match is over, else -1 */
    uint32_t address;      /* the game's match object in ram, for reading more */
} ps2x_match;

typedef struct ps2x_fighter
{
    int32_t player;      /* 0 is player 1 (the left side at the start), 1 is player 2 */
    int32_t character;   /* which fighter, PS2X_FIGHTER_* */
    int32_t health;      /* 0 to health_max (95). At 0 a fighter goes on fighting on the beast gauge */
    int32_t health_max;
    int32_t beast;       /* beast gauge, 0 to beast_max */
    int32_t beast_max;
    int32_t knocked_out; /* 1 once the fighter has lost the round */
    int32_t last_damage; /* damage of the last hit taken */
    int32_t rounds_won;
    uint32_t address;    /* the game's fighter object in ram, for reading more */
} ps2x_fighter;

/* Bloody Roar 4's fight HUD, piece by piece (hud_move, hud_show, hud_position). */
#define PS2X_HUD_TIMER 0
#define PS2X_HUD_P1_BARS 1   /* health and beast bars with their frame */
#define PS2X_HUD_P2_BARS 2
#define PS2X_HUD_P1_NAME 3   /* the fighter's name under the bars */
#define PS2X_HUD_P2_NAME 4
#define PS2X_HUD_P1_ROUNDS 5 /* round markers */
#define PS2X_HUD_P2_ROUNDS 6
/* Version 9. */
#define PS2X_HUD_P1_HITS 7    /* the hit counter on player 1's side ("2 HITS") */
#define PS2X_HUD_P2_HITS 8
#define PS2X_HUD_ROUND_CALL 9 /* the banner between rounds (round number, FIGHT, K.O.) */
#define PS2X_HUD_PARTS 10 /* a mod built with an older header knows fewer */

/* Which screen Bloody Roar 4 is on (get_screen). The menus (main menu, options and their pages) are
 * one screen for now; the results after a fight count as PS2X_SCREEN_FIGHT (see get_match). */
#define PS2X_SCREEN_UNKNOWN 0
#define PS2X_SCREEN_BOOT 1 /* memory card check */
#define PS2X_SCREEN_INTRO 2
#define PS2X_SCREEN_TITLE 3
#define PS2X_SCREEN_DEMO 4 /* the fight that plays when the title is left alone */
#define PS2X_SCREEN_MENU 5
#define PS2X_SCREEN_CAREER_MENU 6
#define PS2X_SCREEN_MISSION_SELECT 7 /* career map */
#define PS2X_SCREEN_CHARACTER_SELECT 8
#define PS2X_SCREEN_STAGE_SELECT 9
#define PS2X_SCREEN_FIGHT 10
#define PS2X_SCREEN_LOADING 11 /* between choosing fighters (and stage) and the fight */
#define PS2X_SCREEN_LOGO 12 /* the Hudson logo video, between the memory card check and the intro */

/* The game mode, while choosing fighters or fighting; PS2X_GAME_MODE_NONE elsewhere. */
#define PS2X_GAME_MODE_NONE 0
#define PS2X_GAME_MODE_ARCADE 2
#define PS2X_GAME_MODE_VERSUS 3
#define PS2X_GAME_MODE_TRAINING 4
#define PS2X_GAME_MODE_SPARRING 5
#define PS2X_GAME_MODE_SURVIVAL 6
#define PS2X_GAME_MODE_TIME_ATTACK 7
#define PS2X_GAME_MODE_COM_BATTLE 8
#define PS2X_GAME_MODE_CAREER 13

typedef struct ps2x_screen
{
    int32_t screen; /* PS2X_SCREEN_* */
    int32_t mode;   /* PS2X_GAME_MODE_* */
    int32_t paused; /* 1 while the pause menu is open in a fight */
    int32_t raw_state, raw_phase, raw_mode; /* the game's own numbers, for finding more screens */
} ps2x_screen;

/* Runs on the game thread at the vblank where the screen, the mode or pausing changes. */
typedef void (*ps2x_screen_fn)(const ps2x_screen *screen, int previous_screen, void *user);

/* Runs on the game thread at the vblank where the match state or the round changes. */
typedef void (*ps2x_match_fn)(const ps2x_match *match, int previous_state, void *user);

/* Version 11. Bloody Roar 4's menus (menu_add and the rest). */
#define PS2X_MENU_MAIN 1
#define PS2X_MENU_PAUSE 2 /* the pause menu of every kind of fight */
/* Version 12. */
#define PS2X_MENU_OPTIONS 3
#define PS2X_MENU_GAME_SETTINGS 4    /* options, GAME SETTINGS */
#define PS2X_MENU_AUDIO_SETTINGS 5   /* options, AUDIO SETTINGS */
#define PS2X_MENU_PLAYER_DATA 6      /* options, PLAYER DATA */
#define PS2X_MENU_MEMORY_CARD 7      /* options, MEMORY CARD(PS2) */
#define PS2X_MENU_QUIT 8             /* the YES/NO question of the pause menu */
#define PS2X_MENU_TRAINING_ACTIONS 9 /* training's pause menu, ACTION SETTINGS */
#define PS2X_MENU_TRAINING_DISPLAY 10 /* and DISPLAY SETTINGS */
#define PS2X_MENU_RULES 11           /* START, STAGE, TIME, ROUNDS and HANDICAP after choosing characters */
#define PS2X_MENU_CAREER 12          /* START MISSION, EQUIP ABILITY and so on */
#define PS2X_MENU_CAREER_HELP 13     /* career, DESCRIPTION */
/* Version 13. The portraits of character select: see grid_set_fighter. The game's own are found by the
 * fighter's name in capitals: "NAGI", "XION", "RYOHO&MANA", "RYOHO&DRAGON"... */
#define PS2X_MENU_FIGHTERS 14
/* Version 17. The stages of stage select: items 1 to 11 are the game's, 12 is RANDOM. See stage_add. */
#define PS2X_MENU_STAGES 15
#define PS2X_STAGE_RANDOM 12
/* Submenus made with menu_create have numbers from 100 on. */

/* Fighters, by the game's own numbers. The five marked are secret ("?") until unlocked in the game. */
#define PS2X_FIGHTER_ALICE 1
#define PS2X_FIGHTER_BAKURYU 2
#define PS2X_FIGHTER_BUSUZIMA 3
#define PS2X_FIGHTER_GADO 6
#define PS2X_FIGHTER_JENNY 8
#define PS2X_FIGHTER_KOHRYU 9 /* secret */
#define PS2X_FIGHTER_LONG 10  /* secret */
#define PS2X_FIGHTER_SHINA 11 /* secret */
#define PS2X_FIGHTER_SHENLONG 12
#define PS2X_FIGHTER_STUN 13
#define PS2X_FIGHTER_URIKO 14
#define PS2X_FIGHTER_URANUS 15 /* secret */
#define PS2X_FIGHTER_XION 16
#define PS2X_FIGHTER_YUGO 17
#define PS2X_FIGHTER_NAGI 18
#define PS2X_FIGHTER_REIJI 19
#define PS2X_FIGHTER_RYOHO_MANA 21
#define PS2X_FIGHTER_RYOHO_DRAGON 22 /* secret */

/* Which picture of a portrait (grid_set_picture). */
#define PS2X_PICTURE_SMALL 0
#define PS2X_PICTURE_BIG 1
#define PS2X_PICTURE_NAME 2
#define PS2X_PICTURE_BAR 3

/* What fighter_set changes. */
#define PS2X_VALUE_HEALTH 0
#define PS2X_VALUE_HEALTH_MAX 1
#define PS2X_VALUE_BEAST 2
#define PS2X_VALUE_BEAST_MAX 3

/* What a menu function answers. */
#define PS2X_MENU_DEFAULT 0 /* one of the game's items: do what it always does; an added one: stay */
#define PS2X_MENU_STAY 1    /* the choice is dealt with: stay in the menu */
#define PS2X_MENU_CLOSE 2   /* pause menu: close it and go on fighting; elsewhere: leave the submenus */

/* Runs on the game thread when the player chooses the item. */
typedef int (*ps2x_menu_fn)(int menu, int item, void *user);

/* The mouse, for ui_mouse. x and y are like in the draw functions, moved is since the last picture. */
typedef struct ps2x_mouse
{
    float x, y, moved_x, moved_y;
    float wheel;  /* turned since the last picture; more than 0 is away from the player */
    int buttons;  /* held: 1 left, 2 right, 4 middle */
} ps2x_mouse;

/* Gets the result (v0) of a game function a mod called with call_game. */
typedef void (*ps2x_call_done_fn)(uint64_t result, void *user);

typedef struct ps2x_mod_api
{
    uint32_t size;    /* sizeof(ps2x_mod_api) as the game was built */
    uint32_t version; /* PS2X_MOD_API_VERSION as the game was built */

    const char *game_id; /* the game's executable name, e.g. "SLUS_207.95" */
    const char *mod_dir; /* this mod's folder, UTF-8, ending in a path separator */

    /* Writes "[mod name] text" to the game's log (and the Mods tab). Any thread. */
    void (*log)(const char *text);

    /* The PS2's main memory, the game's own addresses from 0: 0x00000000-0x01FFFFFF (32 MiB) as in the console, and up to
     * 0x0FFFFFFF if a mod gives the game more (game_memory). To get the place in it, use address & 0x0FFFFFFF.
     * The game thread changes it all the time: read and write it from a vblank callback,
     * which runs on the game thread between game instructions. */
    uint8_t *ram;
    uint32_t ram_size;

    /* Calls fn(vblank, user) on the game thread at the start of every vblank (60 a second).
     * May only be called from ps2x_mod_init. Returns 0 if it could not be registered. */
    int (*on_vblank)(ps2x_vblank_fn fn, void *user);

    /* ---- version 2: hooks on the game's functions ----
     * address is the function's first instruction, as in the runner's file names (sub_00243CA0 is
     * 0x00243CA0). Hooks may only be added from ps2x_mod_init and return 0 if address is not the start
     * of a game function. Several mods may hook the same function: before-hooks run in load order and
     * the first SKIP wins; after-hooks run in reverse order. Hooks run on the game thread.
     * An after-hook also runs when the game switched threads inside the function and returns from it
     * later. It is not called if the function never returns (its thread is deleted, or it leaves with
     * longjmp-style code); the log counts those at exit. */
    int (*hook_before)(uint32_t address, ps2x_before_fn fn, void *user);
    int (*hook_after)(uint32_t address, ps2x_after_fn fn, void *user);
    uint64_t (*get_reg)(const ps2x_call *call, int reg); /* low 64 bits of a general register */
    void (*set_reg)(ps2x_call *call, int reg, uint64_t value);
    uint32_t (*call_address)(const ps2x_call *call); /* the hooked function's address */

    /* ---- version 3: calling the game's own functions ----
     * Runs the game function at address with up to 8 integer arguments (a0-a3, then t0-t3), the way
     * the game runs an interrupt handler: at the next safe point, on the game's current thread, with a
     * stack of its own. done(result, user) is then called on the game thread with v0 (done may be NULL).
     * Call it from a vblank callback or a hook (not from ps2x_mod_init); returns 0 if address is not a
     * game function. Don't call functions that wait (for a frame, a file, another thread): like an
     * interrupt handler, the call must finish without waiting. Pointers are PS2 addresses. */
    int (*call_game)(uint32_t address, const uint64_t *args, int arg_count, ps2x_call_done_fn done, void *user);

    /* ---- version 4: drawing over the game, and settings in the F2 menu ----
     * on_draw: fn(user) draws the mod's overlay, every frame shown, on top of the game's picture.
     * on_menu: fn(user) draws the mod's settings under its entry in the F2 menu's Mods tab.
     * Both may only be called from ps2x_mod_init. These callbacks run on the window's thread, not the
     * game's: reading ram there is fine for showing values; change the game from a vblank callback.
     * The functions below only work inside these callbacks. Positions are window pixels from the top
     * left; colours come from PS2X_RGBA. */
    int (*on_draw)(ps2x_draw_fn fn, void *user);
    int (*on_menu)(ps2x_draw_fn fn, void *user);
    void (*screen_size)(float *width, float *height);
    /* thickness 0 fills the rectangle */
    void (*draw_rect)(float x, float y, float width, float height, uint32_t color, float thickness);
    void (*draw_line)(float x1, float y1, float x2, float y2, uint32_t color, float thickness);
    /* size 0 is the menu's text size */
    void (*draw_text)(float x, float y, uint32_t color, float size, const char *text);
    /* A window the player can move; x, y is where it first appears. Call panel_end after it whatever
     * it returns; put ui_ items between them when it returns 1. In on_menu, ui_ items need no panel.
     * Items with the same label need different text after "##" in it, which is not shown. */
    int (*panel_begin)(const char *title, float x, float y);
    void (*panel_end)(void);
    void (*ui_text)(const char *text);
    int (*ui_button)(const char *label);                  /* 1 when clicked */
    int (*ui_checkbox)(const char *label, int *value);    /* 1 when changed */
    int (*ui_slider_int)(const char *label, int *value, int min, int max);
    int (*ui_slider_float)(const char *label, float *value, float min, float max);
    void (*ui_same_line)(void); /* the next item goes right of the last one */

    /* ---- version 5: drawing into the game's own picture ----
     * on_gs_draw: fn(frame, user) runs on the game thread at every vblank. What it draws with the gs_
     * functions goes into the next picture the game shows, through the PS2's graphics chip like the
     * game's own drawing: it is in screenshots, scales with the renderer's resolution and is under the
     * overlay and the menus. It needs one of the PCSX2 renderers (Vulkan, Direct3D 11 or 12, or Software); with
     * PS2Recomp software nothing is drawn. Positions are the
     * game's pixels (0,0 top left to frame->width, frame->height); colours come from PS2X_RGBA. The
     * chip's settings are put back as the game left them afterwards. May only be called from
     * ps2x_mod_init; the gs_ functions only work inside fn. */
    int (*on_gs_draw)(ps2x_gs_draw_fn fn, void *user);
    void (*gs_rect)(float x, float y, float width, float height, uint32_t color);
    void (*gs_line)(float x1, float y1, float x2, float y2, uint32_t color);
    /* each corner its own colour, blended across the triangle */
    void (*gs_triangle)(float x1, float y1, uint32_t color1, float x2, float y2, uint32_t color2,
                        float x3, float y3, uint32_t color3);

    /* Version 6: the fight, read from the game's memory (Bloody Roar 4 only; see PS2X_MATCH_*).
     * get_match always fills *match (state PS2X_MATCH_NONE outside fights) and returns 1 during a
     * fight. get_fighter fills *fighter for player 0 or 1 and returns 1 during a fight, else 0. Pass
     * sizeof(*match) / sizeof(*fighter) as size, so a mod built with this header keeps working when
     * later versions add fields. Both can be called from any callback; from on_draw the values may be
     * a frame old. on_match_state: fn(match, previous_state, user) at each change of state or round;
     * may only be called from ps2x_mod_init. */
    int (*get_match)(ps2x_match *match, uint32_t size);
    int (*get_fighter)(int player, ps2x_fighter *fighter, uint32_t size);
    int (*on_match_state)(ps2x_match_fn fn, void *user);

    /* Version 7. Bloody Roar 4's fight HUD (PS2X_HUD_*), in the game's 640x448 screen. hud_move shifts
     * a piece by dx, dy from where the game puts it (0, 0 puts it back); hud_scale sizes it around its
     * anchor (1 is the game's size); hud_show(part, 0) hides it and 1 shows it again. They stay in force
     * for later fights until changed, are shared by all mods (the last call wins), work from any
     * callback and are undone if the mod that made them stops; the game's own animations still play.
     * hud_position gives where the piece's anchor is drawn now, the move included (a hidden piece gives
     * where it would be): it returns 0 outside fights or while the game is not drawing that piece. The
     * others return 0 for an unknown part or another game. */
    int (*hud_move)(int part, float dx, float dy);
    int (*hud_show)(int part, int visible);
    int (*hud_scale)(int part, float scale);
    int (*hud_position)(int part, float *x, float *y);

    /* Version 8. A text box for the ui_ items: the player's typing goes into buffer (size bytes, always
     * ending in 0); 1 when the text changed. */
    int (*ui_input_text)(const char *label, char *buffer, uint32_t size);

    /* Version 9. Bloody Roar 4's screen: get_screen fills screen (PS2X_SCREEN_UNKNOWN for other games,
     * returning 0); on_screen registers a callback for changes, from ps2x_mod_init only. */
    int (*get_screen)(ps2x_screen *screen, uint32_t size);
    int (*on_screen)(ps2x_screen_fn fn, void *user);

    /* Version 9. The game's main memory (32 MiB; KSEG0/KSEG1 addresses such as 0x80xxxxxx work too).
     * Both copy size bytes and return 1, or return 0, copying nothing, when the range is not all in
     * main memory. Write from game-thread callbacks (vblank, hooks, screen and match callbacks): a
     * write from on_draw can land mid-frame. The game does not know about such writes, so changing
     * code bytes does nothing (it runs recompiled code), and data it keeps elsewhere stays stale. */
    int (*read_memory)(uint32_t address, void *buffer, uint32_t size);
    int (*write_memory)(uint32_t address, const void *buffer, uint32_t size);

    /* Version 10. Recording a session; both from ps2x_mod_init only, paths are UTF-8, 1 on success.
     * record_log writes the game's log to a file: what was logged before the mods loaded, then every
     * line as it comes. record_inputs writes both players' buttons as they change, in the format
     * PS2X_INPUT_SCRIPT replays. Several mods can record at once, each to its own file. */
    int (*record_log)(const char *path);
    int (*record_inputs)(const char *path);
    const char *memory_card_dir; /* the folder that is memory card 1 (UTF-8) */

    /* Version 11. Changing Bloody Roar 4's menus (PS2X_MENU_*). Every mod's changes are its own layer over
     * the game's menu and the layers are merged, so mods can change the same menu without knowing of each
     * other: all added items appear, an item stays hidden while any mod hides it, and of two texts or
     * places for one item the mod that loads later wins. All work from ps2x_mod_init and from any callback;
     * an open menu follows at once. They return 0 if the menu or item does not exist.
     *
     * menu_add puts an item at the end and returns its number. Labels are up to 31 characters of plain
     * ASCII; about 20 fit in the pause menu and 12 in the main menu. help is the line at the bottom of the
     * pause menu (NULL for none).
     * menu_find gives the number of the item with that label: the game's own ("VERSUS", "RESUME", "QUIT") or
     * one another mod added, always by its first label, whatever it was renamed to.
     * menu_set_text changes an item's label and help; NULL leaves that one as it was without this mod.
     * menu_show with visible 0 removes an item (the game's or a mod's); 1 takes that back.
     * menu_place moves an item before another one, or to the end (before 0).
     * menu_on_select runs fn when any item is chosen, before the game acts on it; NULL takes it off. */
    int (*menu_add)(int menu, const char *label, const char *help, ps2x_menu_fn fn, void *user);
    int (*menu_find)(int menu, const char *label);
    int (*menu_set_text)(int menu, int item, const char *label, const char *help);
    int (*menu_show)(int menu, int item, int visible);
    int (*menu_place)(int menu, int item, int before);
    int (*menu_on_select)(int menu, int item, ps2x_menu_fn fn, void *user);

    /* Version 12. Submenus. A submenu takes the place of the menu it was opened from, with a BACK item at the
     * end (triangle goes back too), and all the menu_ functions work on it.
     *
     * menu_create gives the number of the submenu with that name, making it if there is none yet: mods that
     * agree on a name share the submenu. title shows at the top where the menu has one (NULL: the name).
     * menu_link makes choosing an item open a submenu, instead of running a function: an item of any menu,
     * the game's own or a submenu's included. submenu 0 takes that off. */
    int (*menu_create)(const char *name, const char *title);
    int (*menu_link)(int menu, int item, int submenu);

    /* Version 13. The character select grid. Its portraits are the items of the menu PS2X_MENU_FIGHTERS, so
     * menu_add, menu_find, menu_show, menu_place and menu_on_select work on them, layered like all menus
     * (labels are only for menu_find; submenus cannot be linked). The grid closes gaps and shrinks to fit
     * when there are more than 22. All work from ps2x_mod_init and any callback, and return 0 on failure.
     *
     * grid_set_fighter says which fighter (PS2X_FIGHTER_*) a portrait shows and chooses, an added one or one
     * of the game's, and with which costume the cursor starts on it (0 up; -1 leaves the costume alone;
     * off the portrait again, the costume is the one from before).
     * fighter 0 takes that back. An added portrait without a fighter is a button: it shows "?", and choosing
     * it only runs its function.
     * grid_set_color tints a portrait (PS2X_RGBA; white is as the game has it).
     * grid_unlock makes a secret fighter choosable (state 1) or secret (0) on this screen, whatever the
     * player has unlocked; -1 takes that back. Nothing is written to the save.
     * grid_columns sets how many portraits go in a row; 0 leaves that to the game's 9 or what fits.
     * grid_cursor gives the item under a player's cursor (0 or 1) while they are choosing, else 0; fighter
     * and costume can be NULL. In a function of menu_on_select, player -1 is the one who chose. There
     * PS2X_MENU_STAY refuses the choice and PS2X_MENU_DEFAULT lets the game take it. */
    int (*grid_set_fighter)(int item, int fighter, int costume);
    int (*grid_set_color)(int item, uint32_t color);
    int (*grid_unlock)(int fighter, int state);
    int (*grid_columns)(int columns);
    int (*grid_cursor)(int player, int *fighter, int *costume);

    /* Version 14. Costumes. An added costume starts as a copy of one of the fighter's own and gets the next
     * free number; on character select triangle goes on to it after the game's. Several mods can add costumes
     * to one fighter, and change one costume, the game's own included: each change is
     * the mod's own layer, the mod that loads later on top. The game's files are never written to. All work
     * from ps2x_mod_init and any callback, and show the next time the costume loads. 0 on failure.
     *
     * None of this needs a .dll: a folder "costumes" in the mod's folder, with one folder per costume, is
     * loaded by itself. See the example mod blue_nagi and its costume.ini.
     *
     * costume_add adds one that starts from the game's costume base (0 up) and returns its id.
     * costume_find gives the id of the costume with that number, the game's own (0 up) or an added one.
     * costume_picture puts a picture (PNG, TGA, BMP) in the place of a texture; it is brought to the texture's
     * size and number of colours.
     * costume_file puts a whole file in the place of one in the costume's archive ("0000_ps2.dff" is costume
     * 0's model, "0010_ps2.dff" its beast's), named as in the costume it starts from.
     * costume_recolor turns the colours of a texture that have a hue between from and to (330 to 10: the reds;
     * 0 to 360: all colours) by hue degrees; saturation and brightness are in percent.
     * A texture's name can have * in it ("*" is all of them). Paths are UTF-8, from the mod's folder.
     * costume_count is how many the fighter has, with the added ones. */
    int (*costume_add)(int fighter, const char *name, int base);
    int (*costume_find)(int fighter, int number);
    int (*costume_picture)(int costume, const char *texture, const char *path);
    int (*costume_file)(int costume, const char *file, const char *path);
    int (*costume_recolor)(int costume, const char *texture, int from, int to, int hue, int saturation, int brightness);
    int (*costume_count)(int fighter);

    /* Version 15. Pictures and names on character select: for a portrait of the grid, an added one or one of
     * the game's, and for a costume. Pictures are PNG, TGA or BMP files (paths are UTF-8, from the mod's folder)
     * and are brought to their size. They load with the screen: one that is set while the grid is open shows
     * when it opens the next time. All work from ps2x_mod_init and any callback; 0 on failure (also when the
     * picture cannot be read).
     *
     * grid_set_picture gives a portrait its own picture; path NULL takes that back. which is
     *   PS2X_PICTURE_SMALL  the one in the grid, 56x76
     *   PS2X_PICTURE_BIG    the one beside it, 256x256, transparent around it. It should look to the left:
     *                       on the left side the game mirrors it.
     *   PS2X_PICTURE_NAME   the name on the big one, 256x64, transparent around it.
     * grid_set_name writes the name in the game's font instead, up to 20 letters; NULL takes that back. The
     * picture of a name counts before the text. A secret fighter still shows as "?".
     * costume_portrait gives a costume its own big picture (in a costume's folder: portrait.png). A portrait
     * of the grid with a big picture of its own keeps that until another costume is chosen. */
    int (*grid_set_picture)(int item, int which, const char *path);
    int (*grid_set_name)(int item, const char *name);
    int (*costume_portrait)(int costume, const char *path);

    /* Version 16. What a portrait of the grid has of its own in the fight, and its own costumes. All work from
     * ps2x_mod_init and any callback; 0 on failure.
     *
     * The name of grid_set_name also shows under the health bar, in the letters the game has there (A-Z, digits
     * and & - . ' !; more than about 15 get narrower). grid_set_picture with PS2X_PICTURE_BAR puts a picture
     * there instead: 14 high and up to 200 wide, others are brought to that height.
     *
     * grid_add_costume makes a costume (of costume_add or costume_find, of the same fighter) the portrait's own.
     * Triangle then goes only through the portrait's own ones there, in the fighter's order, and the fighter's
     * other portraits leave them out. The cursor starts in the first one added if grid_set_fighter has -1.
     *
     * grid_set_health is how much health and beast gauge the fighter chosen with this portrait has, 1 to 9999:
     * 100 is the usual amount, 200 twice as much. 0 leaves it as the game has it. It counts from the next
     * round. fighter_set_health does that for a fighter (PS2X_FIGHTER_*) whoever plays it, the computer's too;
     * a portrait's own counts before it.
     *
     * fighter_set changes a value of player 0 or 1 now, during a fight: PS2X_VALUE_HEALTH and _BEAST up to
     * their maximum, PS2X_VALUE_HEALTH_MAX and _BEAST_MAX until the next round. */
    int (*grid_add_costume)(int item, int costume);
    int (*grid_set_health)(int item, int health, int beast);
    int (*fighter_set_health)(int fighter, int health, int beast);
    int (*fighter_set)(int player, int which, int value);

    /* Version 17. Stages. An added stage starts as a copy of one of the game's 11 and shows on stage select after
     * them, before RANDOM. It keeps the walls, moving parts, scripts and sounds of the one it was made from, except where you
     * change those files too. Several mods can add stages, and change one stage, the game's own included: each
     * change is the mod's own layer, the mod that loads later on top. The game's files are never written to. All
     * work from ps2x_mod_init and any callback, and show the next time the stage loads. 0 on failure.
     *
     * None of this needs a .dll: a folder "stages" in the mod's folder, with one folder per stage, is loaded by
     * itself. See the example mod red_sea and its stage.ini.
     *
     * A stage is an item of the menu PS2X_MENU_STAGES, so menu_show hides it, menu_place moves it, menu_set_text
     * names it (up to 18 letters in the large font, 29 in all) and menu_find finds an added one by its name.
     *
     * stage_add adds one that starts from the game's stage base (1 to 11) and returns its item.
     * stage_picture puts a picture (PNG, TGA, BMP) in the place of a texture; it is brought to the texture's size
     * and number of colours.
     * stage_file puts a whole file in the place of one in the stage's archive ("0000_ps2.bsp" is what you see,
     * "0100_ps2.bsp" a hidden floor; the walls are in the script "0000.seq").
     * stage_recolor turns the colours of a texture, as costume_recolor does. With "*" the picture on stage select
     * turns too, unless it has one of its own; the name "preview" is only that picture.
     * stage_preview gives the stage its own picture on stage select, 256x183. It loads with character select.
     * A texture's name can have * in it ("*" is all of them). Paths are UTF-8, from the mod's folder.
     * stage_number is the game's stage (1 to 11) that a stage is or was made from; 0 for RANDOM and for none.
     * stage_current is the stage of the fight, the last one that was loaded; 0 before the first. */
    int (*stage_add)(const char *name, int base);
    int (*stage_picture)(int stage, const char *texture, const char *path);
    int (*stage_file)(int stage, const char *file, const char *path);
    int (*stage_recolor)(int stage, const char *texture, int from, int to, int hue, int saturation, int brightness);
    int (*stage_preview)(int stage, const char *path);
    int (*stage_number)(int stage);
    int (*stage_current)(void);

    /* Version 17. Any other file in the game's archives: a fighter's moves in a fight (chr/nag/0000.mot), its effects
     * (chr/nag/1003_ps2.dff), the animations of scenes (demo/nag/1020_cmp.anm), scripts. A file goes by the name it has
     * in the game, which is its place in the folder that tools/br4/unpack_all.py makes. The path is UTF-8, from the
     * mod's folder. It shows the next time the game loads the file. 0: the game has no file with that name.
     *
     * None of this needs a .dll: the files in a folder "files" in the mod's folder are put in by their place there
     * (files/chr/nag/0000.mot).
     *
     * A picture replaces a texture: "chr/nag/mune.png" that of Nagi's with the name mune, "chr/nag/0000_ps2/mune.png"
     * only the one in 0000_ps2.txd (her first costume).
     *
     * The mod that loads later wins, but with a fighter's moves (.mot) only the ones count that are not as in the
     * game's file. So several mods can change different moves of one fighter. */
    int (*game_file)(const char *name, const char *path);

    /* Version 18. Decimal numbers, and calling the game's functions with the answer right away.
     *
     * get_float and set_float are get_reg and set_reg for the decimal registers f0 to f31: a game function gets its
     * decimal arguments in f12 to f19 and returns one in f0.
     * call_now runs the game function at address at once and comes back when it is done: up to 8 whole numbers (a0-a3,
     * then t0-t3) and up to 8 decimal ones (f12 up). result (v0) and float_result (f0) can be NULL. Returns 1 if the
     * function ran to its end. Only on the game thread: from hooks, and from a vblank callback only for functions that
     * read, because the game may be in the middle of something there. Never for functions that wait (for a frame, a
     * file, another thread); one that runs on for too long is given up.
     * mod_memory gives size bytes of the PS2's memory that the game does not use, for what its functions want by address
     * (places, texts): a PS2 address in steps of 16, or 0. It stays yours until the game closes; all mods together have
     * 256 KB, so take it once. Only works after ps2x_mod_init. */
    float (*get_float)(const ps2x_call *call, int reg);
    void (*set_float)(ps2x_call *call, int reg, float value);
    int (*call_now)(uint32_t address, const uint64_t *numbers, int number_count, const float *floats, int float_count,
                    uint64_t *result, float *float_result);
    uint32_t (*mod_memory)(uint32_t size);

    /* Version 19. A model of the mod's own in the form the game loads, to hang on a bone: path (UTF-8, from the mod's
     * folder) is an .obj with its .mtl and pictures, or a .dff and .txd of the game's form. what: 0 is the model (.dff),
     * with one bone that has the number bone; 1 is its textures (.txd). Gives the bytes, which are on the PC and not in
     * the PS2's memory, and their number in size; NULL if it did not work, the log says why. They stay until the same
     * file is asked for again after it has changed. */
    const void *(*model_file)(const char *path, int bone, int what, uint32_t *size);

    /* Version 20. Characters of a mod's own: a slot of character select with files behind it.
     *
     * slot_files gives a slot (its item, grid_set_fighter first) a folder of the mod like the game's chr/nag, with the
     * game's names: 0000_ps2.dff, 0000_ps2.txd, 0000.anm and the beast's 0010... for the main costume, 0100... 0200... for
     * more, 0000.mot the moves, 10xx the effects, 3100 the voice. What is missing comes from the fighter of the slot.
     * The slot has only these costumes. That fighter itself stays as it is, also on the other side of the same fight.
     * slot_in_fight is the item of the slot that player 0 or 1 was chosen with, 0 if there is none.
     * slot_choose does as if player 0 or 1 had chosen that slot, for a fight that is set up without the screen; it gives
     * the fighter and the number of the costume to set it up with. Item 0 forgets what the player chose before. */
    int (*slot_files)(int item, const char *folder);
    int (*slot_in_fight)(int player);
    int (*slot_choose)(int player, int item, int *fighter, int *costume);

    /* Version 21. How much memory the game has, in MiB: 32 is what the console has, 256 the most a PS2 address reaches; more
     * than that is taken as 256, less than 32 as 32. Only in ps2x_mod_init, for this start of the game; with several mods
     * the largest counts. 0 changes nothing. Returns what it is now, or 0 if it could not be set. */
    int (*game_memory)(int megabytes);
    /* A slot brings a partner along, as Ryoho has Mana: another slot (partner, made with slot_files), or if that is 0 a
     * fighter of the game with a costume. Both 0: nobody. From the next fight on. When both players would have one and there is
     * no memory for two, nobody gets one. slot_in_fight(2) and (3) are the partners' slots. */
    int (*slot_partner)(int item, int partner, int fighter, int costume);

    /* Version 22. The characters that mods have added (slot_files or a character.ini), without the hidden ones: gives the item
     * of the one after that item, 0 for the first; returns 0 after the last. fighter is the one it is based on, name what
     * menu_find finds it by (UTF-8, cut off to size). Both may be null. Any thread. */
    int (*slot_next)(int item, int *fighter, char *name, uint32_t size);
    /* The mouse over the game's picture; only in a draw callback. Returns 0, and all zeros, while it is on a window of the
     * game or of a mod, or another program is in front. */
    int (*ui_mouse)(ps2x_mouse *mouse);
    /* The costumes a slot can be chosen with, index 0 up: gives the costume's number for its fighter, or -1 after the last.
     * name is empty for the game's own ones; it may be null. For a fighter of the game: the item of its portrait. Any thread. */
    int (*slot_costume)(int item, int index, char *name, uint32_t size);
    /* A list that folds open, for the draw and menu callbacks: value is the index of the chosen name. 1 when it was changed. */
    int (*ui_dropdown)(const char *label, int *value, const char *const *names, int count);
    /* A row of tabs; value is the index of the open one. Draw what is in it below. 1 when another one was clicked. */
    int (*ui_tabs)(const char *id, int *value, const char *const *names, int count);
    /* Looks through the folders chr of the running mods again: new characters, and files that came or went. Returns how many
     * characters that were; the next fight that is loaded has them. Game thread only, not while character select is open. */
    int (*characters_look)(void);
    /* A number that changes when a file of the slot's character is saved, comes or goes; 0 if it has no folder. It reads the
     * folder, so not in every frame. Any thread. */
    uint64_t (*slot_saved)(int item);
} ps2x_mod_api;

/* Exported by the mod. Return nonzero if the mod started, 0 to be unloaded again.
 * The api table stays valid until the game closes. */
typedef int (*ps2x_mod_init_fn)(const ps2x_mod_api *api);
/* Optional: called when the game closes normally. */
typedef void (*ps2x_mod_shutdown_fn)(void);

#ifdef __cplusplus
}
#endif

#endif
