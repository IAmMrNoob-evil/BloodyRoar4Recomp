# Models, textures, fight moves and other files

A mod can put its own file in the place of almost any file of the game.

## Without code

Make a folder `files` in your mod. A file goes to the same place in it that it has in the game:

```
mods\my_moves\
    mod.ini
    files\
        chr\nag\0000.mot          Nagi's moves in a fight
        chr\nag\0000_ps2.dff      her model
        chr\nag\mune.png          one of her textures
        demo\nag\1020_cmp.anm     an animation of a scene
```

[`template_mod`](../moddingexamples/README.md) is such a folder to copy. Text files (`.txt`) in it are ignored.

To see what there is, unpack your copy of the game. The files are in `extracted/files` then, in the same folders:

```
python -I tools/br4/unpack_all.py
```

## A changed fighter, step by step

This is a whole mod without code: Nagi with a part removed and a texture painted over.

1. Unpack the game's files, see above, and install the plugin from `tools/blender`. Its [readme](../../tools/blender/README.md) says how.
2. In Blender, **Import model**: `extracted/files/chr/nag/0000_ps2.dff`. Her head and hands come along.
3. Change her. To remove a part, hide it with the eye in the list of the scene, or delete it. Paint on the textures if you want.
4. Copy the folder `template_mod` and give it your mod's name. Change the name and description in its `mod.ini`.
5. Select Nagi, **Export model**, and save into your mod's `files\chr\nag` as `0000_ps2.dff`. Changed heads, hands and textures are
   saved next to it. Leave all of them together.
6. Put your mod's folder into `mods`, start the game and pick her first outfit.

Never save over the files in `extracted`. Every export starts from them.

| In `files\chr\nag` | Changes |
|---|---|
| `0000_ps2.dff` | Her first outfit. `0100` is the second, `0200` the third, `0010`, `0110` and `0210` are the beast forms |
| `mune.png` next to a model | The texture `mune` of that model's outfit |
| `mune.png` without a model | The texture `mune` in all her outfits |
| `0000_ps2\mune.png` | The texture `mune` in `0000_ps2.txd`, so only in her first outfit |

Two mods can change different textures or models of the same fighter. If both change the same one, the mod that loads later wins.

The game keeps its textures packed in `.txd` files and cannot read a PNG. The mod support puts the picture into them while the game
loads. It is brought to the texture's size and number of colours. It can also be a TGA or BMP.

This changes what is there. To **add** an outfit next to the others, make a [costume](costumes.md).

## Fight moves from Blender

1. Open the fighter and `chr/nag/0000.mot` with the plugin in `tools/blender`, and change moves.
   [Animations and moves](../animations.md) says how, and which number is which move.
2. Export the moves into your mod, as `files\chr\nag\0000.mot`.
3. Start a fight.

The file has all of a fighter's moves in it, but **only the ones you changed count**. So two mods can change different moves of the
same fighter. If both change the same move, the mod that loads later wins. All other files are taken whole.

## With code

```cpp
game.replaceGFiles("chr/nag/0000.mot", "nagi.mot");
game.replaceGFiles("chr/nag/0000_ps2/mune.png", "top.png");
```

The first is the name in the game, the second is a file in your mod's folder.

## Good to know

- A changed file shows the next time the game loads it. For fight moves that is the next fight.
- `chr/cmn/0000.mot` has the moves that all fighters share. The game loads it once, so restart after changing it or switching its mod.
- Costumes and stages are made from the game's files with these changes, so theirs come on top.
- Files should not be much larger than the game's: the PS2's memory is small. When loading never ends, that is often why. The log in
  F2 > Mods warns you.
- The game needs every part of a model to be there with all its materials, or loading never ends. The plugin takes care of that when
  you hide or delete something. Models from other programs may not.
- **Do not share files you changed.** Even with your changes they are still the game's.

## Switching while the game runs

Mods that only have a `files` folder (no .dll, costumes or stages) can be switched while the game runs: the next fight that is loaded has the change. **Swap mods between fights** in the same tab turns that off.
