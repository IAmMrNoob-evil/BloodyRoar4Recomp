# Bloody Roar 4 on PC

Bloody Roar 4 (PS2, US version) as a normal Windows program, with support for mods.

The game's code is translated from PS2 code to PC code instead of being emulated. That is done with
[PS2Recomp](https://github.com/ran-j/PS2Recomp), and the picture is drawn by the graphics code of
[PCSX2](https://github.com/PCSX2/pcsx2).

**This recomp was made with AI.** The changes to PS2Recomp, the mod support, the mods, the installer and the documentation
were written with Claude, an AI by Anthropic, with a person deciding what to make and testing it in the game.

> **Tested on one PC so far.** The installer ran from start to finish there, and the game started and played. If it does not
> work on yours, please say so.

**You need your own copy of the game.** Nothing of it is in here: no game files, and no code made from them either.
The installer makes the game on your PC, from your disc.

## What you need

> **`Install.cmd` can do all of this for you.** Put your `.iso` of the game next to it and run it: it checks what is missing and asks
> whether to download and install it. If you say no, it shows you where the steps are to do it by hand. The guide below has them all,
> also how to build the game without `Install.cmd`:

<details>
<summary><b>Installation guide</b></summary>

- Windows 10 or 11, 64-bit, and a graphics card with Vulkan or Direct3D 11/12.
- Your own copy of Bloody Roar 4, **US version (SLUS-20795)**, as an `.iso`. Other versions do not work, because the
  translation and the mods are made for this exact one. The installer checks it.
- About 3 GB of free space, and room for the compiler.
- Microsoft's **C++ compiler** and **CMake**. **You can ignore this one:** `Install.cmd` checks if you have them, and if not,
  it asks whether to download and install them for you. They are free, and the download is several GB. If you say no, you
  need to install them yourself, see below.
- **Git**, only if you want to [update](#updating) with `Update.cmd` later. Installing and playing work without it.

### Getting the compiler

**The easy way: let `Install.cmd` do it.** When the compiler is missing, it asks whether to download it. Type `Y`, allow it when
Windows asks for permission, and wait for Microsoft's installer. Then it goes on by itself. This installs Microsoft's Build Tools
with only the parts that are needed: the compiler, the Windows SDK and CMake. By saying yes you accept [Microsoft's license terms](https://visualstudio.microsoft.com/license-terms/). If it says that
Windows has to restart, restart the PC and run `Install.cmd` again.

**To do it yourself**, pick **one** of these two. Both work the same for this; restart the PC afterwards.

**A. Visual Studio**, if you have it already or want the full program for writing code:

1. No Visual Studio yet? Get the free **Community** version from
   [visualstudio.microsoft.com](https://visualstudio.microsoft.com/downloads/) and start it.
   Have it already? Open **Visual Studio Installer** from the Start menu and click **Modify** next to it.
2. On the **Workloads** page, tick **Desktop development with C++**.
3. In the list on the right, check that these are ticked:
   - **MSVC ... C++ x64/x86 build tools** (the compiler)
   - **Windows 11 SDK** (any version)
   - **C++ CMake tools for Windows**
4. Click **Install** or **Modify**, and wait until it is done.

**B. Build Tools**, if you only want to make the game. It is smaller and has no code editor. The quick way: open a terminal
(right-click the Start button, then Terminal) and run this. It picks everything needed by itself:

    winget install -e --id Microsoft.VisualStudio.BuildTools --override "--passive --wait --add Microsoft.VisualStudio.Workload.VCTools --add Microsoft.VisualStudio.Component.VC.Tools.x86.x64 --add Microsoft.VisualStudio.Component.Windows11SDK.26100 --add Microsoft.VisualStudio.Component.VC.CMake.Project"

Or by hand:

1. [Download the Build Tools](https://aka.ms/vs/stable/vs_buildtools.exe) and start it.
2. Tick **Desktop development with C++**.
3. On the right, check the same three things as in step 3 above.
4. Click **Install**, and wait until it is done.

If you have the Build Tools already, the `winget` command may not add what is missing. Open **Visual Studio Installer** and click
**Modify** instead.

It has to be version 2022 or newer. Tested with Visual Studio Community 2026, and with the Build Tools that `Install.cmd`
downloads, on a clean Windows 11 in a virtual machine. Visual Studio 2022 should work too, but nobody tried it yet.

Everything else is in this download.

### Building it by hand

`Install.cmd` does all of these steps by itself. This is for doing them yourself, or for seeing what it does. Get this folder first
and put it in a place like `C:\BR4` (step 1 under [Installing](#installing)).

**1. Open the right terminal.** In the Start menu, search for **Developer PowerShell for VS** and open it. It comes with the compiler,
and it knows where CMake is. Go to this folder and check that CMake answers; it has to be 3.21 or newer:

    cd C:\BR4
    cmake --version

Then run these lines, which let it compile many files at the same time. Without them the build takes hours. Use one file for every
2 GB of memory you have, but not more than your processor has threads. This is for 8:

    $env:UseMultiToolTask = "true"
    $env:EnforceProcessCountAcrossBuilds = "true"
    $env:MSBUILDDISABLENODEREUSE = "1"
    $env:CL_MPCount = "8"

They only count for this window, so do all the steps in it. If you use another number, change it in steps 4 and 8 too.

**2. Copy the game's files.** Double-click your `.iso` to open it as a drive. Make a folder `game` in here and copy everything from that
drive into it, so that there is a `game\SLUS_207.95`. The first line makes the copies writable, the second checks that it is the
right version:

    attrib -r game\* /s
    (Get-FileHash game\SLUS_207.95).Hash -eq "6D998E509AA036D8A6B20DC8EDF7A32F499103E45EDDD52626400A6FD155C2CD"

It has to say `True`. If it says `False`, stop here: the rest does not work with another version.

**3. Set up the project with CMake.** This finds the compiler and writes the project files to `PS2Recomp\out\build`. Warnings are
fine, as long as it ends with `Build files have been written to`:

    mkdir PS2Recomp\ps2xRuntime\src\runner -Force
    cmake -S PS2Recomp -B PS2Recomp\out\build -A x64 -DPS2X_BUILD_STUDIO=OFF -DPS2X_BUILD_TEST=OFF -DPS2X_BUILD_ANALYZER=OFF

**4. Build the recompiler**, the program that translates PS2 code:

    cmake --build PS2Recomp\out\build --config Release --target ps2_recomp --parallel 8

**5. Translate the game to C++.** It runs in a folder of its own, `recomp\work`:

    mkdir recomp\work\output -Force
    copy recomp\config.toml, recomp\map.csv, game\SLUS_207.95 recomp\work
    cd recomp\work
    ..\..\PS2Recomp\out\build\ps2xRecomp\Release\ps2_recomp.exe config.toml
    cd ..\..

**6. Put the translated code into the project:**

    copy recomp\work\output\*.cpp, recomp\zz_bloody_roar4_overrides.cpp PS2Recomp\ps2xRuntime\src\runner
    copy recomp\work\output\*.h PS2Recomp\ps2xRuntime\include

**7. Run CMake again**, so that it sees the about 4,860 new files:

    cmake -S PS2Recomp -B PS2Recomp\out\build

**8. Build the game.** This is the long part:

    cmake --build PS2Recomp\out\build --config Release --target ps2EntryRunner --parallel 8

**9. Switch the mods off.** Without this, all of them are on at the first start. Only do it the first time, because it resets your choice:

    dir mods -Directory | % { "$($_.Name)=0" } | Set-Content mods\mods.ini

**10. Start it** with `Play.cmd`. The game is `PS2Recomp\out\build\ps2xRuntime\Release\ps2EntryRunner.exe`. Turn mods on or off in
**F2 > Mods**.

If a step shows an error, fix that first and run the same step again. After changing the code in `PS2Recomp`, only steps 1 and 8 are needed;
after adding new files, steps 1, 7 and 8.

</details>

## Installing

1. **Get this folder.** On GitHub, click **Code > Download ZIP**, then unpack it. Put it somewhere with a short path and no
   special letters, such as `C:\BR4`. The installer stops if the path is longer than 90 characters.
2. **Put your `.iso` into this folder**, next to `Install.cmd`. It is found by itself there, whatever its name is.
3. **Double-click `Install.cmd`**. If there is no `.iso` in the folder, or more than one, a window opens where you choose it.
   You can also drop an `.iso` from anywhere onto `Install.cmd`. If Windows shows a blue warning, that is because the file comes from the internet: **More info > Run anyway**.
4. **Wait.** It took 24 minutes on a laptop processor with 16 threads (Ryzen 7 5700U) and 32 GB of memory that had the compiler already, and
   82 minutes in a virtual machine with 8 processors and 8 GB, with downloading the compiler. Slower PCs, or ones with less memory,
   need longer. The PC is busy during that time. Only downloading the compiler needs the internet.
5. **When it says "Ready"**, start the game with **`Play.cmd`**. The `.iso` is not needed anymore.

### What Install.cmd does

You don't have to do any of this yourself. The window shows which step it is at:

| It says | What happens |
|---|---|
| `Programs needed` | Looks for the C++ compiler and CMake, which comes with it. If one is missing, it asks whether to download it from Microsoft |
| `Your copy of the game` | Checks that it is the right version, then copies the disc's files into `game`. Your `.iso` is not changed |
| `Recompiler` | Builds PS2Recomp, the program that translates PS2 code |
| `Translating the game to C++` | Turns the game's program into about 4,860 files of C++ code, on your PC, from your copy |
| `Building the game (the long part)` | Compiles those files, the graphics code and the mod support into one program. It counts the files it has done |
| `Ready` | Done. The mods are there, switched off |

The game is then `PS2Recomp\out\build\ps2xRuntime\Release\ps2EntryRunner.exe`. Start it with `Play.cmd`, which tells it where the
game's files and the mods are. **Don't share the finished program or the `game` folder**: they have the game's own code and files in them.

### If something goes wrong

After fixing the cause, run `Install.cmd` again. It skips what is done already; with nothing left to do it takes about a minute.

| It says | Do this |
|---|---|
| `The game cannot be made without it` | You said no to the download. Run it again and say yes, or [install the compiler yourself](#getting-the-compiler) |
| `Please install these first` | Install what it lists, restart the PC, run it again |
| `Windows has to restart first` | Restart the PC, run it again |
| `the download did not work` | Check the internet connection and run it again, or [install the compiler yourself](#getting-the-compiler) |
| `Microsoft's installer did not finish` | Check the free space on drive C, restart the PC, run it again |
| `this is not the US version` or `is not the original one` | You need an unchanged US disc, SLUS-20795 |
| `Windows could not open this .iso` | Unpack it with 7-Zip and give the folder instead, see below |
| `please give an .iso` | A `.bin` with a `.cue` has to be turned into an `.iso` first |
| `the path of this folder is too long` or `special letters` | Move the folder to a place like `C:\BR4` |
| `the game is running` | Close the game first |
| `... did not work` | The file in `logs` that it names has the details |

To give it a folder, open a terminal in this one (right-click an empty spot, then **Open in Terminal**) and type:

    .\Install.cmd "C:\the folder with SLUS_207.95 in it"

If the PC gets too slow or runs out of memory while it builds, let it compile fewer files at once, 4 for example:

    powershell -ExecutionPolicy Bypass -File tools\install.ps1 -Jobs 4

### Updating

**Double-click `Update.cmd`.** It gets the newest version from GitHub, changes only the files that are different and builds only what
they are used in, so a small update takes minutes instead of a whole install. When an update changes files that all of the game's
code uses, it takes about as long as the first time; the window says so.

- **You need Git for this**, and only for this. It is free: [get it here](https://git-scm.com/download/win) and install it with its
  normal settings.
- It works for a folder from a ZIP too. The first time, it connects the folder to GitHub.
- Your saves, settings, own mods and the game's files stay. If you changed one of our files and the update changes it too, nothing is
  updated, and it says which file it is.
- **No `Update.cmd` in your folder?** Then your version is older than it. Open [`Update.cmd`](Update.cmd) on GitHub, click **Download
  raw file**, put it next to `Install.cmd` and double-click it. It finds out by itself which version you have.

**To remove it**, delete the folder. Your saves are in `game\mc0`, so copy those first if you want to keep them.

## Playing

| PS2 | Keyboard |
|---|---|
| D-pad | arrow keys or WASD |
| Cross, circle, square, triangle | X, C, Z, V |
| L1, R1, L2, R2 | Q, E, left Shift, right Shift |
| Start, select | Enter, Tab |

Controllers work as well. **F2** opens the settings: buttons for both players, the renderer (Vulkan, Direct3D 11,
Direct3D 12, or Software, which draws on the processor) and the mods. **F1** opens a debugger that shows what the game does inside.

**Player 2 starts switched off.** Turn them on in **F2 > Controls** with `Player 2 controls on`. Each player has such a switch;
when it is off, neither their keys nor their controller do anything in the game.

**Is it slow?** The game starts with the Software renderer. Choose Vulkan or Direct3D in **F2 > Settings** to draw on the
graphics card.

**F2 > Settings** also has:

- **Unlock VPS**: how fast the game runs. 60 is normal; type a number or use the slider (50% to 200%). The sound follows.
- **Resolution**: draws the game up to 8 times as wide and high. For Vulkan and Direct3D. Built-in graphics manage about 2x to 4x.
- **Widescreen (16:9)**: shows more on the left and right. Health bars and menus get wider too.
- **Anti-aliasing**: Smooth edges, FXAA, SMAA, SSAA (2x, 4x or 8x) or FSR 1 with a quality slider. Off by default.
- **Window**: windowed or windowed fullscreen; **F11** switches. Fullscreen is a window without a border, so Alt+Tab works as usual.
- **Window width and height**: type a size and press Enter.
- **VSync**: stops screen tearing. Off by default, because pictures show a little later with it. Smoothest with the screen at 60 Hz.
- **Only take input while the window is focused**: on by default.
- **Show message window**: a second window with what the game reports, for finding problems. Off by default.
- **Save messages to a file**: writes the same text to `PS2Recomp\out\build\ps2xRuntime\Release\ps2x_messages.txt`, a new one
  at every start. Off by default. At 20 MB it starts over and keeps one older file.
- **Reset to default**: puts everything on that page back, the renderer too.

The window opens where you closed it, with the same size, also when it was maximized or fullscreen. If that screen is gone,
it opens in the middle of the one you have.

Saves are in `game\mc0`.

## Mods

> [!CAUTION]
> **Only use mods from people you trust.** A mod with a `.dll` is a real program: it can do **anything** on your PC that you can,
> such as read, change or delete your files. The game does not check mods and cannot stop them.

These are in the `mods` folder, ready to use. They start switched off: turn them on in **F2 > Mods**, then start the game
again.

| Mod | What it does |
|---|---|
| QoL mod | Skips the Hudson logo and the intro, goes back to the main menu instead of the start screen when you leave character select, and adds MAIN MENU to the pause menu. Each has its own switch in the mod's settings |
| Secret fighters | Locks or unlocks the five secret fighters. Your save is not changed |
| Developer menus fixed | Adds the makers' hidden test menus to the main menu, with model, stage and effect viewers. Select goes back |
| More memory | Gives the game up to 256 MB instead of the 32 MB of a PS2, for big models, partners and stages. It gives room, not speed. Set how much in its settings; 128 MB if you don't |
| Freecam | Fly the camera around in a fight, with the keyboard, mouse or controller |
| Workshop | For making moves and models: watch any animation or attack slowly or frame by frame, see and change its hit boxes, and copy the result as code. **WORKSHOP** in the main menu opens it, F8 shows and hides its window. See [its page](documentation/moddingapi/workshop.md) |
| Session recorder | Keeps a log, the button presses of both players and a copy of the memory card of the last 10 times you played, in `sessions` on your PC. Helps to find out why something went wrong |

To keep your mods somewhere else, choose a folder with **F2 > Mods > Change the folder...**. It counts from the next start; move
the mods there yourself. If the mods folder is missing when the game starts, the game makes it.

To add another mod, put its folder into `mods` (or the folder you chose) too. Read the warning above first.

### Making one

Everything in the game is an object that a mod can read and change:

```cpp
if (match.players[0].health < 20)
    match.players[0].health = 100;
```

The [modding API documentation](documentation/moddingapi/README.md) explains everything a mod can do, starting with
[your first mod](documentation/moddingapi/first-mod.md).

[`documentation/moddingexamples`](documentation/moddingexamples/README.md) has 29 example mods with their code. Change one, drop its folder
onto `BuildMod.cmd` there, and it is in the game. New characters, costumes and stages, and changed
models, textures, animations and fight moves, need no code at all.

Mods can change menus, the HUD, character select, costumes, stages, fight moves, pictures and health, draw over the game, and hook the game's own
functions. Several mods can change the same thing without overwriting each other.

`tools\br4` has scripts to look into the game's files: `fpk.py` (archives), `txd.py` (textures), `seqdis.py` (menu
scripts) and `select_pictures.py` (the pictures of character select). They need [Python](https://www.python.org/downloads/).

## What is in this folder

| | |
|---|---|
| `Install.cmd`, `Play.cmd`, `Update.cmd` | Make the game, start the game, get the newest version |
| `mods` | The mods, and where to put more |
| `documentation/moddingapi` | How to make mods, one page per object, with code to copy |
| `documentation/moddingexamples` | Example mods with their code |
| `self` | How this project went, hidden things found in the game, and a guide for other PS2 games |
| `PS2Recomp` | PS2Recomp with the changes for this game and the mod support |
| `PS2Recomp\ps2xGSBridge` | Connects it to PCSX2's graphics code |
| `recomp` | The settings for translating the game: addresses and names of functions |
| `third_party` | The parts of PCSX2 and other projects that are used, with their licenses |
| `tools` | The installer and the scripts above |

It is based on PS2Recomp `a25c97a` and PCSX2 `13d12a0`. PS2Recomp's parts for Android and PS Vita, its Studio,
its analyzer and its tests are left out; get them from its own repository if you want them.

### Merged from newer versions of PS2Recomp

PS2Recomp was last checked on December 26, 2026, up to `d21b8ac`. One of its five new changes since `a25c97a` is in here:

| Change | What it does |
|---|---|
| [Reads and writes of 16 bytes](https://github.com/ran-j/PS2Recomp/pull/400) by LeandroSSB | They now start at a multiple of 16, like on a real PS2. We put it into our own faster memory code too |

No problems so far: all tests pass, and a fight between Nagi and Xion on stage 1 has the same speed, picture and sound as before.
Career mode, the story scenes and the other fighters have not been tried with it yet.

The other four are left out. [One](https://github.com/ran-j/PS2Recomp/pull/448) changes the timing of the sound and disc processor, and
the sound works well as it is. The rest ([1](https://github.com/ran-j/PS2Recomp/pull/455),
[2](https://github.com/ran-j/PS2Recomp/pull/461), [3](https://github.com/ran-j/PS2Recomp/pull/489)) are for things this game does not
seem to use.

The installer adds `game`, `logs`, `recomp\work`, `PS2Recomp\out` and `PS2Recomp\ps2xRuntime\src\runner`.

## License and credits

GPL-3.0, like PS2Recomp and PCSX2; see [LICENSE](LICENSE).

- [PS2Recomp](https://github.com/ran-j/PS2Recomp) by ran-j and contributors: the recompiler and the runtime
- [PCSX2](https://github.com/PCSX2/pcsx2) by the PCSX2 team: the graphics code
- [SMAA](https://github.com/iryoku/smaa) by Jorge Jimenez and others, [FSR 1](https://github.com/GPUOpen-Effects/FidelityFX-FSR) by AMD and FXAA by Timothy Lottes: anti-aliasing
- paul_met: the number for widescreen, from [PCSX2's patches](https://github.com/PCSX2/pcsx2_patches)
- raylib, Dear ImGui, SDL, FFmpeg, shaderc and the other libraries in [third_party](third_party/README.md)

Bloody Roar 4 was made by Eighting and published by Hudson Soft and Konami. This project has nothing to do with them.
