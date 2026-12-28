# Documentation

- **[Modding API](moddingapi/README.md)**: everything a mod can do, one page per object, with code to copy.
- **[Example mods](moddingexamples/README.md)**: whole mods to look at, change and build.

New to this? Start with [your first mod](moddingapi/first-mod.md).

These need a little code:

| You want to | Go to |
|---|---|
| Put a hat, a weapon or another model on a fighter | [attachModel](moddingapi/player.md#attachmodel) |
| Give a fighter a second one at their side | [Partner](moddingapi/player.md#partner) |
| Make your own special moves, attacks and combos | [Fighters](moddingapi/fighters.md) |
| Let an AI see and play the game, to try out mods | [The game for an AI](moddingapi/mcp.md) |

These need no code:

| You want to | Go to |
|---|---|
| Change a fighter's model, textures or moves, also with Blender | [The game's files](moddingapi/game-files.md) |
| Watch or change a fighter's walk, run and attacks in Blender | [Animations and moves](animations.md) |
| Add a character of your own | [Characters](moddingapi/characters.md) |
| Add an outfit next to the others, or other colours | [Costumes](moddingapi/costumes.md) |
| Add a stage, or change one | [Stages](moddingapi/stages.md) |
| Look up when an attack hits and how long it takes | [Frame data](frame-data.md) |

## How the game works

**[How the game works](game/README.md)** explains Bloody Roar 4 in plain words: what happens in a frame, how moves, hits, the beast, the computer
opponent, stages and menus work, and where things are in memory. Good to read before the pages below.

## The runner

The runner is the game's own program, turned into C++. These pages say how the game works inside. You do not need them for most mods.

| You want to know | Go to |
|---|---|
| What is in the runner, and how tasks, memory and scripts work | [The basics](runner/basics.md) |
| Which of the game's functions are behind the menus | [Menus](runner/menus.md) |
| How a button press gets from the controller to a fighter | [Controllers](runner/controllers.md) |
| How the game finds, unpacks and keeps its files | [Files and loading](runner/files.md) |
| What the camera does in a fight | [The camera](runner/camera.md) |
| How sounds, music, voices and videos are played | [Sound](runner/sound.md) |
| How walls, floor, light and shadows work | [Stages and walls](runner/stages.md) |
| How sparks, trails, hair and moving things in the stages work | [Effects](runner/effects.md) |
| How career mode and its abilities work | [Career mode](runner/career.md) |
| Which test programs and debug menus are still in the game | [Developer leftovers](runner/developers.md) |
| How the computer opponent thinks and what makes it strong | [Computer opponent](runner/computer.md) |
| How models, bones and moves work inside the game | [Models and animation](runner/models.md) |
| How the game decides what a fighter does | [What a fighter does](runner/moves.md) |
| How hits, damage, rounds and modes work inside the game | [Fights](runner/fights.md) |
| The names of a fighter's bits and bones | [The developers' names](runner/fighter-bits.md) |
| What the libraries inside the game do | [The libraries](runner/misc/README.md) |
