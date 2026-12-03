# Memory card (batch 50)

Read from the code only (no card data used). "(?)" = one reading, not confirmed. Layout and unlock
rules of the 1080-byte profile are in `save-data.md` (not repeated); menu overview in `menus-save.md`.
Segment `FRONTEND.BIN` is the overlay at 0x80084C48..0x8008E618; **all card traffic is in it** (no
call to any card function from GAME, TRACKSEL, TOURNSEL, CHARSEL, PRERACE, RESULTS, INTRO, SCRIPT or
MEMOIRS). The memory card menu is not MEMOIRS: the word 0x8008B544 found in the MEMOIRS image is a
different overlay's code at the same load address.

## 1. Library layer (EXE) and BIOS calls

The EXE links a memory card library of the SDK "libmcrd" family: asynchronous commands run by a state
machine (`0x80056068`, 51 states) ticked from a callback (`0x80056EF8`, registered with
`0x800555E8(7, cb)` at 0x80055C24), results read with a sync call. Names below are by role.

| Address | Role | Proof |
|---|---|---|
| `0x8004714C` (boot) | calls `0x80055B9C(1)` then `0x80055BCC()` at boot | 0x80047174, 0x8004717C |
| `0x80055B9C` MemCardInit | `InitCARD` (BIOS B0:4A at 0x80060638 via 0x8005EC70), `StartCARD` (B0:4B at 0x80060868 via 0x8005ED00) | 0x80055BA4, 0x80055BAC |
| `0x80055BCC` MemCardStart | clears the command table at 0x8007F790, registers the state machine callback | 0x80055BE0-0x80055C24 |
| `0x80055C3C` MemCardStop | waits for the command table to be idle, unregisters the callback | 0x80055C4C-0x80055C60 |
| `0x80055C7C` MemCardExist(slot) | starts command 1 (table +0 = 1, slot at +16) | 0x80055CA4-0x80055CB4 |
| `0x80056000` MemCardAccept(slot) | starts command 2 | 0x80056028-0x80056038 |
| `0x800564DC` MemCardReadData(buf, offset, size) | command 5; offset and size must be multiples of 128 | 0x80056540-0x8005654C (command 5 stored at table -20); the 128 tests at 0x80056524, 0x8005652C |
| `0x80056744` MemCardWriteData(buf, offset, size) | command 6; same 128 multiple tests | 0x8005678C-0x800567B4 |
| `0x80056310` MemCardOpen(slot, name, mode) | builds `"bu%x%x:" + name` (0x80056FA4 + strcat 0x8005437C), BIOS **open B0:32** (0x8005F528): first a probe open with mode 1, retried up to 5 times on event 2, then the real open with `mode \| 0x8000`; returns 0 = ok, else the event result (5 = file does not exist) or -1 if a file is already open | 0x80056370-0x80056470 |
| `0x80056498` MemCardClose | BIOS **close B0:36** (0x8005F538) | 0x800564BC |
| `0x80056C18` MemCardSync(mode, &cmd, &result) | mode 0 = wait until the command finished; else poll; returns the command and result words | 0x80056C48-0x80056D2C |
| `0x80056C04` MemCardCallback(fn) | stores the completion callback (0x8007F7D4), returns the old one; the game sets 0x8008C21C or 0 | 0x80056C04-0x80056C10, 0x8008B1A4, 0x8008D018 callers |
| `0x800569A8` MemCardGetDirentry(slot, pattern, dir, &count, offset, max) | `bu%x%x:` + pattern, BIOS firstfile / nextfile (via 0x8005F578, B0:43 at 0x8005F818); copies 40-byte entries | 0x80056A10-0x80056B98 |
| `0x80056D34` MemCardCreateFile(slot, name, blocks) | results 7 (full), 4, 6 (already exists), 0 | 0x80056D84-0x80056D94 |
| `0x80056E30` MemCardFormat(slot) | format (0x8005F828); returns 0 on success | 0x80056E64, 0x8008D054 |
| `0x80056EA4` | maps a BIOS event code to a result code | 0x80056A98, 0x80056E80 |
| `0x80056FA4` | writes `"bu"` + two digits: slot / 16 and slot % 16 + `":"` template at 0x8006483C `bu00:` | 0x80056FE4-0x80056FF4 |

`0x80056594` / `0x800567FC` (whole-file read / write by name with BIOS lseek B0:33, read B0:34, write
B0:35) are in the library but **never called** by the game. Unused BIOS raw-sector layer: `_bu_init`
(B0:50), card write sector (B0:4E), read (B0:4F) are used inside the library's create / format code
(0x8005F828, 0x8005FBF8).

**Slot codes.** The game addresses 8 card slots (two multitaps), code `c`: `c = 0..3` for port 1 slots
A-D, `c = 0x10..0x13` for port 2 slots A-D; the BIOS device is `bu<c/16><c%16>:`. The profile index of
a slot is `c` if `c < 16` else `c - 12` (0x8008B5D8..0x8008B650, 0x8008B8EC..0x8008B8FC, 0x80086E98..0x80086EB0), so
**profile p lives on the card in slot p** (p = 0..7). The list of slots to process is a zero-based array
of halfwords at FRONTEND 0x8008E478 ended by -1, read through the index 0x8008F808; the slot being
worked on is copied to 0x8008F7F8 (0x8008B5B4) and every card function reads it from there.

## 2. File on the card

Name `BESLES-01921-MANAICS` (FRONTEND 0x8008E460; "BESLES-01921" + the game's own misspelling),
device from the slot code, one block (8192 bytes: `(1080 + 512)` rounded up to 0x2000, `>> 13` = 1,
0x8008CB80-0x8008CB94).

| Card offset | Size | Content | Proof |
|---|---|---|---|
| 0x000 | 512 | **header** built in RAM at FRONTEND 0x8008F5F8 (memset 0 at 0x8008CD24) | 0x8008CD1C-0x8008CF14 |
| 0x000 | 2 | `'S' 'C'` (copied from 0x80084BF0) | 0x8008CD4C-0x8008CD64 |
| 0x002 | 1 | 0x11 = icon display flag (one static frame) | 0x8008CD68-0x8008CD6C |
| 0x003 | 1 | 1 = number of blocks | 0x8008CD70-0x8008CD74 |
| 0x004 | up to 64 | title `Micro Maniacs` (FRONTEND 0x8008E400) converted character by character to Shift-JIS by 0x8008C2D0 (tables 0x8008E410, 0x8008E41C); the rest of the header is zero | 0x8008CD78-0x8008CDC8 |
| 0x060 | 32 | icon palette (16 colours) copied from the 4-bit TIM at EXE 0x80015BFC (pointer 0x80015BF8; TIM id 0x10, flags 8) through 0x8005B298 | 0x8008CDD0-0x8008CE6C |
| 0x080 | 128 | icon image 16x16, 4 bits per pixel, from the same TIM through 0x8005B308 | 0x8008CE6C-0x8008CF10 |
| 0x200 | 1080 | the **profile** (`save-data.md`) | 0x8008CF9C-0x8008CFA8 |
| 0x638 (= 0x200 + 1080) | text | checksum as `"%x"` of the signed xor of the 1080 bytes (format string 0x80084BEC) + NUL, 2 to 9 bytes | 0x8008CCF8-0x8008CD0C |
| 0x640 on | up to 1152 - 1080 - 3 | **padding written from RAM**: the write length is `1080 + 3` rounded up to 128 = 1152, so the 72 bytes after the profile are copied from RAM, i.e. the checksum text (which overwrote the first bytes of the next profile's block) and then the following bytes of the next profile (0x8008CF14-0x8008CF24) | see 4 |

The file size set at creation is one block; only 512 + 1152 = 1664 bytes are written. The header is
never checked when loading: `SaveLoad` reads 1152 bytes at offset 512 (0x8008C720-0x8008C728), the
profile is the first 1080, the checksum text follows (0x8008C79C-0x8008C7A8). For a save editor: keep
the header bytes as they are, edit the profile at 0x200, recompute the checksum (xor of the 1080 bytes
as signed char, printed `%x`, only the first 2 characters are compared, `save-data.md`) and write it as
text at 0x638. The bytes after the checksum text are ignored by the loader.

## 3. Flows

### Boot: automatic load of profile 0 (the only automatic card access)
`FrontendUpdate` 0x80087540 runs a small state machine in the word 0x8008E284 (0x80087594-0x800875F8):
state 0 calls the probe `0x8008520C`: `MemCardExist(slot 0)` (0x80085238; the slot word 0x8008E2F8 is
never written, so it is **port 1 slot A**), sync; on result 3 (new card) `MemCardAccept` (0x8008529C);
on result 0 or 3 `MemCardGetDirentry(slot, "BESLES-01921-MANAICS", ..., max 1)` (0x80085318); if the
file is there the state becomes 2, then 3 and then **`SaveLoad(0x80065DBC, 1080)`** (profile 0,
0x800875E0-0x800875EC), state 4 = normal menus. Without a card, an unformatted card or no file the
state is left at 5 and nothing is loaded (the current screen stays MAIN MENU, 0x80085264).
No message is shown at boot.

### Poll while a card menu is open
LOAD GAME screen (resource 232, `0x8008E2A0`, items 44-51 = one per slot, item 52 = text 36 "LOAD ALL")
calls the per-frame poll `0x8008B19C` (registered at 0x80085EFC) and the entry `0x8008BC88`. One slot
at a time (index 0x8008F5E0, status bytes 0x8008E3AC[8]):

| Status | Meaning | Set by |
|---|---|---|
| 0 | no card / unknown: issue `MemCardExist` (0x8008B378) | 0x8008BD5C when result 1 |
| 1 | new card: issue `MemCardAccept` (0x8008B330) | callback 0x8008C21C, result 3 (0x8008C290) |
| 2 | ready: issue `MemCardGetDirentry` with the file name, max 1 (0x8008B290) | callback 0x8008C21C (0x8008C274, 0x8008C2A8) |
| 3 | formatted card **with** the game file (count != 0) | 0x8008B2CC |
| 4 | formatted card, no game file | 0x8008B2E0 |
| 5 | unformatted (result 4) | 0x8008BD98-0x8008BDB4 |
| 6 | invalid / damaged (result 2) | 0x8008BDB0 |

The completion callback `0x8008C21C` (registered through `MemCardCallback` at 0x8008B1AC) receives the
command (1 Exist, 2 Accept) and its result. Slot status texts: 206 "MEMORY CARD SLOT %s", 207
"CHECKING MEMORY CARD...", 208 "NO MICRO MANIACS GAME DATA FOUND", 209 "... FOUND", 225 "NO MEMORY CARDS
INSERTED".

### Load
`0x8008B390` (LOAD ALL, item 52) builds the list = every slot with status 3, in slot order, ends with
-1 (0x8008B3C4-0x8008B458); `0x8008BEF0` (items 44-51) builds a one-entry list from the item number
(item 44-47 -> slot 0-3, 48-51 -> slot 0x10-0x13; 0x8008BF20-0x8008BF54); both then put the worker screen
`0x8008E29C` in state 0xD2 (210). The worker `0x8008B828` runs once every 8 frames (counter 0x8008E3FC):
state 210 = `0x8008C84C` card check, then state 109 (0x6D) = `SaveLoad(profile buffer, 1080)`
(0x8008B924) into the profile of that slot, next list entry, state 210 again; at the end of the list
`0x8008C3E0(-1)` shows text 143 "DATA LOADED OK".

`SaveLoad` 0x8008C668 (profile buffer, 1080): rounds the size to 1152, allocates a temporary buffer
(0x8004AB74), `MemCardAccept` (0x8008C6B0), `MemCardOpen(slot, name, 1)`, `MemCardReadData(buf, 512,
1152)`, sync, close; **any failure of the open or of the sync, or a wrong checksum, ends in
`0x8008C3E0(-5)`** (0x8008C7B4); on success copies the 1080 bytes (0x8008C7C8), calls
`ProfileApplyFeatures(slot word)` (0x8008C7D8), clears profile byte +0x42C (0x8008C7EC) and, **only when
the destination is profile 0**, copies the 20 option bytes saved at the start of the profile back to
state +0x39C..+0x3AF (0x8008C7F0-0x8008C818: the 20 bytes at the start of profile 0, 0x80065DBC, go to 0x80065DA8) and calls 0x80084F40.

### Save: prompt, worker, file creation
When is a save offered? (i) A race result sets the profile dirty byte +0x42C = 1 and state +8 bit 20:
`ProgressSet` call at RESULTS 0x800C4408 then 0x800C4410-0x800C4444 (circuit won, `ResultsDecide`), and
a new best time at RESULTS 0x800C3B10-0x800C3B40 (`0x800C3A24`). The profile is player +0x4A (0x800C3AE0).
(ii) Starting any race mode in FRONTEND (`0x80084C48`) **clears the dirty byte of the 8 profiles**
(0x80084CE4), so only progress made since the last visit of the menu can be pending.
(iii) `FrontendEnter` 0x80086D4C, if state +8 bit 20 is set (0x80086DD8-0x80086DE0): for each profile p
with dirty byte set (0x80086E64) and not yet in the per-profile flag table 0x8008EA08, marks it and
appends its slot code to the list (0x80086E70-0x80086EB4), ends the list with -1, puts the cursor on the
prompt `0x8008E2B8` ("SAVE MICRO MANIACS DATA TO MEMORY CARD IN SLOT %s?", text 242) and clears bit 20
(0x80086F04-0x80086F34). So the prompt appears when the player comes back to the FRONTEND after a
race, **not during the race flow** (TRACKSEL / RESULTS never save). There is **no autosave**: every
write is behind a YES. The manual path is the same prompt reached from the card menu (?).

Prompt `0x8008E2B8` (items 33 YES = `0x8008BDF4`, 34 NO = `0x8008BE84`, registered 0x800863B8, 0x800863E4):
YES clears the "overwrite confirmed" byte 0x8008F478, and puts the worker screen `0x8008E298` in
state 210 (0x8008BE30-0x8008BE60); NO moves to the next list entry, or back to the main menu
(`0x8008E288`) at the end of the list (0x8008BEB4-0x8008BECC; the branch for "more entries" goes to
`0x8008E29C` (?), not understood).

Save worker `0x8008B544` (callback of `0x8008E298`, registered 0x80086730), once every 8 frames
(0x8008B594; counter 0x8008E3FA):
- state 210 (0xD2): card check `0x8008C84C`; if the screen is still the worker's own, state 110 (0x6E)
  and **`SaveWriteNew(profile buffer, 1080)`** (0x8008B674);
- state 110 (0x6E): card check again, copy the 20 bytes of options state +0x39C..+0x3AF to
  state +0x3B0 = the **start of profile 0** (0x8008B6D4-0x8008B6F8), then **`SaveWrite(profile buffer,
  1080)`** (0x8008B714); on success clear the dirty byte (0x8008B758), next list entry, state 210; at the
  end `0x8008C3E0(-2)` = text 144 "DATA SAVED OK" (0x8008B788);
- state 111 (0x6F): `MemCardFormat` through `0x8008D044` (0x8008B7BC), then state 210 with the format
  progress timer 0x8008E3B4 = 100 (0x8008B7C8). Who selects state 111: the YES item of the unformatted
  prompt `0x8008E290` (confirm callback `0x8008C098`, 0x80086568) (?).

`SaveWriteNew` 0x8008C918 (name is misleading) **does not write the data**: it computes the checksum
text into RAM (as `SaveWrite`), builds the 512-byte header, then `MemCardOpen(slot, name, 2)`, sync,
close. Open result 5 (file missing) -> `MemCardCreateFile(slot, name, 1 block)` (0x8008CBF4); create
result 7 -> `0x8008C3E0(7)` "card full" (0x8008CC0C). If the file exists and the overwrite byte
0x8008F478 is 0, it opens the prompt `0x8008E28C` ("OVERWRITE PREVIOUS MICRO MANIACS DATA ON ... SLOT %s?",
text 105, draw `0x8008BB44`, YES = `0x8008D080`, 0x8008CC30-0x8008CC48). `0x8008D080` sets 0x8008F478 = 1 and
puts the worker back in state 110 (0x8008D080-0x8008D0AC). Create result 0 or 6 clears the byte; any
other error -> `0x8008C3E0(-6)`.

`SaveWrite` 0x8008CC9C: runs the card check `0x8008C84C` (0x8008CCC8); builds the checksum text at
`buffer + 1080` and the header; `MemCardOpen(slot, name, 2)` (0x8008CF34); nonzero -> sync, close, sync,
`0x8008C3E0(-6)` (0x8008CF68); else `MemCardWriteData(header, 0, 512)` (0x8008CF84), sync (result ignored),
`MemCardWriteData(buffer, 512, 1152)` (0x8008CFA4), sync; **a nonzero result of the second sync gives
`0x8008C3E0(-6)`** (0x8008CFBC-0x8008CFCC); close.

### Card check `0x8008C84C` and unformatted card
`MemCardSync`, `MemCardExist(slot)` (0x8008C870), sync; result 0 or 3 continues: `MemCardAccept`,
sync, and **result 4 (unformatted) puts the cursor on the prompt `0x8008E290`** ("MEMORY CARD IN SLOT %s IS
UNFORMATTED. DO YOU WANT TO FORMAT?", text 104) via `MenuSetCursor` (0x8008C8F4) and makes it the current
screen (0x8008C904); any other result calls `0x8008C3E0(result)`. Format: `0x8008D04C` calls
`MemCardFormat(slot)`; nonzero -> `0x8008C3E0(-7)`. Text 111 "FORMATTING ..." and 243 "FORMAT OK" belong to
the progress screens (`0x8008BFA4`, `0x8008C148`, not read).

## 4. Error handling: `0x8008C3E0(code)`

Shows a message in the menu screen: stores the screen handle `0x8008E288` (MAIN MENU) in the object
`0x8008E294`+88 as return target, then a jump table at FRONTEND 0x80084BB0 indexed by `code + 7`
(0x8008C3F4-0x8008C424). Texts (English block, EXE 0x80010014) and the table values read at 0x80084BB0:

| Code | Source | Text (id) |
|---|---|---|
| 1 | sync result "no card" | 103 NO MEMORY CARD FOUND IN MEMORY CARD SLOT %s |
| 4 | sync result "unformatted" | 104 ... IS UNFORMATTED. DO YOU WANT TO FORMAT? |
| 6 | result "already exists" | 105 OVERWRITE PREVIOUS MICRO MANIACS DATA ... |
| 7 | create result "full" | 106 THE MEMORY CARD ... IS FULL. INSERT A MEMORY CARD WITH AT LEAST %s FREE MEMORY CARD BLOCK |
| 0, 2, 3, 5, -3 | other results | 240 THE MEMORY CARD IN MEMORY CARD SLOT %s IS DAMAGED. |
| -1 | load done | 143 DATA LOADED OK |
| -2 | save done | 144 DATA SAVED OK |
| -4 | card removed while a screen waits (0x8008BB44 calls `0x8008C3E0(-4)`) | 166 MEMORY CARD REMOVED |
| -5 | load failed (open / read / checksum) | 169 LOAD ERROR. PLEASE CHECK MEMORY CARD AND TRY AGAIN |
| -6 | save failed | 170 SAVE ERROR. PLEASE CHECK ... |
| -7 | format failed | 171 FORMAT ERROR. PLEASE CHECK ... |

`%s` is the slot name from `0x8002F860(slot)` (?). A corrupt file (wrong checksum) is reported as
"LOAD ERROR", not "DAMAGED". A file whose size is wrong is not detected.

## 5. Facts a save editor / port needs

- Card file name `BESLES-01921-MANAICS` (region PAL SLES-01921), 1 block, header "SC", 0x11, 1.
- One file = **one player's profile**; the game saves one file per active player's card slot and loads
  slot by slot. Boot loads only port 1 slot A into profile 0 (this carries the options).
- The saved profile 0 has the live options in its first 20 bytes; the profiles 1-7 have whatever
  `ProfilesReset` copied there (`save-data.md`).
- No version field, no magic check on load, checksum text = only 2 characters compared.
- For a port: the card API can be replaced by a file per slot (name, 1664 bytes: 512-byte header,
  1152 bytes data); the required behaviours are: Exist/Accept results 0/3 = present, 1 = none,
  2 = invalid, 4 = unformatted; GetDirentry count; create result 7 = full; read/write offsets and
  sizes multiples of 128.

## 6. Quirks seen in the code

- `SaveLoad` and `SaveWrite*` write the checksum text at `buffer + 1080`, i.e. over the first bytes of the
  **next profile's** RAM block (profile 7: over the 9 bytes after it): saving profile p changes the
  options bytes of profile p+1 in RAM (0x8008CCF8-0x8008CD0C). Not checked in game (?).
- `SaveLoad` calls `ProfileApplyFeatures` with the **slot code** (0x8008C7D8, argument `lh 0x8008F7F8`),
  while the function takes a profile index: for the slots 0x10-0x13 this reads 16-19, outside the 8
  profiles (?).
- The result of the header write in `SaveWrite` is not checked.

## 7. Open questions

1. Meaning of the mode halfword 0x8008F5E2 and of the status word 0x8008E288/0x8008E294 plumbing in
   `0x8008C3E0`.
2. Which items open the LOAD / SAVE card screens from the main menu (screen 35 "LOAD ... FROM MEMORY
   CARD?" `0x8008E2C0`, screen 232), and whether the save prompt can be reached other than after a race.
3. Callback `0x8008BE84` (NO): its "more entries" target `0x8008E29C` is the load worker; intent unclear.
4. The `0x8008C098` format-YES callback and the progress screens `0x8008BFA4`, `0x8008C148`.
5. State machine `0x80056068` (51 states) read at the call level only; BIOS raw sector code
   (0x8005F828, 0x8005FBF8) not read.
6. The effect of the checksum overwrite and of the slot-code argument (see 6) in a running game.
