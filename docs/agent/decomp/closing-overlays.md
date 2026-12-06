# Closing the overlay starts (batch 75)

Scope: every code start of GAME.BIN, FRONTEND.BIN, TRACKSEL.BIN, TOURNSEL.BIN, CHARSEL.BIN, PRERACE.BIN, RESULTS.BIN, INTRO.BIN, SCRIPT.BIN and MEMOIRS.BIN that `funcs.py list` shows below `understood` (124 starts). Each one was classified as a real function (understood or described), a body half, a fragment / branch target, or data. The earlier sweeps (`game-sweep.md`, `leftovers.md`, `racer-physics.md` batch 73) already did most of the classification; this batch re-checked every start against the code with a pointer / branch / jal scan of each overlay and read the real functions that were still unread. The rows are applied to `symbols.toml` and the non-functions to `tools/re/nonfunc.toml` (batch 75). Rows read as understood but with a guessed role were applied as described, and helpers with no caller in the overlay were checked against the SA / DOB code modules (`tools/re/mngcode.py`), which call most of them.

## Method

* Every start was disassembled with its predecessor. A **body half** is a start 8 to 28 bytes after an entry start, with no `jr ra` between, whose first instruction is `addiu sp` and whose entry holds only hoisted loads; the entry has the callers or the pointer word, the body has none.
* A **branch target** is a start with no `addiu sp` and no jal / pointer word, that a `beq` / `bne` / `j` inside the previous function (or a chained fragment) targets. The scan covered every branch and jump word of the overlay.
* **Data** starts decode as undecodable words (`regimm` 0x040E0008 pairs), rule lists (0x01FF0000...), pointer tables or halfword tables.
* A **real** function has a `jal`, a pointer word or a lui/addiu registration, or is a self-contained leaf ending in its own `jr ra`. Unreferenced ones are reported as such: they may be dead code or be reached through a pointer built at run time (circuit-object modules are not in the overlay image).

## Counts per segment

"Real" is the number of real functions among the starts reviewed here; "understood after" counts them with the functions that were already understood (status of this tree plus this batch); "funcs after" removes the non-functions found here from the function count of `funcs.py status`. The `funcs` column of `funcs.py status` still counts the non-functions until `nonfunc.toml` is filled.

| Segment | Starts reviewed | Real functions | Understood (rows) | Described (rows) | Body halves | Other non-functions | funcs now | funcs after | understood now | understood after |
|---|---|---|---|---|---|---|---|---|---|---|
| GAME.BIN | 53 | 25 | 17 | 8 | 13 | 15 | 606 | 578 | 553 | 570 |
| FRONTEND.BIN | 15 | 0 | 0 | 0 | 10 | 5 | 131 | 116 | 116 | 116 |
| TRACKSEL.BIN | 10 | 1 | 0 | 1 | 3 | 6 | 98 | 89 | 88 | 88 |
| TOURNSEL.BIN | 6 | 0 | 0 | 0 | 1 | 5 | 47 | 41 | 41 | 41 |
| CHARSEL.BIN | 2 | 0 | 0 | 0 | 1 | 1 | 45 | 43 | 43 | 43 |
| PRERACE.BIN | 10 | 5 | 5 | 0 | 4 | 1 | 60 | 55 | 50 | 55 |
| RESULTS.BIN | 9 | 0 | 0 | 0 | 3 | 6 | 37 | 28 | 28 | 28 |
| INTRO.BIN | 7 | 0 | 0 | 0 | 2 | 5 | 40 | 33 | 33 | 33 |
| SCRIPT.BIN | 7 | 0 | 0 | 0 | 2 | 5 | 38 | 31 | 31 | 31 |
| MEMOIRS.BIN | 5 | 1 | 1 | 0 | 2 | 2 | 19 | 15 | 14 | 15 |
| **Total** | 124 | 32 | 23 | 9 | 41 | 51 | 1121 | 1029 | 997 | 1020 |

Body halves keep the level `described` under the name `<Entry>Body` and are not functions; they are counted in "Body halves" only. After this batch every real function of the scope is understood except the 9 described ones listed below (plus whatever else the segments already held at `described`).

## Findings

### GAME.BIN (53 starts: 17 understood, 8 described, 13 body halves, 15 other non-functions)

* The 13 body halves all follow the same pattern and every entry already carries its symbol (no inverted pair in GAME.BIN). `0x80086580` is the body of `HudChallenge` (entry `0x80086570` hoists `lui`, `lh`, `nop`, `mult`; the `mflo` at `0x800865A8` reads that product), so `G_80086580` must not stay a function. `0x80098BE0` follows a 7-instruction hoist of `HudScoreRow`.
* Branch targets and a data table: `0x8009A71C`, `0x8009A9C0`, `0x8009AA10`, `0x8009AE8C`, `0x8009AEF8`, `0x8009B018` are tails of the HUD / screen helpers before them; `0x800B3D28` is a branch target of `RacerChargeLevelCap` (it is **not** a jump-table case: no table word points at it); `0x800B6FD4`, `0x800B6FEC`, `0x800B700C` belong to `RacerAttackRecord`; `0x800B7820`, `0x800B787C`, `0x800B7884` to `GhostIsNewBest`; `0x800BCCF0` is the loop tail of `ObjKind44Spawn`; `0x800BD880` is the bonus-round time limit table (60000, 50000, 40000, 0 ms).
* Three leaf starts that earlier sweeps called fragments are real functions: `0x800BB8DC`, `0x800BB8E4`, `0x800BB8F0` are the three setters of the type 32 scrolling texture object (speed `+116`, enable flag `+120` = 1 or 0, the two fields `ObjKind32Tick` reads), and `0x800BBCAC` zeroes the racer velocity and wanted velocity words. None of the four has a caller in the EXE or in GAME.BIN.
* `RaceAbort` (`0x8009C5D8`) is mis-named: it is the callback registered with `MenuItemSetup` for pause menu items 3 to 6 (`0x8009D110` with item 3, text 33 YES; `0x8009D508` with item 6, the CONTINUE GAME button, text 76). Item 6 only writes result 1 into `0x800BDED0`. Proposed name `PauseMenuItemAction`, level stays `described` because the mapping of items 3, 4, 5 to QUIT / RESTART was not followed.
* The 7 "path / jump helpers" `0x8009414C-0x800944D8` have no caller, pointer or lui/addiu. `0x800944D8` (`AngleStepToward`) and `0x800948C4` (`RacerYawSpinStep`) are fully mechanical and are understood as dead helpers; the other six stay `described` with descriptive neutral names (the three `ObjPathPoint*` ones differ only by the vector (0, 1200, 0), (0, -1400, 0), (0, -3000, 0) rotated by the object matrix and added to a path point).
* Unreferenced but fully read and understood (nine): `ObjKind14SwapA/B`, `RacerInAttackOrRespawnState`, `RacerYawSpinStep`, `AngleStepToward`, the four leaves above. A reader who wants "understood" to mean "used in the shipped game" should treat those nine as dead code, not as proven features.
* `FallEffect1Update` and `Effect64Draw` are reached through the effect tables (words `0x800BEAEC` and `0x800BECF8`). `ObjCreateKind4` / `ObjKind4Tick` are reached through the object type row (words `0x800BFA68` / `0x800BFA70`); type 4 is in no circuit.

### FRONTEND.BIN (15 starts: 10 body halves, 5 other non-functions, 0 real)

Ten body halves with the standard 2-instruction hoist; `0x8008BED0`, `0x8008C124`, `0x8008C380`, `0x8008C3B0` are tails of memory-card helpers; `0x8008E218` is the style table. No real function is left unclassified.

### TRACKSEL.BIN (10 starts: 1 described, 3 body halves, 6 other non-functions)

* Name inversions to fix: the entry `0x80087E94` carries `TrackselTournamentEntryDrawEntry` while the body `0x80087E9C` carries `TrackselTournamentEntryDraw`; the body `0x8008F6B8` carries `TrackselPortraitPictureLoad` while the entry `0x8008F6A8` is `TrackselUnlockPictureLoad` (4 hoisted instructions, no pointer to the body). Proposed: entry `TrackselTournamentEntryDraw`, body `TrackselTournamentEntryDrawBody`; body `TrackselUnlockPictureLoadBody`.
* `TrackselGridInputCbTail` (`0x8008D744`) is the branch target of the `beq` at `0x8008D59C` inside `TrackselRectTween` (it is `jr ra; sh zero,30(t1)`), not a tail of the grid input callback. `MdecRegsSave` (`0x80090010`) and `MdecVlcTail` (`0x80090078`) are branch targets inside `MdecVlcDecode` and `MdecVlcSizeSet`; none of the three should keep a symbol.
* `TrackselPanelItemDraw` (`0x800892A4`) is the one real function that stays `described`: its time-trial branch (`0x800893C8-0x800894C8`) and the 252-byte block at `0x800A28A0` were not decoded.

### TOURNSEL.BIN (6 starts: 1 body half, 5 other non-functions)

`TournselDraw` (`0x80086CD0`) is the body half of `TournselProgressDrawEntry` (`0x80086CC8`, 2 hoisted instructions loading the flag `0x800884B9`). Proposed: entry `TournselProgressDraw`, body `TournselProgressDrawBody`. `MdecRegsSave` and `MdecVlcTail` here are branch targets (`0x800882E0`, `0x80088474`), not functions. The rest is data (72424 bytes at `0x80088498`, decoder table words).

### CHARSEL.BIN (2 starts: 1 body half, 1 data)

`0x800877A8` is the body of `CharselJoinOnStart`; `0x8008B2E8` is a table of 12 cell geometry halfword pairs.

### PRERACE.BIN (10 starts: 5 understood, 4 body halves, 1 data)

`PreraceCellRing`, `PreraceCellPanel`, `PreraceBackdrop`, `PreraceDriftInit`, `PreraceDriftDraw` each have one `jal` and a clear draw or init role, so they are understood; what the player sees (frame ring, tiled backdrop, point field) is marked "(?)" because no screenshot was available. `0x800C85F4` is the rule list, not code.

### RESULTS.BIN (9 starts: 3 body halves, 5 branch targets, 1 data, 0 real)

The five branch targets are the case blocks of `ResultsRankTeams` and the layout selection of `ResultsRowSlotsFill`; `0x800C1E1C` is the body of `ResultsDraw` (entry `0x800C1E14`). `0x800C5270` is the MngUnpack handler table and the screen variables.

### INTRO.BIN and SCRIPT.BIN (7 starts each: 2 body halves, 2 branch targets, 3 data)

The two overlays are twins: `StrOutDmaDoneFlip` / `StrOpen` entries with body halves, the `DecDCTvlcSize` and `DecDCTvlc` tails, the state machine rule table and two words of the decoder lookup table.

### MEMOIRS.BIN (5 starts: 1 understood, 2 body halves, 1 branch target, 1 data)

`MemoirsMngIndex` (`0x80090AB8`) is understood as the chunk type 1 handler (registered by the table `0x80090FEC`); its output table `0x80091018` is never read, so the chunk it stores may be unused. `0x80090608` is the loop middle of `WordWrapLine`; `0x80090C1C` is the five language line tables.

## Rows (levels and names to apply)

Status is `confirmed` unless marked. Bodies are listed with the other rows.

### GAME.BIN

| Address | Name | Level | Status | Evidence |
|---|---|---|---|---|
| `0x80085E00` | `ObjectModulesFreeBody` | described | confirmed | body half of ObjectModulesFree (entry 0x80085DF8): lui/lw 22100 hoisted at 0x80085DF8-0x80085DFC, addiu sp at 0x80085E00; entry called from RaceDraw 0x800A440C; name belongs on the entry |
| `0x80086580` | `HudChallengeBody` | described | confirmed | body half of HudChallenge (entry 0x80086570): lui, lh -28072, nop, mult hoisted at 0x80086570-0x8008657C; mflo at 0x800865A8 reads that mult; body calls HudLapCounter, HudRaceTime, HudRankRow, HudRacerPanel; name belongs on the entry |
| `0x80086828` | `RacerShadowTintUpdate` | understood | confirmed | called by RacerCollide at 0x8008C874; eases racer bytes +0x308..+0x30A (0-96) to 0 (no floor block, trigger 6 or 3), 48 (locomotion 1) or 96 - abs(+0x318 x 96 / 2048); step 1/8 or 1/4; blob shadow reading is a guess (?) |
| `0x8008DCD8` | `TextRollDraw` | understood | confirmed | (reset, font) called by RaceDraw 0x800A4378 inside the state +8 bit 23 block; draws the pointer table 0x800BD8A8 lines scrolling up (y u16 0x800BDA98), returns 1 when nothing was drawn; credits roll reading is a guess (?) |
| `0x8009414C` | `RacerHeadingJumpSet` | described | confirmed | (racer, heading, jump speed, scale): +0x120 = FixMul(+0x11C, scale), heading +0x13E, +0x35C = jump speed, RacerJump, RacerHeadingVector, copies wanted velocity +0x1E0/+0x1E4 to +0x1D4/+0x1D8; no caller, no table word, role unknown |
| `0x800941C0` | `ObjPathYawAhead` | described | confirmed | (racer, obj, out): PathYawGet on the path state at obj +0x4C, PathAdvance by (obj +0x7C >> 12) x 12, PathYawGet again into out, PathAdvance back; racer position is copied to the stack but unused; no caller |
| `0x800942A0` | `ObjPathYawGet` | described | confirmed | (unused, obj, out): thin wrapper PathYawGet(obj +0x4C, out, 0); no caller |
| `0x800942C8` | `ObjPathPointYPlus1200` | described | confirmed | (unused, obj, out): PathYawGet on obj +0x54 into out, then adds MatrixApply((0, 1200, 0), matrix at obj+0x24 +0x5C) to out; no caller |
| `0x80094364` | `ObjPathPointYMinus1400` | described | confirmed | same as ObjPathPointYPlus1200 with the offset (0, -1400, 0); no caller |
| `0x80094400` | `ObjPathPointYMinus3000` | described | confirmed | same as ObjPathPointYPlus1200 with the offset (0, -3000, 0); no caller |
| `0x800944D8` | `AngleStepToward` | understood | confirmed | (u16 cur*, u16 target*, s16 step*): wraps both to 12 bits, re-biases cur within 2048 of target with 0x80062CD0, then cur += step, cur -= step or cur = target; no caller found (dead helper) |
| `0x800948C4` | `RacerYawSpinStep` | understood | confirmed | (racer, scale, interval): every interval ms (ClockNow 1 vs +0x37C) picks one of 8 spin rates from the clock low bits (+-682, +-512, +-341, +-170, scaled by FixMul), stores it in +0x380, and adds it to the yaw +0xEC each call; no caller (dead) |
| `0x80098BE0` | `HudScoreRowBody` | described | confirmed | body half of HudScoreRow (entry 0x80098BC4): 7 instructions (lh, lh, mult) hoisted at 0x80098BC4-0x80098BDC; body reads stack args kept by the entry (lw t5,64(sp) at 0x80098BE8); name belongs on the entry |
| `0x80099A08` | `RaceViewDrawBody` | described | confirmed | body half of RaceViewDraw (entry 0x80099A00): lui/lw 23056 hoisted at 0x80099A00-0x80099A04; entry called from RaceDraw 0x800A41E4; name belongs on the entry |
| `0x80099CE4` | `PickupsDrawBody` | described | confirmed | body half of PickupsDraw (entry 0x80099CDC): lui/lw 21572 hoisted at 0x80099CDC-0x80099CE0; entry called from 0x80099CA8 and PauseScreenDraw 0x8009DBAC; name belongs on the entry |
| `0x8009C5D8` | `PauseMenuItemAction` | described | confirmed | menu item callback (a1 item, +4 = id 3 to 6, a2 slot) registered with MenuItemSetup at 0x8009D110 (id 3, text 33 YES) and 0x8009D508 (id 6, CONTINUE text 76); writes the pause result word 0x800BDED0 (id 6 -> 1, id 4 -> 2, ids 3 and 5 -> 3; read by PauseMenuClose and PauseScreenDraw) and requests state event 3 priority 4 for ids 3 and 5; which id is QUIT or RESTART is not mapped; RaceAbort name is wrong for the id 6 branch |
| `0x8009C854` | `PauseMenuTitleBody` | described | confirmed | body half of PauseMenuTitle (entry 0x8009C84C): lui/lw 4608 hoisted at 0x8009C84C-0x8009C850; entry stored as heading callback by PauseMenuBuild; name belongs on the entry |
| `0x8009C948` | `PauseMenuTitleAlt` | described | guessed | second heading builder like PauseMenuTitle (prefix from 0x800855C0 when 0x80065DB0 == 3, text, DrawText); no caller, no pointer, no lui/addiu |
| `0x8009CAC4` | `PauseOwnerPanelDraw` | understood | confirmed | (rect*): called by PauseScreenDraw 0x8009DD88; picks the racer who paused (state +4 bits 6-8 mode 3 -> state +8 bits, else owner byte 0x800BDED4), OsdSpriteEntry portrait, two SpriteDraw2D, PanelFrameDraw; what the sprites show is not seen (?) |
| `0x8009D644` | `PauseMenuCloseBody` | described | confirmed | body half of PauseMenuClose (entry 0x8009D63C): 2 hoisted instructions at 0x8009D63C; entry called from PauseScreenDraw 0x8009DDAC; name belongs on the entry |
| `0x8009D7B8` | `PauseUpdateBody` | described | confirmed | body half of PauseUpdate (entry 0x8009D7B0): lui/lbu -8489 hoisted at 0x8009D7B0-0x8009D7B4; name belongs on the entry |
| `0x8009FEE0` | `PointWinBannerFan` | understood | confirmed | (blend 0-4096) one call at 0x800A0BC8 in the POINT WIN banner body; byte lerp of the frame colours against table 0x80085678, fan of 32 slices through Sprite3D calls, end call 0x8004AED8 with 258; look not seen (?) |
| `0x800A0420` | `PointWinBannerBandBody` | described | confirmed | body half of PointWinBannerBand (entry 0x800A0418): 2 hoisted instructions; entry has 12 callers inside the banner body; name belongs on the entry |
| `0x800A075C` | `PointWinBannerAnimBody` | described | confirmed | body half of PointWinBannerAnim (entry 0x800A0754): lui/lbu -30052 hoisted at 0x800A0754-0x800A0758; entry called by State50Update 0x800A0DE0; name belongs on the entry |
| `0x800A2F20` | `RacerInAttackOrRespawnState` | understood | confirmed | (racer) returns 1 when the current or pending control state (StateGet on +0x336) is 12, 13, 22 or 55, else 0; same test inlined at 0x800A16B8 of the elimination rule; no caller; 12/13 are attack states, 22 capture, 55 unknown (?) so the name is partly guessed |
| `0x800A5F10` | `Effect64Draw` | understood | confirmed | draw callback of effect 64 (draw table word 0x800BECF8 = 0x800BEBF8 + 4 x 64), attached by circuit-object module DOB 18; 3 passes of textured bands, 12 sectors x 4 rows, UV scroll byte +140, MatrixMul and SphereVisible first; what the player sees is not seen (?) |
| `0x800AAC50` | `FallEffect1Update` | understood | confirmed | (racer, effect) update of effect 1 (update table word 0x800BEAEC = 0x800BEAE8 + 4); stage byte +0x116 steps 0-3 with head scale tweens (819, 6144, 8192, 0), stage 3 ends the effect (+4 = 0), then colour bytes and head size +0x304 (57 or 114, x 1.8 on the jet-ski state 4) |
| `0x800B9398` | `ObjKind7RacerTestBody` | described | confirmed | body half of ObjKind7RacerTest (entry 0x800B9390): lui/lw 23056 hoisted at 0x800B9390-0x800B9394; entry has 1 jal; name belongs on the entry |
| `0x800BA0FC` | `ObjKind14SwapA` | understood | confirmed | (obj) type 14 palette object: if flag +0x5C is set swaps the RGB triples at +13..15 and +16..18 of 4 palette entries (stride 7), clears it, then draws a random wait in the record range +8..+10 (BiosRand) and stores start time +0x4C, wait +0x50; sets +0x5C = 0; no caller (dead code next to ObjKind14Tick) |
| `0x800BA258` | `ObjKind14SwapB` | understood | confirmed | mirror of ObjKind14SwapA that sets +0x5C = 1; no caller (dead code) |
| `0x800BAA14` | `RaceObjType3DrawBody` | described | confirmed | body half of RaceObjType3Draw (entry 0x800BAA0C): lui/lw 23056 hoisted at 0x800BAA0C-0x800BAA10; entry is table word 0x800C049C; name belongs on the entry |
| `0x800BB8DC` | `ObjKind32SpeedSet` | understood | confirmed | (obj, speed): leaf, +116 = speed, the scroll speed read by ObjKind32Tick (0x800BB6A8, adds +116 to the offset +112); no caller found |
| `0x800BB8E4` | `ObjKind32ScrollOn` | understood | confirmed | (obj): leaf, halfword +120 = 1, the enable flag tested by ObjKind32Tick at 0x800BB6B4; no caller found |
| `0x800BB8F0` | `ObjKind32ScrollOff` | understood | confirmed | (obj): leaf, halfword +120 = 0 (stops the scrolling of ObjKind32Tick); no caller found |
| `0x800BBCAC` | `RacerMotionClear` | understood | confirmed | (racer): leaf, zeroes the velocity +0x1D4/+0x1D8/+0x1DC and the wanted velocity +0x1E0/+0x1E4; no caller found |
| `0x800BC4C0` | `ObjCreateKind4` | understood | confirmed | (record) create of circuit object type 4 (table word 0x800BFA68): ModelSlotDescBuild + ModelSlotInstanceCreate from the record slot, ObjectAlloc(4, 76), origin from the model, angles from record +6/+8/+10; type 4 is in no circuit |
| `0x800BC58C` | `ObjKind4Tick` | understood | confirmed | (obj) tick of type 4 (table word 0x800BFA70): angle +56 += 11 per tick, SwayApply on the position, InstanceSetPosition and InstanceSetRotation; type 4 is in no circuit |
| `0x800BCB74` | `ObjKind44TickBody` | described | confirmed | body half of ObjKind44Tick (entry 0x800BCB6C): lui/lw 20340 hoisted at 0x800BCB6C-0x800BCB70; entry is table word 0x800C00B0; name belongs on the entry |

### FRONTEND.BIN

| Address | Name | Level | Status | Evidence |
|---|---|---|---|---|
| `0x80085214` | `CardBootProbeBody` | described | confirmed | body half of CardBootProbe (entry 0x8008520C): 2 hoisted instructions before addiu sp; name belongs on the entry |
| `0x800870D4` | `FrontendFreeScreensBody` | described | confirmed | body half of FrontendFreeScreens (entry 0x800870CC): 2 hoisted instructions before addiu sp; name belongs on the entry |
| `0x80087408` | `FrontendBackdropBarsDrawBody` | described | confirmed | body half of FrontendBackdropBarsDraw (entry 0x80087400): 2 hoisted instructions before addiu sp; name belongs on the entry |
| `0x80087D18` | `FrontendOverlayTickBody` | described | confirmed | body half of FrontendOverlayTick (entry 0x80087D10): 2 hoisted instructions before addiu sp; name belongs on the entry |
| `0x80087E20` | `FrontendDrawBody` | described | confirmed | body half of FrontendDraw (entry 0x80087E18): 2 hoisted instructions before addiu sp; name belongs on the entry |
| `0x80087F48` | `MenuSfxMoveBody` | described | confirmed | body half of MenuSfxMove (entry 0x80087F40): 2 hoisted instructions before addiu sp; name belongs on the entry |
| `0x80087FF8` | `MenuSfxValueBody` | described | confirmed | body half of MenuSfxValue (entry 0x80087FF0): 2 hoisted instructions before addiu sp; name belongs on the entry |
| `0x800882B0` | `MenuTitleBannerDrawBody` | described | confirmed | body half of MenuTitleBannerDraw (entry 0x800882A8): 2 hoisted instructions before addiu sp; name belongs on the entry |
| `0x8008B0B4` | `LoadGameScanAdvanceBody` | described | confirmed | body half of LoadGameScanAdvance (entry 0x8008B0AC): 2 hoisted instructions before addiu sp; name belongs on the entry |
| `0x8008D04C` | `CardFormatSlotBody` | described | confirmed | body half of CardFormatSlot (entry 0x8008D044): 2 hoisted instructions before addiu sp; name belongs on the entry |

### TRACKSEL.BIN

| Address | Name | Level | Status | Evidence |
|---|---|---|---|---|
| `0x80087E9C` | `TrackselTournamentEntryDrawBody` | described | confirmed | body half of TrackselTournamentEntryDraw (now named TrackselTournamentEntryDrawEntry) (entry 0x80087E94): 2 hoisted instructions (lui, lhu 12448) before addiu sp; draw callback of the 10th grid item registered in TrackselBuildScreens; name belongs on the entry |
| `0x800892A4` | `TrackselPanelItemDraw` | described | confirmed | draw callback of the panel buttons 7, 8, 9 (MenuItemSetup at 0x8008DE84): draws only when the block halfword +30 of 0x800A28A0 + 252 x panel is 0, slot x/y from 0x800906D0, colours from 0x80090710 or 0x8009070C, item 8 calls TrackselChangeCharacter while player byte +0x51 is 2; the time-trial branch 0x800893C8-0x800894C8 and the 0x800A28A0 block are not decoded |
| `0x8008E914` | `TrackselDrawBody` | described | confirmed | body half of TrackselDraw (entry 0x8008E90C): 2 hoisted instructions (lui, lhu 2006) before addiu sp; name belongs on the entry |
| `0x8008F6B8` | `TrackselUnlockPictureLoadBody` | described | confirmed | body half of TrackselUnlockPictureLoad (entry 0x8008F6A8): 4 hoisted instructions (lui, lui, lw 2168, lh 2248) before addiu sp; jr-free, no pointer to the body; name belongs on the entry |

### TOURNSEL.BIN

| Address | Name | Level | Status | Evidence |
|---|---|---|---|---|
| `0x80086CD0` | `TournselProgressDrawBody` | described | confirmed | body half of TournselProgressDraw (now named TournselProgressDrawEntry) (entry 0x80086CC8): 2 hoisted instructions (lui, lbu -31559 = flag 0x800884B9) before addiu sp; +0x3C screen callback of the progress screen; name belongs on the entry |

### CHARSEL.BIN

| Address | Name | Level | Status | Evidence |
|---|---|---|---|---|
| `0x800877A8` | `CharselJoinOnStartBody` | described | confirmed | body half of CharselJoinOnStart (entry 0x800877A0): lui/lw 23056 hoisted before addiu sp; name belongs on the entry |

### PRERACE.BIN

| Address | Name | Level | Status | Evidence |
|---|---|---|---|---|
| `0x800C1EC8` | `PreraceInitBody` | described | confirmed | body half of PreraceInit (entry 0x800C1EC0): lui/lw flag 0x800C85F0 hoisted before addiu sp; PreraceInit is the jal target at 0x800C239C; name belongs on the entry |
| `0x800C2CC0` | `PreraceFootstepBody` | described | confirmed | body half of PreraceFootstep (entry 0x800C2CB8): lui/lw -32060 hoisted before addiu sp; name belongs on the entry |
| `0x800C4C28` | `PreraceCellRing` | understood | confirmed | jal at 0x800C60DC in PreraceSceneDraw; 32-segment ring around the cell centre (loop slti 32 at 0x800C4F74), gouraud and flat quads, radius from the fade word 0x800C8878; the look of it is not seen (?) |
| `0x800C4FB0` | `PreraceCellPanel` | understood | confirmed | jal at 0x800C60D0; flat background quad of a cell, colour (143, 136, 183) towards 192 by the pulse word 0x800C8ED4, packet code 40 |
| `0x800C5150` | `PreraceBackdrop` | understood | confirmed | jal at 0x800C60C4; depth-cued tiled backdrop of a cell: GTE far colour ctc2 0x800C5488-0x800C5490, DPCS, RTPT at 0x800C5608, quads through PreraceQuadG4; look not seen (?) |
| `0x800C626C` | `PreraceWorldPassBody` | described | confirmed | body half of PreraceWorldPass (entry 0x800C6264): lui/lw -32056 hoisted before addiu sp; name belongs on the entry |
| `0x800C6D78` | `PreraceSceneWalkInEndBody` | described | confirmed | body half of PreraceSceneWalkInEnd (entry 0x800C6D70): lui/lw 23056 hoisted before addiu sp; name belongs on the entry |
| `0x800C7EB0` | `PreraceDriftInit` | understood | confirmed | jal at 0x800C48B0 in PreraceStageReset; fills 32 random 12-byte points at 0x800C8EF0 (loop slti 32 at 0x800C7F74) |
| `0x800C7FA4` | `PreraceDriftDraw` | understood | confirmed | (recycle) jal at 0x800C6474 in PreraceWorldPass; moves, fades, projects (RTPT 0x800C80E8) and draws the 32 points, recycling a point beyond bounds 4000 / -5000; ambient point field (?) |

### RESULTS.BIN

| Address | Name | Level | Status | Evidence |
|---|---|---|---|---|
| `0x800C1BB0` | `ResultsCommitBody` | described | confirmed | body half of ResultsCommit (entry 0x800C1BA8): lui/lw 23056 hoisted before addiu sp; 2 jal to the entry; name belongs on the entry |
| `0x800C1E1C` | `ResultsDrawBody` | described | confirmed | body half of ResultsDraw (entry 0x800C1E14): lui/lw 21144 hoisted before addiu sp; 1 jal to the entry; name belongs on the entry |
| `0x800C2A18` | `ResultsPanelDrawBody` | described | confirmed | body half of ResultsPanelDraw (entry 0x800C2A10): lui/lw 23056 hoisted before addiu sp; 1 jal to the entry; name belongs on the entry |

### INTRO.BIN

| Address | Name | Level | Status | Evidence |
|---|---|---|---|---|
| `0x80084E28` | `StrOutDmaDoneFlipBody` | described | confirmed | body half of StrOutDmaDoneFlip (entry 0x80084E20): lui/lw 25108 hoisted before addiu sp; entry is a callback address built by lui/addiu at 0x800853D0-0x800853D8; name belongs on the entry |
| `0x80084F5C` | `StrOpenBody` | described | confirmed | body half of StrOpen (entry 0x80084F54): lui/lw 25104 hoisted before addiu sp; entry has 1 jal; name belongs on the entry |

### SCRIPT.BIN

| Address | Name | Level | Status | Evidence |
|---|---|---|---|---|
| `0x80087720` | `ScriptStrOutDmaDoneFlipBody` | described | confirmed | body half of ScriptStrOutDmaDoneFlip (entry 0x80087718): lui/lw -29412 hoisted before addiu sp; callback entry like the INTRO twin; name belongs on the entry |
| `0x80087854` | `ScriptStrOpenBody` | described | confirmed | body half of ScriptStrOpen (entry 0x8008784C): lui/lw -29416 hoisted before addiu sp; entry has 1 jal; name belongs on the entry |

### MEMOIRS.BIN

| Address | Name | Level | Status | Evidence |
|---|---|---|---|---|
| `0x8008F168` | `MemoirsSelectBody` | described | confirmed | body half of MemoirsSelect (entry 0x8008F160): lui/lb 3094 hoisted before addiu sp; entry is a callback pointer; name belongs on the entry |
| `0x800902C0` | `MemoirsInputBody` | described | confirmed | body half of MemoirsInput (entry 0x800902B8): 2 hoisted instructions before addiu sp; entry is a callback pointer; name belongs on the entry |
| `0x80090AB8` | `MemoirsMngIndex` | understood | confirmed | MngUnpack handler of chunk type 1: stores the payload pointer in slot 0 of table 0x80091018 and returns the chunk end; registered by table 0x80090FEC = {0x8003C8FC, 0x80090AB8}; nobody reads the table 0x80091018 (address scan of MEMOIRS and EXE), so the text chunk may be unused |

## Non-functions (not to be named)

Kinds: `body-half` (symbol only on the entry, the body is `<Name>Body` at level `described`), `branch-target` / `fragment` (code of the function before it), `data`. Jump-table cases: none found (the only claim, `0x800B3D28`, is a plain branch target).

### GAME.BIN

| Address | Kind | Evidence |
|---|---|---|
| `0x80085E00` | body-half | entry 0x80085DF8 ObjectModulesFree; lui/lw 22100 hoisted at 0x80085DF8-0x80085DFC, addiu sp at 0x80085E00; entry called from RaceDraw 0x800A440C; no jal or pointer to the body start |
| `0x80086580` | body-half | entry 0x80086570 HudChallenge; lui, lh -28072, nop, mult hoisted at 0x80086570-0x8008657C; mflo at 0x800865A8 reads that mult; body calls HudLapCounter, HudRaceTime, HudRankRow, HudRacerPanel; no jal or pointer to the body start |
| `0x80098BE0` | body-half | entry 0x80098BC4 HudScoreRow; 7 instructions (lh, lh, mult) hoisted at 0x80098BC4-0x80098BDC; body reads stack args kept by the entry (lw t5,64(sp) at 0x80098BE8); no jal or pointer to the body start |
| `0x80099A08` | body-half | entry 0x80099A00 RaceViewDraw; lui/lw 23056 hoisted at 0x80099A00-0x80099A04; entry called from RaceDraw 0x800A41E4; no jal or pointer to the body start |
| `0x80099CE4` | body-half | entry 0x80099CDC PickupsDraw; lui/lw 21572 hoisted at 0x80099CDC-0x80099CE0; entry called from 0x80099CA8 and PauseScreenDraw 0x8009DBAC; no jal or pointer to the body start |
| `0x8009A71C` | branch-target | tail of HudPanelPosition (0x8009A638): a j inside it targets this address, no addiu sp, ends in its own jr ra |
| `0x8009A9C0` | branch-target | tail of ScreenCoverSet (0x8009A9A4): bne at 0x8009A9AC targets it (second sb of the flag word and the lwl/lwr copy of the 4-byte colour) |
| `0x8009AA10` | branch-target | tail of MotionBlurSet (0x8009A9EC): beq at 0x8009A9F0 (argument 0) targets it; it clears the blur state word 0x800BDD58 |
| `0x8009AE8C` | branch-target | tail of HudPanelRect (0x8009AE54): branch at 0x8009AE6C targets it |
| `0x8009AEF8` | branch-target | tail of HudPanelColour (0x8009AEBC): branch at 0x8009AED4 targets it |
| `0x8009B018` | branch-target | tail of OsdSpriteEntry (0x8009AFE4): branch at 0x8009AFF0 targets it; jr ra with v0 = 0 |
| `0x8009C854` | body-half | entry 0x8009C84C PauseMenuTitle; lui/lw 4608 hoisted at 0x8009C84C-0x8009C850; entry stored as heading callback by PauseMenuBuild; no jal or pointer to the body start |
| `0x8009D644` | body-half | entry 0x8009D63C PauseMenuClose; 2 hoisted instructions at 0x8009D63C; entry called from PauseScreenDraw 0x8009DDAC; no jal or pointer to the body start |
| `0x8009D7B8` | body-half | entry 0x8009D7B0 PauseUpdate; lui/lbu -8489 hoisted at 0x8009D7B0-0x8009D7B4; no jal or pointer to the body start |
| `0x800A0420` | body-half | entry 0x800A0418 PointWinBannerBand; 2 hoisted instructions; entry has 12 callers inside the banner body; no jal or pointer to the body start |
| `0x800A075C` | body-half | entry 0x800A0754 PointWinBannerAnim; lui/lbu -30052 hoisted at 0x800A0754-0x800A0758; entry called by State50Update 0x800A0DE0; no jal or pointer to the body start |
| `0x800B3D28` | branch-target | continuation of RacerChargeLevelCap (0x800B3C60) placed after AttackLevelCap3: bne at 0x800B3C7C targets it; no table word points at it |
| `0x800B6FD4` | branch-target | part of RacerAttackRecord (0x800B6FA4): bne at 0x800B6FC4 targets it (index 0-4 into the table at 0x800BF0F8) |
| `0x800B6FEC` | branch-target | part of RacerAttackRecord (0x800B6FA4): beq at 0x800B6FB4 targets it (path when item bit 19 is clear) |
| `0x800B700C` | branch-target | part of RacerAttackRecord (0x800B6FA4): bne at 0x800B6FF8 targets it |
| `0x800B7820` | branch-target | part of GhostIsNewBest (0x800B7804): branch at 0x800B7810 targets it |
| `0x800B787C` | fragment | part of GhostIsNewBest: reached from the fragment 0x800B7820 (branch at 0x800B7850), no frame |
| `0x800B7884` | fragment | part of GhostIsNewBest: reached from the fragment 0x800B7820 (branch at 0x800B7834), no frame |
| `0x800B9398` | body-half | entry 0x800B9390 ObjKind7RacerTest; lui/lw 23056 hoisted at 0x800B9390-0x800B9394; entry has 1 jal; no jal or pointer to the body start |
| `0x800BAA14` | body-half | entry 0x800BAA0C RaceObjType3Draw; lui/lw 23056 hoisted at 0x800BAA0C-0x800BAA10; entry is table word 0x800C049C; no jal or pointer to the body start |
| `0x800BCB74` | body-half | entry 0x800BCB6C ObjKind44Tick; lui/lw 20340 hoisted at 0x800BCB6C-0x800BCB70; entry is table word 0x800C00B0; no jal or pointer to the body start |
| `0x800BCCF0` | branch-target | loop tail of ObjKind44Spawn (0x800BCC54): branch at 0x800BCC98 targets it |
| `0x800BD880` | data | bonus-round time limit table {0xEA60, 0xC350, 0x9C40, 0} = 60000, 50000, 40000, 0 ms; followed by other data words (0x81FFFFFF, 0x81E88000 ...), not code |

### FRONTEND.BIN

| Address | Kind | Evidence |
|---|---|---|
| `0x80085214` | body-half | entry 0x8008520C CardBootProbe; 2 hoisted instructions before addiu sp; no jal or pointer to the body start |
| `0x800870D4` | body-half | entry 0x800870CC FrontendFreeScreens; 2 hoisted instructions before addiu sp; no jal or pointer to the body start |
| `0x80087408` | body-half | entry 0x80087400 FrontendBackdropBarsDraw; 2 hoisted instructions before addiu sp; no jal or pointer to the body start |
| `0x80087D18` | body-half | entry 0x80087D10 FrontendOverlayTick; 2 hoisted instructions before addiu sp; no jal or pointer to the body start |
| `0x80087E20` | body-half | entry 0x80087E18 FrontendDraw; 2 hoisted instructions before addiu sp; no jal or pointer to the body start |
| `0x80087F48` | body-half | entry 0x80087F40 MenuSfxMove; 2 hoisted instructions before addiu sp; no jal or pointer to the body start |
| `0x80087FF8` | body-half | entry 0x80087FF0 MenuSfxValue; 2 hoisted instructions before addiu sp; no jal or pointer to the body start |
| `0x800882B0` | body-half | entry 0x800882A8 MenuTitleBannerDraw; 2 hoisted instructions before addiu sp; no jal or pointer to the body start |
| `0x8008B0B4` | body-half | entry 0x8008B0AC LoadGameScanAdvance; 2 hoisted instructions before addiu sp; no jal or pointer to the body start |
| `0x8008BED0` | branch-target | tail of CardSavePromptNo (0x8008BE84): bne at 0x8008BEB4 targets it |
| `0x8008C124` | branch-target | tail of CardMessageContinue (0x8008C0C0): bne at 0x8008C108 targets it |
| `0x8008C380` | branch-target | shared exit of CardTitleCharToSjis (0x8008C2D0): j at 0x8008C2EC, 0x8008C318, 0x8008C330, 0x8008C348, 0x8008C360 and bne at 0x8008C300, 0x8008C370 target it |
| `0x8008C3B0` | fragment | second tail of CardTitleCharToSjis, reached from the fragment 0x8008C380 (bne at 0x8008C384), no frame |
| `0x8008D04C` | body-half | entry 0x8008D044 CardFormatSlot; 2 hoisted instructions before addiu sp; no jal or pointer to the body start |
| `0x8008E218` | data | style table {0x80087F40, 0x80087FF0, 0x800880D8, 0x80088144, colour 0x01FF0000, -1}: words are function entries registered by MenuSetStyle |

### TRACKSEL.BIN

| Address | Kind | Evidence |
|---|---|---|
| `0x80087E9C` | body-half | entry 0x80087E94 TrackselTournamentEntryDraw (now named TrackselTournamentEntryDrawEntry); 2 hoisted instructions (lui, lhu 12448) before addiu sp; draw callback of the 10th grid item registered in TrackselBuildScreens; no jal or pointer to the body start |
| `0x8008D744` | branch-target | tail of TrackselRectTween (0x8008D4F8): beq at 0x8008D59C targets it; 2 instructions (jr ra, sh zero,30(t1)); not a grid input callback tail |
| `0x8008E914` | body-half | entry 0x8008E90C TrackselDraw; 2 hoisted instructions (lui, lhu 2006) before addiu sp; no jal or pointer to the body start |
| `0x8008F6B8` | body-half | entry 0x8008F6A8 TrackselUnlockPictureLoad; 4 hoisted instructions (lui, lui, lw 2168, lh 2248) before addiu sp; jr-free, no pointer to the body; no jal or pointer to the body start |
| `0x80090010` | branch-target | register-save tail of MdecVlcDecode (0x8008FCF8): bne at 0x8008FED0 targets it; stores a0, a1, v0, v1, t4.. to a save area |
| `0x80090078` | branch-target | tail of MdecVlcSizeSet (0x80090058): bne at 0x80090064 targets it |
| `0x8009008C` | data | 74132 bytes of tables and pictures: first words 0x0000FFFF, 0x80202020, 0x80FF2020 |
| `0x800A2220` | data | decoder lookup table words (0x040E0008 pairs), undecodable as code |
| `0x800A2224` | data | decoder lookup table words, same table as 0x800A2220 |

### TOURNSEL.BIN

| Address | Kind | Evidence |
|---|---|---|
| `0x80086CD0` | body-half | entry 0x80086CC8 TournselProgressDraw (now named TournselProgressDrawEntry); 2 hoisted instructions (lui, lbu -31559 = flag 0x800884B9) before addiu sp; +0x3C screen callback of the progress screen; no jal or pointer to the body start |
| `0x80088420` | branch-target | register-save tail of MdecVlcDecode (0x80088108): bne at 0x800882E0 targets it |
| `0x80088488` | branch-target | tail of MdecVlcSizeSet (0x80088468): bne at 0x80088474 targets it |
| `0x80088498` | data | 72424 bytes: pointer tables (1, 0x800876CC, 0x80087738, ...), MngUnpack handler table, record, then data |
| `0x80099F80` | data | decoder lookup table words (0x040E0008 pairs) |
| `0x80099F84` | data | decoder lookup table words, same table |

### CHARSEL.BIN

| Address | Kind | Evidence |
|---|---|---|
| `0x800877A8` | body-half | entry 0x800877A0 CharselJoinOnStart; lui/lw 23056 hoisted before addiu sp; no jal or pointer to the body start |
| `0x8008B2E8` | data | 12 pairs of cell geometry halfwords (0x001F0016, 0x004D0016, 0x007A0016, 0x00A90016, 0x001F003C ...), no code reference |

### PRERACE.BIN

| Address | Kind | Evidence |
|---|---|---|
| `0x800C1EC8` | body-half | entry 0x800C1EC0 PreraceInit; lui/lw flag 0x800C85F0 hoisted before addiu sp; PreraceInit is the jal target at 0x800C239C; no jal or pointer to the body start |
| `0x800C2CC0` | body-half | entry 0x800C2CB8 PreraceFootstep; lui/lw -32060 hoisted before addiu sp; no jal or pointer to the body start |
| `0x800C626C` | body-half | entry 0x800C6264 PreraceWorldPass; lui/lw -32056 hoisted before addiu sp; no jal or pointer to the body start |
| `0x800C6D78` | body-half | entry 0x800C6D70 PreraceSceneWalkInEnd; lui/lw 23056 hoisted before addiu sp; no jal or pointer to the body start |
| `0x800C85F4` | data | rule list {event 0, from n, any group, to n + 1} (0x01FF0000, 0x02FF0100, ...); pointer word 0x800C86C4 points at it |

### RESULTS.BIN

| Address | Kind | Evidence |
|---|---|---|
| `0x800C1BB0` | body-half | entry 0x800C1BA8 ResultsCommit; lui/lw 23056 hoisted before addiu sp; 2 jal to the entry; no jal or pointer to the body start |
| `0x800C1E1C` | body-half | entry 0x800C1E14 ResultsDraw; lui/lw 21144 hoisted before addiu sp; 1 jal to the entry; no jal or pointer to the body start |
| `0x800C2A18` | body-half | entry 0x800C2A10 ResultsPanelDraw; lui/lw 23056 hoisted before addiu sp; 1 jal to the entry; no jal or pointer to the body start |
| `0x800C39B0` | branch-target | 2-team case of ResultsRankTeams (0x800C3794): bne at 0x800C3934 (teams < 3) targets it; reads layout 0x800C531C |
| `0x800C3DF0` | branch-target | n 5-6 case of ResultsRowSlotsFill (0x800C3D60): bne at 0x800C3D6C targets it; reads layout 0x800C5344 |
| `0x800C3E74` | branch-target | n 3-4 case of ResultsRowSlotsFill: bne at 0x800C3DF0 (n < 5) targets it; reads layout 0x800C535C |
| `0x800C3EF8` | branch-target | n 2 case of ResultsRowSlotsFill: bne at 0x800C3E74 (n < 3) targets it; reads layout 0x800C536C |
| `0x800C3F7C` | branch-target | n 1 case of ResultsRowSlotsFill: bne at 0x800C3EF8 (n < 2) targets it; reads layout 0x800C5374 |
| `0x800C5270` | data | MngUnpack handler table (0x8003C8FC, 0x101, 0x800C53E0, 0x800C5270 ...), record and screen variables up to 0x800C53F8; word 0x800C527C points into it |

### INTRO.BIN

| Address | Kind | Evidence |
|---|---|---|
| `0x80084E28` | body-half | entry 0x80084E20 StrOutDmaDoneFlip; lui/lw 25108 hoisted before addiu sp; entry is a callback address built by lui/addiu at 0x800853D0-0x800853D8; no jal or pointer to the body start |
| `0x80084F5C` | body-half | entry 0x80084F54 StrOpen; lui/lw 25104 hoisted before addiu sp; entry has 1 jal; no jal or pointer to the body start |
| `0x800859C8` | branch-target | tail of DecDCTvlcSize (0x800859A8): bne at 0x800859B4 targets it |
| `0x80085CF4` | branch-target | state-save tail of DecDCTvlc (0x800859D8): bne at 0x80085BB4 targets it |
| `0x80086218` | data | rule table of the INTRO state machine (0x01FF0000, 0x02FF0100, ..., end 0xFFFFFFFF) then states and streams up to 0x80098DDF; word 0x80086284 points at it |
| `0x80098DE0` | data | decoder lookup table words (0x040E0008 pairs), undecodable as code |
| `0x80098DE4` | data | decoder lookup table words, same table |

### SCRIPT.BIN

| Address | Kind | Evidence |
|---|---|---|
| `0x80087720` | body-half | entry 0x80087718 ScriptStrOutDmaDoneFlip; lui/lw -29412 hoisted before addiu sp; callback entry like the INTRO twin; no jal or pointer to the body start |
| `0x80087854` | body-half | entry 0x8008784C ScriptStrOpen; lui/lw -29416 hoisted before addiu sp; entry has 1 jal; no jal or pointer to the body start |
| `0x800884D0` | branch-target | tail of ScriptDecDCTvlcSize (0x800884B0): bne at 0x800884BC targets it |
| `0x800887FC` | branch-target | state-save tail of ScriptDecDCTvlc (0x800884E0): bne at 0x800886BC targets it |
| `0x80088D20` | data | rule table of the SCRIPT state machine (0x01FF0000, 0x02FF0003, ..., end 0xFFFFFFFF) then data to 0x80099A17; word 0x80088D7C points at it |
| `0x80099A18` | data | decoder lookup table words (0x040E0008 pairs) |
| `0x80099A1C` | data | decoder lookup table words, same table |

### MEMOIRS.BIN

| Address | Kind | Evidence |
|---|---|---|
| `0x8008F168` | body-half | entry 0x8008F160 MemoirsSelect; lui/lb 3094 hoisted before addiu sp; entry is a callback pointer; no jal or pointer to the body start |
| `0x800902C0` | body-half | entry 0x800902B8 MemoirsInput; 2 hoisted instructions before addiu sp; entry is a callback pointer; no jal or pointer to the body start |
| `0x80090608` | branch-target | middle of the loop of WordWrapLine (0x800905A4): bne at 0x800905F8 targets it; no frame |
| `0x80090C1C` | data | five language tables of letter line pointers (words 0x80084F2C, 0x80084F28, ...), read by MemoirsLetterPage |

## Renames proposed

| Address | Old name | New name | Proof |
|---|---|---|---|
| GAME.BIN `0x8009C5D8` | `RaceAbort` | `PauseMenuItemAction` | registered with `MenuItemSetup` at `0x8009D110` (item 3, text 33) and `0x8009D508` (item 6, CONTINUE text 76); item 6 writes result 1 (continue) into `0x800BDED0`, so it cannot be an abort |
| GAME.BIN `0x80086580` | `G_80086580` | `HudChallengeBody (not a function)` | entry `0x80086570` hoists lui, lh, nop, mult; mflo at `0x800865A8` reads it |
| TRACKSEL.BIN `0x80087E94` | `TrackselTournamentEntryDrawEntry` | `TrackselTournamentEntryDraw` | real start (jal / registration target); `0x80087E9C` is the body half |
| TRACKSEL.BIN `0x80087E9C` | `TrackselTournamentEntryDraw` | `TrackselTournamentEntryDrawBody` | body half, `addiu sp` at its first instruction, no pointer to it |
| TRACKSEL.BIN `0x8008F6B8` | `TrackselPortraitPictureLoad` | `TrackselUnlockPictureLoadBody` | 4 hoisted instructions at `0x8008F6A8-0x8008F6B4` of `TrackselUnlockPictureLoad`; no pointer to `0x8008F6B8` |
| TRACKSEL.BIN `0x8008D744` | `TrackselGridInputCbTail` | `(no symbol)` | branch target of `0x8008D59C` inside `TrackselRectTween` |
| TRACKSEL.BIN `0x80090010`, `0x80090078` | `MdecRegsSave, MdecVlcTail` | `(no symbol)` | branch targets of `0x8008FED0` (MdecVlcDecode) and `0x80090064` (MdecVlcSizeSet) |
| TOURNSEL.BIN `0x80086CC8` | `TournselProgressDrawEntry` | `TournselProgressDraw` | real start; `0x80086CD0` is the body |
| TOURNSEL.BIN `0x80086CD0` | `TournselDraw` | `TournselProgressDrawBody` | body half after a 2-instruction hoist |
| TOURNSEL.BIN `0x80088420`, `0x80088488` | `MdecRegsSave, MdecVlcTail` | `(no symbol)` | branch targets of `0x800882E0` and `0x80088474` |
| GAME.BIN `0x800A2F20` | `RacerInAttackOrRespawnState` | `keep, name partly guessed (?)` | states 12, 13 are attack states (`items-triggers.md`), 22 is the capture state, 55 is unknown, so "respawn" is not proven |

## Open doubts

* Nine understood rows are unreferenced code (see the GAME.BIN findings). If the project reads "understood" as "proven used", move `ObjKind14SwapA/B`, `RacerInAttackOrRespawnState`, `RacerYawSpinStep`, `AngleStepToward` and the four leaves (three `ObjKind32*` setters, `RacerMotionClear`) back to `described`.
* Circuit-object modules and race scripts live outside the overlay images, so an absent caller is not a proof of dead code.
* `Effect64Draw`, `PointWinBannerFan`, `PauseOwnerPanelDraw` and the five PRERACE draw functions are understood from call sites and code structure; what they look like on screen was not observed.
* `RacerShadowTintUpdate` and `TextRollDraw` come from batch 73 of `racer-physics.md` (caller and fields re-checked here, the shadow and credits-roll readings stay guesses).
* Several unreferenced helpers sit in the overlay between used functions; a table in a loaded module (DOB / SA modules) could still point at them.
