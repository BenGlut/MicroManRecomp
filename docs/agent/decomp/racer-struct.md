# Racer structure (GAME.BIN; 0xDC4 bytes, table of 8 pointers at 0x800682C8)

Every race function takes a racer pointer (a0, kept in s0/s1/s2). Offsets in hex.
Source column: **W** = writer seen in the in-game write trace (`tools/re/fields.py`, demo race,
racer 0, 64 frames), **C** = read in the code at that address, **(?)** = one site only, meaning
not confirmed. Units: positions in world units (circuit coordinates), angles 0-4095 = one
turn, fixed point 4096 = 1.0 (`FixMul` 0x80019CC0 = a*b>>12, `FixDiv` 0x80019CDC = a*4096/b).

## Sub-structures

| Base | What | Filled by |
|---|---|---|
| +0x00 | 4 collision probe segments, stride 0x2C | `RacerProbeSegments`, every frame |
| +0xCC | AI block ("A") | `AiAimRacingLine`, `AiSteerToTarget`, `RacerTrackNodeUpdate` |
| +0x108 | motion block ("P"): speed, acceleration, heading | `RacerSpeedUpdate`; parameters from `RacerSetAnim` |
| +0x45C.. | skeleton / model matrices: 3x3 s16 rotation (4096 = 1) + translation | animation code 0x8002491C, 0x80020280, 0x80020788 |

## Fields

| Offset | Type | Meaning | Source |
|---|---|---|---|
| +0x00, +0x2C, +0x58, +0x7C | 3 x s32 | current position (start of each probe segment) | W `RacerProbeSegments` |
| +0x0C/+0x18, +0x38/+0x44, +0x64/+0x70, +0x88/+0x94 | 3 x s32 | the two ends of each probe segment | W same |
| +0x6C | u32 | block pointer used by the collision response (?) | C 0x800893EC |
| +0xCC | s32 | A: racing-line node (previous?) (?) | C `RacerTrackNodeUpdate` |
| +0xD0 | s32 | A: **current racing-line node** (chunk 9 index): aimed at by the AI, used for the track distance | C `AiAimRacingLine`, `RacerProgressUpdate` |
| +0xD4 | s32 | A: racing-line node read from the floor cell | C `RacerTrackNodeUpdate` |
| +0xE0, +0xE4 | 2 x s32 | A: AI target point x, y (node + jitter) | W `AiAimRacingLine` |
| +0xEC | u16 | A: wanted heading (towards the target) | W `AiSteerToTarget` |
| +0xEE, +0xF0 | s16 | A: steering window (AI mode 5) (?) | C `RacerAiControl` |
| +0xF2, +0xF4 | s16 | A: random jitter added to the target (tables 0x800BDAA0 / 0x800BDAB4, 9 values each; 0 in game mode 3) | W `AiAimRacingLine` |
| +0xF6 | u8 | A: AI mode 1-6: 1 follow racer +0xF7, 2 follow its side point +0x3F0, 3 0x8008E1C0, 4 follow object +0x3BC, 5 racing line with steering window, 6 callback +0x3C4; other = racing line | C `RacerAiControl` |
| +0xF7 | u8 | A: slot of the racer followed in modes 1-2 | C same |
| +0xF8 | s32 | A: distance to the target point | W `AiSteerToTarget` |
| +0x114 | s32 | P+0x0C: speed scale (quartered when 0x8002FB10(4) is true) | C `RacerSpeedUpdate`, `RacerAiControl` |
| +0x11C | s32 | P+0x14: animation speed parameter (?) | W `RacerSetAnim` |
| +0x120 | s32 | **P+0x18: speed** (about 1200-1400 cruising in the demo) | W `RacerSpeedUpdate`, `RacerMotion` |
| +0x124 | s32 | P+0x1C: top-speed factor (top speed = FixMul(+0x114, +0x124)) | C `RacerSpeedUpdate` |
| +0x12C, +0x130 | s32 | P+0x24, P+0x28: acceleration parameters | W `RacerSetAnim` |
| +0x134 | s32 | P+0x2C: second top-speed factor (acceleration curve) | C `RacerSpeedUpdate` |
| +0x13C, +0x148 | s16, s32 | P+0x34, P+0x40: animation parameters (?) | W `RacerSetAnim` |
| +0x13E | u16 | **P+0x36: heading** (0-4095); copied to the model's +0x10 | W `AiSteerToTarget`, 0x8008EFB0 |
| +0x14C | s32 | P+0x44: deceleration when above the top speed | C `RacerSpeedUpdate` |
| +0x154, +0x158 | s32 | motion terms (?) | W 0x80034DBC |
| +0x17C | u32 | racer kind/state (2, 3, 6, 7, 8 branch in several places) (?) | C several |
| +0x184..+0x18C | 3 x s32 | **position x 32** (sub-unit precision; >> 5 = world position) | W collisions, 0x80034B88 |
| +0x190..+0x198 | 3 x s32 | previous position | W 0x80034B88 |
| +0x19C..+0x1A4 | 3 x s32 | current position (world units) | W 0x80034B88 |
| +0x1D4..+0x1DC | 3 x s32 | **velocity** (per logic frame) | W `RacerMotion`, 0x8008CA8C |
| +0x1E0..+0x1E8 | 3 x s32 | wanted velocity: heading vector in the floor plane x speed | W `RacerHeadingVector` |
| +0x1F0 | u32 | floor block (chunk 0 block pointer) | W `RacerVsVolumes`; C `RacerFloorUpdate` |
| +0x1F4, +0x1F8 | u32 | contact block / volume pointers | W `RacerVsVolumes` |
| +0x200..+0x208 | 3 x s32 | floor normal (4096 = 1; z about -4096 on flat ground) | W SDK 0x80049D54; C `RacerHeadingVector` |
| +0x210 | u32 | contact kind; 2 and 3 halve the distance used for the bump sound (?) | C `RacerUpdate` |
| +0x218 | u32 | collision result (1-3) (?) | W `RacerCollide` |
| +0x220..+0x22C | 4 x s32 | contact point and plane distance (?) | W `RacerVsVolumes` |
| +0x230 | s32 | **track distance** along the racing line (0 .. lap length) | W `RacerProgressUpdate` |
| +0x234 | s32 | best track distance this lap | W `RacerTrackNodeUpdate` |
| +0x238 | s32 | lap start time (0x7FFFFFFF = not started) | C `RacerLapDone` |
| +0x23C | s32 | last lap time | C `RacerLapDone` |
| +0x240 | s32 | best lap time (0x7FFFFFFF = none) | C `RacerLapDone` |
| +0x24C + 4n | s32 | lap times (game mode 3) | C `RacerLapDone` |
| +0x259 | u8 | lap counting on (?) | C `RacerLapDone` |
| +0x25A | u8 | **lap number** | C `RacerLapDone` |
| +0x25B | u8 | laps completed | C `RacerLapDone` |
| +0x2D4 | s32 | collision response counter (?) | W 0x8008CA8C |
| +0x2E0 | u32 | floor cell pointer | W `RacerFloorUpdate` |
| +0x2E4 | u32 | model instance (s16 position at +0x18/+0x1A, heading at +0x10) | C `AiSteerToTarget`, `RacerUpdate` |
| +0x2F0..+0x2F8, +0x300 | 3 x s32, u16 | position and heading copy for the model | W SDK copy 0x8004A71C |
| +0x31C | u32 | state flags: bit 0 AI-driven (else `RacerHumanControl`), bit 1 touching another racer, bit 2 racer-vs-racer checks on, bit 3 on a floor grid, bit 4 skip surface, bits 6/8 racing when (flags & 0x140) == 0x40, bit 11 lap line crossed, bit 15 (0x8000) falling, bits 25-27 which probe touches a racer, bit 31 skip heading/progress steps | C/W several |
| +0x320 | u32 | more flags: bit 0 wobbly steering, bit 5 near a racer, bit 8 skip `RacerCollide`, bit 17 checked before 0x80029D48 (event 1-21 under the racer: pickups?) (?), bits 19-20 modify the speed (0x80092110) (?), bit 29 once-per-frame extra update 0x80093800 | C several |
| +0x328 | u32 | animation state word (?) | W 0x80038C64 |
| +0x336 | u16 | player/slot index | C `RacerUpdate` |
| +0x33C..+0x344 | 3 x s32 | model offset/size from the animation (?) | W 0x800363EC |
| +0x35C | s32 | vertical bounce speed (set to -1600 by an AI attack) (?) | C `RacerNearbyRacers` |
| +0x360, +0x364 | s32 | surface height values from the floor (?) | W `RacerSpeedUpdate` |
| +0x368 | u8 | movement mode 1-8 (jump table in `RacerSpeedUpdate`) | C |
| +0x36A | u8 | floor sub-cell (0-63) | W `RacerFloorUpdate` |
| +0x36B | u8 | controller config of the player (`PadConfig`); 2 skips a pad check | C `RacerUpdate` |
| +0x36E | u8 | collision flag (?) | W 0x8008CA8C |
| +0x374 | u8 | trigger code under the racer (0-63) | C `RacerSurfaceUpdate` |
| +0x375 | u8 | material index under the racer (chunk 14) | W `RacerSurfaceUpdate` |
| +0x376 | u8 | material of another contact (?) | C 0x80093634 |
| +0x37C | s32 | time of the last steering wobble | C `AiSteerToTarget` |
| +0x380 | s16 | steering wobble offset (+-170, 341, 512, 682) | C `AiSteerToTarget` |
| +0x382 | u16 | floor cell byte 5 (some states) | C 0x80093FD4 |
| +0x38C..+0x39C | 5 x s32 | last safe position + time (respawn point?) (?) | W 0x8008EDB0 |
| +0x3B4 | u32 | state for a 14-way switch (?) | C 0x80093B08 |
| +0x3BC | u32 | object followed in AI mode 4 (+4, +8 = x, y) | C `RacerAiControl` |
| +0x3C0, +0x3C4 | u32 | AI mode 6: argument and callback `fn(racer, arg, out_xy)` | C `RacerAiControl` |
| +0x3D8, +0x3E4 | 2 x (3 x s32) | left and right side points, 200 units from the centre, turned by the heading | W `RacerSidePoints` |
| +0x3F0 | s32 | which side point of the followed racer (AI mode 2) | C `RacerAiControl` |
| +0x414 | u16 | heading copy | W `RacerUpdate` |
| +0x41C..+0x420 | 3 x s16 | position (s16 copy) | W 0x80034B88 |

## How the speed works (`RacerSpeedUpdate` 0x8008FC5C, from 0x800901FC)

```
dt  = FixDiv(frame_ticks << 12, 0x28000)          // frame_ticks: u16 at 0x80079270
top = FixMul(P.scale, P.top)                       // +0x114, +0x124
if speed > top: speed = max(top, speed - FixMul(P.decel, dt))         // +0x14C
switch movement mode (+0x368):
  accelerating: if speed < top:
     speed += FixMul(P.accel * (4096 - speed*4096 / FixMul(P.scale, P.top2)) >> 12, dt)
```

The acceleration fades as the speed nears the top speed. The parameters come from the current
animation: `RacerSetAnim` 0x80038F3C is called with the straight or the turning animation of
the character (table at [0x80065440] +0xA0 / +0xA4), the turning one when
|wanted heading - heading| >= 226.

## How the AI steers

`AiAimRacingLine` takes the racing-line node +0xD0 (`NodeGet` 0x800294C4, chunk 9), adds a
random jitter (+0xF2/+0xF4) and stores the target (+0xE0/+0xE4). `AiSteerToTarget` computes
the wanted heading with `ratan2` (0x80049EC8), adds the wobble when +0x320 bit 0 is set,
stores the distance, then turns the heading towards it (0x80062CD0).

## Laps

`RacerProgressUpdate` computes the track distance (`NodeTrackDistance` 0x8002958C: node
distance minus the distance to the node, wrapped to the lap length at 0x80065358). Going from
the last 30% of the lap (> length - length*1228/4096) to the first 30% sets +0x31C bit 11 and
calls `RacerLapDone`, which stores the lap time (now - +0x238), the best lap and increments
the lap number. Game-wide records: EXE data 0x80065A0C +0x1C (best), +0x44 + 0x30 * player.
