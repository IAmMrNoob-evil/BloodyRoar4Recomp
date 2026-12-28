# Fighters

The addresses of the two fighters are at `0x3FFE28` and `0x3FFE2C`, those of their partners at `0x3FFE30` and `0x3FFE34`.

| Place | What it is |
|---|---|
| `+0x04` | player, 0 or 1 |
| `+0x18` | who it is |
| `+0x20` | form: human, beast, strongest beast |
| `+0x24` | rounds lost |
| `+0x38` | the opponent |
| `+0x44` | what the computer thinks, 0 if a person plays |
| `+0x100` | model |
| `+0x114` to `+0x12C` | [what it is doing](#what-it-is-doing) |
| `+0x3C0`, `+0x3E0` | place, direction |
| `+0x3F8`, `+0x3FC` | how far away and how much higher the opponent is |
| `+0x46C` | speed, 256 is normal |
| `+0x470`, `+0x474` | action, the one before |
| `+0x4BC`, `+0x4C0` | longest health, health |
| `+0x4C8`, `+0x4CC` | longest beast gauge, beast gauge |
| `+0xAF8` | weight |
| `+0xB00`, `+0xB04` | strength, defense |

In a mod, [`match.players`](../moddingapi/player.md) has most of these by name.

## One frame of a fighter

1. Take the buttons (`0x13F3D8`).
2. Decide what to do next (`0x141760`).
3. Run the script of the action.
4. Count the times, work out how it moves (`0x141800`).
5. Work out where all bones are (`0x1418B0`).
6. Floor, hits and walls, both fighters together (`0x141920`).

## What comes next

`0x12DD58` asks one question after the other. **The first one that has an answer wins:**

1. Is it forced to do something, like being thrown?
2. Is it getting hit?
3. Does it guard?
4. Does it fly after a hit, or lie on the floor?
5. Does it jump, side step, run, crouch, stand or walk?
6. Does it attack? This comes last, but it can stop most of the things before it.

The answer is the number of an **action**. Below 144 they mean the same for every fighter: 1 stands, 2 walks forward, 11 crouches,
30 is a side step. **From 144 on they are attacks**: attack 5 is action 149.

An action is a small [script](scripts.md#the-commands-that-make-a-move) in the fighter's `0000.seq`. It says which animation plays, when it
hits and how the fighter moves. The number of an action is **not** the number of its animation.

All numbers: [the first actions](../runner/moves.md#the-first-actions) and [Frame data](../frame-data.md).

## Special moves

A fighter has a list of them (`+0x788`), and `0x144A88` looks through it every frame. Each one is a row of steps, for example for
Nagi's ↓ ↘ → + punch: hold down, hold down and forward, hold forward, press punch. A step says how long it may take. If it takes longer, the
move starts again at its first step.

- The list also says when a move is allowed: standing, crouching, in the air, only as a beast.
- When several fit, the one with the higher number wins.
- A move that is complete is remembered for some frames, 13 for most. That is why you can press it a little early.

## Strings

Strings (P P P and so on) are a list too (`+0xA64`, `0x12F630`). A row says: from this attack, with this button, between these frames, go on
with that attack. The frames are counted from the moment the attack stops hitting, so a string can be pressed too late.

[Fighters](../moddingapi/fighters.md) in the modding API says how to add special moves and strings of your own.

## Throws

They have a list at `+0xAB4` (`0x145900`). If both fighters throw at once, nobody is thrown.

## The beast

A human fighter can change in several ways:

| How | What happens |
|---|---|
| punch, kick and beast together during an attack | the attack stops, action 190. Needs some beast gauge |
| guard and beast while standing | changes on the spot, action 191 |
| a beast attack | the script of the attack puts the beast in place |
| **no health left** | changes by itself, if there is beast gauge left (`0x129698`) |

`0x129ED8` puts the other model in place. The human, the beast and the strongest beast each have their own model, speed, weight and boxes.
The pose goes on where it was, so nothing jumps.

The buttons and actions in this table were read from the code, not tried one by one.

When the beast gauge is used up, the fighter changes back (`0x129D38`). How the gauge goes up and down is on
[Hits and damage](hits.md#health-and-beast-gauge).

## What it is doing

Seven numbers from `+0x114` to `+0x12C` are full of yes and no answers, one for each bit. The developers gave them names:

| Place | What it is about | Some names |
|---|---|---|
| `+0x114` | special rules | `MUTEKI` cannot be hit |
| `+0x118` | what it is doing | `STAND`, `JUMP`, `ATTACK`, `DAMAGE`, `THROW` |
| `+0x11C` | what is true now | `HIT`, `GHIT`, `AIR`, `THROWOK` |
| `+0x120` | more about the action | `KAMAE` poses |
| `+0x124` | what the attack is | `LOW`, `MIDDLE`, `HIGH`, `BREAK` |
| `+0x128` | what the hit is | `W`, `M`, `S`, `COUNTER` |
| `+0x12C` | walls, throws, the rest | `KABE` wall |

All of them are on [the developers' names](../runner/fighter-bits.md).

## Abilities

Every fighter has room for the abilities of career mode, from `+0x134` on, **in every mode**. Outside of career they are mostly off. Career
fills them with what you bought. The start of each round sets them again (`0x125668`).

In a mod, [`player.abilities`](../moddingapi/player.md#abilities) turns them on.
