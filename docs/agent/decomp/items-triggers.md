# Pickups, events and floor triggers (GAME.BIN, read in batch 5)

Racer offsets as in `racer-struct.md`. "(?)" = one site, meaning not confirmed.

## Pickups (chunk 6)

Record, 16 bytes: `{s16 x, y, z; u8 kind; u8 flags; u32 respawn time; u16 state; u16 0}`.
Registered at [0x80065444] (pointer) / [0x80065448] (count). `RacerPickupCheck` 0x80029D48
(called by `RacerUpdate` when +0x320 bit 17 is set, in game modes with flag 0x400 or mode 4):

```
for each pickup not taken (state bit 0) and kind != 3:
    if |z - racer z| < 163 and (dx^2 + dy^2) < 163^2:            // racer position +0x19C
        taken time = now, or now - 1800 (comes back sooner) when the racer's charges were
        already full and the kind is not 12-21
        state |= 1 (taken); return kind (kinds 12-21 only in game modes 0 and 1)
```

Kinds on the 41 circuits: 1 (most, 340), 4 (the 4 bonus circuits, 30 each), 2, 3, 12, 13, 15, 16,
18, 20. `RacerUpdate` dispatches the kind through the table at 0x80085490:

| Kind | Effect |
|---|---|
| 1, 2 | one more charge in the racer's item word +0x2A0 (bits 0-3, up to the maximum in bits 4-7) |
| 4, 6 | game-wide counter byte at EXE 0x80065A25 + 1 (bonus tokens) |
| 1, 2, 4, 6 | sound 5 |
| 12-21 | stored in the per-frame event table 0x800BDD38[slot], sound 15; `RaceUpdate` passes the first one to `RacerItemGive` 0x800B3DA4 (item type (kind - 12) / 2 in +0x2A0 bits 13-18, active bit 19, start time +0x2A4) |
| all | sparkle effect 0x800313C4 at the racer, voice line 29 |

## Racer voice and sounds

`RacerVoice(racer, line)` 0x800B3B70: only for human racers (+0x31C bits 0 and 10 clear) whose
voice option is on (bit per player at EXE 0x80065A0C +0x39F); plays entry `line` of the table
0x800BF050 (packed bank/sound/pitch) on the racer's voice channel (+0x334). Lines seen: 0-2 bump
strength, 3 speed effect, 29 pickup.

## Floor triggers (`RacerTriggerUpdate` 0x80092EBC, from `RacerSurfaceUpdate`)

Trigger code = +0x374 (floor pattern chunk 20, or polygon `PolyTrigger`). Skipped while the
player's state (0x80053360 / 0x80053388 on the race context) is 21 or 22. Table at 0x80085268,
64 entries; 44 codes do nothing here.

| Code | Effect |
|---|---|
| 1, 15, 51, 53 | fall out (`RacerFallOut`) when floating (state 1 or 8) or on a floor grid; reason 0, 12 (code 15), 5 (51-52), 6 (53-54) |
| 11 | fall out, reason 1 |
| 44, 52, 54, 63 | as code 1 when floating / on a grid; otherwise fall out reason 3 unless +0x320 bit 7 |
| 20 | fall out reason 3 when racing (0x800A2D88) and on a grid |
| 30 | fall out reason 13 when touching something (+0x210) |
| 48 | fall out reason 7 when the contact polygon also has trigger 48 |
| 33, 34, 8 / 35 | jump pads: move mode 6, vertical speed -960 / -1600 / -2560 (needs +0x31C bits 3 and 7) |
| 45, 46, 47 | speed ramps (speed >= 820): vertical speed = speed x -0.5 / x -0.75 / x -1 |
| 32 | +0x36F = random byte |
| 3 | special movement zone handled in `RacerCollide` (`racer-physics.md`) |
| 23 | +0x168 counter (+819) (?) |
| 31 | `RacerRespawnFacing` uses the floor direction |
| 49 | slope slide (locomotion state 5) |

`RacerFallOut(racer, reason, ?)` 0x800A1150 sets +0x31C bit 15 (falling), stores the reason in
+0x3B4 (the 14-way switch at 0x80093B08 picks the respawn animation/sound) and calls the
respawn helpers 0x800A2214, 0x80097134, 0x800A2344.

## What this allows

- New pickups: append chunk 6 records (kind 1 charge, 4 token, 12-21 weapon) - format above.
- New jump pads / kill zones: paint trigger codes (chunk 20 patterns, floor byte 3) - codes above.
