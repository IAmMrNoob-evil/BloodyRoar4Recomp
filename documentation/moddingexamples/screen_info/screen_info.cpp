/* Example mod: shows which screen Bloody Roar 4 is on, its game mode and whether the fight is paused, in a
 * box at the top right, with the last few changes under it. F2 > Mods turns the box and the game's own
 * numbers on or off.
 * Build: drop this folder onto BuildMod.cmd. */
#include "br4.h"

#include <format>

static bool show = true;
static bool showNumbers = false;

/* The drawing runs at the same time as the game, so the list has a lock. */
static std::mutex lock;
static std::deque<std::string> changes; /* newest first */

static std::string describe()
{
    std::string text = nameOf(global.screen);
    if (global.mode != Mode::None)
        text += std::string(" (") + nameOf(global.mode) + ")";
    if (match.paused)
        text += ", paused";
    text[0] = static_cast<char>(std::toupper(text[0]));
    return text;
}

static void remember()
{
    const std::lock_guard<std::mutex> hold(lock);
    changes.push_front(std::format("{:6.1f} s  {}", game.frames / 60.0, describe()));
    if (changes.size() > 6)
        changes.pop_back();
}

void start()
{
    events.screenChange(remember);
    events.paused(remember);
    events.resumed(remember);

    events.draw([] {
        if (!show)
            return;
        const std::lock_guard<std::mutex> hold(lock);
        const float width = 330, line = 18;
        const float height = 12 + line * (2 + showNumbers + changes.size());
        const float x = draw.width - width - 12;
        float y = 12;
        draw.box(x, y, width, height, Color{0, 0, 0, 170});
        draw.outline(x, y, width, height, Color{255, 200, 90});
        y += 6;
        draw.text(x + 8, y, describe(), Color{255, 200, 90});
        y += line;
        if (showNumbers)
        {
            draw.text(x + 8, y, std::format("game's numbers: state {}, phase {}, mode {}", game.rawState, game.rawPhase, game.rawMode), Color{200, 200, 200});
            y += line;
        }
        draw.text(x + 8, y, "Changes:", Color{160, 160, 160});
        for (const std::string &change : changes)
            draw.text(x + 8, y += line, change, Color{220, 220, 220});
    });

    events.settings([] {
        ui.checkbox("Show the screen box", show);
        ui.checkbox("Show the game's own numbers", showNumbers);
    });
}
