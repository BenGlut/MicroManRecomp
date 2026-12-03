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
factor = settings[40] (straight, 3276) or settings[41] (turning, 2867), adjusted per player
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
         skid level (+0x320 bits 19-20) = 3 / 2 / 1 / 0 for |diff| / gripLimit > 3 / 2.25 / 1.5
         speed moves towards 0 by P.skidLoss +0x150
         velocity += normalize(diff) * P.grip +0x144             // limited correction = drift
  1        floating: velocity xy moves 10% towards wanted, z bobs towards +0x1B0 - 2048 with a
           ripple from the position and a random term (water?) (?)
  2        velocity xy moves 20% towards wanted, x0.95 when faster than wanted
  4        splash / particle rule when z speed > 738 (water entry?) (?)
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
if both racers have +0x31C bit 18, neither bit 23, and one meter >= 4096 (threshold 700,
or 1800 with option 6): that racer is knocked: hit by +0x2B4 / hitter +0x2B8, kind +0x2D8 = 32/33/34 (from the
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
| softer racer bumps | radius +0x160, bump threshold 700/1800 at 0x8008CEF0 |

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
for each volume of the current block (table +0xAC, count at the volume count):
   type 3: oriented box -> contact kind from the face normal z:
           < -3686 (about -0.9, z up negative) = 3 floor, > 3686 = 2 underside, else 1 wall;
           material +0x20C from the record (+0x30)
   type 2: plane -> normal +0x200, contact volume +0x1F0
   type 5: oriented box, type 4: axis-aligned box -> SegmentVsBox; hit from above = a floor;
           contact point and plane distance +0x220..+0x22C
   type 1, 6, 7: BspWalk over the probe segments, ContactNormal -> +0x200; polygon trigger
           and material: PolyTrigger 0x80093DD0 (poly +0x1E & 0x3F),
           PolyMaterial 0x80093DDC ((poly +0x1E >> 6) & 0x3F)
results: position +0x184 corrected, floor block +0x1F0, contact volumes +0x1F4/+0x1F8,
         contact flags +0x218 (bit 1 on a floor, bit 3 ...), kind +0x210 (1 wall, 2 underside,
         3 floor), material +0x20C/+0x20D
```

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
