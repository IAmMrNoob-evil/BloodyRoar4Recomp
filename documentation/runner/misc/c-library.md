# The C library

The usual small helpers that every program in C has: numbers, text, memory, files and math. Back to [the libraries](README.md).

## Text and memory

| To do this | Function | Name |
| --- | --- | --- |
| fill memory with one byte | `0x2EDD80` | `memset` |
| copy memory | `0x2EDBCC`, `0x2EDC7C` | `memcpy`, `memmove` |
| copy a text | `0x2EE264`, `0x2EE850` | `strcpy`, `strncpy` |
| put a text behind another | `0x2EDE40` | `strcat` |
| how long a text is | `0x2EE380` | `strlen` |
| compare two texts | `0x2EE118` | `strcmp` |
| find a letter or a text | `0x2EDF74`, `0x2F3130` | `strchr`, `strstr` |
| write a text with numbers | `0x2EFF20`, `0x2F0DC0` | `sprintf`, `vsprintf` |
| read numbers out of a text | `0x2EFFA8` | `sscanf` |
| get and free memory | `0x2F1018`, `0x2F1068` | `malloc`, `free` |

The game gets nearly all memory from its own two stores, not from `malloc`.

## Numbers

The console counts quickly only with short numbers with a point (4 bytes). Long ones (8 bytes) are done by functions, and
that is slow. `sprintf` always wants long ones, so the game turns numbers over all the time.

| To do this | Function |
| --- | --- |
| short number to a long one, and back | `0x2EDAE8`, `0x2ECEF0` |
| plus, minus, times, divided, with long numbers | `0x2EC660`, `0x2EC6B8`, `0x2EC720`, `0x2EC9C8` |
| compare two long numbers | `0x2ECC48` |
| times and divided, with whole numbers of 8 bytes | `0x2EB6E0`, `0x2EA5F8` |

## Math

| To do this | Function | Name |
| --- | --- | --- |
| sine, cosine, tangent | `0x2E5268`, `0x2E5160`, `0x2E5358` | `sinf`, `cosf`, `tanf` |
| the angle back out of them | `0x2E5A58`, `0x2E5958`, `0x2E4EB8` | `asinf`, `acosf`, `atanf` |
| angle of y and x | `0x2E5B58` | `atan2f` |
| power | `0x2E5C80` | `powf` |

Angles are in radians here, a full circle is about 6.28. The game's own angles go from 0 to 65535.

## A second random number

`0x2F1E80` makes random numbers from 0 to 2147483647 and `0x2F1E70` sets the number it starts with. This is separate from the
random numbers of the game itself, which start from `0x3EDE90`. Only things for the eye use it: the wind in hair and clothes,
blinking, and drops in a moving background. `0x102788` sets both to the same start number.

## Files

`fopen` (`0x2EF040`), `fread` (`0x2EF140`) and their friends are there, but the lowest step under them is empty: it always
gives an error (`0x2CBD60`). So this way no file can be opened. The game goes through Sony's functions, and gives
RenderWare its own file functions too.

## How sure is this?

This library is well known and its functions are easy to recognise. The few that are less sure are inside `printf` and the
functions for numbers with many digits.
