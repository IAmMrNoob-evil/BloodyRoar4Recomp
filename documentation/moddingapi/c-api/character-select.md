# Character select

The portraits are the items of the menu `PS2X_MENU_FIGHTERS`. All [menu functions](screens-and-menus.md) work on them, and
the ones here do the rest.

## A new slot

```c
int slot = api->menu_add(PS2X_MENU_FIGHTERS, "SHADOW XION", 0, 0, 0);
api->grid_set_fighter(slot, PS2X_FIGHTER_XION, -1); /* who is behind it */
api->grid_set_name(slot, "SHADOW XION");
```

The slot has its own number, and what you set for it does not show on the game's own Xion. The model and the moves are still
the fighter's. The grid makes room by itself.

A slot without a fighter is a button: it shows "?", and choosing it only runs the function you gave to `menu_add`.

| Function | |
|---|---|
| `grid_set_fighter(item, fighter, costume)` | Who a slot shows and chooses. `costume` is the one the cursor starts with, -1 leaves that alone. Fighter 0 takes it back |
| `grid_set_name(item, name)` | The name, in the game's letters, up to 20. Also under the health bar in the fight |
| `grid_set_picture(item, which, path)` | A picture of its own, see below |
| `grid_set_color(item, color)` | Tints the portrait; white is normal |
| `grid_add_costume(item, costume)` | A costume that only this slot has, see [costumes](costumes.md) |
| `grid_set_health(item, health, beast)` | Its own health and beast gauge, 1 to 9999: 100 is the usual amount, 200 twice as much, 0 is the game's own |
| `grid_columns(columns)` | How many portraits are in a row; 0 is automatic |
| `grid_cursor(player, &fighter, &costume)` | Which slot a player's cursor is on, 0 if nobody is choosing |
| `grid_unlock(fighter, state)` | See below |

All of them work on the game's own portraits too. Find those by the name in capitals:

```c
int nagi = api->menu_find(PS2X_MENU_FIGHTERS, "NAGI");
api->grid_set_color(nagi, PS2X_RGBA(120, 160, 255, 255));
```

## Pictures

PNG, TGA or BMP files in your mod's folder. They are brought to the right size.

| `which` | Size | |
|---|---|---|
| `PS2X_PICTURE_SMALL` | 56 x 76 | In the grid |
| `PS2X_PICTURE_BIG` | 256 x 256 | Beside it, transparent around the fighter. It should look **to the left**; the game mirrors it for the other side |
| `PS2X_PICTURE_NAME` | 256 x 64 | The name on the big one, instead of `grid_set_name`'s |
| `PS2X_PICTURE_BAR` | up to 200 x 14 | The name under the health bar, instead of `grid_set_name`'s |

```c
if (!api->grid_set_picture(slot, PS2X_PICTURE_SMALL, "pictures/small.png"))
    api->log("pictures/small.png is missing"); /* the slot shows the fighter's own then */
```

A picture that is set while the screen is open shows the next time it opens. `tools\br4\select_pictures.py` saves the
pictures of your copy of the game into `extracted\select`, to see how they look (it needs Python).

## Secret fighters

Long, Shina, Ryoho & Dragon, Uranus and Kohryu are "?" until they are unlocked.

```c
api->grid_unlock(PS2X_FIGHTER_LONG, 1); /* 1 unlocked, 0 secret, -1 as in the player's save */
```

The save is not changed.

## Stopping a choice

```c
static int not_her(int menu, int item, void *user)
{
    (void)menu;
    (void)item;
    (void)user;
    return PS2X_MENU_STAY; /* refused; PS2X_MENU_DEFAULT lets the game take it */
}
```

with `api->menu_on_select(PS2X_MENU_FIGHTERS, nagi, not_her, 0);`. In that function, `grid_cursor(-1, ...)` tells you about the
player who chose.

## The fighters

`PS2X_FIGHTER_` and: `ALICE`, `BAKURYU`, `BUSUZIMA`, `GADO`, `JENNY`, `KOHRYU`, `LONG`, `NAGI`, `REIJI`, `RYOHO_DRAGON`,
`RYOHO_MANA`, `SHENLONG`, `SHINA`, `STUN`, `URANUS`, `URIKO`, `XION`, `YUGO`

**Examples:** `shadow_xion` is a whole slot, `secret_fighters` unlocks.
