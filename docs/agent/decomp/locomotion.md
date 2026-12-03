# Locomotion modes and vehicle circuits (GAME.BIN + EXE, read in batch 47)

The **locomotion state** is racer +0x17C (P+0x74). "Move mode" (+0x368) is a different thing: the
input intent (accelerate, brake, coast, jump; `racer-physics.md`). Every claim below has the
address that proves it; "(?)" marks a reading that the code does not settle. Units as in
`racer-struct.md` (velocity per logic frame, 4096 = 1.0, `dt` = 4096 at 40 ticks).

## 1. The big finding: 1-4 are the four vehicle circuits

Earlier batches named the states from the code shape (1 "floating", 2 "catch-up", 3 "ground",
4 "splash"). They are the **four ride-on circuit types**, chosen once per race from the circuit:

```
circuit flags bits 4-7 (nibble)  -> word table EXE 0x8006805C (E_8002F774 0x8002F774)
                                 -> vehicle selector, stored at 0x800682C4 (PRERACE 0x800C1F30-0x800C1F40)
PRERACE 0x800C1F44-0x800C1FF8: game state +0xC bits 5-8 (mask -481) :=
        selector 0x01 (bee)        -> 1   (0x800C1F84-0x800C1F98)
        selector 0x40 (skateboard) -> 2   (0x800C1FD4-0x800C1FE8)
        selector 0x10 (wheeled)    -> 3   (0x800C1FB8-0x800C1FCC)
        selector 0x02 (jet-ski)    -> 4   (0x800C1F9C-0x800C1FB0)
        anything else              -> 0
RacerReset (EXE 0x800357DC, called by RacersCreate 0x80036044 and RacerPlaceOnTrack 0x800A33C0):
        racer +0x17C = (state +0xC >> 5) & 0xF          (0x80035974-0x8003599C)
```

`formats/ghost.md` already had the right list (ghost flags bits 17-19 = `+0x17C & 7`: 1 FLYONBEE,
2 SK8BOARD, 3 RAMPSTEP / TURBOTUR, 4 JETSKI; `GhostArm` 0x800B7708-0x800B7720). The four bits of
the state field could hold 0-15 but only 0-4 are ever written from the circuit; 5-9 come from
gameplay.

| Circuit(s) | Flags | Char. set | Selector | VEHICLES.MNG block | Initial locomotion |
|---|---|---|---|---|---|
| FLYONBEE | 0x12 | RIDE.GC | 0x01 | 0 (bee) | **1** |
| SK8BOARD | 0x23 | SKATE.GC | 0x40 | 6 (skateboard (?)) | **2** |
| RAMPSTEP, TURBOTUR | 0x32 | RIDE.GC | 0x10 | 4 (wheeled, small car (?)) | **3** |
| JETSKI | 0x42 | RIDE.GC | 0x02 | 1 (jet-ski) | **4** |
| DARKROOM, CONSOLE, STUDENT, NURSERY | 0x80 | RUN.GC | 0x04 | 2 (space fighter) | 0 |
| GREENHOU, HANDHURD, CROQUET, DIY, BARBEQUE, JAP, TRAIN2 | 0x90 | RUN.GC | 0x08 | 3 (mallet) | 0 |
| FIGEIGHT, LASER, WARGAME, SCALECTR, RATMAZE2 | 0x70 | RUN.GC | 0x20 | 5 (tank) | 0 |
| FLUME | 0x51 | RUNSL.GC | 0 | none | 0 (but `RacerPlaceAtMarker` treats it specially, below) |
| BATH, DOMESTIC, BATHROOM | 0x60 | RUN.GC | 0x80 | none | 0 |
| the rest | 0x00 | RUN.GC | 0 | none | 0 |

Data read from the disc image for this table (chunk 6 of each `.GT`, circuit table flags, not
stored in the repo): **the five ride-on circuits have no chunk 6 at all, i.e. no charge pickups
and no power-ups**. So nothing ends a power-up there and resets the vehicle locomotion to 0. The
power-up props line up with the other vehicle groups: weapon pickup kinds 12/13 (type 0, "giant")
only appear on the mallet group (GREENHOU, HANDHURD, CROQUET, DIY, BARBEQUE, JAP, TRAIN2), kinds
16/17 (type 2, "mortar") only on the tank group (FIGEIGHT, LASER, WARGAME, RATMAZE2), and kind 18
(type 3, float) only on DARKROOM and CONSOLE (space fighter group). That is the strongest evidence
so far that the second model of those power-ups is the circuit's prop (`power-ups.md` batch 42).

## 2. Every value, who sets it, what it does

"Set by" = writes to +0x17C (full scan of `sw ..,380(reg)` in EXE, GAME.BIN and the overlays;
no write exists for values >= 10, and the other overlays never write it).

| Value | Name | Set by (proving address) | Left by | What changes |
|---|---|---|---|---|
| 0 | **on foot** (default; also the value on every circuit without a ride-on vehicle, and with `FeatureOn(5)`, where the selector becomes 0x20) | `RacerReset` 0x8003599C when the circuit has no ride-on vehicle; reset by `RacerMotion` slide end 0x80097EC4, `RacerPlaceAtMarker` 0x800A1F2C, `State50Enter` 0x8009F05C and `State51Enter` 0x8009F47C (only when the value was 5), `SizeEffectEnd` 0x800AFD80, `FloatEffectEnd` 0x800B0088, `PowerUp0EffectEnd` 0x800B0330, `PowerUp2EffectUpdate` 0x800AEB00 and `PowerUp2EffectEnd` 0x800AF80C | trigger 49 (to 5), power-ups 0 / 2 / 3 / shrink | grip branch of `RacerMotion` (0x80097404), run animation 6 and footstep dust in `RacerSpeedUpdate` (0x800904B0, 0x800909B8), no loop sound (EXE byte table 0x80068338[0] = -1) |
| 1 | **bee flight** (FLYONBEE) | `RacerReset` from state +0xC (selector 0x01) | never changed on that circuit | no floor contact: `RacerMotion` clears +0x31C bit 3 each frame (0x80097758-0x80097768); xy velocity follows the wanted velocity at 10 % per frame; vertical velocity is a hover spring with ripple and jitter; **no gravity** (0x80091238-0x80091250, 0x80093F58); the racer is held 1280 world units above the floor probe (`RacerCollide` 0x8008CA34, floor probe offset 0xFFFF6000 = -40960 in x32 units, `FloorUnder` 0x8008DC24-0x8008DC30); no jump (0x80091064, `RacerHumanControl`); loop sound with random pitch flutter (0x800385D4-0x800386AC); camera zone scale x1.5 (EXE 0x80065578[1] = 0x1800 for the first halfword); win/lose animation 71 |
| 2 | **skateboard** (SK8BOARD) | `RacerReset` (selector 0x40) | | `RacerMotion` 0x800978A0: floor momentum model (below); jump keeps the floor flag (`RacerSpeedUpdate` 0x80090040-0x80090054) and uses animation 77 (`RacerJump` 0x80092CC8-0x80092D24); speed gains / losses from the slope (`RacerModelTilt` 0x800353C0-0x800353E0); loop sound; animation 19 / 21 / 18 at the finish (stands) |
| 3 | **wheeled vehicle** (RAMPSTEP, TURBOTUR) | `RacerReset` (selector 0x10) | | same grip branch as 0 (0x80097404), plus: braking (move mode 2) forces skid level 2 (0x80097620-0x80097644) and at skid level >= 2 with speed > 0 plays a skid effect half of the frames (`E_8003992C` call at 0x80097698); landing dust (0x80090138); animation 68 for jumps; camera scale x1.5; loop sound; animation 71 at the finish |
| 4 | **jet-ski** (JETSKI) | `RacerReset` (selector 0x02) | | `RacerMotion` 0x80097A1C: splash, wake trail, rails-like steering (below); radius +0x160 forced to 110 each frame (0x80097E6C); wake effect 67 and splash effect 65 exist only in this state (`WakeTrailAttachOnce` 0x80094600, `RacerSplashRelease` 0x80093C54: the wake is freed when the state is not 4); camera scale x1.5; model scale table EXE 0x80068344[4] = 7372 (x1.8) for `E_80039988`; animation 71 at the finish |
| 5 | **slope slide** | trigger code 49 under the racer: `RacerMotion` 0x80097360-0x800973C8 (unless the slot's state `StateGet` is 50 or 51, `0x80053360` at 0x80097398 / 0x800973B0) and `RacerPlaceAtMarker` 0x800A1F68 (placement on a trigger-49 tile; animation 48) | polygon trigger no longer 49 (`RacerMotion` 0x80097EB0-0x80097EC4), placement off a slide / on FLUME (`RacerPlaceAtMarker` 0x800A1EF0-0x800A1F2C), `State50/51Enter` | the chute of FLUME and any trigger-49 floor: velocity is pushed along the horizontal slope normal; heading turns toward the slope (`RacerTurn` 0x8008F19C); animation 49 while sliding (`RacerSpeedUpdate` 0x80090484); enter animation 53 then 48 (0x800973B8-0x800973D4) |
| 6 | **hop** (shrink power-up) | `ShrinkEffectUpdate` 0x800AFB88: 0x800AFBF4 (phase 0), 0x800AFC0C (phase 1, on the floor, spawns a particle and sound), 0x800AFCB8 (phase 2) | `SizeEffectEnd` 0x800AFD80 | `RacerMotion` 0x80097FCC: speed pinned to 819, a jump every frame on the floor with vertical speed -1536 - rand(0..2047); trigger-3 zones are ignored (`RacerCollide` 0x8008C108-0x8008C118, `RacerUpdate` 0x800984BC); the jump button is refused (0x80091068) |
| 7 | **slowed, driver in the vehicle** (power-up type 2) | `PowerUp2EffectStart` 0x800B03F4, every frame `PowerUp2EffectUpdate` 0x800AE5D0 | `PowerUp2EffectUpdate` 0x800AEB00, `PowerUp2EffectEnd` 0x800AF80C | `RacerMotion` 0x800981F4: xy velocity moves 50 % per frame toward half the wanted velocity; jumps are 2/3 height (`RacerJump` 0x80092DB4-0x80092DCC); model shifted per character (`RacerSetPosition` 0x80034BE8-0x80034C98, table EXE 0x80063D24); loop sound; landing dust |
| 8 | **float** (power-up type 3) | `FloatEffectBegin` 0x800AFF88 (starts the loop sound and shows the second model, 0x800AFF84-0x800AFF90), `FloatEffectStart` 0x800AFFC8 every frame | `FloatEffectEnd` 0x800B0088 (stops the loop, hides the model) | floats ~640 units above the contact plane; floor flag cleared; wanted speed x4/3 (`RacerHeadingVector` 0x8008DFFC-0x8008E01C); xy velocity moves 5 % per frame; no gravity; the second model is placed per character (`RacerModelOrient` 0x80037DD0-0x80037ED4) |
| 9 | **giant** (power-up type 0) | `PowerUp0EffectStart` 0x800B0190, every frame `PowerUp0EffectUpdate` 0x800AE0CC | `PowerUp0EffectEnd` 0x800B0330 | identical to 0 for velocity / grip (`RacerMotion` 0x800973F8); `RacerModelOrient` 0x800379FC-0x80037A4C sets the vehicle model's heading only and places it per character (0x80037EDC-0x80037FD0) |

### 2.1 What each `RacerMotion` branch does (GAME.BIN 0x800971F0)

All speeds are per logic frame. "wanted" = the heading-vector velocity of `RacerHeadingVector`.

```
common (every mode):
  forces cleared, zone pushes, object pushes, external push added (0x80097208-0x80097228)
  on a floor grid and human (flags & 9 == 8): impact rumble via RacerRumble 0x800B3B70:
        loco 4: vertical speed >= 738 -> rumble 5 (0x8009724C-0x80097280 bounds)
        others: wanted vertical speed >= 3501 -> rumble 6, >= 2501 -> rumble 5  (0x80097264-0x80097290)
  trigger 49 -> loco 5 (above)
  loco 0/3/9: if on floor:
     full grip when |wanted - velocity| < gripLimit (+0x128) and not bumped, or material byte 6 == 255
     else skid level by FixDiv(|diff|, gripLimit): > 0xC000 3, > 0x9000 2, > 0x6000 1 (0x800974FC-0x80097540),
          speed -= skidLoss (+0x150), velocity += normalize(diff) * grip (+0x144)
  loco 1 : see table above   xy: vel += (wanted - vel) * 409/4096 (0x80097750, 0x8009776C)
           stop when |v|^2 < 400 (0x800977B4)
           z: a = (+0x1B0) - 2048 + ripple, ripple = (|x32 frac - 0x8000| + |y32 frac - 0x8000|)/96,
              capped at 1024 (0x800977D0-0x80097864); vz += a; vz = (vz + rand*614/4096/8) * 3522/4096 (0x80097888-0x80097894)
  loco 2 : on floor: if |vel| < |wanted|: xy += (wanted - xy) * 819/4096 else vel *= 3891/4096 (momentum, no steering,
           0x800978D0-0x80097928); zero below |v|^2 1024 (0x80097950)
  loco 4 : on floor and material "particle" byte (byte 15) != 255: wake feed, and a splash effect 65 when vz >= 738
           (0x80097A34-0x80097C2C); then
           accelerating (move mode 1): xy += (wanted - xy) * 819/4096 (0x80097C5C)
           otherwise: velocity := heading * |vel| (the boat always points where it goes, 0x80097C9C-0x80097CE0),
                      then xy += (wanted - xy) * 204/4096 and vel *= 4014/4096 (0x80097CE8-0x80097D2C)
           stop below |v|^2 1280 (0x80097D58); on the floor, with probability 409/4096 per frame,
           vz -= rand * |vel| / 2 / 4096 (random bounce on water, 0x80097D9C-0x80097DC8); radius = 110
  loco 5 : horizontal slope normal normalised and scaled 122 added to velocity while |vel| < 2048; accelerating adds
           wanted * 122/4096 while |vel| < 4096; vel *= 4014/4096 (0x80097EE0-0x80097FB8)
  loco 6 : see table
  loco 8 : xy += (wanted - xy) * 204/4096; vz hover to +0x22C - 640 plus ripple (|..|/205), cap 1024, jitter 327, x3891/4096
           (0x80098094-0x800981E4)
  loco 7 : xy += (wanted/2 - xy) * 2048/4096 (0x800981F4-0x80098240); stop below |v|^2 400 (0x80098268)
  loco 2, 3, 4, 7: smoothed +0x182 (engine / loop-sound parameter, below)
```

`+0x182` (s16) is the **loop-sound parameter**: written by `RacerMotion` for locomotion 2, 3, 4, 7
(a smoothed speed ratio, 20 % or 10 % per frame; for 2 plus a bob from animation 80 frame
0x80097980-0x800979D4) and by `RacerModelTilt` (0x8003520C, for 2), read only by
`RacerLoopSoundUpdate` EXE 0x800385AC (0x800385C8), which sends `(+0x182 - 1228) * 16` to
`E_80045C38` and a volume to `E_8004667C` (which of the two is pitch is a guess (?)).
Loop sounds exist for locomotion 1, 2, 3, 4, 7, 8 only (byte table EXE 0x80068338: 0 for those,
-1 for 0, 5, 6, 9; `RacerLoopSoundStart` EXE 0x80039808 at 0x80039830-0x80039838).

### 2.2 The other readers of the state

| Where | What it does with the state |
|---|---|
| `RacerHumanControl` 0x80090F3C: 0x8009105C | jump (pad actions 9 / 10, read at 0x80090FEC-0x80091008 (?)) is ignored in states 1, 6, 8; otherwise move mode 6 with vertical speed -2560 - counter (+0x168) (0x80091084-0x80091090) |
| `RacerHumanControl` 0x8009123C and `G_80093ED4` 0x80093F50 (AI) | **gravity**: when off the floor and the state is not 1 or 8, `FixMul(6021, ticks*4096/1000)` is added to both the velocity z (+0x1DC) and the wanted z (+0x1E8) (immediates at 0x80091268, 0x80091284 human; 0x80093F7C, 0x80093F98 AI; 239 per frame at 40 ticks) |
| `RacerHumanControl` 0x80091544 | the wanted velocity is only rebuilt off the floor in states 1 and 8 |
| `RacerTurn` 0x8008F0B4 | **steer from rest** in states 2, 3, 4 (human, on the floor, steering input, racer still racing `G_800A2D88`): when |velocity| < 819, velocity += 81 along the heading and speed = |velocity| + 81 (0x8008F124-0x8008F198) |
| `RacerTurn` 0x8008F19C | state 5: heading turns toward the slope normal at 34 per frame |
| `RacerSpeedUpdate` 0x8008FFF4-0x80090084 | move mode 6 (jump) runs `RacerJump`; every state except 2 then clears the floor flag; move mode becomes 1 (AI) or 0 |
| `RacerSpeedUpdate` 0x800900A8 | the ground speed code runs when on the floor, or in states 1 or 8 (bee and float) |
| `RacerSpeedUpdate` 0x80090128-0x80090164 | landing (wanted vertical speed > 2048, or the landing animation 5 track 2) in states 2, 3, 4, 7: dust (`SoundPlayAt` effect) and, for 2, sound at 13312 |
| `RacerSpeedUpdate` 0x80090444 .. 0x80090894 | run animation 6 for 0 and 9, animation 49 for 5, nothing for the others (the vehicle pose is the idle one) |
| `RacerSpeedUpdate` 0x800909B8 | footstep sound (`RacerSoundAt`) only in states 0 and 9; the visible dust is effect 2 (`particles.md`) |
| `RacerCollide` 0x8008C108 | trigger 3 ignored in state 6 |
| `RacerCollide` 0x8008C650 | state 1: the contact descriptor kind is forced to 3 |
| `RacerCollide` 0x8008CA1C | state 1: the racer is placed 1280 above the collision result (`RacerSetPosition` argument z - 1280) and +0x308..+0x30A cleared |
| `RacerUpdate` 0x800984BC | in a trigger-3 zone `RacerMotion` and `RacerModelTilt` are skipped unless the state is 6 |
| `RacerTriggerUpdate` 0x80092F64, 0x80093090 | fall-out triggers (51-54, 11, 63, 15, 1, 44) also fire in states 1 and 8 (no floor contact) |
| `RacerJump` 0x80092C78 | animation by state (**corrects `collisions.md`**): 0, 1, 6, 7, 8, 9 -> 5; 2 -> 77 (blend 100, skipped if already playing); 3, 4 -> 68 (blend 15); 5 -> 50 (0x80092CAC-0x80092D38). State 7 divides the vertical speed by 3 x 2 (2/3) (0x80092DAC-0x80092DD8). State 2 only gets the vertical impulse while animation 77 plays and its track index is not 0 (0x80092D7C-0x80092DA4) (?). Skateboard sound at 0x80092E88 |
| `RacerTrackNodeUpdate` 0x8008FBB0 | "landing here means falling off" cells also apply in states 1 and 8 (`ai.md`) |
| `RacerPlaceAtMarker` 0x800A1EF0-0x800A1F68 | after a respawn: when the state is 5 or the circuit is FLUME (23, `CircuitCurrent` 0x8002FCA0) and the floor trigger is not 49 -> state 0 + animation reset; on trigger 49 -> state 5 + animation 48. Vehicle states 1-4 are kept |
| `RacerPlaceOnTrack` 0x800A30E8 | calls `RacerReset` (state back to the circuit's initial one), stops and restarts the loop sound (0x800A33C8, 0x800A33D4), `E_80039988` |
| `State50/51/52Enter` | win and lose animations: 19 / 21 / 18 for 0, 2, 5-9 and **71 for 1, 3, 4** (tables 0x80085600 / 0x80085628 / 0x80085650); the bee and float tilt is cleared (`State50Enter` 0x8009F168) |
| `RacerItemGive` 0x800B3DA4: 0x800B4650, 0x800B46DC | two item blocks run only in state 0 (not on a vehicle or under a power-up) (?: what the blocks do is not read) |
| `FloorUnder` 0x8008DB6C | argument 3 is the state: state 1 starts the floor search 1280 units higher (0x8008DC1C-0x8008DC34); callers `RacerPlaceOnTrack` 0x800A328C / 0x800A32EC, `State20Enter` 0x800B0954, camera 0x80096C9C |
| camera zone offset EXE 0x8002A0F8 | reads racer[0]'s state (0x8002A134) and scales the camera-zone record by the pair EXE 0x80065578[state]: first halfword 0x1800 (1.5) for 1, 3, 4, 0x1000 (1.0) for the rest, second halfword always 0x1000 |
| `RacerSetPosition` EXE 0x80034B88 | state 7 shifts the model instance along its axis by a per-character amount (table EXE 0x80063D24: TWISTER -61, MESME 12, WALDO -65, MAW MAW 28, PROJECT X -81, the others -24) |
| effect callbacks 0x800AA99C, 0x800AAC50, `G_800AC034`, `G_800AC1F8` | read the state against 4: jet-ski only branch of the splash / wake effects (what changes: +0x304 size 57 or 114, scaled by 1.8 for the jet-ski) (?) |
| ghost recorder `GhostArm` 0x800B7708 | stores `state & 7` in the ghost flags (bits 17-19) |

Not read: `RacerAiControl` (does the AI steer the bee differently? `ai.md` does not say), the
body of `E_80039988` beyond the two stores below.

## 3. The vehicle model (racer +0x2E8) and how it follows the racer

* The model comes from VEHICLES.MNG (`power-ups.md` batch 39 / 42); racers on circuits with selector
  0 or 0x80 have no second instance and `RacerModelOrient` returns at 0x80037940.
* `RacerModelOrient` EXE 0x80037920 (called by `RacerUpdate` 0x800984FC, `RacerPlaceOnTrack`
  0x800A3600, `State20Enter`, `GhostStep` 0x800B7AB8 and the PRERACE intro) copies the rider's tilt
  axis (the instance vector at +0x12/+0x14/+0x16 of racer +0x2E4, written by `RacerModelTilt`) to
  the vehicle with `E_800268F0` (0x80037D58), sets yaw = heading P+0x36 with `InstanceSetRotation`
  (0x80037D6C, pitch and roll 0), then places it at the racer position
  (`InstanceSetPosition` 0x80037FE4) with these exceptions:
  * rider animation **76** (3 tracks): the vehicle offset along the axis ramps 0 -> 1638 -> 0
    (0x80037A54-0x80037CE4, ratio 1638 x frame / frames);
  * rider animation **77** (5 tracks, the skateboard jump / PRERACE pose): the offset per track
    (jump table EXE 0x80063DFC: ramp up, hold 1638, ramp down, -1638, ramp back);
  * state 8 (float): vehicle placed per character with pairs (distance, scale): TWISTER 163/49,
    MESME 102/32, WALDO 184/61, MAW MAW 40/49, PROJECT X 143/81, the others 122/32 (table EXE
    0x80063E14, code 0x80037DD8-0x80037EC4);
  * state 9 (giant): placed from the previous position with per-character scale (TWISTER 73, MESME 53
    and 40 lower, WALDO 65, DYNAMO / TOXIN 61, MAW MAW 53 and 102 lower, PROJECT X 81, default 49;
    table EXE 0x80063E3C) and 40 above, heading only.
  The final steps look up a value with 0x80029890 from the model's +108 bits 22-23 and copy it to
  the vehicle's byte +111 (shading / light (?), 0x80037FFC-0x80038038) and call `RacerLoopSoundUpdate`
  (0x80038044).
* `E_80039988` EXE 0x80039988 (called by `RacerPlaceOnTrack`, the power-up 2 effect and PRERACE):
  `+0x2EC := a1` (the model descriptor word given by the caller) unless the state is 2, 3, 4 or 7
  and the word at **0x8006828C** is non-zero, in which case that word is used (**correction**:
  `power-ups.md` says 0x80068174); `+0x304 := FixMul(57 (114 with secret feature 10), EXE
  0x80068344[state])`. The table is 4096 everywhere except the jet-ski (7372). The block starting at
  +0x2EC is passed to the instance builder by address (`RacerCreateFromDescriptor` 0x80034A2C), so
  +0x304 is a field of that descriptor (a size, (?)); no direct read of +0x2EC or +0x304 exists.
* The rider's own tilt: `RacerModelTilt` EXE 0x80034DBC (called by `RacerUpdate` 0x800984D4 right
  after `RacerMotion`, and by the finish states) builds the rider's up axis from the floor normal
  (+0x200..+0x208), with a roll term +0x154 that follows `turn speed x speed x settings[12]` and a
  pitch term +0x158 clamped to +-3072 (0x800352B4-0x800352E0, not for states 1 and 3), rates
  settings[13..17] (`RacerSetSpeedFactors` settings, table below). Per state: 4 (jet-ski) bow-up from
  `(scale - speed) x settings[15] / 2` on the floor, +128 per frame in the air (0x80034F64-0x80034FA0);
  2 (skateboard) follows the contact polygon's normal and **adds the slope to the speed**
  (`speed += (cross.z) >> 6`, 0x800353C0-0x800353E0) and its sideways part to the velocity
  (0x80035420-0x80035468); 1 leans with `velocity - wanted`; 3 blends the normal.

## 4. Vehicle circuits compared

Common to all four: steering = `RacerTurn` (turn rate = race settings [4], same 91 on all five
circuits), speed = `RacerSpeedUpdate` (top speed = settings [1] x factors), no power-ups, no
pickups. What differs is the state (section 2) and the circuit's race settings (chunk 18, values in
game units read from the disc):

| Setting | FLYONBEE | JETSKI | SK8BOARD | RAMPSTEP | TURBOTUR | GREENHOU (foot) |
|---|---|---|---|---|---|---|
| [0] (copied to +0x130 by `RacerReset` 0x800358CC, then overwritten by [4]; other readers 0x80029A34, 0x80035D14: use unknown) | 128 | 256 | 128 | 384 | 128 | 128 |
| [1] base top speed | 2880 | 2880 | 2240 | 3200 | 3840 | 2240 |
| [4] acceleration and turn rate | 91 | 91 | 91 | 91 | 91 | 91 |
| [5] grip limit start (+0x128) | 229 | 229 | 229 | 122 | 229 | 225 |
| [6] grip start (+0x144, x2 into +0x148) | 122 | 122 | 122 | 188 | 122 | 98 |
| [7] deceleration (+0x14C) | 163 | 163 | 163 | 163 | 163 | 163 |
| [8] skid speed loss (+0x150) | 40 | 40 | 40 | 40 | 40 | 40 |
| [26] (copied to racer +0x104 by `RacerReset` 0x800359A0-0x800359A8, use unknown) | 500 | 500 | 1000 | 1000 | 1000 | 500 |
| [35] AI speed factor (CHALLENGE) | 3399 | 3563 | 3686 | 3973 | 3891 | 3112 |

* **FLYONBEE** (bee, state 1): no ground: the racer hovers, nothing stops it from flying over
  holes, fall-out triggers still fire (`RacerTriggerUpdate`), no gravity and no jump. Slow to
  change direction (10 % velocity blend per frame), always bobbing. Camera pulled out x1.5.
* **JETSKI** (state 4): strongest "rails" feel: when not accelerating the velocity is snapped
  to the heading; momentum drag 2 % per frame; splash and wake on any floor material whose particle
  byte (chunk 14 byte 15) is not 255; small random bounces; radius 110.
* **SK8BOARD** (state 2): lowest speed (settings [1] 2240) but keeps momentum: above the wanted
  speed the velocity decays only 5 % per frame and is **not** re-aimed (the board slides straight);
  slopes speed it up or slow it down (half-pipe); can steer from rest; jump keeps floor contact.
* **RAMPSTEP and TURBOTUR** (state 3): same physics as on foot (full grip inside the grip
  limit, drift outside) with a braking skid and landing dust; RAMPSTEP has the lowest grip limit
  (122) and the highest grip (188) of the five; TURBOTUR the highest top speed (3840).
* The four also share RIDE.GC (SKATE.GC for the board): no run animation (6) is started for them
  (`RacerSpeedUpdate` plays it only for 0 and 9), so the rider keeps the idle pose of the set
  (the pose is the RIDE / SKATE set's animation 6 or the default (?)).

## 5. Constants a "Reforged" tuning mod would change

Gameplay constants are immediates in the code (change with an instruction patch of the `addiu` /
`slti` word: the low halfword), tables are in EXE data, per-circuit values are in chunk 18.

| What | Value | Where (immediate / table) |
|---|---|---|
| gravity | 6021 (about 239 per 40-tick frame) | GAME.BIN `addiu a0,zero,6021` at 0x80091268, 0x80091284 (human), 0x80093F7C, 0x80093F98 (AI): patch all four |
| jump button speed | -2560, minus counter (+0x168, max 1638) | 0x80091084 |
| hop (state 6) | speed 819, vertical -1536 - rand(0..2047) | 0x80097FD8, 0x80098054, 0x80098074 (819), 0x80098028 (-1536), 0x80098020 (2048) |
| bee: xy follow, hover offset, cap, jitter, damping | 409, -2048, 1024, 614, 3522 | 0x80097750, 0x8009776C; 0x800977D0; 0x80097858-0x80097864; 0x80097888; 0x80097894 |
| bee flight height | 1280 above the floor | 0x8008CA34 (`addiu v0,v0,-1280`) and the floor probe 0x8008DC28-0x8008DC30 (`ori v1,v1,0x6000` with `lui v1,0xFFFF`) |
| skateboard accel blend / coast decay | 819 / 3891 | 0x800978D4, 0x800978E8 / 0x80097928 |
| jet-ski accel blend / coast blend / drag | 819 / 204 / 4014 | 0x80097C5C, 0x80097C68 / 0x80097CE8, 0x80097CF8 / 0x80097D24 |
| jet-ski splash threshold, bounce chance, bounce size, radius | 738, 409, rand x |v|/2, 110 | 0x80097A7C and 0x80097260; 0x80097DA0; 0x80097DC8; 0x80097E6C |
| slide push, speed caps, drag | 122, 2048 and 4096, 4014 | 0x80097F08, 0x80097F80; 0x80097F18, 0x80097F6C; 0x80097FB8 |
| slowed blend (state 7) | 2048 (50 %) toward half the wanted | 0x800981F0, 0x80098214; the halving shift 0x800981FC, 0x80098224 |
| float blend, offset, damping | 204, -640, 3891 | 0x80098094, 0x800980B0; 0x80098114; 0x800981D4; wanted x4/3 at 0x8008DFFC-0x8008E01C |
| skid level thresholds (x grip limit) | 3.0 (0xC000), 2.25 (0x9000), 1.5 (24577) | 0x80097500, 0x8009751C, 0x80097540 |
| steer-from-rest | below 819, push 81 | 0x8008F124, 0x8008F14C, 0x8008F180 |
| landing effect threshold | 2048 | 0x8009012C |
| camera scale per state | EXE 0x80065578 (10 words, 0x1800 for 1, 3, 4) | one word per state |
| loop sound per state | EXE 0x80068338 (10 bytes, -1 = none) | |
| vehicle model scale per state | EXE 0x80068344 (halfwords, 7372 for state 4) | |
| speed, accel, grip, brake, skid loss | race settings [1], [4], [5], [6], [7], [8] per circuit | `make_mod --edit race-tuning --set N=V` (any index 0-43); materials (chunk 14 f1-f3) for surface grip |
| per-racer speed factor | EXE 0x80065D78[slot] | `racer-physics.md` section 3 |

The race settings [12]-[17] (identical on every circuit read: 163840, 819, 819, 16384, 163, 409)
drive the cosmetic roll and pitch of `RacerModelTilt` (0x80034E90, 0x80034F34, 0x80034F48,
0x80034ED8, 0x80035004, 0x80034FEC).

## 6. Open questions

1. Racer +0x1B0 (the hover reference of state 1, 0x800977C8; also in `RacerVsVolumes` as a stack
   slot): nothing writes it but `RacerStopMotion` 0x80038AF8 (zero); the meaning (floor height of the
   probe (?)) is not established.
2. Does `RacerAiControl` treat the vehicle circuits differently (AI jump, bee, jet-ski)? Not read.
3. `RacerModelTilt`: only the structure and the per-state differences above were read; the roll
   and pitch formulas are not written out.
4. Camera zone pair (EXE 0x80065578): the second halfword is 0x1000 everywhere; which record
   halfwords the two scales multiply is not traced beyond 0x8002A238-0x8002A260.
5. +0x2EC / +0x304 (model descriptor and size), the consumers of +0x304, and what secret feature
   10 changes (`FeatureOn(10)` selects a bigger size set for +0x1EC, +0x160 and +0x304:
   `RacerReset` 0x80035818 / 0x80035928 / 0x80035958, `E_80039988` 0x800399E0).
6. Whether the ghost replay applies the recorded state bits (`GhostStep` writes none).
7. Float power-up (state 8) on DARKROOM and CONSOLE: `FloatEffectBegin` shows the second model;
   whether the space fighter is the intended look needs an in-game view.
8. `RacerItemGive` 0x800B4650 / 0x800B46DC: what the two blocks that need state 0 do.
9. Animations for riding (76, 77, 68, 50, 48, 49, 53) are named by number only; which are the
   in-vehicle poses needs the character-set animation tables (`animation.md`).
