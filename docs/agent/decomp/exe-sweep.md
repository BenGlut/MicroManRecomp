# EXE sweep (batch 66): what is left below 0x80049000

Goal: list every EXE function start below 0x80049000 whose level is not `understood`, then read as
many as possible area by area. Tools: `funcs.py status`, `describe.py one`, a disassembler that
annotates `lui` constants and call names (scratch tool, not in the repo). Rows are in `rows.py`
(scratchpad `w25`, not applied): 79 rows, 58 `understood` and 21 `described`.

Reading the list: the tool lists every start it finds, but many are not functions. Three kinds were
found by reading and are marked in the tables, **never name them**:

* **fragment**: code after a `jr ra` that is the rest of a bigger function (`PlayerBack`, `PlayerCircuitOpen`,
  `ProjectionSetup`...), a jump-table case, or a 2 to 3 word tail that is a branch target;
* **data**: `0x80019E54` is the default back colour copy (three halfwords 0x800; its first two words
  disassemble as `j 0x80002000`), `0x8001ADA4` is a table of 8 byte pairs at 0x8001ADA0 (code starts at
  `0x8001ADE0`), `0x8001B620` is the jump table of `SpriteDraw3D`;
* **body start**: `0x80028798` is `ProjectionSetup` 0x80028790 + 8, `0x8002A4B8` is `MarkerForDistance` 0x8002A4B0 + 8
  (entry has two instructions before `addiu sp`); the entry is the only name to give.

Things changed while this batch ran (other workers edit `symbols.toml`): `0x80023870` is now `ModelBankLoad`, `0x800233CC`
now `ModelCameraDistance` (understood), so no row was written for them.

## 1. List of non-understood starts (generated during the batch; a few entries changed meanwhile)

Columns: instructions to the tool's end of function; name and level in `symbols.toml` (`-` = no symbol); kind; the
row of this batch when there is one. The model / node / animation area (0x80024630-0x8002740C) is listed but
was **not read** (other workers).

### Math and GTE helpers (0x80019D00-0x8001AC30): 14 entries

| address | instr | name | level | kind | batch 66 |
|---|---|---|---|---|---|
| 80019D84 | 2 | - | - | tail / branch target (2-3 words) |  |
| 80019D8C | 2 | - | - | tail / branch target (2-3 words) |  |
| 80019DCC | 13 | - | - | fragment after ArcSin (code after a return, jump-table case or data) |  |
| 80019E54 | 149 | - | - | DATA (default back colour copy); real code starts at 0x80019E5C (dead matrix row normaliser) |  |
| 8001A0A8 | 25 | FixInvSqrt | described | function | FixSqrt (understood) |
| 8001A10C | 2 | - | - | tail / branch target (2-3 words) |  |
| 8001A114 | 2 | - | - | tail / branch target (2-3 words) |  |
| 8001A11C | 75 | MatrixMul2 | described | function |  |
| 8001A248 | 60 | MatrixMul3 | described | function |  |
| 8001A508 | 6 | - | - | fragment after VecScaleXY (code after a return, jump-table case or data) |  |
| 8001A9A0 | 51 | E_8001A9A0 | described | function | MatrixScaleByVec (understood) |
| 8001AA6C | 79 | MatrixMul | described | function |  |
| 8001ABA8 | 10 | - | - | fragment after MatrixMul (code after a return, jump-table case or data) |  |
| 8001AC2C | 16 | - | - | fragment after GteSetScreenOffset (code after a return, jump-table case or data) |  |

### BSP / geometry helpers (0x8001AC30-0x8001B2B4): 4 entries

| address | instr | name | level | kind | batch 66 |
|---|---|---|---|---|---|
| 8001ADA4 | 54 | - | - | DATA (table at 0x8001ADA0); code starts at 0x8001ADE0 (polygon edge vertex fetch, uncalled) |  |
| 8001AE7C | 74 | BspSegmentCross | named | function | BspSegmentCross (understood) |
| 8001AFA4 | 131 | - | - | function, unnamed |  |
| 8001B1B0 | 65 | E_8001B1B0 | described | function |  |

### Drawing (sheets, sprites, mesh, circuit blocks) (0x8001B2B4-0x80021460): 20 entries

| address | instr | name | level | kind | batch 66 |
|---|---|---|---|---|---|
| 8001B620 | 32 | - | - | fragment after SpriteDraw3D (code after a return, jump-table case or data) |  |
| 8001C0A8 | 162 | - | - | fragment after PolysTransform (code after a return, jump-table case or data) |  |
| 8001CFB4 | 1099 | SheetDrawCells | described | function |  |
| 8001E0E0 | 665 | SheetDrawSimple | described | function |  |
| 8001EB44 | 32 | - | - | fragment after SheetDrawSimple (code after a return, jump-table case or data) |  |
| 8002054C | 147 | - | - | function, unnamed |  |
| 80020798 | 60 | E_80020798 | described | function |  |
| 80020888 | 75 | E_80020888 | described | function |  |
| 800209B4 | 25 | E_800209B4 | described | function |  |
| 80020A18 | 2 | - | - | tail / branch target (2-3 words) |  |
| 80020A20 | 2 | - | - | tail / branch target (2-3 words) |  |
| 80020F4C | 24 | - | - | fragment after CircuitBlockDraw (code after a return, jump-table case or data) |  |
| 80020FBC | 100 | - | - | fragment after SphereVisible (code after a return, jump-table case or data) |  |
| 8002114C | 26 | E_8002114C | described | function | CodeJumpsRelocate (understood) |
| 800211B4 | 13 | ResultsInit | named | function |  |
| 800211E8 | 13 | E_800211E8 | described | function |  |
| 8002121C | 43 | Sprite3DBegin | described | function |  |
| 800212C8 | 42 | Sprite3DPoint | described | function |  |
| 80021370 | 14 | Sprite3DColour | described | function |  |
| 800213A8 | 47 | E_800213A8 | described | function |  |

### Camera and sprite helpers (0x80021460-0x80023690): 3 entries

| address | instr | name | level | kind | batch 66 |
|---|---|---|---|---|---|
| 80021464 | 186 | - | - | function, unnamed |  |
| 8002174C | 119 | - | - | fragment after 0x80021464 (code after a return, jump-table case or data) |  |
| 80023430 | 11 | CameraZAxisGet | described | function |  |

### Object pool, draw and clear passes, message bus (0x80023690-0x80024630): 13 entries

| address | instr | name | level | kind | batch 66 |
|---|---|---|---|---|---|
| 80023690 | 120 | ObjectsDraw | named | function |  |
| 80023990 | 2 | - | - | function, unnamed |  |
| 80023998 | 161 | - | - | function, unnamed | SwayApply (described) |
| 80023EDC | 49 | ObjectsClear | described | function |  |
| 80023FA0 | 29 | E_80023FA0 | described | function | ObjectRecordsSet (understood) |
| 80024014 | 35 | E_80024014 | described | function | ObjectLinkNew (understood) |
| 800240A0 | 40 | InstanceAttachMatrix | described | function |  |
| 800241E4 | 21 | E_800241E4 | described | function |  |
| 80024238 | 10 | E_80024238 | described | function |  |
| 80024260 | 30 | E_80024260 | described | function |  |
| 800242D8 | 19 | E_800242D8 | described | function | ObjectFindByKind (understood) |
| 80024324 | 2 | - | - | tail / branch target (2-3 words) |  |
| 8002432C | 15 | E_8002432C | described | function | ObjectDestroyDefault (understood) |

### SKIPPED: model / node / animation area (other workers) (0x80024630-0x8002740C): 11 entries

| address | instr | name | level | kind | batch 66 |
|---|---|---|---|---|---|
| 80024630 | 9 | E_80024630 | described | function |  |
| 80024654 | 9 | E_80024654 | described | function |  |
| 80024678 | 22 | E_80024678 | described | function |  |
| 800246D0 | 68 | E_800246D0 | described | function |  |
| 80024F78 | 2 | - | - | tail / branch target (2-3 words) |  |
| 80024FF8 | 34 | - | - | fragment after AnimInit (code after a return, jump-table case or data) |  |
| 80025080 | 25 | AnimQueueNext | described | function |  |
| 800250E4 | 2 | - | - | tail / branch target (2-3 words) |  |
| 800270E0 | 7 | NodePoolFreeCount | described | function |  |
| 800270FC | 4 | - | - | fragment after NodePoolFreeCount (code after a return, jump-table case or data) |  |
| 80027374 | 38 | E_80027374 | described | function |  |

### Circuit loading, block lists, chunk handlers, floor tables (0x8002740C-0x8002A100): 37 entries

| address | instr | name | level | kind | batch 66 |
|---|---|---|---|---|---|
| 80027D6C | 96 | E_80027D6C | described | function |  |
| 80027EEC | 25 | - | - | fragment after E_80027D6C (code after a return, jump-table case or data) |  |
| 80027F50 | 25 | - | - | fragment after 0x80027EEC (code after a return, jump-table case or data) |  |
| 80027FB4 | 36 | E_80027FB4 | described | function |  |
| 800282C0 | 24 | ChunkBlobsRegister | described | function | ChunkBlobsRegister (understood) |
| 80028380 | 22 | E_80028380 | described | function | ChunkBlobTablesClear (understood) |
| 800283F4 | 8 | E_800283F4 | described | function |  |
| 80028414 | 23 | E_80028414 | described | function |  |
| 80028470 | 7 | - | - | fragment after E_80028414 (code after a return, jump-table case or data) |  |
| 8002848C | 31 | E_8002848C | described | function | PathYawGet (understood) |
| 80028508 | 43 | E_80028508 | described | function | PathYawPitchGet (understood) |
| 80028620 | 11 | - | - | fragment after PathEvalPair (code after a return, jump-table case or data) |  |
| 8002864C | 77 | E_8002864C | described | function |  |
| 80028798 | 300 | - | - | body start 8 bytes after entry ProjectionSetup (do not name) |  |
| 80028C70 | 72 | E_80028C70 | described | function | CircuitUnpack (understood) |
| 80028EF8 | 108 | - | - | function, unnamed | CircuitUnload (understood) |
| 800290A8 | 12 | E_800290A8 | described | function | CircuitUnpackWith (understood) |
| 800290D8 | 10 | - | - | fragment after E_800290A8 (code after a return, jump-table case or data) |  |
| 80029100 | 12 | - | - | fragment after 0x800290D8 (code after a return, jump-table case or data) |  |
| 80029130 | 46 | E_80029130 | described | function | ChunkStringUpper (described) |
| 800292F8 | 2 | - | - | tail / branch target (2-3 words) |  |
| 80029330 | 16 | FloorTriggerAt | live | function |  |
| 80029370 | 3 | - | - | tail / branch target (2-3 words) |  |
| 800293AC | 16 | FloorMaterialAt | c | function |  |
| 800293EC | 3 | - | - | tail / branch target (2-3 words) |  |
| 80029448 | 11 | - | - | fragment after CameraZoneGet (code after a return, jump-table case or data) |  |
| 800294FC | 2 | - | - | tail / branch target (2-3 words) |  |
| 800296D4 | 2 | - | - | tail / branch target (2-3 words) |  |
| 800296F8 | 2 | - | - | tail / branch target (2-3 words) |  |
| 80029700 | 91 | E_80029700 | described | function | ChunkLightsLoad (described) |
| 8002986C | 9 | E_8002986C | described | function |  |
| 80029890 | 4 | - | - | function, unnamed |  |
| 800298A0 | 16 | E_800298A0 | described | function |  |
| 800298E0 | 12 | E_800298E0 | described | function | BackColorSetIndexed (understood) |
| 80029A0C | 47 | - | - | fragment after RaceTuningDefault (code after a return, jump-table case or data) |  |
| 80029AC8 | 160 | - | - | function, unnamed | PickupsSpawn (understood) |
| 8002A0F8 | 116 | ZoneFormationPoint | described | function | ZoneFormationPoint (understood) |

### Start grid, markers, materials (0x8002A100-0x8002A69C): 5 entries

| address | instr | name | level | kind | batch 66 |
|---|---|---|---|---|---|
| 8002A2C8 | 107 | RacerPlaceAtPoint | described | function | RacerPlaceAtPoint (understood) |
| 8002A4B8 | 46 | E_8002A4B8 | described | body start 8 bytes after entry MarkerForDistance 0x8002A4B0 (the symbol E_8002A4B8 sits on the body, not on the entry) |  |
| 8002A590 | 6 | - | - | fragment after MarkerGet (code after a return, jump-table case or data) |  |
| 8002A5A8 | 40 | E_8002A5A8 | described | function | StartJitterRoll (understood) |
| 8002A694 | 2 | - | - | tail / branch target (2-3 words) |  |

### MUNG loader and CD layer (0x8002A69C-0x8002C5E0): 18 entries

| address | instr | name | level | kind | batch 66 |
|---|---|---|---|---|---|
| 8002A8A0 | 2 | - | - | tail / branch target (2-3 words) |  |
| 8002A9A8 | 58 | E_8002A9A8 | described | function | LoadProgress (understood) |
| 8002AA90 | 72 | E_8002AA90 | described | function | CdCommandStart (understood) |
| 8002ACC8 | 58 | E_8002ACC8 | described | function |  |
| 8002ADB0 | 46 | E_8002ADB0 | described | function | CdTask4Start (described) |
| 8002AF70 | 50 | E_8002AF70 | described | function | CdStallRetry (understood) |
| 8002B038 | 58 | E_8002B038 | described | function | CdPositionCheck (described) |
| 8002B4E4 | 179 | - | - | function, unnamed | CdFileSectorHandler (described) |
| 8002BDAC | 44 | E_8002BDAC | described | function | CdStreamStop (described) |
| 8002BE5C | 38 | E_8002BE5C | described | function |  |
| 8002BEF4 | 31 | E_8002BEF4 | described | function | CdPauseBoot (described) |
| 8002C0B4 | 34 | E_8002C0B4 | described | function | CdWaitIdle (understood) |
| 8002C13C | 3 | E_8002C13C | described | function |  |
| 8002C3BC | 14 | E_8002C3BC | described | function |  |
| 8002C3F4 | 5 | E_8002C3F4 | described | function |  |
| 8002C408 | 53 | E_8002C408 | described | function | CdQueueRawFile (described) |
| 8002C4DC | 33 | E_8002C4DC | described | function | LoadWeightsSet (understood) |
| 8002C560 | 53 | XaSectorHandler | described | function |  |

### Text widgets, pad input layer (0x8002C5E0-0x8002EAD4): 43 entries

| address | instr | name | level | kind | batch 66 |
|---|---|---|---|---|---|
| 8002C824 | 164 | - | - | function, unnamed | MenuRowHighlightDraw (described) |
| 8002CAB4 | 110 | - | - | function, unnamed |  |
| 8002CC6C | 13 | E_8002CC6C | described | function |  |
| 8002CCA0 | 3 | E_8002CCA0 | described | function |  |
| 8002CCAC | 3 | E_8002CCAC | described | function |  |
| 8002CCB8 | 3 | E_8002CCB8 | described | function |  |
| 8002CCC4 | 3 | E_8002CCC4 | described | function |  |
| 8002CCD0 | 3 | - | - | tail / branch target (2-3 words) |  |
| 8002CCDC | 76 | E_8002CCDC | described | function | RectFrameDraw (understood) |
| 8002CE0C | 98 | E_8002CE0C | described | function | PadStickDirections (understood) |
| 8002CF94 | 82 | E_8002CF94 | described | function | PadButtonsGet (understood) |
| 8002D0DC | 45 | E_8002D0DC | described | function |  |
| 8002D190 | 8 | - | - | fragment after E_8002D0DC (code after a return, jump-table case or data) |  |
| 8002D1B0 | 10 | - | - | fragment after 0x8002D190 (code after a return, jump-table case or data) |  |
| 8002D7F8 | 128 | - | - | function, unnamed | PadStickDecode (understood) |
| 8002D9F8 | 2 | - | - | tail / branch target (2-3 words) |  |
| 8002DA00 | 47 | E_8002DA00 | described | function | PadAnalogToActions (understood) |
| 8002DABC | 24 | - | - | fragment after E_8002DA00 (code after a return, jump-table case or data) |  |
| 8002DB1C | 62 | E_8002DB1C | described | function | PadsScan (understood) |
| 8002DC14 | 292 | - | - | function, unnamed | PadsUpdate (understood) |
| 8002E0A4 | 197 | - | - | function, unnamed | PlayerButtonsMapped (described) |
| 8002E3B8 | 28 | E_8002E3B8 | described | function |  |
| 8002E428 | 42 | E_8002E428 | described | function |  |
| 8002E4D0 | 12 | E_8002E4D0 | described | function |  |
| 8002E55C | 3 | - | - | tail / branch target (2-3 words) |  |
| 8002E568 | 12 | E_8002E568 | described | function | PlayerButtonsGet (understood) |
| 8002E598 | 24 | E_8002E598 | described | function | PadMapsReset (understood) |
| 8002E5F8 | 24 | E_8002E5F8 | described | function | PadMapAdd (understood) |
| 8002E658 | 20 | E_8002E658 | described | function | PadMultitapPresent (understood) |
| 8002E6A8 | 6 | E_8002E6A8 | described | function | PadIsConnected (understood) |
| 8002E6C0 | 24 | E_8002E6C0 | described | function |  |
| 8002E720 | 7 | E_8002E720 | described | function | PadPortType (understood) |
| 8002E75C | 33 | E_8002E75C | described | function | PadPlayerOfPort (understood) |
| 8002E7E0 | 39 | E_8002E7E0 | described | function | PadActionsAll (described) |
| 8002E87C | 12 | E_8002E87C | described | function | PadSlotFlagSet (described) |
| 8002E8AC | 10 | - | - | fragment after E_8002E87C (code after a return, jump-table case or data) |  |
| 8002E8D4 | 8 | E_8002E8D4 | described | function | PadSlotFlagGet (described) |
| 8002E920 | 10 | E_8002E920 | described | function | PadPortSlotByte (described) |
| 8002E948 | 10 | E_8002E948 | described | function | PadPortInUse (understood) |
| 8002E970 | 2 | E_8002E970 | described | function |  |
| 8002E978 | 2 | E_8002E978 | described | function |  |
| 8002E980 | 2 | E_8002E980 | described | function |  |
| 8002E988 | 2 | E_8002E988 | described | function |  |

### Race set-up, features, circuit names, effect spawn (0x8002EAD4-0x80030BF0): 19 entries

| address | instr | name | level | kind | batch 66 |
|---|---|---|---|---|---|
| 8002EBD0 | 91 | E_8002EBD0 | described | function |  |
| 8002F0A8 | 54 | E_8002F0A8 | described | function |  |
| 8002F180 | 381 | RaceSetup | described | function | RaceSetup (understood) |
| 8002F774 | 59 | E_8002F774 | described | function |  |
| 8002F860 | 172 | - | - | function, unnamed | PadPortLabelByPort (understood) |
| 8002FB70 | 44 | - | - | fragment after FeatureOn (code after a return, jump-table case or data) |  |
| 8002FC20 | 2 | - | - | tail / branch target (2-3 words) |  |
| 8002FC28 | 7 | E_8002FC28 | described | function |  |
| 8002FC44 | 15 | - | - | fragment after E_8002FC28 (code after a return, jump-table case or data) |  |
| 8002FC80 | 2 | - | - | tail / branch target (2-3 words) |  |
| 8002FC88 | 6 | - | - | fragment after 0x8002FC80 (code after a return, jump-table case or data) |  |
| 8002FD00 | 10 | - | - | fragment after CircuitCurrent (code after a return, jump-table case or data) |  |
| 8002FD28 | 34 | E_8002FD28 | described | function |  |
| 8002FDB0 | 8 | - | - | fragment after E_8002FD28 (code after a return, jump-table case or data) |  |
| 8002FF0C | 18 | E_8002FF0C | described | function |  |
| 8002FF54 | 117 | - | - | function, unnamed |  |
| 80030128 | 294 | - | - | function, unnamed |  |
| 800305C0 | 190 | - | - | function, unnamed | SphereVsSegment (described) |
| 800308B8 | 249 | - | - | function, unnamed |  |

### Effects, emitters, push zones (collision) (0x80030BF0-0x80033A84): 17 entries

| address | instr | name | level | kind | batch 66 |
|---|---|---|---|---|---|
| 80030E34 | 9 | E_80030E34 | described | function | EffectsEndOfOwner (understood) |
| 80030E58 | 18 | E_80030E58 | described | function | EffectsEnd (understood) |
| 80030EA0 | 73 | E_80030EA0 | described | function |  |
| 80030FC4 | 90 | E_80030FC4 | described | function |  |
| 80031188 | 42 | E_80031188 | described | function |  |
| 80031290 | 14 | E_80031290 | described | function |  |
| 80031330 | 37 | E_80031330 | described | function |  |
| 800325B8 | 28 | EmitterKind6Hook | described | function |  |
| 8003282C | 121 | - | - | function, unnamed | ZonePushVisit (understood) |
| 80032A10 | 402 | ShapePushOut | named | function |  |
| 80033058 | 57 | E_80033058 | described | function |  |
| 8003313C | 84 | E_8003313C | described | function |  |
| 8003328C | 2 | E_8003328C | described | function |  |
| 80033294 | 6 | E_80033294 | described | function |  |
| 800332AC | 29 | E_800332AC | described | function | ShapePushAdd (understood) |
| 80033390 | 74 | E_80033390 | described | function | ZonePushApply (understood) |
| 800334C8 | 41 | E_800334C8 | described | function |  |

### AI hints, collision-pad, racer creation (0x80033A84-0x80034B88): 13 entries

| address | instr | name | level | kind | batch 66 |
|---|---|---|---|---|---|
| 80033AD8 | 6 | AiHintKill | described | function |  |
| 80033C30 | 9 | - | - | fragment after AiHintsUpdate (code after a return, jump-table case or data) |  |
| 80033C54 | 2 | E_80033C54 | described | function |  |
| 80033C5C | 48 | E_80033C5C | described | function |  |
| 80033D1C | 54 | E_80033D1C | described | function |  |
| 80033DF4 | 127 | - | - | function, unnamed |  |
| 80033FF0 | 107 | - | - | function, unnamed |  |
| 8003419C | 4 | E_8003419C | described | function |  |
| 800341AC | 6 | E_800341AC | described | function |  |
| 800341C4 | 3 | - | - | tail / branch target (2-3 words) |  |
| 800341D0 | 146 | - | - | function, unnamed |  |
| 80034418 | 172 | - | - | function, unnamed |  |
| 800346C8 | 304 | RacerCreateFromDescriptor | described | function |  |

### Racer helpers (position, palette, show / hide, rumble, loop sounds) (0x80034B88-0x8003A700): 52 entries

| address | instr | name | level | kind | batch 66 |
|---|---|---|---|---|---|
| 80035C8C | 82 | E_80035C8C | described | function |  |
| 800361FC | 124 | - | - | body start 8 bytes after entry AiOffsetsBuild (do not name) |  |
| 800363EC | 101 | - | - | function, unnamed |  |
| 80036580 | 79 | E_80036580 | described | function |  |
| 800366BC | 120 | - | - | function, unnamed |  |
| 8003689C | 107 | - | - | function, unnamed |  |
| 80036A48 | 104 | - | - | function, unnamed |  |
| 80036BE8 | 436 | RacerPaletteTint | described | function |  |
| 800372B8 | 242 | - | - | function, unnamed |  |
| 80037680 | 61 | E_80037680 | described | function |  |
| 80037774 | 107 | - | - | function, unnamed |  |
| 80038064 | 164 | - | - | function, unnamed |  |
| 800382F4 | 174 | RacerRingSpritesDraw | described | function |  |
| 80038778 | 46 | E_80038778 | described | function |  |
| 80038830 | 25 | E_80038830 | described | function |  |
| 80038894 | 51 | E_80038894 | described | function |  |
| 80038960 | 2 | - | - | function, unnamed |  |
| 80038968 | 59 | E_80038968 | described | function |  |
| 80038A54 | 31 | E_80038A54 | described | function |  |
| 80038B38 | 75 | E_80038B38 | described | function |  |
| 80038C64 | 56 | E_80038C64 | described | function |  |
| 80038D44 | 3 | E_80038D44 | described | function |  |
| 80038DB4 | 42 | E_80038DB4 | described | function | RacerShowAll (described) |
| 80038E5C | 33 | E_80038E5C | described | function | RacerHideAll (described) |
| 80038EE0 | 23 | E_80038EE0 | described | function | RacerAtRank (understood) |
| 80039054 | 23 | E_80039054 | described | function |  |
| 800390B0 | 22 | E_800390B0 | described | function |  |
| 80039108 | 12 | E_80039108 | described | function |  |
| 80039138 | 17 | E_80039138 | described | function |  |
| 8003922C | 13 | E_8003922C | described | function |  |
| 800392C0 | 19 | - | - | fragment after RacerPartNode (code after a return, jump-table case or data) |  |
| 8003930C | 60 | - | - | fragment after 0x800392C0 (code after a return, jump-table case or data) |  |
| 800393FC | 2 | - | - | tail / branch target (2-3 words) |  |
| 80039404 | 62 | E_80039404 | described | function |  |
| 800394FC | 5 | - | - | fragment after E_80039404 (code after a return, jump-table case or data) |  |
| 80039510 | 22 | E_80039510 | described | function |  |
| 80039650 | 34 | E_80039650 | described | function |  |
| 800396D8 | 37 | E_800396D8 | described | function |  |
| 8003976C | 4 | E_8003976C | described | function |  |
| 8003977C | 2 | RacerEffectsDraw | described | function |  |
| 80039784 | 33 | E_80039784 | described | function |  |
| 800398D4 | 22 | RacerSoundAt | described | function |  |
| 8003992C | 23 | RacerSoundAtLow | described | function |  |
| 80039988 | 40 | E_80039988 | described | function |  |
| 80039A28 | 11 | E_80039A28 | described | function |  |
| 80039A54 | 16 | E_80039A54 | described | function |  |
| 80039A94 | 5 | E_80039A94 | described | function |  |
| 80039AA8 | 168 | - | - | function, unnamed |  |
| 80039D48 | 214 | - | - | function, unnamed |  |
| 8003A0A0 | 209 | - | - | function, unnamed |  |
| 8003A3E4 | 168 | - | - | function, unnamed |  |
| 8003A684 | 64 | E_8003A684 | described | function |  |

### Tweens and menu backdrop (0x8003A700-0x8003C138): 21 entries

| address | instr | name | level | kind | batch 66 |
|---|---|---|---|---|---|
| 8003A890 | 3 | E_8003A890 | described | function |  |
| 8003A92C | 67 | Vec16TweenStart | described | function |  |
| 8003AC74 | 50 | E_8003AC74 | described | function | PadMapsForRace (understood) |
| 8003AD3C | 50 | E_8003AD3C | described | function | PadMapsForMenu (described) |
| 8003AE04 | 9 | E_8003AE04 | described | function |  |
| 8003AE28 | 8 | E_8003AE28 | described | function |  |
| 8003AE48 | 8 | E_8003AE48 | described | function |  |
| 8003AE68 | 2 | E_8003AE68 | described | function |  |
| 8003AE70 | 47 | E_8003AE70 | described | function |  |
| 8003AF2C | 10 | - | - | fragment after E_8003AE70 (code after a return, jump-table case or data) |  |
| 8003AF54 | 75 | E_8003AF54 | described | function |  |
| 8003B080 | 26 | - | - | fragment after E_8003AF54 (code after a return, jump-table case or data) |  |
| 8003B0E8 | 57 | E_8003B0E8 | described | function |  |
| 8003B1CC | 51 | E_8003B1CC | described | function |  |
| 8003B298 | 5 | - | - | fragment after E_8003B1CC (code after a return, jump-table case or data) |  |
| 8003B2AC | 57 | E_8003B2AC | described | function |  |
| 8003B390 | 64 | E_8003B390 | described | function |  |
| 8003B490 | 112 | - | - | function, unnamed |  |
| 8003B650 | 55 | E_8003B650 | described | function |  |
| 8003B72C | 40 | E_8003B72C | described | function |  |
| 8003B7CC | 5 | - | - | fragment after E_8003B72C (code after a return, jump-table case or data) |  |

### MNG unpack, particles core (0x8003C138-0x8003D600): 5 entries

| address | instr | name | level | kind | batch 66 |
|---|---|---|---|---|---|
| 8003C138 | 254 | - | - | function, unnamed |  |
| 8003C530 | 16 | E_8003C530 | described | function |  |
| 8003C570 | 137 | - | - | function, unnamed | MngUnpack (understood) |
| 8003C794 | 28 | E_8003C794 | described | function |  |
| 8003C8FC | 50 | E_8003C8FC | described | function |  |

### Particle type hooks (0x8003D600-0x80041200): 52 entries

| address | instr | name | level | kind | batch 66 |
|---|---|---|---|---|---|
| 8003D604 | 136 | ParticleType0Start | described | function |  |
| 8003D824 | 90 | ParticleType11Start | described | function |  |
| 8003D98C | 89 | ParticleType12Start | described | function |  |
| 8003DAF0 | 68 | ParticleType1Start | described | function |  |
| 8003DC00 | 78 | ParticleType15Start | described | function |  |
| 8003DD38 | 73 | ParticleType2Start | described | function |  |
| 8003DE5C | 124 | ParticleType4Start | described | function |  |
| 8003E04C | 144 | ParticleType3Start | described | function |  |
| 8003E28C | 70 | ParticleType24Start | described | function |  |
| 8003E3A4 | 86 | ParticleType8Start | described | function |  |
| 8003E4FC | 131 | ParticleType8Update | described | function |  |
| 8003E708 | 73 | ParticleType10Start | described | function |  |
| 8003E82C | 93 | ParticleType26Start | described | function |  |
| 8003E9A0 | 102 | ParticleType27Start | described | function |  |
| 8003EB38 | 115 | ParticleType28Start | described | function |  |
| 8003ED04 | 105 | ParticleType16Start | described | function |  |
| 8003EEA8 | 103 | ParticleType16Update | described | function |  |
| 8003F044 | 85 | ParticleType29Start | described | function |  |
| 8003F198 | 309 | ParticleType13Start | described | function |  |
| 8003F66C | 336 | ParticleType14Start | described | function |  |
| 8003FBAC | 102 | - | - | function, unnamed |  |
| 8003FD44 | 89 | ParticleType30Start | described | function |  |
| 8003FEA8 | 144 | ParticleType20Start | described | function |  |
| 800400E8 | 95 | ParticleType18Start | described | function |  |
| 80040264 | 131 | ParticleType19Start | described | function |  |
| 80040470 | 88 | ParticleType17Start | described | function |  |
| 800405D0 | 70 | ParticleType32Start | described | function |  |
| 80040704 | 49 | ParticleType1Update | described | function |  |
| 800407C8 | 49 | ParticleType2Update | described | function |  |
| 8004088C | 49 | ParticleType15Update | described | function |  |
| 80040950 | 58 | ParticleType4Update | described | function |  |
| 80040A38 | 14 | ParticleType3Update | described | function |  |
| 80040A70 | 11 | ParticleType24Update | described | function |  |
| 80040A9C | 45 | ParticleType25Start | described | function |  |
| 80040B50 | 5 | ParticleType25Update | described | function |  |
| 80040B64 | 49 | ParticleType26Update | described | function |  |
| 80040C28 | 37 | ParticleType9Start | described | function |  |
| 80040CBC | 5 | ParticleType9Update | described | function |  |
| 80040CD0 | 33 | ParticleType10Update | described | function |  |
| 80040D54 | 49 | ParticleType27Update | described | function |  |
| 80040E18 | 27 | ParticleType28Update | described | function |  |
| 80040E84 | 28 | ParticleType29Update | described | function |  |
| 80040EF4 | 25 | ParticleType12Update | described | function |  |
| 80040F58 | 14 | ParticleType13Update | described | function |  |
| 80040F90 | 8 | ParticleType20Update | described | function |  |
| 80040FB0 | 29 | ParticleType17Update | described | function |  |
| 80041024 | 14 | ParticleType18Update | described | function |  |
| 8004105C | 14 | ParticleType19Update | described | function |  |
| 80041094 | 2 | ParticleType31Start | described | function |  |
| 8004109C | 2 | ParticleType31Update | described | function |  |
| 800410A4 | 34 | ParticleType21Start | described | function |  |
| 800411E0 | 11 | ParticleType32Update | described | function |  |

### Players, progress and profile helpers (0x80041200-0x80043A74): 15 entries

| address | instr | name | level | kind | batch 66 |
|---|---|---|---|---|---|
| 80041514 | 5 | - | - | fragment after PlayerBack (code after a return, jump-table case or data) |  |
| 80041528 | 110 | - | - | fragment after 0x80041514 (code after a return, jump-table case or data) |  |
| 800416E0 | 203 | - | - | function, unnamed | PadPortLabel (understood) |
| 80041A34 | 45 | - | - | fragment after CharacterFreeForTeam (code after a return, jump-table case or data) |  |
| 80041C14 | 145 | CharacterLevelsBuild | described | function | CharacterLevelsBuild (understood) |
| 80041E58 | 103 | PlayerLevelSingle | described | function | PlayerLevelSingle (understood) |
| 80042130 | 25 | E_80042130 | described | function | PadPortPlayerCount (understood) |
| 80042194 | 2 | - | - | tail / branch target (2-3 words) |  |
| 8004284C | 37 | - | - | fragment after ProgressClear (code after a return, jump-table case or data) |  |
| 800428E0 | 35 | - | - | fragment after 0x8004284C (code after a return, jump-table case or data) |  |
| 80042A00 | 21 | - | - | fragment after ProgressGet (code after a return, jump-table case or data) |  |
| 80042A54 | 14 | E_80042A54 | described | function |  |
| 80042A8C | 32 | - | - | fragment after E_80042A54 (code after a return, jump-table case or data) |  |
| 80042FF0 | 9 | - | - | function, unnamed |  |
| 80043014 | 51 | E_80043014 | described | function |  |

### Vibration and sound (0x80043A74-0x80046924): 12 entries

| address | instr | name | level | kind | batch 66 |
|---|---|---|---|---|---|
| 80044A18 | 39 | E_80044A18 | described | function |  |
| 800461E0 | 75 | E_800461E0 | described | function |  |
| 8004630C | 37 | SoundStopAll | described | function | SoundStopAll (understood) |
| 800463A0 | 42 | E_800463A0 | described | function |  |
| 80046448 | 44 | SoundVoiceSetPitchRaw | described | function | SoundVoiceSetPitchRaw (understood) |
| 800464F8 | 46 | E_800464F8 | described | function | SoundVoicesMuteExcept (described) |
| 800465B0 | 29 | E_800465B0 | described | function |  |
| 80046638 | 17 | E_80046638 | described | function |  |
| 8004667C | 21 | E_8004667C | described | function | SoundVoiceSetParam (described) |
| 800466D0 | 2 | - | - | tail / branch target (2-3 words) |  |
| 80046734 | 51 | SoundVoiceFindPlaying | described | function | SoundVoiceFindPlaying (understood) |
| 8004681C | 66 | FormatTime | described | function | FormatTime (understood) |

### CD movie / streams, boot, game loop, display (0x80046924-0x80049000): 20 entries

| address | instr | name | level | kind | batch 66 |
|---|---|---|---|---|---|
| 80046924 | 122 | - | - | function, unnamed |  |
| 80046B0C | 176 | - | - | function, unnamed |  |
| 80046DCC | 97 | E_80046DCC | described | function |  |
| 80046F50 | 127 | - | - | function, unnamed |  |
| 8004714C | 82 | E_8004714C | described | function |  |
| 80047294 | 18 | E_80047294 | described | function |  |
| 800472DC | 53 | main | named | function |  |
| 800479DC | 10 | E_800479DC | described | function |  |
| 80047A04 | 5 | - | - | fragment after E_800479DC (code after a return, jump-table case or data) |  |
| 80047A18 | 44 | E_80047A18 | described | function |  |
| 80047B2C | 68 | E_80047B2C | described | function |  |
| 800482C4 | 207 | - | - | function, unnamed |  |
| 80048600 | 72 | E_80048600 | described | function |  |
| 80048940 | 34 | E_80048940 | described | function |  |
| 800489C8 | 8 | - | - | fragment after E_80048940 (code after a return, jump-table case or data) |  |
| 800489E8 | 27 | E_800489E8 | described | function |  |
| 80048A54 | 8 | E_80048A54 | described | function |  |
| 80048A74 | 29 | - | - | fragment after E_80048A54 (code after a return, jump-table case or data) |  |
| 80048AE8 | 5 | E_80048AE8 | described | function |  |
| 80048AFC | 23 | - | - | fragment after E_80048AE8 (code after a return, jump-table case or data) |  |

## 2. Findings by area

### 2.1 Math, matrices, BSP helpers

* `0x8001A0A8` is a **4.12 square root**, not an inverse: with the table 0x80068BB0 it returns `sqrt(x * 4096)` (checked
  by replaying the code: 4096 -> 4096, 65536 -> 16384, 2^24 -> 262144). The only user divides `component << 12` by the result
  (`0x80019EE8..0x80019EEC`), a row normaliser. Row: renamed `FixSqrt` (it was `FixInvSqrt`).
* `0x80019E5C` (entry listed at 0x80019E54, which is data) copies a 3 x 3 s16 matrix, **normalises its 3 rows** (GTE `SQR`, `FixSqrt`
  and a divide, 0x80019E9C..0x80019FB0), then multiplies it with a built-in matrix through `MatrixMul2` or `MatrixMul3`.
  Nothing calls it and no pointer to it exists (dead code). `MatrixMul2` (0x8001A11C) leaves a x b in the **GTE light matrix**
  and reloads the default back colour; `MatrixMul3` (0x8001A248) writes it to `out`. Both stay `described`.
* `0x8001A9A0` has three entry points: `(out, m, vec*)` = `MatrixMul(out, m, diag(vec))` (this one is the listed start,
  callers `CameraMatrixSet`, `CircuitDrawVisible`, `MenuBackdropDraw`, fall effects), `0x8001A9E8` the same with one scalar,
  `0x8001AA24` stores `diag(a1)` into `a0`. Row `MatrixScaleByVec`.
* `BspSegmentCross` 0x8001AE7C `(p, b, c, d)`: 2-D intersection of the line p-b with the segment c-d in the words +0 and +4 of
  the vectors (cross products by `mult`), returns **t in 4.12 along c-d** (0x800 when parallel) and writes the crossing
  point (c + t (d - c), the third axis +8 interpolated with GTE `GPL`, 0x8001AF4C..0x8001AF9C) over `p`.
  Callers `BspWalk` and `RacerVsVolumes` (GAME.BIN). Understood.
* Related BSP code that nothing calls: the table lookup at 0x8001ADE0 (8 selectors {offset, offset} at 0x8001ADA0 pick two
  vertices of a polygon edge) and `0x8001AFA4` (per polygon of 56-byte records: edge vectors and the inverse of their cross
  product in 4.12, indices at +0x34 into the table whose pointer is at 0x800C10E0 inside the GAME.BIN area). Both are dead or
  reached from data; left unnamed.

### 2.2 Circuit loading and chunk handlers

Chain read in this batch (the first three are proved by the call arguments):

1. `CircuitLoad` 0x80028D90 queues the files (`MungLoadAsync` of the `.GT` into descriptor 0x8006512C, the racer files, 0x8006513C, 0x800761A4).
2. **`0x80028C70` `CircuitUnpack`** (called from `G_800A2FB8` once the load is over): `MngUnpack(0x8006512C -> record 0x80065108)`
   with handler table 0x800650AC, then one `MngUnpack` per racer file (descriptors 0x8006514C + 16 x i -> records 0x800651A0 + 36 x i,
   count = bits 8-11 of 0x80065A14), the attack file (0x8006513C -> 0x8006528C) and, in mode 3, 0x800761A4 -> 0x80065258;
   stores 0x80065288 = record + 24. `0x800290A8` is the same unpack with an explicit handler table (`CircuitUnpackWith`,
   used by `ObjectModulesLoad` and `PreraceSceneWalkIn`).
3. **`0x8003C570` `MngUnpack(queue, record)`**: walks the **data chunk chain** of a loaded MUNG block (`{i32 type, u32 count, u32 length}`,
   formats/mung.md). Type -1 ends. Type -2 holds 28-byte texture records whose page / CLUT bits are moved by `dx * 32`, `dy * 32`
   (queue bytes +0 / +1, i.e. where the file's textures landed in VRAM). Other types smaller than the table size are dispatched
   through the pointer table at `record + 8` with `jalr(payload, count, chunk header)`; the handler **returns the address after the chunk**.
   Callers: the race load, PRERACE, RESULTS, MEMOIRS, SCRIPT and the menus.
4. **Chunk handler table 0x800650AC** (index = chunk type): 0 `TrackLoadBlocks`, 1 `0x80023FA0` (row `ObjectRecordsSet`: pointer 0x80064F64,
   count 0x80064F68, `MessageChannelsInit`), 2 `0x80029700` (lighting entries, below), 4 `FloorDirPatternsSet`, 5 `CameraZonesSet`, 6 `PickupsSet`,
   9 `RacingLineSet`, 10 `SheetsSet`, 11 `MarkersSet`, 12 `ModelBankLoad`, 13 `0x80029130` (one NUL terminated string, upper-cased in
   place, pointer 0x800761B4), 14 `MaterialsSet`, 15 `ChunkBlobsRegister`, 18 `RaceTuningLoad`, 19 `ChunkPathsRegister`, 20 `FloorTriggerPatternsSet`,
   21 `FloorMaterialPatternsSet`; 3, 7, 8, 16, 17, 22 have no handler (their chunks are skipped); the word at index 23 is 0x17 (table size).
5. Chunk 2 (`0x80029700`) walks records of 24 bytes (colour bytes +4..+6 packed into the table 0x8006535C: count byte, then 3 bytes per
   entry) and the lights are chosen by index with `0x800298E0` (`BackColorSetIndexed`, called by `NodeDraw` 0x80026A7C): this is the per-circuit
   ambient colour list. Left `described` (which block uses which index is unknown).
6. **`0x80028EF8` `CircuitUnload`** (end of the race teardown in `RaceDraw` 0x800A4424): clears the circuit globals and every table
   (0x80027D50, 0x80024630, 0x8002986C, the Clear functions, `ObjectsClear`, `0x80028380`, `RaceTuningDefault`), `MngUnload` of the circuit,
   the racer files (12 x 36-byte records at 0x800651A0 while bits 8-11 > 0), the attack file and the mode 3 file, flag 0x80065134 = 0.
   `0x80028380` clears the chunk 15 table (8 x 0x8007611C, count 0x8007613C) and the chunk 19 table (4 x 0x80076108, count 0x80076118).
7. Block lists: `TrackLoadBlocks` leaves the blocks on the list 0x80065050; `0x80027FB4` (called at its end) resets block field +0xC4
   from 1 to 0 and moves every block with +0xC4 != 0 to the second list 0x80065058; `0x80027EEC` / `0x80027F50` move the blocks whose +0xC4
   equals a0 from one list to the other (no caller found). `0x80027D6C` finds the circuit block under a point (blocks at 0x80065050, local
   position through `MatrixApply` of the block matrix +0x3C, grid test against +0xB0 x +0xB4 by +0xB2 x +0xB6, highest block below a3). What +0xC4 means
   (resident / visible?) is open.
8. Path helpers (path state `{+0 position in 12-bit steps, +4 direction, +8 last key, +12 path}` of `PathStateInit`):
   `0x8002848C` / `0x80028508` give the yaw (and pitch) of the path tangent and return the key tag (`PathYawGet`, `PathYawPitchGet`; users in GAME.BIN 0x80094234..).

### 2.3 Pad input layer (0x8002CE0C-0x8002E988, 0x8003AC74)

Tables (all in EXE data, 8 pads = 2 ports x 4 multitap slots):

| Address | Content |
|---|---|
| 0x80076498 | raw pad buffers, **34 bytes per port** (status, id, 4 x 8 for a multitap): id 0x41 digital, 0x73 analog, 0x80 multitap |
| 0x80076548 | u16 x 8 buttons held (1 = pressed), 0x80076568 = not held last frame (edges = held & this) |
| 0x80076588 | 4 stick bytes per pad (left X, Y at +0, +1; right X, Y at +2, +3), dead zone +-47, written by `PadStickDecode` |
| 0x800765B8 | u16 x 8 stick directions of the previous frame (edge filter of `PadStickDirections`) |
| 0x800764E8 | 4 bytes per port: u16 +0 = port has a registered player, u16 +2 = type (0 digital, 1 analog, 2 other) |
| 0x80076488 / 0x800764DC | player -> port byte list and its count |
| 0x80076518 | action map pointer per player (maps at 0x800683A8 / 0x800683F8 / 0x80068448 in the race, 0x80068358 in INTRO) |
| 0x80076540 | connected-pad bit mask (ids 0x41 / 0x73) |
| 0x800763C8 / 0x80076308 | current and previous action table (21 bytes per player, `PadAction`) |

* `PadsUpdate` 0x8002DC14 (called every frame by `GameLoop` 0x80047558 and by FRONTEND / TRACKSEL on screen changes): copies the action table to the previous
  frame, reads the 8 buffers, fills buttons / edges / type / connected mask, runs `PadStickDecode` (0x8002D7F8) for analog pads and, for every human
  player, `PadAnalogToActions` (0x8002DA00: sticks into action numbers) and `PadButtonsToActions` (0x8002D1D8: digital buttons). `PadsScan` 0x8002DB1C is
  the boot version without actions.
* `PadMapsReset` / `PadMapAdd` build the player list (map = control scheme layout); `PadMapsForRace` 0x8003AC74 does it for the human racers (scheme in
  racer +0x3C: 1, 2 or default map). `PadButtonsGet` / `PlayerButtonsGet` give the buttons of a port or a player with an edge mask, `PadStickDirections`
  the stick as d-pad bits, `PadPortType`, `PadPortInUse`, `PadIsConnected`, `PadPlayerOfPort`, `PadPortPlayerCount`, `PadMultitapPresent` are the
  small tests.
* Port labels: `PadPortLabel` 0x800416E0 / `PadPortLabelByPort` 0x8002F860 build the text "1-A" .. "2-D" ("---" or "XXX" when absent; strings at 0x80063BC0 and 0x80063F10); the
  first adds "L" / "R" for the control scheme. These are the labels shown in CHARSEL and TRACKSEL.
* Left `described`: `PadActionsAll` 0x8002E7E0, `PlayerButtonsMapped` 0x8002E0A4 (remaps buttons through the scheme tables 0x800657F8 / 0x80065804 / 0x80065810),
  the byte flag 0x800765CA (`PadSlotFlagSet/Get`) and the byte table 0x800657EC (`PadPortSlotByte`, State 23 only).

### 2.4 CD and MUNG loader layer (0x8002AA90-0x8002C560)

Record 0x80065660 (CD task): +0 sectors done, +4 total, +8 state (3 = idle), +0x10 type, +0x14 / +0x18 buffer, +0x20 start sector, +0x34 stamp (0x80065694).

* `CdCommandStart` 0x8002AA90 `(mode, loc, cmd, callback)`: Setmode (14) with retry, Setloc, then the read command (27 ReadS), saves mode / command at 0x800656C8 / C. Callers: `MungStreamBegin`,
  the XA start 0x8002ACC8, `CdStallRetry`, `CdPositionCheck`.
* `CdStallRetry` 0x8002AF70, called every frame by `GameLoop` 0x80047734: after 2000 ticks without progress it restarts the read at the current sector. `CdWaitIdle` 0x8002C0B4 loops it (with
  `DrawSync` / `VSync`) until the state is 3; used by `OverlayAdvance` and before the movies.
* `CdFileSectorHandler` 0x8002B4E4 is the sector handler of task types 1, 2, 4 (the entry the sound.md open question 4 left unread): one `CdGetSector` of 512 words per
  sector into 0x80065678, first sector reads the header and grows the buffer with `HeapRealloc`, counts against the total, then marks the task done (0x80065698 = 1) and starts the next
  task with `MungTaskStart`. `CdTask4Start` 0x8002ADB0 and `CdQueueRawFile` 0x8002C408 (24-byte task {position, size} on queue 0x800656C0, type 4, returns the size in sectors) are
  used by INTRO 0x80085048 and SCRIPT 0x80087940, so **type 4 is the movie stream (?)**, not only the `.TT` files.
* `LoadWeightsSet` 0x8002C4DC / `LoadProgress` 0x8002A9A8: the PRERACE loading bar. Weights (sum 4096 +- count) are stored in 0x800656B4 {pointer, count, +6 started, +8 sectors total, +10 done};
  `LoadProgress` returns 0..4096 (sum of finished weights + the share of the current load); caller `PreraceLoadingBar`.
* Boot: `CdPauseBoot` 0x8002BEF4 (command 9), `CdStreamStop` 0x8002BDAC (Setmode 128, state idle) before / after INTRO and SCRIPT streams.
* Open: `0x8002C13C` stores a0 in 0x8006566C, `0x8002C3BC` (jump table 0x8006363C, 6 cases) sets 0x8006568C to 104 or 232 (XA volume or rate?), both called only by
  `0x8002BE5C` (XA / stream start called by `0x8004714C`).

### 2.5 Objects, effects, start grid

* Object pool list (head 0x80064F5C, tail 0x80064F60): `ObjectLinkNew` 0x80024014 (allocates, links, initialises +8 kind, +0xC = -1, +0x24 instance, +0x40 = -1), `ObjectFindByKind`
  0x800242D8, `ObjectDestroyDefault` 0x8002432C (instance removed, then freed). `0x80023FA0` is the chunk 1 handler.
* Effect objects: `EffectsEnd` 0x80030E58 `(id or 255, owner or 0)` and `EffectsEndOfOwner` 0x80030E34 end every effect object of a racer (walk callback 0x80031330; mode word 0x80076614);
  find-first twin `RacerEffectFind`.
* Start grid: `ZoneFormationPoint` 0x8002A0F8 and `RacerPlaceAtPoint` 0x8002A2C8 (documented in racer-physics.md batch 63), `StartJitterRoll` 0x8002A5A8 (8 random x / z offsets of -8..7 at
  0x800761F0, added to the grid; rolled once in `PreraceInit`), `PickupsSpawn` 0x80029AC8 (race start item spawner, AI hints of types 3 / 4).
* `0x80023998` (sway: two sine phases advanced per frame, offsets added to a position and to small tilt angles) has no caller: described only.

### 2.6 Collision primitives and push zones (EXE part)

* `ShapePushOut` 0x80032A10 (switch on shape byte 0..11 through 0x80063CAC; sphere vs shape, push vector in `out`) is **not** read case by case; only the callers were mapped:
  `ShapePushAdd` 0x800332AC adds a touching push to an accumulator, `ZonePushVisit` 0x8003282C (walk callback of the circuit push zones, flags 0x100 strongest only, 0x2000 needs racer
  bit 20) and `ZonePushApply` 0x80033390 (applies the zone to racer +0x108..+0x110, stored in x32 units) complete `RacerZonePushes` 0x80033320 (racer-physics.md 133).
* `0x800305C0` is a sphere-vs-segment test (end points, then the foot of the perpendicular, nearest point returned) that nothing calls.
* `BspWalk`, `ContactNormal`, `SegmentVsBox` are GAME.BIN functions, outside this sweep.

### 2.7 Sound voices and time text

* Voice record: 24 x 28 bytes at 0x80078EF8: +0 u16 parameter (volume), +2 id (255 = free), +0x10 sample key (bank base + entry word), +0x14 u16 base pitch, +0x16 s8 pitch step, +0x17 flags
  (0x80 muted, 0x20, 0x10), +0x18 owner. `SoundVoiceSetPitchRaw` 0x80046448 (step -24..24 through the halfword ratio table 0x800687D0), `SoundVoiceFindPlaying` 0x80046734 (-1 / -2 / 0 / 1 as in the row),
  `SoundStopAll` 0x8004630C. `0x800464F8` (silence every voice not in a list; `PauseMenuBuild`) and `0x8004667C` (set the parameter) stay `described`.
* `FormatTime` 0x8004681C: "MM:SS.cc" (`%02d:%02d.%02d`), `0x7FFFFFFF` gives `--:--.--`.

### 2.8 Progress / profile helpers

* `CharacterLevelsBuild` 0x80041C14 and `PlayerLevelSingle` 0x80041E58 are documented in charsel.md 188-195 and promoted; `RaceSetup` 0x8002F180 is documented in tournament.md section 3 (table with proofs) and promoted.
* Most unnamed starts of 0x800416E0-0x80043014 are fragments of `PlayerBack`, `PlayerCircuitOpen` and `CircuitOpen`; the real unnamed ones are `PadPortLabel` (0x800416E0) and `PadPortPlayerCount` (0x80042130).

### 2.9 Not read in this batch

Drawing (`SheetDrawCells`, `SheetDrawSimple`, 1000 instructions), `0x8002054C` (light update helper of `NodeLightsUpdate`), camera / racer glue (`0x80030128` blast wave, `0x800308B8`,
`0x80039AA8`, `0x80039D48`, `0x8003A0A0`, `0x8003A3E4`: four recursive routines with a 5-case jump table each, called from `0x800308B8` and `ParticleUpdate`, role unread), the 30 particle start / update hooks, `RacerPaletteTint` family
(`0x80036A48` reads the racer palettes from VRAM, `0x800372B8` rewrites them in modes 0-6), the menu backdrop pieces (`0x8003AE70-0x8003B72C`, `0x8003B490`), the movie / stream
code (`0x80046924`, `0x80046B0C`, `0x80046F50`), `0x800482C4` (display area set-up used by PRERACE), `0x8003C138` (five `BiosRand` calls and a jump table, caller FRONTEND `ProfilesReset`, role unread), and the whole model / node / animation area.

## 3. Open questions

1. Who calls (if anyone) the dead BSP / matrix code: `0x80019E5C`, `0x8001AFA4`, `0x800305C0`, `0x80027D6C`, `0x80027EEC`, `0x80027F50`, `0x80023998`? A scan of calls, `lui` / `ori` pairs and data words found no reference.
2. Meaning of circuit block field +0xC4 and of the second block list 0x80065058.
3. Task type 4 of the CD queue = movie stream (INTRO / SCRIPT) or raw file read? (`CdQueueRawFile`).
4. `0x8002C13C` / `0x8002C3BC`: what 0x8006566C and 0x8006568C (104 / 232) control.
5. `ShapePushOut` cases 0-11 and which zone kinds use them (circuit-objects.md 115 documents kind 8 only).
6. Chunk 13 string (0x800761B4): which text, who reads it. Chunk 2 lighting table: which blocks use which colour index.
7. Pad byte flag 0x800765CA and byte table 0x800657EC; the contents of the action maps at 0x800683A8 / 0x800683F8 / 0x80068448 / 0x80068498 / 0x800684E8 / 0x80068538.
8. `PadMapsForMenu` 0x8003AD3C: which screens call it (no caller was read).
