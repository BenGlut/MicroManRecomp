# Game sweep (batch 65): GAME.BIN functions below `understood`

Scope: every GAME.BIN function start that was not `understood` when the sweep was run (snapshot
2026-12-03, 294 starts), minus the racer update / physics path (marked "excluded"). Other workers
were naming functions in `symbols.toml` while this was written (for example `RacersStillRacing`,
`RacerIsRacing`, `RaceAverageProgress`, `RacerPauseOwnerClaim`, `RacerHumanControl` appeared
during the sweep), so the list below was regenerated at the end; a row proposed here may already
be applied.

Result: 77 rows proposed (59 understood, 18 better described), see "Proposed rows" at the end.
The count of starts that are not functions is also recorded: 14 starts are **labels inside the
previous function** (branch targets the tools list as starts) and must not be named.

Conventions used below: effect tables are `GAME.BIN 0x800BE488 + 272 * k + 4 * id` (68 effect ids),
copied with relocation to `0x800BE9D8 + 272 * k`: k0 start, k1 update, k2 draw, k3 end, k4 timer
(set header 0x800BEF28, `particles.md`). `E_8003922C(racer)` is called by many effect end callbacks;
it calls 0x80036A48 with the low 6 bits of the halfword +110 of the racer model, which looks like
"restore the racer palette" (twin of `RacerPaletteTint`) (?).

## 1. Starts that are not understood, by area

### Race load, teardown and state draw wrappers (0x80085xxx-0x80086xxx) - 9 functions

| Address | Size | Level | Current name | Status in this sweep |
|---|---|---|---|---|
| `0x80085790` | 936 | None | `(unnamed)` | understood as `AttackModulesRelocate` |
| `0x80085B38` | 468 | described | `ObjectModulesHook` | listed, not read |
| `0x80085D0C` | 236 | described | `G_80085D0C` | understood as `AttackModulesFree` |
| `0x80085DF8` | 8 | None | `(unnamed)` | understood as `ObjectModulesFree` |
| `0x80085E00` | 200 | described | `G_80085E00` | body of the entry above, name the entry only (not read) |
| `0x80086240` | 52 | described | `State11Update` | listed, not read |
| `0x80086580` | 316 | described | `G_80086580` | listed, not read |
| `0x80086764` | 52 | described | `State9Update` | listed, not read |
| `0x80086828` | 360 | described | `G_80086828` | excluded: physics path |

### Racer motion / collision area: 0x80087xxx-0x80091xxx (AI helper kept, rest excluded) - 6 functions

| Address | Size | Level | Current name | Status in this sweep |
|---|---|---|---|---|
| `0x8008BE7C` | 332 | described | `G_8008BE7C` | excluded: physics path |
| `0x8008D2BC` | 2168 | named | `SegmentVsBox` | excluded: physics path |
| `0x8008DB34` | 56 | described | `G_8008DB34` | excluded: physics path |
| `0x8008DB6C` | 364 | None | `(unnamed)` | excluded: physics path |
| `0x8008DCD8` | 536 | None | `(unnamed)` | excluded: physics path |
| `0x8008F7D0` | 616 | described | `RacerHeadingSnapToLine` | excluded: physics path |

### Racer helpers, trails, effect 36 (0x80092xxx-0x80095xxx) - 13 functions

| Address | Size | Level | Current name | Status in this sweep |
|---|---|---|---|---|
| `0x8009414C` | 116 | described | `G_8009414C` | excluded: physics path |
| `0x800941C0` | 224 | described | `G_800941C0` | excluded: physics path |
| `0x800942A0` | 40 | described | `G_800942A0` | excluded: physics path |
| `0x800942C8` | 156 | described | `G_800942C8` | excluded: physics path |
| `0x80094364` | 156 | described | `G_80094364` | excluded: physics path |
| `0x80094400` | 156 | described | `G_80094400` | excluded: physics path |
| `0x800944D8` | 188 | described | `G_800944D8` | excluded: physics path |
| `0x800945F0` | 128 | described | `WakeTrailAttachOnce` | listed, not read |
| `0x80094700` | 104 | described | `G_80094700` | listed, not read |
| `0x800948C4` | 236 | described | `G_800948C4` | listed, not read |
| `0x800949B0` | 1652 | described | `Effect36Start` | listed, not read |
| `0x80095024` | 1052 | None | `(unnamed)` | listed, not read |
| `0x80095440` | 3920 | described | `Effect36Draw` | listed, not read |

### Effect 36 end / timer, camera framing (0x80096xxx) - 6 functions

| Address | Size | Level | Current name | Status in this sweep |
|---|---|---|---|---|
| `0x80096390` | 232 | described | `G_80096390` | understood as `Effect36End` |
| `0x80096478` | 224 | described | `G_80096478` | understood as `Effect36Timer` |
| `0x80096558` | 136 | described | `G_80096558` | understood as `Effect36Create` |
| `0x800965E0` | 136 | described | `G_800965E0` | described as `Effect36CreateB` |
| `0x80096668` | 496 | None | `(unnamed)` | understood as `RaceFramingBounds` |
| `0x80096858` | 408 | None | `(unnamed)` | understood as `RaceFramingScreenBounds` |

### Race HUD (0x80098xxx-0x8009Bxxx) - 29 functions

| Address | Size | Level | Current name | Status in this sweep |
|---|---|---|---|---|
| `0x80098878` | 536 | None | `(unnamed)` | described as `HudScoreIcons` |
| `0x80098A90` | 308 | described | `G_80098A90` | listed, not read |
| `0x80098BC4` | 28 | None | `(unnamed)` | described as `HudScoreRow` |
| `0x80098BE0` | 644 | None | `(unnamed)` | listed, not read |
| `0x80099614` | 796 | None | `(unnamed)` | listed, not read |
| `0x80099930` | 208 | described | `G_80099930` | listed, not read |
| `0x80099A08` | 724 | None | `(unnamed)` | body of the entry above, name the entry only (not read) |
| `0x80099CDC` | 8 | described | `PickupsDraw` | listed, not read |
| `0x80099CE4` | 2388 | described | `PickupsDrawBody` | body of the entry above, name the entry only (not read) |
| `0x8009A71C` | 60 | None | `(unnamed)` | label inside the previous function, not a function (do not name) |
| `0x8009A758` | 484 | None | `(unnamed)` | listed, not read |
| `0x8009A93C` | 64 | described | `G_8009A93C` | understood as `RaceSpriteSheetLoad` |
| `0x8009A97C` | 40 | described | `G_8009A97C` | understood as `RaceSpriteSheetUnload` |
| `0x8009A9C0` | 44 | None | `(unnamed)` | label inside the previous function, not a function (do not name) |
| `0x8009A9EC` | 36 | described | `G_8009A9EC` | listed, not read |
| `0x8009AA10` | 16 | None | `(unnamed)` | label inside the previous function, not a function (do not name) |
| `0x8009AB24` | 172 | described | `HudPanelBackground` | listed, not read |
| `0x8009AD0C` | 152 | described | `HudClockIcon` | listed, not read |
| `0x8009ADA4` | 176 | described | `HudFadeSet` | listed, not read |
| `0x8009AE54` | 56 | described | `G_8009AE54` | listed, not read |
| `0x8009AE8C` | 48 | None | `(unnamed)` | label inside the previous function, not a function (do not name) |
| `0x8009AEBC` | 60 | described | `G_8009AEBC` | listed, not read |
| `0x8009AEF8` | 56 | None | `(unnamed)` | label inside the previous function, not a function (do not name) |
| `0x8009AFC4` | 32 | described | `G_8009AFC4` | listed, not read |
| `0x8009AFE4` | 52 | described | `G_8009AFE4` | listed, not read |
| `0x8009B018` | 8 | None | `(unnamed)` | label inside the previous function, not a function (do not name) |
| `0x8009B020` | 20 | None | `(unnamed)` | listed, not read |
| `0x8009B5AC` | 616 | None | `(unnamed)` | understood as `State2PlayerPanel` |
| `0x8009B814` | 540 | None | `(unnamed)` | understood as `State2TargetPanel` |

### Pre-roll, pause menu, race sounds (0x8009Cxxx-0x8009Exxx) - 32 functions

| Address | Size | Level | Current name | Status in this sweep |
|---|---|---|---|---|
| `0x8009C264` | 8 | described | `G_8009C264` | listed, not read |
| `0x8009C26C` | 76 | described | `State1Update` | body of the entry above, name the entry only (not read) |
| `0x8009C5D8` | 376 | described | `G_8009C5D8` | described as `RaceAbort` |
| `0x8009C750` | 252 | described | `G_8009C750` | understood as `PauseMenuLine` |
| `0x8009C84C` | 8 | None | `(unnamed)` | described as `PauseMenuTitle` |
| `0x8009C854` | 244 | described | `G_8009C854` | body of the entry above, name the entry only (not read) |
| `0x8009C948` | 380 | described | `G_8009C948` | listed, not read |
| `0x8009CAC4` | 432 | None | `(unnamed)` | listed, not read |
| `0x8009D63C` | 8 | None | `(unnamed)` | described as `PauseMenuClose` |
| `0x8009D644` | 364 | described | `G_8009D644` | body of the entry above, name the entry only (not read) |
| `0x8009D7B0` | 8 | None | `(unnamed)` | understood as `PauseUpdate` |
| `0x8009D7B8` | 812 | None | `(unnamed)` | body of the entry above, name the entry only (not read) |
| `0x8009DAE4` | 760 | described | `PauseScreenDraw` | listed, not read |
| `0x8009DDDC` | 132 | described | `RacerPauseOwnerClaim` | listed, not read |
| `0x8009DE60` | 16 | described | `G_8009DE60` | understood as `PauseFlagGet` |
| `0x8009DE70` | 28 | described | `G_8009DE70` | understood as `PauseFlagUpdate` |
| `0x8009DE8C` | 72 | described | `RaceSound19` | listed, not read |
| `0x8009DED4` | 72 | described | `RaceSound19b` | listed, not read |
| `0x8009DF1C` | 72 | described | `RaceSound20` | listed, not read |
| `0x8009DF64` | 84 | described | `RaceSound21` | listed, not read |
| `0x8009DFB8` | 36 | described | `G_8009DFB8` | understood as `PauseMenuLinePtr` |
| `0x8009DFDC` | 120 | described | `G_8009DFDC` | described as `PauseMenuToggleRow` |
| `0x8009E054` | 144 | described | `G_8009E054` | described as `PauseMenuValueRow` |
| `0x8009E0E4` | 144 | described | `G_8009E0E4` | described as `PauseMenuValueRowB` |
| `0x8009E174` | 120 | described | `G_8009E174` | described as `PauseMenuToggleRowB` |
| `0x8009E1EC` | 56 | described | `G_8009E1EC` | listed, not read |
| `0x8009E224` | 152 | described | `G_8009E224` | listed, not read |
| `0x8009E2BC` | 120 | described | `G_8009E2BC` | listed, not read |
| `0x8009E334` | 200 | described | `G_8009E334` | listed, not read |
| `0x8009E3FC` | 100 | described | `G_8009E3FC` | listed, not read |
| `0x8009E460` | 136 | described | `G_8009E460` | listed, not read |
| `0x8009E4E8` | 552 | None | `(unnamed)` | described as `ResultPanelTimeRow` |

### End-of-race panels, point win banner, race rules (0x8009Exxx-0x800A1xxx) - 11 functions

| Address | Size | Level | Current name | Status in this sweep |
|---|---|---|---|---|
| `0x8009E710` | 920 | described | `ResultPanelDraw` | listed, not read |
| `0x8009FDCC` | 276 | described | `G_8009FDCC` | listed, not read |
| `0x8009FEE0` | 692 | None | `(unnamed)` | listed, not read |
| `0x800A0194` | 644 | None | `(unnamed)` | listed, not read |
| `0x800A0418` | 8 | None | `(unnamed)` | listed, not read |
| `0x800A0420` | 328 | described | `G_800A0420` | body of the entry above, name the entry only (not read) |
| `0x800A0568` | 492 | None | `(unnamed)` | listed, not read |
| `0x800A0754` | 8 | described | `PointWinBannerAnim` | listed, not read |
| `0x800A075C` | 1488 | None | `(unnamed)` | body of the entry above, name the entry only (not read) |
| `0x800A0F60` | 496 | None | `(unnamed)` | understood as `TeamsLastTeamResolve` |
| `0x800A12C0` | 1232 | None | `(unnamed)` | understood as `RaceWindowElimination` |

### Race rules helpers, scene build, race state wrappers (0x800A2xxx-0x800A5xxx) - 12 functions

| Address | Size | Level | Current name | Status in this sweep |
|---|---|---|---|---|
| `0x800A2344` | 904 | described | `RacerKnockOutScore` | listed, not read |
| `0x800A2850` | 640 | None | `(unnamed)` | described as `RaceStartPerHumanA` |
| `0x800A2AD0` | 684 | None | `(unnamed)` | listed, not read |
| `0x800A2D7C` | 12 | described | `G_800A2D7C` | listed, not read |
| `0x800A2E20` | 200 | described | `G_800A2E20` | described as `RaceStartPerHumanDispatch` |
| `0x800A2F20` | 152 | None | `(unnamed)` | described as `RacerInAttackOrRespawnState` |
| `0x800A2FB8` | 304 | described | `G_800A2FB8` | understood as `RaceSceneBuild` |
| `0x800A3C30` | 492 | described | `RaceGoUpdate` | listed, not read |
| `0x800A4550` | 36 | described | `State0Update` | listed, not read |
| `0x800A4574` | 108 | described | `State0Exit` | listed, not read |
| `0x800A468C` | 108 | described | `State56Exit` | listed, not read |
| `0x800A53C8` | 660 | None | `(unnamed)` | listed, not read |

### Effect callbacks (0x800A5xxx-0x800ADxxx) - 51 functions

| Address | Size | Level | Current name | Status in this sweep |
|---|---|---|---|---|
| `0x800A565C` | 356 | described | `G_800A565C` | understood as `EffectCallbacksRelocate` |
| `0x800A5CDC` | 564 | described | `EffectDiscDraw` | listed, not read |
| `0x800A5F10` | 2080 | described | `Effect64Draw` | listed, not read |
| `0x800A7088` | 452 | described | `StunEffectStart` | listed, not read |
| `0x800A724C` | 560 | described | `StunEffectUpdate` | listed, not read |
| `0x800A747C` | 340 | described | `StunEffectDraw` | listed, not read |
| `0x800A7AE8` | 864 | described | `BlastWaveEffectDraw` | listed, not read |
| `0x800A80F0` | 1004 | None | `(unnamed)` | listed, not read |
| `0x800A88DC` | 1648 | described | `AttackIndicatorBDraw` | listed, not read |
| `0x800A8F4C` | 1532 | described | `AttackIndicatorADraw` | listed, not read |
| `0x800A9548` | 1180 | None | `(unnamed)` | listed, not read |
| `0x800A99E4` | 2160 | described | `Effect67Draw` | listed, not read |
| `0x800AA254` | 836 | None | `(unnamed)` | listed, not read |
| `0x800AA598` | 1028 | None | `(unnamed)` | listed, not read |
| `0x800AA99C` | 692 | described | `ReentryEffectUpdate` | listed, not read |
| `0x800AAC50` | 796 | described | `FallEffect1Update` | listed, not read |
| `0x800AAF6C` | 1000 | None | `(unnamed)` | listed, not read |
| `0x800AB610` | 588 | described | `ReentryAuraEffectDraw` | listed, not read |
| `0x800AB85C` | 172 | None | `(unnamed)` | listed, not read |
| `0x800AB9A4` | 244 | described | `RacerBumpEffect` | listed, not read |
| `0x800ABB94` | 260 | described | `AttackIndicatorAStart` | listed, not read |
| `0x800ABC98` | 192 | described | `AttackIndicatorAUpdate` | listed, not read |
| `0x800ABD74` | 140 | described | `AttackIndicatorBStart` | listed, not read |
| `0x800ABE00` | 192 | described | `AttackIndicatorBUpdate` | listed, not read |
| `0x800AC02C` | 8 | described | `G_800AC02C` | understood as `EffectDrawNop1` |
| `0x800AC034` | 120 | described | `FallEffect1End` | listed, not read |
| `0x800AC1F0` | 8 | described | `G_800AC1F0` | understood as `EffectDrawNop0` |
| `0x800AC1F8` | 184 | described | `ReentryEffectEnd` | listed, not read |
| `0x800AC2B0` | 188 | described | `ReentryAuraEffectStart` | listed, not read |
| `0x800AC36C` | 292 | described | `ReentryAuraEffectUpdate` | listed, not read |
| `0x800AC490` | 36 | described | `FallEffect9End` | understood as `FallEffect9End` |
| `0x800AC6F4` | 8 | described | `G_800AC6F4` | understood as `EffectEndNop10` |
| `0x800AC900` | 64 | described | `FallEffect11End` | understood as `FallEffect11End` |
| `0x800AC940` | 280 | described | `FallBurnEffectStart` | listed, not read |
| `0x800ACA58` | 264 | described | `FallBurnEffectUpdate` | listed, not read |
| `0x800ACB60` | 8 | described | `G_800ACB60` | understood as `EffectDrawNop12` |
| `0x800ACB68` | 52 | described | `G_800ACB68` | understood as `FallBurnEffectEnd` |
| `0x800ACB9C` | 132 | described | `FallEffect13End` | listed, not read |
| `0x800ACD50` | 8 | described | `G_800ACD50` | understood as `EffectEndNop14` |
| `0x800ACEE4` | 32 | described | `FlattenEffectEnd` | understood as `FlattenEffectEnd` |
| `0x800AD004` | 348 | described | `StunAreaUpdate` | understood as `StunAreaUpdate` |
| `0x800AD17C` | 124 | described | `DiscFlashEffect6Start` | listed, not read |
| `0x800AD270` | 36 | described | `BlastWaveEffectEnd` | listed, not read |
| `0x800AD458` | 36 | described | `BlastVictimTintEnd` | listed, not read |
| `0x800AD47C` | 156 | described | `SplashEffectStart` | listed, not read |
| `0x800AD518` | 272 | described | `Effect64Start` | listed, not read |
| `0x800AD628` | 144 | described | `Effect64Update` | listed, not read |
| `0x800AD6E0` | 184 | described | `WakeTrailEffectStart` | understood as `WakeTrailEffectStart` |
| `0x800AD798` | 40 | described | `WakeTrailEffectEnd` | understood as `WakeTrailEffectEnd` |
| `0x800AD7C0` | 992 | described | `ShrinkEffectDraw` | listed, not read |
| `0x800ADBA0` | 1276 | described | `FloatEffectDraw` | listed, not read |

### Power-up starters, reaction states (0x800AExxx-0x800B3xxx) - 20 functions

| Address | Size | Level | Current name | Status in this sweep |
|---|---|---|---|---|
| `0x800AF90C` | 124 | described | `G_800AF90C` | understood as `PowerUp1Use` |
| `0x800AFA14` | 136 | described | `G_800AFA14` | understood as `PowerUp3Use` |
| `0x800AFA9C` | 128 | described | `G_800AFA9C` | understood as `PowerUp4Use` |
| `0x800AFB88` | 332 | described | `ShrinkEffectUpdate` | listed, not read |
| `0x800AFDD8` | 228 | described | `ConfuseEffectDraw` | listed, not read |
| `0x800B0DB4` | 420 | named | `State23Enter` | listed, not read |
| `0x800B0F58` | 304 | described | `State23Exit` | listed, not read |
| `0x800B14F8` | 152 | described | `State24Enter` | listed, not read |
| `0x800B171C` | 136 | described | `State28Enter` | listed, not read |
| `0x800B181C` | 264 | described | `State30Enter` | listed, not read |
| `0x800B1924` | 240 | described | `State32Enter` | listed, not read |
| `0x800B1A14` | 276 | described | `State33Enter` | listed, not read |
| `0x800B1B28` | 124 | described | `State34Enter` | listed, not read |
| `0x800B1C10` | 256 | described | `State31Enter` | listed, not read |
| `0x800B1D10` | 132 | described | `State36Enter` | listed, not read |
| `0x800B29EC` | 148 | described | `State28Exit` | listed, not read |
| `0x800B2B2C` | 172 | described | `State33Exit` | listed, not read |
| `0x800B2C70` | 92 | described | `State34Exit` | listed, not read |
| `0x800B2D9C` | 264 | described | `State36Exit` | listed, not read |
| `0x800B33E8` | 148 | described | `State17Exit` | listed, not read |

### Attack code and AI attack helpers (0x800B3xxx-0x800B7xxx) - 24 functions

| Address | Size | Level | Current name | Status in this sweep |
|---|---|---|---|---|
| `0x800B3638` | 560 | None | `(unnamed)` | listed, not read |
| `0x800B3868` | 128 | None | `(unnamed)` | listed, not read |
| `0x800B38E8` | 128 | None | `(unnamed)` | listed, not read |
| `0x800B3968` | 132 | None | `(unnamed)` | listed, not read |
| `0x800B39EC` | 128 | None | `(unnamed)` | listed, not read |
| `0x800B3A6C` | 128 | None | `(unnamed)` | listed, not read |
| `0x800B3AEC` | 132 | None | `(unnamed)` | listed, not read |
| `0x800B3CFC` | 44 | described | `G_800B3CFC` | understood as `AttackLevelCap3` |
| `0x800B3D28` | 124 | None | `(unnamed)` | label inside the previous function, not a function (do not name) |
| `0x800B4B1C` | 312 | described | `G_800B4B1C` | described as `AttackVariantHasTargets` |
| `0x800B4C54` | 560 | described | `AttackAreaHasTargets` | listed, not read |
| `0x800B4E84` | 1456 | described | `AttackIndicatorCreate` | listed, not read |
| `0x800B5F4C` | 724 | None | `(unnamed)` | listed, not read |
| `0x800B6220` | 784 | None | `(unnamed)` | listed, not read |
| `0x800B6530` | 312 | described | `G_800B6530` | listed, not read |
| `0x800B6FD4` | 24 | None | `(unnamed)` | label inside the previous function, not a function (do not name) |
| `0x800B6FEC` | 32 | None | `(unnamed)` | label inside the previous function, not a function (do not name) |
| `0x800B700C` | 92 | None | `(unnamed)` | label inside the previous function, not a function (do not name) |
| `0x800B7100` | 164 | described | `G_800B7100` | understood as `AttackButtonsRead` |
| `0x800B71A4` | 108 | described | `AttackModuleGate` | listed, not read |
| `0x800B75DC` | 52 | described | `State10Update` | listed, not read |
| `0x800B7820` | 92 | None | `(unnamed)` | label inside the previous function, not a function (do not name) |
| `0x800B787C` | 8 | None | `(unnamed)` | label inside the previous function, not a function (do not name) |
| `0x800B7884` | 88 | None | `(unnamed)` | label inside the previous function, not a function (do not name) |

### Circuit objects and race object types (0x800B8xxx-0x800BDxxx) - 81 functions

| Address | Size | Level | Current name | Status in this sweep |
|---|---|---|---|---|
| `0x800B8204` | 52 | described | `State7_8Update` | listed, not read |
| `0x800B9074` | 312 | described | `ObjKind8Reset` | listed, not read |
| `0x800B91AC` | 76 | described | `ObjKind8Destroy` | listed, not read |
| `0x800B9390` | 8 | described | `ObjKind7RacerTest` | listed, not read |
| `0x800B9398` | 1140 | None | `(unnamed)` | body of the entry above, name the entry only (not read) |
| `0x800B980C` | 748 | described | `ObjKind7Tick` | listed, not read |
| `0x800B9AF8` | 616 | described | `ObjCreateKind7` | listed, not read |
| `0x800B9D60` | 168 | described | `ObjKind7Reset` | listed, not read |
| `0x800B9E08` | 216 | described | `G_800B9E08` | understood as `ObjKind14ColourBlend` |
| `0x800BA0FC` | 348 | described | `G_800BA0FC` | described as `ObjKind14SwapA` |
| `0x800BA258` | 356 | described | `G_800BA258` | described as `ObjKind14SwapB` |
| `0x800BA548` | 160 | described | `ObjKind14Reset` | listed, not read |
| `0x800BA5E8` | 304 | described | `ObjCreateKind17` | listed, not read |
| `0x800BA718` | 180 | described | `ObjKind17Tick` | listed, not read |
| `0x800BA7CC` | 68 | described | `ObjKind17Reset` | listed, not read |
| `0x800BA810` | 216 | described | `G_800BA810` | understood as `ObjKind17PaletteCycle` |
| `0x800BAA0C` | 8 | described | `RaceObjType3Draw` | understood as `RaceObjType3Draw` |
| `0x800BAA14` | 464 | None | `(unnamed)` | body of the entry above, name the entry only (not read) |
| `0x800BABE4` | 348 | described | `RaceObjType5Draw` | understood as `RaceObjType5Draw` |
| `0x800BAE48` | 44 | described | `RaceObjType1Slot0` | described as `RaceObjType1Slot0` |
| `0x800BAE74` | 244 | described | `RaceObjType1Draw` | understood as `RaceObjType1Draw` |
| `0x800BAF68` | 132 | described | `RaceObjType1Slot8` | understood as `RaceObjType1Slot8` |
| `0x800BAFEC` | 36 | described | `RaceObjType1Destroy` | understood as `RaceObjType1Destroy` |
| `0x800BB010` | 148 | described | `RaceObjType2Slot0` | understood as `RaceObjType2Slot0` |
| `0x800BB0A4` | 120 | described | `RaceObjType2Draw` | understood as `RaceObjType2Draw` |
| `0x800BB11C` | 172 | described | `RaceObjType2Slot8` | understood as `RaceObjType2Slot8` |
| `0x800BB1C8` | 52 | described | `RaceObjType2Destroy` | understood as `RaceObjType2Destroy` |
| `0x800BB1FC` | 8 | described | `RaceObjType3Slot0` | understood as `RaceObjType3Slot0` |
| `0x800BB204` | 8 | described | `RaceObjType4Slot0` | understood as `RaceObjType4Slot0` |
| `0x800BB20C` | 340 | described | `RaceObjType4Draw` | understood as `RaceObjType4Draw` |
| `0x800BB360` | 8 | described | `RaceObjType5Slot0` | understood as `RaceObjType5Slot0` |
| `0x800BB368` | 8 | described | `RaceObjType5Slot8` | understood as `RaceObjType5Slot8` |
| `0x800BB370` | 52 | described | `RaceObjType5Destroy` | understood as `RaceObjType5Destroy` |
| `0x800BB3A4` | 8 | described | `RaceObjType6Slot0` | understood as `RaceObjType6Slot0` |
| `0x800BB3AC` | 336 | described | `RaceObjType6Draw` | understood as `RaceObjType6Draw` |
| `0x800BB4FC` | 8 | described | `RaceObjType6Slot8` | understood as `RaceObjType6Slot8` |
| `0x800BB504` | 52 | described | `RaceObjType6Destroy` | understood as `RaceObjType6Destroy` |
| `0x800BB540` | 8 | described | `G_800BB540` | listed, not read |
| `0x800BB548` | 8 | described | `G_800BB548` | listed, not read |
| `0x800BB6A8` | 248 | described | `ObjKind32Tick` | listed, not read |
| `0x800BB7A0` | 152 | described | `ObjCreateKind32` | listed, not read |
| `0x800BB838` | 164 | described | `ObjKind32Reset` | listed, not read |
| `0x800BB8DC` | 8 | None | `(unnamed)` | listed, not read |
| `0x800BB8E4` | 12 | None | `(unnamed)` | listed, not read |
| `0x800BB8F0` | 8 | None | `(unnamed)` | listed, not read |
| `0x800BB8F8` | 424 | None | `(unnamed)` | listed, not read |
| `0x800BBAA0` | 292 | described | `G_800BBAA0` | listed, not read |
| `0x800BBBC4` | 232 | described | `G_800BBBC4` | listed, not read |
| `0x800BBCAC` | 28 | None | `(unnamed)` | listed, not read |
| `0x800BBCC8` | 64 | described | `ObjCreateKind62` | listed, not read |
| `0x800BBD08` | 184 | described | `ObjKind62Tick` | listed, not read |
| `0x800BBDC0` | 8 | described | `G_800BBDC0` | listed, not read |
| `0x800BBDC8` | 360 | described | `ObjKind29Tick` | listed, not read |
| `0x800BBF30` | 76 | described | `ObjCreateKind29` | listed, not read |
| `0x800BBF7C` | 284 | described | `ObjKind29Reset` | listed, not read |
| `0x800BC098` | 332 | described | `ObjKind61Draw` | listed, not read |
| `0x800BC1E4` | 460 | None | `(unnamed)` | listed, not read |
| `0x800BC3B0` | 60 | described | `ObjCreateKind61` | listed, not read |
| `0x800BC3EC` | 12 | None | `(unnamed)` | listed, not read |
| `0x800BC3F8` | 100 | described | `ObjCreateKind36` | listed, not read |
| `0x800BC45C` | 92 | described | `ObjKind36Tick` | listed, not read |
| `0x800BC4B8` | 8 | described | `G_800BC4B8` | listed, not read |
| `0x800BC4C0` | 204 | described | `G_800BC4C0` | listed, not read |
| `0x800BC58C` | 116 | described | `G_800BC58C` | listed, not read |
| `0x800BC600` | 60 | described | `ObjCreateKind1` | listed, not read |
| `0x800BC744` | 12 | None | `(unnamed)` | listed, not read |
| `0x800BCAA4` | 92 | described | `ObjKind54Reset` | listed, not read |
| `0x800BCB74` | 156 | described | `G_800BCB74` | listed, not read |
| `0x800BCCF0` | 44 | None | `(unnamed)` | label inside the previous function, not a function (do not name) |
| `0x800BCDA4` | 112 | described | `G_800BCDA4` | listed, not read |
| `0x800BCE14` | 124 | described | `G_800BCE14` | listed, not read |
| `0x800BD13C` | 92 | described | `ObjKind42Reset` | listed, not read |
| `0x800BD514` | 8 | described | `G_800BD514` | listed, not read |
| `0x800BD51C` | 12 | None | `(unnamed)` | body of the entry above, name the entry only (not read) |
| `0x800BD528` | 212 | described | `ObjKind66Draw` | listed, not read |
| `0x800BD5FC` | 52 | described | `ObjCreateKind66` | listed, not read |
| `0x800BD630` | 428 | described | `ObjKind67Tick` | listed, not read |
| `0x800BD7DC` | 100 | described | `ObjCreateKind67` | listed, not read |
| `0x800BD840` | 8 | described | `G_800BD840` | listed, not read |
| `0x800BD848` | 56 | None | `(unnamed)` | listed, not read |
| `0x800BD880` | 1024 | None | `(unnamed)` | listed, not read |

## 2. Findings by area

### 2.1 Race load and teardown (0x80085790, 0x80085D0C, 0x80085DF8, 0x800A565C, 0x800A2FB8)

Two module tables live in the EXE: attack modules (SA, one per character, `0x80065648`: count,
mask +4, array of 16-byte records, module block pointer at +8) and circuit object modules (DOB,
`0x80065654`, mask at +4 = `0x80065658`). After loading, `RaceSceneBuild` (0x800A2FB8) calls
`AttackModulesRelocate` (0x80085790) and `ObjectModulesHook` (0x80085B38). For every loaded
attack module slot 0-11 `AttackModulesRelocate` patches the `j` / `jal` targets of the module code
by (link base - load address) with `E_8002114C(size, link base, code, delta)` (it rewrites an
opcode whose top 5 bits are 00001 and whose target lies in the link range), re-bases two 88-byte
records at +80 / +84 of the slot arrays 0x800BF170 / 0x800BF1C8 (176-byte stride) and re-points
the 5 callbacks of the slot's effect ids through `EffectCallbacksRelocate` (0x800A565C). The jump
table 0x80084B48 gives the **effect ids of each attack module slot**:

| Slot | Effect ids | Slot | Effect ids | Slot | Effect ids |
|---|---|---|---|---|---|
| 0 | 30-33 | 4 | 46-49 | 8 | 34-35 |
| 1 | 21-23 | 5 | 58-59 | 9 | 41-42 |
| 2 | 37-40 | 6 | 50-53 | 10 | 54-57 |
| 3 | 24-25 | 7 | 43-45 | 11 | 26-29 |

(Slot = index of the module in the SA table; whether it equals the character id is not checked here,
`mngcode.py SA <n>` lists the effect entries of each module.) At race exit `RaceDraw` calls
`AttackModulesFree` (0x80085D0C, skipped when the mode field bits 6-8 of 0x80065A10 is 3) and
`ObjectModulesFree` (entry 0x80085DF8, body 0x80085E00) which free the module blocks and clear
the tables. `RaceSpriteSheetLoad` / `Unload` (0x8009A93C / 0x8009A97C) load and release the race
sprite sheet (descriptor 0x800BDD90, sheet pointer 0x800BDDB4).

### 2.2 Race rules (0x800A12C0, 0x800A0F60, 0x800A2F20)

* `RaceWindowElimination` (0x800A12C0) is the **shared-screen "stay on screen" rule**. It runs every
  frame from the race view when the mode (0x80065A10 bits 6-8) is not 3 and at least 2 humans play,
  or when the mode is 0. It builds a 472 x 236 window centred on the framing point (0x800BDD24 /
  0x800BDD26), tests the screen position (+808 / +810) of every racer whose control state has info
  bit 1, and knocks out the last placed racer (highest rank byte +0x258) with
  `RacerFallOut(racer, 0, 1)` (camera preset 6, sound 14) as soon as it is outside. A second path
  knocks out the last placed racer every 500 ms once no human is racing or respawning (states 16,
  17), unless bit 22 of word 0x80065A14 is set (?). In mode 1 it ends by calling the teams rule.
* `TeamsLastTeamResolve` (0x800A0F60): counts distinct teams (record +44) among the racers still
  racing; with one team left and at least 2 racers it keeps the best ranked one and knocks out the
  others (so a team round ends with a single survivor).
* `RacerInAttackOrRespawnState` (0x800A2F20): 1 when the current or pending control state is 12, 13,
  22 or 55; the same test is inlined at 0x800A16B8 of the elimination rule (those racers are not
  knocked out). 22 is the state entered from circuit object 25 (capture) and 55 is not described
  yet (?).
* `RaceStartPerHumanDispatch` (0x800A2E20) runs a per-human callback each time the clock enters a
  new 500 ms slot (mode not 3); the callbacks 0x800A2850 / 0x800A2AD0 were not decoded.

### 2.3 Race object types 1-6 (waypoint ids, `RaceObjType` table 0x800C0468)

Circuit object type 11 (waypoint) with an id below 100 calls the table entry of that id. The ids
1-6 are small area effects; the draw slot is called every frame:

| Id | Behaviour | Functions |
|---|---|---|
| 1 | **stun area on a switch**: messages 19 / 20 (u16 +64) start / release effect 5 (`StunAreaUpdate`: every human within the radius +0xF2 gets `RacerStun(racer, 1)`); reset re-creates it; destroy sets the effect life to 0 | 0x800BAE48 (posts message 19), 0x800BAE74, 0x800BAF68, 0x800BAFEC |
| 2 | ambient emitter `ParticleSpawn(24, 20)` (size 8000, life 900) shown only while `SphereVisible(position, 819)` | 0x800BB010, 0x800BB0A4, 0x800BB11C, 0x800BB1C8 |
| 3 | **stun zone**: every human within 472 and 20 in height gets `RacerStun(racer, 1)` once (mask u16 +104, cleared when the racer leaves control state 34) | 0x800BAA0C (entry) / 0x800BAA14 (body), 0x800BB1FC |
| 4 | **slow-down zone**: racers within 205 (height 20) get the vector at racer +468 scaled by 0.5 each frame | 0x800BB20C, 0x800BB204 (empty create) |
| 5 | ambient emitter `ParticleSpawn(22, 29)` with the OSD sheet (+224), visibility 819 | 0x800BABE4, 0x800BB360, 0x800BB368, 0x800BB370 |
| 6 | ambient emitter `ParticleSpawn(16, 25)` with the race sheet, visibility 409 | 0x800BB3AC, 0x800BB3A4, 0x800BB4FC, 0x800BB504 |

The earlier note "type 3 and 4 do little" (`circuit-objects.md`) is wrong: they are the two
gameplay zones. Only ids 2 and 3 occur on the disc (DOMESTIC).

### 2.4 Effects (callbacks of the five tables)

* Empty callbacks (a bare `jr ra`): draw of effects 0, 1, 12 (0x800AC1F0, 0x800AC02C, 0x800ACB60),
  end of effects 10 and 14 (0x800AC6F4, 0x800ACD50). Slots found by scanning the tables.
* End callbacks that only restore the racer: effect 9 (0x800AC490), 11 (0x800AC900, also clears
  +0x31C bit 23), 15 (0x800ACEE4), 12 (0x800ACB68: shading -1 then palette restore).
  `WakeTrailEffectStart` (0x800AD6E0, effect 67) allocates 2340 bytes = 15 entries of 156 bytes, `WakeTrailEffectEnd`
  frees them.
* Effect 36 (spark / arc shared by DYNAMO and PROJECT X and by circuit object arcs): create helper
  0x80096558 (`RacerEffectAttach(0, 36, 0)`, life, endpoints +268 / +272), end 0x80096390 (kinds 2
  and 7 restore the victim palette, kind 7 sends the victim from state 26 back to racing),
  timer 0x80096478 (life 250 ms, colour tweens to 0 = fade out). 0x800965E0 is a twin of the create
  helper.
* Power-up starters: type 1 shrink = 0x800AF90C (effect 16), type 3 float = 0x800AFA14 (effect 18),
  type 4 confusion = 0x800AFA9C (effect 17); records at 0x800BF124 / 0x800BF154 / 0x800BF16C.
* Draw callbacks still described (not read): effect 36 draw 0x80095440 (3920 bytes), 64 (0x800A5F10),
  67 (0x800A99E4), 62 (0x800A7AE8), 3 and 4 (0x800A8F4C, 0x800A88DC), 16 / 18 / 17 (0x800AD7C0,
  0x800ADBA0, 0x800AFDD8), disc draw 0x800A5CDC, unnamed 0x800A80F0, 0x800A9548, 0x800AA254,
  0x800AA598, 0x800AAF6C. Shared sprite helper 0x800A53C8 (165 instructions, FixMul x3 and
  0x8004B1E4) is called by the effect 36, 62 and 16 draws.

### 2.5 Control states 21-48 (reaction states), enter / exit pairs

Read from the enter / exit handlers (mask changes on racer +0x31C, +0x320, +0x324; all values raw).
Enter handlers run every logic tick and do their work on the first (`StateJustEntered`), see
`items-triggers.md`.

| State | Enter / exit | Enter | Exit |
|---|---|---|---|
| 23 | 0x800B0DB4 / 0x800B0F58 | RacerItemEnd, `E_8002E920`, animation 15, +0x31C |= 0x80C80000, +0x320 |= 0x40 | clears both, animation 5 or 12 (blend 25) or track 2 depending on the pending state (3 StatePending tests) |
| 24 | 0x800B14F8 / (exit not in the list) | RacerItemEnd, ClockNow, `RacerCharSound(4, 1)`, +0x31C |= 0x680000, +0x320 |= 1 | |
| 28 | 0x800B171C / 0x800B29EC | RacerItemEnd, `RacerStopMotion`, `InstanceSetSpin` wrapper (rate 227), +0x31C |= 0x1880000 | `E_80039108` (stop spin), animation (blend 25), `RacerSetMoveMode(1)`, clears the bits |
| 30 | 0x800B181C / (exit) | RacerStopMotion, animation 27, after `StateElapsed` track 2, then `RacerControlStateLow(6)`, +0x31C |= 0x1880000 | |
| 31 | 0x800B1C10 / (exit) | animation 25, track 2, back to racing (event 6), 0x1880000 | |
| 32 | 0x800B1924 / (exit) | RacerStopMotion, track 2, back to racing, 0x1880000 | |
| 33 | 0x800B1A14 / 0x800B2B2C | `AnimTrackNext`, back to racing, +0x31C |= 0x1FA0000, +0x320 |= 0x20000 | `RacerSetMoveMode(1)`, clears both |
| 34 | 0x800B1B28 / 0x800B2C70 | RacerItemEnd, `RacerPaletteTint(35939, 6)` (colour flash), +0x31C |= 0x680000 | palette restore, clears |
| 36 | 0x800B1D10 / 0x800B2D9C | RacerItemEnd, +0x31C |= 0x1880000 (bit 3 cleared), +0x324 |= 0xA | StatePending x3, animation, `RacerSetMoveMode(1)`, clears |
| 17 | (respawn) exit 0x800B33E8 | | clears +0x31C 0x1800100, +0x320 bit 23, idle animation |

States 30, 31, 32 and 33 return to racing by themselves (event 6 after a fixed animation time),
24, 28, 34 and 36 wait for the attacking effect to end them. This agrees with the batch 20 capture
(each attack effect drives its victims through its own states).

### 2.6 Pause menu and pre-roll (0x8009C5D8-0x8009E460, 0x8009B5AC, 0x8009B814)

* `PauseUpdate` (entry 0x8009D7B0, body 0x8009D7B8): per tick; builds the menu once (`PauseMenuBuild`),
  runs `MenuInput` with the owner's pad and applies the option rows through the EXE menu getter /
  setter pair 0x80062770 / 0x80062820 (menu id 0x800BDEC4, owner slot 0x800BDED4): row 9 = working byte
  0x800C120A = the **widescreen option byte** (state +0x3AE, `camera.md`), fed to `CameraSetAspect`;
  rows 10-12 = working bytes 0x800C120B-D = state +0x3A8..0x3AA (the sound options passed to
  `SoundOptionsApply`); row 13 = one bit (index = byte +74 of the player record) of the state byte
  +0x39F, working copy 0x800C120F (vibration per player (?)). `SoundOptionsApply` is called after every change. The rows draw through
  `PauseMenuLine` (0x8009C750: centred text, y cursor 0x800BDDC8, highlight) and the row helpers
  0x8009DFDC / 0x8009E054 / 0x8009E0E4 / 0x8009E174 (label + ON / OFF = texts 53 / 54, or a number),
  `PauseMenuTitle` (entry 0x8009C84C). The helpers 0x8009E1EC-0x8009E460 are the get / put pairs of
  the option rows (copy the working bytes 0x800C1208-0F to / from the race state at pause open
  / close, `PauseMenuClose` 0x8009D63C / 0x8009D644).
* `PauseFlagGet` / `PauseFlagUpdate` (0x8009DE60 / 0x8009DE70): byte 0x800BDED6 = "a human has the
  menu open", derived from the owner byte 0x800BDED4 != 0xFF at the end of `RaceDraw`.
* `RaceAbort` (0x8009C5D8, no direct caller): stops music, requests event 3 (end of race, priority
  4) for every slot and ends items and loop sounds: probably the QUIT entry (?).
* Pre-roll state 2: `State2TargetPanel` 0x8009B814 (text 84 TARGET and a time) and
  `State2PlayerPanel` 0x8009B5AC (per human panel, text 223).

### 2.7 HUD (0x80098878, 0x80098BC4, 0x8009A758, 0x80099614)

The score rows of the VS family panels (`HudScoreRow` entry 0x80098BC4 / body 0x80098BE0 and
`HudScoreIcons` 0x80098878) pick the sprite set by the win threshold (state word 0x80065A14 bits
25-29, "FIRST TO n WINS": 8 -> sheet offset +924, 12 -> +952, 16 -> +980, 20 -> +1008) and draw
that many icons per racer with a 500 ms blink (`ClockNow % 500 < 250`). `HudPanelPosition`
(0x8009A638) ends with a tail at 0x8009A71C that scales the panel offsets by the screen width / height words 0x80079258 / 0x8007925A
(a label of `HudPanelPosition`, not a function). Not read: 0x80099614 (HUD pass
driven by 0x80099930), 0x8009A758 (sprite 32 fade object, sound 10), panel rectangle lookups
0x8009AE54 / 0x8009AEBC (per player or per team rectangle / colour slot, mode 1 uses the team).

### 2.8 Camera framing (0x80096668, 0x80096858)

`RaceFramingBounds` and `RaceFramingScreenBounds` compute the bounding box of the racers that take
part in the shared screen (world positions +400 / +404 / +408, or screen positions +808 / +810);
both return the count. They are the inputs of the zone camera (preset 6) in `RaceViewCamera`
(0x80096EE0, 0x80096F50).

### 2.9 Circuit objects: palette objects (0x800B9E08, 0x800BA810, 0x800BA0FC, 0x800BA258)

Type 14 blends two colour triples per palette entry (`ObjKind14ColourBlend` 0x800B9E08: fraction
elapsed / duration, RGB555 result), the swap helpers 0x800BA0FC / 0x800BA258 flip the A / B
triples and draw a new random wait. Type 17 is a **palette colour cycler**
(`ObjKind17PaletteCycle` 0x800BA810: a chain of nibble pairs rotates palette entries every
period).

### 2.10 Attack code (0x800B3CFC, 0x800B7100, 0x800B4B1C, 0x800B3638-0x800B3AEC)

* `AttackLevelCap3` (0x800B3CFC): clamps the charge level in use (+0x2A0 bits 8-10) to 3; it is one
  of the callbacks of the table at 0x80085700 (entries 0x80085714, 18, 30, 34).
* `AttackButtonsRead` (0x800B7100): reads pad actions 14 and 15 (the two attack buttons) for
  `RacerItemGive`; both outputs are 0 while the item word bits 21-23 are set and +0x320 bit 11 is clear.
* 0x800B3868, 0x800B38E8, 0x800B3968, 0x800B39EC, 0x800B3A6C, 0x800B3AEC (six near identical 32
  instruction callbacks) are search callbacks of the EXE object walker: they write the best
  candidate into 0x80076604 / 0x80076618 (the same keys `RacerEffectFind` uses at 0x80076604..14)
  comparing byte +248, byte +326 and word +268 of the object; 0x800B3638 is a longer variant with
  `Sqrt` and `VecDot`. Roles per variant not resolved.

## 3. Open questions

1. What the six search callbacks at 0x800B3868..0x800B3AEC look for (effect objects of a racer, by
   id and owner?), and who passes them to the walker (no direct callers).
2. The conditions of the second path of `RaceWindowElimination` (bit 22 of 0x80065A14) and what
   states 22 and 55 are (`RacerInAttackOrRespawnState`).
3. The per-human callbacks 0x800A2850 / 0x800A2AD0 (run each 500 ms from 0x800A2E20, circuit 12
   variant): not decoded (640 / 684 bytes).
4. Which attack each reaction state belongs to (needs the SA module code, `mngcode.py SA`), and the
   exits of states 24, 30, 31, 32 which are not in the list (already `understood` or not found).
5. The `E_8003922C` effect (palette restore?) and the role of the timer slot k4 of effects other
   than 36.
6. `ObjCreateKind50` is named at 0x800BB550, which is the body; its entry is 0x800BB548
   (`G_800BB548`, 2 instructions). The 8-byte `jr ra` stubs before other named functions
   (0x800AC6F4, 0x800ACD50, 0x800AD6B8..) are empty callbacks of their own, not entries; only the
   rows marked "ENTRY" are true splits.
7. Large functions not read: 0x80085B38 `ObjectModulesHook`, 0x80095440 effect 36 draw, the
   effect draws of section 2.4, 0x800A075C point win banner and its helpers (0x8009FDCC,
   0x8009FEE0, 0x800A0194, 0x800A0418, 0x800A0568), 0x800A2344 `RacerKnockOutScore`, 0x80099614,
   0x8009A758.

## 4. Proposed rows (file `scratchpad/w24/rows.py`, not applied)

| Address | Name | Level | Proof / evidence |
|---|---|---|---|
| `0x80085790` | `AttackModulesRelocate` | understood | 0x800857E8-0x80085858 (mask test, E_8002114C call 0x80085858), 0x80085870-0x80085880 (jump table 0x80084B48), 0x80085894-0x80085AF4 (EffectCallbacksRelocate calls) |
| `0x800A565C` | `EffectCallbacksRelocate` | understood | 0x800A5664-0x800A57BC: five copies at +0 / 272 / 544 / 816 / 1088, range test (sltu a2, t1), subu a3; tables found by scanning (effect 36 start 0x800BE518, draw 0x800BE738, end 0x800BE848, timer 0x800BE958) |
| `0x80085D0C` | `AttackModulesFree` | understood | 0x80085D30 (mode 3 skip), 0x80085D6C (free), 0x80085D80-0x80085DB8 (clear), 0x80085DD8 |
| `0x80085DF8` | `ObjectModulesFree` | understood | 0x80085DF8 / 0x80085E00-0x80085E70 (same loop on table 0x80065654), call 0x800A440C in RaceDraw; mask 0x80065658 = DOB mask (items-triggers.md) |
| `0x800A2FB8` | `RaceSceneBuild` | understood | call list 0x800A2FC4-0x800A30B8 (describe) and race-states.md row 0; caller 0x800A31E8 |
| `0x8009A93C` | `RaceSpriteSheetLoad` | understood | 0x8009A958 (E_8003C570), 0x8009A960-0x8009A970 (descriptor +16 -> 0x800BDDB4); particles.md line 157 |
| `0x8009A97C` | `RaceSpriteSheetUnload` | understood | 0x8009A988 (MngUnload), 0x8009A998 |
| `0x8009C750` | `PauseMenuLine` | understood | 0x8009C7B4 (DrawText flags 18), 0x8009C7C0 (y += height + 6), 0x8009C7D4-0x8009C7F8 (highlight), 0x8009C808-0x8009C828 (extent max) |
| `0x8009DFB8` | `PauseMenuLinePtr` | understood | 0x8009DFC0-0x8009DFC8 |
| `0x8009DFDC` | `PauseMenuToggleRow` | described | (described: confirmed) |
| `0x8009E174` | `PauseMenuToggleRowB` | described | (described: confirmed) |
| `0x8009E054` | `PauseMenuValueRow` | described | (described: confirmed) |
| `0x8009E0E4` | `PauseMenuValueRowB` | described | (described: confirmed) |
| `0x8009DE60` | `PauseFlagGet` | understood | 0x8009DE60-0x8009DE64 |
| `0x8009DE70` | `PauseFlagUpdate` | understood | 0x8009DE74-0x8009DE88 |
| `0x8009D7B0` | `PauseUpdate` | understood | 0x8009D7D8 (PauseMenuBuild), 0x8009D834 (PadConfig), 0x8009D8B0 (MenuInput), 0x8009D924-0x8009DA08 (rows 9-13), 0x8009DA74-0x8009DA8C, 0x8009DAB4 (StateMachineRequest) |
| `0x8009D63C` | `PauseMenuClose` | described | (described: confirmed) |
| `0x8009C5D8` | `RaceAbort` | described | (described: guessed) |
| `0x8009C84C` | `PauseMenuTitle` | described | (described: confirmed) |
| `0x80098BC4` | `HudScoreRow` | described | (described: guessed) |
| `0x80098878` | `HudScoreIcons` | described | (described: guessed) |
| `0x8009B814` | `State2TargetPanel` | understood | call 0x8009C398 from State2Update; TextGet(84) + FormatTime (describe); race-states.md row 2 |
| `0x8009B5AC` | `State2PlayerPanel` | understood | call 0x8009C3B8 from State2Update; TextGet(223), SpriteDraw2D / RectFill (describe); race-states.md row 2 |
| `0x8009E4E8` | `ResultPanelTimeRow` | described | (described: guessed) |
| `0x800A12C0` | `RaceWindowElimination` | understood | 0x800A12F8-0x800A1370 (window 472 x 236), 0x800A13E0-0x800A1450 (flag bit, screen coords +808/+810, outside test), 0x800A1460-0x800A1478 (last placed), 0x800A14F4-0x800A1568 (knock-out, preset 6, sound 14), 0x800A15D8-0x800A1738 (second path, 500 ms), 0x800A1744-0x800A1758; caller test 0x80099A24-0x80099A54 |
| `0x800A0F60` | `TeamsLastTeamResolve` | understood | 0x800A0FC4-0x800A101C (distinct teams: bit mask of record +44, counts s4 / s5), 0x800A1024-0x800A102C (one team, >= 2 racers), 0x800A1078-0x800A108C (lowest +600), 0x800A10F8-0x800A1108 (RacerFallOut), caller 0x800A1758 (mode 1) |
| `0x800A2F20` | `RacerInAttackOrRespawnState` | described | (described: confirmed) |
| `0x800A2850` | `RaceStartPerHumanA` | described | (described: guessed) |
| `0x800A2E20` | `RaceStartPerHumanDispatch` | described | (described: confirmed) |
| `0x800BAE48` | `RaceObjType1Slot0` | described | (described: confirmed) |
| `0x800BAE74` | `RaceObjType1Draw` | understood | 0x800BAE88-0x800BAF54 (ids 19 / 20, RacerEffectAttach(0, 5) at 0x800BAEC8, E_80030E58 at 0x800BAF34) |
| `0x800BAF68` | `RaceObjType1Slot8` | understood | 0x800BAF78-0x800BAFD8 |
| `0x800BAFEC` | `RaceObjType1Destroy` | understood | 0x800BAFF4-0x800BAFFC |
| `0x800BB010` | `RaceObjType2Slot0` | understood | 0x800BB020-0x800BB090 (ParticleSpawn(24, 20) at 0x800BB024, flags 0x800BB074) |
| `0x800BB0A4` | `RaceObjType2Draw` | understood | 0x800BB0BC-0x800BB104 (CameraMatrixSet, SphereVisible 819, flag 0x10000) |
| `0x800BB11C` | `RaceObjType2Slot8` | understood | 0x800BB134-0x800BB1B4 |
| `0x800BB1C8` | `RaceObjType2Destroy` | understood | 0x800BB1DC-0x800BB1E4 |
| `0x800BAA0C` | `RaceObjType3Draw` | understood | 0x800BAA14-0x800BABB8 (472 radius test 0x800BAAEC, height test 0x800BAB00-0x800BAB14, RacerStun 0x800BAB38, state 34 checks 0x800BAB48-0x800BAB98) |
| `0x800BB1FC` | `RaceObjType3Slot0` | understood | 0x800BB1FC (sh zero, 104(a0)) |
| `0x800BB20C` | `RaceObjType4Draw` | understood | 0x800BB2E0-0x800BB320 (VecLength < 205, height 20, VecScale 2048 on racer +468) |
| `0x800BB204` | `RaceObjType4Slot0` | understood | 0x800BB204 (jr ra) |
| `0x800BB360` | `RaceObjType5Slot0` | understood | 0x800BB360 (sw zero, 76(a0)) |
| `0x800BB368` | `RaceObjType5Slot8` | understood | 0x800BB368 (jr ra) |
| `0x800BABE4` | `RaceObjType5Draw` | understood | 0x800BAC1C (ParticleSpawn(22, 29)), 0x800BAC7C (+224), 0x800BACE0-0x800BAD28 (visibility) |
| `0x800BB370` | `RaceObjType5Destroy` | understood | 0x800BB380-0x800BB38C |
| `0x800BB3A4` | `RaceObjType6Slot0` | understood | 0x800BB3A4 (sw zero, 76(a0)) |
| `0x800BB4FC` | `RaceObjType6Slot8` | understood | 0x800BB4FC (jr ra) |
| `0x800BB3AC` | `RaceObjType6Draw` | understood | describe: ParticleSpawn(16, 25), SphereVisible(409), 0x800BDDB4 |
| `0x800BB504` | `RaceObjType6Destroy` | understood | 0x800BB510-0x800BB51C (same shape as type 5 destroy) |
| `0x800AC1F0` | `EffectDrawNop0` | understood | slot 0x800BE6A8 holds it (table scan); body is jr ra |
| `0x800AC02C` | `EffectDrawNop1` | understood | slot 0x800BE6AC; jr ra |
| `0x800ACB60` | `EffectDrawNop12` | understood | slot 0x800BE6D8; jr ra |
| `0x800AC6F4` | `EffectEndNop10` | understood | slot 0x800BE7E0; jr ra |
| `0x800ACD50` | `EffectEndNop14` | understood | slot 0x800BE7F0; jr ra |
| `0x800B9E08` | `ObjKind14ColourBlend` | understood | 0x800B9E0C-0x800B9EDC (fraction a2 / [a0+80], channel lerp, RGB555 pack); doc circuit-objects.md type 14 |
| `0x800BA810` | `ObjKind17PaletteCycle` | understood | 0x800BA830-0x800BA8CC (ClockNow vs +80, nibble chain 0x800BA884-0x800BA8B0, period s16 +8) |
| `0x800BA0FC` | `ObjKind14SwapA` | described | (described: confirmed) |
| `0x800BA258` | `ObjKind14SwapB` | described | (described: confirmed) |
| `0x800B3CFC` | `AttackLevelCap3` | understood | 0x800B3CFC-0x800B3D24 (bits 8-10 >= 4 -> 3); table entries 0x80085714/18/30/34 |
| `0x800B7100` | `AttackButtonsRead` | understood | 0x800B7120-0x800B7188 (two PadAction calls, actions 14 / 15), caller 0x800B4850 in RacerItemGive |
| `0x800B4B1C` | `AttackVariantHasTargets` | described | (described: confirmed) |
| `0x80096668` | `RaceFramingBounds` | understood | 0x800966CC-0x80096824 (state bit test 0x800966E4, +400/404/408 min/max, count s2) |
| `0x80096858` | `RaceFramingScreenBounds` | understood | 0x800968BC-0x800969B8 (+808 / +810 min/max), caller 0x80096F50 |
| `0x80096558` | `Effect36Create` | understood | 0x80096580 (RacerEffectAttach(0, 36)), 0x80096594-0x800965C0 (fields) |
| `0x800965E0` | `Effect36CreateB` | described | (described: confirmed) |
| `0x80096390` | `Effect36End` | understood | 0x800963C0-0x80096460 (kinds 2 / 7, state 26 test, RacerControlStateLow 6, EffectObjectRelease); table slot 0x800BE848 |
| `0x80096478` | `Effect36Timer` | understood | 0x800964A4-0x800964EC (life 250, two ColorTweenStart), table slot 0x800BE958 |
| `0x800AD004` | `StunAreaUpdate` | understood | 0x800AD024-0x800AD050 (copies), 0x800AD100-0x800AD11C (VecLength vs +32, RacerStun) |
| `0x800AD6E0` | `WakeTrailEffectStart` | understood | 0x800AD6F4-0x800AD778 (HeapAlloc 2340, 15 x 156 clear, ClockNow, 0x800AA254) |
| `0x800AD798` | `WakeTrailEffectEnd` | understood | 0x800AD7A0-0x800AD7A4 (free [+260]) |
| `0x800AC490` | `FallEffect9End` | understood | 0x800AC49C; table slot k3 id 9 |
| `0x800AC900` | `FallEffect11End` | understood | 0x800AC914-0x800AC92C; table slot k3 id 11 |
| `0x800ACEE4` | `FlattenEffectEnd` | understood | 0x800ACEEC; table slot k3 id 15 |
| `0x800ACB68` | `FallBurnEffectEnd` | understood | 0x800ACB7C-0x800ACB84; table slot k3 id 12 |
| `0x800AF90C` | `PowerUp1Use` | understood | power-up record +0x14 at 0x800BF124 (type 1); items-triggers.md line 96; RacerEffectAttach(16) and ColorTweenStart 500 (describe) |
| `0x800AFA14` | `PowerUp3Use` | understood | power-up record +0x14 at 0x800BF154 (type 3); RacerEffectAttach(18), ColorTweenStart 1000 |
| `0x800AFA9C` | `PowerUp4Use` | understood | power-up record +0x14 at 0x800BF16C (type 4); RacerEffectAttach(17), ColorTweenStart 500 |

## Batch 67

Scope: GAME.BIN starts that were not `understood` when this batch ran (235 starts, symbols as of
2026-12-03), minus the physics path and the starts that are not functions. 71 rows proposed (64
understood, 7 described), file `scratchpad/w26/rows.py`, not applied. Every address of the rows was
checked against `g.starts('GAME.BIN')`; only entries are named (bodies 8 bytes after an entry are
not: 0x800A075C, 0x800A0420, 0x80085E00, 0x80099A08, 0x80099CE4, 0x8009C854, 0x8009D644, 0x8009D7B8).

### Starts that must not be named

* Data: 0x800BD880 is the bonus-round time limit table `{60000, 50000, 40000, 0}`, not code.
* Labels / tails with no caller and no table word (judged from the callers and a word scan of every
  segment; the first six were read as code fragments): 0x800B6FD4, 0x800B6FEC, 0x800B700C,
  0x800B7820, 0x800B787C, 0x800B7884, 0x800B3D28 (a `jr` jump-table case next to
  `AttackLevelCap3`), 0x800BCCF0 (loop tail of the previous function); 0x800BB8DC, 0x800BB8E4,
  0x800BB8F0 and 0x800BBCAC were only checked for callers and table words (none), not read.
* Not read (physics path, excluded as in batch 65): 0x80086828, 0x8008BE7C, 0x8008D2BC, 0x8008DB34,
  0x8008DB6C, 0x8008DCD8, 0x8008F7D0, 0x8009414C-0x800944D8.

### Reaction states (control states 17, 23-36)

Which event reaches which state (rule list 0x800BDF78, decoded again: event 15 + n goes to state
21 + n for n up to 10, event 26 -> 34, 27 -> 35, 28 -> 36, 37 -> 33, 35 -> 48; event 0 from 27 -> 32
and from 36 -> 37) and who sends it (SA modules from `items-triggers.md`, DOB modules from
`mngcode.py DOB`):

| State | Event | Sender found | What the handler does (proof in the rows) |
|---|---|---|---|
| 23 | 17 | `RacerCollide`, floor trigger 3 (collisions.md) | slide zone: bits 31, 23, 22, 19, animations 9-12 by +0x320 bits 12-13 |
| 24 | 18 | MESME attack 1, effect 24 | steering swapped / wobbly (+0x320 bit 0) until effect 24 ends (State24Exit) |
| 28 | 22 | none found (no SA / DOB / EXE site with constant 22) | racer stopped and spun (rate 227) |
| 30 | 24 | DYNAMO attack 2, racer at the centre | animation 27, hold up to 3000 ms, then back to racing |
| 31 | 25 | DOB module 18 (circuit object type 47, BATHROOM drain (?)) | animation 25, same hold logic |
| 32 | 0 from 27 | V4 attack 1 hit follow-up | keeps animation 27, same hold logic |
| 33 | 37 | none found | holds animation 27 on its last frame, goes to the next track, leaves outside animations 26-29 |
| 34 | 26 | none found | palette flash 35939 (mode 6) + effect 61 particles; exit restores the palette |
| 36 | 28 | MESME attack 2, effect 25 holds the victim | flags only, the effect drives it; 37 follows by event 0 |

States 30, 31, 32 share one body shape (hold time = min(+0x378, 3000) ms; once `StateElapsed` passes
it and the animation reports its last frame the code selects animation track 2; event 6 when the
animation id is no longer the state's own). The exits 28, 33, 34, 36 and 17 clear exactly the bits
their enter set and call `RacerSetMoveMode(1)` only when `+0x31C` bit 0 (AI driven) is set.
State 24 is the one with a gameplay consequence found here: MESME attack 1 swaps the human steering.

### Race ranking (corrects the names "per human")

`0x800A2850` and `0x800A2AD0` are not per-human callbacks. They are the **comparators** of the EXE
helper `E_80044A18(count, cmp)`: it builds the byte array 0..count-1, sorts it with the EXE sort
0x8005453C (element size 1, comparator `cmp`) and writes each racer position into byte `+0x258`
(0x80044A18-0x80044AA0). `RaceStartPerHumanDispatch` (0x800A2E20) is therefore the **ranking
refresh**: once per 500 ms slot of the race clock 1 (the clock rounded down to 500 ms is kept in
0x800BDF38), mode not 3, it sorts with 0x800A2850, or 0x800A2AD0 on circuit id 12. `State0Exit` does
the first ranking. Keys of the comparator: stopped racers first (+0x31C bit 12, ties by the old
rank), then the racing flag, bit 11 (lap line), laps left +0x259 (fewer first), +0x25B when
+0x259 is 15, and last the track progress +0x230 (larger first); the circuit-12 variant adds the
bytes +0x262 and +0x261. The middle keys were read, their exact order not re-verified.
Proposed names: `RacerRankCompare`, `RacerRankCompareCircuit12`, `RaceRankUpdate`.

### VS knock-out scoring (`RacerKnockOutScore` 0x800A2344)

Run from the falling states 16 / 17 when a racer is out. Points are a **signed byte table at
0x800BDF3C, 8 bytes per racer count (count - 2)**, indexed by the elimination order (counter byte
0x800BDF34): 2 racers `{-1, +1}`, 3 racers `{-1, 0, +1}`, 4 racers `{-2, -1, +1, +2}` (the next
row starts `{-2, -1, 0, +1}`). The points go to the score byte `state +0x364 + player` (the team record
+44 in mode 1), a negative total clamps to 0, reaching the win threshold (state +8 bits 25-29) sets
the "match won" return when the racer holds rank 0 (else the score stays at threshold - 1). The racer
is marked out (`+0x324` bit 2, out time +0x25C = clock + 2000, order byte +0x260). When one racer is
left the function scores it by recursion and requests event 43 (match won, state 51) or 42 (POINT
WIN, state 50) with priority 4, then copies the survivor bytes +0x259 / +0x25A / +0x25B to every
racer.

### Motion blur and the HUD driver

`FeatureOn(3)` is the MOTION BLUR cheat (`frontend.md` list). `0x80099930` (called every frame by
`RaceUpdate` 0x800A4010) sets the state byte 0x800BDD58 to 1 while the cheat is on and 0 otherwise,
runs `0x80099614`, the ranking refresh and `FrameModelsUpdate(1)`. `0x80099614` in state 2 emits a
128 x 128 sprite grid (semi-transparent, texpage 0xE1000200) that copies the display page back over
the new frame, which is the blur; state 1 draws one textured quad and moves to 2 (its purpose not
decoded). `0x8009A9EC(flag)` arms or clears the state and is also called by `PauseMenuBuild` and
`State56Update` (arg `E_8003419C() == 0`). This answers the open question of `hud.md` for
0x80099614 and 0x80099930.

### Pause menu details

The four words at 0x800BDEB4 (0x8009DE8C, 0x8009DED4, 0x8009DF1C, 0x8009DF64) are the **style table
of the pause screens** (`MenuSetStyle` at 0x8009CD78, seven screens): move sound 19, value sound 19,
link sound 20, back sound 21 (only when the screen has a parent, a0 +32). The six callbacks
0x8009E1EC, 0x8009E224, 0x8009E2BC, 0x8009E334, 0x8009E3FC, 0x8009E460 are the enter / leave pairs
of the GRAPHICS, SOUND and VIBRATION screens. The leave callbacks take the flag (frontend.md: 1 =
BACK or Triangle, 0 = OK): flag set restores the working bytes 0x800C1208..0F from the state bytes
(+0x3A8..+0x3AE, +0x39F), flag clear commits them.

### Circuit object tables

The hook table 0x800BF9C8 has rows of 40 bytes whose first five words are create, reset, tick, draw,
destroy and whose next five words are the unrelocated copy made by `ObjectModulesHook`
(0x80085B38: the DOB module relocation, see the row). With it the following starts were placed:
type 1 reset 0x800BC744 (empty), type 36 reset 0x800BC4B8 (empty), type 51 reset / destroy 0x800BB540
/ 0x800BB548 (empty; correction of open question 6: 0x800BB548 is not the entry of `ObjCreateKind50`,
which starts at 0x800BB550 and has no 2-instruction entry), type 61 reset 0x800BC3EC (clears +80),
type 62 reset 0x800BBDC0 (empty), type 65 reset 0x800BD514 (clears byte +80) and draw 0x800BD51C
(empty), type 67 reset 0x800BD840 (empty) and destroy 0x800BD848 (`ObjectExpire` of +80, then the
default destroy).

### Effect-count cap callbacks (the six search callbacks of open question 1)

0x800B3868, 0x800B38E8, 0x800B3968, 0x800B39EC, 0x800B3A6C, 0x800B3AEC are referenced from the
**entry functions of the attack modules** (lui / addiu pairs in the SA modules, not by data words):
each entry first tests a count word (0x800BF008, `< 12` or `< 9`) and, when the cap is reached,
walks the objects with 0x80052470 and this callback, and ends the best candidate with 0x8003112C
before attaching a new effect. The callback matches an effect object (kind +28 = 3, effect id +248 =
key[8], a tag byte = key[12]) and keeps the one with the smallest word (+268 or +260). Mapping:
0x800B3868 ROACH effect 42 (SA module 0x800C98B8, cap 12), 0x800B38E8 WALDO effect 48 (0x800C9AD8,
cap 9), 0x800B3968 BEATBOX effect 53 (0x800C98A8, cap 12), 0x800B39EC TOXIN effect 54 (0x800C98A8,
cap 9), 0x800B3A6C ROACH effect 41 (0x800C99A4, cap 12), 0x800B3AEC VORTEX effect 21 (0x800CC364,
cap 9). The variants differ only by the tag-byte offset (+326, +278, +284, +264, +312, +270). Whether
the smallest field is the oldest effect and what the tag byte is: not decoded (?).

### Other rows

`RaceGoUpdate` (GO sprite 1000 ms, blinking banner 5000 ms), `PointWinBannerStart` (first tick of
state 50), `ObjectModulesHook`, `AttackModuleGate` (+0x2B0 callback, answer kept in +0x2AC),
`ReentryEffectEnd` / `FallEffect1End` (palette restore, racer scale +0x304 = 57, 114 with
FeatureOn(10), x 1.8 on locomotion 4), the racing state updates 7 / 8 / 9 / 10 / 11 (first racer
runs `RaceGoUpdate`), `State0Update`, `State1Update`, `State56Exit`, the HUD helpers `HudPanelRect`
(0x8009AE54, 8-byte panel rectangle slot of a racer at 0x800C1168 + 8 * slot) and the empty stub
0x8009C264 called by `RaceSceneBuild`. The POINT WIN animation body (0x800A075C and its helpers
0x8009FDCC, 0x8009FEE0, 0x800A0194, 0x800A0418 / 0x800A0420) is only
described: a phase counter in 4096ths (0x800C1248) drives clip rectangles and coloured bands around
the screen centre; the draw order and the colours were not decoded.

### Correction of an earlier reading

`ReentryAuraEffectUpdate` (0x800AC36C, effect 7): it ends the effect as soon as the racer leaves the
racing states 7-11 (0x800AC3A0-0x800AC3B4 sets the life word +4 to 0), and fades when the clock
passes the untargetable time +0x28C; `particles.md` says it lasts while the racer is in the re-entry
states. Not edited here (no other doc is touched), the row stays described.

### Not done / open questions

1. Event senders for states 28 (event 22), 33 (event 37) and 34 (event 26): no constant 22 / 26 /
   37 found in the SA and DOB modules or the EXE; they may be computed or unused.
2. What `E_80044A18`'s positions are used for besides the HUD (+0x258 rank) is already covered by
   `hud.md`; the middle comparator keys deserve a second read.
3. State 1 of `MotionBlurDraw` (the single quad).
4. The effect draw callbacks (0x80095440, 0x800A5F10, 0x800A99E4, 0x800A7AE8, 0x800A88DC, 0x800A8F4C,
   0x800AD7C0, 0x800ADBA0, 0x800AFDD8, 0x800A5CDC and the unnamed 0x800A80F0, 0x800A9548, 0x800AA254,
   0x800AA598, 0x800AAF6C, 0x800A53C8, 0x80095024), the result panels (0x8009E4E8, 0x8009E710),
   `PauseScreenDraw`, `RaceAbort`, the object kind ticks (7, 8, 29, 32, 61, 62, 66, 67) and the
   attack code 0x800B3638 / 0x800B4C54 / 0x800B4E84 / 0x800B5F4C / 0x800B6220 / 0x800B6530 were
   not read in this batch.
5. Sender of the slide banner pair 0x8009B020 / 0x8009A758 (no static caller in any segment).

## Batch 69

Scope: GAME.BIN starts not `understood` (171 listed by `funcs.py list`), minus the physics path
(batch 65), data, labels, fragments and body halves. 101 rows proposed (80 understood, 21
described), file `scratchpad/w28/rows.py`, not applied. Every row address was checked against
`g.starts('GAME.BIN')`. No game data is quoted.

### Not named (new in this batch)

* Body halves of split functions: 0x800B9398 (body of the entry 0x800B9390, the type 7 per-racer
  routine), 0x800BCB74 (body of the type 44 pool tick entry 0x800BCB6C), 0x800BAA14 (type 3 draw
  body), 0x80099A08, 0x80099CE4, 0x800A0420 (body of the entry 0x800A0418), 0x800A075C (body of
  0x800A0754; read in part, see below), 0x8009AEF8 (second half of `HudPanelColour`), 0x8009AE8C
  (panel rectangle pointer helper, no caller or table word in any segment).
* Fragments with registers used before being set or no caller / table word: 0x8009A71C, 0x8009A9C0
  (v1 read before written), 0x8009AA10 (clears the motion blur state word 0x800BDD58, no caller or
  table word found, left unnamed), 0x8009B018 (`jr ra; v0 := 0`), 0x800B3D28 (jump table case),
  0x800BB8DC / 0x800BB8E4 / 0x800BB8F0 (three 8-12 byte setters of the type 32 object, no caller or
  table word: `+116 := a1`, `+120 := 1`, `+120 := 0`), 0x800B6FD4..0x800B7884 (as in batch 67),
  0x800BBCAC, 0x800BCCF0, 0x800BD880 (data).

### Attack code (0x800B3638-0x800B6530)

The attack code is a chain: `RacerItemGive` (0x800B3DA4) calls the release routine 0x800B4E84 when
the attack button is read (`AttackButtonsRead`), which picks the record and writes the state, and
that routine attaches the indicator effect 3 or 4.

* `AttackIndicatorCreate` 0x800B4E84 is the whole release, not only the indicator. Record pick:
  power-up `0x800BF0F8 + type * 24` (item word bit 19, type in bits 13-18), else
  `0x800BF170 + character * 176 + variant * 88 + (level - 1) * 20` (level = bits 8-10, variant =
  bits 11-12). Then: control state event 13 / 14 priority 3 (0x800B4FB0) unless the record has a
  locked target count or the instant flag; `+0x2B0` := record callback (power-up +20, attack +84);
  duration (+68), start time (+44) and charge cost: `charges := charges - level` unless
  `FeatureOn(2)` (0x800B5210-0x800B5248); item state in bits 21-23 and the **area mode in bits
  24-25** from the record flag bits 3-4 (1 all around, 2 front cone, 3 behind; 0x800B5098-0x800B510C),
  the same three modes `AttackAreaHasTargets` takes. With locked targets (record +0x10 low nibble)
  the state is 5, a 10000 ms hold and the **effect 4** indicator is attached (0x800B5174); without
  targets: flag bits 0+1 give state 3 and a gate call (0x800B52BC), bit 2 gives state 2 (gate call,
  then `RacerItemEnd`), bit 0 gives state 1, bit 1 gives state 4 and the **effect 3** indicator
  with life 500 ms (100 ms when racer +0x31C bit 0 is set). `RacerCharSound(racer, 0, forced)`
  closes both branches. The name keeps the indicator part only; the subsystem was `sound`.
* `AttackAreaHasTargets` 0x800B4C54 `(racer, radius, height, half angle, mode)`: clears item word
  bit 27, then looks for any other racer with +0x31C bit 20 (targetable), `|dy| <= height`, squared
  distance (table +0x338) `<= radius`, and for modes 2 / 3 an angle within the half angle of the
  heading (+0x13E, +2048 for mode 3); it sets item word bit 27 on a hit. `AttackVariantHasTargets`
  0x800B4B1C is its AI wrapper (record lookup for the variant and level, returns the variant or -1).
* `AttackLockTargetsCone` 0x800B6220 is the same scan without the item bit: the racers found (up to
  8) are sorted by the distance table and stored as the racer target list `+0x268` with the count in
  `+0x29C` bits 8-11 (the list `HudTargetMarkers` and the warning sound read). It is called by SA
  module 7 (0x800C991C). `RacersSortByDistanceFrom` 0x800B5F4C does the sort for **all** racers
  around a point (an effect's position) and is called by the TWISTER module (0x800C98C0).
* `TargetWarningSounds` 0x800B6530 (from `RaceUpdate`): sound 22 when a human racer changes from
  not locked to locked (item word bits 28-29 == 2 against the aged bits 30-31), sound 23 when the
  top nibble is 0x9 (previous 2, current 1; what 23 announces is open (?)).
* `Effect42PairSeparate` 0x800B3638 is a seventh search callback of the same family as the six
  of batch 67, but a push-apart: the ROACH module effect 42 start (0x800CB020, key effect id 42,
  tag byte 2) walks the objects and every other effect 42 of the same tag whose radius (+32)
  overlaps the new one is separated along the centre line (`Sqrt`, `VecDot` of the velocity words
  +292..+300). The roaches do not stack.

### Effects

* Effect 3 / 4 indicators: starts 0x800ABB94 / 0x800ABD74 set a 1500 ms rotation tween (+184), a
  size tween (+216 = 122), colour tweens; updates 0x800ABC98 / 0x800ABE00 copy the racer layer byte
  +0x3B8 to +256 and, in the last 500 ms (effect 3) / 1000 ms (effect 4), shrink the size and fade
  to black once (+278). Draws: effect 3 (0x800A8F4C) draws a ring of 25 points (radii 86 / 73) and
  `+279` arc sectors (a full ring when +279 = 63), the first `racer +0x29C & 0x3F` sectors in the
  second colour; effect 4 (0x800A88DC) a ring of 24 points and a marker per locked target, lit by
  `racer +0x29C bits 8-11`. What the sectors count is not established (?).
* **Effect 36** (arc between two racers, DYNAMO / PROJECT X): update 0x80095024 flickers the victim
  palette (random toggle every 50-.. ms, bit 31 of +28), keeps 10 jitter points (`RandSigned` x
  amplitude +22 / +26 with a sine envelope), fades the colours in the last 250 ms, and ends the
  effect when the victim leaves control state 26 (kinds 0-2, 7) or 17. The draw 0x80095440 (3920
  bytes) was not read.
* Shared ring helper `ProjectedRingDraw` 0x800A53C8 (GTE-projected circle of `segments + 1` chords in
  screen space, radius scaled by depth): used by the draws of effects 36, 62, 16 and 17.
  `EffectDiscDraw` 0x800A5CDC (effects 6, 8, 9) draws a flat ring of `+254` slices of `+252` units
  (12 x 341 for effect 6, 15 x 273 for effect 65's start), outer radius +242, width 81.
* **Wake trail** (effect 67): the block of 15 slots of 156 bytes (flag bit 30 = in use, state in bits
  24-29). `WakeTrailEffectUpdate` 0x800A9548 keeps each active slot's two edge points 40 units beside
  the racer, starts the next segment (0x800AA598) once the distance passes the slot limit, and fades
  and frees slots; `WakeTrailSegmentInit` 0x800AA254 takes the first free slot (life 500 / 300 ms,
  width tween 30 -> 184, random grey colour tween). `Effect67Draw` 0x800A99E4 draws the ribbon quads
  (first third read). The segment append (0x800AA598) differs from the init only in using the effect
  object's racer (+12); not further decoded.
* Burn / re-entry family: `FallBurnEffectStart` / `Update` (effect 12) tint the racer white -> black
  (250 ms) and red -> dark (850 ms) while control state 17 and hide it once the second tween ended;
  `ReentryEffectUpdate` (effect 0) runs three stages (stretch to 4915 / 3686 in 150 ms, back to
  4096), scales the head node (`MatrixScaleByVec`) and writes the racer scale +0x304 (57, 114 with
  `FeatureOn(10)`, x 7372 / 4096 on locomotion 4); `ReentryAuraEffectStart` / `Update` (effect 7) end
  when the control state leaves 7-11 and fade at the untargetable time +0x28C (this agrees with the
  correction of batch 67); `FallEffect13End` un-hides parts 1 and 13; `BlastWaveEffectEnd` frees the
  hit area kept in +260; `BlastVictimTintEnd` restores the victim palette.
* Splash / flash: effect 6 start 0x800AD17C and effect 65 start 0x800AD47C (size, colour tweens and
  the ring slice counts above); effect 64 start 0x800AD518 (swing tween 40 -> -2457 in 400 ms, three
  more tweens, colour fade to (47, 0, 0) in 1000 ms) and update 0x800AD628 (restarts a random swing
  of 150 ms whenever the tween ended).
* Stun (effect 63): start 0x800A7088 (particle (3, 30) at the head part, colour tween), update
  0x800A724C steps a stage counter through the table 0x800BEF90 while state 49 and falls out
  (`RacerFallOut(racer, 6)`) after the last stage, draw 0x800A747C draws two jittering star sprites
  in the last stage. The meaning of the stages is open.
* `RacerGaugeRingDraw` 0x800AAF6C (called from SA modules 1, 6, 7) draws a ring around the racer
  covering (max - current) / max of a turn: a progress gauge; what each module feeds it is not read.
  `AngleMidpoint` 0x800AB85C (shortest-way mean of two 4096-per-turn angles, SA module 0) and
  `RacerBumpEffect` 0x800AB9A4 (impact sprite, rumble 4, sounds, from `RacersCollidePairs`) are
  small helpers.
* `ConfuseEffectDraw` 0x800AFDD8 (effect 17) is just `ProjectedRingDraw` (radius 245, 13 segments)
  at the head part; `ShrinkEffectDraw` 0x800AD7C0 (effect 16) adds sparkle sprites;
  `FloatEffectDraw`, `BlastWaveEffectDraw`, `Effect64Draw`, the effect 65 draw 0x800A80F0 and
  `ReentryAuraEffectDraw` were only skimmed (strip / fan counts in the rows).

### HUD, pause and results

* `HudFadeSet` 0x8009ADA4: mode 0 / 1 set the fade tween 0x800C1158 to 2048 / 0, mode 2 tweens
  2048 -> 0 and mode 3 0 -> 2048 in 1000 ms. `OsdSpriteEntry` 0x8009AFE4 returns the sprite entry
  `sheet + 28 * (9 * character + frame + 81)`. `HudPanelBackground` 0x8009AB24: with exactly two
  racers only slot 0 draws the shared score panel (0x80098A90), otherwise each racer draws its row.
  `HudScoreIcons` 0x80098878: one token per point needed to win, tokens up to the lower of two score
  arguments are solid, tokens up to the higher one blink at 4 Hz; the two scores are not identified.
* `ResultPanelTimeRow` 0x8009E4E8 `(racer, x, y)`: the 180 x 27 row of the end-of-race panel
  (portrait, time in mode 3, place number except in mode 4). `ResultPanelDraw` 0x8009E710 was not
  read beyond its calls. `RacerPauseOwnerClaim` 0x8009DDDC records the first eligible racer slot as
  the pause owner (byte 0x800BDED4). The four row callbacks 0x8009DFDC / 0x8009E054 / 0x8009E0E4 /
  0x8009E174 are referenced by `PauseMenuBuild` (0x8009CDD8, 0x8009CF00, 0x8009CEC8, 0x8009CF2C): a
  label from the text id +0 and a state text from the option byte +14 (text 53 / 54, which is
  ON is not read). `RaceAbort` 0x8009C5D8 dispatches on the pause menu result (values 3-6), the
  case 4 cleans the slot racer (effects, item, loop sound, splash, ghost).
* POINT WIN banner: `PointWinBannerClip` 0x8009FDCC selects one of five clip rectangles of the banner
  frame (E_80048600); 0x800A0194 draws an angular wedge in 128-unit slices around the centre and is
  called from the body 0x800A075C (3 + 3 + 2 times); 0x8009FEE0 (colour blend of the frame words
  with a table, 692 bytes) and the body were not decoded further. The banner is built from clip
  rectangles, bands (`PointWinBannerBand` 0x800A0418 entry) and wedges (?).

### Circuit objects

* Type 7 (KIDPARTY x4) is a **racer launcher**: the routine behind the entry 0x800B9390 (body
  0x800B9398) captures each racing racer inside an ellipsoid (control state 46, item ended, sound,
  rumble 22), then throws it along a ballistic arc with three shared helpers, now understood:
  `ArcFlightInit` 0x800BB8F8 (start offset on a 150 unit circle, velocity from distance / time),
  `ArcFlightStep` 0x800BBAA0 (position += v dt, vy += 8192 dt, `RacerSetPosition`, landed flag
  word +0 = 3) and `ArcFlightEnd` 0x800BBBC4 (sets racer velocity words +468 / +472, clears +476..+488,
  final position). The racer is released with event 6. This also fits `circuit-objects.md` (capture /
  ride segment with per-racer slots of 68 bytes).
* Type 61 (DARKROOM) draw 0x800BC098 does more than a halo: while +80 == 1 it fills the screen with
  grey `255 - 30 * +82` (alpha 130) and draws a halo sprite whose size +84 shrinks by 2/3 per frame
  until below 21 (a flash). Who writes +80 / +82 / +84 is not found.
* Types 8, 29, 32, 36, 62, 66, 67, 1, 14, 17, 42, 44 (pool slot tick / draw 0x800BCE14 /
  0x800BCDA4: age += frame time / 2, rise = age / 8, grey level from age / life), 54: the create /
  tick / reset / draw rows confirm the entries of `circuit-objects.md`; type 4 (`G_800BC4C0` /
  `G_800BC58C`, a model with `SwayApply`) is in no circuit; its rows stay described.

### Not done / open questions

1. `Effect36Draw` 0x80095440 (3920 bytes), `ResultPanelDraw`, `SlideBannerUpdate`, the body of
   0x800A075C and 0x8009FEE0 were not read; the effect draws 0x800A5F10, 0x800A7AE8, 0x800A80F0,
   0x800A88DC (second half), 0x800AB610, 0x800AD7C0, 0x800ADBA0 only skimmed (described rows).
2. The two scores passed to `HudScoreIcons`, and what the arc sectors of effect 3 / 4 and the
   target markers represent on screen.
3. What the stages of the stun effect and the argument of `RacerGaugeRingDraw` mean.
4. Which pause menu entry gives which value of `RaceAbort`; which of text 53 / 54 is ON.
5. The difference between `WakeTrailSegmentInit` and the append at 0x800AA598.
6. The type 7 tick 0x800B980C (instance wobble, calls the racer routine) and the type 14 swap
   helpers 0x800BA0FC / 0x800BA258 were not re-read.

## Batch 71

Scope: the 91 GAME.BIN starts that were not `understood` (`funcs.py list GAME.BIN`, 2026-12-03,
606 functions, 515 understood). 45 rows proposed (34 understood, 11 described), file
`scratchpad/w30/rows.py`, not applied. Every row address was checked against `g.starts('GAME.BIN')`
and no existing understood name is changed. The draw table is `0x800BE6A8 + 4 * id` (start
0x800BE488, update 0x800BE598, end 0x800BE7B8); the slot addresses below were read from it. No game
data is quoted.

### Effect 36 (arc between two racer parts)

* `Effect36Draw` 0x80095440 (3920 bytes) is a lightning arc. The kind byte +30 (0-8, jump table
  0x80085468) picks the two end points: the attacker and victim head or body parts through
  `RacerPartPositionGet` (parts 1 or 2), or a position held in the object (+8 / +12, kinds 3-5, with
  an offset +16..+20 for kind 4). The two points give a vector; `FixMul` / `Sqrt` / `Atan2`
  (0x80095910-0x80095988) turn it into a yaw and pitch, a rotation matrix is built from the sine
  table (0x80095994-0x80095AC0), multiplied with the camera (`MatrixMul`, `CameraMatrixSet`) and the
  arc is culled with `SphereVisible` (0x80095B0C). It is drawn as `Sprite3D` strips (`Sprite3DBegin`,
  `Sprite3DPoint`, `Sprite3DColour`, the primitive end call 0x80021464 with 130) over the 10 jitter
  points of the update, in two passes (the colour sets at +80 and +100, one pass when flag bit 30 of
  +28 is clear, two in the flicker state), 4 x 3 columns of quads. Kinds 2 and 7 add, when bit 31 of
  +28 is set (the victim palette flicker of batch 69), a `ProjectedRingDraw` (radius 204, 13
  segments, alpha 130, layer +256) at the head part (0x80096358).
* `Effect36Start` 0x800949B0 sets colour tweens per kind (10 `ColorTweenSet` calls, `TweenStart16`
  0x80094D88 / 0x80095004, two `BiosRand`); colour values not decoded. `Effect36Create` makes kind 6,
  `Effect36CreateB` 0x800965E0 kind 7 (byte +290) and is called by `FallEffectStart` 0x80093BDC with
  life 900 ms at the head part: the arc is also shown on a racer that is falling.

### HUD, pause, results, banner

* `HudScoreIcons` 0x80098878 (points-to-win tokens, bits 25-29 of 0x80065A14), `HudScorePanel`
  0x80098A90 (shared two-racer strip) and `HudScoreRow` 0x80098BC4 + body 0x80098BE0 (per racer, layout
  picked by the points-to-win value 8 / 12 / 16 / 20: sprite sets at sheet +0x39C, +0x3B8, +0x3D4,
  +0x3F0) are the VS score display. `HudPanelBackground` passes the two score bytes
  `+0x35C + slot` and `+0x364 + slot` of the state record (`HudVs` 0x800B80E4-0x800B8100);
  `RacerKnockOutScore` writes the second array, so the first may be the previous score (?): tokens
  below the lower value are solid, tokens up to the higher one blink at 4 Hz.
* `0x80098BE0` is the second half of `HudScoreRow` (it uses the stack arguments the entry kept); not
  a function.
* `PauseScreenDraw` 0x8009DAE4 (760 bytes): frozen world (`WorldDraw`), `PickupsDraw`, `MenuDraw`,
  pad port and multitap flag handling, text 51 (PLAYER), `PauseMenuLine` (text 125 + pad port label),
  the owner panel 0x8009CAC4 (portrait through `OsdSpriteEntry`, two 2-D sprites, `PanelFrameDraw`) and
  `PauseMenuClose` (jal 0x8009DDAC). `PauseMenuTitle` is stored as the heading callback by
  `PauseMenuBuild` at 0x8009CD9C, 0x8009CE80, 0x8009CFC8, 0x8009D32C. 0x8009C948 is a second heading
  builder (prefix from 0x800855C0 when 0x80065DB0 == 3) with no reference anywhere: unused (?).
  0x8009D7B8 is the body of the entry `PauseUpdate` 0x8009D7B0, 0x8009C854 and 0x8009D644 bodies of
  `PauseMenuTitle` / `PauseMenuClose`: not functions.
* `ResultPanelDraw` 0x8009E710 (racer, title text id, second text id): title text, the racer own
  `ResultPanelTimeRow`, optional second text, a time line from the circuit table (+424 of the
  0x80065A0C table, mode 1 only, probably the best time (?)) through `FormatTime`, rows for the other
  human racers, then `PanelFrameDraw`.
* `SlideBannerUpdate` 0x8009A758 read in full: x moves by width / 10 per call, stops at width / 2 - 88,
  sprite 32 blinks (tick % 10 < 7 or moving), sound 10 on the multiples of 10 once at rest. Like
  `SlideBannerInit` it has no static caller or table word.
* POINT WIN banner: `PointWinBannerAnim` (entry 0x800A0754) is called by `State50Update` 0x800A0DE0 and
  its return value ends the state; the bands (12 calls), clips (4), wedges (8) and the new
  `PointWinBannerFan` 0x8009FEE0 (blend factor 0-4096, byte lerp of the banner frame words against the
  table 0x80085678, a fan of 32 slices, alpha 130, one call at 0x800A0BC8) are all called from the body
  0x800A075C. The body itself (1488 bytes) was read only through its calls.
* `PickupsDraw` 0x80099CDC is the 8-byte entry of the pickups overlay body 0x80099CE4 (hud.md section 9);
  the body is not renamed (body half).
* `EliminationCounterReset` 0x800A2D7C clears the byte 0x800BDF34, the elimination order counter used by
  `RacerKnockOutScore`; called by `RacerPlaceOnTrack` 0x800A3168.

### Effects (draw table slot in brackets)

| Effect | Draw | What it draws |
|---|---|---|
| 62 `BlastWaveEffectDraw` 0x800A7AE8 (0x800BE7A0) | expanding ring | PYRA attack 1 blast (update 0x800A7918 is in items-triggers.md): Sprite3D ring at the effect position, radius +32, then a projected ring (11 segments) |
| 64 `Effect64Draw` 0x800A5F10 (0x800BE7A8) | three textured bands | 12 sectors x 4 rows each with scrolling UV (byte +140), `E_800213A8` triangles; which power-up attaches it was not found |
| 65 `SplashEffectDraw` 0x800A80F0 (0x800BE7AC) | two flat ring strips | the jet-ski splash (locomotion.md) |
| 4 `AttackIndicatorBDraw` 0x800A88DC (0x800BE6B8) | ring of 24 points, marker quads | locked-target indicator, lit by racer +0x29C bits 8-11 |
| 7 `ReentryAuraEffectDraw` 0x800AB610 (0x800BE6C4) | one ring strip, radius 106 | the re-entry aura |
| 16 `ShrinkEffectDraw` 0x800AD7C0 (0x800BE6E8) | projected ring (13 segments, jitter 409) + sparkles | shrink power-up |
| 18 `FloatEffectDraw` 0x800ADBA0 (0x800BE6F0) | orbiting sparkle sprites | float power-up |
| 67 `Effect67Draw` 0x800A99E4 (0x800BE7B4) | ribbon strips over the 15 slots | jet-ski wake |
| 63 `StunEffectDraw` 0x800A747C (0x800BE7A4) | two star sprites in the last stage | stun |

All use `MatrixMul` + `CameraMatrixSet` + `SphereVisible` before drawing and finish a strip with the
call 0x80021464 (argument 130, the ordering table slot or alpha (?)).

### Racer and circuit objects

* `WakeTrailSlotsClear` 0x80094700 (from `State20Enter` 0x800B071C): with locomotion 4 and an effect 67
  it clears bit 30 of each of the 15 slots. `WakeTrailAttachOnce` 0x800945F0 is understood (jal
  0x800A3350).
* `ObjKind61Tick` 0x800BC1E4 (DARKROOM, table word 0x800C0358): answers the open question of batch 69:
  the tick writes the flash fields. When idle it looks for a racer with +0x31C bit 6 whose byte +0x374
  equals the record halfword +6, plays a positional sound and sets +80 = 1, +82 = 0, +84 = 2048; +82
  counts frames and at 100 the flash ends (+80 = 0). The draw 0x800BC098 reads them.
* `ObjKind7Tick` / `ObjCreateKind7` are the type 7 hook rows (words 0x800BFAE8 / 0x800BFAE0).
  `ObjKind14SwapA` / `B` 0x800BA0FC / 0x800BA258 have no reference of any kind (no jal, j, branch,
  table word or lui pair): dead code next to the live type 14 tick 0x800BA488 (?).
  `ObjCreateKind4` / `ObjKind4Tick` (words 0x800BFA68 / 0x800BFA70) stay described: type 4 is in no
  circuit.
* `RacerYawSpinStep` 0x800948C4 (racer, scale, interval) adds a pseudo-random spin of 8 possible
  rates to the yaw +0xEC; unreferenced.
* The 7 path / jump helpers 0x8009414C-0x800944D8 have no reference; five of them (0x800941C0,
  0x800942A0, 0x800942C8, 0x80094364, 0x80094400) are `PathYawGet` / `PathAdvance` / `MatrixApply` users
  that offset a point along a path; their callers are not in the game code (the 0x800944D8 one calls
  0x80062CD0, not read).

### Not read

The physics path (0x80086828, 0x8008BE7C, 0x8008D2BC, 0x8008DB34, 0x8008DB6C, 0x8008DCD8,
0x8008F7D0, as in batch 65), 0x80086580 (no reference, calls HUD helpers 0x800992D0 / 0x80099440 /
0x80098E64; only its symbol note was used), `RacerHeadingSnapToLine`, `FallEffect1Update` 0x800AAC50,
`RacerInAttackOrRespawnState` 0x800A2F20 (no reference; states 12, 13, 22, 55), 0x800944D8.

### Count of GAME.BIN functions still not understood

91 before, 34 proposed, so **57 left** if the rows are applied: 14 bodies of split functions
(0x80085E00, 0x80098BE0, 0x80099A08, 0x80099CE4, 0x8009AE8C, 0x8009AEF8, 0x8009C854, 0x8009D644,
0x8009D7B8, 0x800A0420, 0x800A075C, 0x800B9398, 0x800BAA14, 0x800BCB74) and 17 fragments, labels or
data (0x8009A71C, 0x8009A9C0, 0x8009AA10, 0x8009B018, 0x800B3D28, 0x800B6FD4, 0x800B6FEC, 0x800B700C,
0x800B7820, 0x800B787C, 0x800B7884, 0x800BB8DC, 0x800BB8E4, 0x800BB8F0, 0x800BBCAC, 0x800BCCF0,
0x800BD880): 31 starts that are not functions. 26 real functions remain: 8 physics path / unread
(above plus 0x80086580), 7 path helpers 0x8009414C-0x800944D8 (no reference, unused or called by
pointer), and 11 described only: 0x800948C4, 0x8009C948, 0x8009CAC4, 0x8009FEE0, 0x800A2F20,
0x800A5F10, 0x800AAC50, 0x800BA0FC, 0x800BA258, 0x800BC4C0, 0x800BC58C (unreferenced, unused or role
not established).

### Open questions

1. What the two score bytes of `HudScoreIcons` are (previous and current score (?)), and what the
   argument 130 of the primitive end call 0x80021464 is.
2. Which item or object attaches effect 64, and what the stun stages (effect 63) mean.
3. Whether the unreferenced functions (0x8009C948, 0x800948C4, the swap helpers, the path helpers) are
   dead code or are reached through a pointer built at run time.
