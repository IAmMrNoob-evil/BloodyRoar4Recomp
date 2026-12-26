# The runner: sound

How the game plays effects, music, voices and videos. What the runner is, and how the comments get into its files, is on
[the menus page](menus.md). Addresses are for the US version, `SLUS_207.95`.

In a mod, use [`sound`](../moddingapi/sound.md).

## Playing a sound

Everything goes through `0x2153F0`. It puts the sound on a list, and `0x215520` starts what is on the list once per frame.

| It takes | What it is |
| --- | --- |
| a0 | what to play and what to do, see below |
| a1 | number of the sound |
| a2 | volume, `0x7F00` is full; the rest of the code does not use it |
| a3 | frames to wait before it starts |

| a0 | Start | Hold | Go on | Stop | Fade out |
| --- | --- | --- | --- | --- | --- |
| music | 256 | 257 | 258 | 259 | 260 |
| voice | 512 | 513 | 514 | 515 | 516 |
| effect | 768 | | | 771 | |

Only one of the three kinds starts in the same frame. The others wait for the next one.

## The number of a sound

Effects are in banks. The first digit of the number, written hexadecimal, is the bank:

| Number | Bank | File |
| --- | --- | --- |
| `0x0000` | menus | `cmn/3100` |
| `0x1000` | fight; at character select the names of the fighters | `game/3100`, `game/3101` |
| `0x2000` | first fighter | `chr/<fighter>/3100` |
| `0x3000` | second fighter | `chr/<fighter>/3100` |
| `0x4000` | stage | `stg/<stage>/3000` |
| `0x5000` | voice from the disc | `STR/3100.AFP` |

The Japanese game takes the files with `3000` everywhere. Both are on the US disc.

A bank has two files: `.cfg` tells how each sound is played, `.wfp` has the sounds. `0x213E00` picks the name and
`0x214290` loads the bank.

## What each number is

Numbers are hexadecimal, as in the code.

### Menus: bank 0

| Number | When |
| --- | --- |
| `0` | the cursor moves, at character and stage select |
| `1` | choose |
| `2`, `4` | pause on, pause off |
| `3` | a player has chosen a fighter |
| `5` | go back |
| `6` | a player joins, goes on after losing |
| `7` | start, confirm |
| `8` | the cursor moves, in all other menus |
| `9` | change a value; the same recording as `8` |

### Fight: bank 1

These are certain, the code picks them by the developers' own names for the attack:

| Number | When |
| --- | --- |
| `1000`, `1001`, `1002` | a hit: weak, medium, strong |
| `100B`, `100C`, `100D` | the same for attacks of a beast |
| `1010`, `1011`, `1012` | an attack swings: weak, medium, strong |
| `1008`, `1009` | a body lands on the floor, two kinds |
| `101A`, `101B` | a counter hit, a counter hit by a special move. `101B` is also a fighter who falls into a wall |
| `1024` | an attack that breaks a guard, or can not be guarded: the wave around it |
| `102A`, `102B` | changes into the beast, changes back |

A move can ask for another hit or swing sound than the normal one.

These come from the scripts of the moves. All 19 fighters use them in the same moves:

| Number | Moves |
| --- | --- |
| `1012` | 30 and 31, getting up; 125 |
| `1013` | 48 to 52, jump |
| `1014` | 54, 55, 56 |
| `1016` | 99 to 101 and 107, on the floor |
| `1018` | 60 to 63 |
| `1019` | 37, 53 |
| `101C` | 127, 624 |
| `1023` | 20, 21, 22, 26, 27, 548 and more |
| `1026` | 190, 191 |
| `1029` | 532, 578 to 582 and more |

`1003` to `1007`, `100A`, `100E`, `100F`, `1015`, `1017`, `101D` to `1022`, `1025`, `102C`, `102E` and `102F` belong to
single moves, mostly throws and special moves. `101D` and `1020` are also the steps of some fighters, see the list below.
`1027` and `1028` are only in a function that never does anything. No use was found for `102D` and `1030`.

### Names of the fighters: bank 1 at character select

There the game loads `game/3101` in place of the fight sounds. Each number says one fighter:

| Number | Fighter | Number | Fighter | Number | Fighter |
| --- | --- | --- | --- | --- | --- |
| `1000` | `yug` | `1006` | `lon` | `100C` | `koh` |
| `1001` | `ali` | `1007` | `she` | `100D` | `ura` |
| `1002` | `bak` | `1008` | `bus` | `100E` | `nag` |
| `1003` | `mar` | `1009` | `stu` | `100F` | `rei` |
| `1004` | `gad` | `100A` | `jen` | `1010` | `ryo` |
| `1005` | `uli` | `100B` | `xio` | `1011` | `dra` |

`man` has none. There is a third file, `game/3102` with 43 sounds. The story scenes load it, and
the sound menu of the developers can.

### A fighter: banks 2 and 3

The numbers are different for each fighter. `2000` to `200D` are used for attacks and special moves, `2020` and up for the
voice. A script always writes bank 2. The game adds `1000` for the second fighter.

Each fighter has a list at `+0x48` that says which numbers are for what. A script can also ask for a place in the list:

| Place | When | Script number |
| --- | --- | --- |
| `+0x00` | hurt by a counter hit | `20FF` |
| `+0x04` | hurt by a counter hit of a special move | `20FE` |
| `+0x08` | hurt, and the health is gone | `20FD` |
| `+0x0C` | the beast is hurt | `20FC` to `20FF` as a beast |
| `+0x10` | moves 107 and 108, on the floor | `20FC` |
| `+0x14` | the beast is hurt, and the health is gone | |
| `+0x18`, `+0x1C` | changes into the beast: at once, and 20 frames later | |
| `+0x20`, `+0x24`, `+0x28` | a step: human, beast, strongest beast | |
| `+0x2C`, `+0x30` | one of the two at random | `20FA`, `20FB` |

For Nagi the list is `2034 2035 2036 2004 2033 2005 2037 none 101D 101D 101D 2032 2032`, for Xion
`2031 2032 2034 2005 2033 2006 2035 2004 101D 1020 1020 5069 506B`.

### Stage: bank 4

| Number | When |
| --- | --- |
| three numbers in a row | a wall is touched, hit, broken. The first one is in the data of the wall; `4002` is broken on stage 1 |
| `4004` | somebody falls hard |
| `4005` | somebody lands or lies on the floor. Stage 6 and 8 also use `4006` |
| `4009` on stage 6, `400A` on stage 3 | a step on that floor |
| `4007`, `4008`, `4009` | the train on stage 8 |
| `4008`, `400A`, `400B` | stage 1: four models that come by now and then |
| `4007`, `4009` | stage 1: a sound that comes again and again |
| `4008` to `400B` | the cars that drive by on stage 4 |
| `400D`, `400E` | the model `0401` that has a sound |

From `4007` on a number means something else on each stage. Numbers a stage does not need play a sound it has already.

### Voices from the disc: bank 5

There are 886. The scripts of the fights and the fighters use these. **What is said was not found out**, only when:

| Number | When |
| --- | --- |
| `50B9` | before each round starts |
| `50B8`, `50BB` to `50BF`, `50C1` | the round is over, it seems one for each way it can end. `50BC` came after a knock out |
| `50C0`, `50CC` | after the match, it seems, with music 22 and 19 |
| `50C2` to `50CB` | one of ten, picked by a number of the match |

### Find the recording

The number is not always the number of the WAV. A fighter has a gap before `2020`, and their WAVs are counted without it:
for Nagi `2008` is `08.wav` and `2020` is `09.wav`. Stages have gaps too. The table is in the `.cfg`, after `__ES`: the
number of slots, then the place of each slot. Byte 19 of a slot is the number of the WAV.

## Music and voices

Both come from the disc while they play: the music from `STR/BGM/3000.PFP`, the voices from `STR/3100.AFP`. A voice can
be prepared with `0x214938`, so that it starts at once.

`python -I tools/br4/sounds.py` saves all of them as WAV.

## Volume

| Function | What it does | Kept at |
| --- | --- | --- |
| `0x2143C8` | volume of the music in percent | `0x3EFD1C` |
| `0x214428` | volume of the effects in percent | `0x3EFD1A` |
| `0x214488` | stereo (1) or mono (0) | `0x3EFD16` |
| `0x214500` | echo: kind 0 to 9, and strength | |

## The second processor

The sounds are played by a program on the second processor of the PS2, `SSM.IRX`. `0x215FF8` sends it one command at a
time. This port has its own code for that program.

## Videos

`0x2191A0` plays a video: 0 is the logo, 1 is the intro. START or X stops the intro, but not the logo.

A video has picture and sound in one file. This is the way through it:

| Step | Function |
| --- | --- |
| data from the disc goes into a ring of 327,680 bytes | `0x219F90`, `0x219FC0` |
| the picture chip gets it in pieces of 2,048 bytes | `0x21A918` |
| the decoder of Sony makes pictures out of it | `0x21B890`; `0x21B480` gets the decoder ready |
| ready pictures wait in a row | `0x21BD80`, `0x21BDD8` |
| one is shown and taken out of the row | `0x218948`, `0x2190F8` |
| the sound goes to the second processor | `0x218788` |

## How sure is this?

The banks and the files are certain: the sounds were saved as WAV from them.

What each number is was found in three ways: in the code, in all 109 scripts, and with a mod that wrote down every sound of
a fight between Nagi and Xion on stage 1, together with the moves. **Nobody listened to them.** The tables say when a sound
plays, not what it sounds like. The moves in the table of bank 1 only have numbers, because the game has no names for them.
