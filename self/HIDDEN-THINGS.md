# Hidden things in Bloody Roar 4

Small things we found in the files of the US version (`SLUS_207.95`): leftovers, notes of the developers and details that
are easy to miss. Found on December 24, 2026.

Almost all of it comes from reading the files and the code, not from trying it in the game. Where something is a guess, it says so.
Bigger finds, like the developers' menus and the team mode, are in [JOURNEY.md](JOURNEY.md).

## Things that are switched off

### Big and small fighters
Every fighter has lists for three switches that change the size of body parts. We found nothing in the game that turns them on.

| Name | Number | What it does |
|---|---|---|
| `DEKA` (big) | `0x10` | head 2x, neck 1.5x, hands 1.75x, feet 1.5x, body 0.9x |
| `TIBI` (small) | `0x20` | body half the size, head, hands and feet 2.5x |
| `UDE` (arm) | `0x40` | hands 2x, lower arms 0.6x, upper arms 1.2x, chest 1.4x, head 0.8x |

They are bits at fighter `+0x114`. With `TIBI`, moves in the air also need only half the height.

### Buttons for the story scenes
The developers could move around in a story scene:

| Button | What it does |
|---|---|
| square | restart the scene |
| circle | skip the scene |
| triangle | restart the cut |
| X | skip the cut |

They also saw the scene, the cut, the frame and the seconds. The code is still in all story scripts. It only runs when one
number is below 0, and every script sets it to 2. So changing that number should bring it back.

### An older fighter select
The game still has a second fighter select, made of text only. Nothing starts it. We put it in the place of the normal one with a
small mod, and it works: it picks two fighters and a stage, and the fight starts.

- Its list has 21 fighters. **Cronos** and **Ganesha** are in it, who were cut from this game and have no files on the disc.
- **Mana** has a line of her own, next to `RYOHO&MANA` and `RYOHO&DRAGON`.
- It has 9 stages, and random is written `RANDAM`.
- It says `Z BUTTON:QUIT`. On the controller of the PlayStation 2 that is SELECT.

### Career moves
- Every fighter except Mana has extra special moves that seem to need a career ability. Most have one with forward, down, back + beast.
- P+K+B does a beast drive for everyone except Mana. It depends on the setting that picks the US or the Japanese sounds, so the
  Japanese game probably doesn't have it.

## Pictures that seem unused
Character select loads three portraits that are not in our list of the ones it shows:

- **Mana alone**, without Ryoho
- **Ryoho and Mana**, another version of the picture
- **Gado** with his head turned the other way

## Moves that seem cut

### Finished animations that no move uses
A fighter's animations are in `chr/<fighter>/0000.mot`, with numbers. The numbers below are nowhere in that fighter's move script, so
nothing in a fight should play them. We drew them as stick figures, and most look like finished attacks. They can be seen with the
Blender plugin.

| Fighter | Animations | What they look like |
|---|---|---|
| Yugo | 454, 463, 474, 478 | a low spinning kick, a kick straight up, two stepping kicks |
| Gado | 417, 468, 469 | a stepping high kick, a lunging punch, a spinning high kick |
| Xion | 422, 423, 458, 460 to 463, 476 | flips, leaps, arm swings and a straight kick |
| Shina | 453, 463, 469 | a rising punch, a straight kick, a swing upward |
| Long | 464 | a drop to the floor and back up |
| Stun | 452 | a high kick |
| Shenlong | 462 | a low sweep |
| Uranus | 472 | a spinning high kick |
| Uriko | 478 | a spin into a straight kick |
| Busuzima | 205 | a high kick |
| Dragon | 422, 461 | a lunge, a jumping kick |
| Kohryu | 427, 428 | two big leaps |

### Attacks that nothing seems to start
These have damage and hit frames, but we found no input, combo or script that leads to them.

| Fighter | Attacks |
|---|---|
| Yugo | 146, 148, 152, 157 to 159 |
| Uranus | 160 to 163 |
| Busuzima | 158, 159, 165, 192 |
| Shina | 152, 176, 182 |
| Long | 169, 170, 178 |
| Gado | 159, 160 (both kicks, 20 damage) |
| Jenny | 170 |
| Xion | 176 |
| Uriko | 181 |

There may be a way to start them that we missed. None was tried in the game.

### Mana's own attacks
- 148, 154 to 156 and 159 are leaps and rolls that hit up to 5 times, and nothing seems to start them. 144 and 145 are the same, but
  they come right after her beast drives (142 and 143), so they may be part of those.
- 158, 160 and 162 are not cut: Ryoho's script makes her do them as his partner.

### Leftovers from copying
- **Reiji's** file has animations of **Jenny** in it that he never uses, like 330, 331 and 426 to 429. He was probably started as a copy of her.
- **Kohryu's** has unused ones of **Bakuryu**, like 357 and 439 to 442.

## Theory: Mana was going to be playable on her own
In the finished game she only comes together with Ryoho. We think she was planned as a character of her own first, and became his
partner later. This is a guess, not proof.

What points to it:

- She has her own portrait in character select, without Ryoho.
- She has her own number, 20, right after Nagi (18) and Reiji (19). Ryoho & Mana together are 21.
- Career mode has the name `MANA` as its own entry.
- The older fighter select has a line `MANA`, next to `RYOHO&MANA`.
- She has her own move script, computer script, special inputs and 5 combo lists that no other fighter has.
- In the hidden team mode she comes in and fights alone.
- She has attacks of her own that nothing seems to start, not even Ryoho.

What points to her never being finished:

- 5 combo lists is very little. The others have 31 to 68.
- There is no name picture for her alone, and the voice that says the names doesn't have hers.
- She has no story or ending of her own. That alone says little, because Kohryu has none either.

She may need some of this as a partner too, like the scripts.

## Notes of the developers

### Nagi
Her second computer script (`chr/nag/0210.seq`) has notes in English. They give names to some moves:
`236P(JumpUpper)`, `236K(MoveSkill)`, `214K(ChargeSpiralKick)`, `214B(CounterSword)`, `46B(SpireStorm)`, `66BB(UpperBlade)`.

- The one for `214P` is **`214P(CounterFuck)`**. Yes, really. It is on the disc, but the game never shows it.
- When she turns into a beast, the notes shout `BEAST CHANGE!` and `SUPER BEAST CHANGE!!`.
- More of them: `BackKnocle Combo`, `AerialRave MaximamLevel`, `Me Damage and BEAST CHANGE`, `Enemy AttackAfter`, `Sit and LowAttack` and
  `COUNTER ESCAPE Self Execute`.

### Yugo
His second computer script (`chr/yug/0110.seq`) has notes in Japanese. The translations are ours.

| Note | Meaning |
|---|---|
| 大仏スルー | Great Buddha Throw |
| ファントムファウスト | Phantom Faust |
| ファイナルマシンガンアッパー | Final Machine Gun Upper |
| ワンツー地獄ラッシュ | One-Two Hell Rush, and there is a "new" one |
| びっくりびょうてん | looks like a typo of "big surprise" |
| 後ろキックコンボ浮いたらオラッ | back kick combo, and if they float: ORA! |

- There are plans for a **boxing stance**, with steps, feints and a counter.
- There are plans named after **Cronos and his penguin**. Cronos was cut from this game, so the script probably comes from an older
  Bloody Roar.

### Notes between the translators
The help texts of the training menu have notes in them that were clearly meant for the team, not for players:

- `Please ensure that we use "escape" for throws only.`
- `Change from Escape Ability to EVADE ABILITY`
- `Set dummy's evade ability Change from escape to evade`

Someone pasted them in together with the real texts, and nobody took them out. They are part of texts the menu
uses, so the game probably shows them. We haven't looked.

### The program panics
Messages for when something goes wrong, with all the exclamation marks they come with:

- `PRINTF OVER FLOW !!`
- `STACK OVER !!`
- `Wrong STACK !!`

### Test menus that seem to be named after people
The developers had a list of test menus. Five of them have names that fit people in the game's credits, and those five are listed right
after each other there. So they are probably named after them, but nothing says so directly.

| Name | What it opens | Name in the credits |
|---|---|---|
| `ISSHI` | nothing, it is empty | Jumpei Isshiki |
| `SAHO` | a viewer for effects | Toshikazu Sahoda |
| `FUMI` | the name entry of the rankings | Fumio Satoh. There is a `FUMIO MENU` too |
| `TOMO` | nothing, it is empty | Tomonori Satoh |
| `TAGA` | the memory card test | Yuki Tagawa |

They can be opened with our mod `dev_menus_fixed`.

- There is also a `<Milk Shake Debug Menu>`. "Milk shake" is in the name of one of Nagi's source files too (see below), so it may have been
  someone's nickname.
- The effect viewer calls blending `brend`, twice. The texts for looking at models have a `Framme`.
- Near the texts of the `FUMIO MENU` is `SPEED : %fkm/h`. It shows a speed, probably of the cars or the train on a stage.

### The memory card test
- It has a button called `8MB CRASH DATA WRITE`. It seems to fill a card with broken data on purpose.
- When the card is full, it says `This MemoryCard(PS2) is no free.`
- It counts the space in `Craster Use` (clusters) and ends with `WriteenDataSize`.

### The butt has a name
Body parts have Japanese names in the program. Among the thighs and knees are `J_SIRIL` and `J_SIRIR`: left butt and right butt (*shiri*).

### Others
- The texts for counting wins include `%u WIN  %u LOSES` and `%u WINS  %u LOSE`, so 1 win and 2 losses is `1 WIN  2 LOSES`.
- An old version of **Xion's** script is on the disc (`chr/xio/_0000.seq`). It loads Shina's files, so he probably started as a copy of her.
- All 11 stages call their effects `STG05 EFFECT`. The scripts were probably copied from stage 5.
- The test script `tagawa_test` has `isshiki` written in it. Both names are in the credits. Another test script, `cmn/test.seq`, loads Yugo.
- One of Nagi's source files was called `t_nagi_milk_shake.c`, from July 30, 2003.

## Fighters
Attacks only have numbers in the game. The damage is on paper, if every hit connects.

- **Most damage:** Ryoho's attack 249, 166 in 14 hits. Then Kohryu's 130 (`236B`), 120 in 20 hits.
- **Strongest single hit:** Dragon's attack 186, 50 damage.
- **Shina has a 360 throw:** a full circle and punch, from any direction, both ways round.
- **Mana alone** has a folder of her own, but only 6 special inputs and 5 combo lists. The others have 25 to 44 inputs.
- **Dodges:** each fighter has one of three kinds, set by a fixed list in the code. Career mode calls them Fast Evade, Block Evade and
  Counter Evade.
- **Nagi's moves in the manual** all match the script. Her beast drives are Red Line (`236236B`) and Final Farewell (`214214B`).

## The computer opponent
- It plays by pressing buttons, like a player.
- It gets 10 points stronger when you win a round, 10 weaker when you lose one and 20 weaker when you continue.

## Stages and story
- On stage 8, sheets of paper fly away from a fighter who comes close.
- Nine kinds of stage objects are in no stage at all.
- The story is on the US disc in English, French, German, Italian and Spanish.
- The mouths in the story move by rows of letters, like `aaiiaiaoua`.
- The file `game/3102` has 43 sounds. The story scenes use it.
- About 100 lines of Japanese memory card messages are still on the US disc.

## The crash screen
The game has its own crash screen. If that one crashes too, it only says `double exception!!`.
