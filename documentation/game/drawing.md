# Drawing

## The library

The game draws with **RenderWare**, a graphics library that many games of that time used. It has its own memory of 15 MB. The game tells
it which models, lights and camera to use, and the library makes the commands for the graphics chip.

## One picture

1. The tasks of the frame put everything in its place.
2. The camera is handed over (`0x117090`). Nothing that is further than 200 meters away is drawn.
3. The tasks get [message](basics.md#tasks) 16, "draw what is in the stage", and then 64 for the life bars, menus and texts.
4. Models are drawn with their textures and lights (`0x114DB0`). A model whose ball around it is outside the picture is left out.
5. Fades and flashes come over it (`0x125338`).
6. The finished picture is shown (`0x1035A8`).

## Fighters

`0x141CF8` gets a fighter ready. **Far away it uses simpler hands** and other pieces. When a fighter is transparent, that is how far
`0x1269A0` has turned it invisible.

## Pictures and text

Menus, life bars and letters are flat pictures out of a `.txd` file.

| Function | What it does |
|---|---|
| `0x19FC70`, `0x19FD00` | loads a picture, finds it by name |
| `0x1A0D60`, `0x1A0E70`, `0x1A0E88` | place, size, color |
| `0x1A0120` | draws it |
| `0x1A0F70` to `0x1A1B30` | text and numbers |

The game has room for 512 pictures at a time. How a menu is put together is on [Menus and saving](menus.md).

Japanese letters are painted one by one into a picture when they are needed (`0x1A2618`). This code is in the US version too.

## Text for the developers

`0x1061A8` writes on the screen, everywhere and at any time. The numbers of the [developers' menus](developers.md) are made with it.

In a mod, use [`drawing`](../moddingapi/drawing.md). More about RenderWare: [the libraries](../runner/misc/README.md).
