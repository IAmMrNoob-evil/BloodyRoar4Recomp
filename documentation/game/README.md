# How the game works

These pages explain what happens inside Bloody Roar 4. They are for anyone who wants to change the game or is curious.

| You want to know | Go to |
|---|---|
| What happens in every frame | [Basics](basics.md) |
| How the `.seq` files work, which run nearly everything | [Scripts](scripts.md) |
| How a fight goes from round to round, and the kinds of game | [Fights](fights.md) |
| What a fighter is, how moves, strings and the beast work | [Fighters](fighters.md) |
| When an attack hits and how much it hurts | [Hits and damage](hits.md) |
| How buttons become moves | [Controllers](controllers.md) |
| How the computer opponent thinks | [Computer opponent](computer.md) |
| Why the same buttons give the same fight | [The same fight again](same-fight.md) |
| How models, animations, hair and clothes work | [Models and animations](models.md) |
| How stages, walls, lights and the camera work | [Stages and camera](stages.md) |
| What sparks, trails and fired things are made of | [Effects](effects.md) |
| How a picture is drawn | [Drawing](drawing.md) |
| How sound, music, voices and videos are played | [Sound and videos](sound.md) |
| What is on the disc and how files are loaded | [Files](files.md) |
| How menus, options, unlocking, career and saving work | [Menus and saving](menus.md) |
| What the developers left behind | [Developer leftovers](developers.md) |
| Where something is in memory | [Places in memory](memory.md) |

To make a mod you do not need these pages. Start with the [modding API](../moddingapi/README.md).

## Reading these pages

- Everything here is for the US version, `SLUS_207.95`.
- A number like `0x135AE0` is an **address**: the place of a function or a value in the game's memory.
- `+0x4C0` means: this far behind the start of something, for example of a fighter.
- A **frame** is one picture. The game makes 60 in a second.
- **Angles** go from 0 to 65535 for a full circle, so 16384 is a quarter turn.
- **Lengths** are meters.

## Finding a function

The installer turns every function of the game into a file of its own in `PS2Recomp/ps2xRuntime/src/runner`, with the address in its
name: `0x135AE0` is `sub_00135AE0_0x135ae0.cpp`. Lines that begin with `//|` say what it does.

These pages tell the story, and the pages about [the runner](../README.md#the-runner) list more functions for each topic. All
comments together are in [`tools/br4/runner_notes`](../../tools/br4/runner_notes).

## How sure is this?

Most of it was found by reading the code. Some parts were also checked in the game: the damage, the order of a round and of a frame, the
walls, the camera, the health for each attack level. The pages say it when something is a guess. The runner page of a topic says at its
end what was tried.
