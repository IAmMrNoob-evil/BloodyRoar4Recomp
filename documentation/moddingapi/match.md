# match

The fight that is going on.

```cpp
events.roundStart([] {
    print("round ", match.round, ": ", match.players[0].name, " against ", match.players[1].name);
});
```

## Properties

| Name | Type | | |
|---|---|---|---|
| `players` | list of [`Player`](player.md) | | The two players: `players[0]` is player 1, `players[1]` is player 2. [Partners](player.md#partner) are not in it |
| `running` | `bool` | read | There is a fight, with its intro and its end |
| `fighting` | `bool` | read | A round is on right now |
| `paused` | `bool` | read | The pause menu is open |
| `round` | `int` | read | 1 for the first round |
| `roundsToWin` | `int` | read | How many rounds a player needs |
| `winner` | `int` | read | 1 or 2 when the match is won, before that 0 |
| `state` | `MatchState` | read | See below |
| `comStrength` | `int` | read, change | How strong the computer plays, 0 to 255. The game sets it again each round |
| `showBoxes` | `bool` | read, change | Shows what hits and what can be hit, drawn by the developers' own code |
| `showCollision` | `bool` | read, change | Shows the [collision boxes](player.md#hurtboxes-and-collisionboxes) in yellow |
| `phase` | `int` | read | The game's own number for the moment, finer than `state` |
| `address` | `uint32_t` | read | Where the game keeps the match in its [memory](memory-and-hooks.md) |

Outside a fight, `running` is `false` and the numbers are 0.

| Method | |
|---|---|
| `player(number)` | Player 1 or 2, when you have the number in a variable |
| `quit()` | Leaves the match, back to the start of the game. In a pause it waits until that is over |
| `loadFight(setup)` | Starts the fight in a [`MatchSetup`](#matchsetup), without the menus. `false` if the stage or a fighter is missing |

## MatchSetup

A fight for `match.loadFight`. Set what you want, the rest stays as it is in the table.

```cpp
void start()
{
    menus.main.add("QUICK FIGHT", [] {
        MatchSetup setup;
        setup.stage = 6;
        setup.fighters[0] = Fighter::Gado;
        setup.fighters[1] = Fighter::Alice;
        setup.handicap[0] = 125;
        setup.computer[1] = true;
        match.loadFight(setup);
    });
}
```

| Name | Type | Without it | |
|---|---|---|---|
| `stage` | `int` | 1 | The [stage](stages.md)'s number, 1 to 11 |
| `fighters[2]` | `Fighter` | Nagi, Xion | `[0]` is player 1, `[1]` is player 2 |
| `costumes[2]` | `int` | 0, 0 | 0, 1 and for some fighters 2. With a slot: a `number` out of [`slot.costumes`](character-select.md#slot), and 0 is its main one |
| `computer[2]` | `bool` | false, true | `true`: the computer plays this one. Both can be the computer, or both a player |
| `comStrength` | `int` | 128 | How strong the computer plays, 0 to 255 |
| `handicap[2]` | `int` | 95, 95 | The health of each. The game's own menu goes from 80 to 125 |
| `rounds` | `int` | 2 | How many a player needs to win, 1 to 5 |
| `slots[2]` | `int` | 0, 0 | The `id` of a [`Slot`](character-select.md#slot): then this side is what is in it, for [characters of your own](characters.md) |
| `mode` | `Mode` | `Mode::Versus` | See below |
| `time` | `int` | 60 | 20, 40, 60 or 90 seconds, 0 is no limit. Another number takes the nearest one |

- **`mode`** can be all but `Career`, which has no single fight to start: `loadFight` gives `false`. The rules are those of the mode:

  | | |
  |---|---|
  | `Versus`, `ComBattle` | As you set it. In `ComBattle` the computer has its own strength |
  | `Training`, `Sparring` | No rounds. The other fighter stands still in training |
  | `Arcade`, `Survival`, `TimeAttack` | Your fight is the first one, then the mode goes on with its next opponent. `Survival` and `TimeAttack` always have 60 seconds |

- **When it starts:** right away in the main menu, in character select and in a fight, which ends then. Anywhere else it waits until one of
  them is there. In a pause it waits until that is over.
- **In `events.matchEnd`** the winner's pose is shown first, then your fight comes. That way you can put fights in a row.
- **After the fight** the game goes back to its start screen, if no other fight is waiting.
- Not tried yet: stages and costumes that a mod added.

## match.timer

| Name | Type | | |
|---|---|---|---|
| `seconds` | `int` | read | Left in this round |
| `frames` | `int` | read | The same in frames, 60 a second |
| `stopped` | `bool` | read, change | The time stands still |

## match.speed

| Method | |
|---|---|
| `freeze(frames)` | Stands the whole fight still for that many frames |
| `slowMotion(speed, frames)` | 0.5 is half as fast. `frames`: how long. Without it, until `stopSlowMotion()` |
| `stopSlowMotion()` | |

```cpp
events.knockOut([](Player &player) { match.speed.slowMotion(0.3f, 90); });
```

## match.arcade

| Name | Type | | |
|---|---|---|---|
| `opponents` | list | read | Who comes in arcade, in order. Each one has a `fighter` and a `stage` you can change. Empty until arcade starts |
| `current` | `int` | read, change | The place in the list, 0 is the first |

## MatchState

| | |
|---|---|
| `MatchState::None` | No fight |
| `MatchState::Intro` | A round is about to start |
| `MatchState::Fighting` | The round is on |
| `MatchState::RoundOver` | Knock-out or time up |
| `MatchState::MatchOver` | Somebody has won the match |

You rarely need it, because there are [events](events.md) for each of these.

## Examples

Both players start each round with a full beast gauge:

```cpp
events.roundStart([] {
    for (Player &player : match.players)
        player.beast = player.maxBeast;
});
```

Say who won:

```cpp
events.matchEnd([] {
    if (match.winner)
        print(match.player(match.winner).name, " wins!");
});
```
