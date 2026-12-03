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
(`FormatTime`, TT: best lap) and the **LIVES** panel 0x800C4D84 (text 50) in the CHALLENGE. A score table uses the sprites of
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
