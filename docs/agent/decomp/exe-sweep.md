# EXE sweep (batch 66): what is left below 0x80049000

Goal: list every EXE function start below 0x80049000 whose level is not `understood`, then read as
many as possible area by area. Tools: `funcs.py status`, `describe.py one`, a disassembler that
annotates `lui` constants and call names (scratch tool, not in the repo). Rows (applied to
`symbols.toml`): 79 rows, 58 `understood` and 21 `described`.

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
| 80021370 | 14 | Sprite3DTriangle | described | function |  |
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

## Batch 68

Second pass over the EXE starts below 0x80049000 that were not `understood` after batch 66. The list was regenerated with
`g.starts`, `g.syms` and `real_starts` (336 entries: 225 named, 32 unnamed real starts, 26 tails of 2-3 words, 51 fragments or
data, 2 body halves). 142 rows are proposed (applied to `symbols.toml` after review): 117 `understood`, 25 `described`; every
address was checked with `g.starts`. Rules kept: no jump-table case, no fragment, no body half is named; entries with two
instructions before the frame are named at the entry (`0x80038960` `RacersDestroy`, body `0x80038968`; `0x8003977C`
`RacerEffectsDraw`, body `0x80039784`; `0x80023990`, body `0x80023998`). Register values of the 60 particle hooks were
checked with a straight-line register simulator over each body (constants of `TweenStart16` / `ColorTweenStart` calls).

### 68.1 The four "recursive routines" are the tween updates (batch 66 open item)

`0x80039AA8`, `0x80039D48`, `0x8003A0A0`, `0x8003A3E4` are `TweenUpdate16`, `Vec16TweenUpdate`, `ColorTweenUpdate`,
`Tween32Update`: `(tween, now ms)`; they recurse once when a repeat or ping-pong finishes a period while time is still
left. Common layout of the words that matter:

| Tween | from / current / to | counter | mode (end behaviour) | curve |
|---|---|---|---|---|
| s16 (`0x8003A784` set, `0x8003A7C0` start) | +8 / +0xA / +0xC | byte +0xE | low nibble of byte +0xF (word +0xC bits 24-27) | high nibble of +0xF (bits 28-31) |
| vec16 | +8..+0xC / +0xE..+0x12 / +0x14..+0x18 | byte +0x1A | low nibble of +0x1B | high nibble of +0x1B |
| colour (rgb bytes) | **current +8..+0xA**, from +0xC..+0xE, to +0x10..+0x12 | byte +0xB | byte +0xF | byte +0x13 |
| s32 | **current +8**, from +0xC, to +0x10 | byte +0x14 | bits 8-11 of word +0x14 | bits 12-15 |

Everywhere +0 is the start time (ms clock) and +4 the duration; duration 0 = idle (every update starts with `blez`). t = (now -
start) << 12 / duration (`div`), eased, then current = from + FixMul(to - from, e) (the colour and s32 versions keep 12 more bits:
`(from << 12 + (to - from) * e) >> 12`). Proofs: s16 0x80039BE4-0x80039D2C; colour 0x8003A238-0x8003A3C8; s32 0x8003A51C-0x8003A66C.

* **Mode** (end of the period, 0x80039AF0-0x80039BD4): 0 one shot (current := to, start := duration := 0), 1 repeat, 2 ping-pong (from and to
  swapped, 0x80039B94-0x80039BB4), 3 repeat n times, 4 ping-pong n times (n in the counter byte, decremented per period; at 0 modes 3 and 4
  stop on `to`), 5 never ends (the interpolation just keeps extrapolating, used by ramps). `TweenStart16` / `ColorTweenStart` /
  `Tween32Start` take (mode, curve, count) as their three stack arguments (0x8003AB98-0x8003AC54; mode 5 stores curve 0 and count 0).
* **Curves** (jump table 0x80063E64, 0x80063E7C, 0x80063E94, 0x80063EAC, same 5 entries): 0 linear, 1 quadratic in-out (2t^2 below 0.5,
  4t - 2t^2 - 1 above), 2 quadratic out (1 - (1-t)^2), 3 circular out (sqrt(1 - (1-t)^2)), 4 quadratic in (t^2), 5 circular in (1 - sqrt(1 - t^2)).
  `0x8003A684` is the same set as a function (`EaseCurve(t, curve)`, caller `ParticleClusterMorph`); `0x8003A890` `TweenStop`.
* Correction: the symbol notes of `ColorTweenSet` and `Tween32Set` put "from" at +8 and "current" at +0xC; the update code reads from at
  +0xC and writes the current value at +8 (colour: current +8..+0xA, from +0xC..+0xE; s32: current +8, from +0xC).
* Callers: `EffectUpdate` (6 s16 + 4 colour), `ParticleUpdate` (2 vec16, 1 s16, 1 colour, 1 s32), GAME.BIN `0x800A95C8` (colour),
  `State1Enter`, `State4to6Update`, `RaceGoUpdate` (s32).

### 68.2 Effect objects (descriptor 0x80068088)

The type descriptor of the effect objects of `EffectSpawn` 0x80030C9C has: +0 `EffectStart` 0x80031188, +4 `EffectCallSlot4` (end), +8
`EffectUpdate` 0x800308B8, +0xC `EffectCallSlot12` (draw). Body = object + 0x20: +0 model set, +4 life ms (0x7FFFFFFF endless), +8 last
update time, +0xC owner racer, +0xF8 id byte, bits 14-15 of the word +0xF8 = active (set to 0x4000 by `EffectStart`; slots 4 and 12 skip
the object when both are 0), +0xFA flags: bits 4-6 follow anchor, bits 7-8 orientation mode. Six s16 tweens at object +0xB8, +0xC8,
+0xD8, +0xE8, +0xF8, +0x108 and four colour tweens at object +0x68, +0x7C, +0x90, +0xA4.

* `EffectUpdate`: life -= elapsed; the ten tweens are updated; orientation matrix (body +0x28) rebuilt from the owner heading (0x80: axes
  (sin yaw, cos yaw, 0) x up (0, 0, -4096), up = **-z**), fixed axes (0x100) or the owner's own vector (0x180); `EffectFollowOwner`
  0x8002FF54 when bits 4-6 are set (anchor: 0x20 current position +0x19C, 0x30 previous +0x190, 0x40 / 0x50 part node 1 / 2 through
  `RacerPartPositionGet` when racer +0x31C bit 2 is set, else the x32 position); at life <= 0 `ObjectEnd` and bit 24 cleared; otherwise the
  per-effect update callback of the set (table at set +8, index = id) is called with `(owner, effect)`.
* `0x80030EA0` and `0x80030FC4` are the dead stand-alone versions of the orientation code; `0x80031330` is the walk callback shared by
  `EffectsEnd` / `RacerEffectFind`; `0x80030128` is the range test `(effect, racer, angleMin, angleMax)` of the attack effects (sphere, or
  box in the effect frame, plus a bearing window; needs racer +0x31C bit 20).

### 68.3 Racer helpers, palettes and the distance table

* The racer character table is `0x80076664` + 616 x racer byte +0x334. Its words +0x234 (pointer to 28-byte entries), +0x238 (u16 first
  CLUT x / y base, bits 16-19 = number of palettes, bits 20+ = skip mask), +0x23C (index list), +0x240 + 4 i (saved palette buffers).
  `0x80036A48` `RacerPalettesRestore` uploads the saved 16-colour palettes with `LoadImage` (0x8004DE84 = rect + data; 0x8004DEE4 is the
  `StoreImage`); `0x8003922C` is the same for the racer's own CLUT row; `0x800372B8` `RacerPaletteTintOps(racer, rgb[3], op[3])` reads the
  saved palette, applies per channel one of 7 operations (add, subtract, saturating add to 31, saturating subtract to 1, shift left,
  shift right, set; jump table 0x80063D84) and uploads it: this is the engine behind `RacerPaletteTint` 0x80036BE8 (still `described`).
* `RacerDistancesUpdate` 0x80038B38 (per racer) and `RacerDistancesAll` 0x800363EC (all racers) fill racer +0x338 + 4 j with the distance of
  the previous positions (+0x190) for every non-null other racer: the store sits in the delay slot of the compare, so only the returned
  smallest distance is conditional (`RacerDistancesAll` keeps no best and returns 0). Read from the C rewrite, batch 10.
* `0x80038C64` `RacerScreenPositionUpdate`: GTE RTPS of the racer position, screen x / y to +0x328 / +0x32A, and **+0x31C bit 2 = on screen**
  (set when 0 < x < width and 0 < y < height). `racer-struct.md` calls this bit "racer-vs-racer checks on": the only writer found is this one
  (0x80038CD8-0x80038D2C), the readers (`EffectFollowOwner`, the speed trail at 0x80092124) use it as an on-screen test.
* `RacersDestroy` 0x80038960, `RacerFilesUnload` 0x80038778, `RacerSetRotation`, `RacerMoveRel`, `RacerPartPositionGet`, `RacerSpinClear / Set`,
  `RacerHeadingToNode`, `PadDigitalSteerGet`, `RacerStickHeadingBuild` (already documented in racer-physics.md as `E_800366BC`).
* `0x8003FBAC` `BlastWaveParticleHit`: called by the update hook of particle type 16 (the blast wave ring); every racer that is not the owner
  (particle +0x70), targetable (+0x31C bit 20, state mask 0x440 = 0x40), within 4096 (+0x338) and within the ring (squared distance <=
  size^2 x 2 and <= 0x1000000, ring size >= 12) gets GAME.BIN `0x800A7FB4(racer, flags >> 22 & 0xF)`.
* Not read: `0x8003689C` (a gauge adjusted per frame while the stick heading is within +-226 of the racer heading, called by `State4to6Enter`),
  `0x80037774` / `0x80037680` (fork choice of the racing-node path: distances to the two next nodes weighted through an exponential table,
  random for AI racers), `0x80038064` (pool of 12 spark records at 0x80078574 updated by `RaceUpdate` and PRERACE; the drawing side was
  not found), `0x80036BE8`.

### 68.4 CD layer, path cache, boot (answers to open questions 3 and 4)

* **Type 4 of the CD queue is the movie (STR) stream.** `CdQueueRawFile` 0x8002C408 has two callers, INTRO 0x80085048 and SCRIPT 0x80087940,
  and both call `StrSetFrameRange` / `ScriptStrSetFrameRange` immediately before (0x8008503C, 0x80087934); the end of the stream is
  `CdStreamStop` (INTRO / SCRIPT `...StrStop`). The data is read raw (no MUNG header). Task start `CdTask4Start` 0x8002ADB0 stays `described`
  (it ends with 0x80050688(448), not decoded).
* **`0x8002C3BC` is `CdModeSet(n)`** and **`0x8006568C` is the CD mode byte** sent by `CdCommandStart` as Setmode: even n -> 104 (0x68), odd n -> 232
  (0xE8 = 0x68 | 0x80, double speed); `0x8002C3F4` is a jump-table case, not a function. `CdBoot` calls it with 1 (double speed).
  `0x8002C13C` stores its argument (-1 from `CdBoot`) at 0x8006566C = field +12 of the CD task record 0x80065660: no instruction loads that absolute
  address, so only record-relative reads could use it (open).
* **File lookup by path** (`0x80046924`, `0x80046B0C`, `0x80046DCC`, `0x80046F50`): a cache of the ISO 9660 directory tree. `CdPathCacheBuild`
  (only caller `CdBoot`, path `\MANIACS`, 1 level) allocates 4004 bytes (500 entries of 8 bytes + header) in 0x8006883C and calls
  `CdDirectoryScan`, which reads the directory (extent +2, size +10, flags +25 bit 1 = directory, name length +32, name +33), builds the full
  path in 0x80068844 and adds each file with `CdPathCacheAdd` (key = two hash bytes of the path: xor and weighted sum with the table 0x80068848).
  `CdPathCacheFind(out, path)` returns {extent, size}; callers `MungLoadAsync`, `XaPlay`, `CdQueueRawFile`.
* **Boot**: `main` -> `EngineBoot` 0x8004714C (library init, `MemCardInit`, VSync callback `VSyncPadScan` 0x80047294, `CdBoot`, GTE projection
  (width / 2, height / 2, 512), `ClockStart(1)`, `SoundInit`, then `\MANIACS\CODIES.TIM;1` through `MungLoadAsync`).
* `CdFileSectorHandler`, `CdPositionCheck`, `CdStreamStop`, `CdPauseBoot`, `XaStart` (0x8002ACC8: command 13 Setfilter, Setloc, ReadS), `XaSectorHandler`
  are promoted with the addresses in their rows.

### 68.5 Pad layer (answers to open questions 7 and 8)

* **Byte 0x800765CA is a per-pad multitap flag**: `PadMultitapFlagSet(pad, 1)` is called by `PlayerJoin` 0x8004120C right after
  `PadMultitapPresent` says the joining pad sits on a multitap (`PadSlotFlagSet` renamed); read by `PauseScreenDraw` and
  `PreraceControllerPrompt`; cleared at boot by `PadsInit` 0x8002E3B8.
* The byte table 0x800657EC (16 bytes, all 0 in the image except entry 12 = 128 and entry 14 = 32) is read through `PadPortSlotByte` by
  `State23Enter`, which stores the byte in 0x800C1338; no writer was found: left `described`.
* `PlayerButtonsMapped` 0x8002E0A4 is the split-controller remap: for a player record with +0x3C = 1 or 2 (`PlayerJoin(pad, 1)`, "SPLIT
  CONTROLLER" in CHARSEL) the buttons of one half of the pad are mapped through the tables 0x80065804 / 0x80065810 -> 0x800657F8 and the left
  (scheme 1) or right (scheme 2) stick bytes of 0x80076588 beyond +-93 add the d-pad bits. `PadActionsAll` returned button words, renamed
  `PlayersButtonsAny`; `PadButtonsAllPorts` 0x8002D0DC is its all-pads (pad 9) helper.
* **`PadMapsForMenu` 0x8003AD3C is called by `PauseMenuClose` (GAME.BIN 0x8009D63C / 0x8009D644)** when the byte 0x80068B1C is not 0, else
  `PadMapsForRace`; the maps 0x800684E8 / 0x80068538 / 0x80068498 are the pause-menu action maps. `0x8003AE04` (INTRO map 0x80068358),
  `0x8003AE28` / `0x8003AE48` (no map) and `0x8003AE68` (empty) are the trivial siblings.

### 68.6 Menu backdrop, transition, drawing helpers

* Menu backdrop (`MenuBackdropDraw` 0x8003B7E0, 20 sprites of 60 bytes at 0x80078900: +0 x, +4 y in 16.16, +8 / +0xC velocity, +0x10 / +0x14 home
  point, +0x18 / +0x1C second velocity, +0x26 kind (index mod 11), +0x28 timer, +0x2A heading, +0x30 state, +0x34 next state): `MenuBackdropInit`
  0x8003C138 seeds it (caller FRONTEND `ProfilesReset`); `BackdropSpriteWrap` (re-enter on the opposite side), `BackdropSpriteSeek` (pull to
  the home point, limits 0x800788F0 / 4), `BackdropSpriteDrift`, `BackdropCornersDraw` (four 63 x 67 corner sprites) are understood; the
  five kind updaters (`0x8003B0E8`, `0x8003B1CC`, `0x8003B2AC`, `0x8003B390`, `0x8003B490`) stay `described`.
* Screen transition (letterbox bars): `TransitionStart` 0x80033FF0 `(kind, result, seconds, colour*)`, `TransitionDraw` 0x80033DF4,
  `TransitionBarsDraw` 0x80033D1C (two `RectFill` bars sized by FixMul with the progress), `TransitionActive` 0x8003419C (the phase byte
  0x800681B4 is not 0) and `TransitionResult` 0x800341AC (word 0x800681B0): used by CHARSEL, FRONTEND, TOURNSEL, RESULTS and the race.
* `0x8002CAB4` `PanelFrameDraw(rect, sheet)` (window frame: 4 corner sprites, 4 stretched edges, outline); `MenuRowHighlightDraw` promoted.
* Light helpers: `IntSqrtLzcr` 0x800209B4 (integer square root with LZCR and the table 0x80068BB0, the same table as `FixSqrt`), `LightRowsSet`
  0x8002054C (normalises the three rows of a light matrix, then sets the GTE light matrix), `LightMatrixMul`, `LightMatrixMulKeep`.
* `0x800482C4` `OtViewportSet(slot, area, offset)` builds a clipped draw area (two primitives linked into an order table slot), used by the
  PRERACE scene passes: `described`.

### 68.7 Particle hooks

All 30 start hooks and the update hooks of `particles.md` section 4.1 were re-read (hook tables 0x80068608 / 0x8006868C) and promoted; the
values of that table were confirmed except: type 8 sets the fourth colour byte 131 (not 129), type 16's colour is (0, 10, ?) and the
update of types 12 / 30 damps the three velocity components (x 3276 / 4096) before subtracting 81 from the vertical one. Types 31 are
two empty hooks. Update hooks of types 1, 2, 4, 15 use the stage field (flags bits 6-9): stage 0 starts a short colour fade to black once
the first colour tween is idle, stage 1 ends the particle when it is idle.

### 68.8 Still open

1. `ShapePushOut` types 5-8, 10 and 11 (falloff shapes with inner / outer radius) were not decoded case by case; types 0, 2 and 9 and the "no push"
   types 1, 3, 4 are noted in the row.
2. `SheetDrawCells` / `SheetDrawSimple` (1000 instructions), the model / node / animation area, `RacerPaletteTint` 0x80036BE8, `0x80037774` fork
   choice, `0x80038064` spark pool, `0x8003689C` gauge, the text and results helpers 0x800461E0..0x80046638 and 0x80047A18..0x80048AE8 were not read.
3. What writes the byte table 0x800657EC; whether any code reads the CD task field +12 (0x8006566C).
4. The meaning of racer +0x31C bit 2 (on-screen flag per `RacerScreenPositionUpdate`, "racer-vs-racer checks" per racer-struct.md): readers
   `0x80035xxx` collision code were not rechecked.


## Batch 70

Third pass over the EXE starts below 0x80049000 that are not `understood`. The list was regenerated with `g.starts`, `g.syms`,
`real_starts` and a check for entries with a few instructions before the frame: **217 starts** (122 named `described`, 3 `named`,
9 unnamed real starts, 6 body halves found by the tool, 77 fragments or data). Reading them showed that 95 of the 217 are not
functions: the 77 fragments / data, 8 body halves (`0x80023998` `SwayApplyBody`, `0x80028798`, `0x8002A4B8`, `0x800361FC`, `0x80038968`, `0x80039784`,
and two the tool does not pair: `0x80046638` is the body of `MusicVolumeSet` 0x80046624, 5 words before its frame, and `0x800298A0` is the body of the
entry `0x80029890`, 4 words before its frame), 5 jump-table cases (`0x8002CCA0`, `0x8002CCAC`, `0x8002CCB8`, `0x8002CCC4` are the cases
of `UiColourGet`, table 0x80063674; `0x8002C3F4` from batch 68) and 5 fragments with a name (`0x8001B1B0`, `0x800334C8` use registers
nobody sets, `0x80048A54`, `0x80048AE8` are the tails of the compiler division-by-zero trap, `0x80042FF0` is a branch target). The **real
total is therefore 122 functions**; this batch proposes **67 rows** (applied to `symbols.toml` after review): 58 `understood`, 9 `described`,
every pc checked with `g.starts`. 55 real functions are left (list in 70.5). Existing placeholder names `E_xxxxxxxx` are replaced by real
names when the role is proven; one existing name is wrong (`ResultsInit` 0x800211B4 is the update word of a state row).

### 70.1 Racer +0x31C bit 2 is the "on screen" flag (answer to open question 4 of batch 68)

* **Writers** (every `lw` / `sw` of +796 in the EXE and all overlays was scanned, plus every constant `-5` / 0xFFFB mask): only
  `RacerScreenPositionUpdate` 0x80038C64 clears (0x80038CD4-0x80038CE8, `and` with -5) and sets (0x80038D28-0x80038D2C, `ori 4`) it; the only other
  way to change it is the 12-byte zeroing of `RacerFlagsClear` 0x80038750 (called by `RacerCreateFromDescriptor` and `RacerPlaceOnTrack`).
* The projection is run for **every racer** (count = state +4 bits 9-12, not the human count) by `FrameModelsUpdate(1)` 0x800271F0
  (call at 0x80027248; callers RaceFrameUpdate, PRERACE scenes) and by `RacersScreenPositionsUpdate` 0x80027374 (call at 0x800273CC, caller
  `RaceViewCamera` 0x80096F40 / 0x80096FD0). The bit is true when the racer centre is inside the screen rectangle (words 0x80079258 / 0x8007925A).
* **It is not a human flag** (a human has +0x31C bit 0 clear, bit 0 set = AI) **and not a collision switch.** Readers use it as a
  "visible, so spend effort on it" gate:

| Reader | Address | Use |
|---|---|---|
| `EffectFollowOwner` anchors 0x40 / 0x50 | 0x80030008, 0x80030054 | on screen: `RacerPartPositionGet(part 1 / 2)`, else the plain position +0x19C |
| `AiHintsUpdate` | 0x80033B98 (needs bit 0 AI, a non-zero hint pointer in 0x80076630, then bit 2) | AI hints only run for an AI racer that is on screen |
| `RacerRingSpritesDraw` | 0x80038364 | PYRA sparks only when on screen |
| `RacerNearbyRacers` | 0x8008E5F4 (the AI) and 0x8008E648 (each other racer) | the AI hop / reaction checks only look at racers that are on screen too |
| `AiCatchUpFactor` | 0x8008E908 | an on-screen AI farther than half a lap from racer 0 gets factor 4096 (no catch-up) |
| `RacersCollidePairs` | 0x8008D018 | the hit effect `0x800AB9A4` only for an on-screen racer (collisions.md cites 0x8008D160) |
| `HudTargetMarkers` | 0x800B67FC, 0x800B6BA8 | corner brackets only for an on-screen target |
| effect starts and draws | `RacerTrailEmitterAttach` 0x80092150, `FallEffectStart` 0x80093B84, `Effect36Draw` 0x800954C0-0x80095880 (7 tests), `DustEffectStart` 0x800A5990, `StunEffectStart` 0x800A70C0, `StunEffectUpdate` 0x800A7270, `FallEffect13Start` 0x800A85C8, `ShrinkEffectDraw` 0x800AD7F8, `ConfuseEffectDraw` 0x800AFDEC, `G_800B6530` 0x800B6584 | tests of the bit (what each does with it was not read, except dust: part 9 / 12 when set, per particles.md) |

* `racer-struct.md` ("racer-vs-racer checks on") and `ai.md` section 3 ("racer-vs-racer checks on") are wrong: read "on screen".
  `RacersCollidePairs` itself skips pairs on +0x31C bits 23 and 18 (collisions.md), never on bit 2. Split screen: the projection uses
  `CameraMatrixSet(0)` and the full screen size, so the bit means "visible in the main view" (what it means for the second camera was not checked).

### 70.2 The "left" list of batch 68

* **`0x80037774` `RacerForkChoose(racer)`** returns 0 / 1 = the next node taken at a racing-line fork: with `NodeGet(racer +0xD0)` it reads the
  two next nodes (node +8 / +10), the distances from the x32 position (+0x184..+0x18C >> 5) to both and the node costs (+12). A human takes the
  smaller `distance + cost`; an AI weights the two distances by node +16 / +18 and draws with the probability of
  **`0x80037680` `ForkChoiceProbability(a, b)` = 1 / (1 + 2^(10 (a - b)))** (4.12, table 0x80063DB8 = 2^(i/32) x 4096) against `BiosRand`
  (0x800378CC-0x800378F8). Callers: `0x80036580` `RacerRacingLineReset(slot)` (at 0x8003665C; callers RacerPlaceAtMarker, State20Enter) and
  `0x800396D8` `RacerRacingLineAdvance(racer)` (at 0x8003971C; caller RacerTrackNodeUpdate). Open: ForkChoose reads node +0xD0, which Reset leaves at -1.
* **`0x8003689C` `RacerCountdownRev`** (a "gauge" in batch 68): for a human racer the speed +0x120 is ramped by +0x130 up to +0x114 while the
  throttle is on (pad action 2, negative action 3, or an analog stick within +-226 of the racer heading) and decays by 1/4 of +0x130 otherwise; it runs from
  `State4to6Enter` (0x8009BF1C), and the start-boost code reads that speed to flag a false start.
* **`0x80038064` `SparkPoolUpdate`** is the pool of 12 sparks (20-byte records at 0x80078574: x, y +-30, z, spin, colour word 0x8200A0C0, life 40,
  fall speed 4-27); **the drawing side is `RacerRingSpritesDraw` 0x800382F4** (reads the pool at 0x800384F4 and calls `SpriteDraw3D` 12 times). It only shows for
  **character 5 (PYRA)**: racer byte +0x334 is the character, so `drawing.md` item 3 ("locomotion state 5") is wrong. Gate: on screen
  (+0x31C bit 2) and shown (+0x324 bit 0). Called through `RacerEffectsDraw` 0x8003977C (skipped when byte 0x80068B1C is not 0).
* **`0x80036BE8` `RacerPaletteTint(racer, rgb555, mode)`**: for each of the racer palettes (count bits 16-19 of the character word +0x238,
  skip mask bits 20+) copies the saved 16 colours, applies the mode per colour (0 and > 6 flat colour, 1 add, 2 subtract, 3 add clamped to 31, 4 subtract
  clamped to 0, 5 shift left, 6 shift right; jump table 0x80063D64; 0 and the STP bit are kept) and uploads it (LoadImage 0x8004DE84, DrawSync). So
  the race uses are a darkening: (5285 = 5/5/5, mode 4) = subtract 5 per channel (countdown fade), (35939 = 3/3/3, mode 6) = shift right by 3.
* `SheetDrawCells` 0x8001CFB4 / `SheetDrawSimple` 0x8001E0E0: structure read at the GTE ops (RTPT, NCLIP, RTPS, AVSZ4, reject mask 0xF3008600, tag
  length 12): they emit the visible cells of a ground sheet as GT4-sized packets. Per-cell data stays undecoded, so both remain `described`.
* **Text and results helpers 0x800461E0..0x80046638 are the SPU voice helpers**, not text: `SoundVoiceFadeSet(owner, voice, fade)` (byte +2
  fade x sound option byte 0x80078EF1 x +8 / +0xA volumes / 2560), `SoundVoiceVolumeSet` (both volumes, clears the positional flag; caller OptionMusicVolume),
  `SoundVoiceMute` (volume 0, flag 0x20); `0x80046638` is the body of `MusicVolumeSet`. 0x80047A18..0x80048AE8 are mostly SDK-side leaf
  helpers (division trap stubs, a colour scale, a packet word copy): not promoted.
* `0x8003A92C`, `0x800482C4`, `ShapePushOut`, `0x8002054C`, the matrix helpers: not read this time (70.5).

### 70.3 Other findings

* **Character loading**: `0x80034418` `CharacterModelsBuild` (PRERACE state 0) walks the 12-bit mask `state +0x1A4`, unpacks each character file
  (`MngUnpack`), sizes the model parts, allocates one heap block, calls `0x800341D0` `CharacterModelBuild` per character (parts, palette word +0x238) and builds
  the ride-on vehicle model. **`0x8002F0A8` `RaceCharacterMaskBuild`** is what fills that mask (bit per record +0x24) and the count in state +8 bits 8-11; this
  answers `charsel.md` ("state +0x1A4 not found as a character store"): it is. `0x8002F774` `CircuitVehicleSelector` (vehicle word table 0x8006805C by the
  circuit flag nibble) feeds the vehicle part.
* **Circuit table accessors**: `CircuitIndexRemap` 0x8002FC28 and `CircuitDisplayName` 0x8002FD28 (circuit 3 switches to the string at 0x80063B44, the
  second spelling of the name, when the language word 0x80065DB0 is 1).
* **Hit-area object** of the blast wave (descriptor 0x800681A0): `HitAreaCreate` 0x80033058, update `HitAreaUpdate` 0x8003313C (follows an anchor,
  flags bits 11-12 = mode), `HitAreaEnd` 0x80033294 (bit 10), empty slot 0x8003328C.
* **State rows**: `0x800211B4` / `0x800211E8` are the update and draw words of the row 0x80068948 (`ResultsUpdate` then `RaceUpdate`, `ResultsDraw` then `RaceDraw`).
* **Rank sort** `RacersRankSort` 0x80044A18 (sort of the racer indices, rank written to +0x258); race camera target `RaceViewRacerSet` 0x80038D44 (word 0x800682EC).
* **Menu backdrop**: four of the five kind updaters read (`BackdropKindTurnA` / `TurnB` / `Damp` / `Jitter`); `BackdropKindBounce` 0x8003B490 not read.
  `MenuBackdropSheetCopy` 0x8003C530 copies the 12 x 28-byte sprite records at 0x800787A0 that `MenuBackdropDraw` indexes; `VramTileUpload` 0x8003C794 is the
  32 x 32 half-word tile upload of `MungSectorHandler3`.
* **Sprite3D family** (the packet is built in the 16..56 bytes below the caller stack pointer): `Sprite3DBegin` 0x8002121C, `Sprite3DPoint` 0x800212C8,
  `Sprite3DTriangle` 0x80021370 understood; `0x80021464` `Sprite3DEnd` (the packet writer, 186 words) and `0x800213A8` (packs three 3-field words) only described.
* **Wave motion** `SwayApply` 0x80023990: sine of (phase + x / divisor) times sine of (phase + y / divisor) times amplitudes, added to z, plus a tilt; phases advance once
  per frame (flag 0x80064F80, cleared by `ObjectsDraw`).
* Dead code confirmed by a missing caller: `RacerModelZAxis` 0x80039054, `AnimQueueNext`, `ModelKeyBlendIndexed` 0x80024678.
* Pad: `PadMainModeSet` / `PadMainModeSetIfReady` switch a pad to main mode 2 (blocking and polling forms), `VSyncPadScan` runs `PadsScan` each VSync.

### 70.4 Corrections to earlier text

* `racer-struct.md` and `ai.md`: bit 2 = on screen (70.1). `drawing.md` item 3: character 5, not locomotion state 5. `charsel.md` line about +0x1A4: it is the character mask (70.3).
* Existing names: `ResultsInit` is the update word of the results state row, not an init; `E_80046638`, `E_8002CCA0`, `E_8002CCAC`, `E_8002CCB8`, `E_8002CCC4`, `E_800298A0`,
  `E_8002A4B8`, `E_80038968`, `E_80039784`, `SwayApplyBody` are body halves or jump-table cases, not starts (their symbols should be removed or merged).

### 70.5 Left and open

* 55 real functions left, mostly not read: `MatrixMul2`, `MatrixMul3`, `MatrixMul`, `0x8001AFA4` (dead BSP / matrix code), `LightRowsSet`, `LightMatrixMul`, `LightMatrixMulKeep`,
  `0x800213A8`, `0x80024238`, `0x80024260`, `NodePoolFreeCount`, `0x80027D6C`, `0x80027FB4`, `0x800283F4`, `0x80028414`, `0x8002864C`, `0x80029890`, `CdTask4Start`,
  `CdTaskField12Set`, `PadPortSlotByte`, `0x8002E970`, `0x8002E978`, `0x8002FF0C`, `SphereVsSegment`, `EffectMatrixFromYaw`, `EffectMatrixFromAxes`, `EmitterKind6Hook`,
  `ShapePushOut` (cases 5-8, 10, 11 still open), `TransitionDraw`, `TransitionStart`, `RacerCreateFromDescriptor`, `RacerSetPositionOffset`, `0x80039404`, `CharEntryTableAt`,
  `RacerSoundAt` / `RacerSoundAtLow` (not identical: the second passes 84 in the stack slot where the first passes 16 and takes its fourth argument from the stack; priority
  meaning unchecked), `CharEntry28Ptr`, `ChunkSetCharRecordPtr`, `ChunkSetPtr_800682A4`, `Vec16TweenStart`, `BackdropKindBounce`, `0x8003C8FC`, `ParticleType8Update`, `0x80042A54`, `0x80043014`,
  `SoundVoicesMuteExcept`, `SoundVoiceSetParam`, `main`, `0x800479DC`, `0x80047A18`, `0x80047B2C`, `OtViewportSet`, `0x80048600`, `0x80048940`, `0x800489E8`.
* Open: what `FeatureOn(9)` / `FeatureOn(11)` are called in the menu (`RaceSettingsFeatureScale`); the unit of the frame time word 0x80079270 (used as
  `/ 40` by the sparks and `/ 1000` by `ObjectsDraw`); whether the table `+0x1A8` of `RecordTimesFromProfiles` is the time-trial reference time; what 0x8006535D (directional light count)
  and 0x80029890 (a per-object light byte lookup through 0x800495F4) do exactly; the reader of the chunk 13 string 0x800761B4; second-camera meaning of +0x31C bit 2.

## Batch 73

Fourth pass over the 55 EXE functions listed in 70.5 as left (plus the two neighbours 0x80027EEC and 0x80027F50 that the tools see as starts), read in full. Callers were searched in the
EXE, in every overlay and, new in this batch, in the 44 code modules of SA_BIN.MNG / DOB_BIN.MNG (`tools/re/mngcode.py K i --dis`, link address 0x800C9878): **ten of the
"no caller" functions are called from modules**. Result: 45 EXE functions `understood` (the 43 of the 55 plus the two block-group starts), 10 stay `described`, 2 start-looking entries are fragments (0x80042A54, 0x80043014), one start
(0x8001B1B0) is a non-standard helper of 0x8001AFA4 and is not named, one entry is the body half of its own entry (0x800298A0 of 0x80029890). Rows (62, applied to `symbols.toml` after review: 55 EXE and the 7 GAME.BIN
physics rows of `racer-physics.md` batch 73; 52 `understood`, 10 `described`), applied to `symbols.toml` after review; every pc is a start of `g.starts` of its segment. No game data is quoted.

### 73.1 Corrections to earlier text

* **0x8001AFA4 is not dead**: `RacerVsVolumes` calls it four times (0x80087DAC, 0x80088144, 0x8008A470, 0x8008A66C) right after `BspWalk` with the hit list (exe-sweep 2.1 and the
  70.5 text said "dead BSP / matrix code"). **`SphereVsSegment` is not uncalled**: TWISTER attack 1 and WALDO attack 1 use it as the aim test (SA 2 at 0x800C9954, SA 4 at 0x800CA340 and
  0x800CBE38). **0x80027D6C** is called by circuit object type 10 (DOB 25, 0x800C9E0C). `BlockGroupDeactivate` / `BlockGroupActivate` are called by LASER and TRAIN2 objects (73.3).
* 0x80042A54 is the middle of `ProgressGet` 0x8004296C (the branch for characters 16 to 31, entered at 0x80042A00) and 0x80043014 is the loop body of `PlayerCircuitOpen` 0x80042FBC
  (that function runs from 0x80042FBC to 0x800430DC, 292 bytes, not 52): **fragments, not functions** (the only "callers" the tools list for them are data words that decode as `jal`: 0x8006B1E8 in the data area and 0x8001886C inside the language text blocks).
* `sound.md` section 8 calls 84 a priority: for `RacerSoundAtLow` 84 = 0x54 is the **flags** word (positional | 0x40 | 0x04); the priority is the caller argument (0 in `RacerMotion`).
* `racer-struct.md` +0x138 ("body radius for push zones"): `ShapePushOut` only **divides** by it (73.4); it is not used as a radius there (mass-like (?)).
* Type 4 of the CD queue stays the STR stream (batch 68.4); the Setmode written by its start is 0xC0 = double speed + XA-ADPCM, which fits a movie with XA audio.
* `intro-script.md` open question 3 (what state +8 bit 23 changes in `RaceDraw`) is answered in `racer-physics.md` batch 73 (73.P3): a text roll.

### 73.2 Results table (EXE; U = understood, D = stays described)

| Address | Name | | Role (proof) |
|---|---|---|---|
| 0x8001A11C | `MatrixMul2` | U | `(a, b)` 3x3 s16 product a x b kept in the GTE light matrix (ctc2 cr8-12 at 0x8001A210-0x8001A220), back colour reloaded from 0x80019E54; only caller is unreferenced code at 0x80019E5C (dead) |
| 0x8001A248 | `MatrixMul3` | U | `(out, a, b)` the same product written row-major to out (0x8001A300-0x8001A32C); returns 0; only the same dead wrapper calls it |
| 0x8001AA6C | `MatrixMul` | U | `(out, a, b)` rotation b x a (b in the light matrix 0x8001AA8C-0x8001AAA8, columns of a through MVMVA), then `j 0x8001A7F4` (MatrixApply tail) gives translation = b rotation x a translation + b translation; 49 module call sites and about a dozen in the EXE |
| 0x8001AFA4 | `BspHitsPlaneOffsets` | U | `(hits, count)` post-pass over the `BspWalk` hit list 0x800C0928 (56-byte hits, count u16 0x800C1098, at most 33: bound tests at 0x80087D98 / 0x8008811C): polygon index u16 +52 (0xFFFF = none; `BspWalk` writes it at 0x80086CD8, 0x80086F74, 0x800870E4, 0x80087274; vertex table [0x800C10E0]); builds the two edge vectors of the triangle, 1 / cross(x, y) in 4.12 (0x8001B0A8), and stores in +24 / +28 the z offset of the segment end points (+8, +20) from the plane (barycentric through the helper 0x8001B1B0); a hit that continues the previous one copies its +28 into +24 |
| 0x8001B1B0 | (not named) | - | non-standard helper of the above: argument in v0 (a point), edge data in s0-s4 / t1-t3 / t8 set by the caller (0x8001B0EC, 0x8001B124): clamps the barycentric coordinates to >= 0 and returns the plane height; not a standalone function |
| 0x8002054C | `LightRowsSet` | U | `(out, m)` normalises the three rows (+0, +6, +12) of m (GTE SQR, `IntSqrtLzcr`, divide by length unless the squared length is 4096, 0x80020580-0x80020730) and multiplies the matrix 0x80068B9C by them; caller `NodeLightsUpdate` 0x800204FC passes out = node +0x78 and m = node +0x30 (mesh nodes with +0x6F != 255): the light matrix rotated into the node frame; out = 0 keeps it in the GTE and loads the colour matrix from 0x80068B7C (0x80020740-0x80020778) |
| 0x80020798 | `LightMatrixMul` | U | `(out, a, b)` the product with a in the light registers, stored at out; path of `LightRowsSet` when out != 0 |
| 0x80020888 | `LightMatrixMulKeep` | U | `(a, b)` same product left in the light matrix, back colour 0x80019E54 reloaded (twin of `MatrixMul2`); path with out == 0 |
| 0x800213A8 | `Sprite3DTriangleAdd` | D | appends one 8-byte entry (word 0 bit 31 set) built from three packed arguments to the `Sprite3D` packet below the caller sp (count byte +43, size half +54 += 8); callers `Effect64Draw` 0x800A6160-0x800A61E0; the fields are read by `Sprite3DEnd` 0x80021464, still only described |
| 0x80024238 | `ObjectBlockSizeGet` | U | `InstanceSizeGet(desc) + extra`; callers: create functions of DOB 3 (type 34, 0x800C99E4), DOB 15 (type 6, 0x800CA248), DOB 27 (type 40, 0x800C9D20), `ObjCreateKind4` 0x800BC4E4 (extra 76) |
| 0x80024260 | `ModelSlotInstanceSize` | U | `ModelSlotDescBuild` (0x80024140) without the bounding sphere copy: descriptor {8, [0x80065048], slot +4, slot +8} from a 616-byte slot (base 0x800702E4), returns `InstanceSizeGet`; callers: create of DOB 13 (type 24, 0x800CA148 / 0x800CA154) |
| 0x800270E0 | `NodePoolFreeCount` | U | `32 - [pool + 4]`, -1 without pool; 32 is the argument of `NodePoolCreate` at 0x800A303C; caller ROACH attack 1 entry (SA 9, 0x800C9890): gives up when no node is free |
| 0x80027D6C | `BlockUnderPointFind` | U | `(any, point*, out*, zlimit)` first half of `FloorFind` (0x8002790C-0x800279F8) with a z limit instead of 0 and a flag that also accepts blocks whose +0xC2 is 0; caller type 10 (DOB 25, `a2 = racer +0x310`, the translation of the racer sprite node) |
| 0x80027EEC | `BlockGroupDeactivate` | U | `(group)` blocks with byte +0xC4 == group move from the active list [0x80065050] to the parked list [0x80065058] (0x80027F18-0x80027F34) |
| 0x80027F50 | `BlockGroupActivate` | U | inverse move (0x80027F7C-0x80027F98) |
| 0x80027FB4 | `BlockGroupsPark` | U | end of `TrackLoadBlocks`: group 1 becomes 0, every other non-zero group is parked |
| 0x800283F4 | `PathSeekTagFromStart` | U | `(state, tag)` position := 0 then `PathSeekTag`; caller SCAFFOLD (type 46, DOB 22, 0x800C9D70, tag 2) in its reset when the object flag +12 is set |
| 0x80028414 | `PathSeekTag` | U | `(state, tag)` scans the 36-byte keys from the current index for the u16 tag; found: position = index << 12, last key -1, direction 1 (0x80028454-0x80028468) |
| 0x8002864C | `PathMarkValuesGet` | D | see 73.5 |
| 0x80029890 | `NodeLightMaskGet` | U | see 73.5 |
| 0x8002ADB0 | `CdTask4Start` | U | see 73.5 |
| 0x8002C13C | `CdTaskField12Set` | D | write-only (73.6) |
| 0x8002E920 | `PadPortSlotByte` | D | (73.6) |
| 0x8002E970 / 0x8002E978 | `DescriptorFlagClear` / `SectorHookStub` | D | (73.6) |
| 0x8002FF0C | `FileLoadStateInit` | D | (73.6) |
| 0x800305C0 | `SphereVsSegment` | U | `(obj, racer, p0, p1, out*, ends)`: radius = obj s16 +32 + racer +0x160, FixMul squared (0x8003060C-0x8003061C); centre racer +0x190 (0x800305E4-0x80030608); with `ends` != 0 (stack byte 164) an end point inside returns it (0x8003069C-0x800306BC, 0x80030750-0x80030774); otherwise VecDot range tests, `VecNormalize` 0x80049D54, `VecScale` and the squared perpendicular distance (0x800307B0-0x80030838) return p0 + projection; result 1 / 0. Callers TWISTER attack 1 and WALDO attack 1 (aim test, `items-triggers.md`) |
| 0x80030EA0 | `EffectMatrixFromYaw` | U | `(obj, racer)` orientation s16 3x3 at obj +40..+56: columns right, up, heading with heading = (sin yaw, cos yaw, 0) from racer instance +16 (sine table 0x80017CC0, 0x80030EDC-0x80030F24), up = 0x80063CA0 = (0, 0, -4096), right = up x heading (`VecCross` 0x8001A520); callers VORTEX (SA 1: 0x800C9924, 0x800CADA8), MESME (SA 3: 0x800CB588, 0x800CC848), the effect object is s3 / the racer s5 there |
| 0x80030FC4 | `EffectMatrixFromAxes` | U | same layout; a2 (use up): up = racer instance +18..+22 else (0, 0, -4096); a3 (use heading): (sin, cos, 0) else (4096, 0, 0); callers V4 (SA 0, 0x800CB240, 0x800CB5BC, 0x800CB7A0, 0x800CDA74) and VORTEX (SA 1, 0x800CC658) |
| 0x800325B8 | `EmitterKind6Hook` | U | called for every emission through the hook table 0x80068124[kind] (`jalr` at 0x80031EEC): nibbles bits 8-11 and 0-3 of +76 decremented mod 16, flag bit 27 (one-shot) set when bits 8-11 are 0 (0x800325E4-0x80032620); no preset creates a kind 6 emitter, so it never runs in the game as shipped (?) |
| 0x80032A10 | `ShapePushOut` | U | see 73.4 |
| 0x80033DF4 / 0x80033FF0 | `TransitionDraw` / `TransitionStart` | U | see 73.7 |
| 0x800346C8 | `RacerCreateFromDescriptor` | U | see 73.8 |
| 0x80038894 | `RacerSetPositionOffset` | U | `(racer, x, y, z)`; subtracts the model up vector (instance +0x12..+0x16, s16) x racer +0x1EC from the target when instance +0x38 bit 0 is set (0x800388D4-0x80038914), else z += +0x1EC (0x8003891C), then `RacerSetPosition` 0x80034B88: the ground contact, not the centre, lands on the target; caller DOB 25 (type 10) at 0x800C9DC4 |
| 0x80039404 | `NodePartBind` | U | `(node, racer, partId, set)`: skips the parts of the earlier detail sets (0x80039440-0x80039458), compares the part id (record +4 -> +6) and binds node +112 = the part record, +102 = 0, +108 low 6 bits = palette field of the player slot (0x80065A0C + 48 slot, +52, & 0x3F), +111 = 255 (0x800394B8-0x800394F8); callers TWISTER (SA 2, 0x800CAF2C), MAW MAW (SA 7, 0x800C9CA4), GAME.BIN 0x800A8564 |
| 0x80039510 | `CharEntryTableAt` | U | `(racer, i)` = [slot +564] + 28 i, slot = 0x80076664 + 616 x racer byte +0x334; 28-byte records are the image records of `MngUnpack` type -2 (texture page / CLUT words) and the 3rd argument of `Sprite3DBegin`; caller `BlastWaveEffectDraw` 0x800A7B68 |
| 0x800398D4 / 0x8003992C | `RacerSoundAt` / `RacerSoundAtLow` | U | `SoundPlayAt(bank 0x80068294, owner racer, index, priority, hint -1, flags, volume, pos)`: priority 128 and flags 0x10 for the first; caller priority (stack) and flags 0x54 for the second. Callers in `RacerSpeedUpdate` (index 1, volume 13312), `RacerJump`, `RacerMotion` (Low: priority 0, volume 8192, 0x80097698), `PowerUp0EffectUpdate`, `PowerUp2EffectUpdate`, `ShrinkEffectUpdate` / `Fade` |
| 0x80039A28 | `CharEntry28Ptr` | U | `*out = [0x8006828C] + 28 i` when the vehicle table pointer is set; caller `Effect67Draw` 0x800A9A88 (index 1) |
| 0x80039A54 / 0x80039A94 | `ChunkSetCharRecordPtr` / `ChunkSetPtr_800682A4` | U | chunk handlers in the table 0x800681B8 (words 0x800681C0, 0x800681C4, types 2 and 3): character slot +0 = payload (slot index byte 0x800682B0 written at 0x800344F4 by `CharacterModelsBuild`), and [0x800682A4] = payload (VEHICLES.MNG buffer base); both return header + [header +8] |
| 0x8003A92C | `Vec16TweenStart` | U | `(tween, from*, to*, ms, mode, curve, count)` fields as in `Vec16TweenUpdate`: from +8..+0xC and current +0xE..+0x12, to +0x14..+0x18, duration +4, start +0 = ClockNow(1), mode bits 24-27 and curve bits 28-31 of +0x18, counter +0x1A (0 for modes 1, 2, 5; mode 5 forces curve 0); callers 0x8003E190, 0x8003F3B4, 0x8003F888 |
| 0x8003B490 | `BackdropKindBounce` | U | position += velocity; velocity pulled toward the home point (+16, +20) by 819 per call while within +-10240 (0x8003B530-0x8003B63C); counter +42 cycles 0-3; heading +32 = Atan2(velocity); caller `MenuBackdropDraw` 0x8003BB34 |
| 0x8003C8FC | `MngFontChunkRegister` | U | see 73.5 |
| 0x8003E4FC | `ParticleType8Update` | U | see 73.5 |
| 0x800464F8 | `SoundVoicesMuteExcept` | U | `(owners*, count)`: for the 24 voice records (28 bytes at 0x80078EF8 -> 0x800783F8 + 28 v +24 owner) not owned by a listed owner: `0x8005472C(v, 0)` writes pitch 0 into the SPU voice register +4 and flag +0x17 |= 0x80; only caller `PauseMenuBuild` 0x8009CD0C with count 0: every voice silent while the pause menu is open |
| 0x8004667C | `SoundVoiceSetParam` | U | `(owner, voice, value)`: when voice < 24, owner matches (or 0) and flag +0x17 bit 4 (positional) is set: record +0 (source volume) = value, returns voice (0x8004669C-0x800466CC); else -1; callers `RacerLoopSoundUpdate` (0x80038664, 0x80038680, 0x800386EC) and DYNAMO (SA 8, 0x800CA9FC volume 5461, 0x800CAA0C volume 2730) |
| 0x800472DC | `main` | U | straight line: 0x80050FF4, 0x80055558, `PrimBufferInit(0x1FBD0)`, `EngineBoot` 0x8004714C (0x80047308), `PadsInit`, 0x80057000, 0x8005125C(5), 0x800447AC, 0x80043EFC(0), `GameLoop` 0x80047490 (call 0x80047340), then key off all 24 voices (0x80054B1C(0, 0xFFFFFF)), `CdPauseBoot`, 0x8004A670, 0x80055618 and `return 0`; caller is the startup code 0x80050FAC |
| 0x800479DC | `OverlayEventForce` | U | see 73.9 |
| 0x80047A18 | `OverlaySwitchAllowed` | D | see 73.9 |
| 0x80047B2C | `FrameAreaPrimsInit` | U | `(rects*)`, only caller `SetVideoMode` 0x80047CE4 with the rect array it builds on the stack (positions (0, 0) and (0, 256 or 0), size = screen): for each of the two frame buffers (stride 8372) two `0x8004E794` area primitives (0x80079288 + 8372 i, 0x80079294 + 8372 i) and two `0x8004E814` offset primitives (0x80079270 and 0x8007927C + 8372 i) |
| 0x800482C4 | `OtViewportSet` | U | see 73.10 |
| 0x80048600 | `OtAreaSet` | U | see 73.10 |
| 0x80048940 | `PrimTemplateCopy` | D | word copy plus a tweak of two halves (73.6) |
| 0x800489E8 | `ColourScale7` | D | colour scale (73.6) |
| 0x80042A54, 0x80043014 | fragments | - | 73.1 |

### 73.3 Circuit block groups (answers the "what is +0xC4" question of 2.2 item 7)

Byte / word +0xC4 of a circuit block is a **group id from the file** (no code writes it). `BlockGroupsPark` leaves group 0 and group 1 (rewritten to 0) on the active list [0x80065050] (the list `FloorFind`,
`BlockUnderPointFind` and the circuit draw scan) and parks every other group on [0x80065058]. Objects switch groups at run time: **LASER** (type 3, DOB 11) keeps the group number in +82, deactivates it, adds +84 and
activates the next one (0x800CAE88-0x800CAEAC; the reset deactivates the whole range record +24 .. +24 + (+26) at 0x800CAF78 and activates +82 at 0x800CAFB0): the beam moves by showing one block group at a time;
**TRAIN2** (type 52, DOB 21) activates group 2 when the train starts (0x800CA1AC) and deactivates it at its end and reset (0x800C9DA0, 0x800CA2C0, 0x800CA40C). Objects with no module caller (the second list is also
cleared by `CircuitPointersClear`) behave as before. A parked block is neither drawn nor found by the floor search, so the collision of a switched group disappears with its drawing.

### 73.4 `ShapePushOut` case by case (jump table 0x80063CAC, 12 entries; kind = byte 0; anything above 11 hits the `break` at 0x80033030)

`ShapePushOut(shape, pos*, div, out*)` returns 1 and writes a push vector, or 0. Shape fields: +4 / +8 / +12 centre (s32), +16 vector, +28 strength, +32 second strength (s32), +36 inner radius, +38 outer
radius, +40 height (s16), +44 matrix pointer, +0 flag bits 11-12 (mode 3 = rotate the vector). `d = pos - centre`, `len` = `VecLength` (0x80049C04), `div` = racer +0x138 (from `ShapePushAdd`,
`ZonePushVisit`) only divides: `FixDiv(x, div)` or `VecDiv`. The push is `VecScale(unit(d), magnitude)` (0x80049D54 normalise, 0x8001A60C scale).

| Kind | Entry | Zone | Magnitude (proof) |
|---|---|---|---|
| 0 | 0x80032B24 | sphere | `len > r` (+36): none; else strength x ((r - len) / r) / div: full at the centre, 0 at the edge (0x80032B64-0x80032BAC) |
| 9 | 0x80032B0C | half sphere | as 0, but none when the shape z (+12) is below the racer z (0x80032B10-0x80032B20) |
| 1, 3, 4 | 0x80033034 | - | no push |
| 2 | 0x80032A6C | constant | out = vector +16 / div (`VecDiv`); in mode 3 with a matrix at +44 the vector is first rotated (translation words zeroed, `MatrixApply`, 0x80032A80-0x80032AE0) |
| 5 | 0x80032BB4 | soft sphere | inner < outer: inside inner `min(FixDiv(strength, div), 1228)`; between: strength x ((outer - len) / (outer - inner))^2 / div, capped at 1228 (0.3); beyond outer none; inner >= outer: quadratic in (inner - len) / inner (0x80032C0C-0x80032D00) |
| 7 | 0x80032D08 | growing sphere | `len > r` none; else strength x (len / r) / div: 0 at the centre, full at the edge; a negative strength pulls inward (0x80032D48-0x80032FE0) |
| 10 | 0x80032D64 | ramp sphere | inside inner `FixDiv(strength, div)` (no cap); between inner and outer strength x ((outer - len) / (outer - inner)) / div; beyond outer none (needs inner < outer) |
| 11 | 0x80032DF4 | interpolated sphere | `len > r` none; else (strength + (strength2 - strength) x len / r) / div (0x80032E48-0x80032E70) |
| 6 | 0x80032E7C | ring in a height band | needs z offset dz = pos z - centre z in [+40 (negative), 0]; horizontal distance h = `Sqrt(dx^2 + dy^2)` (0x80019D20) between inner and outer; magnitude = -strength x ((outer - h) / (outer - inner)) / div along unit(dx, dy, dz): an inward pull, strongest at the inner edge (0x80032EB4-0x80032F5C) |
| 8 | 0x80032F64 | vertical cylinder | 3D `len <= r` and |dz| < 203 (0x80032FC0-0x80032FD0); dz zeroed so the push is horizontal; magnitude as kind 7 (the static cylinder pusher of circuit object type 22) |

Callers: `ShapePushAdd` 0x800332AC (accumulates into the racer push, called by `RacerZonePushes` 0x80033470 and `RacerObjectPushes` 0x800B8A7C) and `ZonePushVisit` 0x800328A0.

### 73.5 Functions that needed their own reading

* **`NodeLightMaskGet(pos, group)` 0x80029890** (entry 16 bytes, body at 0x800298A0): `n` = byte 0x8006535D; `mask = ((1 << n) - 1) << (group n)`; `0x800495F4(pos, mask, 3)` walks the light list
  [0x80068B74], keeps the lights allowed by the mask (a light whose flag bits 26-27 equal 2 gets the distance 0x0FFFFFFF, the others the `VecLength` to pos, 0x8004967C-0x80049714), sorts them with 0x8005453C and returns a bit mask of the nearest 3 (the light index sits in the top nibble of each sort word); the function
  returns `(that >> (group n)) & 0xFF`. Callers: `ObjectsDraw` 0x800237F0 (group = (node +0x6C >> 22) & 3, result stored in node +0x6F at 0x800237FC, which `NodeLightsUpdate` tests against 255), `RacerModelOrient` 0x80038008,
  `RacerCollide` 0x8008C9F4: each model gets the three lights nearest to it. Answers the open question of 70.5 (0x80029890).
* **`CdTask4Start` 0x8002ADB0**: `0x80050738(1)` (sets bit 0 of a library state halfword), `CdVolumeSet(left, right from 0x800656A4 / 6, 0)`, `CdIntToPos` of the task sector 0x80065684, `CdControl(2 = Setloc)` in a retry loop (0x8002ADF4-0x8002AE20,
  recovery calls 0x80050668 / 0x80050E18 / 0x80050E38), `ClockNow(0)` into +52 (0x80065694), `0x80050688(448)`: Setmode with byte 0xC0 and, because bit 8 of the argument is set, the data-ready callback is installed and ReadS
  (27) is issued (0x80050688-0x80050708); task state +8 := 2, returns 1 (0 when the command fails). Reached from `MungTaskStart` for type 4 (the STR movie stream queued by `CdQueueRawFile`).
* **`MngFontChunkRegister` 0x8003C8FC** is the type 0 chunk handler: its address is a word in the handler table of nine segments (CHARSEL, FRONTEND, GAME, MEMOIRS, PRERACE, RESULTS, SCRIPT, TOURNSEL, TRACKSEL). The current MNG record is
  0x80068600 (+2 u16 base index, +4 array of record pointers, +16 table of 28-byte rects). Per font: `rec[i]` = cursor, `0x8005404C(rec, rect table + 28 (base + i))` (adds the font to a list through 0x8004C258 once and stores the rect
  table at font +4), cursor += 272 + 4 x byte +264 (glyph count); the first font is saved at 0x80068604. The font record: char to glyph map +8 (256 bytes), glyph count +264, height +265, space width +266, letter spacing +267,
  line spacing +268, glyph words +272 (`0x800540D0` sums widths from them): FE.MNG type 0 chunk of 908 bytes = 272 + 4 x 159.
* **`ParticleType8Update` 0x8003E4FC** (word 0x800686AC = hook table 0x8006868C entry 8): phase = flag bits 6-9. Phase 0 and not landed (flag bit 14 clear): `0x8003D2D4` (cluster morph). Landed: angle tweens set to 1024 / 0 / 0
  (`TweenSet16` on +0x84, +0x94, +0xA4: the sprite lies flat), then by the emitter count bits 22-25: 0 or 1 colour tween to black over 1500 ms and size 40 to 81 over 1500 ms, phase 1; 2 size 20 to 40 over 750 ms with curve 3, phase 2;
  3 and above life := 0. Phase 1 ends the particle when the colour tween is idle; phase 2 starts size to 0 over 1500 ms and goes to phase 3; phase 3 ends when idle (0x8003E694-0x8003E6F8).
  Used by emitter kind 7 / type 8 (MAW MAW), `particles.md` 4.1.
* **`PathMarkValuesGet` 0x8002864C** (stays described): flag 0x100 in a2 selects the look-ahead: from key index + 1 it finds the first key whose u16 tag has bit 8 set; out[8] = `FixMul((tag & 0x7F) << 12, 0x14000)` of it and
  out[0] the same value of the current key, then out[0] +- 20480 (5.0) toward out[8], out[4] = 0. Only the JAP objects (type 41 and 45, DOB 12, 0x800C9978 / 0x800C9C6C) call it, with the object vector +124 and with flags 256 or the
  tag bits returned by `PathAdvance`; what that vector drives was not followed.

### 73.6 What stays `described` and why

* `CdTaskField12Set` 0x8002C13C: the word 0x8006566C is written once (-1 from `CdBoot`); a scan of all 27 `addiu 22112` uses of the CD task record found no load of +12: write-only.
* `PadPortSlotByte` 0x8002E920: returns the byte of 0x800657EC for the pad port of a player. The same table indexed by player is tested at 0x8002D4F8 in `PadButtonsToActions`: a non-zero byte switches the analog action byte to a ramped
  path (0x8002D528-0x8002D578, steps of 24 toward the stick range, button bit 0x80). The only non-zero entries are 12 and 14, and ports are 0-8 (`PadMapsReset` clears 9 port types): the value read is always 0 (?).
  `State23Enter` stores it (0x800B0E3C) and `State23Exit` passes it back as a second argument that the function ignores.
* `0x8002E970` / `0x8002E978`: a stub pair of a removed feature. `CircuitLoad` (0x80028E1C) clears byte +12 of the block 0x8006512C; `MungSectorHandler3` (0x8002B834-0x8002B848) tests byte +12 of the stream descriptor
  [0x800762C4] and then calls the stub that returns 1; the neighbours 0x8002E980 / 0x8002E988 are empty boot stubs. What the flag once did is unknown.
* `0x8002FF0C`: called by `CdFileSectorHandler` (0x8002B624) with the destination of the file just allocated; writes 0 / dest / 1 / 1 / 0 into 0x800765F0..0x80076602 and 0x80068084 / 0x80068085; no `lui` pair or word anywhere reads
  them.
* `0x80048940` `PrimTemplateCopy` and `0x800489E8` `ColourScale7`: leaf helpers called by `RectFill` (0x80051634 with 24 bytes mode 0; 0x8005164C with k = the mode byte 1..127) and by the primitive code at 0x8004B0D8..0x8004BE50.
  The copy adds 64 to two halves (mode 1: +22; mode 2: +14 and bits 5-6 of +22 := 2), the scale does `rgb x k >> 7` and `k x k >> 7`; which fields these are in each primitive was not decided.
* `0x800213A8` `Sprite3DTriangleAdd`: the packing is known (73.2) but the reader is `Sprite3DEnd` (186 words, described).
* `OverlaySwitchAllowed` 0x80047A18: see 73.9.

### 73.7 Screen transition (answers the 70.5 open item)

`TransitionStart(kind, result, seconds, colour*)`: kind -1 is changed to 0, kinds 3 and above return at once (0x8003400C-0x80034014). Stores the phase byte 0x800681B4 := 3, the 4-byte colour (default the word at 0x80068B0C) at 0x80076660, duration =
seconds (4.12) x 1000 at 0x8007664C (the draw divides by 4096 to get ms), kind 0x80076654, result 0x800681B0, start clock -1 (0x80076658), screen size words (0x80079258 / A) shifted into 0x80076634.. and bar sizes (size >> 5 for the
kinds below 5), then calls `TransitionDraw` at once. All callers pass seconds 4096 (1 s) or 2048 (0.5 s): kind -1 (letterbox bars) from CHARSEL, FRONTEND, RESULTS, TOURNSEL, TRACKSEL, PRERACE; kind 1 (no drawing, timer and result
only) from CHARSEL, FRONTEND, TOURNSEL, TRACKSEL, `State56Enter`; kind 2 (fade) from `State56Enter`, MEMOIRS, SCRIPT, TRACKSEL. `TransitionDraw`: elapsed = ClockNow(0) - start, clamped to the duration, ratio = `FixDiv(elapsed << 12, duration)`
into 0x80076650, reversed (4096 - ratio) when the result word is 1 (opening); kind 0 `TransitionBarsDraw`, kind 2 one full-screen `RectFill` whose grey = ratio x 255 / 4096 with mode byte 131 (ABR 2, subtract: fade to black), kind 1 nothing. After
the end (elapsed >= duration): result 0 and kind != 1 give a solid full-screen fill in the stored colour, then the phase byte counts down once per call (`TransitionActive` is true while it is not 0).

### 73.8 `RacerCreateFromDescriptor` 0x800346C8 `(desc, vehicleDesc, cpu, ghost)`

One heap block (`0x8004AB74`) of 0x404 bytes (the racer record) + the character model instance (size from the part count, +0x2E4) + optionally the vehicle instance (+0x2E8, `desc` of the second model, 0x80025DB0). The vehicle gets
rotation 1024 and scale 40 when the selector word 0x800682C4 is 8, scale 7577 when 32, scale 6144 otherwise (halved when `FeatureOn(10)`), up vector (0, 0, -4096) (0x80034878-0x80034920). Unless `ghost` (a3 != 0): a sprite node is created (`NodeCreate`
0x80026DF8, flags 16, parent [0x80065044]) with identity matrix, +102 = 73, scale field +84 = 1024, +112 = &racer +0x2EC, racer +0x30C / +0x310 (translation pointer) / +0x314 (matrix); the 8 words at 0x80068314 are copied to +0x2EC..+0x308. For
character 8 (DYNAMO, desc byte +24) an extra node of the part id 1 is added (`RacerPartNode`, +102 = 122, +108 byte -2). Then +0x334 / +0x336 = desc +24 / +26, `RacerFlagsClear`, +0x31C bit 0 = the cpu flag, +0x320 bit 30 = selector word & 0x53,
+0x370 = desc +16, words 0x338..0x354 cleared, instance +0x44 = 65 (selector & 0x13) / 75 (selector & 0x40) / 0. Caller `RacersCreate` (0x80036024). The node +0x30C is the sprite whose tint `RacerShadowTintUpdate` eases (`racer-physics.md` batch 73).

### 73.9 Overlay switching helpers

`OverlayAdvance` 0x800473B0 sends the event [0x80068A64] when it is not 255 (and clears it, returning 1) before it falls back to the overlay row event. `OverlayEventForce(kind)` 0x800479DC fills that word only while it is 255: kind 0 = event 14, kind 1 = event 15.
Rule table: state 5 (RESULTS) -14-> 3 (GAME): "restart the race"; no rule uses 15. `ResultsLeave` calls it with 0 in its restart branch (0x800C3728). `OverlaySwitchAllowed(state)` 0x80047A18 (caller `State56Update` 0x800A4644 with state 3): 0
without a pending request 0x80068A5A; the state rows 0x800688F8 (16 bytes) hold a group byte at +3 (0 boot, 1 INTRO / GAME / CHARSEL / TRACKSEL / TOURNSEL / SCRIPT / MEMOIRS, 2 PRERACE, 3 FRONTEND / RESULTS) and the overlay rows 0x800689B8 a
shift word at +0 (1 for PRERACE and RESULTS, else 0): the result is 1 when bit shift of the group byte of the given state is set, else 0 when the current state shares a group bit with it, else 1. What the group bits mean was not found.

### 73.10 Draw-order helpers

`OtViewportSet(slot, area, offset)` (0x800482C4) takes the draw area rect of the display env (word 0x80079250 pointer: x, y, w, h), builds offset = base + offset and area = base + area clipped to the base rectangle (negative start moved to the base and the
size reduced, overflow cut, negative size zeroed, 0x800483F8-0x800484C0), allocates two 12-byte primitives from the primitive buffer ([0x80068AFC], limit [0x80079254], counter 0x80068B00 += 2), fills them with 0x8004E814 (offset) and 0x8004E794 (area) and links both at the
head of the order table chain of the slot (word at table + 164 + 4 slot, 0x80048530-0x800485E0). `OtAreaSet(slot, area* or 0)` (0x80048600, callers 0x8009FEC8 and 0x800A07D4 of the POINT WIN banner) is the one-primitive variant without clipping.

### 73.11 Final list of what stays not understood (EXE) and why

* `Sprite3DTriangleAdd` 0x800213A8: consumer `Sprite3DEnd` is only described.
* `PathMarkValuesGet` 0x8002864C: data driven, one caller family (JAP objects) whose use of the output vector was not followed.
* `CdTaskField12Set` 0x8002C13C, `FileLoadStateInit` 0x8002FF0C: write-only, no reader exists.
* `PadPortSlotByte` 0x8002E920: the table is always 0 for reachable ports (?); the returned byte has no effect in the shipped build.
* `DescriptorFlagClear` 0x8002E970, `SectorHookStub` 0x8002E978: stubs of a removed feature, meaning of the flag unknown.
* `OverlaySwitchAllowed` 0x80047A18: meaning of the state group bits unproven.
* `PrimTemplateCopy` 0x80048940, `ColourScale7` 0x800489E8: SDK-side primitive helpers with unknown field roles.
* Not functions: 0x80042A54, 0x80043014 (fragments), 0x800298A0 (body of 0x80029890), 0x8001B1B0 (helper with caller-set registers), 0x80019E5C (unreferenced wrapper code inside the 596-byte area at 0x80019E54, which the tools see as one start).
* Open questions: what 0x8005404C does exactly beyond registering the font (batch 73 only read its two library calls); what the group bits of the overlay rows mean; whether the vector +124 of the JAP objects is a speed or a tilt;
  whether the two unreferenced data bytes of the CD descriptor flag exist in any retail path; the units of +0x138 (mass-like (?)).
