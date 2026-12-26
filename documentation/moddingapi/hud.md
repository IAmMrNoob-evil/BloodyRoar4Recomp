# hud

The bars, names and the timer in a fight.

```cpp
hud.timer.move(0, 380);        // to the bottom of the screen
hud.player2.bars.size(0.5f);   // half as big
hud.player1.name.hide();
```

## Parts

| | |
|---|---|
| `hud.timer` | The timer |
| `hud.roundCall` | "ROUND 1", "FIGHT", "K.O." |
| `hud.player1.bars`, `hud.player2.bars` | Health and beast bars |
| `hud.player1.name`, `hud.player2.name` | The names under them |
| `hud.player1.rounds`, `hud.player2.rounds` | Round markers |
| `hud.player1.hits`, `hud.player2.hits` | Hit counters |

## Methods of a part

| Method | |
|---|---|
| `move(right, down)` | Moves it, counted from where it normally is. The game's picture is 640 wide and 448 high |
| `size(times)` | `2` is twice as big, `0.5f` half |
| `hide()`, `show()` | |
| `reset()` | Everything as the game has it |
| `position(x, y)` | Puts where it is now into your two `float`s. `false` when the game is not showing it |

`hud`, `hud.player1` and `hud.player2` have `hide()` and `show()` too, for all their parts at once.

They stay that way in all fights until something changes them. All mods share the HUD: the last change wins.

## Example

Hide the HUD while the game is paused, for screenshots:

```cpp
events.paused([] { hud.hide(); });
events.resumed([] { hud.show(); });
events.matchLeft([] { hud.show(); });
```
