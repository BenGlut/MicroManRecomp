# How a racer drives (GAME.BIN, read in batch 3)

Field offsets are racer offsets (`racer-struct.md`). P = racer +0x108 (motion block).
`dt = FixDiv(frame_ticks << 12, 0x28000)` = 4096 * ticks / 40, ticks = u16 at 0x80079270.

## 1. Input -> intent

`RacerHumanControl` (0x80090F3C) and the steering code read **actions**, not buttons
(`PadAction(player, action, edge)` 0x8002E500):

| Action | Use | Where |
|---|---|---|
| 2 | accelerate -> move mode 1 | `RacerHumanControl` |
| 3 | brake / reverse -> move mode 2 | `RacerHumanControl` |
| 4 | back, in the trigger-3 zone -> mode 2 (?) | `RacerCollide` |
| 5 | analog steering (signed), only when the player's analog option is on (bit per player at EXE 0x80065A0C +0x3A0) | `RacerTurn` |
| 6 | analog forward/back (signed) | `RacerCollide`, `RacerHumanControl` (0x8002E720) |
| 7, 8 | steer left / right | `RacerTurn` |
| 9, 10 | read at the start of `RacerHumanControl` (?) | |
| 11 | held: steering skipped this frame (?) | `RacerHumanControl` |

No action -> move mode 8 (coast). `RacerSetMoveMode(racer, mode)` 0x80039204 stores the mode
in +0x368, the previous one in +0x369, and resets P+0x2C to 4096 for mode 1. The AI sets mode
1 itself (always 1 in the demo).

## 2. Turning (`RacerTurn` 0x8008EFB0)

```
maxTurn = FixMul(P.turnRate +0x13C, dt)             // ~69 per logic frame in the demo
human:  left -> heading += maxTurn, right -> heading -= maxTurn, turn speed +0x15C = +-maxTurn
        analog: heading -= (stick*32 * maxTurn) >> 12
        +0x320 bit 0 ("confused") swaps left and right
AI:     diff = wanted +0xEC - heading; heading moves by at most maxTurn towards it;
        if |diff| > max(FixMul(FixMul(4096 - speed/scale, 0xA000), maxTurn), 6*maxTurn)
        move mode 2 (brake) is set: the AI brakes into the turn
both:   +0x320 bit 25 turning left, bit 26 turning right
on a moving floor (+0x31C bit 4): heading += platform angle +0x1CC - last one +0x140
state 5 (slide): heading turns 34 per frame towards the floor slope (normal +0x200/+0x204)
```

An "auto heading" mode (+0x3AC != 0, target +0x3B0, reversed by 2048 when +0x3B2) turns
towards a fixed heading; it is set from the analog option (0x80039650, 0x800366BC).

## 3. Speed (`RacerSpeedUpdate` 0x8008FC5C)

Speed +0x120 rises towards `top = FixMul(P.scale +0x114, P.top +0x124)` with an acceleration
that fades near the top, and drops by P.decel +0x14C per dt above it (`racer-struct.md`).
The parameters come from the circuit's race settings (chunk 18, `formats/tables.md`), applied
every frame by `RacerApplyTuning(racer, factor)` 0x80038F3C:

```
scale +0x114 = settings[1] (base top speed) * factor * playerFactor     // also +0x11C
accel +0x130 = turnRate +0x13C = settings[4] * factor * playerFactor
+0x12C = settings[5] * factor * playerFactor;  +0x148 = settings[6] * 2 * factor * playerFactor
factor = settings[40] (straight) or settings[41] (turning), adjusted per player; per circuit, not constant: chunk 18 of the 41 circuits read from the disc gives [40] = 3072-4710 and [41] = 2048-4505 (3276 / 2867 is just one circuit's pair, e.g. GREENHOU, HANDHURD; the EXE default record 0x80065364 is all zero) (corrected: see ai.md open question 4)
playerFactor = EXE 0x80065D78[slot]: 4096, or settings[35] (AI speed factor) for AI racers in
               game mode 2 (+409 with option 7), set at race start by 0x800395A4
```

Demo (GREENHOU, all AI): scale 1701, top 4096, accel 69, decel 163, turn rate 69.

## 4. Velocity and grip (`RacerMotion` 0x800971F0)

```
forces P+0..8 cleared, then filled by 0x80033320, 0x800B89D0, 0x800334B8 (gravity, pushes?)
wanted velocity +0x1E0 = heading vector in the floor plane * speed   (RacerHeadingVector)
wanted += forces; velocity +0x1D4 += forces
locomotion state +0x17C:
  0, 3, 9  on the ground (0 in the demo):
     diff = wanted - velocity
     if (|diff| < P.gripLimit +0x128 and not bumped this frame (+0x36E == 0))
        or material byte 6 == 255 (chunk 14 record of +0x375):
         velocity = wanted                                      // full grip
         skid level = 0
     else:                                                      // skidding
         skid level (+0x320 bits 19-20) = 3 / 2 / 1 / 0 for |diff| / gripLimit > 12 / 9 / 6
         speed moves towards 0 by P.skidLoss +0x150
         velocity += normalize(diff) * P.grip +0x144             // limited correction = drift
  1        floating: velocity xy moves 10% towards wanted, z bobs towards +0x1B0 - 2048 with a
           ripple from the position and a random term (water?) (?)
  2        velocity xy moves 20% towards wanted, x0.95 when faster than wanted
  4        jet-ski: splash (effect 65) on the ground from z speed 738 when material byte 15 < 255
  5        slide down the slope; trigger 49 enters it (model animation 48), leaving resets 0
  6        hop: velocity set to 819 along the heading, vertical speed -1536 - random
           (`RacerJump` 0x80092C78)
  7        slowed: velocity xy moves 50% towards half the wanted velocity
  8        floating at a surface: 5% towards wanted, z bobs towards +0x22C - 640, z x0.95
```

Grip limit and grip come from the floor under the racer: the surface step 0x800932D4 writes
+0x128 and +0x144 (demo: 183/159 on one surface, 170/148 on another); materials
(chunk 14, f1-f3) feed them.

## 5. Racer against racer (`RacersCollidePairs` 0x8008CA8C, called once by `RaceUpdate`)

For each pair (i, j) closer than radius_i + radius_j (+0x160; distances to every racer are
kept in +0x338 + 4 * slot by 0x80038B38):

```
n = normalize(pos_j - pos_i)
if the normal speeds approach: swap the normal components (equal masses) and push both
apart by the overlap; deltas are summed per racer and applied after the loop
bump meter +0x2D4 += 2 * min(impact, 1024)  (decays 6 per frame)
+0x36E = 1 (bumped this frame: the next RacerMotion uses the skid path)
if both racers have +0x31C bit 18, neither bit 23, and one meter >= 4096 (the knock threshold is the meter 4096; 700, or 1800 with option 6, is the push strength: corrected, see collisions.md batch 45): that racer is knocked: hit by +0x2B4 / hitter +0x2B8, kind +0x2D8 = 32/33/34 (from the
relative heading of the two root-node matrices, `RacerRootMatrix` 0x80039040), end time
+0x2DC = now + 200; the human control plays the animation of the same number (32-34)
```

## 6. Order inside one logic frame

`RacerUpdate`: probes -> side points -> control (target, speed, turn, progress, wanted
velocity) -> `RacerCollide` (world, BSP) -> `RacerMotion` (grip, velocity) -> floor ->
surface (grip values for the next frame) -> model. Then `RaceUpdate`: pairs, laps.

## Changing the handling (what to patch)

| Want | Field or code |
|---|---|
| faster / slower racers | `make_mod --edit race-tuning --set speed=N` (per circuit; proven: x1.5 gives +23% mean speed) |
| quicker acceleration and sharper steering | `--set accel=N` (one value drives both) |
| stronger / weaker AI | `--set ai=N` (4096 = same as the player) |
| one racer only (handicap) | EXE 0x80065D78[slot] after race start (proven live: x2 doubles its stats; the AI then overshoots corners) |
| more or less drift | grip limit +0x128 and grip +0x144 (surface step 0x800932D4, materials) |
| softer racer bumps | radius +0x160; knock threshold = bump meter >= 4096 (`slti` at 0x8008CF00 / 0x8008CF3C); 700/1800 at 0x8008CEF0 / 0x8008CEF4 is the knock push strength, not a threshold (corrected: see collisions.md batch 45) |

## 7. Pushes (forces P+0..8, read in batch 4)

`RacerMotion` clears the force sum then adds three sources, in this order:

| Function | Source |
|---|---|
| `RacerZonePushes` 0x80033320 | circuit push zones: objects of kind 12 found by the object walk 0x80052470 with the callback 0x8003282C; each zone has a per-player mask (+2) and flags (0x100: keep the strongest only, 0x2000: needs +0x31C bit 20); needs +0x31C bit 22 |
| `RacerObjectPushes` 0x800B89D0 | moving objects of type 22 in the list at [0x80064F5C]: `ShapePushOut` 0x80032A10 of the racer sphere (position +0x190, radius P+0x30 = +0x138) against the object's shape (+76) |
| `RacerExternalPush` 0x800334B8 | +0x3C8..+0x3D0, filled by other systems during the frame |

## 8. World collision (`RacerVsVolumes` 0x8008746C, 4740 instructions, mapped in batch 4)

Called by `RacerCollide` with the racer's +0x184 block (offsets below are racer offsets).

```
start: contact kind +0x210 = 0; if the racer stood on a floor last frame (+0x218 bit 1, not
       kind 3 there), remove the part of velocity +0x1D4 and wanted velocity +0x1E0 that goes
       into the floor normal +0x200 (keeps -40: the racer stays pressed on the ground)
motion of this pass = velocity * frame factor, clamped to 245 units (long moves = sub-steps)
before the volumes: the moving objects (list 0x80064F5C): the racer stands on one and is carried
       with it, or side probes test its walls; a node without polygon tree is one box
a wall found restarts the pass, twice at most
for each volume of the current block (table +0xAC, count at the volume count):
   type 3: turned rectangle (one face, constant normal 0x80084BC4 turned by the record's matrix);
           flag 0x80 of the record's +6 = a floor, else a wall; material +0x20C from the record (+0x30)
   type 2: plane -> normal +0x200, contact volume +0x1F0
   type 5: turned box, type 4: upright box -> SegmentVsBox; hit from above = a floor;
           contact point and plane distance +0x220..+0x22C
   type 1, 6, 7: BspWalk over the probe segments, ContactNormal -> +0x200; polygon trigger
           and material: PolyTrigger 0x80093DD0 (poly +0x1E & 0x3F),
           PolyMaterial 0x80093DDC ((poly +0x1E >> 6) & 0x3F)
results: position +0x184 corrected, floor block +0x1F0, contact volumes +0x1F4/+0x1F8,
         contact flags +0x218 (bit 1 on a floor, bit 3 ...), kind +0x210 (walls only,
         see below), material +0x20C/+0x20D
```

Contact kind +0x210 (corrected in batch 51; it was read as wall / underside / floor before): it is set by **wall** contacts only.
The code takes the dot of two unit vectors in the ground plane (both with z = 0): the wall normal (n.x, n.y) and the velocity turned
by 90 degrees (-v.y, v.x). Between -3686 and 3686 = 1, the wall is met head-on; >= 3687 = 2 and <= -3687 = 3, the wall is grazed on
one side or on the other (which one is left is not settled). A box side is always 1. This is why the bump vibration is halved for 2 and 3.
A floor contact is bit 1 of the flags +0x218, not a kind.

The demo racers hit a type-2 plane and the type 1/6/7 trees every logic frame (write trace:
0x80089CFC, 0x8008A478, 0x8008AC48). Not read in detail: the slide along walls after a hit,
the step-up rule, flags 0x80 / 0x10 of the records.

Not read yet: the
trigger-3 zone in `RacerCollide` (heading faces down the slope, actions push the velocity
sideways, 80% damping) (?).

## Addendum (batch 47): locomotion states, corrections

Full table, writers and constants: `locomotion.md`. Corrections to the text above:

- Section 4 / `racer-struct.md` +0x17C named the states from the code shape. They are: 1 bee flight
  (FLYONBEE; not "floating / water"), 2 skateboard (SK8BOARD; not "catch-up"), 3 wheeled vehicle
  (RAMPSTEP, TURBOTUR; not just "ground"), 4 jet-ski (JETSKI; not "splash"). The state is set at race
  start from the circuit's vehicle selector (PRERACE 0x800C1F44-0x800C1FF8 -> game state +0xC bits
  5-8 -> `RacerReset` 0x80035974-0x8003599C). 5 slide (trigger 49), 6 hop (set by the shrink
  power-up, `ShrinkEffectUpdate` 0x800AFB88), 7 slowed (power-up 2), 8 float (power-up 3, not "a
  surface"), 9 giant (power-up 0) are as before except the writers of 6 and 8.
- The "+0x35C ... -1536 - random for a hop" line: the hop state 6 is the shrink power-up, not a
  generic hop; state 6 forces speed 819 and a jump every frame.
- `collisions.md` (`RacerJump` row): the animation by state is 0, 1, 6-9 -> 5, 2 -> 77, 3 and 4 -> 68,
  5 -> 50, not "0-1 -> 77 or 68".
- `power-ups.md` addendum: the word `E_80039988` reads for states 2, 3, 4, 7 is at 0x8006828C, not
  0x80068174.
- Gravity was not listed: 6021 per second, added to velocity z and wanted z off the floor except in
  states 1 and 8 (`RacerHumanControl` 0x80091268, 0x80091284; AI `G_80093ED4` 0x80093F7C, 0x80093F98).

## Batch 63: the racer update core, frame by frame

Read in this batch (GAME.BIN unless noted): `RaceUpdate` 0x800A3E1C, `RacerUpdate` 0x800982D4, `RacerHumanControl`
0x80090F3C, `RacerSpeedUpdate` 0x8008FC5C, `RacerTurn` 0x8008EFB0, `RacerCollide` 0x8008BFC8 (world driver part),
`RacerSurfaceUpdate` 0x80093470, `RacerFloorUpdate` 0x80094010, `RacerGravity` 0x80093ED4, `RacerHeadingVector`
0x8008DEF0, the grip branch of `RacerMotion` 0x800971F0, and the 18 functions of the racer path that were below
`understood` (list in the last section). "(?)" = inferred. Units: velocity is world units per second: the world
driver moves the racer by `VecScale(velocity, ticks*4096/1000)` = velocity x 163 / 4096 per 40-tick logic frame
(0x800890C8-0x80089118; `VecScale` EXE 0x8001A60C is `a*b>>12`), motion per pass clamped to 245 units (0x8008912C-0x8008913C).
`ticks` = u16 at 0x80079270 (40 = one logic frame); `dt = FixDiv(ticks<<12, 0x28000)` = 4096 at 40 ticks.

### 1. Order of one logic frame (proof addresses)

`RaceUpdate` (0x800A3E1C), after `StateMachineTick` 0x800A3EC0:

| # | Step | Address |
|---|---|---|
| 1 | for every racer `RacerProgressUpdate` (track distance, laps). **It runs before `RacerUpdate`**, not after the pair test | 0x800A3EE8-0x800A3F08 |
| 2 | `RaceAverageProgress` (G_800A26CC): mean race distance of the racing racers into 0x80065D9C | 0x800A3F0C |
| 3 | if the race-running byte 0x800BE428 is set: game mode 3 (time trial) = `RacerUpdate` of one racer (state +8 bits 12-15) then `GhostStep`; every other mode = `TargetMarksAge`, `RacerUpdate(slot)` for all racers in slot order, `RaceItemEvents` for all, `G_800B6530` | 0x800A3F18-0x800A4000 |
| 4 | `RacersCollidePairs` (racer against racer), always | 0x800A4008 |

`RacerUpdate(slot)` (0x800982D4), one racer:

| # | Step | Address |
|---|---|---|
| a | `PadConfig` -> +0x36B | 0x80098310 |
| b | start boost: `now - [0x80065D60] < 1000` and +0x320 bit 29 clear -> `RacerStartBoost`, then set bit 29 | 0x80098330-0x8009836C |
| c | only if `(+0x31C & 0x140) == 0x40` (racing): `RacerProbeSegments`, `RacerSidePoints`, then `RacerAiControl` (bit 0 set) or `RacerHumanControl` (section 3) | 0x80098370-0x800983BC |
| d | `RacerCollide(racer, ticks)` (argument: the frame ticks 0x80079270; in game mode 3 a value derived from byte 0x80079278). Steps d-f are all skipped when +0x320 bit 8 is set | 0x800983C0-0x80098424 |
| e | bump vibration: contact kind +0x210 != 0 -> `RacerRumble(level)` from |velocity|, halved for kinds 2/3: 1000-1600 level 0, 1601-2200 level 1, >= 2201 level 2 | 0x80098428-0x800984A8 |
| f | `RacerMotion` + `RacerModelTilt` + heading copy to the model (+0x2E4 +0x10), skipped when the floor trigger +0x374 is 3 and locomotion is not 6 | 0x800984AC-0x800984E8 |
| g | `RacerFloorUpdate`, `RacerSurfaceUpdate`, `RacerModelOrient`, `E_80038B38` (distances to the other racers) | 0x800984EC-0x80098504 |
| h | pickup events under the racer `0x80029D48` when +0x320 bit 17 (mode flag 0x400 or game mode 4), then +0x320 bit 18 cleared | 0x80098528-0x800986F4 |
| i | tail, also when not racing: `RacerPauseOwnerClaim` (pause owner), and in game mode 2 a request of event 44 to the racer's control state when `RacerIsRacing` and byte 0x800BE444 >= 3 (meaning (?)) | 0x800986F8-0x800987CC |

Inside step c, the human path (`RacerHumanControl`) is, in order: `RacerTrackNodeUpdate`, `RacerNearbyRacers`;
pad actions 9/10 (jump button); the **jump state machine** (+0x358); **gravity**; `RacerSpeedUpdate`; `RacerAnimUpdate`; pad
actions 2, 4, 3 and the analog axis; stick-steer set-up (+0x3AC); `RacerTurn` unless action 11 is held or +0x31C bit 31;
**move mode** from the inputs; `RacerHeadingVector` (wanted velocity) when the racer is on the floor or in locomotion 1/8 and +0x31C bit 29 is clear
(0x80091530-0x80091574); 0x8003976C (heading copy to the object at +0x30C, +0x58); +0x31C bit 24 (control locked) set -> mode 8 (0x80091584-0x80091598).
The AI path (`RacerAiControl`) has the same steps with a target instead of pads (`ai.md` section 1). Earlier text in
section 6 above ("Then RaceUpdate: pairs, laps") is therefore wrong on the laps: progress is updated at the start of the next
`RaceUpdate`, before the racers move.

Inside `RacerSurfaceUpdate` (0x80093470): trigger code -> +0x374 (priority below), material -> +0x375 / +0x376, then
`RacerCellSpeedHint` (0x80093654), `RacerTriggerUpdate` (0x8009365C), `RacerSurfaceGrip` (0x80093664),
`RacerAiSpeedZone` (0x8009366C). So the grip values written in frame n are used by `RacerMotion` of frame n+1.

### 2. Roles established in this batch

| Function | Role | Proof |
|---|---|---|
| `RacerTriggerCode` 0x80093C88 | trigger code under the racer -> +0x374: contact polygon (+0x1FC) `PolyTrigger`, else floor polygon (+0x1F4), else volume byte +0x20D, else the floor cell trigger pattern (not on +0x31C bit 4); a contact polygon trigger 48 or 30 overrides | 0x80093C9C-0x80093DB8; same code inline at 0x80093484-0x80093598 |
| `RacerCellSpeedHint` 0x80093FD4 | +0x382 = floor cell byte 5 on a floor grid (+0x31C bit 3), else 0 | 0x80093FD4-0x80094004 |
| `RacerAiSpeedZone` 0x80093688 | AI only: floor cell byte 5 -> move mode through the table 0x80085368 (21 entries): 17 -> 8 coast, 18 -> mode 3, 19 -> mode 4, 20 -> mode 5, all others -> 1; control states 21/22 force 1; +0x320 bit 10 (set by `RacerSpeedUpdate` when the zone speed is reached, 0x8009091C) clears the mode back to 1 (?) | 0x800936A0-0x800937E8, table words |
| `RacerSurfaceGrip` 0x800932D4 | material effect, section 4 | 0x800932F8-0x80093464 |
| `AiFollowFloorDirection` 0x8008E488 | the old name `RacerRespawnFacing` (`ai.md`) is wrong: wanted heading +0xEC = floor arrow direction, then the heading is turned towards it; skipped on trigger 31 when the random byte +0x36F >= 100 | 0x8008E4A4-0x8008E56C |
| `RacerAnimUpdate` 0x800915C8 (was `RacerKnockAnimUpdate`) | chooses the rider animation each frame: jump table 0x80085240 by +0x17C; knock kind +0x2D8 is the animation number until +0x2DC; speed < 160 -> animation 1, < 640 -> 2, else 3 (on foot); the skateboard jump (`RacerJump`) fires here when animation 77 reaches track 1 | 0x80091620, 0x800917AC-0x800917F0, 0x800917FC-0x80091858, 0x80091F3C |
| `RacerTrailEmitterAttach` 0x80092110 | dust / skid smoke emitter at +0x3A4, argument = skid level (+0x320 bits 19-20); see below | 0x80092124-0x80092330 |
| `RacerSplashRelease` 0x80093C34 | frees the emitter at +0x3A4 unless locomotion 4 | 0x80093C44-0x80093C6C |
| `RacerStartBoost` 0x80093800 | see section 4 | 0x80093818-0x8009399C |
| `RacerIsRacing` 0x800A2D88, `RacersStillRacing` 0x800A2214, `RaceAverageProgress` 0x800A26CC | "racer counts as racing": control state info bit 2 (`race-states.md`), then +0x31C bit 6, with a mode filter when byte 0x80068A9C is non-zero (mode 3: bit 6; else 1 if state +4 bits 13-16 >= 2 or game mode 0) | 0x800A2DA0-0x800A2E10, 0x800A2280-0x800A22F0, 0x800A272C-0x800A279C |
| `RacerEmptyHookA/B` 0x80093C2C, 0x80093C80 | empty functions (`jr ra; nop`), called at 0x80092E54 (`RacerJump`) and 0x80090FE0 | disassembly |
| `WakeTrailAttachOrFeed` 0x80094670 | jet-ski wake effect 67 attach / feed | 0x80094680-0x800946E8 |
| EXE 0x8002A2C8 (`RacerPlaceAtPoint`) | sets +0x320 bit 31 (start boost allowed): humans always (0x8002A408-0x8002A414), AI from a table bit | 0x8002A3A8-0x8002A414 |

`RacerTrailEmitterAttach(racer, level)`: runs when the locomotion state is not 5, the circuit is not 17 (`CircuitCurrent`),
+0x31C bit 2 is set and speed (+0x120) >= 480; creates the emitter with `0x800313C4` (stored at +0x3A4, owner = racer position
+0x184); level 1/2/3 sets three sizes 819 / 901 / 983 and three 204, and links the **slip direction** +0x170..+0x178
(zeroed on creation) so the smoke leaves along it; level 0 links nothing. `RacerSpeedUpdate` calls it with the skid level
only while skidding (+0x320 bits 19-20 != 0, not +0x320 bit 27, state not 23) with move mode 1 or 8 or locomotion 3
(0x80090254-0x800902DC), and with 0 from the run cases. So **+0x3A4 is the emitter pointer, not a "slip direction wanted"**
(`racer-struct.md`); `RacerMotion` writes +0x170.. only while it is non-zero.

### 3. Input to intent (human), corrections to section 1

- Pad actions read in `RacerHumanControl` (0x800912C0-0x80091330): 2 -> `s4` accelerate button, 4 -> `s5` brake button, 3 -> signed
  axis (`s3 = -action3`: negative action = forward), then `0x8002E720(pad)` = control scheme (1 = analog). Move mode
  (0x800913E8-0x800914D0): accelerate (mode 1) when `s4` or `s3 > 0`; brake (mode 2) when `s5` or `s3 < 0`; neither -> coast (8).
  Section 1 above lists action 3 as "brake" and 4 as the trigger-3 zone back key; both are read here as stated.
- **Stick-steer mode**: with the analog option bit (EXE 0x80065A0C +0x3A0, per player) and the analog scheme, a digital left /
  right press (`E_80039650`) gives normal steering (+0x3AC = 0); otherwise +0x3AC = 1 and `E_800366BC` (EXE 0x800366BC)
  builds the target heading +0x3B0 from the stick (actions 5 and 6, x32, both negated, turned by rows built from the camera
  record 0x800702C0: s16 pairs +0/+2 and +6/+8 each normalised, and (0, 0, -4096); read from the C of batch 11) and
  stores the **stick magnitude (0-4096) in +0x3B2** (`racer-struct.md` calls it a "reversed flag": wrong; +2048 is added to
  the target when the player record +0x3C == 2 and the 16-bit length is positive). `RacerTurn` turns the heading towards +0x3B0 by at most the turn rate
  (0x8008F638-0x8008F6D8; error stored in +0x3AE); `RacerHumanControl` then drives by the heading error: error < 512 ->
  accelerate and P+0x2C (+0x134, the second top speed factor) = the stick magnitude (speed follows the stick), 512-1649 ->
  coast, >= 1650 -> brake (0x80091448-0x800914A8). Stick centred and heading on target -> `RacerHeadingSnapToLine`.
- **Jump** (`+0x358` phase, +0x35C vertical speed, +0x168 counter): idle phase 0 -> pad 9/10 pressed, +0x16C == 0, locomotion not 1/6/8: move
  mode 6 with `+0x35C = -2560 - (+0x168)`, phase 1, +0x320 bit 24 cleared (0x80091044-0x800910AC); in phase 1 on the way up
  (`vz < 0`) releasing the button cuts the jump: vertical velocity and wanted z x1228/4096 and `+0x35C = -960` when
  `-2239 <= vz < -1920`, otherwise x1638/4096 and `-1600` (0x800910B0-0x80091124); phase 3 resets when the button is released.
  A variable jump height. `RacerSpeedUpdate` then runs `RacerJump(+0x35C)` when the mode is 6 on the floor (0x8008FFF4-0x80090034).
- **Gravity**: off the floor (+0x31C bit 3 clear) and locomotion not 1 or 8: `FixMul(6021, ticks*4096/1000)` (the `/1000` is
  the multiply by 0x10624DD3 at 0x80091258-0x80091278) added to velocity z (+0x1DC) and wanted z (+0x1E8) = 239 per 40-tick frame
  (z up is negative; jump -2560 -> apex about 544 units (?, computed 2560^2 / (2*6021))).

### 4. Formulas and constants

**Speed** (`RacerSpeedUpdate`; P = +0x108, `top = FixMul(P.scale +0x114, P.top +0x124)`), move mode jump table 0x80085220:

| Mode | Rule | Address |
|---|---|---|
| any | `speed > top`: `speed = max(top, speed - FixMul(P.decel +0x14C, dt))` | 0x800901FC-0x80090248 |
| 1 accelerate | if `speed < top`: `speed += FixMul(FixMul(P.accel +0x130, 4096 - speed*4096 / FixMul(scale, +0x134)), dt)` | 0x80090314-0x800903B0 |
| 2 brake | `speed -= FixMul(P.decel, dt)`; when `speed <= P.decel` it becomes 0. **There is no reverse gear**: speed never goes below 0 here (the skid code does allow a negative speed) (?) | 0x800903B8-0x80090508 |
| 3 / 4 / 5 | slow zone: target = `FixMul(race settings [1], 1024 / 2048 / 3072)` (25 / 50 / 75 percent of the base top speed); above it `speed -= FixMul(decel x f, dt)` with f = 1 (mode 3), settings [30] = 3072 (mode 4), settings [31] = 2048 (mode 5) (values read from every circuit: 3072 and 2048); at or below the target the code **sets speed = target** and +0x320 bit 10 (read as written, (?): this raises a slower racer) | 0x80090524-0x80090924, 0x80090538 (1024), 0x800906B0 (2048), 0x800907E0 (3072), 0x800906D0, 0x800907F8 |
| 8 coast | `c = FixMul(P.accel, 2048)`; `speed > c`: `speed -= FixMul(c, dt)`, else 0: coasting brakes at half the acceleration | 0x80090928-0x8009096C |
| 6 hop, 7 | no speed rule here (6 runs `RacerJump`) | table 0x80090970 |

Modes 3-5 are produced only for the AI (`RacerAiSpeedZone`, section 2): floor cell byte 5 = 18 / 19 / 20 are **AI corner speed zones**
(also 17 coast, 23 no catch-up in `AiCatchUpFactor`). Per-circuit race settings (chunk 18) seen on all 41 circuits: [30] = 3072, [31] = 2048,
[7] decel 81-409, [8] skid speed loss 0 or 40, [5] grip limit start 110-311, [6] grip start 90-327 (min-max over the 41 circuits, read from the disc).

**Turning** (`RacerTurn`): human `maxTurn = FixMul(P.turnRate +0x13C, dt)` per frame, independent of speed (so the turn radius
grows with speed); AI turns towards +0xEC at the same rate; stick mode above; state 5 slide 34 per frame; from rest in
locomotion 2/3/4 (on the floor, steering, racing): `|velocity| < 819` -> velocity += 81 along the heading and speed = |velocity| + 81
(0x8008F0B4-0x8008F198). Bits +0x320 25/26 = turning left / right (0x8008F700-0x8008F728); **bit 16 is set when no steering
is applied** (0x8008F72C-0x8008F738) and cleared while turning (the earlier "was turning" reading was inverted (?)).

**Wanted velocity** (`RacerHeadingVector`): `h = (sin heading, cos heading, 0)` (table 0x80017CC0, cos = +1024) projected onto
the floor plane (floor normal +0x200 on a floor grid, else the model's up axis) and normalised, times speed (x4/3 in locomotion 8)
-> +0x1E0 (0x8008DF0C-0x8008E02C).

**Grip and drift** (`RacerMotion` 0x80097404-0x80097610, constants in `locomotion.md` 2.1): while `|wanted - velocity| < gripLimit
(+0x128)` and the racer was not bumped (+0x36E) the velocity snaps to wanted (full grip, skid level 0); otherwise the speed loses
P.skidLoss (+0x150; it also moves towards 0 from a negative speed) and the velocity moves by exactly `+0x144` along
`normalize(wanted - velocity)`; skid level (bits 19-20) = 3 / 2 / 1 for `|diff| / gripLimit` above 12 / 9 / 6
(0xC000, 0x9000, 0x6000 in 4096ths). Material byte 6 = 255 disables skidding on that surface (0x800974B8-0x800974C0). Derived (?): the wanted
velocity turns by `speed * 2*pi * maxTurn / 4096` per frame, so with turn rate 69 the skid starts when
`speed * 0.106 > gripLimit`: at limit 183 about 1730 (the demo cruises at 1200-1400, below it).

**Surface** (`RacerSurfaceGrip`): record = chunk 14 entry of +0x375 (16 bytes; offsets 6, 7, 15 read here):
`+0x128 = FixMul(+0x12C, (rec[6]<<12)>>7)`, `+0x144 = FixMul(+0x148, same)` (rec[6] = 128 is neutral; of the 556 records on the 41 circuits 301 are 128, 243 lie in 90-140, 11 in 200-250, one is 255 = untouched), `+0x114 = FixMul(+0x11C, ((256 - rec[7])<<12)>>7)` (rec[7] = 128 neutral on 541 records,
150 / 160 / 200 / 250 on 15: slower ground; 255 = untouched). A record with byte 15 != 255 (0 on 18 records, 2 on 5, 255 on 533) touched on a
floor grid is **remembered for 3000 ms** (+0x400 = now + 3000, +0x320 bit 9, +0x377 = material): its rec[6] keeps applying even
over other floors until the timer ends (0x800933D8-0x80093454, 0x80093324-0x80093368). Bytes 8 and 9 of the record (byte 8 is 25 on 4
records, byte 9 is 100-200 on 26) are not read by any function of this path.

**Walls**: contact kind 1 (wall, from `RacerVsVolumes`) costs **25 percent of the speed once per frame**: `speed = FixMul(speed, 3072)`
(`RacerCollide` 0x8008C7D0-0x8008C7EC, immediate at 0x8008C7E8). The slide along the wall itself is inside `RacerVsVolumes` (not read; it removes
the velocity part into the contact plane when starting on a floor, 0x80088FE8-0x8008905C, keeping -40). With +0x31C bit 21 set a wall
contact at |velocity| >= 410 plays an impact particle / sound by the contact material (+0x376) and, for humans, rumble
of strength `150 * |v| / base top speed (+0x11C)` (byte, 200 ms, `0x8003917C`; `RacerSpeedUpdate` 0x8008FFC4-0x8008FFF0); that code changes no velocity. Racer against racer: `racer-physics.md` 5 and `collisions.md`.

**Landing**: when the wanted vertical speed (+0x1E8) > 2048 on touching the floor in locomotion 2, 3, 4 or 7 (or animation 5 track 2)
dust effect and, for 2, sound 13312 (0x80090104-0x800901F4). Nothing else slows a landing in the speed code; the floor contact removes the
vertical velocity (`RacerVsVolumes`, 0x80088FE8).

**Start boost** (`RacerStartBoost`): needs +0x320 bit 31 (humans: always; AI: bit 0 of a table halfword at 0x8006544C
indexed by marker byte 15 and formation index, EXE 0x8002A3B8-0x8002A414). `RacerStartBoostLevel` gives 0-2. Level 1: speed =
`FixMul(+0x114, 1433)` (35 percent, 0x80093850-0x80093854); level 2: speed = `+0x114`, i.e. the full scale (0x8009385C-0x80093868); wanted
velocity is rebuilt and copied into the velocity (0x80093870-0x80093890); level 0: speed and both velocities = 0 (0x80093980-0x80093998). Emits the exhaust
particle (life 750 ms at 0x800938B8) and rumble 31 / 32 for humans.

**Floor probe** (`RacerFloorUpdate`): probes a point 40 units off the racer position in z (0x80094070); no floor found -> `RacerFallOut(racer, 0)`;
a returned floor distance below -57 clears +0x31C bit 3 (0x800940EC-0x80094108; sign as returned by 0x800278AC).

### 5. Constants a tuning mod changes (new ones; the rest in `locomotion.md` section 5 and the batch 3 table)

| What | Value | Where |
|---|---|---|
| wall speed loss | x0.75 (3072) per wall frame | GAME 0x8008C7E8 |
| start boost level 1 speed | 1433 (35 percent) | GAME 0x80093854 |
| AI slow zones | 1024 / 2048 / 3072 of base top speed; settings [30] / [31] | GAME 0x80090538, 0x800906B0, 0x800907E0; chunk 18 words 30, 31 |
| coast braking | acceleration x 2048 / 4096 | GAME 0x80090930 |
| jump cut (button released early) | x1228 and -960, x1638 and -1600 | GAME 0x800910DC-0x800910F8, 0x80091108-0x80091120 |
| jump speed | -2560 minus counter (+0x168) | GAME 0x80091084 |
| gravity | 6021 (4 sites) | GAME 0x80091268, 0x80091284, 0x80093F7C, 0x80093F98 |
| stick-steer thresholds | 512 (accelerate), 1650 (brake) | GAME 0x80091464, 0x8009148C |
| surface grip scale | record byte 6, speed record byte 7, 3000 ms memory | chunk 14, GAME 0x80093400 (`addiu v0,s3,3000`) |
| skid smoke minimum speed | 480; sizes 819 / 901 / 983 | GAME 0x80092170, 0x800922B0-0x800922D8 |
| drift | settings [5] [6] [8] per circuit, materials (rec 6, 7), skid thresholds `locomotion.md` | chunk 18, chunk 14 |
| floor contact lost | distance below -57 | GAME 0x800940F0 |

### 6. Corrections to earlier text

- `racer-physics.md` section 6 / `game-structure.md`: `RacerProgressUpdate` runs before the racers move (section 1 above), and in game mode 3 only one racer
  (plus the ghost) is updated, `RacersCollidePairs` still runs.
- `racer-struct.md`: +0x3A4 is the dust / smoke emitter pointer; +0x3B2 is the stick magnitude; +0x382 is floor cell byte 5 every frame on a floor grid (not "in some states");
  +0x320 bit 16 is "not steering"; action 3 is a signed axis, action 4 the brake button.
- `ai.md` open question 6: `RacerRespawnFacing` = `AiFollowFloorDirection`, the AI floor-arrow follower (renamed in `symbols.toml` already).
- `race-states.md` (`0x80093800` row): the setter of +0x320 bit 31 is EXE 0x8002A408-0x8002A414 (humans; the `lui v1,0x8000` is at 0x8002A40C, the `or` at 0x8002A410, the `sw` at 0x8002A414) and 0x8002A3F0-0x8002A404 (AI, from the table).

### 7. Open questions

1. Which AI racers get the start boost: the table at EXE 0x8006544C (halfword +4, bit 0) was not decoded.
2. Consumer of 0x80065D9C (average race distance): no read found.
3. Byte 0x80068A9C in the "is racing" filter, and what state +4 bits 13-16 count.
4. Floor cell byte 5 on the circuits: which cells carry 17-20 and 23; life cycle of +0x320 bit 10; whether "speed = target" in modes 3-5 really lifts a slow racer.
5. `RacerVsVolumes` slide rules after a wall hit (only the 25 percent speed cost is read), step-up rule, record bytes 8-9 of chunk 14 (not read by this path).
6. `G_80086828` 0x80086828 (called by `RacerCollide`): eases the three model tint bytes +0x308..+0x30A (0-96) towards a value from +0x318; 0 on trigger 6; meaning of +0x318 (height above the floor (?)).
7. Whether a reverse gear exists elsewhere (nothing in the move modes lowers speed below 0 except the skid branch).
8. `RacerHeadingSnapToLine` conditions beyond the call site; the second node +0xD8 meaning.
9. `RacerAnimUpdate`: 722 instructions, only the structure and the speed / knock / jump branches were read.
10. `E_80039650`'s player record field +0x3C (control scheme) values 0/1/2 and the +0x3B2 +2048 case.

## Batch 73

The eight GAME.BIN leftovers of batch 71 (0x80086828, 0x8008BE7C, 0x8008D2BC, 0x8008DB34, 0x8008DB6C, 0x8008DCD8, 0x8008F7D0, 0x80086580), read in full. Seven are `understood`; **0x80086580 is not a function** but the body half of `HudChallenge` (73.P5).
Rows of the batch (applied to `symbols.toml` after review; the EXE part is in `exe-sweep.md` batch 73), every pc a start of `g.starts('GAME.BIN')`. No game data is quoted.

### 73.P1 Results

| Address | Name | | Role (proof) |
|---|---|---|---|
| 0x80086828 | `RacerShadowTintUpdate` | U | called by `RacerCollide` at 0x8008C874 (when the racer is not in the "just placed" branch that writes 96 to the three bytes, 0x8008C860-0x8008C870). Eases racer bytes +0x308, +0x309, +0x30A (all three get the same value, 0..96) toward a target: 0 without a floor block (+0x1F0 == 0) or when +0x318 > 0x7FFFFF (0x80086840-0x80086864); 48 in locomotion state 1 (0x80086870-0x80086880); 0 when the trigger byte +0x374 is 6 (0x80086888-0x80086890) or the floor polygon (+0x1F8) trigger (`PolyTrigger`) is 6 or 3 (0x80086898-0x800868D4); else 96 - abs(+0x318 x 96 / 2048) (0x800868D8-0x8008690C). Step = (target - current) / 8 in state 1, / 4 otherwise, clamped to 0..96 (0x80086910-0x8008696C) |
| 0x8008BE7C | `WorldSphereProbe` | U | `(pos*, vel*)`: fills the scratch collision block 0x800786E4 like a racer block: position x 32 (0x8008BE9C-0x8008BEC8), velocity +80 = `VecScale(vel, 0x19A41)` (x 25.6), radius +104 = FixMul(race settings +0x50, 2560, or 5120 with `FeatureOn(10)`) (0x8008BECC-0x8008BF08), previous / target positions copied (+12, +24), +36..+76 zeroed, flags +148 cleared (0x8008BF4C-0x8008BFA8); `RacerVsVolumes(block, 40)` through the private-stack trampoline 0x80062C94; returns block +140 (contact kind) != 0. **No caller anywhere** (EXE, overlays, modules); `PowerUp2EffectUpdate` inlines the same set-up (0x800AF26C-0x800AF354) with radius 0 |
| 0x8008D2BC | `SegmentVsBox` | U | 73.P2 |
| 0x8008DB34 | `RacerVsVolumesRun` | U | `(block, ticks s16)`: `0x80062C94(RacerVsVolumes, [0x80063334], block, ticks)`; caller `PowerUp2EffectUpdate` 0x800AF368 with the block 0x800786E4 and the elapsed time since the last call |
| 0x8008DB6C | `GroundCellProbe` | U | `(out*, pos*, locoState)`: stack block with position = pos x 32 (0x8008DB98-0x8008DBF4), `RacerVsVolumes(block, -1)` (the -1 selects probe mode: block field 404 := 0x7FFFFFFF at 0x800874D4); state 1 raises the probe by 40960 (1280 units, 0x8008DC1C-0x8008DC34); out = settled position >> 5; then `FloorCellInBlock(floor block +108, pos, 0)` and, when that finds nothing, `FloorFind(pos, 0, 0, 0)`; returns the floor cell. Callers `RacerPlaceOnTrack` 0x800A3290 and 0x800A32F0, `State20Enter` 0x800B0958, `CameraZoneAimBlend` 0x80096CA4 (out 0, state from racer +380) |
| 0x8008DCD8 | `TextRollDraw` | U | 73.P3 |
| 0x8008F7D0 | `RacerHeadingSnapToLine` | U | 73.P4 |
| 0x80086580 | body of `HudChallenge` | - | 73.P5 |

### 73.P2 `SegmentVsBox(pos*, move*, box*, ext*)` (callers in `RacerVsVolumes`: 0x80088C84 the box of a moving object's node without polygon tree, 0x80089E48 volume type 5, 0x8008A034 volume type 4)

* Box: s16 min at +0..+4 and max at +8..+12 in either order (the compares at 0x8008D2D8 / 0x8008D358 / 0x8008D3D4 swap them); each axis is grown by the absolute value of the 4th argument component (a signed vector). The end point q = pos + move must lie strictly
  inside the grown box on all three axes (0x8008D450-0x8008D4C8) else the function returns 0 and changes nothing.
* The entry face is the smallest signed distance of the **start** point (pos before the move): x low (1), x high (2), y low (3), y high (4), z low (5), z high (6) (0x8008D4D0-0x8008D544). pos then becomes pos + move (0x8008D548-0x8008D574) and the jump table 0x80084BD0 (6 words) picks the face code.
* Per face (x low shown, the others are the same code on another axis and side): if the extent component of that axis is negative **and** its magnitude is larger than both others (0x8008D5A0-0x8008D628), pos.axis = face + 8 (inside, high faces -8), the move component is reflected with factor 409 (0.1) and the result is 2; otherwise
  pos.axis = face - 4 (outside, high faces + 4), the move component is replaced by -FixMul(abs(component), 2048) (restitution 0.5, `FixMul` 0x80019CC0) and the result is 1 (0x8008D654-0x8008D684).
* Use: `RacerVsVolumes` rotates the extent into the box frame (0x80088C48-0x80088C74); the third caller passes z = -(radius / 2) (block +104 / 2, 0x8008A000-0x8008A030). A result 2 sets the contact normal (0, 0, -4096) (block +112, +124, +128, +132) and flag bit 1 of block +148 (on a floor) at 0x80088D4C-0x80088D78 = **a floor contact from the top face**; result 1 stores contact kind 1 (wall) in block +140 (0x80088D7C; where its normal comes from was not followed). This is the box part of the step-up / slide rule left open in section 7 item 5.

### 73.P3 `TextRollDraw(reset, font)` 0x8008DCD8 and state +8 bit 23

`RaceDraw` calls it every frame at 0x800A4378, inside the block gated by **state +8 bit 23** (set by the FRONTEND menu clock after 1 799 999 ms = 30 minutes of menu time, `intro-script.md` 3.1; this answers its open question 3). The same block draws a 24-pixel bar at
the bottom of the screen (`RectFill`, 0x800A4310-0x800A4360). (Just before the gate, 0x800A4224-0x800A42F4, `RaceDraw` also draws two sprites and a text 172 for 500 ms of every second, clock test at 0x800A4298; that part is not under the bit 23 test and was not read further.) The roll: the pointer table 0x800BD8A8 (125 entries, ending at the first pointer outside the image;
a one-character line (a caret) is not drawn and acts as a blank line); y position u16 0x800BDA98 is reset to the screen height - 1 (word 0x8007925A) when `reset` is not 0 (the byte 0x800BE450 is 1 in the image, cleared after the call at 0x800A4380, and nothing else
writes it); every call draws the lines that are inside the screen (y < height and y > -step) with `DrawText` (centred on width / 2, flags 18, colour word 0x80068B28), step = line height (`0x80054178` on a 3-character string at 0x800851E0) + 2; then, when `ClockNow(2)` is not 0, y -= (ClockNow(0) - last) / 10 (multiplier 0x66666667 at 0x8008DE74), with
y -= 1 when `last` is 0, and `last` (0x800BDA9C) = ClockNow(0). It returns 1 when no line was drawn and 0 otherwise. The look of the lines (names) suggests a **credits roll (?)**, an Easter-egg-like reward for leaving the game on the menu for half an hour; no text is quoted here.

### 73.P4 `RacerHeadingSnapToLine(racer)` 0x8008F7D0 (answers open question 8 of section 7)

Conditions, in code order: halfword +0x322 bit 0 (= +0x320 bit 16, "not steering", 0x8008F7F8-0x8008F804); line nodes +0xD0 (current / aimed) and +0xD8 both different from -1 (0x8008F80C-0x8008F814), `NodeGet` of both (0x8008F81C-0x8008F82C) and the halfword +6 of the first node not 0 (0x8008F834);
the line yaw `Atan2(dx, dy)` of node(+0xD0) - node(+0xD8) is stored in +0xEC (0x8008F85C-0x8008F870), so **+0xD8 is the other end of the segment** (the node the racer came from (?)). The unit normal (dy, -dx, 0) is built (0x8008F874-0x8008F884) and the racer position (+0x184.. >> 5) is projected on it;
`|n . (node(+0xD8) - position)| > 0x1FFFFF` (512 units in 4.12 dot units) returns without change (0x8008F90C-0x8008F948). The allowance is 30 x the turn per frame: (+0x13C x byte 0x80079278 / 16) / 10 x 30 (0x8008F94C-0x8008F9BC). `0x80062CD0` wraps both angles to 12 bits and moves the first within 2048 of the second. If `|yaw - heading +0x13E|` is below the allowance the heading is set to the line yaw (0x8008F9C0-0x8008F9CC), else the reversed yaw (+2048) is tried with the
same test (0x8008F9D4-0x8008FA10). Caller `RacerTurn` 0x8008F748 (stick-steer mode, heading error 0 and the stick centred).

### 73.P5 `0x80086580` is the body of `HudChallenge`

`HudChallenge` 0x80086570 has a four-word entry (`lui`, `lh -28072`, `nop`, `mult a1, v0` at 0x80086570-0x8008657C) that falls into the frame setup at 0x80086580; the `mflo` at 0x800865A8 reads that multiplication. The body calls `HudLapCounter`, `HudRaceTime`, `HudRankRow` for each rank and `HudRacerPanel`
(batch 71 rows already describe `HudChallenge`). The symbol `G_80086580` should be removed or merged (same pattern as 0x80029890 / 0x800298A0): 0x80086580 is not a function start.

### 73.P6 Other answers

* Section 7 item 6 (`G_80086828`): **+0x318 is the plane distance of the contact** (collision result +168, copied by `RacerCollide` at 0x8008C774-0x8008C780 together with the contact point +156..+164 that becomes the translation of the sprite node, 0x8008C75C-0x8008C76C). The three bytes are colour bytes of the part record at +0x2EC used by the
  sprite node +0x30C made in `RacerCreateFromDescriptor` (`exe-sweep.md` batch 73.8): the node sits on the floor contact and fades with the height, so the sprite is probably the **blob shadow (?)** of the racer; the target is 0 on trigger 6 / 3 floors (no shadow there) and the fade ends at a plane distance of 2048.
* `RacerVsVolumes` second argument: `ticks` s16; 40 = one logic frame; -1 (0xFFFF) = probe mode (block field 404 = 0x7FFFFFFF and flag byte 408 = 1, 0x800874B4-0x800874DC), used by `GroundCellProbe`.
* The private-stack trampoline 0x80062C94 (`sw sp,0x2C90(at)`, `sp := a1`, `a0 := a2`, `jalr a0 old`, `a1 := a3`) is the way `RacerVsVolumes` (464-byte frame) is called by all of these.

### 73.P7 Final list of what stays not understood (GAME.BIN physics)

* Nothing of the eight remains `described`; 0x80086580 is a body half, not a function.
* Unproven inferences: the sprite node +0x30C being a shadow; the roll being credits; the writer of the roll reset byte 0x800BE450 (none found); who would call `WorldSphereProbe` (no caller anywhere).
* Still open from section 7: items 1 to 5 and 7, 9, 10 (not touched here).
