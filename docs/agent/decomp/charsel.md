# Character select (CHARSEL.BIN) and how the choice reaches the race (read in batch 37)

CHARSEL = state-table row 5 (`game-structure.md`): update `0x8008906C`, draw `0x800896C4`; code
`0x80084C20..0x8008B2E8`, data/BSS after that. "(?)" = one reading, not confirmed. Every
claim names the address that proves it. Game state block = EXE `0x80065A0C` (`content-tables.md`).

## 1. One-page summary (for a mod that unlocks everything)

- **One function decides every lock:** `CharacterOpen(c)` EXE `0x80042D5C`. It returns 1 when
  `FeatureOn(0)` is true (`jal 0x8002FB10` with a0 = 0 at `0x80042D84`, `bne` at `0x80042D90`) or
  when `c < 8` (`slti v0,v0,8` at `0x80042DA0`, word `0x28420008`, `bne` at `0x80042DA4`). For
  `c >= 8` it needs the 4 circuits `8*(c-8)+4 .. +7` won (bit 0 of `ProgressAnyCharacter`) by one
  of the 8 profiles in mode 0, or 2, or 3 (loops at `0x80042DC4`, `0x80042E64`, `0x80042EF0`).
- **Smallest patches (any one makes the 4 secret characters selectable):**
  1. EXE word at `0x80042DA0`: `0x28420008` -> `0x2842000C` (`slti v0,v0,12`): every `c < 12` is open.
  2. Or set bit 0 of both feature words: RAM `0x80065DA0` (earned, state +0x394) and `0x80065DA4`
     (switched on, state +0x398); `FeatureOn(n)` = bit n of the AND of the two words
     (`0x8002FB1C..0x8002FB30`). (Whether something clears bit 0 on load: not checked.)
  3. Or unlock in the card (`tools/re/save.py unlock`, `save-data.md`).
- **The AI side has its own copy of the test:** `PlayerCharacterOpen(player, c)` EXE `0x80042C24` is
  used for the opponent pool (`0x8002EB48`); it has the same `FeatureOn(0)` call (`0x80042C4C`) and
  the same `slti v1,8` (`0x80042C64`, word `0x28620008` -> `0x2862000C`). Patch both to also let
  the AI draw the secret characters (see 5).
- The TRACKSEL "CHANGE CHARACTER" panel (TRACKSEL `0x80088E84`, text 156) calls the same
  `CharacterOpen` (`0x80089238`), so patch 1 or 2 covers it as well.
- **Second gate, not a lock:** the 12-byte table `0x8008B5E0` (below) caps a race at 5 different
  characters (and 4 per character in VS TEAMS). It is rebuilt every frame by `0x8008502C`.

## 2. Screens, scenes and globals

The overlay shows one of two **scenes** (menu-script objects made in `0x8008868C`):

| Global | Value |
|---|---|
| `0x8008B394` | scene A, the 4 x 3 character grid (created `0x800889D0`, update callback = `0x80087B08` registered at `0x80088A0C`) |
| `0x8008B39C` | scene B, the team screen of VS TEAMS (update callback `0x8008800C`, registered `0x80088B70`) |
| `0x8008B398` | the scene shown now. Init: mode 1 -> B, else A (`0x80088F54..0x80088F7C`). Mode 1 returns to B while `E_80041AE8` (teams valid) is false (`0x800890E4..0x80089110`); when all are ready on B and teams are valid it becomes A (`0x8008947C..0x80089498`) |
| `0x8008B358` / `B35C` / `B360` / `B364` | 4 prompt objects (created `0x80088C74`, `0x80088D1C`, `0x80088DD4`, `0x80088E80`), each with a callback: `B358` -> `0x8008A958` (QUIT / CONTINUE), `B35C` -> `0x8008B1C0` (yes/no that sets state +8 bit 21, see 4), `B360` -> `0x8008ABCC` (text 188 "ANOTHER PLAYER ON CONTROLLER %s?"), `B364` -> `0x8008AEA4` (text 189 "SPLIT CONTROLLER %s?") |
| `0x8008B3A4` | player that owns the open prompt (-1 = none); other players' pad bits are zeroed meanwhile (`0x800891E8..0x80089214`) |
| `0x8008B5B2` | player being processed (written by the draw loop `0x80089710..0x80089754`) |
| `0x8008B5B0` | copy of state +0x12 taken at init; bit 1 set = fresh entry, clear = coming back with the choices kept (`0x800886D8`, `0x80088740`) |
| `0x8008C398` | number of humans (see 3) |
| `0x8008C848` | number of ready players, zeroed at `0x800890D4`, incremented by the per-player callbacks |
| `0x8008C298` | pad "pressed" bits of the current player = `E_8002E0A4(p, 1)` (`0x80089214`); `a3` of the engine call = held bits `E_8002E0A4(p, 0)` |
| `0x8008B5C0` | 12 halfwords, one per character, bit p = player p is on it (written `0x80087780`, cleared `0x80086A60`) (?) |
| `0x8008B3A8` | prompt text-position record; `0x8008B3C0` sound bank block |

Per frame (update `0x8008906C`): first frame -> `0x8008868C` (init); then for each of the 8 slots the
update feeds the pad to the menu-script engine, `EXE 0x8006170C(scene, p, pressed, held)`
(`0x800892B4`; the engine moves the cursor tracks and runs the callbacks (?)). Slots with no
profile, or with +0x4E == 1, get zero input (`0x80089280`).
A pad whose status word `E_8002E720(pad)` equals 2 is sent to the "step back" function
(`0x800891C0..0x800891D8`); text 238 "PLEASE REPLACE YOUR CONTROLLER" suggests an unplugged pad (?).

Cursor geometry: the grid is 4 columns x 3 rows, **character index = row * 4 + column**: the cursor
callback `0x800874DC` writes `+0x24 = event[4] * 4 + event[14 + p]` (`0x80087528..0x80087540`).
Order on screen: row 0 V4, VORTEX, TWISTER, MESME; row 1 WALDO, PYRA, BEATBOX, MAW MAW; row 2
DYNAMO, ROACH, TOXIN, PROJECT X (names: `content-tables.md`). Data at `0x8008B2E8` = 12 pairs of
halfwords `{22|60|98, 31|77|122|169}` per row/column (cell positions; which of the two is x: not
checked (?)). Other data: jump table `0x80084C00` (7 words, section 4), strings `0x80084B48`
"START - %s" and `0x80084B54` "SELECT - %s" (filled with text 218 JOIN GAME and 220 SPLIT
CONTROLLER, `0x80085E7C`).

## 3. Player records (EXE 0x80065A0C + 0x30 * slot, 8 slots)

Fields CHARSEL reads or writes (`save-data.md` has +0x24, +0x4A, +0x4B):

| Offset | Meaning | Proof |
|---|---|---|
| +0x24 | character 0-11 (the choice) | `0x80087540`; read by the race `0x80035E88` |
| +0x28 | character announced last (cursor tick sound 8 when it differs, `0x800875B0..0x80087600`); also the value restored when the cursor may not move (`0x8008755C..0x80087588`) | |
| +0x2C / +0x30 | VS TEAMS team 0-3 / team announced last (`0x80088434`, `0x800884F4`); texts 145-148 BLUE, RED, GREEN, YELLOW; new records start at slot & 1 (`0x80088754`) (colour order of the values: not checked (?)) | |
| +0x34 | team id used by the race: `0x80084DB4` maps team 0,1,2,3 -> 1,2,3,4; later overwritten by `0x8002F000..0x8002F060` (k+1, or 0 in modes 2/3/4 with one human) | |
| +0x38 | **state 0-6** (section 4) | `0x80087B08` jump table |
| +0x3C | pad sharing: 0 normal, 2 = pad split between two players, 1 = the first player of a split pad (`0x800413C8`, `0x80041440`) | |
| +0x4A | pad / profile index, -1 = slot empty | `0x80089AB4` |
| +0x4C | random unique 0..racers-1 per racer (start position (?)), `0x8002F700` | |
| +0x4E | 1 = held (the next player now uses the same pad, or Time-Trial entry kept from the previous screen); 2 = second player created from a held one (`0x8008AD08..0x8008AE0C`); input ignored while 1 (`0x80087BA0`, `0x8008917C`) | |
| +0x4F | set elsewhere: players with it set are auto-joined at a fresh entry (`0x800887B8..0x800887CC`) (?) | |
| +0x50 | level 0-4 (section 6) | `0x80041FF4`, `0x8002E990` |

**Humans** = number of slots with +0x4A != -1, recomputed by `0x80089A50` (`0x80089A90..0x80089AD4`).

## 4. Joining, cursor, lock, leaving

- **Join:** pad `Start` (`E_8002CF94(p, 0xFFFF) & 8`, `0x8008785C`) -> `E_8004120C(p, 0)` ("PlayerJoin",
  `0x80087878`) when mode is 0, 1 (only on scene B) or 3, fewer than 8 humans, no prompt open
  (`0x800877C4..0x8008783C`). `E_8004120C` takes the first empty slot (8 slots; **1 slot in mode 2
  CHALLENGE**: `0x80041218`, `0x80041258`), sets +0x4A = pad, zeroes +0x24, +0x34, +0x4D, +0x4F and
  sets state = 1 in mode 1 else 0 (`0x80041468..0x80041498`). Text: "START - JOIN GAME".
- **Split a pad** (two players on one controller): `Select` (pressed bit 0x1, `0x800879F4`) when mode
  0, or mode 1 on scene B, and fewer than 8 humans -> state 6 + prompt "SPLIT CONTROLLER"
  (`0x80087A10..0x80087A9C`); not in modes 2/3/4 (`0x80087A1C`).
- **Cursor:** moved by the menu-script engine; the callback `0x800874DC` turns it into +0x24.
  **Lock rule (state 0 only):** `CharacterOpen(+0x24)` must be true, else +0x24 snaps back to +0x28
  (`0x80087544..0x80087554`, revert `0x8008755C..0x8008758C`). With state != 0 the choice always
  reverts (`0x8008753C`: state != 0 jumps to the revert), i.e. a locked-in player cannot move.
  The icon of a closed character is drawn with another palette and the "locked" pointer
  (`0x8008690C`, `0x80086918`).
- **Confirm (state 0):** pressed bit 0x4000 (`0x80087BE8`; `Cross` if the pad word is the raw PSX one
  (?)). Needs `table[0x8008B5E0][char] != 0` (`0x80087C24`, else deny sound 3 at `0x80087DB0`) and
  `E_80041A0C(p)` true (`0x80087C34`; in mode 1 it is false when another **locked** player has the
  same character **and** the same team, `0x80041A44..0x80041AC4`; always true in other modes).
  Then: sound 7; mode 3 (TIME-TRIAL) with fewer than 8 humans and nobody already in state 4 ->
  state 4 (`0x80087CA4..0x80087D60`), otherwise **state 2** (`0x80087DA8`).
- **Cancel:** pressed bit 0x1000 (`Triangle` (?), `0x80087ECC`) -> state 3 (QUIT / CONTINUE menu,
  `0x80087F88`). Text 149 CONTINUE / 150 QUIT. The callback `0x8008A958`: QUIT (cursor 0) ->
  `0x80089E60` -> `E_800414D8` ("PlayerBack": state 2 -> 1, 1 -> 0, otherwise the record is removed
  and slots above are shifted down, `0x800414F8..0x800416DC`); CONTINUE -> state 1 on scene B,
  state 0 on scene A (`0x8008AA3C..0x8008AA9C`).
- **State values** (jump table `0x80084C00`: 0 -> `0x80087BE0`, 1 and 2 -> `0x80087EB0` (nothing),
  3 -> `0x80087E7C`, 4 -> `0x80087E30`, 5 -> `0x80087E08`, 6 -> `0x80087E90`):

| State | Meaning | Proof |
|---|---|---|
| 0 | choosing (scene A) / confirmed team, ready (scene B) | `0x80087BE0`; `0x800881F4` counts ready on B |
| 1 | mode 1: choosing a team (the team callback follows the cursor only in state 1, `0x80088440`); also "stepped back from 2" | `0x80041498`, `0x800883DC` |
| 2 | **character locked, ready** (counted at `0x80087FE8`) | `0x80087DA8` |
| 3 | QUIT / CONTINUE menu | `0x80087F88`, `0x800881B4` |
| 4 | Time-Trial "ANOTHER PLAYER?" prompt (text 102 / 188): YES adds a player on the same pad with +0x4E = 1 / 2 (hot seat, texts 222 NEXT PLAYER, 223 FIRST PLAYER (?)); NO -> state 5 with one human, else 2 | `0x8008ABCC..0x8008AE64` |
| 5 | one-human Time-Trial yes/no prompt: the answer sets or clears bit 21 of state +8 (`0x8008B27C`, `0x8008B2A4`), then state 2. With 2+ humans state 5 resets to 0 (`0x80087E1C`) | `0x8008B1C0` |
| 6 | split-controller prompt | `0x80087A9C`, `0x8008AEA4` |

  `OnePlayerRules` (`game-modes.md`) reads that bit 21 of +8, so in Time-Trial this answer decides
  whether the one-player rules apply.
- **Team confirm (VS TEAMS):** state 1 -> 0 with sound 7 is done by `0x80089920` (`0x80089944`,
  `0x800899A0`), registered as the 2nd callback of the team cells (`0x80088BC4..0x80088BD0`) (the
  signature of the registering call `0x80062390` is inferred (?)). Players on scene B are ready when
  state == 0 (`0x800881F0`).

## 5. The availability table `0x8008B5E0` (12 bytes, BSS, built at run time)

Built by `0x8008502C` every frame the grid is drawn (called `0x8008679C`), consumed by the confirm
test (`0x80087C24`) and by the grid colouring (`0x80086834`). Meaning of `table[c]`: 1 = the
character may be locked now. Algorithm:

1. clear 12 bytes (`0x80085050`).
2. For each human whose state is 1 or 2 (`0x800850C0`: `state - 1 < 2`) and +0x4A != -1: mark its
   character, count **distinct** characters in `n` (`0x800850A8..0x800850E0`).
3. Mode 3: if V4 (0) is not marked, mark it and count it (`0x80085108..0x8008513C`) (the ghost is
   always character 0, see 6).
4. **If `n < 5`** (`0x80085148`): all of 0-7 become 1 (`0x80085158..0x80085164`), and for 8-11
   `table[c] |= CharacterOpen(c)` (`0x80085168..0x800851B8`).
   **If `n >= 5` the table keeps only the marks**: further players can only take a character that is
   already taken. So a race holds at most 5 different characters (the AI fill in 6 has the same cap).
5. Mode 1: count per character the players in state 2; a character with 4 or more is cleared
   (`0x800851D4..0x800852C4`, test `slti v0,v0,4` at `0x8008529C`): 4 teams, one player per team.

So a locked character is stopped twice: cursor snap-back by `CharacterOpen` (section 4) and
`table[c] == 0` (step 4, `CharacterOpen` again).

## 6. From the choice to the race

- **Leaving:** when `humans == ready` (`0x800892E4..0x800892F0`) and the scene is not B: state word
  bits 13-16 = humans (`0x80089310..0x80089334`), then fade, `EXE 0x800478A4(6, 1, ...)` = next
  state **6 = TRACKSEL** (`0x80089388`, `0x800893A8`), `E_8002F180` = **RaceSetup** (`0x800893C4`),
  `SessionRecordsFromProfiles` (`0x800893CC`). `CS_80089818` is the same exit as a helper: flag != 0
  -> state 1 (FRONTEND) else the TRACKSEL path (`0x80089880..0x80089904`); its caller was not found
  (pointer call (?)). On scene B with valid teams: scene A (above). With 0 humans (everyone quit):
  text 101 "CANCELLED" blinks and after a timer (`0x8008AAC4`: clock + 1000 into `0x8008C3B0`,
  checked at `0x800893F4`) the overlay returns to state 1 FRONTEND (`0x80089520`) (?).
- **RaceSetup `E_8002F180`** (also called by TRACKSEL `0x8008C6D8`, `0x8008C738`, FRONTEND
  `0x80084EA4`, TOURNSEL `0x800856E4`, PRERACE `0x800C1F28`) sets racers (state bits 9-12) and AI
  count (bits 17-20) per mode, then calls `0x8002E990`, `0x8002EAD4`, **`0x8002ED3C`**, `0x8002F0A8`
  and gives every racer a random unique +0x4C (`0x8002F6xx`). Racers: mode 1 = humans
  (`0x8002F2A0..0x8002F2E8`); mode 0 = max(humans, state +0x39C low nibble) (`0x8002F368..0x8002F3B4`;
  circuits 33-36 = humans); mode 2 = 5 with one human, else humans, or 8 when state +0xC bit 3
  is set (`0x8002F51C..0x8002F5D0`) (bit 3 not identified); mode 4 = 1.
- **AI opponents `E_8002ED3C`** (new name "RacersAssignCharacters"):
  - mode 1: nothing (no AI) (`0x8002ED8C`); mode 3: record `racers` (the ghost) gets character 0
    and team 0 (`0x8002EDB0..0x8002EDD0`); mode 4: team 1 (`0x8002EDD4`).
  - modes 0 and 2: `s1` = mask of the humans' characters, `s2` = how many distinct
    (`0x8002EDF4..0x8002EE4C`). While `s2 < 5` it draws `rand() % 12` (`0x8002EE64..0x8002EE98`) and adds
    the character to the mask if it is new and allowed: when state +0xC bit 3 is set, only the
    characters in mask **0x0A0D** (V4, TWISTER, MESME, ROACH, PROJECT X, `0x8002EEB4`), else only
    characters set in the halfword at state +0x10 (EXE `0x80065A1C`, `0x8002EEC8..0x8002EED4`). `0x8002EAD4` builds that halfword: starts at 0x00FF
    (characters 0-7) and ORs the bit of each character that **any joined player's profile** has open
    (`PlayerCharacterOpen`, `0x8002EB48..0x8002EB68`).
  - then each AI record (humans..racers-1) takes a random character from the mask that no earlier
    AI took (`0x8002EF50..0x8002EF98`, retry loop), and once all mask characters are used a random
    one from the mask again (`0x8002EF9C..0x8002EFD8`); written to +0x24 (`0x8002EFDC`). So AI
    characters are random each time RaceSetup runs, and the race never has more than
    `max(5, distinct human characters)` characters.
  - team ids (`0x8002F000..0x8002F060`): +0x34 = k + 1 for every racer in mode 0, and in mode 2 with
    2+ humans; 0 in mode 2 with one human.
- **AI level `0x8002E990`**: AI records get +0x50 from the circuit (state bits 0-5): 28-31 -> 4,
  20-27 -> 3, 12-19 -> 2, 4-11 -> 1, 0-3 and 32+ -> 0 (`0x8002E9C8..0x8002EAA0`).
- **Human level `E_80041FF4`** (called by CHARSEL each frame, `0x80087B30`): +0x50 = 4 if
  `FeatureOn(2)` (`0x80041F5C..0x80041F94`, `0x8004208C..0x800420B8`); with 2+ humans from the table of
  12 halfwords at EXE `0x800687A8` (`0x800420D8..0x800420F0`), built by `E_80041C14` (per
  character: highest circuit won -> 1..4 by 8-circuit groups); with one human `E_80041E58` takes the
  highest circuit won by the profile. What the level changes in the race is not read (text 234
  "SPECIAL ATTACK %d UPGRADED TO LEVEL %d" suggests the special attacks (?)).
- **Racer creation `E_80035DD4`** (called from PRERACE `0x800C2480`, after `E_80034418` which returns
  the character table): racers = state bits 9-12, plus 1 in mode 3 (`0x80035E24..0x80035E3C`; the
  extra slot is the Time-Trial ghost). For each slot: humans are slots below bits 13-16; **character
  = record +0x24** (`0x80035E88`), forced to 0 (V4) for the ghost slot (`0x80035E84`); team id = record
  +0x34 (ghost: first free id, `0x80035ED4..0x80035F00`); the character record is
  `table + 616 * char` (`0x80035F90..0x80035FA8`). It builds a descriptor with the halfword
  `(slot << 8) | char` at +0x18 (`0x80035FD4..0x80035FF0`) and calls `E_800346C8` (`0x80036024`),
  which stores it in the **racer +0x334** (`0x80034A88..0x80034A90`; +0x336 = slot, `0x80034AA0`).
  So racer +0x334: low byte = character, high byte = slot (the voice channel, `items-triggers.md`).
  Nothing in the race reads the record +0x24 again; changing it after PRERACE has no effect.
- The per-circuit records at state +0x1A8 + 8 * circuit (`0x80043858`, `0x8002F740`) are best
  times, not characters; "state +0x1A4" of the brief was not found as a character store.

## 7. VS TEAMS summary

Scene B (team) first, then scene A. Team value +0x2C 0-3 (BLUE, RED, GREEN, YELLOW by the text
order (?)); new slots alternate 0/1 (`0x80088754`). `E_80041AE8` (teams valid, `0x80041AE8`): at
least 2 non-empty teams, at least one team with 2+ players, and no team of 6+. A character is
refused when a team-mate has it (`E_80041A0C`) or 4 players already hold it (table, section 5).
No AI in mode 1: racers = humans.

## Open questions

- Raw meaning of the pad bits (0x4000, 0x1000, 0x1, 0x8, 0x80/0x20 in TRACKSEL): `E_8002E0A4`
  returns them after the half-pad / mapping tables (0x8002E120..0x8002E264); assumed the raw PSX
  masks Cross, Triangle, Select, Start, Left, Right.
- Who sets state +0xC bit 3 (changes the AI pool to mask 0xA0D and makes Challenge 1 + 7 racers).
- The menu-script engine `0x8006170C`, `0x800628C8`, `0x80062390`, `0x800629FC`: the scene/callback
  model above is inferred from the registrations in `0x8008868C`.
- Meaning of +0x4C (random start slot?), +0x4F, +0x50 in the race; the prompt B35C text.
- Colour order of team values 0-3; cell geometry pair order at `0x8008B2E8`.
- The exact "pad status 2" condition in `E_8002E720` (`0x800891C0`).
- CharacterOpen vs `save-data.md`: that file names `FeatureOn(1)` as the "everything" cheat for
  circuits; the character test is **FeatureOn(0)** (`0x80042D84`), circuits use feature 1
  (`0x800430F0`).

## Addendum (batches 40-41)

- Record +0x4F = 1 means that pad was holding `Cross` when the mode was chosen in FRONTEND
  (`0x80084CF4..0x80084D24`, `frontend.md` section 2); CHARSEL init then joins it at once
  (`0x800887B8..0x800887CC`). Resolves the open question about +0x4F.
- Overlay indices of `E_800478A4` are the overlay-table rows (`0x800689B8`: 0 INTRO, 1 FRONTEND,
  2 GAME, 3 PRERACE, 4 RESULTS, 5 CHARSEL, 6 TRACKSEL, 7 TOURNSEL, 8 SCRIPT, 9 MEMOIRS), so the
  CHARSEL exit with 6 is TRACKSEL as stated above.
- The cheat features: feature 0 (UNLOCK ALL CHARACTERS) and its button code are in `frontend.md`
  section 4; the `FeatureOn(0)` test is the one at `0x80042D84`.
- TRACKSEL repeats the 5-distinct-characters rule (`tracksel.md` section 6).
