# Characters

A character of your own: a new slot on character select with its own files, name, health and ID. It starts from one of the game's
fighters, its **base**, and the base stays as it is. Both can even fight each other.

## Without code

```
mods\my_character\
    mod.ini
    chr\
        kai\
            character.ini
            0000_ps2.dff      the body
            0000_ps2.txd      its textures
            0010_ps2.dff      the beast
            0000.mot          the moves
            big.png
```

The folder is like one of the game's own, `chr/nag`, and the files have the same names as there. `mod.ini` only needs a `name`.
`character.ini`:

```ini
name = KAI
base = nagi
health = 120
```

| Line | |
|---|---|
| `base` | The fighter it starts from, needed: nagi, yugo, bakuryu, gado, shenlong, stun, uriko, alice, xion, ryoho & mana, busuzima, long, shina, ryoho & dragon, uranus, kohryu, jenny, reiji |
| `name` | Up to 20 letters, also under the health bar. Without it, the folder's name |
| `health`, `beast` | 100 is the usual amount |
| `partner = NAME` | Always has this one at its side, see [partners](#a-partner) |
| `hidden = 1` | Not on character select, for one that is only a partner |
| `0000.mot = chr/ali/0000.mot` | Takes a file of the game, see [below](#taking-the-games-files) |

**You only need the files that are different.** Everything else comes from the base.

### The files

| Files | |
|---|---|
| `0000_ps2.dff`, `0000_ps2.txd`, `0000.anm`, `0000_01_ps2.dff` ... | The main costume: body, textures, head and hands |
| `0010_ps2.dff` ... | Its beast |
| `0100_...` and `0110_...`, `0200_...` and `0210_...` | More costumes, if you want. Triangle goes through them |
| `0000.mot` | Everything it does in a fight |
| `1000_ps2.dff`, `1001_ps2.dff` ... `2000.par`, `2000_ps2.txd` | Its effects |
| `3100.cfg` and `3100.wfp` | Its voice, always both |
| `0000.seq`, `0010.seq`, `1000.seq` | The scripts: the fighter, the computer's way to play it, the effects |

The character has only the costumes in its folder. `extracted/files/chr` has the game's own as examples, after
`python tools/br4/unpack_all.py`. With the [Blender plugin](../../tools/blender/README.md) you can change them.

### Pictures

| File | |
|---|---|
| `small.png` | The portrait in the grid, 56 x 76 |
| `big.png` | The big picture, 256 x 256, transparent around the fighter, looking to the left |
| `name.png` | The name on the big picture, 256 x 64 |
| `bar.png` | The name under the health bar, up to 200 x 14 |
| `mune.png` | Any other name: the texture that is called so, in all costumes and effects |
| `0000_ps2\mune.png` | The same, only in `0000_ps2.txd` |

Without `name.png` and `bar.png` the name is written in the game's letters.

### Taking the game's files

Files of the game do not have to be in your folder. A line in `character.ini` takes them from the player's own copy, so you can share
your mod without them:

```ini
0000 = chr/nag/0200
0010 = chr/nag/0210
0000.mot = chr/ali/0000.mot
```

- With an ending it is one file.
- Without one it is a whole costume: Nagi's third is the main one here. The second line is its beast.
- A file in your folder wins over a line.

**Bodies and moves of different fighters** do not always fit, because each has its own bones. We tried Xion's body on Nagi, and Nagi with
Alice's moves: both could walk, hit and change into the beast. Others can look twisted. When it does, use the fighter whose body you take as the base.

## Moves of its own

There are two parts, and only this character gets them:

**1. How the moves look:** without this they are the base's animations, only used in another way. Your own go into `0000.mot` in its folder: import the base's `chr/nag/0000.mot` in Blender with the
[plugin](../../tools/blender/README.md), change the moves and export it. [Animations and moves](../animations.md) says which number is which.

**2. What the moves do:** inputs, damage, timing and combos are a little code:

```cpp
void start()
{
    Slot kai = characterSelect.find("KAI");   // the name in character.ini

    Attack kick;
    kick.animation = 163;                     // one of Nagi's, or your changed one in 0000.mot
    Hit &hit = kick.addHit();
    hit.windup = 17;
    hit.damage = 30;
    hit.addHitBox(17);                        // the right foot
    kai.addSpecialMove("44K", [kick](Player &player) { player.startAttack(kick); });

    Combo combo = kai.addCombo();
    combo.add("22K", 19);
    combo.add("P", 1).latest = 30;
}
```

`addSpecialMove` and `addCombo` work as on the page about [fighters](fighters.md#your-own-special-move). There, `fighters.get(Fighter::Nagi)` gives a move
to Nagi, here it is for KAI alone. The base's other attacks stay, with their damage and inputs. An own move with the same input runs instead of
them.

**Example:** `own_character` is this, ready to build.

## Another body

- **Bones:** every fighter has the same 34 numbered bones for the body, and more of its own for hair and clothes. Moves, hits and effects find
  a bone by its number.
- **Another fighter's skeleton** comes along with its body: take or change the `.dff` of the fighter whose shape is closest.
- **A skeleton of your own** does not work yet. The Blender plugin exports a changed shape on the bones that are there, but no moved or
  added bones.

### Big models and textures

We tried a model with 18,000 triangles (Nagi has about 6,500) and textures cut out of 2048 x 2048 pictures. It works, with this in mind:

- Give the game [more memory](game.md#more-memory), or the fight loads forever.
- One texture can be 512 x 512, with 16 or 256 colors. Cut a bigger picture into tiles, each with a material of its own.
- Every big texture is sent to the graphics chip again for every picture. Put faces of one color on a small texture with color spots:
  that alone doubled the speed of a fight with two of these models.
- Let at most two bones pull a point. With three or four, some points went to the wrong place.
- A character needs to run on slower PCs too, so also try it against itself.

## A partner

Like Ryoho & Mana: two characters, and one brings the other along. `partner` takes the name of a character of yours or a fighter of the game.

```ini
; chr/kai/character.ini
name = KAI
base = nagi
partner = rin
```

```ini
; chr/rin/character.ini
name = RIN
base = alice
hidden = 1
```

- **Both sides or nobody.** If both players have a partner and there is room for only one, nobody gets one, so that the fight is fair. The log
  says how much memory is missing. With the usual 32 MB that is most of the time: use [more memory](game.md#more-memory).
- Health and beast gauge are shared.
- Special moves and combos of your own only work for the character the player controls.

## With code

```cpp
Slot kai;

void start()
{
    kai = characterSelect.addCharacter("KAI", Fighter::Nagi);
    kai.health(120);
    kai.bigPicture("pictures/kai.png");

    events.roundStart([] {
        for (Player &player : match.players)
            if (player.slot == kai.id)
                print("KAI is player ", player.id);
    });
}
```

`addCharacter` looks in `chr/kai`: the name in small letters, with `_` for spaces. Another folder is the third argument:
`addCharacter("KAI", Fighter::Nagi, "chr/other")`. Lines that take the game's files go into a `character.ini` there; leave out `base`, or there are two.

It gives you a [`Slot`](character-select.md#slot), so everything a slot can do works for it.

**Its ID** is `kai.id`, and `player.slot` says who is in a fight. `player.fighter` is still the base, because the game's
code goes by it: things for `Fighter::Nagi` count for KAI too. The game's fighters have the slots 1 to 18 and those of mods come after, so an ID is never one of theirs. It can change when other mods are added, so do not write the number down. It is not a `Fighter` number: those are another list.

**Nothing in `chr` replaces a fighter of the game**, even if the folder is called `nag`. Give the character a name of its own though: `find("NAGI")` finds the game's Nagi.

A partner: `kai.setPartner(rin)`, or `kai.setPartner(Fighter::Alice, 1)` for one of the game's in the second costume.

A fight with it, without the menus:

```cpp
MatchSetup setup;
setup.slots[0] = kai.id;
setup.fighters[1] = Fighter::Nagi;
match.loadFight(setup);
```

## In the workshop

The [workshop](workshop.md) has your character in its list, by its name. You can watch its animations there, and change its attacks and
boxes. **Copy as code** writes them for your character only, so its base stays as it is. The model itself you change in Blender, and
the fight [loads again](workshop.md#your-own-models) when you save it.

## Good to know

- A change to the base by another mod (its costume 1, its effects, its moves) also shows on a character that has no such file itself.
- Ryoho & Mana: your files are for Ryoho. Mana stays the game's.
- Scenes outside of fights show the base.
