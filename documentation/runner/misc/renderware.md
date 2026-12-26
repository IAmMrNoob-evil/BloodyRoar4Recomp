# RenderWare: the core

RenderWare is the graphics library of the game. Many games of that time used it. The core has the small things that all
the rest stands on. The files of the game carry version 3.5. Back to [the libraries](README.md).

See also [models and worlds](renderware-models.md) and [the PlayStation 2 part](renderware-ps2.md).

## The things it knows

| Name in RenderWare | What it is |
| --- | --- |
| `RwFrame` | a bone: a matrix that hangs on another one. Models, lights and cameras hang on them |
| `RwCamera` | the camera, with the picture and the depth it draws into |
| `RwImage` | a picture in memory that a program can change |
| `RwRaster` | a picture for the graphics chip |
| `RwTexture` | a name and settings around such a picture |
| `RwTexDictionary` | many textures, the inside of a `.txd` file |
| `RwStream` | an open file, or a piece of memory that is read like a file |
| `RwMatrix`, `RwV3d` | matrix, and a place or direction of three numbers |

## Start and end

1. `0x292280` gets memory, files and lists ready.
2. Each added part tells that it is there (`0x2923D8`). After the start that is not possible any more.
3. `0x292130` opens the library, `0x291D20` sets the kind of picture, `0x291F98` starts it.
4. `0x291ED0`, `0x2920A8` and `0x292440` do the way back.

## Bones

| To do this | Function | Name |
| --- | --- | --- |
| make and free one | `0x293238`, `0x293360` | `RwFrameCreate`, `RwFrameDestroy` |
| hang one on another, take it off | `0x293070`, `0x292F78` | `RwFrameAddChild`, `RwFrameRemoveChild` |
| go over all children | `0x292F08` | `RwFrameForAllChildren` |
| move, turn, size | `0x292A60`, `0x292AE0`, `0x292B60` | `RwFrameTranslate`, `RwFrameRotate`, `RwFrameScale` |
| tell that one was changed by hand | `0x2931C8` | `RwFrameUpdateObjects` |
| get the matrix in the world | `0x293188` | `RwFrameGetLTM` |

A bone that moved is only marked. Its matrix in the world is worked out when somebody asks for it, or right before drawing
(`0x297930`). Moving, turning and sizing want a number that says how it mixes: 0 = instead of the old matrix, 1 = before it,
2 = after it.

## The camera

| To do this | Function | Name |
| --- | --- | --- |
| clear, begin, end, show | `0x291280`, `0x291240`, `0x291260`, `0x2912B8` | `RwCameraClear`, `RwCameraBeginUpdate`, `RwCameraEndUpdate`, `RwCameraShowRaster` |
| how wide it sees | `0x2913A0` | `RwCameraSetViewWindow` |
| nearest and farthest distance | `0x291528`, `0x291600` | `RwCameraSetNearClipPlane`, `RwCameraSetFarClipPlane` |
| if far things look smaller | `0x291408` | `RwCameraSetProjection` |
| is a ball in the picture | `0x291750` | `RwCameraFrustumTestSphere` |

## Pictures and textures

| To do this | Function | Name |
| --- | --- | --- |
| find a texture by its name, or load it | `0x299310` | `RwTextureRead` |
| find one in a collection | `0x299E90` | `RwTexDictionaryFindNamedTexture` |
| read a `.txd` | `0x28F580` | `RwTexDictionaryStreamRead` |
| go over all of a collection | `0x299FB8` | `RwTexDictionaryForAllTextures` |
| make and free a picture for the chip | `0x296648`, `0x296740` | `RwRasterCreate`, `RwRasterDestroy` |
| read or write its dots | `0x296B90`, `0x296BD0` | `RwRasterLock`, `RwRasterUnlock` |
| fill it with a picture in memory | `0x296298` | `RwRasterSetFromImage` |
| draw on another picture for a while | `0x296970`, `0x2969E8` | `RwRasterPushContext`, `RwRasterPopContext` |

A texture counts who uses it. `0x299D08` only frees it when the last one lets go.

## Drawing settings

`0x287948` sets one and `0x287920` gets it: which picture, how it mixes with what is behind it, if the depth counts, fog.
A setting stays until somebody changes it, that is why so much code of the game puts the old one back.

Flat things, like the menus, are drawn straight in points of the screen: `0x2879F8` and `0x287A20`.

## Files

A file of RenderWare is made of blocks. Each begins with 12 bytes: kind, length and version. A block can have other blocks
inside. `0x286EF0` goes on to the next block of a kind, so a program can jump over what it does not know.

| Kind | What is in it |
| --- | --- |
| 1 | the numbers of the block around it |
| 2 | a word |
| 3 | what added parts have saved |
| 5 | a camera |
| 7, 8 | a material, a list of materials |
| 9, 10, 11 | a part of a world, a cut in two, a world (`.bsp`) |
| 14 | the bones of a model |
| 15, 20, 26 | a shape, a piece of a model, a list of shapes |
| 16 | a model (`.dff`) |
| 18 | a light |
| 21, 22 | a texture with its picture, a collection (`.txd`) |
| 27 | an animation |

## Added parts

Nearly every kind of object can get more room for something new (`0x28C9A0`). An added part gives functions for: a new
object, a copy, the end, and for reading and writing. The skin, the material effects and the user data all work like this.
The game adds one part of its own to the library (`0x10DA58`), so RenderWare can read out of the packed files of the game.

## Memory for lists

Pieces of the same size come from stores (`0x289DD8` makes one, `0x28A118` takes a piece, `0x28A3B8` gives it back). The lists
for the graphics chip live in a block of their own (`0x28B228`). When it is full, the lists that were not used for the
longest time are thrown away (`0x28B358`).

## How sure is this?

The objects, files and most names are sure, because RenderWare is well known and the functions fit together. Less sure are
the inside of the store functions and the long function `0x2C26C0`, which looks at all dots of a picture.
