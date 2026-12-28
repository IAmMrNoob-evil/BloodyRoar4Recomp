# Places in memory

The most useful places on one page. All for the US version, `SLUS_207.95`.

## The program

| Address | What it is |
|---|---|
| `0x3EE764` | which [screen](basics.md#the-screens) is running |
| `0x3EE768` | which [test program](developers.md#test-programs) |
| `0x3EDEE8` | the 30 rows of tasks |
| `0x3EDEB8`, `0x3EDED0` | the memory stores: game, graphics library |
| `0x3EDE90` | the random number |
| `0x3EFDE0` | pause |

## A game

| Address | What it is |
|---|---|
| `0x3FEED0` | start of everything about this game |
| `0x3FEEDC` | which part of it runs: 0 menus, 7 choosing, 3 playing |
| `0x3FEEE0` | [kind of game](fights.md#kinds-of-game) |
| `0x3FEF14` | stage |
| `0x3FEF20` | strength of the computer |
| `0x3FEF74`, `0x3FF320` | the two sides. `+0x0A` is the fighter, `+0x0C` the costume |
| `0x3FFE58` | unlocked fighters |

## A fight

| Address | What it is |
|---|---|
| `0x2FF21C` | 1 while a fight is on. **Look at this first**, the addresses below stay there after a fight |
| `0x3FFE24` | address of the [match](fights.md#a-match) |
| `0x3FFE28`, `0x3FFE2C` | addresses of the two [fighters](fighters.md) |
| `0x3FFE30`, `0x3FFE34` | addresses of their partners |
| `0x3FFEBC` to `0x3FFEDC` | [what is loaded](files.md#loading-for-a-fight) |

## Settings

| Address | What it is |
|---|---|
| `0x3EFD10` | [options](menus.md#options) of the player |
| `0x3EFCA0` | settings of the developers |
| `0x3EE140` | [controllers](controllers.md#a-controller), 76 bytes each |
| `0x3FEE8C` | button setup |

## Picture

| Address | What it is |
|---|---|
| `0x3FFEFC` | address of the camera of a fight |
| `0x2FD970` | address of the camera for everything else |
| `0x2FDD10` | how dark the shadows are, 0.3 is normal |

## Tables

| Address | What it is |
|---|---|
| `0x308460` | [groups of script commands](scripts.md#the-groups) |
| `0x3086C8` | [what the computer's strength changes](computer.md#what-the-strength-changes) |
| `0x2FE988` | strength of the arcade opponents, by difficulty |
| `0x305D68` | names of the bones |

## Functions to know

| Address | What it does |
|---|---|
| `0x104948` | runs all tasks |
| `0x104B38` | tells all tasks a message |
| `0x103B08`, `0x103A30` | gets memory, gives it back |
| `0x1089E8` | finds a file |
| `0x1F4940` | runs a script for one frame |
| `0x130D00` | builds the match and both fighters |
| `0x12DD58` | what a fighter does next |
| `0x135AE0` | does everything of a hit |
| `0x139DA0` | health and beast gauge |
| `0x148AB0` | camera of the fight |
| `0x2153F0` | plays sound and music |
| `0x1061A8` | writes on the screen |

To read a place or hook a function in a mod, see [memory and hooks](../moddingapi/memory-and-hooks.md).
