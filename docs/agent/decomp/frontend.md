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
  (`0x80087B28..0x80087B4C`) (attract demo trigger (?)) (corrected: see batch 46 and `intro-script.md` section 3: that is a menu-time counter in ms, bit 23 is read by `RaceDraw` only; the attract demo is 30 s idle on the MAIN MENU and sets bit 22).
- Screens (handle -> resource id; the title text index equals the id where checked). **The handles in this table are shifted by one screen (corrected: see batch 46 "Correction of section 1" below for the right handle per screen; the resource ids and roles stand, except that `0x8008E2A0` is LOAD GAME, not the main menu).**

| Handle | Res | Title / role |
|---|---|---|
| `0x8008E2A0` | 1 | MAIN MENU (text 1); its items are VS, VS TEAMS, CHALLENGE, TIME-TRIAL, OPTIONS... [batch 46: handle `0x8008E288`] |
| `0x8008E2B0` | 6 | OPTIONS (text 6) [batch 46: handle `0x8008E264`] |
| `0x8008E26C` | 7 | GRAPHICS OPTIONS [batch 46: handle `0x8008E2BC`] |
| `0x8008E2BC` | 8 | SOUND OPTIONS (?) [batch 46: handle `0x8008E268`] |
| `0x8008E268` | 16 | GAME OPTIONS [batch 46: handle `0x8008E270`] |
| `0x8008E270` | 17 | SECRET OPTIONS container (its child `0x8008E2C4` holds the 12 secret rows) [batch 46: handle `0x8008E2C4`] |
| `0x8008E2AC` | 18 | PLAYER STATS [batch 46: `0x8008E2B0` list / `0x8008E2AC` hub] (children 24 TIME TRIAL RECORDS, 25 1P PROGRESS, 26 CHARACTER STATS made in `0x8008D8F4`, `0x8008DE64`, `0x8008DFC8`) |
| `0x8008E274` | 77 | per-player toggle screen (`FE_80089A8C`, see 3) [batch 46: handle `0x8008E274`] |
| `0x8008E264` | 232 | LOAD GAME (was "(?)") [batch 46: handle `0x8008E2A0`] |
| `0x8008E288`, `0x8008E28C`, `0x8008E2B8` | 35, 104, 105 | memory card prompts: "LOAD ... FROM MEMORY CARD?", "UNFORMATTED... FORMAT?", "OVERWRITE...?" [batch 46: 35 = `0x8008E2C0`, 242 = `0x8008E2B8`, 105 = `0x8008E28C`, 104 = `0x8008E290`; `0x8008E288` is the MAIN MENU] |
| `0x8008E29C` | 217 | SELECT LANGUAGE [batch 46: handle `0x8008E278`] |
| `0x8008E2C0` | 242 | (?) [batch 46: 242 is the save prompt, handle `0x8008E2B8`] |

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
cleared; `E_8002C0B4(0)`. If state +8 bit 22 is set or the byte `0x8008E261` (corrected in batch 60) (set at the end of this
function, `0x80084F34`) is clear **the next state is PRERACE with `RaceSetup`** (`0x80084EA4..0x80084EBC`,
overlay 3) (a direct start, used by the attract demo; confirmed: see batch 46, bit 22); else the next overlay is **CHARSEL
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
| +0x39F (u8) bit p | per-player toggle of screen res 77 (title text "VIBRATION"); it is **also** the byte `RacerRumble`/`RacerRumbleRaw`/`PadVibrationUpdate` test (`items-triggers.md` called it the voice option before batch 48 corrected it: it is the VIBRATION option) | `0x80089A8C` (`0x80089B2C..0x80089B3C`); `0x80085174` copies it back; conflict of names closed (batch 48) |
| +0x3A0 | analog option bit per player (`racer-physics.md`), written elsewhere | not seen in FRONTEND |
| +0x3A4 | LANGUAGE (text 9, 5 languages) | `0x8008A168`; applied with `E_80052948`, `E_80062920` (`0x80084F9C..0x80084FA4`) |
| +0x3A8 | MUSIC VOLUME (text 14), applied by `E_80045EE4(&state+0x3A8)` | `0x80089F64` |
| +0x3A9 | EFFECTS VOLUME (text 13) | `0x80089E74` |
| +0x3AA | STEREO (text 15), 1 = ON (text 53), 0 = OFF (text 54) | `0x8008A08C` (`0x8008A100..0x8008A10C`) |
| +0x3AC, +0x3AD (s8) | POSITION SCREEN x, y (text 12), applied by `E_80048850(x, y)` | `0x8008A270`, `0x80084F64..0x80084F6C` |
| +0x3AE | on/off row with ON/OFF text: **WIDESCREEN** (GRAPHICS OPTIONS item 19, text 11), no longer "(?)" (corrected: see batch 60 section 4 and the batch 46 tree) | `0x8008A2D0` |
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

`CardSaveWorker` `0x8008B544`, `SaveLoad`, `SaveWriteNew`, `SaveWrite`, the card prompts and the entry
screens are described in `menus-save.md`. New here: the load step in the update loop
(`SaveLoad(0x80065DBC, 1080)` at state 3, `0x800875E0..0x800875EC`) and the three prompt screens
(35, 104, 105). The card menu callbacks `0x8008B9C0`, `0x8008BB44`, `0x8008BFA4`, `0x8008C148`
(registered `0x80086368..0x800866E8`) were not read.

## Open questions

- The full menu tree (FE.MNG items and links); which item opens SECRET OPTIONS and whether it is
  visible without a code.
- Meaning of state `0x8008E284` values 0-3, of screens 232 and 242, and of byte `0x8008E261`.
- Whether +0x39F is vibration or the voice option (two names for one byte): closed, it is the VIBRATION option (corrected: see sound.md batch 48; `RacerVoice` is `RacerRumble`).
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

## Batch 60: FRONTEND.BIN covered (menu callbacks, draw helpers, card screens, player stats)

All addresses FRONTEND.BIN unless noted. "(?)" = one reading. Rows applied to `symbols.toml`.
Result: 84 functions raised to understood (131 starts, 37 -> 121 understood by the tool's counting). **Honest count:** 10 of those
are the two halves of one function (see "Prefix halves"), 4 starts are inner labels or data and are not proposed, so about 111 of
121 real functions; 3 stay described (`0x80089284`, `0x8008AA98`, `0x8008D980`) plus `FrontendSlotRowDraw` (status 2 unproven).

**Prefix halves (tool artefact).** The compiler hoists the first loads of a function above its `addiu sp`, so the tools list two
starts: the entry (the `jal` target, 2 instructions) and the body. Pairs: `0x800870CC/0x800870D4`, `0x80087400/0x80087408`,
`0x80087D10/0x80087D18`, `0x80087E18/0x80087E20`, `0x80087F40/0x80087F48`, `0x80087FF0/0x80087FF8`, `0x800882A8/0x800882B0`,
`0x800891A4/0x800891BC`, `0x8008B0AC/0x8008B0B4`, `0x8008520C/0x80085214` (CardBootProbe). Callers use the entry address; rows name both.
Not proposed (inner labels, never called): `0x8008BED0` (tail of `CardSavePromptNo`), `0x8008C124` (tail of `CardMessageContinue`),
`0x8008C380`, `0x8008C3B0` (tails of `CardTitleCharToSjis`); `0x8008E218` is the style table (data). `0x8008D044` is the entry
half of `CardFormatSlot` `0x8008D04C`.

### 1. Machine and frame (the "5 states")

- The overlay owns one state machine, ctx `0x8008E250 = {1 slot, entries 0x8008EA28, rules 0x8008E228, states 0x8008E230}`; states
  table (`0x8008E230`, rows `{id, update, draw, 0}`): **row 0** `{0, FrontendState0Tick 0x80087DB0, FrontendState0Draw 0x80087DF8}` (waits for the load,
  then `FrontendEnter`, then event `0x80033FF0(1, 1, 0x800)` to leave the row), **row 1** `{0xFFFF, FrontendUpdate 0x80087540, FrontendDraw 0x80087E18}`.
  Overlay hooks (`game-structure.md` table): `0x80087D10` = tick (`StateMachineInit(ctx, 1)` while flag byte `0x8008E260` is 0, then `StateMachineTick`,
  `0x80087D34`, `0x80087D40`), `0x80087D58` = `StateMachineDrawAll` + `StateMachineApply`, then `FrontendFreeScreens` `0x800870CC` when
  `StatePending(0x80068A70, 0) == 4` (`0x80087D84..0x80087D98`; the top-level state 4 = PRERACE, `intro-script.md` section 1).
- **The five-ish states of `0x8008E284`** (card boot, `FrontendUpdate` `0x80087594..0x800875FC`): 0 probe (`CardBootProbe` sets 5, or 2 when
  `GetDirentry` finds the file, `0x8008525C`, `0x8008534C`), 1 "restart probe" (-> 0), 2 -> 3, 3 `SaveLoad(0x80065DBC, 1080)` -> 4, 4 normal, 5 no
  file (also normal: any value above 3 falls to the menu code `0x80087600`). `FrontendDraw` shows the card panel (`FrontendBootCardDraw` `0x800872B4`,
  texts 109, 207) while the value is below 3 (`0x80087E4C`).
- **Correction (flags).** `0x8008E260` = "screens built" (set `0x80087028`, cleared `0x8008729C`, tested `0x80087D14`, `0x800870D0`);
  `0x8008E262` = "leaving" (set at the end of `FrontendStartMode`, `0x80084F34`; cleared in `FrontendEnter`, `0x80086D78`): while set the pad is
  zeroed (`0x80087624`) and the bars retract (`0x80087404`). The byte tested at `0x80084E94` is **`0x8008E261`** (batch 40 wrote `0x8008E2A1`), and the
  branch is the other way round: nonzero -> `RaceSetup` + PRERACE; **zero -> CHARSEL** (`0x80084E9C` `beq ... 0x80084ECC`). Nothing in FRONTEND writes it, so
  the CHARSEL path is the normal one.
- **FrontendUpdate extras** (pad scan `0x800877D4..0x80087848`): counts pads present (`E_8002E6A8`) and connected (`E_8002E6C0`); item 3 VS TEAMS on MAIN MENU
  visible only with 2 or more pads (`0x80087898..0x800878F0`), item 12 VIBRATION on OPTIONS only when some pad answers `E_8002E6C0` (`0x80087850..0x80087898`).
  On the VIBRATION screen all 8 players feed `MenuInput` (`0x80087920..0x800879C8`); on the profile / card list screens the pad of the listed slot does (`0x800879E8..0x80087A44`).
- `FrontendDraw` (`0x80087E20`): skipped in the attract demo (state +8 bit 22); backdrop bars (`0x80087408`); boot card panel; `MenuDraw` of the current screen,
  or on VIBRATION `VibrationScreenDrawStart` plus `MenuDraw` per connected player (`0x80087E94..0x80087EF8`); `OverlayAdvance`, then `FrontendFreeScreens`.

### 2. Screen callback slots (engine `0x800628C8`, `0x8006157C`, `0x8006217C`, `0x80062A30`)

`MenuSetScreenCallbacks(screen, a1, a2, a3, st16, st20)` = +0x34, +0x38, +0x3C, +0x40, +0x44:
**+0x34 enter** (called with the screen, `0x800616F0`), **+0x38 per frame** after the input step (`0x8006218C`), **+0x3C draw-start** (`0x80062A40`),
**+0x40 leave with a flag** (called when a screen change is pending; flag 1 = Triangle cancel or a kind-1 BACK item, 0 = OK / link; `0x800621B8..0x80062208`),
**+0x44** called on the previous current screen when another is entered (`0x800616A0`). Style words (`0x8008E218`): 0 `MenuSfxMove` (cursor, engine `0x80061C1C`, `0x80061F58`),
1 `MenuSfxValue` (after a confirm / value step, `0x80062098`), 2 `MenuSfxSelect` (link), 3 `MenuSfxBack` (parent).
**Consequence: OK keeps changes, BACK or Triangle discards them.** The pairs: enter = backup, leave(flag) = restore:
SOUND / GAME OPTIONS / VIBRATION `OptionsBackupSave` `0x8008A984` -> `OptionsCancelRestore` `0x8008A8EC` (5 words state +0x39C..+0x3AC at `0x8008EA38`);
OPTIONS `LanguageBackupSave` `0x8008A9D4` -> `LanguageCancelRestore` `0x8008A9E8` (language word `0x80065DB0` at `0x8008F498`);
GRAPHICS `GraphicsBackupSave` `0x8008AA50` -> `GraphicsCancelRestore` `0x8008AA64` (widescreen byte +0x3AE at `0x8008F490`);
POSITION SCREEN `PositionScreenEnter` `0x8008A23C` -> `OptionScreenPosition` `0x8008A270` (x, y at `0x8008F492/4`);
SECRET OPTIONS `SecretOptionsSyncEnter` (also saves +0x398 to `0x8008F49C`) -> `SecretOptionsCancelRestore` `0x8008AA1C`.
**`SecretOptionsSyncLeave` `0x8008A61C` is mis-named:** the build passes it as a2 = +0x38 (`0x80085880`, a2 = `0x8008A61C`), so it runs every frame (row -> bit copy); row proposes `SecretOptionsSyncFrame`.

### 3. Option rows (build order read in `FrontendBuildScreens`, text = third argument of the adder, id = `MenuItemSetup` argument)

| Screen | Item id : text | Callback (draw = a1 of `MenuItemSetup`) | Writes |
|---|---|---|---|
| GRAPHICS OPTIONS (res 7) | 18 : 12 POSITION SCREEN (link), **19 : 11 WIDESCREEN**, 61 OK | `OptionOnOffRow` `0x8008A2D0` | state +0x3AE |
| SOUND OPTIONS (8) | 21 : 14 MUSIC VOLUME, 20 : 13 EFFECTS VOLUME, 22 : 15 STEREO | `OptionMusicVolume`, `OptionEffectsVolume`, `OptionStereo` | +0x3A8, +0x3A9, +0x3AA |
| GAME OPTIONS (16) | 23 : 19 MINIMUM RACERS, 24 : 20 LAPS, **25 : 21 AUTO JUMP, 26 : 22 POWER UPS** | `OptionMinRacers`, `OptionLaps`, `OptionAutoJump` `0x8008A49C` (bit 9), `OptionPowerUps` `0x8008A4F4` (bit 10) | +0x39C |
| OPTIONS (6) | 15 : 9 LANGUAGE (choice 5) | `OptionLanguage` | +0x3A4 |
| SELECT LANGUAGE (217) | ids 0-4 | draw `LanguageFlagDraw` `0x80089BA8`, confirm `FrontendLanguageConfirm` | language word `0x80065DB0` |
| VIBRATION (77) | 53 : 77 toggle per player | `FrontendPlayerToggleItem` | state +0x39F bit p |
| SECRET OPTIONS (17) | 32..43 : 89..100 | `SecretOptionRow` `0x8008A6DC` | via `SecretOptionsSyncFrame` -> +0x398 |

Text-to-callback mapping of AUTO JUMP / POWER UPS is now proven (the `MenuItemSetup` follows its `AddToggle` of text 21 / 22, `0x800857AC..0x800857F0`). Bit 10 is read at EXE `0x80029AFC`
(item spawner `0x80029AC8`) and GAME `RacerUpdate` `0x80098528`, `0x80099C7C`, `PauseScreenDraw` `0x8009DB80` (set bit: skips the `(state +4 >> 6 & 7) == 4` test; effect not decoded). No reader of bit 9 found by a scan of `lw/lhu ...,924` in
all segments (?).

### 4. Where the widescreen byte (state +0x3AE = `0x80065DBA`) is set

Only the options menus set it; no other segment stores to it (scan of every `sb/sh/sw` with offset 942 or 23994 in all segments, plus `lui 0x8006`+`0x5DBA`; the EXE has no hit).
1. **FRONTEND: OPTIONS > GRAPHICS OPTIONS > WIDESCREEN** (item id 19, text 11; screen build `0x80085490..0x80085588`): the row's draw callback `OptionOnOffRow` stores the item value of the
   player into state +0x3AE every time the row is drawn (`sb v1,942(v0)` at **`0x8008A2EC`**, value from `item + 0x0E + player`, `0x8008A2D8..0x8008A2E4`). The row's value starts from the state (`OptionsToWidgets`
   `lbu a0,942(a2)` at `0x800850D4`, also `0x80085534`). Entering the screen backs the byte up (`GraphicsBackupSave` `0x8008AA54`), BACK / Triangle restores it (`0x8008AA84`).
2. **GAME.BIN pause menu** (GRAPHICS OPTIONS inside the race): `PauseMenuBuild` copies it to the scratch block `0x800C120A` (`0x8009CCBC`), the row's callback `0x8009D7B8` stores into the copy (`0x8009D938`),
   and the confirm path `0x8009D644` copies it back (`sb t2,942(v0)` at **`0x8009D720`**) (`large-functions.md` section on the pause menu).
3. **Profile load**: `SaveLoad` of profile 0 copies the 20 option bytes (incl. +0x3AE) into state +0x39C.. (`memcard.md`), then `OptionsToWidgets`. The default is 0 (BSS), widescreen OFF.
Consumers: `CameraSetAspect` callers `PreraceInit` `0x800C2194` and GAME `0x800A3030`, `0x8009DA88` (`camera.md`).

### 5. Card screens

Item / screen roles proven in the build and the code: LOAD GAME (res 232): enter `LoadGameScreenEnter` `0x8008BC88`, per-frame `CardSlotPoll` `0x8008B19C`, draw-start `LoadGameScreenDraw` `0x8008ABEC`,
leave `LoadGameScreenLeave` `0x8008BD34`; rows ids 44-51 `LoadGameSlotRowDraw` `0x8008AD94` (selectable only on slot status 3, texts 206-209), 52 LOAD ALL (`LoadAllRowDraw` `0x8008C048`, `CardLoadAllStart`), 62 back
(`LoadGameBackRowDraw` `0x8008C070`). `LoadGameScanAdvance` `0x8008B0AC` (body `0x8008B0B4`; called from `CardSlotSetStatus` and `0x8008B2E4`): after all 8 slots are polled sets `0x8008F5E6`; LOAD ALL is hidden on every call with no slot at status 3.
Save prompt (242): draw `SavePromptDraw` `0x8008B9C0`; overwrite (105): `OverwritePromptDraw` `0x8008BB44` (card removed -> `CardShowResult(-4)`); format-YES (104): `CardFormatYes` `0x8008C098` (worker `0x8008E298` state 0x6F);
wait screen "PRESS X" (`0x8008E294`): `CardMessageDraw` `0x8008BFA4` + `CardMessageContinue` `0x8008C0C0` (next list entry or MAIN MENU); format progress: `CardFormatProgressDraw` `0x8008C148` (text 243 FORMAT OK, countdown
`0x8008E3B4`, then back to the save worker). `CardTitleCharToSjis` `0x8008C2D0` (callers `0x8008CA08`, `0x8008CD98`), `CardSyncResult` `0x8008D018`.

### 6. Player stats (PLAYER STATS list > hub)

- Profile list (res 18, ids 44-51): `ProfileListDrawStart` `0x8008A810`, rows `FrontendSlotRowDraw` / `FrontendSlotSelect` (batch 40/large-functions). Hub (res 18): 10 = 1P PROGRESS, 9 = TIME TRIAL RECORDS.
- TIME TRIAL RECORDS (res 24, `TimeTrialRecordsBuild` `0x8008D894`): enter sets page `0x8008F830` = 9, `TimeTrialRecordsUpdate` pads Up/Down (`0x10`, `0x40`, pad 9 = any) with sound 7 over pages 0..9,
  `TimeTrialRecordsDraw` shows up to 4 panels from the table `0x8008E490 + page*8` (halfword circuit ids, -1 = empty); each `TimeTrialRecordPanelDraw` shows text 79 TIME, the best time of the profile
  record (`profile + 1684 + 8 x circuit`, `0x7FFFFFFF` = none, `0x8008D3F8..0x8008D404`) via `FormatTime`, the vehicle sprite from the byte at +1688, and "CODE : %s" (text 190) from `TimeTrialCodeText`
  `0x8008D0B8` (a scramble of the time text and the entry index (?): looks like the cheat-code / record-code feature, not matched to a decoder).
- 1P PROGRESS (res 25, `ProgressScreenBuild` `0x8008DE64`): one choice item with 3 values drawn by `ProgressRowDraw` `0x8008DB84`: "MODE : %s" with the mode texts from `0x80084C2C` {4 CHALLENGE, 2 VS, 5 TIME-TRIAL}
  and 32 circuit marks from `ProgressAnyCharacter(circuit, profile `0x8008F7F8`, mode from 0x80084C20 {2, 0, 3})` (argument order not proven), group marks for circuits 0..3 (`0x8008DDD8`).
- CHARACTER STATS (res 26, `CharStatsScreenBuild` `0x8008DFC8`): 12 horizontal items (ids 0..11) drawn by `CharStatsPortraitDraw` `0x8008E140` (portrait strip, selected one shows `CharacterName(id)`) and a back row
  (id 12). **No numeric stat is drawn by this overlay**; the screen is created with parent `0x8008E2AC` but no item links to it (confirmed: no `MenuAddLink` target `0x8008E2A8` in the build).

### Open questions

1. `0x8008E261` (the PRERACE / CHARSEL switch in `FrontendStartMode`): who writes it (nothing in FRONTEND does)? Probably another overlay or never.
2. Why TIME TRIAL RECORDS starts on page 9 (`0x8008D96C`), and what the 10 pages of `0x8008E490` hold (circuit order not decoded).
3. `FrontendLanguageConfirm` `0x8008A8C4` sets `0x8008E284` = 1: the card boot sequence then runs again (state 1 -> 0 -> probe -> 2 -> 3 -> `SaveLoad` of profile 0 with the options copy). With a card holding the game file the saved options (including the language) would then overwrite what was just chosen (?): not tested.
4. `0x80089284` (rows at y = 181 + 16 i) and `0x8008AA98` (card panel sprites): no registration found / sprites not read. `FrontendSlotRowDraw`: status 2 of `E_8002E720` still unproven.
5. Effects of POWER UPS (bit 10) and AUTO JUMP (bit 9) in the race; `MenuSetScreenCallbacks` +0x44 users (none registered in the FRONTEND build except the cancel slots above).
6. Caption of MAIN MENU item 3 ("%d - %d PLAYERS" starting at 3, `0x80088BA0`) versus the visibility rule of item 3 (2 pads): both read, not reconciled.

## C versions (batch 52)

53 functions of FRONTEND.BIN run in C (`mmr_b52a_run`, `mmr_b52b_run` in `mods/plugins/mmr_decomp_core.c`): the row, title banner, window,
sparkle, fade bar and flag drawing, the four menu sounds, the option rows and the enter / leave callbacks of the option screens. Read
while writing them:

- `OptionScreenPosition` `0x8008A270` is the leave callback of POSITION SCREEN: with a1 non-zero (cancel) it puts the backup
  `0x8008F492/4` back; the moves themselves are made by `PositionScreenUpdate`.
- `OptionsToWidgets` reads the active feature word +0x398 only, not the earned one (+0x394), and also applies the position and language.
- `MenuDrawRow` spaces the rows 16 pixels apart, 12 on SECRET OPTIONS; newly selected rows spawn 64 sparkles.
- `FrontendFreeScreens` destroys 23 screens and stores each `MenuDestroy` result back in its handle.

## C versions (batch 53)

33 more functions of FRONTEND.BIN run in C (`mmr_b53a_run`, `mmr_b53b_run` in `mods/plugins/mmr_decomp_core.c`): the builders of the main
menu, TIME TRIAL RECORDS, 1P PROGRESS and CHARACTER STATS screens, the drawing of the memory card prompts, and the LOAD GAME and PLAYER
STATS rows. Read while writing them:

- The functions that wait for the memory card, or that its interrupt calls, stay original (`SaveLoad`, `SaveWrite`, the card workers,
  `CardSlotSetStatus`, ...): the C version of a function must not loop until an interrupt.
- `FrontendBootCardDraw` always draws; state 2 or 3 of `0x8008E284` only picks READING instead of CHECKING.
- The page table of the time trial records is `0x8008E490`, four halfwords a page, -1 for an empty place; `0x8008E4F4` is the swap table
  of `TimeTrialCodeText`.
- `CardSavePromptNo` leaves the current screen alone: it moves the list index and puts the load worker in state 0xD2.
