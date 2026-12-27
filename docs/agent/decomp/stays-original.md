# Functions that stay in their original form, one by one

Why each of these is not rewritten in C. The reason is a judgement: disagree with a line by showing that its path is wrong.

Reasons: W = waits for a frame or holds a main loop (savestates and rewind wait while a C function runs); I = runs from an interrupt; S = Sony's own library linked into the overlay; G = too short for a guard that names its screen; A = the framework holds one C function per address, and another screen's function has it; M = another option package of the project replaces it; B = second half of a function that is in C already (the row is on the entry address).
| Function | Module | Reason | Path |
|---|---|---|---|
| 0x800909AC MemoirsUpdate | MEMOIRS | W | MenuInput > item callback MemoirsExit > OverlayRequest > VSync |
| 0x8008F160 MemoirsSelect | MEMOIRS | W | OverlayRequest > VSync |
| 0x80090B6C MemoirsExit | MEMOIRS | W | OverlayRequest > VSync |
| 0x80090A44 MemoirsFrame | MEMOIRS | W | OverlayAdvance |
| 0x80085120 StrTick | INTRO | W | spins on ctl+8 until the MDEC output interrupt |
| 0x80087A18 ScriptStrTick | SCRIPT | W | spins on ctl+8 until the MDEC output interrupt |
| 0x80084F54 StrOpen | INTRO | W | polls StGetNext 0x80062E68 until the CD interrupt delivers a frame |
| 0x8008784C ScriptStrOpen | SCRIPT | W | polls StGetNext 0x80062E68 until the CD interrupt delivers a frame |
| 0x80085274 StrPlay | INTRO | W | StrPlay > StrOpen |
| 0x80084D70 StrOutDmaDone | INTRO | I | callback of the MDEC output interrupt |
| 0x80084E20 StrOutDmaDoneFlip | INTRO | I | callback of the MDEC output interrupt |
| 0x8008552C IntroUpdate | INTRO | W | state machine > IntroState2 / 3 > StrPlay |
| 0x80085578 IntroDraw | INTRO | W | state machine > IntroState4Draw > OverlayAdvance |
| 0x800856A8 IntroState2CodemastersLogo | INTRO | W | StrPlay |
| 0x800857F8 IntroState3IntroMovie | INTRO | W | StrPlay |
| 0x80085948 IntroState4Leave | INTRO | W | OverlayRequest > VSync |
| 0x80085984 IntroState4Draw | INTRO | W | OverlayAdvance |
| 0x800859A8 DecDCTvlcSize | INTRO | S | libpress (film and picture decoder) |
| 0x800859D8 DecDCTvlc | INTRO | S | libpress (film and picture decoder) |
| 0x80085D28 DecDCTReset | INTRO | S | libpress (film and picture decoder) |
| 0x80085D5C DecDCTin | INTRO | S | libpress (film and picture decoder) |
| 0x80085DD8 DecDCTout | INTRO | S | libpress (film and picture decoder) |
| 0x80085E1C DecDCToutCallback | INTRO | S | libpress (film and picture decoder) |
| 0x80085E40 MdecResetMode | INTRO | S | libpress (film and picture decoder) |
| 0x80085F30 MdecInStart | INTRO | S | libpress (film and picture decoder) |
| 0x80085FC0 MdecOutStart | INTRO | S | libpress (film and picture decoder) |
| 0x8008604C MdecInSync | INTRO | S | libpress (film and picture decoder) |
| 0x800860E0 MdecOutSync | INTRO | S | libpress (film and picture decoder) |
| 0x80086174 MdecStatus | INTRO | S | libpress (film and picture decoder) |
| 0x8008618C MdecTimeout | INTRO | S | libpress (film and picture decoder) |
| 0x80087668 ScriptStrOutDmaDone | SCRIPT | I | callback of the MDEC output interrupt |
| 0x80087718 ScriptStrOutDmaDoneFlip | SCRIPT | I | callback of the MDEC output interrupt |
| 0x80087B58 MdecVlcTableBuild | TOURNSEL | S | libpress (film and picture decoder) |
| 0x80087C48 MdecInit | TOURNSEL | S | libpress (film and picture decoder) |
| 0x80087C7C MdecInDma | TOURNSEL | S | libpress (film and picture decoder) |
| 0x80087CF8 MdecOutDma | TOURNSEL | S | libpress (film and picture decoder) |
| 0x80087D18 MdecCallbackSet | TOURNSEL | S | libpress (film and picture decoder) |
| 0x80087D3C MdecReset | TOURNSEL | S | libpress (film and picture decoder) |
| 0x80087E2C MdecDmaStartIn | TOURNSEL | S | libpress (film and picture decoder) |
| 0x80087E44 ScriptState2Tick | SCRIPT | W | film player |
| 0x80087EBC MdecDmaStartOut | TOURNSEL | S | libpress (film and picture decoder) |
| 0x80087F48 MdecInSync | TOURNSEL | S | libpress (film and picture decoder) |
| 0x80087FDC MdecOutSync | TOURNSEL | S | libpress (film and picture decoder) |
| 0x80088070 MdecStatusRead | TOURNSEL | S | libpress (film and picture decoder) |
| 0x80088088 MdecTimeoutReset | TOURNSEL | S | libpress (film and picture decoder) |
| 0x80088108 MdecVlcDecode | TOURNSEL | S | libpress (film and picture decoder) |
| 0x800881A8 ScriptUpdate | SCRIPT | W | state machine > ScriptState2Tick > film player |
| 0x800881F4 ScriptDraw | SCRIPT | W | state machine > OverlayAdvance |
| 0x80088438 ScriptState3Return | SCRIPT | W | OverlayRequest > VSync, OverlayAdvance |
| 0x80088458 MdecHeaderRead | TOURNSEL | S | libpress (film and picture decoder) |
| 0x80088468 MdecVlcSizeSet | TOURNSEL | S | libpress (film and picture decoder) |
| 0x800884B0 ScriptDecDCTvlcSize | SCRIPT | S | libpress (film and picture decoder) |
| 0x800884E0 ScriptDecDCTvlc | SCRIPT | S | libpress (film and picture decoder) |
| 0x80088830 ScriptDecDCTReset | SCRIPT | S | libpress (film and picture decoder) |
| 0x80088864 ScriptDecDCTin | SCRIPT | S | libpress (film and picture decoder) |
| 0x800888E0 ScriptDecDCTout | SCRIPT | S | libpress (film and picture decoder) |
| 0x80088900 ScriptDecDCTinCallback | SCRIPT | S | libpress (film and picture decoder) |
| 0x80088924 ScriptDecDCToutCallback | SCRIPT | S | libpress (film and picture decoder) |
| 0x80088948 ScriptMdecResetMode | SCRIPT | S | libpress (film and picture decoder) |
| 0x80088A38 ScriptMdecInStart | SCRIPT | S | libpress (film and picture decoder) |
| 0x80088AC8 ScriptMdecOutStart | SCRIPT | S | libpress (film and picture decoder) |
| 0x80088B54 ScriptMdecInSync | SCRIPT | S | libpress (film and picture decoder) |
| 0x80088BE8 ScriptMdecOutSync | SCRIPT | S | libpress (film and picture decoder) |
| 0x80088C7C ScriptMdecStatus | SCRIPT | S | libpress (film and picture decoder) |
| 0x80088C94 ScriptMdecTimeout | SCRIPT | S | libpress (film and picture decoder) |
| 0x8008F748 MdecVlcTableBuild | TRACKSEL | S | libpress (film and picture decoder) |
| 0x8008F838 MdecInit | TRACKSEL | S | libpress (film and picture decoder) |
| 0x8008F86C MdecInDma | TRACKSEL | S | libpress (film and picture decoder) |
| 0x8008F8E8 MdecOutDma | TRACKSEL | S | libpress (film and picture decoder) |
| 0x8008F908 MdecCallbackSet | TRACKSEL | S | libpress (film and picture decoder) |
| 0x8008F92C MdecReset | TRACKSEL | S | libpress (film and picture decoder) |
| 0x8008FA1C MdecDmaStartIn | TRACKSEL | S | libpress (film and picture decoder) |
| 0x8008FAAC MdecDmaStartOut | TRACKSEL | S | libpress (film and picture decoder) |
| 0x8008FB38 MdecInSync | TRACKSEL | S | libpress (film and picture decoder) |
| 0x8008FBCC MdecOutSync | TRACKSEL | S | libpress (film and picture decoder) |
| 0x8008FC60 MdecStatusRead | TRACKSEL | S | libpress (film and picture decoder) |
| 0x8008FC78 MdecTimeoutReset | TRACKSEL | S | libpress (film and picture decoder) |
| 0x8008FCF8 MdecVlcDecode | TRACKSEL | S | libpress (film and picture decoder) |
| 0x80090048 MdecHeaderRead | TRACKSEL | S | libpress (film and picture decoder) |
| 0x80090058 MdecVlcSizeSet | TRACKSEL | S | libpress (film and picture decoder) |
| 0x800C1D68 ResultsUpdate | RESULTS | W | MenuInput > item callback ResultsLeave > OverlayRequest > VSync |
| 0x800C3634 ResultsLeave | RESULTS | W | OverlayRequest > VSync |
| 0x800C1E14 ResultsDraw | RESULTS | W | OverlayAdvance |
| 0x800C4BBC ResultsMenuNoop | RESULTS | G | two instructions (`jr ra; nop`): no guard can tell it from other screens |
| 0x800855F8 TournselExit | TOURNSEL | W | OverlayRequest > VSync |
| 0x80087A30 TournselContinue | TOURNSEL | W | TournselExit > OverlayRequest > VSync |
| 0x800870A0 TournselInit | TOURNSEL | W | FramePeriodSet > VSync |
| 0x8008737C TournselUpdate | TOURNSEL | W | OverlayAdvance |
| 0x800853F8 TournselPictureStripDone | TOURNSEL | I | callback of the MDEC output interrupt |
| 0x800C2E44 PreraceVoice1 | PRERACE | A | same address as ResultsTeamRowDraw (RESULTS), which has the row; its C is written and tested |
| 0x800C2414 PreraceDrawNone | PRERACE | G | two instructions (`jr ra; nop`) |
| 0x800C21EC PreraceUpdate | PRERACE | W | StateMachineTick (state table: State1Enter waits) |
| 0x800C2238 PreraceDraw | PRERACE | W | StateMachineDrawAll (state table: State56Update waits in OverlayAdvance) |
| 0x800C241C PreraceState0 | PRERACE | W | CdWaitIdle |
| 0x800C2570 PreraceState1 | PRERACE | W | CdWaitIdle |
| 0x800C2610 PreraceState2 | PRERACE | W | CdWaitIdle |
| 0x800C27FC PreraceState6 | PRERACE | W | OverlayAdvance |
| 0x800C2394 PreraceLoadCharacterSet | PRERACE | W | PreraceInit > CdWaitIdle |
| 0x800C1EC0 PreraceInit | PRERACE | W | CdWaitIdle |
| 0x80088230 TrackselGameOverDraw | TRACKSEL | A | same address as a function of another overlay that has the row |
| 0x80086990 TrackselRoundInfoDraw | TRACKSEL | A | same address as a function of another overlay that has the row |
| 0x80089818 CharselLeave | CHARSEL | W | OverlayRequest > VSync |
| 0x8008906C CharselUpdate | CHARSEL | W | OverlayRequest > VSync |
| 0x800896C4 CharselDraw | CHARSEL | W | OverlayAdvance |
| 0x8008868C CharselInit | CHARSEL | W | FramePeriodSet > VSync |
| 0x8008EB00 TrackselMdecDecodeStep | TRACKSEL | W | spins on 0x800907A8 until the MDEC output interrupt (its callers may be C: the short wait stays inside this original function, no frame wait) |
| 0x8008BDC0 TrackselPictureStripDone | TRACKSEL | I | callback of the MDEC output interrupt |
| 0x8008C538 TrackselExit | TRACKSEL | W | OverlayRequest > VSync |
| 0x8008C8D0 TrackselConfirmCircuit | TRACKSEL | W | frame wait on its path (w60/waits.sh) |
| 0x8008C9F8 TrackselPanelConfirm | TRACKSEL | W | frame wait on its path (w60/waits.sh) |
| 0x8008D2C0 TrackselUnlockAnnounce | TRACKSEL | W | frame wait on its path (w60/waits.sh) |
| 0x8008D74C TrackselGridInputCb | TRACKSEL | W | frame wait on its path (w60/waits.sh) |
| 0x8008E028 TrackselInit | TRACKSEL | W | frame wait on its path (w60/waits.sh) |
| 0x8008E248 TrackselUpdate | TRACKSEL | W | frame wait on its path (w60/waits.sh) |
| 0x8008E90C TrackselDraw | TRACKSEL | W | frame wait on its path (w60/waits.sh) |
| 0x80084C48 FrontendStartMode | FRONTEND | W | CdWaitIdle |
| 0x8008520C CardBootProbe | FRONTEND | W | MemCardSync(0) |
| 0x80086D4C FrontendEnter | FRONTEND | W | FramePeriodSet > VSync |
| 0x80087540 FrontendUpdate | FRONTEND | W | FrontendStartMode > CdWaitIdle |
| 0x80087D10 FrontendOverlayTick | FRONTEND | W | StateMachineTick (state table: State1Enter waits) |
| 0x80087D58 FrontendOverlayApply | FRONTEND | W | StateMachineDrawAll (state table word +8: State56Update waits in OverlayAdvance) |
| 0x80087DB0 FrontendState0Tick | FRONTEND | W | FrontendEnter > FramePeriodSet > VSync |
| 0x80087DF8 FrontendState0Draw | FRONTEND | W | FrontendDraw > OverlayAdvance |
| 0x80087E18 FrontendDraw | FRONTEND | W | OverlayAdvance |
| 0x800881BC FrontendOpenMemoirs | FRONTEND | W | OverlayRequest > VSync |
| 0x80088200 FrontendPlayShowreel | FRONTEND | W | ScriptRequest > VSync |
| 0x8008B19C CardSlotPoll | FRONTEND | W | MemCardGetDirentry > MemCardSync(0) |
| 0x8008B390 CardLoadAllStart | FRONTEND | W | CardSyncResult > MemCardSync(0) |
| 0x8008B544 CardSaveWorker | FRONTEND | W | CardFormatSlot > MemCardFormat |
| 0x8008B828 CardLoadWorker | FRONTEND | W | SaveLoad > MemCardSync(0) |
| 0x8008BB44 OverwritePromptDraw | FRONTEND | W | CardSyncResult > MemCardSync(0) |
| 0x8008BD34 LoadGameScreenLeave | FRONTEND | W | CardSyncResult > MemCardSync(0) |
| 0x8008BDF4 CardSavePromptYes | FRONTEND | W | CardSyncResult > MemCardSync(0) |
| 0x8008BEF0 CardLoadOneStart | FRONTEND | W | CardSyncResult > MemCardSync(0) |
| 0x8008C668 SaveLoad | FRONTEND | W | MemCardSync(0) |
| 0x8008C84C CardCheck | FRONTEND | W | MemCardSync(0) |
| 0x8008C918 SaveWriteNew | FRONTEND | W | MemCardSync(0) |
| 0x8008CC9C SaveWrite | FRONTEND | W | MemCardSync(0) |
| 0x8008D018 CardSyncResult | FRONTEND | W | MemCardSync(0) |
| 0x8008D044 CardFormatSlot | FRONTEND | W | MemCardFormat |
| 0x8008760C TournselMdecDecodeStep | TOURNSEL | W | spins on its done byte until the MDEC output interrupt (twin of TrackselMdecDecodeStep) |
| 0x8008C21C CardEventCallback | FRONTEND | I | MemCardStart 0x80055C24 hooks 0x80056EF8 into the frame interrupt; it calls the pointer 0x8007F7D4 (jalr 0x80056F64) |
| 0x8008BD5C CardSlotSetStatus | FRONTEND | I | MemCardStart 0x80055C24 hooks 0x80056EF8 into the frame interrupt; it calls the pointer 0x8007F7D4 (jalr 0x80056F64) > CardEventCallback |
| 0x8008B0AC LoadGameScanAdvance | FRONTEND | I | MemCardStart 0x80055C24 hooks 0x80056EF8 into the frame interrupt; it calls the pointer 0x8007F7D4 (jalr 0x80056F64) > CardEventCallback > CardSlotSetStatus |
| 0x8002C148 CdVolumeSet | EXE | I | runs inside the CD interrupt, called by XaStart (0x8002ACFC) < MungTaskStart (0x8002AF18) < MungSectorHandler3 (0x8002BB28) |
| 0x8002BCFC XaStop | EXE | I | runs inside the CD interrupt, called by XaSectorHandler (0x8002C5BC) |
| 0x8002AE68 MungTaskStart | EXE | I | runs inside the CD interrupt, called by MungSectorHandler3 (0x8002BB28) |
| 0x8002ABB0 MungStreamBegin | EXE | I | runs inside the CD interrupt, called by MungTaskStart (0x8002AEF4) < MungSectorHandler3 (0x8002BB28) |
| 0x8002BB78 MungCdCompleteCallback | EXE | I | command-complete callback of libcd: CdCommandStart gets its address in a3 (XaStart 0x8002AD88, CdPositionCheck 0x8002B0FC) |
| 0x8002B120 MungBlockSequencer | EXE | I | runs inside the CD interrupt, called by MungSectorHandler3 (0x8002B914) |
| 0x8002B7B0 MungSectorHandler3 | EXE | I | sector callback of the CD, installed by MungCdCompleteCallback for a type 3 load (0x8002BBD4) |
| 0x8002AA90 CdCommandStart | EXE | I | runs inside the CD interrupt, called by CdPositionCheck (0x8002B0F8) < MungCdCompleteCallback (0x8002BCD8) |
| 0x8002ACC8 XaStart | EXE | I | runs inside the CD interrupt, called by MungTaskStart (0x8002AF18) < MungSectorHandler3 (0x8002BB28) |
| 0x8002C560 XaSectorHandler | EXE | I | sector callback of the CD, installed by MungCdCompleteCallback for music streams (0x8002BBFC) |
| 0x8002B038 CdPositionCheck | EXE | I | runs inside the CD interrupt, called by MungCdCompleteCallback (0x8002BCD8) |
| 0x8002B4E4 CdFileSectorHandler | EXE | I | sector callback of the CD, installed by MungCdCompleteCallback for the other loads (0x8002BC04) |
| 0x8002ADB0 CdTask4Start | EXE | I | runs inside the CD interrupt, called by MungTaskStart (0x8002AF04) < MungSectorHandler3 (0x8002BB28) |
| 0x80038F3C RacerApplyTuning | EXE | M | the option mmr.race (mmr_race.c) puts its own function here to change the speed of the computer racers |
| 0x80019CC0 FixMul | EXE | M | the option mmr.tuning (mmr_tuning.c) puts its own function here to change the gravity (first argument 6021) |
| 0x80042C24 PlayerCharacterOpen | EXE | M | the option mmr.unlocks (mmr_unlocks.c) puts its own function here: characters open for the computer players |
| 0x80042D5C CharacterOpen | EXE | M | the option mmr.unlocks (mmr_unlocks.c) puts its own function here: every character open |
| 0x800430E0 CircuitOpen | EXE | M | the option mmr.unlocks (mmr_unlocks.c) puts its own function here: every circuit open |
| 0x8002334C CameraPresetSelect | EXE | M | the option mmr.camera (mmr_camera.c) puts its own function here: chase camera for one player |
| 0x80088578 TrackselGridCellDraw | TRACKSEL | B | second half of 0x80088568, which is in C as b60a_grid_cell; nothing calls it by itself |
| 0x800891BC MenuPromptFrameDrawBody | FRONTEND | B | second half of MenuPromptFrameDraw, which is in C; nothing calls it by itself |
| 0x80085DF8 DecDCTinCallback | INTRO | A | one C function per address: ObjectModulesFree of the race (GAME) has it, b45b_object_modules_free |
| 0x8008800C TrackselPortraitGrey | TRACKSEL | A | one C function per address: the team display of the character screen (CHARSEL) has it, b59a_update_team |
| 0x80088740 TrackselPadPortLabelDraw | TRACKSEL | A | one C function per address: kept for MenuSparkleDraw of the main menu (FRONTEND), to be written |
| 0x800B3CFC AttackLevelCap3 | GAME | B | one case of the two jump tables of RacerChargeLevelCap (0x80085710, 0x80085728), which is in C; nothing else reaches it |
