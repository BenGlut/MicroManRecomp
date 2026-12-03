# The largest functions not yet understood (batch 53)

Method: every function of EXE (below 0x80049000), GAME, FRONTEND, CHARSEL, TRACKSEL, PRERACE, RESULTS,
INTRO, SCRIPT, TOURNSEL and MEMOIRS whose level is missing, `named` or `described` was ranked by size
(instructions between a start and the next start, `tools/re/describe.py`). Four entries of 17000-19000
"instructions" (INTRO 0x80086218, TRACKSEL 0x8009008C, TOURNSEL 0x80088498, SCRIPT 0x80088D20) are the
data tails of their overlays, not code, and are left out. "(?)" = inferred. Counters:
`understood` = role established from the code; `described` = only what the code touches (better notes).

## 1. Ranked list (top 40)

| # | Instr. | Segment | Address | Name | Level |
|---|---|---|---|---|---|
| 1 | 1099 | EXE | `0x8001CFB4` | (no entry) | missing |
| 2 | 980 | GAME.BIN | `0x80095440` | (no entry) | missing |
| 3 | 785 | PRERACE.BIN | `0x800C7098` | (no entry) | missing |
| 4 | 722 | GAME.BIN | `0x800915C8` | RacerKnockAnimUpdate | named |
| 5 | 665 | EXE | `0x8001E0E0` | (no entry) | missing |
| 6 | 642 | EXE | `0x8001B6A0` | PolysTransform | named |
| 7 | 640 | TRACKSEL.BIN | `0x8008B2A0` | (no entry) | missing |
| 8 | 626 | GAME.BIN | `0x8009CC74` | (no entry) | missing |
| 9 | 602 | GAME.BIN | `0x800A4A60` | (no entry) | missing |
| 10 | 598 | EXE | `0x8003B7E0` | (no entry) | missing |
| 11 | 597 | GAME.BIN | `0x80099CE4` | PickupsDraw | described |
| 12 | 595 | PRERACE.BIN | `0x800C3E34` | (no entry) | missing |
| 13 | 586 | EXE | `0x800315F4` | (no entry) | missing |
| 14 | 556 | EXE | `0x80043EFC` | VibrationFrame | described |
| 15 | 544 | EXE | `0x8001C330` | CellPolysCollect | named |
| 16 | 542 | GAME.BIN | `0x8008D2BC` | SegmentVsBox | named |
| 17 | 540 | GAME.BIN | `0x800A99E4` | (no entry) | missing |
| 18 | 520 | GAME.BIN | `0x800A5F10` | (no entry) | missing |
| 19 | 500 | FRONTEND.BIN | `0x80087540` | FrontendUpdate | described |
| 20 | 484 | TRACKSEL.BIN | `0x8008A1B8` | (no entry) | missing |
| 21 | 477 | EXE | `0x800253D8` | (no entry) | missing |
| 22 | 471 | TRACKSEL.BIN | `0x8008EE00` | (no entry) | missing |
| 23 | 461 | TRACKSEL.BIN | `0x8008D8F4` | (no entry) | missing |
| 24 | 436 | EXE | `0x80036BE8` | (no entry) | missing |
| 25 | 433 | TRACKSEL.BIN | `0x8008E248` | TrackselUpdate | described |
| 26 | 424 | PRERACE.BIN | `0x800C5150` | (no entry) | missing |
| 27 | 419 | TRACKSEL.BIN | `0x8008972C` | (no entry) | missing |
| 28 | 413 | GAME.BIN | `0x800949B0` | (no entry) | missing |
| 29 | 412 | GAME.BIN | `0x800A88DC` | (no entry) | missing |
| 30 | 409 | TRACKSEL.BIN | `0x8008A948` | (no entry) | missing |
| 31 | 405 | MEMOIRS.BIN | `0x8008FAB0` | (no entry) | missing |
| 32 | 402 | EXE | `0x80032A10` | ShapePushOut | named |
| 33 | 392 | EXE | `0x8002D1D8` | (no entry) | missing |
| 34 | 383 | GAME.BIN | `0x800A8F4C` | (no entry) | missing |
| 35 | 381 | EXE | `0x8002F180` | RaceSetup | described |
| 36 | 377 | PRERACE.BIN | `0x800C678C` | (no entry) | missing |
| 37 | 374 | PRERACE.BIN | `0x800C5C8C` | (no entry) | missing |
| 38 | 372 | GAME.BIN | `0x800A075C` | (no entry) | missing |
| 39 | 364 | GAME.BIN | `0x800B4E84` | (no entry) | missing |
| 40 | 341 | TRACKSEL.BIN | `0x8008643C` | (no entry) | missing |

Read in this batch (the rest of the list is open; several of them are already covered at call level by
the area docs, for instance `PolysTransform` and `CellPolysCollect` in `drawing.md`, `SegmentVsBox` in
`collisions.md`, `ShapePushOut` in `racer-physics.md`, `RaceSetup` in `tournament.md`, `TrackselUpdate` in
`tracksel.md`, `FrontendUpdate` in `frontend.md`): MEMOIRS.BIN as a whole (all of its code functions),
PRERACE 0x800C64A8 / 0x800C678C / 0x800C6D78 / 0x800C7098 / 0x800C5150 at call level, `RacerModelTilt`,
FRONTEND 0x8008A710 / 0x8008A834, `CameraSwingToZone` 0x80097134 and the blend it feeds, RESULTS
0x800C4D84 / 0x800C4BC8, and the race effect draw callbacks 0x80095440, 0x800A4A60, 0x800A88DC, 0x800A8F4C
(placed in the effect table).

## 2. MEMOIRS.BIN (overlay row 9): the journal of Dr. Minimizer

The overlay holds the text of a short "journal" (a letter by Dr. Minimizer, 3 pages) and **12 character
entries** (one per character), each in 5 languages, with a data sheet per character. The overlay's
sprite sheet and 9 sounds are in `MEMOIRS.MNG` (`sound.md`). No music call (`sound.md`).

### 2.1 Screen state

| Word | Meaning | Proof |
|---|---|---|
| `0x80090C10` (s16) | selected entry: 0 = the letter, 1..12 = character `n - 1` | `0x80090270` (entry > 0 draws the panel), `0x8008F6A8` (`CharacterName(entry - 1)`) |
| `0x80090C12` (s16) | text page of the entry (page = 14 lines) | `0x800902C0` input, `0x8008F920` (lines skipped = page x 14, 0x8008F928-0x8008F934) |
| `0x80090C14` (s16) | highest page reached so far (grows by one when the last line of the page was drawn and text remains) | `0x8008F9C4-0x8008F9E4`, `0x80090510` (down is allowed while page < this) |
| `0x80090C16` (u8) | page-change transition of the cover rectangle: 0 idle, 2 cover rising (+24 per frame to 255, then the pending entry and page are installed and the state becomes 1), 1 cover falling (-24 per frame, back to 0) | `0x80090130`, `0x80090180`, `0x80090188` |
| `0x80090C17` (u8) | transition brightness / alpha, steps of 24 up to 255 | `0x800901A0-0x800901DC`, `0x8009021C-0x80090254` |
| `0x80090C18`, `0x80090C1A` (s16) | entry and page waiting for the end of the fade | `0x800901E4-0x80090208`, written by `0x800902C0` |

### 2.2 Functions

| Address | Role | Level | Proof |
|---|---|---|---|
| `0x80090104` `MemoirsDraw` | the per-frame screen callback: builds a full-screen rectangle (colour = fade byte), runs the transition (cover rising +24 per frame up to 255, swaps in the pending entry and page, then falls back to 0), then calls the panel (`0x8008F608`) and portrait (`0x8008FAB0`) routines when entry > 0, else the letter (`0x8008F2F8`) | understood | `0x80090270-0x80090288`, `0x800901A0-0x80090208` |
| `0x800902C0` `MemoirsInput` | menu item callback, `[a1 + 4]` is the pad event: 1 and 4 = previous / next **unlocked** entry (loop 12 -> 0, test `CharacterOpen(c - 1)` `0x80042D5C`, entry 0 always allowed); 0 = page up, and at page 0 steps to the previous entry and jumps to its last page (`0x800906C8`); 3 = page down, or the next entry when the last page is reached; every change starts the fade (state 2) and plays sound 6 | understood | `0x80090338-0x80090374` (dispatch), `0x8009037C-0x800903E0`, `0x80090454-0x800904E0`, `0x800904E8-0x80090588` |
| `0x8008F608` `MemoirsEntryPanel` | data sheet and text of entry n: "SUBJECT n" (text 235, format `%s %d` at 0x8008EF80), NAME (176) = `CharacterName(n - 1)`, AGE (177), WEIGHT (178) with "%d GRAMS" (180), HEIGHT (179) with "%d MM" (181) from 12 records of three s16 at **0x80090F8C** `{age, weight in grams, height in mm}` (age < 0 prints UNKNOWN, text 182; one entry has it). Then the body text: pointer `0x80090E9C[(n - 1) * 5 + language]` (language word `0x80065DB0`), cut into lines of at most 37 characters by `0x800905A4`, 10 pixels apart from y = 98 while y < 238, skipping `page x 14` lines. When `0x800433D0(n - 1) == 1` shows "PLAY ENDING" (236) at (390, 220) with a button sprite | understood | `0x8008F64C-0x8008F6E4`, `0x8008F710-0x8008F8C4`, `0x8008F8F4-0x8008F9B0`, `0x8008FA00-0x8008FA7C`; strings read from the text table (ids 175-182, 235, 236) |
| `0x8008F2F8` `MemoirsLetterPage` | entry 0 (the letter): picks one of 5 language tables of line pointers (`0x80090C1C`, `0x80090C9C`, `0x80090D20`, `0x80090DA0`, `0x80090E1C`, chosen by `0x80065DB0`; index 0 and unknown values use `0x80090C1C`), skips to the page-th `|` section, draws lines every 10 pixels (`^` = blank line, `|` ends the page), and sets the highest-page word when the next section exists. A 4 x 4 grid of 64-pixel sprites scrolls behind it (modulo arithmetic on the clock words 0x80079268 / 0x8007925A) | understood (text part), the backdrop animation only described | `0x8008F4D0-0x8008F5DC`, `0x8008F3CC-0x8008F458`; delimiter bytes 0x7C and 0x5E at `0x8008F4FC`, `0x8008F548-0x8008F550` |
| `0x800905A4` `WordWrapLine` | `(text, out, max)`: skips leading spaces, copies up to `max` characters stopping at a line feed (10), breaking back to the last space when the line is full; returns the pointer to the rest, 0 at the end of the text | understood | `0x800905A8-0x80090628` |
| `0x800906C8` `MemoirsPageCount` | `(entry)`: runs `WordWrapLine` over the entry's text and counts 14-line pages; returns the index of the last page (2 for entry 0, which has no pointer table walk). Caveat: when the line count is an exact multiple of 14 it may return one page too many (?) | understood | `0x800906E8`, `0x80090720-0x80090748` |
| `0x8008FAB0` portrait | draws the selected entry's portrait and frame sprites from the screen sprite sheet (28-byte records, portrait at `+1456 + 28 x entry`, frame parts `+420`, `+448`, `+476`, `+504 x4`, per-entry (x, y) pairs copied to the stack from data at 0x8008EFxx) | described | `0x8008FD6C-0x8008FEE8`, `0x8008FF20-0x8008FFD4` |
| `0x8008F030` | the button icons of the screen: switch on the item kind `[a1 + 4]` 0-4, sprites at x = 372 / 400 / 420 / 464 / 484 y = 196, brightness 250 when highlighted, else 140 (entry 0) or 80 | described | `0x8008F050-0x8008F150` |
| `0x8008F168` | selection handler: sound 6/8, fade, and (call level) a `ScriptRequest` with the selected entry, return row 9 (`intro-script.md`, 6.1) | described | `0x8008F168-0x8008F2F4` |
| `0x80090770` | builds the screen: menu with 5 toggle items sharing the draw and input callbacks, cursor on item 3, fade, sound 3 | described | `0x80090770-0x800909A8` |

### 2.3 `0x800433D0` `CharacterEndingUnlocked(c)` (EXE)

Temporarily sets player 0's character (`state + 0x24`) to `c`, then for each of 8 profiles and the 4
circuits 28-31 asks `ProgressGet(circuit, profile, 0, mode)` for modes 2, 0 and 3 (CHALLENGE, VS,
TIME-TRIAL) and returns 1 as soon as bit 0 of any answer is set, else 0; restores the character (and the
word at `0x80065A30`). Proof: loop `0x8004341C-0x800434B4`, restore `0x800434B8-0x800434C4`; used by
`0x8008FA00` to offer "PLAY ENDING". Level: understood (the role is shown by its single use; what bit 0 of
the progress flag means is `save-data.md`, "won").

## 3. FRONTEND profile / slot list callbacks

| Address | Role | Level | Proof |
|---|---|---|---|
| `0x8008A834` | select callback of the slot list items (menu item ids 44-51): stores `item - 44` in `0x8008F7F8` (the card slot being worked on, `memcard.md` 1) and copies the word `0x8008E2AC` to `0x8008F470` | understood | `0x8008A834-0x8008A854`; `0x8008F7F8` is read by every card function (`0x8008C6A8`...) |
| `0x8008A710` | draw callback of the same items: slot = `item - 44`; when `0x8002E720(slot)` (halfword +2 of the table 0x800764E8) is 2 the row is hidden (`item + 0xC = 0`, nothing drawn), else `item + 0xC = 255` and the label is built with `%s %s` (0x80084B94) from text 239 "CONTROLLER PORT" and `0x8002F860(slot, 0)` (the slot name), and the row is placed at y = 56 + 16 x (visible rows so far, counter 0x8008F496). What status value 2 stands for (no pad in that port) is not proven | described | `0x8008A740-0x8008A7E0` |

## 4. PRERACE scene routines (call level only)

New facts; the staging itself is not decoded. Per-racer stage records are 192 bytes at **0x800C88D0 + 192 x i**.

| Address | Facts | Level |
|---|---|---|
| `0x800C64A8` (185) | tick of states 1-3: loops the humans (`state + 4` bits 9-12) and stores in `0x800C8788` the 1-based index of the first one whose controller `0x8002E8F4` reports 2 (word 0 = all fine; the controller prompt of text 125 reads it, (?)); on its first call (a0 non-zero) puts every racer at z = -819 (`RacerSetPosition`) and starts animation 75 or 5 (25 fps); each tick runs the per-racer routines 0x800C3E34 and 0x800C3100 (or, when a record flag is set, colours the model from its position through `FixDiv` / `FixMul` into bytes +776..778); returns 1 when the byte 0x800C8774 (corrected in batch 55) equals 0xFF | described |
| `0x800C678C` (377), `0x800C6D78` (200) | states 4 and 5: `StateJustEntered` set-up, animations 77 and 5, sound 4, `VecScale` / `RacerModelOrient` per racer, then the machine is advanced with `StateMachineRequest(-1, 3)` | described |
| `0x800C7098` (785) | state 6: camera preset 6 target set to the racers with a 750 ms blend (`CameraPresetSetTargetPos`, `CameraPresetSelect`, `CameraScreenCentreSet`), four `RacerSetPosition`, animations 5 / 75, sounds 6 and 3, `FeatureOn(10)`; returns non-zero to hand over to the race | described |
| `0x800C5150` (424) | 3-D backdrop: `CameraMatrixSet`, `FixMul` by 256, two calls of `0x8006319C`, two of `PR_800C4AF0`; reads the 3-byte colour words at `0x800C1BF0..BFB` | described |

## 5. RacerModelTilt formulas (EXE 0x80034DBC, 648 instructions)

`settings[i]` = word i of the race settings record at `[0x80065440]` (`locomotion.md`: [12] = 163840, [13] = 819,
[14] = 819, [15] = 16384, [16] = 163, [17] = 409 on every circuit read). `FixMul` = `0x80019CC0` (a * b >> 12).

| Term | Formula | Proof |
|---|---|---|
| roll target R | `FixMul(FixMul(+0x15C turn speed, +0x120 speed), settings[12])` | `0x80034E78-0x80034EA4` |
| roll `+0x154` | `+0x154 += FixMul(R - roll, rate)`, rate = `settings[13]` while `|roll| < |R|`, else `settings[14]` | `0x80034EF0-0x80034F60` |
| pitch target P | only when `(+0x31C & 0x01001008) == 8` and byte `+0x368 == 1`: `FixMul(+0x114 - +0x120, settings[15])` (scale minus speed), else 0 | `0x80034EA8-0x80034EEC` |
| pitch `+0x158` (states 0, 2, 5-8) | `+0x158 += FixMul(P - pitch, rate)`, rate = `settings[16]` while `|pitch| < |P|` (growing), else `settings[17]` (relaxing) | `0x80035210-0x80035284` |
| state 4 (jet-ski) | on the floor (+0x31C bit 3) the pitch follows `P / 2` at `settings[17] x 4` growing or `settings[16] / 2` relaxing; in the air it rises 128 per frame; with no floor contact normal it follows the Z of the rotated normal at `settings[16] x 8` | `0x80034F64-0x8003507C` |
| clamp | `+0x158` is limited to +-3072 and set to -4096 first when `+0x210 != 0`; skipped for states 1 and 3 | `0x80035288-0x800352E0` |

The pitch and roll then rotate the up vector through `0x8001A60C` (rotation about an axis, angle roll then
pitch) and the result is added to the floor normal term. The 400 instructions after 0x800352E4 (states 1, 2,
3 and the final axes) remain as in `locomotion.md`.

## 6. Camera: `CameraSwingToZone` and the blend (GAME.BIN)

`CameraSwingToZone(ms, force)` 0x80097134: when `force` is non-zero or the current preset is not 6 it
saves the current preset's target (0x800BDD14..) and screen offset (0x800BDD20), writes the duration `ms`
(0x800BDD10), a sentinel 0x7FFFFFFF (0x800BDD0C) and the clock (0x800BDD08 = word 0x80079268), then cuts to
preset 6 and copies the old target into it. The ease is run by `0x800969F0` (new name `CameraZoneAimBlend`,
args: target vector, screen offset pair, flag, racer), called three times by `RaceViewCamera`
(0x80096F34, 0x80096FC4, 0x80097110): on the first call after the swing it stores the **difference**
`new target - old target` (and the screen-offset difference) and sets the end time = clock + duration; every
frame it moves the aim by `new - diff x (remaining / duration)^2` (`t = (end - now) << 12 / ms`,
`FixMul(t, t)`), i.e. a quadratic ease-out, and when the clock passes the end time it restores the sentinel.
Proof: `0x80096A94-0x80096B7C` (set-up), `0x80096B84-0x80096C60` (ease), `0x8009716C-0x800971CC`. Callers of the swing: `State4to6Exit`
(0x8009C5B8), `RacerFallOut` (0x800A11E4), `State20Exit` (0x800B0BB4). Level: understood (how the zone
target itself is found, `0x800276AC` / `0x8008DB6C` in 0x80096C70-0x80096CAC, is open).

## 7. RESULTS drawing

- `ResultsLivesPanel` 0x800C4D84: the **LIVES** panel of the bonus-round results (corrected in batch 59; first read as CHALLENGE). Slide-in x offset = halfword 0x800C52CC;
  draws the panel frame sprites (record ids 72, 80, 64, 71 of the RESULTS sprite sheet, base 0x800C5274),
  the text 50 "LIVES" at x = 225 - offset, y = 166; the number of lives (`state + 0x16`) as a sprite
  `672 + 28 x n` through `0x800C4BC8`; two digits of the tokens picked (`state + 0x19`, x = 237 and 258) and the
  digits of the circuit's pickup count (word 0x80065448, x = 298, with a "/" sprite id 82 between), each digit a
  sprite `672 + 28 x digit` (id 24 + digit). Proof: `0x800C4DDC-0x800C4F28`, `0x800C5038-0x800C5140`. Level: understood.
- `0x800C4BC8` `(canvas, x, y)`: zoom-in of the lives sprite: scale word 0x800C5378 falls from 0x6000 to 4096 by 819 (corrected in batch 59; first read as rising) per 10 ms step of
  the free clock up to 4096, builds a scale matrix (`0x8001A9A0`) and draws the sprite through `0x80051818`.
  Level: described.
- The score rows (`0x800C1E70`, `0x800C22FC`, `0x800C27F4`, `0x800C2E44`, `0x800C3054`, `ResultsTableDraw`)
  were not read in this batch.

## 8. Race effect draw callbacks placed in the table (GAME.BIN)

The effect table of `power-ups.md` is five columns of 68 words; the **draw column starts at 0x800BE6A8**
(id n at 0x800BE6A8 + 4n; checked with `FloatEffectDraw` = effect 18 at 0x800BE6F0, effect 64 at 0x800BE7A8,
effect 67 at 0x800BE7B4). By that column:

| Callback | Effect | What is known | Level |
|---|---|---|---|
| `0x800A4A60` (602) | 5 (0x800BE6BC) | draw of the effect spawned by race object type 1, the stun area (`items-triggers.md`, `StunAreaUpdate`): a 3-D mesh of `Sprite3DPoint` rings (ordinate steps 1024 / 2048 / 3072) coloured by `Sprite3DColour` triples | understood as the draw callback; the mesh shape not decoded |
| `0x800A88DC` (412) / `0x800A8F4C` (383) | 4 / 3 | `Sprite3D` quads, camera-relative; roles of effects 3 and 4 not known (`RacerItemGive` 0x800B4E84 attaches 4 then 3 (?)) | described |
| `0x800949B0` (413) / `0x80095440` (980) | 36 (start in the first column 0x800BE518, draw 0x800BE738) | the GAME.BIN effect shared by DYNAMO and PROJECT X (`items-triggers.md`); start sets eight colour tweens and a jump table, draw builds 18 `Sprite3DPoint`s with `FixMul` by 2048 / 3547 and `Atan2` | described |
| `0x800A5F10` / `0x800A99E4` | 64 / 67 draw | already documented in `power-ups.md` | described |

## Open questions

- Which language index each of the 5 MEMOIRS tables is (English / Spanish text seen in the blob; the order of French, German, Italian is not proven).
- MEMOIRS portrait routine geometry; the 5 toggle items of `0x80090770` and what `0x8008F168` tests before playing the ending.
- PRERACE: the stage record layout (192 bytes) and what `0x800C3E34`, `0x800C3100`, `0x800C38F8` do per racer.
- FRONTEND: meaning of status 2 of `0x8002E720` and why a controller-port label is used for card slots.
- Which circuit objects use effects 3 and 4 and what they show.

## Batch 55

Continues the ranked list of section 1. Read: 16 functions (PRERACE staging 9, `VibrationFrame`, the pause
menu builder, the menu backdrop, the racer palette tint, the pad-to-action mapper, the model primitive
reset, the zone formation point). Not read: `0x8001CFB4`, `0x8001E0E0` (ground-sheet drawing, covered by
`drawing.md`), `0x800315F4` (particles) and the effect draw callbacks, which belong to other documents.
Text numbers are entries of the English text table (EXE 0x80010000, read with the text-table walk of
`game-modes.md`). "(?)" = inferred.

### 1. PRERACE staging: the stage records

The state records of section 4 are 192 bytes each, one per racer slot, at **0x800C88D0 + 192 x i**
(`0x800C4780` initialises 8 of them, `0x800C57F0` lays them out). Fields seen (offsets in bytes):

| Offset | Use | Proof |
|---|---|---|
| +0 / +2 (s16) | screen cell x / y of the racer's pose | `0x800C5948-0x800C5954`, `0x800C59B8-0x800C59C0` |
| +4 / +6 (s16) | cell width / height (from table 0x80064C5C, scaled by 0x800C8ED0 = 700) | `0x800C5958`, `0x800C595C` |
| +8 / +12 | half of the cell width / height (centre) | `0x800C5A20-0x800C5A38` |
| +16 / +20 | 1026 + 128 x i (z order (?)) / 128 | `0x800C59F8-0x800C5A08` |
| +24, +25 | steer-left / steer-right held (u8) | `0x800C3C3C-0x800C3C58` (`PadAction` 7, 8) |
| +26, +27 | idle-wander flags (AI) / forward held (action 4, `0x800C3C58`) | `0x800C3A70-0x800C3A80`, `0x800C3C5C` |
| +28 | "brake held" (actions 9 | 10), starts animation 77 or 5 | `0x800C3BC8-0x800C3C1C`, `0x800C405C-0x800C40C4` |
| +29 (s8) | analog forward (action 3 value) | `0x800C3CF4` |
| +30, +31 | animation started / running flags (anim 77 or 5) | `0x800C3FCC-0x800C4018` |
| +32 | **ready** (the racer's "start" press or the AI timer ended) | `0x800C3974-0x800C3A00`, `0x800C4120-0x800C41B4` |
| +36 | AI deadline (ms clock) after which the racer becomes ready; set to now + 399 at the walk-in | `0x800C3948-0x800C396C`, `0x800C69A4` |
| +40 / +44 | offset of the racer along the stage (x, z) added each frame | `0x800C4738-0x800C4758` |
| +48, +52 | AI wander timers (decremented each tick, refilled with `BiosRand`) | `0x800C3A5C-0x800C3A70`, `0x800C3B04-0x800C3B10` |
| +56 | analog steer (action 5 value) | `0x800C3CEC` |
| +60 / +64 | current / target facing (angle, 4096 = turn); ready sets both to 1536 | `0x800C3F04-0x800C3FB8`, `0x800C41A4-0x800C41AC` |
| +84 | speed of the pose, 0..4096 (grows 204 per tick while forward is held, falls 143 per tick otherwise) | `0x800C4660-0x800C46C8` |
| +88..+96, +100..+108 | previous / current position (units of 1/32 of the racer's position), z clamped to +-5242 | `0x800C3124-0x800C3188` |
| +112..+120 | velocity added to the position each tick (+120 is the z velocity, 327 at start, 195 when a pose animation runs) | `0x800C313C-0x800C3168`, `0x800C4018` |
| +124 / +128 | target point (x, z) the racer walks to in states 4-6 | `0x800C69F4-0x800C6A00` |
| +140 | 1 for the cells of the first row, 0 for the second (the walk-in skips a z shift for row 1) | `0x800C5960`, `0x800C59CC`, `0x800C69A4-0x800C69B0` |
| +144..+160 | layout parameters copied from the table at 0x800C879C / 0x800C87B4 (backdrop grid: tiles, offsets), read by `PreraceBackdrop` | `0x800C5A40-0x800C5A90`, `0x800C53B0-0x800C53D4` |
| +164 / +166 (u16) | current / wanted yaw of the walking racer | `0x800C68F0-0x800C68FC`, `0x800C6B18` |
| +184 | slowing flag of the speed in +84 | `0x800C467C-0x800C4690` |
| +188 / +190 (s16) | voice handle / voice id being played (-1 = none) | `0x800C6A08-0x800C6A38` |

Global words: `0x800C8774` (u8) = **ready mask**, bit n = slot n. `0x800C4780` sets it to 0xFF then clears the bit of
every racer slot, `0x800C3A58`, `0x800C4204`, `0x800C4374`, `0x800C44EC` set bits as racers get ready;
`0x800C8ED4` fade factor of the backdrop colours (0..4096), `0x800C8ED8` cleared by the ready code;
`0x800C8778`, `0x800C8788` controller prompt (`PreraceDrawScene`).

**Correction**: section 4 said `0x800C64A8` returns 1 when the byte `0x800C8794` is 0xFF. The byte is **`0x800C8774`**
(`lbu -30860`, `xori 0xFF`, `sltiu 1` at 0x800C675C-0x800C6780): the scene routine reports done when
**every racer slot is ready**.

### 2. PRERACE per-racer routines

| Address | Role | Level | Proof |
|---|---|---|---|
| `0x800C38F8` `(racer, slot, record)` `PreraceRacerInput` | input stage of one racer. Slots whose bit in `0x800C8774` is set do nothing. **Computer racers** (racer +796 bit 0): when the record deadline (+36) passes the racer becomes ready (sound 8, facing reset to 1536, loop sound stopped, bit set in the mask); otherwise wander timers (+48 / +52, `BiosRand`) set the left / right / forward flags at random. **Human racers**: reads `PadAction` 9 and 10 (brake), 7 / 8 (steer left / right into +24 / +25), 4 (forward into +25 / +27), and, when `E_8002E720(player's pad) == 1` (a pad of the analog kind (?)): with the player's bit of state +0x3A0 (`lbu 928`) clear, actions 5 (into +56) and 3 (into +29); with it set, the racer fields +940 / +946 are used instead (`E_80039650`, `0x800366BC`, `PadAction` 2 for forward; not decoded). Action 14 (or 16 when the player word +0x3C is zero) with edge: calls `0x800C2FA4`, a character voice (see below) | understood | 0x800C3904-0x800C3944 (mask test), 0x800C3948-0x800C3A5C (deadline), 0x800C3A5C-0x800C3BB0 (wander), 0x800C3BB4-0x800C3D4C (human actions), 0x800C3DE4-0x800C3E10 (voice) |
| `0x800C3E34` `(racer, record)` `PreraceRacerControl` | runs `0x800C38F8`, then turns and moves the pose: target facing +64 = +60 minus `FixMul(+56 << 5, 2 x frame time)` (analog), or +-1 step of `2 x frame time` (word 0x80079270) when left or right is held, the turn is wrapped to +-2048 and limited to one step per tick; calls `E_80038830` (set the racer's yaw) and stores the signed step in +80. Selects animation 77 (when the vehicle selector word `0x800682C4` has bit 6, a riding pose) or 5 (on foot) with `AnimPlay` at 25 fps. The **ready press** (`PadAction(player, 18, edge)`): the racer is made ready (sound 8, facing 1536, speed +84 zero, voice stop, bit of the player in `0x800C8774`); in a team mode (state +4 bits 6-8 = 3) every teammate with the same team byte (player record +74) is made ready at the same time (loop 0x800C4238-0x800C4398), and when the player's team slot is already done the press is ignored (0x800C43BC-0x800C43EC). Finally the speed +84 is eased (0..4096), written to the racer (+386), `0x800C3624` places the racer, and +40 / +44 get `FixMul(speed, sin / cos(facing + 1024))` | understood | 0x800C3E5C-0x800C3FB8, 0x800C40E0-0x800C41B4, 0x800C43A0-0x800C44F0, 0x800C4660-0x800C4758 |
| `0x800C3100` `(racer, record)` `PreraceRacerPose` | integrates the pose: previous position = position, position += velocity (z clamped +-5242), then `RacerSetPosition(racer, base + pos / 32)`. Chooses the animation from the record: 3, 65, 75, 43, 6, 76, 7, 0, 80, 2 or 1 (by speed +84 thresholds 820 / 1024 / 1639, forward and ready flags, and whether the vehicle bit 6 of `0x800682C4` is set: variants 75 / 76 / 80 are the riding set) and plays it with `AnimPlay` (speed 25 or 8); when the floor test `StateFlagsOfSlot(0x800C86BC...)` says the racer is in the air (z > 0 after the bounce) the z velocity is zeroed and a landing sound is played; `0x800C2CB8` is a two-instruction stub that only reads `0x800682C4` | understood (what each animation number shows is not decoded) | 0x800C3124-0x800C3188, 0x800C3240-0x800C32E0, 0x800C3368-0x800C35E4, 0x800C35E8-0x800C3600 |
| `0x800C2E44` / `0x800C2FA4` `(racer, record)` | a **voice** of the racer: finds the playing voice (`SoundVoiceFindPlaying`), plays a sound (kind 1 / kind 3, `SoundPlay` a2 = 1 / 3) on the racer's voice channel and, if the secret feature 10 is on, shifts the pitch (`SoundVoiceSetPitchRaw`, random +-); store the handle and kind in record +188 / +190 (0x800C2E44) or racer +0xBC / +0xBE (both); called by action 14 / 16 and by the walk-in | described | `describe.py` calls, 0x800C3E04-0x800C3E10 |
| `0x800C3624` `(racer, record)` | places the racer from the stage offset: builds the racer's right axis with `VecCross`, scales by `FixMul(.., 1228)` and the race settings, stores the two results in record +72 / +76 (0x800C3624 stores `a1 + 0x48`, `+ 0x4C`) | described | `describe.py` |
| `0x800C57F0` `(n, yOffset)` `PreraceLayout` | lays out `n` racer cells on screen: table 0x800C87B4 (4 bytes per n) gives (columns, rows), spacing words 0x80064C5C / 0x80064C60 scaled by 700; fills the +0 .. +20 and +144 .. +160 fields of every stage record, and the row flag +140. Called by the draw path (`PreraceDrawScene`) with the racer count | understood | 0x800C583C-0x800C5A9C |
| `0x800C5AD0` | places a racer from the cell (two `FixDiv`s by the screen size, then `RacerSetPosition`) | described | `describe.py` |

### 3. PRERACE scene routines (states 1-6)

All of them end with `E_800271F0(1)`. The player record array is at 0x80065A0C (48 bytes each; +0x3C the "ready"
word seen by `0x800C3E34`, +0x4A = team slot, `racer-struct.md`).

| Address | State | What it does | Level |
|---|---|---|---|
| `0x800C64A8` `PreraceSceneHold` | 1-3 | **interactive hold**: first scans the racers with `PadConfig` (stores the 1-based index of the first one reporting 2 in `0x800C8788`, the controller prompt). On the first call (a0 non-zero) every racer gets `RacerSetPosition(.., z = -819)` and animation 75 (vehicle bit 6) or 5; each tick runs `0x800C3E34`, `0x800C3100`, `RacerModelOrient`, and `0x80038064` for the character whose id is 5 and is not yet ready (an idle gesture (?)); `0x800C4980` draws the ready prompt. **Returns 1 when `0x800C8774 == 0xFF`**, i.e. when all racers are ready. So states 1-3 wait for every player to press the ready action (or the AI timer) | understood (the gesture of `0x80038064` not read) |
| `0x800C678C` `PreraceScenePose` | 4 | **walk-in**: on the first tick of each racer: animation 77 or 5, the target point (+124 / +128) is computed with `0x8002A0F8` (formation slot `slot`, relative to the zone record in `0x800C8770`; below), yaw towards it (+164 / +166 via `0x80062CD0`), +36 = now + 399, z velocity = 3932 / n; per tick: the yaw turns at 2 x frame time towards the target, `0x800C3100` integrates, and the racer is moved along the vector to the target (`0x8006307C` normalise, `VecScale` by length / 4 x 32); a voice is played once (`SoundPlay` kind 4 and the pitch shift). When the first racer has reached z > 0 (`0x800C8744`) `StateMachineRequest(-1, 3)` | understood (formation values only described) |
| `0x800C6D78` `PreraceSceneNext` | 5 | same walk with a 500 ms timer (+36 = now + 500); then `StateMachineRequest(-1, 3)` when racer 0's z (+396 / 32) is above zero | understood |
| `0x800C7098` `PreraceSceneFinal` | 6 | **walk to the line and hop**: on the first tick sets camera preset 6 (`CameraPresetSetTargetPos`, 750 ms, `CameraPresetSelect`, `CameraScreenCentreSet` at half the screen size) and arms two ms deadlines (now + 1750 and now + 750); the racers are moved towards their targets exactly as above; once the camera blend ended each racer in turn (per-racer phase counter at 0x800C88A0, +4 per racer) bounces (z velocity +20 per tick while the phase is under 3, then `-z + 3`), plays its voice (kind 6 for computer racers) and returns to the animation 65 (the bits 0x13 of the vehicle word) / 75 (bit 6) / 5; the function returns 1 when the shared counter `0x800C88C0` has reached 4 (the walk-in is complete) and the caller hands over to the race (`E_800473B0`) | understood |

`0x8002A0F8` (EXE, `(out, zone, zOffset, slot)`): returns the zone's yaw (`Atan2` of its halfwords +6 / +8) and writes into
`out` the world point of formation slot `slot`: x = `FixMul(table[kind][slot].x, scale0) + 0x800761F0[slot].x`, z = `FixMul(table[kind][slot].z, scale1) + 0x800761F0[slot].z + zOffset`,
where `table` is at 0x8006544C (48 bytes per zone kind, 6 per slot) and the kind is byte +15 of the zone record (5 when the zone is null),
`scale0 / scale1` = the pair `0x80065578[racer 0 state]` (`locomotion.md`), the point is then rotated by the zone's orientation (`MatrixApply`); in a
team mode (state bits 6-8 = 3) the point is (0, zOffset). Proof 0x8002A134-0x8002A29C. Level: described (what a "zone kind" is is open).

`PreraceBackdrop` 0x800C5150 (described in section 4, refined): colour words `0x800C1BF0..BFB` (three RGB triples) are blended towards 192 by
the factor `0x800C8ED4` once any record has `+32` set; `CameraMatrixSet`, then a grid of 128-unit tiles (rows `FixMul(+152, 256) + 3`, columns from +144 / +146) whose corners are
projected with RTPT (`0x800C5420-0x800C5434`, `0x800C55E8-0x800C5608`) and drawn by `PR_800C4AF0`. A floor grid behind the racers (?).
`0x800C5C8C` draws the 3-D scene: camera preset 5 target / centre, `ModelListDraw` x3, `RacerRingSpritesDraw`, `PreraceBackdrop`, `0x800C4FB0`, `0x800C4C28`, then 2-D sprites (described).

### 4. EXE

| Address | Role | Level | Proof |
|---|---|---|---|
| `VibrationFrame(mode)` 0x80043EFC | the per-frame vibration scheduler. Records: 16 bytes per port at 0x80078DE8 (+2 flags, bit 2 = actuator set-up sent, +8 pulse end, +12 pulse start); `0x80078DC7` = mask of ports with a motor on, `0x80078DC6` = their count, `0x80078DC0` next switch time. `mode 0` (a0 = 0): updates all 8 ports, then picks the first two ports of the mask (indices in `0x80078DB8`, `0x80078DBA`) and the first pair for this round (`0x80078DBC`, `0x80078DBE`), stamps `ClockNow`. `mode 1`: updates all ports, and when the clock passes `0x80078DC0` and **three or more ports** have motors (count >= 3) rotates the served pair to the next two ports of the mask; ports in the pair have their set-up flag cleared, a pulse past its end or older than 15000 ms is cut (`VibrationSet(0)`), then `VibrationPowerBudget` and `PadVibrationUpdate`; ports outside the pair get the 2-byte actuator template 0x800687CC (`0x800544FC`, flag 4 set) so their motors stop. Next switch time = now + **80 ms** when fewer than 2 ports have motors, else **160 ms**. In short: only two pads shake at any moment, the pair rotating every 160 ms, to stay inside the power budget of 60 | understood | 0x80043F1C-0x80044138 (mode 0), 0x800441D4-0x80044500 (frame, rotation 0x8004422C-0x80044390), 0x800443A4-0x8004448C (serve / cut), 0x80044754-0x80044790 (interval) |
| `MenuBackdropDraw` 0x8003B7E0 | the animated menu background: a pool of **20 floating sprites** (60-byte records at 0x80078900, loop index word 0x80078790, loops `slti 20` at 0x8003B98C and 0x8003C0E8). When state +0xC bit 0 is set (the menus set it when they open) it clears the bit and gives each of the 20 a random heading (record +24 / +28 from `BiosRand`, signs randomised). Each frame: bit 2 of state +0xC (word 0x80065A18) steps a halfword counter at 0x80068588 up to 56 or down to 0 (a slide / fade of the backdrop (?)); for each record a behaviour switch on its kind (+48, 7 kinds, jump table 0x80063ED8, handlers `0x8003B0E8`, `0x8003B2AC`, `0x8003B390`, `0x8003B1CC`, `0x8003B490`) moves and scales it; at the end of its life (+36) it is re-seeded at a random screen position (`BiosRand` modulo the screen size 0x80079258 / 0x8007925A) with a random kind and life; position += a velocity pair from the tables at 0x800685D4 / 0x800685DC (index +44) and the sprite is drawn by `E_8003B72C` + `0x80051818` with a rotation matrix (`E_8001A9A0`) built from the sine table; finally `E_8003B650` and a full-screen `RectFill` (mode 2051) are drawn. Called every frame from the draw callbacks of FRONTEND (0x8008751C), CHARSEL (0x800896D0), TOURNSEL (0x8008757C), TRACKSEL (0x8008E934) and passed as the load callback of `OverlayRequest` (0x8003B7E0 as argument) | understood (the 7 kinds' shapes not decoded) | 0x8003B8A0-0x8003B998, 0x8003B9A4-0x8003B9E4, 0x8003BA18-0x8003BBF8, 0x8003BC10-0x8003BD2C, 0x8003C0E8-0x8003C108; callers by `jal` scan |
| `PadButtonsToActions(player, scheme, buttons)` 0x8002D1D8 | writes the **current action table**: for each of the 16 digital button bits of a PSX pad mask it stores 127 (down) or 0 (up) in the action byte `0x800763C8 + player x 21 + scheme word` (scheme words at +0, +4, ..., +76 = the action number of each button); a second pass repeats it for the square / circle / up / left bits (an OR with a second action). `PadAction` (0x8002E500) reads this table; the previous frame's copy is `0x80076308`, saved each frame by `0x8002DC14` (copies 189 bytes = 9 players x 21). **Correction**: `game-structure.md` gives the table at 0x80076348; the code uses 0x800763C8 (current) and 0x80076308 (previous) | understood | 0x8002D200-0x8002D228 (first button), 0x8002D4C0-0x8002D7F0 (the rest), `PadAction` 0x8002E504 (`addiu 25544`) and 0x8002E524 (`25352`), calls 0x8002DF24, 0x8002DF44 in `0x8002DC14` |
| `RacerPaletteTint(racer, rgb555, mode)` 0x80036BE8 | recolours the racer's 16-colour palette (CLUT) in VRAM: reads the 16 halfwords of the racer's character palette, applies the tint (r, g, b = the three 5-bit fields of `rgb555`) and loads the result back with a `DrawSync` wait (0x8004DE84 / 0x800502FC). `mode` is a jump table index 0-6 (table 0x80063D64): 1 adds with wrap, 2 subtracts, 3-6 variants with clamping to 0 or 31 and entry 0 (transparent) kept; mode 0 / unknown copies unchanged. Callers (GAME.BIN) pass for instance (5285, 4) at `G_800ACD58` and (35939, 6) at control state 34 enter, e.g. flash and fade colours (?) | described (tint maths per mode not fully decoded) | 0x80036C44, 0x80036C4C-0x80036C60, 0x80036D2C-0x80036D54, 0x80036D58-0x800371C4 |
| `ModelPrimsPrepare(list, du, dv, mode)` 0x800253D8 | walks a model's primitive list (records `{type u16, count u16, ...}`, 24 types, jump table 0x80063440 = 13376) and for every primitive adds `(du, dv)` to its texture coordinates, sets the three vertex colours to 128 (neutral modulation), and edits the packet code byte (+35): mode 2 clears bit 0 (modulate), mode 1 sets bit 1 (semi-transparent). Called twice by the loader around `ModelLoadParts` (0x80025C84, 0x80025D40) | described | 0x800253E0-0x800253F4, 0x8002542C-0x80025444, 0x80025458-0x800254C4 (type 0), 0x800254CC-0x80025560 (type 1) |

### 5. GAME.BIN: the pause menu

`PauseMenuBuild` 0x8009CC74 (one caller, 0x8009D7D8, the pause start): **builds the in-race pause menu** with the `Menu*` builders of
`menus-save.md`, then selects it. Steps (proof by address):

1. 0x8009CCB0-0x8009CCEC: copies **8 option bytes** to `0x800C1208`: state +0x3AC, +0x3AD, +0x3AE (position x, y, widescreen), +0x3A8..+0x3AB (the volume and stereo bytes) and +0x39F (vibration), so the sub-screens edit a copy (`frontend.md` section 3 lists the bytes). `G_8009A9EC`, `HudFadeSet(0)`, `VibrationStopAll`, `CdVolumeSet(0, 0, 0)` (the music is muted) and `SoundPlay` 18 (pause sound) follow.
2. Screens (handles in 0x800BDE98...): **GRAPHICS OPTIONS** (res 7: a toggle 11 WIDESCREEN and OK 212); **SOUND OPTIONS** (res 8: choices 14 MUSIC VOLUME and 13 EFFECTS VOLUME, toggle 15 STEREO, OK); **VIBRATION** (res 77: one toggle per player with a vibration pad (`E_8002E4D0`), OK); three **confirmation screens** (res 187 QUIT CURRENT RACE, res 72 RESTART TRACK, res 75 QUIT GAME), each a toggle 33 YES and BACK 34 NO; and the **main screen** (res 78, "GAME PAUSED"): links GRAPHICS OPTIONS, SOUND OPTIONS, VIBRATION (only if the vibration screen has at least 2 rows: `[screen + 8] >> 20 & 0x3F >= 2`), QUIT CURRENT RACE (187, shown by a test on state +4 bits 13-16 >= 2 and, in mode 3, on state +8 bit 21; exact meaning not established), RESTART TRACK (72, test on the same fields), QUIT GAME (75), and the button CONTINUE GAME (76). `MenuSetParent` links the sub-screens back to the main one and `MenuSetInputMasks(16, 64, 128, 32)` fixes the pad bits (triangle / cross / square / circle (?)) for up, confirm, back and so on.
3. Callbacks: every screen uses `0x8009C84C` (the pause item handler, hud.md section 8); item callbacks at 0x8009DFB8 (OK items), 0x8009E054 / 0x8009E0E4 / 0x8009E174 (the music, effects and stereo rows), 0x8009E1EC / 0x8009E2BC / 0x8009E3FC (screen draw).

Level: understood (the layout and texts; the conditions on state +4 / +8 for QUIT CURRENT RACE and RESTART TRACK are read, not interpreted).

## Batch 55: open questions

- The condition fields behind QUIT CURRENT RACE and RESTART TRACK in the pause menu (state +4 bits 13-16, +8 bit 21).
- What `0x80038064` (character id 5, in the hold state) does, and what animations 3, 65, 43, 6, 7, 80, 2, 1 of `PreraceRacerPose` show.
- The record `0x800C8770` passed as the zone of `0x8002A0F8` (the formation origin) (the zone-kind table 0x8006544C and the slot table 0x800761F0 are read, not interpreted).
- The seven kinds of the menu backdrop sprites; what bit 2 of state +0xC is (it drives the counter at 0x80068588).
- The tint formulas of `RacerPaletteTint` per mode and which game events call it with which colours.
- `0x8001CFB4` / `0x8001E0E0` (ground sheet cell drawing) and `0x800315F4` were left to `drawing.md` / `particles.md`.
