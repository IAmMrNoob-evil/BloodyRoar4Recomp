# The same fight again

Bloody Roar 4 has no replays. But it could: **the same buttons give the same fight.**

We tried it. A COM battle was recorded and played back, and all 4,322 frames were equal: places, health, beast gauge and time.

## What it takes

1. **The same start:** the same fighters, stage and settings, from the first frame of the fight.
2. **The same buttons** for both fighters in every frame. `0x13F3D8` takes them.
3. **The same random numbers.** The number is at `0x3EDE90`.

The third one is the hard part. Sparks and other effects use the same row of random numbers, 20 to 160 in a frame. With only the same
start number, the two fights went apart after about 625 frames. So for the test the number was set again several times in each frame.

## What it is good for

- **Testing a change.** If only the picture was changed, the fight must stay the same.
- **Two computers.** The example mod `unrandomizer` makes a COM battle go the same way every time.
- **A replay mode** would be possible as a mod. Nobody has built one yet.

**A change to a fight that depends on something else, like the clock of your PC, makes it go differently.**

Only a COM battle was tried. Fights with people, pauses and starting in the middle of a fight were not.
