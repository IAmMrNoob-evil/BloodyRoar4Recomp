# When something goes wrong

**F2 > Mods** says how each mod is doing, and has the log at the bottom.

| It says | Which means |
|---|---|
| `running` | All good |
| `switched off` | Turn it on, then start the game again (a mod with only `files`: start the next fight) |
| `stopped: crashed ...` | The mod crashed while the game was running, and says where. The game goes on without it |
| `crashed while starting` | It crashed in `start()` |
| `chose not to start` | There was an error in `start()`, or the game is too old for the mod. The log says which |
| `its .dll has no ps2x_mod_init` | `#include "br4.h"` is missing |
| `could not load ...` | Windows could not open the `.dll`; often another file it needs is missing |
| `no .dll, costumes, stages or files in its folder` | `mod.ini` is there, but nothing to load |

When something could not be done, the log says that too, for example `picture "pictures/big.png" did not work`: the file is missing or
is no picture.

For files in a mod's [`files` folder](game-files.md) it can say:

| The log says | Which means |
|---|---|
| `the game has no file chr/nag/...` | The name or the folder is not as in the game. Compare it with `extracted/files` |
| `the game has no texture chr/nag/...` | No texture in that folder has the picture's name |
| `could not read the picture ...` | It is broken, or no PNG, TGA or BMP |
| `... is no file of fight moves` | The `.mot` is broken. The game's moves are used |
| `... needs ... KB more memory than the game's` | It may be too large for the game. If loading never ends, that is why |

For [`attachModel`](player.md#attachmodel), [`world.addModel`](world.md#models) and [`setPartner`](player.md#partner):

| The log says | Which means |
|---|---|
| `model hat.obj: 236 triangles, 31 KB` | All good |
| `model hat.obj: there is no such file` | It is not in your mod's folder, or has another name |
| `... it has more than 4000 triangles ...` | Make it simpler, in Blender with the modifier Decimate |
| `... there are no faces in it` | The `.obj` is empty. Select the model before you export it |
| `... could not read the picture ...` | It is broken, or no PNG, TGA or BMP |
| `attachModel: no room in the PS2's memory, ...` | Use a smaller model, or fewer of them. The same with `world.addModel` |
| `world: the picture is full, some shapes are left out` | Too many [shapes](world.md#shapes) at once. Draw fewer, or boxes instead of balls |
| `setPartner: no room in the PS2's memory for ...` | Too much is in this fight already. A smaller stage or another fighter can help |

## Something does not show in the game

- **A part you hid in Blender is still there:** the plugin is an old one. Install `tools/blender/io_bloody_roar_4.zip` again, start Blender
  again, and export with **Leave out hidden parts** on.
- **Nothing changed:** `mod.ini` has to be directly in your mod's folder, with `files` next to it. Look in F2 > Mods if the mod is
  running, and pick the outfit you changed (`0000` is the first).
- **`NOW LOADING` never ends:** switch your mod off to see if it is the reason. Then export the model with the newest plugin.

## While building

| `BuildMod.cmd` says | Which means |
|---|---|
| `unresolved external symbol ... start` | Your mod has no `void start()` |
| `'health': is not a member of ...` | A typing mistake, or it belongs to another object |
| `Could not write to ...` | The game is still running. Close it first |

## A crash

If your mod crashes, only your mod stops. Its menu items, costumes, stages and HUD changes are gone, and all other mods go on. A mod that writes to
wrong places with [`memory`](memory-and-hooks.md) can still take the game down.

To find the place, put `print("1");`, `print("2");` and so on between your lines. The last one in the log is the last line that worked.
