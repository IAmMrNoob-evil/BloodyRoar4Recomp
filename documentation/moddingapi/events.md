# events

Runs your code when something happens. If you know C#, these are its events: `Draw += () => { ... }`.

```cpp
#include "br4.h"

void start()
{
    events.roundStart([] {
        print("fight!");
    });
}
```

**Use them in `start()`.** You can use the same event several times; all of them run.

## The events

| Event | Runs | For example, to |
|---|---|---|
| `events.everyFrame` | 60 times a second, everywhere in the game | keep checking or changing something |
| `events.matchStart` | when a fight has loaded | set up things for this fight |
| `events.roundIntro` | when a round is announced ("ROUND 1") | show something before it starts |
| `events.roundStart` | when a round starts ("FIGHT") | give both players something |
| `events.roundEnd` | at a knock-out or when the time is up | look who has how much health left |
| `events.matchEnd` | when somebody has won the match | count wins with `match.winner` |
| `events.matchLeft` | when the fight is left, back to the menus | clean up |
| `events.screenChange` | when the game goes to another screen or mode | see [`global.screen`](game.md) |
| `events.paused` | when the game is paused in a fight | |
| `events.resumed` | when the fight goes on after that | |
| `events.draw` | for every picture the window shows | draw over the game, see [drawing](drawing.md) |
| `events.settings` | while your mod is open in F2 > Mods | show checkboxes and sliders, see [drawing](drawing.md#ui) |
| `events.drawInPicture` | 60 times a second | draw into the game's own picture, see [drawing](drawing.md#picture) |
| `events.drawInWorld` | 60 times a second, in a fight | draw 3D shapes into the stage, see [world](world.md) |
| `events.closing` | when the game is closed normally | save something |

### In a fight

These hand something to your function. Write it as shown; you can leave out nothing.

| Event | Your function | Runs |
|---|---|---|
| `events.hit` | `[](Player &attacker, Player &victim, int damage) { }` | when an attack or one of your [projectiles](player.md#shoot) hits, but not for what the game's fighters fire. `damage` is what this hit takes |
| `events.guard` | `[](Player &attacker, Player &victim) { }` | when an attack is guarded |
| `events.throwStart` | `[](Player &attacker, Player &victim) { }` | when a throw starts |
| `events.knockOut` | `[](Player &player) { }` | when a player is knocked out |
| `events.beastChange` | `[](Player &player) { }` | when a player turns into the beast or back, see `player.isBeast` |
| `events.attackStart` | `[](Player &player, int attack) { }` | when an attack starts, with its number |
| `events.actionChange` | `[](Player &player, int action) { }` | the same for everything a fighter does, walking and jumping too |
| `events.specialMove` | `[](Player &player, SpecialMove move) { }` | when an input like `236P` was done, see [`SpecialMove`](fighters.md#specialmove) |
| `events.buttonPressed` | `[](Player &player, FightButton button) { }` | when a fighter's button goes down, the computer's too |
| `events.wallHit` | `[](WallHit &hit) { }` | when somebody hits a wall. You can change `hit.damage`; `hit.strong` is a hit that can break it |
| `events.wallBreak` | `[] { }` | when a wall breaks |
| `events.sound` | `[](int number) { }` | when the game plays a sound effect, a piece of music or a voice |

```cpp
events.hit([](Player &attacker, Player &victim, int damage) {
    print(attacker.name, " hits ", victim.name, " for ", damage);
});
```

For "when the player picks a menu item" there is no event: the function goes right to the item, see [menus](menus.md).

## Examples

Once a second instead of every frame:

```cpp
events.everyFrame([] {
    if (game.frames % 60 == 0)
        print("another second");
});
```

Do something 3 seconds after the round has started:

```cpp
static uint64_t startedAt = 0;

void start()
{
    events.roundStart([] { startedAt = game.frames; });

    events.everyFrame([] {
        if (match.fighting && game.frames == startedAt + 3 * 60)
            match.players[1].health = 10;
    });
}
```

## Good to know

- Everything in `events` and in menus runs on the game's side, one after the other. `draw` and `settings` run on the window's side at
  the same time. You can still change `match.players[0].health` in them: it is done at the game's next frame.
- Keep `everyFrame` quick. The game waits for it, so no big files in there.
