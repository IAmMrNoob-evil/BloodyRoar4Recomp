# Example mods

Each folder is a whole mod. To build one, **drop its folder onto `BuildMod.cmd`**. That puts it into `mods`, and it is
there the next time the game starts. The game does not have to be built again for it.

Mods with code need the same C++ compiler as the installer. Mods without code are only copied.

| Example | Shows how to | Lines |
|---|---|---|
| `easy_mod` | **Start here.** `match.players[0].health = 100;`, a submenu, text over the game and settings | 58 |
| `template_mod` | **To copy for your own models, textures and fight moves**, without any code. A text file in it says where they go | - |
| `hello_mod` | Hook one of the game's functions, call another one, draw over the game and into its picture | 83 |
| `blue_nagi` | Add a costume **without any code**; `costume.ini` explains every setting | - |
| `red_sea` | Add a stage **without any code**; `stage.ini` explains every setting | - |
| `pause_extras` | Add items to the pause menu, refill health | 37 |
| `team_battle` | Add an item to the main menu and start one of the game's hidden modes with it | 37 |
| `shadow_xion` | Add a slot to character select, with its own pictures and name | 26 |
| `own_character` | Add a [character](../moddingapi/characters.md) with its own costume, name, health, special move and combo | 24 |
| `changed_attacks` | [Change and take away](../moddingapi/fighters.md#changing-the-games-attacks) the game's own attacks | 23 |
| `workshop` | The whole [workshop](../moddingapi/workshop.md): windows, tabs, a camera of your own, stopping the time, own attacks | 1135 |
| `five_hits` | Hit five times in a row, in three ways: an attack of your own, one of the game's, and a string | 51 |
| `freecam` | Fly the camera around in a fight, with the keyboard, mouse and controller | 121 |
| `more_memory` | Give the game more memory than a PS2 has, with a slider and a reset button | 34 |
| `unrandomizer` | Set the game's random numbers, so that a fight between two computer opponents repeats exactly | 76 |
| `match_info` | Read the round, timer, health and beast gauge | 102 |
| `screen_info` | Find out which screen the game is on | 68 |
| `hud_layout` | Move, resize and hide parts of the fight HUD, with settings in the F2 menu | 94 |
| `secret_fighters` | Change which fighters are unlocked without touching the save | 87 |
| `session_recorder` | Record button presses and copy the memory card | 77 |
| `qol_mod` | Skip videos, add MAIN MENU to the pause menu, end a fight and go to another screen | 186 |
| `top_hat` | Put a model of your own on a fighter's head | 14 |
| `stage_shapes` | Draw [3D shapes](../moddingapi/world.md) in the stage and put models of your own there | 33 |
| `sidekick` | Give player 1 a second fighter who fights along, with settings | 27 |
| `weak_walls` | Change what a wall takes, in the middle of a hit | 19 |
| `game_mcp` | Let an AI like Claude Code see and play the game, see [its page](../moddingapi/mcp.md) | 837 |
| `game_font` | Write with the game's own letters during a fight | 15 |
| `old_select` | Start the plain fighter select that the game's makers left in but nothing uses. Raw: it may hang | 85 |
| `dev_menus` | Open the test menus that the game's makers left in | 87 |
| `dev_menus_fixed` | Repair them from outside while the game runs | 447 |

All of them use the objects of the [modding API](../moddingapi/README.md). `qol_mod`, `secret_fighters`, `session_recorder`,
`dev_menus_fixed`, `freecam` and `more_memory` are in `mods` already.

## Your own mod

1. Copy `easy_mod` (with code) or `template_mod` (without) and give the folder your mod's name.
2. In its `mod.ini`, change `name`, `author`, `description` and `dll`.
3. Change the code, or put your files in. The [modding API documentation](../moddingapi/README.md) explains everything a mod can do.
4. Drop the folder onto `BuildMod.cmd`.

To give your mod to others, send them its folder from `mods`. They put it into their own `mods` folder and do not need a
compiler. Do not put pictures or other files of the game in it.

The pictures of `shadow_xion` and the big picture of `blue_nagi` are not included, because they are painted over the
game's own. Without them the normal ones are shown. `tools\br4\select_pictures.py` saves the ones of your copy of the game
to paint on.
