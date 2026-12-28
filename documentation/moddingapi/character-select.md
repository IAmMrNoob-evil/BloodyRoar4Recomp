# characterSelect

The screen where the players choose their fighters.

```cpp
Slot shadow = characterSelect.add("SHADOW XION", Fighter::Xion);
shadow.smallPicture("pictures/small.png");
shadow.bigPicture("pictures/big.png");
shadow.health(80, 130);
```

This makes a new slot with Xion behind it. What you set for it does not show on the game's own Xion. The model and the moves are
still his. For a slot with files of its own, see [Characters](characters.md).

## Methods

| Method | Gives you | |
|---|---|---|
| `add(name, fighter)` | [`Slot`](#slot) | A new slot at the end. The name is up to 20 letters |
| `add(name, fighter, costume)` | [`Slot`](#slot) | The cursor starts with that costume |
| `addCharacter(name, base)` | [`Slot`](#slot) | A [character of your own](characters.md), with its files in `chr/NAME` |
| `addButton(name, function)` | [`Slot`](#slot) | A slot with "?" that only runs your function |
| `find(fighter)`, `find(name)` | [`Slot`](#slot) | One that is there: `find(Fighter::Nagi)`, `find("SHADOW XION")` |
| `lookForNew()` | number | Looks for new characters and files in the mods' folders while the game runs, and gives how many characters have something new. The next fight has them. Not in `events.draw`, and not while character select is open |
| `characters` | list of `Character` | The [characters](characters.md) of all mods, without the hidden ones, see [below](#all-characters) |
| `unlock(fighter)` | | Makes a secret fighter choosable |
| `lock(fighter)` | | Makes one secret again |
| `resetLock(fighter)` | | Undoes both: as it is in the player's save |
| `columns(count)` | | Portraits in a row; 0 is automatic |
| `cursor(player)` | [`Cursor`](#cursor) | What player 1 or 2 is looking at |

The secret fighters are Long, Shina, RyohoDragon, Uranus and Kohryu. Unlocking them here does not change the save.

## Slot

| Method | |
|---|---|
| `name(text)` | The name, also under the health bar in the fight |
| `smallPicture(path)` | In the grid, 56 x 76 |
| `bigPicture(path)` | Beside it, 256 x 256, transparent around the fighter, looking **to the left** |
| `namePicture(path)` | A picture instead of the name on the big one, 256 x 64 |
| `barPicture(path)` | A picture instead of the name under the health bar, up to 200 x 14 |
| `tint(color)` | Colours the portrait: `tint(colors.blue)`. White is normal |
| `health(health, beast)` | Its own health and beast gauge, 1 to 9999: 100 is the usual amount, 200 twice as much, 0 is the game's own. `beast` can be left out |
| `files(folder)` | Files of its own: makes a [character](characters.md) out of the slot |
| `setPartner(slot)`, `setPartner(fighter, costume)` | Always has this one [at its side](characters.md#a-partner) |
| `addSpecialMove(input, function)`, `addCombo()` | [Moves](characters.md#moves-of-its-own) that only this slot has |
| `addCostume(costume)` | A [costume](costumes.md) that only this slot has |
| `fighter(fighter, costume)` | Puts another fighter behind it. `costume` can be left out |
| `hide()`, `show()`, `moveBefore(slot)`, `moveToEnd()` | |
| `onSelect(function)` | Runs when a player chooses it. Return `After::Stay` to refuse |
| `item()` | The same slot as a menu [`Item`](menus.md#item) |

`id` is its number. `costumes` is the list of costumes it can be chosen with. Each has a `number`, for a [fight of your own](match.md), and a
`name`, which is empty for the game's own ones. `saved` is another number each time a file in the character's folder is saved. It reads the
folder, so only ask now and then.

Pictures are PNG, TGA or BMP files in your mod's folder and are brought to the right size. A missing one is in the log, and the slot
shows the fighter's own.

All of it works on the game's slots too:

```cpp
characterSelect.find(Fighter::Nagi).tint(Color{120, 160, 255});
```

## All characters

`characterSelect.characters` has every character that a mod added, yours and other people's:

```cpp
events.matchStart([] {
    for (const Character &one : characterSelect.characters)
        print(one.name + " is based on " + nameOf(one.base));
});
```

| Name | Type | |
|---|---|---|
| `name` | `std::string` | What `characterSelect.find` finds it by |
| `base` | `Fighter` | The fighter it is based on |
| `slot` | [`Slot`](#slot) | Its slot. In a fight, `player.slot == one.slot.id` tells who plays it |

In `start()` the characters of mods that start after yours are still missing.

## Rules

`characterSelect.rules` is the screen after the fighters: stage, time, rounds and handicap.

```cpp
characterSelect.rules.stage = 6;
characterSelect.rules.time = 90;
```

| Name | Type | | |
|---|---|---|---|
| `open` | `bool` | read | The screen is there |
| `stage` | `int` | read, change | 1 to 11, 0 is RANDOM |
| `time` | `int` | read, change | 20, 40, 60 or 90, 0 is no limit |
| `rounds` | `int` | read, change | To win, 1 to 5 |
| `handicap` | `int` | read, change | -4 to 4. 0 is even, above it player 1 has more health |

While the screen is open, they change at once. Before that, they are what it opens with, and the players can still change them.

## Cursor

| Name | Type | |
|---|---|---|
| `slot` | [`Slot`](#slot) | Empty when the player is not choosing: check it with `if (cursor.slot)` |
| `fighter` | [`Fighter`](fighters.md#names) | |
| `costume` | `int` | 0 is the first |

## Examples

All secret fighters open:

```cpp
for (Fighter secret : {Fighter::Long, Fighter::Shina, Fighter::RyohoDragon, Fighter::Uranus, Fighter::Kohryu})
    characterSelect.unlock(secret);
```

Nobody may play Nagi:

```cpp
characterSelect.find(Fighter::Nagi).onSelect([] {
    print("not her!");
    return After::Stay;
});
```
