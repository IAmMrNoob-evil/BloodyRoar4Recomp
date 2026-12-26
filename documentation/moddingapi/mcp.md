# The game for an AI (MCP)

The mod `game_mcp` lets an AI program such as Claude Code see and play the running game: take pictures, press buttons, stop the game
and go on frame by frame, use nearly everything of this API, and read what happened. It is handy for trying out mods.

It speaks MCP over HTTP at `http://127.0.0.1:8795/mcp`. Only programs on your own PC reach it, and it is off until you switch it on.
**While it is on, any program on your PC can use it**, and it can change the game's memory. Switch it off when you are done.

1. Build the mod: drop the folder `game_mcp` in `documentation\moddingexamples` onto `BuildMod.cmd`.
2. Start the game, open **F2 > Mods > Game MCP** and switch it on. It stays on for the next start.
3. Tell your AI program the address. For Claude Code, in the folder you work in:

   ```
   claude mcp add --transport http bloody-roar http://127.0.0.1:8795/mcp
   ```

   Or a file `.mcp.json` in that folder:

   ```json
   {
     "mcpServers": {
       "bloody-roar": { "type": "http", "url": "http://127.0.0.1:8795/mcp" }
     }
   }
   ```

4. Start the AI program **after** the game. It connects when its session starts.

| Tool | |
|---|---|
| `game_info` | Screen, mode, match, both fighters, stage, camera |
| `screenshot` | The picture now |
| `press_buttons` | Buttons of a controller, one step after the other |
| `fight_input` | A [written input](inputs.md) for a fighter, like `236P` |
| `wait` | Some frames, or until a screen or a state of the match |
| `freeze` | Stands the game still, or runs a number of frames |
| `events` | Hits, moves, rounds, screens and sounds since the last call |
| `do` | Uses this API: `player.heal`, `camera.distance`, `player.looks.attachModel` ... The tool lists them all |
| `read_memory`, `write_memory`, `call_function` | For the game's insides |

Where a tool asks for a player, 1 and 2 are the players, and 3 and 4 their [partners](player.md#partner).
