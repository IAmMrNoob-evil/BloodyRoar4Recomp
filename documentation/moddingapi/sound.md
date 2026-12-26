# sound

```cpp
sound.effects.play(9);
sound.music.volume = 50;
```

## sound.music

| | |
|---|---|
| `play(number)` | A piece of music |
| `stop()`, `pause()`, `resume()` | |
| `fade()` | Gets quieter until it is gone |
| `volume` | In percent, to read and to change. Below 0 is what the player set in the options |

## sound.effects

| | |
|---|---|
| `play(number)` | A sound effect. Only sounds that are loaded play, see below |
| `stop(number)` | Without a number: all |
| `isPlaying(number)` | Not in drawing functions |
| `volume` | Like for the music |

## sound.voices

`play(number)` and `stop()`: voices from the disc.

## sound.echo

`start(kind, strength)` and `stop()`: an echo on everything, like in some stages. `kind` is 0 to 9, `strength` 0 to 127.

The first digit of an effect's number, written hexadecimal, says where it is from: `0x0...` menus, `0x1...` fight, `0x2...` first fighter,
`0x3...` second fighter, `0x4...` stage. [Known numbers](../runner/sound.md#what-each-number-is).

To find out more numbers, let the game tell you which ones it plays itself:

```cpp
events.sound([](int number) { print("sound ", number); });
```
