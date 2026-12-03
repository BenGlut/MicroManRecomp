# Power-ups 0 and 2, the blast wave and effects 60-67 (batch 36)

Read from GAME.BIN (race overlay, link 0x80084B40) and EXE. Addresses prove each claim.
"(?)" = inferred, not proven by the code. Terms: `FixMul` EXE 0x80019CC0 (a*b >> 12), positions
in effect code are racer position / 32 (racer +0x184.. >> 5). Effect objects: +0x104 = the
racer, +0x108 = a sub-object, +0x10C = state (s16), tweens at +0x98 / +0xD8 (current value
at +0xA2 / +0xE2, remaining time word at +0x9C / +0xDC; `TweenStart16` 0x8003A7C0), +0x4 =
remaining life in ms (0x7FFFFFFF = until ended), table callbacks `(racer, effect object)`.

## Summary

| Type | Pickups | Time | Effect | What it does (proven part) | Plain name |
|---|---|---|---|---|---|
| 0 | 12, 13 | 10 s | 19 | a second model instance (racer +0x2E8) grows from nearly invisible to a large size; the negative-x arm of the body is hidden; locomotion 9 (model heading only); pressing the attack button swings the big model down and every racer within 122 units of a point 262 ahead falls with reason 8 (flattened) | **giant stomp (?)** |
| 2 | 16, 17 | 15 s | 20 | a puff, racer radius 102, body parts 2-12 and 14-17 hidden (head and the second model stay), locomotion 7 (slowed); pressing the attack button lobs a projectile that, when it lands, spawns effect 62 (blast wave): racers inside fall with reason 10 and lose their power-up | **head-only mortar form (?)** |

"Giant" and "mortar" are readings of the behaviour, not names found in the game. What the
second model looks like is not known (see open questions).

## How a power-up is used

- Pickup -> `RacerItemGive` calls the record's function (racer +0x2B0): type 0 = 0x800AF864,
  type 2 = 0x800AF988 (records at 0x800BF0F8 + 24 * type, function at +0x14).
- `AttackStart` 0x800B5434 calls the same function again on every attack-button press while a
  power-up is active: its path for a record with flag bit 0 and bit 2 clear (both types) is
  0x800B5640-0x800B5678 (`jalr` on racer +0x2B0). So the function is "use", called once on
  pickup and once per press.
- 0x800AF864 (type 0): needs the second instance (racer +0x2E8 non-null, 0x800AF878). First
  call: `RacerEffectFind(racer, 19)` finds nothing -> `RacerEffectAttach(racer, 19)`, state 0
  (0x800AF89C-0x800AF8BC). Later call with the effect in state 1 and the racer on a floor grid
  (+0x31C bit 3, 0x800AF8D0) -> state 2 = stomp (0x800AF8EC).
- 0x800AF988 (type 2): same shape with effect 20: first call attaches it, a later call with
  state 2 sets state 3 = throw (0x800AF9E4-0x800AF9FC).
- Power-up end: the timer callback of the effect (`EffectGrow300` 0x800B01B8 for 19,
  `EffectGrow327` 0x800B040C for 20) sets state 4, restarts the tween backwards and gives the
  object 300 / 327 ms of life; then the end callback restores the racer.

## Second model instance (racer +0x2E8)

- Racer +0x2E4 (740) is the character's model instance (parts, animation); racer +0x2E8 (744)
  is a **second instance**, created with the character by the loader 0x800346C8 (called from
  0x80035DD4 at 0x80036024; second model data built from globals at 0x80035F28-0x80035F5C
  unless the word at 0x800682C4 is 0 or 128). Zero when absent: 0x80034810.
- At rest it is hidden (`InstanceHide` 0x80026984) and tiny: both end callbacks set its scale
  to (40, 40, 40) (0x800B02F0-0x800B0308 for type 0; type 2 hides it at 0x800AF7CC). Normal
  racer scale is about 3400-6800 (4096 = 1.0): EXE 0x80035C1C-0x80035C6C.
- `E_80026910` 0x80026910 stores a scale vector at instance +0x2C..+0x34 (applied by
  `ModelInstanceUpdate` -> 0x80026340 with the scale-matrix routine 0x8001A9A0 at 0x80026550):
  named `InstanceSetScale` in the rows. `E_800268A8` 0x800268A8 stores three angles at
  +0x10/+0x12/+0x14 (fed to `RotMatrixYXZ` 0x80048FAC at 0x80026388): `InstanceSetRotation`.

## Type 0, effect 19 (callbacks start 0x800B00A8, update 0x800AE09C, end 0x800B020C, timer 0x800B01B8; no draw)

Start (0x800B00A8): stores the racer at +0x104; sets flag bit 1 (hidden) on the racer's
model nodes with part ids 5, 6, 16 and 17 (`RacerPartNode` 0x80039260, 0x800B00C8-0x800B0154);
clears bit 0 of the second instance's flags, sets its rotation (1024, 2048, 0); starts tween
+0xD8 from 40 to 9216 over 300 ms; **locomotion state (racer +0x17C) = 9** (0x800B018C).

Update (0x800AE09C), every frame: locomotion 9 again (0x800AE0CC); instance flag |= 0x10; state
jump table at 0x800856D8:

| State | Meaning | Proof |
|---|---|---|
| 0 | growing: scale = (k, k, t) with t = tween current 40 -> 9216 and k = ((0.6 t)^4 / 4096^3) in 4096 units, so about 3.3 x wide and 2.25 x long at the end (?: which axis is which); when the tween ends -> state 1 | 0x800AE120-0x800AE1B0 |
| 1 | steady: rotation (1024, 2048, 0) | 0x800AE1B8 |
| 2 | **stomp**: rotation (-91, 2048, 0), `RaceCameraShake(0)`, `RacerRumble(racer, 34)`; point P = racer position + 262 along the heading + 49 to the side; for every other racer within 122 units of P (3-D distance, positions / 32) and inside a vertical window of the other racer's +0x1EC: `RacerFallOut(other, 8, 0)`; sound 2 at each flattened racer and sound 1 once (`E_800398D4` 0x800398D4); tween +0x98 0 -> 1024 over 150 ms; state 3 | 0x800AE1D8-0x800AE4B0, 0x800AE440 |
| 3 | recover: rotation x = tween, back to (1024, 2048, 0) when it ends -> state 1 | 0x800AE4B8-0x800AE4E4 |
| 4 | shrinking (timer): same scale formula with the tween running 9216 -> 40 | 0x800AE4E8, 0x800B01B8 |

End (0x800B020C): shows parts 5, 6, 16, 17 again, `InstanceHide`, scale 40, rotation
(1024, 2048, 0), **locomotion 0**.

- Parts 5 and 6 (and 16, 17 for ROACH) are the arm with negative joint x in every character
  (rest-pose joints, see "Part ids"): the left arm in the model's own frame (?) is hidden while the
  second model is out. So the second model replaces that arm (?).
- Locomotion 9 vs 0: `RacerMotion` treats 0, 3 and 9 identically (full grip, see
  `racer-physics.md` section 4) and `RacerSpeedUpdate` 0x800909B8-0x800909C8 accepts 0 or 9
  alike. The only code that tells 9 apart is the model orientation routine EXE 0x80037920:
  with 9 it only copies the racer heading (+0x13E) into the second instance (0x80037A08-0x80037A4C)
  and skips the pose and lean code for it. No speed or grip change was found for type 0.
- Fall reason 8 -> `FallEffectStart` 0x80093AF8 attaches effect 15 (table at 0x800853C0):
  start 0x800ACD58 stops the racer (`RacerStopMotion` 0x80038AD0), releases the splash object,
  rumble 7, animation 5; update 0x800ACE2C, while the control state is 17 (respawn),
  scales the racer's root node matrix by (4096, 4096, 0) (0x800ACE90-0x800ACEA0): the racer is
  **flattened** along one axis. End 0x800ACEE4 restores the tint. Reason 8 = "flattened".

## Type 2, effect 20 (start 0x800B0344, update 0x800AE580, end 0x800AF530, timer 0x800B040C)

Start: stores the racer, clears the sub-object (+0x108), starts tween +0xD8 0 -> 409 over 327
ms, plays racer sound 60 (`E_8003917C` 0x8003917C = `VibrationStart` with the racer's rumble channel +0x334 >> 8 (was "voice channel", corrected in batch 48), only when the racer flags +0x31C & 0x401 are clear and its slot passes a table test)
and starts a looped sound chosen by the locomotion state (`E_80039808` 0x80039808, channel kept in racer +0x180; stopped by 0x80039894), **locomotion = 7** (0x800B03F4, "slowed":
velocity moves towards half the wanted velocity, `racer-physics.md`).

Update: locomotion 7 every frame (0x800AE5D0), sound 60 re-triggered when it is not playing
(0x800AE600-0x800AE620), jump table at 0x800856F0 on state + 2:

| State | Meaning | Proof |
|---|---|---|
| 0, 1 | transformation puff: three camera-facing sprites (grey, alpha 130) growing with the tween; when the tween passes 122 of 409 (state 0 or 1): racer radius +0x160 = **102**, `InstanceShow` of the second instance, +0x31C bit 23 set (reaction animation, not knockable), racer animation 0 at 25 fps, **hides parts 2-12 and 14-17** (head part 1 and MAW MAW's part 13 stay), 0x80039988(racer, 0); state 1; when the tween ends -> state -2 | 0x800AE660-0x800AEDB8 |
| 4, 5 | reverse puff at the end: when the tween falls below 122: shows the parts, `InstanceHide`, locomotion 0, radius back to the race setting 21, bit 23 cleared, state 5 | 0x800AEAA0-0x800AEDA4 |
| -2, 2 | aiming: every frame computes a launch position (racer position / 32 plus a model offset turned by the heading) and a launch velocity (heading vectors scaled by 1228, 655 and 573 in 4096 units plus the racer's velocity +0x1D4) into +0x110..+0x11C; state 2. Exact geometry not traced | 0x800AEDD0-0x800AF04C |
| 3 | **throw / flight**: first frame spawns a particle object (`ParticleSpawn` 0x800313C4, kind 17 / 26, life 0x7FFFFFFF) positioned at the projectile and plays sound 1; each frame draws two sprite layers (red 128,0,0 and yellow 128,128,0, alpha 130) at the projectile and steps a physics body (0x8008DB34 on the body at 0x80078664); when the body reports ground contact (bit 1 of its flags) or its height passes 10240: the object is released, **effect 62 is attached** with param 2 and position = the landing point (0x800AF42C-0x800AF490), a second particle (kind 20 / 28), sound 2, state -2 (aim again) | 0x800AF050-0x800AF4FC |

The sprites are red then yellow (fire colours (?)), the thing thrown is a lobbed projectile
and the landing makes the area effect 62. So type 2 can throw repeatedly within its 15 s.

End (0x800AF530): expires the sub-object, shows parts 2-12, 14-17, `InstanceHide` second
instance, stops the loop sound (0x80039894), locomotion 0, 0x80039988(racer, set pointer +28),
radius = race setting 21, clears +0x31C bit 23.

## Effect 62: blast wave (start 0x800A75D0, update 0x800A7918, draw 0x800A7AE8, end 0x800AD270)

Attached by type 2 (PowerUp2EffectUpdate 0x800AF440) and by PYRA's special attack module
(SA 5, `mngcode.py`). Reads a 20-byte record from the table at **0x800BEFB8** (4 entries) by
the object's parameter (+0x118): the type-2 landing uses record 2 (+4 = 901, apparently the radius (?), +8 = 300
ms, other words 0x8CC, 0x49, 0x133). Start: tweens of 0 -> 901 (radius) and 0 -> 614 (height)
over the record's duration, colour fades, a second particle object (kind 21 / 16) and a hit-area
object (`0x80033058`, own size fields). Update (state 0): for every racer except the owner that
passes `0x80030128` (an overlap test (?)) -> `G_800A7E48` (**BlastWaveHitRacer**): `RacerFallOut(victim, 10, 0)`;
if it succeeded: `RacerItemEnd(victim)` (**ends the victim's power-up**), effect **60** spawned
on the victim (`EffectSpawn` 0x80030C9C), a particle (kind 19 / 27) at the victim, and the
victim's bit in a mask at +2 of the hit-area object (so a racer is hit once (?)) (0x800A7E48-0x800A7F98).

- Fall reason 10 -> effect 12 (table 0x800853C0 case 10): start 0x800AC940 fades the racer's
  colour white -> black over 250 ms then red -> dark over 850 ms and sets shading 32
  (0x80039568, `+0x6D` of the mesh nodes); update 0x800ACA58 follows the respawn state 17.
  Burn-like look (?).
- Effect 60 (start 0x800AD294, update 0x800AD348, end 0x800AD458, draw empty 0x800AD450): tints
  the victim (31, 11, 1) -> (0, 0, 0) over 800 ms (orange to black, scorch (?)), shading 32,
  and keeps it while the victim's control state is 17, ends when the state changes.

So the whole chain "type 2 power-up -> projectile -> effect 62 -> reason 10 + effects 60 and
12" reads as an **explosion that ends power-ups and knocks racers out with a burnt look (?)**.

## Fall reasons -> respawn effect (`FallEffectStart` 0x80093AF8, table 0x800853C0)

| Reason | Effect attached | Note |
|---|---|---|
| 0, 1 | 1 | |
| 2 | none | character attacks (`items-triggers.md`) |
| 3 | 9 | |
| 4 | 10 | |
| 5 | 8 | |
| 6 | 11 | |
| 7 | 13 | |
| 8 | **15** | flattened (type 0 stomp) |
| 9, 11 | none | |
| 10 | **12** | burnt look (?), blast wave |
| 12 | none, special: spawns an object at the racer position (0x800965E0) | |
| 13 | 14 | |

## Effects 60-67 (the GAME.BIN effects)

| Effect | Callbacks (start / update / draw / end) | Attached by | What it is |
|---|---|---|---|
| 60 | 0x800AD294 / 0x800AD348 / (empty 0x800AD450) / 0x800AD458 | `G_800A7E48` (0x800A7E94) on a racer hit by the blast wave | victim tint orange -> black over 800 ms while in control state 17 |
| 61 | 0x800A57C0 / 0x800ABA98 / (empty 0x800ABB8C) / 0x800ABB0C | no static caller found | companion of control state 34: start spawns two particle objects (kind 3 / 3 for 3000 ms and kind 3 / 5 for 5000 ms, following the racer +0x190) when the racer's current or requested state is 34 (0x800A57F0-0x800A5814); update ends it when the state is no longer 34 (0x800ABAC0-0x800ABAEC); end releases the particles and sends the racer event 6 (back to racing) if still in 34 (0x800ABB60-0x800ABB74) |
| 62 | 0x800A75D0 / 0x800A7918 / 0x800A7AE8 / 0x800AD270 | `PowerUp2EffectUpdate` 0x800AF440, SA module 5 (PYRA) | blast wave, above |
| 63 | `StunEffect*` (already known) | `RacerStun` 0x800A7FB4 (0x800A80A4), SA 7 | stun above the racer |
| 64 | 0x800AD518 / 0x800AD628 / 0x800A5F10 / 0x800AD6B8 | circuit-object module DOB 18 (id 53), two sites | object-driven flash: tweens (rotation-like -2457 swing 400 ms, 3-D draw), colour 0 -> (47, 0, 0) over 1000 ms; its exact role (which circuit object) is open |
| 65 | 0x800AD47C / none / 0x800A80F0 / none | `RacerMotion` 0x80097AA0 when locomotion is 4 (0x80097A14) and the vertical speed (+0x1DC) is >= 738; EXE 0x8004115C (generic object code with racer 0) | **splash (?)**: 750 ms life (+4), param = speed up to 4096, two tweens and a colour fade, 3-D draw; the locomotion 4 case is the "splash" state (`RacerSplashRelease` 0x80093C34) |
| 66 | 0x800AD6C0 / 0x800AD6C8 / 0x800AD6D8 / 0x800AD6D0 | none found | **unused**: all four callbacks are a bare `jr ra` |
| 67 | 0x800AD6E0 / 0x800A9548 / 0x800A99E4 / 0x800AD798 | `G_800945F0` and `G_80094670` (0x80094624, 0x800946A8) only while locomotion is 4, life 0x7FFFFFFF, one at a time; `G_800945F0` is called by `RacerPlaceOnTrack` 0x800A3350 | **splash trail / wake (?)**: start allocates 2340 bytes (15 entries of 156 bytes, `0x8004AB74`) with their flags cleared, update and draw walk them, end frees the block (0x8004AE44); `G_80094670` re-feeds it (0x800AA254) while the racer stays in locomotion 4 |

## Part ids (what "parts 5, 6, 16, 17" and "2-17" are)

`RacerPartNode(racer, id)` 0x80039260 looks the id up in the model's part table (byte 6 of each
8-byte entry = `part_id`, `formats/characters.md`) and walks to the node. Ids are the same body
parts for every character, in a different table order; from the rest-pose joints (tool
`mm_model.py parts`, character 0 V4, RUN.GC; the other characters follow the same pattern):

| Part ids | Joint (x, y) at rest | Reading (?) |
|---|---|---|
| 1 | (0, 64), 32 triangles, the highest joint | head |
| 2 | (0, 41), 79 triangles, the root joint | body / torso |
| 3, 5 | (+9, 40), (-9, 40) | upper arms |
| 4, 6 | (+11, 29), (-11, 29) | forearms or hands |
| 7, 10 | (+3, 24), (-3, 24) | upper legs |
| 8, 11 | (+5, 11), (-5, 11) | lower legs |
| 9, 12 | (+6, 3), (-6, 3) | feet |
| 14-17 | ROACH only (index 9): (+7, 35), (-7, 35), (+8, 23), (-8, 23) | an extra pair of limbs |
| 13 | MAW MAW only (index 7): (0, 36, 17) | tail or similar |

So type 0 hides **ids 5, 6 (and 16, 17 for ROACH): the arm on the negative-x side**; type 2 hides
every id except 1 and 13: only the head remains of the body (the hide list jumps from 12 to 14, 0x800AE9E8-0x800AE9F4, so part 13 of MAW MAW stays visible).

## Open questions

- What the second model (racer +0x2E8) is: its data is passed by the racer creator 0x80035DD4
  from globals (0x800682A4, 0x800682A8, 0x80065044); which file or block it comes from is not
  traced. Both types use the same instance.
- Names. "Giant stomp" and "head-only mortar" are readings of the behaviour; the second model
  has to be seen in game (or extracted) to confirm them.
- Which scale axis is which in effect 19 (x, y = 3.3, z = 2.25 in 4096 units from the
  formula) and the second instance's position relative to the racer (set by the model
  orientation code EXE 0x80037920, not read).
- Speed: no speed or grip change was found for type 0 apart from locomotion 9 (the same
  ground branch as 0); type 2 is slowed by locomotion 7. Whether the attack record flag word
  (+0x00 bit 4 copied to item word bit 20) changes anything for these two types is not read.
- `E_80039988` 0x80039988 writes racer +0x2EC (748) and +0x304 (772) from the locomotion state
  (2-4 and 7 use the word at 0x8006828C (corrected in batch 47, `locomotion.md`), others use the argument): role of those fields open.
- Effect 61 (control state 34): who attaches it and which event leads to state 34.
- Effect 64: which circuit object (DOB 18) it belongs to; effect 65's second creator at EXE
  0x8004112C.
- Effect 12 and 60: the burnt look is inferred from the colours only.

## Counters (this batch)

Rows in the companion list: understood = role established from the code (callbacks of effects
19, 20, 62, 60, 15, 66, 61, the two use functions, `InstanceSetScale`, `InstanceSetRotation`,
`RacerSetShading`, `BlastWaveHitRacer`); described only = effect 12, 64, 65, 67 callbacks (colours
and tweens read, role inferred (?)).

## Addendum (batch 39): where the second model comes from

Answer to open question 1. The second instance (racer +0x2E8) is a model from
`\MANIACS\DATA\VEHICLES.MNG;1`, chosen per circuit.

- Selector: circuit flags bits 4-7 (`content-tables.md`, circuit table 0x8006581C, word +8)
  index a table of words at EXE 0x8006805C: `0, 1, 0x40, 0x10, 2, 0, 0x80, 0x20, 4, 8, 0x101`
  (`E_8002F774` 0x8002F774, 0x8002F7C8-0x8002F83C; with `FeatureOn(5)` it returns the word at
  0x80068078 = 0x20 instead). The result is stored at 0x800682C4 by PRERACE 0x800C1F40.
  Value 0 = no vehicle, 0x80 = none either (racer creation skips 0 and 128, 0x80035F14-0x80035F1C),
  otherwise a one-bit mask: bit n selects block n of VEHICLES.MNG.
- Loading: PRERACE 0x800C23E0-0x800C2400 calls the file loader 0x8002BF70 with the string
  `\MANIACS\DATA\VEHICLES.MNG;1` (PRERACE 0x800C1BA4), the mask as 4th argument and the request
  buffer 0x800682B4. `E_80034418` (0x80034418, called by PRERACE 0x800C2478) then queues the load
  (0x8003C570 at 0x800345A4), the callback `E_80039A94` 0x80039A94 stores the loaded buffer
  base at 0x800682A4 (0x80039A9C), and 0x80025B4C `ModelLoadParts` builds the part nodes after the
  character models, leaving the end pointer at 0x800682A8 (0x80034668-0x80034670). 0x80035DD4
  packs {0x800682A8, 0x80065044, header words of the 0x800682A4 buffer +0x18..+0x1F} into the
  descriptor passed as the second model of `E_800346C8` (0x80035F3C-0x80035F84).
- VEHICLES.MNG has 8 blocks. Blocks 0-6 each hold one model in chunk type 0 (checked with the
  part-table reader of `mm_model.py`): block 0 has 7 parts (50 triangles seen with the known
  primitive kinds), blocks 1-6 one part each; plus a VRAM block and 1-3 sounds; block 7 has only
  sounds. No animation tracks. Block n is chosen by selector bit n (1 = block 0, 2 = block 1, 4 =
  block 2, 8 = block 3, 0x10 = block 4, 0x20 = block 5, 0x40 = block 6).
- Selector per circuit (nibble -> word): 0 or 5 -> 0 (SLICDICE, TOYSWEEP, KIDPARTY, RUNONCAR,
  OPERATIN, FROZENPO, TRAIN1, FLUME, ROLLERCO, WEBWARS, RESTAURA, SCAFFOLD, RATMAZE1, BONUS1-4); 6 -> 0x80
  (BATH, DOMESTIC, BATHROOM); 1 -> block 0 (FLYONBEE); 4 -> block 1 (JETSKI); 8 -> block 2 (DARKROOM,
  CONSOLE, STUDENT, NURSERY); 9 -> block 3 (GREENHOU, HANDHURD, CROQUET, DIY, BARBEQUE, JAP, TRAIN2);
  3 -> block 4 (RAMPSTEP, TURBOTUR); 7 -> block 5 (FIGEIGHT, LASER, WARGAME, SCALECTR, RATMAZE2);
  2 -> block 6 (SK8BOARD).

Consequences:
- The second model is a **circuit-dependent vehicle-type model**, not a character model; types 0
  and 2 show it (type 2 over a head-only racer, type 0 enlarged). So on circuits whose selector is
  0 or 0x80 there is no second instance and both use functions return 0 at 0x800AF878 / the
  equivalent in 0x800AF988 (what the item code does with that 0 is not checked: the power-up may
  simply do nothing there (?)).
- The names "giant stomp (?)" and "head-only mortar form (?)" stay readings. What each vehicle
  model looks like is not established: an attempt to render block 0 with the exporter (whose primitive
  table lacks kind 16 used by blocks 1-6, and which assumes character poses) gave an unreadable
  picture; a viewer for VEHICLES.MNG models is needed.
- The vehicle blocks carry sounds, so the model may be an engine-driven object (?).

## Addendum (batch 42): what the VEHICLES.MNG models are, final names

Viewer: `tools/reforged/vehicle_view.py` (new; reuses `mm_model.py`, handles chunk type 0, the flat
kinds 0 / 16 / 1 / 17 and, as a layout guess, kind 20; no animation tracks needed). Usage:
`tools/mung.py unpack VEHICLES.MNG --out DIR` then `vehicle_view.py DIR OUT`. The renders
were looked at in the scratch folder only (not stored in the repository).

| Block | Selector / circuits | What the model is (seen in 4 views) |
|---|---|---|
| 0 | 1: FLYONBEE | a **bee**: yellow and black striped body, pale translucent wings (7 parts) |
| 1 | 2: JETSKI | a red and white **jet-ski** with a windscreen |
| 2 | 4: DARKROOM, CONSOLE, STUDENT, NURSERY | a grey **space fighter** with hexagonal engine pods |
| 3 | 8: GREENHOU, HANDHURD, CROQUET, DIY, BARBEQUE, JAP, TRAIN2 | a wooden **mallet** (croquet-style, round head on a handle) |
| 4 | 0x10: RAMPSTEP, TURBOTUR | a red **wheeled vehicle** (a small car, wheel hub visible) (?) |
| 5 | 0x20: FIGEIGHT, LASER, WARGAME, SCALECTR, RATMAZE2 | an olive **tank** with a turret and tracks |
| 6 | 0x40: SK8BOARD | a flat board with two bars: a **skateboard** (?) (kind-20 triangles read with a guessed layout) |

So the second instance is **the circuit's themed vehicle or tool**, and the power-ups use it:

- **Type 2 (effect 20)**: the racer's body is hidden except the head (and MAW MAW's part 13), the
  vehicle is shown, the racer is slowed (locomotion 7) and the attack button lobs a projectile that
  explodes into the blast wave (effect 62). On a tank circuit this is a **tank with the driver's
  head out of the hatch firing shells**. Final name: **vehicle mortar** (tank on tank circuits, bee,
  jet-ski, fighter, mallet... elsewhere: the shell logic is the same) (?: names per circuit
  follow the model seen, the behaviour is from the code).
- **Type 0 (effect 19)**: the same vehicle grows to a large size, the racer's negative-x arm
  is hidden, and the attack button swings it down so that racers in front are flattened (fall
  reason 8). Final name: **giant vehicle smash** (a giant mallet on the croquet group, a giant tank,
  bee...) (?).
- Both need the circuit to have a vehicle: circuits whose selector is 0 or 0x80 have no second
  instance and `PowerUp0Use` / `PowerUp2Use` return 0 there.
