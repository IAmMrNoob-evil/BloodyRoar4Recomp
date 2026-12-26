# memoryCard

Reads and changes what the game saves on its memory cards, and makes backups you can load again.

```cpp
MemoryCard card = memoryCard.read();
card.unlock(Fighter::Long);
memoryCard.write(card);
```

`read` gives you a copy. Change it as much as you want: nothing happens to the card until you call `write`.

## memoryCard

| Method | |
|---|---|
| `read(slot)` | The [`MemoryCard`](#memorycard-1) in slot 1 or 2. `slot` can be left out, it is 1 then |
| `write(card, slot)` | Puts it on the card. `false` if that did not work |

- **Backups:** `write` first copies the old saves into `card_backups` in your mod's folder.
- **The running game:** a card in slot 1 is also put into the running game, a moment after `write`. Otherwise the game would save its old
  values over yours the next time.
- **Only cards the game has saved on:** `write` changes a save, it does not make the first one. If there is no career save yet, career is
  left out and the log says so.
- `read` reads the card, not the running game. What the game has not saved yet is not in it.

## Export and import

```cpp
memoryCard.read().exportTo("backup.br4card");

MemoryCard card;
if (card.importFrom("backup.br4card"))
    memoryCard.write(card);
```

The file has everything in it, main save and career. A name without a folder is in your mod's folder. `importFrom` returns `false` and changes
nothing if the file is missing or damaged.

## MemoryCard

| Name | Type | |
|---|---|---|
| `options` | [`CardOptions`](#cardoptions) | The options |
| `rankings` | [`Rankings`](#rankings) | The best 10 of each list |
| `buttons` | list of 4 `ButtonSetup` | The button setup of the 4 players: `square`, `cross`, `circle`, `triangle`, `l1`, `l2`, `r1`, `r2`, each a [`FightButton`](controllers.md) |
| `counters` | [`PlayCounters`](#playcounters) | How long and how often was played |
| `career` | list of 8 [`CareerSlot`](#careerslot) | The saved fighters of career |
| `debug` | [`CardDebug`](#carddebug) | What only the developers used |

| Method | |
|---|---|
| `hasSave()`, `hasCareer()` | There is a main save, a career save, and it is not damaged. `if (card)` is true if there is one of them |
| `stats(fighter)` | The [`FighterStats`](#fighterstats) of a fighter |
| `isUnlocked(fighter)`, `unlock(fighter, on)` | The secret fighters: Long, Shina, Uranus, Kohryu and RyohoDragon |
| `unlockedFighters()` | The secret fighters that are unlocked |
| `movies(fighter)`, `setMovies(fighter, scenes)` | How many scenes of a fighter can be watched in OPTIONS > PLAYER DATA > VISUAL. Kohryu and Uranus have none |
| `arcadeCleared(fighter)`, `setArcadeCleared(fighter, on)` | Arcade was finished with this fighter |
| `exportTo(file)`, `importFrom(file)` | See above |

What has no name here is kept as it was.

## CardOptions

`difficulty`, `attackLevel`, `rounds`, `roundTime`, `musicVolume`, `effectVolume` and `stereo` are the same as in
[`game.options`](game.md#gameoptions). On top of those:

| Name | Type | |
|---|---|---|
| `vibration` | list of 2 `bool` | For controller 1 and 2 |
| `autoSave` | `bool` | The game saves by itself |

## Rankings

`arcadeTime`, `arcadeStreak`, `timeAttack` and `survival`, each a list of 10. `[0]` is the best. The game only shows the last two.

| Name | Type | |
|---|---|---|
| `name` | `std::string` | 3 letters |
| `fighter` | `Fighter` | |
| `mode` | `Mode` | |
| `frames` | `int` | The time, 60 a second |
| `streak` | `int` | Wins in a row |
| `wins` | `int` | |

```cpp
RankingEntry &best = card.rankings.survival[0];
best.name = "ABC";
best.wins = 77;
```

## FighterStats

| Name | Type | |
|---|---|---|
| `picked` | `int` | How often the fighter was chosen |
| `wins` | `int` | All wins |
| `longestStreak` | `int` | Most wins in a row against people |
| `vsCom`, `vsHuman` | `wins` and `fights` | Against the computer and against people |
| `winsAgainst` | list of `int` | Against people: `winsAgainst[static_cast<int>(Fighter::Xion)]` |

COM battle does not count.

## CareerSlot

| Name | Type | |
|---|---|---|
| `fighter` | `Fighter` | `Fighter::None` is an empty slot |
| `costume` | `int` | |
| `dna` | `int` | The DNA points that are left |
| `totalDna` | `int` | All points it ever got. The secret fighters are unlocked by these |
| `abilities` | list of 143 `int` | 0 is off. The place in the list is the number of the ability on [the runner's career page](../runner/career.md) + 15: Human Mode is number 80, so it is `abilities[95]`. That page also has the value that switches each one on |
| `place`, `mapState`, `mapPlaces` | | For the map. What the numbers mean is not known yet |

`empty()` tells if the slot is empty, `clear()` empties it.

If a career is being played, the game saves its own copy of that fighter later. Change it from the main menu.

## PlayCounters

`framesOn` and `framesPlayed` (60 a second), `endings`, `endingFrames` and `endingCoins` (all together), and how the endings were reached:
`endingsWithoutContinue`, `endingsWithFew` (2 to 5 coins) and `endingsWithMany`. The game counts them, but shows them nowhere.

## CardDebug

The lines of the developers' own GAME MENU. No menu of the game has them, but it saves them with everything else.

| Name | |
|---|---|
| `on` | Their debug switch. The game turns it off when it loads a save |
| `sides` | The 4 fighters of their test fight: `fighter`, `costume`, `life`, `computer` |
| `stage`, `computerStrength` | Of the test fight |
| `escapeKey`, `escapeTime`, `escapeAuto`, `escapeCancel`, `hyperCancel` | Numbers of frames. `escapeKey` is also used in normal fights. Not tried out |
| `walls` | When walls break: 0 in the final round, 1 at full health, 2 at low health, 3 off, 4 and 5 other kinds of 0, 6 all off, 7 never |
| `blood`, `teamRounds` | Normally 128 and 3 |
| `sound` | 1 effects, 2 music, 3 both |

## Not tested yet

- **Career:** the game loaded a career fighter that a mod added, but the career menu was not opened with it and it was not played.
- **The career map:** what `place`, `mapState` and `mapPlaces` mean is not known. `costume` and `abilities` were not changed in a test.
- **`debug`:** only `walls` was changed, and the game loaded the new number. What the other values do in a fight was not tried, and neither was
  `walls` in a fight.
- **Card 2:** reading it was only tried with no card there, writing to it not at all.
- **Buttons, vibration and counters:** they are read and written back without a change, but new values were not tried.
