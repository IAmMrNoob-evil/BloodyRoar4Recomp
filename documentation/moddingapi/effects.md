# effects

Effects at a place in the stage. The ones around a fighter are in [`player.effects`](player.md#effects), the ones over the whole
picture in [`picture.effects`](drawing.md#pictureeffects).

```cpp
events.hit([](Player &attacker, Player &victim, int damage) {
    effects.wave(victim.bone(5), colors.yellow, 1.5f);
});
```

| Method | |
|---|---|
| `spark(place, strength)` | The sparks and the light of a hit, up to 60 |
| `wave(place, color, size, frames)` | A round wave that grows and goes away |
| `lightning(from, to, color, frames, width)` | A flash of lightning between two places, 0.15 wide |
| `trail(player, bone, color, frames, size)` | A glow on a part of the body that it leaves behind when it moves: 10 right hand, 14 left hand, 17 and 20 the feet |
| `particles(file, number, place)` | Particles out of the files that are loaded: `file` 0 to 63, `number` the one in it. Which ones there are depends on the fight, and many show nothing |

Colors, sizes (in meters) and frames can be left out. They only work in a fight.
