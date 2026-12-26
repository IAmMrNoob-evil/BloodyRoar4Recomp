# Recording

For finding out later what happened. Both only work in `ps2x_mod_init`:

```c
api->record_log("C:/somewhere/log.txt");       /* everything the game logs, from the start on */
api->record_inputs("C:/somewhere/inputs.txt"); /* both players' buttons, whenever they change */
```

They return 1 if the file could be made. Several mods can record at once, each into its own file.

The buttons can be played back: start the game with the environment variable `PS2X_INPUT_SCRIPT` set to that file. For the
same result it needs the same memory card as then. `api->memory_card_dir` is the folder of memory card 1, for making a copy;
`PS2X_MEMCARD_DIR` makes the game use another one.

**Example:** `session_recorder` does all of that for the last 10 times you played.
