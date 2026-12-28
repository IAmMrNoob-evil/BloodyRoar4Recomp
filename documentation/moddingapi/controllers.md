# controllers

What is pressed on the controllers, everywhere in the game. What a **fighter** presses is in [`player.input`](player.md#input).

```cpp
events.everyFrame([] {
    if (controllers.players[0].pressed(Button::Select))
        print("select!");
});
```

`controllers.players[0]` and `[1]` are the two controllers, `controllers.any` is both as one.

| Name | |
|---|---|
| `held(button)` | It is down |
| `pressed(button)`, `released(button)` | It went down, or up, in this frame |
| `repeated(button)` | Like `pressed`, and again and again while it is held, as in menus |
| `press(button)` | As if it was pressed for one frame. For a fighter's attacks use [`player.press`](player.md) |
| `pressure(button)` | How hard, 0 to 255. Not for Start, Select, L3 and R3 |
| `leftStickX`, `leftStickY`, `rightStickX`, `rightStickY` | 0 is in the middle |
| `connected` | There is one |

`Button::` and: `Cross`, `Circle`, `Square`, `Triangle`, `Up`, `Down`, `Left`, `Right`, `L1`, `L2`, `L3`, `R1`, `R2`, `R3`, `Start`,
`Select`.
