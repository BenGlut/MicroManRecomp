# Game modes, the bonus round and the Challenge grid (read in batch 10)

Game state = EXE 0x80065A0C (`content-tables.md`); progress flags and unlock rules:
`save-data.md`. "(?)" = one reading, not confirmed.

## Modes (state word bits 6-8)

The main menu (FRONTEND 0x80084D7C) turns its entry into the mode; the entries are the menu
texts 2-5 (`BACK, MAIN MENU, VS, VS TEAMS, CHALLENGE, TIME-TRIAL, ...`, English block of the
text table at EXE 0x80010000: 5 pointers, one per language, strings separated by CR LF).

| Mode | Menu | Notes |
|---|---|---|
| 0 | VS | sub-menu SINGLE RACE / TOURNAMENT; counts for unlocks |
| 1 | VS TEAMS | progress stored, does not count for unlocks |
| 2 | CHALLENGE | the one-player campaign on the circuit grid; the attract demo races in it; counts for unlocks |
| 3 | TIME-TRIAL | keeps lap times and records; counts for unlocks |
| 4 | bonus round | set by RESULTS (below), never from the menu |

State word bits 13-16 = **number of human players** (set by CHARSEL 0x80089310; read by
`OnePlayerRules` and `SessionRecordsFromProfiles`).

## Bonus round (RESULTS 0x800C4930)

After a race, when `OnePlayerRules()` is true and the halfword state +0x14 is 3 (a race
counter, reset to 0 by FRONTEND and by RESULTS 0x800C44BC (?)): the current mode is kept in
state +0xC bits 21-23, the mode becomes 4 and the circuit `37 + rand() % 4` (one of the 4
BONUS TRACKs). On the way back (RESULTS 0x800C1CF0) the mode is restored, and if the tokens
picked up (state +0x19) equal the number of pickups on the circuit, state +0x16 goes up by
one (perfect bonus rounds (?)).

## Challenge grid (TRACKSEL)

Per circuit a halfword of flags at state +0x2F0 + 2 * circuit (37 circuits, cleared when a
mode starts, FRONTEND 0x80084D44):

| Bit | Meaning |
|---|---|
| 0 | open: the cursor can go there |
| 1 | won before (progress flag of the player's profile, this mode, any character) |
| 2 | reached in this run (?) |
| 3 | won in this run (RESULTS 0x800C4498, after a win) |

`ChallengeGridBuild` TRACKSEL 0x8008CDB8 rebuilds bits 0-1:

- **One human player** (`OnePlayerRules` true): MICE N EASY (circuit 32, the dot under the
  grid) is the entry; once it is won, row 0-3 opens. A row of 4 (4k..4k+3, k < 8) opens
  when the 4 circuits of the row below are won. FeatureOn(1) (cheat) opens every circuit (not the characters: those use FeatureOn(0), `charsel.md`).
- **Several players**: a circuit is open when any of the 8 profiles won it in mode 0, 2 or 3.

The circuits 33-36 at the ends of the rows (TRACKSEL 0x8008783C): drawn only when
`CircuitOpen(n)` (`save-data.md`); then bit 0 is **cleared when `OnePlayerRules()` is true**
and set otherwise. So in a one-player Challenge they show as won (green) but cannot be
selected: checked in game on 2026-12-02 with a fully unlocked card. With two or more
players, or in time trial, they can be picked; in VS single race they are in the list.

`OnePlayerRules` EXE 0x80043948 = (human players < 2) and not (mode 3 without state +8 bit 21).

## Not read yet

- The row-closing pass (TRACKSEL 0x8008D03C..0x8008D0A0: rows above the first open one) and
  the cursor movement on the grid.
- What state +0x14 counts exactly, and the meaning of player +0x4B (it also resets +0x14).
- The TOURNSEL overlay (VS tournaments: TOURNSEL 0x80086178 stores state word bits 28-31).
