# Game structure: states, overlays, race objects

## Main loop (EXE)

`main` (0x800472DC) initialises, then `GameLoop` (0x80047490) runs a state machine: it loads
the overlay of the current state and calls, every frame, the function whose pointer is at
0x80068A6C (the current state's frame function).

## State table (EXE data 0x800688F8, 16-byte rows {u32 flags, update, draw, extra})

For the race the trace shows the first function is the per-frame logic and the second the
drawing (it calls the Sony GPU library); assumed the same for the other rows.

| Row | Overlay | update | draw |
|---|---|---|---|
| 0 | INTRO.BIN | 0x8008552C | 0x80085578 |
| 1 | FRONTEND.BIN | 0x80087D10 | 0x80087D58 |
| 2 | GAME.BIN (race) | 0x800A3E1C `RaceUpdate` | 0x800A40E8 `RaceDraw` |
| 3 | PRERACE.BIN (slot 1) | 0x800C21EC | 0x800C2238 (+ 0x800C226C) |
| 4 | EXE | 0x800211B4 | 0x800211E8 |
| 5 | CHARSEL.BIN | 0x8008906C | 0x800896C4 |
| 6 | TRACKSEL.BIN | 0x8008E248 | 0x8008E90C |
| 7 | TOURNSEL.BIN | 0x8008737C | 0x80087570 |
| 8 | SCRIPT.BIN | 0x800881A8 | 0x800881F4 |
| 9 | MEMOIRS.BIN | 0x800909AC | 0x80090A44 |
| 10 | EXE | 0x80047AC8 | - |

Matched by checking every pointer against each overlay's function list (`tools/re/funcs.py`).

## Overlay table (EXE data 0x800689B8, 16-byte rows {u32 slot, char* bin, char* mng, u32 id})

INTRO (no MNG), FRONTEND + DATA/FE.MNG, GAME + DATA/WORLD.MNG, PRERACE (slot 1), RESULTS
(slot 1) + RESULTS.MNG, CHARSEL, TRACKSEL, TOURNSEL, SCRIPT, MEMOIRS + their MNG; ids 4-13.
Slot 0 loads at 0x80084B40, slot 1 at 0x800C1B60 (`aot/overlays.json`).

## Race (GAME.BIN)

- Racers: a table of 8 pointers at EXE data 0x800682C8 (0x800682C4 holds 8, the capacity);
  4 used in the demo. Each racer is a heap block of 0xDC4 bytes (one was 0xE50). Fields in
  `racer-struct.md`; +0 is the position (3 x s32), +0xC the previous position.
- `RaceUpdate` calls `RacerUpdate(slot)` for each racer, then `RacerSetupAfterCreate`
  (0x800B78DC, name to revise) on `racers[slot]`.
- Race context: a structure at GAME.BIN data 0x800BE434 used ~80 times; +0x8 points to a
  byte table at 0x800BDF78, +0xC to an entity table at 0x800BE098: 16-byte rows {u32 info,
  create, fn2, fn3}; row 0 = the racer (create = 0x800A30E8). Dozens of rows follow (items,
  weapons, props): to decode next.
- Generic object system: type table at 0x800C0468 (16-byte rows {?, fnA, fnB, fnC}, < 100
  types, only 6 filled during the demo), type at object +0xC, dispatched by `ObjTypeCallA/B/C`.
- Per-racer update, from an in-game trace (`tools/re/trace.py`):

```
RaceUpdate 0x800A3E1C
  RacerUpdate(slot) 0x800982D4            once per racer per logic frame
    0x8009250C, 0x8009234C                first steps (to read)
    RacerControl 0x8008E9EC               calls 0x8008E58C, 0x8008E340, 0x80093ED4, 0x8008FC5C,
                                          0x8008E864, 0x8008EFB0, 0x800915C8, 0x8008FA38,
                                          0x8008DEF0, 0x8008EDB0; indirect call via racer +0x3C4
    0x800971F0                            (calls 0x80093DF0, 0x800B89D0)
    RacerCollide 0x8008BFC8               RacerVsVolumes 0x8008746C -> BspWalk, ContactNormal
    RacerFloorUpdate 0x80094010
    RacerSurfaceUpdate 0x80093470         0x80093FD4, 0x80092EBC, 0x800932D4, 0x80093688
    0x800B3DA4, 0x800A2D88
RaceDraw 0x800A40E8                       0x80096D08 (per racer), 0x80099A00, 0x800B6668 ...
```

  The logic runs at a fraction of the video rate (about 4 logic frames for 15 video frames in
  the debug build).
