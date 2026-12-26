# Costumes

A costume starts as a copy of one of the fighter's own, and you only say what is different. On character select, triangle goes
to it after the game's.

## Without code

```
mods\my_costume\
    mod.ini
    costumes\
        red_nagi\
            costume.ini
            portrait.png    (if you want)
            sukart.png      (if you want: a texture)
```

There can be several folders in `costumes`. `mod.ini` only needs a `name`. `costume.ini`:

```ini
fighter = nagi
name = Red Nagi
base = 0
recolor kata* = 120
```

| Line | |
|---|---|
| `fighter` | nagi, yugo, bakuryu, gado, shenlong, stun, uriko, alice, xion, ryoho & mana, busuzima, long, shina, ryoho & dragon, uranus, kohryu, jenny, reiji |
| `name` | What character select shows, up to 14 letters |
| `base` | Which of the game's costumes it starts from: 0, 1 and for some fighters 2 |
| `change` | Instead of `base`: changes the game's costume with that number, and adds none |
| `recolor` | New colours, see below |
| `export` | 1 saves all textures into the folder at the next start, for painting |

### New colours

```
recolor TEXTURE = HUE SATURATION BRIGHTNESS FROM-TO
```

- **HUE** turns the colours, in degrees: 120 makes red green, 240 makes red blue.
- **SATURATION** and **BRIGHTNESS** are in percent; 100 is as it was.
- **FROM-TO** is which colours are changed. `340-12` is only the reds, which leaves skin alone. `0-360` is all.
- Everything after HUE can be left out.
- **TEXTURE** can have `*` in it: `kata*` is everything that starts with `kata`. Without a texture it is for all.

### Painting textures

1. Put `export = 1` into `costume.ini` and start the game. The textures are in the folder now, as pictures.
2. Paint the ones you want and delete the others.
3. Set `export = 0`.

A picture has the name of its texture (`sukart.png`) and can be PNG, TGA or BMP. It is brought to the texture's size and number
of colours. `export` never writes over a picture that is there.

`portrait.png` is the big picture on character select: 256 x 256, transparent around the fighter, looking to the left.

### Models

A file with the name of one in the game's archive takes its place: `0000_ps2.dff` is the model of costume 0, `0010_ps2.dff` that
of its beast. It has to be in the game's own format.

**Do not share pictures you exported or painted over.** They are still the game's. Share your `recolor` lines, or pictures you
made yourself.

## With code

The same from a mod's code:

```cpp
Costume violet = fighters.get(Fighter::Xion).addCostume("Shadow Xion");
violet.recolor("*", {.hue = 280, .saturation = 90, .brightness = 80, .from = 330, .to = 20}); // reds to violet
violet.picture("face", "pictures/face.png");
```

### fighters.get(fighter)

| Method | Gives you | |
|---|---|---|
| `addCostume(name)` | `Costume` | A new one, as a copy of the fighter's first |
| `addCostume(name, copyOf)` | `Costume` | As a copy of the game's costume with that number, from 0 |
| `findCostume(number)` | `Costume` | One that is there: the game's, from 0, or an added one |
| `costumeCount()` | `int` | How many the fighter has, at most 100 |

What else `fighters.get(...)` can do is on [its page](fighters.md).

### Costume

| Method | |
|---|---|
| `recolor(texture, colors)` | New colours, see below. `"*"` is all textures |
| `picture(texture, path)` | A picture in the place of a texture |
| `file(name, path)` | A file in the place of one in the game's archive, such as a model |
| `portrait(path)` | The big picture on character select |

`id` is its number.

`recolor` takes these, and you can leave out what you do not need, but keep the order:

| | |
|---|---|
| `.hue` | Turns the colours, in degrees |
| `.saturation`, `.brightness` | In percent; 100 is as it was |
| `.from`, `.to` | Which colours are changed; without them all |

Paths start in your mod's folder. Changes show the next time the costume loads.

A costume can belong to one slot of [character select](character-select.md) only: `slot.addCostume(violet);`. Triangle then goes
through that slot's costumes there, and the fighter's other slots do not have them.

**Examples:** `blue_nagi` without code, `shadow_xion` with code.
