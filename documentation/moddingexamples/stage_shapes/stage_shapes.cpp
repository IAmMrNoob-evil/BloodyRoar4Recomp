/* Stage shapes: 3D shapes and a model of your own in the stage. A ring under each fighter, a line that shows how far away they
 * are, and crates that stand around. crate.obj is from a modelling program, in meters.
 * Build: drop this folder onto BuildMod.cmd. */
#include "br4.h"

static WorldModel turning;

void start()
{
    events.matchStart([] {
        world.addModel("crate.obj", {-2.5f, 0, -3}).turn = {0, 20, 0};
        world.addModel("crate.obj", {-1.6f, 0, -3.4f}).turn = {0, -35, 0};
        turning = world.addModel("crate.obj", {2.5f, 0.6f, -3});
        turning.size = 0.7f;
    });

    events.everyFrame([] {
        const Position turn = turning.turn;
        turning.turn = {0, turn.y + 2, 0};
    });

    events.drawInWorld([] {
        const Position one = match.players[0].position, two = match.players[1].position;
        world.ring({one.x, one.y + 0.02f, one.z}, 0.6f, colors.blue);
        world.ring({two.x, two.y + 0.02f, two.z}, 0.6f, colors.red);

        /* in reach: yellow */
        const float away = std::hypot(one.x - two.x, one.z - two.z);
        world.line({one.x, 0.02f, one.z}, {two.x, 0.02f, two.z}, away < 1.5f ? colors.yellow : colors.grey);

        world.ball({2.5f, 2, -3}, 0.3f, Color{80, 220, 80, 130});   /* half see-through */
    });
}
