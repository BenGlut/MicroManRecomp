# Tournaments and the CHALLENGE ladder (TOURNSEL.BIN, RESULTS, RaceSetup; read in batch 43)

How a VS tournament is played (TOURNSEL.BIN), how the one-player CHALLENGE ladder advances and what
"success" means in each mode, how wins and bonus rounds are counted. It builds on `tracksel.md`
(the grid and the tournament lists), `results-prerace.md` (RESULTS), `game-modes.md` (modes, bonus
round), `save-data.md` / `charsel.md` (unlocks, levels) and `race-states.md` (events 43 / 44).
Addresses are in the overlay named; "(?)" = inferred. State block = EXE 0x80065A0C (`state +n`).

## 1. Two different things called "tournament" and "challenge"

| | VS TOURNAMENT | CHALLENGE ladder |
|---|---|---|
| Mode | 0 (VS) with the sub-menu entry TOURNAMENT | 2 (one human; also several humans) |
| Who picks the circuit | a **fixed list** copied from TRACKSEL (`tracksel.md` section 5), played in order and **repeated** | the player, on the 8 x 4 grid (`tracksel.md` section 2) |
| Score | **wins**: first player to N wins | none: a pass / fail per circuit (section 4) |
| Screen between races | TOURNSEL.BIN | TRACKSEL.BIN (grid) |
| End | a player reaches N wins -> FRONTEND | never ends: the grid opens up as circuits are passed |

There is **no points table for CHALLENGE**: the table 0x800BDF3C (VS knock-out points,
`race-states.md` section 4) belongs to the VS knock-out only; CHALLENGE uses the rank byte only.

## 2. The VS tournament, step by step

1. **Choosing the tournament** (TRACKSEL, `tracksel.md` section 5): the list (one of five, number in
   state +4 bits 25-27) is copied to state +0x33A, its length goes to state +8 bits 4-7, and the exit
   code 3 clears each player's wins byte `+0x4D` when the track counter (state +8 low nibble) is 0
   and starts **TOURNSEL** (`TrackselExit` 0x8008C648..0x8008C698). The single race keeps the
   nibble at 15 (`0x8008C8D0`: `state +8 |= 0xF`), which is how RESULTS tells the two apart.
2. **Number of wins** (TOURNSEL first screen, text 55 "SELECT NUMBER OF WINS"): the row callback
   `0x80086138` stores the selected row's value + 2 into state +4 bits 28-31 (`lbu 14(a3)`, `addiu 2`,
   `sll 28`, 0x80086188..0x8008619C) and draws it as text 56 "FIRST TO %d WINS"
   (0x80086218..0x80086270). So **N = row value + 2**; the row values were not read (?).
3. **Starting** (`TN_8008787C` 0x8008787C, the confirm callback of that screen): sets the track
   counter to 1 (`state +8 = (state +8 & ~0xF) | 1`, 0x80087908..0x80087918) and the race circuit
   (state +4 bits 0-5) to `list[0]` = the byte at state +0x33A (0x80087920..0x80087938).
4. **After each race** RESULTS (`ResultsLeave` 0x800C3634, choice 0) returns to TOURNSEL when the
   counter is not 15 (`results-prerace.md` 3.5). TOURNSEL's init (the tail of `TN_80085DA4`,
   0x80087268..0x80087374) then: if state +0x12 bit 1 is set (re-entry) adds 1 to the counter
   modulo 16 (0x800872C0..0x800872E4); if the counter is past the list length (state +8 bits 4-7) or
   the byte before the entry is -1 it **wraps to track 1** (0x800872E8..0x80087324); and writes
   `list[counter - 1]` into the race circuit (0x80087328..0x80087360). So the tournament cycles
   through its list as long as nobody has N wins.
5. **Winner test** (`TN_80087A30` 0x80087A30, the confirm callback of the progress screen): scans
   the humans for a player whose wins byte `+0x4D` equals state +4 bits 28-31 (0x80087A54..0x80087A98);
   if there is one, or the tournament-over flag 0x800884B9 is already set, the exit
   `TN_800855F8` (0x800855F8) runs. Otherwise the panel scrolls (0x800884BC = 462, 0x800884BE = 44) and
   0x800884B9 is set so that the next press leaves.
6. **Leaving** (`TN_800855F8` 0x800855F8..0x80085720): sets state +0xC bit 0; recomputes the winner flag
   from the wins bytes (0x800855F8..0x80085680); winner found -> overlay **1 FRONTEND**
   (0x800856A8: `E_800478A4(1, ...)`), i.e. the tournament ends at the main menu; no winner ->
   `RaceSetup` and overlay **3 PRERACE** for the next race (0x800856E4..0x80085704).
   (The `a0 = 6` TRACKSEL branch at 0x800856C0 cannot be taken: the register is 0 there (?).)
7. **Counting a win** (RESULTS, `0x800C4554..0x800C4660`): in every mode except VS TEAMS and the
   bonus round, a player whose flag in the table 0x800C52B8 is set gets `+0x4D += 1` (0x800C45C0..0x800C45CC).
   The flags are set in `ResultsDecide` for the players whose rank byte `+0x4B` is **0** (0x800C4224..0x800C4258),
   so the **winner of a race (a tie gives both a win)**. VS TEAMS: `0x800C38C4..0x800C38E0` gives +1 to
   every member of the winning team (the team id is `+0x2C`). This corrects `results-prerace.md` 3.1.6, which
   says every participant is counted: only rank 0 is.
8. **Screens**: TOURNSEL draws "%s TOURNAMENT PROGRESS" (text 58, the name = texts 196-199 for lists
   0-3 (?)), "TRACK %d OF %d" (text 59) from the counter and the list length, a WINS column (text 57)
   from `+0x4D`, and buttons CONFIRM (233), QUIT (150) and CHANGE CHARACTER (156)
   (`TN_80085A70` 0x80085A70, `TN_80085DA4` 0x80085DA4; text ids at 0x80085AB8, 0x80085B28, 0x80085B54).

## 3. How a race is set up (`RaceSetup` EXE 0x8002F180)

Called before every race (TRACKSEL exit, TOURNSEL exit, ...). It fixes the numbers of racers (state
+4 bits 9-12), of AI racers (bits 17-20) and of laps (bits 21-24) and then calls
`AiLevelFromCircuit` (0x8002F634), `AvailableCharacterMask` (0x8002F63C) and `RacersAssignCharacters`
(0x8002F644):

| Mode | Racers / AI / laps set by `RaceSetup` | Proof |
|---|---|---|
| 2 CHALLENGE, one human | 5 racers, `5 - humans` = **4 AI**, **3 laps** | 0x8002F5A0..0x8002F5FC, 0x8002F60C |
| 2 CHALLENGE, 2+ humans | racers = humans, no AI, laps field 15 (no lap count) | 0x8002F5A4..0x8002F5C8 |
| 4 bonus | **1 racer**, no AI, laps field 15 (the round is not lap based) | 0x8002F4F4..0x8002F50C |
| 3 TIME-TRIAL | racers = humans, no AI (the lap count was not traced) | 0x8002F2A0..0x8002F338 |
| demo (state +8 bit 22) | a random / listed demo circuit, 4 AI | 0x8002F1AC..0x8002F250 (the circuit list index byte is 0x80067F85, the list is at 0x80065A08; not decoded in detail (?)) |

(VS and VS TEAMS, 0x8002F340 and 0x8002F480, were not read: the VS laps and racers come from the
options `LAPS IN VS. MODE` / `MINIMUM RACERS IN VS. MODE`, `frontend.md`.)

## 4. Pass or fail: what "qualifying" means

`PlayerFailedObjective` (EXE 0x800432F0; for the one-player run) returns failed = 1 when:

| Mode | Fails when | Proof |
|---|---|---|
| 0 VS | player 0's rank byte `+0x4B` != 0 | 0x80043378..0x80043388 |
| 1 VS TEAMS, 4 bonus | never | 0x8004332C, 0x8004333C |
| **2 CHALLENGE** | rank > 1 (so **1st or 2nd passes**); on circuits **28-31** (the top row) rank > 0 (**only 1st passes**) | 0x80043344..0x80043374 |
| **3 TIME-TRIAL** | player 0's best lap `+0x44` is **not below the target `state +0x20`** | 0x80043390..0x800433A8 |
| any | state +8 bit 30 forces failure | 0x800433AC..0x800433C4 |

The target `state +0x20` is written by `GhostInit` (GAME.BIN 0x800B7F08) from the ghost's time (so a
TIME-TRIAL challenge is "beat the ghost / the stored record"); the race itself reports the same test as
events: `RacerFinish` (`race-states.md` section 3) sends event **43** (first place, or a lap below the
record / target) or **44**, which show the texts "A NEW RECORD!" / "WELL DONE!" / "TARGET" / "TOO SLOW!" /
"RECORD" / "BEST LAP" (`race-states.md` states 51 and 52). The record table behind "RECORD" is `state +0x1A8 + 8 *
circuit`; `RaceSetup`-time copies go to `state +0x1C` (`TrackselExit` 0x8008C6AC..0x8008C6D4). So there are two
separate checks: the live one (events 43 / 44, which only choose the banner) and the progress check
`PlayerFailedObjective` (which decides what is saved); they agree for 1st place but CHALLENGE saves a
pass for 2nd place while event 43 is sent only to 1st.

## 5. What happens after a one-player pass (RESULTS)

All in `ResultsDecide` 0x800C3FF8 (`results-prerace.md` 3.1); the parts that concern the ladder:

1. **Grid flag**: not failed -> halfword `state +0x2F0 + 2 * circuit` gets bit 2; failed -> bit 3 (0x800C4390,
   0x800C4460..0x800C449C). `ChallengeGridBuild` (TRACKSEL 0x8008CDB8) then re-derives bits 0-1 from the
   saved progress, so the **row rule** applies: a circuit is open when the 4 circuits of the row below are won
   (`tracksel.md` section 2).
2. **Save**: unless `FeatureOn(1)`, `ProgressSet` (EXE 0x80042520) records the win for (circuit, mode, profile)
   after a `ProgressGet` test that only raises the value (0x800C43C0..0x800C4408); state +8 bit 20 and the
   profile dirty byte are set (0x800C4410..0x800C4444). The value is 1 for a pass; 2 appears in the
   progress checks of `save-data.md`.
3. **Race counter for the bonus round**: a one-player pass on a circuit below 28, or on 32 (MICE N EASY),
   adds 1 to the halfword `state +0x14` (0x800C4608..0x800C4634). The top row (28-31) and 33-36 do not count.
4. **Bonus round**: when the counter reaches **3**, `BonusRoundCheck` (RESULTS 0x800C4930) resets it, keeps the
   mode in state +0xC bits 21-23, sets mode 4 and picks the circuit `37 + rand() % 4`
   (0x800C4978..0x800C49F4); `ResultsLeave` starts it at once through PRERACE (`results-prerace.md` 3.5). The bonus
   round itself is race state 11 (`race-states.md`): tokens (kinds 4 and 6) against a 60 / 50 / 40 s limit; on the
   way back (RESULTS 0x800C1CE4..0x800C1D28) `state +0x16` goes up by one when every token was picked up.
5. **Unlocks**: the new unlocks are derived from the saved progress (`save-data.md`: `ProgressNewUnlocks` 0x8004219C
   compares the progress before and after into state +0x34C; TRACKSEL announces them with `0x8008D2C0`,
   `tracksel.md` section 7; characters in CHARSEL, `charsel.md`). The human level written to the player
   record (`E_80041FF4`) caps the charge attacks (`ai.md` section 5).
6. **Lives**: `state +0x16` is initialised by `CharselInit` (CHARSEL 0x80088820), shown by `ResultsLivesPanel`
   (0x800C4FFC) and by TRACKSEL; nothing was found that decrements it (open).

## 6. The circuit remap table (EXE 0x80067FB8)

Read by `CircuitCurrent` (0x8002FCA0..0x8002FCFC) only when state +0xC bit 1 is set and the circuit is
below 41 and the mode below 4: the circuit number is replaced by `table[circuit]`. It is the identity in
the disc image (`content-tables.md`), so **the order of the ladder is the order of the grid** (circuit =
4 * (7 - row) + column) and the order of a tournament is its list. To change the order of the
CHALLENGE circuits without touching TRACKSEL, edit this table (bit 1 of state +0xC is set by TRACKSEL's init
at 0x8008E094, `tracksel.md` section 5); the unlock rule (rows) still follows the grid positions, not the
remapped circuits.

## 7. Open questions

1. The values of the "number of wins" rows (N = value + 2): the row table was not decoded.
2. Where `state +0x16` (lives) is decremented and what ends a CHALLENGE run ("GAME OVER", text 213 is drawn
   by TRACKSEL scene 0x8009080C, `TS_80087E9C` 0x800882A8..0x80088340, condition not read).
3. The circuit list of the attract mode (0x80065A08 + index byte 0x80067F85) and RaceSetup's VS / VS TEAMS branches.
4. Text 158 "CONGRATULATIONS 1UP!", 160 "%d WINS IN A ROW" and 161 / 162 (bonus track texts): their callers
   were not found (some are drawn through a base register, not an immediate); the "wins in a row" counter was
   not located.
5. `state +0x20` (TT target) is set by `GhostInit`; how the ghost / record reaches `GhostInit` per circuit.
6. Whether the pass test of CHALLENGE (rank <= 1) also feeds the unlock of the next row on the live grid
   when a second-place finish is recorded as won (the grid flag bit 2 is set on a pass of either place).

## Batch 58 (every TOURNSEL function start read; "(?)" = inferred)

TOURNSEL (`0x800853F8..0x80088490`, data from `0x80088498`, `0x80099F80`, `0x80099F84`) is smaller than TRACKSEL but has the same parts: two MenuScreens,
a bottom button bar, a framed title, a decoded picture and a copy of the Sony MDEC driver.

### 58.1 Correction: `TournselInit` was the wrong function

`0x80085DA4` (formerly `TournselInit`) is a **title banner draw** (DrawText of a string plus 3 frame sprites). The real init is **`0x800870A0`**; the
addresses `0x80087268..0x80087374` quoted in section 2 point 4 lie inside it (it spans `0x800870A0..0x80087378`):

1. `MenuScreenCreate(43)` progress screen (two choice items, confirm `TournselContinue` `0x80087A30`, +0x3C callback `0x80086CC8`) and
   `MenuScreenCreate(55)` SELECT NUMBER OF WINS screen (one item, draw `TournselWinsRow` `0x80086138`, confirm `TournselStart` `0x8008787C`, +0x3C callback `0x80087954`) (`0x800870A0..0x80087260`).
2. The current screen `0x800884B4` is the wins screen when state +0x12 bit 1 is clear and the track counter (state +8 low nibble) is 0, otherwise the progress screen (`0x8008726C..0x800872A8`).
3. The counter / circuit tail described in section 2 point 4 (`0x800872AC..0x80087360`).

### 58.2 Per-frame flow (`TournselUpdate` `0x8008737C`, `TournselDraw` `0x80086CD0`, `TournselDrawEntry` `0x80087570`)

- Update: first tick `TournselInit` + fade in (`0x800873C0..0x800873D4`); when the fade is over and the panel offset `0x800884BC` is 0, any human whose pad shows Triangle
  (`E_8002E0A4 & 0x1000`, `0x80087444..0x80087454`) calls `TournselExit` only while both flags `0x800884BA` (set by the pips draw when a player has the wins needed) and `0x800884B9` (tournament over, set by `TournselContinue`) are 0 (`0x8008745C..0x80087488`); otherwise `MenuInput` on the current screen
  (`0x800874B0..0x800874E0`). The panel slides in by 2 px per frame to `x = 0` and out by 2 while the fade runs (`0x800874E8..0x80087550`).
- Draw entry `0x80087570`: `MenuBackdropDraw`, `MenuDraw(current screen)`; when `0x800884B8` (set by `OverlayAdvance`, `0x800873F0..0x80087408`) is set it destroys both screens and frees the MNG (`0x8003C804`).
- Draw (`0x80086CC8` is its 2-instruction prologue, reads `0x800884B9`): if `0x800884B9` is set -> `TournselWinnerDraw`; otherwise a per-player loop `TournselPlayerRowsDraw` (rows only for racers with a profile, and not drawn
  for 7 or more racers, `0x80086AFC..0x80086B04`), the title `%s TOURNAMENT PROGRESS` (58, `TournselTitleBannerDraw`), and for the progress screen: the picture of the current circuit
  (decoded when the circuit changes, `0x80086E60..0x80086EB4`), `TRACK %d OF %d` (`%d/%d` at `0x8008539C` is the counter / list length text), the circuit name (`E_8002FD28`) and the button bar.

### 58.3 Screens and what is drawn

| Screen | Content | Proof |
|---|---|---|
| SELECT NUMBER OF WINS (text 55) | the row shows `FIRST TO %d WINS` (56) with left / right arrows (`E_8002E7E0` input in the row draw, `0x80051F04` arrows) | `TournselWinsRow` `0x80086218..0x80086270` |
| TOURNAMENTS progress (text 43, "%s TOURNAMENT PROGRESS" title text 58) | one row per player with a profile: name, then a WINS column drawn as `+0x4D` pips (`TournselWinsPipsDraw` `0x800868E8`: pip width table `0x80088610` indexed by wins needed, sprite 60); the circuit list marker; the hint bar | `0x80086A98`, `0x800868E8..0x80086A34` |
| WINNER view | when a human's `+0x4D` equals the wins needed (`0x800884B9` / `0x800884BA`): WINNER! (121) drawn 5 times at offsets (shadow / outline), sprites 154 and 55, NAME (176) and the profile name, then the button bar | `TournselWinnerDraw` `0x800864A0..0x800868B0` |

Bottom bar (`TournselButtonBarDraw` `0x80085BF4`): CONFIRM (233) always; the second button toggles between QUIT (150) and CHANGE CHARACTER (156) every 3000 ms (`ClockNow`
vs `0x80088500`), with colours fading by 15 per frame (`0x80085CE4..0x80085D48`). `TournselButtonDraw` (`0x80085A70`) draws one button (id 0 CONFIRM, id 1 QUIT + CHANGE CHARACTER)
and its 3-sprite background (`0x80085728`, `0x800858CC`). The "wins-count screen" asked for is therefore the pips column of the progress screen plus the SELECT NUMBER OF WINS row; the row values are
still the row item arguments (`0x80087250`, a3 = 0) and N = value + 2 as in section 2.

### 58.4 MDEC picture and driver

`TournselPictureDecode` (`0x800854A8`) = the TRACKSEL decoder: allocates 3 buffers, VLC-decodes the circuit's picture from the list set by `TournselPictureListSet` (`0x800875E4`, 41 pictures),
decodes in 16-column strips (`TournselPictureStripDone` `0x800853F8` uploads each strip with `0x8004DE84`) and frees. `TournselMdecDecodeStep` (`0x8008760C`) runs the table build, MDEC reset and the two DMAs.
`0x80087B58..0x80088488` is the libpress copy; exact names only where its three strings are printed (`MdecReset`, `MdecInSync`, `MdecOutSync`, `MdecTimeoutReset`, `MdecDmaStartIn / Out`, strings `0x800853A8..0x800853E4`).

### 58.5 Other results

- The four `TournselStyleSound*` (`0x800876CC`, `0x80087738`, `0x800877A4`, `0x80087810`) are the menu style sound callbacks (ids 2, 2, 1, 3).
- Nothing in TOURNSEL names the five lists; the list name text comes from `TournselTitleBannerDraw`'s caller (the `%s` of text 58 is built before the call, source not traced) (?).
- The 7-racer limit in the progress rows (`slti 7`) means 7 or more racers show the winner view only (?).

### 58.6 Open questions

1. The `%s` source of the progress title (list name vs mode name).
2. The values of the wins rows (item argument 0 only at creation; N = row value + 2 requires the row to hold 0..n, not read).
3. Which condition sets `0x800884B8` besides `OverlayAdvance` and the winner flag meaning of `0x800884BA` vs `0x800884B9`.
4. `0x80087B58` / `0x80088108` details (tables of the MDEC driver).

## Batch 72 (proofs for the batch 58 guesses; "(?)" = still inferred)

Same method as `tracksel.md` Batch 72 (registrations, text ids, sprite numbers = byte offset / 28 in the sheet whose pointer is the MngUnpack record `0x800884CC` +0x10, relocation-aware comparison with TRACKSEL and INTRO code).

### 72.1 Answers to the batch 58 open questions

1. **`%s` of the progress title**: nothing fills it. `TournselDraw` (entry `0x80086CC8`) calls `TextGet(58)` and passes the **unformatted** string straight to `TournselTitleBannerDraw` (`0x80086DA4..0x80086DB0`: no `sprintf`
   between the two calls); the banner width comes from `0x800540D0` of the same pointer and the text is drawn by `DrawText` (`0x80085E24`). The disassembly of `DrawText` (`0x80053780`) has no compare with 0x25 ('%'), so the title is
   drawn with the raw `%s` (?: only if no other layer expands it). The list names (texts 196-199) are never passed to it; the earlier statements that the name comes from them were guesses.
2. **Values of the wins rows**: the SELECT NUMBER OF WINS item is `MenuAddChoice(screen, 0, 0, count 7, default 1, 0)` (`0x80087230..0x80087238`, count in a3 = 7, default on the stack = 1). The value runs **0..6**, so
   N = value + 2 = **2 to 8 wins**, default value 1 = **3 wins**. `TournselWinsRow` (`0x80086138`) stores `value + 2` into state +4 bits 28-31 and draws FIRST TO %d WINS (56).
3. **`0x800884B8`**: exactly one writer, `0x8008740C` (the `OverlayAdvance` path of `TournselUpdate`), and one reader, `0x80087598` (draw entry: destroy both screens, free the MNG). Nothing else sets it. For the neighbours:
   `0x800884B9` (tournament over) is set by `TournselContinue` (`0x80087B3C`) and cleared at `0x800856BC`; `0x800884BA` (a player has the wins needed) is set by `TournselWinsPipsDraw` (`0x80086A6C`) and read by the Triangle test
   (`0x8008745C`), by `TournselPlayerRowsDraw` (row y shift) and by the button bar (`0x80085C5C`).
4. **`0x80087B58` / `0x80088108`**: `0x80087B58` builds the 0x8800-halfword VLC lookup table into the buffer a0 from the packed table `0x80088630` (run-length expansion, then a running xor over halfwords 4 to 0x87FF) and
   `0x80088108` is the resumable table-driven VLC decoder (98 percent identical to TRACKSEL `0x8008FCF8`; its out-of-space exit `0x80088420` is a body half). `TournselMdecDecodeStep` calls them in the order table build, DecDCTvlcSize(0)
   (`0x80088468`), decode, DMA in, DMA out.

### 72.2 What was proved (all now `understood`)

- `TournselPictureStripDone` (`0x800853F8`) / `TournselPictureDecode` (`0x800854A8`) / `TournselMdecDecodeStep` (`0x8008760C`): the TRACKSEL decoder (94 to 95 percent identical after relocation): strip callback installed at `0x800854E4`,
  decode step run on a private stack through `0x80062C94` (`0x80085544`), the bitstream size is the first halfword of the picture (`0x80088458`, call `0x80085518`).
- `TournselPictureListSet` (`0x800875E4`) is an MNG chunk handler (type 1 of the table `0x800884C4`, record `0x800884CC`, `MngUnpack` at `0x800870C4`), called once at overlay start; not reachable through a normal call.
- The four `TournselStyleSound*` are the style words of the table `0x8008849C` passed to `MenuSetStyle` at `0x8008710C` and `0x800871CC` (cursor, value, link, back; ids 2, 2, 1, 3), the same roles as `MenuSfx*` in FRONTEND.
- `TournselButtonFrameDraw` / `...2` (`0x80085728`, `0x800858CC`) are the pad-class icon draws (confirm / quit), as in TRACKSEL (`tracksel.md` 72.3): renamed `TournselConfirmIconsDraw` / `TournselQuitIconsDraw`.
- `TournselPanelFrameDraw` (`0x80085EFC`): 4 corner sprites, 4 stretched edge strips and a filled interior; called by `TournselWinnerDraw` and `TournselWinsScreenDraw`.
- `TournselPlayerRowsDraw` (`0x80086A98`): per player with a profile, two columns of 4 rows (x 79 / 269, y 113 + 33 * (player / 2), moved up by 64 when 7 or more racers are playing or the winner flag `0x800884BA` is set), a 178 x 30 outline,
  the rank icon of the last race (sprite 158 + rank byte +0x4B) once the race number argument (1 + the sum of the wins bytes `+0x4D`, `0x80086D14..0x80086D3C`) is 2 or more, the character portrait (sprite `9 * character + [+0x34]`),
  the name plate (sprite 142 + character) and the wins pips. This corrects "for 7 racers or fewer": the rows are drawn for any number of racers.
- The progress screen also draws the race number from the same sum with one sprite per character (sprite 109 + the character code, `0x80086F28..0x80086F68`) and the line `%d/%d` (`0x80086FB0`) of the counter and list length.
- MDEC driver functions (`0x80087C48` DecDCTReset, `0x80087C7C` DecDCTin, `0x80087CF8` DecDCTout, `0x80087D18` DecDCToutCallback, `0x80088070` status read, `0x80088458`, `0x80088468` DecDCTvlcSize): same code as the INTRO / TRACKSEL copies.
  Fragments `0x80088420` (decoder out-of-space exit) and `0x80088488` (tail of DecDCTvlcSize) are body halves; `0x80086CD0` (`TournselDraw`) is the body half of `TournselProgressDrawEntry` `0x80086CC8`, not a function start.

### 72.3 Still open

- Whether the raw `%s` is really shown on screen (needs a run; the code path shows no substitution).
- Which sprites the rank icons and name plates are (no image was rendered), and the exact meaning of the 64-pixel row shift for 7 or more racers (?: a second page of rows).
