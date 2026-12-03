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
| `0x800C64A8` (185) | tick of states 1-3: loops the humans (`state + 4` bits 9-12) and stores in `0x800C8788` the 1-based index of the first one whose controller `0x8002E8F4` reports 2 (word 0 = all fine; the controller prompt of text 125 reads it, (?)); on its first call (a0 non-zero) puts every racer at z = -819 (`RacerSetPosition`) and starts animation 75 or 5 (25 fps); each tick runs the per-racer routines 0x800C3E34 and 0x800C3100 (or, when a record flag is set, colours the model from its position through `FixDiv` / `FixMul` into bytes +776..778); returns 1 when the byte 0x800C8794 equals 0xFF | described |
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

- `ResultsLivesPanel` 0x800C4D84: the CHALLENGE **LIVES** panel. Slide-in x offset = halfword 0x800C52CC;
  draws the panel frame sprites (record ids 72, 80, 64, 71 of the RESULTS sprite sheet, base 0x800C5274),
  the text 50 "LIVES" at x = 225 - offset, y = 166; the number of lives (`state + 0x16`) as a sprite
  `672 + 28 x n` through `0x800C4BC8`; two digits of the tokens picked (`state + 0x19`, x = 237 and 258) and the
  digits of the circuit's pickup count (word 0x80065448, x = 298, with a "/" sprite id 82 between), each digit a
  sprite `672 + 28 x digit` (id 24 + digit). Proof: `0x800C4DDC-0x800C4F28`, `0x800C5038-0x800C5140`. Level: understood.
- `0x800C4BC8` `(canvas, x, y)`: zoom-in of the lives sprite: scale word 0x800C5378 rises by 819 per 10 ms step of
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
