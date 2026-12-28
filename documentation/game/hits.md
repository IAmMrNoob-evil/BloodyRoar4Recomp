# Hits and damage

## Does it hit?

Once per frame `0x1373F0` tests both fighters against each other:

1. `0x135568` moves the boxes with the bones they are on. A box also covers the way from its last place, so a fast attack does not jump
   over somebody.
2. `0x134F20` asks if this attack can hit this opponent at all, see below.
3. `0x135838` tests if the boxes touch the body.
4. `0x135AE0` does everything else: guard, damage, push, reaction, light and sound.

Both fighters can hit in the same frame.

| Attack | Misses somebody who |
|---|---|
| `HIGH` | crouches (`SIT`) or is very low (`FUSE`) |
| `MIDDLE` | is very low (`FUSE`) |
| `LOW` | has the mark `SMALL`, most likely a small jump |

An attack also does not hit twice with the same hit.

## Damage

`0x135AE0` starts with the damage of the attack (`+0x4F0`) and changes it in this order:

| Step | Damage |
|---|---|
| not from the front | x 1.2 |
| into an attack of the opponent | x 1.2 |
| damage [abilities](fighters.md#abilities) | x 1.5 each |
| from the second hit of a combo on | less and less, down to a fifth |
| strength of the attacker | x strength / 256 |
| defense of the other one | x defense / 256 |
| the other one lies on the floor | x 3/4, but not for attacks made for that |

At least 1 point is always taken.

**In a combo** the damage of the hits is added up. This number goes up to 80, and the next hit loses that many percent. So a combo that
starts with a strong hit gets weak faster.

**Strength and defense are different for each fighter** and are not 256 as a rule. Nagi has 179 and 371.

## How strong the hit is

Next to its damage, an attack has a second number (`+0x4F8`). It decides:

- **how long the reaction lasts**: this number + 6 frames, at least 16,
- **how big it looks**: middle from 16 on, big from 21 on,
- how far the opponent is pushed and how much the camera shakes.

It gets smaller in a combo, like the damage.

A guarded hit holds the defender for:

| Guard | Frames |
|---|---|
| normal | half of the number + 5, from 10 to 24 |
| heavy | three quarters of the number + 6, from 13 to 120 |

## Thrown away

Heavy fighters fly less far. But a crash into a wall costs health of its own, weight x speed / 100 (`0x138060`), so **a wall hurts heavy
fighters more**.

## Health and beast gauge

This is what makes Bloody Roar 4 different: **without health a fighter is not out yet.** `0x139DA0` takes the damage once per frame:

| Who is hit | What happens |
|---|---|
| a human with health | the health goes down, and **the same amount goes into the beast gauge** |
| a human without health | the beast gauge goes down |
| a beast | the beast gauge goes down, the health stays |
| a beast, by an attack of an opponent with the mark `OFFBEAST` | half comes off each |

**It is a knock-out when both are used up.** The health is then -2. A beast that still has health changes back and goes on as a human.

Fighting fills the gauge too, but only for a human:

| What happens | Gauge |
|---|---|
| your attack hits | + half of its damage (`0x13A368`) |
| your attack reaches the frame in which it can hit | + an eighth of its damage (`0x13A5A8`) |
| a guard that turns into a dodge | + 6 (`0x13A450`) |

These three were read from the code, not tried. The career ability Human Mode turns the gauge off.

The bars on the screen follow one point per frame. That is why you can see what was just taken.

Both gauges are equally long. How long is on [Fights](fights.md#health-of-a-fighter).

## Times of an attack

Counted in 256 for each frame at normal speed:

| Place | What it is |
|---|---|
| `+0x4E4` | time until it hits |
| `+0x4E0` | time while it hits |
| `+0x4E8` | time since it was over |

[Frame data](../frame-data.md) has them for all attacks.

More functions: [fights in the runner](../runner/fights.md).
