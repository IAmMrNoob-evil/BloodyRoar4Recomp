# Sony's libraries

The code that talks to the console: threads, transfers, the second processor, disc, controllers, memory card and video.
Back to [the libraries](README.md).

Names that start with `sce` are Sony's own. Most functions that touch the machine are not translated, the port has its own
code for them.

## The kernel

| To do this | Function | Name |
| --- | --- | --- |
| make and start a thread | `0x2CB4A0`, `0x2CB4C0` | `CreateThread`, `StartThread` |
| sleep and wake | `0x2CB5C0`, `0x2CB5D0` | `SleepThread`, `WakeupThread` |
| count a semaphore up, wait for it | `0x2CB6C0`, `0x2CB6E0` | `SignalSema`, `WaitSema` |
| turn all interrupts off and on | `0x2D2ED8`, `0x2D2F30` | `DIntr`, `EIntr` |
| run a function with an interrupt | `0x2CB380` | `AddIntcHandler` |
| write what the processor keeps back to memory | `0x2CB920` | `FlushCache` |
| call a function after some time | `0x2D4600` | `SetTimerAlarm` |

A **semaphore** is a counter. A thread waits until it is above 0.

At the start of the program, patches are put into the kernel of the console (`0x2F9670`). Sony used this to fix mistakes in
consoles that were already sold.

## The graphics chip

The game does not draw with these, RenderWare does that. They set the television picture and wait for it.

| To do this | Function | Name |
| --- | --- | --- |
| wait for the next picture of the television | `0x2C8558` | `sceGsSyncV` |
| wait until all is drawn | `0x2C85F0` | `sceGsSyncPath` |
| set the kind of television picture | `0x2C78A0` | `sceGsResetGraph` |
| read a picture back | `0x2C8A48` | `sceGsExecStoreImage` |
| start a transfer | `0x2C9A98` | `sceDmaSend` |

## The second processor

The console has a second, smaller processor for disc, sound and controllers. The game sends it commands and gets answers.

| To do this | Function | Name |
| --- | --- | --- |
| connect to one of its services | `0x2CDE88` | `sceSifBindRpc` |
| call it | `0x2CE058` | `sceSifCallRpc` |
| load a program for it | `0x2D2898` | `sceSifLoadModule` |
| start it again with other programs | `0x2D2DC8` | `sceSifRebootIop` |

## Files and disc

| To do this | Function | Name |
| --- | --- | --- |
| open, close | `0x2CF0E0`, `0x2CF368` | `sceOpen`, `sceClose` |
| read, write, go to a place | `0x2CF720`, `0x2CF980`, `0x2CF4E8` | `sceRead`, `sceWrite`, `sceLseek` |
| find a file on the disc | `0x2D7E88` | `sceCdSearchFile` |
| read pieces of 2,048 bytes | `0x2D8AC0` | `sceCdRead` |
| wait for the disc | `0x2D80B0` | `sceCdSync` |
| last error of the disc | `0x2D8D50` | `sceCdGetError` |
| read the clock of the console | `0x2D8F70` | `sceCdReadClock` |

## Controllers

| To do this | Function | Name |
| --- | --- | --- |
| open a plug | `0x2D98C0` | `scePadPortOpen` |
| get buttons and sticks | `0x2D9C10` | `scePadRead` |
| is a controller there | `0x2D9D78` | `scePadGetState` |
| run the motors | `0x2DA348` | `scePadSetActDirect` |
| feel how hard a button is pressed | `0x2DA6A8` | `scePadEnterPressMode` |

## Memory card

Every command starts and returns at once. `sceMcSync` waits for it or tells how it went.

| To do this | Function | Name |
| --- | --- | --- |
| kind of card, free room | `0x2E3AF8` | `sceMcGetInfo` |
| open, read, write, close | `0x2E33B0`, `0x2E3748`, `0x2E3860`, `0x2E3510` | `sceMcOpen`, `sceMcRead`, `sceMcWrite`, `sceMcClose` |
| list a folder, make one | `0x2E3CE8`, `0x2E34D8` | `sceMcGetDir`, `sceMcMkdir` |
| wait | `0x2E39D8` | `sceMcSync` |
| give a card its format | `0x2E4008` | `sceMcFormat`. Everything on the card is lost |

## Video

The console has a chip that unpacks MPEG pictures. `0x2DB7E8` gets the decoder ready, `0x2DB898` makes one, `0x2DAC50` takes
picture and sound of a file apart, and `0x2DBAF0` makes the next picture. The functions up to `0x2E2D18` are the inside of
that decoder.

## Fast sums with places and matrices

`sceVu0…` (`0x2D6468` and around) uses the first math unit: matrices, places, light. The game itself only calls `0x2D6468`,
which multiplies a place with a number. For the rest it takes RenderWare or its own functions.

## How sure is this?

Most names came with the port and are official. The others are clear from the numbers of the system calls and of the
services on the second processor. Where a name is only likely, the comment says "not sure".
