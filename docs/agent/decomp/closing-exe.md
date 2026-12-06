# Closing the EXE starts below 0x80049000 (batch 76)

Scope: the 127 starts of the EXE below 0x80049000 whose level in `funcs.py list EXE` is `-`, `named` or `described` (the two starts already at `c` and `live`, `FloorMaterialAt` and `FloorTriggerAt`, are left out). Every start was disassembled with its predecessor, its callers were searched in the EXE, in every overlay, in the 44 code modules of `SA_BIN.MNG` / `DOB_BIN.MNG` (a script over `mngcode.modules`, which the earlier sweeps only ran by hand) and through `lui` / `addiu` / `lw` address pairs and pointer words, and every branch and jump word of the EXE was scanned for targets. The machine readable result is in two lists (`rows`: one tuple per named start, `nonfunc`: one tuple per non-function) kept next to this note by the batch; the tables below are generated from them.

## Counts

| | Starts |
|---|---|
| Starts reviewed | 127 |
| Real functions | 34 |
| of which understood | 18 |
| of which described | 16 |
| Body halves (named `<Entry>Body`, level `described`, not functions) | 9 |
| Other non-functions | 84 (26 branch-target, 4 data, 49 fragment, 5 jump-case) |

Real functions that stay `described`, by reason: 5 have no caller anywhere (`VecDivXY`, `GteBackColourLoadSaved`, `GteScreenOffsetShift`, `RaceTuningConvertCurrent`, `ReturnZeroStub`; the brief asks for a caller before `understood`, so a mechanical dead helper stays `described` here), 5 are write-only or stub code of removed features (`CdTaskField12Set`, `PadPortSlotByte`, `DescriptorFlagClear`, `SectorHookStub`, `FileLoadStateInit`), 2 are SDK-side primitive helpers whose fields were not mapped (`PrimTemplateCopy`, `ColourScale7`), 2 are ground sheet draws of about 1100 and 660 words with undecoded cell data (`SheetDrawCells`, `SheetDrawSimple`), `OverlaySwitchAllowed` (meaning of the group bits unproven) and `BspPlaneHeightAtPoint` (a private-ABI subroutine of `BspHitsPlaneOffsets`).

One more real function is **not** a start of the tool and so not counted: `0x80019E5C` (see "Math" below).

## Findings by area

### Method note: calls from code modules

The earlier sweeps ruled many starts out because no `jal` reached them. The race modules of `SA_BIN.MNG` and `DOB_BIN.MNG` (linked at 0x800C9878, loaded to the heap) are not part of any overlay image, and 14 of the 34 real functions here have a caller in them (several also in GAME.BIN or TRACKSEL, none in the EXE): `MatrixScaleUniform`, `SphereVisibleWorld`, `Sprite3DTriangleAdd`, `Sprite3DEnd`, `LineSegmentsDraw`, `ModelKeyBlendIndexed`, `PathTagGet`, `PathMarkValuesGet`, `RacerFileRecordOf`, `AiHintMove`, `NodePartBindIndexed`, `Rect8ToVram`, `ClutRectGet` and `ModelKeyBlendAt` (also GAME.BIN). Starts the tables of `exe-sweep.md` called "fragment after ..." because nothing called them from the EXE turned out to be real functions in 9 cases (`0x8001A508`, `0x8001ABA8`, `0x8001AC2C`, `0x80020FC4`, `0x8002174C`, `0x80028620`, `0x800290D8`, `0x80033C30`, `0x8003930C`); the rule used here is that a fragment must have a branch or jump from the function before it, a body half a hoisted entry, a jump case a table word.

### Math and GTE (0x80019D84-0x8001AC2C)

* Branch targets: `0x80019D84`, `0x80019D8C` (tails of `Sqrt`), `0x8001A10C`, `0x8001A114` (tails of `FixSqrt`), `0x80019DCC` (the negative-argument path of `ArcSin`).
* `0x80019E54` is data (the default back colour copy, three halfwords 0x0800). The code right after it, `0x80019E5C`, is a real function the tool does not list because its prologue is `addi sp,sp,-40` instead of `addiu`: it copies a 3x3 matrix, normalises the three rows and multiplies it through `MatrixMul2` or `MatrixMul3`. It is called from nowhere (no `jal`, `j`, pointer word or module call), so it is dead; `MatrixMul2` and `MatrixMul3` only have this caller.
* `0x8001A508` (`VecDivXY`) is a second entry of `VecScaleXY` that first turns the divisor into 2^24 / d; `0x8001ABA8` and `0x8001AC2C` are two GTE helpers after `MatrixMul` and `GteSetScreenOffset`. None has a caller.
* `0x8001A9E8` (`MatrixScaleUniform`) is the one-scalar entry of `MatrixScaleByVec` (the symbol note already says so). It has callers in `TrackselCircuitOutlineDraw` (scale 3686 = 0.9 applied in place to the outline matrix) and in the VORTEX and MESME attack modules, so it is understood.
* `0x8001ADA4` is part of the byte pair table at 0x8001ADA0 of the edge vertex fetch (`BspNodeEdge` 0x8001ADE0); `0x8001B1B0` is a subroutine of `BspHitsPlaneOffsets` with its own `jr ra` and registers set by the caller (private ABI): it is a function (two `jal`), not a fragment as 73.11 says.

### Drawing (0x8001B620-0x80021464)

* `0x8001B620` and `0x8001EB44` are the two code-address tables (polygon kind jump table of `PolysTransform`, kind table of `MeshDraw`); `0x8001C0A8`, `0x80020F4C` are far branch targets of `PolysTransform` and `CircuitBlockDraw`; `0x80020A18`, `0x80020A20` are tails of `IntSqrtLzcr`; `0x80020FBC` is the positive-radius branch target of `SphereVisible`.
* **`0x80020FC4` is a real entry**: `SphereVisibleWorld` runs `CameraMatrixSet(0x80070260)` (the world to view matrix of the world draw, `camera.md`) and falls into the shared body at 0x80021004. Its caller is `PickupsDrawBody` (0x80099FE0, radius 204).
* **The Sprite3D batch is now decoded end to end.** `Sprite3DBegin` and `Sprite3DPoint` write the vertex list below the caller stack pointer (8-byte vertex entries: screen xy word, then a word with the 24-bit colour read through the second argument and a depth byte). Two kinds of triangle entries follow: the 4-byte entry of the function named `Sprite3DTriangle` holds **three vertex numbers**, not colour bytes (see "Renames proposed"), and the 8-byte entry of `Sprite3DTriangleAdd` (bit 31 set) holds per corner `u | v << 8 | vertex number << 16`. `Sprite3DEnd(mode)` turns them into packets: mode 0 draws nothing, 128 is opaque and 129 to 132 are semi-transparent with ABR = mode - 129 (the colour byte 3 convention of `RectFill`), so the 130 that Effect36Draw and others pass is additive. The depth is `AVSZ3` (GTE opcode 0x2D, one triangle), not `AVSZ4` as `symbols.toml` says. The 4-byte entries become G3 packets (command 0x30 / 0x32 behind an E1 draw mode word, 9 words), the 8-byte ones GT3 packets (0x34 / 0x36, 10 words) with the texture page and CLUT words of `Sprite3DBegin`'s texture record.
* **`0x8002174C` (`LineSegmentsDraw`)** has no `jal`; it is called from the FLUME object module (DOB 4, type 63) at 0x800CA488 after a `SphereVisible(radius 588)` test: additive Gouraud lines (command 0x52, E1 mode 0x220) from 12-byte segments, linked at the ordering table list [0x80079250] + 168.
* `SheetDrawCells` and `SheetDrawSimple` stay `described`: the cell loops were read at the GTE operations only (`RTPT`, `NCLIP`, reject mask 0xF3008600), the per-cell data and the flag modes of sheet +0x38 are not decoded.

### Objects, models, paths (0x80023998-0x800290D8)

* Body halves: `SwayApplyBody` 0x80023998 (entry 0x80023990), `ProjectionSetupBody` 0x80028798 (entry 0x80028790), `NodeLightMaskGetBody` 0x800298A0 (entry 0x80029890), `MarkerForDistanceBody` 0x8002A4B8 (entry 0x8002A4B0).
* **`ModelKeyBlendIndexed` is not dead** (73 said so): the DOB 6 and DOB 29 modules call it. The three `ModelKeyBlend*` functions are one small system: a model carries a key stream (offset at model +44) or a table of streams (offset at model +52), and each stream interpolates groups of three s16 pairs by a 4.12 factor and writes the resulting triple at every listed offset of the model data. The circuit scenery type 8 uses it as its "texture parameter ramp" (`circuit-objects.md`); what the triples are exactly (vertex or UV (?)) was not checked.
* **`PathTagGet` 0x80028620** (the tool listed it as a fragment after `PathEvalPair`) returns the tag of the current path key; the TRAIN1 object tests it in the range 101-159. **`PathMarkValuesGet` 0x8002864C** is the path speed ramp of the JAP followers: out[0] eases by 5.0 per call toward the speed written in the tag of the next marked key, and out[0] >> 12 goes to `PathAdvance` as the delta. That answers the open question of 73.5 (what the vector +124 of the JAP objects drives).
* `0x800290D8` (`RacerFileRecordOf`) was classed as a fragment after `CircuitUnpackWith`; it is called twice by the CONSOLE module (DOB 16), `0x80029100` is the loop body of its own scan.
* `0x80029A0C` is **not** a fragment of `RaceTuningDefault`: it is an unreferenced copy of the conversion loop of `RaceTuningLoad` (same type table, own jump table 0x80063524), working on the current settings pointer.
* Other branch targets and fragments of this range: `0x80024324`, `0x80024F78`, `0x80024FF8`, `0x800250E4`, `0x800270FC`, `0x80028470`, `0x800292F8`, `0x80029370`, `0x800293EC`, `0x80029448`, `0x800294FC`, `0x800296D4`, `0x800296F8`, `0x8002A590`, `0x8002A694`, `0x8002A8A0`.

### Loading, CD and pad layer (0x8002C13C-0x8002E978)

* Jump cases: `0x8002C3F4` (odd case of `CdModeSet`), `0x8002CCA0`, `0x8002CCAC`, `0x8002CCB8`, `0x8002CCC4` (cases 1-5 of `UiColourGet`); `0x8002CCD0` is its default branch target. Their `E_` symbols have to go.
* Pad fragments: `0x8002D190`, `0x8002D1B0` (`PadButtonsAllPorts`), `0x8002D9F8`, `0x8002DABC`, `0x8002E55C`, `0x8002E8AC`.
* `CdTaskField12Set`, `PadPortSlotByte`, `DescriptorFlagClear`, `SectorHookStub`, `FileLoadStateInit` stay `described` for the reasons of 73.6 (re-checked: no reader of any of the words they write).

### Race set-up and racers (0x8002EBD0-0x80039988)

* **`RecordTimesFromProfiles` 0x8002EBD0** (understood): the best time of each human profile for the circuit replaces the circuit record word at state +0x1A8 + 8 x circuit when it is better; `RaceSetup` then copies the record into state +0x1C, the time `RacerFinish` and the TT panel compare with (`0x8009F708`, `0x800A1894` read the same table). This answers the open question of 70.5.
* **`RaceSettingsFeatureScale` 0x80035C8C** (understood): feature 9 (TURBO VS FREEPLAY, text 98) multiplies settings words 1, 0, 6, 5 and 6 again by 1.5 for races with 2 or more humans in modes 0 and 1, feature 11 (SUPER SLIPPY, text 100) halves words 5 and 6 (grip) in every mode. Word 6 is scaled twice by the first block (the code reloads it after its first store): 2.25 in total. This answers the open question of 70.5 about features 9 and 11.
* `AiHintMove` 0x80033C30 and `NodePartBindIndexed` 0x8003930C are called by modules only; `RacerSizeSet` 0x80039988 sets the texture word and size of the racer sprite object (racer +0x2EC..+0x30B), a ground shadow (?).
* Body halves: `RacerExternalPushBody` 0x800334C8 (the `addiu sp` sits in the delay slot of a hoisted `bgez`, so the old note "registers nobody sets" was wrong), `AiOffsetsBuildBody` 0x800361FC, `RacersDestroyBody` 0x80038968, `RacerEffectsDrawBody` 0x80039784.
* Fragments and tails of this range: `0x800341C4` (`TransitionResult`), `0x80039294`-target `0x800392C0` and `0x800393FC` (`RacerPartNode`, `NodePartBindIndexed`), `0x800394FC` (`NodePartBind`), `0x8002FB70`, `0x8002FC20` (`FeatureOn`), `0x8002FC44`, `0x8002FC80`, `0x8002FC88` (`CircuitIndexRemap`), `0x8002FD00` (`CircuitCurrent`), `0x8002FDB0` (`CircuitDisplayName`).

### Backdrop, particles, players, progress (0x8003AF2C-0x80043014)

* `0x8003AF2C`, `0x8003B080`, `0x8003B298`, `0x8003B7CC` are fragments of the menu backdrop sprite functions.
* **The eight starts `0x80040004`-`0x80040034` and `0x80040FFC`, `0x80041004`, `0x80041FFC`, `0x80042A54`, `0x80042FF0`, `0x80043014` are not code starts**: they sit inside `ParticleType20Start`, `ParticleType17Update`, `PlayerLevelsSet`, `ProgressGet` and `PlayerCircuitOpen`, with no `jr ra` before them. The scan lists them because words of the MDEC decoder tables in INTRO, SCRIPT, TRACKSEL and TOURNSEL (and a few data words in the text blocks) decode as `jal` or `j` to them. `E_80042A54` and `E_80043014` must lose their symbols.
* `0x80042194` is a real two-instruction stub (`jr ra`, v0 = 0) after `PadPortPlayerCount`; its address is used as a constant in `TrackselPanelConfirm`.
* Fragments of the player and progress code: `0x80041514`, `0x80041528` (`PlayerBack`), `0x80041A34` (`CharacterFreeForTeam`), `0x8004284C`, `0x800428E0` (`ProgressClear`), `0x80042A00`, `0x80042A8C` (`ProgressGet`).

### Sound, overlays and the primitive helpers (0x80046638-0x80048AFC)

* `MusicVolumeSetBody` 0x80046638 is a body half; `0x800466D0` is a tail of `SoundVoiceSetParam`; `0x80047A04` is a tail of `OverlayEventForce`; `OverlaySwitchAllowed` stays `described`.
* **`0x80048A54` and `0x80048AE8` are not the tails of a division trap** (70 and 73.11 said so, because of the `break` instructions). The `break` is `break 0` for a null pointer or an invalid colour mode, and both functions are real and called from circuit objects: `Rect8ToVram` converts a `rect8` record (page word, u, v, w, h) into a VRAM rectangle (the colour mode shifts the horizontal values to 16-bit units) and `ClutRectGet` converts a page word and a CLUT word into the 16 or 256 wide, 1 high rectangle of the palette. `0x80048A74` and `0x80048AFC` are their loop and tail branch targets. `rect8` as written in `circuit-objects.md` ({u16, u16, u8 u, v, w, h}) has the bytes at +6 and +7 in the other order for these two functions: byte 6 is the height and byte 7 is the one shifted like a width (to be checked by the object tables).
* `PrimTemplateCopy` 0x80048940 and `ColourScale7` 0x800489E8 keep `described`; `0x800489C8` is a branch target of `PrimTemplateCopy`.

## Rows

All 43 named starts. Level `described` rows with the suffix `Body` are body halves (also in the non-function list).

| pc | Name | Subsystem | Level | Status | Note |
|---|---|---|---|---|---|
| `0x8001A508` | `VecDivXY` | math | described | confirmed | unreferenced sibling entry of VecScaleXY 0x8001A4AC: a2 := 0x01000000 / a2 (div at 0x8001A50C) then jumps into its body 0x8001A4B4, so out.xy = v.xy / d (4.12); no jal, j, pointer word or module call reaches it |
| `0x8001A9E8` | `MatrixScaleUniform` | math | understood | confirmed | (out, m, s): builds diag(s, s, s) as an s16 matrix below sp (0x8001A9E8-0x8001AA1C) and tail-jumps to MatrixMul 0x8001AA6C; callers TrackselCircuitOutlineDraw 0x8008B3A4 (s = 3686 = 0.9, in place) and the VORTEX and MESME attack modules (SA 1, SA 3) |
| `0x8001ABA8` | `GteBackColourLoadSaved` | math | described | confirmed | unreferenced: loads RBK / GBK / BBK (ctc2 $5-$7) from the 3 words at 0x8001A7B4, the buffer that MatrixMul fills with the old colour at 0x8001AB8C-0x8001AB94; no jal, j or pointer word |
| `0x8001AC2C` | `GteScreenOffsetShift` | math | described | guessed | unreferenced: OFX -= (a0 - kept x) << 16 and OFY -= (a1 - kept y) << 16 with the kept halves at 0x8001ABCC / 0x8001ABCE written by GteSetScreenOffset; the intent (a relative screen shift) is a guess |
| `0x8001B1B0` | `BspPlaneHeightAtPoint` | track | described | guessed | local subroutine of BspHitsPlaneOffsets with its own jr ra and a private ABI (jal at 0x8001B0EC and 0x8001B124 with v0 = point pointer, edge data left in s0-s4, t1-t3, t8): two barycentric weights clamped to >= 0 stored at t8 +40 / +44, returns the plane height; name guessed |
| `0x8001CFB4` | `SheetDrawCells` | drawing | described | confirmed | kept described: draws the visible cells of a ground sheet (chunk 10) as GT4-sized packets (RTPT, NCLIP, AVSZ4, reject mask 0xF3008600, tag length 12), called by SheetDrawView 0x8001CF74; the per-cell data and the flag modes of sheet +0x38 are not decoded (1099 words) |
| `0x8001E0E0` | `SheetDrawSimple` | drawing | described | confirmed | kept described: same job for a sheet with one cell per axis (+0x68 = +0x78 = 1, drawing.md), called by SheetsDraw 0x800245B0; reads the corner vector +0x2C.., the steps +0x5C / +0x6C, cell data from +0x80 and two flag bits of +0x38; not decoded (665 words) |
| `0x80020FC4` | `SphereVisibleWorld` | drawing | understood | confirmed | (x y packed in a0 a1, z a2, radius a3) same test as SphereVisible 0x80020FAC after CameraMatrixSet(0x80070260), the world to view matrix of the world draw (camera.md); radius <= 0 returns 1, else 1 when the sphere meets the frustum, 0 when not (0x80021130-0x80021140); caller PickupsDrawBody 0x80099FE0 (pickup s16 position, radius 204) |
| `0x800213A8` | `Sprite3DTriangleAdd` | drawing | understood | confirmed | (a, b, c): appends a textured triangle to the Sprite3D batch below the caller sp; each argument is u / v << 8 / vertex index << 16 (u, v 7 bits, indices 6 bits, the third split 4 + 2); packed into one 8-byte entry with bit 31 set (count byte +43, size half +54 += 8); Sprite3DEnd turns it into a GT3 packet; callers Effect64Draw 0x800A6160-0x800A6660 and the V4 attack module |
| `0x80021464` | `Sprite3DEnd` | drawing | understood | confirmed | (mode) flushes a Sprite3D batch: mode 0 draws nothing, 128 opaque, 129-132 semi-transparent with ABR = mode - 129 (0x80021514-0x80021538); per queued entry builds a 10-word GT3 packet (command 0x34 / 0x36) for 8-byte entries or a 9-word G3 packet (0x30 / 0x32 after an E1 draw mode word) for 4-byte entries, depth by AVSZ3 (GTE opcode 0x2D, not AVSZ4), links it in the ordering table slot given by Sprite3DBegin, advances 0x80068AFC / 0x80068B00; skips when the primitive buffer is short (0x800214C4); 6 callers in GAME.BIN and SA modules |
| `0x8002174C` | `LineSegmentsDraw` | drawing | understood | confirmed | (segs*, count, offset*, colour): each 12-byte entry is two s16 x y z points moved by the three s32 at offset*; projected with RTPS and drawn as an additive Gouraud line (command 0x52, colours colour >> 1 and colour, E1 draw mode 0x220 header); skipped when the two depths sum to <= 512; the chain is linked at the order table list [0x80079250] + 168; only caller the FLUME object draw (DOB 4, 0x800CA488) after a SphereVisible test with radius 588 |
| `0x80023998` | `SwayApplyBody` | objects | described | confirmed | body half of SwayApply 0x80023990 (the entry holds the hoisted lui / lw of flag 0x80064F80, addiu sp at 0x80023998) |
| `0x80024654` | `ModelKeyBlendAt` | models | understood | confirmed | (model, t) runs the key stream at model + [model +44] through ModelKeyBlend with t in 4.12 (0x80024658-0x80024664); callers ObjKind8Tick 0x800B8BFC (texture parameter ramp, circuit-objects.md), ObjKind7Tick 0x800B989C and DOB 18 |
| `0x80024678` | `ModelKeyBlendIndexed` | models | understood | confirmed | (model, t) t in 4.12: the integer part n selects stream n of the table at model + [model +52] (count in its first word, offsets after it), the fraction is the blend; nothing when n >= count (0x8002469C-0x800246A0); callers the DOB 6 and DOB 29 modules (0x800C9990, 0x800C9CFC), so not dead |
| `0x800246D0` | `ModelKeyBlend` | models | understood | confirmed | (stream*, t) a stream is groups of {s16 from, to} x 3 giving from + (to - from) x t >> 12, then s16 offsets (relative to the first offset) ended by 0x7FFF, then the next group, ended by the word 0x80008000; each result triple is stored at every listed offset (0x800246E4-0x800247D8); what the triples are in the model data (vertex or texture coordinates (?)) was not checked |
| `0x80028620` | `PathTagGet` | track | understood | confirmed | (state*) returns the u16 tag at +36 of the key table entry under the 20.12 position ([state +12] + 36 x (position >> 12)), the field PathSeekTag compares (0x8002844C); only caller the TRAIN1 tick (DOB 20, 0x800C9C98), which tests tags 101-159 |
| `0x8002864C` | `PathMarkValuesGet` | track | understood | guessed | (state*, out s32[3], flags) path speed ramp: with flag bit 8 it finds the next key whose tag has bit 8 set and stores (tag and 0x7F) x 5.0 in out[8] and the current key value in out[0]; always moves out[0] by 20480 toward out[8]; the JAP path followers (types 41 and 45, DOB 12) pass out[0] >> 12 as the delta of PathAdvance (0x800C9C44-0x800C9C54), so it is the eased speed along the path; exact units (?) |
| `0x80028798` | `ProjectionSetupBody` | drawing | described | confirmed | body half of ProjectionSetup 0x80028790 (entry hoists lui / lw 23056, addiu sp at 0x80028798) |
| `0x800290D8` | `RacerFileRecordOf` | loading | understood | confirmed | (character) returns the MngUnpack record (36 bytes at 0x800651A0 + 36 n) of that character racer file, n = number of lower characters set in the loaded mask (state +0x1A4 of 0x80065A0C); 0 for index 12 or more; it does not test the bit of the character itself; callers the CONSOLE module (DOB 16, 0x800CE600, 0x800CEAC4) which reads record +16 (the 28-byte image records) |
| `0x800298A0` | `NodeLightMaskGetBody` | drawing | described | confirmed | body half of NodeLightMaskGet 0x80029890 (entry hoists lui / lbu 21341 / mult, addiu sp at 0x800298A0); the old symbol E_800298A0 should go |
| `0x80029A0C` | `RaceTuningConvertCurrent` | track | described | confirmed | unreferenced copy of the conversion loop of RaceTuningLoad (0x8002993C-0x800299E0): converts the 44 words of the current settings [0x80065440] in place with the type table 0x80065414 and its own jump table 0x80063524; no jal, j or pointer word reaches it (not a fragment of RaceTuningDefault) |
| `0x8002A4B8` | `MarkerForDistanceBody` | track | described | confirmed | body half of MarkerForDistance 0x8002A4B0 (entry hoists lui / lw 21872, addiu sp at 0x8002A4B8); the old symbol E_8002A4B8 should go |
| `0x8002C13C` | `CdTaskField12Set` | loading | described | confirmed | (v) stores a0 in 0x8006566C (CD task field +12); called once by CdBoot 0x8002BE9C with -1; no read of the word exists (exe-sweep.md 73.6), so no role |
| `0x8002E920` | `PadPortSlotByte` | pad | described | confirmed | (i) returns byte [0x800657EC + byte [0x80076488 + i]]; callers State23Enter / State23Exit (0x800B0E3C, 0x800B0FE0); the table is zero for every reachable port, so the value has no effect (exe-sweep.md 73.6) |
| `0x8002E970` | `DescriptorFlagClear` | loading | described | confirmed | (desc) clears byte +12 of a file descriptor; caller CircuitLoad 0x80028E1C; the reader MungSectorHandler3 0x8002B834 tests the byte and calls SectorHookStub; what the flag meant is unknown |
| `0x8002E978` | `SectorHookStub` | loading | described | confirmed | returns 1, nothing else; called by MungSectorHandler3 0x8002B848 when descriptor byte +12 is set; stub of a removed feature |
| `0x8002EBD0` | `RecordTimesFromProfiles` | race | understood | confirmed | () for each human (state +4 bits 13-16 of 0x80065A0C) takes the profile byte +0x4A of the 48-byte player record and the profile best time for the circuit of state +4 bits 0-5 (state + 8 x (135 x profile + circuit) + 0x694); when it is neither 0 nor 0x7FFFFFFF and lower than the record word at state +0x1A8 + 8 x CircuitCurrent it replaces that word; caller RaceSetup 0x8002F720, which then copies the record to state +0x1C (the time to beat read by RacerFinish and the TT panel) |
| `0x8002FF0C` | `FileLoadStateInit` | loading | described | confirmed | (dest) writes 0 / dest / 1 / 1 / 0 into 0x800765F8, 0x800765FC, bytes 0x80068084 / 0x80068085, 0x80076600, 0x80076602, 0x800765F4, 0x800765F0; caller CdFileSectorHandler 0x8002B624; no code reads those words (exe-sweep.md 73.6) |
| `0x800334C8` | `RacerExternalPushBody` | racer | described | confirmed | body half of RacerExternalPush 0x800334B8: the entry holds addu a1,a0 / lw / nop / bgez and the addiu sp sits in the delay slot of that bgez; the old symbol E_800334C8 (kept described as using registers nobody sets) is wrong |
| `0x80033C30` | `AiHintMove` | ai | understood | confirmed | (hint, pos*) copies the three words of pos* to hint +4 / +8 / +12, the position fields AiHintSpawn writes (0x80033B3C-0x80033B60); callers the SCALECTR object tick (DOB 15, type 6, 0x800C9E9C and 0x800CA1EC) on the hint it spawned at 0x800C9BA4 (stored at object +336) |
| `0x80035C8C` | `RaceSettingsFeatureScale` | race | understood | confirmed | () once per race (RacerPlaceOnTrack 0x800A3338), only when state +8 bit 19 (set at the end of RaceSetup) is 1: with 2 or more humans, mode (state +4 bits 6-8) 0 or 1 and TURBO VS FREEPLAY (feature 9) on, settings words 1, 0, 6, 5 and 6 again of [0x80065440] are multiplied by 1.5 (so word 6 by 2.25); with SUPER SLIPPY (feature 11) on, words 5 and 6 are halved in every mode (0x80035D78-0x80035DC0) |
| `0x800361FC` | `AiOffsetsBuildBody` | ai | described | confirmed | body half of AiOffsetsBuild 0x800361F4 (entry hoists lui / lw 23056, addiu sp at 0x800361FC) |
| `0x80038968` | `RacersDestroyBody` | racer | described | confirmed | body half of RacersDestroy 0x80038960 (entry hoists lui / lw v1,23056, addiu sp at 0x80038968); the old symbol E_80038968 should go |
| `0x8003930C` | `NodePartBindIndexed` | models | understood | confirmed | (node, racer, index) binds the node to the part record number index of the racer character model (slot 0x80076664 + 616 x character byte +0x334): node +112 = part record, +102 = 0, +108 low 6 bits = palette field of the player slot, +111 = 255; returns 1, or 0 when index < 0 or >= the part count (halfword +40); sibling of NodePartBind 0x80039404 (which searches by part id); callers the V4, MESME and ROACH attack modules (0x800CC21C, 0x800C99D4, 0x800CAB88) |
| `0x80039784` | `RacerEffectsDrawBody` | racer | described | confirmed | body half of RacerEffectsDraw 0x8003977C (entry hoists lui / lbu -30052 = byte 0x80068B1C, addiu sp at 0x80039784); the old symbol E_80039784 should go |
| `0x80039988` | `RacerSizeSet` | racer | understood | guessed | (racer, a1) racer +0x2EC := a1 (the word 0x8006828C instead when the locomotion state +0x17C is 2-4 or 7 and that word is non-zero); +0x304 := FixMul(57, or 114 with FeatureOn(10), s16 table 0x80078344[state]); the block +0x2EC..+0x30B is the 32-byte sprite object of the racer node +0x30C (RacerCreateFromDescriptor, +0x18 = size read by SpriteDraw3D, colour bytes +0x308-0x30A eased by RacerShadowTintUpdate), so this sets its texture word and size, a ground shadow (?); callers RacerPlaceOnTrack, PowerUp2EffectUpdate x2, PowerUp2EffectEnd, PreraceState0 |
| `0x80042194` | `ReturnZeroStub` | state | described | guessed | jr ra with v0 = 0, directly after PadPortPlayerCount; no jal; its address is built (lui 0x8004 / addiu 0x2194) at TrackselPanelConfirm 0x8008CD40-0x8008CD44 and tested against zero, a test that is always true; stub of a removed callback (?) |
| `0x80046638` | `MusicVolumeSetBody` | sound | described | confirmed | body half of MusicVolumeSet 0x80046624 (entry hoists the divide-by-10 constant and mult, addiu sp at 0x80046638); the old symbol E_80046638 should go |
| `0x80047A18` | `OverlaySwitchAllowed` | state | described | confirmed | (state) 0 when no request is pending (byte 0x80068A5A is 0); else 1 when bit (shift word of the overlay row 0x800689B8) of the group byte +3 of the state row 0x800688F8 is set, else 0 when the group byte of the current state (0x80053388 result) shares a bit with it, else 1; caller State56Update 0x800A4644 with state 3; the meaning of the group bits is unproven |
| `0x80048940` | `PrimTemplateCopy` | gpu | described | confirmed | (src, dst, bytes, mode) copies bytes / 4 words; mode 1 adds 64 to the half +22, mode 2 adds 64 to +14 and sets bits 5-6 of +22 to 2, then the word +4 is patched with and 0x1EFFFD9F / or 0xE1000240 (0x800489C8); callers RectFill 0x80051634 and the primitive builders 0x8004B0D8-0x8004BDF0; field roles in each primitive undecided |
| `0x800489E8` | `ColourScale7` | gpu | described | confirmed | (rgb*, out*, k) rgb bytes := rgb x k >> 7 and the three bytes of out := k x k >> 7; callers RectFill 0x8005164C and the primitive builders 0x8004B0F0-0x8004BE20; which colours these are in each primitive undecided |
| `0x80048A54` | `Rect8ToVram` | gpu | understood | confirmed | (out RECT*, page, u, v, w, h) with w, h on the stack: x = 64 x (page and 15) + (u >> (2 - colour mode)), y = page y base (bit 4 and bit 11 of page) + v, width = w >> (2 - mode), height = h, colour mode = page bits 7-8; breaks when out is 0; callers ObjCreateKind32 0x800BB7E4 / 0x800BB808 (rect8 u16 +0 and bytes 4, 5, 7, 6) and the SCALECTR module (DOB 15); the old claim that this is a division trap tail is wrong |
| `0x80048AE8` | `ClutRectGet` | gpu | understood | confirmed | (out RECT*, page, clut): x = (clut and 0x3F) << 4, y = clut >> 6, width 16 for colour mode 0 (page bits 7-8) or 256 for mode 1, height 1, returns 1; modes 2 and 3 break, and so does a null out (break 0, not a division trap); callers ObjKind14Tick 0x800BA4D8, the palette fade and blink objects (0x800BA75C, 0x800BB888, 0x800BB8A0, 0x800BC424, 0x800BC434) and the LASER module (DOB 11) |

## Non-functions

93 starts: 9 body-half, 26 branch-target, 4 data, 49 fragment, 5 jump-case. "Fragment" is code after a `jr ra` that a branch of the earlier function targets, or a start inside a function (mid-function); "branch-target" is the same for 3 words or fewer.

| pc | Kind | Evidence |
|---|---|---|
| `0x80019D84` | branch-target | branch or jump at 0x80019D74 in Sqrt (0x80019D20) targets it; the previous code ends with a return (2 words to the next start) |
| `0x80019D8C` | branch-target | branch or jump at 0x80019D24 in Sqrt (0x80019D20) targets it; the previous code ends with a return (2 words to the next start) |
| `0x80019DCC` | fragment | branch or jump at 0x80019D9C in ArcSin (0x80019D94) targets it; the previous code ends with a return (13 words to the next start) |
| `0x80019E54` | data | three halfwords 0x0800, 0x0800, 0x0800 (the default GTE back colour copy, read by lui / ori at 0x8001A228, 0x8001A354, 0x8001A378, 0x8001A42C, 0x80020994) that disassemble as j 0x80002000; the real code at 0x80019E5C (addi sp, a dead matrix row normaliser, not a start of the tool because it uses addi) follows |
| `0x8001A10C` | branch-target | branch or jump at 0x8001A0FC in FixSqrt (0x8001A0A8) targets it; the previous code ends with a return (2 words to the next start) |
| `0x8001A114` | branch-target | branch or jump at 0x8001A0AC in FixSqrt (0x8001A0A8) targets it; the previous code ends with a return (2 words to the next start) |
| `0x8001ADA4` | data | part of the table of 8 byte pairs at 0x8001ADA0 (0, 8, 8, 16, ...) that the polygon edge vertex fetch at 0x8001ADE0 indexes (lui / ori 0x8001ADA0 at 0x8001AE0C-0x8001AE10) |
| `0x8001B620` | data | 32 words that are code addresses (0x8001B768, 0x8001B97C, 0x8001B878, ...), the jump table of PolysTransform by polygon kind / 4 (drawing.md, kinds F3 F4 FT3 FT4 G3 G4 GT3 GT4) |
| `0x8001C0A8` | fragment | branch or jump at 0x8001B834 in PolysTransform (0x8001B6A0) targets it; the previous code ends with a return (162 words to the next start) |
| `0x8001EB44` | data | 32 words that are code addresses (0x8001F684, 0x8001F864, 0x8001F764, ...), the table of MeshDraw 0x8001EBC4 by kind index 0-31 (drawing.md) |
| `0x80020A18` | branch-target | branch or jump at 0x80020A08 in IntSqrtLzcr (0x800209B4) targets it; the previous code ends with a return (2 words to the next start) |
| `0x80020A20` | branch-target | branch or jump at 0x800209B8 in IntSqrtLzcr (0x800209B4) targets it; the previous code ends with a return (2 words to the next start) |
| `0x80020F4C` | fragment | branch or jump at 0x80020D20 in CircuitBlockDraw (0x80020A28) targets it; the previous code ends with a return (24 words to the next start) |
| `0x80020FBC` | branch-target | branch or jump at 0x80020FAC in SphereVisible (0x80020FAC) targets it; the previous code ends with a return (2 words to the next start) |
| `0x80023998` | body-half | body of SwayApply 0x80023990: lui / lw 20352 hoisted, addiu sp at 0x80023998; no jr ra between the two starts and no jal, branch or pointer word reaches the body |
| `0x80024324` | branch-target | branch or jump at 0x80024304 in ObjectFindByKind (0x800242D8) targets it; the previous code ends with a return (2 words to the next start) |
| `0x80024F78` | branch-target | branch or jump at 0x80024F20 in ModelDataParse (0x80024E8C) targets it; the previous code ends with a return (2 words to the next start) |
| `0x80024FF8` | fragment | branch or jump at 0x80024FD4 in AnimInit (0x80024F80) targets it; the previous code ends with a return (34 words to the next start) |
| `0x800250E4` | branch-target | branch or jump at 0x80025094 in AnimQueueNext (0x80025080) targets it; the previous code ends with a return (2 words to the next start) |
| `0x800270FC` | fragment | branch or jump at 0x800270EC in NodePoolFreeCount (0x800270E0) targets it; the previous code ends with a return (4 words to the next start) |
| `0x80028470` | fragment | branch or jump at 0x80028454 in PathSeekTag (0x80028414) targets it; the previous code ends with a return (7 words to the next start) |
| `0x80028798` | body-half | body of ProjectionSetup 0x80028790: lui / lw 23056 hoisted, addiu sp -64 at 0x80028798; no jr ra between the two starts and no jal, branch or pointer word reaches the body |
| `0x80029100` | fragment | branch or jump at 0x800290F0 in CircuitUnpackWith (0x800290A8) targets it; the previous code ends with a return (12 words to the next start) |
| `0x800292F8` | branch-target | branch or jump at 0x80029258 in FloorDirection (0x80029258) targets it; the previous code ends with a return (2 words to the next start) |
| `0x80029370` | branch-target | branch or jump at 0x8002933C in FloorTriggerAt (0x80029330) targets it; the previous code ends with a return (3 words to the next start) |
| `0x800293EC` | branch-target | branch or jump at 0x800293B8 in FloorMaterialAt (0x800293AC) targets it; the previous code ends with a return (3 words to the next start) |
| `0x80029448` | fragment | branch or jump at 0x80029434 in CameraZoneGet (0x80029428) targets it; the previous code ends with a return (11 words to the next start) |
| `0x800294FC` | branch-target | branch or jump at 0x800294D0 in NodeGet (0x800294C4); 0x800294E4 in NodeGet (0x800294C4) targets it; the previous code ends with a return (2 words to the next start) |
| `0x800296D4` | branch-target | branch or jump at 0x80029698 in RacingNodeIndex (0x8002968C); 0x800296A0 in RacingNodeIndex (0x8002968C) targets it; the previous code ends with a return (2 words to the next start) |
| `0x800296F8` | branch-target | branch or jump at 0x800296E8 in CellProgressState (0x800296DC) targets it; the previous code ends with a return (2 words to the next start) |
| `0x800298A0` | body-half | body of NodeLightMaskGet 0x80029890: lui / lbu 21341 / nop / mult hoisted, addiu sp at 0x800298A0; no jr ra between the two starts and no jal, branch or pointer word reaches the body |
| `0x8002A4B8` | body-half | body of MarkerForDistance 0x8002A4B0: lui / lw 21872 hoisted, addiu sp at 0x8002A4B8; no jr ra between the two starts and no jal, branch or pointer word reaches the body |
| `0x8002A590` | fragment | branch or jump at 0x8002A580 in MarkerGet (0x8002A570) targets it; the previous code ends with a return (6 words to the next start) |
| `0x8002A694` | branch-target | branch or jump at 0x8002A684 in MaterialGet (0x8002A678) targets it; the previous code ends with a return (2 words to the next start) |
| `0x8002A8A0` | branch-target | branch or jump at 0x8002A880 in ObjectTypeOfModule (0x8002A864) targets it; the previous code ends with a return (2 words to the next start) |
| `0x8002C3F4` | jump-case | the word at 0x80063640, 0x80063648 and 0x80063650 (odd cases) of the jump table 0x8006363C used by CdModeSet 0x8002C3BC (jr v0 at 0x8002C3DC): sets the CD mode byte 0x8006568C to 232; the symbol E_8002C3F4 should go |
| `0x8002CCA0` | jump-case | the word at 0x80063678 of the jump table 0x80063674 used by UiColourGet 0x8002CC6C (sltiu 6, jr v0 at 0x8002CC8C): returns a colour table address; the symbol should go |
| `0x8002CCAC` | jump-case | the word at 0x8006367C of the jump table 0x80063674 used by UiColourGet 0x8002CC6C (sltiu 6, jr v0 at 0x8002CC8C): returns a colour table address; the symbol should go |
| `0x8002CCB8` | jump-case | the word at 0x80063680 of the jump table 0x80063674 used by UiColourGet 0x8002CC6C (sltiu 6, jr v0 at 0x8002CC8C): returns a colour table address; the symbol should go |
| `0x8002CCC4` | jump-case | the word at 0x80063684 and 0x80063688 of the jump table 0x80063674 used by UiColourGet 0x8002CC6C (sltiu 6, jr v0 at 0x8002CC8C): returns a colour table address; the symbol should go |
| `0x8002CCD0` | branch-target | branch or jump at 0x8002CC70 in UiColourGet (0x8002CC6C) targets it; the previous code ends with a return (3 words to the next start) |
| `0x8002D190` | fragment | branch or jump at 0x8002D0E0 in PadButtonsAllPorts (0x8002D0DC) targets it; the previous code ends with a return (8 words to the next start) |
| `0x8002D1B0` | fragment | branch or jump at 0x8002D190 in PadButtonsAllPorts (0x8002D0DC) targets it; the previous code ends with a return (10 words to the next start) |
| `0x8002D9F8` | branch-target | branch or jump at 0x8002D9E8 in PadStickDecode (0x8002D7F8) targets it; the previous code ends with a return (2 words to the next start) |
| `0x8002DABC` | fragment | branch or jump at 0x8002DA88 in PadAnalogToActions (0x8002DA00) targets it; the previous code ends with a return (24 words to the next start) |
| `0x8002E55C` | branch-target | branch or jump at 0x8002E538 in PadAction (0x8002E500) targets it; the previous code ends with a return (3 words to the next start) |
| `0x8002E8AC` | fragment | branch or jump at 0x8002E880 in PadMultitapFlagSet (0x8002E87C) targets it; the previous code ends with a return (10 words to the next start) |
| `0x8002FB70` | fragment | branch or jump at 0x8002FB58 in FeatureOn (0x8002FB10) targets it; the previous code ends with a return (44 words to the next start) |
| `0x8002FC20` | branch-target | branch or jump at 0x8002FB3C in FeatureOn (0x8002FB10) targets it; the previous code ends with a return (2 words to the next start) |
| `0x8002FC44` | fragment | branch or jump at 0x8002FC34 in CircuitIndexRemap (0x8002FC28) targets it; the previous code ends with a return (15 words to the next start) |
| `0x8002FC80` | branch-target | branch or jump at 0x8002FC58 in CircuitIndexRemap (0x8002FC28); 0x8002FC60 in CircuitIndexRemap (0x8002FC28) targets it; the previous code ends with a return (2 words to the next start) |
| `0x8002FC88` | fragment | branch or jump at 0x8002FC2C in CircuitIndexRemap (0x8002FC28) targets it; the previous code ends with a return (6 words to the next start) |
| `0x8002FD00` | fragment | branch or jump at 0x8002FCD8 in CircuitCurrent (0x8002FCA0); 0x8002FCE0 in CircuitCurrent (0x8002FCA0) targets it; the previous code ends with a return (10 words to the next start) |
| `0x8002FDB0` | fragment | branch or jump at 0x8002FD88 in CircuitDisplayName (0x8002FD28); 0x8002FD9C in CircuitDisplayName (0x8002FD28) targets it; the previous code ends with a return (8 words to the next start) |
| `0x800334C8` | body-half | body of RacerExternalPush 0x800334B8: addu a1 / lw v1 / nop / bgez hoisted, the addiu sp is the delay slot at 0x800334C8; no jr ra between the two starts and no jal, branch or pointer word reaches the body |
| `0x800341C4` | branch-target | branch or jump at 0x800341B4 in TransitionResult (0x800341AC) targets it; the previous code ends with a return (3 words to the next start) |
| `0x800361FC` | body-half | body of AiOffsetsBuild 0x800361F4: lui / lw 23056 hoisted, addiu sp at 0x800361FC; no jr ra between the two starts and no jal, branch or pointer word reaches the body |
| `0x80038968` | body-half | body of RacersDestroy 0x80038960: lui / lw 23056 hoisted, addiu sp at 0x80038968; no jr ra between the two starts and no jal, branch or pointer word reaches the body |
| `0x800392C0` | fragment | branch or jump at 0x80039294 in RacerPartNode (0x80039260) targets it; the previous code ends with a return (19 words to the next start) |
| `0x800393FC` | branch-target | branch or jump at 0x8003933C in RacerPartNode (0x80039260); 0x80039358 in RacerPartNode (0x80039260) targets it; the previous code ends with a return (2 words to the next start) |
| `0x800394FC` | fragment | branch or jump at 0x800394B0 in NodePartBind (0x80039404) targets it; the previous code ends with a return (5 words to the next start) |
| `0x80039784` | body-half | body of RacerEffectsDraw 0x8003977C: lui / lbu -30052 hoisted, addiu sp at 0x80039784; no jr ra between the two starts and no jal, branch or pointer word reaches the body |
| `0x8003AF2C` | fragment | branch or jump at 0x8003AF0C in BackdropSpriteWrap (0x8003AE70) targets it; the previous code ends with a return (10 words to the next start) |
| `0x8003B080` | fragment | branch or jump at 0x8003B04C in BackdropSpriteSeek (0x8003AF54); 0x8003B064 in BackdropSpriteSeek (0x8003AF54) targets it; the previous code ends with a return (26 words to the next start) |
| `0x8003B298` | fragment | branch or jump at 0x8003B284 in BackdropKindDamp (0x8003B1CC) targets it; the previous code ends with a return (5 words to the next start) |
| `0x8003B7CC` | fragment | branch or jump at 0x8003B7B8 in BackdropSpriteDrift (0x8003B72C) targets it; the previous code ends with a return (5 words to the next start) |
| `0x80040004` | fragment | mid-function start: no jr ra between 0x8003FEA8 ParticleType20Start and this address (the instruction before it is inside a run of jal delay slots and arithmetic); the only listed callers are table words of the MDEC decoder data in INTRO, SCRIPT, TRACKSEL and TOURNSEL that decode as jal / j |
| `0x80040018` | fragment | mid-function start: no jr ra between 0x8003FEA8 ParticleType20Start and this address (the instruction before it is inside a run of jal delay slots and arithmetic); the only listed callers are table words of the MDEC decoder data in INTRO, SCRIPT, TRACKSEL and TOURNSEL that decode as jal / j |
| `0x80040020` | fragment | mid-function start: no jr ra between 0x8003FEA8 ParticleType20Start and this address (the instruction before it is inside a run of jal delay slots and arithmetic); the only listed callers are table words of the MDEC decoder data in INTRO, SCRIPT, TRACKSEL and TOURNSEL that decode as jal / j |
| `0x80040024` | fragment | mid-function start: no jr ra between 0x8003FEA8 ParticleType20Start and this address (the instruction before it is inside a run of jal delay slots and arithmetic); the only listed callers are table words of the MDEC decoder data in INTRO, SCRIPT, TRACKSEL and TOURNSEL that decode as jal / j |
| `0x80040028` | fragment | mid-function start: no jr ra between 0x8003FEA8 ParticleType20Start and this address (the instruction before it is inside a run of jal delay slots and arithmetic); the only listed callers are table words of the MDEC decoder data in INTRO, SCRIPT, TRACKSEL and TOURNSEL that decode as jal / j |
| `0x8004002C` | fragment | mid-function start: no jr ra between 0x8003FEA8 ParticleType20Start and this address (the instruction before it is inside a run of jal delay slots and arithmetic); the only listed callers are table words of the MDEC decoder data in INTRO, SCRIPT, TRACKSEL and TOURNSEL that decode as jal / j |
| `0x80040030` | fragment | mid-function start: no jr ra between 0x8003FEA8 ParticleType20Start and this address (the instruction before it is inside a run of jal delay slots and arithmetic); the only listed callers are table words of the MDEC decoder data in INTRO, SCRIPT, TRACKSEL and TOURNSEL that decode as jal / j |
| `0x80040034` | fragment | mid-function start: no jr ra between 0x8003FEA8 ParticleType20Start and this address (the instruction before it is inside a run of jal delay slots and arithmetic); the only listed callers are table words of the MDEC decoder data in INTRO, SCRIPT, TRACKSEL and TOURNSEL that decode as jal / j |
| `0x80040FFC` | fragment | mid-function start: no jr ra between 0x80040FB0 ParticleType17Update and this address (the instruction before it is inside the body); the only listed callers are table words of the MDEC decoder data in INTRO, SCRIPT, TRACKSEL and TOURNSEL that decode as jal / j |
| `0x80041004` | fragment | mid-function start: no jr ra between 0x80040FB0 ParticleType17Update and this address (the instruction before it is inside the body); the only listed callers are table words of the MDEC decoder data in INTRO, SCRIPT, TRACKSEL and TOURNSEL that decode as jal / j |
| `0x80041514` | fragment | branch or jump at 0x80041500 in PlayerBack (0x800414D8) targets it; the previous code ends with a return (5 words to the next start) |
| `0x80041528` | fragment | branch or jump at 0x80041518 in PlayerBack (0x800414D8) targets it; the previous code ends with a return (110 words to the next start) |
| `0x80041A34` | fragment | branch or jump at 0x80041A24 in CharacterFreeForTeam (0x80041A0C) targets it; the previous code ends with a return (45 words to the next start) |
| `0x80041FFC` | fragment | mid-function start: no jr ra between 0x80041FF4 PlayerLevelsSet and this address (the instruction before it is addu a1,zero,zero after sw ra; the frame was set up 8 bytes earlier); the only listed callers are table words of the MDEC decoder data in INTRO, SCRIPT, TRACKSEL and TOURNSEL that decode as jal / j |
| `0x8004284C` | fragment | branch or jump at 0x800427B8 in ProgressClear (0x80042758) targets it; the previous code ends with a return (37 words to the next start) |
| `0x800428E0` | fragment | branch or jump at 0x8004284C in ProgressClear (0x80042758) targets it; the previous code ends with a return (35 words to the next start) |
| `0x80042A00` | fragment | branch or jump at 0x80042978 in ProgressGet (0x8004296C) targets it; the previous code ends with a return (21 words to the next start) |
| `0x80042A54` | fragment | mid-function start inside the ProgressGet fragment 0x80042A00 (branch at 0x80042978 enters it, jr ra at 0x80042A84): the fall-through from 0x80042A50 sll to 0x80042A54 sra v1 is one sequence; the only listed caller is the data word at 0x8006B1E8 that decodes as jal; the symbol E_80042A54 should go |
| `0x80042A8C` | fragment | branch or jump at 0x80042A04 in ProgressGet (0x8004296C) targets it; the previous code ends with a return (32 words to the next start) |
| `0x80042FF0` | fragment | mid-function start inside PlayerCircuitOpen 0x80042FBC: it is a beq (the delay slot of the jal at 0x80042FE4 returns to 0x80042FEC); the only listed caller is the data word at 0x80018110 that decodes as jal |
| `0x80043014` | fragment | mid-function start inside PlayerCircuitOpen 0x80042FBC (jr ra only at 0x800430DC): 0x80043010 sll / 0x80043014 sra is one sequence; the only listed caller is the data word at 0x8001886C (language text) that decodes as jal; the symbol E_80043014 should go |
| `0x80046638` | body-half | body of MusicVolumeSet 0x80046624: constant, shifts and mult hoisted (5 words), addiu sp at 0x80046638; no jr ra between the two starts and no jal, branch or pointer word reaches the body |
| `0x800466D0` | branch-target | branch or jump at 0x80046680 in SoundVoiceSetParam (0x8004667C); 0x800466AC in SoundVoiceSetParam (0x8004667C); 0x800466C0 in SoundVoiceSetParam (0x8004667C) targets it; the previous code ends with a return (2 words to the next start) |
| `0x80047A04` | fragment | branch or jump at 0x800479F0 in OverlayEventForce (0x800479DC) targets it; the previous code ends with a return (5 words to the next start) |
| `0x800489C8` | fragment | branch or jump at 0x80048978 in PrimTemplateCopy (0x80048940); 0x800489A8 in PrimTemplateCopy (0x80048940) targets it; the previous code ends with a return (8 words to the next start) |
| `0x80048A74` | fragment | branch or jump at 0x80048A60 in Rect8ToVram (0x80048A54) targets it; the previous code ends with a return (29 words to the next start) |
| `0x80048AFC` | fragment | branch or jump at 0x80048AE8 in ClutRectGet (0x80048AE8) targets it; the previous code ends with a return (23 words to the next start) |

## Renames proposed

Applied to `symbols.toml` after review (nothing was edited by this batch).

| pc | Now | Proposed | Proof |
|---|---|---|---|
| `0x80021370` | `Sprite3DTriangle` (understood) | `Sprite3DTriangle` | The three arguments are vertex numbers, not colour bytes. `Sprite3DEnd` reads each 4-byte entry as `(a0 << 3) and 0x7F8`, `(a0 >> 5) and 0x7F8`, `(a0 >> 13) and 0x7F8` (0x80021628-0x80021674), that is three vertex numbers used as `sp - 8 x number` into the vertex entries `Sprite3DPoint` stored (xy word, colour and depth word); the colour comes from the vertices. The callers pass loop indices: Effect36Draw 0x80095D84-0x80095DC0 calls it with `fp and 0xFF`, `(s1 + 1) and 0xFF`, `(s3 + 1) and 0xFF`, +4 and so on around a ring of vertices, always followed by `Sprite3DEnd(130)`. |
| `0x8001B1B0` | `E_8001B1B0` (described, "not a function") | `BspPlaneHeightAtPoint` | Entered by two `jal` from `BspHitsPlaneOffsets` (0x8001B0EC, 0x8001B124) and returns with `jr ra` at 0x8001B2AC; it only has a private register ABI. Name guessed. |
| `0x80048A54` | `E_80048A54` | `Rect8ToVram` | See the row; the callers are `ObjCreateKind32` and the SCALECTR module. |
| `0x80048AE8` | `E_80048AE8` | `ClutRectGet` | See the row; the callers are the palette objects and the LASER module. |
| `0x800298A0` | `E_800298A0` | `NodeLightMaskGetBody` | Body half of 0x80029890. |
| `0x8002A4B8` | `E_8002A4B8` | `MarkerForDistanceBody` | Body half of 0x8002A4B0. |
| `0x800334C8` | `E_800334C8` | `RacerExternalPushBody` | The `addiu sp` is the delay slot of the `bgez` at 0x800334C4; the entry 0x800334B8 holds `addu a1,a0` and the first `lw`. |
| `0x80038968` | `E_80038968` | `RacersDestroyBody` | Body half of 0x80038960. |
| `0x80039784` | `E_80039784` | `RacerEffectsDrawBody` | Body half of 0x8003977C. |
| `0x80046638` | `E_80046638` | `MusicVolumeSetBody` | Body half of 0x80046624. |

Symbols to remove (not functions): `E_8002C3F4`, `E_8002CCA0`, `E_8002CCAC`, `E_8002CCB8`, `E_8002CCC4` (jump cases), `E_80042A54`, `E_80043014` (mid-function). Note fix for `Sprite3DEnd`: the depth is `AVSZ3`, not `AVSZ4`.

## Corrections to earlier text

* `exe-sweep.md` 73.11: `0x8001B1B0` is a function (private ABI), `0x80048A54` / `0x80048AE8` are real functions (the 70 batch called them division trap tails), `ModelKeyBlendIndexed` is called by the DOB 6 and DOB 29 modules, `0x80029A0C` is not "after RaceTuningDefault" but a dead copy of the load loop, `0x80019E5C` has no caller.
* `exe-sweep.md` 73.5: the vector +124 of the JAP objects is the eased path speed (`PathMarkValuesGet`); 70.5: the table +0x1A8 of `RecordTimesFromProfiles` is the circuit record time that `RaceSetup` copies to state +0x1C; features 9 and 11 are TURBO VS FREEPLAY and SUPER SLIPPY (`RaceSettingsFeatureScale`).
* `symbols.toml` `Sprite3DEnd`: AVSZ3 instead of AVSZ4; `Sprite3DTriangle`: see the rename.

## Open doubts

* The rename of `Sprite3DTriangle` is the largest change to an `understood` row; the proof is in the table above (vertex number indexing in `Sprite3DEnd` and the loop-index arguments of the callers).
* `rect8` byte order: bytes 6 and 7 look swapped against `circuit-objects.md` (see `Rect8ToVram`); not changed in any other doc.
* `RaceSettingsFeatureScale` multiplies settings word 6 twice (the code reloads it after the store); read from the disassembly at 0x80035D5C-0x80035D74, not run.
* `PathMarkValuesGet` is `understood` with status `guessed` for the units; `RacerSizeSet` with `guessed` for "shadow". `ReturnZeroStub` and `BspPlaneHeightAtPoint` are named from behaviour only.
