# Written inputs

Move inputs are written with numbers, for example `236P`. The numbers are directions, as they lie on the number pad of a keyboard.
5 is the stick in the middle:

```
7 8 9      up-back      up       up-forward
4 5 6      back       middle     forward
1 2 3      down-back    down     down-forward
```

The letters are the buttons:

| Letter | Button |
|---|---|
| `P` | punch |
| `K` | kick |
| `B` | beast |
| `G` | guard |

**It always counts as if the fighter looks to the right**, so 6 is forward and 4 is back. When the fighter looks to the left, the game
turns it around for you.

| | Means |
|---|---|
| `236P` | down, down-forward, forward, punch: a quarter circle forward + punch |
| `214P` | down, down-back, back, punch: a quarter circle back + punch |
| `623P` | forward, down, down-forward, punch |
| `41236B` | a half circle forward + beast |
| `214214B` | a quarter circle back, twice, + beast |
| `22P+K` | down, down, then punch and kick **together** |
| `6PP` | forward and punch, then punch |
| `22K 8P P` | a string: `22K`, then up and punch, then punch |

- `+` between two letters: both buttons at the same time.
- A direction right before a letter is held while the button is pressed.
- A space starts the next press. Two letters without a `+` are two presses too.

Used by [`addSpecialMove` and `addCombo`](fighters.md), and by [`player.specialMoves`](player.md#more-about-moves), which
tells you the game's own ones this way.
