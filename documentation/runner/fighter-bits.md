# The runner: the developers' names

The game still has the developers' own names for many things. This page lists them, so that a mod can use them. What the
runner is, and how the comments get into its files, is on [the menus page](menus.md). Addresses are for the US version,
`SLUS_207.95`.

## What a fighter is doing: the bits

A fighter has seven numbers where each bit is a yes or a no. `0x128258` writes the names of all bits that are on. You
should be able to see it in the game too: DEBUG PAUSE, page GAME, line `DISP`, value `FLAG`. See
[developer leftovers](developers.md).

**How to read the tables:** take the column's number and put it in place of the `?`. In `+0x118` the name `JUMP` is in row
`0x?000` and column 1, so its bit is `0x1000`.

### `+0x114`: special rules

| Hex digit | 1 | 2 | 4 | 8 |
| --- | --- | --- | --- | --- |
| `0x?` | `GUARD` | `MUTEKI` | `BUTT` | `DEBUG` |
| `0x?0` | `DEKA` | `TIBI` | `UDE` | `GUARDESCAPE` |
| `0x?00` | `GIRIESCAPE` | `COUNTERESCAPE` |  |  |

### `+0x118`: what the fighter is doing

| Hex digit | 1 | 2 | 4 | 8 |
| --- | --- | --- | --- | --- |
| `0x?` | `STAND` | `FORWARD` | `BACK` | `DASH` |
| `0x?0` | `SIT` | `FUSE` | `UKEMI` | `KIRI` |
| `0x?00` | `SPMDMG` | `SLANT` | `QUICK` | `FLOAT` |
| `0x?000` | `JUMP` | `FALL` | `SMALL` | `DAMAGE` |
| `0x?0000` | `DOWNU` | `DOWNO` | `GETUP` | `TURN` |
| `0x?00000` | `TDOWN` | `CANTACT` | `ESCAPE` | `BDEF` |
| `0x?000000` | `BEAST` | `UKI` | `BUTT` | `NDOWN` |
| `0x?0000000` | `DEF` | `TFAIL` | `THROW` | `ATTACK` |

### `+0x11C`: what is allowed or true now

| Hex digit | 1 | 2 | 4 | 8 |
| --- | --- | --- | --- | --- |
| `0x?` | `DEFOK` | `BDEFOK` | `BGUARD` | `HIT` |
| `0x?0` | `REVERSAL` | `GHIT` | `COMBO` | `FLOAT` |
| `0x?00` | `FALL` | `ENEDMG` | `DIRNOGRD` | `ENEDWN` |
| `0x?000` | `ENEATK` | `BDEF` | `THROWOK` | `PUSH` |
| `0x?0000` | `NECKTURN` | `ABSTURN` | `AIR` | `RINGOUT` |
| `0x?00000` | `TURN` | `ZOMBIE` | `BACK` | `BODY` |
| `0x?000000` | `M_KABE` | `GUARD` | `DAMAGE` | `ABSTURNR` |
| `0x?0000000` | `NORMAL` | `DMG` | `DEF` | `OUT` |

### `+0x120`: more about the action

| Hex digit | 1 | 2 | 4 | 8 |
| --- | --- | --- | --- | --- |
| `0x?` | `KAMAE` | `DISP` | `TDMG` |  |
| `0x?0` | `LEVERDIR` | `GETUP` | `HITEFT` | `BREEFT` |
| `0x?00` | `HYPER` |  |  | `JUMP` |
| `0x?000` | `FALL` | `JSPD` |  | `MOVE` |
| `0x?0000` | `ATTACK` | `BUTTON` | `COMBO` |  |
| `0x?00000` | `KABEHIT` | `BODYTOUCH` | `AGUARD` | `DAMAGE` |
| `0x?000000` | `GUARD` | `AUTODIR` | `ENEAUTO` | `NJPTURN` |
| `0x?0000000` | `RINGOUT` | `KABE` | `TDOWN` | `LEVER` |

### `+0x124`: what the attack is

| Hex digit | 1 | 2 | 4 | 8 |
| --- | --- | --- | --- | --- |
| `0x?` | `REPLAY` | `BDRIVE` |  | `POW_W` |
| `0x?0` | `POW_M` | `POW_S` | `LOW` | `MIDDLE` |
| `0x?00` | `HIGH` | `PUNCH` | `KICK` | `THROW` |
| `0x?000` | `OIUCHI` | `SPECIAL` | `NOGUARD` | `TDOWN` |
| `0x?0000` | `COUNTER` | `BREAK` | `COMBO` | `DOWN` |
| `0x?00000` | `YORO` | `BUTT` | `UKI` | `FURI` |
| `0x?000000` | `KORO` | `REACH_L` | `TATA` | `HENSIN` |
| `0x?0000000` | `BEAST` | `FREEZE` | `CANCEL` | `ATKCAN` |

### `+0x128`: what the hit is

| Hex digit | 1 | 2 | 4 | 8 |
| --- | --- | --- | --- | --- |
| `0x?` | `F` | `B` | `R` | `L` |
| `0x?0` | `W` | `M` | `S` | `SPECIAL` |
| `0x?00` | `DOWN` | `YORO` | `BUTT` | `UKI` |
| `0x?000` | `FURI` | `KORO` | `TATA` | `NODIS` |
| `0x?0000` | `A_LOW` | `A_MIDDLE` | `A_HIGH` | `BREAK` |
| `0x?00000` | `NBREAK` | `OIUCHI` | `TESCAPE` | `MEKURI` |
| `0x?000000` |  |  |  | `COUNTER` |
| `0x?0000000` | `HITCNT` | `HITCNT2` | `OFFSET` | `SPMDMG` |

### `+0x12C`: walls, throws and the rest

| Hex digit | 1 | 2 | 4 | 8 |
| --- | --- | --- | --- | --- |
| `0x?` | `KABE` | `KABEN` | `KABEC` | `KABEF` |
| `0x?0` | `COMNUKE` |  | `HOKAN` | `WARPHIP` |
| `0x?00` | `EASYCMD` | `DISP` | `BKOUT` | `ATK` |
| `0x?000` | `SPOSE` | `LEVERREV` | `ATKCAN` | `OFFBEAST` |
| `0x?0000` | `HOPUP` | `WARP` | `FIX` | `TAKEON` |
| `0x?00000` | `RINGOUT` | `TFAIL` | `THROW` | `TDOWN` |
| `0x?000000` | `COMBO0` | `COMBO1` | `TESCAPE` | `TIGER` |
| `0x?0000000` | `FLAG0` | `FLAG1` | `FLAG2` | `FLAG3` |

Bits without a name are left out.

Some of the words are Japanese. This is what they most likely mean:

| Word | Meaning |
| --- | --- |
| `KABE` | wall |
| `KAMAE` | stance |
| `UKEMI` | landing safely |
| `UKI` | thrown up into the air |
| `YORO` | staggers |
| `KORO` | rolls |
| `TATA` | slammed down |
| `OIUCHI` | attack on somebody who lies on the floor |
| `HENSIN` | changing into the beast |
| `MUTEKI` | cannot be hit |
| `DEKA`, `TIBI` | big, small |
| `UDE` | arm |

### What was seen in fights

Two recorded fights were compared with the names. These fit, and this is when they are on:

| Name | Place | When |
| --- | --- | --- |
| `STAND`, `SIT` | `+0x118` | stands, crouches |
| `FORWARD`, `BACK` | `+0x118` | walks, hops |
| `DASH`, `QUICK` | `+0x118` | runs; `QUICK` also while it starts, stops or hops back |
| `SLANT` | `+0x118` | side step |
| `JUMP`, `FLOAT`, `FALL` | `+0x118` | jumps, is in the air, comes down |
| `DAMAGE` | `+0x118` | is hit, until it gets up |
| `SPMDMG` | `+0x118` | a big hit reaction |
| `KIRI`, `UKI` | `+0x118` | flies after a hit |
| `UKEMI` | `+0x118` | lands on its feet |
| `DOWNU`, `DOWNO` | `+0x118` | lies on the front, on the back |
| `NDOWN` | `+0x118` | falls, lies or gets up |
| `GETUP` | `+0x118` | gets up |
| `TDOWN`, `THROW` | `+0x118` | is thrown, throws |
| `ESCAPE` | `+0x118` | dodges |
| `BDEF`, `DEF` | `+0x118` | guards a hit; `DEF` a bit longer |
| `ATTACK` | `+0x118` | attacks |
| `HIT`, `GHIT` | `+0x11C` | its attack hit, was guarded |
| `ENEATK`, `ENEDMG`, `ENEDWN` | `+0x11C` | the other one attacks, is hit, lies on the floor |
| `AIR` | `+0x11C` | is in the air |
| `THROWOK` | `+0x11C` | could be thrown now |
| `NORMAL`, `DMG`, `DEF` | `+0x11C` | does nothing special, is hit, guards |
| `KAMAE` | `+0x120` | poses before and after a round |
| `BREEFT` | `+0x120` | an attack that breaks a guard |
| `POW_W`, `POW_M`, `POW_S` | `+0x124` | weak, medium, strong attack |
| `BREAK` | `+0x124` | an attack that breaks a guard |
| `BEAST` | `+0x124` | an attack of a beast |
| `W`, `M`, `S`, `COUNTER` | `+0x128` | weak, medium, strong hit, counter hit |

The marks at `+0x124` and `+0x128` stay on until the next attack or hit.

In a mod, [`player.getState`](../moddingapi/player.md#playerstate) tells the most useful ones, and `player.rawState` has the numbers
themselves.

## Bones

By bone number, from the table at `0x305D68`. The number is the same for all fighters.

| Number | Name | Part |
| --- | --- | --- |
| 0 | `J_Y` |  |
| 1 | `J_X` |  |
| 2 | `J_Z` |  |
| 3 | `J_HIP` | hip |
| 4 | `J_WAIST` | waist |
| 5 | `J_BREAST` | chest |
| 6 | `J_HEAD` | head |
| 7 | `J_SHOULR` | right shoulder |
| 8 | `J_HARMR` | right upper arm |
| 9 | `J_LARMR` | right lower arm |
| 10 | `J_HANDR` | right hand |
| 11 | `J_SHOULL` | left shoulder |
| 12 | `J_HARML` | left upper arm |
| 13 | `J_LARML` | left lower arm |
| 14 | `J_HANDL` | left hand |
| 15 | `J_HLEGR` | right upper leg |
| 16 | `J_LLEGR` | right lower leg |
| 17 | `J_FOOTR` | right foot |
| 18 | `J_HLEGL` | left upper leg |
| 19 | `J_LLEGL` | left lower leg |
| 20 | `J_FOOTL` | left foot |
| 21 | `J_NECK` | neck |

| Numbers | Names | Part |
| --- | --- | --- |
| 30 to 34 | `J_KATAR` to `J_WRISTR` | right arm, a second set |
| 35 to 39 | `J_KATAL` to `J_WRISTL` | left arm, a second set |
| 40 to 45 | `J_SIRIR` to `J_TOER` | right leg, a second set |
| 46 to 51 | `J_SIRIL` to `J_TOEL` | left leg, a second set |
| 60 to 74 | `J_YUBI00R` to `J_YUBI42R` | fingers of the right hand, 5 with 3 bones each |
| 75 to 89 | `J_YUBI00L` to `J_YUBI42L` | fingers of the left hand |
| 90 and up | only numbers | loose bones: hair, clothes, tails |

22 to 29 and 52 to 59 have no name.

## Other lists of names

| Address | What it is |
| --- | --- |
| `0x2FE5E0` | folders of the fighters |
| `0x2FE660` | stages |
| `0x2FE730` | fighters |
| `0x2FDC20` | bits of the animation player: STOP, END, REV, LOOP ... |
| `0x306218` | words that the name entry replaces |

## How sure is this?

The names and their bits are copied from the game. The bits in the list above were seen in fights. For the
others, what a bit does is only what its name says. About a quarter never came up in the two fights. The bones 9,
10, 13 and 14 fit the [frame data](../frame-data.md): punches hit with them. The second set of arm and leg bones and the
Japanese words are translated, not tested.
