# draw, ui, picture

| Object | For | Use it in |
|---|---|---|
| [`draw`](#draw) | Text and shapes over the game | `events.draw` |
| [`ui`](#ui) | Checkboxes, sliders and buttons | `events.settings`, or in a panel in `events.draw` |
| [`picture`](#picture) | Shapes in the game's own picture | `events.drawInPicture` |
| [`picture.text`](#text-with-the-games-letters) | Text with the game's own letters | everywhere |
| [`picture.effects`](#pictureeffects) | Fades, flashes, a tint | everywhere |
| [`world`](world.md) | 3D shapes and models at places in the stage | `events.drawInWorld` |

What you draw is gone in the next picture, so these events run again and again. `draw`, `ui` and the shapes of `picture` do nothing anywhere else.

## draw

```cpp
events.draw([] {
    draw.box(20, draw.height - 60, 300, 40, colors.shade);
    draw.text(30, draw.height - 50, "My text", colors.yellow);
});
```

| Property | Type | |
|---|---|---|
| `width`, `height` | `float` | Size of the window's picture |

| Method | |
|---|---|
| `text(x, y, text)` | White text |
| `text(x, y, text, color, size)` | `size` can be left out |
| `box(x, y, width, height, color)` | A filled box |
| `outline(x, y, width, height, color, thickness)` | Only its edge. `thickness` can be left out |
| `line(x1, y1, x2, y2, color, thickness)` | A line |

`x` and `y` are the window's pixels, from the top left corner.

Text and numbers together: `"Health: " + std::to_string(match.players[0].health)`.

## Colours

`Color{255, 120, 0}` is red, green and blue from 0 to 255. A fourth number is the opacity: `Color{0, 0, 0, 128}` is half see-through. Where
you can leave a color out, it is white, and black for fades.

| | |
|---|---|
| `Color::rgb(255, 120, 0)`, `Color::rgba(255, 120, 0, 128)` | The same as above |
| `Color::hsv(28, 100, 100)` | By hue (0 to 360), saturation and value (0 to 100) |
| `color.convert(ColorFormat::HSV)` | The numbers of a color in that format: `RGB`, `RGBA` or `HSV` |

Ready ones: `colors.white`, `black`, `grey`, `red`, `green`, `blue`, `yellow`, `orange`, and `shade`, a dark one to put behind text.

## ui

What you put into `events.settings` shows up under your mod in **F2 > Mods**:

```cpp
static bool showBox = true;
static int strength = 5;

void start()
{
    events.settings([] {
        ui.checkbox("Show the box", showBox);
        ui.slider("Strength", strength, 1, 10);
        if (ui.button("Reset"))
            strength = 5;
    });
}
```

| Method | Gives you `true` when | |
|---|---|---|
| `text(text)` | | A line of text |
| `button(label)` | it was clicked | |
| `checkbox(label, value)` | it was changed | `value` is your `bool` |
| `slider(label, value, least, most)` | it was changed | `value` is your `int` or `float` |
| `textBox(label, value)` | it was changed | `value` is your `std::string`, up to 255 letters |
| `dropdown(label, value, names)` | it was changed | A list that folds open. `names` is a `std::vector<std::string>`, `value` your `int`: 0 is the first name |
| `tabs(id, open, names)` | another one was clicked | A row of tabs. `open` is your `int`, 0 is the first. Draw what belongs to the open one after it |
| `sameLine()` | | The next one goes beside the last one |
| `panel(title, x, y, function)` | | A window the player can move, and fold with the arrow beside its name, for `events.draw` |

Your variables change by themselves. Two items with the same label need something different after `##`, which is not shown: `"Size##1"`
and `"Size##2"`.

### The mouse

`ui.mouse` is the mouse over the game's picture. It only works in `events.draw`:

```cpp
events.draw([] {
    const Mouse mouse = ui.mouse;
    if (mouse.onPicture && mouse.left)
        draw.text(mouse.x, mouse.y, "here");
});
```

| Name | Type | |
|---|---|---|
| `onPicture` | `bool` | `false` while it is on a window, or another program is in front. Everything else is 0 then |
| `x`, `y` | `float` | Where it is, as in `draw` |
| `movedX`, `movedY` | `float` | How far it moved since the last picture |
| `wheel` | `float` | How far the wheel was turned. More than 0 is away from you |
| `left`, `right`, `middle` | `bool` | Which buttons are held |

### A window of your own


```cpp
events.draw([] {
    ui.panel("My window", 50, 50, [] {
        ui.text("Player 1: " + match.players[0].name);
    });
});
```

The settings are forgotten when the game closes. To keep them, write them to a file, see [game](game.md#keeping-something-for-the-next-time).

## picture

Draws with the PS2's graphics chip, like the game itself. It gets sharper with a higher resolution, and is under the menus and
everything from `draw`. It works with Vulkan, Direct3D 11 and 12 and "Software (PCSX2)", not with "PS2Recomp software".

```cpp
events.drawInPicture([] {
    picture.box(10, picture.height - 30, 100, 20, colors.shade);
});
```

| Property | Type | |
|---|---|---|
| `width`, `height` | `float` | Size of the game's picture |

| Method | |
|---|---|
| `box(x, y, width, height, color)` | A filled box |
| `line(x1, y1, x2, y2, color)` | A line |
| `triangle(x1, y1, color1, x2, y2, color2, x3, y3, color3)` | A triangle; the colours blend into each other |

### Text with the game's letters

```cpp
events.everyFrame([] {
    if (match.running)
        picture.text(picture.width / 2, 200, "Hello", colors.yellow, 2, true, Align::Center);
});
```

`picture.text(x, y, text, color, size, shadow, align)`, and you can leave out everything after the text. It stays for one frame, so call it
in `events.everyFrame`, or in any other event. It is part of the picture: it gets bigger and moves with it.

| | If you leave it out | |
|---|---|---|
| `color` | white | |
| `size` | 1 | |
| `shadow` | `true` | A black shadow behind it, like the game does |
| `align` | `Align::Left` | `x` is where the text starts. `Center`: its middle, `Right`: its end |

It gives back how wide the text is, 0 as long as no text was drawn yet. Only the letters, numbers and signs the game has are there, no ä or é.

### picture.effects

Over the whole picture:

| Method | |
|---|---|
| `tint(color)` | Lays a color over it, for one frame. Call it every frame to keep it, and give it an opacity: `Color{255, 0, 0, 80}` |
| `fadeOut(frames, color)` | Slowly turns into one color, and stays like that until `fadeIn` |
| `fadeIn(frames, color)` | The other way round |
| `flash(startAfter, goneAfter, color)` | Lights up. Both numbers are frames. Does nothing during a fade |
| `afterimage(startAfter, goneAfter)` | Everything that moves leaves a trail for a moment |

All of them can be called without anything in the brackets, except `tint`.
