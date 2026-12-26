# record

Saves what happens while the game runs, to find out later what went wrong.

```cpp
void start()
{
    record.log(global.modFolder + "log.txt");
    record.buttons(global.modFolder + "buttons.txt");
}
```

| Method | Saves |
|---|---|
| `log(file)` | Everything the game writes to its log, from the start on |
| `buttons(file)` | The buttons of both players, whenever they change |

**Use them in `start()`.** They return `false` if the file could not be made. Several mods can record at once, each into its own file.

## Playing it back

Start the game with the environment variable `PS2X_INPUT_SCRIPT` set to the file with the buttons, and the game plays by itself.

For the same result it needs the same memory card as back then. `global.memoryCardFolder` is the folder that is memory card 1, so a mod can
copy it at the start. `PS2X_MEMCARD_DIR` makes the game use another one.

**Example:** `session_recorder` does all of that for the last 10 times you played.
