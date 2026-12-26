# Drawing and settings

There are two ways to draw:

| | `on_draw` | `on_gs_draw` |
|---|---|---|
| Draws | over the game, in the window | into the game's own picture |
| Measured in | the window's pixels | the game's pixels |
| Can do | text, boxes, lines, movable panels | boxes, lines, triangles |
| Works with | every renderer | the PCSX2 ones: Vulkan, Direct3D 11 and 12, Software (not "PS2Recomp software") |

Colours are always `PS2X_RGBA(red, green, blue, opacity)`, each from 0 to 255.

## Over the game: on_draw

```c
static void draw(void *user)
{
    float width, height;
    (void)user;
    g_api->screen_size(&width, &height);
    /* a dark box at the bottom, with an outline and text in it */
    g_api->draw_rect(20, height - 60, 300, 40, PS2X_RGBA(0, 0, 0, 160), 0);
    g_api->draw_rect(20, height - 60, 300, 40, PS2X_RGBA(255, 200, 60, 255), 1);
    g_api->draw_text(30, height - 50, PS2X_RGBA(255, 255, 255, 255), 0, "My text");
}
```

Register it in `ps2x_mod_init` with `api->on_draw(draw, 0);`. It has to draw everything again each time.

| Function | |
|---|---|
| `screen_size(&width, &height)` | How big the window's picture is |
| `draw_rect(x, y, width, height, color, thickness)` | A box; thickness 0 fills it |
| `draw_line(x1, y1, x2, y2, color, thickness)` | A line |
| `draw_text(x, y, color, size, text)` | Text; size 0 is the normal size |

`x` and `y` count from the top left corner. These functions only work inside `on_draw` and `on_menu`.

## Settings in the F2 menu: on_menu

What you put in `on_menu` shows up under your mod in **F2 > Mods**:

```c
static int g_show = 1;
static float g_size = 1.0f;

static void settings(void *user)
{
    (void)user;
    g_api->ui_checkbox("Show my box", &g_show);
    g_api->ui_slider_float("Size", &g_size, 0.5f, 3.0f);
    if (g_api->ui_button("Reset"))
        g_size = 1.0f;
}
```

| Function | Returns 1 when |
|---|---|
| `ui_text(text)` | - |
| `ui_button(label)` | it was clicked |
| `ui_checkbox(label, &value)` | it was changed |
| `ui_slider_int(label, &value, min, max)` | it was changed |
| `ui_slider_float(label, &value, min, max)` | it was changed |
| `ui_input_text(label, buffer, size)` | the text was changed |
| `ui_same_line()` | - (puts the next item beside the last one) |

Two items with the same label need something different after `##`, which is not shown: `"Size##player1"` and
`"Size##player2"`.

The values are only in memory. To keep them, save them to a file in `api->mod_dir`; `hud_layout` shows how.

## A window of your own

In `on_draw` the same items can go into a panel that the player can move:

```c
static void draw(void *user)
{
    (void)user;
    if (g_api->panel_begin("My panel", 50, 50))
        g_api->ui_text("Hello");
    g_api->panel_end(); /* always, whatever panel_begin returned */
}
```

## Into the game's picture: on_gs_draw

This draws with the PS2's graphics chip, like the game itself. It gets sharper with a higher resolution, and is under the
menus and everything from `on_draw`.

```c
static void draw_in_game(const ps2x_gs_frame *frame, void *user)
{
    (void)user;
    g_api->gs_rect(10, (float)frame->height - 30, 100, 20, PS2X_RGBA(0, 0, 0, 140));
    g_api->gs_line(10, 10, 110, 10, PS2X_RGBA(255, 255, 255, 255));
}
```

Register it with `api->on_gs_draw(draw_in_game, 0);`.

| Function | |
|---|---|
| `gs_rect(x, y, width, height, color)` | A filled box |
| `gs_line(x1, y1, x2, y2, color)` | A line |
| `gs_triangle(x1, y1, color1, x2, y2, color2, x3, y3, color3)` | A triangle; the colours blend into each other |

`frame->width` and `frame->height` are the size of the game's picture. These functions only work inside `on_gs_draw`.

**Examples:** `hello_mod` does all of this, `match_info` draws bars, `hud_layout` has many settings.
