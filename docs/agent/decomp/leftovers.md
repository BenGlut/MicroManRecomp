# Leftovers of the screen overlays (batch 74)

Starts that were not `understood` in RESULTS, MEMOIRS, INTRO, SCRIPT, PRERACE, FRONTEND, CHARSEL, TRACKSEL and TOURNSEL
(82 starts). Each one is classified with its evidence. Classes:

- **real**: a function (entered by a `jal`, a pointer word or a registration) with its own role.
- **body half**: the later start of a function whose first two to four instructions (hoisted loads) sit before `addiu sp`;
  the entry (the `jal` target, the earlier start) carries the symbol. Never a symbol of its own.
- **fragment**: a branch target inside another function (found by scanning every `beq` / `bne` / `blez` / `j` of the segment).
- **data**: words that are not code (tables, rules, lookup tables, BSS).

"(?)" = inferred, not proven. Levels in the last column are the levels proposed by this batch (applied to `symbols.toml` after review);
`-` = not a function. Addresses in the proof column are the ones read in this batch. Method: disassembly of every real
function, call and registration search (`jal`, `lui` / `addiu` pairs, pointer words) in the segment and in the EXE,
branch-target scan, `MngUnpack` tables, and the MEMOIRS.MNG chunk list read with `tools/mung.py`.

Counts (82 starts): real 19 (18 proposed `understood`, 1 stays `described`), body half 27, fragment 19, data 17.

| Overlay | Starts | real | body half | fragment | data |
|---|---|---|---|---|---|
| RESULTS | 12 | 3 | 3 | 5 | 1 |
| MEMOIRS | 5 | 1 | 2 | 1 | 1 |
| INTRO | 7 | 0 | 2 | 2 | 3 |
| SCRIPT | 7 | 0 | 2 | 2 | 3 |
| PRERACE | 12 | 8 | 3 | 0 | 1 |
| FRONTEND | 19 | 4 | 10 | 4 | 1 |
| CHARSEL | 4 | 2 | 1 | 0 | 1 |
| TRACKSEL | 10 | 1 | 3 | 3 | 3 |
| TOURNSEL | 6 | 0 | 1 | 2 | 3 |

## RESULTS.BIN

| Address | Class | Role | Proof | Level |
|---|---|---|---|---|
| `0x800C1BB0` | body half | body of `ResultsCommit` (entry `0x800C1BA8`) | `0x800C1BA8` `lui` / `lw 23056` then `addiu sp` at `0x800C1BB0`; 2 `jal` to `0x800C1BA8`, none to `0x800C1BB0` | - |
| `0x800C1E1C` | body half | body of `ResultsDraw` (entry `0x800C1E14`) | same pattern: `lui` / `lw 21144` at `0x800C1E14-0x800C1E18`; 1 `jal` to `0x800C1E14` | - |
| `0x800C2A18` | body half | body of `ResultsPanelDraw` (entry `0x800C2A10`) | `lui` / `lw 23056` at `0x800C2A10-0x800C2A14`, 1 `jal` to `0x800C2A10` | - |
| `0x800C3054` | real | `ResultsMenuItemDraw`: draw callback of the RESULTS menu items: row from `(item - (screen + 0x50)) >> 5`, selected item in colour 0 with `MenuRowHighlightDraw`, screen title in colour 3, unselected item in colour 1 when its +0x0C byte is set; nothing while the slide offset `0x800C52CC` is not 0 | registered with `MenuItemSetup` (`0x80062390`) at `0x800C4738` (constant `0x800C4720`) and `0x800C48A4` (constant `0x800C4898`); body `0x800C3068-0x800C3240` | understood |
| `0x800C3794` | real | `ResultsRankTeams` (was `ResultsRankPlayers`): VS TEAMS ranking, marks the teams in play (`0x800C52C4`, count `0x800C52C2`), ranks them by the point byte `state +0x364 + team` from the win target down to 0, adds a win to the winning team, fills the row slots from the 3-4 team layout `0x800C530C` or the 2 team layout `0x800C531C` | `jal 0x800C3794` at `0x800C41A4` in the mode 1 (VS TEAMS) branch of `ResultsDecide`; loop `0x800C3848-0x800C391C`, slots `0x800C3924-0x800C39A8` | understood |
| `0x800C39B0` | fragment | the 2-team case of `ResultsRankTeams` (reads layout `0x800C531C`) | `bne` at `0x800C3934` (teams < 3) targets it; `jr ra` of the function at `0x800C39A8` precedes it | - |
| `0x800C3D60` | real | `ResultsRowSlotsFill(n)`: row slot table `0x800C53C0` (x, y per rank slot) from the layout selected by n (7+ `0x800C5324`, 5-6 `0x800C5344`, 3-4 `0x800C535C`, 2 `0x800C536C`, 1 `0x800C5374`) through the rank order table `0x800C53A8` | `jal` at `0x800C41C8` and `0x800C41E8` (`ResultsDecide`, argument = racers `state +4` bits 9-12, or the team count `0x800C52C2` in VS TEAMS); chain `0x800C3D68-0x800C3FF4` | understood |
| `0x800C3DF0` | fragment | n 5-6 case of `ResultsRowSlotsFill` | `bne` at `0x800C3D6C` (n < 7); reads layout `0x800C5344`; ends `jr ra` `0x800C3E6C` | - |
| `0x800C3E74` | fragment | n 3-4 case | `bne` at `0x800C3DF0` (n < 5); reads `0x800C535C` | - |
| `0x800C3EF8` | fragment | n 2 case | `bne` at `0x800C3E74` (n < 3); reads `0x800C536C` | - |
| `0x800C3F7C` | fragment | n 1 case | `bne` at `0x800C3EF8` (n < 2); reads `0x800C5374` | - |
| `0x800C5270` | data | MngUnpack handler table `{0x8003C8FC, ...}`, record and the screen variables up to `0x800C53F8` | first words `0x8003C8FC`, `0x101`, `0x800C53E0`, `0x800C5270`; `lb` references to it are variable reads, no `jal` | - |

## MEMOIRS.BIN

| Address | Class | Role | Proof | Level |
|---|---|---|---|---|
| `0x8008F168` | body half | body of `MemoirsSelect` (entry `0x8008F160`) | `lui` / `lb 3094` at `0x8008F160-0x8008F164`, `addiu sp` at `0x8008F168`; callback pointer, no `jal` | - |
| `0x800902C0` | body half | body of `MemoirsInput` (entry `0x800902B8`) | same pattern | - |
| `0x80090608` | fragment | middle of the loop of `WordWrapLine` (`0x800905A4`, real end `0x800906C0`) | `bne` at `0x800905F8` targets it; first instruction `addu v0,a1,a3`, no frame | - |
| `0x80090AB8` | real | `MemoirsMngIndex`: handler of MNG chunk type 1: stores the payload pointer in slot 0 of the table `0x80091018` and returns the chunk end (slots 1.. would get the chunk end, so the older note "n consecutive record pointers" is wrong; the chunk has count 1) | table `0x80090FEC = {0x8003C8FC, 0x80090AB8}`, record `0x80090FF4` (size byte 2, +8 = table); `MngUnpack` calls `handler(payload, count, header)` (`exe-sweep.md` 2.2); MEMOIRS.MNG has chunks -2 (65), 0 (2), 1 (1 chunk of 948 bytes of plain text), -3 (9); no `lui` / `addiu` / `lw` of `0x80091018..0x80091050` reads the table in MEMOIRS, none in the EXE | understood |
| `0x80090C1C` | data | five language tables of letter line pointers (words `0x80084F2C`, `0x80084F28`, ...) | words are addresses inside the overlay; used by `MemoirsLetterPage` (`intro-script.md` 6.2) | - |

## INTRO.BIN

| Address | Class | Role | Proof | Level |
|---|---|---|---|---|
| `0x80084E28` | body half | body of `StrOutDmaDoneFlip` (entry `0x80084E20`) | `lui` / `lw 25108` at `0x80084E20-0x80084E24`; no `jal` to either start (used as a callback (?)) | - |
| `0x80084F5C` | body half | body of `StrOpen` (entry `0x80084F54`) | `lui` / `lw 25104` at `0x80084F54-0x80084F58`; `jal 0x80084F54` x 1 | - |
| `0x800859C8` | fragment | tail of `DecDCTvlcSize` | `bne` at `0x800859B4` | - |
| `0x80085CF4` | fragment | state-save tail of `DecDCTvlc` | `bne` at `0x80085BB4` | - |
| `0x80086218` | data | rule table of the INTRO state machine (`0x01FF0000`, `0x02FF0100`, ..., end `0xFFFFFFFF`), then states, entry table and the other data up to `0x80098DDF` | context `0x8008627C = {1, 0x800994B0, 0x80086218, 0x8008622C}`, word `0x80086284` points at it | - |
| `0x80098DE0` | data | decoder lookup table words (`0x040E0008` pairs), not code | undecodable words (`regimm`), in the lookup region of `DecDCTvlc` (tables `0x80098C50`) | - |
| `0x80098DE4` | data | same table | same | - |

## SCRIPT.BIN

| Address | Class | Role | Proof | Level |
|---|---|---|---|---|
| `0x80087720` | body half | body of `ScriptStrOutDmaDoneFlip` (entry `0x80087718`) | `lui` / `lw -29412` before `addiu sp` | - |
| `0x80087854` | body half | body of `ScriptStrOpen` (entry `0x8008784C`) | `lui` / `lw -29416`; `jal 0x8008784C` x 1 | - |
| `0x800884D0` | fragment | tail of `ScriptDecDCTvlcSize` | `bne` at `0x800884BC` | - |
| `0x800887FC` | fragment | state-save tail of `ScriptDecDCTvlc` | `bne` at `0x800886BC` | - |
| `0x80088D20` | data | rule table of the SCRIPT state machine (`0x01FF0000`, `0x02FF0003`, ..., end `0xFFFFFFFF`) and the data after it up to `0x80099A17` | word `0x80088D7C` points into it | - |
| `0x80099A18` | data | decoder lookup table words | undecodable words, same as INTRO | - |
| `0x80099A1C` | data | same table | same | - |

## PRERACE.BIN

| Address | Class | Role | Proof | Level |
|---|---|---|---|---|
| `0x800C1EC0` | real | `PreraceInit` (the real entry; the name was on the body half `0x800C1EC8` before this batch and has been moved: `0x800C1EC0` understood, `0x800C1EC8` `PreraceInitBody` described) | `jal 0x800C1EC0` at `0x800C239C`; `0x800C1EC0-0x800C1EC4` load the flag `0x800C85F0` tested by the `bne` at `0x800C1ED4`; `results-prerace.md` (batch 42, init entry) | understood |
| `0x800C2CC0` | body half | body of `PreraceFootstep` (entry `0x800C2CB8`) | `lui` / `lw -32060` (vehicle selector) before `addiu sp` | - |
| `0x800C3624` | real | `PreraceRacerTilt` (was `PreraceRacerSlide`): roll (+72) and pitch (+76) of the walking racer follow targets with the race settings 13 / 14 and 16 / 17, the lean vector is normalised into the model node +18 / +20 / +22; PRERACE counterpart of `RacerModelTilt` | `jal` at `0x800C46D8` with the blend +84; `FixMul` `0x80019CC0`, `VecCross` `0x8001A520`, `VecScale` `0x8001A60C`; settings words +52 / +56 / +64 / +68 of `[0x80065440]` (`large-functions.md` 5); base vector `(0, 0, -4096)` at `0x800C1BE4`; stores `0x800C38B4-0x800C38D4` | understood |
| `0x800C4C28` | real | `PreraceCellRing`: 32-segment ring around the cell centre, gouraud and flat quads, radius from the fade `0x800C8878`; a frame ring around the cell (?) | `jal` at `0x800C60DC` in `PreraceSceneDraw` after the panel; quads `0x800C4E8C` (mode 131) and `0x800C4F18-0x800C4F2C` (code 0x28); loop bound `slti 32` at `0x800C4F74` | understood |
| `0x800C4FB0` | real | `PreraceCellPanel`: flat background quad of a cell, colour (143, 136, 183) towards 192 by the pulse `0x800C8ED4` | `jal` at `0x800C60D0`; `sb` colour bytes `0x800C4FC0-0x800C4FD8`, packet code 40 at `0x800C5104` | understood |
| `0x800C5150` | real | `PreraceBackdrop`: tiled, depth-cued 3-D backdrop of a cell (GTE far colour, DPCS, RTPT, `PreraceQuadG4`); look not seen (?) | `jal` at `0x800C60C4`; `ctc2 $21-$23` `0x800C5488-0x800C5490`, GTE `0x0780010` at `0x800C54CC` / `0x800C54EC`, RTPT `0x0280030` at `0x800C5608` / `0x800C5658`, `jal 0x800C4AF0` at `0x800C56E4` / `0x800C576C` | understood |
| `0x800C5AD0` | real | `PreraceRacerPlace`: inverse of the cell projection, then `RacerSetPosition`; the "no jump" aim is inferred (?) | `jal` at `0x800C6838` (walk-in start); `FixDiv`s `0x800C5B90` / `0x800C5C1C`, `jal 0x80034B88` at `0x800C5C5C` | understood |
| `0x800C626C` | body half | body of `PreraceWorldPass` (entry `0x800C6264`) | `lui` / `lw -32056` before `addiu sp` | - |
| `0x800C6D78` | body half | body of `PreraceSceneWalkInEnd` (entry `0x800C6D70`) | `lui` / `lw 23056` before `addiu sp` | - |
| `0x800C7EB0` | real | `PreraceDriftInit`: 32 random points (12 bytes) at `0x800C8EF0` | `jal` at `0x800C48B0` (`PreraceStageReset`); loop `slti 32` at `0x800C7F74`, `sw` x / y / z `0x800C7F48-0x800C7F70` | understood |
| `0x800C7FA4` | real | `PreraceDriftDraw(recycle)`: moves, fades, projects and draws the 32 points, an ambient point field (?) | `jal` at `0x800C6474` (`PreraceWorldPass`); `addiu -256` at `0x800C7FEC`, bounds 4000 / -5000 at `0x800C8004-0x800C8008`, RTPT `0x800C80E8` | understood |
| `0x800C85F4` | data | rule list `{event 0, from n, any group, to n + 1}` (`0x01FF0000`, `0x02FF0100`, ...) | pointer word `0x800C86C4` points at it; `results-prerace.md` (rule list at 0x800C85F4) | - |

## FRONTEND.BIN

| Address | Class | Role | Proof | Level |
|---|---|---|---|---|
| `0x80085214` | body half | body of `CardBootProbe` (entry `0x8008520C`) | `lui` / `lh -7432` before `addiu sp` | - |
| `0x800870D4` | body half | body of `FrontendFreeScreens` (`0x800870CC`) | `lui` / `lbu -7584` | - |
| `0x80087408` | body half | body of `FrontendBackdropBarsDraw` (`0x80087400`) | `lui` / `lbu -7582` | - |
| `0x80087D18` | body half | body of `FrontendOverlayTick` (`0x80087D10`) | `lui` / `lbu -7584` | - |
| `0x80087E20` | body half | body of `FrontendDraw` (`0x80087E18`) | `lui` / `lw 23060` | - |
| `0x80087F48` | body half | body of `MenuSfxMove` (`0x80087F40`, word 0 of the style table `0x8008E218`) | `lui` / `lw -7420` | - |
| `0x80087FF8` | body half | body of `MenuSfxValue` (`0x80087FF0`, word 1 of the style table) | `lui` / `lw -7412` | - |
| `0x800882B0` | body half | body of `MenuTitleBannerDraw` (`0x800882A8`) | `lui` / `lhu -28072` | - |
| `0x80089284` | real | `FrontendPromptRowDraw`: draw callback of the two choice rows (texts 33 and 34) of the save prompt (screen 242) and the overwrite prompt (screen 105): `MenuRowDraw` at y = 181 + 16 x row | `MenuItemSetup` with this callback at `0x800863C0` and `0x800863EC` (screen 242, confirm `CardSavePromptYes` `0x8008BDF4`, `CardSavePromptNo` `0x8008BE84`) and `0x8008649C` / `0x800864C4` (screen 105); body `0x80089288-0x80089298` | understood |
| `0x8008A710` | real | `FrontendSlotRowDraw`: draw callback of items 44-51 of the PLAYER STATS list: hides a port whose `PadPortType` is 2 (no usable pad (?)), else shows text 239 plus the port label | `MenuItemSetup` ids 44-51 with this callback (`s2 = 0x8008A710`, `0x80085A10`) at `0x80085B84-0x80085C14`; `jal PadPortType` `0x8008A748`, `PadPortLabelByPort` `0x8008A778`, counter `0x8008F496` | understood |
| `0x8008AA98` | real | `CardPanelDraw`: shared panel of the four memory-card prompt screens (rect (94, 19, width - 188, 194), `MenuWindowDraw`, two port sprites); what the sprites show is not read (?) | callers `SavePromptDraw` `0x8008B9F4`, `OverwritePromptDraw` `0x8008BBBC`, `CardMessageDraw` `0x8008BFC0`, `CardFormatProgressDraw` `0x8008C164`; `jal 0x8008840C` at `0x8008AAE8`; `SpriteDraw2D` x 2 at `0x8008AB88` / `0x8008ABA4` | understood |
| `0x8008B0B4` | body half | body of `LoadGameScanAdvance` (`0x8008B0AC`) | `lui` / `lhu -2592` | - |
| `0x8008BED0` | fragment | tail of `CardSavePromptNo` | `bne` at `0x8008BEB4` | - |
| `0x8008C124` | fragment | tail of `CardMessageContinue` | `bne` at `0x8008C108` | - |
| `0x8008C380` | fragment | shared exit of the cases of `CardTitleCharToSjis` | `j` at `0x8008C2EC`, `0x8008C318`, `0x8008C330`, `0x8008C348`, `0x8008C360`, `bne` at `0x8008C300` and `0x8008C370` | - |
| `0x8008C3B0` | fragment | tail of `CardTitleCharToSjis` (second tail after `0x8008C380`) | `bne` at `0x8008C384` | - |
| `0x8008D04C` | body half | body of `CardFormatSlot` (`0x8008D044`) | `lui` / `lh -2056` | - |
| `0x8008D980` | real | `ProgressBoardDraw(x, y)`: board of the 1P PROGRESS screen (sprite table `0x8008E538`, fixed sprite +1960, stretched sprite +1736) | sole `jal` at `0x8008DC98` in `ProgressRowDraw` (x = centre - 72, y = 48); table loop `0x8008DA28-0x8008DAF8`, fixed sprites `0x8008DB38` / `0x8008DB54` | understood |
| `0x8008E218` | data | style table `{0x80087F40, 0x80087FF0, 0x800880D8, 0x80088144, colour 0x01FF0000, -1}` | registered by `MenuSetStyle`; words are function entries (`frontend.md`) | - |

## CHARSEL.BIN

| Address | Class | Role | Proof | Level |
|---|---|---|---|---|
| `0x80086D1C` | real | `CharselDrawLevelBadge(player)`: two level sprites from the record +0x50 (0-4) at the panel; look not seen (?) | `jal` at `0x8008772C` in the per-player draw (`0x80087724-0x8008773C` with the banner, port label); tables `0x8008B344` / `0x8008B350`; skip test `0x80086D44-0x80086D6C` | understood |
| `0x800872CC` | real | `CharselDrawPlayerFrame(player)`: selection frame of the player as a textured quad (`SpriteQuadBuild`), extra sprite for an unavailable character | `jal` at `0x80087748`; quad `0x800874BC`, availability table `0x8008B5E0` read at `0x800873B8-0x800873C4` | understood |
| `0x800877A8` | body half | body of `CharselJoinOnStart` (`0x800877A0`) | `lui` / `lw 23056` before `addiu sp` | - |
| `0x8008B2E8` | data | 12 pairs of cell geometry halfwords (`0x001F0016`, `0x004D0016`, ...) | halfword pairs, no code reference as a call | - |

## TRACKSEL.BIN

| Address | Class | Role | Proof | Level |
|---|---|---|---|---|
| `0x80087E9C` | body half | body of `TrackselTournamentEntryDrawEntry` (`0x80087E94`) | `lui` / `lhu 12448` before `addiu sp` | - |
| `0x800892A4` | real | `TrackselPanelItemDraw`: draw callback of the panel buttons 7 / 8 / 9; guards, slot position, colour and the highlight are read, the time-trial branch is not decoded | `MenuItemSetup` at `0x8008DE84` (`tracksel.md` 58); see the list at the end | described |
| `0x8008D744` | fragment | 2-instruction tail (`jr ra`) of the grid input callback | `bne` at `0x8008D59C` | - |
| `0x8008E914` | body half | body of `TrackselDraw` (`0x8008E90C`) | `lui` / `lhu 2006` before `addiu sp` | - |
| `0x8008F6B8` | body half | body of `TrackselUnlockPictureLoad` (`0x8008F6A8`, four hoisted instructions) | `lw 2168` / `lh 2248` before the frame; no `jal` to `0x8008F6B8` | - |
| `0x80090010` | fragment | register-save tail of `MdecVlcDecode` | `bne` at `0x8008FED0` | - |
| `0x80090078` | fragment | tail of `MdecVlcSizeSet` | `bne` at `0x80090064` | - |
| `0x8009008C` | data | 74132 bytes of data (18533 words, tables) | first words `0xFFFF`, `0x80202020`, `0x80FF2020`; `tracksel.md` 58 | - |
| `0x800A2220` | data | decoder lookup table words | undecodable words | - |
| `0x800A2224` | data | same table | same | - |

## TOURNSEL.BIN

| Address | Class | Role | Proof | Level |
|---|---|---|---|---|
| `0x80086CD0` | body half | body of `TournselProgressDrawEntry` (`0x80086CC8`) | `lui` / `lbu -31559` before `addiu sp` | - |
| `0x80088420` | fragment | register-save tail of `MdecVlcDecode` | `bne` at `0x800882E0` | - |
| `0x80088488` | fragment | tail of `MdecVlcSizeSet` | `bne` at `0x80088474` | - |
| `0x80088498` | data | pointer tables (first words `1`, `0x800876CC`, `0x80087738`, `0x800877A4`), the MngUnpack handler table `0x800884C4` and record `0x800884CC`, then data (72424 bytes) | words are addresses and small constants, no instruction pattern; `tournament.md` | - |
| `0x80099F80` | data | decoder lookup table words | undecodable words | - |
| `0x80099F84` | data | same table | same | - |

## What stays and why

Functions that stay `described`:

- `TrackselPanelItemDraw` `0x800892A4`. Read in this batch: it draws only when `0x800907FC == 0x80090800`, the item byte +0x0C is set and the halfword +30 of
  the 252-byte block at `0x800A28A0 + 252 x panel` is 0 (`0x80089300-0x80089338`); the slot x / y come from `0x800906D0 + 4 x panel`
  (x + 110 with fewer than 5 humans, `0x80089350-0x8008935C`); the colour bytes are copied from `0x80090710` (fewer than 2 humans) or `0x8009070C` (2 or more)
  (`0x80089360-0x80089398`); a selected item draws a 119-wide `RectFill` (`0x80089578`) and its text (`0x80089638`); item 8 calls the
  `TrackselChangeCharacter` widget while the player byte +0x51 is 2 (`0x80089688`), else text 164 (`0x800896A8`). Not decoded: the time-trial branch
  `0x800893C8-0x800894C8`, where the draw routine tests `PlayerButtonsMapped` (`0x8002E0A4`, mask 0x1000) and moves the +0x51 mark and the sub-state
  `0x80090858` from a player to the previous one with another pad id; it changes game state inside a draw callback, and the meaning of the block at `0x800A28A0` (in the overlay data after `0x800A2624`) was not identified. Closing it needs the TRACKSEL input code that writes those bytes.

Proposed `understood` with a weak point (the role is proven by call site and code, the "(?)" part is only the visual or intent):

- `PreraceCellRing`, `PreraceBackdrop`, `PreraceDriftDraw` / `PreraceDriftInit`: the geometry and the call site are proven, what the player sees
  (frame ring, tiled floor, flowing points) is not, no screenshot was available.
- `PreraceRacerPlace`: the inverse projection is proven; "so the racer does not jump" is the guess.
- `CardPanelDraw`, `CharselDrawLevelBadge`, `CharselDrawPlayerFrame`: the sprites they draw (sheet entries 39 and 41, the level icons, frame sprites 219 / 227) were not looked at.
- `FrontendSlotRowDraw`: `PadPortType` 2 reads "neither digital nor analog"; "no pad connected" is inferred.
- `MemoirsMngIndex`: the role is only a registration; the table it fills is never read (exhaustive address scan of MEMOIRS and the EXE), so the
  chunk of plain text it receives is either unused or read through a computed address that was not found.

Not functions, so nothing to understand: the 27 body halves (they only need to stay out of the symbol list; the only inverted pair is `PreraceInit` /
`PreraceInitBody`), the 19 branch-target fragments, and the 17 data blocks. Contents of the data blocks that were not decoded: the body of the INTRO / SCRIPT
machine data after the rule lists (states, entry tables and streams up to `0x80098DDF` / `0x80099A17`), the TRACKSEL data from `0x8009008C` (74132 bytes) and the TOURNSEL data from `0x80088498`
(72424 bytes): they are tables and pictures, not code, and the roles of their fields belong to the functions that read them (`intro-script.md`, `tracksel.md`, `tournament.md`).
