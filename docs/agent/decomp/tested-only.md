# C functions tested only against the original code

Written by `not_run.py` from the levels of `symbols.toml`: 1326 functions run in C and were seen running in the game (level `live`); the 242 below
are in C and compared with the original instructions by `tools/tests/test_decomp.py`, but no recorded race or menu route has reached them yet.
A player can reach most of them (other modes, endings, rare screens). Say both numbers wherever the C is described.

## CHARSEL.BIN (5)

`CharselTeamToId` 0x80084DB4, `CharselUpdateTeamPlayer` 0x8008800C, `CharselStepBack` 0x80089E60, `CharselQuitMenuCallback` 0x8008A958, `CharselSplitPrompt` 0x8008AEA4

## EXE (95)

`ArcCos` 0x80019E00, `FixSqrt` 0x8001A0A8, `MatrixMul2` 0x8001A11C, `MatrixMul3` 0x8001A248, `GteGetBackColor` 0x8001A374, `VecDivXY` 0x8001A508, `GteSetRotation` 0x8001A924, `GteSetTranslation` 0x8001A950, `GteBackColourLoadSaved` 0x8001ABA8, `GteScreenOffsetShift` 0x8001AC2C, `PathEvalDual` 0x8001AC6C, `PathEval` 0x8001AC78, `BspPlaneHeightAtPoint` 0x8001B1B0, `SheetDrawSimple` 0x8001E0E0, `LightMatrixMulKeep` 0x80020888, `CameraPresetCycle` 0x80021928, `CameraPresetCopy` 0x80022AF0, `CameraShake` 0x80023674, `InstanceAttachMatrix` 0x800240A0, `ModelDataAnimOff` 0x80024F6C, `AnimTrackIsHold` 0x8002521C, `ModelPrimsPrepare` 0x800253D8, `InstanceMove` 0x80026868, `NodeHide` 0x80026EB8, `NodeShow` 0x80026ED8, `BlockGroupsPark` 0x80027FB4, `PathSeekTag` 0x80028414, `PathEvalPair` 0x800285B4, `RacerFileRecordOf` 0x800290D8, `RacingNodeAt` 0x80029504, `RaceTuningConvertCurrent` 0x80029A0C, `MarkerGet` 0x8002A570, `CdPauseBoot` 0x8002BEF4, `XaSetChannel` 0x8002C334, `PadStickDirections` 0x8002CE0C, `PadButtonsAllPorts` 0x8002D0DC, `PadStickDecode` 0x8002D7F8, `PadAnalogToActions` 0x8002DA00, `PadsScan` 0x8002DB1C, `PadMapAdd` 0x8002E5F8, `PadPlayerOfPort` 0x8002E75C, `PadMultitapFlagGet` 0x8002E8D4, `PadPortInUse` 0x8002E948, `SectorHookStub` 0x8002E978, `FileLoadStateInit` 0x8002FF0C, `EffectObjectEnd` 0x80031290, `EmitterKind2Preset` 0x8003201C, `EmitterKind18Preset` 0x8003237C, `EmitterKind23Preset` 0x80032430, `EmitterKind22Preset` 0x80032508, `EmitterKind6Preset` 0x80032580, `EmitterKind6Hook` 0x800325B8, `EmitterKind25Preset` 0x80032728, `AiHintMove` 0x80033C30, `RacerStickHeadingBuild` 0x800366BC, `ForkChoiceProbability` 0x80037680, `RacerForkChoose` 0x80037774, `PadDigitalSteerGet` 0x80039650, `CharEntry28Ptr` 0x80039A28, `Vec16TweenStart` 0x8003A92C, `PadMapsForMenu` 0x8003AD3C, `BackdropKindBounce` 0x8003B490, `ParticleType11Start` 0x8003D824, `ParticleType12Start` 0x8003D98C, `ParticleType2Start` 0x8003DD38, `ParticleType3Start` 0x8003E04C, `ParticleType10Start` 0x8003E708, `ParticleType29Start` 0x8003F044, `ParticleType13Start` 0x8003F198, `ParticleType14Start` 0x8003F66C, `ParticleType32Start` 0x800405D0, `ParticleType2Update` 0x800407C8, `ParticleType3Update` 0x80040A38, `ParticleType10Update` 0x80040CD0, `ParticleType29Update` 0x80040E84, `ParticleType13Update` 0x80040F58, `ParticleType31Start` 0x80041094, `ParticleType31Update` 0x8004109C, `ParticleType32Update` 0x800411E0, `ReturnZeroStub` 0x80042194, `PlayerCircuitOpen` 0x80042FBC, `SoundVoiceSetVolume` 0x80045870, `SoundVoiceMove` 0x800459B0, `SoundVoiceRefresh` 0x80045DE8, `SoundVoiceMute` 0x800465B0, `SoundVoiceIsOn` 0x800466D8, `SoundVoiceState` 0x80046800, `VSyncPadScan` 0x80047294, `OverlayEventForce` 0x800479DC, `PrimTemplateCopy` 0x80048940, `ColourScale7` 0x800489E8, `StateTimeLeft` 0x800534B8, `MemCardReadData` 0x800564DC, `MemCardFormat` 0x80056E30, `MenuGoTo` 0x80062B20

## FRONTEND.BIN (15)

`MenuFadeBarDraw` 0x80088868, `MenuPromptFrameDraw` 0x800891A4, `MenuDrawPlayerPanel` 0x800893C4, `VibrationScreenDrawStart` 0x80089948, `FrontendPlayerToggleItem` 0x80089A8C, `OptionScreenPosition` 0x8008A270, `SecretOptionRow` 0x8008A6DC, `MenuCbEmptyA` 0x8008A708, `CardSavePromptNo` 0x8008BE84, `CardFormatYes` 0x8008C098, `CardFormatProgressDraw` 0x8008C148, `CardOverwriteYes` 0x8008D080, `TimeTrialCodeText` 0x8008D0B8, `CharStatsDrawStart` 0x8008E120, `CharStatsPortraitDraw` 0x8008E140

## GAME.BIN (94)

`RacerEmptyHookB` 0x80093C80, `RacerHeadingJumpSet` 0x8009414C, `RacerYawSpinStep` 0x800948C4, `Effect36CreateB` 0x800965E0, `HudScoreIcons` 0x80098878, `HudScorePanel` 0x80098A90, `HudScoreRow` 0x80098BC4, `SlideBannerUpdate` 0x8009A758, `HudPanelRect` 0x8009AE54, `HudPanelColour` 0x8009AEBC, `State2PlayerPanel` 0x8009B5AC, `PauseVibrationEnter` 0x8009E3FC, `PauseVibrationLeave` 0x8009E460, `TeamsLastTeamResolve` 0x800A0F60, `BestLapCompare` 0x800A2EE8, `RacerInAttackOrRespawnState` 0x800A2F20, `MusicPlayMusic2Ch1` 0x800A48E8, `MusicPlayMusic2Ch0` 0x800A49A4, `State34FxStart` 0x800A57C0, `State34FxUpdate` 0x800ABA98, `State34FxEnd` 0x800ABB0C, `State34FxDraw` 0x800ABB8C, `EffectDrawNop1` 0x800AC02C, `EffectDrawNop0` 0x800AC1F0, `EffectEndNop10` 0x800AC6F4, `FallEffect8End` 0x800AC810, `EffectDrawNop12` 0x800ACB60, `EffectEndNop14` 0x800ACD50, `BlastVictimTintDraw` 0x800AD450, `Effect64End` 0x800AD6B8, `Effect66Start` 0x800AD6C0, `Effect66Update` 0x800AD6C8, `Effect66End` 0x800AD6D0, `Effect66Draw` 0x800AD6D8, `State12Enter` 0x800B1260, `State53Enter` 0x800B1338, `State21Enter` 0x800B1410, `State25Enter` 0x800B1590, `State28Enter` 0x800B171C, `State32Enter` 0x800B1924, `State33Enter` 0x800B1A14, `State34Enter` 0x800B1B28, `State35Enter` 0x800B1BA4, `State31Enter` 0x800B1C10, `State37Enter` 0x800B1D94, `State12Exit` 0x800B2444, `State21Exit` 0x800B25E4, `State25Exit` 0x800B26E4, `State32Exit` 0x800B288C, `State28Exit` 0x800B29EC, `State33Exit` 0x800B2B2C, `State34Exit` 0x800B2C70, `State35Exit` 0x800B2CCC, `State31Exit` 0x800B2D10, `State37Exit` 0x800B2EA4, `EffectOldestFindRoach1` 0x800B3868, `EffectOldestFindWaldo` 0x800B38E8, `EffectOldestFindBeatbox` 0x800B3968, `EffectOldestFindToxin` 0x800B39EC, `EffectOldestFindRoach2` 0x800B3A6C, `EffectOldestFindVortex` 0x800B3AEC, `HudVsTeams` 0x800B82C8, `ObjKind22Tick` 0x800B89C8, `ObjKind14Reset` 0x800BA548, `ObjKind17Reset` 0x800BA7CC, `RaceObjType5Draw` 0x800BABE4, `ObjTypeCallB` 0x800BAD90, `RaceObjType1Slot8` 0x800BAF68, `RaceObjType2Slot8` 0x800BB11C, `RaceObjType3Slot0` 0x800BB1FC, `RaceObjType4Slot0` 0x800BB204, `RaceObjType4Draw` 0x800BB20C, `RaceObjType5Slot0` 0x800BB360, `RaceObjType5Slot8` 0x800BB368, `RaceObjType5Destroy` 0x800BB370, `RaceObjType6Slot0` 0x800BB3A4, `RaceObjType6Draw` 0x800BB3AC, `RaceObjType6Slot8` 0x800BB4FC, `RaceObjType6Destroy` 0x800BB504, `ObjCreateKind51` 0x800BB538, `ObjKind51Reset` 0x800BB540, `ObjKind51Destroy` 0x800BB548, `ObjKind32SpeedSet` 0x800BB8DC, `ObjKind32ScrollOff` 0x800BB8F0, `RacerMotionClear` 0x800BBCAC, `ObjKind62Reset` 0x800BBDC0, `ObjKind61Reset` 0x800BC3EC, `ObjKind36Reset` 0x800BC4B8, `ObjCreateKind4` 0x800BC4C0, `ObjKind4Tick` 0x800BC58C, `ObjKind1Reset` 0x800BC744, `ObjKind44SlotDraw` 0x800BCDA4, `ObjKind65Reset` 0x800BD514, `ObjKind67Reset` 0x800BD840

## MEMOIRS.BIN (1)

`MemoirsPageCount` 0x800906C8

## PRERACE.BIN (5)

`PreraceControllerPrompt` 0x800C2BC8, `PreraceVoice3` 0x800C2FA4, `PreraceMsgFrame` 0x800C826C, `PreraceMsgLine` 0x800C847C, `PreraceMsgFirstLine` 0x800C8514

## RESULTS.BIN (7)

`ResultsWinsTeamDraw` 0x800C22FC, `ResultsTeamRankMedalDraw` 0x800C26A8, `ResultsTeamRowDraw` 0x800C2E44, `ResultsRankTeams` 0x800C3794, `ResultsMenuSoundValue` 0x800C4A78, `ResultsMenuSoundBack` 0x800C4B50, `ResultsLivesIconZoom` 0x800C4BC8

## TOURNSEL.BIN (6)

`TournselPictureDecode` 0x800854A8, `TournselProgressDrawEntry` 0x80086CC8, `TournselStyleSound0` 0x800876CC, `TournselStyleSound1` 0x80087738, `TournselStyleSound2` 0x800877A4, `TournselStyleSound3` 0x80087810

## TRACKSEL.BIN (14)

`TrackselTournamentListDraw` 0x800879CC, `TrackselTournamentEntryDrawEntry` 0x80087E94, `TrackselCharacterAllowed` 0x80088CF0, `TrackselChangeCharacter` 0x80088E84, `TrackselTimeDigitsDraw` 0x8008972C, `TrackselWinsDigitsDraw` 0x80089DB8, `TrackselResultFrameDraw` 0x80089F80, `TrackselNoop` 0x8008B228, `TrackselStyleSound1` 0x8008EC2C, `TrackselStyleSound3` 0x8008ED04, `TrackselOpenTournamentScreen` 0x8008ED70, `TrackselUnlockAnnounceDraw` 0x8008EE00, `TrackselPrizeHeaderDraw` 0x8008F55C, `TrackselUnlockPictureLoad` 0x8008F6A8
