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
