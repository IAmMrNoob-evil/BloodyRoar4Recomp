# Fights and the HUD

## Check and change health

```c
ps2x_fighter p1;
if (g_api->get_fighter(0, &p1, sizeof p1))                       /* 0 is player 1, 1 is player 2 */
    if (p1.health < 20 && !p1.knocked_out)                       /* check it */
        g_api->fighter_set(0, PS2X_VALUE_HEALTH, p1.health_max); /* change it */
```

`get_fighter` fills `p1` with everything about the fighter, and returns 0 when there is no fight. You do not need to know
where the game keeps it. Put this into [a function that runs each frame](your-functions.md#all-the-time-on_vblank).

## How the fight is going

```c
ps2x_match match;
ps2x_fighter p1, p2;
if (g_api->get_match(&match, sizeof match) && /* 1 only during a fight */
    g_api->get_fighter(0, &p1, sizeof p1) && g_api->get_fighter(1, &p2, sizeof p2))
{
    char line[100];
    snprintf(line, sizeof line, "round %d, %d seconds, %d against %d", match.round, match.timer_seconds, p1.health, p2.health);
    g_api->log(line);
}
```

Both work from everywhere. Player 1 is number 0, player 2 is number 1.

`ps2x_match`:

| | |
|---|---|
| `state` | See below |
| `round`, `rounds_to_win` | The round, from 1, and how many a player needs |
| `timer_seconds`, `timer_frames` | Time left, as on screen and in 60ths of a second |
| `wins[2]` | Rounds each player has won |
| `winner` | 0 or 1 when the match is over, before that -1 |
| `phase` | The game's own, finer number for the moment |
| `address` | Where the game keeps the match in memory |

| `state` | |
|---|---|
| `PS2X_MATCH_NONE` | No fight |
| `PS2X_MATCH_INTRO` | A round is about to start |
| `PS2X_MATCH_FIGHTING` | The round is on |
| `PS2X_MATCH_ROUND_OVER` | Knock-out or time up |
| `PS2X_MATCH_OVER` | Somebody has won the match |

`ps2x_fighter`:

| | |
|---|---|
| `player` | 0 or 1 |
| `character` | Which fighter, `PS2X_FIGHTER_...` |
| `health`, `health_max` | At 0 health a fighter goes on fighting on the beast gauge |
| `beast`, `beast_max` | The beast gauge |
| `knocked_out` | 1 once the fighter has lost the round |
| `last_damage` | How much the last hit took |
| `rounds_won` | |
| `address` | Where the game keeps the fighter in memory |

Always use `health_max` and `beast_max` instead of a fixed number: they differ between modes, and mods can change them.

## When something changes

Instead of looking all the time, let the game tell you:

```c
static void on_state(const ps2x_match *match, int previous, void *user)
{
    (void)previous;
    (void)user;
    if (match->state == PS2X_MATCH_FIGHTING)
        g_api->log("fight!");
    if (match->state == PS2X_MATCH_OVER)
        g_api->log(match->winner == 0 ? "player 1 wins" : "player 2 wins");
}
```

Register it with `api->on_match_state(on_state, 0);`. It runs at each change of the state or the round.

## Changing health and beast gauge

`fighter_set(player, which, value)` changes a value right now, during a fight. Call it on the game's thread, see
[how mods run](how-mods-run.md):

| `which` | |
|---|---|
| `PS2X_VALUE_HEALTH`, `PS2X_VALUE_BEAST` | Up to the maximum |
| `PS2X_VALUE_HEALTH_MAX`, `PS2X_VALUE_BEAST_MAX` | The maximum, until the next round |

`fighter_set_health(fighter, health, beast)` gives a fighter other amounts for good, whoever plays them, the computer too.
From 1 to 9999; 0 is the game's own. It counts from the next round:

```c
api->fighter_set_health(PS2X_FIGHTER_NAGI, 200, 0); /* twice the health, the usual beast gauge */
```

A slot on character select can have its own amounts too, see [character select](character-select.md).

## Moving the HUD

The HUD is made of parts. Positions are in the game's picture, 640 wide and 448 high.

| Part | |
|---|---|
| `PS2X_HUD_TIMER` | The timer |
| `PS2X_HUD_P1_BARS`, `PS2X_HUD_P2_BARS` | Health and beast bars |
| `PS2X_HUD_P1_NAME`, `PS2X_HUD_P2_NAME` | The names under them |
| `PS2X_HUD_P1_ROUNDS`, `PS2X_HUD_P2_ROUNDS` | Round markers |
| `PS2X_HUD_P1_HITS`, `PS2X_HUD_P2_HITS` | Hit counters |
| `PS2X_HUD_ROUND_CALL` | "ROUND 1", "FIGHT", "K.O." |

```c
api->hud_move(PS2X_HUD_TIMER, 0, 380);       /* 380 down from where it normally is */
api->hud_scale(PS2X_HUD_TIMER, 1.5f);        /* one and a half times as big */
api->hud_show(PS2X_HUD_P1_NAME, 0);          /* gone; 1 brings it back */
```

- They stay that way for all fights until something changes them. `hud_move(part, 0, 0)` and `hud_scale(part, 1)` put a
  part back.
- All mods share the HUD: the last call wins.
- `hud_position(part, &x, &y)` says where a part is now. It returns 0 when the game is not drawing it.
- For all parts at once, count from 0 to `PS2X_HUD_PARTS - 1`.

**Examples:** `match_info` reads everything, `hud_layout` moves the HUD, `pause_extras` hides it and refills health.
