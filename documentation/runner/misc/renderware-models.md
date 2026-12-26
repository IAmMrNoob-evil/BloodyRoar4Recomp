# RenderWare: models and worlds

What a model and a stage are made of, and the added parts for skeletons, skin and effects. Back to
[the libraries](README.md), the basics are on [the core page](renderware.md).

## What a model is made of

| Name in RenderWare | What it is |
| --- | --- |
| `RpClump` | a model: pieces, lights and cameras on one tree of bones |
| `RpAtomic` | a piece of a model: a bone and a shape |
| `RpGeometry` | a shape: points and triangles |
| `RpMaterial` | colour, texture, and how light looks on it |
| `RpLight` | a light |
| `RpWorld` | a stage: triangles, cut into parts, and everything that was put in |

| To do this | Function | Name |
| --- | --- | --- |
| read a model | `0x265F48` | `RpClumpStreamRead` |
| draw it | `0x266CE8` | `RpClumpRender` |
| copy it, free it | `0x266F58`, `0x2654D0` | `RpClumpClone`, `RpClumpDestroy` |
| go over all pieces | `0x266A38` | `RpClumpForAllAtomics` |
| give a piece another shape | `0x267268` | `RpAtomicSetGeometry` |
| go over all materials of a shape | `0x26A050` | `RpGeometryForAllMaterials` |
| give a material another texture | `0x26B990` | `RpMaterialSetTexture` |
| make a light, set its colour | `0x26A9C0`, `0x26AB40` | `RpLightCreate`, `RpLightSetColor` |

A copy of a model uses the same shapes. Who changes a shape changes it in all copies.

## Changing a shape

A shape is changed between `0x26A1B0` (`RpGeometryLock`) and `0x2685C0` (`RpGeometryUnlock`). At the end the triangles are sorted
by material and joined to long strips. That takes time, so it is not for every frame.

## Worlds

A world is cut in two again and again. At the end are the parts with the triangles. The camera first finds out which parts it
sees (`0x277D80`), and only those are drawn (`0x277340`). A piece of a model knows in which parts it is, so it gets the lights
from there.

| To do this | Function | Name |
| --- | --- | --- |
| read a world, free it | `0x263E00`, `0x2762C8` | `RpWorldStreamRead`, `RpWorldDestroy` |
| draw it | `0x277340` | `RpWorldRender` |
| put a camera, a light, a model in | `0x2786F0`, `0x278A68`, `0x278888` | `RpWorldAddCamera`, `RpWorldAddLight`, `RpWorldAddClump` |
| go over all parts | `0x2772A0` | `RpWorldForAllWorldSectors` |

## The added parts

| Part | What it does | Joined at the start by |
| --- | --- | --- |
| `RpHAnim` | the skeleton: number and matrix of each bone | `0x25BED0` |
| `RpSkin` | which bones pull each point, up to four | `0x261D08` |
| `RtAnim` | plays animations made of keys | `0x249368` |
| `RpMatFX` | materials that mirror, look bumpy, or have two pictures or a moving one | `0x25E410` |
| `RpCollision` | finds what a line or a ball touches | `0x2587A8` |
| `RpUserData` | own numbers and words in a model file | `0x23D458` |
| `RpPTank` | draws very many particles at once | `0x21CF60` |
| `RpMorph` | a shape that turns into another one. The game uses it for one kind of part (`0x1A4B88`) | `0x260108` |
| `RpPVS` | which parts of a world can be seen from where | `0x253268` |
| `RpPDS` | a numbered list of ways of drawing | `0x23E690` |

### Skeleton and animation

`0x248770` starts an animation, `0x248B30` goes on by some time and `0x249D78` jumps to a time. Each kind of key has its own
functions for mixing, reading and writing (`0x2493A0`). Two kinds are there:

| Kind | Bytes for a key | Functions |
| --- | --- | --- |
| the usual one | 36 | `0x25C4B0` to `0x25D3A8` |
| the small one | 22, and 24 more for the whole animation | `0x2C5F20` to `0x2C7618` |

After that `0x25B290` works out the matrices of all bones.

### Skin

For each point the skin says which bones pull it and how strong. The second math unit of the console has room for only
some bones at once. A model with more gets cut into parts (`0x24A618`).

### Material effects

`0x25E540` sets the effect of a material and `0x25EB40` gets it. The effects are bumps, mirror, both together, two pictures, a
picture that moves, and two pictures that move. `0x25F218` sets the matrices for the moving ones.

### Collision

`0x256090` goes over all triangles of a world that a line, a point, a ball or a box touches. To be quick it uses a search tree
that `0x256D80` makes. The game calls it for shadows on the floor.

### Particles

`0x21E5A8` is the main function, the rest is chosen by what the particles have: size, turning, colour, part of the picture. Each
mix has its own function (`0x225770` and `0x239620` choose them), once for a fast way through the second math unit and once
without.

## How sure is this?

Models, worlds, skeleton, skin, effects and animation are sure in what they do. `RpPVS` and `RpMorph` were only looked at from
outside. The function that makes the hidden parts is there, but the game has no call for it, so it was most likely
never used.
