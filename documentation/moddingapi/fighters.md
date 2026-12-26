# fighters

Changes a fighter itself, in every fight and no matter who plays it: health, special moves, combos and [costumes](costumes.md).

```cpp
FighterInfo nagi = fighters.get(Fighter::Nagi);
nagi.setHealth(200);
```

What a fighter does in the fight that runs is in [`match.players`](player.md).

## Names

`Fighter::` and: `Alice`, `Bakuryu`, `Busuzima`, `Gado`, `Jenny`, `Kohryu`, `Long`, `Nagi`, `Reiji`, `RyohoDragon`, `RyohoMana`,
`Shenlong`, `Shina`, `Stun`, `Uranus`, `Uriko`, `Xion`, `Yugo`. Outside a fight it is `Fighter::None`. `nameOf(Fighter::Nagi)` is the
name as text.

## FighterInfo

| Method | |
|---|---|
| `setHealth(health, beast)` | 1 to 9999: 100 is the usual amount, 200 twice as much, 0 is the game's own. `beast` can be left out. From the next round on |
| `setPartner(fighter, costume)` | It always has this one at its side, see [partner](player.md#partner) |
| `addSpecialMove(input, function)` | [Your own input](#your-own-special-move) |
| `addCombo()` | [Your own string](#your-own-combo) |
| `addCostume(name, copyOf)`, `findCostume(number)`, `costumeCount()` | See [costumes](costumes.md) |

For moves that only a [character of your own](characters.md#moves-of-its-own) has, call `addSpecialMove` and `addCombo` on its slot.

## Your own special move

How inputs are written is on [its own page](inputs.md).

```cpp
// down, down, punch + kick: a taunt
nagi.addSpecialMove("22P+K", [](Player &player) {
    player.animation.play(150);
});
```

Your function runs instead of the normal punch or kick. The fighter takes no other buttons until the animation or the attack that you
started is over. If it gets hit in between, the move stops like any other.

### SpecialMove

`addSpecialMove` returns it, and you can change it:

| Name | Type | |
|---|---|---|
| `input` | `std::string` | The written input |
| `frames` | `int` | How many frames the player has for all of it. If you don't set it: 10, and 10 more for each direction and each press, so 50 for `236P` |
| `needsBeast` | `bool` | Only as a beast |
| `attack` | `int` | Only to read: the attack one of the game's moves starts. -1 for yours |
| `onEnd(function)` | | Runs when it is over. `finished` is `false` if something cut it off |

```cpp
SpecialMove taunt = nagi.addSpecialMove("22P+K", [](Player &player) { player.animation.play(150); });
taunt.onEnd([](Player &player, bool finished) {
    if (finished)
        player.addBeast(20);    // only if nobody hit her
});
```

## Your own attack

An `Attack` says what the fighter plays, when it hits and what the hit does:

```cpp
Attack kick;
kick.animation = 163;            // always set this one
kick.recovery = 25;

Hit &hit = kick.addHit();
hit.windup = 17;
hit.damage = 30;
hit.reaction = HitReaction::Launch;
hit.addHitBox(17);               // the right foot

nagi.addSpecialMove("44K", [kick](Player &player) { player.startAttack(kick); });
```

The time of an attack, one after the other: **windup** (it can't hit yet), **active** (it hits), **recovery** (it can't hit any more, and
the fighter can't move yet).

### Attack

| Name | If you don't set it | |
|---|---|---|
| `animation` | | Its number, you always have to set it. `player.animation.number` during an attack tells you which one that is |
| `recovery` | 20 | Frames after the last hit until the fighter can move again |
| `addHit()` | | Adds a hit and gives it to you. More than one makes an attack that hits several times |

### Hit

| Name | If you don't set it | |
|---|---|---|
| `windup` | 10 | Frames before it can hit. From the second hit on, counted from the end of the hit before |
| `active` | 3 | Frames in which it can hit |
| `hitsAt` | -1 | The moment in the animation where it should hit, in frames. The animation gets faster or slower, so it is there right after the windup. -1: it plays at its normal speed |
| `damage` | 10 | |
| `strength` | 10 | How far it pushes, and the default for the two stuns |
| `hitStun` | -1 | Frames the other one can't move after a hit. -1: `strength` + 6, at least 16 |
| `guardStun` | -1 | The same after a guard. -1: `strength` / 2 + 5, from 10 to 24 |
| `height` | `Middle` | `AttackHeight::High`, `Middle` or `Low`: how it has to be guarded |
| `reaction` | `Normal` | `HitReaction::Normal`, `Stagger`, `Launch` (up), `KnockAway` or `Slam` (down) |
| `addHitBox(bone, size)` | | The part of the body that hits, and how big it is, in meters. **Every hit needs at least one.** Without a size: hands, arms and lower legs 0.15, head 0.25, the rest 0.2 |

- The body has to reach the other one: if the foot in the animation is somewhere else at that moment, the kick misses.
  `match.showBoxes = true` shows all boxes.
- The damage that arrives is a little different, like for the game's own attacks: strength and defense of the two fighters count too.
- An opponent who stands still guards by itself, in training too. To see a hit land, hit somebody who walks forward or attacks.
- It is for fighters who stand on the ground.
- For `events.attackStart` it is attack 0, because it runs inside the normal punch.

### Several hits

Call `addHit()` once for each hit. The animation plays once for all of them, so take one with several strikes:

```cpp
Attack rush;
rush.animation = 525;
rush.recovery = 29;
for (int i = 0; i < 5; ++i)
{
    Hit &hit = rush.addHit();
    hit.windup = i == 0 ? 13 : 2;
    hit.damage = 5;
    hit.strength = 4;                // small, or they are pushed out of reach
    hit.addHitBox(14, 0.9f);         // the left hand
}
```

This is close to how the game does it. Its attacks also play one animation and set one hit after the other, and both use the game's
own functions for a hit. The difference is who does it: in the game a small script of the fighter, here your mod, while the script of the
normal punch waits.

**Example:** `five_hits` rebuilds Nagi's attack 390 like this. In our test both hit 5 times, with the same damage and the same frames
between the hits.

- Copy the times and damage of an attack from its [frame data](../frame-data.md).
- Hit boxes can be much bigger than the hand: those of attack 390 are 0.76 to 1.02 meters. With the normal size the last hit missed.

## Your own combo

A string: every press is its own attack, and it stops when you stop pressing.

```cpp
Combo combo = nagi.addCombo();
combo.add("22K", 19);              // the game's attack 19
combo.add("8P", 1).latest = 30;    // up + punch
combo.add("P", kick);              // your own
```

`add(input, attack)` takes one of the game's attacks by its number, or an `Attack`. The first step is how the string starts. It returns a
`ComboStep`:

| Name | If you don't set it | |
|---|---|---|
| `latest` | 10 | How many frames after the last hit of the attack before you can still press it. 1 is very strict, -1 is until that attack is over |
| `earliest` | 1 | How many frames after that last hit this attack starts at the earliest. Pressing sooner is fine, it waits |
| `input`, `attack` | | What you gave it |

Several combos can start the same way; what you press next decides which one goes on.

The same attack can come several times in a row. For the next hit to land, the `hitStun` of the one before has to be longer than the time
between them, or the other one guards. Nagi's attack 1 is too slow for that after itself. `five_hits` has a string of five that works.
