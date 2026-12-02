# Content tables: circuits, character sets, characters (EXE, read in batch 6)

What has to change to *add* a circuit or a character rather than replace one.

## Game state word (EXE 0x80065A10 = [0x80065A0C + 4])

| Bits | Meaning | Seen in |
|---|---|---|
| 0-5 | circuit index (0-40) | `CircuitLoad` 0x80028D90 |
| 6-8 | game mode (0-7). Seen: 2 in the demo (AI speed factor applied), 3 keeps every lap time and records (time trial?), 4 turns pickups on (?) | everywhere |
| 9-12 | number of racers in the race | `RacerNearbyRacers`, `RacersCollidePairs` |
| 13-16 | player offset used for the animation table (?) | `RacerAiControl` |
| 22 | skip `0x8009DDDC` per racer (?) | `RacerUpdate` |

## Circuit table (EXE 0x8006581C, 41 x 12 bytes)

`{char* display name, char* file name, u32 flags}`. Code bounds: `index < 41` (else 12) in
`CircuitFileName` 0x8002FDD0 and its sibling 0x8002FE54; an identity remap table of 37 words
at 0x80067FB8 is used in modes 0-3 when the variant flag is set (so the tournament seems to play
indices in order (?)). Files: `\MANIACS\TRACK\%s.GT;1` (format at 0x800634C0) and
`\MANIACS\TRACK\%s.TT;1` (ghost laps, 0x800634F4), built by `CircuitLoad` 0x80028D90; the 4 bonus circuits have no `.TT`.

flags bits 0-3 = character set (below); bits 4-7 = 0-9, meaning open (music or theme?) (?).

| # | Name | File | Flags |
|---|---|---|---|
| 0 | SOAP DODGERS | BATH | 0x60 |
| 1 | JET SET GO! | JETSKI | 0x42 |
| 2 | PHOTO FINISH | DARKROOM | 0x80 |
| 3 | STRAIGHT N MARROW | GREENHOU (the demo circuit) | 0x90 |
| 4 | BEDSIT BLUES | FIGEIGHT | 0x70 |
| 5 | APIARY JAPERY | FLYONBEE | 0x12 |
| 6 | HANDYMAN HURDLES | HANDHURD | 0x90 |
| 7 | HOOPS-A-DAISY | CROQUET | 0x90 |
| 8 | BLADE RUNNERS | SLICDICE | 0x00 |
| 9 | ALL OVER THE SHOP | TOYSWEEP | 0x00 |
| 10 | PARTY POOPERS | KIDPARTY | 0x00 |
| 11 | BLUEPRINT SPRINT | DIY | 0x90 |
| 12 | RETRO BOOST | CONSOLE | 0x80 |
| 13 | HALF PIPE DREAM | SK8BOARD | 0x23 |
| 14 | CAR N EDGE | RUNONCAR | 0x00 |
| 15 | DOMESTIC BLISTERS | DOMESTIC | 0x60 |
| 16 | HEART BYPASS | OPERATIN | 0x00 |
| 17 | ICE TO SEE YOU | FROZENPO | 0x00 |
| 18 | GREASY GARAGE | RAMPSTEP | 0x32 |
| 19 | RUSH N FLUSH | BATHROOM | 0x60 |
| 20 | WITH SNAIL AND PIE | STUDENT | 0x80 |
| 21 | PRISM RIOT | LASER | 0x70 |
| 22 | FULL STEAM AHEAD | TRAIN1 | 0x00 |
| 23 | TOTALLY GUTTERED | FLUME | 0x51 |
| 24 | PLANKS A LOT | ROLLERCO | 0x00 |
| 25 | PROBLEM ATTIC | WEBWARS | 0x00 |
| 26 | ON THE WARPATH | WARGAME | 0x70 |
| 27 | SPAGHETTI JUNCTION | RESTAURA | 0x00 |
| 28 | CRECHE COURSE | NURSERY | 0x80 |
| 29 | BUNK BED BURNOUT | SCALECTR | 0x70 |
| 30 | CONSTRUCTION DERBY | SCAFFOLD | 0x00 |
| 31 | THE STEAKS ARE HIGH | BARBEQUE | 0x90 |
| 32 | MICE N EASY | RATMAZE1 | 0x00 |
| 33 | BANZAI BRIDGE | JAP | 0x90 |
| 34 | HYGIENE HIGHWAY | TURBOTUR | 0x32 |
| 35 | DISORIENT EXPRESS | TRAIN2 | 0x90 |
| 36 | A-MAZE-ING RACE | RATMAZE2 | 0x70 |
| 37-40 | RED / GREEN / BLUE / YELLOW BONUS TRACK | BONUS1-4 | 0x00 |

## Character sets (EXE 0x8006804C, 4 pointers)

`CircuitCharacterSet(index, variant)` 0x8002FE54 returns `table[flags & 0xF]`:

| Value | File | Circuits |
|---|---|---|
| 0 | `\MANIACS\DATA\RUN.GC;1` | on foot (most) |
| 1 | `RUNSL.GC` | on foot with sliding (FLUME) |
| 2 | `RIDE.GC` | vehicles (JETSKI, FLYONBEE, RAMPSTEP, TURBOTUR) |
| 3 | `SKATE.GC` | skateboard (SK8BOARD) |

## Characters (EXE 0x80067F88, 12 name pointers)

`CharacterName(i)` 0x8002FEF0: 0 V4, 1 VORTEX, 2 TWISTER, 3 MESME, 4 WALDO, 5 PYRA, 6 BEATBOX,
7 MAW MAW, 8 DYNAMO, 9 ROACH, 10 TOXIN, 11 PROJECT X. The same names are the character videos
in SCRIPT.BIN (`\MANIACS\<NAME>.STR;1`). Models per set: `formats/characters.md`.

## Adding content (what the code needs)

- **A circuit**: a 42nd row (the table is followed by other data: move it, patch the pointer
  loads in 0x8002FDD0 / 0x8002FE54 and every `sltiu ...,41`), a `.GT` and a `.TT`
  file on the disc (the ISO directory can take new records: `make_mod` already relocates
  files), and a slot in the menus (TRACKSEL, batch 8).
- **Replacing a circuit** is simpler: same index, edited `.GT` (all `make_mod` edits do that).
- **A character set** for a new circuit kind: a fifth pointer at 0x8006805C (currently 0) and a
  `.GC` file.
- **A character**: the name table has 12 entries; the models are inside each `.GC`; the
  character select screen is CHARSEL (batch 8).
