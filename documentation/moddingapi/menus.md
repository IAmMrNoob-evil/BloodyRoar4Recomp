# menus

Add items to the game's menus, and change or remove what is there.

```cpp
menus.pause.add("REFILL HEALTH", "Player 1 gets full health", [] {
    match.players[0].health = match.players[0].maxHealth;
    return After::Close;
});
```

`"REFILL HEALTH"` is the label, the second text is the line at the bottom of the pause menu (you can leave it out), and the function
runs when the player picks the item.

## The menus

| | |
|---|---|
| `menus.main` | Main menu |
| `menus.pause` | Pause menu, in every kind of fight |
| `menus.quit` | Its YES / NO question |
| `menus.options` | Options |
| `menus.gameSettings`, `menus.audioSettings`, `menus.playerData`, `menus.memoryCard` | The pages of the options |
| `menus.trainingActions`, `menus.trainingDisplay` | Training's pages in the pause menu |
| `menus.rules` | START, STAGE, TIME, ROUNDS and HANDICAP |
| `menus.career`, `menus.careerHelp` | Career |

## Menu

| Method | Gives you | |
|---|---|---|
| `add(label, function)` | [`Item`](#item) | Adds an item at the end |
| `add(label, help, function)` | [`Item`](#item) | The same with a help text |
| `addSubmenu(label, help)` | `Menu` | Adds an item that opens a menu of its own. `help` can be left out |
| `find(label)` | [`Item`](#item) | The item with that label, the game's or another mod's |

Labels can have up to 31 plain letters, help texts 95. About 20 fit into the pause menu and 12 into the main menu.

## What happens after your function

| It returns | |
|---|---|
| nothing | The menu stays open |
| `After::Stay` | The same |
| `After::Close` | Pause menu: back to the fight. Other menus: leave the submenus |

## Submenus

```cpp
Menu extras = menus.pause.addSubmenu("EXTRAS");
extras.add("HIDE HUD", [] { hud.hide(); });
extras.add("SHOW HUD", [] { hud.show(); });
```

BACK comes by itself. A submenu can have submenus.

Mods can share one: `menus.shared("extras", "EXTRAS")` is the same menu for every mod that uses the name `"extras"`. Open it with an
item: `menus.main.add("EXTRAS").opens(menus.shared("extras"));`

## Item

Works on your items, on the game's and on other mods':

```cpp
Item versus = menus.main.find("VERSUS");
versus.rename("FIGHT A FRIEND");
versus.moveToEnd();
```

| Method | |
|---|---|
| `rename(label)` | Another label |
| `help(text)` | Another help text |
| `hide()`, `show()` | Removes the item, brings it back |
| `moveBefore(item)`, `moveToEnd()` | Another place |
| `onSelect(function)` | Runs your function when it is picked, before the game does something |
| `opens(menu)` | Picking it opens a submenu |

`item.id` and `menu.id` are their numbers.

`find` always takes the label an item had first, even if it was renamed. If there is none, the item is empty: check it with
`if (versus)`.

In `onSelect` on one of the game's items, returning nothing or `After::Default` lets the game do what it always does. `After::Stay` stops
that.

## Example: an item that switches something

A function can take the item it belongs to:

```cpp
static bool hidden = false;

void start()
{
    menus.pause.add("HIDE HUD", [](Item item) {
        hidden = !hidden;
        if (hidden)
            hud.hide();
        else
            hud.show();
        item.rename(hidden ? "SHOW HUD" : "HIDE HUD");
    });
}
```

To put an item above QUIT: `item.moveBefore(menus.pause.find("QUIT"));`
