# The runner: the basics

The small parts that everything else in the game stands on: tasks, memory, random numbers, scripts and the crash screen.
What the runner is, and how the comments get into its files, is on [the menus page](menus.md). Addresses are for the US
version, `SLUS_207.95`.

## What is in the runner

| Addresses | What is there |
| --- | --- |
| `0x100000` to `0x21FFFF` | the game itself. Every function has a comment |
| `0x220000` to `0x2FFFFF` | [the libraries](misc/README.md): RenderWare for the graphics, Sony, and the C library. Every function has a comment |

## Tasks

Everything that lives for a while is a **task**: a fighter's script, a menu, a flash, a train. A task is a function that is
called again and again, and some memory of its own. There are 30 rows of tasks at `0x3EDEE8`.

| To do this | Function |
| --- | --- |
| start one at the front or the end of a row | `0x104580`, `0x104600` |
| end one | `0x105318`, `0x104F08` |
| tell all tasks something | `0x104B38` |
| tell the tasks of one row something | `0x104E78` |

The usual messages are 1 (end yourself) and 64 (draw yourself).

## Memory

The game has two stores. `0x3EDEB8` is for the game, `0x3EDED0` (15 MB) is for the graphics library. `0x103B08` gets a piece
and `0x103A30` gives it back. More is on [files and loading](files.md).

## Numbers

- **Angles** go from 0 to 65535 for a full circle, so 16384 is a quarter turn.
- **Random numbers** come from one start number at `0x3EDE90`. The same start gives the same numbers again. There is a second
  one in the C library (`0x2F1E80`), only for things for the eye: the wind in hair and clothes, blinking, and drops in a
  moving background. `0x102788` sets both. The [computer opponents](computer.md) have rows of their own, which start from the first one.

| To do this | Function |
| --- | --- |
| random whole number | `0x1025E8` |
| random number with a point | `0x102648`, `0x1026A8` |

## Scripts

Menus, stages, moves, the camera and the computer opponent all use the same script language. `0x1F4940` runs one script for
one frame. Each command starts with the number of its group, and the table at `0x308460` says which function does it. The
comment of that function lists the commands of the group.

| Group | Function | For |
| --- | --- | --- |
| `0x00` | `0x1F4ED8` | end, stop and print |
| `0x01` | `0x1F50F8` | waiting, threads, jumps, calls and loops |
| `0x02` | `0x1F59A8` | starts scripts and sends messages |
| `0x03` | `0x1F6078` | copies numbers of 4 bytes |
| `0x04` | `0x1F61F0` | sums with whole numbers of 4 bytes |
| `0x05` | `0x1F67C0` | sums with whole numbers of 1 byte |
| `0x06` | `0x1F6DD8` | sums with whole numbers of 2 bytes |
| `0x07` | `0x1F73F0` | empty, stops the game with an error |
| `0x08` | `0x1F7420` | sums with numbers with a point |
| `0x09` | `0x1F7920` | addresses |
| `0x0A` | `0x1F8018` | sums with whole places of three numbers |
| `0x0B` | `0x1F8348` | sums with places and directions, three numbers with a point |
| `0x0C` | `0x1F8D48` | matrices |
| `0x0D` | `0x1F9480` | 0 to 10 do nothing, all others stop the game with an error |
| `0x0E` | `0x1F94C8` | memory |
| `0x0F` | `0x1F97F0` | files |
| `0x10` | `0x1FA048` | empty, does nothing |
| `0x11` | `0x1FA050` | files that are loaded |
| `0x12` | `0x1FA390` | models and animations |
| `0x13` | `0x1FAF08` | moves of a model |
| `0x14` | `0x1FB688` | boxes that touch each other |
| `0x15` | `0x1FC440` | pause and controllers |
| `0x16` | `0x1FC608` | sound |
| `0x17` | `0x1FCAE8` | empty, stops the game with an error |
| `0x18` | `0x1FCB18` | colour of the screen and fades |
| `0x19` | `0x1FCD90` | text for the developers |
| `0x1A` | `0x1FD4F0` | light, fog and shadows |
| `0x1B` | `0x1FDD58` | the camera, whose color is the background |
| `0x1C` | `0x1FDDB8` | scene animations (.anm) |
| `0x1D` | `0x20DE10` | menus: variables, pieces and picture files |
| `0x1E` | `0x20E830` | menus: the pieces (pictures, texts and numbers) |
| `0x1F` | `0x210130` | menus: movement of a piece |
| `0x20` | `0x210710` | menus: size, turning and other effects of a piece |
| `0x21` | `0x211370` | menus: colours of a piece |
| `0x22` | `0x210F88` | menus: jumps |
| `0x23` | `0x211100` | menus: sums with variables |
| `0x2D` | `0x201280` | the session and the players |
| `0x2E` | `0x2015A8` | sides, opponents and career data |
| `0x2F` | `0x2021B0` | rules of a fight |
| `0x30` | `0x202460` | the steps of a fighter |
| `0x31` | `0x202938` | attacks of a fighter |
| `0x32` | `0x2033F0` | the camera |
| `0x33` | `0x203BB0` | the stage |
| `0x34` | `0x204108` | what a fighter does in its move (243 commands, in three files) |
| `0x35` | `0x207088` | something that was taken out |
| `0x36` | `0x2072B8` | a number for each letter of a text, most likely for a mouth that speaks |
| `0x37` | `0x207B58` | the computer opponent |
| `0x38` | `0x1FE1F0` | hair, tails, clothes, eyes |
| `0x39` | `0x1FEA50` | empty, stops the game with an error |
| `0x3A` | `0x1FEBA0` | effects |
| `0x3B` | `0x1FF4B8` | effects made of models and bands |
| `0x3C` | `0x200308` | particles |
| `0x3D` | `0x200ED0` | things that a fighter fires |
| `0x3E` | `0x2011C0` | moves, turns and sizes a piece of a model |
| `0x3F` | `0x201220` | the things in a stage |

`0x24` to `0x2C` do not exist. The empty groups were taken out before the game was finished.

## The crash screen

The game still has a crash screen for the developers (`0x19ECB8`). When the program does something forbidden, it stops
everything and writes on the picture:

- what happened and where (`EXCEPTION`, `EPC`), and all numbers of the processor,
- the last 16 lines that the program wrote for the developers.

If the crash screen itself crashes, it only writes `double exception!!`.

## How sure is this?

All of it comes from reading the code. The random numbers and the order of a frame were also tested with a recorded fight,
see [Frame data](../frame-data.md). The crash screen was never seen in this port.
