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
- `RaceUpdate` calls `RacerUpdate(slot)` for each racer, then `GhostStep`
  (0x800B78DC, name to revise) on `racers[slot]`.
- Race context: a structure at GAME.BIN data 0x800BE434 used ~80 times; +0x8 points to a
  byte table at 0x800BDF78, +0xC to an entity table at 0x800BE098: 16-byte rows {u32 info,
  create, fn2, fn3}; row 0 = the racer (create = 0x800A30E8). Dozens of rows follow (items,
  weapons, props): to decode next.
- Generic object system: type table at 0x800C0468 (16-byte rows {?, fnA, fnB, fnC}, < 100
  types, only 6 filled during the demo), type at object +0xC, dispatched by `ObjTypeCallA/B/C`.
- Per-racer update, from an in-game trace (`tools/re/trace.py`) and the write trace of the racer
  fields (`tools/re/fields.py`); fields in `racer-struct.md`, driving model in
  `racer-physics.md`:

```
RaceUpdate 0x800A3E1C
  RacerUpdate(slot) 0x800982D4             once per racer per logic frame
    PadConfig(player) 0x8002E8F4 -> +0x36B
    if (flags & 0x140) == 0x40:            racing
      RacerProbeSegments 0x8009250C        4 collision probe segments at +0x00
      RacerSidePoints 0x8009234C           left/right points +0x3D8/+0x3E4
      if flags bit 0: RacerAiControl 0x8008E9EC          (AI)
        RacerNearbyRacers 0x8008E58C       racer-vs-racer flags, AI attack
        AI mode +0xF6: AiAimRacingLine 0x8008E340 -> AiSteerToTarget 0x8008E050,
                       follow racer / side point / object / callback +0x3C4
        0x80093ED4, RacerSpeedUpdate 0x8008FC5C
        RacerApplyTuning 0x80038F3C (straight/turn) or 0x8008E864
        RacerTurn 0x8008EFB0, 0x800915C8, RacerTrackNodeUpdate 0x8008FA38,
        RacerHeadingVector 0x8008DEF0, 0x8008EDB0 (safe point?), 0x8003976C
      else: RacerHumanControl(racer, player) 0x80090F3C  (same steps, input from PadAction)
      RacerCollide 0x8008BFC8              unless +0x320 bit 8; RacerVsVolumes -> BspWalk
      bump sound 0x800B3B70 from the distance to the contact
      RacerMotion 0x800971F0, 0x80034DBC   velocity and grip, skipped on trigger 3
    RacerFloorUpdate 0x80094010, RacerSurfaceUpdate 0x80093470
    0x80037920, 0x80038B38                 model / animation
    events under the racer 0x80029D48 (1-21) when +0x320 bit 17
    0x8009DDDC(slot), 0x800A2D88
  RacersCollidePairs 0x8008CA8C              (racer against racer, once per frame)
  RacerProgressUpdate 0x800A2044 -> RacerLapDone 0x800A1928     (track distance, laps)
RaceDraw 0x800A40E8                        0x80096D08 (per racer), 0x80099A00, 0x800B6668 ...
```

- Input goes through an action layer, not raw buttons: `PadAction(player, action, edge)`
  0x8002E500 reads a 21-byte action table per player at 0x800763C8 (batch 55; previous-frame copy at 0x80076308) (previous frame at
  0x80076308); `RacerHumanControl` asks for actions 2, 3, 4, 9, 10, 11 and analog values
  (0x8002E720). Remapping controls = changing the table that fills these actions.
- Fixed-point helpers (EXE): `FixMul` 0x80019CC0 (a*b>>12), `FixDiv` 0x80019CDC (a*4096/b),
  `Sqrt` 0x80019D20; SDK `ratan2` 0x80049EC8, `rand` 0x8004A09C. Sine table: 4096 s16 at
  0x80017CC0 (cos = index + 1024).

  The logic runs at a fraction of the video rate (about 4 logic frames for 15 video frames in
  the debug build).
