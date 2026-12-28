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
| `attack(number)` | [Changes or removes](#changing-the-games-attacks) one of the game's attacks |
| `addCostume(name, copyOf)`, `findCostume(number)`, `costumeCount()` | See [costumes](costumes.md) |

For moves that only a [character of your own](characters.md#moves-of-its-own) has, call `addSpecialMove`, `addCombo` and
`attack` on its slot.

## Your own special move

Inputs are written with numbers. They are the directions of the stick, laid out like the number pad of a keyboard:

```
7 8 9        ↖ ↑ ↗
4 5 6        ← • →
1 2 3        ↙ ↓ ↘
```

→ is forward, ← is back, and • is the stick in the middle.

`236` is ↓ ↘ →, a **quarter circle forward**. `214` is ↓ ↙ ←, a **quarter circle back**. The letters are the buttons: `P` punch, `K` kick, `B` beast, `G` guard. So `236K` is quarter circle forward + kick. More
of them are on [the page about inputs](inputs.md).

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

**Only an animation:** leave the hits out. The move then plays its whole animation once and hits nobody, like a taunt:

```cpp
Attack taunt;
taunt.animation = 150;
nagi.addSpecialMove("22T", [taunt](Player &player) { player.startAttack(taunt); });
```

Don't use `player.animation.play` for that. It only moves the body, so the game goes on with what the fighter was doing and cuts it off
as soon as it walks or stands up again.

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
| `opponentAnimation` | -1 | What the other one does when it gets hit: a number of its own animations. -1: as the game has it |
| `addHitBox(bone, size, offset)` | | The part of the body that hits, and how big it is, in meters. **Every hit needs at least one.** Without a size: hands, arms and lower legs 0.15, head 0.25, the rest 0.2 |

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
- If a hit misses, make its box bigger, or set the reaction of the hit before it to `Normal`: `Launch` can throw the other one out of reach. The game's attack 390 has boxes of 0.15 to 0.2 meters, `five_hits` uses much bigger ones, because
  the last hit missed with the normal size.

**`offset`** moves a hit box away from its body part: `hit.addHitBox(10, 0.2f, {0.1f, 0, 0})`. It is `{x, y, z}` in meters and turns with the
bone, so x is not always forward. [The workshop](workshop.md) shows you where it ends up.

## Changing the game's attacks

`attack(number)` changes an attack that the game already has. What you don't set stays like it is.

```cpp
AttackChange &upper = nagi.attack(128);         // quarter circle forward + punch (236P): two hits
upper.hits[0].damage = 5;                       // the first hit
upper.hits[1].damage = 30;                      // the second hit
upper.hits[1].reaction = HitReaction::Launch;   // it throws up into the air

nagi.attack(129).remove();                      // quarter circle forward + kick (236K) is gone
```

The number is the game's own name for the attack, not a command: a player never sees it. It is the one of `events.attackStart` and `player.startAttack`. [Frame data](../frame-data.md) lists all attacks with their hits;
there it is `action` - 144. The first hit is `hits[0]`, the one with the number 1 in that table.

**Which command starts which number?** Print the list of a fighter. It needs a fight, so do it when a round starts:

```cpp
events.roundStart([] {
    for (const SpecialMove &move : match.players[0].specialMoves)
        print(move.input, " starts attack ", move.attack);
});
```

An attack that is not in the list can be a normal punch or kick, a part of a string, or one that no command starts.

**Another command** for a move the game has: take the old one away and start the attack from a command of your own.

```cpp
nagi.attack(128).remove();                                                     // not with 236P any more
nagi.addSpecialMove("22P", [](Player &player) { player.startAttack(128); });   // now with down twice + punch
```

### AttackChange

| Name | If you don't set it | |
|---|---|---|
| `hits[number]` | | One [hit](#hitchange) |
| `animation` | the game's | The number of another animation. The hits still come at the old times |
| `speed` | 1 | 2 is twice as fast: animation, hits and the time after them |
| `remove()` | | No button leads to it any more, also not for the computer. `player.startAttack(number)` still does it |
| `restore()` | | Everything like the game has it again |

### HitChange

| Name | If you don't set it | |
|---|---|---|
| `damage`, `strength` | the game's | |
| `later` | 0 | It hits that many frames later, below 0 earlier. The animation gets slower or faster to fit, and the hits after it move too |
| `active` | the game's | Frames in which it can hit |
| `hitStun`, `guardStun` | the game's | Frames the other one can't move after a hit or a guard |
| `height`, `reaction` | the game's | Like in [`Hit`](#hit) |
| `opponentAnimation` | the game's | What the other one does when it gets hit: a number of its own animations |
| `boxSize` | 1 | The game's hit boxes times this |
| `boxOffset` | none | Moves the game's hit boxes, `{x, y, z}` in meters |
| `addHitBox(bone, size, offset)` | | Your own hit boxes, like in [`Hit`](#hit). The first one takes away the game's |

- Write the `&` in `AttackChange &upper`, or it doesn't compile.
- Use `attack(...)` in `start()` once. After that you can change it at any time, from [settings](drawing.md#ui) too. It counts from the
  next time the attack starts; for a single hit from the next time that hit comes.
- Several mods can change the same attack. If two set the same thing, only one of them counts.
- A removed special move is forgotten, so the same buttons can lead to a simpler attack: without `236K` often to the normal kick.
- Some attacks start another one by themselves. Those can't be removed, only changed.
- Some attacks check something on the way. Nagi's 390 stops before its last hit if the opponent isn't caught any more, so with another
  animation that misses it ends early.
- Throws and what fighters fire don't work this way.
- The light and the trail of a hit stay where the game has them, even with hit boxes of your own.

With [the workshop](workshop.md) you can do all of this while you watch, and copy the code.

**Example:** `changed_attacks`. We tried all of this with Nagi's attacks 390, 5, 129 and 0 in training, and in a fight between two computers
where all attacks of Nagi and Xion were changed.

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
