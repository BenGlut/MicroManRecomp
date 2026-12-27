# INTRO, SCRIPT, the attract demo and the menu-script engine (batch 46)

Scope: the boot sequence (logos, movies), the attract demo race, the ending / character videos
(SCRIPT.BIN) and the menu-script engine behind every menu (EXE `0x80060468..0x80063000`) with the
complete FRONTEND menu tree. "(?)" = one reading, not confirmed. Addresses are RAM addresses of the
retail PAL build. Game state block = EXE `0x80065A0C`; "state +N" = that address + N. Nothing from the
game binaries is copied here, only addresses, numbers and short file names.

Tools used: `tools/re/describe.py`, the MIPS disassembler `tools/re/mips.py`, and a small constant
propagator over the FRONTEND screen builder (kept outside the repo) that lists every engine call with its
constant arguments.

## 0. Summary of what is established

| Question | Answer | Proof |
|---|---|---|
| Which movies play at boot, in which order | `CODELOGO.STR` then `INTRO.STR`, then FRONTEND; each can be skipped with Start / L1 / R1 / Cross (mask `0x4C08`, standard pad bit layout) on any pad | 4 and 5 |
| Is there a looping attract mode that replays the movie | No. INTRO runs once after boot: the only `OverlayRequest(0, ...)` is the boot state (a rule FRONTEND -4-> INTRO exists in the table but nothing requests it). The attract mode is the **demo race**, started by 30 s of idle time on the MAIN MENU | 2, 1 |
| Demo set-up | mode CHALLENGE (2), 4 racers, 0 humans, 4 AI, 15 laps (bits 21-24 = 0xF), circuit cycled through the 4-byte table `{12, 3, 15, 10}` at EXE `0x80065A08`, characters random | 3 |
| What ends the demo | any button (mask `0xFFF9`, pads 0-7) or 30 s of race clock; next state = FRONTEND (main menu) | 3.4 |
| Which movies exist in SCRIPT | 12 character videos `\MANIACS\<NAME>.STR;1` + `SHOWREEL.STR`, preceded (character videos only) by the ending text of that character and `ENDMUSIC.XA` | 6 |
| Who starts SCRIPT | OPTIONS > PLAY SHOWREEL (video 0), MEMOIRS (selected video), TRACKSEL (winner's video after a group-of-4 unlock event, `0x8008D4B4`) | 6.1 |
| Where is the menu tree | **in code**, not in FE.MNG: `FrontendBuildScreens` EXE-call script at FRONTEND `0x80085394` | 7, 8 |
| How SECRET OPTIONS is reached | MAIN MENU > OPTIONS > SECRET OPTIONS; the item is always visible; the 12 rows are greyed until a code is entered | 8.3 |

## 1. Top-level states and numbering (correction to `game-structure.md`)

The top-level machine is the context at EXE `0x80068A70` = `{1 slot, entries 0x800791C0, rules 0x80068874,
states 0x800688F8}` (`GameLoop` `0x800474D4..0x800474E0`, `StateMachineInit`). The state table starts at
`0x800688F8` with a **boot row** (`0x0000FFFF, 0x80047AC8`), so the real state number is
**overlay row + 1**: 0 boot, 1 INTRO, 2 FRONTEND, 3 GAME, 4 PRERACE, 5 RESULTS (EXE `0x800211B4`), 6 CHARSEL,
7 TRACKSEL, 8 TOURNSEL, 9 SCRIPT, 10 MEMOIRS, 11 exit (`GameLoop` ends on 11, `0x80047508`). The "Row" column
of `game-structure.md` is the position in the table that starts at `0x80068908` (state - 1) and the overlay
index of `OverlayRequest` (`E_800478A4`) is the overlay-table row (0 INTRO .. 9 MEMOIRS).

Transitions (rules at `0x80068874`, `{event, from, group, to}`; the event of an overlay is the id in its
overlay-table row, +12: 4 INTRO, 5 FRONTEND, 6 GAME, 7 PRERACE, 8 RESULTS, 9 CHARSEL, 10 TRACKSEL, 11 TOURNSEL,
12 SCRIPT, 13 MEMOIRS), as `from -event-> to` in state numbers: 0 -4-> 1; 1 -5-> 2; 2 -7-> 4, -9-> 6, -12-> 9,
-13-> 10, -4-> 1 (unused (?)); 4 -6-> 3; 3 -8-> 5, -10-> 7, -5-> 2; 5 -7-> 4, -5-> 2, -10-> 7, -11-> 8, -14-> 3;
6 -10-> 7, -5-> 2; 7 -7-> 4, -11-> 8, -5-> 2, -9-> 6, -12-> 9; 8 -7-> 4, -5-> 2, -10-> 7; 9 -5-> 2, -10-> 7, -13-> 10;
10 -5-> 2, -12-> 9; event 3 from any state -> 11. Dumped at `0x80068874..0x800688F0`. The only `OverlayRequest(0, ...)` caller is the
boot state `0x80047AF0` (all call sites listed from the code of every segment).

Switching overlay = two EXE calls (all addresses EXE):

- `OverlayRequest(row, fadeParam, loadFn, kind)` `0x800478A4`: stores the target row in `0x80068A5C`, the
  pending flag `0x80068A5A`, starts loading `BIN/<row>.BIN` and its `.MNG` (`0x8002BF70`, `0x80047944..0x80047978`).
- `OverlayAdvance()` `0x800473B0`: when the load reports 3 (`E_8002C0B4(1)`, `0x80047414..0x80047424`) it
  sends the row's event to the top-level machine with priority 3 (`0x80047450..0x80047464`) and arms the swap
  flag `0x80068A59`, which `GameLoop` consumes at `0x80047600..0x800476E8` (frees the old slot, loads the new
  one). The caller keeps calling it every frame until it returns 1.
- State 0 (`0x80047AC8`): on its first tick `OverlayRequest(0, 1, 0, 1)` = load INTRO (`0x80047AF0`); once
  `StateElapsed >= 5000` ms it calls `OverlayAdvance` (`0x80047B00..0x80047B14`): INTRO cannot appear before
  5 s of boot.
- `ScriptRequest(video, loadFrame, returnRow, returnFade)` `0x80047788`: stores `video` in `0x80068A98`,
  `returnRow` in `0x80068A90`, `returnFade` in `0x80068A94` and requests row 8 (SCRIPT) (`0x80047790..0x80047898`).

## 2. Boot sequence and INTRO.BIN

INTRO.BIN is overlay row 0 (slot 0, loaded at `0x80084B40`, no MNG). Its frame function `IntroUpdate`
`0x8008552C` initialises the machine `0x8008627C` on the first tick (`StateMachineInit(&ctx, 1 slot, 0, 0)`,
`0x80085554`) and ticks it; `IntroDraw` `0x80085578` draws and applies the pending state change.

Machine data (INTRO.BIN): context `0x8008627C = {1, entries 0x800994B0, rules 0x80086218, states 0x8008622C}`.
Rules `0x80086218`: event 0 takes state 0 -> 1 -> 2 -> 3 -> 4 (four rules, end word `0xFFFFFFFF`). State
records `{info, tick, draw, exit}` (info `0x0000FFFF` = no timeout; all five states leave only by events):

| State | tick | draw | exit | What it does |
|---|---|---|---|---|
| 0 | `0x80085640` | - | - | `E_8003AE04` (= `E_8002E598(0x80068358)`, resets the pad input arrays (?)), then event 0 prio 4 |
| 1 | `0x80085684` | - | - | empty: event 0 prio 2 |
| 2 | `0x800856A8` | - | `0x80085754` | CODELOGO movie |
| 3 | `0x800857F8` | - | `0x800858A4` | INTRO movie |
| 4 | `0x80085948` | `0x80085984` | - | first tick `OverlayRequest(1, 1, 0, 1)` = FRONTEND with fade (`0x80085960..0x8008596C`); the draw function calls `OverlayAdvance` every frame (`0x8008598C`) |

States 2 and 3 share one pattern (tick): first tick `E_800488D4(1, 0)` (display mode switch, `0x800856D0`) then
`StrPlay(path, rect, lastFrame)` `0x80085274`; if it returns 0 the state is skipped (event 0 prio 3). On later
ticks `StrTick` `0x80085120`: returns 0 when the movie is over, then event 0; while it returns 1, a press of
`E_8002CF94(9, 0) & 0x4C08` (any pad; Start `0x8`, L1 `0x400`, R1 `0x800`, Cross `0x4000` with the standard
pad layout used by the other docs) also sends event 0 (`0x80085714..0x80085738`). The exit function frees the
three buffers that `StrPlay` allocated (`HeapAlloc` `0x8004AB74` at `0x80085300..0x80085330`, stored at
`0x80099450 / 54 / 58`; freed with `0x8004AE44` at `0x800857B4..0x800857D4`) and restores the display mode
`E_80048774(3, 1)` (`0x800857E0`).

### 2.1 Streaming layer (`StrPlay`, `StrOpen`, `StrTick`)

- `StrPlay(path, rect*, lastFrame)` `0x80085274`: `rect` = `{x, y, w, h}` halfwords; allocates 3 buffers
  (`0x80085300..0x80085330`), initialises the stream state at `0x80099460` (+16 = size >> 1, +20/+24/+32/+36
  buffer pointers, +48..+55 copy of the rect, `0x80085410..0x800854E0`), installs two MDEC callbacks
  (`0x80084D70`, `0x80084E20`/`0x80084E28` through `0x80085E1C`, `0x80085380`, `0x800853D4`), then calls
  `StrOpen` `0x80084F54`; returns the 0/1 result (`0x80085520`). Strings `MDEC_in_sync`, `MDEC_out_sync`,
  `MDEC_rest:bad option(%d)` at `0x80084D20..0x80084D5F` show that the decoder part is the Sony MDEC library.
- `StrOpen` `0x80084F54`: sets the first frame (+12 = 1) and last frame (+14 = `lastFrame`) via `0x80085604`,
  opens the file with `E_8002C408(path, ...)` (`0x80085048`) and returns 1 when it opened.
- `StrTick` `0x80085120`: returns 0 if the stream state (`0x800994A4`) is 2; otherwise decodes into the
  back buffer, polls `0x80062E68`, and sets state 2 when the decoded frame number (`[ret+8]`) is not below the
  limit +14 (`0x800851CC..0x800851E8`). So `lastFrame` is a frame **limit**: every table entry is a little below the
  real frame count of the file (section 4).
- SCRIPT.BIN has the same `StrOpen` (`0x8008784C`) and `StrTick` (`0x80087A18`). It has no `StrPlay`: `ScriptState2Tick` (`0x80087E44`)
  holds that set-up itself, builds its own rectangle and also calls `FramePeriodSet`.
- Unreferenced data in INTRO.BIN: the text block `0x80084B7C..0x80084D1A` (DONGLE VALIDATION / PLEASE INSERT
  DONGLE ... / PRESS RELEASE DEMO, 5 messages) has no reader in the overlay (scanned the whole code for the
  address range): leftover of a copy-protection / release-demo check.

## 3. The attract demo race

### 3.1 Trigger (FRONTEND, `FrontendUpdate` `0x80087540`)

- Each frame: `E_8002CF94(9, 0xFFFF)` (any button of any pad); if non-zero, or while a fade is running
  (`0x8003419C`), the deadline word `0x8008EA34` is set to `clock0 + 30000` ms (`0x80087648..0x80087660`,
  `0x80087B7C..0x80087B8C`). Otherwise, when the deadline has passed (`0x80087694`) and the demo flag
  (state +8 bit 22) is clear, the idle handling depends on the current screen `0x8008F470` (`0x800876A0..0x80087710`):
  - SELECT LANGUAGE screen `0x8008E278`: `FrontendLanguageConfirm` `0x8008A858` (auto-confirm, next screen = card prompt);
  - card prompt `0x8008E2C0` (res 35): `MenuGoTo(MAIN MENU)` (`0x800876E4..0x800876E8`);
  - **MAIN MENU `0x8008E288`**: the demo is started (`0x80087704..0x800877C0`).
  So the demo starts only after 30 s of **no button on the MAIN MENU**; there is no demo from the title or any submenu.
- Start sequence (`0x80087718..0x800877BC`): `0x8004DD5C(0x8008E2F0, 0, 0, 0)` (?); records `state + 0x30 * p + 0x24 = p` for
  p = 0..7; **state +8 |= 0x400000** (`0x80087780..0x8008778C`); `FrontendStartMode(MAIN MENU, item id 2)`
  (`0x80062718(screen, 2)` finds the VS item: `0x80087790..0x800877A8`); fade `0x80033FF0`.
- The previous note "state +0x7E0 vs 0x1B773F then state +8 bit 23 = attract trigger" is **wrong**: that counter
  (`0x80087B28..0x80087B78`) accumulates menu time in ms (`+0x7E0 += clock - [+0x350]`) and sets **bit 23**
  after 1 799 999 ms (30 minutes); the only reader found is `RaceDraw` `0x800A4300` (an extra banner (?)).
  It has nothing to do with the demo (bit 22). Open question 3.

### 3.2 Direct start (FrontendStartMode, `0x80084C48`)

With bit 22 set, `FrontendStartMode` takes the "direct start" branch (`0x80084E84..0x80084EBC`): `RaceSetup` (`E_8002F180`) and
`OverlayRequest(3 = PRERACE, 1, 0x8003B7E0, 1)` (no CHARSEL, no TRACKSEL). Item id 2 would give VS mode bits, but
RaceSetup overrides them in the demo branch (next).

### 3.3 What RaceSetup does for the demo (`0x8002F19C..0x8002F250`)

| Field (state word) | Demo value | Proof |
|---|---|---|
| state +4 bits 6-8 (mode) | 2 = CHALLENGE | clears with `-449`, ORs `0x01E00080` (`0x8002F1B0..0x8002F1D8`) |
| bits 21-24 (laps) | 15 | same constant `0x01E00000` |
| bits 13-16 (humans) | 0 | mask `0xFFFE1FFF` (`0x8002F1B8`) |
| bits 9-12 (racers) | 4 | `ori 0x800` after clearing (`0x8002F220..0x8002F228`) |
| bits 17-20 (AI count) | 4 | `lui 0x0008` (`0x8002F230`) |
| bits 0-5 (circuit) | `table[idx]`, the 4 bytes at EXE `0x80065A08` = **12, 3, 15, 10** (RETRO BOOST / CONSOLE, STRAIGHT N MARROW / GREENHOU, DOMESTIC BLISTERS / DOMESTIC, PARTY POOPERS / KIDPARTY); `idx` = byte `0x80067F85` (initial 0), then `(idx + 1) & 3` | `0x8002F1F4..0x8002F250`; data read from the EXE image |
| state +0xC bit 1 | cleared | `0x8002F1F0..0x8002F1FC` |
| characters | random distinct, from the characters open in the profiles (mask `0x00FF` and what the profiles unlocked) | the generic `RacersAssignCharacters` `0x8002ED3C` runs afterwards (`0x8002F644`); all 4 racers are AI |
| game state while racing | PRERACE then GAME; the race skips states 2 and 3 on bit 22 (`race-states.md`) | `race-states.md` |

The demo therefore plays a different circuit each time it starts (cycle of four) and **GREENHOU is the second one**
(the earlier observation of GREENHOU came from a run that had already advanced `idx`).

### 3.4 How it ends

`RaceUpdate` (`0x800A4060..0x800A40C8`): while no racer is in state 0 or 1, if the race clock 2 reached
30 000 ms **or** any pad pressed any button except bits 1-2 (`E_8002CF94(9, 0) & 0xFFF9`, `0x800A4094..0x800A40A4`),
event 3 (priority 4) is sent to all slots -> state 56 and the end codes `0x800BE42C = 0x800BE430 = 1`
(`0x800A40C0..0x800A40CC`). State 56 passes them to `OverlayRequest(1, ...)` (`race-states.md`, `0x800A38A8..0x800A3928`):
the next top-level state is **FRONTEND** (rule event 5 from state 3). `FrontendEnter` `0x80086D4C` clears
state +8 bit 22 again (`0x80086FD4..0x80086FF8`) and starts on the MAIN MENU (`0x80086F54`), which restarts the 30 s idle timer.
The demo also loads `DATA/DEMOLOGO.MNG` (race state 1, `race-states.md`) and shows text 172 "DEMO MODE - PRESS ANY BUTTON"
(`0x800A42A4..0x800A42F0`, blinking).

## 4. The movie files (disc facts, STR sectors read raw)

Counted from the sector headers of the player's disc (magic `0x0160 / 0x8001`, frame number, size fields):

| File | Sectors | Video frames | Size | Last-frame limit in code | Played by |
|---|---|---|---|---|---|
| `CODELOGO.STR` | 1352 | 225 | 320x256 | 215 (`0x800856EC`) | INTRO state 2 |
| `INTRO.STR` | 23168 | 2316 | 320x160 | 2262 (`0x8008583C`) | INTRO state 3 |
| `SHOWREEL.STR` | 18080 | 3011 | 320x240 | 3000 | SCRIPT video 0 |
| `V4.STR` | 2752 | 275 | 320x144 | 265 | video 1 |
| `VORTEX.STR` | 2064 | 205 | 320x144 | 195 | 2 |
| `TWISTER.STR` | 1584 | 157 | 320x144 | 140 | 3 |
| `MESME.STR` | 4480 | 448 | 320x144 | 420 | 4 |
| `WALDO.STR` | 2672 | 267 | 320x144 | 257 | 5 |
| `PYRA.STR` | 2704 | 270 | 320x144 | 250 | 6 |
| `BEATBOX.STR` | 1584 | 158 | 320x144 | 130 | 7 |
| `MAWMAW.STR` | 1920 | 192 | 320x144 | 170 | 8 |
| `DYNAMO.STR` | 1536 | 153 | 320x144 | 140 | 9 |
| `ROACH.STR` | 1344 | 134 | 320x144 | 110 | 10 |
| `TOXIN.STR` | 2064 | 206 | 320x144 | 190 | 11 |
| `PROJECTX.STR` | 2720 | 272 | 320x144 | 200 | 12 |

The rectangles agree with the video sizes: INTRO rects at `0x8008628C` (`{0,0,320,256}`) and `0x80086294` (`{0,48,320,160}`,
centred in 256 lines); SCRIPT builds `{0,8,320,240}` for video 0 and `{0,48,320,144}` otherwise (`0x80087E94..0x80087EC4`).
The table order in SCRIPT is SHOWREEL first then V4, VORTEX, TWISTER, MESME, WALDO, PYRA, BEATBOX, MAWMAW, DYNAMO, ROACH, TOXIN,
PROJECTX = **character index + 1** (CharacterName order, `content-tables.md`). The limits are always below the real frame
count (PROJECTX 200 of 272 is the largest gap), so the last frames of a file are never shown.

## 5. How a key press leaves the attract mode (summary)

| Situation | Key | Effect |
|---|---|---|
| CODELOGO / INTRO movie | Start, L1, R1 or Cross on any pad (`0x4C08`) | next state (INTRO state 3 / 4) |
| Demo race | any button except bits 1-2 (`0xFFF9`) | event 3, state 56, FRONTEND |
| MAIN MENU idle 30 s | any button resets the timer | demo race |

## 6. SCRIPT.BIN: ending text and videos

SCRIPT.BIN (overlay row 8, `0x80084B40`, MNG `SCRIPT.MNG` = one sprite rect chunk (-2) + one chunk 0 of 688 bytes
(font map)) is **not** the intro script: it is the ending / video player.

### 6.1 Callers and parameters

`ScriptRequest(video X, loadFrame, returnRow, returnFade)` stores X in `0x80068A98`:

| Caller | X | Return row | Proof |
|---|---|---|---|
| OPTIONS > PLAY SHOWREEL (`FrontendPlayShowreel` FRONTEND `0x80088200`; also sets state +0xC bit 4 so FRONTEND reopens on OPTIONS, `0x80086F78..0x80086F98`) | 0 | 1 FRONTEND | `0x80088268..0x80088278` |
| MEMOIRS (`0x8008F244`) | `[s1 + 3088]` (selected entry) | 9 MEMOIRS | `0x8008F240..0x8008F248` |
| TRACKSEL `TrackselUnlockAnnounce` `0x8008D2C0`, new-unlock mask value 256 | player 0 character (+0x24 of the state) + 1 | 1 FRONTEND | `0x8008D4B4..0x8008D4CC`; mask 0x100 is raised by `ProgressNewUnlocks` EXE `0x800422D8` for a circuit in 28..31 (?) |

### 6.2 Machine

Context `0x80088D74 = {1, 0x8009A118, rules 0x80088D20, states 0x80088D34}`. Rules: event 0: 0 -> 1, 1 -> 2, 2 -> 3;
event 3: 0 -> 2. States:

| State | tick | draw | exit | Role |
|---|---|---|---|---|
| 0 | `0x800882BC` | - | - | unpacks `SCRIPT.MNG` (`0x8003C570`), `E_80048864(1,0,0,0)`, then **X == 0 -> event 3 (state 2)**, else event 0 (state 1) (`0x800882F4..0x80088320`) |
| 1 | `0x80088334` | `0x80087B6C` | `0x80088374` | `XaPlay("\MANIACS\ENDMUSIC.XA;1", 0, 0, 0)` on the first tick, `XaStop` on exit; the draw function shows the ending text |
| 2 | `0x80087E44` | - | `0x80088394` | plays STR number X from the table at `0x80088EA0` |
| 3 | `0x80088438` | - | - | first tick `OverlayRequest(*0x80068A90, *0x80068A94, 0, 1)` (back to the caller), then `OverlayAdvance` and `0x8003C804` (free MNG) |

Ending text (state 1 draw): pointer table `0x80088DAC`, 5 languages x 12 texts (60 pointers up to `0x80088E98`), index
`language * 12 + (X - 1)` with the language `state + 0x3A4` (`0x80087BD4`); the 12 texts of a language are in character
order V4 .. PROJECT X. Text is word-wrapped at 40 columns (`0x80087C38`), drawn centred by `0x80053780`; a counter at
`0x80088D9C` runs to 450 draws, then a fade (`0x80033FF0(2, 0, 4096, 0)`) and, once it is finished, event 0 prio 4 -> state 2
(`0x80087DB4..0x80087E18`). No button skips the text. Language blocks in the file order: English, French, German,
Spanish, Italian (texts at `0x8008743C`.. down to `0x80084B60`).

Video table `0x80088EA0` = 13 `{name pointer, last frame}` pairs (section 4), end `0x00FFFFFF`.
SHOWREEL (X = 0) skips the ending text and the XA music.

## 7. The menu-script engine (EXE `0x80060468..0x80063000`)

FE.MNG is **not** a menu description. Its data block has three chunks (`mung.data_chunks`): type -2 (89 sprite rects),
type 0 (908 bytes: a 256-entry character -> glyph index map for the font: printable ASCII to sprite 0..44) and type -3
(9 sounds). Screens and items are built by code with the calls below; the text is looked up by index in the EXE
(`TextGet` `0x80052974`: 5 language blocks of CR LF separated lines at EXE `0x80010014`, `0x80011034`, `0x80012379`,
`0x80013595`, `0x800148B4` (pointer list at EXE `0x80010000`), line index = text id; id 0 BACK, 1 MAIN MENU, 6 OPTIONS ...).

### 7.1 Screen object (1104 bytes, heap)

| Offset | Meaning | Proof |
|---|---|---|
| +0x00 | next screen in the global list (head word `0x8006FD8C`) | `MenuScreenCreate` `0x80060B14`, `MenuRefreshTexts` `0x800629CC` |
| +0x04 | owner argument at creation, replaced by the **title string pointer** by `MenuFinish` (`TextGet(res id)`) | `0x800609EC`, `0x80062288..0x8006228C` |
| +0x08 | flags: bits 0-11 resource id (also title text index; 1023 = none), bit 12 vertical (Up/Down) navigation else Left/Right (`MenuSetVertical` `0x800624F4`), bits 13-16 input enables (`MenuSetInputFlags` `0x80062514`; bit 15 = confirm, bit 16 = cancel), bit 17 cursor wraps (`MenuSetWrap` `0x800624D0`), bits 20-25 item count, bits 26-31 default cursor (?) | `0x80061838..0x80061874`, `0x80061A18..0x80061A3C`, `0x800617C8`, `0x800617F4` |
| +0x0C..+0x1F | neighbour screens (+0x0C, +0x10, +0x14, +0x18, zero at creation) and the item ids used when crossing to them (+0x1C..+0x1F, 255 at creation), set by `E_800628E8`, never called for the FRONTEND screens (?) | `0x80060A3C..0x80060A9C`, `0x800628E8..0x8006291C`, input use `0x8006194C..0x80061A00` |
| +0x20 | **parent screen** (`MenuSetParent` `0x800625F0`; also the creation argument a3) | `0x800609FC..0x80060A10`, `0x800625F4` |
| +0x24..+0x2B | 8 bytes, one per player: sub-value of kind-5 items (?) | `0x80061C90` |
| +0x2C..+0x33 | 8 bytes, one per player: **cursor** (item index) | `MenuSetCursor` `0x80062494` |
| +0x34, +0x38, +0x3C, +0x40, +0x44 | screen callbacks (`MenuSetScreenCallbacks` `0x800628C8`): +0x3C is called at the start of `MenuDraw` (`0x80062A30`); +0x38 after the input step (`0x8006217C`); +0x40 with the "moved" flag when a screen change is pending (`0x80062194..0x80062208`); +0x34 and +0x44 in the screen enter step `0x8006157C` (`0x800616A0`, `0x800616DC`). FRONTEND uses them as enter / leave / draw / cancel / extra: SECRET OPTIONS passes `SecretOptionsSyncEnter`, `SecretOptionsSyncLeave`, `0x800890F4`, `0x8008AA1C` (?) | as listed |
| +0x48 | style table pointer (`MenuSetStyle` `0x8006248C`); FRONTEND `0x8008E218 = {0x80087F40, 0x80087FF0, 0x800880D8, 0x80088144, colour 0x01FF0000, -1}`; word 0 is called after each cursor move (`0x80061F20..0x80061F58`), words +8 / +12 on a link / parent transition (`0x80062134..0x80062164`) | as listed |
| +0x4C | creation argument a2 (always 0) | `0x80060A3C` |
| +0x50 + 32 * i | item i (max 32) | `0x80060B8C` |

### 7.2 Item (32 bytes)

| Offset | Meaning |
|---|---|
| +0x00 | text pointer, filled by `MenuFinish` from the text index (`0x800622D4`) |
| +0x04 byte 0 | **item id** (set on the last item by `MenuItemSetup` `0x800623B0`; `MenuFindItem` `0x80062718` searches it) |
| +0x04 bits 8-17 | text index (1023 = none) |
| +0x04 bits 18-20 | **kind**: 1 = back (confirm goes to the parent, `MenuAddBack`); 2 = button / link (confirm calls +28 then follows +8 when it is non-zero, `MenuAddButton`, `MenuAddLink`); 3 = choice (`MenuAddChoice`) or toggle (`MenuAddToggle`, also bit 22); 5 = choice variant (`MenuAddChoiceKind5`, only CHARSEL) |
| +0x04 bits 21-28 | number of choices (choice rows: volumes 11, language 5, minimum racers 7, laps 6) |
| +0x04 bit 29 | wrap the value at the ends (`0x80061FA8`) (?); bit 31 is set by every adder (input from held buttons (?), `0x80061CF4`) |
| +0x08 | link target screen (kind 2) (`MenuSetItemLink` `0x800625F8`) |
| +0x0C | per-player "selectable" mask (255 default; `0` hides: VS TEAMS and VIBRATION are cleared at build time) |
| +0x0D | per-player "enabled" mask (255 usable, 0 greyed; `MenuSetItemEnabled` `0x80062694`) |
| +0x0E..+0x15 | per-player value (8 bytes), initial value = the build argument |
| +0x18 | **draw callback** `(screen, item, player, selected)`, called every frame by `MenuDraw` (`0x80062A9C`) |
| +0x1C | **confirm callback** `(screen, item, player)`, called by `MenuInput` (`0x800620E0`) |

### 7.3 Behaviour

`MenuInput(screen, player, pressed, held)` `0x8006170C` returns the next screen or 0. Masks come from
`MenuSetInputMasks` `0x80062AE4` (stored `0x8006FDA0..0x8006FDB4`); FRONTEND passes up 0x10, down 0x40, left 0x80, right 0x20,
confirm Cross 0x4000, cancel Triangle 0x1000 (`0x80086A60..0x80086A80`). Order: cursor move (skipping items whose +0x0C or
+0x0D bit for the player is clear, `0x80061A04..0x80061BD0`), value change on kind 3 / 5 items, confirm callback (+28), then
the screen change: kind 1 or cancel -> parent (+0x20), kind 2 -> item +8 (pending screen word `0x8006FD98`, `0x80062110`, `0x80062138`).
`FrontendUpdate` stores the returned screen in `0x8008F470` and calls `0x8006157C` (`0x80087AF8..0x80087B0C`).
Screens that are never `current` are not updated; only `0x8008F470` is fed with pad 0.

Adders, all `(screen, ptr, textId, ...)`: `MenuAddChoice` `0x80060B40` (value count, default, wrap flag),
`MenuAddChoiceKind5` `0x80060D28`, `MenuAddToggle` `0x800610EC`, `MenuAddButton` `0x80060F10`, `MenuAddBack` `0x800612C0`,
`MenuAddLink` `0x80061410` (+ target). `MenuFinish` `0x8006224C` must be called last: it turns indices into text pointers.

## 8. FRONTEND menu tree (read from `FrontendBuildScreens` `0x80085394..0x80086B98`)

**Correction.** `frontend.md` section 1 assigned each global handle to the resource id of the **next** screen created
(the handle store sits in the delay slot of the `MenuSetStyle` call, and the following `MenuScreenCreate` delay slot stores the
finished pointer of the previous screen). The table below is the corrected one.

### 8.1 Screens (handle = global that holds the screen pointer)

| Handle | Res / title | Parent | Notes |
|---|---|---|---|
| `0x8008E288` | 1 MAIN MENU | - | current screen at start; demo trigger screen |
| `0x8008E264` | 6 OPTIONS | MAIN MENU | |
| `0x8008E2BC` | 7 GRAPHICS OPTIONS | OPTIONS | |
| `0x8008E268` | 8 SOUND OPTIONS | OPTIONS | |
| `0x8008E26C` | 12 POSITION SCREEN | GRAPHICS OPTIONS | callbacks `0x8008A23C`, `0x8008975C`, `0x80089520`, `OptionScreenPosition` `0x8008A270` |
| `0x8008E270` | 16 GAME OPTIONS | OPTIONS | |
| `0x8008E2C4` | 17 SECRET OPTIONS | OPTIONS | 12 rows, cheat arming screen |
| `0x8008E274` | 77 VIBRATION | OPTIONS | its parent argument is MAIN MENU in the create call, then OPTIONS (`0x80086A0C`) |
| `0x8008E2B0` | 18 PLAYER STATS (profile list) | OPTIONS | 8 profile items ids 44-51 |
| `0x8008E2AC` | 18 PLAYER STATS (hub) | `0x8008E2B0` | |
| `0x8008E2B4` / `0x8008E2A4` / `0x8008E2A8` | 24 TIME TRIAL RECORDS / 25 1P PROGRESS / 26 CHARACTER STATS | `0x8008E2AC` | built by `FE_8008D894`, `FE_8008DE64`, `FE_8008DFC8` |
| `0x8008E2A0` | 232 LOAD GAME | MAIN MENU | memory card slots |
| `0x8008E2C0` | 35 LOAD ... FROM MEMORY CARD? | - | first-run prompt (YES -> LOAD GAME, NO -> MAIN MENU) |
| `0x8008E2B8` | 242 SAVE ... TO MEMORY CARD? | - | YES / NO |
| `0x8008E28C` | 105 OVERWRITE ...? | - | YES callback `0x8008D080`, NO -> `0x8008E2B8` |
| `0x8008E290` | 104 UNFORMATTED ... FORMAT? | - | YES callback `0x8008C098`, NO -> `0x8008E2B8` |
| `0x8008E294` | res 0, text 49 PRESS X BUTTON | - | wait screen (callbacks `0x8008BFA4`, `0x8008C0C0`) |
| `0x8008E2C8`, `0x8008E298`, `0x8008E29C` | res 0 | - | progress screen and two BACK link screens (to `0x8008E2B8`, `0x8008E2A0`) |
| `0x8008E278` | 217 SELECT LANGUAGE | - | horizontal, 5 items ids 0-4 (draw `0x80089BA8`, confirm `0x8008A858`) |

The builder also creates 3 more screens through its sub-builders (rows 24-26 above): 23 FRONTEND screens in all.

### 8.2 Items (id : text -> link or callback)

MAIN MENU: 4 CHALLENGE, 5 TIME-TRIAL, 2 VS, 3 VS TEAMS (all `FrontendStartMode` `0x80084C48`; VS TEAMS is hidden at build time when
fewer than 2 pads are connected, `0x80086A8C..0x80086B28`), 6 OPTIONS -> `0x8008E264`, 7 MEMOIRS (cb `0x800881BC` = overlay
MEMOIRS), 8 LOAD GAME -> `0x8008E2A0`.
OPTIONS: 13 GRAPHICS OPTIONS -> `0x8008E2BC`; 14 SOUND OPTIONS -> `0x8008E268`; 12 VIBRATION -> `0x8008E274` (hidden: +0x0C = 0 at
`0x80086B4C..0x80086B64`); 9 GAME OPTIONS -> `0x8008E270`; **10 SECRET OPTIONS -> `0x8008E2C4`**; 11 PLAYER STATS ->
`0x8008E2B0`; 15 LANGUAGE (choice of 5, `OptionLanguage` `0x8008A168`); 28 PLAY SHOWREEL (cb `0x80088200`); 61 OK (parent).
GRAPHICS OPTIONS: 18 POSITION SCREEN -> `0x8008E26C`; 19 WIDESCREEN (toggle `OptionOnOffRow` `0x8008A2D0`); 61 OK.
SOUND OPTIONS: 21 MUSIC VOLUME (`OptionMusicVolume`), 20 EFFECTS VOLUME (`OptionEffectsVolume`), 22 STEREO (`OptionStereo`), 61 OK.
GAME OPTIONS: 23 MINIMUM RACERS (choice 7, `OptionMinRacers`), 24 LAPS (choice 6, `OptionLaps`), 25 AUTO JUMP (`OptionBit9`),
26 POWER UPS (`OptionBit10`), 61 OK.
SECRET OPTIONS: ids 32..43 = texts 89..100 (toggle cb `0x8008A6DC`), 61 OK; the cursor starts on OK (`0x80085914..0x80085924`).
VIBRATION: 53 VIBRATION (toggle `FrontendPlayerToggleItem`), 62 BACK.
PLAYER STATS list: ids 44-51 (draw `0x8008A710`, confirm `0x8008A834`), 61 OK; hub: 10 1P PROGRESS -> `0x8008E2A4`,
9 TIME TRIAL RECORDS -> `0x8008E2B4`, 61 OK.
LOAD GAME: ids 44-51 (draw `0x8008AD94`, confirm `0x8008BEF0`), 52 LOAD ALL (`0x8008C048`, `0x8008B390`), 62 MAIN MENU (back).
OK items (id 61): draw `MenuDrawRow` `0x8008922C`, confirm `MenuCbGoParent` `0x8008A9C4`.

### 8.3 How SECRET OPTIONS is reached

MAIN MENU > OPTIONS (id 6, link `0x8008E264`) > SECRET OPTIONS (id 10, `MenuAddLink(OPTIONS, 0, 17, 0x8008E2C4)` at
`0x80085DE0`, id set at `0x80085DF4`; parent set by `MenuSetParent` at `0x800869E4`). Nothing hides or greys the item (its +0x0C and
+0x0D bytes stay 255), so the screen can always be opened; its 12 rows are greyed until the earned bit is set (`frontend.md`
section 4). Entering it arms the cheat detector (`FrontendUpdate` `0x80087554..0x80087580`).

## 9. Open questions

1. `0x8003AE04` / `0x8002E598` (called by INTRO state 0 and `FrontendEnter`): reset of the 8 pad state arrays (guess).
2. `E_800488D4(1, 0)` / `E_80048774(3, 1)` around the movies: display mode (24-bit MDEC output) (?); not read.
3. What state +8 bit 23 (30 minutes of menu time) changes in `RaceDraw` `0x800A4300..0x800A4378`.
4. What `0x8004DD5C(0x8008E2F0, ...)` does at the start of the demo, and the roles of the screen callbacks +0x34/+0x38/+0x40/+0x44.
5. The mask value 256 (`TrackselUnlockAnnounce`): raised for circuits 28-31 (`0x800422D8`); whether the video plays only on a
   win in all groups and why the PROJECT X open test is not part of the condition.
6. Where `CODIES.TIM` (EXE string `0x80063FC0`) is used (not in the INTRO flow).
7. Screens 232-related sub-screens (`0x8008E294`, `0x8008E2C8`, `0x8008E298`, `0x8008E29C`): exact role in the card sequence.
8. `SINGLE RACE / TOURNAMENT` (texts 61, 62) and `SELECT MODE` (60) are not created by FRONTEND; they belong to another overlay.
9. CHARACTER STATS (`0x8008E2A8`) is built with parent `0x8008E2AC` but no item links to it: reached by a callback (?).

## Batch 62: the STR player helpers (INTRO, SCRIPT) and the MEMOIRS screen

Counts after this batch (symbols counted by `funcs.py`): INTRO 12 -> 33 of 40 understood, SCRIPT 10 -> 31
of 38, MEMOIRS 6 -> 15 of 19. The rest are false starts or data (listed in 62.4). "(?)" = one reading.

### 62.1 The MDEC / VLC layer is Sony libpress, and SCRIPT carries a byte-identical copy

Strings `MDEC_rest:bad option(%d)`, `MDEC_in_sync`, `MDEC_out_sync`, `%s timeout:` (INTRO `0x80084D20..0x80084D6C`)
and the hardware addresses in the code (MDEC command / status `0x1F801820` / `0x1F801824`, DMA 0 `0x1F801080..88`,
DMA 1 `0x1F801090..98`, DPCR `0x1F8010F0`, pointer words at `0x80088410..0x80088448`) identify the helper block
`0x800859A8..0x800861C0` as the libpress decoder. All of it was compared instruction by instruction (addresses
and big constants normalised) with SCRIPT: all 23 helper pairs have **zero differences**, including the
113-instruction `StrOpen` body. INTRO's `StrPlay` `0x80085274` has no copy: SCRIPT state 2 builds the stream
itself. Pairs INTRO / SCRIPT: `0x80084D70` / `0x80087668`, `0x80084F5C` / `0x80087854`,
`0x80084E20` / `0x80087718`, `0x800855AC` / `0x80088228`, `0x800855B4` / `0x80088230`, `0x800855C4` / `0x80088240`,
`0x80085604` / `0x80088280`, `0x800859A8` / `0x800884B0`, `0x800859D8` / `0x800884E0`, `0x80085D28` / `0x80088830`,
`0x80085D5C` / `0x80088864`, `0x80085DD8` / `0x800888E0`, `0x80085DF8` / `0x80088900`, `0x80085E1C` / `0x80088924`,
`0x80085E40` / `0x80088948`, `0x80085F30` / `0x80088A38`, `0x80085FC0` / `0x80088AC8`, `0x8008604C` / `0x80088B54`,
`0x800860E0` / `0x80088BE8`, `0x80086174` / `0x80088C7C`, `0x8008618C` / `0x80088C94`; plus StrTick (known).

| INTRO address | Name | Role | Proof |
|---|---|---|---|
| `0x80085E40` | `MdecResetMode(mode)` | libpress `MDEC_rest`: 0 = full reset (MDEC control written, DMA 0 / 1 channel registers cleared, then two 32-word tables at `0x80088300`, `0x80088384` pushed through `MdecInStart`), 1 = partial reset, else prints the bad-option string | `0x80085E64..0x80085EBC`, `0x80085EC4..0x80085F10`, `0x80085F14` |
| `0x80085D28` | `DecDCTReset(mode)` | libpress: mode 0 first calls the kernel table entry `0x80055558` (callback reset (?)), then `MdecResetMode` | `0x80085D34..0x80085D48` |
| `0x80085D5C` | `DecDCTin(buf, mode)` | mode bit 0 clears / sets bit 27 of the command word, mode bit 1 sets / clears bit 25, then `MdecInStart(buf, low halfword)` | `0x80085D60..0x80085DC0` |
| `0x80085F30` | `MdecInStart(buf, size)` | `MdecInSync`, DPCR \|= 0x88, MADR = buf + 4, BCR = (size >> 5) << 16 \| 0x20, first word to the MDEC command port, CHCR = 0x01000201 | `0x80085F44..0x80085FA8` |
| `0x80085DD8` / `0x80085FC0` | `DecDCTout` / `MdecOutStart` | the output side, DMA 1 (CHCR 0x01000200), preceded by `MdecOutSync` | `0x80085FD4..0x80086040` |
| `0x8008604C` / `0x800860E0` | `MdecInSync` / `MdecOutSync` | poll MDEC status bit 29 / DMA 1 busy bit, `0x100000` tries, then `MdecTimeout(name)` | `0x8008605C..0x80086070`, `0x80086084..0x800860A4` |
| `0x8008618C` / `0x80086174` | `MdecTimeout` / `MdecStatus` | print `%s timeout:` and dump; read the status register (no caller of `MdecStatus` in the overlay) | `0x8008619C..0x800861A0`, `0x80086178..0x80086184` |
| `0x80085DF8` / `0x80085E1C` | `DecDCTinCallback` / `DecDCToutCallback` | `DMACallback(0 / 1, func)` through the kernel table word `0x8006A9F8` (`0x800555B8`) | `0x80085E00..0x80085E34` |
| `0x800859A8` | `DecDCTvlcSize(n)` | sets the output limit word (n * 2, or 0x00FFFFFF for n <= 1), returns the old one | `0x800859B0..0x800859D4` |
| `0x800859D8` | `DecDCTvlc(bs, buf)` | resumable VLC decoder: lookup tables at `0x80088C50` and `0x80098C50`, escape code `0x7C1F`, end of block `0xFE00`, pads the block to the limit; returns 0 done, 1 = buffer full, state saved by the tail at `0x80085CF4` (a branch target at `0x80085BB4`, not a function) | `0x80085AA8..0x80085CEC`, `0x80085CC4..0x80085CEC` |

### 62.2 The stream layer around it (INTRO names; SCRIPT has the same, prefix `Script`)

Two blocks. **A** = the decode state at `0x80099460` (pointer in `0x80086210`, set by `StrSetCurrent`): +0..+7 rect
`{x, y, w, h}` of the next slice (w = 16, 24 for depth 3), +8 slice count, +10 **slices left**, +12 frame-finished flag
(2), +16 size / 2, +20 / +24 the two decode buffers, +28 buffer index (0 / 1), +44 depth mode (3 = 24-bit), +48 / +52
two display rects. **B** = the file / frame state (pointer in `0x80086214`, block `0x800994A0`): +4 status (1 open, 2
finished, tested by StrTick), +8 decoded frame number, +12 first and +14 last frame (written by `StrSetFrameRange`).

- `StrOutDmaDone` `0x80084D70`, `StrOutDmaDoneFlip` `0x80084E28` (entry `0x80084E20`): the two **MDEC output DMA
  completion callbacks** StrPlay installs with `DecDCToutCallback` (`0x80085380`, `0x800853D8`). Each uploads the
  decoded slice (`0x8004DE84`, rect + buffer), counts +10 down, and either re-arms `DecDCTout` with the next
  buffer and x += w, or sets +12 = 2 and clears the callback (`DecDCToutCallback(0)`, `0x80084E08`). The Flip
  variant also toggles +28 each slice (`xori`, `0x80084E9C`) and, at the end, picks the next rect +48 or +52
  from a display-parity bit (`0x80084F14..0x80084F40`) and calls `0x8005A328` once when the flag `0x80084AA8`
  is set (what that call is: not identified).
- `StrOpen` `0x80084F54` (body `0x80084F5C`): builds the state from the rect and the depth (slice count =
  halfword +56 / 16, width x 3 / 2 for depth 3, +16 = w * h / 2), calls `StrSetFrameRange`, opens the file with
  `E_8002C408`, primes the first frame with `StrVlcAll` and sets B +4 = 1 (read from the identical SCRIPT copy
  `0x80087854..0x80087A10`: `0x8008787C`, `0x80087934`, `0x80087940`, `0x80087960`).
- `StrSetDepth(stream, mode)` `0x800855AC` (StrPlay passes 3, `0x80085368`); `StrSetCurrent(p)` `0x800855B4`;
  `StrVlcAll` `0x800855C4` = `DecDCTvlc` repeated while it returns 1, used by StrOpen (`0x800850F4`) and StrTick
  (`0x80085228`); `StrSetFrameRange(first, last)` `0x80085604` stores +12 / +14 (`0x80085620`, `0x8008562C`).
- Entry layout: the compiler hoists the first load above `addiu sp`: `0x80084E20`, `0x80084F54`, `0x80087718`,
  `0x8008784C`, `0x8008F160`, `0x800877A0` (CHARSEL) are the real entries and `funcs.py` sees a second start 8 bytes
  later. The symbols for `StrOpen`, `ScriptStrOpen` stay on the real entry; `IN_80084E28` / `SC_80087720` sit
  on the second start (rows keep them there, renamed).

### 62.3 MEMOIRS (all addresses MEMOIRS.BIN)

| Address | Role | Proof |
|---|---|---|
| `0x80090770` `MemoirsSetup` | builds the screen: the MNG unpack `0x8003C570(0x80068A80, 0x80090FF4)` (`0x80090798`), `MenuScreenCreate` (`0x800907AC`, no title), style table `0x80090FDC` (`0x800907C4`), vertical off (`0x800907D0`), screen callbacks `0x8008F160` and `0x80090104` (`0x800907F4`), five `MenuAddToggle` + `MenuItemSetup(item, draw 0x8008F030, confirm, id)`: ids 1, 0, 2, 3, 4 with confirm `0x800902B8` except id 2 = `0x80090B6C`; cursor on item 3 (`0x80090908`), sound 3, fade in | `0x80090830..0x80090988` |
| `0x800909AC` `MemoirsUpdate` | overlay update entry (`game-structure.md` row 9): first tick -> setup; then `MenuInput(screen, 0, pressed, held)` with pad 0 unless a fade runs | `0x800909E8..0x80090A28` |
| `0x80090A44` `MemoirsFrame` | overlay draw entry: `MenuDraw`; when not fading and `OverlayAdvance` returns 1: `MenuDestroy`, `SoundStopAll` (`0x8004630C`), `MngUnload` | `0x80090A58..0x80090AA0` |
| `0x8008F168` `MemoirsSelect` (entry `0x8008F160`) | screen callback, skipped while the transition byte `0x80090C16` is non-zero: pressed bit **0x2000** on a character entry (`0x80090C10` > 0) whose ending is unlocked (`0x800433D0(entry - 1) == 1`) = sound 6, fade, `ScriptRequest(video = entry, ?, return row 9, 1)` (video number = entry = character + 1, `intro-script.md` 6.1); else pressed bit **0x1000** = sound 8, fade, `OverlayRequest(1)` = FRONTEND. Bits are the raw pad masks (Circle / Triangle in the standard layout) (?) | `0x8008F18C..0x8008F2E0` |
| `0x8008F030` `MemoirsButtonIcon` | item draw callback: item id 0-4 -> a sprite via the jump table `0x8008EF68`, x = 372 / 400 / 420 / 464 / 484, y 196 (`0x80051F04`); brightness 250 when selected, else 140 on a character entry and 80 on the letter | `0x8008F03C..0x8008F150` |
| `0x8008FAB0` `MemoirsPortraitDraw` | the right-hand picture column: four 64-pixel strips at x = 360, y = 0 / 64 / 128 / 192 (sprite +504), the portrait of the entry (sprite sheet +1456 + 28 * (entry - 1)? see batch 53) at positions from a per-entry (x, y) table copied to the stack, four decoration sprites with flip modes 0-3 (`sw ...,16(sp)` = 0..3), and a final `RectFill` | `0x8008FD6C..0x800900D0`; geometry numbers not decoded |
| `0x80090B6C` | confirm callback of item id 2: sound 8, `OverlayRequest(1, 1, 0, 1)` = FRONTEND, fade out | `0x80090BCC..0x80090BF4` |
| `0x80090AF4` `MemoirsCursorSound` | style-table callback (words `0x80090FDC`, `0x80090FE0`): sound 7 on cursor moves | `0x80090AF4..0x80090B64` |
| `0x80090AB8` `MemoirsMngIndex` | handler in the MNG block `0x80090FEC`: writes n consecutive record pointers (record size at +8) into the table `0x80091018` and returns the end pointer; which chunk type uses it is not checked (?) | `0x80090AB8..0x80090AF0`, word `0x80090FF0` |

The five items are the on-screen buttons of the journal: ids 1 / 4 = previous / next entry, 0 / 3 = page up /
down (`MemoirsInput` events, batch 53), 2 = leave; the pad events reach `MemoirsInput` through the menu engine.

### 62.4 Starts that are not functions (no rows)

- INTRO: `0x800859C8` (branch target in `DecDCTvlcSize`), `0x80085CF4` (branch target in `DecDCTvlc`),
  `0x80084E20` and `0x80084F5C` (the two halves of the hoisted-load entries), `0x80086218` (rule data),
  `0x80098DE0`, `0x80098DE4` (data). SCRIPT: `0x80087718`, `0x80087854` (halves), `0x800884D0`, `0x800887FC`
  (branch targets), `0x80088D20` (rule data), `0x80099A18`, `0x80099A1C` (data). MEMOIRS: `0x8008F160`
  (half), `0x80090608` (the second half of `WordWrapLine`, whose real end is `0x800906C0`), `0x80090C1C`
  (pointer-table data).
- `0x80086174` `MdecStatus` has no caller in INTRO or SCRIPT (leftover library function).

### 62.5 Open questions

- `0x80055558` and `0x8005A328` (called by `DecDCTReset` and the flip callback): not identified (a callback
  reset and a display / vsync call are the guess).
- Which MNG chunk type `MemoirsMngIndex` indexes (sounds or sprite records), and the geometry tables of
  `MemoirsPortraitDraw` (data at `0x8008EF98..0x8008EFC8`).
- Whether the pad bits `0x2000` / `0x1000` in `MemoirsSelect` are Circle / Triangle (raw masks assumed).

## C versions (batch 54)

28 functions of INTRO.BIN, SCRIPT.BIN and MEMOIRS.BIN run in C (`mmr_b54a_run`, `mmr_b54b_run` in `mods/plugins/mmr_decomp_core.c`).
Read while writing them:

- Both overlays hold the same film player at different addresses: one C function serves the two, with a table of addresses.
- `StrTick` / `ScriptStrTick` wait for the picture decoder's interrupt, `StrOpen` / `ScriptStrOpen` for a sector of the CD, `StrPlay`
  calls the latter, and `MemoirsUpdate` can reach a frame wait through a menu item: these six stay original.
- `StrSetFrameRange` writes the control block of the decoder (`0x80086214`, SCRIPT `0x80088D1C`), not the current stream.
- `MemoirsMngIndex` stores one pointer per picture set in the table `0x80091018` and returns the end of the last one.
- A letter page holds 14 lines; a page is added only when text remains, so 14 or 28 lines give no empty page.
