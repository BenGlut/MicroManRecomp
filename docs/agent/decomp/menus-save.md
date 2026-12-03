# Menus and save data (read in batch 8)

## Front-end states

The menus are separate overlays run by the state table (`game-structure.md`): FRONTEND (row 1,
main menu, options, memory card), CHARSEL (row 5, character select), TRACKSEL (row 6, circuit
select), TOURNSEL (row 7, tournament select), PRERACE / RESULTS (slot 1, around a race),
SCRIPT (row 8, character videos and the ending), MEMOIRS (row 9). Their texts are plain
strings in the EXE (memory card messages in five languages, 0x800101CA..0x80015B6C) and in
each overlay ("START - %s", "SELECT - %s", "MODE : %s").

## Save data

| What | Where |
|---|---|
| Memory card file | `BESLES-01921-MANAICS` (FRONTEND data 0x8008E460; the misspelling is the game's) |
| Header | 512 bytes built in FRONTEND 0x8008F5F8: title "Micro Maniacs" (0x8008E400) turned to Shift-JIS with the table at 0x8008E410, icon |
| Data | 1080 bytes per save slot from EXE 0x80065DBC + 1080 * slot, i.e. the game state block 0x80065A0C + 0x3B0 |
| Writer | `SaveWrite(buffer, length)` FRONTEND 0x8008CC9C: xor checksum appended as text, header at card offset 0, data at 512 (0x80056744 = card write at an offset); `SaveWriteNew` 0x8008C918 creates the file first (?) |
| Reader | `SaveLoad(profile, length)` FRONTEND 0x8008C668 |
| Caller | `CardSaveWorker` FRONTEND 0x8008B544: before saving it copies the options (state +0x39C..+0x3AC, 20 bytes) to the start of the save block (+0x3B0..+0x3C0) |

The 1080 bytes are one player profile (8 in RAM, one per player): layout, checksum and the
unlock rules are in `save-data.md`.
