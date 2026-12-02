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
`GameStateWord`, `Vec3Zero`.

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
