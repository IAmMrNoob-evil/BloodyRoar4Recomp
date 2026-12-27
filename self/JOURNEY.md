# Bloody Roar 4 on PC: journey notes

Everything we did, from "it never boots to the menu" to a moddable game at full speed.

Times come from our saved chat, our notes and the file dates. Some are rounded, marked with ~.
All of it happened between December 20 and December 27, 2026.

## Why it says "we"

This project is made by a person and an AI (Claude) together. The AI does most of the work: reading the game's code, programming and
writing. The person directs it: what to make, what to leave out, and trying things in the game. So "we" can mean either one or both.

## Final notes and whatever (not in order yeah ik)

so like honestly yeah ima say im actually very lucky that i wasted 20$ on this and then they add a 2x thing like i had a whole 2 weeks of thinking if i should do this or wait for someone else to do it and yeah honestly man ai is kinda scary good i didnt really know it can do this much and also i feel like i couldve done more or explained better maybe in my own language of coding so it can do it in C as im mainly a LuaU and C# kinda guy and looking at all this is geniunly crazy as this is geniunly work that can take months or maybe years just compressed into about a week even though i had the 2x thing for christmass on claude but still people could pay more and get the same typa results and honestly it kinda changed my perception about ai and all of that but i still kinda hate how good it is and i geniunly just have to accept it as this is a growing thing and it can be much more than it is right now which is why its scary but now im gonna make br3(for that one guy in discord[1165159031892103191] of the ps2recomp) and then maybe try decomps if my subscription is still active and i also forgot to use my free limit reset and now its gone so rn as im writing this my week is at 51% and my subscription runs out at 20 jan 2027 so yeah cya next time

i did tell the ai to make the ps2 walkthrough "better" kinda and i did also make it make a skills thing but im not gonna share them ig idk if it works either so yeah
i also wanted multiplayer but idk how to explain that and give it ideas to do that with it too i wanted to make more tools for like viewing models offsetting and making changes like attaching it together to show how it would look like in game yk all those stuff and .seq intpreter etc but honestly i thought it would have taken me longer then

## The short version

| | Start | Now |
|---|---|---|
| Boots to | never reached the menu | menus and fights |
| Title screen | 1.4 fps | 60 fps |
| Fights | black screen, then about 10 fps | 60 fps in the standard test fight |
| Drawing | processor only | Vulkan, Direct3D 11, Direct3D 12 or a fast software renderer; up to 8x resolution, widescreen, anti-aliasing |
| Controllers | not usable | remappable, with separate controls for player 2 |
| Mods | none | mod loader, menus, HUD, characters of your own, costumes, health, stages, models, textures, fight moves |
| Making mods | - | written like `match.players[0].health = 100`, or no code at all; own Blender plugin; full guide |
| Knowing the game | nothing | all 4,847 functions explained, special moves and combos readable |
| Installing | only on our PC | on GitHub, with an installer that makes the game from your own disc |
| Automatic tests | 545 (first count in our notes) | 635, all passing |

## December 20: getting it to run

### Night: first boot
- **00:53** Read the walkthrough and checked what was there. The setup and the Ghidra export were done before that.
- **~02:28** Past the loading hang and into the intro movies.
  - The sound module could not call back into the game, so loading never finished.
  - The game's main stack shared memory with other stacks and got overwritten.
- **~03:22** Title screen reached, covered in black polygons, at 1.4 fps.
  - Cause: one PS2 instruction (`PEXEW`) was translated wrong and stretched the 3D models across the screen.
- **~04:19** **Main menu reached, drawn correctly.** The 3D maths part was made about 4x faster.
- **~05:14** Black screen after character select explained: 28 game functions were missing from the converted code.
- **~05:45** **First real fight loaded:** Nagi vs Xion.

### Morning: making it playable
- **~07:44** Garbage backgrounds and textures fixed. Textures were all released at once and overwrote each other.
- Also fixed that day: a random freeze. The 3D chip's programs are now translated to PC code, which made them much faster.
- **~08:34** F2 menu added: button mapping and settings.
- **~09:09** SDL3 added, so our Switch Pro Controller works.
- **~10:59** Intro movie at a steady 60 fps, and the static in its sound is gone.

### Evening: graphics card renderers
- **~17:53** PCSX2 source and the shader tools downloaded.
- **~18:25** **First Vulkan version.**
- **~18:39** Renderer can be switched while playing. Dark picture and black intro fixed.
- **~18:55** Vulkan drawing moved to its own thread.
- **~19:13** The picture goes straight to the window, without a detour through main memory.
- **~22:00 to 22:50** Fights on Vulkan went from 33-41 fps to mostly 56-60. The game's own thread was the slow part, not the graphics card.
- **~23:30** **Direct3D 11 and Direct3D 12 added.**

## December 21: speed, then mods

### Night: steady 60
- **~00:41** Faster memory access, after a 54 minute full rebuild.
- **~02:30** Found the game wasting time in a waiting loop. It now skips ahead.
- **~02:42 to 03:11** We recorded the COM Battle route, so the same test fight can run every time.
- **By ~05:20** 3D work moved to its own thread, which brought the test fight to a steady 60. Player 2 got their own controls in F2.
- We tried a VPS counter and removed it. The PCSX2 software renderer was asked for and dropped that night. It came in later.

### Morning: the mod framework
Versions are of the mod API, the list of things a mod can do.

- **From ~06:00** **Mod loader** and Mods tab in F2.
- **From ~06:24** Up to version 5: hooks into game functions, calling game functions, overlays, and drawing into the game's picture.
- **~08:20** Version 6: match state, health and beast gauge values.
- **By ~09:00** Version 7: move, resize or hide pieces of the fight HUD.
- **~09:10 onwards** Version 9: which screen you are on, reading and writing game memory, hit counters and the round call.
- **From ~10:45** Version 11: mods can add, edit, move and remove entries in the main and pause menus. Several mods can do it without overwriting each other. That is one of our rules.

### Evening: menus, characters and costumes
- **~17:39** We got stuck in a loop. There was no log, so version 10 added the **Session recorder** mod.
- **~18:37** Version 12: every list menu can be changed, with submenus.
- Framework code moved into its own `modding_framework` folder.
- **From ~19:37** Version 13: character select can have extra slots. **Secret fighters** mod added.
- **From ~20:06** Version 14: added costumes. Example: **Blue Nagi**.
- **From ~20:53** Version 15: slots can have their own small picture, big picture and name. Example: **Shadow Xion**.
  - Too many big pictures froze loading, so there is now a limit of 40.
- **From ~21:26** Version 16: a slot's own name under the health bar, its own costumes, and its own health and beast gauge.
  - Fixed: picking Shadow Xion no longer blocks costumes on the real Xion.
  - Fixed on the way: his picture went missing after a fight.
- **~22:17 to 22:50** **Graphics crash tracked down and fixed.**
  - Two threads emptied the same queue at the same moment, so a texture was sometimes cut short.
  - That broke all the graphics or crashed the game. It was our bug, not the game's.
  - Today's four crashes, including the 8:50 one, were very likely all this.

### Late night: health numbers and the hidden team mode
- **~23:00 to 23:50** Worked out where a fighter's health comes from.
  - Every character we tried has the same health. None of them is tougher or weaker than the others.
  - **ATTACK LEVEL** in the game settings picks the starting health: 125, 115, 105, 100, 95, 90, 85 or 80 for levels 1 to 8.
  - In arcade it counts for the player and the computer. In training it only changes the computer, and the player stays at 95.
  - In versus both players had 95. The beast gauge starts from the same number.
  - We found out later where that 95 comes from: **HANDICAP** before a match, whose middle step is 95 for both players.
  - Shadow Xion gets 80% of that health and 130% of the beast gauge.
- **~23:55** **Hidden team battle found and made playable.** The game has code for team fights that no menu starts.

## December 22: what the makers left behind

### Team battle
- Left raw on purpose: the mod only starts it and fixes nothing.
- 1 PLAYER and 2 PLAYERS both start. In our 2 player match, a new fighter came in after each round, up to first to 3.
- There is no team select screen. The game fills the teams by counting up from Nagi and Xion.
- That is why **Mana came in alone**: she has her own number, 20, right after Nagi (18) and Reiji (19). The playable Ryoho & Mana pair is 21.
- The beast gauge starts at a broken number, 7680.
- At 3-3 it started a "round 0" with both fighters at 0 health, then gave player 1 the win.

### The developers' own menus
None of these can be reached in the normal game. They are now under **DEV MENUS** in the main menu.

| Menu | What it is |
|---|---|
| START MENU | The makers' first menu: game mode, country, language, file source, debug number |
| OCHI, GAME, DEMO | GAME MENU 0 and 1: fighters, health, computer control, stage, time, rounds, blood, walls, team rounds |
| MODEL, MOTION, WORLD, TXD, MAKE TXD | VIEWER MENU: pick character, stage and other files to look at |
| TAGA | Memory card test: save, load and auto save |
| FUMI | Test of the time attack name entry screen |
| ETC | SOUND MENU: music, sound effects, reverb and volume |
| SAHO | Freezes when opened. It looks like an effect viewer |

- OCHI, ISSHI, SAHO, FUMI, TOMO and TAGA look like names of the people who made them. ISSHI and TOMO are empty, so they were left out.
- There is also a hidden **DEBUG** setting that should turn on a debug pause menu. It got working later that night, see below.
- GAME can start a real fight: Yugo against Alice, after pressing START twice.

### Getting the viewers to work
- **Why they froze:** the makers seem to have had every character and stage file loose. The finished disc only has them packed together, so the viewer searched forever.
- The raw mod stays as it is. The fixes went into a copy, **Developer menus fixed**, which shows up as **DEV FIXED**.
- Everything is fixed from the mod while the game runs. The game's code and disc files were not changed.
  - It opens the right pack before the viewer looks for its files.
  - It tells the viewer when a file doesn't exist, so it stops searching.
  - It lights characters the way fights do. Without that they were almost black in MODEL.
- **What showed up:**
  - Alice and Nagi in full colour, playing their moves in MOTION.
  - Stages 1 and 3 with their textures.
  - Alice's textures in TXD, which counts 42 of them. Only the first was looked at.
- Characters have **no head or hands** in the viewer, because the game keeps those in separate files. Moving parts of stages are separate too.
- MAKE TXD, the makers' tool for preparing files, loads but is partly black. SAHO still froze at this point.

### Other leftovers
- **Cut fighters:** Cronos, Fang and Ganesha. Only their names are left.
- **Missing places:** a test "dungeon" and a stage 20 are mentioned, but their files aren't on the disc.
- **3 and 4 player settings** in the debug menu's code.
- **Arcade leftovers:** versus rankings and coin counts, so an arcade version may have been planned.
- **The DUMMY files:** three copies of the installer for RenderWare, the toolkit the game was made with. They seem to only fill space. It belongs to another company, so it was left alone.

### SELECT, SAHO and DEBUG
- **From ~02:41** In DEV FIXED, SELECT now leaves any of the makers' tools and goes back to the main menu.
- **SAHO works.** It is an effect viewer: hits, sparks and other effects can be picked and played.
- **DEBUG works.** With it on, START in a GAME fight opens the makers' own debug pause menu.

## December 22: ready to share, Blender and stages

### A folder for GitHub
- **From ~03:20** `lereadyBR4` made: a clean copy for GitHub, without anything of the game in it. People bring their own disc.
- **~04:13** One download that sets itself up. The parts of other projects it needs are inside, so nothing gets downloaded later.
- **~04:45** We picked the mods that come ready to use. The others are in there as example projects.
- The readme says that the recomp was made with AI.

### Mods that are easier to write
- **~05:13** Crash bug fixed: a mod that crashes while drawing is now stopped like any other, and the game goes on.
- **From ~05:24** Mods are written with objects, the way it works in C#: `match.player1.health = 100`. No memory addresses needed.
- All shared mods were rewritten that way, and the guide for mod makers was written.
- **From ~06:00** **QoL mod**: skip the logo screen and the intro, go back to the main menu from character select, and a MAIN MENU button in the pause menu.

### Notes and tools
- **From ~06:28** The `self` folder for our own notes, and a shorter, more general copy of the walkthrough for other PS2 games.
- **~07:31** All 3,290 files of the game unpacked into `extracted/files`.
- **From ~07:39** **Our own Blender plugin:** models, stages, textures, animations and fight moves go into Blender, and most of them back out.

### Stages, models and moves in mods
- **From ~08:20** **Stages mapped.** There are 11, each in its own file, and much of the game's code goes by the stage's number.
- Mods can add stages, and change, hide, move or rename the game's own. Example: **Red sea**, a copy of stage 6 with a red sea.
- Mods can swap models, textures, animations and fight moves by putting files into a folder. No code needed, and two mods can change different moves of one fighter.
- **~09:18** **Template mod** added, an empty one to copy.
- **~09:22** **The first mod made by hand in Blender: NoBandage.** It removes the bandages from Nagi's outfit.
- Bugs found and fixed on the way:
  - Parts hidden in Blender were still in the exported model.
  - A model that lost one of its materials made loading go on forever.
  - The normal stage 6 was still red after a fight on Red sea. The game remembers where a file is on the disc, so it went back to the changed one.
- The mods now say who they are from: `dev /w ai` for the ones that were asked for, `ai claude` for the AI's own test mods.

## December 22: walls and the stages' scripts

### Smaller things first
- **Swap mods between fights** is a setting in the F2 menu now. Turn a mod on or off, and the next fight has it.
- The Blender plugin loads a whole stage, with its animations.

### Walls that break
- We wanted to know how walls work, and played a few fights to see one break in the game's memory.
- Stages 2, 3, 5, 6 and 8 have walls that break and lead to a second part. We confirmed them by playing, even the one on stage 2 that we never knew about.
- Every wall has its own health, 256 on all of them, and its own type: solid, breakable or untouchable. All of it is in the stage's script, `0000.seq`.
- **Weak walls** is a mod that sets their health to 1, or whatever you pick in F2.
- `walls` is new in the modding API: health, type, what happens on a hit or a break, and going to the other part without breaking anything.
- We had two things wrong on the way. The hidden map of a stage is not its walls, and on stage 8 we had the upper and lower part swapped.

### Reading the stages' scripts (unfinished)
- `seqread.py` turns a stage's script into text that looks like code. `seqwrite.py` puts changed numbers, colors and wall types back.
- It works in the game: on stage 6 another wall was the breakable one, and the fog and light were red, all from changed text.
- **Why it is unfinished:** the text is still jumbled in places. The names and comments are ours, some are guesses, and some parts nobody understands yet.
- We decided to learn more about the game first and come back to it later.

## December 22 and 23: frame data, a replay and Blender animations

### What happens in a frame
- **Frame data** for every fighter: when an attack hits, for how long, its damage and which body part hits. `framedata.py` writes it as a table for Excel.
- We found out what the game does in each frame: read the controllers, give the buttons to the fighters, run their moves, check the hits.
- **A replay is possible.** A recorded computer fight played back exactly the same, all 4,322 frames. It needs the buttons and the random number of every frame.
- Our idea for going back in a replay: keep the last moments of both fighters and just show those. We put the replay mode aside for later.

### Blender
- Animations couldn't be imported, and Nagi's bones lay next to her body. Both are fixed.
- The plugin finds the right body, head or hand for an animation by itself, and shared moves have names like walk and run.

## December 23 and 24: the game's own code

### Every function explained
- We wrote comments into the runner, the game's main program translated to C++. We started with the menus and went from small to big.
- **All 4,847 functions have a comment now:** 2,783 of the game and 2,064 of its libraries.
- There is a page for each topic: menus, controllers, files, camera, sound, stages, effects, career, computer opponent, moves, fights, models and more. The libraries are in their own `misc` folder.
- Afterwards the game's part was double checked and mistakes were corrected. We left the libraries out of that.
- **The row of buttons** the developers left behind: we tried it in training and nothing happened, so its mod was removed.

### What we learned
- The computer plays by pressing buttons, like you. It gets stronger when you win and weaker when you lose or continue.
- Long combos do less and less damage, but never less than a fifth.
- Heavy fighters fly less far, but walls hurt them more.
- The abilities of career mode are settings that every fighter has in every mode, so a mod could give them to anyone.
- The developers' own names for what a fighter is doing, and for its bones, are still in the game.

## December 24: a new modding API and the fighters' scripts

### Our design for the API
- We are writing a new structure for how mods talk to the game, in `structure.txt`. It is a design so far, nothing of it is built.
- Added to it from what we learned: the camera, light and fog, sound, the controllers, abilities, special moves, and events like a hit or a change into the beast.
- We kept only the list of players, took out `unpause`, and renamed `number` to `id`.
- Moves are written with numbers like `236P`. That is explained at the top of the file.

### How special moves and combos are stored
- Each fighter has one script with all its moves, `0000.seq`. The inputs and combos are lists in there, not code.
- **A special move** is a list of steps: a direction or button, and how many frames you have for it.
- **A combo** is stored in pieces: "in attack X, press Y, go to attack Z". The pieces can join up, so different combos share the same end.
- We found a page of the manual. All 20 of Nagi's moves on it match the script, and it gave us their names, like Red Line and Final Farewell.
- We had two things wrong on the way. The first 13 of Nagi's inputs were missing, and her beast drives were written as down and back twice. They are quarter circles.

### Hidden in the scripts
- **Big and small fighters:** three switches change the size of body parts, and every fighter has the lists for them.
  - `DEKA`: big head, hands and feet
  - `TIBI`: half the size, with a huge head, hands and feet
  - `UDE`: big hands, thin lower arms, a smaller head
- We haven't found anything in the game that turns them on, and haven't tried them yet.
- **Shina has a full circle throw**, 360 degrees and punch. It works from any direction, both ways round.
- **Every fighter except Mana has extra moves** that seem to need a career ability. Most have a hidden forward, down, back + beast.
- **Mana alone has almost nothing:** 6 special inputs and 5 combo lists, where the others have 25 to 44 inputs.
- **P+K+B** does a beast drive for every fighter except Mana.
- **An old version of Xion's script** is still on the disc. It still loads Shina's files, so he was probably started as a copy of her.
- **The story in five languages:** English, French, German, Italian and Spanish are all on the US disc. The mouths move by rows of letters like `aaiiaiaoua`.
- **Shortcuts for the developers** in the story scenes: square restarts the scene, circle skips it, triangle restarts the cut and X skips the cut. They only work when one number is below 0, and every script sets it to 2.

### Notes the developers left
- **Nagi** has a second computer script with notes in English, such as `236P(JumpUpper)`.
- **Yugo** has one in Japanese, with names for moves and plans:
  - 大仏スルー: Great Buddha Throw
  - ファントムファウスト: Phantom Faust
  - ワンツー地獄ラッシュ: One-Two Hell Rush, and there is a "new" one too
  - 後ろキックコンボ浮いたらオラッ: "back kick combo, and if they float: ORA!"
- **Cronos and his penguin** are in Yugo's notes too, with whole plans for short attacks and combos. Cronos was cut from this game, so the script probably comes from an older Bloody Roar.
- A test file has the name of one of the makers in it, `tagawa_test`.

### Pictures, sounds and stages
- **Three pictures in character select seem unused:** Mana alone, another version of Ryoho and Mana, and Gado with his head turned the other way.
- **Cut moves:** 12 fighters have finished animations that none of their moves use, like kicks of Yugo, Gado and Xion. We drew them as stick figures to see what they are.
- **Attacks nothing starts:** 9 fighters and Mana have attacks with damage that we found no input or combo for.
- **Reiji** still has unused animations of Jenny in his file, so he was probably started as a copy of her.
- **Our theory about Mana:** she was probably planned as her own playable character, and then became Ryoho's partner. Her coming in alone in the team battle gave us the idea, and her own portrait in character select adds to it.
- **No cut fighters or hidden menus** showed up in the pictures. We looked at the ones that stood out, not at every single one.
- **All 11 stages call their effects `STG05 EFFECT`,** so their scripts were probably copied from stage 5.
- **43 sounds we thought were unused** belong to the story scenes. The sound page is corrected.
- **Most damage on paper:** Ryoho's attack 249, with 166 in 14 hits. The strongest single hit is Dragon's attack 186, with 50.
- **Three kinds of dodge:** each fighter has one, set by a fixed list in the code.
- All the small finds are together in [HIDDEN-THINGS.md](HIDDEN-THINGS.md).
- The `self` folder is part of the release now.

## December 24: we changed a lot today

### The new modding API is built
- The design from `structure.txt` is real now. We rewrote the framework, the guide and all our mods to it.
- The players are a list now: `match.players[0]` and `match.players[1]`. `match.player1` and `match.player2` still worked that day, and were taken out on December 25.
- **New things a mod can use:** the camera, sound, the controllers, light, fog and wind, effects, the abilities of career mode, and what a fighter is doing right now.
- **Your own moves:** special moves with inputs like `236P`, attacks with their own damage and hit frames, and combos.
- **Big heads, small bodies and big hands** work from a mod, with the numbers from the developers' own switches.
- Text can be written with the game's own letters.
- Three things from the design were not there yet that day: firing something, lightning, and adding a light. They came on December 25.

### Hats
- A mod can put any model on a fighter: a hat, a sword, wings. It comes straight out of Blender as an `.obj`.
- It can be moved, turned and sized, and it stays on through kicks, throws and falls.
- The first hats were exploded shapes, then a small green thing on the floor. The game has two kinds of models, and we had mixed them.

### Sidekicks
- Any fighter can have a second one at their side, like Ryoho has Mana. It fights on its own or copies what you press.
- There is only room for one in a fight. With four fighters the game ran out of memory and loaded forever, so the framework now checks that first.

### An AI can play the game
- The mod **Game MCP** lets an AI see the picture, press buttons and stop the game frame by frame. We test our mods with it now.

### Cleaning up
- We checked every page of the documentation. The pages about the game's insides have their own table now.

### A software renderer that is fast
- We added PCSX2's software renderer. It draws on the processor with four threads and held 60 in our test fight, where the first one we had made about 10.

## December 25: speed, characters and the picture

### Fast next to other programs
- With Roblox open the game fell to about 46 fps. We made the code for reading and writing memory much smaller: **78 instead of 46**, and the program shrank from 96 to 62 MB.
- Telling Windows that the game is more important made no difference, so we left that alone.
- Building everything takes 18 minutes instead of about an hour, because it compiles many files at once now.

### Characters of your own
- A mod can add a character with its own ID, files, name, health, moves and even a partner. It can borrow anything from the game's own fighters.
- Characters with a different skeleton are not possible yet, because all fighters share the same 34 bones.
- To see what the game can take, we tried a very detailed model that we had bought. It worked, but two of them were slow. Copying big textures once instead of four times brought that fight from 55 to 68 fps.
- That model is only for ourselves and is not shared.

### More memory and a free camera
- The game can have **up to 256 MB** instead of the PS2's 32. That gives room for big models and partners, but it doesn't make the game faster.
- **Freecam:** fly around in a fight.

### The modding API is complete
- Firing something, lightning and adding a light work now, so nothing from the design is missing.
- A mod can start any fight without going through the menus, change the game's options, and read and write everything on the memory card.
- ATTACK LEVEL in the options turned out to be health, not damage: 125 at level 1, and 80 at level 8.
- We made an attack that hits five times, in three different ways.
- In Blender, the walls and the floor of a stage are boxes now that can be moved and saved. The stage's scenery can be saved too.

### The picture
- **Resolution** up to 8 times, **widescreen**, and **anti-aliasing** with FXAA, SMAA, SSAA or FSR 1. All of it can be switched while playing.
- First we made a folder where people could add their own anti-aliasing. Then we changed our mind and built it in.
- **Unlock FPS** came and went on the same day. The game's drawing and its logic belong together, so it could only make things slower. **Unlock VPS** stayed: it changes how fast the game runs.
- MSAA is not possible with these renderers.

### Settings
- Each player's controls can be switched off, keyboard and controller. Player 2 starts switched off.
- The mods folder can be somewhere else, and the game makes it when it is missing.

### One program
- All the DLLs are inside the program now. Before, 18 of them lay next to it.

### On GitHub
- We checked that nothing of the game is in the shared folder and ran the installer from start to finish on our PC. It took 24 minutes.
- **Our first upload was at ~23:50.** The license is GPL-3.0, because PS2Recomp and PCSX2 have it too.

## December 26: the window and the installer

### Window and settings
- The window opens where it was closed, and its size can be typed in. **F11** switches to windowed fullscreen.
- There is a button that sets everything back, and PCSX2's software renderer is the one the game starts with.

### The crash
- At about 00:25, while we tried real fullscreen with Direct3D 12, **the whole PC crashed and restarted.** We never found out why for sure. We had also ended the game by force many times before that.
- Real fullscreen is gone for good. Windowed fullscreen looks the same.

### An easier installer
- If the C++ compiler is missing, `Install.cmd` offers to download it from Microsoft.
- It finds an `.iso` that lies next to it, so there is no file to pick.
- It still set new installs to Vulkan after we had changed the default. We found that by accident and fixed it.
- The readme has a guide for building everything by hand, folded away behind an arrow, and a clear warning that a mod with a `.dll` can do anything on your PC.
- **Two more example mods:** the old fighter select and writing with the game's letters.
- It downloads only the parts of the compiler that are needed, and it compiles as many files at once as the PC's memory can take.
- **It works on a clean Windows 11.** We tried it in a virtual machine with 8 GB: compiler, disc and game took 82 minutes, and the game ran.

### From PS2Recomp
- We took over one fix from ran-j's PS2Recomp, for memory that has to be aligned to 16 bytes. We saw no problems with it.

### What we learned, for later
- We wrote down what we learned as three skills for Claude: getting a PS2 game to run, modding one, and Bloody Roar 4. They stay on our PC.

## December 27: updates, smoother pictures and the same fight twice

### Updating
- **`Update.cmd`** gets the newest version from GitHub and builds only what changed. It is one file that can be dropped into any older folder. An update took 1 minute instead of 23 for a whole install.

### Pictures and buttons
- The window used to redraw on its own clock, so every finished picture waited about 8 ms. Now it shows as soon as it is ready, **about 0.1 ms**, and the controls are read every 2 ms.
- **VSync** can be switched on against screen tearing. Only the window waits for the screen: with the game at 120, a 75 Hz screen showed 75 pictures and the game stayed at 120.

### The black window
- The black window behind the game is gone. It can be opened from the menu, and closing it doesn't close the game anymore.
- The same messages can be saved to a file. That is off at first, so that nothing is written to the disk for no reason.
- Some messages ran together because they had no line break at the end. That was an old mistake.

### Speed
- Unpacking the 3D data is about 7% faster in the test fight: **156 instead of 146 fps** without a speed limit.
- We also tried copying the drawing lists in one go and making the jumps between the game's functions cheaper. That gained nothing, so we took it out again.

### The same fight twice
- We wondered if fights between two computer opponents could be repeated. They can: each one takes the start of its random numbers from the game's own random function, once per match.
- The **Unrandomizer** sets that start. The same fight ran six times, and every frame was the same. It also makes speed tests much fairer.

## Our mods

| Mod | What it does |
|---|---|
| Shadow Xion | Extra slot with its own pictures, name, two costumes, 80 health and 130 beast |
| Blue Nagi | Extra costume for Nagi |
| Secret fighters | Lock or unlock the five secret fighters |
| Pause extras | EXTRAS in the pause menu: hide HUD, refill health |
| HUD layout | Move, resize or hide HUD pieces |
| Match info | Shows and logs the fight's values |
| Screen info | Shows which screen you are on |
| Session recorder | Saves a log and your button presses for each session |
| Team battle | Starts the hidden team mode, raw |
| Developer menus | Opens the makers' test menus, raw |
| Developer menus fixed | The same menus, with viewers that load characters and stages |
| QoL mod | Skips the logo and intro, back to the main menu from character select, MAIN MENU in the pause menu |
| Weak walls | Breakable walls break at the first strong hit, or at the health you pick |
| Red sea | Extra stage: a copy of stage 6 with a red sea |
| NoBandage | Made by hand in Blender: removes the bandages from Nagi's outfit |
| Template mod | Empty mod to copy, for models, textures and moves |
| Top hat | Puts a hat on both fighters |
| Sidekick | Gives player 1 a second fighter |
| Game MCP | Lets an AI see and play the game |
| Freecam | Fly the camera around in a fight |
| More memory | Gives the game up to 256 MB |
| Own character | Kai, a character with an own slot, costume, name and moves |
| Five hits | An attack that hits five times, made in three ways |
| Old fighter select | Opens the plain fighter select the makers left behind, raw |
| Game font | Writes with the game's own letters |
| Unrandomizer | Repeats a fight between two computer opponents exactly |
| Easy mod | The first example to look at, in the new style |
| Hello mod | Small example for mod makers |

## Still open
- **One 14 second freeze** on Direct3D 12, seen once while measuring speed.
- **Black flashes on Vulkan:** a likely cause was fixed and we saw none afterwards, but it was never proven.
- **Player's 95 health** in training: probably the same as in versus, but we haven't checked it.
- **The software renderer in windowed fullscreen** showed 26 to 31 fps right after switching. It may only have been the switch.
- **Shadow Xion** in survival, career and a full arcade run: assumed to work, not tested.

- **The stages' scripts (unfinished):** what is missing to make the text right:
  - What the last commands without a name do, and fields like `stage.x38`
  - What the messages mean, such as 1 and 2 to everyone, and 26 and 27 to the fight
  - What each switch in the flags does, of the stage, the lights and the boxes
  - How the camera path of the fall is stored
  - New lines, so that a stage can get more walls or a third part

## Later
- Characters with their own skeleton
- Replay mode
- Career ability and character slot screens, rankings and statistics
- Player 2 in the session recorder

## Left out on purpose
- Memory card yes/no boxes and the CONTROLLER SETTINGS menu
- A separate model converter. The Blender plugin does that now
- Mods in Lua
- Real fullscreen
- Unlock FPS, and a folder for people's own anti-aliasing
- A Linux version
- New movesets
- The "stuck and looping" bug, its cause was never found
