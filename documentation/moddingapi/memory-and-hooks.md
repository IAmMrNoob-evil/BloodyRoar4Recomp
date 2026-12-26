# memory and hooks

For things that no object has. **You do not need this page for health, rounds, menus, the HUD, costumes or stages.**

It takes patience: you have to find out where in the game something is. Everything here is only right for the US version of the game.

## memory

```cpp
if (memory.read<int>(0x003FFE64) != 0)
    print("this player has unlocked Long");
```

| Method | |
|---|---|
| `read<type>(address)` | Reads a value: `read<int>`, `read<float>`, `read<uint8_t>` ... 0 if there is no such address |
| `text(address, longest)` | Reads a text. `longest` can be left out, then it is 127 letters |
| `write(address, value)` | Changes it. The type of `value` counts: `write<uint8_t>(address, 1)` changes one byte, `write<int>` four |

The PS2 has 32 MB, from `0x00000000` to `0x01FFFFFF`. `match.address` and `match.players[0].address` are where the game keeps those two.

Changing the game's code there does nothing, because the game runs the translated code. Use a hook.

## hooks

A hook runs your code each time the game runs one of its functions. In C# terms, it is like patching a method with Harmony: `before` is
a prefix, `after` a postfix.

```cpp
static int calls = 0;

void start()
{
    // 0x0029DA20 is the function in which the game waits for the next frame
    hooks.before(0x0029DA20, [] { calls++; });
}
```

| Method | Your code runs |
|---|---|
| `before(address, function)` | before the game's function. It can change what goes in, or skip the function |
| `after(address, function)` | after it. It can change what comes out |

**Use them in `start()`.** `address` is where the function starts. The installer puts every function of the game into a file of its own in
`PS2Recomp\ps2xRuntime\src\runner`, with the address in its name.

### Call

If your function takes a `Call &`, it gets the call it was run for. This skips the game's videos, such as the Hudson logo and the intro. The
function at `0x002191A0` plays them:

```cpp
void start()
{
    hooks.before(0x002191A0, [](Call &call) {
        print("not playing video ", call.arg1);
        call.skip();
    });
}
```

| Name | Type | | |
|---|---|---|---|
| `arg1` to `arg4` | `int` | read, set | What the function gets. In `after` they may have changed |
| `result` | `int` | read, set | What it gives back. Only in `after` |
| `address` | `uint32_t` | read | The function |
| `returnsTo` | `uint32_t` | read, set | Where the game goes on afterwards. Tells you which part of the game called it |
| `stack` | `uint32_t` | read, set | The stack pointer: arguments after the eighth are there |

| Method | |
|---|---|
| `skip()` | Only in `before`: the game's function does not run |
| `skip(value)` | The same, and `value` is what it gives back |
| `reg(number)`, `setReg(number, value)` | Any register of the PS2's processor, 64 bits. Arguments 5 to 8 are registers 8 to 11 |

Several mods can hook the same function; all of them run. If one of them skips it, it is skipped.

Hooks are quick, but some of the game's functions run thousands of times per frame. Do little in those.

## hooks.call

Runs one of the game's functions, with up to 8 whole numbers:

```cpp
events.matchEnd([] {
    // 0x00125068 makes the picture fade out: to black, in 60 frames
    hooks.call(0x00125068, {0, 60});
});
```

It runs at the game's next safe moment, not at once. If you need what it gives back, add a function that gets it:

```cpp
events.matchStart([] {
    // 0x002C2600 finds a letter in a text; the text at 0x003E6168 is "cdrom0:\STR\MOVIE\HUDSONCI.PSS;1"
    hooks.call(0x002C2600, {0x003E6168, ':'}, [](int result) {
        print("the : is at ", result);
    });
});
```

Only call functions that do not wait for something, such as a file or the next frame. The game would hang.

## hooks.api()

Gives you the [C API](c-api/README.md) that all of this is made with. Nearly everything in it has an object too, so you rarely need it. Only there: decimal numbers of a
hooked or called function, `get_float`, `set_float` and `call_now`.

**Examples:** `hello_mod` hooks and calls, `team_battle` starts a hidden mode this way, `qol_mod` skips videos and leaves fights,
`dev_menus_fixed` repairs broken menus.
