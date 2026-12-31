# Modding API

Everything in the game is an object with properties. To change something, you set it:

```cpp
#include "br4.h"

void start()
{
    events.everyFrame([] {
        if (match.players[0].health < 20)
            match.players[0].health = 100;
    });
}
```

That is a whole mod. You do not need to know where the game keeps anything in its memory.

**New here? Start with [your first mod](first-mod.md).** It is C++, but it reads a lot like C#.

## The objects

| Object | What it is | Example |
|---|---|---|
| [`match`](match.md) | The fight: round, timer, winner | `match.round` |
| [`match.players`](player.md) | The two players, `[0]` and `[1]`: health, beast gauge, moves, looks, hats, a partner | `match.players[0].health = 100;` |
| [`events`](events.md) | Runs your code when something happens | `events.roundStart([] { ... });` |
| [`global`, `game`, `misc`](game.md) | Which screen and mode the game is in, its settings, random numbers, videos | `if (global.mode == Mode::Training)` |
| [`menus`](menus.md) | Main menu, pause menu and all others | `menus.pause.add("HELLO", [] { ... });` |
| [`hud`](hud.md) | Bars, names and timer in a fight | `hud.timer.hide();` |
| [`characterSelect`](character-select.md) | The portraits: new slots, pictures, secret fighters | `characterSelect.unlock(Fighter::Long);` |
| [characters](characters.md) | Characters of your own with their own files and ID, also without any code | `characterSelect.addCharacter("KAI", Fighter::Nagi);` |
| [`costumes`](costumes.md) | New costumes and colours, also without any code | `fighters.get(Fighter::Nagi).addCostume("Red Nagi");` |
| [`stages`](stages.md) | New stages, and changes to the game's, also without any code | `stages.add("RED SEA", 6);` |
| [`stage`](stage.md) | The stage of the fight: walls, light, fog, wind | `stage.fog.color = colors.red;` |
| [`camera`](camera.md) | Distance, angle, your own camera moves | `camera.distance = 1.5f;` |
| [`effects`](effects.md) | Sparks, waves and trails at a place | `effects.spark({0, 1, 0}, 40);` |
| [`sound`](sound.md) | Music, sound effects, voices | `sound.effects.play(9);` |
| [`controllers`](controllers.md) | What is pressed on the controllers | `controllers.any.pressed(Button::Start)` |
| [game files](game-files.md) | Models, textures, fight moves, animations and other files, also without any code | `game.replaceGFiles("chr/nag/0000.mot", "nagi.mot");` |
| [`draw`, `ui`, `picture`](drawing.md) | Text and shapes over the game, settings in F2 > Mods | `draw.text(20, 20, "Hello");` |
| [`world`](world.md) | 3D shapes and models of your own in the stage | `world.box({0, 1, 0}, 0.5f, colors.red);` |
| [`fighters`](fighters.md) | A fighter in every fight: health, **your own special moves, attacks and combos**, costumes, a partner | `fighters.get(Fighter::Nagi).setHealth(200);` |
| [`hooks`](memory-and-hooks.md#hooks) | Runs your code when the game runs one of its functions | `hooks.before(address, [] { ... });` |
| [`memory`](memory-and-hooks.md) | The game's memory, for everything that has no object | `memory.read<int>(0x003FFE64)` |
| [`memoryCard`](memory-card.md) | What the game saves: unlocks, rankings, statistics, career; export and import | `memoryCard.read().exportTo("backup.br4card");` |
| [`record`](recording.md) | Saves the log and the button presses to files | `record.log(global.modFolder + "log.txt");` |
| [`print`](game.md#print) | Writes to the log | `print("round ", match.round);` |

## More

- [Written inputs](inputs.md): what `236P` means
- [The workshop](workshop.md): watch animations and attacks frame by frame, change them and copy the code
- [The game for an AI (MCP)](mcp.md): let Claude Code and others try out your mod
- [When something goes wrong](problems.md): what the messages in F2 > Mods mean
- [Example mods](../moddingexamples/README.md): whole mods made this way. Start with `easy_mod`
- [The C API](c-api/README.md): the plain functions underneath. You only need them for mods in C

All of it is in one file,
[`br4.h`](../../PS2Recomp/ps2xRuntime/src/lib/modding_framework/br4.h), which `BuildMod.cmd` finds by itself.

## Mods do not get in each other's way

Menus, character select, costumes, stages and changed files work in layers. Each mod has its own, and the game shows all of them together:

- items that several mods add to one menu all show up
- something stays hidden as long as one mod hides it
- if two mods change the same thing, the mod that loads later wins (mods load in the order of their folder names)

Nothing is ever written into the game's files.
