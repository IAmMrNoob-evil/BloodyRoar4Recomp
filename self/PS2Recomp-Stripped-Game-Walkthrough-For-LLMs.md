# PS2Recomp Stripped Game Walkthrough

For PS2 games without useful symbols, where everything is called `sub_0010B1A0` or `entry_00123456`.

**The goal:** turn the program of a PS2 game into a PC program that plays like on the console.

PS2Recomp translates the game's machine code into C++. Its runtime plays the role of the rest of the console. Your job is to connect one game to that runtime. It is one loop:

1. Run the game.
2. Read the log and take the **first** problem.
3. Find its cause and fix it.
4. Run again.

Checked against PS2Recomp commit `a25c97a` (11 December 2026). If the code in front of you says something else, believe the code.

---

## 1. Rules

**Do not write PS2 facts from memory.** Register orders, system calls and hardware behavior are easy to remember wrong. Take them from here, in this order:

1. this guide
2. PS2Recomp's own code: how do similar handlers read their arguments, and what do they return?
3. the game: what does the caller pass, and what does it do with the result?
4. a document the user gave you

No answer in any of them? Do not write the code. Ask the user (section 9).

**Change your own files, and little else.**

| File | Rule |
| --- | --- |
| the game's TOML | change it |
| your override files (section 8) | change them |
| generated code | never by hand. Change the TOML and translate again |
| `ps2xRuntime/src/lib/Kernel/Syscalls/` | only to add a missing system call (section 6). Tell the user |
| `ps2xRuntime/CMakeLists.txt` | only the one line in section 8. Never to get past a build error |
| everything else in PS2Recomp | only after the user says yes to that exact change |

**Work on what you see.** Do not look for bugs that did not show up.

**Be honest.** "It builds" is not "it works". You cannot see or hear the game, so ask the user to look. Tell the user before you start the game.

---

## 2. The Order

| Step | Do this | Done when |
| --- | --- | --- |
| 1 | build the tools (section 3) | the three programs exist |
| 2 | translate the game (section 4) | `register_functions.cpp` is filled |
| 3 | get the first picture (sections 5 to 7) | a logo or first screen shows |
| 4 | reach the menu | you can move through it |
| 5 | play | one whole round works, looks and sounds right |
| 6 | check the speed (section 11) | you know if it is full speed |

You need:

* the files of the game disc, from the user's own copy. Never download or share them, and do not share the generated code.
* CMake and a C++20 compiler

---

## 3. Build the Tools

Find out first which system, shell and build system you are on. In an existing build, `CMAKE_GENERATOR` in `out/build/CMakeCache.txt` names the build system.

| | Visual Studio, Xcode | Ninja, Makefiles |
| --- | --- | --- |
| Configure | `cmake -S . -B out/build` | `cmake -S . -B out/build -DCMAKE_BUILD_TYPE=Debug` |
| Programs are in | `out/build/<part>/Debug/` | `out/build/<part>/` |

Then, on every system:

```sh
cmake --build out/build --config Debug --target ps2_analyzer ps2_recomp ps2EntryRunner
```

The programs are `ps2_analyzer` (part `ps2xAnalyzer`), `ps2_recomp` (part `ps2xRecomp`) and `ps2EntryRunner` (part `ps2xRuntime`), with `.exe` on Windows. Below they are written as `<ps2_analyzer>` and so on. Put in the real path. `/` works in paths on every system.

If a command fails:

* Read the first error, not the last line.
* Compare with `.github/workflows/build.yml`. It has the working commands for Linux and Windows (as Release), and the packages Linux needs. macOS is not tested there.
* Do not invent options, and do not edit `CMakeLists.txt` to get past an error. Show the user the error.

Work with Debug. It runs very slowly, so slow does not mean stuck. For playing and for checking the speed, build Release: write `Release` instead of `Debug` in these commands and paths.

---

## 4. Translate and Run

Run everything from the PS2Recomp folder.

**Once:** copy all files of the disc into `game/` and keep the subfolders. The program (ELF) is the file named in `SYSTEM.CNF`, such as `SLUS_XXX.XX`. Do not rename it.

**Translate:**

```sh
<ps2_analyzer> game/SLUS_XXX.XX game/config.toml
<ps2_recomp> game/config.toml
```

The second command must say `Recompilation completed successfully`. Its warnings about `unresolved JR/JALR` are normal.

**Copy** the new code into the runtime. These commands skip files that did not change, so the next build stays short:

```sh
cmake -E copy_directory_if_different game/output ps2xRuntime/src/runner
cmake -E copy_if_different game/output/ps2_recompiled_functions.h game/output/ps2_recompiled_stubs.h ps2xRuntime/include
```

An older CMake may not know the first one. Then copy only the changed `.cpp` files yourself.

After a second translation, `src/runner/` can hold old generated files that are no longer in `game/output/`. Remove those, but keep your own files.

**Build and run:**

```sh
cmake --build out/build --config Debug --target ps2EntryRunner
<ps2EntryRunner> game/SLUS_XXX.XX > game.log 2>&1
```

Everything the game prints is now in `game.log`. In PowerShell, put the second line into `cmd /c "..."` and write its paths with `\`.

The game runs until its window is closed. Start it in the background, give it a minute or more, and close only a game you started yourself.

**After a change in the TOML:** run all of it again from `<ps2_recomp>` on.

### Optional: Ghidra

Skip this if you do not have Ghidra. If you do, it helps at the start, because it finds more functions.

1. Open the ELF in Ghidra and run `ps2xRecomp/tools/ghidra/ExportPS2Functions.java`.
2. Set `ghidra_output` in the TOML to the CSV it writes. The file must start with `Name,Start,End,Size`.
3. `<ps2_recomp>` must then say `Loaded N functions from Ghidra map`.

---

## 5. Tell the Tool What Is What

The runtime finds functions by **address**, not by name. Addresses belong to one version of one game. Never copy them from another one.

Add these to the lists that are already in the TOML:

```toml
stubs = [
  "sceCdRead@0x00123456",   # this function is sceCdRead: use the runtime's version
  "ret0@0x001D9410",        # for testing: only return 0
]
entry_points = [
  "ptr_123450@0x00123450",  # a function of the game the tool missed
]
```

* All handler names are in `ps2xRuntime/include/ps2_call_list.h`.
* `ret0`, `ret1` and `reta0` return 0, 1 or the first argument. Use them to test, and write down every one you leave in.
* **Replace a library completely or not at all.** If one function of it is left out, it often waits forever for something the others no longer do. The forgotten ones are usually small and lie right next to the others.

**Missing functions:** functions that are only used through pointers (tables, callbacks, thread starts) are easy to miss. Each one shows up in the log as `missing-target` when the game needs it. Add it to `entry_points`.

To find many at once, search the data in the ELF for addresses. An address that points into the game's code, right behind the end of another function (`jr $ra`), and that is not in `register_functions.cpp`, is nearly always a missing function.

---

## 6. Read the Log

Search the **whole** log. The cause is often far above the end.

| In the log | Means | Do this |
| --- | --- | --- |
| `missing-target ... target=0x...` | the function at `target` was not translated. That thread stops, the rest goes on | add it to `entry_points` |
| `Unimplemented PS2 stub called. name=...` | the runtime has no working version | look what the caller does with the result, then test `ret0`, `ret1`, `reta0` |
| `[Syscall TODO]` | unknown system call. `v1` is its number | add it, see below |
| `sceCdSearchFile failed` | the game wants a file that is not there | check that it is in `game/` |
| `thread N reached pc=0` | that thread ended. Normal for some threads, a crash for thread 1 | look at what ran just before |
| `[terminate]` | the program crashed | read the message behind it |

If one test value clearly brings the game further, you learned what the caller expects. That is a hint, not the final fix.

### Add a missing system call

1. Find out what it has to do, from a source in section 1. If you find none, ask the user.
2. Write it in `ps2xRuntime/src/lib/Kernel/Syscalls/`, next to a similar one and in the same form (`.cpp` and `.h`).
3. Add its number to the `switch` in `Dispatcher.cpp` in the same folder.
4. The return value matters most. Many games only need the expected success or failure at first.

This changes the tool for every game, so tell the user which files you changed.

---

## 7. When It Hangs

First make sure that it is a hang. Many games wait for a button at the memory card or title screen:

* arrows: directions, Enter: START, Tab: SELECT
* X: CROSS, C: CIRCLE, Z: SQUARE, V: TRIANGLE, Q and E: L1 and R1
* Esc closes the window

Then see where it is. Press F1 in the game and open **Threads**. If you cannot see the window, ask the user for a screenshot of it.

| Threads shows | Means | Look for |
| --- | --- | --- |
| a thread on `RUN`, always with the same `PC` | it waits in a loop | what the loop checks, and who should change that value |
| all threads on `WAIT` | everybody waits for a signal | the last file read, sound call or movie before it |
| a thread on `DORMANT`, or it is gone | it ended | `missing-target` or `reached pc=0` in the log |

The column `Wait` says what for: `SLEEP` is a wakeup, `SEMA` a semaphore, `EVENT` an event flag, `VSYNC` the next picture, `MPEG` a movie.

The same list is in `runtime.eeScheduler().snapshot().threads`, so your override file (section 8) can also print it into the log.

Find out what it waits for and make that happen. Skipping the wait only moves the problem.

---

## 8. Replace a Function

Put your own file into `ps2xRuntime/src/runner/`, for example `zz_my_game.cpp`. No CMake change is needed. Keep a copy in `game/`.

The other way is to put it into `ps2xRuntime/src/lib/` and add this line at the end of `ps2xRuntime/CMakeLists.txt`:

```cmake
target_sources(ps2EntryRunner PRIVATE src/lib/zz_my_game.cpp)
```

Do not add it to the `ps2_runtime` library. It would build without an error and never run. In both cases the log must say `[game_overrides] applying` with your name.

```cpp
#include "game_overrides.h"
#include "ps2_runtime.h"
#include "ps2_stubs.h"
#include "ps2_syscalls.h"

namespace
{
    void applyMyGameOverrides(PS2Runtime &runtime)
    {
        runtime.registerFunction(0x00123456u,
            [](uint8_t *rdram, R5900Context *ctx, PS2Runtime *rt)
            {
                ctx->pc = getRegU32(ctx, 31); // return address: always first
                ps2_stubs::sceCdRead(rdram, ctx, rt);
            });
    }
}

// Name, file name of the ELF, entry point (0 = any), CRC32 (0 = any)
PS2_REGISTER_GAME_OVERRIDE("my-game-us", "SLUS_XXX.XX", 0u, 0u, applyMyGameOverrides);
```

**Always set `ctx->pc` first, then call the handler.** Otherwise the game can hang now and then. For the same reason do not use `bindAddressHandler` for anything but `ret0`, `ret1` and `reta0`.

### Find out what a function does

* The generated code shows the original instruction above every line.
* Look at who calls it, what they pass, and what they do with the result.
* Look at text it uses. Games often still contain debug messages.
* Look at its neighbours. Functions of one library lie together.

### Registers

| What | Register | In a handler |
| --- | --- | --- |
| arguments 1 to 4 | `$a0-$a3` | `getRegU32(ctx, 4)` to `7` |
| arguments 5 to 8 | `$t0-$t3` | `getRegU32(ctx, 8)` to `11` |
| result | `$v0` | `setReturnS32(ctx, value)` |
| return address | `$ra` | `getRegU32(ctx, 31)` |

This is for the game's own code. The sound modules (`.IRX`) run on another processor with other rules.

---

## 9. Where Does a Fix Go?

Take the first one that works:

1. **TOML**: the runtime already has the function, or it was only missing.
2. **Your override file**: one function of the game needs a replacement.
3. **A new system call**: only if one is missing (section 6).
4. **A report to the user**: everything else inside PS2Recomp (translation, threads, sound, drawing, speed). Do not change it yourself.

```text
SEEN      what happens, and when
EVIDENCE  log lines, addresses, who calls it
CAUSE     what is wrong, and how you know it (file and line, or address)
UNKNOWN   what you could not find out
IDEA      the smallest change that could solve it
```

If you do not know the cause, say so and leave `IDEA` empty.

---

## 10. What You See and What It Usually Means

| You see | Usual cause | Do this |
| --- | --- | --- |
| black screen after it worked for a while | a missing function | section 6 |
| loading never ends | a missing file, or a sound module that did not start | section 6, then report |
| a movie never ends | the movie library is only half replaced | bind all of its functions |
| noise in a movie or in the sound | sound data gets lost | report |
| saves are empty or broken | memory card handling | report which screen and which slot |
| huge or stretched 3D shapes | a wrong number, often one wrongly translated instruction | report. Do this before speed, it also makes the game slow |
| right shapes, wrong textures | textures and drawing are out of step | report |
| freezes only sometimes | timing | check the rule in section 8, run it ten times, report how often |
| a European (PAL) game runs too fast | the tool always runs at 60 Hz | tell the user |

---

## 11. Speed

Look at this last, and only with a Release build.

* Set the environment variable `PS2X_PERF_LOG=1` before you start the game. `guest_vps` in the log is then the game's speed. 60 is full speed, also for games that only draw 30 pictures per second.
* Measure the same scene each time, and the busiest one.
* `-DPS2X_ENABLE_AGRESSIVE_LOGS=OFF` in the configure command switches off the most detailed logging. The option is really spelled like this.
* Everything else is work inside PS2Recomp. Report what you measured.

---

## 12. Common Mistakes

* Forgetting to replace the placeholder `register_functions.cpp`.
* Thinking that names matter more than addresses.
* Copying addresses from a different version of the game.
* Calling a handler in an override without setting `ctx->pc` first.
* Leaving too many `ret0` / `ret1` in the final build, and then searching for random late failures.

---

## 13. Useful Commands

`rg` is a search program. If it is not installed, use `grep -rnE` with the same text, or your own search tool.

Who calls an address (write the letters in the address in capitals):

```sh
rg -n "dispatchGuestBranch\(rdram, ctx, 0x12ABC0u" ps2xRuntime/src/runner
```

Everything about an address:

```sh
rg -n -i "0x0*123456|sub_00123456|entry_0*123456" ps2xRuntime/src/runner
```

Where a handler is:

```sh
rg -n "sceCdRead|SifLoadModule|ret0|ret1|reta0" ps2xRuntime/include/ps2_call_list.h ps2xRuntime/src/lib
```

---

## 14. Before You Say "It Is Stuck"

1. It is not only slow. Debug builds are, so check if `PC` in the F1 window still changes.
2. `register_functions.cpp` is the generated one.
3. The log has no `missing-target`.
4. The whole log was searched for the lines in section 6.
5. The game is not just waiting for a button.
6. Every replaced library is replaced completely.
7. Every override sets `ctx->pc` first.
8. All test values (`ret0`, `ret1`, `reta0`) are written down.

All eight true? Then write the report from section 9.
