# Save data: the 1080-byte profile and what it unlocks (read in batch 9)

Read from the code (EXE 0x80041C14..0x80043A70, FRONTEND save functions) and checked against
a real card with `tools/re/save.py`. "(?)" = one reading, not confirmed. Game state =
EXE 0x80065A0C (`content-tables.md`); per-player records are 0x30 bytes apart from there
(player p: character at +0x24 + 0x30p, profile index at +0x4A + 0x30p, -1 = none, level at
+0x4B + 0x30p).

## Profiles

The game keeps **8 profiles** in RAM, one per player (multitap), each 1080 bytes at
`0x80065DBC + 1080 * profile` (= state +0x3B0). A memory card save holds one profile:
`SaveLoad(profile, 1080)` FRONTEND 0x8008C668 copies it into the player's slot.
`ProfilesReset` FRONTEND 0x80086B98 copies the options into profiles 1-7 and clears the
rest of all 8.

## Card file

`BESLES-01921-MANAICS`, one 8 KB block: 512-byte header (title, icon), the 1080-byte profile
at 512, then the checksum **as text**: `sprintf("%x", (signed char) xor of the 1080 bytes)`
and a NUL. A negative xor prints as 8 characters (`ffffffc0`). `SaveLoad` only compares the
first 2 characters, so any two xor values from 0x80 to 0xFF pass for each other (a game bug).
Writers: `SaveWrite` 0x8008CC9C (header at card offset 0, profile at 512) and `SaveWriteNew`
0x8008C918 (creates the file first (?)).

## Profile layout (1080 bytes)

| Offset | Size | What |
|---|---|---|
| 0x000 | 20 | options = state +0x39C..+0x3AF (language, sound, per-player vibration bit +0x39F (was "voice bit", corrected in batch 48), analog bit +0x3A0, ...); restored only when loading into profile 0 |
| 0x014 | 720 | **progress**: 5 modes x 12 characters x 12 bytes; 12 bytes = 48 x 2-bit flags, one per circuit index (0-40 used) |
| 0x2E4 | 41 x 8 | best time per circuit: `{s32 time, u8 character, 3 unused}`; 0x7FFFFFFF = none. Written by RESULTS 0x800C3A24 from player +0x40 + 0x30p (best lap? (?)) |
| 0x42C | 1 | cleared on load and by `ProfilesReset`; 1 on a real card (?) |
| 0x430 | 4 | read and written by FRONTEND 0x80087B30 and TRACKSEL (?) |
| 0x434 | 4 | unlocks already announced: mask taken out of the "new unlock" word state +0x34C |

Progress flag address: `profile + 0x14 + mode * 144 + character * 12 + 4 * (circuit / 16)`,
bits `2 * (circuit % 16)`. `ProgressSet` 0x80042520 (called by RESULTS after a race the player
won (?), circuit = state word bits 0-5, mode = bits 6-8) writes 1, or 2 when player +0x4B is 1
(a harder level? (?)), and never lowers it. Unlock checks only look at bit 0 of the value,
with the 12 characters OR-ed (`ProgressAnyCharacter` 0x80042B0C).

## What unlocks what

The 32 first circuits form 8 groups of 4 (0-3, 4-7, ..., 28-31). A group counts as done
when its 4 circuits are won in mode **0 VS, 2 CHALLENGE or 3 TIME-TRIAL** (modes:
`game-modes.md`), by any character.

| Unlock | Needs | Checked by |
|---|---|---|
| characters 0-7 | always open | |
| character 8 DYNAMO | group 4-7 done | `CharacterOpen(8)` 0x80042D5C (any of the 8 profiles), CHARSEL |
| character 9 ROACH | group 12-15 | idem |
| character 10 TOXIN | group 20-23 | idem |
| character 11 PROJECT X | group 28-31 | idem |
| circuit 33 BANZAI BRIDGE | group 0-3 | `CircuitOpen(33)` 0x800430E0 (any profile), TRACKSEL |
| circuit 34 HYGIENE HIGHWAY | group 8-11 | idem |
| circuit 35 DISORIENT EXPRESS | group 16-19 | idem |
| circuit 36 A-MAZE-ING RACE | group 24-27 | idem |
| feature 8 / 9 / 10 / 11 | the 1st / 2nd / 3rd / 4th circuit of all 8 groups won, in one mode (0, 3 or 2) | `ProfileFeatureEarned` 0x800434F0, applied to state +0x394 bits 8-11 by `ProfileApplyFeatures` 0x800439A0 on load |
| everything | cheats: `FeatureOn(0)` opens every character (`CharacterOpen` 0x80042D84), `FeatureOn(1)` every circuit (0x800430F0) (batch 37, `charsel.md`) | every check above |

Per-player variants use the player's own profile and the current mode only:
`PlayerCharacterOpen` 0x80042C24, `PlayerCircuitOpen` 0x80042FBC. `ProgressNewUnlocks`
0x8004219C sets state +0x34C (bits 0-3 characters, 4-7 circuits, 9-12 features) for the
"new unlock" messages, minus profile +0x434.

Features are game options switched by `FeatureOn(n)` 0x8002FB10 = bit n of state +0x394
(earned) AND +0x398 (switched on in the menu). Bits 8-11 are earned by progress; other bits
come from cheats (FRONTEND) (?). Seen uses: 6 = harder knock-out between racers (knock
push strength 1800 instead of 700, `FeatureOn(6)` at GAME 0x8008CEE0; the bump threshold is the meter 4096: corrected, see collisions.md batch 45), 7 = AI +409 speed, 10 = many race uses with the value 7372 (x1.8) (?).
The 4 bonus circuits (37-40) are not in this table: the bonus token counter (EXE 0x80065A25)
is per session (?).

## Tool

```bash
python3 tools/re/save.py show saves/card1.mcd                 # progress, times, unlocks
python3 tools/re/save.py unlock IN.mcd OUT.mcd --mode 0 --circuits 0-31
```

`unlock` sets the flags and rewrites the checksum. Work on copies of the player's cards only:
they are personal data and never go into the repo.

## Checked in game (2026-12-02, test copy, by hand)

A card made with `save.py unlock --mode 0-4 --character 0-11 --circuits 0-40 --level 3`:
the 4 circuits 33-36 are selectable in VS single race. On the one-player Challenge grid they
show (black with a first card that only marked circuits 0-31, green once 33-36 are marked
won too) but the cursor cannot reach them: with one human player the grid never opens them
(`game-modes.md`).

## Not checked yet

- The scripted input of the debug server (`press`) does not get past the language screen in
  the release build, so menus are checked by hand.
- The meaning of player +0x4B, profile +0x42C / +0x430, and which game
  feature bits 8-11 turn on.
