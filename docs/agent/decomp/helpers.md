# Small helpers (batch 21)

Short functions read one by one to raise coverage; each one's arguments and effect are in
its `symbols.toml` note. Grouped here so the families are easy to find.

## Circuit table registration (EXE 0x80029224..0x8002A69C)

Every circuit chunk the race uses is registered as `{pointer, count}` in a global, with a
setter, a getter by index and a clear:

| Data | Globals | Set | Get | Clear |
|---|---|---|---|---|
| floor direction patterns | 0x800652B0 / B4 | `FloorDirPatternsSet` | `FloorDirection` | `FloorDirPatternsClear` 0x80029244 |
| floor trigger patterns | 0x80065338 / 3C | `FloorTriggerPatternsSet` | `FloorTriggerAt` | `FloorTriggerPatternsClear` 0x8002931C |
| floor material patterns | 0x80065340 / 44 | `FloorMaterialPatternsSet` | `FloorMaterialAt` | `FloorMaterialPatternsClear` 0x80029398 |
| camera zones (chunk 5) | 0x80065348 / 4C | `CameraZonesSet` | `CameraZoneGet` | `CameraZonesClear` 0x80029414 |
| racing line (chunk 9) | 0x80065350..58 | `RacingLineSet` | `NodeGet` | `RacingLineClear` 0x800294A8 |
| pickups (chunk 6) | 0x80065444 / 48 | `PickupsSet` 0x8002A050 | | `PickupsClear` 0x8002A0E4 |
| markers (chunk 11) | 0x80065570 / 74 | `MarkersSet` | `MarkerGet` | `MarkersClear` 0x8002A49C |
| materials (chunk 14) | 0x800655A0 / A4 | `MaterialsSet` 0x8002A648 | `MaterialGet` | `MaterialsClear` 0x8002A664 |

`CircuitPointersClear` 0x80027D50 clears the loaded-circuit globals 0x80065050..58.

## GTE (EXE 0x8001A338..0x8001AC2C)

`GteSetTranslation`, `GteSetMatrix`, `GteSetRotation`, `MatrixIdentity`, `GteSetLightMatrix`,
`GteSetColorMatrix`, `GteSetBackColor` / `GteGetBackColor` / `GteRestoreBackColor` (copy at
0x80019E54), `GteLightsDefault` (no lights, full back colour: the default mesh lighting),
`GteSetScreenOffset` (OFX/OFY), `GteSetZAverage` (ZSF3 = 1365, ZSF4 = 1024).

## Models and instances

Instance: `InstanceSetPosition`, `InstanceMove` (s16 position +0x18..+0x1C), `InstanceHide`
/ `InstanceShow`, `AnimCurrent`. Whole-model settings walk the node tree with a callback:
`ModelSetShade` (+0x6D), `ModelSetDepthBias` (+0x6C), `ModelSetMeshFlags` (+0x6E bits 0-5).

## Camera, sound, race

`CameraRelative` (position minus camera), `CameraPresetTargetGet`, `SoundVoiceState`,
`MusicStop`, `RacerSetBraking`, `BestLapCompare` (sort by best lap +0x240),
`ProjectionSetup`, `Vec3Zero`.

## Power-up effect callbacks (GAME.BIN 0x800ABD58..0x800AFFBC)

Called through the effect objects (no direct callers), they show what three power-ups do to
the racer that has them:

| Callback | Effect |
|---|---|
| `RacerSetConfused` 0x800AFD98 / 0x800AFDB8, `ConfusedEffectEnd` 0x800AFF10 | racer +0x320 bit 0: left and right swapped (human), wobbly steering (AI) |
| `FloatEffectStart` 0x800AFFBC | locomotion state 8 (floating at a surface) |
| `SizeEffectEnd` 0x800AFD60 | ends a size change: radius +0x160 back to race setting 21, locomotion 0 |

`RacerEffectUnlink` / `RacerEffectUnlink2` clear the racer's effect link +0x2AC.
Which power-up type owns which callback is not read yet.

# Batch 22: function tables (coverage push to 20%)

Functions found through the game's own tables, so their role is known from where they
sit (level `described` since batch 23, except the few whose role is clear); each `symbols.toml` note lists what the code does (calls with constant arguments,
racer flag bits set or cleared, fields written). Many are understood at the level of
"what it does" rather than "why": the gameplay meaning of some flags and object kinds is
still open, and such notes say so with (?) or status "guessed".

## Racer control states (114 functions, `items-triggers.md`)

`State<N>Enter` / `State<N>Update` / `State<N>Exit` for the 57-state table at GAME.BIN
0x800BE098 (shared handlers: `State4to6*`, `State7_8*`, `State18_19Enter`,
`State13_53Exit`). Every handler takes (context, slot), uses `racers[slot]` and first asks
0x80053540 / 0x80053570 (state machine checks, not read). The 96 short ones are documented
from their code; 18 long ones (start, countdown, warp, event shots, end of race) are only
named.

Reaction states mostly do: `RacerItemEnd`, a reaction animation (15, 24, 25, 27, 36, 40),
racer +0x31C bits 19-24 / 31 and +0x320 / +0x324 bits on enter, cleared on exit with
`RacerSetMoveMode`.

## Object kind presets (24 functions, EXE table 0x800680B8)

`ObjKind<N>Preset` for kinds 0-26: each writes constants into a 56-byte object (life +0x24,
vertical speed +0x30, three values +0x32..+0x36, size +0x4E, durations +0x50 / +0x54,
blend bits in +0x4C). The 100 x 56-byte pool (`AiHintPoolCreate`) is the AI hint pool, not particles (batch 52, `particles.md`).

## Race object types (GAME.BIN 0x800C0468, 16 bytes per type)

`RaceObjType<T><Slot>` for types 1-6: slot +4 is called by `ObjTypeCallA` from `ObjectsDraw`
(draw), slot +12 by `ObjTypeCallC` (destroy, default 0x8002432C); slots +0 and +8 are named
by position. Circuit objects are created by `ObjCreateKind<K>` (kinds 1, 29, 36, 50, 61, 62,
65, 66, 67) through `ObjectAlloc(kind, size)`, each reading its record and returning the next.

## Others

Effect callback dispatch (`EffectCallSlot4/12/16`: the model set's tables at set +4, +0xC,
+0x10, indexed by effect id), effect timers (`EffectFadeOut250/500`, `EffectGrow300/327`),
`EffectObjectRelease`, `ObjectExpire`, `RacerAddExternalPush`, `RacerFlagsClear`,
`RacerShowModel` / `RacerHideModel`, node and particle pools, `TriggerFallReason` (trigger
code -> fall reason, matching `items-triggers.md`), race sounds 19-21, `RaceCameraShake`.

# Batch 26: widely used helpers

- **Tweens** (EXE 0x8003A784..0x8003AC54): a value that moves from `from` to `to` over a
  duration on the ms clock, with a curve type. `TweenSet16` / `TweenStart16` (s16: from +8,
  current +0xA, to +0xC, duration +4, start +0, curve in the top nibble of +0xC),
  `ColorTweenSet` / `ColorTweenStart` (3 bytes each at +8, +0xC, +0x10), `Tween32Set` /
  `Tween32Start` (s32 at +8, +0xC, +0x10). Effect fades and ramps (`EffectFadeOut250`, ...)
  are tweens.
- `RacerPartNode(racer, part id)`: a node of the racer's model by part id; the power-ups that
  change the model hide and show parts through it.
- 3D sprites (described): `Sprite3DBegin`, `Sprite3DPoint`, `Sprite3DTriangle` build camera-
  facing primitives with a packet kept below the stack pointer (75, 51 and 21 callers);
  `SpriteDraw3D` draws one; `ParticleSpawn` creates an emitter object (type descriptor 0x80068190) in the shared object pool (batch 52, `particles.md`).

`describe.py batch --apply` was run again so that the generated descriptions use these
names.

# Batch 27: the state machine library (EXE 0x80052974..0x80053700)

Used by the racers' control states (context 0x800BE434) and by the menus. A context is
`{u32 word0, entries*, ?, states*}`: word0 bits 0-11 = number of slots, bits 12-23 = the slot
being run, bits 24-27 = which clock times it; each slot has a 12-byte entry whose first word
holds the current state (bits 7-13), a requested state (bits 14-20) with its priority
(bits 21-23) and "just entered" (bit 31), and whose second word is the time the state
started; the state table has 16-byte records `{info, enter, update, exit}` (byte 3 of info =
flags).

| Function | Use |
|---|---|
| `StateMachineRequest(context, slot or -1, state, priority)` 0x800532A0 | ask for a state |
| `StateGet` 0x80053360, `StatePending` 0x80053388 | current / requested state of a slot |
| `StateJustEntered` 0x80053540 | first run of the state (one-time work) |
| `StateFirstOfState` 0x80053570 | no lower slot is in the same state (work done once for everybody) |
| `StateElapsed` 0x80053468 | time in the state |
| `StateCount` 0x80053410 | slots in a given state |
| `StateInfoFlags` 0x800533C4, `StateFlagsOfSlot` 0x800533DC | byte 3 of a state's info |

These sit above the approximate Sony SDK boundary (`LIB_START` 0x80049000 in `funcs.py`), so
they are not in the game counters although they are game code: the boundary needs checking.

## EXE math helpers (batch 27)

Fixed point with 4096 = 1.0 and 4096 = one turn. `FixReciprocal(x)` 0x80019D0C =
0x1000000 / x; `ArcSin(s)` 0x80019D94 (table 0x80015CBC, s clamped to +-4096) and `ArcCos`
0x80019E00 (= ArcSin - 1024); `FixTan(angle)` 0x80019E18 (sine table 0x80017CC0, 0x7FFFFFFF
when the cosine is 0); `VecLengthXY` 0x8001A44C, `VecLengthSq` 0x8001A71C (x²+y²+z² >> 12),
`VecScaleXY(out, v, s)` 0x8001A4AC, `VecDiv(out, v, d)` 0x8001A684. Only described (GTE code,
not checked value by value): `FixSqrt` 0x8001A0A8 (a 4.12 square root, renamed in batch 66; first read as an inverse) and the matrix products `MatrixMul`
0x8001AA6C (used by `NodeDraw` and `CameraMatrixSet`), 0x8001A11C, 0x8001A248.

The machine itself (batch 28): `StateMachineInit` EXE 0x8005313C, `StateMachineTick`
0x80052D04 (timeout event, then the update function), `StateSlotEvent` 0x80052B7C (event ->
rule list -> queued state). Requests are **events**, not states: `items-triggers.md`, "Events
and transition rules". Note that `StateMachineInit` and the tick sit above `LIB_START`, so
`funcs.py status` does not count them.
