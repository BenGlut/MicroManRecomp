# Race camera and joint rotation (read in batch 13)

Read from the code. Camera zones (chunk 5): `formats/tables.md`. "(?)" = role inferred from
where it is called, not confirmed in game.

## Camera state (EXE 0x8006FFAC)

| Address | What |
|---|---|
| 0x8006FFAC | current preset (0-11) |
| 0x8006FFB1 | 1 = cut (no blend) |
| 0x8006FFB8 + 0x1C * k | blend slot of the 8 blended camera values (k = 0-7), 28 bytes each (corrected in batch 49: the old `0x8006FFC8` is only the +0x10 field, the pending duration in ms, of slot 0) |
| 0x800700B0 + 36 * preset | preset records: target position (s32 x, y, z at +0, +4, +8), angles, distance, blend (`CameraPresetSetTarget` 0x800228F4) |
| 0x80070260 | world-to-view matrix of the world draw (`CircuitDrawVisible` 0x80027A68); batch 49: not `ModelListDraw`, which goes through `CameraMatrixSet` (0x800702A0 by default) |
| 0x800702A0 | world-to-view matrix multiplied into every mesh node (`NodeDraw`) |

`CameraPresetGet` 0x8002333C returns the preset; `CameraPresetSelect(preset, blend)`
0x8002334C sets it and gives the 8 values that blend time (0 = cut);
`CameraPresetSetTargetPos(preset, blend, position)` 0x8002315C moves a preset's target
(preset 6 blends in 300 ms outside the VS modes). `CameraPresetUpdate` 0x80022410 runs
every frame: presets 1 and 11 turn around the target (170 or 1024 per tick x frame ticks),
presets 6 and 9 take their angle and distance from the current camera zone (floor byte 4,
chunk 5), then 0x80021D88 blends towards the preset and the view matrices are rebuilt.

## Presets and where they are chosen

| Preset | Chosen by | Role (?) |
|---|---|---|
| 1 | | slow orbit (170 per tick): attract mode or replay (?) |
| 4 | no selector found (corrected in batch 49: `RaceViewCamera` only handles it when current) | behind the racer at 200 with the racer's heading (+0x13E) |
| 5 | PRERACE 0x800C48BC, 0x800C632C; `RaceViewCamera` | pre-race shot aimed at the racer |
| 6 | 0x800B09F4, PRERACE 0x800C7248 (750 ms) | zone camera framing several racers (`RaceViewCamera` case 6: centre of the human racers, 0x80096668) |
| 7 | 0x800B853C (500 ms) | the fly-by / path camera of a circuit object (batch 49: proven, see below) |
| 8 | 0x8009EFC8, 0x8009F400, 0x8009F9F4 (750 ms) | event shots, the same functions play racer animations at 10-15 fps (falls, hits (?)) |
| 9 | 0x8009BB70, `RacerPlaceOnTrack` 0x800A3320, 0x800A3A14 | the normal one-racer zone camera, set again after a respawn |
| 11 | 0x8009EE4C | fast orbit (1024 per tick): finish or win (?) |
| 0, 2, 3, 10 | | not chosen in the code read so far |

`RaceViewCamera` 0x80096D08 (once per view): stores the view centre (screen size / 2 at
0x800BDD24), then by preset: 5 aims at the racer position (+0x190), 4 places the chase
target and angles, 6 frames the human racers (VS modes or more than one human).

## For "Reforged"

- Wider or higher race camera: chunk 5 (zones, proven in game with `camera-zones`) for
  presets 6 and 9; preset 4's distance is the constant 200 at 0x80096DE4 / 0x80096E20.
- A free or cinematic camera: choose a preset with `CameraPresetSelect` and move its target
  with `CameraPresetSetTargetPos`; the 8 blended values give smooth cuts.
- A modern renderer gets its view from 0x800702A0 (world to view) each frame.

## Joint rotation (0x80048FAC, closes `animation.md`)

`RotMatrixYXZ(matrix, rx, ry, rz)` builds, from a 4096-entry sine table at 0x80017CC0, the
matrix `Rz(-rz) * Rx(-rx) * Ry(-ry)`: a vertex turns about Y, then X, then Z, by the negated
angles (4096 per turn; animation keys give 256 per turn x 16). `mm_model.rotate` now does
the same (test `JointRotation`); it used X, then Y, then Z, chosen by eye.

## Not read yet

The preset records in detail, `0x80021D88` (blend), the matrix rebuild, camera shake
(`CameraShake` 0x80023674) use, and the presets 0, 2, 3, 10.

## Screen scale (batch 27)

`CameraMatrixSet(m)` 0x80023628 loads into the GTE `m` (or the camera matrix 0x800702A0)
multiplied by a diagonal scale built from the vector at 0x80064C5C: every model and sprite
goes through it, so this vector is where a per-axis screen scale (aspect) is applied.
`CameraShake(duration, x, y)` writes the shake amplitudes (0x8007009C/9D), duration
(0x800700A4) and resets the elapsed time (0x800700A0); `RaceCameraShake(n)` takes them from
the table GAME.BIN 0x800BF0DC.

## Batch 49: the camera, complete

Everything below is read from the code (EXE unless a segment is named). "(?)" = inferred, not
proven. Constants quoted are small code or table constants, not data dumps. Closes the "Not
read yet" list above (blend, matrix rebuild, preset records, projection, shake, the fly-by).

Corrections to the text above: (1) blend slot k starts at 0x8006FFB8 + 0x1C * k, not
0x8006FFC8 (that is the +0x10 field of slot 0); (2) the 300 ms rule of
`CameraPresetSetTargetPos` / `CameraPresetMoveTarget` applies to the **Z component only**, and
only when the mode word 0x80065A10 (bits 6-8) is 2 or more, the preset is 6 and the requested
blend is not 0 (0x80023194..0x800231A4); X and Y use the requested blend; (3) presets 1 and 11
turn by `rate * frame_ticks / 1000` per frame (rate 170 or 1024, magic divide by 1000 at
0x800224E0..0x80022530, `frame_ticks` = u16 0x80079270), not "per tick"; (4) preset 4 is not
selected by `RaceViewCamera` (nothing selects it), and preset 7 is the path camera, not an
object close-up; (5) `GameStateWord` 0x80028790 is not a 2-instruction getter: see
"Projection".

### Preset record (0x800700B0 + 36 * preset, 12 records, ends at 0x80070260)

| Offset | Type | What | Proof |
|---|---|---|---|
| +0, +4, +8 | s32 | target position x, y, z (blend slots 2, 3, 4) | blend reads them 0x80022124, 0x800221B0, 0x80022238; `CameraPresetSetTargetPos` 0x8002315C writes them |
| +12 | s32 | copy of the first input word of `CameraPresetSetTarget` (not used by the blend) | 0x80022ABC; read back only by `E_80022AF0` (0x80022C10) |
| +16 | s32 | horizontal distance of the camera from the target (slot 5) | 0x80021ED0 (blend), `0x800219D4` uses it as radius |
| +20 | s32 | height of the camera relative to the target (slot 6) | 0x80021F58; `0x800219D4`: third offset component |
| +24, +26 | u16 | copy of the first two angles given to `CameraPresetSetTarget` (not used by the blend); the orbit presets pass them back | 0x80022AC0..0x80022ACC, 0x800224D8..0x800224FC |
| +28 | u16 | yaw, 4096 per turn (slot 7, wraps) | 0x80022A98..0x80022AB0; blend 0x80021FE0..0x800220B0 |
| +30 | | padding | |
| +32, +34 | s16 | **screen centre x, y** = GTE OFX / OFY of this preset (slots 0, 1); all 12 records start at (width / 2, height / 2) | `CameraInit` 0x80022C54 loop 0x8002305C; blend 0x80021DC0, 0x80021E48 |

Initial values (copied by `CameraInit` from three EXE tables at 0x80064C68 (+0..+8), 0x80064CF8
(+12..+20), 0x80064D88 (+24..+28), 0x80022F44..0x80022F8C): preset 0 target (8192, 8192, -4096)
and angles (715, 0, yaw 3050); presets 1, 2, 3 have fixed world targets (8192, 8192, 0),
(8192, 0, -8192), (8192, 8192, 0); 1 and 2 have distance 22282 and height 10403, 3 has height
32768; 5 has height 1638 and first angle 910; 8 and 11 have distance 1638
and height 1638; the rest are 0 (they are always filled by `SetTarget` before use). The initial
preset is 0 (`CameraInit` 0x80022FB8 stores 0 in 0x8006FFAC); no code selects 0 again.

`CameraPresetSetTarget(preset, blend_ms, angles s16[3], vector s32[3])` 0x800228F4 is a switch
on the preset (table 0x800633C8, 0x80022960..0x80022974):

| Presets | What it writes | Code |
|---|---|---|
| 0 | distance = FixMul(40, sin(angles[0])), height = FixMul(40, cos(angles[0])), yaw = angles[2] | 0x80022984..0x800229DC |
| 1, 8, 11 | yaw only (angles[2]); distance and height stay as they are | 0x8002297C |
| 2, 3, 4, 5, 6, 9 | distance = vector[1], height = vector[2], yaw = angles[2] | 0x800229E0 |
| 7, 10 | the vector is (target - camera): yaw = atan2(vector[0], vector[1]), distance = hypot(vector[0], vector[1]), height = vector[2] | 0x800229F0..0x80022A34 |

Each of distance / height / yaw is written only when it changed, and then sets the pending
blend duration of its slot to `blend_ms` (0x80022A44..0x80022AB0). `CameraPresetSetTargetPos`
does the same for x, y, z. `CameraPresetSelect(preset, blend)` 0x8002334C sets the preset, sets
the **cut flag** 0x8006FFB1 = (blend == 0) and the pending duration of all 8 slots = blend.

### The blend 0x80021D88 (`CameraBlendUpdate`, once per frame, called by `CameraPresetUpdate`)

The 8 blended values, as 28-byte slots at 0x8006FFB8 + 0x1C * k, all fixed point with 4
fraction bits (`value << 4`):

| k | Slot | Fed from | Meaning |
|---|---|---|---|
| 0, 1 | 0x8006FFB8, 0x8006FFD4 | record +32, +34 | screen centre x, y (GTE OFX / OFY) |
| 2, 3, 4 | 0x8006FFF0, 0x8007000C, 0x80070028 | record +0, +4, +8 | target x, y, z |
| 5 | 0x80070044 | record +16 | horizontal distance |
| 6 | 0x80070060 | record +20 | height |
| 7 | 0x8007007C | record +28 | yaw (kept in 0..0xFFFF and the blend takes the short way round, 0x80022020..0x800220B0) |

Slot layout: +0 acceleration, +4 velocity, +8 current value, +12 target value (re-read from
the record every frame), +16 pending duration in ms (consumed and cleared when a blend starts),
+20 mid time, +24 end time. Per frame the blend reads `ClockNow(1)`, stores the targets, and
starts a blend on every slot whose pending duration is positive (acceleration chosen to reach
the target, mid time = now + duration / 2, 0x80021DD0..0x80021E40 and 7 copies). `E_80021C30`
steps one slot: with the cut flag, no end time or past the end time the slot **snaps** to the
target (low 4 bits dropped); before the mid time it accelerates, after it it brakes to rest on
the target (a new deceleration `-v^2 / (2 * remaining)` is computed once at the mid time,
0x80021CAC..0x80021CF4), position += velocity * dt, velocity += acceleration * dt (time unit
ms * 4). The velocity survives a re-target, so redirecting mid-blend stays smooth. The exact
curve (parabolic ease in then brake) is read from the code, not measured in game (?). At the
end the blend clears the cut flag (0x800223E8) and stores the clock in 0x80070098.

### From the preset to the matrices (proven 0x800223A8..0x800223E4, 0x800219D4)

1. The blend builds a 32-byte struct on the stack from the slots (positions >> 4): target
   x, y, z, distance, height, yaw.
2. `0x800219D4(out, struct)` (`CameraPoseBuild`): offset = (distance * sin(yaw), distance *
   cos(yaw), height) (sine table 0x80017CC0, 4096 = 1.0, sin(a + 1024) = cos); pitch =
   atan2(distance, height) (0 = looking straight along the height axis, 1024 = horizontal);
   `out` is a MATRIX (s16 3x3 at +0..+0x10, s32 translation at +0x14..+0x1C) = `Rz(yaw) *
   Rx(pitch)` with translation **camera position = target - offset**. The z axis is the
   height axis (camera z = target z - height; in the zone cameras height > 0, so world up is
   -z (?)). Result in **0x800702C0** (camera to world).
3. `MatrixInverse` 0x800491B8 (cofactors / determinant, translation -R^-1 t) turns it into
   **0x800702A0** (world to view).
4. Back in `CameraPresetUpdate` (0x80022624..0x800226FC): for every preset except 1, 2, 3 the
   pair is copied: 0x800702A0 -> **0x80070260**, 0x800702C0 -> **0x80070280**. For presets 1, 2,
   3 the pair is rebuilt from **record 0** (0x800700B0, fixed, not blended) instead: the world
   draw and the culling then ignore the preset (never happens in the code read since nobody
   selects 1-3, (?) leftover).
5. Users: the world is drawn with 0x80070260 (`CircuitDrawVisible` 0x80027A5C scales it by the
   vector below); circuit blocks cull with 0x80070280 (0x8001CBF0); models, sprites and nodes
   call `CameraMatrixSet` (0x80023628: a0 = 0 means 0x800702A0) which multiplies a diagonal
   matrix of the **scale vector 0x80064C5C** from the left (`E_8001A9A0` ends in `MatrixMul`
   = a2 * a1, 0x8001AA6C: row scaling = screen-space scaling) and loads it into the GTE
   rotation.

### Who chooses a preset (all call sites of `CameraPresetSelect` read)

Constant arguments only: 9 (State 3 exit 0x8009BB70, `RacerPlaceOnTrack` 0x800A3320, State 56
0x800A3A14), 6 (State 20 0x800B09F4, PRERACE 0x800C7248, `CameraSwingToZone` 0x800971BC), 5
(PRERACE 0x800C48BC), 8 (States 50, 51, 52, 750 ms), 11 (`RaceEndTimer` 0x8009EE4C), 7 (path
camera 0x800B853C, 500 ms) and a restore of the remembered preset 4, 6 or 9 by the path camera
(0x800B87E0, 0x800B8910). **Presets 0, 1, 2, 3, 4 and 10 are never selected** by any call in any
segment (`funcs.py callers`, 14 call sites, all constant); 0x80021928 (`CameraPresetCycle`: next preset, skipping 7
and 10, 1000 ms blend except a cut into 4) and `E_80022AF0` (copy of a preset to another)
have no caller and no pointer to them in the data scanned. Preset 10 has the same vector mode
as 7 and no special case in `CameraPresetUpdate`: the natural free slot (see Reforged).

### `CameraPresetUpdate` details (0x80022410, called as `(1)` everywhere seen)

- Does nothing to the presets when the ms clock 1 is not running (0x80022440 -> 0x80022898),
  only the screen offset.
- First switch (0x80063368): presets 1 and 11 add `rate * frame_ticks / 1000` to the yaw of
  both records 11 and 1 (`SetTarget(11)` then `SetTarget(1)`, blend 0; rate 170 for 1, 1024
  for 11); presets 6 and 9 read the **current zone** (pointer 0x800700A8, set by
  `CameraZoneSetCurrent`) and call `SetTarget(preset, 2400, angles (0, 0, 2048 - zone yaw),
  vector (0, a, b))` = distance a, height b of the chunk 5 record (0x8002255C..0x800225E8,
  each frame; slots only restart when the value changed).
- Then `CameraBlendUpdate`, then the second switch (matrix copy above).
- **Screen offset and shake** (0x80022738..0x800228C8): `dx, dy` come from the shake (below); the
  centre is the blended slots 0 / 1 (>> 4) when the argument is non-zero (always, in every
  call seen) or the static halfwords 0x800700AC / 0x800700AE otherwise; `GteSetScreenOffset(cx +
  dx, cy + dy)` (0x8001AC04) sets OFX / OFY.

### Camera shake application

`CameraShake(duration_ms, ax, ay)` 0x80023674 stores ax, ay as signed bytes at 0x8007009C /
0x8007009D, the duration at 0x800700A4 and clears the start time 0x800700A0. Each frame
(0x80022748..0x80022820): the start is latched on the first frame; past start + duration the
shake is cleared; else `p = (now - start) * 4096 / duration`, `k = FixMul(4096 - p, 4096 - p)`
(quadratic decay), `dx = FixMul(rand1, k) * ax >> 12`, `dy` the same with ay and another random
number `rand = ((0x8004A09C() >> 2) & 0x1FFE) - 4096`. So the shake is a **screen-space pixel
jitter of OFX / OFY** that decays over the duration; it does not move the 3-D camera, so it
survives any change of the matrices. `RaceCameraShake(n)` (0x800B3C20) takes (duration, ax,
ay) from the table GAME.BIN 0x800BF0DC.

### Camera zones for presets 6 and 9 (zone use proven)

`CameraZoneSetCurrent(zone*)` 0x80023668 stores the pointer of the chunk 5 record (8 bytes:
s16 a, s16 b, u16 yaw) in 0x800700A8; callers: `RacerPlaceOnTrack` 0x800A3314, State 56
0x800A39F8, State 20 0x800B0984, 0x800969F0 (per view), PRERACE 0x800C845C. Preset 6 and 9
then take **distance = a, height = b, yaw = 2048 - yaw** every frame with a 2400 ms blend, so
the zone change blends over 2.4 s (matches `formats/tables.md`; proven by the code path above).
The target of presets 6 and 9 is set by the race code with `CameraPresetSetTargetPos` (9: the
racer, 6: the human racers' centre, `RaceViewCamera`).

### The fly-by is a path camera object (not a script engine)

`E_80025328(msg)` 0x80025328 is a **message post**, `E_800253A4(channel, filter, node)`
0x800253A4 registers a listener and `E_800252AC` 0x800252AC builds the id -> channel byte
table 0x80074FEC from the cumulative counts at 0x80064FB0 (15 channels; **channel 12 = ids
21-26**, channel 11 = ids 18-20). A message is a word `filter << 16 | id`; every listener of the
id's channel whose filter is 0xFFFF or equal to the high half gets `node+4 = msg` (returns
whether anyone got it). A listener node is `{next, message, filter}`.

The camera listens through the object created by GAME.BIN `G_800B86C4` 0x800B86C4 (a circuit
object: u16 path index, s16 speed, u16 filter in its descriptor; allocates 176 bytes with
`0x800B92C0(13, 176)`, registers its node at +60 on channel 12 with the filter, stores the path
pointer 0x80076108[index] at +88, speed at +160, filter at +12). Possibly circuit object type
13, which every circuit has (?; `formats/tables.md`). It is updated by `0x800B8440` every
frame; messages seen in its jump table (0x80085778, id - 22):

| Id | Name (mine) | Effect | Posted by |
|---|---|---|---|
| 22 = 0x16 | start | if the current preset is 4, 6 or 9 remember it in +172 bits 6-11; init the path state at +76 (`E_800283D8`, position 0); **`CameraPresetSelect(7, 500)`**; state (+172 bits 0-5) = 2 (playing); speed = +160, or +160 / 8 when the top-level state is 56; sets 0x800702E0 = this object | State 3 `0x03E80016` (0x8009BB08), State 56 (0x800A3A4C, 0x800A3AA8) |
| 23 = 0x17 | end | `0x800B88C8`: if the current preset is 7 restore the remembered one (blend +168) and clear the state | State 3 `0x03E80017` when a button is pressed or the preset is no longer 7 (0x8009BB60, 0x8009BBC4) |
| 24 = 0x18 | pause | state 2 -> 3 | no poster found |
| 25 = 0x19 | resume | state 3 -> 2 | no poster found |
| 26 = 0x1A | rewind | `0x800B8798`: restore the remembered preset, re-init the path at 0, remembered preset = none (12), and with filter 1000 a 500 ms restore blend, then place the camera on the first key (`0x800B8840`) | State 56 `0x03E8001A` (0x800A3A74) |

The filter **1000 (0x3E8)** is the intro / ending path (State 3 and 56 use it); in state 56 the
objects with another filter are cleared (0x800B8474..0x800B849C). While the state is 2, each
frame: `PathAdvance(state, speed, 0, 1)`; end flag 0x8000 -> end; tag bit 0x80 on a crossed key
-> state 3 (pause cue) and the position saved at +84; then `0x800B8840` places the camera:
`PathEvalPair` (0x800285B4) gives the camera point A and the look-at point B,
`CameraPresetSetTarget(7, 500, angles, B - A)` (vector mode) and `CameraPresetSetTargetPos(7,
500, B)`: so preset 7 = target B, camera A.

**Path data (chunk 19, proven by the handler)**: the chunk handler table at 0x800650AC (index =
chunk id; chunk 18 = 0x80029910 matches `formats/tables.md`) gives chunk 19 -> `E_80028320`
0x80028320: up to 4 blobs, each `{u32 size (including itself), payload}`; pointers in
0x80076108[4], count at 0x80076118. A path payload is `{s16 key count, s16 (?), keys}` with
**36-byte keys** (single curve) or **68-byte keys** (the camera uses the dual form: position
curve at +0, look-at curve at +32). A key curve is 4 vectors of `{s16 x, y, z, pad}`: P0 and
three polynomial coefficients; `PathEval` (0x8001AC78 single, 0x8001AC6C dual with byte offset
a3 = 0 / 32) evaluates, per axis, `P(u) = P0 + V8 * s + V24 * s^2 + V16 * s^3 / 16` with `s` = the
fraction of the position in 1/1024 (`u = (pos & 0xFFF) >> 2`), where V8, V16, V24 are the
vectors at key offsets +8, +16, +24 (arithmetic of 0x8001ACB8..0x8001AD3C, shifts 6, 4, 14 and
16) and also writes a derivative (second output; not checked (?)). The position is fixed
point 20.12 (key index = >> 12). The u16 after the curves is the key's **tag**, OR-ed into the
result of `PathAdvance` (0x800280CC) for every key crossed; the camera tests 0x80 (pause). End
modes (argument 3 of `PathAdvance`, 0x80028140..0x800281FC): 0 clamps at both ends, 1 wraps
around, 2 and 3 bounce (the direction word at +4 flips); every crossing of an end ORs 0x8000
into the result. The camera object uses mode 0 and ends on 0x8000. Keys are advanced by
`delta` per call (the camera passes its speed, no time scaling: per frame).

Note for `race-states.md` (not edited): "scripted camera `E_80025328(0x03E80016)`" there is a
message post (filter 1000, id 22 = start), and its open question 4 (cues 0x03E80016, 0x03E80017,
0x03E8001A = start, end, rewind of the intro / ending path camera) is answered above.

### Projection, screen size (answers `hud.md`)

- **Screen size**: `SetVideoMode` 0x80047C3C stores width and height in 0x80079258 /
  0x8007925A (0x80047C88, 0x80047C8C) from the table at 0x80068AAC (`{w, h}` per mode, stride
  4): modes 0-9 are 256, 320, 384, 512, 640 wide at 256 lines then at 512 lines. Boot and the race
  call `0x80048774(3, 1)` (0x800471AC): **mode 3 = 512 x 256**, so the width is 512 and the
  height **256**, not 240 (the FMV players of INTRO and SCRIPT call it with other modes and
  come back to 3). The video-mode table has 640 x 256 at mode 4.
- **Projection**: the GTE H register is set only by `GteSetProjection(ofx, ofy, H)` 0x8001AC00
  (`ctc2 a2, $26`, then falls into `GteSetScreenOffset` 0x8001AC04): boot 0x80047204 with H =
  **512** (immediate at 0x800471D8), and `ProjectionSetup(size*, H)` 0x80028790 (see below)
  with H = 512 from `G_800A2FB8` (0x800A3068), `PreraceInit` (0x800C2170) and
  `PreraceDrawScene` (0x800C7E84), and **H = 96** for the first call of `PreraceDrawScene`
  (0x800C7E4C). H is kept as a halfword at 0x80076140. OFX / OFY are set per frame by
  `CameraPresetUpdate` as above (centre + shake). (The circuit block code 0x8001CBB0
  temporarily sets H = 1, OFX = OFY = 0 and restores them, 0x8001CC70..0x8001CF38.)
- **`ProjectionSetup(size*, H)`** at **0x80028790** (renamed from `GameStateWord`: it runs to
  0x80028C44 with the only `jr ra` at 0x80028C40, the two instructions at 0x80028790 are the
  mode word load hoisted above the prologue, and all 6 callers pass a size pointer and H):
  `GteSetProjection(w / 2, h / 2, H)`, then builds, from (w / 2, h / 2, H), the scale vector
  and a margin (56 in the modes 0 and 1 = the VS modes, else 0, 0x800287C0..0x800287D4), the
  view-frustum angles and 8 corner rays, 4 near and 4 far (tables at 0x80076164 and 0x80076184, with a guard
  band of 2337 / 2048 pixels and a far distance 0x5000 read from 0x80065098) divided by the
  scale vector (0x80028BDC..0x80028C1C): this is the **culling frustum** used by
  `CircuitDrawVisible` and the block code. Purpose of each table entry: (?).
- **`CameraInit`** 0x80022C2C (called once by `PreraceInit`, 0x800C2180): clears every slot, loads
  the 12 records from the 3 tables, sets every record's screen centre to (w / 2, h / 2), preset
  0, cut flag 1, then computes the **scale vector** and calls `ProjectionSetup`.
- **`CameraSetAspect(wide, aussie)`** 0x800234D4 (called after `CameraInit`, by `PreraceInit`
  0x800C2198, `G_800A2FB8` 0x800A3034 and 0x8009DA8C): stores `wide` in 0x8006FFB0; `V0 =
  FixDiv(w * (wide ? 0x9000 : 0x3000), h * (wide ? 0x10000 : 0x4000))` = **(w / h) * 2304 when
  wide, (w / h) * 3072 otherwise** (512 x 256: 4608 = 1.125 or 6144 = 1.5); V1 = |V1| (4096);
  both stored negated, or **both positive when `aussie` is set** (the image is then turned
  over 180 degrees (?), the argument is `FeatureOn(8)`, which the secret screen of
  `frontend.md` names AUSSIE MODE, text 97 (?)); then `ProjectionSetup(0x80079258, [0x80076140])`.
  **`wide` is the WIDESCREEN option byte (state +0x3AE = 0x80065DBA)**: read by `G_800A2FB8`
  (0x800A3030), `PreraceInit` (0x800C2194) and the options copy 0x800C120A (0x8009DA88). So the
  game already has a native widescreen mode: the same 512 pixels are stretched over 16:9 and
  x is compressed by 3/4 (anamorphic), vertical FOV unchanged.
- **Field of view** (GTE: `sx = OFX + H * X / Z`, X scaled by `V0 / 4096` first): `tan(half
  horizontal) = (w / 2) / (H * |V0| / 4096)` and `tan(half vertical) = (h / 2) / (H * |V1| /
  4096)`. In the 4:3 mode: 256 / (512 * 1.5) = 1/3 (36.9 degrees total) horizontally and 128 /
  512 = 1/4 (28.1 degrees) vertically; the widescreen option gives 256 / (512 * 1.125) = 0.444
  (47.9 degrees) horizontally.
- Other users of the draw area size: `E_800234D4`, `CameraInit`, `RaceViewCamera` (centre
  stored at 0x800BDD24 / 0x800BDD26) and every HUD function (`hud.md`), so they follow a
  changed size word.

### Other camera functions read (all in the rows file)

`CameraScreenCentreSet(x, y)` 0x80023598: sets every record's centre and slots 0, 1 at once
(no blend); callers `G_800A2FB8` 0x800A301C and PRERACE (0x800C5E4C, 0x800C6388, 0x800C7280).
`CameraPresetSetScreenOffset(preset, blend, s16[2])` 0x800230F4 (callers: race states 20, 50, 51,
52, `RaceEndTimer`, 0x800969F0). `CameraPresetMoveTarget(preset, blend, delta)` 0x80023220 (target
+= delta, same 300 ms rule, caller 0x800A1528). `E_80023430` 0x80023430 returns the third
column of 0x800702C0 (the camera z axis in world space) (caller `RacerVsVolumes`).
`E_80023498` returns the current record's centre (caller `CameraSwingToZone`).

### For Reforged

**Wider FOV (same aspect)**
- Lower H: the immediates `addiu a2, zero, 512` at EXE 0x800471D8, and `addiu a1, zero, 512` at
  GAME 0x800A3068, PRERACE 0x800C2170 and 0x800C7E84 (leave 0x800C7E4C = 96). H is stored at
  0x80076140 and re-used by `CameraSetAspect`, `ProjectionSetup` recomputes the cull frustum,
  so nothing else needs to change. H = 384 gives 47.9 x 36.9 degrees (4:3), H = 341 about 53 x 41.
  Objects shrink and perspective is stronger; the HUD does not depend on H.
- Or keep H and pull the camera back: chunk 5 (a, b) for presets 6 / 9 (distance and height of
  the zone, `formats/tables.md`). Preset 4's constant 200 (0x80096DE4, 0x80096E20) sits in a
  branch for a preset nobody selects, so it has no effect.

**Widescreen aspect**
- Native: the menu OPTIONS > GRAPHICS OPTIONS > WIDESCREEN (also in the pause menu) sets the option byte 0x80065DBA (batch 60, `frontend.md`); or set it to 1 before `CameraSetAspect` runs
  (or force the `wide` argument): V0 becomes 4608 (x scale 1.125), V1 stays 4096.
- Arbitrary aspect A (display) with a render width w: `V0 = 4096 * (w / h) / A`; patch the
  constants of `CameraSetAspect`: wide branch `lui a2, 1` (0x800234F8), `ori v1, zero, 0x9000`
  (0x80023500), other branch `addiu a2, zero, 16384` (0x80023504), `addiu v1, zero, 12288`
  (0x80023508); `V0 = (w / h) * v1 * 4096 / a2`. The vector itself is at 0x80064C5C (s32 x, y, z;
  only the low 16 bits are used, 0x8001A9A0), `V0` at 0x80064C5C, `V1` at 0x80064C60, `V2`
  (4096) at 0x80064C64. After writing it, call `ProjectionSetup(0x80079258, H)` (0x80028790) so
  the cull frustum follows.
- Real extra pixels (true widening instead of stretching): raise the width halfword 0x80079258
  (hud.md: HUD scales with it), then call `CameraScreenCentreSet(w / 2, h / 2)` (0x80023598),
  `GteSetProjection` / `ProjectionSetup` for OFX, and `CameraSetAspect` (V0 uses w / h
  automatically). Video mode 4 is 640 x 256: changing the `addiu a0, zero, 3` at 0x800471AC to 4
  (and the FMV return calls INTRO 0x800857DC / 0x8008592C, SCRIPT 0x8008841C) would give 640
  wide on the real hardware path (not tested here (?)). The guard band (2337 / 2048 pixels) already
  covers the extra width for culling.

**Free camera**
- Matrix level (independent of presets, recommended): after `CameraPresetUpdate` has run
  (hook its return, 0x800228C8 `jal GteSetScreenOffset` is the last call), write the pose
  MATRIX **0x800702C0** (camera to world: s16 rotation at +0..+0x10, s32 position at +0x14, +0x18,
  +0x1C), call `MatrixInverse(0x800702A0, 0x800702C0)` (0x800491B8), then copy both pairs
  (0x800702A0 -> 0x80070260, 0x800702C0 -> 0x80070280) as 0x80022654..0x800226FC does. World
  draw reads 0x80070260, culling 0x80070280, models and sprites 0x800702A0 (all through the V
  scaling). The pose convention is `Rz(yaw) * Rx(pitch)`, position = target - (d sin yaw, d cos
  yaw, h), pitch measured from the height axis, z = height axis.
- Record level (keeps blends and shake): select preset **10** (never selected, vector mode, no
  special case in `CameraPresetUpdate`), stop the game from reselecting (hook
  `CameraPresetSelect` 0x8002334C, 14 instructions, to ignore calls while the free camera is on), and each frame write the record
  0x800700B0 + 36 * 10 = 0x80070218: +0 / +4 / +8 target (0x80070218, 0x8007021C, 0x80070220),
  +16 distance (0x80070228), +20 height (0x8007022C), +28 yaw (0x80070234) and set the cut flag
  0x8006FFB1 = 1 so the slots snap. Distance and height give the pitch (atan2(distance,
  height)), so pitch and zoom are not independent; (a, b) = r * (sin p, cos p).
- The screen centre and shake (OFX / OFY) are separate (slots 0 / 1 and 0x8007009C..), so a
  free camera keeps shake by leaving them alone.
- Path cameras (fly-by, state 56 loop) use preset 7 and `CameraPresetSetTarget(7, ...)`; a free
  camera must also hold off messages 22 and 26 (or ignore preset 7) in those states.

### Open questions (batch 49)

1. Unit of `frame_ticks` (0x80079270): ms or 1/40 s units (the orbit rates 170 / 1024 per 1000
   ticks depend on it).
   **Answered, milliseconds (corrected: see drawing.md batch 51 and racer-physics.md batch 63; read, not run):**
   `FrameFlip` stores `ClockNow(0)` now minus the previous value into `FS+0x24` (0x800481BC..0x80048208). `ClockNow` is the
   game's ms clock (every timeout written as 1000 / 3000 / 5000 goes through it; the tick routine 0x8004A6C4..0x8004A714
   has a mode where the clock is `0x8007926C * 20`, i.e. 20 ms per PAL vsync). One logic frame at 25 Hz is 40 ms, hence
   `dt = ticks * 4096 / 40` (40 = one frame); the orbit rates are per 1000 ms. The 20 ms-per-vsync reading of the
   alternate mode is (?).
2. Meaning of record +12 / +24 / +26 beyond being copies; why presets 1-3 rebuild from record 0.
3. Who posts ids 21, 24, 25 on channel 12 (pause / resume cues of other path objects), and whether
   the path camera object is circuit object type 13.
4. Chunk 19: header halfword at +2 (the object divides it by 30), tag bits other than 0x80
   (pause), the second output (derivative) of `PathEval`, the meaning of each key in the real
   circuits (not read from the disc here).
5. Exact purpose of each ProjectionSetup table entry (0x80076164 / 0x80076184).
6. AUSSIE MODE = `FeatureOn(8)` and its on-screen effect (signs of V0, V1 only read).
7. 640 x 256 as a boot mode: untested; `E_80048774` also writes display-environment
   words (0x80079260, 0x80079262, ...) that were not followed.

**Seen in game (2026-12-03):** with the WIDESCREEN byte at 1 the scale vector reads (-4608, -4096), at 0 (-6144, -4096): the wide picture is the normal one squeezed to 3/4 horizontally (`reforged-hooks.md`, "Verified in game so far").

**Chase camera mod (2026-12-03):** `mods/plugins/mmr_camera.c` (package `mmr.camera`, off by default, experimental) selects preset 4 instead of 9 / 6 in one-player races; seen working in game (`reforged-hooks.md`).
