# Hooks and memory

This is how to change things the other pages have no function for. It takes more patience: you have to find out where in the
game something happens.

Everything here is about the US version, `SLUS_207.95`. Check `api->game_id` if your mod depends on addresses.

## Finding a function

After installing, the game's code is in `PS2Recomp\ps2xRuntime\src\runner`, one file per function. The file's name is its
address: `sub_0029DA20_0x29da20.cpp` is the function at `0x0029DA20`. The original PS2 instructions are in it as comments.

Some that are known:

| Address | |
|---|---|
| `0x0029DA20` | Waits for the next frame |
| `0x00140B10` | Runs every frame for each player's side; in the main menu it starts the chosen mode |
| `0x002C2600` | `strchr(text, letter)` of the game's C library |

## Hooks

A hook runs your code when the game calls one of its functions.

```c
static int before(ps2x_call *call, void *user)
{
    uint32_t first = (uint32_t)g_api->get_reg(call, PS2X_REG_A0); /* its first argument */
    (void)user;
    if (first == 0)
        return PS2X_HOOK_SKIP; /* the game's function does not run at all */
    g_api->set_reg(call, PS2X_REG_A1, 5); /* or run it with another second argument */
    return PS2X_HOOK_CONTINUE;
}

static void after(ps2x_call *call, void *user)
{
    (void)user;
    g_api->set_reg(call, PS2X_REG_V0, 1); /* it returned something; make it 1 */
}
```

In `ps2x_mod_init`:

```c
if (!api->hook_before(0x00140B10, before, 0) || !api->hook_after(0x00140B10, after, 0))
    return 0; /* no function starts there */
```

| Register | |
|---|---|
| `PS2X_REG_A0` to `PS2X_REG_A3` | The first four arguments |
| `PS2X_REG_V0` | What the function returns |
| `PS2X_REG_SP`, `PS2X_REG_RA` | Stack, and where it returns to |

- Before you skip a function that returns something, set `PS2X_REG_V0`.
- Several mods can hook one function. The first one that says skip wins.
- `call_address(call)` is the address of the function, for using one hook for several.
- An after-hook does not run if the function never returns.
- The address must be the start of a function. Anything else returns 0.

## Calling a function of the game

```c
static void done(uint64_t result, void *user)
{
    char line[60];
    (void)user;
    snprintf(line, sizeof line, "the game says 0x%08X", (unsigned)result);
    g_api->log(line);
}

static void ask(uint32_t text)
{
    const uint64_t args[2] = {text, ':'};
    if (!g_api->call_game(0x002C2600, args, 2, done, 0))
        g_api->log("that did not work");
}
```

- It does not run at once, but at the next safe moment. Then `done` gets the result. `done` can be 0.
- Up to 8 whole numbers as arguments. Pointers are PS2 addresses, not addresses of your variables.
- Call it on the game's thread: from `on_vblank`, a hook or a menu function.
- **Do not call functions that wait** for a frame or a file. The game would hang.

### With the answer right away

`call_now` (version 18) runs a function at once and comes back when it is done. It also takes decimal numbers.

```c
/* in a fight: how high is the floor at one place? The game's function wants the address of the place, and one for the answer */
static float floor_at(float x, float z)
{
    static uint32_t memory;
    const float place[3] = {x, 0, z};
    float height = 0;
    uint64_t numbers[3], found = 0;
    if (!memory)
        memory = g_api->mod_memory(32);
    if (!memory)
        return 0;
    g_api->write_memory(memory, place, sizeof place);
    numbers[0] = memory;
    numbers[1] = memory + 16;
    numbers[2] = 0;
    if (g_api->call_now(0x0014A5F8, numbers, 3, 0, 0, &found, 0) && found)
        g_api->read_memory(memory + 16, &height, sizeof height);
    return height;
}
```

- After the address come the whole numbers and how many, then the decimal ones and how many. The last two are where the answer goes,
  whole and decimal. What you do not need is 0.
- It returns 1 if the function ran to its end.
- Only on the game's thread. In `on_vblank` only call functions that read something, because the game may be in the middle of it. In a
  hook you can call the others too.

In a hook, `get_float(call, reg)` and `set_float(call, reg, value)` are `get_reg` and `set_reg` for decimal numbers. The arguments start at
12, and 0 is what the function returns.

## Memory

The PS2 has 32 MB of memory, from `0x00000000` to `0x01FFFFFF`.

```c
/* has the player unlocked Long in their save? The API has no function for that. */
int32_t unlocked;
if (g_api->read_memory(0x003FFE64, &unlocked, sizeof unlocked))
    g_api->log(unlocked ? "Long is unlocked" : "Long is still secret");
```

**For health, the beast gauge, rounds, the timer, screens and menus you do not need this.** They have functions of their own, see
[fights](fights-and-hud.md) and [screens and menus](screens-and-menus.md).

`read_memory(address, buffer, size)` and `write_memory(address, buffer, size)` return 0 and do nothing if the place is outside
the memory. `api->ram` is the memory itself, `api->ram_size` its size; nothing checks what you do with that one.

`mod_memory(size)` (version 18) gives you a place in the PS2's memory that the game does not use, for functions that want a place or a text
by address. It does not work in `ps2x_mod_init`. It stays yours until the game closes, so get it once: all mods share 256 KB.

- Write only on the game's thread, see [how mods run](how-mods-run.md).
- Changing the game's code in memory does nothing, because the game runs the translated code. Use a hook.

`ps2x_fighter.address` and `ps2x_match.address` are where the game keeps a fighter and the match, for finding more in there.

**Examples:** `hello_mod` hooks and calls, `team_battle` starts a hidden mode this way, `dev_menus_fixed` repairs broken menus
with hooks.
