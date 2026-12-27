# Functions that stay in their original form, one by one

Why each of these is not rewritten in C. The reason is a judgement: disagree with a line by showing that its path is wrong.

Reasons: W = holds the main loop of the game and never returns; M = another option package of the project replaces it; B = second half of a function that is in C already (the row is on the entry address). Since batch 72 it is no reason any more that a function runs from an interrupt, waits for one, shares its address with another screen's function or is empty.
| Function | Module | Reason | Path |
|---|---|---|---|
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
