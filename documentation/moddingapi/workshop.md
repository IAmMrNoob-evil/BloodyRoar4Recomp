# The workshop

A mod for making moves. You pick a fighter, it stands there with its normal model, and you choose which animation or attack it does. You
can slow it down, pause it, and go frame by frame. You see the hit boxes, change the numbers, and copy the result as code for your mod.

It is the example mod `workshop`. Build it by dropping its folder onto `BuildMod.cmd`. Then pick **WORKSHOP** in the main menu.

| Key | |
|---|---|
| F8 | Shows and hides the window. Works in every fight, not only in the workshop's |
| F9 | Pause |
| F10 | One frame further |

## The window

The arrow beside its name folds it and opens it again. F9 and F10 work while it is folded too. You can also move it.

| Tab | What it does |
|---|---|
| Fighter | Fighter, opponent, stage, and the costume in a dropdown, with the ones that mods add. The list has the game's fighters, then the [characters](characters.md) of your mods. Distance, the camera, and which boxes you see: collision boxes are yellow |
| Animations | Plays any animation of the fighter or of the opponent. With **Frame** you go to any moment of it, forward and back, and the game pauses there |
| Attacks | Plays any attack of the fighter, and [changes](fighters.md#changing-the-games-attacks) it |
| Body | Changes where the fighter can be hit, and what the other one [bumps into](player.md#hurtboxes-and-collisionboxes) |
| Your own | Builds an [`Attack`](fighters.md#your-own-attack) from nothing, or out of one of the game's |

Above the tabs' contents you always see what both do right now: the attack, the number of the animation, and its frame. **Reset** does the
same as SELECT in training.

The buttons with commands, like `236P`, come from the list of the fighter that the game has loaded. Throws and plain buttons are left out,
you reach them by their number. Commands that a mod adds are not in it, and commands that a mod removes still are.

## The camera

It works like in a model viewer, also while the game is paused:

| Mouse in the picture | |
|---|---|
| Left button held | Turns the camera around them, up and down too |
| Right button held | Moves the picture |
| Wheel | Zooms |

**Look at** in the tab **Fighter** puts both, only the fighter or only the opponent in the middle. **Camera back to the start** undoes it
all. To get the game's own camera, switch **Camera of the workshop** off.

## A character of your own

It is in the list by its name, like `KAI`. Everything works as for the game's fighters. The copied code only changes your character, so it
has to go into `start()` of the mod that the character is in:

```cpp
AttackChange &attack128 = characterSelect.find("KAI").attack(128);
```

## Your own models

The workshop does not change models itself, but it shows what you make in Blender with our [plugin](../../tools/blender/README.md). Keep
both open:

1. Load your character in the workshop.
2. Save the model from Blender into the character's folder, like `mods\my_character\chr\kai\0000_ps2.dff`.
3. About a second later the fight loads again with it. What was playing starts again, and a pause stays at the same frame.

Switch **Load again when a model is saved** off if you don't want that. It only does it for fights that the workshop opened.

**Look for new models** finds new characters while the game runs: a new folder with a `character.ini` in the folder `chr` of a mod that is
already running. Then pick it and press **Load them**. `mods\workshop\chr\NAME` always works, so that is a good place to try things.

| What is new | What it needs |
|---|---|
| A file that you saved over, or a new file for the character in the fight | Nothing, it loads again by itself |
| A folder in `chr` | **Look for new models** |
| A new mod, or another `name`, `base` or picture for character select | Start the game again |

## Changing an attack

1. Click a command, like `236P`, or pick a number. The fighter does it, and its hits show up with the game's numbers.
2. Move the sliders. With **Again and again** on, you see the change the next time the attack comes.
3. **Copy as code**, and put it into `start()` of your mod.

Your changes stay on until the game closes, so you can try them in a normal fight too. **Everything like the game has it** takes them back.

## What the opponent does when it gets hit

1. In the tab **Animations**, set **Who** to the opponent and look for an animation.
2. In **Attacks** or **Your own**, tick **Own animation of the opponent** for the hit. It starts with the number you looked at last.
3. The next time the hit lands, the opponent does it.

It lasts as long as the hit stuns: set `hitStun` in the code if it stops too early. When the hit launches, only the first animation is
changed, and the falling after it stays the game's.

## Making your own attack

1. Find an animation in the tab **Animations**, and write down in which frames it should hit.
2. Set its number in **Your own**, add a hit, and give it a body part.
3. **Play** it, and write its command, like `22P`. [This is how commands are written](inputs.md).
4. **Copy as code**.

For a move that only plays an animation, like a taunt, leave the hits out.

## Good to know

- The opponent stands still and gets hit, because the workshop starts with **NEUTRAL BLOCK** off. Press Start to change that, and everything
  else it does, in training's own menu.
- **Without the opponent** in the tab **Fighter** takes it away, for throws and attacks that would grab it and start a scene.
- **Make an attack of my own out of it** copies times, damage and hit boxes. If a later hit misses then, set the
  reaction of the hits before it to Normal: Launch can throw the opponent out of reach.
- Some numbers are throws or parts of strings. They may do nothing, or look strange on their own.
- If a hit depends on the one before, it only shows up once that one has hit.
- It does not save anything by itself. Copy the code before you close the game.
