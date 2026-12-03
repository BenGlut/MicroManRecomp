# Front-end menus: mode choice, options, secret options and the cheat codes (read in batch 40)

FRONTEND = overlay table index 1 (`game-structure.md`): update `0x80087540`, draw `0x80087D10`
(`0x80087D58`), code `0x80084C48..0x8008E618`. Base: `menus-save.md` (memory card), `save-data.md`.
"(?)" = one reading, not confirmed. Game state block = EXE `0x80065A0C`; "state +N" = that address + N.
The menu tree itself is **data**: every screen is a menu-script object made from the file
`DATA/FE.MNG` (resource ids below), driven by the engine functions `0x800609A8` (create),
`0x80062390` (register a callback for an item), `0x8006170C` (feed pad input, returns the next screen),
`0x80062718` (find an item). The item lists and links between screens are in FE.MNG and were not
decoded; only the callbacks (code) were read.

## 1. Frame

- `0x80087540` (update): sets the **cheat arming byte** EXE `0x800657CC` = (current screen
  `0x8008F470` == SECRET OPTIONS screen `0x8008E2C4`) (`0x80087550..0x80087580`, section 4); runs the load
  sequence on `0x8008E284` (0: `0x8008520C` initial setup, 1 -> 0, 2 -> 3, 3 -> `SaveLoad(profile 0,
  1080)` then 4, `0x800875B4..0x800875FC`, normal operation from 4; the card menus set it back
  (`0x8008A8C4`)); then for pad 0 only it feeds the pad (`E_8002CF94(0, 0xFFFF)`, Select masked off,
  `0x80087ACC..0x80087AFC`) to the engine `E_8006170C(screen = 0x8008F470, 0, pad, pad)` and keeps the
  returned screen (`0x80087AF8..0x80087B0C`). Player 1 only; a pad-0 `Cross` is the confirm key (the
  engine decides).
- State +0xC bit 2 is set while one of the 10 listed menu screens is current (`0x80087C04..0x80087CD4`).
- Idle timer: state +0x7E0 vs 0x1B773F (about 30 minutes of frames (?)) then state +8 bit 23 is set
  (`0x80087B28..0x80087B4C`) (attract demo trigger (?)).
- Screens (handle -> resource id; the title text index equals the id where checked):

| Handle | Res | Title / role |
|---|---|---|
| `0x8008E2A0` | 1 | MAIN MENU (text 1); its items are VS, VS TEAMS, CHALLENGE, TIME-TRIAL, OPTIONS... |
| `0x8008E2B0` | 6 | OPTIONS (text 6) |
| `0x8008E26C` | 7 | GRAPHICS OPTIONS |
| `0x8008E2BC` | 8 | SOUND OPTIONS (?) |
| `0x8008E268` | 16 | GAME OPTIONS |
| `0x8008E270` | 17 | SECRET OPTIONS container (its child `0x8008E2C4` holds the 12 secret rows) |
| `0x8008E2AC` | 18 | PLAYER STATS (children 24 TIME TRIAL RECORDS, 25 1P PROGRESS, 26 CHARACTER STATS made in `0x8008D8F4`, `0x8008DE64`, `0x8008DFC8`) |
| `0x8008E274` | 77 | per-player toggle screen (`FE_80089A8C`, see 3) |
| `0x8008E264` | 232 | (?) |
| `0x8008E288`, `0x8008E28C`, `0x8008E2B8` | 35, 104, 105 | memory card prompts: "LOAD ... FROM MEMORY CARD?", "UNFORMATTED... FORMAT?", "OVERWRITE...?" |
| `0x8008E29C` | 217 | SELECT LANGUAGE |
| `0x8008E2C0` | 242 | (?) |

## 2. Choosing a mode (VS, VS TEAMS, CHALLENGE, TIME-TRIAL)

`0x80084C48` (called with the item event `a1`; item number = `a1[4]`, `0x80084D7C`):

| item | mode (state bits 6-8) | proof |
|---|---|---|
| 2 | 0 VS | `0x80084D94`, `0x80084DC0` |
| 3 | 1 VS TEAMS (`|= 0x40`) | `0x80084DD8..0x80084DF0` |
| 4 | 2 CHALLENGE (`|= 0x80`) | `0x80084DF4` |
| 5 | 3 TIME-TRIAL (`|= 0xC0`) | `0x80084E10..0x80084E24` |

(the mode bits are cleared with mask -449 first). Then: every pad that is holding `Cross` at that
moment gets record +0x4F = 1 (`0x80084CF4..0x80084D24`), which makes CHARSEL join it automatically
(`charsel.md`); the 37 circuit flag halfwords (state +0x2F0) are cleared (`0x80084D54..0x80084D74`);
state +0x12 = 2 (fresh entry flag for CHARSEL and TRACKSEL), state +0x14 = 0, byte state +0x18 =
the item (`0x80084E4C..0x80084E70`), state +8 low nibble = 15, bit 20 cleared, state +0xC bits 27-28
cleared; `E_8002C0B4(0)`. If state +8 bit 22 is set or the byte `0x8008E2A1` (set at the end of this
function, `0x80084F34`) is clear **the next state is PRERACE with `RaceSetup`** (`0x80084EA4..0x80084EBC`,
overlay 3) (a direct start, used by the attract demo (?)); else the next overlay is **CHARSEL
(5)** with a fade (`0x80084EA0`, `0x80084ED8..0x80084EEC`). State +0xC bits 9-20 are set to 1s (nothing
pending) and bit 0 set (`0x80084EF4..0x80084F18`). The VS sub-menu "SINGLE RACE / TOURNAMENT"
(texts 61, 62) and "SELECT MODE" (60) are FE.MNG items; their effect on TRACKSEL is the tournament
cells (`tracksel.md` section 5).

## 3. Options and where they are stored (state block, saved with the profile: `save-data.md`)

The widget values are loaded from the state by `0x80084F40` (`OptionsToWidgets`, at menu entry) and
written back by the item callbacks. Offsets from state:

| State | What | Callback / proof |
|---|---|---|
| +0x39C (u32) bits 0-3 | MINIMUM RACERS IN VS. MODE (text 19; widget = value - 2) | `0x8008A30C` writes it, `0x80084FC0..0x80084FD0`; read by `RaceSetup` `0x8002F368` (`lhu 924 & 0xF`) |
| +0x39C bits 4-8 | LAPS IN VS. MODE (text 20; widget = value - 1) | `0x8008A3D0` (`& 0x1F`), `0x80084FE8..0x80084FFC` |
| +0x39C bit 9, bit 10 | two on/off rows after those (texts 21 AUTO JUMP, 22 POWER UPS (?)) | `0x8008A49C`, `0x8008A4F4`, `0x80085014..0x80085028` |
| +0x39F (u8) bit p | per-player toggle of screen res 77 (title text "VIBRATION"); it is **also** the byte `RacerRumble`/`RacerRumbleRaw`/`PadVibrationUpdate` test (`items-triggers.md` calls it the voice option) | `0x80089A8C` (`0x80089B2C..0x80089B3C`); `0x80085174` copies it back; conflict of names open |
| +0x3A0 | analog option bit per player (`racer-physics.md`), written elsewhere | not seen in FRONTEND |
| +0x3A4 | LANGUAGE (text 9, 5 languages) | `0x8008A168`; applied with `E_80052948`, `E_80062920` (`0x80084F9C..0x80084FA4`) |
| +0x3A8 | MUSIC VOLUME (text 14), applied by `E_80045EE4(&state+0x3A8)` | `0x80089F64` |
| +0x3A9 | EFFECTS VOLUME (text 13) | `0x80089E74` |
| +0x3AA | STEREO (text 15), 1 = ON (text 53), 0 = OFF (text 54) | `0x8008A08C` (`0x8008A100..0x8008A10C`) |
| +0x3AC, +0x3AD (s8) | POSITION SCREEN x, y (text 12), applied by `E_80048850(x, y)` | `0x8008A270`, `0x80084F64..0x80084F6C` |
| +0x3AE | on/off row with ON/OFF text (WIDESCREEN, text 11 (?)) | `0x8008A2D0` |
| +0x394 / +0x398 (u32) | secret features: earned bits / switched-on bits (`FeatureOn(n)` = both), **not** part of the saved 20 option bytes (`menus-save.md`: +0x39C..+0x3AF) | section 4 |

The first 20 bytes of a save profile are these options (`save-data.md`); +0x394/+0x398 are not
saved, so codes have to be entered again after each boot, while features 8-11 are re-derived from
progress at load (`ProfileApplyFeatures` EXE `0x800439A0`).

## 4. Secret options and the cheat codes

- **Secret screen** `0x8008E2C4`: 12 rows. Row `i` has text **89 + i** (`0x80085898`: `addiu a2,fp,89`)
  and item id 32 + i (`0x800858B0`), all with the toggle callback `0x8008A6DC` (draws ON/OFF through
  `0x800892C4`). Texts: 89 UNLOCK ALL CHARACTERS, 90 UNLOCK ALL TRACKS, 91 INFINITE POWER-UPS, 92 MOTION
  BLUR, 93 SLOW CPUS, 94 TANKS MODE, 95 TOUGH GUYS, 96 ULTIMATE AI, 97 AUSSIE MODE, 98 TURBO VS
  FREEPLAY, 99 NANOMANIACS, 100 SUPER SLIPPY.
- **Feature `n` = row `n`** (the sync loops `0x8008A54C`, `0x8008A61C`, `0x80084F40` use item `32 + n`
  with bit `n`): a row is **enabled** only when bit n of +0x394 (earned) is set
  (`0x8008A58C..0x8008A5A0`: 255 = usable, 0 = greyed); the row's on/off value is copied into bit n of
  +0x398 (`0x8008A5A4..0x8008A5D0`). Known consumers of the bits agree with the names: feature 0
  `CharacterOpen` (`charsel.md`), 1 `CircuitOpen` / `ChallengeGridBuild` (`tracksel.md`), 2 sets every
  human's +0x50 level to 4 (`charsel.md`), 6 harder knock-out and 7 AI speed (`save-data.md`).
- **Progress features 8-11** (AUSSIE MODE, TURBO VS FREEPLAY, NANOMANIACS, SUPER SLIPPY) are earned by
  winning the 1st/2nd/3rd/4th circuit of all 8 groups (`ProfileFeatureEarned` `0x800434F0`, applied by
  `ProfileApplyFeatures` `0x800439A0`: `|= 0x100 / 0x200 / 0x400 / 0x800`, `0x800439D8..0x80043A5C`).
  Their code slots hold a single `0x8` that can never match.
- **Button codes** (cheat detector EXE `0x8002C634`, called every frame from `GameLoop`, pad 0,
  `0x80047560`): works only when the arming byte `0x800657CC` is 1, i.e. **while the SECRET
  OPTIONS screen is current**, and only while **SELECT is held** (`andi v0,v1,1` `0x8002C65C`); Start is ignored
  (`0x8002C658`). Protocol: press one button of the code (pad value exactly Select + that button),
  release it back to Select alone, repeat; when the sequence is complete and the pad is back to
  Select alone the earned bit `1 << i` of code i is set in +0x394 (`0x8002C6B4..0x8002C728`; state
  words at `0x800656D0` (0 idle, 1 matching, 2 key down), `0x800657CD` (position), `0x800657D0` (mask of
  codes still matching)). A wrong button resets (`0x8002C78C..0x8002C7CC`). The table is 12 pointers at EXE
  `0x8006579C`; each code is a list of halfwords `Select | button` ended by 0:

| Code (hold SELECT) | Feature bit / row |
|---|---|
| Up, Down, Left, Down, Right, Down, Cross, Down | 0 UNLOCK ALL CHARACTERS |
| Triangle, Circle, Circle, Triangle, Down, Up, Up, Down | 1 UNLOCK ALL TRACKS |
| Circle, Cross, Triangle, Square, Cross, Left, Cross, Square, Square, Circle, Left, Circle, Up, Triangle | 2 INFINITE POWER-UPS |
| Triangle, Circle, Right, Triangle, Up, Right, Circle, Up, Square | 3 MOTION BLUR |
| Up, Left, Triangle, Right, Triangle, Circle, Triangle, Square, Up, Triangle, Left | 4 SLOW CPUS |
| Down, Up, Square, Triangle, Circle, Triangle, Right, Triangle | 5 TANKS MODE |
| Square, Cross, R1, Circle, Up, Square, Down, Up, Down, Cross, Square | 6 TOUGH GUYS |
| Circle, Up, Triangle, Circle, Left, Triangle, Square, Square, Cross, Down | 7 ULTIMATE AI |

  (pad masks: Up 0x10, Right 0x20, Down 0x40, Left 0x80, R1 0x800, Triangle 0x1000, Circle 0x2000,
  Cross 0x4000, Square 0x8000; the words in the table are those OR 0x0001. The mask-to-name
  mapping is the standard PSX one and was not checked in game.)
- **Modding shortcut:** set `0x80065DA0 |= 0xFFF` (earned) and `0x80065DA4 |= bits` (switched on) from a
  patch, or make the detector always succeed; the screen reaching rule is only `0x800657CC`.
  Other rows stay greyed (255/0 test at `0x8008A58C`) until the earned bit is set.

## 5. Memory card

`MemoryCardMenu` `0x8008B544`, `SaveLoad`, `SaveWriteNew`, `SaveWrite`, the card prompts and the entry
screens are described in `menus-save.md`. New here: the load step in the update loop
(`SaveLoad(0x80065DBC, 1080)` at state 3, `0x800875E0..0x800875EC`) and the three prompt screens
(35, 104, 105). The card menu callbacks `0x8008B9C0`, `0x8008BB44`, `0x8008BFA4`, `0x8008C148`
(registered `0x80086368..0x800866E8`) were not read.

## Open questions

- The full menu tree (FE.MNG items and links); which item opens SECRET OPTIONS and whether it is
  visible without a code.
- Meaning of state `0x8008E284` values 0-3, of screens 232 and 242, and of byte `0x8008E2A1`.
- Whether +0x39F is vibration or the voice option (two names for one byte).
- Mapping of widget items 21, 22 (AUTO JUMP, POWER UPS) to +0x39C bits 9, 10, and what feature
  bit 3 (MOTION BLUR), 4, 5 do in the race (consumers not searched).

## Batch 46 additions: menu tree and corrections

Details and proofs: `intro-script.md` (sections 3, 7, 8). Short version:

- **The menu tree is code, not FE.MNG data.** FE.MNG only holds 89 sprite rects, the font glyph map and 9 sounds.
  Every screen is a 1104-byte object built by `FrontendBuildScreens` `0x80085394` (called once by `FrontendEnter`
  `0x80086D4C`) with the EXE calls `MenuScreenCreate` `0x800609A8`, `MenuAdd*` `0x80060B40..0x80061410`,
  `MenuItemSetup` `0x80062390` (id, draw callback +24, confirm callback +28), `MenuSetParent` `0x800625F0`.
  Layouts: `intro-script.md` 7.1 / 7.2. The title text index is the resource id.
- **Correction of section 1.** The handle table above is shifted by one screen: the handle store sits in the delay slot of
  the next call. Corrected: `0x8008E288` MAIN MENU (res 1, the screen the demo timer and the card prompts return to),
  `0x8008E264` OPTIONS (6), `0x8008E2BC` GRAPHICS OPTIONS (7), `0x8008E268` SOUND OPTIONS (8), `0x8008E26C` POSITION SCREEN (12),
  `0x8008E270` GAME OPTIONS (16), `0x8008E2C4` SECRET OPTIONS (17, as before), `0x8008E274` VIBRATION (77), `0x8008E2B0` /
  `0x8008E2AC` PLAYER STATS list / hub (18), `0x8008E2A0` LOAD GAME (232), `0x8008E2C0` / `0x8008E2B8` / `0x8008E28C` /
  `0x8008E290` the card prompts (35 / 242 / 105 / 104), `0x8008E278` SELECT LANGUAGE (217). `0x8008E2A0` is **not** the main menu.
- **Tree:** MAIN MENU: CHALLENGE (4), TIME-TRIAL (5), VS (2), VS TEAMS (3) -> `FrontendStartMode`; OPTIONS (6); MEMOIRS (7, overlay);
  LOAD GAME (8). OPTIONS: GRAPHICS (13) > POSITION SCREEN (18) + WIDESCREEN (19); SOUND (14); VIBRATION (12, hidden at build);
  GAME OPTIONS (9); **SECRET OPTIONS (10)**; PLAYER STATS (11) > profile list > hub > 1P PROGRESS / TIME TRIAL RECORDS; LANGUAGE (15);
  PLAY SHOWREEL (28 -> SCRIPT video 0); OK (61).
- **SECRET OPTIONS is reached** from MAIN MENU > OPTIONS > item id 10 (`0x80085DE0`), always visible; only its rows are greyed.
- **Attract demo** (the "bit 23" guess in section 1 is wrong): 30 s without any button **on the MAIN MENU** sets state +8 bit 22
  and calls `FrontendStartMode` with item id 2 (`0x80087704..0x800877A8`); `RaceSetup` forces CHALLENGE, 4 AI racers, 15 laps and
  cycles the circuit through `{12, 3, 15, 10}` (EXE `0x80065A08`). Bit 23 is a 30-minute menu-time flag read by `RaceDraw` only.
  See `intro-script.md` section 3.
