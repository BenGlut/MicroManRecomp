# Reforged hooks: where to change what (index, written 2026-12-03)

A practical index for building "Reforged" and mods. It copies facts from the area docs and
points back to them; it adds nothing new. Read the source doc before patching: it has the
proof addresses and the caveats.

Conventions:

- Addresses are guest RAM addresses of the PAL game (SLES-01921). "EXE" = main executable
  (below 0x80049000 the game engine, above it the Sony SDK); "GAME" = `GAME.BIN` race overlay;
  "FRONTEND", "CHARSEL", "TRACKSEL", "PRERACE", "RESULTS" = the other overlays
  (`game-structure.md`). Game state block = EXE 0x80065A0C ("state +N" = that address + N).
- **Status** column (the weakest statement of the source doc is kept):
  - `code` = read from the code or the disc data, not run. Nothing here was executed unless it says `game`.
  - `game` = run or seen in the game (test copy), as the source doc says.
  - `test` = checked by an offline test against the disc data (unit tests, not the running game).
  - `guess` = the source doc marks it "(?)", "guessed", "inferred" or "not tested".
- A patch word shown as `old -> new` is a MIPS instruction word as the docs quote it.
- Mod mechanisms (how a patch is applied) are in `workflows/modding.md` (disc overlays, `--grow`,
  `--big-heap`) and `decomp/drawing.md` section 6 (function entry hooks). No game data goes in the repo.

Sections: 1 Display, 2 Renderer hook points, 3 Camera, 4 Gameplay tuning, 5 Unlocks and cheats,
6 Content, 7 Save file layout; then "Verified in game so far", "To test" and "Doc contradictions".

---

## 1. Display

### 1.1 Widescreen

| What | Where | Current value | What to change | Status | Source |
|---|---|---|---|---|---|
| Native WIDESCREEN option (menu) | OPTIONS > GRAPHICS OPTIONS > WIDESCREEN (item id 19, text 11); also the pause menu GRAPHICS OPTIONS inside a race | off (BSS default 0) | switch it on in the menu; effect = same 512 px stretched over 16:9, x scale 1.125 (anamorphic), vertical FOV unchanged | **game** (2026-12-03, demo race on the test copy: with the byte at 1 the scale vector 0x80064C5C reads x = -4608, y = -4096; at 0 x = -6144: the picture is squeezed to 3/4 in width, the anamorphic 16:9 image) | `camera.md` Batch 49 "Projection", `frontend.md` Batch 60 sect. 3-4 |
| Widescreen option byte | state +0x3AE = RAM 0x80065DBA; set only by the options menus: FRONTEND store `sb` at 0x8008A2EC, pause-menu confirm at GAME 0x8009D720 (copy at 0x800C120A) | 0 | write 1 before `CameraSetAspect` runs (callers `PreraceInit` 0x800C2194, GAME 0x800A3030, 0x8009DA88) | **game** (written through the debug server before the race: takes effect) | `frontend.md` Batch 60 sect. 4; `camera.md` Batch 49 |
| Force the option at load | the 20 option bytes at profile offset 0x000 (state +0x39C..+0x3AF) are copied on load of profile 0, so a save with byte +0x3AE = 1 starts wide | 0 | edit the byte in a copy of a card (`save-data.md` layout), or patch the store | guess (path read, not run) | `memcard.md`, `frontend.md` sect. 4, `save-data.md` |
| Force the `wide` argument | `CameraSetAspect(wide, aussie)` EXE 0x800234D4: stores `wide` at 0x8006FFB0 | argument comes from the option byte | hook/patch to pass 1 | code | `camera.md` Batch 49 |
| Aspect constants, wide branch | EXE `lui a2,1` 0x800234F8; `ori v1,zero,0x9000` 0x80023500 | V0 = (w/h) * 0x9000 * 4096 / 0x10000 = (w/h) * 2304 (512x256: 4608 = x1.125) | for display aspect A with render width w: `V0 = 4096 * (w/h) / A` by changing these two constants | code | `camera.md` "For Reforged" |
| Aspect constants, 4:3 branch | EXE `addiu a2,zero,16384` 0x80023504; `addiu v1,zero,12288` 0x80023508 | V0 = (w/h) * 3072 (512x256: 6144 = x1.5) | same formula: `V0 = (w/h) * v1 * 4096 / a2` | code | `camera.md` "For Reforged" |
| Screen scale vector | EXE 0x80064C5C (V0 x), 0x80064C60 (V1 y, 4096), 0x80064C64 (V2, 4096); only the low 16 bits are used (0x8001A9A0); `CameraMatrixSet` 0x80023628 multiplies every model / sprite matrix by it | V0 4608 or 6144, V1 4096 | write V0 directly; then call `ProjectionSetup(0x80079258, H)` 0x80028790 so the cull frustum follows | code | `camera.md` Screen scale (batch 27), Batch 49 |
| AUSSIE MODE sign flip | `CameraSetAspect` 2nd argument = `FeatureOn(8)`: V0 and V1 stored positive instead of negated (image turned over 180 degrees (?)) | off | feature 8 (earned by progress, section 5) | guess | `camera.md` Batch 49, open question 6 |
| True extra width (more pixels) | width halfword 0x80079258 (height 0x8007925A); then `CameraScreenCentreSet(w/2, h/2)` 0x80023598, `GteSetProjection` / `ProjectionSetup`, `CameraSetAspect` (uses w/h automatically); the HUD follows W where it is proportional (section 1.3) | 512 x 256 | raise the width word | guess ("not tested here") | `camera.md` "For Reforged" (real extra pixels), `hud.md` sect. 10 |
| Culling guard band | tables 0x80076164 / 0x80076184, guard 2337 / 2048 px, far distance 0x5000 (read from 0x80065098) | | already covers extra width for culling | code | `camera.md` Batch 49 |

### 1.2 FOV, resolution, video mode

| What | Where | Current value | What to change | Status | Source |
|---|---|---|---|---|---|
| Projection distance H (GTE H) | immediates `addiu a2,zero,512` at EXE 0x800471D8 (boot); `addiu a1,zero,512` at GAME 0x800A3068, PRERACE 0x800C2170 and 0x800C7E84; stored as halfword 0x80076140; **leave 0x800C7E4C (= 96, first call of `PreraceDrawScene`)** | 512: tan(half horizontal) = 1/3 (36.9 deg total), tan(half vertical) = 1/4 (28.1 deg), 4:3 mode | lower H for a wider FOV: H = 384 gives 47.9 x 36.9 deg (4:3), H = 341 about 53 x 41; the cull frustum recomputes, HUD does not depend on H | code | `camera.md` "For Reforged" (wider FOV), Batch 49 |
| Widescreen option FOV | formula `tan(half horizontal) = (w/2) / (H * abs(V0) / 4096)` | 256 / (512 * 1.125) = 0.444 (47.9 deg) horizontal | none (shows the effect of V0) | code | `camera.md` Batch 49 |
| Pull the camera back instead | chunk 5 (a, b) of the circuit, used by presets 6 and 9 (`formats/tables.md`) | per circuit | scale a and b (`make_mod --edit camera-zones --factor F`) | game (x1.8 on GREENHOU) | `STATUS.md` #7, `camera.md`, `formats/tables.md` ("Proven: scaling (a, b) pulls the camera back") |
| Preset 4 distance constant | `addiu` 200 at GAME 0x80096DE4 / 0x80096E20 | 200 | no effect: preset 4 is never selected | code | `camera.md` Batch 49 |
| Video mode | `SetVideoMode` EXE 0x80047C3C; table `{w, h}` per mode at 0x80068AAC (stride 4); boot and race call `0x80048774(3, 1)` at 0x800471AC | mode 3 = 512 x 256 (not interlaced); modes 0-9 = 256, 320, 384, 512, 640 wide at 256 lines then at 512 lines | `addiu a0,zero,3` at 0x800471AC -> 4 gives 640 x 256; the FMV return calls (INTRO 0x800857DC / 0x8008592C, SCRIPT 0x8008841C) also pass 3 | guess ("untested") | `camera.md` Batch 49, open question 7; `drawing.md` sect. 2 |
| Screen position option | `DisplayPositionSet(x, y)` EXE 0x80048850 writes `FS+20/22` (start 5, 20); options bytes state +0x3AC, +0x3AD (s8); applied by `OptionScreenPosition` 0x8008A2AC | menu value | none | code | `drawing.md` sect. 2, `frontend.md` sect. 3 |
| Background | `BackgroundSet(clear, r, g, b)` EXE 0x80048864; boot calls it with clear = 0 (0x800471C4) | no automatic clear | | code | `drawing.md` sect. 2 |
| Screen cover tile | `ScreenCoverSet(colour*)` GAME 0x8009A9A4, full-screen `RectFill` at OT slot 258 | one frame | | code | `drawing.md` sect. 3 |

### 1.3 HUD anchoring (race HUD, GAME.BIN)

Size words 0x80079258 / 0x8007925A are the reference. the height is 256 (`hud.md` was corrected from "about 240 (?)"; `camera.md` Batch 49: mode 3 = 512 x 256).

| What | Where | Current value | What to change | Status | Source |
|---|---|---|---|---|---|
| Slot panels of VS / VS TEAMS | `G_8009A638(slot, &x, &y, &left)` GAME 0x8009A638-0x8009A754 (modes 0, 1 only) | proportional to W: 122 / 4096 and 3973 / 4096 | follows W if the width word is raised; else hook it and anchor to the screen edges | code | `hud.md` sect. 3, 10 |
| Left literals | `HudChallenge` panel x = 14; time and TIME label x = 32; LAP label 56; numerals 56-65 | literal pixels from a 512 screen | shift by the left-edge offset | code | `hud.md` sect. 10 |
| Right literals | 424, 426, 430, 480, 488, 489 (`HudChallenge` rank list, `HudRaceTime`, `HudDrawTime`, token counters, clock icon) | literal pixels from a 512 screen | shift by (W - 512) | code | `hud.md` sect. 10 |
| Message banner | centred with W and 0.8 H | relative | none | code | `hud.md` sect. 10 |
| Target markers, pickup sprites | projected positions (+0x328 / +0x32A, `SpriteDraw3D`) | follow the 3-D projection | the camera aspect has to change as well | code | `hud.md` sect. 10 |
| Single patch point for all 2-D HUD / menu draws | `SpriteDraw2D` EXE 0x80051ED0 and `DrawText` EXE 0x80053780 receive the final pixel position (not the 3-D sprites / target brackets, which use 0x80048D48 and `SpriteDraw3D`) | positions in a 512 x 256 space | add an offset by anchor group | code | `hud.md` sect. 10, `drawing.md` sect. 6 |
| HUD functions to hook, one per mode | `HudVs`, `HudVsTeams`, `HudChallenge`, `HudTimeTrial`, `HudBonusRound`, `HudRacerPanel`, `HudLapCounter`, `HudRaceTime`, `HudDrawTime`, `HudRankRow`, `HudMessageBanner`, `HudTargetMarkers` (addresses in `hud.md`); `RaceDraw` GAME 0x800A40E8 | | | code | `hud.md` sect. 1, 4-8, 10 |
| HUD OT slot | HUD passes OT index 0 (front-most) | | keep the HUD in front of a native renderer | code | `drawing.md` sect. 2 |

### 1.4 Frame rate and pacing

| What | Where | Current value | What to change | Status | Source |
|---|---|---|---|---|---|
| Race flip rate | `FramePeriodSet(vblanks, nowait)` EXE 0x800488D4 (bits 4-7 of `FS+0x2C`, `FS` = 0x8007924C); race callers GAME 0x800A3058 (`G_800A2FB8`), PRERACE 0x800C2000 | 2 vblanks in races = 25 Hz on PAL (50 Hz); 1 in menus, intro, results, track / charsel / tournament selection (callers 0x80088FA8, 0x80086D80, 0x800856D0, 0x80085820, 0x800880E8, 0x800870DC, 0x8008E11C) | nothing documented as a tested change; the argument of the race call is the place to look | guess (the rate is read; a higher rate was never tried) | `drawing.md` Batch 51 sect. 1 |
| Variable frame time | `ms` since previous flip = u16 0x80079270 (`FS+0x24`), from `ClockNow(0)` in `FrameFlip` 0x80047F1C (0x800481BC..0x80048208) | about 40 ms in races | logic code scales with it (velocity x frame ms / 1000, gravity 239 per 40 ms frame) | code | `drawing.md` sect. 1, `racer-physics.md` Batch 63, `locomotion.md` sect. 5 |
| Pacing loop | `FrameFlip`: `VSync(-1)` 0x8005125C, busy wait to target `[0x80068AA4]`, `VSync(0)` at 0x800481B4 unless bit 12 of `FS+0x2C`; "late" flag bit 11 | | | code | `drawing.md` sect. 1 |
| Camera orbit speed unit | presets 1 / 11 turn by `rate * frame_ticks / 1000` per frame, `frame_ticks` = u16 0x80079270 | unit = ms (40 per 25 Hz frame; `camera.md` open question 1, answered) | | code (read, not run) | `camera.md` open question 1 |
| A host frame boundary | entry of `VSync(0)` call 0x800481B4, `PutDispEnv` 0x8004E268, `FrameFlip` 0x80047F1C | flip mode PENDING | | code | `drawing.md` sect. 6 |

---

## 2. Renderer hook points (modern renderer)

The runtime mechanisms are in `psxrecomp/docs` (named by `drawing.md` sect. 6): function entry hooks and replacements
(`MOD_FUNCTION_REPLACEMENTS.md`; the entry must be in `mod_function_entry_funcs` of `game.toml`, 64 at most, two used today:
0x80029330, 0x800293AC), host-built GPU packets (`HOST_GPU_DRAW.md`), render passes (`RENDER_PASSES.md`), widescreen / PGXP
(`NATIVE-WIDE-PROJECTION.md`; `game.toml [widescreen.cull]` already lists the SXY reads 0x8001B7DC.., 0x8001EE30..). All rows
are static readings (nothing run), except where noted.

| What | Where | What is there | Status | Source |
|---|---|---|---|---|
| Every circuit triangle in world space | entry of `CircuitFlush` EXE 0x80028C48 or `PolysTransform` 0x8001B6A0 | cell-list pointers at 0x800750D4, count `[0x80075070]`; each list = `{u16 kind, u16 count, records}` in absolute world s16 (`formats/circuit.md`); view 0x800702A0 / 0x80070260; scale vector 0x80064C5C; H = `[0x80076140]`; chunk 0 block chain `[0x80065050]` | code | `drawing.md` sect. 6 |
| Visible blocks / cells | exit of `CircuitDrawVisible` 0x80027A5C; `CircuitBlockDraw` 0x80020A28 per block | block list 0x800760D4; world draw uses 0x80070260, scales it by the vector at 0x80027A5C | code | `drawing.md` sect. 6, `camera.md` Batch 49 |
| Ground sheets (chunk 10) | 0x800243BC | list head 0x80064FA8; per-cell data not decoded | code | `drawing.md` sect. 6, 7 |
| Every model polygon with world transform | entry of `NodeDraw` 0x80026A2C (a0 = node) or `MeshDraw` 0x8001EBC4 (a0 part list, a1 flags, a2 bias, a3 shade) | node: world matrix +0x30 (translation +0x44), mesh pointer +0x70, depth bias +0x6C, shade +0x6D, mesh flags +0x6E; GTE RT / TR = node world x 0x800702A0 x scale; racer nodes via `RacerPartNode` 0x80039260 / racer +0x42C tree; vertices in joint-local space | code | `drawing.md` sect. 6, `models.md` |
| Skeleton matrices for native character models | after `NodeTransformUpdate`; racers +0x45C.. | bone matrices ready | code | `drawing.md` "What it means for Reforged", `plans/model-replacement.md` |
| One call per model list | `ModelListDraw` | | code | `drawing.md` "What it means for Reforged" |
| Billboards / effect sprites | entry of `SpriteDraw3D` 0x8001B2B4 | object world position +4..+12, size +0x18, descriptor +0 | code | `drawing.md` sect. 6 |
| 2-D HUD / menu | `SpriteDraw2D` 0x80051ED0, `SpritePacketBuild` 0x80048B58, 0x80048D48, `RectFill` 0x8005146C, `DrawText` 0x80053780 | screen pixels in a 512 x 256 space | code | `drawing.md` sect. 6 |
| All primitives in screen space | entry of `DrawOTag` 0x8004E104 (once per flip from 0x80048240; also 0x80057D6C) | compacted OT (`buf + 8368`, 2052 slots), SXY already clamped to the PSX range, world position and exact depth lost (slot = OTZ >> 5): needs PGXP depth | code | `drawing.md` sect. 6 |
| Frame boundary / logic tick | `VSync(0)` call 0x800481B4, `PutDispEnv` 0x8004E268, `FrameFlip` 0x80047F1C | | code | `drawing.md` sect. 6 |
| Camera after update | after `CameraPresetUpdate` 0x80022410 (last call 0x800228C8 `GteSetScreenOffset`) | matrices 0x800702A0 (world to view) / 0x800702C0 (camera to world), copies 0x80070260 / 0x80070280; OFX / OFY set there | code | `camera.md` Batch 49, `drawing.md` sect. 6 |
| Frame loop | `GameLoop` EXE 0x80047490 (loop head 0x800474FC), `StateMachineTick` 0x80052D04, `StateMachineDrawAll` 0x800536D4, `FrameFlip` 0x80047F1C, `DrawAreaSet(0)` 0x80053E60 | one full-screen view, no split screen | code | `drawing.md` sect. 1, 2 |
| Double buffer and OT | two structs of 8372 bytes at `FS+0x34` (0x80079280, 0x8007B334); OT of 2052 words at `+164`; OT base `[0x8007924C]` = `&ot[2]`; `DrawOTag(&ot[2051])` draws high index first (far first, slot 0 = front-most) | 512 x 256 | code | `drawing.md` sect. 2 |
| Primitive buffer | 2 x 130000 bytes (`main` calls `0x80048720(0x1FBD0)`); pointer `[0x80068AFC]`, counter `[0x80068B00]` (zeroed once per loop pass, 0x8004755C) | `MeshDraw` and `PolysTransform` stop at count + next list >= 3000; the byte limit is only checked by 0x80053E60 and `RectFill` | code | `drawing.md` sect. 2 |
| Depth to OT slot | GTE `ZSF3 = 1365`, `ZSF4 = 1024` (`GteSetZAverage` 0x8001ABD0); OTZ < 32 dropped; `slot = (OTZ >> 5) + 2 * bias + size / 8`, wrapped by a mask | 32 view z-units per slot; circuit window 2048 slots; models `SetOtWindow` globals 0x80064C48 / 4C / 50, default `{2, 2048}` | code | `drawing.md` sect. 3 |
| Depth biases a native renderer must honour | circuit polygon: low 5 bits of the vertex-2 pad (+0x16), above 16 = nearer; model node +0x6C (s8, +2 slots per unit, positive = farther); sprites a2 (positive = farther, absolute slot, 2 slots nearer than a mesh of equal z) | | code | `drawing.md` sect. 3, notes after sect. 6 |
| One-sided, no fog, no circuit lighting | race draw | PRERACE lineup uses depth-cue fog towards (144, 136, 184) | code | `drawing.md` notes, `results-prerace.md` Batch 61 |
| Pass windows (extra geometry) | globals 0x80065044..0x8006504C hold pass windows and model lists (pass 3 = list 0x80065044, pass 2 = 0x80065048) | extra geometry belongs in the circuit window | code | `drawing.md` "What it means for Reforged", sect. 3 |
| Textures / palettes | each textured packet carries its own tpage and CLUT; VRAM image loaded with the circuit / character; racer palettes rewritten at race time | read VRAM at draw time, not from the file | code | `drawing.md` sect. 5, `formats/characters.md` |
| Frame time for interpolation | `ms` u16 0x80079270 | 25 Hz flips, variable step | code | `drawing.md` notes after sect. 6 |
| Limits the stock path has (native path has none) | 3000 primitives, 1024 lists | | code | `drawing.md` notes after sect. 6 |
| View frustum used for culling | `ProjectionSetup(size*, H)` EXE 0x80028790 builds 12 corner rays; used by `CircuitDrawVisible` and the block code | far distance 0x5000 | code | `camera.md` Batch 49 |
| First decompiled function running in game | package `mmr.decomp`, `mod_function_entry_funcs`, counters via `mod_cmd mmr_decomp_stats`; trigger code of a floor sub-cell 0x80029330 (160 calls in the first seconds of the demo race) | | game | `STATUS.md` #12, `workflows/decompilation.md` |

---

## 3. Camera

### 3.1 State and presets

| What | Where | Current value | What to change | Status | Source |
|---|---|---|---|---|---|
| Current preset | EXE 0x8006FFAC (0-11) | initial 0 (`CameraInit` 0x80022C2C) | `CameraPresetSelect(preset, blend)` 0x8002334C | code | `camera.md` |
| Cut flag | 0x8006FFB1 | 1 = no blend (snap) | set 1 to snap blend slots | code | `camera.md` |
| Blend slots | 0x8006FFB8 + 0x1C * k, k = 0-7 (0 / 1 screen centre x / y, 2-4 target x y z, 5 distance, 6 height, 7 yaw); values `<< 4` | | | code | `camera.md` Batch 49 |
| Preset records | 0x800700B0 + 36 * preset (12 records, end 0x80070260): +0/+4/+8 target s32, +16 distance, +20 height, +28 yaw (4096 per turn), +32/+34 screen centre | initial tables EXE 0x80064C68, 0x80064CF8, 0x80064D88 | write per frame for a custom camera | code | `camera.md` Batch 49 |
| Presets chosen by the game | 9 normal zone camera (GAME 0x8009BB70, 0x800A3320, 0x800A3A14); 6 multi-racer zone camera (0x800B09F4, PRERACE 0x800C7248 750 ms, `CameraSwingToZone` 0x800971BC); 5 pre-race (PRERACE 0x800C48BC, 0x800C632C); 8 event shots, 750 ms (states 50-52); 11 fast orbit 1024 per unit, finish / win (?) (0x8009EE4C); 7 path (fly-by) camera 0x800B853C, 500 ms | | | code | `camera.md` Batch 49 "Who chooses a preset" |
| Presets never selected | 0, 1, 2, 3, 4, 10 (14 call sites, all constant); `CameraPresetCycle` 0x80021928 and `E_80022AF0` have no caller | preset 10 = free slot, same vector mode as 7 | use preset 10 for a free camera | code | `camera.md` Batch 49 |
| Zone camera data | chunk 5 records `{s16 a, s16 b, u16 yaw}`, picked by floor byte 4; distance a, height b, yaw = 2048 - yaw; current zone pointer 0x800700A8 (`CameraZoneSetCurrent` 0x80023668); blend 2400 ms | per circuit | `make_mod --edit camera-zones --factor F --turn T` | game (factor 1.8) | `formats/tables.md`, `STATUS.md` #7, `camera.md` |
| 300 ms rule | `CameraPresetSetTargetPos` blend becomes 300 ms for the Z component only, when mode word 0x80065A10 bits 6-8 >= 2, preset 6, blend not 0 (0x80023194..0x800231A4) | | | code | `camera.md` Batch 49 corrections |
| Camera scale per locomotion state | EXE 0x80065578 (10 words; first halfword 0x1800 = x1.5 for states 1, 3, 4; 0x1000 for the rest) | | one word per state | code | `locomotion.md` sect. 1, 5 |
| Orbit presets | presets 1 and 11 turn `rate * frame_ticks / 1000` (rate 170 / 1024), magic divide at 0x800224E0..0x80022530 | | | code | `camera.md` Batch 49 |

### 3.2 Free camera

| What | Where | Current value | What to change | Status | Source |
|---|---|---|---|---|---|
| Matrix-level free camera (recommended, independent of presets) | after `CameraPresetUpdate` (hook its return, last call 0x800228C8): write the MATRIX at 0x800702C0 (camera to world: s16 rotation +0..+0x10, s32 position +0x14, +0x18, +0x1C); `MatrixInverse(0x800702A0, 0x800702C0)` 0x800491B8; copy 0x800702A0 -> 0x80070260 and 0x800702C0 -> 0x80070280 (as 0x80022654..0x800226FC do) | pose = `Rz(yaw) * Rx(pitch)`, position = target - (d sin yaw, d cos yaw, h), z = height axis | write the matrices | guess (recipe read, never run) | `camera.md` "For Reforged" (free camera) |
| Record-level free camera (keeps blends and shake) | select preset 10; hook `CameraPresetSelect` 0x8002334C (14 instructions) to ignore calls; per frame write record 0x80070218: target 0x80070218 / 0x8007021C / 0x80070220, distance 0x80070228, height 0x8007022C, yaw 0x80070234; set cut flag 0x8006FFB1 = 1 | pitch = atan2(distance, height), so pitch and zoom are not independent | | guess | `camera.md` "For Reforged" |
| Hold off path cameras | messages 22 (start) and 26 (rewind) of the fly-by object; preset 7 in states 3 and 56 | | ignore them while the free camera is on | guess | `camera.md` "For Reforged" |
| Move a preset target | `CameraPresetSetTargetPos(preset, blend, position)` 0x8002315C; `CameraPresetSetTarget(preset, blend, angles, vector)` 0x800228F4 (modes: 0, 1/8/11, 2-6/9, 7/10 vector); `CameraPresetMoveTarget` 0x80023220 | | | code | `camera.md` Batch 49 |
| Race view | `RaceViewCamera` GAME 0x80096D08 (once per view); centre stored at 0x800BDD24 / 0x800BDD26 | | | code | `camera.md` |

### 3.3 Shake and fly-by

| What | Where | Current value | What to change | Status | Source |
|---|---|---|---|---|---|
| Screen shake | `CameraShake(duration_ms, ax, ay)` EXE 0x80023674: signed bytes 0x8007009C / 0x8007009D, duration 0x800700A4, start 0x800700A0; `RaceCameraShake(n)` GAME 0x800B3C20 reads (duration, ax, ay) from table GAME 0x800BF0DC | pixel jitter of OFX / OFY with quadratic decay; does not move the 3-D camera | edit the table or call `CameraShake` | code | `camera.md` Screen scale (batch 27), Batch 49 "Camera shake application" |
| Fly-by camera | path camera object created by GAME 0x800B86C4 (circuit object type 13, in every circuit), update 0x800B8440; messages on channel 12: 22 start (`CameraPresetSelect(7, 500)`), 23 end, 24 pause, 25 resume, 26 rewind; filter 1000 = intro / ending path | speed in the object record (u16 path index, s16 speed, u16 filter) | edit chunk 1 type 13 record, chunk 19 paths | code (type 13 identity is a guess) | `camera.md` Batch 49, `circuit-objects.md` type 13 |
| Path data | chunk 19: up to 4 blobs `{u32 size, payload}`; keys 36 bytes (single) or 68 bytes (camera dual curve); `PathEval` 0x8001AC78 / 0x8001AC6C; `PathAdvance` 0x800280CC | pointers 0x80076108[4], count 0x80076118 | | code | `camera.md` Batch 49 |

---

## 4. Gameplay tuning

Units: velocity per logic frame, 4096 = 1.0, `FixMul(a, b) = a * b >> 12` (`racer-struct.md`, `locomotion.md` header).
Gameplay constants are immediates (patch the low halfword of the `addiu` / `slti` word) or EXE data tables; per-circuit values are in chunk 18.

### 4.1 Race settings (chunk 18) and speed

The record is 44 x s32 (`formats/tables.md`), converted at load by 0x80029910 with the type table 0x80065414 (0 raw, 1 /128, 2 /360, 3 x1000/4096,
4 >>12); the live pointer is EXE 0x80065440 (`racer-struct.md`); the default record is EXE 0x80065364 (mostly zero). Edit with
`make_mod --edit race-tuning --set N=V` (any index 0-43, or the names speed / accel / ai; values in disc units) (`workflows/modding.md`).

| What | Where | Current value | What to change | Status | Source |
|---|---|---|---|---|---|
| [1] base top speed | chunk 18 word 1; top = `FixMul(scale +0x114, top +0x124)`, scale = [1] * factor * playerFactor by `RacerApplyTuning` EXE 0x80038F3C | x128 on disc, range 1920-3840 | `--set speed=N` | game (GREENHOU 3360: stats 1701 -> 2552, mean speed +23%) | `formats/tables.md`, `racer-physics.md` sect. 3, `STATUS.md` #13 |
| [4] acceleration and turn rate | chunk 18 word 4; accel +0x130, turn rate +0x13C | x360, 91 on all circuits seen (69 after conversion in the demo) | `--set accel=N` (one value drives both) | game (x1.5: 69 -> 104) | `formats/tables.md`, `racer-physics.md`, `STATUS.md` #13 |
| [5] grip limit start, [6] grip start | chunk 18 words 5, 6 (`+0x12C = [5]*...`, `+0x148 = [6]*2*...`) | 110-311 and 90-327 over the 41 circuits | `--set 5=V`, `--set 6=V` | test (range read from the disc); effect not run | `racer-physics.md` sect. 3-4, Batch 63 |
| [7] decel, [8] skid speed loss | chunk 18 words 7, 8 | [7] 81-409; [8] 0 or 40 | `--set 7=V`, `--set 8=V` | test | `racer-physics.md` Batch 63 |
| [12]-[17] cosmetic roll / pitch | chunk 18 words 12-17 (`RacerModelTilt`) | 163840, 819, 819, 16384, 163, 409 on every circuit read | | code | `locomotion.md` sect. 5, `large-functions.md` |
| [21] shrink radius restore | chunk 18 word 21 | | | code | `items-triggers.md` batch 25 |
| [30], [31] AI slow-zone brake factors | chunk 18 words 30, 31 | 3072 and 2048 | | test | `racer-physics.md` Batch 63 |
| [32] [33] [34] AI stuck detector | chunk 18 words 32, 33, 34 (EXE default record) | 3000 ms to respawn, 81 units, 1000 ms to hop | | code | `ai.md` |
| [35] AI speed factor | chunk 18 word 35, raw, 4096 = 1.0; used only for AIs in CHALLENGE (mode 2), +409 with `FeatureOn(7)` (0x800395B4..0x800395C8); set at race start by `RacerSetSpeedFactors` 0x800395A4 | 3112-4505 | `--set ai=N` | code (the in-game test was on speed / accel only) | `formats/tables.md`, `ai.md` sect. 3 |
| [36]-[39] per-AI offsets (CHALLENGE) | chunk 18 words 36-39 (0x800362D4..0x80036320); larger offset = slower AI | | | code | `ai.md` sect. 3 |
| [40], [41] straight / turning factor | chunk 18 words 40, 41 (+0xA0 / +0xA4); VS and VS TEAMS use them minus the AI offset; turning when heading error beyond +-226 | per circuit, read from chunk 18 of the 41 .GT files: [40] 3072-4710, [41] 2048-4505 (3276 / 2867 is one circuit's pair; the EXE default record is all zero) | | code (values read from the disc) | `racer-physics.md` sect. 3, `ai.md` sect. 3 and open question 4 |
| Per-racer speed factor | EXE 0x80065D78[slot] (4096, or [35] for AI in CHALLENGE) | 4096 | write after race start for a handicap | game (x2 doubles the racer's stats; the AI then overshoots corners) | `racer-physics.md` "Changing the handling" |
| Race laps, racers | VS: options LAPS IN VS. MODE (state +0x39C bits 4-8) and MINIMUM RACERS (bits 0-3, read by `RaceSetup` 0x8002F368); CHALLENGE with one human: 5 racers, 4 AI, 3 laps (0x8002F5A0..0x8002F60C); `RaceSetup` EXE 0x8002F180 | | patch `RaceSetup` or the option bytes | code | `frontend.md` sect. 3, `tournament.md` |
| Bonus-round time limit | table GAME 0x800BD880 `{60000, 50000, 40000, 0}` ms indexed by state word +0xC bits 27-28 (0x800860F0..0x80086104); beeps in the last 10 s | | edit the table | code (the index meaning is "not read (?)") | `race-states.md` state 11 |
| Countdown, GO | states 4-6, 750 ms tweens; `RaceGoStart` GAME 0x800A3AD4 | | | code | `race-states.md` |

### 4.2 Gravity, jumps, speed rules, grip, wall

| What | Where | Current value | What to change | Status | Source |
|---|---|---|---|---|---|
| Gravity | GAME `addiu a0,zero,6021` at 0x80091268, 0x80091284 (human), 0x80093F7C, 0x80093F98 (AI): patch all four | 6021 (239 per 40 ms frame); not applied in locomotion states 1 and 8 | change the immediate | code | `locomotion.md` sect. 5, `racer-physics.md` Batch 63 |
| Jump button speed | GAME 0x80091084 (`RacerHumanControl`): vertical -2560 minus counter (+0x168, max 1638) | -2560 | patch | code | `locomotion.md` sect. 5 |
| Variable jump (button released early) | GAME 0x800910DC-0x800910F8, 0x80091108-0x80091120 | x1228 and -960; x1638 and -1600 | patch | code | `racer-physics.md` Batch 63 sect. 5 |
| Jump pads and ramps (floor triggers) | `RacerTriggerUpdate` GAME 0x80092EBC, table 0x80085268: codes 33, 34, 8 / 35 = vertical speed -960 / -1600 / -2560; 45, 46, 47 = speed x -0.5 / -0.75 / -1 (speed >= 820) | | paint other codes (chunk 20 patterns) or patch | code | `items-triggers.md` "Floor triggers" |
| AI hop | AI stuck hop: move mode 6, +0x35C = -2560 (0x8008EF08..0x8008EF50) | | | code | `ai.md` |
| Hop (locomotion 6) | 0x80097FD8, 0x80098054, 0x80098074 (819), 0x80098028 (-1536), 0x80098020 (2048) | speed 819, vertical -1536 - rand(0..2047) | patch | code | `locomotion.md` sect. 5 |
| Wall hit | GAME `speed = FixMul(speed, 3072)` once per wall frame, immediate at 0x8008C7E8 (`RacerCollide` 0x8008C7D0-0x8008C7EC) | 3072 (-25 percent) | patch | code | `racer-physics.md` Batch 63 sect. 4, 5 |
| Wall impact effects | contact at abs(velocity) >= 410 with +0x31C bit 21: particle / sound, human rumble `150 * abs(v) / base top speed` | | no velocity change there | code | `racer-physics.md` Batch 63 |
| Start boost | `RacerStartBoost`; level 1 speed `FixMul(+0x114, 1433)` (0x80093850-0x80093854, immediate 0x80093854), level 2 full +0x114 (0x8009385C-0x80093868); `RacerStartBoostLevel` gives 0-2; applied within 1000 ms after GO | 1433 = 35 percent | patch | code (whether the boost fires: see contradictions) | `racer-physics.md` Batch 63, `race-states.md` |
| Grip / drift thresholds | skid levels 3 / 2 / 1 at ratios 3.0 (0xC000, 0x80097500), 2.25 (0x9000, 0x8009751C), ~1.5 (24577, 0x80097540); material byte 6 = 255 disables skidding (0x800974B8..) | | patch | code | `locomotion.md` sect. 5, `racer-physics.md` Batch 63 |
| Surface grip and speed per material | chunk 14 record (16 B): byte 6 grip scale (128 neutral), byte 7 speed scale (128 neutral; `+0x114 = FixMul(+0x11C, ((256 - rec[7]) << 12) >> 7)`), byte 15 != 255 = remembered 3000 ms (GAME 0x80093400 `addiu v0,s3,3000`) | 301 of 556 records are 128 | edit chunk 14 | code (formats doc calls f1-f3 "grip / bounce / speed (P)") | `racer-physics.md` Batch 63, `formats/tables.md`, `STATUS.md` ("probable") |
| Steer from rest | GAME 0x8008F124, 0x8008F14C, 0x8008F180 | below 819, push 81 | patch | code | `locomotion.md` sect. 5 |
| Stick-steer thresholds | GAME 0x80091464 (accelerate), 0x8009148C (brake) | 512, 1650 | patch | code | `racer-physics.md` Batch 63 |
| Landing effect threshold | GAME 0x8009012C | 2048 | | code | `locomotion.md` sect. 5 |
| Floor-contact-lost distance | GAME 0x800940F0 | -57 | | code | `racer-physics.md` Batch 63 |
| Coast braking | GAME 0x80090930: acceleration x 2048 / 4096 | | | code | `racer-physics.md` Batch 63 |
| Skid smoke minimum speed | GAME 0x80092170; sizes 819 / 901 / 983 at 0x800922B0-0x800922D8 | 480 | | code | `racer-physics.md` Batch 63 |
| Vehicle constants (bee, skateboard, jet-ski, slide, slowed, float) | bee follow / hover / cap / jitter / damping 409, -2048, 1024, 614, 3522 (0x80097750, 0x8009776C, 0x800977D0, 0x80097858-0x80097864, 0x80097888, 0x80097894); bee height 1280 (GAME 0x8008CA34, floor probe 0x8008DC28-0x8008DC30); skateboard blend / decay 819 / 3891 (0x800978D4, 0x800978E8, 0x80097928); jet-ski 819 / 204 / 4014 (0x80097C5C, 0x80097C68, 0x80097CE8, 0x80097CF8, 0x80097D24), splash 738 (0x80097A7C, 0x80097260), radius 110 (0x80097E6C); slide push 122, caps 2048 / 4096, drag 4014 (0x80097F08, 0x80097F80, 0x80097F18, 0x80097F6C, 0x80097FB8); slowed 2048 (0x800981F0, 0x80098214); float 204, -640, 3891 (0x80098094, 0x800980B0, 0x80098114, 0x800981D4), wanted x4/3 at 0x8008DFFC-0x8008E01C | | patch the immediates | code | `locomotion.md` sect. 5 |
| Vehicle tables | model scale per locomotion state EXE 0x80068344 (7372 = x1.8 for state 4); loop sound per state EXE 0x80068338 (-1 = none); camera scale EXE 0x80065578 | | | code | `locomotion.md` sect. 5 |
| Locomotion state | racer +0x17C: 0 foot, 1 bee, 2 skateboard, 3 wheeled, 4 jet-ski (chosen once per circuit from circuit flags bits 4-7), 5 slide, 6 hop, 7 slowed, 8 float, 9 giant | | | code | `locomotion.md` sect. 1 |

### 4.3 AI speed factor and rubber band

| What | Where | Current value | What to change | Status | Source |
|---|---|---|---|---|---|
| Catch-up (rubber band) | `G_8008E864` GAME 0x8008E864; modes 2-4 (CHALLENGE, TT, bonus) only, only when a human exists, not when floor byte 5 (+0x382) = 23; `d` = AI progress (lap * lap length + progress) minus racer 0's; `factor = 4096 - d / 4` clamped to 3686..4915 (code 0x8008E958..0x8008E98C); beyond half a lap (with racer-vs-racer checks on) factor 4096 (0x8008E928..0x8008E954); result minus the AI offset goes to `RacerApplyTuning` (0x8008E9CC) | 0.9x (far ahead) to 1.2x (far behind) | patch the clamp constants or the divide by 4 | code | `ai.md` sect. 3 |
| VS / VS TEAMS AI | no catch-up; factor [40] / [41] (see 4.1) minus offset (0x8008ECB8..0x8008ED40) | | | code | `ai.md` sect. 3 |
| Per-AI offset table | 0x80078760 built by EXE 0x800361F4 (about `i * 1228 / (n - 1)` plus random, 0x80036238..0x800362C8); CHALLENGE reads [36]-[39]; `FeatureOn(7)` fixes {0, 40, 81, 122} (0x80036324..0x80036354) | | | code | `ai.md` sect. 3 |
| AI speed player factor | `RacerSetSpeedFactors` EXE 0x800395A4 (called once by `G_800A2FB8` 0x800A30B8) | 4096 for humans and non-CHALLENGE AI | | code | `ai.md` sect. 3 |
| AI slow zones | floor cell byte 5 = 18 / 19 / 20 (corner speed zones), 17 coast, 23 no catch-up; move modes 3 / 4 / 5 target 25 / 50 / 75 percent of base speed (GAME 0x80090538 = 1024, 0x800906B0 = 2048, 0x800907E0 = 3072) | | | code | `racer-physics.md` Batch 63 sect. 4, 5 |
| SLOW CPUS (feature 4) | AI scale +0x114 = +0x11C / 4 and +0x158 / 4 (0x8008EA08..0x8008EA50) | off | switch on feature 4 | code | `ai.md` sect. 8 |
| AI attacks and pickups | probabilities in the held-attack branch | read, not verified in a live trace | | guess | `ai.md` open question 3 |

### 4.4 Racer-vs-racer knock

| What | Where | Current value | What to change | Status | Source |
|---|---|---|---|---|---|
| Knock threshold | bump meter racer +0x2D4 >= 4096 (tests at 0x8008CF00, 0x8008CF3C); a meter gains `2 * min(impact, 1024)` per touch and decays 6 per frame | 4096 | patch the compares | code | `collisions.md` |
| Knock push strength | `a2` = 700, or 1800 with `FeatureOn(6)`; constants at GAME 0x8008CEF0 / 0x8008CEF4; push = normal x a2 / 4096 | 700 / 1800 | patch (this is the push, **not** the threshold) | code | `collisions.md` |
| Knock animations | acting racer +0x2D8 = 32 (heading diff < -16), 34 (within), 33 (above), 200 ms (0x8008CFC8-0x8008D02C); hit racer 28 / 26 / 29, 300 ms (0x8008D03C-0x8008D084) | the kind is the animation number | | code | `collisions.md` |
| Racer radius | racer +0x160 (jet-ski forced to 110 each frame, shrink power-up 155) | | | code | `racer-physics.md`, `locomotion.md`, `items-triggers.md` |
| Knockable flags | racer +0x31C bit 18 on, bit 23 off | | | code | `collisions.md` |
| Slide zone (floor trigger 3, state 23) | `RacerCollide` GAME 0x8008BFC8; counter +0x168 raised by 819 per frame on exit, decays 163 in the zone; velocity scaled 819 / 4096 per frame | | | code | `collisions.md` |

### 4.5 Power-ups and charge attacks

| What | Where | Current value | What to change | Status | Source |
|---|---|---|---|---|---|
| Power-up records | GAME 0x800BF0F8 + 24 * type (5 types, same layout as an attack record + effect function at +0x14); first word bits 5-20 = duration in ms; pickup kind 12-21 -> type = (kind - 12) / 2 | type 0 (kinds 12, 13) 10 s, effect 19, function 0x800AF864; type 1 (14, 15) 10 s, effect 16, 0x800AF90C; type 2 (16, 17) 15 s, effect 20, 0x800AF988; type 3 (18, 19) 10 s, effect 18, 0x800AFA14; type 4 (20, 21) 5 s, effect 17, 0x800AFA9C | patch the duration field of the first word | code | `items-triggers.md` "Power-up types", batch 25 |
| What each type does | 0 giant vehicle smash (?): flattens racers within 122 units of a point 262 ahead (fall reason 8), locomotion 9; 1 shrink: radius 155, back to chunk 18 word 21 at the end; 2 vehicle mortar (?): slowed, radius 102, blast wave effect 62 (fall reason 10); 3 float: locomotion 8; 4 confusion: left / right swapped (+0x320 bit 0) | "Giant" and "mortar" are readings of the behaviour | | guess for names 0 and 2, code for 1, 3, 4 | `power-ups.md`, `items-triggers.md` batch 25 |
| Power-up end | the update ends it when `start + duration` has passed (start +0x2A4, duration +0x2A8), unless `FeatureOn(5)` TANKS MODE | | | code | `items-triggers.md` batch 16 |
| Item word | racer +0x2A0: bits 0-3 charges (feature 2 fills 4), 4-7 maximum, 8-10 attack level in use, 13-18 power-up type, 19 active, 21-23 state | | | code | `items-triggers.md` batch 16 |
| Charge-attack record | GAME 0x800BF170 + character * 176 + variant * 88 + (level - 1) * 20 (12 characters x 2 variants x 4 levels); +0 flags and duration (bits 5-20 ms), +4 area radius, +6 height (409), +8 half-angle, +0xA / 0xC / 0xE locked target distance / height / angle, +0x10 targets; one more word after the 4 levels = the attack's entry function in the character's `SA_BIN` module | radius examples: V4 attack 1 655 / 860 / 860 / 1064; V4 attack 1 = 10 s on 1-5 racers; PROJECT X attack 1 = 30 s, radius 901-1802 | edit the records | code (durations for all 96 attacks checked by a test) | `items-triggers.md` batch 17, batch 33 |
| Pickup (chunk 6) | `{s16 x, y, z; u8 kind; u8 flags; u32 respawn time; u16 state; u16 0}`; taken within 163 units (0x80029D48); kinds 1 / 2 charge, 4 / 6 bonus token (EXE byte 0x80065A25), 12-21 weapon (modes 0 and 1 only) | respawn time per record; "comes back sooner" (now - 1800) when charges are full | edit chunk 6 | code | `items-triggers.md` "Pickups" |
| Power-up gate bit | GAME option bit 10 (POWER UPS row): read at EXE 0x80029AFC (item spawner 0x80029AC8), GAME 0x80098528, 0x80099C7C, 0x8009DB80 | effect not decoded | | guess | `frontend.md` Batch 60 sect. 3, open question 5 |
| Rumble table | GAME 0x800BF050 (35 words: small motor, large strength, ms 250 / 700 / 1200 / 1700); `RacerRumble` 0x800B3B70 | | edit the words | code | `sound.md` sect. 9, `items-triggers.md` |
| Effect callbacks | per effect id 0-67, 5 tables at GAME 0x800BE488 (copied to 0x800BE9D8..), set struct 0x800BEF28 | | | code | `items-triggers.md` batch 25 |
| Fall reasons -> respawn effect | `FallEffectStart` GAME 0x80093AF8, table 0x800853C0 | | | code | `power-ups.md` |
| Control state table | 57 racer control states, 71-rule table; decoded from a live trace of the demo race | | | game (trace) / code | `items-triggers.md` batches 20, 27, 28 |

---

## 5. Unlocks and cheats

### 5.1 Code patches (old -> new)

All of these words were "read from the disc image words, not tested in game" (`tracksel.md` sect. 3) unless the row says otherwise; apply
them as guarded instruction patches (the stock word is checked).

| What | Where | old -> new | Effect | Status | Source |
|---|---|---|---|---|---|
| All 12 characters selectable | EXE 0x80042DA0 (`CharacterOpen` 0x80042D5C: `slti v0,v0,8`) | `0x28420008` -> `0x2842000C` | every c < 12 is open (CHARSEL, TRACKSEL "CHANGE CHARACTER" panel at TRACKSEL 0x80089238) | code (not run) | `charsel.md` sect. 1 |
| AI may draw the secret characters | EXE 0x80042C64 (`PlayerCharacterOpen` 0x80042C24: `slti v1,8`) | `0x28620008` -> `0x2862000C` | opponent pool (0x8002EB48) includes characters 8-11 | code (not run) | `charsel.md` sect. 1 |
| All 37 circuit flags open | TRACKSEL 0x8008D26C (`beq v0,zero,0x8008D298`) | `0x1040000A` -> `0x00000000` | the `FeatureOn(1)` block always runs: every grid cell open for every mode and player count | code (not run) | `tracksel.md` sect. 3 |
| Bonus circuits 33-36 count as unlocked | EXE 0x80043120 (`CircuitOpen` 0x800430E0: `beq v0,zero,0x80043130`) | `0x10400003` -> `0x00000000` | 33-36 drawn and counted open | code (not run) | `tracksel.md` sect. 3 |
| 33-36 selectable with one human | TRACKSEL 0x80087934 (`bne v0,zero,0x80087954`) | `0x14400007` -> `0x00000000` | bit 0 always set, so they can be picked in the one-player CHALLENGE grid (which otherwise clears it) | code (not run); the clearing was seen in game with a fully unlocked card | `tracksel.md` sect. 3, `game-modes.md`, `save-data.md` |
| Feature words | RAM 0x80065DA0 (earned, state +0x394) and 0x80065DA4 (switched on, state +0x398) | OR 0xFFF into the earned word, plus the wanted bits into the switched-on word | `FeatureOn(n)` = bit n of the AND of both (`0x8002FB10`); bit 0 = all characters, bit 1 = all circuits | code (whether something clears bit 0 on load was not checked) | `charsel.md` sect. 1, `frontend.md` sect. 4 |
| Cheat arming byte | EXE 0x800657CC = 1 only while the SECRET OPTIONS screen (0x8008E2C4) is current (set at 0x80087550..0x80087580) | | patch to 1 or make the detector `0x8002C634` always succeed | code | `frontend.md` sect. 4 |
| Secret rows greyed until earned | FRONTEND 0x8008A58C..0x8008A5A0: 255 = usable, 0 = greyed until the earned bit is set | | | code | `frontend.md` sect. 4 |
| Features 8-11 re-derived at load | `ProfileApplyFeatures` EXE 0x800439A0 (OR 0x100 / 0x200 / 0x400 / 0x800, 0x800439D8..0x80043A5C); earned by `ProfileFeatureEarned` 0x800434F0 | | | code | `frontend.md` sect. 4, `save-data.md` |
| New-unlock announcements | state +0x34C masks (list 0x8009088C: 1-8 characters 8-11, 0x10-0x80 circuits 33-36, 0x200-0x1000 features 8-11 "NOW TRY THE FOLLOWING CHEAT") minus profile +0x434 | | | code | `tracksel.md` sect. 58.4, `save-data.md` |

### 5.2 Cheat codes (SECRET OPTIONS, hold SELECT)

Detector `0x8002C634` (EXE, called every frame, pad 0): works only while the arming byte is 1 and SELECT is held; press one button of the code
(pad value exactly Select + button), release back to Select alone, repeat; table of 12 pointers at EXE 0x8006579C, each code a list of halfwords
`Select | button`, 0-terminated. Button masks: Up 0x10, Right 0x20, Down 0x40, Left 0x80, R1 0x800, Triangle 0x1000, Circle 0x2000, Cross 0x4000,
Square 0x8000 (standard PSX mapping, "not checked in game"). Earned bit is in state +0x394, so codes must be re-entered after each boot (not saved).
Status of every row: code (the codes were read from the table, none was entered in game). Source for all rows: `frontend.md` sect. 4.

| Feature bit / row (text) | Name | Code (hold SELECT) | What the code reads (consumers) | Source detail |
|---|---|---|---|---|
| 0 (89) | UNLOCK ALL CHARACTERS | Up, Down, Left, Down, Right, Down, Cross, Down | `CharacterOpen` 0x80042D84 | `charsel.md` |
| 1 (90) | UNLOCK ALL TRACKS | Triangle, Circle, Circle, Triangle, Down, Up, Up, Down | `CircuitOpen` 0x800430F0, `ChallengeGridBuild` 0x8008D260 | `tracksel.md` |
| 2 (91) | INFINITE POWER-UPS | Circle, Cross, Triangle, Square, Cross, Left, Cross, Square, Square, Circle, Left, Circle, Up, Triangle | charges full (`RacerItemGive` 0x800B3DD8); every human's +0x50 level set to 4 | `ai.md` sect. 8, `charsel.md` |
| 3 (92) | MOTION BLUR | Triangle, Circle, Right, Triangle, Up, Right, Circle, Up, Square | consumer not searched; `FeatureOn(3)` appears in the race HUD reset 0x80099930 (?) | `frontend.md` open question 4, `hud.md` |
| 4 (93) | SLOW CPUS | Up, Left, Triangle, Right, Triangle, Circle, Triangle, Square, Up, Triangle, Left | AI scale / 4 (0x8008EA08..0x8008EA50) | `ai.md` |
| 5 (94) | TANKS MODE | Down, Up, Square, Triangle, Circle, Triangle, Right, Triangle | power-ups never expire, humans start with a kind-16 pickup (0x800B3E6C, `RaceGoStart` 0x800A3B74); vehicle selector word 0x80068078 = 0x20 (E_8002F774 0x8002F774) | `ai.md`, `power-ups.md`, `locomotion.md` |
| 6 (95) | TOUGH GUYS | Square, Cross, R1, Circle, Up, Square, Down, Up, Down, Cross, Square | knock push 1800 instead of 700 (GAME 0x8008CEE0) | `collisions.md` |
| 7 (96) | ULTIMATE AI | Circle, Up, Triangle, Circle, Left, Triangle, Square, Square, Cross, Down | AI factor +409 in CHALLENGE, offsets {0, 40, 81, 122} | `ai.md` |
| 8 (97) | AUSSIE MODE | none (code slot holds a single 0x8, never matches); earned by winning the 1st circuit of all 8 groups in one mode | `CameraSetAspect` argument (sign flip) | `camera.md` |
| 9 (98) | TURBO VS FREEPLAY | none; 2nd circuit of all 8 groups | consumer not found in the docs | `frontend.md` |
| 10 (99) | NANOMANIACS | none; 3rd circuit of all 8 groups | pitch shift of character sounds (GAME 0x80094794), bigger size set (+0x304 = 114 instead of 57, +0x1EC, +0x160), `PreraceDrawScene` 0x800C7098 | `sound.md`, `locomotion.md`, `large-functions.md` |
| 11 (100) | SUPER SLIPPY | none; 4th circuit of all 8 groups | consumer not found in the docs | `frontend.md` |

### 5.3 Unlock rules (for save edits)

| What | Rule | Checked by | Status | Source |
|---|---|---|---|---|
| Characters 0-7 | always open | | code | `save-data.md` |
| Character 8 DYNAMO / 9 ROACH / 10 TOXIN / 11 PROJECT X | circuits 4-7 / 12-15 / 20-23 / 28-31 all won, in mode 0, 2 or 3, by any character, in any of the 8 profiles | `CharacterOpen` EXE 0x80042D5C | code | `save-data.md`, `charsel.md` |
| Circuit 33 BANZAI BRIDGE / 34 HYGIENE HIGHWAY / 35 DISORIENT EXPRESS / 36 A-MAZE-ING RACE | groups 0-3 / 8-11 / 16-19 / 24-27 won | `CircuitOpen` EXE 0x800430E0 | code | `save-data.md`, `tracksel.md` |
| Circuit 33-36 in one-player CHALLENGE | show as won but cannot be selected | TRACKSEL 0x80087928..0x80087968 | game (2026-12-02, fully unlocked card) | `save-data.md`, `game-modes.md` |
| Bonus circuits 37-40 | entered by RESULTS after a race when one human and race counter (state +0x14) = 3; circuit = `37 + rand() % 4`, mode 4 | RESULTS 0x800C4930 | code | `game-modes.md` |
| Progress flag | `profile + 0x14 + mode * 144 + character * 12 + 4 * (circuit / 16)`, bits `2 * (circuit % 16)`; `ProgressSet` EXE 0x80042520 writes 1 (2 when player +0x4B is 1); only bit 0 is tested, characters OR-ed (`ProgressAnyCharacter` 0x80042B0C) | | code | `save-data.md` |
| Grid flags | state +0x2F0 + 2 * circuit (37 halfwords): bit 0 open, 1 won before, 2 row rule (?), 3 won this run; rebuilt by `ChallengeGridBuild` TRACKSEL 0x8008CDB8; circuit 32 MICE N EASY starts open | | code | `tracksel.md` sect. 2, `game-modes.md` |
| Tournament wins | first to N wins (TOURNSEL "FIRST TO %d WINS"); wins byte per player +0x4D; values of N not decoded | | code | `tournament.md` |

### 5.4 Save edits

| What | Where | How | Status | Source |
|---|---|---|---|---|
| Unlock everything in a copy of a card | `python3 tools/re/save.py unlock IN.mcd OUT.mcd --mode 0 --circuits 0-31` (more: `--mode 0-4 --character 0-11 --circuits 0-40 --level 3`) | sets the flags, rewrites the checksum; work on copies, cards are personal data and never go in the repo | game (2026-12-02: 33-36 selectable in VS single race) | `save-data.md` "Tool", "Checked in game" |
| Show a card | `python3 tools/re/save.py show saves/card1.mcd` | | code | `save-data.md` |
| Option byte edit (widescreen, laps, ...) | profile bytes 0x000-0x013 (see 7) | edit, recompute checksum | guess | `save-data.md`, `memcard.md` |

---

## 6. Content

### 6.1 Circuits

| What | Where | Current value | What to change | Status | Source |
|---|---|---|---|---|---|
| Circuit table | EXE 0x8006581C, 41 x 12 bytes `{char* name, char* file, u32 flags}`; code bounds `index < 41` (else 12) in `CircuitFileName` 0x8002FDD0 and 0x8002FE54; identity remap of 37 words at 0x80067FB8 in modes 0-3 | 41 rows (index 0-36 playable list, 37-40 = BONUS1-4) | replacing a circuit = same index, edited `.GT`; a 42nd row needs a table move, patched pointer loads and every `sltiu ...,41` | code | `content-tables.md` |
| Circuit files | `\MANIACS\TRACK\%s.GT;1` (format at 0x800634C0), `.TT` at 0x800634F4 (37 files, bonus circuits have none); `CircuitLoad` 0x80028D90 | the 41 `.GT` each have 2 entries, both must be edited | `make_mod` edits, `--grow` (about 300 KB more per file), `--big-heap` (6 MB heap) | game (grow, big-heap) | `formats/mung.md`, `workflows/modding.md`, `STATUS.md` #10, #11 |
| Circuit flags | bits 0-3 character set, bits 4-7 vehicle selector index (0-9) | e.g. SK8BOARD 0x23, FLYONBEE 0x12 | | code | `content-tables.md`, `locomotion.md` sect. 1 |
| Chunk 0 geometry | block chain, polygon lists (kinds), coarse grid | | `make_mod` library (`make_block`, `add_block`, `box-add`) | game (box added; collision tested) | `formats/circuit.md`, `STATUS.md` #8, #9 |
| Chunk 1 objects | `{u16 type 1-68, u16 size, ...}` records; type 13 in every circuit; EXE table 0x800655A8 maps type -> `DOB_BIN.MNG` module (-1 = none), at most 5 modules per circuit (counted by 0x8002A8A8) | 57 distinct types, 492 records on the disc | edit records (`block-move`); new objects need a module | game (block-move proved); code (module mapping) | `formats/tables.md`, `circuit-objects.md`, `STATUS.md` #6 |
| Chunk 5 camera zones | `{s16 a, b, u16 yaw, u16 0}` | | `camera-zones` | game | see 3.1 |
| Chunk 6 pickups | 16-byte records, see 4.5 | | append records | code | `items-triggers.md` "What this allows" |
| Chunk 9 racing line | 20-byte nodes `{s16 x, y, z, ...}`; node 0 distance = lap length | | | code | `formats/tables.md` |
| Chunk 11 track markers | 20-byte records; `MarkerForDistance` 0x8002A4B0 | | | code (partly) | `formats/tables.md` |
| Chunks 4, 20, 21 floor patterns, 14 materials | direction, trigger code, material patterns (64 bytes each); materials 16 bytes | trigger codes see 4.2; fall-out codes 1, 15, 51, 53, 11, 44, 52, 54, 63, 20, 30, 48 | paint codes (chunk 20) | code | `formats/tables.md`, `formats/floor-grid.md`, `items-triggers.md` |
| Chunk 18 race settings | 44 words | see 4.1 | `race-tuning` | game | `formats/tables.md` |
| Chunk 19 path camera data | see 3.3 | | | code | `camera.md` |
| Chunk -3 sound table | `{u32 offset, u16 11025, u16 0}` into the circuit sound block (7-73 sounds, 11025 Hz) | | | code | `formats/tables.md`, `sound.md` |
| Open chunks | 10, 12 (moving props, probable), 13, 15, 22, 1, 2 | | | guess | `formats/tables.md` |
| Circuit size limits | disc about 300 KB more per file (tail + .TT area), RAM about 100 KB heap free without `--big-heap` (+16,960 bytes ok, +135 KB crashed); a new block is at most 2047 units per side; generated collision = one convex region | | | game | `workflows/modding.md`, `STATUS.md` #10, #11 |
| Demo race circuit list | EXE 0x80065A08 `{12, 3, 15, 10}` (attract demo, CHALLENGE, 4 AI, 15 laps); index byte 0x80067F85 | | | code | `frontend.md` Batch 46, `tournament.md` |

### 6.2 Objects, vehicles, characters

| What | Where | Current value | What to change | Status | Source |
|---|---|---|---|---|---|
| Object hook table | GAME 0x800BF9C8, 40 bytes per type (create, reset, tick, draw, destroy); `ObjectsCreateFromRecords` GAME 0x800B91F8, `ObjectAlloc` 0x800B92C0; 37 rows are module links, 24 rows GAME code, 7 rows empty (types 0, 12, 20, 23, 31, 38, 59) | | | code | `circuit-objects.md` header, `items-triggers.md` batch 34 |
| Object modules | `BIN/DOB_BIN.MNG`: 32 modules (ids 35-66) loaded by 0x8002A79C, linked at 0x800C9878; inspect with `tools/re/mngcode.py DOB <n> [--dis]` | | | code | `formats/mung.md`, `items-triggers.md` batches 32, 34 |
| Every object type | 57 types: path camera (13), fall-out laser beam (2), floor pusher (1), waypoints (11), animated scenery (8), round pusher (22), palette blinkers (14, 17), scrolling texture (32), sound / particle emitters (28-30), many "(?)" | record layouts per type in the table | edit records | code / guess (rows marked P in the doc) | `circuit-objects.md` summary table |
| Vehicles | `DATA/VEHICLES.MNG` (8 blocks; blocks 0-6 one model each, block 7 only data); selector table EXE 0x8006805C `{0, 1, 0x40, 0x10, 2, 0, 0x80, 0x20, 4, 8, 0x101}` indexed by circuit flags bits 4-7 (`E_8002F774` 0x8002F774), stored 0x800682C4 (PRERACE 0x800C1F40); mask bit n selects block n; 0 and 0x80 = none; loaded by PRERACE 0x800C23E0..; model buffer 0x800682A4, end 0x800682A8 | locomotion initial states: FLYONBEE 1 (selector 0x01), SK8BOARD 2 (0x40), RAMPSTEP / TURBOTUR 3 (0x10), JETSKI 4 (0x02) | | code (block-to-model names are partly "(?)") | `power-ups.md` batch 39 / 42, `locomotion.md` sect. 1, 3 |
| Second-model descriptor | racer +0x2EC := model descriptor unless state 2, 3, 4, 7 and word 0x8006828C non-zero; +0x304 = `FixMul(57 (114 with feature 10), EXE 0x80068344[state])` | | | code | `locomotion.md` sect. 3 |
| Character sets | EXE 0x8006804C (4 pointers): 0 `RUN.GC`, 1 `RUNSL.GC`, 2 `RIDE.GC`, 3 `SKATE.GC`; `CircuitCharacterSet` 0x8002FE54 returns `table[flags & 0xF]`; a fifth set needs a pointer at 0x8006805C ("currently 0") and a `.GC` | | | code | `content-tables.md` |
| Characters | name table EXE 0x80067F88, 12 pointers (`CharacterName` 0x8002FEF0): 0 V4, 1 VORTEX, 2 TWISTER, 3 MESME, 4 WALDO, 5 PYRA, 6 BEATBOX, 7 MAW MAW, 8 DYNAMO, 9 ROACH, 10 TOXIN, 11 PROJECT X; models inside each `.GC` (chunk 2, `formats/characters.md`); the character-select grid is 4 x 3 | | edit models (`model-scale`, `clut-swap-rb`); a new character needs table + CHARSEL work | game (RUN.GC recolour and model scale); code (tables) | `content-tables.md`, `formats/characters.md`, `STATUS.md` #3, #4 |
| Per-character sound sets | the 12 `.GC` sound blocks (14-25 sounds at 8 kHz), racer bank +0x370, `RacerCharSound` GAME 0x80094794 (once per 2500 ms unless forced); indices 0-8 = events (attack, jump, win, fall, hit, knocked down), 9+ = special attacks | | | code (index roles per call site) | `sound.md` Batch 57 |
| Character wide tables | per-character x offsets for HUD portraits: byte tables GAME 0x800BDDC0 (left) / 0x800BDDCC (right); second-model shift table EXE 0x80063D24 | | | code | `hud.md`, `locomotion.md` |
| Model replacement | plan for native detailed models | `plans/model-replacement.md` | | guess (plan) | `plans/model-replacement.md`, `drawing.md` |
| Palettes | racer palettes rewritten at race time from copies in the data block; recolour must patch VRAM palettes and those copies | | `clut-swap-rb` | game | `formats/characters.md`, `STATUS.md` #3 |

### 6.3 Attack modules and effects

| What | Where | Current value | What to change | Status | Source |
|---|---|---|---|---|---|
| Special attacks | `BIN/SA_BIN.MNG`: 12 modules (ids 23-34, one per character), loaded by 0x8002A69C (not in TIME-TRIAL), only the characters in the race | events: V4 21 / 29, TWISTER 23 / 30, MESME 18 / 28, WALDO 34, BEATBOX 38 / 39, MAW MAW 33 / 36, DYNAMO 20 / 24, ROACH 31 / 32, TOXIN 41, PROJECT X 40 (full table in the doc); every module also sends event 6 | | code | `items-triggers.md` batches 29-33 |
| Attack entry functions | word after the 4 level records of each attack (24 attacks); `tools/re/mngcode.py SA <n>` prints it with its effects | | | test (`test_attack_functions`) | `items-triggers.md` batch 33 |
| Reaction states | events 15-41 -> control states (57-state table, 71 rules) | | | code | `items-triggers.md` batches 20, 28 |
| Effect objects | ids 0-67; 21-62 belong to character modules; 60-67 GAME effects | | | code | `items-triggers.md`, `power-ups.md`, `particles.md` |
| Particle pool | shared object pool 200 x 400 B, `ParticleSpawn`, 27 emitter kinds | | | code | `particles.md` |

### 6.4 Sounds and music

| What | Where | Current value | What to change | Status | Source |
|---|---|---|---|---|---|
| Circuit music table | GAME 0x800BE45C, one byte per circuit = `(file << 3) OR channel`; `MusicPlayForCircuit` 0x800A47F4, `MusicPlay(code)` 0x800A46F8 | e.g. circuit 3 = MUSIC1 channel 0, circuit 12 = MUSIC2 channel 0, bonus tracks = MUSIC2 channel 5; 41 circuits share 14 of 16 channels | change the byte: a one-byte mod; a new song needs an XA channel of the same format or a native audio hook on `MusicPlay` / `XaPlay` | test (table checked against XA sectors); effect not run | `sound.md` Music (batch 15), batch 48 sect. 9 |
| XA files | `MUSIC1.XA`, `MUSIC2.XA` (8 channels each, about 5 minutes per channel), `ENDMUSIC.XA` channels 0-5 | `ENDMUSIC`: 0 ending (SCRIPT), 1 GAME OVER (TRACKSEL), 2 new character unlock, 3 new circuit unlock, 4 RESULTS lose, 5 RESULTS win | | code | `sound.md` batch 48 sect. 6, 7 |
| Fly-by music | `MusicPlay(15)` GAME 0x8009BB34 = MUSIC2 channel 7 (about 1 minute) | | | code | `sound.md` |
| Music engine | `XaPlay` EXE 0x8002C1D4 (type 5 once, 6 loop), `XaSetChannel` 0x8002C334, `XaStop` 0x8002BCFC, `XaIsPlaying` 0x8002C2D8; music volume `0x80046624` = option * 32767 / 10 | no CD-DA, no menu music | hook for host files | code | `sound.md` sect. 6, 9 |
| Sound effects engine | `SoundPlay` EXE 0x80044F84 (99 callers), `SoundPlayAt` 0x8004542C, `SoundDistancePan` 0x8004521C (silent beyond 8192, linear fall-off from 2048), `SoundStop` 0x80045F9C; 24 SPU voices at 0x80078EF8 + 28 * voice; options block 0x80078EF0 via `SoundOptionsApply` 0x80045EE4 | effects scaled `option / 10` | hook `SoundPlay` / `SoundPlayAt` for a modern audio path | code | `sound.md` sect. 4, 5, 9 |
| Sound banks on disc | `DATA/OSD.MNG` (27 race sounds, bank 0x800BDE68), `DATA/FE.MNG`, `MEMOIRS.MNG`, `CHARSEL.MNG`, `TRACKSEL.MNG`, `TOURNSEL.MNG`, `RESULTS.MNG`, `PRERACE.MNG`, `RETRO.MNG`, `VEHICLES.MNG` (8 entries, 1-3 sounds), circuit sound block (chunk -3), `RIDE / RUN / RUNSL / SKATE.GC` | | `psx_mod_append_disc_extent` etc. for larger sets | code | `sound.md` sect. 3, 7 |
| SPU upload | MUNG stream: block sequencer `SpuMalloc` then `SpuWrite` (DMA4) per CD sector; SPU heap 520 KB | | | code | `sound.md` Batch 57 |
| Racer loop sounds | `0x80039808(racer, volume)` plays EXE byte table 0x80068338[locomotion] on bank 0x80068294; GO sound 3, countdown 0, 1, 2, bonus beeps 10, time up 14 | | | code | `sound.md` sect. 8, `race-states.md` |
| Movies | `INTRO.STR`, `CODELOGO.STR`, 12 character movies, `SHOWREEL.STR` (SCRIPT.BIN, MDEC); `DEMOLOGO.MNG` | | | code | `sound.md` sect. 7, `intro-script.md` |
| Ghost files | `TRACK/*.TT`: MUNG with 2 entries (24008 bytes: 8-byte header + up to 2400 x 80-bit samples), play / record in memory only, nothing saved to the card | | | test (`test_ghost_files`) | `formats/ghost.md` |
| Volume options | state +0x3A8 music, +0x3A9 effects, +0x3AA stereo | defaults 10, 10, 1 | | code | `frontend.md` sect. 3, `sound.md` sect. 5 |

---

## 7. Save file layout (pointer)

Full layout: `save-data.md` (profile), `memcard.md` (card file and flows), `frontend.md` sect. 3 (option bytes). Summary only.

| What | Where | Value | Status | Source |
|---|---|---|---|---|
| Card file | `BESLES-01921-MANAICS`, one 8 KB block; one file = one player's profile; boot loads only port 1 slot A into profile 0 (carries the options) | | code | `memcard.md` sect. 2, 5 |
| Header | card offset 0x000, 512 bytes: `'S' 'C'`, 0x11 icon flag, 1 block, title "Micro Maniacs" in Shift-JIS at 0x004, icon palette 0x060, image 0x080; never checked on load | keep as is when editing | code | `memcard.md` sect. 2 |
| Profile | card offset 0x200, 1080 bytes = RAM 0x80065DBC + 1080 * profile (8 profiles) | | code | `save-data.md`, `memcard.md` |
| Checksum | card offset 0x638, text `"%x"` of the signed xor of the 1080 bytes + NUL; loader compares only the first 2 characters | | code | `save-data.md`, `memcard.md` |
| Profile 0x000 (20 bytes) | options = state +0x39C..+0x3AF: +0x39C bits 0-3 min racers (value - 2), bits 4-8 laps (value - 1), bit 9 AUTO JUMP, bit 10 POWER UPS; +0x39F vibration bit per player; +0x3A0 analog bit per player; +0x3A4 language; +0x3A8 music; +0x3A9 effects; +0x3AA stereo; +0x3AC / +0x3AD screen position; +0x3AE widescreen | restored only when loading into profile 0 | code | `frontend.md` sect. 3, `save-data.md` |
| Profile 0x014 (720 bytes) | progress: 5 modes x 12 characters x 12 bytes (48 two-bit flags, circuits 0-40) | | code | `save-data.md` |
| Profile 0x2E4 (41 x 8) | best time per circuit `{s32 time, u8 character, 3 unused}`, 0x7FFFFFFF = none | | code | `save-data.md` |
| Profile 0x42C, 0x430, 0x434 | 0x42C cleared on load; 0x430 read by FRONTEND / TRACKSEL (?); 0x434 = unlocks already announced | | guess for 0x42C, 0x430 | `save-data.md` |
| Not saved | feature words +0x394 / +0x398 (cheat codes; features 8-11 re-derived at load); ghosts; nothing autosaves on return to menus | | code | `frontend.md`, `memcard.md`, `formats/ghost.md` |
| Port notes | one file per slot, name, 1664 bytes (512 header + 1152 data, profile first 1080); API results Exist / Accept 0 / 3 present, 1 none, 2 invalid, 4 unformatted; create result 7 = full; offsets / sizes multiples of 128; no version field | | code | `memcard.md` sect. 5 |

---

## Verified in game so far

Only what a doc says was run or seen in game (test copy, headless demo race unless noted).

- 2026-12-03, same test copy, played through the menus (language, CHALLENGE, HEART BYPASS): **MOTION BLUR cheat** = feature 3. Bit 3 of the "switched on" word 0x80065DA4 (state +0x398, the word `FeatureOn` reads) drives the blur state byte 0x800BDD58 to 2 during the race; clearing the bit sets it to 0 within a frame, setting it again back to 2. (0x80065DA0 = state +0x394 holds the earned bits; it read 0x00000F00 with the profile on that copy: features 8-11 earned.)
- Same run, seen on screen: TRACKSEL shows the circuit picture next to its outline polyline (batch 72); PRERACE title bar "CHALLENGE : HEART BYPASS" over 5 racer cells (1 human + 4 AI, batches 43 and 61); race HUD with LAP, timer, the CHALLENGE rank list of 5 portraits and the racer panel (hud.md).
- Not testable on that copy: the "all characters" cheat, because the profile on the test copy already opens every character (CHARSEL availability table all 1 before any cheat). Code patches (unlock `slti` words, gravity immediates) cannot be tested by writing RAM: the game runs recompiled code; they need a mod or a rebuild.
- Tooling note: the debug server's `press` sends its word to the pad as is (active low): Start = 0xFFF7, Cross = 0xBFFF (`tools/re/testgame.py` fixed).
- 2026-12-03, **mod `mmr.unlocks`** (mods/plugins/mmr_unlocks.c, package mods/preloaded/packages/mmr.unlocks), test copy regenerated and rebuilt, blank profile (the copy's cards held aside, then put back), cheat words 0x80065DA0 / 0x80065DA4 left at 0:
  - without the mod, CHALLENGE character select shows four "?" cells and the availability table 0x8008B5E0 reads 1 x 8 then 0 x 4;
  - with feature `characters` (C replacements of `CharacterOpen` 0x80042D5C and `PlayerCharacterOpen` 0x80042C24 returning 1), the table reads 1 x 12, the four portraits show, PROJECT X can be put under the cursor with its portrait and name; the replacement ran about 57 000 times on that screen;
  - with feature `circuits` (`CircuitOpen` 0x800430E0 returning 1), the four bonus cells appear at the row ends of the circuit grid (absent without it); whether a one-player CHALLENGE can start them is not tested (TRACKSEL clears their bit 0 with one human, `tracksel.md`).
  This confirms in game the lock tests read in batches 37 and 41.
- 2026-12-03, **mod `mmr.tuning`, feature `gravity`** (mods/plugins/mmr_tuning.c): every gravity step is `FixMul(6021, frame time)` (GAME 0x80091268 / 0x80091284 for humans, 0x80093F7C / 0x80093F98 in `RacerGravity` for the AI, and ROACH's attack module); the plugin replaces `FixMul` (EXE 0x80019CC0) and changes only the calls whose first argument is 6021. On the test copy's demo race with the default 50 %: the plugin reports gravity 3010 and 1220 replaced gravity steps in about 40 s, none with the feature off, and the race runs normally. The physical effect (longer jumps) was not measured: the demo racers are on the floor almost all the time; it still needs a look with a pad.
- 2026-12-03, **mod `mmr.camera`, feature `chase`** (prototype, mods/plugins/mmr_camera.c): replaces `CameraPresetSelect` (EXE 0x8002334C) so that, in a one-player race, the race code's requests for the zone camera (preset 9) or the framing camera (preset 6) select the game's unused chase camera (preset 4) instead; distance / height are options, default 1280 / 400 (closer and lower than the game's own vector GAME 0x800BDD28 = 2048 / 819, which felt slow from behind). Played on the test copy (CHALLENGE, HEART BYPASS): the camera sits behind V4, follows the racer's heading through turns, comes back after the fly-by and a respawn (4 redirects); no hole or missing polygon seen on that part of the circuit. Pad note: on foot, Up runs (Cross and Square do not accelerate). Not looked at yet: other circuits, ride-on vehicles, the 3000-primitive limit when looking far.
- 2026-12-05, **mod `mmr.race`, feature `tuning`** (mods/plugins/mmr_race.c): options top speed %, acceleration and steering %, computer speed %, computer catch-up on/off. A VBlank plugin rescales words [1] (speed) and [0] / [4] (acceleration, turn rate) of the live race settings record (pointer EXE 0x80065440) once per load, before `RacerReset` copies them into every racer; computer speed rescales the player factor EXE 0x80065D78[slot] of every computer slot; catch-up off replaces `RacerApplyTuning` (EXE 0x80038F3C) and, when the caller is the catch-up step (return address GAME 0x8008E9D4), passes `4096 - offset[slot - humans]` instead of the clamped catch-up factor. Demo race on the test copy (GREENHOU, all AI): stock record w0 / w1 / w4 = 128 / 2240 / 91, racer +0x11C 1701, +0x130 69; at 150 / 150 the record is 192 / 3360 / 136 and every racer has +0x11C 2552, +0x130 103 (x1.5); computer speed 130 % turns the CHALLENGE factor 3112 into 4045; catch-up off ran 211 replaced calls, the racers then keep the per-AI offsets as their only spread (+0x11C 2212 / 1880 / 1659 / 1437). Not looked at yet: a race with a human, how it feels with a pad.
- 2026-12-06, **all game mods on the official framework** (branch `official-psxrecomp`, psxrecomp = RetroPortingToolKit master + pending PRs, 75817342), test copy, headless demo race, every mod alone and all together: `mmr.race` 150 / 150 / 130 % with catch-up off: record w0 / w1 / w4 = 192 / 3360 / 136, racer +0x11C 3318 / 2820 / 2488 / 2156, computer factor 3112 -> 4045, 212-316 catch-up calls replaced; `mmr.tuning` gravity 50 %: 69-92 gravity steps replaced; `mmr.camera`: `CameraPresetSelect` replacement reached (4 calls from GAME, no redirect: the demo has no human); `mmr.unlocks`: 192 `CharacterOpen` calls replaced; `mmr.decomp`: 220 trigger-code calls. The stock build loaded the demo 9 times out of 9. Four earlier runs with mods stayed in the intro movie while the host was heavily loaded (load average about 17); the same mods passed afterwards, so this is not attributed to them. `mmr.race` no longer rescales the EXE default record 0x80065364 while no circuit is loaded.
- 2026-12-03, debug build on the test copy, headless demo race: **WIDESCREEN** byte 0x80065DBA = 1 written before the race gives scale vector x = -4608 (normal -6144), y = -4096 unchanged, so the image is squeezed to 3/4 in width (anamorphic 16:9). Screenshots compared (kept outside the repo).
- Same runs: the **GAME CREDITS text roll** shows over the demo race (`TextRollDraw`, enabled by state +8 bit 23 after 30 minutes of menu time, reached here through turbo), confirming batch 73.

1. Menu textures changed (`vram-swap-rb` on `FE.MNG`); runner recolour and 3-D model edit (`RUN.GC` `clut-swap-rb`, `model-scale`); circuit recolour (`GREENHOU.GT`) (`STATUS.md` #1-5).
2. An object moved to the start line and racers climb on it (`block-move`) (`STATUS.md` #6).
3. Race camera pulled back with `camera-zones --factor 1.8` (`STATUS.md` #7; `camera.md`, `formats/tables.md` "Proven: scaling (a, b) pulls the camera back").
4. A new object (box) added; its collision blocks racers and its top is drivable; with `--no-collision` they drive through (`STATUS.md` #8-9; `formats/collision.md`).
5. A bigger circuit file (+16,960 bytes, +16 sectors, file moved to the end of the track, directory patched) and 160 boxes (+135,680 bytes) with `--big-heap` (circuit data at 0x80296B4C); without `--big-heap` the game crashes out of heap (`STATUS.md` #10-11; `workflows/modding.md`).
6. First decompiled function running instead of the MIPS (package `mmr.decomp`; 0x80029330 trigger-code function: 160 calls in the first seconds of the demo race, race normal) (`STATUS.md` #12; `workflows/decompilation.md`).
7. Handling: base top speed and acceleration / turn rate x1.5 on GREENHOU (`--set speed=3360 --set accel=137`): stats 1701 / 69 -> 2552 / 104, mean speed +23%, track distance +17% in the first 15 s (`STATUS.md` #13; `racer-physics.md`).
8. Per-racer handicap: writing EXE 0x80065D78[slot] after race start doubles that racer's stats; the AI then overshoots corners (`racer-physics.md` "Changing the handling").
9. Live traces of the demo race: the racer control-state table (57 states), state numbers of the race (countdown 4-6, racing 9, attack 14, reactions 38 / 49, end 56), AI attack events (`items-triggers.md` batches 20, 27; `ai.md` partly: probabilities not verified).
10. A card made with `save.py unlock --mode 0-4 --character 0-11 --circuits 0-40 --level 3`: circuits 33-36 selectable in VS single race; on the one-player Challenge grid they show (black with a first card that only marked circuits 0-31, green once 33-36 are marked won too) but the cursor cannot reach them (`save-data.md`; `game-modes.md`).

## To test

1. Native WIDESCREEN option on a real run: the 4608 x scale, HUD edges (`camera.md`, `frontend.md`). Not seen in game in any doc.
2. Forcing the option byte 0x80065DBA, the `CameraSetAspect` constants for an arbitrary aspect, and `ProjectionSetup(0x80079258, H)` after writing V0 (`camera.md` "For Reforged").
3. Lower H (0x800471D8, 0x800A3068, 0x800C2170, 0x800C7E84) and its effect on the HUD and culling (`camera.md`).
4. Raising the width word 0x80079258 and video mode 4 = 640 x 256 (`camera.md` open question 7).
5. Race flip rate other than 25 Hz (`drawing.md` sect. 1) and the `frame_ticks` unit (`camera.md` open question 1).
6. The free camera recipes (matrix level, preset 10 with hooks) (`camera.md`).
7. All five unlock patches in section 5.1 and the feature-word shortcut (including whether something clears bit 0 on load) (`charsel.md`, `tracksel.md`).
8. The 8 cheat codes by hand on the SECRET OPTIONS screen, and the pad mask-to-name mapping (`frontend.md`).
9. Effects of features 3 (MOTION BLUR), 9 (TURBO VS FREEPLAY), 11 (SUPER SLIPPY) and of AUTO JUMP / POWER UPS options (`frontend.md` open questions).
10. Gravity, jump, wall-hit, start-boost and grip immediates (section 4.2): none was patched in game; whether the start boost ever fires (`race-states.md` open question 1).
11. Rubber-band clamp (3686..4915) and chunk 18 words [30]-[41] on the real circuits (`ai.md` open question 4).
12. Power-up durations (word at +0 of the records at GAME 0x800BF0F8) and attack record edits; what power-ups 0 and 2 look like (`items-triggers.md`, `power-ups.md`).
13. Knock threshold 4096 and push 700 / 1800 patches (`collisions.md`).
14. Changing the circuit music byte (0x800BE45C + circuit) (`sound.md`).
15. Save edits: widescreen byte in a card copy; language screen re-running the card boot (`frontend.md` open question 3); checksum quirk with two characters.
16. Adding a 42nd circuit or a fifth character set (`content-tables.md`): never done.
17. Hooking `CircuitFlush` / `NodeDraw` / `SpriteDraw3D` for a native renderer (`drawing.md` sect. 6): read only.

## Doc contradictions noticed (since fixed in the docs concerned)

All 11 below were settled from the code on 2026-12-03 and corrected in place in the docs named (each fix is marked "corrected: see ..."); the text is kept as the record of what disagreed.

1. **Screen height**: `hud.md` (header, section 10 open question) says about 240, inferred; `camera.md` Batch 49 reads mode 3 = 512 x 256 and says "not 240".
2. **Knock threshold**: `racer-physics.md` "Changing the handling" table ("bump threshold 700/1800 at 0x8008CEF0", row "softer racer bumps") vs `collisions.md` (700 / 1800 is the push strength, threshold is 4096); `save-data.md` and `ai.md` sect. 8 also call 1800 the "bump threshold" for TOUGH GUYS.
3. **AI factors [40] / [41]**: `racer-physics.md` sect. 3 gives 3276 (straight) and 2867 (turning); `ai.md` open question 4 says the per-circuit values of [36]-[41] were never read (all zero in the default record).
4. **Start boost**: `race-states.md` open question 1 says no setter of +0x320 bit 31 was found (boost might never fire); `racer-physics.md` Batch 63 (corrections) names the setter, EXE 0x8002A40C (humans).
5. **Widescreen option row**: `frontend.md` sect. 3 (batch 40) says the +0x3AE row is "WIDESCREEN, text 11 (?)" and the handle table is shifted; Batch 46 / 60 settle it (GRAPHICS OPTIONS item 19). Batch 40's section 1 handle table and its "bit 23 attract demo" guess are superseded by the same docs.
6. **ENDMUSIC channels**: `sound.md` Music (batch 15) says ENDMUSIC channels 1-3 are TRACKSEL (circuit select) and the Batch 48 table says channel 1 is the GAME OVER screen, channels 2 / 3 the unlock announcements (noted as a correction in `tracksel.md`); `sound.md` also lists MUSIC2 channel 1 as played by 0x800A48E8 "through a pointer", later called dead code.
7. **Feature 0 vs 1**: `save-data.md` calls `FeatureOn(1)` the "everything" cheat; `charsel.md` clarifies characters use `FeatureOn(0)`, circuits `FeatureOn(1)`.
8. **Power-up names**: `items-triggers.md` batch 25 calls types 0 and 2 "transformations (?)" (to name in game); `power-ups.md` calls them giant vehicle smash and vehicle mortar, "readings of the behaviour, not names found in the game". Two addresses are given for the vehicle model word (`power-ups.md` says 0x80068174, corrected to 0x8006828C in `locomotion.md` sect. 3).
9. **Frame time unit**: `locomotion.md` says gravity is 239 "per 40-tick frame" (40 ms); `camera.md` open question 1 still lists the unit of `frame_ticks` (0x80079270) as unknown.
10. **Ghost files**: `STATUS.md` lists ".TT = two ghost laps" under "Probable (not proven in game)" and `formats/mung.md` says "probably time-trial ghosts"; `formats/ghost.md` (batch 44) decodes them fully (header + 2400 samples of 80 bits, 2 entries).
11. **Chunk 6 / 11 status**: `STATUS.md` "Probable" list vs `formats/tables.md` (C) and `items-triggers.md` (full decoding).
