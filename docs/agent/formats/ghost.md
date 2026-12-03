# Time-trial ghosts (`TRACK/*.TT`) and the code that records and plays them (batch 44)

Read from the disc (`tools/re/ghost.py` is not needed: the decoder is 10 lines, see the test
`test_ghost_files`) and from `GAME.BIN` / EXE. Game mode 3 = TIME-TRIAL (`game state word`
bits 6-8, `game-modes.md`). The ghost racer is the extra slot of that mode with character 0
(`charsel.md`).

## The file

37 files, one per circuit except the four bonus circuits (no `.TT`). A MUNG file
(`mung.md`) with **two entries** (two ghost laps of the circuit, both with the same layout).
Each entry has one data chunk, type 0, count 1, length 24020, so the payload is 24008 bytes:

| Offset | Size | What |
|---|---|---|
| +0 | u16 | play / record index. 0 on disc except in nine entries (67, 5, 479, 143, 42, 1697, 479, 1393, 1211; in four of them equal to the count: values left by the tool that wrote the file (?); the game resets it to 0 when it arms the ghost, 0x800B7660) |
| +2 | u16 | **sample count** (342 to 2009 on disc; at most 2400) |
| +4 | u32 | flags: bits 0-15 = 0x6068 or 0x4E20 (never read back: the game overwrites them with the byte size when it copies a recording); bit 16 = armed / valid (0 on disc); bits 17-19 = locomotion state of the recorded racer (+0x17C & 7: 0 run, 1 FLYONBEE, 2 SK8BOARD, 3 RAMPSTEP / TURBOTUR, 4 JETSKI); bits 20-23 = character of the racer (0 = V4 everywhere on disc); bits 24-27 = kind (2 on disc, 3 on BATHROOM; 3 is what the recorder writes) |
| +8 | 10 bytes each | samples, up to 2400 (24000 bytes); anything after `count * 10` is stale data and not used |

The size 24008 = 8 + 2400 * 10: the sample size is hard-coded as 10 (`GhostInit`, the divide by
10 as `0xCCCCCCCD` at 0x800B7F28) and the capacity is `(size - 8) / 10`.

### One sample = 80 bits, packed least significant bit first

Read with the EXE helper `0x80062D94(buffer, bit offset, width)` and written with
`0x80062D30(buffer, bit offset, width, value)` (bytes little-endian, bit 0 of the first byte
first). The 11 fields, read in `GhostStep` 0x800B78DC (play: 0x800B796C-0x800B7AB0) and written
in the same function (record: 0x800B7B4C-0x800B7D3C):

| Bit offset, width | What was recorded | Play back |
|---|---|---|
| 0, 13 | racer `+0x184` (x) `>> 8` | `x << 3` into `0x80034B88` (set the racer's position) |
| 13, 13 | `+0x188` (y) `>> 8` | `y << 3` |
| 26, 13 | `-(+0x18C >> 5) >> 3`: the third coordinate negated, **about 529-544 in BATH: the height** | `-(z << 3)` |
| 39, 5 | model node (`+0x2E4`) rotation `+0x12`, as `(angle + 4096) >> 8`, clamped 0..31 | `(f << 8) - 4096`, applied with `0x800268F0` together with the next two |
| 44, 5 | node rotation `+0x14`, same coding | same |
| 49, 5 | node rotation `+0x16`, same coding | same |
| 54, 8 | node `+0x10` (heading) `& 0xFFF >> 4` | `0x80038830(racer, 0, 0, f << 4)` |
| 62, 7 | node `+0x3C` | stored back into node `+0x3C` |
| 69, 6 | node `+0x4E` | stored back into node `+0x4E` |
| 75, 4 | node `+0x4A` | stored back into node `+0x4A` |
| 79, 1 | `(racer +0x31C bit 5) xor 1` | decides between `0x80038DB4` and `0x80038E5C` for the ghost racer (show or hide, ?) |

Checked on the disc: decoding BATH's first entry gives smooth tracks (x and y change by at
most 9 and 10 units per sample, the third field stays within 529-544, the rotation fields 8-21).
The units are 8 world units (`>> 5` then `>> 3`).

## Sample rate and duration

One sample per logic frame: `GhostStep` is called once per frame by `RaceUpdate`
(0x800A3F74) for the TT player (`state+8` bits 10-13 select the slot) and the ghost racer
(`state+4` bits 7-10). `GhostInit` 0x800B7EB0 computes the ghost's duration in ms as
`count * 1000 * n / 50` with `n = byte[0x80079278] >> 4` (0x800B7EB4-0x800B7F08), i.e.
**`count * 20 ms * n`** (n = 1 would be 50 samples per second; byte 0x80079278 is `FS+0x2C`, set by `FramePeriodSet`, which is **2 vblanks in races** = 25 Hz PAL, so n = 2 and one sample = 40 ms, matching the 40 ms logic frame of `drawing.md` batch 51 (corrected: the earlier "n = 1, 50 samples per second" contradicted that; read, not run)), and stores it in
`state+0x20` (0x80065A2C) and in GAME 0x800BF9B8. That value is the time to beat: it is
compared with the racer's lap time `+0x240` (0x800A186C: ghost time, or the stored best time of
the profile `state + 0x1A8 + slot * 8` when bit 21 of `state+8` is clear) to choose event 43
(success, state 51) or 44 (failure, state 52) in `RacerFinish` 0x800A1790 (`race-states.md`).

## Loading

`CircuitLoad` 0x80028D90 queues the `.TT` with `0x8002BF70` only in mode 3 (0x80028E84-0x80028ED4):
the selector passed as the last argument is **1 when bit 21 of `state+8` is set, else 2**
(0x80028E94-0x80028EA8); it picks one of the two entries (I did not verify which number is
which entry in `0x8002BF70` (?)). In every circuit the first entry is the shorter lap (BATH 525
vs 563 samples, JETSKI 589 vs 655, DARKROOM 752 vs 864), so the bit probably selects between a
fast and a slow ghost (?; what sets the bit in the menus is not read). The chunk handler for type 0 is
EXE 0x800291E8 (table 0x80065254, registered by `0x8003C570(0x800761A4, 0x80065258)`): it stores
the payload pointer in 0x8006527C and the payload size in 0x80065280. `CircuitClear` 0x80028EF8
unloads it (0x8003C804, clears 0x8006527C, 0x80029064-0x80029084).

## Buffers and what replaces what

- **Play buffer B** = the loaded payload itself (pointer in GAME 0x800BF9B4).
- **Record buffer A** (pointer in GAME 0x800BF9B0) = the overlay slot at **0x800C1B60** (EXE
  0x80063320, the base of PRERACE / RESULTS, free during a race), with capacity
  `min(payload size, 0x7518)` = 24008 (`RacerPlaceOnTrack` 0x800A3208-0x800A3240 calls
  `GhostInit(A, B, size)`). The RESULTS overlay is loaded over it afterwards.
- Lap start (`RacerProgressUpdate`, call 0x800A2164): `GhostLapStart` 0x800B7FA4 stores the
  start time `+0x238`, arms both buffers with `GhostArm` 0x800B7660 (index 0, flag bit 16, the
  racer's character in bits 20-23 and locomotion in bits 17-19, kind 3 for the recording) and
  hides the ghost model.
- Every frame `GhostStep` plays one sample of B while B's flag bit 16 is set and the index is
  below the count, and records one sample into A while A's index is below its capacity; both
  indexes go up by 1.
- Lap end (`RacerLapDone` 0x800A1928, call 0x800A1B0C): `GhostLapDone` 0x800B7D6C clears the
  armed bits; `GhostIsNewBest` 0x800B7804 decides: the lap must be the racer's **best lap of
  the session** (`+0x23C == +0x240`), and, when `state+8` bit 21 is set, also faster than the
  ghost (`+0x240 < 0x800BF9B8`). If so `GhostCommit` 0x800B7748 copies A's samples
  (`A.size` bytes at +8) over B's samples with `0x8004A048` (a memory copy), copies the
  character / locomotion / kind bits and writes the new count (A's index) into B+2, and the
  ghost racer's model is rebuilt for the character of the player (0x800B7E40-0x800B7E88).
  So a new best lap replaces the ghost **in memory only**.
- **Nothing writes it to the memory card**: the card file holds a 512-byte header and 8
  profiles of 1080 bytes (`save-data.md`); the ghost needs 24 KB and no save code touches the
  buffers (the only users of 0x800BF9B0 / 0x800BF9B4 are the GAME functions above). The
  disc `.TT` files are therefore the only persistent ghosts, and the recorded lap is lost when
  the circuit is left (the loaded payload is freed at `CircuitClear`).

## Not read

The exact meaning of the 0x6068 / 0x4E20 words (per circuit family: 0x4E20 on SLICDICE, DIY,
FLYONBEE, RAMPSTEP, BATHROOM, ROLLERCO, RESTAURA, NURSERY, RATMAZE1, JAP, TURBOTUR, TRAIN2;
0x6068 elsewhere), what the 7-bit field at 62 counts, the `(? )` flags at bit 79 and 0x800B7804's
multi-human branch, and what sets bit 21 of `state+8`.
