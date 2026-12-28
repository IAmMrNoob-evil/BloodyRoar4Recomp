# Sound and videos

## One way for everything

The game puts every sound on a list with `0x2153F0`. `0x215520` starts what is on it, once per frame. The first value says what to do:

| | Start | Hold | Go on | Stop | Fade out |
|---|---|---|---|---|---|
| music | 256 | 257 | 258 | 259 | 260 |
| voice | 512 | 513 | 514 | 515 | 516 |
| effect | 768 | | | 771 | |

The second value is the number of the sound.

## Sound effects

The first digit of the number says which **bank** it is in, so `0x2034` is number `34` of the first fighter:

| Number | What is loaded there |
|---|---|
| `0x0000` | menus |
| `0x1000` | fights. At character select: the names of the fighters |
| `0x2000`, `0x3000` | the first and the second fighter |
| `0x4000` | the stage |
| `0x5000` | voices from the disc |

A bank is two files: `.cfg` says how each sound is played, `.wfp` has the sounds. The disc has two sets of most banks. The US version uses
the files with `3100`, the Japanese one those with `3000`.

A script of a move always writes bank 2. If the second fighter does the move, the game takes bank 3.

What each number is: [sound in the runner](../runner/sound.md#what-each-number-is).

## Music and voices

Both come from the disc while they play: the music from `STR/BGM/3000.PFP`, the voices from `STR/3100.AFP`. There are 886 voices.

`python -I tools/br4/sounds.py` saves everything as WAV.

## Volume

`0x2143C8` music, `0x214428` effects, in percent. `0x214488` stereo or mono. `0x214500` echo.

## Videos

`0x2191A0` plays one: 0 is the logo, `STR/MOVIE/HUDSONCI.PSS`, and 1 is the intro, `STR/MOVIE/OPENING.PSS`. START or X stops the intro, but
not the logo. The story scenes are not videos: they are played with the models of the game.

In a mod, use [`sound`](../moddingapi/sound.md).
