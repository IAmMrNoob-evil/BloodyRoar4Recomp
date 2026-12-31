# Player

`match.players[0]` is player 1, the one on the left at the start. `match.players[1]` is player 2.

```cpp
match.players[0].health = 100;     // set it
match.players[0].heal(10);         // or give something
if (match.players[1].health < 20)  // or check it
    print("almost!");
```

A player has parts of its own: [`animation`](#animation), [`attack`](#attack), [`input`](#input), [`effects`](#effects),
[`looks`](#looks), [`abilities`](#abilities) and [`rawState`](#rawstate).

Good to know:

- Outside a fight all numbers are 0, and setting them does nothing.
- To put a player into a variable, write `Player &me = match.players[0];` with the `&`.
- Places and distances are in meters. Times are in frames, 60 a second.

## Who it is

| Name | Type | | |
|---|---|---|---|
| `id` | `int` | read | 1 or 2 |
| `fighter` | [`Fighter`](fighters.md#names) | read | `Fighter::Nagi` and so on |
| `name` | `std::string` | read | "Nagi", "Ryoho & Mana" ... |
| `isComputer` | `bool` | read, change | The computer plays it |
| `slot` | `int` | read | The `id` of the [`Slot`](character-select.md#slot) it was chosen with, for [characters of your own](characters.md). The game's fighters are 1 to 18, or 0 in a fight that was not started from character select |
| `partner` | `Player` | read | The [second fighter on the same side](#partner). `if (player.partner)` asks if there is one |

## Health and beast gauge

| Name | Type | | |
|---|---|---|---|
| `health` | `int` | read, change | From 0 to `maxHealth` |
| `maxHealth` | `int` | read, change | A change lasts until the next round |
| `beast` | `int` | read, change | The beast gauge, from 0 to `maxBeast` |
| `maxBeast` | `int` | read, change | A change lasts until the next round |
| `isBeast` | `bool` | read | It is a beast now |
| `lastDamage` | `int` | read | How much the last hit took |
| `knockedOut` | `bool` | read | It has lost this round |
| `roundsWon` | `int` | read | |

| Method | |
|---|---|
| `heal(amount)`, `hurt(amount)` | Gives or takes health |
| `addBeast(amount)` | Fills the beast gauge; a negative number empties it |
| `healthToBeast(amount)` | Turns health into beast gauge |
| `knockOut()` | Knocked out, the round is over |
| `beastMode(on, quiet)` | Into the beast, or back to human with `false`. `quiet`: back without the effect and the sound; into the beast is always quiet |

- You can set too much or too little. `health = 9999` fills it up, less than 0 becomes 0.
- **Damage comes off the beast gauge too.** The game can take it all from there, and the health stays the same.
- With 0 health a player is not out yet: the game goes on with the beast gauge.

## Strength

| Name | Type | | |
|---|---|---|---|
| `strength` | `int` | read, change | How much damage it does: x `strength` / 256 |
| `defense` | `int` | read, change | How much damage it takes: x `defense` / 256, so a higher number is worse |
| `weight` | `int` | read, change | Heavy fighters fly less far, but walls hurt them more |

Each fighter has their own numbers. Nagi has strength 179 and defense 371 as a human, Alice 192 and 345. So change them by a part:
`player.strength *= 2` is twice the damage. The game sets both
again at the start of a round and when the fighter changes into the beast or back.

## Where it is

| Name | Type | | |
|---|---|---|---|
| `position` | `Position` | read, change | `x`, `y` (up) and `z` |
| `direction` | `int` | read, change | Where it looks, 0 to 65535 is once around. The game soon turns it to the opponent again |
| `distance` | `float` | read | To the other fighter |
| `fallSpeed` | `float` | read, change | |

| Method | |
|---|---|
| `bone(number)` | Where a part of the body is, as a `Position`: 6 head, 10 right hand, 14 left hand, 17 and 20 the feet. [All numbers](../runner/fighter-bits.md#bones) |
| `launch(up, forward)` | Throws it into the air. 0.1 is a small hop. `forward` can be left out |

```cpp
match.players[1].position = {0, 0, 0};   // to the middle
```

## What it does

| Name | Type | | |
|---|---|---|---|
| `getState()` | [`PlayerState`](#playerstate) | | What it does now |
| `getState(state)` | `bool` | | Is this true now? More than one can be: `Attacking` and `InAir` |
| `action` | `int` | read | The game's number for it. 144 and up are attacks |
| `lastAction` | `int` | read | The one before |
| `canThrow` | `bool` | read | The other fighter could be thrown now. It does not look at the distance |
| `hurtBoxes` | list of [`BodyBox`](#hurtboxes-and-collisionboxes) | | Where it can be hit |
| `collisionBoxes` | list of [`BodyBox`](#hurtboxes-and-collisionboxes) | | What the other fighter bumps into |
| `comboCount` | `int` | read, change | Up to 80. Makes the later hits of a combo weaker |
| `hitStun` | `int` | read, change | Length of the hit reaction |
| `guardStun` | `int` | read, change | How long it still can't move after a guard |
| `attacks` | list of `int` | read | The numbers of all its attacks, also throws and parts of strings |
| `specialMoves` | list of [`SpecialMove`](fighters.md#specialmove) | read | All inputs of this fighter, [more](#more-about-moves) |

| Method | |
|---|---|
| `startAttack(number)` | Does one of the game's attacks, also those no button leads to. Its `action` is the number + 144 |
| `startAttack(attack)` | Does your own [`Attack`](fighters.md#your-own-attack) |
| `startAction(number)` | Does any other action, like a jump |
| `shoot(projectile, bone)` | Fires something, [see below](#shoot) |

```cpp
if (match.players[0].getState(PlayerState::Attacking))
    print("attack ", match.players[0].action - 144);
```

### shoot

Fires a `Projectile` of your own from a body part, 10 (the right hand) if you leave it out. It flies at the other fighter. No animation comes with it:

```cpp
Projectile ball;
ball.damage = 20;
ball.color = colors.blue;
match.players[0].shoot(ball);
```

| Name | If you don't set it | |
|---|---|---|
| `damage` | 10 | |
| `strength` | 10 | How far it pushes |
| `speed` | 0.12 | Meters per frame |
| `faster` | 1 | The speed is multiplied with this each frame |
| `slowest`, `fastest` | 0, 1 | Limits for `faster` |
| `up` | 0 | Where it starts to: -90 down, 0 straight at the other one, 90 up |
| `falls` | 0 | How much it is pulled down. 0.004 is like a thrown ball |
| `follows` | 0 | 1 always turns to the other one, 0.05 is a soft curve |
| `startsHitting` | 0 | Frames before it can hit |
| `hitsFor` | 120 | Frames after that until it is gone |
| `size` | 0.2 | Meters |
| `height`, `reaction` | `Middle`, `Normal` | As in a [`Hit`](fighters.md#hit) |
| `color` | white | Its glow. With `opacity` 0 you see nothing |
| `onFrame` | | A function with its place, for a look of your own |

### PlayerState

`PlayerState::` and: `Thrown`, `Throwing`, `Lying`, `GettingUp`, `SafeLanding`, `Flying` (after a hit), `Hurt`, `Dodging`, `Guarding`,
`Attacking`, `SideStepping`, `Running`, `WalkingForward`, `WalkingBack`, `Falling`, `Jumping`, `InAir`, `Crouching`, `Standing`,
`AttackHit`, `AttackGuarded`, `None`.

`getState()` gives the first one of this list that is true.

### hurtBoxes and collisionBoxes

Attacks hit the **hurt boxes** of the other fighter. The **collision boxes** keep the two from walking through each other while both stand. All
of them are balls that belong to a part of the body. Nagi and Xion have 13 hurt boxes and 9 collision boxes.

```cpp
events.roundStart([] {
    Player &player = match.players[0];
    player.hurtBoxes[0].size = 0.1f;                      // the head is harder to hit
    for (const BodyBox &box : player.collisionBoxes)      // the other one can't come as close
        box.size = 0.3f;
});
```

| Name | Type | | |
|---|---|---|---|
| `bone` | `int` | read | The body part |
| `size` | `float` | read, change | In meters |
| `offset` | `Position` | read, change | How far away from the body part, in meters. It turns with it |
| `on` | `bool` | read, change | Only for hurt boxes. The game turns collision boxes on again by itself, so give those the size 0 |

- It stays until the fight is left. Set it again in `events.roundStart`, then it is right in every fight. Use fixed numbers
  there: `box.size = box.size * 2` would double it again each round.
- In the air and on the floor the game uses another box for the collision. That one can't be changed yet.
- The beast has its own boxes. Change those in `events.beastChange`.
- Which box is which: [the workshop](workshop.md) shows them, tab **Body**.
- What hits is in [attacks](fighters.md#changing-the-games-attacks).

### More about moves

`player.specialMoves` lists what the fighter can do, with the inputs [written like this](inputs.md):

```cpp
for (const SpecialMove &move : match.players[0].specialMoves)
    print(move.input, " starts attack ", move.attack);
```

To add your own, see [fighters](fighters.md).

## partner

A second fighter on the same side, like Mana with Ryoho. Any fighter can have one:

```cpp
void start()
{
    match.players[0].setPartner(Fighter::Yugo);                  // whoever player 1 picks
    fighters.get(Fighter::Nagi).setPartner(Fighter::Xion, 1);    // or: Nagi always has Xion, in his second costume
}
```

`setPartner(fighter, costume)` counts from the next fight on. `Fighter::None` is nobody. The costume is 0 to 3 and can be left out.

- It fights on its own, like a computer opponent. With `partner.input.copy()` it does what the player does instead.
- Health and beast gauge are shared.
- A character of yours can always bring its own, see [characters](characters.md#a-partner).
- `player.partner` is a `Player` too, so `partner.startAttack(20)`, `partner.looks` and the rest work. Your own `Attack`s don't.
- **There is room for one partner in a fight**, on one side. For a second one the PS2's memory is too small most of the time, unless the game has [more](game.md#more-memory). The mod's log
  says so then, and the fight goes on without it.
- A fighter who has a partner in the game (Ryoho & Mana) keeps that one.

What you set on it lasts for one match, so do that at its start:

```cpp
events.matchStart([] {
    if (match.players[0].partner)
        match.players[0].partner.input.copy();
});
```

**Example:** `sidekick`.

## animation

```cpp
match.players[0].animation.play(150);
```

| Name | Type | | |
|---|---|---|---|
| `number` | `int` | read | The one that runs |
| `time` | `float` | read, change | How far it is, in seconds |
| `length` | `float` | read | How long all of it is, in seconds |
| `speed` | `float` | read, change | 1 is normal, 0.5 half. Of an attack too: its hits come later then. Until the next attack |
| `paused` | `bool` | read, change | It stands still |
| `mirrored` | `bool` | read, change | Left and right are swapped |
| `loops` | `bool` | read, change | It starts again at its end |
| `has(number)` | `bool` | | Does the fighter have an animation with this number? |
| `lengthOf(number)` | `float` | | How long that one is, in seconds. 0 if the fighter does not have it |
| `play(number, mixTime)` | | | Plays any animation of the fighter. It only moves the body and does not hit. `mixTime`: seconds to go over from the old pose, can be left out |

[Animations in Blender](../animations.md) has the numbers: 1 walk, 5 run, 144 and up the attacks.

## attack

The attack it does right now.

| Name | Type | | |
|---|---|---|---|
| `damage` | `int` | read, change | |
| `strength` | `int` | read, change | How far it pushes, and how long the other one can't move |
| `framesUntilHit` | `int` | read | 0 from the moment it can hit |
| `framesHitting` | `int` | read | Until it stops hitting |
| `hit` | `int` | read | Which hit is on: 0 is the first, -1 is none yet. Only for attacks that you called [`attack(number)`](fighters.md#changing-the-games-attacks) for |
| `height`, `reaction` | | read | Like in [`Hit`](fighters.md#hit) |
| `boxes` | list | read | What hits. Each one has a `bone` and a `size` in meters |

## input

Works for the computer's fighters too. Buttons are `FightButton::Punch`, `Kick`, `Beast`, `Guard`, `Forward`, `Back`, `Up`, `Down`,
`SStep`, `BStep`. Forward is always to where the fighter looks.

| Method | |
|---|---|
| `held(button)`, `pressed(button)`, `released(button)` | Down now, went down in this frame, let go in this frame |
| `justPressed(button)` | Pressed in the last 5 frames |
| `doubleTapped(button)` | Pressed twice within 12 frames |
| `last` | The last inputs, up to 16, the oldest first. The game forgets them after a second without a new one. Each one has `buttons` and `has(button)` |
| `press(button, frames)` | Presses a button for the fighter, on top of what the player presses |
| `play(steps)` | Presses a whole list, one after the other. The fighter listens to nothing else until it is done |
| `block()`, `block(false)` | The fighter ignores its buttons, `press` and `play` still work |
| `setup(button, does)` | What a button of the controller does: `setup(Button::L1, FightButton::Beast)` |
| `vibrate(motor, frames, strength)` | Shakes the controller. Motor 0 is small, 1 is big. Not for the computer |
| `copy()`, `copy(false)` | Only for a [partner](#partner): it presses what its player presses |

```cpp
// a quarter circle forward + punch
match.players[0].input.play({{3, {FightButton::Down}},
                             {3, {FightButton::Down, FightButton::Forward}},
                             {3, {FightButton::Forward, FightButton::Punch}}});
```

The first number of a step is how many frames it is held.

`press` and `play` may not start special moves and combos that **another** mod added. Buttons on the controller always do.

## effects

| Method | |
|---|---|
| `flash(color, frames)` | The whole world lights up in one color, but not the bars |
| `aura(from, to, size, frames)` | Pieces that burst off the fighter. `from`, `to`: the color at the start and the end |
| `vanish(frames)`, `appear(frames, wait)` | Slowly invisible, and visible again. Attacking or getting hit makes it visible too |

Everything but the colors can be left out. Effects at a place in the stage are in [`effects`](effects.md).

## looks

| Name | Type | | |
|---|---|---|---|
| `bigHead` | `bool` | read, change | Big head, hands and feet |
| `small` | `bool` | read, change | Half the body, but a big head, hands and feet |
| `bigHands` | `bool` | read, change | And thin lower arms |
| `boneSize(bone, size, frames)` | | | Makes one part bigger or smaller, 1 is normal. `frames`: how long it takes |
| `loosePart(part, moves)` | | | Turns the movement of hair, a tail or clothes on or off |
| `attachModel(path, bone)` | [`Attached`](#attachmodel) | | Hangs a model on a part of the body: a hat, a weapon |

Of `bigHead`, `small` and `bigHands` one is on at a time. The sizes stay until the match is left.

### attachModel

Hangs a model on a part of the body: hats, weapons, wings.

```cpp
events.matchStart([] {
    match.players[0].looks.attachModel("top_hat.obj", 6).move(0, 0.12f, 0);   // 6 is the head
});
```

The model is an `.obj` in your mod's folder, which Blender and every other modelling program can write (in Blender: File > Export >
Wavefront). Its `.mtl` and pictures go next to it. **One unit is a meter, and up is Y**, as Blender exports it. The middle of the file
(0, 0, 0) is where the bone is. In Blender the front of the model looks to -Y, as in its front view.

It gives you an `Attached`:

| Method | |
|---|---|
| `move(right, up, forward)` | How far away from the bone it is, in meters |
| `turn(x, y, z)` | In degrees: nods forward, turns around, leans to the side |
| `size(times)` | 1 is as big as in the file |
| `hide()`, `show()` | |
| `onBeast(false)` | Not while the fighter is a beast |
| `remove()` | Takes it off for good |

- Right, up and forward are those of the fighter when it stands straight. From there on the model moves with the bone: when the fighter
  bows, the hat stays on the head.
- To change it later, keep it: `static std::vector<Attached> hats;` and `hats.push_back(...)`.
- It stays until the match is left, so put it on in `events.matchStart`.
- At most 4000 triangles, better a few hundred. Pictures get 128 x 128 pixels. A material without a picture gets its color.

To put a model into the stage instead of on a fighter, see [`world.addModel`](world.md#models).

**Example:** `top_hat`.

## abilities

What fighters can get in career. All are `bool`, to read and to change:

| | |
|---|---|
| `groundDamage`, `airDamage`, `punchDamage`, `kickDamage`, `beastDamage` | 1.5 times the damage |
| `scratchDamage` | 2 times |
| `widerThrows`, `throwAtCancel`, `hyperJump`, `airCancel` | |
| `weightUp`, `weightDown` | Twice and half the weight |
| `fasterHuman`, `fasterBeast`, `fasterHyperBeast` | 1.5 times the speed |

## rawState

The game's own numbers behind `getState`: `action`, `allowed`, `actionMore`, `attack`, `hit`, `other` and `last`. Each bit is a yes or a no;
[their names](../runner/fighter-bits.md).

## For memory and hooks

`address` is where the game keeps the fighter in its [memory](memory-and-hooks.md), `brain` the same for the computer's thoughts.

## Examples

Health comes back slowly, 1 every second:

```cpp
events.everyFrame([] {
    if (match.fighting && game.frames % 60 == 0)
        for (Player &player : match.players)
            player.heal(1);
});
```

Whoever is hit by a strong attack gets a big head:

```cpp
events.hit([](Player &attacker, Player &victim, int damage) {
    if (damage > 20)
        victim.looks.bigHead = true;
});
```
