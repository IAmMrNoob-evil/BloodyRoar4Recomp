# RenderWare on the PlayStation 2

The part of RenderWare that knows the console: how drawing gets to the graphics chip. Back to [the libraries](README.md), the
basics are on [the core page](renderware.md).

## How a picture is made

1. All drawing writes commands into a list in memory. `0x29E610` makes sure that there is room.
2. When a list is full, or something waits for it, it is closed (`0x29D5A8`) and sent.
3. When the chip has it, an interrupt starts the next list (`0x29CDD0`).
4. At the end of the frame, "show this picture" is also put into the row (`0x29DF78`).
5. With the next picture of the television, the finished one is shown (`0x29D340`).

So the game already works out the next frame while the chip still draws the last one.

## Two ways to draw

- **Finished lists.** Models and stages have their points in a list that the second math unit understands. It is made once
  (`0x27F710` for pieces of models, `0x282928` for parts of a world) and sent again each frame. Only matrix and lights are new.
- **Loose shapes.** The points come straight out of memory each frame. The effects of the game do this a lot.

| Loose shapes | Function | Name |
| --- | --- | --- |
| give the points and a matrix | `0x2B94C8` | `RwIm3DTransform` |
| draw them | `0x2B8F70`, `0x2B8DE0` | `RwIm3DRenderPrimitive`, `RwIm3DRenderIndexedPrimitive` |
| done | `0x2B9570` | `RwIm3DEnd` |

## Ways of drawing

A **way of drawing** (pipeline) is a row of steps between the points and the chip. It is made (`0x2BA750`), opened (`0x2BCE80`),
gets its steps (`0x2BD008`), and is closed (`0x2BC458`), which also tests if each step gets what it needs. On this console a way
mostly has one step that does everything: `PS2All` for a whole piece (`0x27E238`) and `PS2AllMat` for one material (`0x282068`).
The special parts, like skin and mirror, are the same steps with other functions and other programs for the math unit.

## Picture memory

The graphics chip has 4 MB of its own. The two screens and the depth take a part, the rest is for textures
(`0x2A8440`, `0x2B78F0`). Not all textures fit.

| To do this | Function |
| --- | --- |
| make sure a picture is there before it is used | `0x2B7B20` |
| find a place, throw others out, send it | `0x2B73D0` |
| keep one there for ever, or let it go | `0x2B8130` |
| take one out | `0x2B7F30` |
| where the part for textures begins, and how large it is | `0x2B88A8`, `0x2B88B8` |

## Settings only this console has

| To do this | Function | Name |
| --- | --- | --- |
| set a setting of the chip | `0x2A06D0` | `RpSkyRenderStateSet` |
| cut exactly at the edges of the picture | `0x2AA6F8`, `0x2AA710` | `RpSkySelectTrueTSClipper`, `RpSkySelectTrueTLClipper` |
| when smaller copies of a texture are used | `0x2AA4E0`, `0x2AA548` | `RpSkyTextureSetDefaultMipmapK`, `RpSkyTextureSetDefaultMipmapL` |
| give the chip away and take it back, for a video | `0x2AA3E8`, `0x2A94E0` | `RpSkySuspend`, `RpSkyResume` |

Without exact cutting, a triangle that comes too near to the camera is just left out. The game turns it on for some
models, trails, bands and shadows (`0x114BD8`, `0x178080`, `0x179A48`, `0x123A48`), and off again after them.

## How sure is this?

The table that says which function does what for the library is in the program (`0x3D2A3C`), so the functions behind cameras
and pictures are sure. The row of lists, the picture memory and the two ways to draw are clear from the code. The names in
"Settings only this console has" are from memory of the library and fit well. The inside of closing a way of drawing
(`0x2BD008` to `0x2C1AA0`) is only described roughly.
