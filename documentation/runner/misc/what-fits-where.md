# What fits where

While [the libraries](README.md) got their comments, some things came up that belong to the pages about the game. Those pages were
left as they are. This page keeps what was found, sorted by the page it fits to. It is all from reading the code, nothing was
tried in the running game.

## Models and animation

For [models](../models.md).

- **The model at `+0x38`** is an `RpClump`: a tree of bones, and pieces that hang on them. Each piece has a shape, and the shape
  has materials with colour and texture. See [what a model is made of](renderware-models.md).
- **Copies share their shapes.** Who changes the points of a shape changes them in every copy of that model.
- **The skeleton at `+0x4C`** is an `RpHAnim`. `0x110828` ties it to the bones (`0x25BBA8`), and `0x25B290` works out all
  matrices.
- **Skin:** each point of a shape follows up to four bones, each with its own strength. The second math unit has room for only
  some bones at once, so `0x24A618` cuts a model with more bones into parts.
- **Extra letters in the name of a texture:** `0x1105B8` looks for them and gives the material the effect
  "picture that moves" of the library (`0x25E540`).
- **Scenes (`.anm`):** `0x119118` gives a model such an animation, `0x119178` goes to a time, and `0x112238` takes the pose out. The
  library does the work: `0x248770` starts, `0x249D78` goes to a time, `0x248B30` goes on. `0x119028` is a step of the
  developers: it makes a small copy with 22 bytes for a key and not 36 (`0x2C7618`), and saves it as a file. Moves of fighters (`.mot`) do not use any of this.

## Files and loading

For [files and loading](../files.md).

- **`.dff`, `.bsp`, `.txd` and `.anm`** are files of RenderWare. They are made of blocks, and each block begins with 12 bytes: kind,
  length and version. The kinds are in the table on [the core page](renderware.md#files).
- **Files with `_ps2`** have the points of a model already in the order the second math unit wants. The plain ones have them in
  the normal order, and the list is made when the model is drawn for the first time (`0x27F710`).
- **From the disc:** `0x10A408` looks for a file with `0x2D7E88` and reads pieces of 2,048 bytes with `0x2D8AC0`. `0x2D8D50` tells
  the last error.
- **From the developers' computer:** `0x108A88` uses `0x2CF0E0` and `0x2CF720`.
- **RenderWare reads through the game:** `0x10DA58` puts in the game's own file functions, so the library can read out of the
  packs.

## Stages and walls

For [stages and walls](../stages.md).

- **The scenery** is an `RpWorld`. It is cut in two again and again, and at the end are parts with triangles. The camera finds the
  parts it sees (`0x277D80`), and only those are drawn (`0x277340`).
- **That is not the same as "parts that hide"** on the stages page. Those are models the game turns off by itself, whatever
  the camera sees.
- **Shadows on the floor:** `0x123A48` asks `0x256090` which triangles of the floor the shadow touches, and draws the picture
  again on each of them. `0x122658` sets the floor.
- **Walls and hits** do not use the collision of the library. The game has its own shapes for that.

## Effects

For [effects](../effects.md).

- **Trails, bands, sparks and flashes** are loose shapes: the game gives the points each frame (`0x2B94C8`), draws them (`0x2B8F70`)
  and is done (`0x2B9570`). 44 places in the game do this.
- **Particles** go through `RpPTank` of the library. It makes four corners out of each particle, turned to the camera. There is a
  function for each mix of size, turning and colour (`0x225770` chooses it).
- **Models whose picture moves** (command 2 of the things in a stage) use the effect "picture that moves" of a material. `0x1A4E10`
  finds the materials by the name of their texture and gives them a matrix with `0x25F218`. `0x1FFE28` does the same for
  effects.
- **Exact cutting:** a triangle that comes too near to the camera is normally left out. For trails, bands and shadows the game
  turns exact cutting on (`0x2AA6F8`, `0x2AA710`) and off again.

## The camera

For [the camera](../camera.md).

- `0x117090` hands the numbers over with `0x291528` (nearest distance) and `0x291600` (farthest distance). `0x1177B0` sets how wide the
  picture is with `0x2913A0`.
- The library works out the edges of the picture from that (`0x28FD80`). A model or a part of the stage outside of them is not
  drawn at all.

## Sound and videos

For [sound](../sound.md).

- **The decoder:** `0x21B480` makes it with `0x2DB898`. `0x21B890` makes the pictures, one after the other, with `0x2DBAF0`.
- **Picture and sound** are taken apart by `0x2DAC50`, which `0x219530` calls with the data from the disc.
- **The second processor:** `0x215F30` connects to `SSM.IRX` with `0x2CDE88`, and `0x215FF8` sends each command with `0x2CE058`.
- The inside of the decoder is from `0x2DB7E8` to `0x2E2D18`.

## Controllers

For [controllers](../controllers.md).

- `0x1069D0` opens the plugs with `0x2D98C0`.
- `0x1061F8` reads one controller: `0x2D9D78` tells if it is there, `0x2D9C10` gets buttons and sticks, `0x2DA348` runs the motors.
- It also turns on that buttons feel how hard they are pressed (`0x2DA6A8`).
- The port has its own code for all of these, except for what the game does with them.

## Menus

For [menus](../menus.md).

- **Memory card:** group `0x43` (`0x2116A8`) uses `0x2E3AF8` (kind and free room), `0x2E3CE8` (list of files), `0x2E33B0`, `0x2E3748`,
  `0x2E3860` and `0x2E3510` (open, read, write, close). Every command only starts something, `0x2E39D8` waits for it.
- **Pictures** are drawn flat, in points of the screen. `0x1A0120` and `0x1A0438` do that with `0x2879F8`.

## Developer leftovers

For [developer leftovers](../developers.md).

- **The memory card test** (TAGA) uses the same functions as the menus. Its command to format is `0x2E4008`. Everything on the
  card is lost then.
- **The START MENU** (`0x100950`) asks the library where the memory for textures begins and how large it is (`0x2B88A8`,
  `0x2B88B8`).
- **Two library parts nearly nobody uses:** which parts of a world can be seen from where (`RpPVS`) is joined at the start
  and then never called. Shapes that turn into others (`RpMorph`) have one user, `0x1A4B88`, by the developer FUMI.

## Frame data

For [frame data](../../frame-data.md), the part about replays.

- The second random number (`0x2F1E80`) is only for wind, blinking and drops in a background. The recorded fight was the same
  without setting it. A replay does not need it for the fight, but hair and clothes can move differently.

## Nothing found for

Career mode, the computer opponent, the developers' names, fights, what a fighter does, and animations in Blender.
