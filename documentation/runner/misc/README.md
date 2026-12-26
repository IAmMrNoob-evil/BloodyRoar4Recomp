# The runner: the libraries

Everything in the runner from `0x220000` on is not the game itself. It is ready-made code from others: the graphics library
RenderWare from Criterion, the libraries of Sony and the C library. The game calls it, but Hudson and Eighting did not
write it. These 2,064 functions have comments too. Addresses are for the US version, `SLUS_207.95`.

| Page | What is in it | Addresses | Functions |
| --- | --- | --- | --- |
| [RenderWare: the core](renderware.md) | start, bones, camera, matrix, pictures, textures, files | `0x283DB0` to `0x29CDCF`, `0x2C23C0` to `0x2C5D67` | 328 |
| [RenderWare: models and worlds](renderware-models.md) | models, shapes, materials, lights, worlds | `0x262B90` to `0x283DAF` | 337 |
| the same page | particles, animation, skeletons, skin, material effects, collision | `0x220870` to `0x262B8F` | 431 |
| [RenderWare on the PlayStation 2](renderware-ps2.md) | commands for the graphics chip, picture memory, drawing | `0x29CDD0` to `0x2C23BF`, `0x2C5D68` to `0x2C789F` | 214 |
| [Sony's libraries](sony.md) | threads, second processor, disc, controllers, memory card, video | `0x2C78A0` to `0x2E4EB7`, `0x2F9670` to `0x2F9BBF` | 565 |
| [The C library](c-library.md) | numbers, text, memory, math | `0x2E4EB8` to `0x2F966F`, `0x2F9BC0` | 189 |

What of this belongs to the pages about the game is on [what fits where](what-fits-where.md).

## How much of it the game uses

The game itself calls 443 of them. The others are helpers of those, or were packed in with them and are never needed.

These are called from the most places in the game:

| Function | What it does | Places |
| --- | --- | --- |
| `0x2EDD80` | `memset`: fills memory with one byte | 189 |
| `0x293188` | gets the matrix of a bone in the world | 118 |
| `0x287948` | sets one of the drawing settings | 81 |
| `0x2EDAE8` | makes a long number out of a short one | 64 |
| `0x2EFF20` | `sprintf`: writes a text with numbers | 48 |
| `0x2B94C8`, `0x2B9570` | begins and ends a shape that is drawn straight out of memory | 44 |

## Functions the port has its own code for

239 of these functions were not translated. Their files in the runner only hand over to code of the port. The comment says so:
`Not translated: the port has its own code for it`. They are the ones that talk to parts a PC does not have.

| Library | Not translated |
| --- | --- |
| Sony: disc, controllers, memory card, video | 128 |
| Sony: threads, transfers, second processor | 97 |
| C library | 14 |

A change in such a file of the runner is fine, but there is nothing of the original to change.

## Reading the comments

- A name like `RwFrameCreate` or `sceOpen` is the official name. It is worth a search on the internet, because these
  libraries were used in hundreds of games.
- "Behind it" means that the file holds more than one small function. The comment says what the others do.
- One word is different from RenderWare's own: what it calls a **frame** is called a **bone** here, because a frame is also a
  picture of the game.

## How sure is this?

About 530 names come out of the tools that made the port, so those are safe. The others were recognised by what
their code does and by their place between known ones. The names of RenderWare in the comments are from that, nobody could
check them against the original. All of it comes from reading, nothing was tried in the running game. Long functions that
only work inside RenderWare are described in one line and not step by step.
