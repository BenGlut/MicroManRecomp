# Race camera and joint rotation (read in batch 13)

Read from the code. Camera zones (chunk 5): `formats/tables.md`. "(?)" = role inferred from
where it is called, not confirmed in game.

## Camera state (EXE 0x8006FFAC)

| Address | What |
|---|---|
| 0x8006FFAC | current preset (0-11) |
| 0x8006FFB1 | 1 = cut (no blend) |
| 0x8006FFC8 + 0x1C * k | blend state of the 8 blended camera values (k = 0-7), duration in ms |
| 0x800700B0 + 36 * preset | preset records: target position (s32 x, y, z at +0, +4, +8), angles, distance, blend (`CameraPresetSetTarget` 0x800228F4) |
| 0x80070260 | view rotation used by `ModelListDraw` (`CameraMatrixSet`) |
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
| 4 | `RaceViewCamera` | behind the racer at 200 with the racer's heading (+0x13E) |
| 5 | PRERACE 0x800C48BC, 0x800C632C; `RaceViewCamera` | pre-race shot aimed at the racer |
| 6 | 0x800B09F4, PRERACE 0x800C7248 (750 ms) | zone camera framing several racers (`RaceViewCamera` case 6: centre of the human racers, 0x80096668) |
| 7 | 0x800B853C (500 ms) | object close-up (?) |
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
