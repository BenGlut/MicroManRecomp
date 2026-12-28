# Functions that stay in their original form, one by one

Why each of these is not rewritten in C. The reason is a judgement: disagree with a line by showing that its path is wrong.

Reasons: W = holds the main loop of the game and never returns; B = second half of a function that is in C already (the row is on the entry address). Since batch 72 it is no reason any more that a function runs from an interrupt, waits for one, shares its address with another screen's function, is empty, or is also replaced by an option package.
| Function | Module | Reason | Path |
|---|---|---|---|
| 0x80088578 TrackselGridCellDraw | TRACKSEL | B | second half of 0x80088568, which is in C as b60a_grid_cell; nothing calls it by itself |
| 0x800891BC MenuPromptFrameDrawBody | FRONTEND | B | second half of MenuPromptFrameDraw, which is in C; nothing calls it by itself |
| 0x800B3CFC AttackLevelCap3 | GAME | B | one case of the two jump tables of RacerChargeLevelCap (0x80085710, 0x80085728), which is in C; nothing else reaches it |
| 0x800472DC main | EXE | W | main loop: calls GameLoop, which holds the whole game and never returns |
| 0x80047490 GameLoop | EXE | W | main loop: one pass per frame, for as long as the game runs; never returns |
