# PRERACE.BIN and RESULTS.BIN (read in batch 42)

Both overlays load at 0x800C1B60 (slot 1). Every claim carries the address that proves it;
"(?)" = inferred. Text numbers = entries of the English text table (`game-modes.md`).
"state" = the game state at EXE 0x80065A0C (`content-tables.md`, `save-data.md`).

## 1. How they are entered

- **PRERACE** is row 4 of the EXE state table (0x80068938: update 0x800C21EC, draw 0x800C2238,
  exit 0x800C226C). It sits between track / character selection and the race.
- **RESULTS is not a state row of its own.** The row at 0x80068948 (EXE) is
  `0x800211B4` / `0x800211E8`: every frame it calls the RESULTS update `0x800C1D68` /
  draw `0x800C1E14` and then **`RaceUpdate` 0x800A3E1C / `RaceDraw` 0x800A40E8** (EXE 0x800211C4-0x800211D0,
  0x800211F8-0x80021204). So the results screens are drawn **on top of the still running race
  scene** (the end-of-race state 56 of `race-states.md` keeps the scripted camera looping behind them).
- Overlay switches go through `E_800478A4(overlay index, 1, ...)` (queue the load of
  the overlay-table row, `charsel.md`) and `E_800473B0` (confirm: top-level machine 0x80068A70
  event 0, priority 3, EXE 0x800473B0-0x800473E8).

## 2. PRERACE: what it loads and shows

Init `0x800C1EC8` (called first, from the overlay start):

| What | Proof |
|---|---|
| loads `\MANIACS\DATA\PRERACE.MNG;1` (string 0x800C1B88) with `E_8002BF70`, waits with `E_8002C0B4` | 0x800C1EE0-0x800C1EF8 |
| for TRACKSEL / TOURNSEL / FRONTEND starts: `RaceSetup` 0x8002F180 (racers, AI count, characters: `charsel.md` section 6) | 0x800C1F28 |
| stores the vehicle selector `E_8002F774` result in 0x800682C4 (`power-ups.md` addendum) | 0x800C1F30-0x800C1F40 |
| `E_800488D4` / `E_80048864` (GPU / display set-up), a first `0x8003C570` unpack of the MNG into the record 0x800C8698, a sound (`SoundPlay`), the light colour (`GteSetBackColor`), the OT buffers (0x800C8858..), the model lists 0x80065044 / 0x80065048 (the two lists the race draws, `drawing.md`) from `0x8004C0E0(0, 84)` | 0x800C2000-0x800C2164 |
| camera set-up `0x800C4780` (`CameraPresetSelect(5)`), `FeatureOn(10)`, a screen fade `0x80033FF0` | 0x800C21A8-0x800C21BC |

`PreraceLoadCharacterSet` 0x800C2394 (called from the draw side): loads the character-set file
(`CircuitCharacterSet`: RUN / RUNSL / RIDE / SKATE.GC) and, when 0x800682C4 is non-zero,
`\MANIACS\DATA\VEHICLES.MNG;1` (0x800C1BA4) with the selector as mask (0x800C23C4-0x800C2400).

**The state machine** (context 0x800C86BC, table 0x800C8624: 7 records `{info, logic, draw, exit}`;
the logic handler of each state runs every tick, the draw handler every frame):

| State | Logic (address) | What it does |
|---|---|---|
| 0 | 0x800C241C | waits until `PRERACE.MNG` is loaded (status 3 from `E_8002C0B4(1)`, 0x800C2454-0x800C2460) and the fade value 0x800C8878 is 4096; then `0x80034418` (builds the character models and the vehicle model), **`RacersCreate` 0x80035DD4**, for every racer starts its loop sound and the shared pointer (`E_80039808(racer, 2047)`, `E_80039988`), pre-queues the **race overlay** with `E_800478A4(2, 1)` (0x800C24F4-0x800C2500), runs `CircuitLoad` (the `.GT` file) and asks state 1 |
| 1 | 0x800C2570 | when the load reports 3: `AttackModulesLoad` 0x8002A69C and `ObjectModulesLoad` 0x8002A79C (the SA_BIN / DOB_BIN code overlays, `items-triggers.md`), then state 2; runs the scene routine 0x800C64A8 each tick |
| 2 | 0x800C2610 | when loaded: 0x800C8384 (a random timer), then state 3; scene routine 0x800C64A8 |
| 3 | 0x800C269C | scene routine 0x800C64A8 until it reports done -> state 4 |
| 4 | 0x800C2714 | scene routine 0x800C678C (racers' pose animations 77 and 5, camera) -> state 5 |
| 5 | 0x800C2788 | scene routine 0x800C6D70 / 0x800C6D78 -> state 6 |
| 6 | 0x800C27FC | the last scene routine 0x800C7098 (camera presets 6 and 5, the racers' animations, `FeatureOn`...): when it returns non-zero calls **`E_800473B0`**, which hands over to the race overlay queued in state 0 |

Draw (`0x800C7CDC(flag)` from every state): sets the OT window, draws the controller prompts
(`0x800C2BC8`: text 125 "PLEASE REPLACE YOUR CONTROLLER IN CONTROLLER PORT %s", through
`PlayerPort`) and the 3-D scene (`0x800C57F0`, `0x800C5C8C`: camera presets 5 / 6, the racers and
their idle animations 75 / 77 / 5 at 25 fps, `0x800C5150`: a 3-D backdrop built with `CameraMatrixSet`).
The title bar `0x800C2858` draws `<mode> : <circuit name>` (format `%s : %s` at 0x800C1BC8: mode text
2 + mode, text 161 "BONUS TRACK!" for mode 4, circuit name `E_8002FD28`), the word **LOADING** (text 193,
format `%s : `) while loading and **PRESS START** (text 174) when ready (0x800C2950-0x800C2AF0).

So PRERACE shows a short staged introduction (the racers posed in front of a backdrop with the
title bar) while it **loads, in order: PRERACE.MNG, the character-set `.GC`, VEHICLES.MNG, the
circuit `.GT`, the attack and object code modules**, and creates the racers; the OSD sprite sheet
(`OSD.MNG`) is loaded later, by race state 1 (`race-states.md`). The hand-over to the race is
`E_800473B0`. The circuit "fly-by" is a race state (3), not a PRERACE one. The role of each scene
routine (0x800C64A8, 0x800C678C, 0x800C6D78, 0x800C7098) is only read at the call level (open).

## 3. RESULTS: when and how it runs

`ResultsUpdate` 0x800C1D68: first call loads the results data (`\MANIACS\RESULTS.MNG`, unpacked
with `0x8003C570` into 0x800C5274) and builds the widgets (`0x800C4678`, EXE UI toolkit 0x8006xxxx); then
every frame `E_8003419C` (is the menu finished?) and the input / widget update `0x8006170C`
(0x800C1D7C-0x800C1DF8). `ResultsDraw` 0x800C1E14 draws the widgets (`0x800629FC`) and, when the menu is
done, `E_800473B0` + the commit `0x800C1BA8` (0x800C1E34-0x800C1E54).

### 3.1 Deciding the outcome (`ResultsDecide` 0x800C3FF8, run once)

1. Ranks: each racer's rank byte `+0x4B` is copied to the table 0x800C53A8 and the best lap `+0x40` is
   **rounded down to 10 ms** (`/ 10 * 10`, 0x800C4090-0x800C40B0) (0x800C4050-0x800C40D8).
2. Per mode (0x800C40EC-0x800C41F0): VS (mode 0) ranks players by the point bytes
   `state +0x364 + player` against the win threshold (state +8 bits 25-29, "FIRST TO %d WINS"), highest
   first (0x800C40FC-0x800C4180); VS TEAMS (1) leaves the team ranking to the commit; CHALLENGE (2)
   calls `0x800C3D60`; TIME-TRIAL (3) runs **`ResultsStoreRecords` 0x800C3A24** after `0x800C3D60`.
3. **Success or failure** of the one-player run is `E_800432F0` (named `PlayerFailedObjective`):
   mode 0 VS: player 0's rank byte must be 0 (win); mode 2 CHALLENGE: rank <= 1 (1st or 2nd), but 1st
   only on circuits 28-31 (the last row of the grid); mode 3 TT: the player's best (+0x44) against the
   target `state +0x20` (a challenge) ; mode 4 and VS TEAMS: no failure; state +8 bit 30 forces failure
   (0x800432F0-0x800433CC).
4. Jingle: `\MANIACS\ENDMUSIC.XA;1` track 4 (failure, 0x800C4454) or 5 (success, 0x800C4354, 0x800C44CC) with `XaPlay`.
5. **One-player run** (`OnePlayerRules`, 0x800C4320-0x800C432C; several players take 0x800C44C0: jingle 5 and
   the grid halfword `(slot + 1) << 8` per player, 0x800C44D4-0x800C453C). With `E_800432F0` = failed:
   - **failed** (0x800C4448): jingle 4, the circuit index is stored in state +0xC bits 15-20 and the grid flag
     (halfword state +0x2F0 + 2 * circuit) gets **bit 3** (0x800C4460-0x800C449C);
   - **not failed** (0x800C4348): jingle 5, grid flag **bit 2** (0x800C4390) and, unless `FeatureOn(1)` (all
     circuits open), the win is written with **`ProgressSet` 0x80042520** (circuit = state bits 0-5, mode =
     bits 6-8, profile = player +0x4A) after a `ProgressGet` test that only raises the value
     (0x800C43C0-0x800C4408); then state +8 bit 20 (0x100000, "something to save") and the profile's dirty byte
     (+0x42C, offset 2012 from the state) are set (0x800C4410-0x800C4444). This is what the unlocks of
     `save-data.md` read.
   `game-modes.md` names bit 3 "won in this run" (read at 0x800C4498); in this code bit 3 is set on the **failure**
   path and bit 2 on the success path, so the two names may be swapped there (open).
6. **Race counter for the bonus round** (0x800C4554-0x800C4660): per player that took part `+0x4D` (77) is
   incremented; in a one-player run that did not fail, on circuits below 28 or 32, state halfword +0x14 is
   incremented. When it reaches 3, `BonusRoundCheck` (below) fires.

### 3.2 Records and the profile (`ResultsStoreRecords` 0x800C3A24)

For every racer with a profile (`+0x4A` != -1): the best lap `+0x40` replaces the profile's best time of the
circuit if lower and neither 0 nor 0x7FFFFFFF (**profile + 0x2E4 + 8 * circuit**, address
`state + 0x3B0 + 0x2E4 + 8 * circuit` = state + 1684, 0x800C3A98-0x800C3AD8); the racer's character (`+0x24`) goes
in the byte after it (0x800C3B08); state +8 bit 20 and the profile dirty byte are set (0x800C3B10-0x800C3B40).
Then each racer's `+0x4B` becomes the **number of racers with a better (lower) +0x40** = its time rank (0x800C3B5C-0x800C3BDC),
and each player's total on the table 0x800C53A8 adds the rank tallies (0x800C3C28-0x800C3D1C). At the end, in a
one-player run that did not fail, byte 0x80065A57 (= player 0 `+0x4B`) is forced to 7 (0x800C3D44-0x800C3D4C) (?: a marker for
"passed", read by the results table).

### 3.3 Committing to the state (`ResultsCommit` 0x800C1BB0, jump table 0x800C1B68 on the mode)

| Mode | What it does | Proof |
|---|---|---|
| 0 VS, 2 CHALLENGE | nothing here (done in the decision) | table entries -> 0x800C1D2C |
| 1 VS TEAMS | for each player: `+0x4B` = the team's rank byte (table 0x800C52C8 indexed by `+0x2C`); the first of a team with rank 0 stores `(player + 1) << 8` in the grid halfword of the circuit | 0x800C1BEC-0x800C1C94 |
| 3 TIME-TRIAL | **best time of the circuit**: if the run's value `state +0x1C` is lower than `state + 0x1A8 + 8 * circuit` (`CircuitCurrent`), it replaces it | 0x800C1C9C-0x800C1CE0 |
| 4 bonus | restores the mode kept in state +0xC bits 21-23 and, when the tokens picked (state +0x19) equal the pickups of the circuit (0x80065448), increments the byte **state +0x16** (shown as **LIVES**, text 50, by 0x800C4D84 / 0x800C4BC8: `state +0x16` read at 0x800C4BC8 (?: "lives" by the text, the decrement is not in RESULTS)) | 0x800C1CE4-0x800C1D28 |

Then `BonusRoundCheck` 0x800C4930: in a one-player run with the counter state +0x14 == 3: resets it to 0,
keeps the current mode in state +0xC bits 21-23, sets **mode 4** and picks the circuit **37 + rand() % 4** (one of the four BONUS TRACKs,
0x800C4978-0x800C49F4). It also releases the two UI buffers (0x800C4944-0x800C4960). The results data is
freed with `E_8003C804` the first time (0x800C1D3C-0x800C1D54).

### 3.4 What is shown

Drawn by `0x800C3244` (title "RACE RESULTS", text 85, `RS_800C2B70`), one row per player by `RS_800C21C8` /
`0x800C1E70` (portrait, rank sprite, the format `%s : %d` at 0x800C1B88 = **WINS** (text 57) and a points total in VS), the formatted time
(`FormatTime`, TT: best lap) and the **LIVES** panel 0x800C4D84 (text 50) in the bonus-round results (corrected in batch 59). A score table uses the sprites of
RESULTS.MNG through `SpriteDraw2D`. There are no medals: the "levels" are the rank byte `+0x4B` and the progress values 1 / 2 of `ProgressSet`. The
exact layout (coordinates, sprite ids) of these screens was not decoded.

### 3.5 Leaving: `ResultsLeave` 0x800C3634 (choice byte `+4` of the menu)

Sound and `XaStop` first (0x800C36A0-0x800C36AC), then:
- bonus round pending (one-player, state +0x14 == 3) and choice 0: fade (`0x80033FF0`) and overlay **3 = PRERACE**, so the bonus round starts at once (0x800C36CC-0x800C36F8, `E_800478A4(3, ...)` 0x800C3774);
- choice 1 ("replay"): `0x800C1BA8(3)`, `E_800479DC(0)` (restart the race scene, no overlay switch) (0x800C3718-0x800C3730);
- choice 0: fade and overlay **6 = TRACKSEL**, or **7 = TOURNSEL** when the state +8 low nibble is not 15 (VS tournament, 0x800C3714, 0x800C3738-0x800C3774);
- otherwise: overlay **1 = FRONTEND** (main menu) (0x800C3758-0x800C3768).
The progress is written to the memory card by the FRONTEND / TRACKSEL save prompts (`menus-save.md`) through the dirty flag set above (the
save call itself is not in RESULTS).

## Open questions

- The role of each PRERACE scene routine (0x800C64A8, 0x800C678C, 0x800C6D78, 0x800C7098, 0x800C5150): staging details (camera, animations 75 / 77 / 5) only read at the call level.
- The layout of the RESULTS screens (coordinates, sprite ids) and the widget toolkit at 0x80060000-0x80062C00.
- Where the **lives** byte (state +0x16) is decremented, and whether the CHALLENGE game-over (text 213) is raised from RESULTS.
- The meaning of `state +0x20` (the TT target) and `state +0x1C` (this run's value stored as the circuit record) and who writes them.
- Mode 1 (VS TEAMS) grid halfword `(player + 1) << 8`: use unknown.
- Whether the forced `0x80065A57 = 7` is a "level" the results table or the save reads.

## Batch 59 (RESULTS.BIN: the screens, the menu, the slide-in)

Every claim carries its proving address (RESULTS.BIN, load base 0x800C1B60). "(?)" = inferred. "State" = EXE 0x80065A0C;
the per-player record is at state + 48 * p (fields as in batch 42: +0x24 character, +0x2C team, +0x34 portrait frame (?),
+0x40 best lap in ms, +0x4A profile (-1 = none), +0x4B rank, +0x4D wins). Word state +4 (0x80065A10): bits 6-8 = mode,
bits 9-12 = number of racers, bits 13-16 = number of humans (0x800C2A1C, 0x800C3320-0x800C3330, 0x800C33B8-0x800C33C8).
The screen is 512 wide (centre = halfword 0x80079258 / 2, 0x800C2B70-0x800C2BD4).
Three "functions" of the tool list are only the first two instructions of the next one (the compiler hoisted `lw v0,state+4`
or the current-screen load above the prologue): 0x800C1BA8 -> ResultsCommit 0x800C1BB0, 0x800C2A10 -> 0x800C2A18, and
0x800C1E14 (ResultsDraw) -> its body 0x800C1E1C. 0x800C5270 is **data** (resource table and variables, below), not code.

### 59.1 How the screen is built: two menus and one draw hook

`0x800C4678` (called once by ResultsUpdate 0x800C1DA8, then it calls ResultsDecide 0x800C4904) builds two menu screens with the
engine of `intro-script.md` section 7 (every call checked in the EXE names):

| Screen | Handle | Proof | Items |
|---|---|---|---|
| **A** (quit confirmation) | 0x800C52B4 | `MenuScreenCreate(0, 32)` 0x800C46A4; style 0x800C52A0; vertical (0x800C46CC), wrap (0x800C4704) | text **33** (YES, item id 2, confirm = ResultsLeave) and text **34** (NO, item id 3, `MenuAddBack`, no callback); cursor starts on NO (`MenuSetCursor(A, 0, 1)` 0x800C4790); title = text 32 (not read from the table) |
| **B** (the real menu, current screen 0x800C5298) | 0x800C52B0 | `MenuScreenCreate(0, 1023)` 0x800C47B4 (no title) | text **149 CONTINUE** (id 0), text **80** (id 1, only when `OnePlayerRules()` is false **and** the low nibble of state +8 is 15, i.e. a free multiplayer match: 0x800C4828-0x800C4874; label not read, its confirm = restart the race scene (?)), then `MenuAddLink` text **150 QUIT** -> screen A (0x800C4888-0x800C48A8, no callback); cursor on item 0 |

`MenuSetParent(A, B)` 0x800C48F4 makes NO / Triangle return from A to B. Input masks are the FRONTEND ones: up 0x10, down 0x40, left 0x80, right 0x20,
confirm 0x4000, cancel 0x1000 (`MenuSetInputMasks(16, 64, 128, 32, 16384, 4096)` 0x800C4764-0x800C4784). `ResultsUpdate` feeds the
buttons of **every joined player** (`PlayersButtonsAny` `0x8002E7E0`, 1 = new, 0 = held -> `MenuInput`, 0x800C1DC4-0x800C1DF8); `ResultsDraw` -> `MenuDraw(current)` (0x800C1E14-0x800C1E24).
Both screens get the same callbacks (`MenuSetScreenCallbacks`, EXE 0x800628C8 stores a2 -> +0x38, a3 -> +0x3C): +0x38 = `0x800C4BBC`
(an empty `jr ra`) and **+0x3C = ResultsTableDraw 0x800C3244, called at the start of MenuDraw: the table is the draw hook of the menu**
(0x800C46DC, 0x800C46E8, 0x800C46F8 and the same for B). Every item has the draw callback `0x800C3054` (`MenuItemSetup`
0x800C4738); the confirm callback of CONTINUE / item 80 / YES is ResultsLeave (batch 42).

What each choice does (ResultsLeave 0x800C3634, item id = byte +4 of the item, 0x800C36A8): **CONTINUE** (0) -> TRACKSEL (6), or TOURNSEL (7) when the
state +8 low nibble is not 15, or PRERACE (3) when the bonus round is pending; **item 80** (1) -> `0x800C1BA8` + `E_800479DC(0)` (restart the race scene, no
overlay switch); **QUIT** opens A; **YES** (2) -> FRONTEND (1) (0x800C3758-0x800C3768). NO / Triangle only return to B.

Menu sounds are the four words of the style table 0x800C52A0 (data: {0x800C4A0C, 0x800C4A78, 0x800C4AE4, 0x800C4B50}), each a
`SoundPlay(0x800C528C, 0x800C5274, sound, 0, ..., volume)` with volume = effects-volume byte state +0x3A9 * 1662 (0x800C4A18-0x800C4A64):
word 0 = 0x800C4A0C sound 2 (after every cursor move, EXE 0x80061F20-0x80061F5C); word +4 = 0x800C4A78 sound 2 (after a value change of a choice item, EXE 0x80062064-0x8006209C;
never fired here: no choice items); word +8 = 0x800C4AE4 sound 1 (confirm on a button / link, EXE 0x80062134-0x80062164); word +12 = 0x800C4B50 sound 3 (back to the parent, EXE 0x80062124-0x80062150).

### 59.2 The item draw callback 0x800C3054 (read for context; its rows are left to the other worker)

`(screen, item, player, selected)`: draws nothing while the slide offset (halfword 0x800C52CC) is not 0 (0x800C309C-0x800C30A4). The row index is
`(item - (screen + 0x50)) >> 5`, plus 1 on screen A (0x800C3068-0x800C3094: the title takes row 0). Rows are centred on the screen width, at y = 0x800C53F0 + 10 * row
(0x800C53F0 = panel bottom - 31, set in 59.4). Selected item: colour `E_8002CC6C(0)` plus a highlight bar `0x8002C824` of text width + 48 (0x800C3168-0x800C31AC);
screen title (screen +4) in colour 3 (0x800C30C4-0x800C3108); an unselected item whose per-player mask byte (+0x0C) is non-zero in colour 1 (0x800C31B8-0x800C321C).

### 59.3 The sliding-in animation and the draw order (ResultsTableDraw 0x800C3244)

- **Slide**: halfword 0x800C52CC starts at **462** and 0x800C52C0 (speed) at **44** (initial data). Each 20 ms step (`ClockNow(1)` delta / 20, 0x800C3270-0x800C32A8; stamp 0x800C5308)
  does speed -= 2 and offset -= speed (0x800C32C4-0x800C32E8): 42 + 40 + ... + 2 = 462, so the offset reaches exactly 0 after **21 steps (about 0.42 s)** with an ease-out.
  Everything is drawn at x - offset, so the whole table (panel, rows, title) **slides in from the left**. The menu rows (59.2) appear when it ends.
- Order: panel `0x800C2A10` (59.4), title text 85 **RACE RESULTS** through `0x800C2B70` (0x800C32F8-0x800C3308), then per mode (jump on state +4 bits 6-8, 0x800C335C-0x800C339C):

| Mode | Rows (loop over the racers, count = state +4 bits 9-12) | Proof |
|---|---|---|
| 0 VS | `0x800C21C8` rank medal; the WINS counter `0x800C1E70` when at least 2 humans; row `0x800C2CD0` | 0x800C33A8-0x800C33DC, 0x800C344C |
| 1 VS TEAMS | no racer loop: for team 0-3 whose byte 0x800C52C4 + team is set (teams in play, filled by `ResultsRankPlayers`): `0x800C2E44` | 0x800C35C0-0x800C3608 |
| 2 CHALLENGE | rank medal, best lap `FormatTime(player +0x40)` text at x + 96, y + 15 (colour 0x80068B28, flags 0x11), row `0x800C2CD0` | 0x800C33E4-0x800C3454 |
| 3 TIME-TRIAL | only racers with a profile (`+0x4A` != -1): rank medal unless `OnePlayerRules`; every 4 s the cell alternates (clock mod 4000 < 2000 and >= 2 humans -> WINS counter, otherwise the best lap text); row `0x800C2CD0` | 0x800C345C-0x800C3584 |
| 4 bonus | `ResultsLivesPanel` 0x800C4D84 (the LIVES panel appears **in the bonus-track results**, not in the CHALLENGE results as batch 42 wrote) | 0x800C3588 |

### 59.4 The panel, the title bar and the row positions

- `0x800C2A18` (entry 0x800C2A10) **sizes the panel** by the number of racers n = state +4 bits 9-12 and writes the rectangle 0x800C5398 `{x, y, w, h}`: n >= 7 -> (57, 33, 398, 187);
  n >= 5 -> (57, 47, 398, 155); n >= 3 -> (57, 62, 398, 123); else (57, 71, 398, 114); mode 4 (bonus) -> (96, 30, 320, 190) (0x800C2A24-0x800C2B1C).
  x -= slide offset; **0x800C53F0 = y + h - 31** = y of the first menu row (0x800C2B34-0x800C2B54); the frame is drawn by `0x8002CAB4(rect, sprite 13 = sheet + 364)` (0x800C2B58).
- `0x800C2B70(text)`: the heading, centred on x = 256 - offset at y = panel y + 8: text (colour 0x80068B28, flags 18) and a bar of three sprites behind it, middle sprite 22 stretched by
  `0x800519D4` over text width + 20 (width from `0x800540D0`), end caps 21 and 23 (sheet + 588 / 616 / 644, 0x800C2C00-0x800C2CA8).
- **Row slots**: the table 0x800C53C0 holds (x, y) halfwords per slot; slot s of the rank order table 0x800C53A8 is filled by `0x800C3D60` (batch 42 / other worker) from the layouts in the data:
  8 racers: left column x = 69, y = 61, 93, 125, 157, right column x = 262 (0x800C5324); 5-6: y = 75, 107, 139 in both columns (0x800C5344); 3-4: y = 90, 122 (0x800C535C); 2: y = 99 (0x800C536C); 1: (164, 99) (0x800C5374);
  teams: 4 teams (69, 90), (69, 122), (262, 90), (262, 122) (0x800C530C), 2 teams (69, 99), (262, 99) (0x800C531C). Rank r takes slot r, so **the first row is the winner, filled column by column**.
- **A row** is a box 180 x 27 at (x - offset, y) (`0x8002CCDC`, 0x800C2CE8-0x800C2D40; team rows 0x800C2F28), containing from the left: the rank medal (x + 3), the portrait cell (x + 36, 40 x 26),
  the text cell (WINS at x + 128, y + 15; best lap at x + 96, y + 15).

### 59.5 The cells

| Function | What it draws | Proof |
|---|---|---|
| `0x800C21C8(player)` | **rank medal**: sprite 25 + rank (byte +0x4B; the 4 digit-like sprites, 700 + 28 * rank) at (x + 3, y + 3) and a second sprite 34 + (rank + 1, or 0 for rank 3) (offset 952 + 28 * ...) at x + 5 + the width table 0x800C52D4 {15, 18, 19, 17}: **an ordinal digit plus a suffix (1st 2nd 3rd 4th) (?)** | 0x800C2228-0x800C22D8 |
| `0x800C26A8(team)` | the same medal for a team: rank from the byte table 0x800C52C8 | 0x800C270C-0x800C27C8 |
| `0x800C1E70(player)` | **WINS counter**: text 57 formatted `%s : %d` (0x800C1B88) with the wins byte +0x4D, at (x + 128, y + 15) in light grey with a dark drop outline (colours 0x82808080 / 0x82303030, 0x800C1B80). For the first 2 s the **winner of the race** (byte 0x800C52B8 + slot) shows the count **minus one**, after that the full count: **the win counter ticks up 2 s after the table appears**; from 2 s to 4 s the winner's text blinks (clock mod 500 < 350, ring of 4 outline draws at +/-3, +/-1) | 0x800C1EA4-0x800C219C; 0x800C1F04-0x800C1F78 |
| `0x800C22FC(team)` | the same counter for a team (first player whose team +0x2C matches, wins byte of that player, flag byte of the team) | 0x800C2394-0x800C23DC, 0x800C2450-0x800C2494 |
| `0x800C27F4(player)` | **portrait cell**: sprite 1 + character (+0x24) at x + table 0x800C52EC[character] - 10 (12 entries 62...90) (?: a name plate), the 40 x 26 picture = sprite **38 + 9 * character + frame (+0x34)** (9 frames per character (?)) at (x + 36, y + 1), and a translucent dark rectangle 0x800C5304 over it: always in multiplayer, blinking at 1 Hz (clock mod 2000 < 1000 skips it) for the profile player of a 1-player race with 2 racers or more | 0x800C282C-0x800C29E8 |
| `0x800C2CD0(slot)` | **player row**: portrait cell, framed box 180 x 27, and a 1 Hz blinking highlight outline (RectFill, colour 0x82404040, grown by 1) for the profile player of a 1-player race | 0x800C2D34-0x800C2E28 |
| `0x800C2E44(team)` | **team row** (mode 1): team badge sprite **154 + team** (offset 4312 + 28 * team) in the 40 x 26 cell, the box, the same blink, then the team medal (0x800C26A8) and the team WINS (0x800C22FC) | 0x800C2E80-0x800C3038 |
| `0x800C4BC8` ResultsLivesIconZoom | the lives number sprite (700 + 28 * state +0x16 = sprite 25 + lives) zoomed **from 6.0 down to 1.0**: scale words 0x800C5378 / 537C / 5380 start at 0x6000 and fall by 819 per 20 ms step to 4096, then a scale matrix `0x8001A9A0` and `0x80051818` draw it centred on (x, y). large-functions.md (ResultsLivesIconZoom) wrote "rises": the code subtracts (0x800C4C48-0x800C4C78). Sprite 25 + n is the digit n + 1 if sprites 24.. are the digits: the lives byte may count lives beyond the current one (?) | 0x800C4BF4-0x800C4D60 |

### 59.6 Findings on the questions of batch 42

- **Lives**: the only store to state +0x16 in RESULTS is the increment of 0x800C1D28 (bonus mode). There is no decrement and **no CHALLENGE GAME OVER in RESULTS**: the only texts it draws
  are 57 (WINS), 85 (RACE RESULTS), 50 (LIVES) and the menu texts 32-34, 80, 149, 150 (scan of every `TextGet` call: 0x800C1F38, 0x800C1F7C, 0x800C2410, 0x800C2454, 0x800C3304, 0x800C4F00). Also no "NEW RECORD" text.
- The VS table shows **WINS (byte +0x4D)**, not the point total (the points `state +0x364 + p` only feed the team ranking, 0x800C3864-0x800C3870).
- The VS TEAMS ranking function `ResultsRankPlayers` 0x800C3794 (read for context, its row is left to the other worker) ranks **teams**, not players: it fills 0x800C52C4 (teams in play) and the count 0x800C52C2,
  walks the threshold from the win target down to 0 and gives each team in play a rank in team order, sets the winner flag 0x800C52B8 + team for rank 0 and adds 1 to the wins byte of every member of the winning team (0x800C3888-0x800C38F8);
  with 3 or more teams the slots come from 0x800C530C, with 2 from 0x800C531C (0x800C3924-0x800C39B0).

### 59.7 Data block 0x800C5270 (not code)

0x800C5274 resource table of RESULTS.MNG (filled by the unpack at 0x800C1D98; sprite sheet pointer 0x800C5284, font pointer 0x800C53E0); 0x800C5298 current menu; 0x800C52A0 menu style (4 callbacks);
0x800C52B0 / 52B4 the screens B / A; 0x800C52B8 winner flags; 0x800C52C0 slide speed; 0x800C52C2 teams in play; 0x800C52C4 team-in-play bytes; 0x800C52C8 team rank bytes; 0x800C52CC slide offset;
0x800C52D0 blink colour; 0x800C52D4 / 0x800C52E4 medal suffix x tables; 0x800C52EC portrait x table; 0x800C5304 portrait overlay colour; 0x800C5308 slide timestamp; 0x800C530C..0x800C5374 slot layouts;
0x800C5378 zoom scale; 0x800C5384 zoom timestamp; 0x800C5388 / 5390 row rectangles; 0x800C5398 panel rectangle; 0x800C53A8 rank order; 0x800C53C0 slot positions; 0x800C53E0 font; 0x800C53E8 start time (set by ResultsDecide, 0x800C4034); 0x800C53F0 menu y.

### 59.8 Level changes

New `understood`: ResultsTableDraw, the 59.5 cells, the panel / title / row functions, the menu build, the four menu sounds, the empty callback, the zoom. Not touched (other worker): 0x800C3054, ResultsRankPlayers 0x800C3794 / 0x800C39B0,
RS_800C3D60 and its internal labels 0x800C3DF0, 0x800C3E74, 0x800C3EF8, 0x800C3F7C (branch targets of RS_800C3D60 reached by `bne v0` on values left in v0: they are **not** functions of their own; the tool list counts them).
RESULTS before: 8 of 37 understood; after the rows of this batch: 28 of 37 (75.7 %), of which 3 are the split entries listed above and 1 is a 12-byte empty callback.

### Open questions (batch 59)

- Texts 32 (title of screen A) and 80 (the extra item of a free multiplayer match): the English table is not in the repo, labels not read.
- Who sets the winner flags 0x800C52B8 + player in modes 0 / 2 / 3 (ResultsDecide), and the exact content of sprites 1.., 24-37, 38.. (the sheet is not decoded: medal digits, suffixes, portrait frames are inferred from the indices).
- The meaning of the player field +0x34 (portrait frame): not written in RESULTS.
- Why the lives sprite index is 25 + lives (see 59.5), and whether state +0x16 is decremented in TRACKSEL / CHARSEL (not here).
- Which E_8003419C condition ends the menu (ResultsUpdate 0x800C1DB0) and runs the commit.

## Batch 61 (PRERACE.BIN: the state table, the loading screen, the lineup scene, the prompts)

Every claim carries its proving address (PRERACE.BIN, load base 0x800C1B60). "(?)" = inferred. "State" = EXE 0x80065A0C
(`+4` = word 0x80065A10: bits 6-8 mode, bits 9-12 racer count, bits 13-16 human count; `+0xC` word 0x80065A18).
Text numbers = entries of the English table (2-5 = VS, VS TEAMS, CHALLENGE, TIME-TRIAL; 125 = PLEASE REPLACE YOUR CONTROLLER IN
CONTROLLER PORT %s; 161 = BONUS TRACK!; 174 = PRESS START; 193 = LOADING, all read from the table). New `understood` rows are listed in 61.9.

### 61.0 Corrections to earlier batches

| Earlier claim | What the code says | Proof |
|---|---|---|
| batch 42: "7 records `{info, logic, draw, exit}`" at 0x800C8624 | the table has **8 rows from 0x800C8614** (row = value of `StateGet`, 16 bytes: info, logic, draw, exit). **Row 0** = `{0, 0x800C2394 PreraceLoadCharacterSet, 0x800C2414 (an empty `jr ra`), 0}`; rows 1-7 are the seven states of batch 42, so **batch-42 "state N" = row N + 1** and the symbols `PreraceStateN` follow that old numbering | context 0x800C86BC: +4 entries 0x800C8868, +8 rules 0x800C85F4, +12 rows 0x800C8614 (words 0x800C86C0-0x800C86C8); row words 0x800C8614-0x800C8690; row lookup `(slot word >> 7 & 0x7F) * 16 + [ctx + 12]` in `StateMachineTick` 0x80052DDC-0x80052DF4 |
| batch 42: transitions are scene-routine returns | the rule list at 0x800C85F4 is `{event 0, from n, any group, to n + 1}` for n = 0..6 (words 0x800C85F4-0x800C860C, end -1 at 0x800C8610): **event 0 = next row**. Every handler ends its row with `StateMachineRequest(ctx, slot, 0, 2)` (event 0, priority 2) | 0x800C2518-0x800C2520, 0x800C25AC-0x800C25BC, 0x800C2644-0x800C2654, 0x800C26C4-0x800C26D4, 0x800C273C-0x800C2748, 0x800C27AC-0x800C27BC |
| batch 55: `0x800C4980` "draws the ready prompt" | it draws nothing: it is the **AI hurry** (61.5) | 0x800C4980-0x800C4AEC: only `ClockNow(1)`, `BiosRand`, stores to record +36 |
| batch 55: "`0x800C2CB8` is a two-instruction stub that only reads 0x800682C4" | `0x800C2CB8` is the **first two instructions of the footstep function** `0x800C2CC0` (scheduled before the stack frame); `PreraceRacerPose` calls `0x800C2CB8` (0x800C35E8) and the function tests that word with mask 0x53 (0x800C2CD8) | 0x800C2CB8-0x800C2CC0, 0x800C35E8 |
| batch 55: `PreraceLayout` "table 0x800C87B4 gives (columns, rows)" | the per-count table is **0x800C87CC**, 4 bytes per count n = 1..8: halfwords (first row, second row) = (1,0) (2,0) (3,0) (4,0) (3,2) (3,3) (4,3) (4,4). The two blocks 0x800C879C (n < 4) and 0x800C87B4 (n >= 4) are the **cell-size parameter sets** copied into record +144..+160 | 0x800C5840-0x800C5880 (`addiu v1,v1,-30772`, `lh s2,0(a2)`, `lh s6,2(a2)`), 0x800C5824-0x800C5838 (`slti fp,4` picks -30820 or -30796), 0x800C5A40-0x800C5A90 |
| batch 55 / 42: "team mode (state +4 bits 6-8 = 3)" | by `game-modes.md` **mode 3 = TIME-TRIAL**; there is no team test in the lineup. What the loops call "teammates" are the slots whose player byte +74 (batch 59: +0x4A profile (?)) equals the presser's, and the table 0x800C9070 + byte (filled by `PreraceStageReset` for mode 3 only) keeps one slot per such byte. The meaning of the byte is open | 0x800C43A4-0x800C43B4, 0x800C4224-0x800C4234 (loop), 0x800C48CC-0x800C496C (table fill) |
| batch 55 open question: "the record `0x800C8770` passed to `ZoneFormationPoint`" | `0x800C8770` is the **base of circuit chunk 11 (track markers, 20-byte records)**, stored by the PRERACE chunk handler `0x800C8424`; the walk-in passes it as the "zone" (the first marker, whose halfwords +6 / +8 give the yaw and byte +15 the "zone kind" 1 or 3) | 0x800C8424-0x800C843C (`sw a0,-30864`; returns `a0 + 20 * a1`), 0x800C68F4 (`lw a1,-30864(t1)`), 0x800C691C (`jal 0x8002A0F8`), `formats/tables.md` chunk 11 |
| batch 42: scene "routine `0x800C6D78`" | its real entry is **0x800C6D70** (first two instructions, `lw state+4`, sit before the frame; the row-6 handler calls 0x800C6D70, 0x800C279C). Same split for `PreraceInit`: the real entry is **0x800C1EC0** (called by 0x800C239C; 0x800C1EC0-0x800C1EC4 load the init flag 0x800C85F0 that the `bne` at 0x800C1ED4 tests) | 0x800C6D70-0x800C6D78, 0x800C1EC0-0x800C1ED4 |

### 61.1 The state table, row by row

Row = `StateGet` index (`title bar` and `draw` columns are what the player sees; row flag = byte 3 of the info word, `StateFlagsOfSlot`).

| Row | Logic (symbol) | Draw (symbol) | Info | Waits for / does | Proof |
|---|---|---|---|---|---|
| 0 | 0x800C2394 `PreraceLoadCharacterSet` | 0x800C2414 `PreraceDrawNone` | 0 | (one tick (?)) runs the set-up `PreraceInit` (flag 0x800C85F0 makes it run once), queues the circuit character set `.GC` (`CircuitCharacterSet`, mask = state +0x1A4) and, when 0x800682C4 is non-zero, `VEHICLES.MNG`; the first tick's timeout (info byte 2 = event 0) moves on | 0x800C239C, 0x800C23BC-0x800C23D4, 0x800C23E8-0x800C23FC; rule 0x800C85F4 |
| 1 | 0x800C241C `PreraceState0` | 0x800C2550 `PreraceStateDraw0` (`PreraceDrawScene(0)`) | 0x0100FFFF | calls `PreraceSceneUpdate` (0x800C8404, returns 1), then waits until the loader reports status 3 (`E_8002C0B4(1)`) **and** the scene fade 0x800C8878 is 4096; then `0x80034418` + `RacersCreate`, loop sounds, queues the race overlay (`OverlayRequest(2, 1)` = GAME row), `CircuitLoad`, event 0. Shows: the empty cells, LOADING bar. The fade starts only 2000 ms after `PreraceStageReset` (0x800C48B4 stores `ClockNow(1) + 2000` in 0x800C8880; `PreraceSceneDraw` adds `frame time << 3` per frame once the clock passed it: 0x800C61DC-0x800C6230), so this row lasts at least about 2 s | 0x800C2440-0x800C2520, 0x800C2468-0x800C2470 |
| 2 | 0x800C2570 `PreraceState1` | 0x800C25F0 `PreraceStateDraw1` (`DrawScene(1)`) | 0x0100FFFF | waits for the circuit `.GT` (status 3), then `AttackModulesLoad` + `ObjectModulesLoad`, event 0; every tick `PreraceSceneHold(StateJustEntered)`: **the racers now stand in their cells and the players can already press ready** | 0x800C2588-0x800C25BC, 0x800C25C0-0x800C25D0 |
| 3 | 0x800C2610 `PreraceState2` | 0x800C267C `PreraceStateDraw2` | 0x0100FFFF | waits for the code modules (status 3), then `PreraceAiDeadlines` (0x800C8384), event 0; `PreraceSceneHold(0)` | 0x800C2628-0x800C2658 |
| 4 | 0x800C269C `PreraceState3` | 0x800C26F4 `PreraceStateDraw3` | 0x0100FFFF | `PreraceSceneHold(0)` until it returns 1 (every slot of 0x800C8774 ready), then event 0. **PRESS START is shown in this row only** (61.3) | 0x800C26B4-0x800C26D4 |
| 5 | 0x800C2714 `PreraceState4` | 0x800C2768 `PreraceStateDraw4` (`DrawScene(0)`) | 0x0200FFFF | `PreraceSceneWalkIn` (0x800C678C); always returns 0, asks for event 0 itself (`StateMachineRequest(ctx, -1, 0, 3)`, 0x800C6D34) when the word 0x800C893C is above 0 | 0x800C2728-0x800C2748 |
| 6 | 0x800C2788 `PreraceState5` | 0x800C27DC `PreraceStateDraw5` | 0x0200FFFF | `PreraceSceneWalkInEnd` (entry 0x800C6D70); always returns 0, asks for event 0 itself (0x800C7068) once racer 0's z / 32 is above 0 | 0x800C279C-0x800C27BC |
| 7 | 0x800C27FC `PreraceState6` | 0x800C2838 `PreraceStateDraw6` | 0x0200FFFF | `PreraceSceneFinal` (0x800C7098); non-zero -> **`OverlayAdvance` (0x800473B0): hand-over to the race overlay queued in row 1** | 0x800C2804-0x800C2818 |

Info word: byte 3 is a **draw flag**: 1 for rows 1-4 (lineup in cells), 2 for rows 5-7 (walk-in in the world view); `PreraceDrawScene` tests it with `StateFlagsOfSlot(ctx, 0) & 2` (0x800C7E64-0x800C7E6C) and then also runs `PreraceWorldPass` (61.4). Bytes 0-1 (0xFFFF) and byte 2 (0 = event 0) are the timeout of `StateMachineTick` (open question: units, 65535 would be a safety timeout (?)).
`PreraceUpdate` / `PreraceDraw` (0x800C21EC / 0x800C2238) are the state-table row of the EXE (batch 42, unchanged).

### 61.2 Set-up, weights and exit

- **`PreraceInit` (entry 0x800C1EC0, symbol at 0x800C1EC8)**, once (flag 0x800C85F0 set at 0x800C21D4): loads `PRERACE.MNG` into 0x80068A80 and unpacks it into the record 0x800C8698 (0x800C1EE0-0x800C202C); `RaceSetup` (0x8002F180) when the mode (`state +4 >> 6 & 7`) is 2 or 4 (0x800C1F04-0x800C1F28); vehicle selector `E_8002F774` -> 0x800682C4, and **state +0xC bits 5-8 := 1 / 4 / 3 / 2 / 0 for selector 1 / 2 / 0x10 / 0x40 / other** (0x800C1F44-0x800C1FF8, the table of `locomotion.md` section 1); `FramePeriodSet(2, 1)`, `BackgroundSet(1, 0, 0, 0)` (0x800C2000-0x800C2018); a sound of the PRERACE bank (`SoundPlay(record + 24, ..., index 0, priority 4)`, volume from state +0x3A9: 0x800C2034-0x800C208C); initialises eight 16-byte records at 0x80078710 (byte 0 = 2 x index, the rest 0: 0x800C2094-0x800C20C4), the buffer that the `.GC` load of row 0 fills (0x800C23CC-0x800C23D4) (?); **ambient light: `GteSetBackColor(0x800C86CC)` = bytes (128, 128, 128)** (0x800C20D0-0x800C20D4; no other light is set here (?)); three drawing lists (allocated at 0x800C8858 / 5C / 60, set up with sizes 244 and 122: 0x800C20DC-0x800C2148); the two model lists 0x80065044 / 0x80065048 (0x800C214C-0x800C2168); `ProjectionSetup(H = 512)`, `CameraInit`, `CameraSetAspect(widescreen byte +0x3AE, FeatureOn(8))`, `E_8002A5A8` (re-rolls the formation jitter table 0x800761F0, 0x800C2180-0x800C21A0), `PreraceStageReset`, a screen fade `0x80033FF0(-1, 1, 4096, 0)` and `PreraceLoadWeights`.
- **`PreraceLoadWeights` 0x800C1C00**: builds up to 8 halfword weights (jump table 0x800C1B68, cases in order) and normalises them to a total of 4096 (loop 0x800C1E3C-0x800C1E88), then `E_8002C4DC(count, weights)` stores them in the loader record (0x80065660 +0x54..); `E_8002A9A8` (the loader's progress) returns the sum of the finished steps. Weights: **100 x n** with n = state +8 bits 8-11 (case 0, 0x800C1C64-0x800C1C98); **20** only when 0x800682C4 is non-zero (case 1, the `VEHICLES.MNG` load); **240**; **16**; **1000** (cases 2-4); **114** only when `CircuitCurrent()` = 12 (case 5, 0x800C1D54-0x800C1D84); **25** only in mode 3 (case 6, 0x800C1D8C-0x800C1DC4); **15 x n** when the mode is not 3 (case 7, 0x800C1DC8-0x800C1E08). Which file each step is: the 20 is `VEHICLES.MNG`, the 1000 is the largest step (the circuit `.GT` (?)); the others (?).
- **`PreraceExit` 0x800C226C**: when the flag 0x800C85F0 is set, frees the three drawing lists (0x800499E0 x3), `0x80054B1C(0, 0x00FFFFFF)`, `MngUnload(0x800C8698)` and clears the flag (0x800C2280-0x800C22CC).
- **`PreraceStageReset` 0x800C4780** (called by init, 0x800C21A8): ready mask 0x800C8774 := 0xFF, then bit n cleared for each of the `state +4 >> 9 & 0xF` racers (0x800C47A4-0x800C47D4: a slot is "done" when it has no racer); for 8 stage records (192 bytes at 0x800C88D0): clears racer +900 (step time) and +952 of the 8 racer pointers, +32 (ready) := 0, +33 := 1 (not read elsewhere (?)), z velocity +120 := 327, voice id +188 := -1, facing +60 / +64 := 2048, every flag and timer to 0 (0x800C47F4-0x800C4894); scene fade 0x800C8878 := 0 and 0x800C8880 := now + 2000 (0x800C48A8-0x800C48B4); `PreraceDriftInit`; `CameraPresetSelect(5, 0)`; in mode 3 fills the 8-byte table 0x800C9070 with -1 and gives each human's byte +74 its first human index (0x800C48CC-0x800C496C).

### 61.3 Title bar, LOADING / PRESS START, progress bar

`PreraceTitleBar(offset)` 0x800C2858 (called by `PreraceDrawScene` with the slide offset 0x800C8778, 0 at rest; every y below is `- offset`):
1. the progress rectangle {256, H - 23, 128, 6} is built first (0x800C28E8-0x800C2914; the screen record is 0x8007924C: +12 width, +14 height, +36 frame time word 0x80079270; a second, full-width rectangle {0, 14, W, 13} is also built (0x800C2898-0x800C28C8) but its use was not found);
2. title text = `sprintf("%s : %s", modeText, circuitName)` (format 0x800C1BC8): modeText = text (mode + 2) for mode 0-3, text **161 BONUS TRACK!** for mode 4 (0x800C2934-0x800C2954), circuitName = `E_8002FD28(state +4 & 0x3F, state +0xC >> 1 & 1)` (0x800C2978-0x800C29AC); drawn centred (x = W / 2, y = 18, flags 0x12) with the font 0x800C8888 (0x800C29B0-0x800C29F0);
3. **StateGet < 4 (rows 0-3): LOADING.** `PreraceLoadingBar` (0x800C22E4: `E_8002A9A8` progress p in 0..4096 -> filled width `p x 49 >> 11` of 98 px, two `RectFill`s: done part then the rest, colours 0x800C8798 = (192, 192, 192) for the done part and 0x800C8790 = (48, 48, 48) for the rest) and the text `sprintf("%s : ", text 193)` (format 0x800C1BD0) right-aligned (flags 0x13) at the bar's left end (0x800C2A04-0x800C2AF0);
4. **StateGet = 4 and humans (state +4 bits 13-16) > 0 and 0x800C8788 = 0: text 174 PRESS START**, drawn with colour (v, v, v), v = `0x800C8ED4 x 7 x 32 >> 12` (0x800C2A50-0x800C2AF0). So PRESS START appears only while the loaded lineup waits for the humans (row 4); rows 5-7 show the bar without text;
5. the decoration: a 15-pixel-high strip from sheet sprites 644 (left cap), 672 (stretched, via `0x800519D4`) and 700 (right cap) over {64, 14, W - 128} in grey 0x808080 (0x800C2AFC-0x800C2B9C).
`0x800C8ED4` is a pulse envelope computed in `PreraceDrawScene` (no prompt only): counter 0x800C8ED8 += 4 x frame time (mod 4096); value 4095 while the counter < 500, `4596 - (counter - 500) x 2.048` up to 2000, then 0 (0x800C7DC8-0x800C7E40). The counter is reset to 0 whenever a racer becomes ready (0x800C3A40, 0x800C41E4, 0x800C4358, 0x800C44D4). The same value brightens the ready cells (61.4).

### 61.4 The lineup scene

`PreraceDrawScene(flag)` 0x800C7CDC (every row's draw): (a) if 0x800C8788 != 0 draws the controller prompt (61.6); (b) racer count n = `state +4 >> 9 & 0xF`, except **mode 3 with one human and no other** (`state +4 & 0x1FE1C0 == 0x20C0`), where n = 1 (0x800C7D54-0x800C7D7C); (c) when the slide offset 0x800C8778 is below the screen height: `PreraceLayout(n, offset)`, `PreraceTitleBar(offset)`, the pulse above, `ProjectionSetup(H = 96)` and `PreraceSceneDraw(flag, n)`; (d) when the row flag has bit 1: `ProjectionSetup(H = 512)` and `PreraceWorldPass(n)`.

**Stage records** (192 bytes at 0x800C88D0 + 192 x i; batch 55 list plus):

| Offset | Use | Proof |
|---|---|---|
| +0 / +2, +4 / +6, +8 / +12 | cell x, y, width, height, half width / half height | `PreraceLayout` 0x800C594C-0x800C59C0, 0x800C5A20-0x800C5A3C |
| +16 / +20 | OT depth base 1026 + 128 x i / 128 | 0x800C59F8-0x800C5A08 |
| +32 | ready flag: the cell brightens (61.4 colours) | 0x800C4FDC |
| +136 | vertical extent written at the end of `PreraceBackdrop` (0x800C57BC), read by `PreraceCellPanel` as the panel height (?) | 0x800C57BC, 0x800C4FB8 |
| +140 | first-row flag | 0x800C5960, 0x800C59CC |
| +144, +146 / +148 / +152 / +156, +158 / +160 | grid parameters of the block 0x800C879C / 0x800C87B4 (tile counts, offsets) read by `PreraceBackdrop` | 0x800C5A40-0x800C5A90, 0x800C5374-0x800C53B4 |
| +168 / +170 (u16) | projected foot point of the racer on screen plus the cell origin (written by `PreraceSceneDraw`) | 0x800C602C-0x800C6050 |
| +172 / +176 | projection deltas of two reference points (?) | 0x800C600C-0x800C6028 |
| +180 | scratch of `PreraceCellRing` | 0x800C4C9C |

`PreraceSceneDraw(posed, n)` 0x800C5C8C: per cell: camera preset 5 target = the racer's position / 32 (+388 / +392 / +396 of the racer) with a blend of 0 (0x800C5CF8-0x800C5E54, `CameraPresetSetTargetPos(5, 0, ...)`, `CameraPresetSetTarget(5, 0, angles at 0x800C87EC)`), screen centre = the cell centre (`CameraScreenCentreSet(+8, +12)`), OT window = cell depth (`SetOtWindow` + the 0x800482C4 clip, 0x800C5E74-0x800C5E90); when `posed` is set it copies the racer position into its model node (+784) and draws its two models (`ModelListDraw` of +740 / +744 / +780), projects the foot point (GTE RTPT 0x800C5FF0) into +168..+176; then **`PreraceBackdrop`, `PreraceCellPanel`, `PreraceCellRing`**, the clip is reset to the full screen, and finally the **character plate** (`SpriteDraw2D` of sheet entry character + 3, 28 bytes each, centred under the cell: 0x800C6170-0x800C61C8). Afterwards the scene fade 0x800C8878 grows (61.1 row 1).
`PreraceBackdrop` 0x800C5150: **fog / far colour**: the three colour words at 0x800C1BF0 / BF4 / BF8 are (144, 136, 184), (94, 152, 182), (48, 78, 122) (code byte 0x80); the first is loaded as the GTE far colour `FC = colour x 16` (`ctc2 $21-$23` at **0x800C5488-0x800C5490**) and the tile colours are depth-cued (`DPCS`, 0x800C54CC / 0x800C54EC) towards it; when the record is ready (+32) each channel is pulled towards 192 by the pulse 0x800C8ED4 (0x800C51FC-0x800C5380); tiles: rows `+152 x 256 >> 12 + 3`, columns from +144 / +146, 128-unit steps (0x800C53E4-0x800C5434), drawn with `PreraceQuadG4`. `PreraceCellPanel` 0x800C4FB0 draws one flat quad {0, 0, +4, +136} in (143, 136, 183) brightened towards (192, 192, 192) by the pulse when ready (0x800C4FBC-0x800C5048). `PreraceCellRing` 0x800C4C28: a ring of 32 segments (angle step 128) around the cell centre (+8, +12): inner radius `fade x (h/2 - 7) >> 12`, outer `fade x h/2 >> 12` (fade = 0x800C8878), one Gouraud quad (mode 131 = ABR 2) and one flat quad per segment (0x800C4C5C-0x800C4F78); the visual intent (a halo around the racer (?)) is not proven.
`PreraceQuadG4(verts, colours, mode, depth)` 0x800C4AF0 is the primitive writer shared by the three: it takes 44 bytes from the primitive buffer (cursor 0x80068AFC), fills a code 0x38 Gouraud quad (+15 = 56, +3 = 10 words) with an E1 draw-mode word (`mode` 128 = opaque, 129-132 = ABR 0-3) and links it into the ordering table slot `depth` (0x800C4B30-0x800C4C1C).
`PreraceWorldPass(n)` (true entry 0x800C6264, body 0x800C626C): for rows 5-7 only: camera preset 5 target = racer 0's position (`z` limited by 0x800C877C, 0x800C62D4-0x800C6318), centre = screen centre, full-screen OT window (0x800C6334-0x800C63D8), `ModelListDraw` of each racer's two models (0x800C63E8-0x800C6420), `PreraceDriftDraw`, `0x80038064`, `RacerEffectsDraw`. This is the pass in which the racers walk out of their cells. `PreraceRacerPlace(racer, record)` 0x800C5AD0 (called per racer at the start of the walk-in, 0x800C6838) inverts the cell projection of +168..+176 with two `FixDiv`s and calls `RacerSetPosition`, so the racer does not jump when the view changes (?).
`PreraceDriftInit` 0x800C7EB0 fills 32 points (12 bytes at 0x800C8EF0): x, y = sin / cos of a random angle x (1000 + random), z = random 0..9000 - 5000 (0x800C7EE4-0x800C7F70); `PreraceDriftDraw(recycle)` 0x800C7FA4 moves each point z -= 256 per frame, wraps it to +4000 when `recycle` is set (else holds it at -5000), fades its colour for z > 1000 and draws a small semi-transparent quad from the projected point (0x800C7FE4-0x800C8250). A field of points flowing towards the camera (?); drawn in `PreraceWorldPass` with `recycle = (now > 0x800C8EE4)` (0x800C6450-0x800C6474).

### 61.5 Ready, AI and the footsteps

- **Ready** is the byte 0x800C8774 (batch 55): a press of action 18 (`PreraceRacerControl`) or the AI deadline sets the slot's bit, plays sound 8, resets the pulse counter and stops the loop sound.
- **`PreraceAiDeadlines` 0x800C8384** (row 3, once): record +36 of the 8 slots := `ClockNow(1)` + `rand >> 3` x 4000 >> 12 = 0..3906 ms (0x800C83AC-0x800C83D8). Before that +36 is 0, and `PreraceRacerInput` skips its deadline test for `+36 <= 0` (0x800C3948-0x800C3950): the AI racers only wander until the circuit and modules are loaded.
- **`PreraceAiHurry` 0x800C4980** (called by `PreraceSceneHold`, 0x800C6750): when there is at least one human (`state +4` bits 13-16) and **every human racer** (racer +796 bit 0 clear) has its ready bit set (0x800C49B4-0x800C4A14), every AI racer whose deadline is later than now + 250 ms gets `now + (rand >> 3) x 250 >> 12` (0x800C4A6C-0x800C4AAC): once all humans are ready the computers follow within 0.25 s.
- **`PreraceFootstep(racer, record)` 0x800C2CC0** (entry 0x800C2CB8; called at the end of `PreraceRacerPose`): only on foot (`0x800682C4 & 0x53 == 0`: bee 1, jet-ski 2, wheeled 0x10, skateboard 0x40), when the pose speed +84 is non-zero and the animation / forward flags +30 / +27 are clear (0x800C2CD8-0x800C2D0C): interval = 50 + 200 x (4096 - speed) / 4096 ms (50 ms at full speed, 250 ms at the slowest); when the racer's step time (+900) has passed, `SoundPlay(PRERACE bank 0x800C86B0, racer, index 4 | (rand & 3), priority 1)` with the volume from state +0x3A9, a pitch step when racer +800 bit 3 is set (`SoundVoiceSetPitchRaw`) and bit 3 toggled (0x800C2D14-0x800C2E28): **a randomly chosen walking step sound**, alternating pitch (?).
- Voices (batch 57): `PreraceVoice1` (ready), `PreraceVoice3` (pad action 14 / 16), the walk-in voice (kind 4) and the final hops (kind 6): unchanged.

### 61.6 The controller prompt

When `PreraceSceneHold` finds a human racer whose `PadConfig` is 2 it stores its 1-based index in 0x800C8788 (batch 55). `PreraceControllerPrompt` 0x800C2BC8 (from `PreraceDrawScene`): `PlayerPort(index - 1)` gives the pad port, `0x8002E8D4(port)` tests bit `port` of the byte 0x800765CA (a multitap flag (?), 0x800C2BE4-0x800C2C20); line 1 = `sprintf("PLAYER %d", index)` (format 0x800C1BD8) drawn by `PreraceMsgFirstLine` (0x800C8514: font 3, centred, opens the 3-line box record 0x800C8EE8 and the cursor 0x800C8784); line 2 = text 125 with `%s` = `0x8002F860(port, tap flag)` (the port label (?)), drawn by `PreraceMsgLine` (0x800C847C: next cursor line, widest text kept in 0x800C878C); then `PreraceMsgFrame(0x800C8EE8)` (0x800C826C) draws the box around it: left cap (sheet 644), stretched strip (672) over the text width + 20, right cap (700) and the frame (`0x8002CAB4`, sheet 756). While the prompt is up neither the pulse nor PRESS START is updated.

### 61.7 Hand-over and small handlers

- Hand-over: `PreraceSceneFinal` returns 1 when the counter 0x800C88C0 reaches 4 (batch 55) -> row 7 calls `OverlayAdvance` -> the race overlay queued by `OverlayRequest(2, 1)` in row 1 (0x800C24F4-0x800C2500, 0x800C2818); the racers, circuit and modules are already loaded by then, so the race starts without a further load.
- `PreraceSceneUpdate` 0x800C8404: `E_800271F0(1)` (camera preset update, model instances), returns 1; used by row 1 as its gate (0x800C2440-0x800C244C).
- Circuit chunk handlers (the table at 0x800C8700, entries 5 and 11 at 0x800C8714 / 0x800C872C, same 24-byte spacing as the EXE table entries 0x800650C0 / 0x800650D8 = `CameraZonesSet` / `MarkersSet`): `PreraceCameraZonesChunk(base, count)` 0x800C8440 calls `CameraZoneSetCurrent(base + 8 x count - 8)` and returns `base + 8 x count`; `PreraceMarkersChunk(base, count)` 0x800C8424 stores `base` in 0x800C8770 and returns `base + 20 x count`. So during the lineup the camera zone is the last record of chunk 5 and the formation origin is marker 0 (?). How the loader finds this overlay table is not read (open).
- Data, not code: 0x800C85F4 (listed as a 256-instruction "function") is the rule list, state table, context and handler tables (61.1); no row.

### 61.8 Open questions (batch 61)

- Info word bytes 0-1 (0xFFFF) of the rows: units and effect of the timeout (65535 ms (?)); the clock selector bits of the slot word.
- `PadConfig` = 2: what the controller state really is (unplugged / wrong type); who clears 0x800C8788.
- Mode 3 loops: what the player byte +74 means (profile (?)) and why only mode 3 builds the table 0x800C9070; what the second, hidden racer of a TIME-TRIAL cell count n = 1 is (the ghost (?)).
- `PreraceLoadWeights`: which load each weight stands for (only the 20 = `VEHICLES.MNG` is likely), and the meaning of state +8 bits 8-11; circuit 12 (weight 114).
- The loader reaches the overlay chunk handler table (0x800C8700) by a path not read.
- `0x80038064` and `0x8003977C` calls in `PreraceWorldPass`/`PreraceSceneHold` (character id 5 gesture); `RacerSetPosition` in `PreraceRacerPlace` (exact inverse); `PreraceRacerSlide` (0x800C3624).
- The three colour words at 0x800C1BF0.. and the meaning of 0x800C86D0-0x800C86E8 (words 0x00182020, 0x00608080, 0x00108010, 0x00003000, 0xFFFF6000, ...): not read.
- Whether the pulse (61.3) is also meant to be the PRESS START flash (probable).

### 61.9 Counters

PRERACE.BIN before this batch: 16 of 60 `understood` (26.7 %). Rows of this batch (applied to `symbols.toml` after review): 33 new `understood` (the table rows 0-7 handlers and draws, set-up, weights, exit, stage reset, bar, title bar, prompt and its three box helpers, footstep, AI hurry and deadlines, the primitive writer, scene and world draw, the chunk handlers, ...), 5 `described` rows renamed or refined (Backdrop, CellRing, CellPanel, DriftInit, DriftDraw). Not rows: 0x800C1EC0, 0x800C2CB8, 0x800C6264, 0x800C6D70 (the first instructions of `PreraceInit`, the footstep, `PreraceWorldPass`, `PreraceSceneWalkInEnd`: scheduled before their stack frames) and 0x800C85F4 (data). After the rows: 49 of 60 (81.7 %) by the status count, 49 of 55 real functions (89 %).
