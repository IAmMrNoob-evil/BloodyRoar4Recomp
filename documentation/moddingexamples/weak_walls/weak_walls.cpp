/* Weak walls: every wall that can break gets the health set in F2 > Mods (1 at first).
 * The game adds up the damage of each hit into a wall. Light hits stop 1 short of breaking it; a strong hit, one that
 * sends a fighter flying into the wall, breaks it when the damage reaches the wall's health. */
#include "br4.h"

static int wallHealth = 1;

void start()
{
    /* Right before the game counts the damage. */
    events.wallHit([](WallHit &hit) {
        print("wall hit: damage ", hit.damage, hit.strong ? ", strong" : "");
        for (const Wall &wall : stage.walls.list)
            if (!wall.broken && wall.health > 0)
                wall.health = wallHealth;
    });

    events.settings([] { ui.slider("Wall health", wallHealth, 1, 300); });
}
