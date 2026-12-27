# Functions that stay in their original form, one by one

Why each of these is not rewritten in C. The reason is a judgement: disagree with a line by showing that its path is wrong.

Reasons: W = holds the main loop of the game and never returns; S = Sony's own library linked into the overlay; M = another option package of the project replaces it; B = second half of a function that is in C already (the row is on the entry address). Since batch 72 it is no reason any more that a function runs from an interrupt, waits for one, shares its address with another screen's function or is empty.
| Function | Module | Reason | Path |
|---|---|---|---|
| 0x800859A8 DecDCTvlcSize | INTRO | S | libpress (film and picture decoder) |
| 0x800859D8 DecDCTvlc | INTRO | S | libpress (film and picture decoder) |
| 0x80085D28 DecDCTReset | INTRO | S | libpress (film and picture decoder) |
| 0x80085D5C DecDCTin | INTRO | S | libpress (film and picture decoder) |
| 0x80085DD8 DecDCTout | INTRO | S | libpress (film and picture decoder) |
| 0x80085E1C DecDCToutCallback | INTRO | S | libpress (film and picture decoder) |
| 0x80085E40 MdecResetMode | INTRO | S | libpress (film and picture decoder) |
| 0x80085F30 MdecInStart | INTRO | S | libpress (film and picture decoder) |
| 0x80085FC0 MdecOutStart | INTRO | S | libpress (film and picture decoder) |
| 0x8008604C MdecInSync | INTRO | S | libpress (film and picture decoder) |
| 0x800860E0 MdecOutSync | INTRO | S | libpress (film and picture decoder) |
| 0x80086174 MdecStatus | INTRO | S | libpress (film and picture decoder) |
| 0x8008618C MdecTimeout | INTRO | S | libpress (film and picture decoder) |
| 0x80087B58 MdecVlcTableBuild | TOURNSEL | S | libpress (film and picture decoder) |
| 0x80087C48 MdecInit | TOURNSEL | S | libpress (film and picture decoder) |
| 0x80087C7C MdecInDma | TOURNSEL | S | libpress (film and picture decoder) |
| 0x80087CF8 MdecOutDma | TOURNSEL | S | libpress (film and picture decoder) |
| 0x80087D18 MdecCallbackSet | TOURNSEL | S | libpress (film and picture decoder) |
| 0x80087D3C MdecReset | TOURNSEL | S | libpress (film and picture decoder) |
| 0x80087E2C MdecDmaStartIn | TOURNSEL | S | libpress (film and picture decoder) |
| 0x80087EBC MdecDmaStartOut | TOURNSEL | S | libpress (film and picture decoder) |
| 0x80087F48 MdecInSync | TOURNSEL | S | libpress (film and picture decoder) |
| 0x80087FDC MdecOutSync | TOURNSEL | S | libpress (film and picture decoder) |
| 0x80088070 MdecStatusRead | TOURNSEL | S | libpress (film and picture decoder) |
| 0x80088088 MdecTimeoutReset | TOURNSEL | S | libpress (film and picture decoder) |
| 0x80088108 MdecVlcDecode | TOURNSEL | S | libpress (film and picture decoder) |
| 0x80088458 MdecHeaderRead | TOURNSEL | S | libpress (film and picture decoder) |
| 0x80088468 MdecVlcSizeSet | TOURNSEL | S | libpress (film and picture decoder) |
| 0x800884B0 ScriptDecDCTvlcSize | SCRIPT | S | libpress (film and picture decoder) |
| 0x800884E0 ScriptDecDCTvlc | SCRIPT | S | libpress (film and picture decoder) |
| 0x80088830 ScriptDecDCTReset | SCRIPT | S | libpress (film and picture decoder) |
| 0x80088864 ScriptDecDCTin | SCRIPT | S | libpress (film and picture decoder) |
| 0x800888E0 ScriptDecDCTout | SCRIPT | S | libpress (film and picture decoder) |
| 0x80088900 ScriptDecDCTinCallback | SCRIPT | S | libpress (film and picture decoder) |
| 0x80088924 ScriptDecDCToutCallback | SCRIPT | S | libpress (film and picture decoder) |
| 0x80088948 ScriptMdecResetMode | SCRIPT | S | libpress (film and picture decoder) |
| 0x80088A38 ScriptMdecInStart | SCRIPT | S | libpress (film and picture decoder) |
| 0x80088AC8 ScriptMdecOutStart | SCRIPT | S | libpress (film and picture decoder) |
| 0x80088B54 ScriptMdecInSync | SCRIPT | S | libpress (film and picture decoder) |
| 0x80088BE8 ScriptMdecOutSync | SCRIPT | S | libpress (film and picture decoder) |
| 0x80088C7C ScriptMdecStatus | SCRIPT | S | libpress (film and picture decoder) |
| 0x80088C94 ScriptMdecTimeout | SCRIPT | S | libpress (film and picture decoder) |
| 0x8008F748 MdecVlcTableBuild | TRACKSEL | S | libpress (film and picture decoder) |
| 0x8008F838 MdecInit | TRACKSEL | S | libpress (film and picture decoder) |
| 0x8008F86C MdecInDma | TRACKSEL | S | libpress (film and picture decoder) |
| 0x8008F8E8 MdecOutDma | TRACKSEL | S | libpress (film and picture decoder) |
| 0x8008F908 MdecCallbackSet | TRACKSEL | S | libpress (film and picture decoder) |
| 0x8008F92C MdecReset | TRACKSEL | S | libpress (film and picture decoder) |
| 0x8008FA1C MdecDmaStartIn | TRACKSEL | S | libpress (film and picture decoder) |
| 0x8008FAAC MdecDmaStartOut | TRACKSEL | S | libpress (film and picture decoder) |
| 0x8008FB38 MdecInSync | TRACKSEL | S | libpress (film and picture decoder) |
| 0x8008FBCC MdecOutSync | TRACKSEL | S | libpress (film and picture decoder) |
| 0x8008FC60 MdecStatusRead | TRACKSEL | S | libpress (film and picture decoder) |
| 0x8008FC78 MdecTimeoutReset | TRACKSEL | S | libpress (film and picture decoder) |
| 0x8008FCF8 MdecVlcDecode | TRACKSEL | S | libpress (film and picture decoder) |
| 0x80090048 MdecHeaderRead | TRACKSEL | S | libpress (film and picture decoder) |
| 0x80090058 MdecVlcSizeSet | TRACKSEL | S | libpress (film and picture decoder) |
| 0x80038F3C RacerApplyTuning | EXE | M | the option mmr.race (mmr_race.c) puts its own function here to change the speed of the computer racers |
| 0x80019CC0 FixMul | EXE | M | the option mmr.tuning (mmr_tuning.c) puts its own function here to change the gravity (first argument 6021) |
| 0x80042C24 PlayerCharacterOpen | EXE | M | the option mmr.unlocks (mmr_unlocks.c) puts its own function here: characters open for the computer players |
| 0x80042D5C CharacterOpen | EXE | M | the option mmr.unlocks (mmr_unlocks.c) puts its own function here: every character open |
| 0x800430E0 CircuitOpen | EXE | M | the option mmr.unlocks (mmr_unlocks.c) puts its own function here: every circuit open |
| 0x8002334C CameraPresetSelect | EXE | M | the option mmr.camera (mmr_camera.c) puts its own function here: chase camera for one player |
| 0x80088578 TrackselGridCellDraw | TRACKSEL | B | second half of 0x80088568, which is in C as b60a_grid_cell; nothing calls it by itself |
| 0x800891BC MenuPromptFrameDrawBody | FRONTEND | B | second half of MenuPromptFrameDraw, which is in C; nothing calls it by itself |
| 0x800B3CFC AttackLevelCap3 | GAME | B | one case of the two jump tables of RacerChargeLevelCap (0x80085710, 0x80085728), which is in C; nothing else reaches it |
| 0x800472DC main | EXE | W | main loop: calls GameLoop, which holds the whole game and never returns |
| 0x80047490 GameLoop | EXE | W | main loop: one pass per frame, for as long as the game runs; never returns |
