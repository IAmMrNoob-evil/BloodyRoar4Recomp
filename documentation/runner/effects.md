# The runner: effects

Sparks, trails and flashes, hair and clothes that swing, and the things that move in a stage. What the runner is, and
how the comments get into its files, is on [the menus page](menus.md). Addresses are for the US version, `SLUS_207.95`.

In a mod, use [`effects`](../moddingapi/effects.md) and [`player.effects`](../moddingapi/player.md#effects).

## Which part does what

| Command group | Function | What it does |
| --- | --- | --- |
| `0x3A` | `0x1FEBA0` | trails, rings, flashes and sparks of the fighters |
| `0x3B` | `0x1FF4B8` | effects made of several parts, and effects that bend the picture |
| `0x3C` | `0x200308` | particles |
| `0x38` | `0x1FE1F0` | hair, tails, clothes, eyes, blinking |
| `0x3F` | `0x201220` | the things that move in a stage |

## Effects in a fight

`0x1692D8` gets everything ready when a fight starts. It makes all the memory at once, with a fixed number of places:

| Kind | At once |
| --- | --- |
| particles | 1280, from 120 sources |
| effects made of several parts | 60 |
| trails | 32 |
| bands and trails with a picture | 24 each |
| jagged lines | 20 |
| auras | 14 |

When all places of a kind are taken, a new one simply does not appear. The game does not stop.

The pictures of the effects are in `chr/cmn/1100`. The particles are in `chr/cmn/2000`, and in `2000` of a fighter's own
folder.

## Hair, clothes and eyes

Every frame `0x1BFE38` turns the head and eyes to the other fighter, makes the fighter blink, and moves all loose bones.
After that come the parts that only this fighter has. Each fighter has its own code for them, by costume, and by human
or beast.

The numbers of the bones are written into that code. **If you make a model in Blender, keep the numbers of the loose
bones.** Otherwise hair or clothes can hang wrong or not move. Which bones a fighter uses is in the comments of its
functions, for example `0x1DB928`, `0x1DBEA0`, `0x1DC5B8` and `0x1DD540` for Nagi.

The wind (`0x1C1590`) moves them too. The stages set it: strength 0.4 in stages 1, 3 and 8, 0.7 in stage 5, 1 in stages
4, 9 and 10.

## Things in the stages

Each stage has a second script, `stg/<stage>/0100.seq`. It makes the things that move, one command each:

| Command | What it makes | Stage |
| --- | --- | --- |
| 0 | glow of a lamp | 1, 2, 3, 5, 6, 7, 8 |
| 2 | model whose picture moves | 2, 4, 6, 9, 10, 11 |
| 3 | the model `0401` with its sound | 3 |
| 4 | swimming or moving model with an animation | 6 |
| 6, 41 | train, with light and sound; its car | 8 |
| 7 | row of glows | 2 |
| 8, 22, 28 | model whose pictures change | 2, 3, 4, 6, 7 |
| 12 | something that comes by now and then, with a sound | 1 |
| 13 | background that changes its pictures | 11 |
| 14 | hanging lanterns, their light flickers | 2 |
| 15 | sound that comes again and again | all but 9 and 11 |
| 17 | light whose picture changes | 6 |
| 18 | 16 blue flames | 11 |
| 19, 20, 29 | the models `0401`, `0402` and `0405` | 5 |
| 21 | lamps with their shadows on the floor | 5 |
| 24 | 4 road barriers with blinking lamps | 4 |
| 25 | cars that drive by | 4 |
| 26 | foam that drifts from one side to the other | 3 |
| 27 | street lights | 4 |
| 30 | the model `0404` | 8 |
| 31 | light beams from above | 5 |
| 32 | light of a patrol car | 4 |
| 35 | many small lamps, some flicker | 1, 2, 3, 8 |
| 36 | sheets of paper that fly away from a fighter who comes close | 8 |
| 37 | steam | 1 |
| 38 | cold air | 1 |
| 39 | ring of clouds around the stage | 2 |
| 40 | green light that rises and floats around, like a firefly | 2 |
| 43 | the model `0406` | 4 |
| 44 | lens flare of the train's headlight | 8 |
| 45 | two huge fish | 6 |
| 46 | bubbles | 6 |
| 47 | blur | 11 |
| 48 | dark shapes that pass by | 8 |
| 49 | car lights that pass by | 8 |
| 50 | schools of fish | 6 |
| 51 | wooden boards with a shine that moves like waves | 2 |

There are 54 commands. Nine of them are in no stage at all: they are left over.

Each thing is a task with the same three parts: a first step that loads it, one or more functions for each frame, and one
that ends it. Before anything is drawn, `0x1AAAC8` tells if it has to be there now. Some things worth knowing:

- **Cars** (`0x1B2C58`): one needs 4.8 seconds for the street and picks one of 4 lanes at random. It has its own sound and light.
- **Train** (`0x1B80F8`): the headlight and the sound follow its front and back.
- **Glows** (`0x1AB5F0`): they go up or down by 6 per frame and get weaker when the camera looks from the side.
- **Blur** (`0x1BAC80`): draws the last picture over the new one.

## Scripts for effects

Effects made of several parts have a small script language of their own, in 19 groups. The table at `0x2FF260` says which
function does which group.

| Groups | For |
| --- | --- |
| 0, 1 | order of the commands, end, messages |
| 2 | makes more effects |
| 3 to 9 | sums, addresses, directions, matrices |
| 10 | how it is drawn |
| 11, 12, 14 | bones and places |
| 13 | colour and strength |
| 15 | numbers that change over time |
| 16 | particles (`0x174F80`) |
| 17 | what touches what |
| 18 | trails with a picture |

There are 32 fixed effects too, in the table at `0x304F90`. A particle file can ask for functions of the game, for example to
fall like a leaf (`0x176EA0`). They are in the tables from `0x2FF318` to `0x2FF408`.

## How sure is this?

The groups, the numbers and which fighter uses what come from the code and are reliable. The things in the stages were found
by the model each one loads: the models were drawn in Blender and looked at. They were not watched one by one in the game. In
the comments, the few that still are a "thing" with a number are in no stage.

A fight was recorded with a mod to see when effects start. The sparks (`0x18FFB8`) start in the same frame as a hit, the
light of a change (`0x190D28`) with the change into the beast, and the round wave (`0x18F1A8`) with attacks that break a guard.
What the other effects look like is often a guess from how they are drawn.
