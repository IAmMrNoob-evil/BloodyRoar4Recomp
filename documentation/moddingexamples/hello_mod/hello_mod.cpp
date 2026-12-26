/* Example mod: says hello at start, hooks one game function and reports on it every 10 seconds, and
 * once asks the game's own strchr to search a string, checking the answer. It draws a small box in the
 * top left corner with the counts, and a coloured badge into the bottom left of the game's own picture;
 * its settings in F2 > Mods can hide either.
 * For a first look at mods, easy_mod is simpler. Build: drop this folder onto BuildMod.cmd. */
#include "br4.h"

/* The function the game waits in for the next frame (file sub_0029DA20_0x29da20.cpp). */
constexpr uint32_t WaitForFrame = 0x0029DA20;
/* The game's own strchr(text, letter): the address of the first such letter in text, or 0
 * (file sub_002C2600_0x2c2600.cpp). */
constexpr uint32_t GameStrchr = 0x002C2600;

static int calls = 0;   /* seen before the function in the last 10 seconds */
static int returns = 0; /* and after it */
static int lastResult = 0;
static int lastCalls = 0; /* the 10 seconds before, for the box */

static bool showBox = true;
static float boxOpacity = 0.6f;
static bool showBadge = true;

/* Finds "cdrom0:" in the game's memory and asks the game where its ':' is. */
static void askTheGame()
{
    for (uint32_t at = 0x100000; at < 0x2000000 - 8; ++at)
        if (memory.read<char>(at) == 'c' && memory.text(at, 7) == "cdrom0:")
        {
            hooks.call(GameStrchr, {at, ':'}, [expected = static_cast<int>(at) + 6](int result) {
                print("the game's strchr found it at ", result, ", expected ", expected, ": ", result == expected ? "match" : "MISMATCH");
            });
            return;
        }
    print("no \"cdrom0:\" in memory to test with");
}

void start()
{
    print("hello from ", global.modFolder, ", playing ", global.gameId);

    hooks.before(WaitForFrame, [] { calls++; }); /* call.skip() would stop the game's own code from running */
    hooks.after(WaitForFrame, [](Call &call) {
        returns++;
        lastResult = call.result;
    });

    events.everyFrame([] {
        if (game.frames == 300)
            askTheGame();
        if (game.frames % 600 == 0)
        {
            print("frame ", game.frames, ": wait-for-frame called ", calls, " times, returned ", returns, " times (last result ", lastResult, ")");
            lastCalls = calls;
            calls = returns = 0;
        }
    });

    events.draw([] {
        if (!showBox)
            return;
        draw.box(8, 8, 330, 26, Color{0, 0, 0, static_cast<int>(boxOpacity * 255)});
        draw.outline(8, 8, 330, 26, Color{255, 200, 60});
        draw.text(16, 13, "Hello mod: " + std::to_string(lastCalls) + " frame waits in the last 10 s");
    });

    events.drawInPicture([] {
        if (!showBadge)
            return;
        const float x = 12, y = picture.height - 40;
        picture.box(x, y, 120, 28, Color{0, 0, 0, 140});
        picture.triangle(x + 6, y + 24, Color{255, 60, 60}, x + 20, y + 4, Color{60, 255, 60}, x + 34, y + 24, Color{60, 60, 255});
        picture.box(x + 42, y + 10, 70, 8, Color{255, 200, 60});
        picture.line(x, y, x + 120, y, colors.white);
    });

    events.settings([] {
        ui.checkbox("Show the box", showBox);
        ui.slider("Box opacity", boxOpacity, 0, 1);
        ui.checkbox("Draw the badge into the game's picture", showBadge);
    });

    events.closing([] { print("goodbye"); });
}
