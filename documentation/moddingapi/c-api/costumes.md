# Costumes

How costumes work, and how to make them without code, is on [this page](../costumes.md). These are the functions for doing it from C.

A change shows the next time the costume loads.

```c
int violet = api->costume_add(PS2X_FIGHTER_XION, "Shadow Xion", 0);
api->costume_recolor(violet, "*", 330, 20, 280, 90, 80); /* reds to violet, a bit darker */
api->costume_picture(violet, "face", "pictures/face.png");
```

| Function | |
|---|---|
| `costume_add(fighter, name, base)` | Adds a costume and returns its number for the functions here |
| `costume_find(fighter, number)` | The same for a costume that is there: the game's (from 0) or an added one |
| `costume_recolor(costume, texture, from, to, hue, saturation, brightness)` | New colours, [explained here](../costumes.md#new-colours) |
| `costume_picture(costume, texture, path)` | A picture in the place of a texture |
| `costume_file(costume, file, path)` | A file in the place of one in the game's archive |
| `costume_portrait(costume, path)` | The big picture on character select |
| `costume_count(fighter)` | How many the fighter has |

Paths start in your mod's folder.

A costume can belong to one slot of [character select](character-select.md) only, with `grid_add_costume(slot, violet)`. Triangle
then goes through that slot's costumes there, and the fighter's other slots do not have them.

**Example:** `shadow_xion`.
