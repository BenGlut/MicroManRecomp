# Circuit select (TRACKSEL.BIN) (read in batch 41)

TRACKSEL = overlay table index 6 (`game-structure.md`): update `0x8008E248`, draw `0x8008E90C`, code
`0x80084CD0..0x800900xx`. "(?)" = one reading, not confirmed. Game state block = EXE `0x80065A0C`
(`content-tables.md`); circuit flags and unlock rules: `game-modes.md`, `save-data.md`. Only the
selection logic was read; the 3D preview, text and animation helpers (`0x8008BCA0..0x80090058`,
`0x8008F55C..0x8008FCF8`) were not.

## 1. What the screen is

One grid for every mode (no pages found): **8 rows x 4 columns, circuit = 4 * (7 - row) + column**
(`0x800885B0..0x800885E8`: `a3 = 0x800907CC + 4 * (7 - rowcounter)`), so the bottom row is 0-3 and
the top row 28-31; `0x8008C780` places the cursor with the inverse (`(31 - c) >> 2`, `c & 3`,
`0x8008C878..0x8008C8B4`). Extra cells: circuit **32** MICE N EASY (callback `0x800885FC`, drawn at
x 403, y 175, `0x80088600..0x80088634`), **33-36** at the row ends (`GridSideCircuitDraw`
`0x8008783C`: 36 and 34 on the left of rows 2 and 1 (?), 35 and 33 on the right, `0x8008789C..0x800878F8`),
and a tournament cell block (section 5).
The cell under the cursor writes the state circuit: the cell drawer `0x8008708C` stores
`state +4 = (state +4 & ~0x3F) | circuit` (`0x800877F4..0x80087808`) when the scene is current and
the cell is highlighted (`0x8008770C`, `0x80087714`). So **state word bits 0-5 follow the cursor**;
confirm only reads them.

## 2. Open / locked: the flag halfwords (state +0x2F0 + 2 * circuit, 37 entries)

Rebuilt by `ChallengeGridBuild` `0x8008CDB8` (called at init `0x8008E184` and after a win
`0x8008E4A4`). Bits (`game-modes.md`): 0 open, 1 won before, 2 flag used by the row rule (?), 3 won
in this run. The cell drawer shows a locked cell when bit 0 is clear (`0x80087654..0x80087658`),
and tells the cursor engine the cell is not selectable through the event byte +12 (0 = locked,
255 = open, `0x80087690`, `0x800876F4`) (?).

Algorithm (all addresses in TRACKSEL):

1. clear bits 0-1 and 3 of all 37 flags (`0x8008CDF0..0x8008CE0C`, masks -2 and -244).
2. `OnePlayerRules` (`0x8008CE24`) **false** (2+ humans, or Time-Trial without state +8 bit 21):
   for each of the 8 profiles and each circuit: if the profile has the circuit won in mode 0, 2 or 3
   (`0x80042B0C`, `0x8008CF48..0x8008CF80`) the flag gets `|= 3` (`0x8008CF90`). Nothing else opens: in
   this case **only circuits already won by someone are offered**.
3. `OnePlayerRules` **true**: only profile 0 counts (`0x8008CE90`): its won circuits get bit 1 (`0x8008CEC4`)
   and, when bit 2 is set, the 4 circuits of the next row get bit 0 (`0x8008CED0..0x8008CF44`);
   MICE N EASY (32): if won in the current mode (`0x8008CFE0..0x8008CFF0`) flags 0-3 get bit 0
   (`0x8008CFF8..0x8008D038`); the row-closing pass (`0x8008D03C..0x8008D0A0`) clears bit 0 of rows above
   the first open one; a row of 4 opens when its 4 predecessors are won, only for rows whose first
   circuit is < 13 (`0x8008D100..0x8008D1A8`, `slti v0,a1,13` at `0x8008D154`) (?). The game starts with
   circuit 32 (MICE N EASY) open and everything else closed.
4. **FeatureOn(1)** (`jal 0x8002FB10` with a0 = 1 at `0x8008D260`, branch `0x8008D26C`): every one of
   the 37 flags gets `|= 5` (`0x8008D27C..0x8008D290`) = **all circuits open** (the cheat feature,
   `save-data.md`).
5. 33-36: drawn only when `CircuitOpen(n)` (`0x80087914`); then bit 0 is set (`0x80087950`) if
   `OnePlayerRules` is false, cleared (`0x80087968`) if true (`0x80087928..0x80087934`).

`CircuitOpen(n)` EXE `0x800430E0` (n = 33..36): true when `FeatureOn(1)` (`0x80043114`,
branch `0x80043120`) or any of the 8 profiles has the 4 circuits `8*(n-33) .. +3` won in mode 0, or
2, or 3 (`0x80043150..0x800432A8`; groups 0-3, 8-11, 16-19, 24-27).

## 3. "All circuits open" patches

| Patch | Effect |
|---|---|
| TRACKSEL `0x8008D26C`: `0x1040000A` (`beq v0,zero,0x8008D298`) -> `0x00000000` | the FeatureOn(1) block always runs: all 37 flags open (the grid for every mode and player count) |
| EXE `0x80043120`: `0x10400003` (`beq v0,zero,0x80043130`) -> `0x00000000` | `CircuitOpen` always true: the 4 bonus-grid circuits 33-36 are drawn and counted as unlocked |
| TRACKSEL `0x80087934`: `0x14400007` (`bne v0,zero,0x80087954`) -> `0x00000000` | 33-36 stay selectable with one human (bit 0 always set) |
| or set bit 1 of both feature words RAM `0x80065DA0` / `0x80065DA4` | same as the first row, no code change |

These bytes were read from the disc image words, not tested in game. The 4 bonus circuits (37-40)
are not in the grid (they are entered by RESULTS, `game-modes.md`).

## 4. Leaving the screen (confirm, back, errors)

Exit function `0x8008C538(code, value)` (`value` -> state +0x12): clears nothing but sets state +0xC
bits 9-20 to 1s (`0x8008C544..0x8008C59C`), plays sound 5/4, fades (`E_80033FF0`), then
`E_800478A4(overlay, 1, ...)` with the overlay table index (`0x800689B8` rows: 0 INTRO, 1 FRONTEND,
2 GAME, 3 PRERACE, 4 RESULTS, 5 CHARSEL, 6 TRACKSEL, 7 TOURNSEL, 8 SCRIPT, 9 MEMOIRS):

| code | what | proof |
|---|---|---|
| 0 | circuit bits cleared (`and -64`), next **FRONTEND** (1) | `0x8008C5E4..0x8008C610`, `0x8008C614` |
| 2 | back to **CHARSEL** (5) | `0x8008C618..0x8008C63C` |
| 3 | tournament: clears +0x4D of players if state +8 bits 0-3 are 0, `state +0x1C = best time record [+0x1A8 + 8 * CircuitCurrent]` (`0x8002FCA0`), `E_8002F180` RaceSetup, next **TOURNSEL** (7) | `0x8008C648..0x8008C6F8` |
| other (1, -1) | same record copy, `RaceSetup`, next **PRERACE** (3), which loads the race | `0x8008C6FC..0x8008C754` |

- **Confirm on a circuit:** `0x8008C8D0` (cell callback): state +8 |= 0xF, `PlayerLevelsSet`
  (`0x80041FF4`) for one human, and when the state circuit < 41 -> `0x8008C538(1, 0)` = the race
  (`0x8008C924..0x8008C934`, `0x8008C9D8`). The race circuit is the state bits 0-5 as set by the
  cursor; the overlay does nothing else to it (PRERACE / `CircuitLoad` read them).
- **Back / errors:** `0x8008CD7C..0x8008CD94`. A pad whose status word `E_8002E720` equals 2
  (`0x8008E7A0..0x8008E7AC`) is removed with `PlayerBack` (`0x800414D8`), humans and racers
  (state bits 13-16 and 9-12) are decremented (`0x8008E7C0..0x8008E808`); with 1 human left the panels
  are rebuilt (`0x8008C300`), with 0 the exit is code 0 (`0x8008E880`). VS TEAMS with invalid teams
  (`E_80041AE8` false) exits with code 0 (`0x8008E8B0..0x8008E8E0`).
- Fresh entry (state +0x12 bit 1 clear) forces circuit 32 (`0x8008E0E0..0x8008E0F0`, `ori v0,v0,0x20`).

## 5. Tournament lists (circuit >= 41)

A cell block of callback `0x80087BB8` sets state circuit = **41** (`0x80087CE8`: `ori v1,v1,0x29`)
and state bits 25-27 = tournament number (`0x80087CF0..0x80087D08`, from a draw counter). On confirm
(`0x8008C8D0`, circuit >= 41, cell byte != 10) the 14-byte row `0x80090810 + 14 * number` is copied
byte by byte to state +0x33A (`0x8008C964..0x8008C998`, terminator -1), the count goes to state +8
bits 4-7 (`0x8008C9C8..0x8008C9D4`) and the exit is code 3 (TOURNSEL). Table in the overlay data:

| # | circuits (0xFF ends) |
|---|---|
| 0 | 32, 0, 3, 11, 2, 1, 20 |
| 1 | 7, 2, 18, 16, 4, 29 |
| 2 | 6, 10, 9, 8, 21, 15, 12 |
| 3 | 1, 0, 19, 23, 17 |
| 4 | filled at run time: 6 distinct random values 0-15 (`0x8004A09C % 16`, `0x80087D60..0x80087DCC`) written to `0x80090848..`, ended with -1 at `0x8009084E` |

Texts 196-199 (SHORT AND EASY, FAST AND FURIOUS, OBSTACLE COURSES, WET AND WILD) are probably the
names of 0-3 (?). Their order of play inside TOURNSEL is not read. The **remap table EXE `0x80067FB8`**
(`content-tables.md`) is read by `CircuitCurrent` EXE `0x8002FCA0` and `CircuitFileName` `0x8002FDD0`
only when state +0xC bit 1 is set (set by TRACKSEL init, `0x8008E094`); its 37 words are the identity
0..36 (the last three entries are pointers), so it changes nothing today; editing it would
reorder which record/file a circuit uses.

## 6. CHANGE CHARACTER panel (TRACKSEL `0x80088E84`, text 156)

Shown per player on the screen (`+0x51` = 1 for the first player of each pad whose +0x3C is 0,
`0x8008C37C..0x8008C3B0`); the current panel player is `0x800907D4`.
- Left (pad word bit 0x80) / right (0x20) change record +0x24 by -1 / +1 with wrap 0..11
  (`0x8008911C..0x80089224`), repeating until `CharacterOpen` (`0x80089238`) and `0x80088CF0` are
  both true, then `PlayerLevelsSet` (`0x8008926C`). Cross (0x4000): sound 5, `+0x28 = +0x24` and
  `+0x51 = 1` (`0x80089060..0x80089094`).
- `0x80088CF0(p)` is false when the candidate makes **6 or more distinct characters** among the humans
  (`0x80088DB0`, the same cap of 5 as CHARSEL `charsel.md` section 5) or, in VS TEAMS, when a team-mate
  has the same character (`0x80088E2C..0x80088E50`).
- Lock decision is the same `CharacterOpen` as in CHARSEL (patch in `charsel.md` section 1).

## 7. Other findings

- `0x8008D2C0` shows the "new unlock" announcements: it walks the mask list at `0x8009088C`
  (`0x8008D2F0..0x8008D328`) against state +0x34C (`save-data.md`) and clears the shown bit on
  Cross (`0x8008E5B4..0x8008E5C4`); with the scene `0x80090808` current (`0x8008E52C`).
- Scenes (handles `0x800907E0..0x8009080C`, current = `0x800907FC`): `0x80090800` = grid with the
  per-player panels, `0x80090804` = first screen after a race / entry: Cross applies `ProgressSet`
  for the circuit stored in state +0xC bits 9-14 (`0x8008E47C..0x8008E4A8`, `E_80042520`), then rebuilds
  the grid (`0x8008E4A4`) (?), `0x80090808` = unlock announcement, `0x8009080C` = another prompt (?).
  Not fully read.

## Open questions

- Which screen (scene) each mode shows first (the fresh-entry switch at `0x8008E1B0..0x8008E1F8`
  uses mode 3 and state +8 bit 21).
- Bit 2 of the circuit flags and the exact row rule above circuit 13.
- Cell event byte +12 and how the cursor engine uses it; left/right/up/down wrap of the grid.
- Meaning of the tournament numbers vs the texts 194-199 and of the draw counter at `0x80090088`.

## Batch 58 (every TRACKSEL function start read; "(?)" = inferred)

Earlier sections call the handles at `0x800907E0..0x8009080C` "scenes". They are **MenuScreen objects**
(`MenuScreenCreate`, `intro-script.md` section 7); `0x800907FC` is the current screen passed to `MenuInput` /
`MenuDraw`. Data blobs (not functions): `0x8008D744` (2-insn tail), `0x8009008C` (18533 words of data),
`0x800A2220`, `0x800A2224`.

### 58.1 The 11 screens (built by `TrackselBuildScreens` `0x8008D8F4`)

| Handle | Screen | Items (id : draw / confirm) | Proof |
|---|---|---|---|
| `0x800907E0..EC` | grid columns 0-3, vertical, no wrap | 8 cells `TrackselGridCellDraw` / `TrackselConfirmCircuit`, a 9th item = circuit 32 `TrackselMiceEasyCellDraw`, a 10th (only with 2+ humans and not VS TEAMS) `TrackselTournamentEntryDraw` / `TrackselOpenTournamentScreen` | `0x8008D9D4..0x8008DAA0` |
| `0x800907F0`, `0x800907F4` | left / right side-circuit screens (36, 34 left; 35, 33 right) | 8 items each, draw `GridSideCircuitDraw` | `0x8008DB1C..0x8008DC54`, `0x800878A0..0x800878F8` |
| `0x800907F8` | tournament list screen | ids 2-5 = lists 0-3 (texts 196-199), id 6 = RANDOM (text 42, list 4), id 10 = BACK (text 0); draw `TrackselTournamentCell`, confirm `TrackselConfirmCircuit` | `0x8008DD04..0x8008DDE8` |
| `0x80090800` | per-player panel | ids 7 CONTINUE (149), 8 CHANGE CHARACTER (156), 9 QUIT (150); draw `TrackselPanelItemDraw`, confirm `TrackselPanelConfirm` | `0x8008DE7C..0x8008DEE4` |
| `0x80090804` | post-race screen | one item, screen callback `TrackselResultScreenDraw` | `0x8008DF7C..` |
| `0x80090808` | unlock announcement | no items, drawn by `TrackselUnlockAnnounceDraw` | `0x8008EAA0` |
| `0x8009080C` | GAME OVER | no items, drawn by `TrackselGameOverDraw` | `0x80088268` |

Menu style `0x800907AC` = 4 sound callbacks (`TrackselStyleSound0..3`, sound ids 6, 6, 5, 3, gated by state +0x3A9);
the next words (`0x8003C8FC`, `0x8008BCA0`, `0x8008BCE8`) are the picture / model list setters (see 58.5).

### 58.2 State machine in `TrackselUpdate` (`0x8008E248`)

Gate: `TrackselPanelsSettled` (`0x8008C1A0`) must return 1 (fade over and every slide record at rest). Then one
branch per current screen (`0x8008E2C8`, `0x8008E3FC`, `0x8008E52C`, `0x8008E680`, default `0x8008E710`):

| Current screen | Behaviour | Proof |
|---|---|---|
| panel screen `0x80090800` (first branch) | `MenuInput(screen, player, pad pressed, pad held)` for every human whose +0x51 flag is set, with a sub-state halfword per player at `0x80090858` | `0x8008E2D4..0x8008E3F4` |
| post-race `0x80090804` | Cross: sound 5, `ProgressSet(circuit from state +0xC bits 9-14, profile)` if the circuit is not -1, `ChallengeGridBuild`, cursor to the circuit, `TrackselUnlockAnnounce`; **if lives (state +0x16) == 0 and one-player rules: silence voices, `XaPlay(\MANIACS\ENDMUSIC.XA;1, channel 1)` and the current screen becomes GAME OVER** | `0x8008E40C..0x8008E524` |
| unlock `0x80090808` | Cross: sound 5, XaStop, clears the shown bit of state +0x34C; bits left -> slide records reset to (462, 44) and announce again, else volume back and the grid cursor restored | `0x8008E53C..0x8008E678` |
| GAME OVER `0x8009080C` | Cross: sound, XaStop, `TrackselExit(0, 0)` = back to FRONTEND | `0x8008E690..0x8008E704` |
| default (grid columns, side screens, tournament list, panel screen) | `MenuInput` of the current screen for the pad of player 0 | `0x8008E710..0x8008E75C` |

Tail: pads reported as removed (`E_8002E720` == 2) are dropped with `PlayerBack` and the humans / racers fields decremented;
1 human left -> `TrackselInitPanels`, 0 -> `TrackselExit(0)`; VS TEAMS with invalid teams -> `TrackselExit(0)` (`0x8008E75C..0x8008E8E0`).
Entry (`TrackselInit` `0x8008E028`): when state +8 low nibble is not 15 the panel screen is made current
(`TrackselInitPanels`), else the grid cursor is placed at the state circuit (`0x8008E18C..0x8008E208`); a re-entry (state +0x12 bit 1) with mode 3
starts on the post-race screen (`0x8008E1B0..0x8008E1F8`).

### 58.3 Lives and GAME OVER (answers `tournament.md` open question 2)

- **Lives are decremented in `TrackselInit`** (`0x8008E0A0..0x8008E0DC`): on re-entry (state +0x12 bit 1) when `PlayerFailedObjective` returns 1
  and state +0x16 is not 0, `state +0x16 -= 1`. Nothing else in TRACKSEL writes it. (The test runs in every mode; the GAME OVER branch needs one-player rules.)
- Also in `TrackselInit` (`0x8008E064..0x8008E088`): `ProgressClear(circuit, profile, 0)` for the circuit of the last race when it is not -1.
- **Display**: `TrackselChallengeResultDraw` (`0x8008A948`) shows LIVES (text 50) at (256, 153) as `%d` of state +0x16 (counter eased through
  `0x8009077C` / `0x80090780`, `0x8008ABB4..0x8008ACDC`), ROUND %d CLEARED / FAILED (230 / 231), and for circuit 32 TRAINING ROUND CLEARED / FAILED (228 / 229);
  pass or fail comes from `PlayerFailedObjective` (`0x8008AAC0`); text 47 RETIRED is the argument 47 (not a string) of that call (?).
- **GAME OVER screen** (`0x80088230`): once per entry `TrackselPortraitGrey` (`0x8008800C`) turns the player-0 character's 16-colour palette grey
  (mean of r, g, b through a division by 3, `0x800880D4..0x8008810C`) (?), then text 213 at y 170 and 171 (shadow), sprites 135 and 35 + the
  character (state +0x24) and an OK button (212) with the button frame; Cross returns to FRONTEND.
- Where lives are refilled stays CHARSEL (`CharselInit`, `tournament.md` section 5.6).

### 58.4 Unlock announcements (`TrackselUnlockAnnounce` `0x8008D2C0` + `TrackselUnlockAnnounceDraw` `0x8008EE00`)

The draw receives the current mask (`0x800907C8`); mask list at `0x8009088C` = 1, 2, 4, 8, 0x10, 0x20, 0x40, 0x80 (bits of state +0x34C):

| Mask | Shows | Proof |
|---|---|---|
| 1, 2, 4, 8 | SECRET CHARACTER (201) with the portrait of character 8 + bit index (8..11) | `0x8008EFF4..0x8008F17C` |
| 0x10, 0x20, 0x40, 0x80 | HIDDEN TRACK (202) with the circuit name (E_8002FD28) of circuit 33 + index (33..36) and its picture | `0x8008F180..0x8008F3C4` |
| 0x200, 0x400, 0x800, 0x1000 | NOW TRY THE FOLLOWING CHEAT (244) plus text 97 + index (SECRET OPTIONS row texts 97..100) | `0x8008F3CC..0x8008F528` |
| 0x100 (256) | nothing drawn here (the ending video request, `intro-script.md` section 6) | no compare branch for 256 in `0x8008EF38..0x8008EFE4` |

Common frame: CONFIRM (233) button, PRIZE (200) header (`TrackselPrizeHeaderDraw` `0x8008F55C`), panel offset by slide record 6.
Correction to `sound.md` line 218: the `ENDMUSIC` channel-1 `XaPlay` at `0x8008E4DC..0x8008E524` is the **GAME OVER** branch (lives == 0), not the grid entry.

### 58.5 Circuit panel, preview picture and outline

- Right-hand panels are drawn by `TrackselPanelsDraw` (`0x800884DC`): completion glow, `TrackselCircuitInfoDraw` (`0x8008643C`: SELECT A TRACK (27),
  the names of the current and the previous circuit cross-fading (`0x800905E8` / `0x800905EA`), no record time; theme colours at `0x80068B04` / `0x80068B0C`),
  `TrackselRoundInfoDraw` (`0x80086990`: PREPARE FOR ROUND %d 226 / PREPARE FOR TRAINING ROUND 227 / FINAL RACE! COME 1ST TO WIN! 241 / RECORD 126) and an icon list.
- **The preview is not a 3D model with textures of the circuit**: `TrackselCircuitPictureLoad` (`0x8008BD10`) picks, for the circuit index from `E_8002FC28`, a
  model block (list at `0x80090788`) and a 41-picture list (`0x8009079C`); `TrackselPictureDecode` (`0x8008BE70`) decodes the picture with the **Sony MDEC
  library** in 16-column strips (`MDEC_rest`, `MDEC_in_sync`, `MDEC_out_sync` strings at `0x80084C80..0x80084CBC`, registers `0x1F801820/24`, DMA 0 / 1 in the pointer table `0x800917F0`)
  and uploads it to VRAM (`0x8004DE84`); `TrackselCircuitOutlineDraw` (`0x8008B2A0`) draws a rotating 3D polyline from the block's vertex shorts
  (matrix lib calls, 8-byte vertices, lines through `0x8004BB5C`, red and white-shaded segments up to a progress counter `0x80090798`) (?: that the polyline is the circuit layout).
- TOURNSEL carries a copy of the same MDEC code (`tournament.md` section 58.2).

### 58.6 Result panels and the wins count

`TrackselResultScreenDraw` (`0x8008AFAC`, callback of the post-race screen): one-player rules -> CHALLENGE panel (58.3) and `TrackselLevelUpBannerDraw`
(`0x8008A1B8`: after 2 s `ProgressSet` + `PlayerLevelsSet`; when the human level changed, text 234 "%s, SPECIAL ATTACK %d UPGRADED TO LEVEL %d" for 5 s, sounds 7 / 8) (?: trigger = level change);
other rules: `TrackselResultFrameDraw`, then every 2 s of `ClockNow` alternate `TrackselTimeDigitsDraw` (time of the record at player +0x40, drawn with digit sprites) in mode 3 and
`TrackselWinsDigitsDraw` (`0x80089DB8`: `%d` of the wins byte `+0x4D` of each human) otherwise, then 3 labelled boxes (`TrackselBoxRectSet` ids 2, 6, 1) and the player name (`0x80088740`).

### 58.7 Panel slide records and the libpress cluster

8 records of 6 bytes at `0x800A30A0` (x, velocity, target flag at +4); `TrackselPanelSlide` (`0x8008BFC0`) sets the flags by current screen
(grid: 0, 1, 4, 5; tournament: 3, 5; panel: 2, 4; post-race: 0, 2; unlock: 6; GAME OVER: 7) and moves x by +-2 per frame.
`0x8008F748..0x80090078` and `0x8008F838..0x8008FCF8` are the libpress MDEC driver (reset, DMA in / out, sync with timeout messages, VLC, IDCT table);
only the functions that print the three strings are named exactly (`MdecReset`, `MdecInSync`, `MdecOutSync`, `MdecTimeoutReset`, `MdecDmaStartIn / Out`).

### 58.8 Open questions

- What `TrackselIconListDraw` (`0x80085294`, list `0x800900EC`) and `TrackselCellBadgeZoomDraw` (`0x80086D9C`) mark.
- Exact meaning of the first-entry choice between the panel screen and the grid (state +8 nibble 15 is the single-race marker).
- Whether the vertex block is the circuit layout; who calls `TrackselModelListSet` / `TrackselPictureListSet` (reachable only through the style table words 5-6).
- Which player value 2 means in `TrackselPanelConfirm` (`0x8008CA94`, calls the bare-return `0x8008B228`).

## Batch 72 (proofs for the batch 58 guesses; "(?)" = still inferred)

Method: callers and registrations (constants built by lui / addiu in `TrackselBuildScreens`, `TrackselInit`, `TrackselPictureDecode`), text ids read in the text table, sprite
sheet entries (sheet pointer `0x80090878` = MngUnpack record +0x10, chunk -2 of `TRACKSEL.MNG`: 298 descriptors of 28 bytes, sprite number = byte offset / 28), the data blocks of
`TRACKSEL.MNG` (structure only), and byte comparison with the identical libpress code of INTRO / SCRIPT (`intro-script.md`).

### 72.1 The style table and the MNG handler table (answers: who calls `TrackselModelListSet` / `TrackselPictureListSet`)

- `0x800907AC` is the **menu style**: four sound callbacks, passed to `MenuSetStyle` (`0x8008D984`, `0x8008DE38`). They are the TRACKSEL versions of `MenuSfxMove / Value / Select / Back` (`frontend.md`
  section 2): cursor move, value or confirm, link, back; SoundPlay ids 6, 6, 5, 3 at the effects volume of state +0x3A9. All four are now `understood`.
- The words after them are **not** style words. `0x800907BC` is the **MngUnpack handler table** of the overlay: `{0x8003C8FC, TrackselOutlineListSet, TrackselPictureListSet}`; the MngUnpack record is
  `0x80090868` (byte 0 = 3 = table size, `0x80090870` = pointer to the table). `TrackselInit` calls `MngUnpack(0x80068A80, 0x80090868)` at `0x8008E104`; `MngUnpack` (`exe-sweep.md` 2.2) calls
  `handler(payload, count)` with `jalr` for each chunk of type 0, 1, 2 and the handler returns the end of the chunk. So both functions are chunk handlers, called once, at overlay start.
- `TRACKSEL.MNG` data chunks (read from the disc file, sizes only): -2 (298 sprite descriptors), 0 (3 records, handler `0x8003C8FC`), **1 (41 blocks, 38516 bytes)**, **2 (1 chunk, 78172 bytes)**, -3 (9 sound records).
  Chunk 1 = one outline block per circuit: 16-byte header {tag, 0, vertex count, 16} then 8-byte vertices (three shorts + pad); `TrackselOutlineListSet` skips `16 + 8 * n` per block exactly to the end of the chunk.
  Chunk 2 = the 41 length-prefixed MDEC pictures. The old name "ModelList" was wrong: no 3D model is stored, only outlines (renamed `TrackselOutlineListSet`).
- `TOURNSEL` has the same mechanism: table `0x800884C4 = {0x8003C8FC, TournselPictureListSet}`, record `0x800884CC` (size byte 2), `MngUnpack` at `0x800870C4`; its chunk 1 is the same 78172-byte picture list.

### 72.2 The polyline is the circuit layout (answer)

Per-circuit blocks of chunk 1 (checked on blocks 0-5): 63 to 212 vertices, the third short of every vertex is 0 (planar), consecutive vertices are almost equally spaced (about 650 / 615 / 290 units
by block) and the last vertex lies within one step of the first: a **closed planar loop with constant arc spacing, one per circuit**. `TrackselCircuitPictureLoad` selects the block with
`CircuitIndexRemap` of the selected circuit and `TrackselCircuitOutlineDraw` rotates and draws it as a ribbon of quads whose colour changes at a growing progress counter (`0x80090798`), inside
`TrackselCircuitInfoDraw`. It is the circuit layout drawn next to the MDEC picture (I did not compare the shapes with the 3D track data).

### 72.3 "Button frame" functions are pad-class icons (correction)

`TrackselButtonFrameDraw` (`0x80085918`) and `...2` (`0x80085ABC`) draw no button background. They loop over the humans (state +4 bits 13-16), classify the pad-share value of each player record +0x3C
(0 normal, 1 first of a split pad, 2 second, `charsel.md` `CharselHintIconsConfirm / Quit`) and draw one icon per class present (confirm: sprites 281, 284, 285; quit: 158 + class), stepping left from x.
`TrackselHintBarDraw` calls the first for kind 2 (CONFIRM, text 233) and the second for kind 3 (QUIT 150; CHANGE CHARACTER 156 is never drawn, because the branch at `0x80085DE8` tests the address of `OnePlayerRules`, not its answer); `TrackselBottomBarDraw` and `TrackselGameOverDraw` (OK, text 212) call the first.
Renamed `TrackselConfirmIconsDraw` / `TrackselQuitIconsDraw`; the TOURNSEL pair is the same code (94 percent identical after relocation).

### 72.4 Player value 2 in `TrackselPanelConfirm` (answer)

The value is the player record byte **+0x51**. `TrackselPanelConfirm` (item confirm of ids 7 / 8 / 9, registered at `0x8008DE90`) sets it to 2 when item 8 (CHANGE CHARACTER) is pressed (`0x8008CAF4`, together with
`+0x28 = +0x24`); `TrackselPanelItemDraw` draws the `TrackselChangeCharacter` widget for item 8 only while the value is 2 (`0x8008966C..0x80089690`) and text 164 PLEASE WAIT otherwise. So 2 = **the character
widget is active for that player**; a confirm press in that state goes to the bare-return `0x8008B228` (`TrackselNoop`) because the widget handles Cross itself (section 6: Cross sets `+0x28 = +0x24` and `+0x51 = 1`).
The rest of the function: the item id goes to the sub-state halfword `0x80090858[player]`, `TrackselSelectPanelPlayer` (clears `+0x51`, sets `+0x51 = 1` on the next player with the same `+0x4A`), and when all humans have chosen:
id 9 players are removed (`PlayerBack`, humans and racers -1), then panels rebuilt if someone left, else `TrackselExit(0)` with no human, cursor back on the circuit when state +8 nibble is 15, otherwise `TrackselExit(3)` (TOURNSEL).

### 72.5 Corrections to batch 58

- `TrackselPlayerNameDraw` (`0x80088740`) calls `PadPortLabel` (`0x800416E0`): it draws the **controller port label** (1-A .. 2-D) with a sprite font (jump table `0x80084B88`, sprites 207-215) and a 7-pixel bar, not the profile name.
  Renamed `TrackselPadPortLabelDraw`. Its callers are `TrackselPanelBoxesDraw` and `TrackselChallengeResultDraw`.
- `TrackselBoxColourSet` (`0x8008D4F8`) holds no colours: it is a **rectangle tween** (record +0 start, +8 displayed, +16 target, +30 counter, 16 steps): displayed = target + (start - target) * counter / steps.
  Renamed `TrackselRectTween`. Used for the left panel frame and the four panel boxes, which glide when the screen changes. `0x8008D744` is the early-return tail of this function, not a function.
- `TrackselBoxRectSet` takes `(box, sprite, x, y, w, h, colour*)`: the second argument is a **sprite index** (field +28 of the slot, drawn by `TrackselPanelBoxesDraw`), not an id. Slots are at `0x800A28A0 + 252 * player + 36 * box`.
  `TrackselPanelScreenDraw` (draw hook +0x3C of the panel screen, registered at `0x8008DE58`) sets box 2 and 6 (206 x 37, no sprite), box 1 (sprite 195 + character, the character portrait) and box 0 (sprite from `+0x34` and `9 * character + 3`).
- The row tint table of `TrackselRowTintSet` is `0x800900B4` (9 bytes starting 0, 20 .. 160), not `0x80090198`; `TrackselPanelsDraw` subtracts 8 from every entry per frame with byte wrap, so passed cells pulse in a wave over the rows.
- The slide x limit used by `TrackselPanelsSettled` is the display width halfword `0x80079258` (the same word gives the half and three-quarter widths in the panel frame and `TrackselTournamentScreenDraw`).

### 72.6 Other answers

- **Icon list `0x80085294` / table `0x800900EC`**: `TrackselIconListDraw` is the background of the right-hand circuit panel (called with 340, 38): a 134 x 165 rectangle filled with the stretched sprite 112 at (x + slide + 5, y + 4)
  and the **constant** decoration table of 12-byte records (x, y, sprite, flag; -1 skips, -2 ends): a bar of sprites 124, 123, 125 (mirrored end cap) and five 8-pixel markers (121, 126 x 4). The table is never written by TRACKSEL;
  I do not know what the five markers stand for. Renamed `TrackselInfoPanelFrameDraw`.
- **Badge zoom `0x80086D9C`**: `TrackselDrawCell` calls it with 1 for an open cell and 0 for a locked one; a per-circuit scale word (table `0x80090604`, 41 words) moves by 819 per frame between 819 and 4096 and the 24 x 14 cell badge
  (sprite 116, or 283 when the profile has the circuit won, one-player rules) is drawn at that scale. It is the pop-in / pop-out of the cell. `TrackselSpinSpriteDraw` is the companion one-shot animation: the cell of the circuit just
  passed (state +0xC bits 9-14, passed flag bit 2) spins sprite 282 during the first 3 seconds (counter `0x800905F4`, -409 per call, never reloaded in TRACKSEL).
- **`TrackselCompletionGlowDraw`**: for each column (8 circuits) and each row (4 circuits) all won in the current mode by the current profile (`ProgressAnyCharacter`), two flickering sprites (296, 297) at the column ends (y 28 and 210) or row ends (x +326 and +478).
- **`TrackselRoundInfoDraw`**: text 226 PREPARE FOR ROUND %d with row number circuit / 4 + 1; text 227 PREPARE FOR TRAINING ROUND when the item under the cursor is id 9 (MICE N EASY; `TrackselDrawCell` stores the item id in `0x8009008C` at `0x800877A8`);
  text 241 FINAL RACE! COME 1ST TO WIN! (blinking 500 of 1000 ms) on row 8 in mode 2; RECORD (126) + `FormatTime` of the best time in mode 3 for circuits below 37.
- **`TrackselLevelUpBannerDraw`**: the level-up test is explicit (`slt` of the old against the new human level at `0x8008A274`); text 234 shows from 2 s after entry on (it blinks, with sounds 7 and 8, until 7 s); the state `0x80090758` is a halfword; attack number and level come from the halfword tables `0x80084C24` / `0x80084C2C`.
- **`TrackselGridInputCb`** (`+0x38` callback of grid, side and tournament screens): Triangle (0x1000) opens the panel screen (first entry only), and **a pad with no player that presses Start (0x8) joins a new player and leaves with `TrackselExit(2)` = CHARSEL**,
  except in VS TEAMS (mode 1). So the "joins a player" guess is right.
- **Tournament cell** (`0x80087E94`, the real start; `0x80087E9C` is a body half): draws sprites 278 / 279 at x slide + 358, y 190, a marker (280) blinking every 250 ms when selected, and sets the state circuit to 41 while selected.
- **MDEC driver** (all `understood`): `0x8008F838` DecDCTReset, `0x8008F86C` DecDCTin, `0x8008F8E8` DecDCTout, `0x8008F908` DecDCToutCallback(1, f), `0x8008FC60` status read: instruction-for-instruction the INTRO copies
  (`0x80085D28`, `0x80085D5C`, `0x80085DD8`, `0x80085E1C`, `0x80086174`). Newer libpress parts: `0x8008F748` (was `MdecVlcDecode`) builds the 0x8800-halfword VLC table from the packed table `0x800908D0` (run-length expansion + running xor)
  and `0x8008FCF8` (was `MdecTableBuild`) is the resumable table-driven VLC decoder (a0 = 0 resumes from the registers saved at `0x80091834`); `0x80090058` is DecDCTvlcSize; the fragments `0x80090010` (out-of-space exit of the decoder, branch at `0x8008FED0`)
  and `0x80090078` (tail of DecDCTvlcSize) are body halves, not functions. `TrackselMdecDecodeStep` runs on a 100000-byte private stack: `TrackselPictureDecode` allocates it and calls it through `0x80062C94`
  (call `f(a2, a3)` with sp = a1). The bitstream size is the first halfword of the picture (`0x80090048`), times 4 for the VLC output buffer.
- **`0x8008F6A8` is the real start** of the unlock picture loader (the prologue has 4 instructions before `addiu sp`; `0x8008F6B8` is a body half): it decodes the picture of the HIDDEN TRACK announcement into the sprite slot 228 (sheet +6384).
- **Body halves / fragments left alone**: `0x8008D744`, `0x8008E914` (`TrackselDrawBody`), `0x8008F6B8`, `0x80087E9C`, `0x80090010`, `0x80090078`.

### 72.7 Still `described`

- `TrackselPanelItemDraw` (`0x800892A4`): the PLEASE WAIT / widget split is proven (72.4), and since batch 61 the function is in C: in mode 3, Up (`0x1000`, `PlayerButtonsMapped`) hands the panel back to an earlier player of the same pad (`0x800893C8..0x800894C8`).
- What the five markers of `TrackselInfoPanelFrameDraw` show, and what sprites 116 / 282 / 283 look like (no image was rendered).
- That the outline shape equals the 3D circuit centre line (the data is a closed planar loop; not compared).
- `TrackselSelectPanelPlayer` is promoted with a "(?)": that two players with equal `+0x4A` share one pad is read from `charsel.md`, not re-proved here.
