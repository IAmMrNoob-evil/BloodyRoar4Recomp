# Anti-aliasing

The methods in **F2 > Settings > Anti-aliasing**. They are built into the game.

| | By | |
|---|---|---|
| Smooth edges | us | Blends the stairs along edges |
| FXAA | Timothy Lottes, in PCSX2's version (GPL-3.0) | Smooths everything a little, small text too |
| SMAA | Jorge Jimenez and others ([license](shaders/smaa/LICENSE.txt)) | Smooths edges by their shape, the rest stays sharp |
| SSAA | us, with PCSX2's renderers | Draws the game 2, 4 or 8 times as wide and high and shrinks it |
| FSR 1 | AMD ([license](shaders/fsr1/license.txt)) | Draws the game smaller than the window, enlarges and sharpens it |

`SMAA.hlsl`, `AreaTex.h`, `SearchTex.h`, `ffx_a.h` and `ffx_fsr1.h` are the authors' own files, unchanged.

After changing a shader run `python -I pack.py`, which puts them into `shaders.inc`, and build the game.
