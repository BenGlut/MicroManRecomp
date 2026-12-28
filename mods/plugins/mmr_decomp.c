/* Micro Maniacs (PAL, SLES-01921): game functions replaced by hand-decompiled C, as a
 * trusted static plugin (package mods/preloaded/packages/mmr.decomp).
 *
 * The first step of a progressive decompilation: each original stays listed in
 * game.toml [recompiler] mod_function_entry_funcs so the runtime can divert it, and the
 * C version lives in mmr_decomp_core.c (tested offline against the data formats).
 *   0x80029330  trigger code of a floor sub-cell (chunk 20 patterns)
 *   0x800293AC  material of a floor sub-cell (chunk 21 patterns)
 * Batch 2 (math helpers, feature test, pad actions, table lookups, racer move mode):
 *   0x80019CDC FixDiv, 0x8001A60C VecScale, 0x8001A684 VecDiv, 0x8001A6A0 VecDot,
 *   0x8001A520 VecCross, 0x8002FB10 FeatureOn, 0x8002E500 PadAction, 0x800294C4 NodeGet,
 *   0x8002A678 MaterialGet, 0x80039204 RacerSetMoveMode, GAME.BIN 0x80093DD0 PolyTrigger,
 *   GAME.BIN 0x80093DDC PolyMaterial.
 * Batch 3 (racer helpers, pad / player port tables, state-machine tables, small writers):
 *   0x80039260 RacerPartNode, 0x80038EE0 RacerAtRank, 0x80039040 RacerRootMatrix,
 *   0x8003976C RacerHeadingToNode, 0x8002E6A8 PadIsConnected, 0x8002E720 PadPortType,
 *   0x8002E73C PlayerPort, 0x8002E8F4 PadConfig, 0x80053360 StateGet, 0x80053388 StatePending,
 *   0x800533C4 StateInfoFlags, 0x800533DC StateFlagsOfSlot, 0x80053540 StateJustEntered,
 *   0x8001A960 MatrixIdentity, 0x80026840 InstanceSetPosition, 0x8003356C RacerAddExternalPush.
 * Batch 4 (race code in GAME.BIN, 0x80084B40 slot; no other overlay has a function at these addresses):
 *   0x80093FD4 RacerCellSpeedHint, 0x8009449C ObjectPositionGet, 0x80094594 TriggerFallReason,
 *   0x800A2EE8 BestLapCompare, 0x800AB85C AngleMidpoint, 0x800ABD58 RacerEffectUnlink,
 *   0x800AD160 DustEffectUpdate, 0x800B7804 GhostIsNewBest, 0x800B7F6C GhostDisarm,
 *   0x800B7210 TargetMarksAge, 0x800B3868 / 0x800B38E8 / 0x800B3968 / 0x800B39EC / 0x800B3A6C /
 *   0x800B3AEC EffectOldestFind (Roach1, Waldo, Beatbox, Toxin, Roach2, Vortex).
 * Batch 5 (functions that call other functions, callees already C; the C calls them directly):
 *   EXE 0x800449DC VibrationIsOn, 0x800390B0 RacerPartPositionGet, 0x80039650 PadDigitalSteerGet;
 *   GAME.BIN 0x8009412C RacerSetBraking, 0x800ACD10 FallEffect14Update, 0x800ABA98 State34FxUpdate,
 *   0x800B34C0 / 0x800B350C State54Exit / State55Exit, 0x800B24C4 State13_53Exit, 0x800B2B2C State33Exit,
 *   0x800B3320 State48Exit, 0x800B32AC State45Exit, 0x800B1D94 State37Enter, 0x8009DDDC RacerPauseOwnerClaim,
 *   0x800A2F20 RacerInAttackOrRespawnState, 0x800A2D88 RacerIsRacing, 0x800A2214 RacersStillRacing,
 *   0x800B7100 AttackButtonsRead, 0x80093DF0 RacerMaterialUpdate, 0x80093C88 RacerTriggerCode.
 * Batch 6 (racer physics, locomotion states, laps and progress; FixMul inline, declines on a first argument of 6021):
 *   EXE 0x800334B8 RacerExternalPush, 0x80038AD0 RacerStopMotion, 0x8002963C CellRacingNode, 0x8002968C RacingNodeIndex,
 *   0x800296DC CellProgressState, 0x80031F64 ObjectExpire, 0x80037680 ForkChoiceProbability;
 *   GAME.BIN 0x800BBCAC RacerMotionClear, 0x80093C34 RacerSplashRelease, 0x80086274 State11Exit, 0x800B264C State22Exit,
 *   0x800B2998 State24Exit, 0x800B306C State40Exit, 0x800B310C State42Exit, 0x800AC810 FallEffect8End,
 *   0x800AC6FC FallEffect8Update, 0x80086828 RacerShadowTintUpdate, 0x800A26CC RaceAverageProgress,
 *   0x800A2850 RacerRankCompare, 0x800A2AD0 RacerRankCompareCircuit12.
 * Batch 7 (an ordinary race: clock, state machine, pad words, pickups, vector / camera helpers; FixMul inline in the pickup test):
 *   EXE 0x8004A5A0 ClockNow, 0x8001A4AC VecScaleXY, 0x8001A71C VecLengthSq, 0x80023384 CameraRelative, 0x8002CE0C PadStickDirections,
 *   0x8002CF94 PadButtonsGet, 0x8002E568 PlayerButtonsGet, 0x8002FCA0 CircuitCurrent, 0x80053410 StateCount, 0x80053468 StateElapsed,
 *   0x800534B8 StateTimeLeft, 0x80053570 StateFirstOfState, 0x80053608 StateSlotsInSync, 0x80052B7C StateSlotEvent,
 *   0x800532A0 StateMachineRequest, 0x8003419C TransitionActive, 0x80029D48 RacerPickupCheck;
 *   GAME.BIN 0x800A44E8 RacerControlState, 0x800A448C RacerControlStateLow, 0x8009DE60 PauseFlagGet.
 * Batch 8 (instance / node show, hide and rotation, racer visibility, tweens, vibration, a pad word, a sound word, the blur flag):
 *   EXE 0x800268A8 InstanceSetRotation, 0x800268F0 InstanceSetUpVector, 0x80026984 InstanceHide, 0x800269A8 InstanceShow,
 *   0x80026EB8 NodeHide, 0x80026ED8 NodeShow, 0x80038830 RacerSetRotation, 0x80038DB4 RacerShowAll, 0x80038E5C RacerHideAll,
 *   0x8003A784 TweenSet16, 0x8003AA38 ColorTweenSet, 0x800341AC TransitionResult, 0x80033C5C PointInTriangle2D,
 *   0x8002D0DC PadButtonsAllPorts, 0x8004667C SoundVoiceSetParam, 0x80044840 VibrationSet, 0x80044864 VibrationStart,
 *   0x8003917C RacerRumbleRaw; GAME.BIN 0x800B3B70 RacerRumble, 0x8009A9EC MotionBlurSet.
 * Batch 9 (animation, state machine init, split pad buttons, fixed-point math, camera presets, vibration budget, text lookup,
 *   menu item setup, two empty racer hooks, the motion blur packets, ghost arming):
 *   EXE 0x80024B78 AnimPlay, 0x8005313C StateMachineInit, 0x8002E0A4 PlayerButtonsMapped, 0x80019E18 FixTan, 0x80019D94 ArcSin,
 *   0x80019D0C FixReciprocal, 0x8002315C CameraPresetSetTargetPos, 0x8002333C CameraPresetGet, 0x8002345C CameraPresetTargetGet,
 *   0x80023498 CameraPresetScreenOffsetGet, 0x80043DCC VibrationPowerBudget, 0x80052974 TextGet, 0x80062390 MenuItemSetup;
 *   GAME.BIN 0x80093C2C RacerEmptyHookA, 0x80093C80 RacerEmptyHookB, 0x80099614 MotionBlurDraw, 0x800B7660 GhostArm.
 * Batch 10 (square root, vector lengths, atan2, racer distances, shape pushes, heading / grip / AI steering; the GTE leading-zero
 *   registers set by Sqrt are set by the C too, MmrGuest.gte_set; FixMul inline, declined on a first argument of 6021):
 *   EXE 0x80019D20 Sqrt, 0x8001A78C VecLength, 0x8001A44C VecLengthXY, 0x80049EC8 Atan2, 0x8002958C NodeTrackDistance,
 *   0x80038B38 RacerDistancesUpdate, 0x800363EC RacerDistancesAll, 0x800233CC ModelCameraDistance, 0x80029258 FloorDirection,
 *   0x80032A10 ShapePushOut, 0x800332AC ShapePushAdd, 0x80033390 ZonePushApply;
 *   GAME.BIN 0x8008DEF0 RacerHeadingVector, 0x800B89D0 RacerObjectPushes, 0x800932D4 RacerSurfaceGrip, 0x8008E050 AiSteerToTarget.
 * Batch 11 (MatrixApply, the one function that runs GTE commands on game data, and what is built on it; rotation matrices, sound pan,
 *   camera blend, attack areas, two tweens, the sprite quad; the C issues the GTE instructions through MmrGuest.gte_ctc2 / mtc2 /
 *   mfc2 / cop2 so the runtime leaves every GTE word as the original does, and declines while the PGXP engine is on; stack
 *   arguments are read from sp + 16 ...; the kind-2 matrix push of ShapePushOut now runs in C too):
 *   EXE 0x8001A7C0 MatrixApply, 0x800366BC RacerStickHeadingBuild, 0x800491B8 MatrixInverse, 0x80048FAC RotMatrixYXZ,
 *   0x80026D94 NodeSetPose, 0x80026D24 NodeSetPoseBytes, 0x8004521C SoundDistancePan, 0x80021C30 CameraBlendSlotStep,
 *   0x8003A7C0 TweenStart16, 0x8003AA98 ColorTweenStart, 0x80048D48 SpriteQuadBuild;
 *   GAME.BIN 0x8009234C RacerSidePoints, 0x800B4C54 AttackAreaHasTargets, 0x800B4B1C AttackVariantHasTargets.
 * Batch 12 (the GTE matrix product MatrixMul / MatrixScaleByVec and the two ctc2 setters, three tweens, the animation track
 *   functions, model show / hide / shading, a path walker, effect anchors, a floor cell lookup, the HUD fade; the ctc2 / mtc2 hooks
 *   now route the aliased registers through the runtime's helpers exactly as the recompiler classifies them):
 *   EXE 0x8001AA6C MatrixMul, 0x8001A9A0 MatrixScaleByVec, 0x8001A8E0 GteSetMatrix, 0x8001AC00 GteSetProjection,
 *   0x8003AB60 Tween32Set, 0x8003AB98 Tween32Start, 0x8003A92C Vec16TweenStart, 0x80026910 InstanceSetScale, 0x80025288 AnimSetFps,
 *   0x800250EC AnimSetTrack, 0x80024D38 AnimTrackNext, 0x800230F4 CameraPresetSetScreenOffset, 0x80039568 RacerSetShading,
 *   0x80038D50 RacerShowModel, 0x80038D80 RacerHideModel, 0x800280CC PathAdvance, 0x8002FF54 EffectFollowOwner,
 *   0x800276AC FloorCellInBlock; GAME.BIN 0x8009ADA4 HudFadeSet, 0x8009AF30 RacerTargetableUpdate.
 * Batch 13 (the 3D sprite macros Begin / Point / Triangle / TriangleAdd / End, which keep their state in the dead stack words below the
 *   caller's sp and so take the CPU's sp (End also its t9), the sprite packet, the camera matrix, the floor search, the sway, clocks
 *   and small setters / getters; the GTE hooks gain lwc2 $0 / $1 (the mtc2 hooks), swc2 $14 (mfc2 of the backing word), mtc2 / mfc2 of
 *   the SZ words and OTZ and the RTPS / AVSZ3 commands, all through the same helper classification):
 *   EXE 0x80023628 CameraMatrixSet, 0x8002121C Sprite3DBegin, 0x800212C8 Sprite3DPoint, 0x80021370 Sprite3DTriangle,
 *   0x800213A8 Sprite3DTriangleAdd, 0x80021464 Sprite3DEnd, 0x80048B58 SpritePacketBuild, 0x800278AC FloorFind,
 *   0x80038D44 RaceViewRacerSet, 0x80023668 CameraZoneSetCurrent, 0x80029428 CameraZoneGet, 0x8004A630 ClockIsRunning,
 *   0x8004A424 ClockStop, 0x8003A890 TweenStop, 0x80026BDC NodeSetPosition, 0x800269F4 InstanceSizeGet, 0x800283D8 PathStateInit,
 *   0x80023990 SwayApply; GAME.BIN 0x800B932C SpriteRectCopy, 0x8009A9A4 ScreenCoverSet, 0x8009AFE4 OsdSpriteEntry.
 * Batch 14 (small getters and setters, the object and message lists, the sphere visibility test on MVMVA, node rotation / scale on the
 *   matrix layer, the racer screen position on RTPS, the 2D sprite, a key blend, a path curve and BspSegmentCross on GPL; the GTE hooks
 *   gain mtc2 of IR0 (the helper) and of MAC1..3 (a plain store), swc2 of MAC1..3 and the GPL command, again through the same helper
 *   classification; the functions that work on the caller's stack, or call one that does, take the CPU's sp):
 *   EXE 0x80023430 CameraZAxisGet, 0x8001A338 GteSetBackColor, 0x800209B4 IntSqrtLzcr, 0x8004A3D4 ClockStart, 0x8003A89C Vec16TweenSet,
 *   0x80039404 NodePartBind, 0x800242D8 ObjectFindByKind, 0x80024238 ObjectBlockSizeGet, 0x80025D8C ModelPartsSize, 0x80025328
 *   MessagePost, 0x800253A4 MessageListen, 0x80026868 InstanceMove, 0x80024140 ModelSlotDescBuild, 0x80020FAC SphereVisible, 0x80020FC4
 *   SphereVisibleWorld, 0x80026BFC NodeSetRotation, 0x80026C7C NodeSetScale, 0x80038C64 RacerScreenPositionUpdate, 0x80051ED0
 *   SpriteDraw2D, 0x800246D0 ModelKeyBlend, 0x8001AC78 PathEval, 0x8001AE7C BspSegmentCross; GAME.BIN 0x800B3C60 RacerChargeLevelCap,
 *   0x800B7EB0 GhostInit.
 * Batch 16 (functions that call other functions of the earlier batches, the callee first and called directly from the caller's C; the GTE hooks
 *   gain ctc2 of the colour matrix and SQR; the stores of a caller that can decline after a callee wrote are undone, the log now holds 33 000 stores):
 *   EXE 0x80026964 InstanceClearSpin, 0x80039108 RacerSpinClear, 0x80026938 InstanceSetSpin, 0x80039138 RacerSpinSet, 0x8001B1B0
 *   BspPlaneHeightAtPoint, 0x8001AFA4 BspHitsPlaneOffsets, 0x800253D8 ModelPrimsPrepare, 0x80025B4C ModelLoadParts, 0x80023674 CameraShake,
 *   0x8005146C RectFill, 0x8002CCDC RectFrameDraw, 0x8002521C AnimTrackIsHold, 0x800251D8 AnimReleaseHold, 0x8001AC6C PathEvalDual,
 *   0x800285B4 PathEvalPair, 0x80028414 PathSeekTag, 0x800283F4 PathSeekTagFromStart, 0x80020798 LightMatrixMul, 0x80020888 LightMatrixMulKeep,
 *   0x8002054C LightRowsSet, 0x800240A0 InstanceAttachMatrix, 0x80026340 InstanceMatrixBuild, 0x8001A3D0 GteSetLightMatrix, 0x8001A3FC
 *   GteSetColorMatrix, 0x8001A3A8 GteLightsDefault, 0x8001A428 GteRestoreBackColor, 0x800298E0 BackColorSetIndexed;
 *   GAME.BIN 0x800B3C20 RaceCameraShake, 0x80098A90 HudScorePanel, 0x80098BC4 HudScoreRow, 0x8009AB24 HudPanelBackground.
 * Batch 17 (the polygon transform of the track renderers and its caller, the point-win banner, the model and track loaders, the backdrop sprites; the
 *   MmrGuest gains a `ws_cull` hook, psx_ws_x_margin() > 0: PolysTransform and CircuitFlush decline while the widescreen cull is engaged, because the
 *   generated code reads the SXY words at the [widescreen.cull] sxy_read_sites of game.toml through psx_ws_sxy_read_x, which the C does not):
 *   EXE 0x8001B6A0 PolysTransform, 0x80028C48 CircuitFlush, 0x80033AD8 AiHintKill, 0x80024E8C ModelDataParse, 0x800341D0 CharacterModelBuild,
 *   0x8003AF54 BackdropSpriteSeek, 0x8003B0E8 BackdropKindTurnA, 0x8003B2AC BackdropKindTurnB, 0x80027FB4 BlockGroupsPark, 0x8002740C TrackLoadBlocks;
 *   GAME.BIN 0x8009AEBC HudPanelColour, 0x8009AE54 HudPanelRect, 0x800A0568 PointWinBannerStart, 0x800AB944 EffectObjectRelease.
 * Batch 18 18a (the other matrix products and the GTE setters; MatrixMul2, MatrixMul3, VecDivXY, ArcCos, GteSetRotation and GteSetTranslation have no caller in the game):
 *   EXE 0x8001A11C MatrixMul2, 0x8001A248 MatrixMul3, 0x8001A9E8 MatrixScaleUniform, 0x8001A0A8 FixSqrt, 0x80019E00 ArcCos, 0x8001A508 VecDivXY,
 *   0x8001A924 GteSetRotation, 0x8001A950 GteSetTranslation.
 * Batch 18 18b (racer state exit handlers of GAME.BIN, reached through the racer state table; none can decline):
 *   GAME.BIN 0x800B7610 State10Exit, 0x800B2444 State12Exit, 0x800B2524 State14Exit, 0x800A0E1C State50Exit, 0x800A0E88 State51Exit, 0x800A0EF4 State52Exit.
 * Batch 18 18c (the camera; none computes anything else under mmr.widescreen, which patches no guest code: CameraSetAspect declines only where ProjectionSetup does):
 *   EXE 0x800234D4 CameraSetAspect, 0x80023598 CameraScreenCentreSet, 0x80023220 CameraPresetMoveTarget;
 *   GAME.BIN 0x80096668 RaceFramingBounds, 0x80096858 RaceFramingScreenBounds.
 * Batch 19 19a (the pad input path of every frame; none can decline; PadsScan, PadMapsForRace and PadPlayerOfPort carry the cost measured at 1 to 4 pads, not the uniform test mean):
 *   EXE 0x8002DB1C PadsScan, 0x8002D7F8 PadStickDecode, 0x8002DA00 PadAnalogToActions, 0x8003AC74 PadMapsForRace, 0x8002E75C PadPlayerOfPort.
 * Batch 19 19b (effect drawing; three of them call SpriteDraw3D and decline where it does: PGXP on, FixMul 6021 in RotMatrixYXZ, an overflow in SpriteQuadBuild; none touches a widescreen cull site):
 *   EXE 0x8003D4BC ParticleClusterDraw, 0x8003313C HitAreaUpdate, 0x800382F4 RacerRingSpritesDraw; GAME.BIN 0x800A5BB4 DustEffectDraw.
 * Batch 19 19c (the emitter kind presets, called by EmitterStart through the word table 0x800680B8[kind]; none can decline; they fill the emitter record with constants and also leave v0, v1 and, except kinds 10 and 12, a1 as the original does):
 *   EXE 0x80031F6C EmitterKind0Preset, 0x80031FC4 EmitterKind1Preset, 0x8003201C EmitterKind2Preset, 0x800320B0 EmitterKind3Preset, 0x80032068 EmitterKind4Preset,
 *   0x800321F0 EmitterKind7Preset, 0x800322E8 EmitterKind9Preset, 0x8003268C EmitterKind10Preset, 0x800326D0 EmitterKind11Preset, 0x8003276C EmitterKind12Preset.
 * Batch 20 20a (the remaining emitter kind presets, same caller and registers as 19c; none can decline; a2 is also left by kinds 15, 16, 22 and 26):
 *   EXE 0x80032244 EmitterKind8Preset, 0x80032100 EmitterKind15Preset, 0x80032174 EmitterKind16Preset, 0x8003237C EmitterKind18Preset, 0x800323CC EmitterKind19Preset,
 *   0x80032468 EmitterKind20Preset, 0x80032508 EmitterKind22Preset, 0x80032628 EmitterKind24Preset, 0x800327AC EmitterKind26Preset.
 * Batch 20 20b (race and physics; RacingNodeAt declines where FloorFind does, BspNodeEdge on an `add` overflow, RacerAiSpeedZone on a jump table target of the original; the other two cannot decline):
 *   EXE 0x80029504 RacingNodeAt, 0x8002E990 AiLevelFromCircuit, 0x8001ADE0 BspNodeEdge, 0x80024F80 AnimInit; GAME.BIN 0x80093688 RacerAiSpeedZone.
 * Batch 20 20c (the power-up effect handlers, reached through the effect tables; RacerSetShading's decline and PGXP on in control state 17 decline, the others cannot):
 *   GAME.BIN 0x800B00A8 PowerUp0EffectStart, 0x800B020C PowerUp0EffectEnd, 0x800AFB1C ShrinkEffectStart, 0x800ACE2C FlattenEffectUpdate, 0x800AD294 BlastVictimTintStart, 0x800B01B8 EffectGrow300.
 * Batch 21 21a (circuit object handlers, called by jalr from ObjectsDraw / ObjectsCallDraw; ObjKind4Tick declines where SwayApply does, ObjKind62Tick where ObjectFindByKind does, the two draws where SphereVisible / SpriteDraw3D do (PGXP on, an add overflow of the original, FixMul 6021); none touches a widescreen cull site):
 *   GAME.BIN 0x800BC58C ObjKind4Tick, 0x800BCA04 ObjKind54Tick, 0x800BBD08 ObjKind62Tick, 0x800BD4BC ObjKind65Tick, 0x800BC098 ObjKind61Draw, 0x800BD528 ObjKind66Draw.
 * Batch 21 21b (effect handlers, reached through the effect tables; AttackIndicatorAStart declines on a zero byte +279 (the original breaks), the other five cannot):
 *   GAME.BIN 0x800ABB94 AttackIndicatorAStart, 0x800ABC98 AttackIndicatorAUpdate, 0x800ABD74 AttackIndicatorBStart, 0x800ABE00 AttackIndicatorBUpdate, 0x800ACF04 StunAreaStart, 0x800AD47C SplashEffectStart.
 * Batch 21 21c (effect handlers, reached through the effect tables; FallEffect10Draw declines where SpriteDraw3D does, FallEffect13Update where NodeSetScale (PGXP on) / NodeSetRotation (FixMul 6021) do, FallBurnEffectStart where RacerSetShading does, the other three cannot):
 *   GAME.BIN 0x800AC4B4 FallEffect10Update, 0x800AC608 FallEffect10Draw, 0x800A8764 FallEffect13Update, 0x800AC940 FallBurnEffectStart, 0x800AC2B0 ReentryAuraEffectStart, 0x800AC36C ReentryAuraEffectUpdate.
 * Batch 22 22a (racer state exit handlers of GAME.BIN, reached through the racer state table; none can decline):
 *   GAME.BIN 0x800B3390 State15Exit, 0x800B2BD8 State16Exit, 0x800B33E8 State17Exit, 0x800B25E4 State21Exit, 0x800B26E4 State25Exit, 0x800B2768 State26Exit, 0x800B2A80 State27Exit, 0x800B29EC State28Exit.
 * Batch 22 22b (racer state exit handlers of GAME.BIN, reached through the racer state table; none can decline):
 *   GAME.BIN 0x800B2918 State29Exit, 0x800B2800 State30Exit, 0x800B2D10 State31Exit, 0x800B288C State32Exit, 0x800B2CCC State35Exit, 0x800B2D9C State36Exit, 0x800B2EA4 State37Exit, 0x800B2F30 State38Exit.
 * Batch 22 22c (EXE engine functions; PadButtonsToActions and CircuitCellsAll decline a word-unaligned pointer (the original takes an address error), SetOtWindow declines where an add of the original overflows, the other two cannot decline):
 *   EXE 0x8002D1D8 PadButtonsToActions, 0x800241E4 FrameDeltaTicks, 0x80047294 VSyncPadScan, 0x8001FF80 SetOtWindow, 0x80028044 CircuitCellsAll.
 *   VSyncPadScan is called by jalr from the polling loop at 0x8004D8B8 (it reads only v0), not from an interrupt.
 * Batch 23 23a (racer state exit handlers of GAME.BIN, reached through the racer state table; none can decline):
 *   GAME.BIN 0x800B0F58 State23Exit, 0x800B2FC0 State39Exit, 0x800B30C0 State41Exit, 0x800B3184 State43Exit, 0x800B3220 State44Exit, 0x800B3558 State46Exit, 0x800B35F4 State47Exit, 0x800B347C State49Exit.
 * Batch 23 23c (EXE: emitter presets and hook reached by function pointer, particle handlers reached through the particle type tables; none can decline):
 *   EXE 0x80032334 EmitterKind17Preset, 0x800324BC EmitterKind21Preset, 0x80032728 EmitterKind25Preset, 0x800325B8 EmitterKind6Hook, 0x80040C28 ParticleType9Start,
 *   0x800410A4 ParticleType21Start, 0x80040E18 ParticleType28Update.
 * Batch 24 24a (EXE: the Set / Clear chunk handlers of five circuit tables; Set is reached by jalr through the chunk table 0x800650AC and reads back only v0, Clear is called by jal from CircuitUnload; none can decline):
 *   EXE 0x80029224 FloorDirPatternsSet, 0x80029244 FloorDirPatternsClear, 0x800293F8 CameraZonesSet, 0x80029414 CameraZonesClear, 0x80029300 FloorTriggerPatternsSet,
 *   0x8002931C FloorTriggerPatternsClear, 0x8002937C FloorMaterialPatternsSet, 0x80029398 FloorMaterialPatternsClear, 0x8002A648 MaterialsSet, 0x8002A664 MaterialsClear.
 * Batch 24 24b (EXE: the Set / Clear chunk handlers of the markers, the racing line and the pickups, the race tuning record and the circuit pointers; Set is reached by jalr through the chunk
 *   table 0x800650AC and reads back only v0, Clear and RaceTuningDefault are called by jal from CircuitUnload; only RaceTuningLoad declines, a word count other than 44):
 *   EXE 0x8002A474 MarkersSet, 0x8002A49C MarkersClear, 0x80029474 RacingLineSet, 0x800294A8 RacingLineClear, 0x8002A050 PickupsSet, 0x8002A0E4 PickupsClear,
 *   0x80027D50 CircuitPointersClear, 0x800299F8 RaceTuningDefault, 0x80029910 RaceTuningLoad.
 * Batch 24 24c (EXE: seven chunk handlers of the circuit and vehicle loaders; reached by jalr through handler arrays from the one loader 0x8003C570, which reads back only v0;
 *   ChunkBlobTablesClear by jal from CircuitUnload; all but the Clear decline on a `break` or an address error of the original, before any store):
 *   EXE 0x80028380 ChunkBlobTablesClear, 0x800282C0 ChunkBlobsRegister, 0x80028320 ChunkPathsRegister, 0x800291E8 TtChunkHandler, 0x80039A94 ChunkSetPtr_800682A4,
 *   0x80039A54 ChunkSetCharRecordPtr, 0x8002A8A8 ObjectModulesCount.
 * Batch 25 25a (EXE: seven small menu builder setters, called by jal from the menu builders of GAME.BIN and the overlays; each leaves every register the original writes; they decline
 *   an unaligned screen or sp + 16, where the original takes an address error):
 *   EXE 0x8006248C MenuSetStyle, 0x800625F0 MenuSetParent, 0x800624F4 MenuSetVertical, 0x800624D0 MenuSetWrap, 0x800628C8 MenuSetScreenCallbacks, 0x80062AE4 MenuSetInputMasks,
 *   0x800625F8 MenuSetItemLink.
 * Batch 25 25b (EXE: five menu item builders, called by jal from the menu builders of GAME.BIN and the overlays; no register the originals write is read after any call, so the adapters set none;
 *   they decline an unaligned screen or sp + 16, where the original takes an address error):
 *   EXE 0x800612C0 MenuAddBack, 0x80061410 MenuAddLink, 0x80060F10 MenuAddButton, 0x800610EC MenuAddToggle, 0x80060B40 MenuAddChoice.
 * Batch 25 25c (EXE: four small helpers, called by jal only; each leaves every register the original writes; Rect8ToVram declines out = 0 / odd, GteSetScreenOffset declines while PGXP is on):
 *   EXE 0x8002E8D4 PadMultitapFlagGet, 0x8002E948 PadPortInUse, 0x8001AC04 GteSetScreenOffset, 0x80048A54 Rect8ToVram.
 * Batch 26 26a (GAME.BIN: six item effect callbacks, reached by jalr through the effect model set tables, never by jal; each sets exactly the registers the original writes (v0, v1);
 *   they decline a racer / node pointer that would make the original take an address error):
 *   GAME.BIN 0x800AFD98 RacerSetConfused, 0x800AFDB8 RacerSetConfused2, 0x800AFD60 SizeEffectEnd, 0x800AFF10 ConfusedEffectEnd, 0x800AFFBC FloatEffectStart, 0x800ABEC0 RacerEffectUnlink2.
 * Batch 26 26b (GAME.BIN: object, HUD and state callbacks; only v0 is set, the callers read nothing else; they decline an unaligned sp / object and where SpriteDraw3D / SpriteDraw2D do):
 *   GAME.BIN 0x8009AD0C HudClockIcon, 0x800BA7CC ObjKind17Reset, 0x800BC930 ObjKind53Draw, 0x800BD3F4 ObjKind64Draw, 0x800BD51C ObjKind65Draw, 0x800A4550 State0Update.
 * Batch 26 26c (EXE: eight loading and race-setup helpers, each called by jal once; each sets the registers the original writes (CircuitFileName and RecordTimesFromProfiles only v0); they decline
 *   an unaligned sp (RecordTimesFromProfiles), a CircuitFileName row above 40 and a CdModeSet jump table entry the C does not model):
 *   EXE 0x8002C3BC CdModeSet, 0x8002FF0C FileLoadStateInit, 0x8002FDD0 CircuitFileName, 0x8002C13C CdTaskField12Set, 0x8002E970 DescriptorFlagClear, 0x8002E978 SectorHookStub,
 *   0x8002F0A8 RaceCharacterMaskBuild, 0x8002EBD0 RecordTimesFromProfiles.
 * Batch 27 27a (EXE: three node tree-walk callbacks, two sheet list helpers, the chunk 1 handler ObjectRecordsSet and two effect helpers; the callers read v0 only (EffectObjectEnd: v0 and v1; EffectWalkMatch,
 *   SheetsReset: nothing / v0); they decline an unaligned sp / node / record, a null effect object, a SheetsSet count above its limit, and where ClockNow / MessageChannelsInit decline):
 *   EXE 0x80027190 NodeSetShadeCallback, 0x800271A8 NodeSetBiasCallback, 0x800271C0 NodeSetMeshFlagsCallback, 0x80024630 SheetsReset, 0x800245F4 SheetsSet, 0x80023FA0 ObjectRecordsSet,
 *   0x80031290 EffectObjectEnd, 0x80031330 EffectWalkMatch.
 * Batch 27 27b (EXE: four particle update hooks of the table 0x8006868C and two emitter presets of the table 0x800680B8, GAME.BIN: two effect starts; the callers read none of the registers they write;
 *   they decline an odd particle (half access), an unaligned particle / record / effect / sp, and an effect record that touches the frame of the starts):
 *   EXE 0x80040B50 ParticleType25Update, 0x80040CBC ParticleType9Update, 0x800406E8 ParticleFadeEndUpdate, 0x80040F90 ParticleType20Update, 0x80032430 EmitterKind23Preset, 0x80032580 EmitterKind6Preset;
 *   GAME.BIN 0x800AD17C DiscFlashEffect6Start, 0x800AD518 Effect64Start.
 * Batch 27 27c (EXE: four menu backdrop sprite movers called by jal from MenuBackdropDraw, PlayerCircuitOpen, OverlaySwitchAllowed, Record16Clear; GAME.BIN: the object hook RaceObjType1Slot0; the callers read
 *   v0 only (the backdrop movers: nothing); they decline an unaligned sp (functions with a frame), an unaligned record / object, a frame touching a cell they read, a FeatureOn / MessagePost / Atan2 decline):
 *   EXE 0x8003B72C BackdropSpriteDrift, 0x8003AE70 BackdropSpriteWrap, 0x8003B1CC BackdropKindDamp, 0x8003B490 BackdropKindBounce, 0x80042FBC PlayerCircuitOpen, 0x80047A18 OverlaySwitchAllowed,
 *   0x80044824 Record16Clear; GAME.BIN 0x800BAE48 RaceObjType1Slot0.
 * Batch 28 28a (EXE: PlayerLevelSingle, called by jal from PlayerLevelsSet which returns at once (v0 / v1 written, nothing else); ProfileFeatureEarned, eight jal sites that read v0 & 0xFF only; CheatCodeDetector,
 *   one jal site (a0 = 0) that reads nothing; they decline an unaligned sp, an odd cheat code halfword, a frame touching a cell they read or write, and the pad tables for the detector):
 *   EXE 0x80041E58 PlayerLevelSingle, 0x800434F0 ProfileFeatureEarned, 0x8002C634 CheatCodeDetector. (PlayerCharacterOpen 0x80042C24: batch 74.)
 * Batch 28 28b (EXE: ModelInstanceCopy, one jal site in GhostLapDone that reads nothing of it; VibrationInit, two jal sites that read nothing; PadPortLabelByPort, thirteen jal sites that read v0 only;
 *   CodeJumpsRelocate, two jal sites in ObjectModulesHook that read nothing (v0 = 0); GAME.BIN: HudNop, one jal site in RaceViewDraw; they decline an unaligned sp / instance / node / word, a frame
 *   touching a cell they read or write, the original's `break`, a jump table target the original does not have and an overflowing add / addi):
 *   EXE 0x800260E8 ModelInstanceCopy, 0x800447AC VibrationInit, 0x8002F860 PadPortLabelByPort, 0x8002114C CodeJumpsRelocate; GAME.BIN 0x8009B034 HudNop.
 * Batch 28 28c (EXE: CellPolysCollect, one jal site in CircuitBlockDraw (0x80020EF4) that reads nothing of it: v0 / v1 and the saved registers come back as they were; the original's 268 byte frame is real memory;
 *   it declines an unaligned sp, an unaligned or non-RAM load / store, one touching the dead register saves, an overflowing add / addi / sub, more than 400000 turns; no GTE, so PGXP and the widescreen cull
 *   do not decline it): EXE 0x8001C330 CellPolysCollect.
 * Batch 29 29a (GAME.BIN: RacerProbeSegments, the one jal site in RacerUpdate (0x80098384, a0 = the racer) whose caller reads nothing of the call: the adapter gives back v0 / v1 as the original leaves them; its
 *   12 MatrixApply calls run as C; it declines PGXP, an unaligned sp / racer, a racer or the sine table touching the 88 byte frame): GAME.BIN 0x8009250C RacerProbeSegments.
 * Batch 29 29b (GAME.BIN: HudTargetMarkers, the one jal site in RaceDraw (0x800A41DC); nothing of the call is read afterwards: the adapter gives back v0 = 0 and s0 .. s7 / fp / ra as the original reloads them from its
 *   frame; its ClockNow call and 15 SpriteQuadBuild calls run as C; no GTE, so PGXP and the widescreen cull do not decline it; it declines an unaligned sp, an unaligned or non-RAM access of the original,
 *   a descriptor, primitive pointer or ordering table slot the original would fault on, more than 16 loop turns): GAME.BIN 0x800B6668 HudTargetMarkers.
 * Batch 29 29c (EXE: SheetDrawSimple, the one jal site in SheetsDraw (0x800245B0, a0 = the sheet record); the caller reads only v0 of the call (the adapter sets it), the original's 300 byte frame, in the scratchpad
 *   during the circuit draw, is real memory; it issues GTE instructions, so it declines while PGXP is on and while the widescreen cull is engaged (twelve sxy_read_sites lie in it); it declines an unaligned sp, an unaligned
 *   or non-RAM / non-scratchpad load / store, one touching the dead register saves, an overflowing add / addi / sub, an unknown table entry, more than 400000 loop turns): EXE 0x8001E0E0 SheetDrawSimple.
 * Batch 30 30a (TOURNSEL.BIN: TournselConfirmIconsDraw, the one jal site in the tournament select draw (0x80085AF8: a0 = x, a1 = y, a2 = the colour pointer set in the delay slot); the caller reads nothing of the call:
 *   the adapter sets v0 = 0 as the original leaves it; the original's 48 byte frame is real memory; its up to three SpriteDraw2D calls run as C; no GTE, so PGXP and the widescreen cull do not decline it; it declines an
 *   unaligned sp, an access the original would fault on, one touching the frames at sp - 104 .. sp - 1, a SpriteDraw2D that declines): TOURNSEL.BIN 0x80085728 TournselConfirmIconsDraw. The overlay shares its address
 *   range with six other overlays, so the row carries a 4-word guard that matches only TOURNSEL (DecompBatch30a.test_zz_rows checks it against the words at that address in every overlay image).
 * Batch 30 30b (EXE: SheetDrawCells, the one jal site in SheetDrawView (0x8001CF74: a0 = the sheet record, a3 = the corner count, a1 = a2 = 0); the caller reads only v0 and v1 of the call (the adapter sets both; v0 is passed in as an
 *   early exit leaves it, and t9 too, which the original can read before it writes it), the original's 300 byte frame, in the scratchpad during the circuit draw, is real memory; it issues GTE instructions, so it declines while PGXP is on and while the widescreen
 *   cull is engaged (twelve sxy_read_sites lie in it); it declines an unaligned sp, an unaligned or non-RAM / non-scratchpad load / store, one touching the dead register saves, an overflowing add / addi / sub, an unknown table entry,
 *   more than 400000 loop turns): EXE 0x8001CFB4 SheetDrawCells.
 * Batch 30 30c (EXE: MeshDraw, the one jal site in NodeDraw's mesh node (0x80026BBC: a0 = the first record of the model's list, a1 = the flag word & 0x3F set in the delay slot, a2 / a3 = the signed bias and shade bytes); the original saves and gives
 *   back v0, v1, s0 .. s7, gp, fp and ra and the caller reads nothing else of the call, so the adapter sets no register (t9, which kind 7 can read before it writes it, goes in); the original's 112 byte frame is real memory; it issues GTE
 *   instructions, so it declines while PGXP is on and while the widescreen cull is engaged (three sxy_read_sites lie in it); it declines an unaligned sp, an unaligned or non-RAM / non-scratchpad load / store, one touching the dead register
 *   saves, an overflowing add / addi / sub, a record kind that is none of the sixteen drawn kinds or a `break` (kinds 8 .. 15, 24 .. 31), more than 400000 loop turns): EXE 0x8001EBC4 MeshDraw.
 * Batch 31 31a (EXE: SheetDrawView, the one jal site in SheetsDraw (0x800245C0: a0 = the sheet record, set in the delay slot); SheetsDraw returns v0 and v1 of the call (the adapter sets both) and reads nothing else of it (livecheck31a.py: a1 .. a3 are only
 *   flagged as arguments of later calls that set them; HI / LO are read by no one), the original gives back a0, s0 .. s3, gp, fp, ra and sp; the adapter passes the three GTE control words the original saves with `cfc2` (OFX, OFY raw, H sign-extended);
 *   the original's 44 byte frame is dead and not written, its locals below sp are real memory; it issues GTE instructions from its first call, so it declines while PGXP is on (the widescreen cull has no site in it; SheetDrawCells declines for it); it
 *   declines an unaligned sp, an unaligned or non-RAM / non-scratchpad load / store, one touching the 44 bytes of saves, an overflowing add / addi / sub, a SheetDrawCells that declines, more stores than the undo log holds): EXE 0x8001CBB0 SheetDrawView.
 *   ProfileApplyFeatures (two jal sites: 0x80042200 in the profile code and 0x8008C7D8 in FRONTEND.BIN, a0 = the slot code; both overwrite v0 and read none of a0 .. a3, t0 .. t9 of the call; the adapter sets v0 and v1 as the original leaves them; it declines an
 *   unaligned or non-RAM stack, a ProfileFeatureEarned that declines, the word +916 or a progress cell it could read inside the stack window): EXE 0x800439A0 ProfileApplyFeatures.
 * Batch 31 31b (EXE: CircuitBlockDraw, the one jal site 0x80027D14 in the circuit draw loop (a0 = the block record, set in the delay slot); the caller's v0 / v1 are its own return registers, so the adapter sets both exactly and it reads no
 *   other caller-saved register (livecheck31b.py; HI / LO read by no one); the original gives back a0, s0 .. s3, s6, gp, fp, ra and sp; its 36 byte entry frame is dead and not written, the locals below sp and the call frame it builds for
 *   CellPolysCollect are real memory; it issues GTE instructions from its first call, so it declines while PGXP is on (the widescreen cull has no site in it); it declines an unaligned sp, an unaligned or non-RAM / non-scratchpad load / store,
 *   one touching the 36 bytes of saves, an overflowing add / addi / sub, a CellPolysCollect or MatrixMul that declines, more than 4096 row turns, more stores than the undo log holds): EXE 0x80020A28 CircuitBlockDraw.
 *   ObjectModulesHook (GAME.BIN, four word guard, the one jal site 0x800A2FCC; the caller reads no register of the call, so the adapter sets none; it relocates the circuit object modules through ObjectTypeOfModule and CodeJumpsRelocate (both C);
 *   its ten dead register saves are not written and a load / store / relocated window touching them declines, as does an unaligned or non-RAM load / store, a callee that declines, more than 1048576 words of code to relocate or more stores than
 *   the undo log holds): GAME.BIN 0x80085B38 ObjectModulesHook.
 * Batch 31 31c (EXE: NodeDraw, entered only by jalr from NodeTreeWalk 0x8004A71C (a0 = the node); the caller reads v0 & 0xFF and nothing else of the call, so the adapter sets v0 only (0 or 1); the original gives back s0, s1, ra and sp; its three register saves at sp + 48 are dead and not
 *   written; it reaches the GTE only through its callees (a node that is not drawn, a sprite node with no object and a mesh node without bit 0 reach none, so PGXP never declines them); it declines an unaligned sp or node, an unaligned or non-RAM / non-scratchpad load / store, one touching the
 *   saves, more stores than the undo log holds and every decline of MatrixMul, CameraMatrixSet, BackColorSetIndexed, SpriteDraw3D and MeshDraw (the widescreen cull included)): EXE 0x80026A2C NodeDraw.
 * Batch 32 32a (EXE: SheetsDraw and CircuitDrawVisible, the two passes of the circuit draw, each entered by one jal (0x800272E8 and 0x800272F0) with no argument; the code after each call reads no register of the call, so the adapters set
 *   none; the originals give back s0 .. s3 (s5), ra and sp. SheetsDraw tests the sheets of the list [0x80064FA8] against the screen (RTPS of their four corners), lists the visible ones and draws them through CameraMatrixSet + SheetDrawSimple or
 *   SheetDrawView; CircuitDrawVisible does the same for the blocks of [0x80065050] (MatrixScaleByVec, MatrixApply, a divide per corner) and draws them through CircuitCellsAll or CircuitBlockDraw, all C callees called directly. The register saves
 *   and frame locals are not written (the matrix / vector words the callees read are); a load or store landing in the frame declines, as do an unaligned sp, an unaligned or non-RAM / non-scratchpad record or list word, a halfword at an odd address, an
 *   INT_MIN / -1 divide, more than 4096 turns of a list, more stores than the undo log holds, PGXP on (SheetsDraw: from its first sheet; CircuitDrawVisible at once) and every decline of a callee, the widescreen cull of SheetDrawSimple /
 *   SheetDrawCells included): EXE 0x800243BC SheetsDraw, 0x80027A5C CircuitDrawVisible.
 *   AiOffsetsBuild (0x800361F4) and RacerSetSpeedFactors (0x800395A4, which ends in a call to it) are NOT done: AiOffsetsBuild calls BiosRand (BIOS A(0x2F), no C version and a state outside the guest RAM the C could undo).
 * Batch 33 33a (EXE: RacerSizeSet, EaseCurve, RaceSettingsFeatureScale; GAME.BIN: RacerGravity; four small functions with their own frame, the register saves and locals dead and not written; callers read only v0 (RacerSizeSet, EaseCurve, RacerGravity) or nothing
 *   (RaceSettingsFeatureScale); FixMul is inline: a first argument from data equal to 6021 declines (EaseCurve, RaceSettingsFeatureScale), and RacerGravity's own FixMul(6021, ...) is the gravity mod's hook, so its whole gravity path declines and only the paths that return
 *   before it are taken; FeatureOn and Sqrt are the C callees; every decline leaves memory as it was): EXE 0x80039988 RacerSizeSet, 0x8003A684 EaseCurve, 0x80035C8C RaceSettingsFeatureScale, GAME.BIN 0x80093ED4 RacerGravity.
 * Batch 33 33b (EXE: CameraPresetSetTarget and RacerSetPosition, no guard; the adapters hand the C the caller's sp and read no register after the call but v0: every jal site was scanned (the a2 / a3 the scan reports are arguments of the next
 *   callee, which reads fewer or sets a3 first). CameraPresetSetTarget(preset, blend, angles, vec) fills the camera preset slot (0x800700B0 + 36 preset) from the target angles / vector, with the pitch table, Atan2 and Sqrt for presets 0, 7 and 10; RacerSetPosition
 *   stores the racer position (x32 at +0x184, world units at +0x19C) and places its model instance (InstanceSetPosition, three FixMul for locomotion 7 and for the shape), then RacerDistancesAll. FixMul first arguments from data (the s16 of the instance, the
 *   target vector) decline when 6021; the register saves and locals are not written; a stack that is unaligned, not RAM / scratchpad (252 bytes below sp for RacerSetPosition) or an access landing in the frame declines): EXE 0x800228F4 CameraPresetSetTarget, 0x80034B88 RacerSetPosition.
 * Batch 33 33c (EXE: CameraPoseBuild, entered by jal from three places (0x800223CC, 0x80022634, 0x80022E28) with a0 = the output matrix and a1 = the pose {target words, distance +16, height +20, yaw half +28}, and RacerCountdownRev, entered by jal from
 *   State4to6Enter (GAME.BIN 0x8009BF1C) with a0 = the racer. After CameraPoseBuild the callers read nothing it sets (the next jal sets a0 and a1; a2 / a3 only look live), so the adapter sets v0 (dead) only; after RacerCountdownRev the caller reads
 *   no register except that v1 can reach its own `jr ra`: the original leaves v1 alone when it returns at once (no racer, or +0x31C bit 0) and otherwise ends with the speed word it read (throttle on) or the FixMul result (throttle off), which the adapter
 *   sets. HI / LO are read by no one after any call. CameraPoseBuild builds Rx(Atan2(distance, height)) and Rz(yaw) in its frame, calls MatrixMul (C) and puts target - (FixMul(distance, sin), FixMul(distance, cos), height) in the translation words;
 *   RacerCountdownRev raises or lowers the engine speed +0x120 of a human racer by the throttle (analog stick heading within 226 of the racer heading, pad action 3 negative or action 2 set). The register saves and locals are not written; a load or
 *   store landing in them, an unaligned sp or word, a non-RAM / non-scratchpad address, FixMul with 6021 first (distance / +0x130 from data: the gravity mod), an Atan2 / RacerStickHeadingBuild / MatrixMul decline (PGXP on where the original reaches
 *   the GTE), and a stack too low for the callee frames decline (the original runs): EXE 0x800219D4 CameraPoseBuild, 0x8003689C RacerCountdownRev.
 * Batch 34 34a (EXE: PathYawPitchGet 0x80028508, PathMarkValuesGet 0x8002864C, ZoneFormationPoint 0x8002A0F8; the original frames are 48, 48 and 80 bytes, `sp` is the caller's). PathYawPitchGet is entered by jal from the DOB_BIN.MNG race modules 15 and 21
 *   (heap code linked at 0x800C9878; none in the EXE or an overlay image) and PathMarkValuesGet from module 12; the code after them reads no register of the call (a1 .. a3 only look live: the next callee sets them), v0 is set as the original leaves it.
 *   ZoneFormationPoint: jal from RacerPlaceAtPoint (0x8002A388) and PRERACE.BIN 0x800C691C, both read v0 (the heading) only. HI / LO are read by no one, no j / table / lui pair reaches the three (mngscan34a.py, livecheck34a.py, hilo34a.py, mnghilo34a.py, tabscan34a.py).
 *   PathYawPitchGet and ZoneFormationPoint reach the GTE hooks (Sqrt sets LZCS / LZCR; MatrixApply): g_b10_cpu is set before the call. The register saves are not written: an unaligned sp or word, a non-RAM / non-scratchpad access, an access inside the saves, FixMul with 6021
 *   (PathYawPitchGet: the two tangent words; ZoneFormationPoint: the two table halves), a PathEval / Atan2 / MatrixApply decline and an output inside the frame decline (the original runs; every store undone).
 * Batch 34 34b (EXE: LoadProgress, entered by jal from PreraceLoadingBar (PRERACE.BIN 0x800C2320, no argument; the code after the call reads v0 only: the a3 the scan flags is set by the next callee first), and TransitionBarsDraw, entered by jal from
 *   TransitionDraw (0x80033EE0, no argument; the code after it is a `j` to TransitionDraw's own epilogue, so v0 / v1 only reach its `jr ra`, where TransitionStart's callers keep them as TransitionStart's return value: the adapter sets v0 as the original
 *   does, RectFill's v0 or the bar height, and v1 stays as the C RectFill leaves it, as in the batch 16 RectFill adapter); GAME.BIN: RacerYawSpinStep, which has no caller in the EXE, the overlays or the tables (jal / j / lui pairs / table words all checked), so
 *   nothing reads a register of it; the adapter sets v0 = the new yaw. LoadProgress sums the weights of the loads started so far plus the share of the current one (FixMul of the sector ratio with its weight; the quotient 6021 declines: the gravity mod),
 *   TransitionBarsDraw draws the two letterbox bars with RectFill (the word 0x80076640 equal to 6021 declines before any store or with every store undone), RacerYawSpinStep adds a clock-chosen spin rate to the yaw +0xEC (the rate is a code constant: no 6021 check).
 *   The register saves are not written; an unaligned sp, an access that is unaligned, not RAM / scratchpad or inside the saves declines (the original runs): EXE 0x8002A9A8 LoadProgress, 0x80033D1C TransitionBarsDraw, GAME.BIN 0x800948C4 RacerYawSpinStep.
 * Batch 35 35a (GAME.BIN: ArcFlightInit, entered by jal from the type 7 routine (0x800B96BC; reads nothing the call leaves: a2 / a3 are jal-argument false positives, v0 is overwritten by the next lui), and ObjKind44SlotDraw, entered by jal from
 *   ObjKind44Draw (0x800BCD64, a loop over 36-byte slots; the code after the call overwrites v0 and reads nothing else; ObjKind44Draw (0x800BCD1C) itself is entered by jalr from ObjectsCallDraw through the table word 0x800C00B4, whose call site reloads its registers (batch 26b)). No j, table word or lui pair reaches either; HI / LO are read
 *   by no one; SwayApplyBody 0x80023998 is not a function (the body half of SwayApply, C since batch 13) and was dropped. ArcFlightInit builds a ballistic throw (start point + a 150 unit circle offset, velocity words by FixDiv; FixMul(scale, scale): scale == 6021 declines (gravity mod),
 *   scale == 0 declines (FixDiv)), ObjKind44SlotDraw draws one slot of the sprite pool through the C SpriteDraw3D (FixMul(word +32, 16384): 6021 declines). The register saves are not written; an unaligned sp / pointer, a word outside RAM / scratchpad or inside the saves declines (the original runs): GAME.BIN 0x800BB8F8, 0x800BCDA4.
 * Batch 35 35b (GAME.BIN: DustEffectStart 0x800A5978, EffectDiscDraw 0x800A5CDC, SplashEffectDraw 0x800A80F0; the frames are 80, 104 and 104 bytes, `sp` is the caller's). No jal, j, lui pair or table word of another kind names them: they are effect callbacks entered by jalr
 *   (start: EffectStart 0x80031188 with (owner racer, effect, player - 1), the code after its jalr reads no register of the call; draw: the table slot read by EffectCallSlot12 0x800312C8, whose code after its jalr reads none either), so each adapter sets v0 only, as the original
 *   leaves it. The three have overlay guards (four words), since another overlay can sit in the slot. Dust sets the start offset, the tweens and the dust colour of a footstep puff (no GTE); the two draws are Sprite3D ring batches (MatrixMul, CameraMatrixSet, SphereVisible, Sprite3DBegin /
 *   Point / Triangle / End through the C callees: PGXP on declines, no widescreen cull site lies in them). The register saves are not written; an unaligned sp or word, a non-RAM access, a record inside the saves or within 8 KB of the frame, a stack too short for the batch, more than 120 slices
 *   and a sine table word of 6021 (the gravity mod rescales FixMul(6021, ...); it is the first FixMul argument of all their calls) decline with every store undone and the GTE put back (the original runs): GAME.BIN 0x800A5978 DustEffectStart, 0x800A5CDC EffectDiscDraw, 0x800A80F0 SplashEffectDraw.
 * Batch 36 36a (GAME.BIN: ReentryAuraEffectDraw 0x800AB610, RacerGaugeRingDraw 0x800AAF6C, AttackIndicatorADraw 0x800A8F4C; the frames are 104, 128 and 144 bytes, `sp` is the caller's). The first and third are effect draw callbacks entered by jalr through
 *   the table slots 0x800BE6C4 / 0x800BEC14 and 0x800BE6B4 / 0x800BEC04 (EffectCallSlot12 0x800312C8 reads no register after its jalr); the gauge is entered by jal from the special-attack modules SA 1, 6, 7 and 8 (BIN/SA_BIN.MNG, tools/re/mngcode.py), whose code after the
 *   call overwrites v0 / a0 / a1 / a2 and reads no other caller-saved register. No j, lui pair or other table word names them (tabscan36a.py): each adapter sets v0 only. The three have overlay guards (four words). They are Sprite3D ring batches (MatrixMul, CameraMatrixSet,
 *   SphereVisible, Sprite3DBegin / Point / Triangle / End through the C callees; the gauge and the attack ring also MatrixIdentity, CameraRelative and Atan2): PGXP on declines, no widescreen cull site lies in them. The register saves are not written; the home slots they
 *   store in the caller's frame (a3 of the gauge, a0 of the attack indicator) are. An unaligned sp or word, a non-RAM access, a record inside the saves or within 8 KB of the frame, a colour pointer of the gauge near the frame, a stack too short for the batch, the breaks
 *   (Atan2, a division by zero), a sector count that outgrows the kept undo entries and a sine table word of 6021 (the gravity mod rescales FixMul(6021, ...); it is the first FixMul argument of all their calls) decline with every store undone and the GTE put back
 *   (the original runs): GAME.BIN 0x800AB610 ReentryAuraEffectDraw, 0x800AAF6C RacerGaugeRingDraw, 0x800A8F4C AttackIndicatorADraw.
 * Batch 36 36b (GAME.BIN: RacersSortByDistanceFrom 0x800B5F4C, AttackTargets 0x800B56BC, ObjKind8Tick 0x800B8AD8; the frames are 112, 96 and 88 bytes, `sp` is the caller's). RacersSortByDistanceFrom is entered by jal from the TWISTER special attack module (SA_BIN 2, 0x800C98C0; the code after the call
 *   loads v1 afresh; a2 / a3 are jal-argument false positives), AttackTargets by jal from 0x800B4448 (the next instruction loads v0; v1 'jr-ra' and a1 .. a3 'jal-arg' are false positives), ObjKind8Tick by jalr from ObjectsDraw (0x80023728, which reloads s0 and v0 after the call) through the table word 0x800BFB10.
 *   No j or lui pair reaches them and HI / LO are read by no one, so each adapter sets v0 only. RacersSortByDistanceFrom sorts the racers by squared distance to a point (FixMul of the three differences: a first argument of 6021 declines) and stores the sorted pointers in the racer's list, AttackTargets picks the targets
 *   of an attack from the racer's list and the field (Atan2, three bubble sorts; the original BREAKS on an attack index above 4: declined), ObjKind8Tick ticks the circuit object type 8 (angle ramps, texture parameter through ModelKeyBlendAt, the path through PathAdvance / PathYawGet, SwayApply with three FixMul of its tilt halves: 6021 declines,
 *   InstanceSetRotation / Scale / Position). The register saves are not written; an unaligned sp or access, a non-RAM access or one inside the saves declines with every store undone (the original runs): GAME.BIN 0x800B5F4C, 0x800B56BC, 0x800B8AD8.
 * Batch 37 37a (GAME.BIN: AttackIndicatorBDraw 0x800A88DC, Effect64Draw 0x800A5F10, Effect67Draw 0x800A99E4; the frames are 144, 128 and 176 bytes, `sp` is the caller's). All three are effect draw callbacks entered by jalr through the draw tables (slots 0x800BE6B8 / 0x800BEC08, 0x800BE7A8 / 0x800BECF8,
 *   0x800BE7B4 / 0x800BED04; EffectCallSlot12 0x800312C8 reads no register after its jalr); no jal, j, lui pair or other table word and no DOB / SA code module names them (tabscan37a.py): each adapter sets v0 only. They have overlay guards (four words). They are Sprite3D batches (MatrixMul, CameraMatrixSet,
 *   SphereVisible, Sprite3DBegin / Point / Triangle (Attack B) or TriangleAdd (the other two) / End, and for Attack B Atan2-free ring markers; Effect67 also CharEntry28Ptr) through the C callees: PGXP on declines, no widescreen cull site lies in them. The register saves are not written; the home slot Attack B stores in the
 *   caller's frame (a0 at sp' + 144) and the flag word Effect67 rewrites in a slot are. An unaligned sp or word, a non-RAM access, a record, slot array, node or texture pointer inside the saves or within 8 KB of the frame, a stack too short for the batch, the break of a sector count of 0, an Effect67 angle wrap that never ends (the original hangs), a batch count that outgrows the kept
 *   undo entries and a FixMul first argument of 6021 (the gravity mod rescales FixMul(6021, ...); the sine / cosine table words of all three and the s16 +210 of Effect64) decline with every store undone and the GTE put back (the original runs): GAME.BIN 0x800A88DC AttackIndicatorBDraw, 0x800A5F10 Effect64Draw, 0x800A99E4 Effect67Draw.
 * Batch 37 37b (GAME.BIN, lifted mechanically from the original instructions; see "Batch 37 37b" in mmr_decomp_core.c): Effect5Draw 0x800A4A60 (only by jalr through the effect draw tables 0x800BE6BC and 0x800BEC0C, read by
 *   EffectCallSlot12, which reads nothing after its jalr), SegmentVsBox 0x8008D2BC (by jal from RacerVsVolumesRun 0x80088C84 / 0x80089E48 / 0x8008A034, which read v0 and nothing else the callee clobbers) and PickupsDraw 0x80099CDC (the entry only,
 *   by jal from 0x80099CA8 and PauseScreenDraw 0x8009DBAC, nothing read after; the body half 0x80099CE4 is a non-function nothing jumps to). No j, lui pair or other table word names them, so each adapter sets v0 only. An access that is unaligned, outside RAM
 *   or inside the dead saves, a FixMul first argument of 6021 (gravity mod), a trapping add, a loop of more than 1000 steps and every decline of the callees decline with every store undone (the original runs).
 * Batch 38 38a (three EXE functions, no guard; callers checked: jal, j, table words, lui pairs, and the registers read after each call): RacerMoveRel 0x80038A54 (one jal in GAME.BIN, ObjKind1Tick; RacerSetPosition C), PadMapsForMenu 0x8003AD3C
 *   (one jal in GAME.BIN, PauseMenuClose, which reads no register of it), and TransitionDraw 0x80033DF4 (jal from TransitionStart, which hands v0 on, and from the per-frame pass, which
 *   reads none). Each adapter sets v0 only. NodeLightMaskGet and MusicVolumeSet are not replaced (a callee has no C version) here; PlayerCharacterOpen 0x80042C24 came with batch 74.
 * Batch 38 38b (GAME.BIN): 0x800B8840 CameraPathObjectPlace (jal 0x800B8610 / 0x800B86A4; v0 alone is read, through the outer function), 0x800BCC10 ObjKind44Reset (jal 0x800BCB4C, v0 overwritten; jal 0x800BCB94 and the
 *   type table word 0x800C00AC), 0x800BCD1C ObjKind44Draw (table word 0x800C00B4, ObjectsCallDraw reloads its registers). Each adapter sets v0 only. Dropped: 0x800B3CFC AttackLevelCap3 (a jump-table case of
 *   RacerChargeLevelCap, C already), TrackselTitleBannerDraw, ResultsUpdate, ResultsDraw (callees with no C).
 * Batch 39 39a (GAME.BIN, callees through MmrCalls): the 31 player state Enter handlers 0x800B1260 .. 0x800B23D8 (State12/13/21/22/24..32/34..36/38..49/53..55Enter), words of the state records in the table around 0x800BE15C only
 *   (no jal names them); each adapter sets v0 only. A stack frame or racer pointer that is unaligned, outside RAM, or a racer word inside the frame declines before the first call.
 * Batch 39 39b: the start hooks of 20 particle types (EXE, no guard; they call through MmrCalls).
 * Batch 40 40a (through MmrCalls): 19 particle update hooks (EXE, no guard; table 0x8006868C, ParticleUpdate only), and from GAME.BIN the 4 pause
 *   menu sounds, PowerUp0..4Use and 11 RaceObjType Draw / Slot / Destroy hooks. Each adapter sets v0 only (the original's on every path).
 * Batch 40 40b (GAME.BIN object kinds, all through MmrCalls; ObjKind64Reset makes no call): the ObjCreateKindN / ObjKindNReset / ObjKindNDestroy
 *   functions of the object type table, ObjectAlloc (23 jal sites) and ObjTypeCallC. Their callers read v0 only; each adapter sets v0 only.
 *   Declines (the original runs): an unaligned or outside-RAM frame, record or object (or one inside the frame), for ObjTypeCallC a callback
 *   word outside RAM or unaligned, for ObjCreateKind44 a frame over 0x800C1348.
 * Batch 41 41a (GAME.BIN, through MmrCalls): 36 hooks of the racer effects (start / update / draw / end of the falls, stun, re-entry, blast wave,
 *   burn, wake trail, shrink, confuse, float, flatten). Called by jalr through the effect tables, which read no register after them; v0 is still the
 *   original's (untouched where it is). Declines (the original runs): an unaligned or outside-RAM frame, racer or effect record (or one inside
 *   the frame).
 * Batch 41 41b (GAME.BIN, all through MmrCalls): player state handlers 0x80086020 .. 0x800B8238 (State11/9/10/7_8, State2/3/4to6, State0,
 * 16/17/18_19/20/23/34/50/52/56), CameraPathObjectCreate / Rewind and the ticks of object kinds 1, 29, 32, 42, 44 (slot), 53, 61, 64, 67.
 * Batch 42 42a (EXE, all through MmrCalls): 39 functions of the object, model, node, effect and particle layer (object and node pool wrappers,
 *   tree walks, effect / particle / hit area / hint creators, ClusterInit / Morph, particle starts, per-frame model and object updates). v0 is what
 *   the original leaves there. Declines (the original runs): an unaligned or outside-RAM frame or first pointer read before the first call (or one
 *   inside the frame); NodePoolAlloc without a parent (the original stops).
 * Batch 42 42b (EXE and GAME.BIN, all through MmrCalls): 37 functions: the sound voice helpers, vibration stop, racer palette reset and
 *   racing line / fork helpers, race flow (fall out, stun, blast wave hit, go start / update, end timer, target panel, banner, music). v0 is
 *   what the original leaves there. Declines (the original runs): an unaligned or outside-RAM frame or pointer read before the first call (or
 *   one inside the frame); a rank sort of more than 8 racers; a zero or -1 divisor of RacerLoopSoundUpdate; an unknown fall effect jump table;
 *   a voice mute list longer than 64.
 * Batch 43 43a (GAME.BIN, all through MmrCalls): 35 functions of racer physics, AI steering, start boost, wake trails, surfaces, finish /
 *   ranks / teams, ghost and circuit object helpers. v0 is what the original leaves there. Declines (the original runs): an unaligned or
 *   outside-RAM frame, racer, record or pointer read before the first call (or one inside the frame); a zero or INT_MIN / -1 divisor of
 *   ObjKind14ColourBlend and ArcFlightEnd; a flight record overlapping the racer's velocity; an attack module table of more than 64 records.
 * Batch 43 43b (EXE and GAME.BIN, all through MmrCalls): 31 functions: panel frame, HUD lap counter / time / panels (VS, TEAMS) / bonus round,
 *   pause lines and owner panel, result time row, POINT WIN clip, credits text roll, backdrop jitter and corners, particle draw, sound voice
 *   start / reap / pitch, time format, node tree walk, object pool, chunk lights, font chunk. v0 is what the original leaves there. Declines (the
 *   original runs): an unaligned or outside-RAM frame or pointer read before the first call (or one inside the frame); GteSetZAverage while PGXP
 *   is on; more than 0x8000 light records or 0x1000 fonts; a voice record over its descriptor or bank; HudVsTeams with more than 8 racers or a
 *   team above 3.
 * Batch 44 44b (EXE and GAME.BIN, all through MmrCalls): 21 functions: menu screen create / finish / destroy, pad, primitive buffer, video
 *   mode and draw environment setup, draw areas, VRAM object ticks, racer palettes restore, ghost lap end, transition start,
 *   race progress, menu row frame. v0 is what the original leaves there. Declines (the original runs): an unaligned or outside-RAM frame
 *   or pointer read before the first call (or one inside the frame); DrawAreaSet with no primitive memory left; GhostLapDone without a ghost
 *   or racer; an unaligned PutDrawEnv hook.
 * Batch 45 45a: small functions of the pads, menus, memory card, session progress, pause screens (GAME.BIN), sound voices and loading
 *   (EXE), through MmrCalls. v0 is what the original leaves there. Declines (the original runs): an unaligned or outside-RAM frame or
 *   pointer read before the first call; LoadWeightsSet with weights outside 4096 +- count (a break in the original); PauseMenuTitle with a
 *   null screen.
 * Batch 45 45b (EXE and GAME.BIN, all through MmrCalls): 66 small functions of the race, objects, effects, camera, models, physics and
 *   drawing (mmr_b45b_run): handler tables, object and racer helpers, camera presets, effect matrices, block groups, module tables, the
 *   libgpu wrappers. Declines: a frame or pointer outside RAM / scratchpad or unaligned, a list that does not end, the trap paths, and
 *   PGXP for GteBackColourLoadSaved.
 * Batch 46 46a (EXE and GAME.BIN, through MmrCalls): 21 functions of the pads, menus, pause screen, progress, HUD, sound and loading.
 * Declines: the sp frame and every pointer read before the first call (see the functions in mmr_decomp_core.c).
 * Batch 46 46b (mmr_b46b_run): race object, effect, item, model and drawing functions. Declines: a frame or pointer outside RAM /
 *   scratchpad or unaligned; in LineSegmentsDraw also PGXP, an add overflow and packets over their own segments. ObjCreateKind11 declines kinds 8..99 and CharacterModelsBuild a character count that disagrees with the race state (both a `break` in the original).
 * ---- b47a header begin ----
 * Batch 47 47a (mmr_b47a_run, EXE and GAME.BIN, through MmrCalls): state machine apply, chunk walker, race states 50-52, pause and
 *   result screens, lap count, knock-out score, pads, character pick, unlocks, attack module relocation, menu backdrop. Declines: a frame
 *   or pointer outside RAM / scratchpad or unaligned, a chunk chain that does not end, character draws that cannot end, a screen size of
 *   0 or -1.
 * ---- b47a header end ----
 * B47B-header begin
 * Batch 47 47b (mmr_b47b_run): heap, particle, tween, attack, camera, effect and sound functions. Declines: a frame or pointer
 * outside RAM / scratchpad or unaligned, a `break`, a loop that would not end.
 * B47B-header end
 * Batch 48 48a (mmr_b48a_run, EXE and GAME.BIN, through MmrCalls): place_at_marker, state20_enter, ai_control, trigger_update, racers_create, state4to6_enter, pads_update, ghost_step, racer_create, window_elimination, hint_react, racer_update. Declines: an unaligned or non-RAM frame, or a pointer
 * read before the first call that is unaligned, outside RAM or over the frame.
 * Batch 48 48b (mmr_b48b_run): effect, camera and drawing functions (GTE ones decline while PGXP is on). Declines: a frame or pointer
 * outside RAM / scratchpad or unaligned, a `break`, a loop that would not end.
 * Batch 48 48c (mmr_b48c_run): effect, particle, attack and camera functions. Declines: a frame or pointer
 * outside RAM / scratchpad or unaligned, a `break`.
 * Batch 48 48d (mmr_b48d_run, EXE and GAME.BIN, through MmrCalls): camera_init, point_win_banner, race_setup, palette_tint, draw_text, model_orient, racer_turn. Declines: an unaligned or non-RAM frame, or a pointer
 * read before the first call that is unaligned, outside RAM or over the frame.
 * Batch 49 49a (mmr_b49a_run, EXE and GAME.BIN, through MmrCalls): pairs, bsp_walk, model_tilt, collide, anim_update. Declines: an unaligned or non-RAM frame, or a pointer
 * read before the first call that is unaligned, outside RAM or over the frame.
 * Batch 49 49b (mmr_b49b_run, EXE and GAME.BIN, through MmrCalls): vibration_frame, menu_backdrop_draw, racer_item_give. Declines: an unaligned or non-RAM frame, or a pointer
 * read before the first call that is unaligned, outside RAM or over the frame.
 * Batch 50 50a (mmr_b50a_run, EXE and GAME.BIN, through MmrCalls): motion, speed_update, put_disp_env. Declines: an unaligned or non-RAM frame, or a pointer
 * read before the first call that is unaligned, outside RAM or over the frame.
 * Batch 50 50b (mmr_b50b_run, EXE and GAME.BIN, through MmrCalls): emitter, powerup2, effect36_draw. Declines: an unaligned or non-RAM frame, or a pointer
 * read before the first call that is unaligned, outside RAM or over the frame.
 * Batch 51 51a (mmr_b51a_run, GAME.BIN, through MmrCalls): RacerVsVolumes. Declines: an unaligned or non-RAM frame, or a block
 * that is unaligned, outside RAM or over the frame.
 * Batch 51 51b (mmr_b51b_run, EXE): effect_update, spu_malloc, spu_gc. Declines: an unaligned or non-RAM frame, an object or SPU heap table that is
 * unaligned, outside RAM or over the frame / heap globals, a heap whose last entry is free or a hole.
 * Batch 52 52a (mmr_b52a_run, FRONTEND.BIN, menu drawing and sounds): draw_row, sfx_move, sfx_value, sfx_select, sfx_back, title_banner, window, sparkle_spawn, fade_bar, main_menu, row, screen_frame, prompt_frame, toggle_row, player_panel, title, position_draw, position_update, vibration_draw, vibration_item, language_flag, prompt_row.
 * Declines: an unaligned or non-RAM frame; a screen, item, rect or sprite record the function dereferences that is unaligned,
 * outside RAM or over the frame.
 * Batch 52 52b (mmr_b52b_run, FRONTEND): 31 option row, option screen and backup / restore callbacks. Declines: an unaligned
 * or non-RAM frame; a row item, screen or value byte that is unaligned, outside RAM or over the frame.
 * Batch 53 53a (mmr_b53a_run, FRONTEND): 15 menu screen builders and menu callbacks. Declines: an unaligned or non-RAM frame;
 * a screen or worker pointer that is unaligned or outside RAM.
 * Batch 53 53b (mmr_b53b_run, FRONTEND.BIN, card, records, progress and stats drawing): card_result, sjis, card_message, card_format, save_prompt, card_panel, boot_card, load_screen, load_row, stats_row, backdrop_bars, code_text, record_panel, records_draw, records_update, progress_board, progress_row, portrait.
 * Declines: an unaligned or non-RAM frame; a screen, item or sprite record the function dereferences before its first call that is
 * unaligned, outside RAM or over the frame.
 * Batch 54 54a (mmr_b54a_run, INTRO.BIN and SCRIPT.BIN): the state functions of the intro and ending screens and the leaf helpers
 * of the film player. Declines: an unaligned or non-RAM frame; a stream state pointer that is unaligned, outside RAM or over the frame.
 * Batch 54 54b (mmr_b54b_run, MEMOIRS.BIN, memoirs screen): word_wrap, page_count, button_icon, mng_index, cursor_sound, letter_page, entry_panel, portrait, draw, input, setup.
 * Declines: an unaligned or non-RAM frame; an item, table or chunk word the function dereferences before its first call that is
 * unaligned, outside RAM or over the frame; a line or text buffer outside RAM; a chunk count above 0x10000.
 * Batch 55 55a (mmr_b55a_run, RESULTS.BIN, results screen): sound_move, sound_value, sound_confirm, sound_back, bonus_round, rank_medal, team_medal, title_bar, portrait, wins_player, wins_team, player_row, team_row, item_draw, zoom, lives_panel, table_draw, menu_build, store_records, decide.
 * Declines: an unaligned or non-RAM frame; a racer record, row slot, menu item or sprite record read before the first call that is
 * unaligned, outside RAM or over the frame; a team with no racer (first 32 records); more than 8 racers (ResultsStoreRecords).
 * Batch 55 55b (mmr_b55b_run, TOURNSEL.BIN, tournament screen): picture_list_set, style_sound2, style_sound3, start, draw_entry, button_bar, wins_screen, quit_icons, button, title_banner, wins_pips, player_rows, panel_frame, wins_row, winner.
 * Declines: an unaligned or non-RAM frame; an argument or record the function dereferences before its first call that is
 * unaligned, outside RAM or over the frame; a picture list that reaches the word it is stored in.
 * PreraceVoice1 0x800C2E44 is written and tested but has no row: ResultsTeamRowDraw of RESULTS.BIN has the same address, and the framework holds one C
 * function per address (a second row stops the game at activation).
 * Batch 56 56a (mmr_b56a_run, PRERACE.BIN, pre-race scene): state_draw0, state_draw1, state_draw2, state_draw3, state_draw4, state_draw5, state_draw6, state3, state4, state5, markers_chunk, camera_zones_chunk, scene_update, exit, ai_deadlines, ai_hurry, loading_bar, msg_line, msg_first_line, msg_frame, controller_prompt, title_bar, draw_scene, voice1, voice3, footstep, racer_place, stage_reset, load_weights.
 * Declines: an unaligned or non-RAM frame; a lineup record, racer, rectangle or font pointer read before the first call that is
 * unaligned, outside RAM or over the frame; a racer word of the eight stage racers that overlaps the racer table (stage reset);
 * a load-step case table that is not the original one.
 * Batch 56 56b (mmr_b56b_run, PRERACE.BIN, geometry of the pre-race scene): quad_g4, drift_init, drift_draw, cell_panel, cell_ring, layout, backdrop, world_pass, scene_draw.
 * Declines: an unaligned or non-RAM frame; PGXP on (drift_draw, backdrop, scene_draw when posed); a cell record, vertex or
 * colour list, racer record, primitive or slot read before the first call that is unaligned, outside RAM or over the frame; more than
 * 32 cells (layout) or 8 racers (scene_draw).
 * Batch 57 57a (mmr_b57a_run, PRERACE.BIN, racers of the pre-race scene): tilt, pose, input, hold, control.
 * Declines: an unaligned or non-RAM frame; a racer, stage record or model given or read before the first call that is
 * unaligned, outside RAM or over the frame; a slot or player index above 7; pose: a record over the racer.
 * Batch 57 57b (mmr_b57b_run, PRERACE.BIN, pre-race scene camera flights): walk_in_end, walk_in, final.
 * Declines: an unaligned or non-RAM frame; more than 8 racers; a racer pointer that is unaligned, outside RAM or over the frame.
 * Batch 58 58a (mmr_b58a_run, CHARSEL.BIN, scenery of the character screen): rect_step, sparks_draw, panel_wobble, panel_frame, draw_cell, mode_title, hint_confirm, hint_quit, draw_hint, hint_applies, hint_cycle, team_screen, build_available, draw_grid, draw_frame.
 * Declines: an unaligned or non-RAM frame; a rect, record, sheet or table address the function dereferences before its first
 * store or call that is unaligned or outside RAM (RectStep: also 0 frames while the rect has to move; DrawPanelFrame: a slot
 * outside 0..7; BuildAvailable: a human whose character is 12 or more).
 * Batch 58 58b (mmr_b58b_run, CHARSEL.BIN, character screen): set_panel_rects, team_confirm, count_humans, level_badge, char_banner, pad_icon, player_frame, port_label, prompt_box, prompt_panel, team_cursor, cursor, prompt_common.
 * Declines: an unaligned or non-RAM frame; an argument or record the function dereferences before its first call that is
 * unaligned, outside RAM or over the frame.
 * Batch 59 59a (mmr_b59a_run, CHARSEL.BIN, logic of the character screen): team_to_id, split_on_select, assign_ids, join_on_start, update_team, update_char.
 * Declines: an unaligned or non-RAM frame; a current-player record that is unaligned or outside RAM (SplitOnSelect: the
 * record of its argument); AssignIds with two or more humans: more than 8 of them, or a colour id above 8.
 * Batch 59 59b (mmr_b59b_run, CHARSEL.BIN, prompts): step_back, time_trial, quit_menu, another_player, split.
 * Declines: an unaligned or non-RAM frame; an argument or record the function dereferences before its first call that is
 * unaligned, outside RAM or over the frame.
 * Batch 60 60a (mmr_b60a_run, TRACKSEL.BIN, bars, icons and small cells of the track screen): row_tint, grid_cell, mice_easy_cell, tournament_draw, panels_draw, slide_rect_frame, spin_sprite, confirm_icons, quit_icons, hint_bar, hint_animate, bottom_bar, title_banner, info_frame.
 * Declines: an unaligned or non-RAM frame; SlideRectFrameDraw also a rect or slide record that is unaligned or outside RAM
 * (or a rect inside its frame); TitleBannerDraw a slide record unaligned or outside RAM. RowTintSet never declines.
 * Batch 60 60b (mmr_b60b_run, TRACKSEL.BIN, small logic of the track screen): noop, style_sound0, style_sound1, style_sound2, style_sound3, open_tournament, outline_list_set, picture_list_set, circuit_picture_load, box_rect_set, panels_settled, select_panel_player, destroy_screens, cursor_to_circuit, init_panels, character_allowed, panel_slide, rect_tween.
 * Declines: an unaligned or non-RAM frame; a list, record, box slot, colour or player record that is unaligned or outside RAM
 * (OutlineListSet also: more than 1024 blocks, a block on its own globals); SelectPanelPlayer: player 0x7FFF; a character
 * above 11 or a pad above 7 (outside the stack tables); RectTween: a move with steps 0.
 * Batch 61 61a (mmr_b61a_run, TRACKSEL.BIN, the grid of the track screen): tournament_entry, tournament_list, screen_links, tournament_cell, cell_badge_zoom, panel_frame, completion_glow, circuit_info, draw_cell.
 * Declines: an unaligned or non-RAM frame; DrawCell also its caller argument area or item record (outside RAM or over the
 * frame), TournamentCell its item record (unaligned, outside RAM or inside the frame).
 * Batch 61 61b (mmr_b61b_run, TRACKSEL.BIN, panels, digits and pictures of the track screen): unlock_picture_load, picture_decode, prize_header_draw, wins_digits_draw, panel_screen_draw, panel_boxes_draw, result_frame_draw, change_character, panel_item_draw, time_digits_draw.
 * Declines: an unaligned or non-RAM frame; a player record, box block, button item, rect, slide record or picture list that is
 * unaligned, outside RAM or over the frame; PanelItemDraw also a player argument above 255. TrackselMdecDecodeStep stays
 * original (it spins on a byte set by an interrupt callback).
 * Batch 62 62a (mmr_b62a_run, TRACKSEL.BIN, the screens after a race): result_screen, challenge_result, level_up_banner.
 * Declines: an unaligned or non-RAM frame.
 * Batch 62 62b (mmr_b62b_run, TRACKSEL.BIN, the large screen functions): build_screens, unlock_announce_draw, circuit_outline_draw.
 * Declines: an unaligned or non-RAM frame; CircuitOutlineDraw also home slots of a0 / a1 outside RAM and a vertex list or
 * sheet sprite that is unaligned, outside RAM or over the frame.
 * Batch 63 63a (mmr_b63a_run, RESULTS.BIN, the rest of the results screen): panel_draw, commit, rank_teams, row_slots_fill.
 * Declines: an unaligned or non-RAM frame, a team number outside RAM.
 * Batch 63 63b (mmr_b63b_run, TRACKSEL.BIN): grid_side_circuit_draw, challenge_grid_build.
 * Declines: an unaligned or non-RAM frame; grid_side_circuit_draw also a menu item outside RAM or over the frame.
 * Batch 63 63c (mmr_b63c_run, TOURNSEL.BIN, the last functions of the tournament screen): style_sound0, style_sound1, picture_decode, progress_draw.
 * Declines: an unaligned or non-RAM frame; picture_decode also a bad rect.
 * Batch 64 64a: the 38 functions of two instructions, `jr ra` with nothing or one action in the delay slot (7 EXE, 31 GAME.BIN), written by a script. The four guard
 *   words hold the whole function, so any code a guard accepts does the same thing.
 * Batch 65 65a: MenuSparkleDraw (FRONTEND.BIN), CdStreamStop and GteScreenOffsetShift (EXE, entered by nothing: only tested).
 * Declines: an unaligned or non-RAM frame or one over the data used; GteScreenOffsetShift while PGXP is on.
 * Batch 65 65b (mmr_b65b_run): racer_reset, race_view_camera, racer_human_control.
 * Declines: an unaligned or non-RAM frame or racer record; race_view_camera also while PGXP is on.
 * Batch 66 66a (mmr_b66a_run): frame_period_set, cd_wait_idle, pad_main_mode_set, player_pad_main_mode_set (EXE),
 * frontend_enter and frontend_state0_tick (FRONTEND.BIN). The wait loops repeat the original callees, which do the waiting.
 * Declines: an unaligned or non-RAM frame or one over the data used; a player index that points outside RAM or into the frame.
 * Batch 67 67a (mmr_b67a_run): card_sync_result, card_check, save_load, save_write_new, save_write, card_format_slot,
 * card_slot_poll and card_boot_probe (FRONTEND.BIN). MemCardSync and the other callees run as original code through `call`.
 * Declines: a frame unaligned, outside RAM or over the data used; a profile or a data buffer outside RAM or in the frame.
 * Batch 67 67b (mmr_b67b_run): the screen between the menus and the race (PRERACE.BIN): prerace_load_character_set,
 * prerace_init, prerace_state0/1/2/6, prerace_update, prerace_draw. The disc and overlay waits stay in the original callees.
 * Declines: an unaligned or non-RAM frame, or one over a fixed word the function uses.
 * Batch 68 68a (mmr_b68a_run): card_save_prompt_yes, card_load_one_start, card_load_all_start, load_game_screen_leave,
 * overwrite_prompt_draw, card_save_worker and card_load_worker (FRONTEND.BIN). The card waits stay in the original callees.
 * Declines: an unaligned or non-RAM frame or one over the data used; a screen or item pointer outside RAM, unaligned or in the frame.
 * Batch 68 68b (mmr_b68b_run, FRONTEND.BIN): the frame of the main menu: frontend_open_memoirs, frontend_play_showreel,
 * frontend_state0_draw, frontend_draw, frontend_overlay_tick, frontend_overlay_apply, frontend_start_mode and
 * frontend_update. The waits stay inside the original callees.
 * Declines: an unaligned or non-RAM frame or one over the data used; a menu item outside RAM or in the frame.
 * Batch 69 69a (mmr_b69a_run, TRACKSEL.BIN): tracksel_exit, tracksel_confirm_circuit, tracksel_panel_confirm,
 * tracksel_unlock_announce, tracksel_grid_input_cb, tracksel_init, tracksel_update and tracksel_draw (entry 0x8008E90C,
 * with its body). The waits stay inside the original callees.
 * Declines: an unaligned or non-RAM frame or one over the data used; an item or pad outside RAM or in the frame; an
 * unlock table with no end.
 * Batch 69 69b (mmr_b69b_run, TOURNSEL.BIN and CHARSEL.BIN): leave, start and frame functions of the tournament and
 * character screens: tournsel_exit, tournsel_continue, tournsel_init, tournsel_update, charsel_leave, charsel_draw,
 * charsel_update and charsel_init. The waits stay inside the original callees.
 * Declines: an unaligned or non-RAM frame or one over the data used; charsel_init with kept choices and a pad byte
 * other than -1 and 0-7.
 * Batch 70 70a (mmr_b70a_run, MEMOIRS.BIN and RESULTS.BIN): memoirs_exit, memoirs_select, memoirs_frame, memoirs_update,
 * results_leave, results_draw, results_update. The waits stay inside the original callees.
 * Declines: an unaligned or non-RAM frame or one over the data used; a results menu item outside RAM or in the frame.
 * Batch 70 70b (mmr_b70b_run, INTRO.BIN and SCRIPT.BIN): the film player (str_play, str_open, script_str_open) and the
 * state functions, draws and updates of the start-up films and the films between screens. StrTick and ScriptStrTick stay
 * original (they spin on an interrupt word). Declines: an unaligned or non-RAM frame or one over the data used; a
 * rectangle (str_play) or stream state (the two opens) unaligned, outside RAM or in the frame.
 * Batch 71 71a (mmr_b71a_run, GAME.BIN and two EXE rows): state56_update, state56_enter, state1_enter, place_on_track,
 * scene_build, pause_menu, race_update, race_draw, row_update, row_draw. The waits stay inside the original callees.
 * Declines: an unaligned or non-RAM frame or one over 0x80010000-0x800DFFFF; a slot word, racer or player record
 * that is unaligned, outside RAM or in the frame.
 * Batch 71 71b (mmr_b71b_run, EXE): the overlay switch (overlay_request, script_request, overlay_advance,
 * boot_state_tick), the frame flip, the CD boot and disc list, and the engine boot. main and GameLoop stay original (main
 * loop). Declines: an unaligned or non-RAM frame or one over the words written; an overlay row of 10 and up, a slot
 * whose load address is outside RAM; a path cache unaligned, outside RAM, in the frame or with other levels.
 * Batch 72 72a (mmr_b72a_run): two empty draw handlers (guarded by their two words), the MDEC waits of TRACKSEL, TOURNSEL,
 * INTRO and SCRIPT, and five functions of TRACKSEL / INTRO that share their address with a row of another screen: with
 * PreraceVoice1 (mmr_b56a_run) they are in k_shared_second, one adapter per address picks the resident function.
 * Declines: the frame, globals under the frame, bad sprite / stream pointers, a palette of more than 16 rows.
 * Batch 72 72b (mmr_b72b_run; EXE, INTRO, SCRIPT, TOURNSEL, TRACKSEL, FRONTEND): functions that run inside an interrupt:
 * the CD task, sector and XA handlers, the MDEC output callbacks and the memory card callback. No GTE, no static scratch.
 * Declines: an unaligned or non-RAM frame or one over the words used; a task record, stream pointer, film context or card
 * status byte the original would fault on; a task type or block step that reaches a `break`.
 * Batch 73 73a (mmr_b73a_run; INTRO, TOURNSEL, SCRIPT, TRACKSEL): the film and picture decoder library (libpress): VLC
 * decoders, table builder, MDEC and DMA setup and waits. No GTE, no static scratch.
 * Declines: an unaligned or non-RAM frame, buffer, stream, output or table; a register pointer word that is neither an
 * aligned register nor an aligned RAM word; a packed table that does not fit its buffer.
 * Batch 74 74a (mmr_b74a_run; EXE): FixMul, RacerApplyTuning, PlayerCharacterOpen, CharacterOpen, CircuitOpen and
 * CameraPresetSelect. The packages mmr.tuning, mmr.race, mmr.unlocks and mmr.camera replace these addresses inside the
 * recompiled body, which an override runs before: each adapter asks psx_mod_try_function_replacement first. FixMul's
 * callers read none of t0, t1, hi, lo, so only v0 is set. Declines: an unaligned or non-RAM frame, racer, settings
 * record or player byte, or one over the frame; FixMul and CameraPresetSelect never decline.
 * Both run every frame for every racer. The C code only reads guest memory and returns
 * the same value in v0, so the game computes exactly what it computed before.
 * TCP: {"cmd":"mod_cmd","name":"mmr_decomp_stats"} reports how often each ran. */

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "cpu_state.h"
#include "func_override.h"
#include "interrupts.h"
#include "mod_plugins.h"
#include "pgxp.h"
#include "mmr_decomp_core.h"
#include "psx_cycles.h"

extern uint32_t psx_peek_word_untraced(uint32_t addr);

/* Batch 10: the C of a function that calls Sqrt leaves LZCS / LZCR (GTE data registers 30 / 31) as the original's `mtc2 a0,$30`
 * does. The adapter of such a function records the CPU for the hook (single threaded: one call at a time). Batch 11: the same
 * CPU is what the GTE hooks of MatrixApply act on. Each hook is the call the recompiled code makes for that instruction
 * (generated/SLES_019.21_full_00.c, func_8001A7CC ...): `ctc2` of $0..$3, $5..$11, $13..$15, $24, $25 is a plain store into gte_ctrl, of
 * $4 / $12 / $20 / $26 / $27 / $29 / $30 / $31 the helper gte_write_ctrl (it sign-extends the aliased word); `mtc2` of the aliased data
 * words is gte_write_data (it first normalises every aliased backing word, then writes), of $0 a plain store; `mfc2` of MAC1..3 reads the backing word; the command is gte_execute (import of all 64 words, the
 * command, export of all 64 words; it also runs the PGXP MVMVA hook, which returns at once while the engine is off). `mtc2 $30`
 * of the old Sqrt hook is now gte_write_data too: the same normalisation and the same clearing of the NCLIP zero-safe flag
 * as the original (before, only words 30 / 31 were written). */
static struct CPUState* g_b10_cpu;

static void b10_gte_set(uint32_t lzcs, uint32_t lzcr)
{
    (void)lzcr;                                       /* the runtime derives LZCR from LZCS itself */
    if (g_b10_cpu)
        gte_write_data(g_b10_cpu, 30, lzcs);
}

/* The aliased words: the recompiler emits the runtime's helper for exactly these (psxrecomp recompiler/include/
 * gte_register_classification.h: ctrl 4 12 20 26 27 29 30 31 = 0xEC101010, data 1 3 5 7..19 23 28..31 = 0xF08FFFAA) and a plain
 * store into the backing word for every other register. Batch 11 only wrote ctrl 8..15 and data 9..11 / 30; batch 12 also writes
 * ctrl 0..7 / 24..26 and data 0 / 1 (MatrixMul, GteSetMatrix, GteSetProjection). */
#define MMR_GTE_CTRL_HELPERS 0xEC101010u
#define MMR_GTE_DATA_HELPERS 0xF08FFFAAu

static void b11_gte_ctc2(uint32_t reg, uint32_t value)
{
    if (!g_b10_cpu)
        return;
    if ((MMR_GTE_CTRL_HELPERS >> (reg & 31u)) & 1u)
        gte_write_ctrl(g_b10_cpu, (uint8_t)(reg & 31u), value);
    else
        g_b10_cpu->gte_ctrl[reg & 31u] = value;
}

static void b11_gte_mtc2(uint32_t reg, uint32_t value)
{
    if (!g_b10_cpu)
        return;
    if ((MMR_GTE_DATA_HELPERS >> (reg & 31u)) & 1u)
        gte_write_data(g_b10_cpu, (uint8_t)(reg & 31u), value);
    else
        g_b10_cpu->gte_data[reg & 31u] = value;
}

#define MMR_GTE_DATA_READ_HELPERS 0xB08F8FAAu                  /* data 1 3 5 7..11 15 16..19 23 28 29 31: the helper reads */

static uint32_t b11_gte_mfc2(uint32_t reg)
{
    if (!g_b10_cpu)
        return 0u;
    if ((MMR_GTE_DATA_READ_HELPERS >> (reg & 31u)) & 1u)
        return gte_read_data(g_b10_cpu, (uint8_t)(reg & 31u));
    return g_b10_cpu->gte_data[reg & 31u];
}

/* The game counts its milliseconds in the handler of a timer interrupt that fires 1000 times a second. The recompiled code takes pending
 * interrupts at every block edge; a C function has no edges, so two timer pulses that fell inside one became one tick and the race clock
 * ran about 7 % slow. Every call to guest code and every GTE command of the C is therefore an edge too. Delivery leaves the resume address
 * in cpu->pc, and the caller of a replaced function takes a pc that is not 0 for a jump into the original code (the race then ended by
 * itself), so pc is put back. */
static void mmr_take_interrupts(struct CPUState* cpu, uint32_t resume)
{
    const uint32_t pc = cpu->pc;
    psx_check_interrupts_at(cpu, resume);
    cpu->pc = pc;
}

static void b11_gte_cop2(uint32_t command)
{
    if (!g_b10_cpu)
        return;
    gte_execute(g_b10_cpu, command);
    mmr_take_interrupts(g_b10_cpu, g_b10_cpu->gpr[31]);
}

/* The PGXP engine keeps host-only precision shadows per instruction (the PGXP_* hooks of the generated code, in the pgxp build
 * variant) and inside gte_execute (pgxp_gte_mvmva); C that issues the GTE instructions without those hooks would leave the
 * shadows stale. Guest-visible state is never touched by PGXP, but its shadows steer the sub-pixel vertices (and NCLIP
 * culling) of the enhancements, so while it is on (enabled, or source tracking, even inside a suppression bracket) every
 * path that issues a GTE instruction declines and the original runs. Off by default; the texture / geometry / precise NCLIP /
 * native wide projection options switch it on. */
static int b11_gte_ok(void)
{
    /* No CPU pointer yet: the writes above would be dropped without a word (GteSetZAverage, the first C function at boot, once left
     * ZSF3 at 341 for the whole game that way), so the original runs. */
    return g_b10_cpu && !(pgxp_enabled() || pgxp_active());
}

/* gte_mark / gte_undo: the GTE backing words and the command completion time, for a function that declines after it issued GTE
 * instructions (single threaded, one mark at a time). */
static struct {
    uint32_t d[32], c[32];
    uint64_t ts;
} g_b11_gte_mark;

static void b11_gte_mark(void)
{
    if (!g_b10_cpu)
        return;
    memcpy(g_b11_gte_mark.d, g_b10_cpu->gte_data, sizeof g_b11_gte_mark.d);
    memcpy(g_b11_gte_mark.c, g_b10_cpu->gte_ctrl, sizeof g_b11_gte_mark.c);
    g_b11_gte_mark.ts = g_b10_cpu->gte_ts_done;
}

static void b11_gte_undo(void)
{
    if (!g_b10_cpu)
        return;
    memcpy(g_b10_cpu->gte_data, g_b11_gte_mark.d, sizeof g_b11_gte_mark.d);
    memcpy(g_b10_cpu->gte_ctrl, g_b11_gte_mark.c, sizeof g_b11_gte_mark.c);
    g_b10_cpu->gte_ts_done = g_b11_gte_mark.ts;
}

static int b17_ws_cull(void);
static const MmrGuest k_guest = {psx_mod_read_word,  psx_mod_read_half,  psx_mod_read_byte,
                                 psx_mod_write_word, psx_mod_write_half, psx_mod_write_byte, b10_gte_set,
                                 b11_gte_ctc2, b11_gte_mtc2, b11_gte_mfc2, b11_gte_cop2, b11_gte_ok, b11_gte_mark,
                                 b11_gte_undo, b17_ws_cull};
static uint64_t g_calls_trigger, g_calls_material;
static uint64_t g_calls_fix_div, g_calls_vec_scale, g_calls_vec_div, g_calls_vec_dot,
    g_calls_vec_cross, g_calls_feature_on, g_calls_pad_action, g_calls_node_get,
    g_calls_material_get, g_calls_move_mode, g_calls_poly_trigger, g_calls_poly_material;

/* batch 3 counters */
static uint64_t g_calls_racer_part_node, g_calls_racer_at_rank, g_calls_racer_root_matrix, g_calls_racer_heading_to_node, g_calls_pad_is_connected, g_calls_pad_port_type, g_calls_player_port, g_calls_pad_config, g_calls_state_get, g_calls_state_pending, g_calls_state_info_flags, g_calls_state_flags_of_slot, g_calls_state_just_entered, g_calls_matrix_identity, g_calls_instance_set_position, g_calls_racer_add_external_push;

static int replace_pattern(struct CPUState* cpu, uint32_t table, uint64_t* calls)
{
    uint32_t out;
    if (!mmr_pattern_byte(&k_guest, table, cpu->gpr[4], cpu->gpr[5], &out))
        return 0;                                     /* untouched: original runs */
    cpu->gpr[2] = out;                                /* v0 */
    ++*calls;
    return 1;
}

static int trigger_code(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    return replace_pattern(cpu, MMR_TRIGGER_TABLE, &g_calls_trigger);
}

static int material(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    return replace_pattern(cpu, MMR_MATERIAL_TABLE, &g_calls_material);
}

/* ---- batch 2: arguments in a0..a3 (gpr[4..7]), result in v0 (gpr[2]) ---- */

static int fix_div(struct CPUState* cpu, uint32_t address)
{
    uint32_t out;
    (void)address;
    if (!mmr_fix_div(cpu->gpr[4], cpu->gpr[5], &out))
        return 0;                                     /* divide by zero: original runs */
    cpu->gpr[2] = out;
    ++g_calls_fix_div;
    return 1;
}

static int vec_scale(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_vec_scale(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6]);
    ++g_calls_vec_scale;
    return 1;
}

static int vec_div(struct CPUState* cpu, uint32_t address)
{
    uint32_t q;
    (void)address;
    if (!mmr_vec_div(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], &q))
        return 0;
    cpu->gpr[2] = q;
    ++g_calls_vec_div;
    return 1;
}

static int vec_dot(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_vec_dot(&k_guest, cpu->gpr[4], cpu->gpr[5]);
    ++g_calls_vec_dot;
    return 1;
}

static int vec_cross(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    mmr_vec_cross(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6]);
    ++g_calls_vec_cross;
    return 1;
}

static int feature_on(struct CPUState* cpu, uint32_t address)
{
    uint32_t out;
    (void)address;
    if (!mmr_feature_on(&k_guest, cpu->gpr[4], &out))
        return 0;
    cpu->gpr[2] = out;
    ++g_calls_feature_on;
    return 1;
}

static int pad_action(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_pad_action(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6]);
    ++g_calls_pad_action;
    return 1;
}

static int node_get(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_node_get(&k_guest, cpu->gpr[4]);
    ++g_calls_node_get;
    return 1;
}

static int material_get(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_material_get(&k_guest, cpu->gpr[4]);
    ++g_calls_material_get;
    return 1;
}

static int move_mode(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_racer_set_move_mode(&k_guest, cpu->gpr[4], cpu->gpr[5]);
    ++g_calls_move_mode;
    return 1;
}

static int poly_trigger(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_poly_trigger(&k_guest, cpu->gpr[4]);
    ++g_calls_poly_trigger;
    return 1;
}

static int poly_material(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_poly_material(&k_guest, cpu->gpr[4]);
    ++g_calls_poly_material;
    return 1;
}

/* ---- batch 3: racer helpers, pad ports, state tables, small writers (never decline) ---- */

static int racer_part_node(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_racer_part_node(&k_guest, cpu->gpr[4], cpu->gpr[5]);
    ++g_calls_racer_part_node;
    return 1;
}

static int racer_at_rank(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_racer_at_rank(&k_guest, cpu->gpr[4]);
    ++g_calls_racer_at_rank;
    return 1;
}

static int racer_root_matrix(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_racer_root_matrix(&k_guest, cpu->gpr[4]);
    ++g_calls_racer_root_matrix;
    return 1;
}

static int racer_heading_to_node(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_racer_heading_to_node(&k_guest, cpu->gpr[4]);
    ++g_calls_racer_heading_to_node;
    return 1;
}

static int pad_is_connected(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_pad_is_connected(&k_guest, cpu->gpr[4]);
    ++g_calls_pad_is_connected;
    return 1;
}

static int pad_port_type(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_pad_port_type(&k_guest, cpu->gpr[4]);
    ++g_calls_pad_port_type;
    return 1;
}

static int player_port(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_player_port(&k_guest, cpu->gpr[4]);
    ++g_calls_player_port;
    return 1;
}

static int pad_config(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_pad_config(&k_guest, cpu->gpr[4]);
    ++g_calls_pad_config;
    return 1;
}

static int state_get(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_state_get(&k_guest, cpu->gpr[4], cpu->gpr[5]);
    ++g_calls_state_get;
    return 1;
}

static int state_pending(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_state_pending(&k_guest, cpu->gpr[4], cpu->gpr[5]);
    ++g_calls_state_pending;
    return 1;
}

static int state_info_flags(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_state_info_flags(&k_guest, cpu->gpr[4], cpu->gpr[5]);
    ++g_calls_state_info_flags;
    return 1;
}

static int state_flags_of_slot(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_state_flags_of_slot(&k_guest, cpu->gpr[4], cpu->gpr[5]);
    ++g_calls_state_flags_of_slot;
    return 1;
}

static int state_just_entered(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_state_just_entered(&k_guest, cpu->gpr[4]);
    ++g_calls_state_just_entered;
    return 1;
}

static int matrix_identity(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_matrix_identity(&k_guest, cpu->gpr[4]);
    ++g_calls_matrix_identity;
    return 1;
}

static int instance_set_position(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_instance_set_position(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]);
    ++g_calls_instance_set_position;
    return 1;
}

static int racer_add_external_push(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_racer_add_external_push(&k_guest, cpu->gpr[4], cpu->gpr[5]);
    ++g_calls_racer_add_external_push;
    return 1;
}

/* ---- batch 4: race code in GAME.BIN (never decline; v0 as the MIPS leaves it) ---- */

enum {
    B4_CELL_SPEED_HINT, B4_OBJECT_POSITION_GET, B4_TRIGGER_FALL_REASON, B4_BEST_LAP_COMPARE,
    B4_ANGLE_MIDPOINT, B4_RACER_EFFECT_UNLINK, B4_DUST_EFFECT_UPDATE, B4_GHOST_IS_NEW_BEST,
    B4_GHOST_DISARM, B4_TARGET_MARKS_AGE, B4_FIND_ROACH1, B4_FIND_WALDO, B4_FIND_BEATBOX,
    B4_FIND_TOXIN, B4_FIND_ROACH2, B4_FIND_VORTEX, B4_COUNT
};
static uint64_t g_calls_b4[B4_COUNT];
static const char* const k_b4_names[B4_COUNT] = {
    "racer_cell_speed_hint", "object_position_get", "trigger_fall_reason", "best_lap_compare",
    "angle_midpoint", "racer_effect_unlink", "dust_effect_update", "ghost_is_new_best",
    "ghost_disarm", "target_marks_age", "effect_oldest_find_roach1", "effect_oldest_find_waldo",
    "effect_oldest_find_beatbox", "effect_oldest_find_toxin", "effect_oldest_find_roach2",
    "effect_oldest_find_vortex"};

#define B4_CALLBACK(fn, id, call)                                  \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        (void)address;                                             \
        cpu->gpr[2] = (call);                                      \
        ++g_calls_b4[id];                                          \
        return 1;                                                  \
    }
B4_CALLBACK(b4_cell_speed_hint, B4_CELL_SPEED_HINT, mmr_racer_cell_speed_hint(&k_guest, cpu->gpr[4]))
B4_CALLBACK(b4_object_position_get, B4_OBJECT_POSITION_GET, mmr_object_position_get(&k_guest, cpu->gpr[5], cpu->gpr[6]))
B4_CALLBACK(b4_trigger_fall_reason, B4_TRIGGER_FALL_REASON, mmr_trigger_fall_reason(cpu->gpr[4]))
B4_CALLBACK(b4_best_lap_compare, B4_BEST_LAP_COMPARE, mmr_best_lap_compare(&k_guest, cpu->gpr[4], cpu->gpr[5]))
static int b4_angle_midpoint(struct CPUState* cpu, uint32_t address)
{
    uint32_t out;
    (void)address;
    if (!mmr_angle_midpoint(cpu->gpr[4], cpu->gpr[5], &out))
        return 0;                                     /* the original would loop forever: let it */
    cpu->gpr[2] = out;
    ++g_calls_b4[B4_ANGLE_MIDPOINT];
    return 1;
}
B4_CALLBACK(b4_racer_effect_unlink, B4_RACER_EFFECT_UNLINK, mmr_racer_effect_unlink(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B4_CALLBACK(b4_dust_effect_update, B4_DUST_EFFECT_UPDATE, mmr_dust_effect_update(&k_guest, cpu->gpr[5]))
B4_CALLBACK(b4_ghost_is_new_best, B4_GHOST_IS_NEW_BEST, mmr_ghost_is_new_best(&k_guest, cpu->gpr[4]))
B4_CALLBACK(b4_ghost_disarm, B4_GHOST_DISARM, mmr_ghost_disarm(&k_guest))
B4_CALLBACK(b4_target_marks_age, B4_TARGET_MARKS_AGE, mmr_target_marks_age(&k_guest))
B4_CALLBACK(b4_find_roach1, B4_FIND_ROACH1, mmr_effect_oldest_find_roach1(&k_guest, cpu->gpr[4]))
B4_CALLBACK(b4_find_waldo, B4_FIND_WALDO, mmr_effect_oldest_find_waldo(&k_guest, cpu->gpr[4]))
B4_CALLBACK(b4_find_beatbox, B4_FIND_BEATBOX, mmr_effect_oldest_find_beatbox(&k_guest, cpu->gpr[4]))
B4_CALLBACK(b4_find_toxin, B4_FIND_TOXIN, mmr_effect_oldest_find_toxin(&k_guest, cpu->gpr[4]))
B4_CALLBACK(b4_find_roach2, B4_FIND_ROACH2, mmr_effect_oldest_find_roach2(&k_guest, cpu->gpr[4]))
B4_CALLBACK(b4_find_vortex, B4_FIND_VORTEX, mmr_effect_oldest_find_vortex(&k_guest, cpu->gpr[4]))

static void register_batch4(void)
{
    int i;
    for (i = 0; i < B4_COUNT; ++i)
        g_calls_b4[i] = 0;
}

/* ---- batch 5: functions that call other functions (their callees are C, called directly) ---- */

enum {
    B5_SET_BRAKING, B5_VIBRATION_IS_ON, B5_PART_POSITION_GET, B5_PAD_DIGITAL_STEER_GET, B5_FALL_EFFECT14_UPDATE,
    B5_STATE34_FX_UPDATE, B5_STATE54_EXIT, B5_STATE55_EXIT, B5_STATE13_53_EXIT, B5_STATE33_EXIT, B5_STATE48_EXIT,
    B5_STATE45_EXIT, B5_STATE37_ENTER, B5_PAUSE_OWNER_CLAIM, B5_IN_ATTACK_OR_RESPAWN, B5_IS_RACING,
    B5_STILL_RACING, B5_ATTACK_BUTTONS_READ, B5_MATERIAL_UPDATE, B5_TRIGGER_CODE, B5_COUNT
};
static uint64_t g_calls_b5[B5_COUNT];
static const char* const k_b5_names[B5_COUNT] = {
    "racer_set_braking", "vibration_is_on", "racer_part_position_get", "pad_digital_steer_get",
    "fall_effect14_update", "state34_fx_update", "state54_exit", "state55_exit", "state13_53_exit",
    "state33_exit", "state48_exit", "state45_exit", "state37_enter", "racer_pause_owner_claim",
    "racer_in_attack_or_respawn_state", "racer_is_racing", "racers_still_racing", "attack_buttons_read",
    "racer_material_update", "racer_trigger_code"};

#define B5_CALLBACK(fn, id, call)                                  \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        (void)address;                                             \
        cpu->gpr[2] = (call);                                      \
        ++g_calls_b5[id];                                          \
        return 1;                                                  \
    }
B5_CALLBACK(b5_set_braking, B5_SET_BRAKING, mmr_racer_set_braking(&k_guest, cpu->gpr[4]))
B5_CALLBACK(b5_vibration_is_on, B5_VIBRATION_IS_ON, mmr_vibration_is_on(&k_guest, cpu->gpr[4]))
B5_CALLBACK(b5_part_position_get, B5_PART_POSITION_GET, mmr_racer_part_position_get(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6]))
B5_CALLBACK(b5_pad_digital_steer_get, B5_PAD_DIGITAL_STEER_GET, mmr_pad_digital_steer_get(&k_guest, cpu->gpr[4]))
B5_CALLBACK(b5_fall_effect14_update, B5_FALL_EFFECT14_UPDATE, mmr_fall_effect14_update(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B5_CALLBACK(b5_state34_fx_update, B5_STATE34_FX_UPDATE, mmr_state34_fx_update(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B5_CALLBACK(b5_state54_exit, B5_STATE54_EXIT, mmr_state54_exit(&k_guest, cpu->gpr[5]))
B5_CALLBACK(b5_state55_exit, B5_STATE55_EXIT, mmr_state55_exit(&k_guest, cpu->gpr[5]))
B5_CALLBACK(b5_state13_53_exit, B5_STATE13_53_EXIT, mmr_state13_53_exit(&k_guest, cpu->gpr[5]))
B5_CALLBACK(b5_state33_exit, B5_STATE33_EXIT, mmr_state33_exit(&k_guest, cpu->gpr[5]))
B5_CALLBACK(b5_state48_exit, B5_STATE48_EXIT, mmr_state48_exit(&k_guest, cpu->gpr[5]))
B5_CALLBACK(b5_state45_exit, B5_STATE45_EXIT, mmr_state45_exit(&k_guest, cpu->gpr[5]))
B5_CALLBACK(b5_state37_enter, B5_STATE37_ENTER, mmr_state37_enter(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B5_CALLBACK(b5_pause_owner_claim, B5_PAUSE_OWNER_CLAIM, mmr_racer_pause_owner_claim(&k_guest, cpu->gpr[4]))
B5_CALLBACK(b5_in_attack_or_respawn, B5_IN_ATTACK_OR_RESPAWN, mmr_racer_in_attack_or_respawn_state(&k_guest, cpu->gpr[4]))
B5_CALLBACK(b5_is_racing, B5_IS_RACING, mmr_racer_is_racing(&k_guest, cpu->gpr[4]))
B5_CALLBACK(b5_still_racing, B5_STILL_RACING, mmr_racers_still_racing(&k_guest, cpu->gpr[4]))
B5_CALLBACK(b5_attack_buttons_read, B5_ATTACK_BUTTONS_READ, mmr_attack_buttons_read(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6]))

/* These two decline (the original runs, nothing written) when the floor-grid pattern table they read is not registered. */
static int b5_material_update(struct CPUState* cpu, uint32_t address)
{
    uint32_t out;
    (void)address;
    if (!mmr_racer_material_update(&k_guest, cpu->gpr[4], &out))
        return 0;
    cpu->gpr[2] = out;
    ++g_calls_b5[B5_MATERIAL_UPDATE];
    return 1;
}

static int b5_trigger_code(struct CPUState* cpu, uint32_t address)
{
    uint32_t out;
    (void)address;
    if (!mmr_racer_trigger_code(&k_guest, cpu->gpr[4], &out))
        return 0;
    cpu->gpr[2] = out;
    ++g_calls_b5[B5_TRIGGER_CODE];
    return 1;
}

static void register_batch5(void)
{
    int i;
    for (i = 0; i < B5_COUNT; ++i)
        g_calls_b5[i] = 0;
}

/* ---- batch 6: racer physics, locomotion states, laps and progress ---- */

enum {
    B6_EXTERNAL_PUSH, B6_STOP_MOTION, B6_CELL_RACING_NODE, B6_RACING_NODE_INDEX, B6_CELL_PROGRESS_STATE,
    B6_OBJECT_EXPIRE, B6_FORK_CHOICE, B6_MOTION_CLEAR, B6_SPLASH_RELEASE, B6_STATE11_EXIT, B6_STATE22_EXIT,
    B6_STATE24_EXIT, B6_STATE40_EXIT, B6_STATE42_EXIT, B6_FALL8_END, B6_FALL8_UPDATE, B6_SHADOW_TINT,
    B6_AVG_PROGRESS, B6_RANK_COMPARE, B6_RANK_COMPARE_C12, B6_COUNT
};
static uint64_t g_calls_b6[B6_COUNT];
static const char* const k_b6_names[B6_COUNT] = {
    "racer_external_push", "racer_stop_motion", "cell_racing_node", "racing_node_index", "cell_progress_state",
    "object_expire", "fork_choice_probability", "racer_motion_clear", "racer_splash_release", "state11_exit",
    "state22_exit", "state24_exit", "state40_exit", "state42_exit", "fall_effect8_end", "fall_effect8_update",
    "racer_shadow_tint_update", "race_average_progress", "racer_rank_compare", "racer_rank_compare_circuit12"};

#define B6_CALLBACK(fn, id, call)                                  \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        (void)address;                                             \
        cpu->gpr[2] = (call);                                      \
        ++g_calls_b6[id];                                          \
        return 1;                                                  \
    }
/* the two functions that never write v0 leave it as the caller had it, like the original */
#define B6_VOID_CALLBACK(fn, id, call)                             \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        (void)address;                                             \
        call;                                                      \
        ++g_calls_b6[id];                                          \
        return 1;                                                  \
    }
B6_CALLBACK(b6_external_push, B6_EXTERNAL_PUSH, mmr_racer_external_push(&k_guest, cpu->gpr[4]))
B6_CALLBACK(b6_stop_motion, B6_STOP_MOTION, mmr_racer_stop_motion(&k_guest, cpu->gpr[4]))
B6_CALLBACK(b6_cell_racing_node, B6_CELL_RACING_NODE, mmr_cell_racing_node(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B6_CALLBACK(b6_racing_node_index, B6_RACING_NODE_INDEX, mmr_racing_node_index(&k_guest, cpu->gpr[4]))
B6_CALLBACK(b6_cell_progress_state, B6_CELL_PROGRESS_STATE, mmr_cell_progress_state(&k_guest, cpu->gpr[4]))
B6_VOID_CALLBACK(b6_object_expire, B6_OBJECT_EXPIRE, mmr_object_expire(&k_guest, cpu->gpr[4]))
B6_VOID_CALLBACK(b6_motion_clear, B6_MOTION_CLEAR, mmr_racer_motion_clear(&k_guest, cpu->gpr[4]))
B6_CALLBACK(b6_splash_release, B6_SPLASH_RELEASE, mmr_racer_splash_release(&k_guest, cpu->gpr[4]))
B6_CALLBACK(b6_state11_exit, B6_STATE11_EXIT, mmr_state11_exit(&k_guest, cpu->gpr[5]))
B6_CALLBACK(b6_state22_exit, B6_STATE22_EXIT, mmr_state22_exit(&k_guest, cpu->gpr[5]))
B6_CALLBACK(b6_state24_exit, B6_STATE24_EXIT, mmr_state24_exit(&k_guest, cpu->gpr[5]))
B6_CALLBACK(b6_state40_exit, B6_STATE40_EXIT, mmr_state40_exit(&k_guest, cpu->gpr[5]))
B6_CALLBACK(b6_state42_exit, B6_STATE42_EXIT, mmr_state42_exit(&k_guest, cpu->gpr[5]))
B6_CALLBACK(b6_shadow_tint, B6_SHADOW_TINT, mmr_racer_shadow_tint_update(&k_guest, cpu->gpr[4]))
B6_CALLBACK(b6_avg_progress, B6_AVG_PROGRESS, mmr_race_average_progress(&k_guest))
B6_CALLBACK(b6_rank_compare, B6_RANK_COMPARE, mmr_racer_rank_compare(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B6_CALLBACK(b6_rank_compare_c12, B6_RANK_COMPARE_C12, mmr_racer_rank_compare_circuit12(&k_guest, cpu->gpr[4], cpu->gpr[5]))

/* These three decline (the original runs, nothing written): a first FixMul argument of 6021 (the gravity mod's
 * constant, the original then calls the real FixMul), a zero FixDiv divisor, a null racer whose v0 is undefined. */
static int b6_fork_choice(struct CPUState* cpu, uint32_t address)
{
    uint32_t out;
    (void)address;
    if (!mmr_fork_choice_probability(&k_guest, cpu->gpr[4], cpu->gpr[5], &out))
        return 0;
    cpu->gpr[2] = out;
    ++g_calls_b6[B6_FORK_CHOICE];
    return 1;
}

static int b6_fall8_end(struct CPUState* cpu, uint32_t address)
{
    uint32_t out = cpu->gpr[2];                  /* a null racer leaves v0 as it was */
    (void)address;
    if (!mmr_fall_effect8_end(&k_guest, cpu->gpr[4], &out))
        return 0;
    cpu->gpr[2] = out;
    ++g_calls_b6[B6_FALL8_END];
    return 1;
}

static int b6_fall8_update(struct CPUState* cpu, uint32_t address)
{
    uint32_t out;
    (void)address;
    if (!mmr_fall_effect8_update(&k_guest, cpu->gpr[4], cpu->gpr[5], &out))
        return 0;
    cpu->gpr[2] = out;
    ++g_calls_b6[B6_FALL8_UPDATE];
    return 1;
}

static void register_batch6(void)
{
    int i;
    for (i = 0; i < B6_COUNT; ++i)
        g_calls_b6[i] = 0;
}

/* ---- batch 7: functions of an ordinary race ---- */

enum {
    B7_CLOCK_NOW, B7_VEC_SCALE_XY, B7_VEC_LENGTH_SQ, B7_CAMERA_RELATIVE, B7_PAD_STICK_DIRECTIONS, B7_PAD_BUTTONS_GET,
    B7_PLAYER_BUTTONS_GET, B7_CIRCUIT_CURRENT, B7_STATE_COUNT, B7_STATE_ELAPSED, B7_STATE_TIME_LEFT,
    B7_STATE_FIRST_OF_STATE, B7_STATE_SLOTS_IN_SYNC, B7_STATE_SLOT_EVENT, B7_STATE_MACHINE_REQUEST,
    B7_TRANSITION_ACTIVE, B7_PAUSE_FLAG_GET, B7_RACER_CONTROL_STATE, B7_RACER_CONTROL_STATE_LOW,
    B7_RACER_PICKUP_CHECK, B7_COUNT
};
static uint64_t g_calls_b7[B7_COUNT];
static const char* const k_b7_names[B7_COUNT] = {
    "clock_now", "vec_scale_xy", "vec_length_sq", "camera_relative", "pad_stick_directions", "pad_buttons_get",
    "player_buttons_get", "circuit_current", "state_count", "state_elapsed", "state_time_left", "state_first_of_state",
    "state_slots_in_sync", "state_slot_event", "state_machine_request", "transition_active", "pause_flag_get",
    "racer_control_state", "racer_control_state_low", "racer_pickup_check"};

/* every function of the batch writes v0, so a handled call sets it; a declined call (the int ones) changes nothing */
#define B7_CALLBACK(fn, id, call)                                  \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        (void)address;                                             \
        cpu->gpr[2] = (call);                                      \
        ++g_calls_b7[id];                                          \
        return 1;                                                  \
    }
/* the functions that can decline: clock id 4 or more (the original breaks), a FixMul argument of 6021 (gravity mod) */
#define B7_DECLINING_CALLBACK(fn, id, call)                        \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        uint32_t out;                                              \
        (void)address;                                             \
        if (!(call))                                               \
            return 0;                                              \
        cpu->gpr[2] = out;                                         \
        ++g_calls_b7[id];                                          \
        return 1;                                                  \
    }
B7_DECLINING_CALLBACK(b7_clock_now, B7_CLOCK_NOW, mmr_clock_now(&k_guest, cpu->gpr[4], &out))
B7_CALLBACK(b7_vec_scale_xy, B7_VEC_SCALE_XY, mmr_vec_scale_xy(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6]))
B7_CALLBACK(b7_vec_length_sq, B7_VEC_LENGTH_SQ, mmr_vec_length_sq(&k_guest, cpu->gpr[4]))
B7_CALLBACK(b7_camera_relative, B7_CAMERA_RELATIVE, mmr_camera_relative(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B7_CALLBACK(b7_pad_stick_directions, B7_PAD_STICK_DIRECTIONS, mmr_pad_stick_directions(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B7_CALLBACK(b7_pad_buttons_get, B7_PAD_BUTTONS_GET, mmr_pad_buttons_get(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B7_CALLBACK(b7_player_buttons_get, B7_PLAYER_BUTTONS_GET, mmr_player_buttons_get(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B7_CALLBACK(b7_circuit_current, B7_CIRCUIT_CURRENT, mmr_circuit_current(&k_guest))
B7_CALLBACK(b7_state_count, B7_STATE_COUNT, mmr_state_count(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B7_DECLINING_CALLBACK(b7_state_elapsed, B7_STATE_ELAPSED, mmr_state_elapsed(&k_guest, cpu->gpr[4], &out))
B7_DECLINING_CALLBACK(b7_state_time_left, B7_STATE_TIME_LEFT, mmr_state_time_left(&k_guest, cpu->gpr[4], &out))
B7_CALLBACK(b7_state_first_of_state, B7_STATE_FIRST_OF_STATE, mmr_state_first_of_state(&k_guest, cpu->gpr[4]))
B7_CALLBACK(b7_state_slots_in_sync, B7_STATE_SLOTS_IN_SYNC, mmr_state_slots_in_sync(&k_guest, cpu->gpr[4]))
B7_CALLBACK(b7_state_slot_event, B7_STATE_SLOT_EVENT,
            mmr_state_slot_event(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]))
B7_CALLBACK(b7_state_machine_request, B7_STATE_MACHINE_REQUEST,
            mmr_state_machine_request(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]))
B7_CALLBACK(b7_transition_active, B7_TRANSITION_ACTIVE, mmr_transition_active(&k_guest))
B7_CALLBACK(b7_pause_flag_get, B7_PAUSE_FLAG_GET, mmr_pause_flag_get(&k_guest))
B7_CALLBACK(b7_racer_control_state, B7_RACER_CONTROL_STATE,
            mmr_racer_control_state(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6]))
B7_CALLBACK(b7_racer_control_state_low, B7_RACER_CONTROL_STATE_LOW,
            mmr_racer_control_state_low(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B7_DECLINING_CALLBACK(b7_racer_pickup_check, B7_RACER_PICKUP_CHECK, mmr_racer_pickup_check(&k_guest, cpu->gpr[4], &out))

static void register_batch7(void)
{
    int i;
    for (i = 0; i < B7_COUNT; ++i)
        g_calls_b7[i] = 0;
}

/* ---- batch 8: instances, nodes, racer visibility, tweens, vibration ---- */

enum {
    B8_INSTANCE_SET_ROTATION, B8_INSTANCE_SET_UP_VECTOR, B8_INSTANCE_HIDE, B8_INSTANCE_SHOW, B8_NODE_HIDE, B8_NODE_SHOW,
    B8_RACER_SET_ROTATION, B8_RACER_SHOW_ALL, B8_RACER_HIDE_ALL, B8_TWEEN_SET16, B8_COLOR_TWEEN_SET, B8_TRANSITION_RESULT,
    B8_POINT_IN_TRIANGLE_2D, B8_PAD_BUTTONS_ALL_PORTS, B8_SOUND_VOICE_SET_PARAM, B8_VIBRATION_SET, B8_VIBRATION_START,
    B8_RACER_RUMBLE_RAW, B8_RACER_RUMBLE, B8_MOTION_BLUR_SET, B8_COUNT
};
static uint64_t g_calls_b8[B8_COUNT];
static const char* const k_b8_names[B8_COUNT] = {
    "instance_set_rotation", "instance_set_up_vector", "instance_hide", "instance_show", "node_hide", "node_show",
    "racer_set_rotation", "racer_show_all", "racer_hide_all", "tween_set16", "color_tween_set", "transition_result",
    "point_in_triangle_2d", "pad_buttons_all_ports", "sound_voice_set_param", "vibration_set", "vibration_start",
    "racer_rumble_raw", "racer_rumble", "motion_blur_set"};

/* the functions that always write v0 */
#define B8_CALLBACK(fn, id, call)                                  \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        (void)address;                                             \
        cpu->gpr[2] = (call);                                      \
        ++g_calls_b8[id];                                          \
        return 1;                                                  \
    }
/* the functions whose null case leaves v0 as the caller had it (the C returns 0 there, 1 when it sets v0); none declines */
#define B8_V0_CALLBACK(fn, id, call)                               \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        uint32_t out;                                              \
        (void)address;                                             \
        if (call)                                                  \
            cpu->gpr[2] = out;                                     \
        ++g_calls_b8[id];                                          \
        return 1;                                                  \
    }
B8_CALLBACK(b8_instance_set_rotation, B8_INSTANCE_SET_ROTATION,
            mmr_instance_set_rotation(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]))
B8_CALLBACK(b8_instance_set_up_vector, B8_INSTANCE_SET_UP_VECTOR,
            mmr_instance_set_up_vector(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]))
B8_CALLBACK(b8_instance_hide, B8_INSTANCE_HIDE, mmr_instance_hide(&k_guest, cpu->gpr[4]))
B8_CALLBACK(b8_instance_show, B8_INSTANCE_SHOW, mmr_instance_show(&k_guest, cpu->gpr[4]))
B8_V0_CALLBACK(b8_node_hide, B8_NODE_HIDE, mmr_node_hide(&k_guest, cpu->gpr[4], &out))
B8_V0_CALLBACK(b8_node_show, B8_NODE_SHOW, mmr_node_show(&k_guest, cpu->gpr[4], &out))
B8_CALLBACK(b8_racer_set_rotation, B8_RACER_SET_ROTATION,
            mmr_racer_set_rotation(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]))
B8_V0_CALLBACK(b8_racer_show_all, B8_RACER_SHOW_ALL, mmr_racer_show_all(&k_guest, cpu->gpr[4], &out))
B8_V0_CALLBACK(b8_racer_hide_all, B8_RACER_HIDE_ALL, mmr_racer_hide_all(&k_guest, cpu->gpr[4], &out))
B8_CALLBACK(b8_tween_set16, B8_TWEEN_SET16, mmr_tween_set16(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B8_CALLBACK(b8_color_tween_set, B8_COLOR_TWEEN_SET, mmr_color_tween_set(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B8_CALLBACK(b8_transition_result, B8_TRANSITION_RESULT, mmr_transition_result(&k_guest))
B8_CALLBACK(b8_point_in_triangle_2d, B8_POINT_IN_TRIANGLE_2D, mmr_point_in_triangle_2d(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B8_CALLBACK(b8_pad_buttons_all_ports, B8_PAD_BUTTONS_ALL_PORTS, mmr_pad_buttons_all_ports(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B8_CALLBACK(b8_sound_voice_set_param, B8_SOUND_VOICE_SET_PARAM,
            mmr_sound_voice_set_param(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6]))
B8_CALLBACK(b8_vibration_set, B8_VIBRATION_SET, mmr_vibration_set(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B8_CALLBACK(b8_vibration_start, B8_VIBRATION_START, mmr_vibration_start(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6]))
B8_CALLBACK(b8_racer_rumble_raw, B8_RACER_RUMBLE_RAW, mmr_racer_rumble_raw(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6]))
B8_V0_CALLBACK(b8_racer_rumble, B8_RACER_RUMBLE, mmr_racer_rumble(&k_guest, cpu->gpr[4], cpu->gpr[5], &out))
B8_CALLBACK(b8_motion_blur_set, B8_MOTION_BLUR_SET, mmr_motion_blur_set(&k_guest, cpu->gpr[4]))

static void register_batch8(void)
{
    int i;
    for (i = 0; i < B8_COUNT; ++i)
        g_calls_b8[i] = 0;
}

/* ---- batch 9: animation, state machine init, pad / math / camera / text helpers, motion blur, ghost arming ---- */

enum {
    B9_ANIM_PLAY, B9_STATE_MACHINE_INIT, B9_PLAYER_BUTTONS_MAPPED, B9_FIX_TAN, B9_ARC_SIN, B9_FIX_RECIPROCAL,
    B9_CAMERA_SET_TARGET_POS, B9_CAMERA_PRESET_GET, B9_CAMERA_TARGET_GET, B9_CAMERA_SCREEN_OFFSET_GET,
    B9_VIBRATION_POWER_BUDGET, B9_TEXT_GET, B9_MENU_ITEM_SETUP, B9_RACER_EMPTY_HOOK_A, B9_RACER_EMPTY_HOOK_B,
    B9_MOTION_BLUR_DRAW, B9_GHOST_ARM, B9_COUNT
};
static uint64_t g_calls_b9[B9_COUNT];
static const char* const k_b9_names[B9_COUNT] = {
    "anim_play", "state_machine_init", "player_buttons_mapped", "fix_tan", "arc_sin", "fix_reciprocal",
    "camera_set_target_pos", "camera_preset_get", "camera_target_get", "camera_screen_offset_get",
    "vibration_power_budget", "text_get", "menu_item_setup", "racer_empty_hook_a", "racer_empty_hook_b",
    "motion_blur_draw", "ghost_arm"};

/* the functions that always write v0 */
#define B9_CALLBACK(fn, id, call)                                  \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        (void)address;                                             \
        cpu->gpr[2] = (call);                                      \
        ++g_calls_b9[id];                                          \
        return 1;                                                  \
    }
/* the functions that can decline (a clock id of 4 or more, a divide by zero, an `addi` / `sub` overflow): a declined call
 * writes nothing and lets the original run */
#define B9_DECLINING_CALLBACK(fn, id, call)                        \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        uint32_t out;                                              \
        (void)address;                                             \
        if (!(call))                                               \
            return 0;                                              \
        cpu->gpr[2] = out;                                         \
        ++g_calls_b9[id];                                          \
        return 1;                                                  \
    }
/* the functions that may leave v0 as the caller had it (the C returns 0 there, 1 when it sets v0); none declines */
#define B9_V0_CALLBACK(fn, id, call)                               \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        uint32_t out = 0u;                                         \
        (void)address;                                             \
        if (call)                                                  \
            cpu->gpr[2] = out;                                     \
        ++g_calls_b9[id];                                          \
        return 1;                                                  \
    }
B9_CALLBACK(b9_anim_play, B9_ANIM_PLAY, mmr_anim_play(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]))
B9_DECLINING_CALLBACK(b9_state_machine_init, B9_STATE_MACHINE_INIT,
                      mmr_state_machine_init(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], &out))
B9_CALLBACK(b9_player_buttons_mapped, B9_PLAYER_BUTTONS_MAPPED, mmr_player_buttons_mapped(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B9_DECLINING_CALLBACK(b9_fix_tan, B9_FIX_TAN, mmr_fix_tan(&k_guest, cpu->gpr[4], &out))
B9_DECLINING_CALLBACK(b9_arc_sin, B9_ARC_SIN, mmr_arc_sin(&k_guest, cpu->gpr[4], &out))
B9_DECLINING_CALLBACK(b9_fix_reciprocal, B9_FIX_RECIPROCAL, mmr_fix_reciprocal(cpu->gpr[4], &out))
B9_CALLBACK(b9_camera_set_target_pos, B9_CAMERA_SET_TARGET_POS,
            mmr_camera_preset_set_target_pos(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6]))
B9_CALLBACK(b9_camera_preset_get, B9_CAMERA_PRESET_GET, mmr_camera_preset_get(&k_guest))
B9_CALLBACK(b9_camera_target_get, B9_CAMERA_TARGET_GET, mmr_camera_preset_target_get(&k_guest, cpu->gpr[4]))
B9_CALLBACK(b9_camera_screen_offset_get, B9_CAMERA_SCREEN_OFFSET_GET, mmr_camera_preset_screen_offset_get(&k_guest, cpu->gpr[4]))
B9_CALLBACK(b9_vibration_power_budget, B9_VIBRATION_POWER_BUDGET, mmr_vibration_power_budget(&k_guest, cpu->gpr[4]))
B9_CALLBACK(b9_text_get, B9_TEXT_GET, mmr_text_get(&k_guest, cpu->gpr[4]))
B9_CALLBACK(b9_menu_item_setup, B9_MENU_ITEM_SETUP,
            mmr_menu_item_setup(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]))
B9_V0_CALLBACK(b9_racer_empty_hook_a, B9_RACER_EMPTY_HOOK_A, mmr_racer_empty_hook(&k_guest, &out))
B9_V0_CALLBACK(b9_racer_empty_hook_b, B9_RACER_EMPTY_HOOK_B, mmr_racer_empty_hook(&k_guest, &out))
B9_CALLBACK(b9_motion_blur_draw, B9_MOTION_BLUR_DRAW, mmr_motion_blur_draw(&k_guest))
B9_V0_CALLBACK(b9_ghost_arm, B9_GHOST_ARM, mmr_ghost_arm(&k_guest, cpu->gpr[4], cpu->gpr[5], &out))

static void register_batch9(void)
{
    int i;
    for (i = 0; i < B9_COUNT; ++i)
        g_calls_b9[i] = 0;
}

/* ---- batch 10: square root, vector lengths, atan2, racer distances, shape pushes, heading / grip / AI steering ---- */

enum {
    B10_SQRT, B10_VEC_LENGTH, B10_VEC_LENGTH_XY, B10_ATAN2, B10_NODE_TRACK_DISTANCE, B10_RACER_DISTANCES_UPDATE,
    B10_RACER_DISTANCES_ALL, B10_MODEL_CAMERA_DISTANCE, B10_FLOOR_DIRECTION, B10_SHAPE_PUSH_OUT, B10_SHAPE_PUSH_ADD,
    B10_ZONE_PUSH_APPLY, B10_RACER_OBJECT_PUSHES, B10_RACER_HEADING_VECTOR, B10_RACER_SURFACE_GRIP, B10_AI_STEER_TO_TARGET,
    B10_COUNT
};
static uint64_t g_calls_b10[B10_COUNT];
static const char* const k_b10_names[B10_COUNT] = {
    "sqrt", "vec_length", "vec_length_xy", "atan2", "node_track_distance", "racer_distances_update", "racer_distances_all",
    "model_camera_distance", "floor_direction", "shape_push_out", "shape_push_add", "zone_push_apply", "racer_object_pushes",
    "racer_heading_vector", "racer_surface_grip", "ai_steer_to_target"};

/* the functions that always write v0 (and may set the GTE registers through the hook) */
#define B10_CALLBACK(fn, id, call)                                 \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        (void)address;                                             \
        g_b10_cpu = cpu;                                           \
        cpu->gpr[2] = (call);                                      \
        ++g_calls_b10[id];                                         \
        return 1;                                                  \
    }
/* the functions that can decline (a break, a divide by zero, a FixMul first argument of 6021, a case the C does not have): a
 * declined call writes nothing, GTE registers included, and lets the original run */
#define B10_DECLINING_CALLBACK(fn, id, call)                       \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        uint32_t out = 0u;                                         \
        (void)address;                                             \
        g_b10_cpu = cpu;                                           \
        if (!(call))                                               \
            return 0;                                              \
        cpu->gpr[2] = out;                                         \
        ++g_calls_b10[id];                                         \
        return 1;                                                  \
    }
B10_CALLBACK(b10_sqrt, B10_SQRT, mmr_sqrt(&k_guest, cpu->gpr[4]))
B10_CALLBACK(b10_vec_length, B10_VEC_LENGTH, mmr_vec_length(&k_guest, cpu->gpr[4]))
B10_CALLBACK(b10_vec_length_xy, B10_VEC_LENGTH_XY, mmr_vec_length_xy(&k_guest, cpu->gpr[4]))
B10_DECLINING_CALLBACK(b10_atan2, B10_ATAN2, mmr_atan2(&k_guest, cpu->gpr[4], cpu->gpr[5], &out))
B10_CALLBACK(b10_node_track_distance, B10_NODE_TRACK_DISTANCE, mmr_node_track_distance(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B10_CALLBACK(b10_racer_distances_update, B10_RACER_DISTANCES_UPDATE, mmr_racer_distances_update(&k_guest, cpu->gpr[4]))
B10_CALLBACK(b10_racer_distances_all, B10_RACER_DISTANCES_ALL, mmr_racer_distances_all(&k_guest))
B10_CALLBACK(b10_model_camera_distance, B10_MODEL_CAMERA_DISTANCE, mmr_model_camera_distance(&k_guest, cpu->gpr[4]))
B10_DECLINING_CALLBACK(b10_floor_direction, B10_FLOOR_DIRECTION,
                       mmr_floor_direction(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], &out))
B10_DECLINING_CALLBACK(b10_shape_push_out, B10_SHAPE_PUSH_OUT,
                       mmr_shape_push_out(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], &out))
B10_DECLINING_CALLBACK(b10_shape_push_add, B10_SHAPE_PUSH_ADD,
                       mmr_shape_push_add(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], &out))
B10_DECLINING_CALLBACK(b10_zone_push_apply, B10_ZONE_PUSH_APPLY, mmr_zone_push_apply(&k_guest, cpu->gpr[4], cpu->gpr[5], &out))
B10_DECLINING_CALLBACK(b10_racer_object_pushes, B10_RACER_OBJECT_PUSHES, mmr_racer_object_pushes(&k_guest, cpu->gpr[4], &out))
B10_DECLINING_CALLBACK(b10_racer_heading_vector, B10_RACER_HEADING_VECTOR, mmr_racer_heading_vector(&k_guest, cpu->gpr[4], &out))
B10_DECLINING_CALLBACK(b10_racer_surface_grip, B10_RACER_SURFACE_GRIP, mmr_racer_surface_grip(&k_guest, cpu->gpr[4], &out))
B10_DECLINING_CALLBACK(b10_ai_steer_to_target, B10_AI_STEER_TO_TARGET, mmr_ai_steer_to_target(&k_guest, cpu->gpr[4], &out))

static void register_batch10(void)
{
    int i;
    for (i = 0; i < B10_COUNT; ++i)
        g_calls_b10[i] = 0;
}

/* ---- batch 11: MatrixApply (GTE) and what is built on it, rotation matrices, sound pan, camera blend, attack areas, tweens,
 * sprite quad. The C issues the GTE instructions through the hooks above; stack arguments (sp + 16, + 20, + 24 of the caller:
 * the words it stored before the jal) are read here and handed to the C explicitly. ---- */

enum {
    B11_MATRIX_APPLY, B11_RACER_SIDE_POINTS, B11_RACER_STICK_HEADING_BUILD, B11_MATRIX_INVERSE, B11_ROT_MATRIX_YXZ,
    B11_NODE_SET_POSE, B11_NODE_SET_POSE_BYTES, B11_SOUND_DISTANCE_PAN, B11_CAMERA_BLEND_SLOT_STEP,
    B11_ATTACK_AREA_HAS_TARGETS, B11_ATTACK_VARIANT_HAS_TARGETS, B11_TWEEN_START16, B11_COLOR_TWEEN_START,
    B11_SPRITE_QUAD_BUILD, B11_COUNT
};
static uint64_t g_calls_b11[B11_COUNT];
static const char* const k_b11_names[B11_COUNT] = {
    "matrix_apply", "racer_side_points", "racer_stick_heading_build", "matrix_inverse", "rot_matrix_yxz", "node_set_pose",
    "node_set_pose_bytes", "sound_distance_pan", "camera_blend_slot_step", "attack_area_has_targets",
    "attack_variant_has_targets", "tween_start16", "color_tween_start", "sprite_quad_build"};

/* the functions that can decline (PGXP on, a break, a divide by zero, a FixMul first argument of 6021, an add that would trap):
 * a declined call writes nothing (memory, GTE words and completion time) and lets the original run */
#define B11_DECLINING_CALLBACK(fn, id, call)                       \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        uint32_t out = 0u;                                         \
        (void)address;                                             \
        g_b10_cpu = cpu;                                           \
        if (!(call))                                               \
            return 0;                                              \
        cpu->gpr[2] = out;                                         \
        ++g_calls_b11[id];                                         \
        return 1;                                                  \
    }
/* the functions that cannot decline */
#define B11_CALLBACK(fn, id, call)                                 \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        (void)address;                                             \
        g_b10_cpu = cpu;                                           \
        cpu->gpr[2] = (call);                                      \
        ++g_calls_b11[id];                                         \
        return 1;                                                  \
    }
#define B11_STACK(cpu, n) ((cpu)->gpr[29] + 16u + 4u * (n))   /* the caller's stack argument n (0 = the fifth argument) */

B11_DECLINING_CALLBACK(b11_matrix_apply, B11_MATRIX_APPLY, mmr_matrix_apply(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], &out))
B11_DECLINING_CALLBACK(b11_racer_side_points, B11_RACER_SIDE_POINTS, mmr_racer_side_points(&k_guest, cpu->gpr[4], &out))
B11_DECLINING_CALLBACK(b11_racer_stick_heading_build, B11_RACER_STICK_HEADING_BUILD,
                       mmr_racer_stick_heading_build(&k_guest, cpu->gpr[4], &out))
B11_DECLINING_CALLBACK(b11_matrix_inverse, B11_MATRIX_INVERSE, mmr_matrix_inverse(&k_guest, cpu->gpr[4], cpu->gpr[5], &out))
B11_DECLINING_CALLBACK(b11_rot_matrix_yxz, B11_ROT_MATRIX_YXZ,
                       mmr_rot_matrix_yxz(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], &out))
B11_DECLINING_CALLBACK(b11_node_set_pose, B11_NODE_SET_POSE, mmr_node_set_pose(&k_guest, cpu->gpr[4], cpu->gpr[5], &out))
B11_DECLINING_CALLBACK(b11_node_set_pose_bytes, B11_NODE_SET_POSE_BYTES,
                       mmr_node_set_pose_bytes(&k_guest, cpu->gpr[4], cpu->gpr[5], &out))
B11_DECLINING_CALLBACK(b11_sound_distance_pan, B11_SOUND_DISTANCE_PAN,
                       mmr_sound_distance_pan(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], &out))
B11_DECLINING_CALLBACK(b11_camera_blend_slot_step, B11_CAMERA_BLEND_SLOT_STEP,
                       mmr_camera_blend_slot_step(&k_guest, cpu->gpr[4], cpu->gpr[5], &out))
B11_DECLINING_CALLBACK(b11_attack_area_has_targets, B11_ATTACK_AREA_HAS_TARGETS,
                       mmr_attack_area_has_targets(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7],
                                                   psx_mod_read_word(B11_STACK(cpu, 0u)), &out))
B11_DECLINING_CALLBACK(b11_attack_variant_has_targets, B11_ATTACK_VARIANT_HAS_TARGETS,
                       mmr_attack_variant_has_targets(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], &out))
B11_CALLBACK(b11_tween_start16, B11_TWEEN_START16,
             mmr_tween_start16(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7],
                               psx_mod_read_byte(B11_STACK(cpu, 0u)), psx_mod_read_byte(B11_STACK(cpu, 1u)),
                               psx_mod_read_byte(B11_STACK(cpu, 2u))))
B11_CALLBACK(b11_color_tween_start, B11_COLOR_TWEEN_START,
             mmr_color_tween_start(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7],
                                   psx_mod_read_byte(B11_STACK(cpu, 0u)), psx_mod_read_byte(B11_STACK(cpu, 1u)),
                                   psx_mod_read_byte(B11_STACK(cpu, 2u))))
B11_DECLINING_CALLBACK(b11_sprite_quad_build, B11_SPRITE_QUAD_BUILD,
                       mmr_sprite_quad_build(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7],
                                             psx_mod_read_word(B11_STACK(cpu, 0u)), &out))

static void register_batch11(void)
{
    int i;
    for (i = 0; i < B11_COUNT; ++i)
        g_calls_b11[i] = 0;
}

/* ---- batch 12: the GTE matrix product and setters, tweens, animation tracks, model show / hide, a path walker, effect anchors,
 * a floor cell lookup, the HUD fade. Same adapters as batch 11 (the GTE hooks act on the CPU recorded by the callback). ---- */

enum {
    B12_GTE_SET_MATRIX, B12_GTE_SET_PROJECTION, B12_MATRIX_MUL, B12_MATRIX_SCALE_BY_VEC, B12_TWEEN32_SET, B12_TWEEN32_START,
    B12_VEC16_TWEEN_START, B12_INSTANCE_SET_SCALE, B12_ANIM_SET_FPS, B12_ANIM_SET_TRACK, B12_ANIM_TRACK_NEXT,
    B12_CAMERA_PRESET_SET_SCREEN_OFFSET, B12_RACER_SET_SHADING, B12_RACER_SHOW_MODEL, B12_RACER_HIDE_MODEL, B12_PATH_ADVANCE,
    B12_EFFECT_FOLLOW_OWNER, B12_FLOOR_CELL_IN_BLOCK, B12_HUD_FADE_SET, B12_RACER_TARGETABLE_UPDATE, B12_COUNT
};
static uint64_t g_calls_b12[B12_COUNT];
static const char* const k_b12_names[B12_COUNT] = {
    "gte_set_matrix", "gte_set_projection", "matrix_mul", "matrix_scale_by_vec", "tween32_set", "tween32_start",
    "vec16_tween_start", "instance_set_scale", "anim_set_fps", "anim_set_track", "anim_track_next",
    "camera_preset_set_screen_offset", "racer_set_shading", "racer_show_model", "racer_hide_model", "path_advance",
    "effect_follow_owner", "floor_cell_in_block", "hud_fade_set", "racer_targetable_update"};

/* the functions that always write v0 and cannot decline */
#define B12_CALLBACK(fn, id, call)                                 \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        (void)address;                                             \
        g_b10_cpu = cpu;                                           \
        cpu->gpr[2] = (call);                                      \
        ++g_calls_b12[id];                                         \
        return 1;                                                  \
    }
/* the functions that write v0 and can decline (PGXP on, a break): a declined call wrote nothing (memory, GTE words, completion time) */
#define B12_DECLINING_CALLBACK(fn, id, call)                       \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        uint32_t out = 0u;                                         \
        (void)address;                                             \
        g_b10_cpu = cpu;                                           \
        if (!(call))                                               \
            return 0;                                              \
        cpu->gpr[2] = out;                                         \
        ++g_calls_b12[id];                                         \
        return 1;                                                  \
    }
/* the functions that never write v0 (it stays as the caller had it) and can decline */
#define B12_NOV0_DECLINING_CALLBACK(fn, id, call)                  \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        (void)address;                                             \
        g_b10_cpu = cpu;                                           \
        if (!(call))                                               \
            return 0;                                              \
        ++g_calls_b12[id];                                         \
        return 1;                                                  \
    }
/* the null case leaves v0 as the caller had it (the C returns 0 there, 1 when it sets v0); none declines */
#define B12_V0_CALLBACK(fn, id, call)                              \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        uint32_t out = 0u;                                         \
        (void)address;                                             \
        if (call)                                                  \
            cpu->gpr[2] = out;                                     \
        ++g_calls_b12[id];                                         \
        return 1;                                                  \
    }
#define B12_STACK(cpu, n) ((cpu)->gpr[29] + 16u + 4u * (n))   /* the caller's stack argument n (0 = the fifth argument) */

B12_NOV0_DECLINING_CALLBACK(b12_gte_set_matrix, B12_GTE_SET_MATRIX, mmr_gte_set_matrix(&k_guest, cpu->gpr[4]))
B12_NOV0_DECLINING_CALLBACK(b12_gte_set_projection, B12_GTE_SET_PROJECTION,
                            mmr_gte_set_projection(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6]))
B12_DECLINING_CALLBACK(b12_matrix_mul, B12_MATRIX_MUL, mmr_matrix_mul(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], &out))
B12_DECLINING_CALLBACK(b12_matrix_scale_by_vec, B12_MATRIX_SCALE_BY_VEC,
                       mmr_matrix_scale_by_vec(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], &out))
B12_CALLBACK(b12_tween32_set, B12_TWEEN32_SET, mmr_tween32_set(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B12_CALLBACK(b12_tween32_start, B12_TWEEN32_START,
             mmr_tween32_start(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7],
                               psx_mod_read_byte(B12_STACK(cpu, 0u)), psx_mod_read_byte(B12_STACK(cpu, 1u)),
                               psx_mod_read_byte(B12_STACK(cpu, 2u))))
B12_CALLBACK(b12_vec16_tween_start, B12_VEC16_TWEEN_START,
             mmr_vec16_tween_start(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7],
                                   psx_mod_read_byte(B12_STACK(cpu, 0u)), psx_mod_read_byte(B12_STACK(cpu, 1u)),
                                   psx_mod_read_byte(B12_STACK(cpu, 2u))))
B12_CALLBACK(b12_instance_set_scale, B12_INSTANCE_SET_SCALE,
             mmr_instance_set_scale(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]))
B12_CALLBACK(b12_anim_set_fps, B12_ANIM_SET_FPS, mmr_anim_set_fps(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B12_CALLBACK(b12_anim_set_track, B12_ANIM_SET_TRACK, mmr_anim_set_track(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6]))
B12_CALLBACK(b12_anim_track_next, B12_ANIM_TRACK_NEXT, mmr_anim_track_next(&k_guest, cpu->gpr[4]))
B12_CALLBACK(b12_camera_preset_set_screen_offset, B12_CAMERA_PRESET_SET_SCREEN_OFFSET,
             mmr_camera_preset_set_screen_offset(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6]))
B12_NOV0_DECLINING_CALLBACK(b12_racer_set_shading_call, B12_RACER_SET_SHADING,
                            mmr_racer_set_shading(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B12_V0_CALLBACK(b12_racer_show_model, B12_RACER_SHOW_MODEL, mmr_racer_show_model(&k_guest, cpu->gpr[4], &out))
B12_V0_CALLBACK(b12_racer_hide_model, B12_RACER_HIDE_MODEL, mmr_racer_hide_model(&k_guest, cpu->gpr[4], &out))
B12_CALLBACK(b12_path_advance, B12_PATH_ADVANCE,
             mmr_path_advance(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]))
B12_DECLINING_CALLBACK(b12_floor_cell_in_block, B12_FLOOR_CELL_IN_BLOCK,
                       mmr_floor_cell_in_block(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], &out))
B12_DECLINING_CALLBACK(b12_hud_fade_set, B12_HUD_FADE_SET, mmr_hud_fade_set(&k_guest, cpu->gpr[4], &out))
B12_CALLBACK(b12_racer_targetable_update, B12_RACER_TARGETABLE_UPDATE, mmr_racer_targetable_update(&k_guest, cpu->gpr[4]))

/* RacerSetShading: v0 = 0 on every path (the list walk ends on a null link); declines on a cyclic list */
static int b12_racer_set_shading(struct CPUState* cpu, uint32_t address)
{
    if (!b12_racer_set_shading_call(cpu, address))
        return 0;
    cpu->gpr[2] = 0u;
    return 1;
}

/* EffectFollowOwner: 0 declined (a part without a node), 1 v0 = the third word, 2 null owner (v0 untouched) */
static int b12_effect_follow_owner(struct CPUState* cpu, uint32_t address)
{
    uint32_t out = 0u;
    int r;
    (void)address;
    r = mmr_effect_follow_owner(&k_guest, cpu->gpr[4], cpu->gpr[5], &out);
    if (r == 0)
        return 0;
    if (r == 1)
        cpu->gpr[2] = out;
    ++g_calls_b12[B12_EFFECT_FOLLOW_OWNER];
    return 1;
}

/* ---- batch 13: the 3D sprite macros, a sprite packet, the camera matrix, the floor search, the sway, clocks, small setters / getters.
 * Same adapters as batch 12. The Sprite3D functions and CameraMatrixSet / FloorFind work on the caller's stack, so they pass the CPU's
 * sp (the call arrives with the caller's sp: the override replaces the callee). ---- */

enum {
    B13_RACE_VIEW_RACER_SET, B13_CAMERA_ZONE_SET_CURRENT, B13_CAMERA_ZONE_GET, B13_CLOCK_IS_RUNNING, B13_CLOCK_STOP, B13_TWEEN_STOP,
    B13_NODE_SET_POSITION, B13_INSTANCE_SIZE_GET, B13_PATH_STATE_INIT, B13_SCREEN_COVER_SET, B13_OSD_SPRITE_ENTRY,
    B13_SPRITE_RECT_COPY, B13_CAMERA_MATRIX_SET, B13_FLOOR_FIND, B13_SWAY_APPLY, B13_SPRITE_PACKET_BUILD, B13_SPRITE3D_BEGIN,
    B13_SPRITE3D_POINT, B13_SPRITE3D_TRIANGLE, B13_SPRITE3D_TRIANGLE_ADD, B13_SPRITE3D_END, B13_COUNT
};
static uint64_t g_calls_b13[B13_COUNT];
static const char* const k_b13_names[B13_COUNT] = {
    "race_view_racer_set", "camera_zone_set_current", "camera_zone_get", "clock_is_running", "clock_stop", "tween_stop",
    "node_set_position", "instance_size_get", "path_state_init", "screen_cover_set", "osd_sprite_entry", "sprite_rect_copy",
    "camera_matrix_set", "floor_find", "sway_apply", "sprite_packet_build", "sprite3d_begin", "sprite3d_point",
    "sprite3d_triangle", "sprite3d_triangle_add", "sprite3d_end"};

/* the functions that always write v0 and cannot decline */
#define B13_CALLBACK(fn, id, call)                                 \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        (void)address;                                             \
        g_b10_cpu = cpu;                                           \
        cpu->gpr[2] = (call);                                      \
        ++g_calls_b13[id];                                         \
        return 1;                                                  \
    }
/* the function that never writes v0 and cannot decline */
#define B13_VOID_CALLBACK(fn, id, call)                            \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        (void)address;                                             \
        g_b10_cpu = cpu;                                           \
        call;                                                      \
        ++g_calls_b13[id];                                         \
        return 1;                                                  \
    }
/* the functions that write v0 and can decline (PGXP on, a break, a trap): a declined call wrote nothing (memory, GTE words, completion time) */
#define B13_DECLINING_CALLBACK(fn, id, call)                       \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        uint32_t out = 0u;                                         \
        (void)address;                                             \
        g_b10_cpu = cpu;                                           \
        if (!(call))                                               \
            return 0;                                              \
        cpu->gpr[2] = out;                                         \
        ++g_calls_b13[id];                                         \
        return 1;                                                  \
    }
/* the functions that never write v0 (it stays as the caller had it) and can decline */
#define B13_NOV0_DECLINING_CALLBACK(fn, id, call)                  \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        (void)address;                                             \
        g_b10_cpu = cpu;                                           \
        if (!(call))                                               \
            return 0;                                              \
        ++g_calls_b13[id];                                         \
        return 1;                                                  \
    }
/* the function that writes v0 only on some paths and never declines (the call returns nonzero when v0 is written) */
#define B13_KEEP_CALLBACK(fn, id, call)                            \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        uint32_t out = 0u;                                         \
        (void)address;                                             \
        g_b10_cpu = cpu;                                           \
        if (call)                                                  \
            cpu->gpr[2] = out;                                     \
        ++g_calls_b13[id];                                         \
        return 1;                                                  \
    }

B13_CALLBACK(b13_race_view_racer_set, B13_RACE_VIEW_RACER_SET, mmr_race_view_racer_set(&k_guest, cpu->gpr[4]))
B13_CALLBACK(b13_camera_zone_set_current, B13_CAMERA_ZONE_SET_CURRENT, mmr_camera_zone_set_current(&k_guest, cpu->gpr[4]))
B13_DECLINING_CALLBACK(b13_camera_zone_get, B13_CAMERA_ZONE_GET, mmr_camera_zone_get(&k_guest, cpu->gpr[4], &out))
B13_DECLINING_CALLBACK(b13_clock_is_running, B13_CLOCK_IS_RUNNING, mmr_clock_is_running(&k_guest, cpu->gpr[4], &out))
B13_KEEP_CALLBACK(b13_clock_stop, B13_CLOCK_STOP, mmr_clock_stop(&k_guest, cpu->gpr[4], &out))
B13_VOID_CALLBACK(b13_tween_stop, B13_TWEEN_STOP, mmr_tween_stop(&k_guest, cpu->gpr[4]))
B13_CALLBACK(b13_node_set_position, B13_NODE_SET_POSITION,
             mmr_node_set_position(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]))
B13_CALLBACK(b13_instance_size_get, B13_INSTANCE_SIZE_GET, mmr_instance_size_get(&k_guest, cpu->gpr[4]))
B13_CALLBACK(b13_path_state_init, B13_PATH_STATE_INIT, mmr_path_state_init(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6]))
B13_CALLBACK(b13_screen_cover_set, B13_SCREEN_COVER_SET, mmr_screen_cover_set(&k_guest, cpu->gpr[4]))
B13_CALLBACK(b13_osd_sprite_entry, B13_OSD_SPRITE_ENTRY, mmr_osd_sprite_entry(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B13_CALLBACK(b13_sprite_rect_copy, B13_SPRITE_RECT_COPY, mmr_sprite_rect_copy(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B13_DECLINING_CALLBACK(b13_camera_matrix_set, B13_CAMERA_MATRIX_SET, mmr_camera_matrix_set(&k_guest, cpu->gpr[29], cpu->gpr[4], &out))
B13_DECLINING_CALLBACK(b13_floor_find, B13_FLOOR_FIND,
                       mmr_floor_find(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], &out))
B13_DECLINING_CALLBACK(b13_sway_apply, B13_SWAY_APPLY, mmr_sway_apply(&k_guest, cpu->gpr[4], cpu->gpr[5], &out))
B13_DECLINING_CALLBACK(b13_sprite_packet_build, B13_SPRITE_PACKET_BUILD,
                       mmr_sprite_packet_build(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7],
                                               psx_mod_read_word(B11_STACK(cpu, 0u)), &out))
B13_NOV0_DECLINING_CALLBACK(b13_sprite3d_begin, B13_SPRITE3D_BEGIN,
                            mmr_sprite3d_begin(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]))
B13_DECLINING_CALLBACK(b13_sprite3d_point, B13_SPRITE3D_POINT, mmr_sprite3d_point(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], &out))
B13_NOV0_DECLINING_CALLBACK(b13_sprite3d_triangle, B13_SPRITE3D_TRIANGLE,
                            mmr_sprite3d_triangle(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6]))
B13_DECLINING_CALLBACK(b13_sprite3d_triangle_add, B13_SPRITE3D_TRIANGLE_ADD,
                       mmr_sprite3d_triangle_add(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], &out))

/* Sprite3DEnd: 0 declined, 1 v0 = the new primitive count, 2 nothing built (v0 untouched); the packet word it stores from t9 on a
 * path that never sets it makes it need the caller's t9 */
static int b13_sprite3d_end(struct CPUState* cpu, uint32_t address)
{
    uint32_t out = 0u;
    int r;
    (void)address;
    g_b10_cpu = cpu;
    r = mmr_sprite3d_end(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[25], &out);
    if (r == 0)
        return 0;
    if (r == 1)
        cpu->gpr[2] = out;
    ++g_calls_b13[B13_SPRITE3D_END];
    return 1;
}

/* ---- batch 14: small getters and setters, the object and message lists, the sphere visibility test, node setters, a key blend, a path
 * curve, BspSegmentCross (GPL), two GAME.BIN helpers. Same adapters as batch 13; the functions that work on the caller's stack or call a
 * C function that does pass the CPU's sp (the call arrives with the caller's sp: the override replaces the callee). ---- */

enum {
    B14_CAMERA_Z_AXIS_GET, B14_GTE_SET_BACK_COLOR, B14_INT_SQRT_LZCR, B14_CLOCK_START, B14_VEC16_TWEEN_SET, B14_NODE_PART_BIND, B14_OBJECT_FIND_BY_KIND, B14_OBJECT_BLOCK_SIZE_GET, B14_MODEL_PARTS_SIZE, B14_RACER_CHARGE_LEVEL_CAP, B14_GHOST_INIT, B14_MESSAGE_POST, B14_MESSAGE_LISTEN, B14_INSTANCE_MOVE, B14_MODEL_SLOT_DESC_BUILD, B14_SPHERE_VISIBLE, B14_SPHERE_VISIBLE_WORLD, B14_NODE_SET_ROTATION, B14_NODE_SET_SCALE, B14_RACER_SCREEN_POSITION_UPDATE, B14_SPRITE_DRAW_2D, B14_MODEL_KEY_BLEND, B14_PATH_EVAL, B14_BSP_SEGMENT_CROSS, B14_COUNT
};
static uint64_t g_calls_b14[B14_COUNT];
static const char* const k_b14_names[B14_COUNT] = {
    "camera_z_axis_get",
    "gte_set_back_color",
    "int_sqrt_lzcr",
    "clock_start",
    "vec16_tween_set",
    "node_part_bind",
    "object_find_by_kind",
    "object_block_size_get",
    "model_parts_size",
    "racer_charge_level_cap",
    "ghost_init",
    "message_post",
    "message_listen",
    "instance_move",
    "model_slot_desc_build",
    "sphere_visible",
    "sphere_visible_world",
    "node_set_rotation",
    "node_set_scale",
    "racer_screen_position_update",
    "sprite_draw_2d",
    "model_key_blend",
    "path_eval",
    "bsp_segment_cross"};

/* the functions that always write v0 and cannot decline */
#define B14_CALLBACK(fn, id, call)                                 \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        (void)address;                                             \
        g_b10_cpu = cpu;                                           \
        cpu->gpr[2] = (call);                                      \
        ++g_calls_b14[id];                                         \
        return 1;                                                  \
    }
/* the functions that write v0 and can decline (PGXP on, a trap, a break, a loop that does not end): a declined call changed nothing
 * (memory, GTE words, completion time) */
#define B14_DECLINING_CALLBACK(fn, id, call)                       \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        uint32_t out = 0u;                                         \
        (void)address;                                             \
        g_b10_cpu = cpu;                                           \
        if (!(call))                                               \
            return 0;                                              \
        cpu->gpr[2] = out;                                         \
        ++g_calls_b14[id];                                         \
        return 1;                                                  \
    }
/* the function that never writes v0 (it stays as the caller had it) and can decline */
#define B14_NOV0_DECLINING_CALLBACK(fn, id, call)                  \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        (void)address;                                             \
        g_b10_cpu = cpu;                                           \
        if (!(call))                                               \
            return 0;                                              \
        ++g_calls_b14[id];                                         \
        return 1;                                                  \
    }

B14_CALLBACK(b14_camera_z_axis_get, B14_CAMERA_Z_AXIS_GET,
    mmr_camera_z_axis_get(&k_guest, cpu->gpr[4]))
B14_NOV0_DECLINING_CALLBACK(b14_gte_set_back_color, B14_GTE_SET_BACK_COLOR,
    mmr_gte_set_back_color(&k_guest, cpu->gpr[4]))
B14_CALLBACK(b14_int_sqrt_lzcr, B14_INT_SQRT_LZCR,
    mmr_sqrt(&k_guest, cpu->gpr[4]))
B14_CALLBACK(b14_clock_start, B14_CLOCK_START,
    mmr_clock_start(&k_guest, cpu->gpr[4]))
B14_CALLBACK(b14_vec16_tween_set, B14_VEC16_TWEEN_SET,
    mmr_vec16_tween_set(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B14_DECLINING_CALLBACK(b14_node_part_bind, B14_NODE_PART_BIND,
    mmr_node_part_bind(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], &out))
B14_DECLINING_CALLBACK(b14_object_find_by_kind, B14_OBJECT_FIND_BY_KIND,
    mmr_object_find_by_kind(&k_guest, cpu->gpr[4], cpu->gpr[5], &out))
B14_CALLBACK(b14_object_block_size_get, B14_OBJECT_BLOCK_SIZE_GET,
    mmr_object_block_size_get(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B14_CALLBACK(b14_model_parts_size, B14_MODEL_PARTS_SIZE,
    mmr_model_parts_size(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B14_DECLINING_CALLBACK(b14_racer_charge_level_cap, B14_RACER_CHARGE_LEVEL_CAP,
    mmr_racer_charge_level_cap(&k_guest, cpu->gpr[4], cpu->gpr[5], &out))
B14_CALLBACK(b14_ghost_init, B14_GHOST_INIT,
    mmr_ghost_init(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6]))
B14_DECLINING_CALLBACK(b14_message_post, B14_MESSAGE_POST,
    mmr_message_post(&k_guest, cpu->gpr[4], &out))
B14_CALLBACK(b14_message_listen, B14_MESSAGE_LISTEN,
    mmr_message_listen(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6]))
B14_CALLBACK(b14_instance_move, B14_INSTANCE_MOVE,
    mmr_instance_move(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]))
B14_CALLBACK(b14_model_slot_desc_build, B14_MODEL_SLOT_DESC_BUILD,
    mmr_model_slot_desc_build(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B14_DECLINING_CALLBACK(b14_sphere_visible, B14_SPHERE_VISIBLE,
    mmr_sphere_visible(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], &out))
B14_DECLINING_CALLBACK(b14_sphere_visible_world, B14_SPHERE_VISIBLE_WORLD,
    mmr_sphere_visible_world(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], &out))
B14_DECLINING_CALLBACK(b14_node_set_rotation, B14_NODE_SET_ROTATION,
    mmr_node_set_rotation(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], &out))
B14_DECLINING_CALLBACK(b14_node_set_scale, B14_NODE_SET_SCALE,
    mmr_node_set_scale(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], &out))
B14_DECLINING_CALLBACK(b14_racer_screen_position_update, B14_RACER_SCREEN_POSITION_UPDATE,
    mmr_racer_screen_position_update(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], &out))
B14_DECLINING_CALLBACK(b14_sprite_draw_2d, B14_SPRITE_DRAW_2D,
    mmr_sprite_draw_2d(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], &out))
B14_DECLINING_CALLBACK(b14_model_key_blend, B14_MODEL_KEY_BLEND,
    mmr_model_key_blend(&k_guest, cpu->gpr[4], cpu->gpr[5], &out))
B14_DECLINING_CALLBACK(b14_path_eval, B14_PATH_EVAL,
    mmr_path_eval(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], &out))
B14_DECLINING_CALLBACK(b14_bsp_segment_cross, B14_BSP_SEGMENT_CROSS,
    mmr_bsp_segment_cross(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], &out))

/* ---- batch 15: object flags, small setters and getters, the pad maps, the progress flags, a path yaw, the HUD panels on the 2D sprite
 * and the 3D sprite. Same adapters as batch 14; the functions that work on the caller's stack or call a C function that does (the HUD
 * panels, SpriteDraw3D, PathYawGet) take the CPU's sp, and HudScoreIcons its three stack arguments through B11_STACK. ---- */

enum {
    B15_OBJECT_END, B15_OBJECT_START, B15_CLUT_RECT_GET, B15_COLOUR_SCALE7, B15_PRIM_TEMPLATE_COPY, B15_UI_COLOUR_GET, B15_PAD_MAPS_RESET, B15_PAD_MAP_ADD, B15_PAD_MULTITAP_PRESENT, B15_PAD_MULTITAP_FLAG_SET, B15_PAD_PORT_SLOT_BYTE, B15_BACKGROUND_SET, B15_PROGRESS_GET, B15_PROGRESS_ANY_CHARACTER, B15_MARKER_FOR_DISTANCE, B15_OBJECT_TYPE_OF_MODULE, B15_CHAR_ENTRY28_PTR, B15_CHAR_ENTRY_TABLE_AT, B15_MESSAGE_CHANNELS_INIT, B15_HIT_AREA_END, B15_AI_HOP_JUMP_SPEED, B15_MODEL_KEY_BLEND_AT, B15_PATH_YAW_GET, B15_ELIMINATION_COUNTER_RESET, B15_HUD_SPRITE_SHADOW, B15_HUD_RACER_PANEL, B15_HUD_SCORE_ICONS, B15_SPRITE_DRAW3D, B15_PROJECTION_SETUP, B15_COUNT
};
static uint64_t g_calls_b15[B15_COUNT];
static const char* const k_b15_names[B15_COUNT] = {
    "object_end",
    "object_start",
    "clut_rect_get",
    "colour_scale7",
    "prim_template_copy",
    "ui_colour_get",
    "pad_maps_reset",
    "pad_map_add",
    "pad_multitap_present",
    "pad_multitap_flag_set",
    "pad_port_slot_byte",
    "background_set",
    "progress_get",
    "progress_any_character",
    "marker_for_distance",
    "object_type_of_module",
    "char_entry28_ptr",
    "char_entry_table_at",
    "message_channels_init",
    "hit_area_end",
    "ai_hop_jump_speed",
    "model_key_blend_at",
    "path_yaw_get",
    "elimination_counter_reset",
    "hud_sprite_shadow",
    "hud_racer_panel",
    "hud_score_icons",
    "sprite_draw3d",
    "projection_setup"};

/* the functions that always write v0 and cannot decline */
#define B15_CALLBACK(fn, id, call)                                 \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        (void)address;                                             \
        g_b10_cpu = cpu;                                           \
        cpu->gpr[2] = (call);                                      \
        ++g_calls_b15[id];                                         \
        return 1;                                                  \
    }
/* the functions that write v0 and can decline (PGXP on, a trap, a break, a loop that does not end): a declined call changed nothing
 * (memory, GTE words, completion time) */
#define B15_DECLINING_CALLBACK(fn, id, call)                       \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        uint32_t out = 0u;                                         \
        (void)address;                                             \
        g_b10_cpu = cpu;                                           \
        if (!(call))                                               \
            return 0;                                              \
        cpu->gpr[2] = out;                                         \
        ++g_calls_b15[id];                                         \
        return 1;                                                  \
    }

B15_CALLBACK(b15_object_end, B15_OBJECT_END,
    mmr_object_end(&k_guest, cpu->gpr[4]))
/* ObjectStart leaves v0 alone for a null object and cannot decline */
static int b15_object_start(struct CPUState* cpu, uint32_t address)
{
    uint32_t out = 0u;
    (void)address;
    g_b10_cpu = cpu;
    if (mmr_object_start(&k_guest, cpu->gpr[4], &out))
        cpu->gpr[2] = out;
    ++g_calls_b15[B15_OBJECT_START];
    return 1;
}
B15_DECLINING_CALLBACK(b15_clut_rect_get, B15_CLUT_RECT_GET,
    mmr_clut_rect_get(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], &out))
B15_CALLBACK(b15_colour_scale7, B15_COLOUR_SCALE7,
    mmr_colour_scale7(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6]))
B15_DECLINING_CALLBACK(b15_prim_template_copy, B15_PRIM_TEMPLATE_COPY,
    mmr_prim_template_copy(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], &out))
B15_DECLINING_CALLBACK(b15_ui_colour_get, B15_UI_COLOUR_GET,
    mmr_ui_colour_get(&k_guest, cpu->gpr[4], &out))
B15_CALLBACK(b15_pad_maps_reset, B15_PAD_MAPS_RESET,
    mmr_pad_maps_reset(&k_guest, cpu->gpr[4]))
B15_CALLBACK(b15_pad_map_add, B15_PAD_MAP_ADD,
    mmr_pad_map_add(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B15_CALLBACK(b15_pad_multitap_present, B15_PAD_MULTITAP_PRESENT,
    mmr_pad_multitap_present(&k_guest, cpu->gpr[4]))
B15_CALLBACK(b15_pad_multitap_flag_set, B15_PAD_MULTITAP_FLAG_SET,
    mmr_pad_multitap_flag_set(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B15_CALLBACK(b15_pad_port_slot_byte, B15_PAD_PORT_SLOT_BYTE,
    mmr_pad_port_slot_byte(&k_guest, cpu->gpr[4]))
B15_CALLBACK(b15_background_set, B15_BACKGROUND_SET,
    mmr_background_set(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]))
B15_CALLBACK(b15_progress_get, B15_PROGRESS_GET,
    mmr_progress_get(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]))
B15_CALLBACK(b15_progress_any_character, B15_PROGRESS_ANY_CHARACTER,
    mmr_progress_any_character(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6]))
B15_CALLBACK(b15_marker_for_distance, B15_MARKER_FOR_DISTANCE,
    mmr_marker_for_distance(&k_guest, cpu->gpr[4]))
B15_DECLINING_CALLBACK(b15_object_type_of_module, B15_OBJECT_TYPE_OF_MODULE,
    mmr_object_type_of_module(&k_guest, cpu->gpr[4], cpu->gpr[5], &out))
B15_CALLBACK(b15_char_entry28_ptr, B15_CHAR_ENTRY28_PTR,
    mmr_char_entry28_ptr(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B15_CALLBACK(b15_char_entry_table_at, B15_CHAR_ENTRY_TABLE_AT,
    mmr_char_entry_table_at(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B15_DECLINING_CALLBACK(b15_message_channels_init, B15_MESSAGE_CHANNELS_INIT,
    mmr_message_channels_init(&k_guest, &out))
B15_CALLBACK(b15_hit_area_end, B15_HIT_AREA_END,
    mmr_hit_area_end(&k_guest, cpu->gpr[4]))
B15_CALLBACK(b15_ai_hop_jump_speed, B15_AI_HOP_JUMP_SPEED,
    mmr_ai_hop_jump_speed())
B15_DECLINING_CALLBACK(b15_model_key_blend_at, B15_MODEL_KEY_BLEND_AT,
    mmr_model_key_blend_at(&k_guest, cpu->gpr[4], cpu->gpr[5], &out))
B15_DECLINING_CALLBACK(b15_path_yaw_get, B15_PATH_YAW_GET,
    mmr_path_yaw_get(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], &out))
B15_CALLBACK(b15_elimination_counter_reset, B15_ELIMINATION_COUNTER_RESET,
    mmr_elimination_counter_reset(&k_guest))
B15_DECLINING_CALLBACK(b15_hud_sprite_shadow, B15_HUD_SPRITE_SHADOW,
    mmr_hud_sprite_shadow(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], &out))
B15_DECLINING_CALLBACK(b15_hud_racer_panel, B15_HUD_RACER_PANEL,
    mmr_hud_racer_panel(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], &out))
B15_DECLINING_CALLBACK(b15_hud_score_icons, B15_HUD_SCORE_ICONS,
    mmr_hud_score_icons(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], psx_mod_read_word(B11_STACK(cpu, 0u)),
                        psx_mod_read_word(B11_STACK(cpu, 1u)), psx_mod_read_word(B11_STACK(cpu, 2u)), &out))
B15_DECLINING_CALLBACK(b15_projection_setup, B15_PROJECTION_SETUP,
    mmr_projection_setup(&k_guest, cpu->gpr[4], cpu->gpr[5], &out))
/* SpriteDraw3D: 0 = declined, 1 = v0 set, 2 = v0 left as the caller had it (no room in the primitive area) */
static int b15_sprite_draw3d(struct CPUState* cpu, uint32_t address)
{
    uint32_t out = 0u;
    int r;
    (void)address;
    g_b10_cpu = cpu;
    r = mmr_sprite_draw3d(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], &out);
    if (r == 0)
        return 0;
    if (r == 1)
        cpu->gpr[2] = out;
    ++g_calls_b15[B15_SPRITE_DRAW3D];
    return 1;
}

static void register_batch15(void)
{
    int i;
    for (i = 0; i < B15_COUNT; ++i)
        g_calls_b15[i] = 0;
}

/* ---- batch 16: functions that call other functions of the earlier batches (spin, animation hold, camera shake, path pair / dual / tag search, the GTE
 * light and colour matrix, the light matrix product, the instance matrix, the rectangle fill and frame, the VS score panels, the BSP plane offsets, the
 * model primitive lists and parts). Same adapters as batch 15; the functions that work on the caller's stack or call a C function that does take the CPU's
 * sp, and the HUD rows / background their stack arguments through B11_STACK. The three GTE setters and GteLightsDefault leave v0 alone. ---- */

enum {
    B16_INSTANCE_CLEAR_SPIN, B16_RACER_SPIN_CLEAR, B16_INSTANCE_SET_SPIN, B16_RACER_SPIN_SET, B16_BSP_PLANE_HEIGHT_AT_POINT, B16_BSP_HITS_PLANE_OFFSETS, B16_MODEL_PRIMS_PREPARE, B16_MODEL_LOAD_PARTS, B16_CAMERA_SHAKE, B16_RACE_CAMERA_SHAKE, B16_RECT_FILL, B16_RECT_FRAME_DRAW, B16_HUD_SCORE_PANEL, B16_HUD_SCORE_ROW, B16_HUD_PANEL_BACKGROUND, B16_ANIM_TRACK_IS_HOLD, B16_ANIM_RELEASE_HOLD, B16_PATH_EVAL_DUAL, B16_PATH_EVAL_PAIR, B16_PATH_SEEK_TAG, B16_PATH_SEEK_TAG_FROM_START, B16_LIGHT_MATRIX_MUL, B16_LIGHT_MATRIX_MUL_KEEP, B16_LIGHT_ROWS_SET, B16_INSTANCE_ATTACH_MATRIX, B16_INSTANCE_MATRIX_BUILD, B16_GTE_SET_LIGHT_MATRIX, B16_GTE_SET_COLOR_MATRIX, B16_GTE_LIGHTS_DEFAULT, B16_GTE_RESTORE_BACK_COLOR, B16_BACK_COLOR_SET_INDEXED, B16_COUNT
};
static uint64_t g_calls_b16[B16_COUNT];
static const char* const k_b16_names[B16_COUNT] = {
    "instance_clear_spin",
    "racer_spin_clear",
    "instance_set_spin",
    "racer_spin_set",
    "bsp_plane_height_at_point",
    "bsp_hits_plane_offsets",
    "model_prims_prepare",
    "model_load_parts",
    "camera_shake",
    "race_camera_shake",
    "rect_fill",
    "rect_frame_draw",
    "hud_score_panel",
    "hud_score_row",
    "hud_panel_background",
    "anim_track_is_hold",
    "anim_release_hold",
    "path_eval_dual",
    "path_eval_pair",
    "path_seek_tag",
    "path_seek_tag_from_start",
    "light_matrix_mul",
    "light_matrix_mul_keep",
    "light_rows_set",
    "instance_attach_matrix",
    "instance_matrix_build",
    "gte_set_light_matrix",
    "gte_set_color_matrix",
    "gte_lights_default",
    "gte_restore_back_color",
    "back_color_set_indexed"
};

/* the functions that always write v0 and cannot decline */
#define B16_CALLBACK(fn, id, call)                                 \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        (void)address;                                             \
        g_b10_cpu = cpu;                                           \
        cpu->gpr[2] = (call);                                      \
        ++g_calls_b16[id];                                         \
        return 1;                                                  \
    }
/* the functions that write v0 and can decline (PGXP on, a trap, a break, a walk limit, FixMul 6021): a declined call changed nothing (memory, GTE words,
 * completion time) */
#define B16_DECLINING_CALLBACK(fn, id, call)                       \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        uint32_t out = 0u;                                         \
        (void)address;                                             \
        g_b10_cpu = cpu;                                           \
        if (!(call))                                               \
            return 0;                                              \
        cpu->gpr[2] = out;                                         \
        ++g_calls_b16[id];                                         \
        return 1;                                                  \
    }
/* the GTE setters: v0 is not written; declined while PGXP is on */
#define B16_NOV0_CALLBACK(fn, id, call)                            \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        (void)address;                                             \
        g_b10_cpu = cpu;                                           \
        if (!(call))                                               \
            return 0;                                              \
        ++g_calls_b16[id];                                         \
        return 1;                                                  \
    }
B16_CALLBACK(b16_instance_clear_spin, B16_INSTANCE_CLEAR_SPIN,
    mmr_instance_clear_spin(&k_guest, cpu->gpr[4]))
B16_CALLBACK(b16_racer_spin_clear, B16_RACER_SPIN_CLEAR,
    mmr_racer_spin_clear(&k_guest, cpu->gpr[4]))
B16_CALLBACK(b16_instance_set_spin, B16_INSTANCE_SET_SPIN,
    mmr_instance_set_spin(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]))
B16_CALLBACK(b16_racer_spin_set, B16_RACER_SPIN_SET,
    mmr_racer_spin_set(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]))
B16_DECLINING_CALLBACK(b16_bsp_hits_plane_offsets, B16_BSP_HITS_PLANE_OFFSETS,
    mmr_bsp_hits_plane_offsets(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], &out))
B16_DECLINING_CALLBACK(b16_model_prims_prepare, B16_MODEL_PRIMS_PREPARE,
    mmr_model_prims_prepare(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], &out))
B16_DECLINING_CALLBACK(b16_model_load_parts, B16_MODEL_LOAD_PARTS,
    mmr_model_load_parts(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], &out))
B16_CALLBACK(b16_camera_shake, B16_CAMERA_SHAKE,
    mmr_camera_shake(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6]))
B16_CALLBACK(b16_race_camera_shake, B16_RACE_CAMERA_SHAKE,
    mmr_race_camera_shake(&k_guest, cpu->gpr[4]))
B16_CALLBACK(b16_rect_frame_draw, B16_RECT_FRAME_DRAW,
    mmr_rect_frame_draw(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5]))
B16_DECLINING_CALLBACK(b16_hud_score_panel, B16_HUD_SCORE_PANEL,
    mmr_hud_score_panel(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], &out))
B16_DECLINING_CALLBACK(b16_hud_score_row, B16_HUD_SCORE_ROW,
    mmr_hud_score_row(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], psx_mod_read_word(B11_STACK(cpu, 0u)),
                        psx_mod_read_word(B11_STACK(cpu, 1u)), psx_mod_read_word(B11_STACK(cpu, 2u)), &out))
B16_DECLINING_CALLBACK(b16_hud_panel_background, B16_HUD_PANEL_BACKGROUND,
    mmr_hud_panel_background(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], psx_mod_read_word(B11_STACK(cpu, 0u)),
                        psx_mod_read_word(B11_STACK(cpu, 1u)), &out))
B16_CALLBACK(b16_anim_track_is_hold, B16_ANIM_TRACK_IS_HOLD,
    mmr_anim_track_is_hold(&k_guest, cpu->gpr[4]))
B16_CALLBACK(b16_anim_release_hold, B16_ANIM_RELEASE_HOLD,
    mmr_anim_release_hold(&k_guest, cpu->gpr[4]))
B16_DECLINING_CALLBACK(b16_path_eval_dual, B16_PATH_EVAL_DUAL,
    mmr_path_eval_dual(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], &out))
B16_DECLINING_CALLBACK(b16_path_eval_pair, B16_PATH_EVAL_PAIR,
    mmr_path_eval_pair(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], &out))
B16_DECLINING_CALLBACK(b16_path_seek_tag, B16_PATH_SEEK_TAG,
    mmr_path_seek_tag(&k_guest, cpu->gpr[4], cpu->gpr[5], &out))
B16_DECLINING_CALLBACK(b16_path_seek_tag_from_start, B16_PATH_SEEK_TAG_FROM_START,
    mmr_path_seek_tag_from_start(&k_guest, cpu->gpr[4], cpu->gpr[5], &out))
B16_DECLINING_CALLBACK(b16_light_matrix_mul, B16_LIGHT_MATRIX_MUL,
    mmr_light_matrix_mul(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], &out))
B16_DECLINING_CALLBACK(b16_light_matrix_mul_keep, B16_LIGHT_MATRIX_MUL_KEEP,
    mmr_light_matrix_mul_keep(&k_guest, cpu->gpr[4], cpu->gpr[5], &out))
B16_DECLINING_CALLBACK(b16_light_rows_set, B16_LIGHT_ROWS_SET,
    mmr_light_rows_set(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], &out))
B16_DECLINING_CALLBACK(b16_instance_attach_matrix, B16_INSTANCE_ATTACH_MATRIX,
    mmr_instance_attach_matrix(&k_guest, cpu->gpr[4], cpu->gpr[5], &out))
B16_DECLINING_CALLBACK(b16_instance_matrix_build, B16_INSTANCE_MATRIX_BUILD,
    mmr_instance_matrix_build(&k_guest, cpu->gpr[29], cpu->gpr[4], &out))
B16_NOV0_CALLBACK(b16_gte_set_light_matrix, B16_GTE_SET_LIGHT_MATRIX,
    mmr_gte_set_light_matrix(&k_guest, cpu->gpr[4]))
B16_NOV0_CALLBACK(b16_gte_set_color_matrix, B16_GTE_SET_COLOR_MATRIX,
    mmr_gte_set_color_matrix(&k_guest, cpu->gpr[4]))
B16_NOV0_CALLBACK(b16_gte_lights_default, B16_GTE_LIGHTS_DEFAULT,
    mmr_gte_lights_default(&k_guest))
B16_NOV0_CALLBACK(b16_gte_restore_back_color, B16_GTE_RESTORE_BACK_COLOR,
    mmr_gte_restore_back_color(&k_guest))
B16_DECLINING_CALLBACK(b16_back_color_set_indexed, B16_BACK_COLOR_SET_INDEXED,
    mmr_back_color_set_indexed(&k_guest, cpu->gpr[4], &out))
/* BspPlaneHeightAtPoint has a private ABI: v0 = the point pointer, t1 t2 t3 = $9 $10 $11, s0..s4 = $16..$20, t8 = $24 (the caller's frame base). It leaves
 * v0, v1, t4 ($12), t5 ($13); the frame words +40 / +44 are written by the C. */
static int b16_bsp_plane_height_at_point(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u, v1 = 0u, t4 = 0u, t5 = 0u;
    (void)address;
    if (!mmr_bsp_plane_height_at_point(&k_guest, cpu->gpr[2], cpu->gpr[9], cpu->gpr[10], cpu->gpr[11], cpu->gpr[16], cpu->gpr[17], cpu->gpr[18],
                                       cpu->gpr[19], cpu->gpr[20], cpu->gpr[24], &v0, &v1, &t4, &t5))
        return 0;
    cpu->gpr[2] = v0;
    cpu->gpr[3] = v1;
    cpu->gpr[12] = t4;
    cpu->gpr[13] = t5;
    ++g_calls_b16[B16_BSP_PLANE_HEIGHT_AT_POINT];
    return 1;
}
/* RectFill leaves v0 alone for a colour mode of 0 and cannot decline */
static int b16_rect_fill(struct CPUState* cpu, uint32_t address)
{
    uint32_t out = 0u;
    (void)address;
    g_b10_cpu = cpu;
    if (mmr_rect_fill(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], &out))
        cpu->gpr[2] = out;
    ++g_calls_b16[B16_RECT_FILL];
    return 1;
}

static void register_batch16(void)
{
    int i;
    for (i = 0; i < B16_COUNT; ++i)
        g_calls_b16[i] = 0;
}


/* ---- batch 17: the polygon transform of the track renderers (PolysTransform, CircuitFlush on top), the point-win banner and the HUD panel rectangle /
 * colour it reads, the effect object release and the AI hint kill, the model data parse and the character model build, the backdrop sprite seek and its
 * two turn functions, the floor block parking and the track block loader. Same adapters as batch 16. PolysTransform / CircuitFlush decline while the
 * widescreen cull is engaged (the `ws_cull` hook of the guest: psx_ws_x_margin() > 0, the condition under which the runtime's psx_ws_sxy_read_x, called by
 * the generated code at the `[widescreen.cull] sxy_read_sites` of game.toml, is not the identity) and while PGXP is on. ---- */

/* The widescreen cull is engaged while the framework's per-side reveal is positive: the generated code then passes the SXY words read at the
 * sxy_read sites through psx_ws_sxy_read_x (a screen X in the revealed band reads as the screen edge); at 4:3 it is the identity. */
extern int psx_ws_x_margin(void);

static int b17_ws_cull(void)
{
    return psx_ws_x_margin() > 0;
}

enum {
    B17_POLYS_TRANSFORM, B17_CIRCUIT_FLUSH, B17_HUD_PANEL_COLOUR, B17_HUD_PANEL_RECT, B17_POINT_WIN_BANNER_START, B17_AI_HINT_KILL, B17_EFFECT_OBJECT_RELEASE, B17_MODEL_DATA_PARSE, B17_CHARACTER_MODEL_BUILD, B17_BACKDROP_SPRITE_SEEK, B17_BACKDROP_KIND_TURN_A, B17_BACKDROP_KIND_TURN_B, B17_BLOCK_GROUPS_PARK, B17_TRACK_LOAD_BLOCKS, B17_COUNT
};
static uint64_t g_calls_b17[B17_COUNT];
static const char* const k_b17_names[B17_COUNT] = {
    "polys_transform",
    "circuit_flush",
    "hud_panel_colour",
    "hud_panel_rect",
    "point_win_banner_start",
    "ai_hint_kill",
    "effect_object_release",
    "model_data_parse",
    "character_model_build",
    "backdrop_sprite_seek",
    "backdrop_kind_turn_a",
    "backdrop_kind_turn_b",
    "block_groups_park",
    "track_load_blocks"
};

/* the functions that always write v0 and cannot decline */
#define B17_CALLBACK(fn, id, call)                                 \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        (void)address;                                             \
        g_b10_cpu = cpu;                                           \
        cpu->gpr[2] = (call);                                      \
        ++g_calls_b17[id];                                         \
        return 1;                                                  \
    }
/* the functions that write v0 and can decline (PGXP on, the widescreen cull, a trap, a break, a walk limit, an unknown jump table target): a declined call
 * changed nothing (memory, GTE words, completion time) */
#define B17_DECLINING_CALLBACK(fn, id, call)                       \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        uint32_t out = 0u;                                         \
        (void)address;                                             \
        g_b10_cpu = cpu;                                           \
        if (!(call))                                               \
            return 0;                                              \
        cpu->gpr[2] = out;                                         \
        ++g_calls_b17[id];                                         \
        return 1;                                                  \
    }

B17_DECLINING_CALLBACK(b17_circuit_flush, B17_CIRCUIT_FLUSH,
    mmr_circuit_flush(&k_guest, cpu->gpr[29], &out))
B17_CALLBACK(b17_hud_panel_colour, B17_HUD_PANEL_COLOUR,
    mmr_hud_panel_colour(&k_guest, cpu->gpr[4]))
B17_CALLBACK(b17_hud_panel_rect, B17_HUD_PANEL_RECT,
    mmr_hud_panel_rect(&k_guest, cpu->gpr[4]))
B17_DECLINING_CALLBACK(b17_point_win_banner_start, B17_POINT_WIN_BANNER_START,
    mmr_point_win_banner_start(&k_guest, cpu->gpr[4], &out))
B17_CALLBACK(b17_ai_hint_kill, B17_AI_HINT_KILL,
    mmr_ai_hint_kill(&k_guest, cpu->gpr[4]))
B17_CALLBACK(b17_model_data_parse, B17_MODEL_DATA_PARSE,
    mmr_model_data_parse(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B17_DECLINING_CALLBACK(b17_character_model_build, B17_CHARACTER_MODEL_BUILD,
    mmr_character_model_build(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], &out))
B17_CALLBACK(b17_backdrop_sprite_seek, B17_BACKDROP_SPRITE_SEEK,
    mmr_backdrop_sprite_seek(&k_guest, cpu->gpr[4]))
B17_DECLINING_CALLBACK(b17_backdrop_kind_turn_a, B17_BACKDROP_KIND_TURN_A,
    mmr_backdrop_kind_turn_a(&k_guest, cpu->gpr[4], &out))
B17_DECLINING_CALLBACK(b17_backdrop_kind_turn_b, B17_BACKDROP_KIND_TURN_B,
    mmr_backdrop_kind_turn_b(&k_guest, cpu->gpr[4], &out))
B17_DECLINING_CALLBACK(b17_block_groups_park, B17_BLOCK_GROUPS_PARK,
    mmr_block_groups_park(&k_guest, &out))
B17_DECLINING_CALLBACK(b17_track_load_blocks, B17_TRACK_LOAD_BLOCKS,
    mmr_track_load_blocks(&k_guest, cpu->gpr[4], cpu->gpr[5], &out))
/* PolysTransform starts from the caller's v0 and leaves the original's (the lists may be empty, which leaves it as it was) */
static int b17_polys_transform(struct CPUState* cpu, uint32_t address)
{
    uint32_t out = cpu->gpr[2];
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_polys_transform(&k_guest, &out))
        return 0;
    cpu->gpr[2] = out;
    ++g_calls_b17[B17_POLYS_TRANSFORM];
    return 1;
}
/* EffectObjectRelease leaves v0 alone when it killed no hint and has no owner */
static int b17_effect_object_release(struct CPUState* cpu, uint32_t address)
{
    uint32_t out = 0u;
    (void)address;
    g_b10_cpu = cpu;
    if (mmr_effect_object_release(&k_guest, cpu->gpr[4], &out))
        cpu->gpr[2] = out;
    ++g_calls_b17[B17_EFFECT_OBJECT_RELEASE];
    return 1;
}

enum {
    B18A_MATRIX_MUL2, B18A_MATRIX_MUL3, B18A_MATRIX_SCALE_UNIFORM, B18A_FIX_SQRT, B18A_ARC_COS, B18A_VEC_DIV_XY, B18A_GTE_SET_ROTATION, B18A_GTE_SET_TRANSLATION, B18A_COUNT
};
static uint64_t g_calls_b18a[B18A_COUNT];
static const char* const k_b18a_names[B18A_COUNT] = {
    "matrix_mul2",
    "matrix_mul3",
    "matrix_scale_uniform",
    "fix_sqrt",
    "arc_cos",
    "vec_div_xy",
    "gte_set_rotation",
    "gte_set_translation"
};

/* the functions that always write v0 and cannot decline */
#define B18A_CALLBACK(fn, id, call)                                \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        (void)address;                                             \
        g_b10_cpu = cpu;                                           \
        cpu->gpr[2] = (call);                                      \
        ++g_calls_b18a[id];                                        \
        return 1;                                                  \
    }
/* the functions that write v0 and can decline (PGXP on, a trap, a divide by zero): a declined call changed nothing (memory, GTE words) */
#define B18A_DECLINING_CALLBACK(fn, id, call)                      \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        uint32_t out = 0u;                                         \
        (void)address;                                             \
        g_b10_cpu = cpu;                                           \
        if (!(call))                                               \
            return 0;                                              \
        cpu->gpr[2] = out;                                         \
        ++g_calls_b18a[id];                                        \
        return 1;                                                  \
    }
/* the functions that never write v0 (it stays as the caller had it) and can decline (PGXP on) */
#define B18A_NOV0_DECLINING_CALLBACK(fn, id, call)                 \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        (void)address;                                             \
        g_b10_cpu = cpu;                                           \
        if (!(call))                                               \
            return 0;                                              \
        ++g_calls_b18a[id];                                        \
        return 1;                                                  \
    }

B18A_DECLINING_CALLBACK(b18a_matrix_mul2, B18A_MATRIX_MUL2,
    mmr_matrix_mul2(&k_guest, cpu->gpr[4], cpu->gpr[5], &out))
B18A_DECLINING_CALLBACK(b18a_matrix_mul3, B18A_MATRIX_MUL3,
    mmr_matrix_mul3(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], &out))
B18A_DECLINING_CALLBACK(b18a_matrix_scale_uniform, B18A_MATRIX_SCALE_UNIFORM,
    mmr_matrix_scale_uniform(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], &out))
B18A_CALLBACK(b18a_fix_sqrt, B18A_FIX_SQRT,
    mmr_fix_sqrt(&k_guest, cpu->gpr[4]))
B18A_DECLINING_CALLBACK(b18a_arc_cos, B18A_ARC_COS,
    mmr_arc_cos(&k_guest, cpu->gpr[4], &out))
B18A_DECLINING_CALLBACK(b18a_vec_div_xy, B18A_VEC_DIV_XY,
    mmr_vec_div_xy(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], &out))
B18A_NOV0_DECLINING_CALLBACK(b18a_gte_set_rotation, B18A_GTE_SET_ROTATION,
    mmr_gte_set_rotation(&k_guest, cpu->gpr[6]))
B18A_NOV0_DECLINING_CALLBACK(b18a_gte_set_translation, B18A_GTE_SET_TRANSLATION,
    mmr_gte_set_translation(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6]))

enum {
    B18B_STATE10_EXIT, B18B_STATE12_EXIT, B18B_STATE14_EXIT, B18B_STATE50_EXIT, B18B_STATE51_EXIT, B18B_STATE52_EXIT, B18B_COUNT
};
static uint64_t g_calls_b18b[B18B_COUNT];
static const char* const k_b18b_names[B18B_COUNT] = {
    "state10_exit",
    "state12_exit",
    "state14_exit",
    "state50_exit",
    "state51_exit",
    "state52_exit"
};

/* the functions that always write v0 and cannot decline; the racer state table calls them with (ctx, slot) */
#define B18B_CALLBACK(fn, id, call)                                \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        (void)address;                                             \
        g_b10_cpu = cpu;                                           \
        cpu->gpr[2] = (call);                                      \
        ++g_calls_b18b[id];                                        \
        return 1;                                                  \
    }

B18B_CALLBACK(b18b_state10_exit, B18B_STATE10_EXIT,
    mmr_state10_exit(&k_guest, cpu->gpr[5]))
B18B_CALLBACK(b18b_state12_exit, B18B_STATE12_EXIT,
    mmr_state12_exit(&k_guest, cpu->gpr[5]))
B18B_CALLBACK(b18b_state14_exit, B18B_STATE14_EXIT,
    mmr_state14_exit(&k_guest, cpu->gpr[5]))
B18B_CALLBACK(b18b_state50_exit, B18B_STATE50_EXIT,
    mmr_state50_exit(&k_guest, cpu->gpr[5]))
B18B_CALLBACK(b18b_state51_exit, B18B_STATE51_EXIT,
    mmr_state51_exit(&k_guest, cpu->gpr[5]))
B18B_CALLBACK(b18b_state52_exit, B18B_STATE52_EXIT,
    mmr_state52_exit(&k_guest, cpu->gpr[5]))

enum {
    B18C_CAMERA_SET_ASPECT, B18C_CAMERA_SCREEN_CENTRE_SET, B18C_CAMERA_PRESET_MOVE_TARGET, B18C_RACE_FRAMING_BOUNDS, B18C_RACE_FRAMING_SCREEN_BOUNDS, B18C_COUNT
};
static uint64_t g_calls_b18c[B18C_COUNT];
static const char* const k_b18c_names[B18C_COUNT] = {
    "camera_set_aspect",
    "camera_screen_centre_set",
    "camera_preset_move_target",
    "race_framing_bounds",
    "race_framing_screen_bounds"
};

/* the functions that always write v0 and cannot decline */
#define B18C_CALLBACK(fn, id, call)                                \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        (void)address;                                             \
        g_b10_cpu = cpu;                                           \
        cpu->gpr[2] = (call);                                      \
        ++g_calls_b18c[id];                                        \
        return 1;                                                  \
    }
/* CameraSetAspect writes v0 and can decline (PGXP on, a FixMul 6021, a zero divisor): a declined call changed nothing (memory, GTE words) */
#define B18C_DECLINING_CALLBACK(fn, id, call)                      \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        uint32_t out = 0u;                                         \
        (void)address;                                             \
        g_b10_cpu = cpu;                                           \
        if (!(call))                                               \
            return 0;                                              \
        cpu->gpr[2] = out;                                         \
        ++g_calls_b18c[id];                                        \
        return 1;                                                  \
    }

B18C_DECLINING_CALLBACK(b18c_camera_set_aspect, B18C_CAMERA_SET_ASPECT,
    mmr_camera_set_aspect(&k_guest, cpu->gpr[4], cpu->gpr[5], &out))
B18C_CALLBACK(b18c_camera_screen_centre_set, B18C_CAMERA_SCREEN_CENTRE_SET,
    mmr_camera_screen_centre_set(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B18C_CALLBACK(b18c_camera_preset_move_target, B18C_CAMERA_PRESET_MOVE_TARGET,
    mmr_camera_preset_move_target(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6]))
B18C_CALLBACK(b18c_race_framing_bounds, B18C_RACE_FRAMING_BOUNDS,
    mmr_race_framing_bounds(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6]))
B18C_CALLBACK(b18c_race_framing_screen_bounds, B18C_RACE_FRAMING_SCREEN_BOUNDS,
    mmr_race_framing_screen_bounds(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6]))

enum {
    B19A_PADS_SCAN, B19A_PAD_STICK_DECODE, B19A_PAD_ANALOG_TO_ACTIONS, B19A_PAD_MAPS_FOR_RACE, B19A_PAD_PLAYER_OF_PORT, B19A_COUNT
};
static uint64_t g_calls_b19a[B19A_COUNT];
static const char* const k_b19a_names[B19A_COUNT] = {
    "pads_scan",
    "pad_stick_decode",
    "pad_analog_to_actions",
    "pad_maps_for_race",
    "pad_player_of_port"
};

/* the functions that always write v0 and cannot decline */
#define B19A_CALLBACK(fn, id, call)                                \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        (void)address;                                             \
        g_b10_cpu = cpu;                                           \
        cpu->gpr[2] = (call);                                      \
        ++g_calls_b19a[id];                                        \
        return 1;                                                  \
    }

B19A_CALLBACK(b19a_pads_scan, B19A_PADS_SCAN,
    mmr_pads_scan(&k_guest))
B19A_CALLBACK(b19a_pad_stick_decode, B19A_PAD_STICK_DECODE,
    mmr_pad_stick_decode(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B19A_CALLBACK(b19a_pad_analog_to_actions, B19A_PAD_ANALOG_TO_ACTIONS,
    mmr_pad_analog_to_actions(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B19A_CALLBACK(b19a_pad_maps_for_race, B19A_PAD_MAPS_FOR_RACE,
    mmr_pad_maps_for_race(&k_guest))
B19A_CALLBACK(b19a_pad_player_of_port, B19A_PAD_PLAYER_OF_PORT,
    mmr_pad_player_of_port(&k_guest, cpu->gpr[4]))

static void register_batch19a(void)
{
    int i;
    for (i = 0; i < B19A_COUNT; ++i)
        g_calls_b19a[i] = 0;
}

enum {
    B19B_PARTICLE_CLUSTER_DRAW, B19B_HIT_AREA_UPDATE, B19B_DUST_EFFECT_DRAW, B19B_RACER_RING_SPRITES_DRAW, B19B_COUNT
};
static uint64_t g_calls_b19b[B19B_COUNT];
static const char* const k_b19b_names[B19B_COUNT] = {
    "particle_cluster_draw",
    "hit_area_update",
    "dust_effect_draw",
    "racer_ring_sprites_draw"
};

/* the function that always writes v0 and cannot decline */
#define B19B_CALLBACK(fn, id, call)                                \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        (void)address;                                             \
        g_b10_cpu = cpu;                                           \
        cpu->gpr[2] = (call);                                      \
        ++g_calls_b19b[id];                                        \
        return 1;                                                  \
    }
/* the functions that write v0 and can decline (SpriteDraw3D's declines, FixMul 6021 in RotMatrixYXZ, FeatureOn's unknown jump table target): a
 * declined call changed nothing (memory, GTE words, completion time) */
#define B19B_DECLINING_CALLBACK(fn, id, call)                      \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        uint32_t out = 0u;                                         \
        (void)address;                                             \
        g_b10_cpu = cpu;                                           \
        if (!(call))                                               \
            return 0;                                              \
        cpu->gpr[2] = out;                                         \
        ++g_calls_b19b[id];                                        \
        return 1;                                                  \
    }

B19B_DECLINING_CALLBACK(b19b_particle_cluster_draw, B19B_PARTICLE_CLUSTER_DRAW,
    mmr_particle_cluster_draw(&k_guest, cpu->gpr[29], cpu->gpr[4], &out))
B19B_CALLBACK(b19b_hit_area_update, B19B_HIT_AREA_UPDATE,
    mmr_hit_area_update(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B19B_DECLINING_CALLBACK(b19b_dust_effect_draw, B19B_DUST_EFFECT_DRAW,
    mmr_dust_effect_draw(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], &out))
B19B_DECLINING_CALLBACK(b19b_racer_ring_sprites_draw, B19B_RACER_RING_SPRITES_DRAW,
    mmr_racer_ring_sprites_draw(&k_guest, cpu->gpr[29], cpu->gpr[4], &out))

static void register_batch19b(void)
{
    int i;
    for (i = 0; i < B19B_COUNT; ++i)
        g_calls_b19b[i] = 0;
}

enum {
    B19C_KIND0, B19C_KIND1, B19C_KIND2, B19C_KIND3, B19C_KIND4, B19C_KIND7, B19C_KIND9, B19C_KIND10, B19C_KIND11, B19C_KIND12, B19C_COUNT
};
static uint64_t g_calls_b19c[B19C_COUNT];
static const char* const k_b19c_names[B19C_COUNT] = {
    "emitter_kind0_preset", "emitter_kind1_preset", "emitter_kind2_preset", "emitter_kind3_preset", "emitter_kind4_preset",
    "emitter_kind7_preset", "emitter_kind9_preset", "emitter_kind10_preset", "emitter_kind11_preset", "emitter_kind12_preset"
};

/* the presets cannot decline; v0 / v1 and (all kinds but 10 and 12) a1 are the registers the original leaves */
#define B19C_CALLBACK(fn, id, kind)                                                      \
    static int fn(struct CPUState* cpu, uint32_t address)                                \
    {                                                                                    \
        uint32_t v0 = 0u, v1 = 0u, a1 = cpu->gpr[5];                                     \
        (void)address;                                                                   \
        g_b10_cpu = cpu;                                                                 \
        if (!mmr_emitter_preset(&k_guest, (kind), cpu->gpr[4], &v0, &v1, &a1))           \
            return 0;                                                                    \
        cpu->gpr[2] = v0;                                                                \
        cpu->gpr[3] = v1;                                                                \
        cpu->gpr[5] = a1;                                                                \
        ++g_calls_b19c[id];                                                              \
        return 1;                                                                        \
    }

B19C_CALLBACK(b19c_emitter_kind0_preset, B19C_KIND0, 0u)
B19C_CALLBACK(b19c_emitter_kind1_preset, B19C_KIND1, 1u)
B19C_CALLBACK(b19c_emitter_kind2_preset, B19C_KIND2, 2u)
B19C_CALLBACK(b19c_emitter_kind3_preset, B19C_KIND3, 3u)
B19C_CALLBACK(b19c_emitter_kind4_preset, B19C_KIND4, 4u)
B19C_CALLBACK(b19c_emitter_kind7_preset, B19C_KIND7, 7u)
B19C_CALLBACK(b19c_emitter_kind9_preset, B19C_KIND9, 9u)
B19C_CALLBACK(b19c_emitter_kind10_preset, B19C_KIND10, 10u)
B19C_CALLBACK(b19c_emitter_kind11_preset, B19C_KIND11, 11u)
B19C_CALLBACK(b19c_emitter_kind12_preset, B19C_KIND12, 12u)

static void register_batch19c(void)
{
    int i;
    for (i = 0; i < B19C_COUNT; ++i)
        g_calls_b19c[i] = 0;
}

enum {
    B20A_KIND8, B20A_KIND15, B20A_KIND16, B20A_KIND18, B20A_KIND19, B20A_KIND20, B20A_KIND22, B20A_KIND24, B20A_KIND26, B20A_COUNT
};
static uint64_t g_calls_b20a[B20A_COUNT];
static const char* const k_b20a_names[B20A_COUNT] = {
    "emitter_kind8_preset", "emitter_kind15_preset", "emitter_kind16_preset", "emitter_kind18_preset", "emitter_kind19_preset",
    "emitter_kind20_preset", "emitter_kind22_preset", "emitter_kind24_preset", "emitter_kind26_preset"
};

/* the presets cannot decline; v0 / v1 and the a1 / a2 the original writes are set (they are reached through a function pointer) */
#define B20A_CALLBACK(fn, id, kind)                                                      \
    static int fn(struct CPUState* cpu, uint32_t address)                                \
    {                                                                                    \
        uint32_t v0 = 0u, v1 = 0u, a1 = cpu->gpr[5], a2 = cpu->gpr[6];                   \
        int r;                                                                           \
        (void)address;                                                                   \
        g_b10_cpu = cpu;                                                                 \
        r = mmr_emitter_preset_b(&k_guest, (kind), cpu->gpr[4], &v0, &v1, &a1, &a2);     \
        if (!r)                                                                          \
            return 0;                                                                    \
        cpu->gpr[2] = v0;                                                                \
        cpu->gpr[3] = v1;                                                                \
        if (r & 2)                                                                       \
            cpu->gpr[5] = a1;                                                            \
        if (r & 4)                                                                       \
            cpu->gpr[6] = a2;                                                            \
        ++g_calls_b20a[id];                                                              \
        return 1;                                                                        \
    }

static int b20a_emitter_kind8_preset(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u, v1 = 0u, a1 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    mmr_emitter_kind8_preset(&k_guest, cpu->gpr[4], &v0, &v1, &a1);
    cpu->gpr[2] = v0;
    cpu->gpr[3] = v1;
    cpu->gpr[5] = a1;
    ++g_calls_b20a[B20A_KIND8];
    return 1;
}
B20A_CALLBACK(b20a_emitter_kind15_preset, B20A_KIND15, 15u)
B20A_CALLBACK(b20a_emitter_kind16_preset, B20A_KIND16, 16u)
B20A_CALLBACK(b20a_emitter_kind18_preset, B20A_KIND18, 18u)
B20A_CALLBACK(b20a_emitter_kind19_preset, B20A_KIND19, 19u)
B20A_CALLBACK(b20a_emitter_kind20_preset, B20A_KIND20, 20u)
B20A_CALLBACK(b20a_emitter_kind22_preset, B20A_KIND22, 22u)
B20A_CALLBACK(b20a_emitter_kind24_preset, B20A_KIND24, 24u)
B20A_CALLBACK(b20a_emitter_kind26_preset, B20A_KIND26, 26u)

static void register_batch20a(void)
{
    int i;
    for (i = 0; i < B20A_COUNT; ++i)
        g_calls_b20a[i] = 0;
}

enum { B20B_RACER_AI_SPEED_ZONE, B20B_RACING_NODE_AT, B20B_AI_LEVEL_FROM_CIRCUIT, B20B_BSP_NODE_EDGE, B20B_ANIM_INIT, B20B_COUNT };
static uint64_t g_calls_b20b[B20B_COUNT];
static const char* const k_b20b_names[B20B_COUNT] = {
    "racer_ai_speed_zone", "racing_node_at", "ai_level_from_circuit", "bsp_node_edge", "anim_init"
};

/* RacerAiSpeedZone: v0, and v1 where the original leaves it (bit 2 of the result); declines on a jump table target of the original (nothing written) */
static int b20b_racer_ai_speed_zone(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u, v1 = 0u;
    int r;
    (void)address;
    g_b10_cpu = cpu;
    r = mmr_racer_ai_speed_zone(&k_guest, cpu->gpr[4], &v0, &v1);
    if (!r)
        return 0;
    cpu->gpr[2] = v0;
    if (r & 2)
        cpu->gpr[3] = v1;
    ++g_calls_b20b[B20B_RACER_AI_SPEED_ZONE];
    return 1;
}

/* RacingNodeAt(out, point): v0 = the node (0 without a cell); declines where FloorFind does (nothing written, GTE words as they were) */
static int b20b_racing_node_at(struct CPUState* cpu, uint32_t address)
{
    uint32_t out = 0u;
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_racing_node_at(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], &out))
        return 0;
    cpu->gpr[2] = out;
    ++g_calls_b20b[B20B_RACING_NODE_AT];
    return 1;
}

/* AiLevelFromCircuit: v0, v1, a0 and a1 as the original leaves them */
static int b20b_ai_level_from_circuit(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u, v1 = 0u, a0 = 0u, a1 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    mmr_ai_level_from_circuit(&k_guest, &v0, &v1, &a0, &a1);
    cpu->gpr[2] = v0;
    cpu->gpr[3] = v1;
    cpu->gpr[4] = a0;
    cpu->gpr[5] = a1;
    ++g_calls_b20b[B20B_AI_LEVEL_FROM_CIRCUIT];
    return 1;
}

/* BspNodeEdge(a, b, base, node): no register is read after the call; declines on an `add` overflow of the original (nothing written) */
static int b20b_bsp_node_edge(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_bsp_node_edge(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]))
        return 0;
    ++g_calls_b20b[B20B_BSP_NODE_EDGE];
    return 1;
}

/* AnimInit(inst): v0, v1, and the a0 / a1 the original leaves (a0 as the C says, inst) */
static int b20b_anim_init(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u, v1 = 0u, a0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    mmr_anim_init(&k_guest, cpu->gpr[4], &v0, &v1, &a0);
    cpu->gpr[5] = cpu->gpr[4];
    cpu->gpr[4] = a0;
    cpu->gpr[2] = v0;
    cpu->gpr[3] = v1;
    ++g_calls_b20b[B20B_ANIM_INIT];
    return 1;
}

static void register_batch20b(void)
{
    int i;
    for (i = 0; i < B20B_COUNT; ++i)
        g_calls_b20b[i] = 0;
}

enum { B20C_POWERUP0_EFFECT_START, B20C_POWERUP0_EFFECT_END, B20C_SHRINK_EFFECT_START, B20C_FLATTEN_EFFECT_UPDATE, B20C_BLAST_VICTIM_TINT_START,
       B20C_EFFECT_GROW300, B20C_COUNT };
static uint64_t g_calls_b20c[B20C_COUNT];
static const char* const k_b20c_names[B20C_COUNT] = {
    "powerup0_effect_start", "powerup0_effect_end", "shrink_effect_start", "flatten_effect_update", "blast_victim_tint_start", "effect_grow300"
};

/* The effect handlers are called through the effect tables (jalr) and nothing reads a register after them: v0 is set as the original leaves it (2 = left alone). */
static int b20c_finish(struct CPUState* cpu, int r, uint32_t v0, int which)
{
    if (!r)
        return 0;
    if (r == 1)
        cpu->gpr[2] = v0;
    ++g_calls_b20c[which];
    return 1;
}

/* PowerUp0EffectStart(racer, effect) */
static int b20c_powerup0_effect_start(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    return b20c_finish(cpu, mmr_powerup0_effect_start(&k_guest, cpu->gpr[4], cpu->gpr[5], &v0), v0, B20C_POWERUP0_EFFECT_START);
}

/* PowerUp0EffectEnd(_, effect) */
static int b20c_powerup0_effect_end(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    return b20c_finish(cpu, mmr_powerup0_effect_end(&k_guest, cpu->gpr[5], &v0), v0, B20C_POWERUP0_EFFECT_END);
}

/* ShrinkEffectStart(racer, effect) */
static int b20c_shrink_effect_start(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    return b20c_finish(cpu, mmr_shrink_effect_start(&k_guest, cpu->gpr[4], cpu->gpr[5], &v0), v0, B20C_SHRINK_EFFECT_START);
}

/* FlattenEffectUpdate(racer, effect): declines while PGXP is on and the control state is 17 */
static int b20c_flatten_effect_update(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    return b20c_finish(cpu, mmr_flatten_effect_update(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], &v0), v0, B20C_FLATTEN_EFFECT_UPDATE);
}

/* BlastVictimTintStart(_, effect): declines where RacerSetShading does (a cyclic node list) */
static int b20c_blast_victim_tint_start(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    return b20c_finish(cpu, mmr_blast_victim_tint_start(&k_guest, cpu->gpr[29], cpu->gpr[5], &v0), v0, B20C_BLAST_VICTIM_TINT_START);
}

/* EffectGrow300(effect): the effect record is in a0 (the timer slot) */
static int b20c_effect_grow300(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    return b20c_finish(cpu, mmr_effect_grow300(&k_guest, cpu->gpr[4], &v0), v0, B20C_EFFECT_GROW300);
}

static void register_batch20c(void)
{
    int i;
    for (i = 0; i < B20C_COUNT; ++i)
        g_calls_b20c[i] = 0;
}

enum { B21A_OBJ_KIND4_TICK, B21A_OBJ_KIND54_TICK, B21A_OBJ_KIND62_TICK, B21A_OBJ_KIND65_TICK, B21A_OBJ_KIND61_DRAW, B21A_OBJ_KIND66_DRAW, B21A_COUNT };
static uint64_t g_calls_b21a[B21A_COUNT];
static const char* const k_b21a_names[B21A_COUNT] = {
    "obj_kind4_tick", "obj_kind54_tick", "obj_kind62_tick", "obj_kind65_tick", "obj_kind61_draw", "obj_kind66_draw"
};

/* The object handlers are called by jalr (ObjectsDraw, ObjectsCallDraw) with the object in a0, and nothing reads a register after them: v0 is set as the original leaves it. */
static int b21a_obj_kind4_tick(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_obj_kind4_tick(&k_guest, cpu->gpr[4], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b21a[B21A_OBJ_KIND4_TICK];
    return 1;
}

static int b21a_obj_kind54_tick(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    g_b10_cpu = cpu;
    cpu->gpr[2] = mmr_obj_kind54_tick(&k_guest, cpu->gpr[29], cpu->gpr[4]);
    ++g_calls_b21a[B21A_OBJ_KIND54_TICK];
    return 1;
}

static int b21a_obj_kind62_tick(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_obj_kind62_tick(&k_guest, cpu->gpr[4], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b21a[B21A_OBJ_KIND62_TICK];
    return 1;
}

static int b21a_obj_kind65_tick(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    g_b10_cpu = cpu;
    cpu->gpr[2] = mmr_obj_kind65_tick(&k_guest, cpu->gpr[4]);
    ++g_calls_b21a[B21A_OBJ_KIND65_TICK];
    return 1;
}

/* the two draws also decline: a declined call changed nothing (memory, GTE words, completion time) */
static int b21a_obj_kind61_draw(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_obj_kind61_draw(&k_guest, cpu->gpr[29], cpu->gpr[4], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b21a[B21A_OBJ_KIND61_DRAW];
    return 1;
}

static int b21a_obj_kind66_draw(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_obj_kind66_draw(&k_guest, cpu->gpr[29], cpu->gpr[4], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b21a[B21A_OBJ_KIND66_DRAW];
    return 1;
}

static void register_batch21a(void)
{
    int i;
    for (i = 0; i < B21A_COUNT; ++i)
        g_calls_b21a[i] = 0;
}

enum { B21B_ATTACK_INDICATOR_A_START, B21B_ATTACK_INDICATOR_A_UPDATE, B21B_ATTACK_INDICATOR_B_START, B21B_ATTACK_INDICATOR_B_UPDATE, B21B_STUN_AREA_START, B21B_SPLASH_EFFECT_START, B21B_COUNT };
static uint64_t g_calls_b21b[B21B_COUNT];
static const char* const k_b21b_names[B21B_COUNT] = {
    "attack_indicator_a_start", "attack_indicator_a_update", "attack_indicator_b_start", "attack_indicator_b_update", "stun_area_start", "splash_effect_start"
};

/* The effect handlers are called through the effect tables (jalr) with the racer in a0 and the effect in a1, and nothing reads a register after them: only v0 is set
 * (the original leaves the others as scratch). Only AttackIndicatorAStart can decline. */
static int b21b_finish(struct CPUState* cpu, int r, uint32_t v0, int which)
{
    if (!r)
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b21b[which];
    return 1;
}

/* AttackIndicatorAStart(_, effect), declines on a zero byte +279 (the original breaks) */
static int b21b_attack_indicator_a_start(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    return b21b_finish(cpu, mmr_attack_indicator_a_start(&k_guest, cpu->gpr[29], cpu->gpr[5], &v0), v0, B21B_ATTACK_INDICATOR_A_START);
}

/* AttackIndicatorAUpdate(racer, effect) */
static int b21b_attack_indicator_a_update(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    return b21b_finish(cpu, mmr_attack_indicator_a_update(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], &v0), v0, B21B_ATTACK_INDICATOR_A_UPDATE);
}

/* AttackIndicatorBStart(_, effect) */
static int b21b_attack_indicator_b_start(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    return b21b_finish(cpu, mmr_attack_indicator_b_start(&k_guest, cpu->gpr[29], cpu->gpr[5], &v0), v0, B21B_ATTACK_INDICATOR_B_START);
}

/* AttackIndicatorBUpdate(racer, effect) */
static int b21b_attack_indicator_b_update(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    return b21b_finish(cpu, mmr_attack_indicator_b_update(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], &v0), v0, B21B_ATTACK_INDICATOR_B_UPDATE);
}

/* StunAreaStart(_, effect) */
static int b21b_stun_area_start(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    return b21b_finish(cpu, mmr_stun_area_start(&k_guest, cpu->gpr[29], cpu->gpr[5], &v0), v0, B21B_STUN_AREA_START);
}

/* SplashEffectStart(_, effect) */
static int b21b_splash_effect_start(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    return b21b_finish(cpu, mmr_splash_effect_start(&k_guest, cpu->gpr[29], cpu->gpr[5], &v0), v0, B21B_SPLASH_EFFECT_START);
}

static void register_batch21b(void)
{
    int i;
    for (i = 0; i < B21B_COUNT; ++i)
        g_calls_b21b[i] = 0;
}

enum { B21C_FALL_EFFECT10_UPDATE, B21C_FALL_EFFECT10_DRAW, B21C_FALL_EFFECT13_UPDATE, B21C_FALL_BURN_EFFECT_START, B21C_REENTRY_AURA_EFFECT_START, B21C_REENTRY_AURA_EFFECT_UPDATE, B21C_COUNT };
static uint64_t g_calls_b21c[B21C_COUNT];
static const char* const k_b21c_names[B21C_COUNT] = {
    "fall_effect10_update", "fall_effect10_draw", "fall_effect13_update", "fall_burn_effect_start", "reentry_aura_effect_start", "reentry_aura_effect_update"
};

/* Same calling convention as the 21b handlers (jalr from the effect loops, the owner racer in a0 and the effect record in a1, nothing but v0 read after them). */
static int b21c_finish(struct CPUState* cpu, int r, uint32_t v0, int which)
{
    if (!r)
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b21c[which];
    return 1;
}

/* FallEffect10Update(racer, effect) */
static int b21c_fall_effect10_update(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    return b21c_finish(cpu, mmr_fall_effect10_update(&k_guest, cpu->gpr[4], cpu->gpr[5], &v0), v0, B21C_FALL_EFFECT10_UPDATE);
}

/* FallEffect10Draw(_, effect), declines where SpriteDraw3D does */
static int b21c_fall_effect10_draw(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    return b21c_finish(cpu, mmr_fall_effect10_draw(&k_guest, cpu->gpr[29], cpu->gpr[5], &v0), v0, B21C_FALL_EFFECT10_DRAW);
}

/* FallEffect13Update(racer, effect), declines where NodeSetScale / NodeSetRotation do */
static int b21c_fall_effect13_update(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    return b21c_finish(cpu, mmr_fall_effect13_update(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], &v0), v0, B21C_FALL_EFFECT13_UPDATE);
}

/* FallBurnEffectStart(racer, effect), declines where RacerSetShading does */
static int b21c_fall_burn_effect_start(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    return b21c_finish(cpu, mmr_fall_burn_effect_start(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], &v0), v0, B21C_FALL_BURN_EFFECT_START);
}

/* ReentryAuraEffectStart(_, effect) */
static int b21c_reentry_aura_effect_start(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    return b21c_finish(cpu, mmr_reentry_aura_effect_start(&k_guest, cpu->gpr[29], cpu->gpr[5], &v0), v0, B21C_REENTRY_AURA_EFFECT_START);
}

/* ReentryAuraEffectUpdate(racer, effect) */
static int b21c_reentry_aura_effect_update(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    return b21c_finish(cpu, mmr_reentry_aura_effect_update(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], &v0), v0, B21C_REENTRY_AURA_EFFECT_UPDATE);
}

static void register_batch21c(void)
{
    int i;
    for (i = 0; i < B21C_COUNT; ++i)
        g_calls_b21c[i] = 0;
}

enum {
    B22A_STATE15_EXIT, B22A_STATE16_EXIT, B22A_STATE17_EXIT, B22A_STATE21_EXIT, B22A_STATE25_EXIT, B22A_STATE26_EXIT, B22A_STATE27_EXIT, B22A_STATE28_EXIT, B22A_COUNT
};
static uint64_t g_calls_b22a[B22A_COUNT];
static const char* const k_b22a_names[B22A_COUNT] = {
    "state15_exit", "state16_exit", "state17_exit", "state21_exit", "state25_exit", "state26_exit", "state27_exit", "state28_exit"
};

/* the racer state exits that always write v0 and cannot decline; the racer state table calls them with (ctx, slot) */
#define B22A_CALLBACK(fn, id, call)                                \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        (void)address;                                             \
        g_b10_cpu = cpu;                                           \
        cpu->gpr[2] = (call);                                      \
        ++g_calls_b22a[id];                                        \
        return 1;                                                  \
    }

B22A_CALLBACK(b22a_state15_exit, B22A_STATE15_EXIT,
    mmr_state15_exit(&k_guest, cpu->gpr[5]))
B22A_CALLBACK(b22a_state16_exit, B22A_STATE16_EXIT,
    mmr_state16_exit(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B22A_CALLBACK(b22a_state17_exit, B22A_STATE17_EXIT,
    mmr_state17_exit(&k_guest, cpu->gpr[5]))
B22A_CALLBACK(b22a_state21_exit, B22A_STATE21_EXIT,
    mmr_state21_exit(&k_guest, cpu->gpr[5]))
B22A_CALLBACK(b22a_state25_exit, B22A_STATE25_EXIT,
    mmr_state25_exit(&k_guest, cpu->gpr[5]))
B22A_CALLBACK(b22a_state26_exit, B22A_STATE26_EXIT,
    mmr_state26_exit(&k_guest, cpu->gpr[5]))
B22A_CALLBACK(b22a_state27_exit, B22A_STATE27_EXIT,
    mmr_state27_exit(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B22A_CALLBACK(b22a_state28_exit, B22A_STATE28_EXIT,
    mmr_state28_exit(&k_guest, cpu->gpr[5]))

static void register_batch22a(void)
{
    int i;
    for (i = 0; i < B22A_COUNT; ++i)
        g_calls_b22a[i] = 0;
}

enum {
    B22B_STATE29_EXIT, B22B_STATE30_EXIT, B22B_STATE31_EXIT, B22B_STATE32_EXIT, B22B_STATE35_EXIT, B22B_STATE36_EXIT, B22B_STATE37_EXIT, B22B_STATE38_EXIT, B22B_COUNT
};
static uint64_t g_calls_b22b[B22B_COUNT];
static const char* const k_b22b_names[B22B_COUNT] = {
    "state29_exit", "state30_exit", "state31_exit", "state32_exit", "state35_exit", "state36_exit", "state37_exit", "state38_exit"
};

/* the racer state exits that always write v0 and cannot decline; the racer state table calls them with (ctx, slot) */
#define B22B_CALLBACK(fn, id, call)                                \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        (void)address;                                             \
        g_b10_cpu = cpu;                                           \
        cpu->gpr[2] = (call);                                      \
        ++g_calls_b22b[id];                                        \
        return 1;                                                  \
    }

B22B_CALLBACK(b22b_state29_exit, B22B_STATE29_EXIT,
    mmr_state29_exit(&k_guest, cpu->gpr[5]))
B22B_CALLBACK(b22b_state30_exit, B22B_STATE30_EXIT,
    mmr_state30_exit(&k_guest, cpu->gpr[5]))
B22B_CALLBACK(b22b_state31_exit, B22B_STATE31_EXIT,
    mmr_state31_exit(&k_guest, cpu->gpr[5]))
B22B_CALLBACK(b22b_state32_exit, B22B_STATE32_EXIT,
    mmr_state32_exit(&k_guest, cpu->gpr[5]))
B22B_CALLBACK(b22b_state35_exit, B22B_STATE35_EXIT,
    mmr_state35_exit(&k_guest, cpu->gpr[5]))
B22B_CALLBACK(b22b_state36_exit, B22B_STATE36_EXIT,
    mmr_state36_exit(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B22B_CALLBACK(b22b_state37_exit, B22B_STATE37_EXIT,
    mmr_state37_exit(&k_guest, cpu->gpr[5]))
B22B_CALLBACK(b22b_state38_exit, B22B_STATE38_EXIT,
    mmr_state38_exit(&k_guest, cpu->gpr[5]))

static void register_batch22b(void)
{
    int i;
    for (i = 0; i < B22B_COUNT; ++i)
        g_calls_b22b[i] = 0;
}

enum {
    B22C_PAD_BUTTONS_TO_ACTIONS, B22C_FRAME_DELTA_TICKS, B22C_VSYNC_PAD_SCAN, B22C_SET_OT_WINDOW, B22C_CIRCUIT_CELLS_ALL, B22C_COUNT
};
static uint64_t g_calls_b22c[B22C_COUNT];
static const char* const k_b22c_names[B22C_COUNT] = {
    "pad_buttons_to_actions", "frame_delta_ticks", "vsync_pad_scan", "set_ot_window", "circuit_cells_all"
};

/* PadButtonsToActions(player, map, buttons): v0 = the player's action record, left alone for map 0; declines an unaligned map (nothing written) */
static int b22c_pad_buttons_to_actions(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    int r;
    (void)address;
    g_b10_cpu = cpu;
    r = mmr_pad_buttons_to_actions(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], &v0);
    if (r == 0)
        return 0;
    if (r == 1)
        cpu->gpr[2] = v0;
    ++g_calls_b22c[B22C_PAD_BUTTONS_TO_ACTIONS];
    return 1;
}

/* the functions that always write v0 and cannot decline */
#define B22C_CALLBACK(fn, id, call)                                \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        (void)address;                                             \
        g_b10_cpu = cpu;                                           \
        cpu->gpr[2] = (call);                                      \
        ++g_calls_b22c[id];                                        \
        return 1;                                                  \
    }

B22C_CALLBACK(b22c_frame_delta_ticks, B22C_FRAME_DELTA_TICKS,
    mmr_frame_delta_ticks(&k_guest))
B22C_CALLBACK(b22c_vsync_pad_scan, B22C_VSYNC_PAD_SCAN,
    mmr_vsync_pad_scan(&k_guest))

/* SetOtWindow(start, size): v0 untouched; declines where an add of the original overflows (nothing written) */
static int b22c_set_ot_window(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_set_ot_window(&k_guest, cpu->gpr[4], cpu->gpr[5]))
        return 0;
    ++g_calls_b22c[B22C_SET_OT_WINDOW];
    return 1;
}

/* CircuitCellsAll(block): v0 as the original leaves it; declines an unaligned block or list pointer (nothing written) */
static int b22c_circuit_cells_all(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_circuit_cells_all(&k_guest, cpu->gpr[4], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b22c[B22C_CIRCUIT_CELLS_ALL];
    return 1;
}

static void register_batch22c(void)
{
    int i;
    for (i = 0; i < B22C_COUNT; ++i)
        g_calls_b22c[i] = 0;
}

enum {
    B23A_STATE23_EXIT, B23A_STATE39_EXIT, B23A_STATE41_EXIT, B23A_STATE43_EXIT, B23A_STATE44_EXIT, B23A_STATE46_EXIT, B23A_STATE47_EXIT, B23A_STATE49_EXIT, B23A_COUNT
};
static uint64_t g_calls_b23a[B23A_COUNT];
static const char* const k_b23a_names[B23A_COUNT] = {
    "state23_exit", "state39_exit", "state41_exit", "state43_exit", "state44_exit", "state46_exit", "state47_exit", "state49_exit"
};

/* the racer state exits that always write v0 and cannot decline; the racer state table calls them with (ctx, slot) */
#define B23A_CALLBACK(fn, id, call)                                \
    static int fn(struct CPUState* cpu, uint32_t address)          \
    {                                                              \
        (void)address;                                             \
        g_b10_cpu = cpu;                                           \
        cpu->gpr[2] = (call);                                      \
        ++g_calls_b23a[id];                                        \
        return 1;                                                  \
    }

B23A_CALLBACK(b23a_state23_exit, B23A_STATE23_EXIT,
    mmr_state23_exit(&k_guest, cpu->gpr[5]))
B23A_CALLBACK(b23a_state39_exit, B23A_STATE39_EXIT,
    mmr_state39_exit(&k_guest, cpu->gpr[4], cpu->gpr[5]))
B23A_CALLBACK(b23a_state41_exit, B23A_STATE41_EXIT,
    mmr_state41_exit(&k_guest, cpu->gpr[5]))
B23A_CALLBACK(b23a_state43_exit, B23A_STATE43_EXIT,
    mmr_state43_exit(&k_guest, cpu->gpr[5]))
B23A_CALLBACK(b23a_state44_exit, B23A_STATE44_EXIT,
    mmr_state44_exit(&k_guest, cpu->gpr[5]))
B23A_CALLBACK(b23a_state46_exit, B23A_STATE46_EXIT,
    mmr_state46_exit(&k_guest, cpu->gpr[5]))
B23A_CALLBACK(b23a_state47_exit, B23A_STATE47_EXIT,
    mmr_state47_exit(&k_guest, cpu->gpr[5]))
B23A_CALLBACK(b23a_state49_exit, B23A_STATE49_EXIT,
    mmr_state49_exit(&k_guest, cpu->gpr[5]))

static void register_batch23a(void)
{
    int i;
    for (i = 0; i < B23A_COUNT; ++i)
        g_calls_b23a[i] = 0;
}

/* batch 23 23b: racer and race state handlers of GAME.BIN reached through the state tables. They set only v0 (the callers, StateMachineTick and the draw pass, read nothing else). */
enum {
    B23B_STATE14_ENTER, B23B_STATE15_ENTER, B23B_STATE33_ENTER, B23B_STATE2_ENTER, B23B_STATE1_UPDATE, B23B_RACE_OBJ_TYPE2_DRAW, B23B_COUNT
};
static uint64_t g_calls_b23b[B23B_COUNT];
static const char* const k_b23b_names[B23B_COUNT] = {
    "state14_enter", "state15_enter", "state33_enter", "state2_enter", "state1_update", "race_obj_type2_draw"
};

static int b23b_state14_enter(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    g_b10_cpu = cpu;
    cpu->gpr[2] = mmr_state14_enter(&k_guest, cpu->gpr[4], cpu->gpr[5]);
    ++g_calls_b23b[B23B_STATE14_ENTER];
    return 1;
}

static int b23b_state15_enter(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    g_b10_cpu = cpu;
    cpu->gpr[2] = mmr_state15_enter(&k_guest, cpu->gpr[4], cpu->gpr[5]);
    ++g_calls_b23b[B23B_STATE15_ENTER];
    return 1;
}

/* declines where StateElapsed does (a clock id of 4 or more); nothing written then */
static int b23b_state33_enter(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_state33_enter(&k_guest, cpu->gpr[4], cpu->gpr[5], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b23b[B23B_STATE33_ENTER];
    return 1;
}

/* declines where StateElapsed does; nothing written then */
static int b23b_state2_enter(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_state2_enter(&k_guest, cpu->gpr[4], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b23b[B23B_STATE2_ENTER];
    return 1;
}

static int b23b_state1_update(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    g_b10_cpu = cpu;
    cpu->gpr[2] = mmr_state1_update(&k_guest, cpu->gpr[29], cpu->gpr[4]);
    ++g_calls_b23b[B23B_STATE1_UPDATE];
    return 1;
}

/* declines where CameraMatrixSet / SphereVisible do (PGXP on, an overflow of the original) */
static int b23b_race_obj_type2_draw(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_race_obj_type2_draw(&k_guest, cpu->gpr[29], cpu->gpr[4], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b23b[B23B_RACE_OBJ_TYPE2_DRAW];
    return 1;
}

static void register_batch23b(void)
{
    int i;
    for (i = 0; i < B23B_COUNT; ++i)
        g_calls_b23b[i] = 0;
}

/* batch 23 23c: the emitter presets of kinds 17, 21 and 25 and the kind 6 hook are reached through function pointers (EmitterStart, jalr through 0x800680B8[kind];
 * the hook table 0x80068124 by jalr at 0x80031EEC), so the registers the original leaves are written as the batches 19c / 20a do. The particle handlers are called
 * by jalr from 0x8003D09C (start) and 0x8003CDFC (update), which read nothing after them: only v0. None can decline. */
enum {
    B23C_EMITTER_KIND17_PRESET, B23C_EMITTER_KIND21_PRESET, B23C_EMITTER_KIND25_PRESET, B23C_EMITTER_KIND6_HOOK,
    B23C_PARTICLE_TYPE9_START, B23C_PARTICLE_TYPE21_START, B23C_PARTICLE_TYPE28_UPDATE, B23C_COUNT
};
static uint64_t g_calls_b23c[B23C_COUNT];
static const char* const k_b23c_names[B23C_COUNT] = {
    "emitter_kind17_preset", "emitter_kind21_preset", "emitter_kind25_preset", "emitter_kind6_hook",
    "particle_type9_start", "particle_type21_start", "particle_type28_update"
};

/* kind 17 is a row of the 19c table: v0 = 0xFFFFFF0F, v1 = the new count word, a1 = the flag bits */
static int b23c_emitter_kind17_preset(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u, v1 = 0u, a1 = cpu->gpr[5];
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_emitter_preset(&k_guest, 17u, cpu->gpr[4], &v0, &v1, &a1))
        return 0;
    cpu->gpr[2] = v0;
    cpu->gpr[3] = v1;
    cpu->gpr[5] = a1;
    ++g_calls_b23c[B23C_EMITTER_KIND17_PRESET];
    return 1;
}

static int b23c_emitter_kind21_preset(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u, v1 = 0u, a1 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    mmr_emitter_kind21_preset(&k_guest, cpu->gpr[4], &v0, &v1, &a1);
    cpu->gpr[2] = v0;
    cpu->gpr[3] = v1;
    cpu->gpr[5] = a1;
    ++g_calls_b23c[B23C_EMITTER_KIND21_PRESET];
    return 1;
}

static int b23c_emitter_kind25_preset(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u, v1 = 0u, a1 = 0u, a2 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    mmr_emitter_kind25_preset(&k_guest, cpu->gpr[4], &v0, &v1, &a1, &a2);
    cpu->gpr[2] = v0;
    cpu->gpr[3] = v1;
    cpu->gpr[5] = a1;
    cpu->gpr[6] = a2;
    ++g_calls_b23c[B23C_EMITTER_KIND25_PRESET];
    return 1;
}

static int b23c_emitter_kind6_hook(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u, v1 = 0u, a0 = 0u, a1 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    (void)mmr_emitter_kind6_hook(&k_guest, cpu->gpr[4], &v0, &v1, &a0, &a1);
    cpu->gpr[2] = v0;
    cpu->gpr[3] = v1;
    cpu->gpr[4] = a0;
    cpu->gpr[5] = a1;
    ++g_calls_b23c[B23C_EMITTER_KIND6_HOOK];
    return 1;
}

static int b23c_particle_type9_start(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    g_b10_cpu = cpu;
    cpu->gpr[2] = mmr_particle_type9_start(&k_guest, cpu->gpr[29], cpu->gpr[4]);
    ++g_calls_b23c[B23C_PARTICLE_TYPE9_START];
    return 1;
}

static int b23c_particle_type21_start(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    g_b10_cpu = cpu;
    cpu->gpr[2] = mmr_particle_type21_start(&k_guest, cpu->gpr[29], cpu->gpr[4]);
    ++g_calls_b23c[B23C_PARTICLE_TYPE21_START];
    return 1;
}

static int b23c_particle_type28_update(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    g_b10_cpu = cpu;
    cpu->gpr[2] = mmr_particle_type28_update(&k_guest, cpu->gpr[29], cpu->gpr[4]);
    ++g_calls_b23c[B23C_PARTICLE_TYPE28_UPDATE];
    return 1;
}

static void register_batch23c(void)
{
    int i;
    for (i = 0; i < B23C_COUNT; ++i)
        g_calls_b23c[i] = 0;
}

/* batch 24 24a: the Set handlers are reached by jalr through the chunk table 0x800650AC from the loader 0x8003C718 (a0 = payload, a1 = the chunk's word +4), which reads
 * only v0 after the call (a3 = v0); no jal site exists. The Clear functions are called by jal one after the other from CircuitUnload (0x80028F40..0x80028F90) with
 * the argument registers passed on unchanged: they write v0 only (the original's last lui / addiu). The registers the originals clobber besides v0 (a1 of the Set
 * handlers, v1 of FloorDirPatternsSet) are written as well. None can decline. */
enum {
    B24A_FLOOR_DIR_PATTERNS_SET, B24A_FLOOR_DIR_PATTERNS_CLEAR, B24A_CAMERA_ZONES_SET, B24A_CAMERA_ZONES_CLEAR,
    B24A_FLOOR_TRIGGER_PATTERNS_SET, B24A_FLOOR_TRIGGER_PATTERNS_CLEAR, B24A_FLOOR_MATERIAL_PATTERNS_SET,
    B24A_FLOOR_MATERIAL_PATTERNS_CLEAR, B24A_MATERIALS_SET, B24A_MATERIALS_CLEAR, B24A_COUNT
};
static uint64_t g_calls_b24a[B24A_COUNT];
static const char* const k_b24a_names[B24A_COUNT] = {
    "floor_dir_patterns_set", "floor_dir_patterns_clear", "camera_zones_set", "camera_zones_clear",
    "floor_trigger_patterns_set", "floor_trigger_patterns_clear", "floor_material_patterns_set",
    "floor_material_patterns_clear", "materials_set", "materials_clear"
};

static int b24a_floor_dir_patterns_set(struct CPUState* cpu, uint32_t address)
{
    uint32_t v1 = 0u;
    (void)address;
    cpu->gpr[2] = mmr_floor_dir_patterns_set(&k_guest, cpu->gpr[4], cpu->gpr[5], &v1);
    cpu->gpr[3] = v1;
    ++g_calls_b24a[B24A_FLOOR_DIR_PATTERNS_SET];
    return 1;
}

static int b24a_floor_dir_patterns_clear(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_floor_dir_patterns_clear(&k_guest);
    ++g_calls_b24a[B24A_FLOOR_DIR_PATTERNS_CLEAR];
    return 1;
}

static int b24a_camera_zones_set(struct CPUState* cpu, uint32_t address)
{
    uint32_t a1 = 0u;
    (void)address;
    cpu->gpr[2] = mmr_camera_zones_set(&k_guest, cpu->gpr[4], cpu->gpr[5], &a1);
    cpu->gpr[5] = a1;
    ++g_calls_b24a[B24A_CAMERA_ZONES_SET];
    return 1;
}

static int b24a_camera_zones_clear(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_camera_zones_clear(&k_guest);
    ++g_calls_b24a[B24A_CAMERA_ZONES_CLEAR];
    return 1;
}

static int b24a_floor_trigger_patterns_set(struct CPUState* cpu, uint32_t address)
{
    uint32_t a1 = 0u;
    (void)address;
    cpu->gpr[2] = mmr_floor_trigger_patterns_set(&k_guest, cpu->gpr[4], cpu->gpr[5], &a1);
    cpu->gpr[5] = a1;
    ++g_calls_b24a[B24A_FLOOR_TRIGGER_PATTERNS_SET];
    return 1;
}

static int b24a_floor_trigger_patterns_clear(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_floor_trigger_patterns_clear(&k_guest);
    ++g_calls_b24a[B24A_FLOOR_TRIGGER_PATTERNS_CLEAR];
    return 1;
}

static int b24a_floor_material_patterns_set(struct CPUState* cpu, uint32_t address)
{
    uint32_t a1 = 0u;
    (void)address;
    cpu->gpr[2] = mmr_floor_material_patterns_set(&k_guest, cpu->gpr[4], cpu->gpr[5], &a1);
    cpu->gpr[5] = a1;
    ++g_calls_b24a[B24A_FLOOR_MATERIAL_PATTERNS_SET];
    return 1;
}

static int b24a_floor_material_patterns_clear(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_floor_material_patterns_clear(&k_guest);
    ++g_calls_b24a[B24A_FLOOR_MATERIAL_PATTERNS_CLEAR];
    return 1;
}

static int b24a_materials_set(struct CPUState* cpu, uint32_t address)
{
    uint32_t a1 = 0u;
    (void)address;
    cpu->gpr[2] = mmr_materials_set(&k_guest, cpu->gpr[4], cpu->gpr[5], &a1);
    cpu->gpr[5] = a1;
    ++g_calls_b24a[B24A_MATERIALS_SET];
    return 1;
}

static int b24a_materials_clear(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_materials_clear(&k_guest);
    ++g_calls_b24a[B24A_MATERIALS_CLEAR];
    return 1;
}

static void register_batch24a(void)
{
    int i;
    for (i = 0; i < B24A_COUNT; ++i)
        g_calls_b24a[i] = 0;
}

/* batch 24 24b: the Set handlers are reached by jalr through the chunk table 0x800650AC from the loader 0x8003C718 (a0 = payload, a1 = the chunk's word +4), which reads
 * only v0 after the call (a3 = v0); no jal site exists. The Clear functions and RaceTuningDefault are called by jal one after the other from CircuitUnload
 * (0x80028F20..0x80028F90, delay slot nop) with the argument registers passed on unchanged (no register is read after them but a0..a3 as the next callee's arguments): they
 * write v0 (and v1 for RaceTuningDefault). The other registers the originals clobber (v1 of MarkersSet / RacingLineSet / PickupsSet, a1 of PickupsSet) are written as well;
 * RaceTuningLoad writes v0 only (its v1, a0..a3, t0..t2, hi and lo are dead after the jalr) and DECLINES a word count other than 44 (the original reaches a break). */
enum {
    B24B_MARKERS_SET, B24B_MARKERS_CLEAR, B24B_RACING_LINE_SET, B24B_RACING_LINE_CLEAR, B24B_PICKUPS_SET, B24B_PICKUPS_CLEAR,
    B24B_CIRCUIT_POINTERS_CLEAR, B24B_RACE_TUNING_DEFAULT, B24B_RACE_TUNING_LOAD, B24B_COUNT
};
static uint64_t g_calls_b24b[B24B_COUNT];
static const char* const k_b24b_names[B24B_COUNT] = {
    "markers_set", "markers_clear", "racing_line_set", "racing_line_clear", "pickups_set", "pickups_clear",
    "circuit_pointers_clear", "race_tuning_default", "race_tuning_load"
};

static int b24b_markers_set(struct CPUState* cpu, uint32_t address)
{
    uint32_t v1 = 0u;
    (void)address;
    cpu->gpr[2] = mmr_markers_set(&k_guest, cpu->gpr[4], cpu->gpr[5], &v1);
    cpu->gpr[3] = v1;
    ++g_calls_b24b[B24B_MARKERS_SET];
    return 1;
}

static int b24b_markers_clear(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_markers_clear(&k_guest);
    ++g_calls_b24b[B24B_MARKERS_CLEAR];
    return 1;
}

static int b24b_racing_line_set(struct CPUState* cpu, uint32_t address)
{
    uint32_t v1 = cpu->gpr[3];                          /* left as it was when the count is not positive */
    (void)address;
    uint32_t v0 = 0u;
    if (!mmr_racing_line_set(&k_guest, cpu->gpr[4], cpu->gpr[5], &v0, &v1))
        return 0;                                       /* count > 0 and unaligned points: the original traps */
    cpu->gpr[2] = v0;
    cpu->gpr[3] = v1;
    ++g_calls_b24b[B24B_RACING_LINE_SET];
    return 1;
}

static int b24b_racing_line_clear(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_racing_line_clear(&k_guest);
    ++g_calls_b24b[B24B_RACING_LINE_CLEAR];
    return 1;
}

static int b24b_pickups_set(struct CPUState* cpu, uint32_t address)
{
    uint32_t a1 = 0u, v1 = 0u;
    (void)address;
    cpu->gpr[2] = mmr_pickups_set(&k_guest, cpu->gpr[4], cpu->gpr[5], &a1, &v1);
    cpu->gpr[5] = a1;
    cpu->gpr[3] = v1;
    ++g_calls_b24b[B24B_PICKUPS_SET];
    return 1;
}

static int b24b_pickups_clear(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_pickups_clear(&k_guest);
    ++g_calls_b24b[B24B_PICKUPS_CLEAR];
    return 1;
}

static int b24b_circuit_pointers_clear(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_circuit_pointers_clear(&k_guest);
    ++g_calls_b24b[B24B_CIRCUIT_POINTERS_CLEAR];
    return 1;
}

static int b24b_race_tuning_default(struct CPUState* cpu, uint32_t address)
{
    uint32_t v1 = 0u;
    (void)address;
    cpu->gpr[2] = mmr_race_tuning_default(&k_guest, &v1);
    cpu->gpr[3] = v1;
    ++g_calls_b24b[B24B_RACE_TUNING_DEFAULT];
    return 1;
}

static int b24b_race_tuning_load(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    if (!mmr_race_tuning_load(&k_guest, cpu->gpr[4], cpu->gpr[5], &v0))
        return 0;                                       /* words != 44 (break) or unaligned record (address error) */
    cpu->gpr[2] = v0;
    ++g_calls_b24b[B24B_RACE_TUNING_LOAD];
    return 1;
}

static void register_batch24b(void)
{
    int i;
    for (i = 0; i < B24B_COUNT; ++i)
        g_calls_b24b[i] = 0;
}

/* batch 24 24c: the six handlers are reached by jalr (chunk table 0x800650AC index 15 / 19, the arrays 0x80065254, 0x800655EC index 1 and 0x800681B8 index 2 / 3) from the loader
 * 0x8003C570 (the jalr at 0x8003C718: a0 = payload, a1 = the chunk's word +4, a2 = the chunk header), which reads only v0 afterwards (a3 = v0); no jal site exists. They write v0
 * only (v1, a0..a3 and t0..t4 are dead after the jalr) and DECLINE (return 0, nothing written, the original runs) where the original reaches a `break` or takes an address error.
 * ChunkBlobTablesClear is the jal at 0x80028F70 of CircuitUnload (delay slot nop; only a0..a3 are read afterwards, as the next callee's arguments): it writes v0 and v1. */
enum {
    B24C_CHUNK_BLOB_TABLES_CLEAR, B24C_CHUNK_BLOBS_REGISTER, B24C_CHUNK_PATHS_REGISTER, B24C_TT_CHUNK_HANDLER, B24C_CHUNK_SET_PTR_800682A4,
    B24C_CHUNK_SET_CHAR_RECORD_PTR, B24C_OBJECT_MODULES_COUNT, B24C_COUNT
};
static uint64_t g_calls_b24c[B24C_COUNT];
static const char* const k_b24c_names[B24C_COUNT] = {
    "chunk_blob_tables_clear", "chunk_blobs_register", "chunk_paths_register", "tt_chunk_handler", "chunk_set_ptr_800682a4",
    "chunk_set_char_record_ptr", "object_modules_count"
};

static int b24c_chunk_blob_tables_clear(struct CPUState* cpu, uint32_t address)
{
    uint32_t v1 = 0u;
    (void)address;
    cpu->gpr[2] = mmr_chunk_blob_tables_clear(&k_guest, &v1);
    cpu->gpr[3] = v1;
    ++g_calls_b24c[B24C_CHUNK_BLOB_TABLES_CLEAR];
    return 1;
}

static int b24c_chunk_blobs_register(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    if (!mmr_chunk_blobs_register(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], &v0))
        return 0;                                       /* count >= 8 (break) or an unaligned word (address error) */
    cpu->gpr[2] = v0;
    ++g_calls_b24c[B24C_CHUNK_BLOBS_REGISTER];
    return 1;
}

static int b24c_chunk_paths_register(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    if (!mmr_chunk_paths_register(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], &v0))
        return 0;                                       /* count >= 4 (break) or an unaligned word (address error) */
    cpu->gpr[2] = v0;
    ++g_calls_b24c[B24C_CHUNK_PATHS_REGISTER];
    return 1;
}

static int b24c_tt_chunk_handler(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    if (!mmr_tt_chunk_handler(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], &v0))
        return 0;                                       /* kind != 1 (break) or an unaligned chunk (address error) */
    cpu->gpr[2] = v0;
    ++g_calls_b24c[B24C_TT_CHUNK_HANDLER];
    return 1;
}

static int b24c_chunk_set_ptr_800682a4(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    if (!mmr_chunk_set_ptr_800682a4(&k_guest, cpu->gpr[4], cpu->gpr[6], &v0))
        return 0;                                       /* unaligned chunk (address error) */
    cpu->gpr[2] = v0;
    ++g_calls_b24c[B24C_CHUNK_SET_PTR_800682A4];
    return 1;
}

static int b24c_chunk_set_char_record_ptr(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    if (!mmr_chunk_set_char_record_ptr(&k_guest, cpu->gpr[4], cpu->gpr[6], &v0))
        return 0;                                       /* unaligned chunk (address error) */
    cpu->gpr[2] = v0;
    ++g_calls_b24c[B24C_CHUNK_SET_CHAR_RECORD_PTR];
    return 1;
}

static int b24c_object_modules_count(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    if (!mmr_object_modules_count(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], &v0))
        return 0;                                       /* a break, an address error, or a record on the words it writes */
    cpu->gpr[2] = v0;
    ++g_calls_b24c[B24C_OBJECT_MODULES_COUNT];
    return 1;
}

static void register_batch24c(void)
{
    int i;
    for (i = 0; i < B24C_COUNT; ++i)
        g_calls_b24c[i] = 0;
}

/* batch 25 25a: the seven menu setters are called by jal from the menu builders (GAME.BIN and the overlays CHARSEL, FRONTEND, MEMOIRS, RESULTS, TOURNSEL, TRACKSEL: 203 sites, no jalr, no j, no address word). The
 * liveness scan after each site found a0..a3 read as the next callee's arguments (MenuSetWrap a1, MenuSetItemLink a3) and v0 / v1 live at one return of MenuSetInputMasks, so every
 * adapter writes each register its original writes (v0, v1, a0, a1, a3, t0 as the case may be) and nothing else. Each one DECLINES (return 0, nothing written, the original runs)
 * where the original takes an address error: a screen pointer that is not 4-aligned, sp + 16 unaligned. */
enum {
    B25A_MENU_SET_STYLE, B25A_MENU_SET_PARENT, B25A_MENU_SET_VERTICAL, B25A_MENU_SET_WRAP, B25A_MENU_SET_SCREEN_CALLBACKS, B25A_MENU_SET_INPUT_MASKS,
    B25A_MENU_SET_ITEM_LINK, B25A_COUNT
};
static uint64_t g_calls_b25a[B25A_COUNT];
static const char* const k_b25a_names[B25A_COUNT] = {
    "menu_set_style", "menu_set_parent", "menu_set_vertical", "menu_set_wrap", "menu_set_screen_callbacks", "menu_set_input_masks", "menu_set_item_link"
};

static int b25a_menu_set_style(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    if (!mmr_menu_set_style(&k_guest, cpu->gpr[4], cpu->gpr[5]))
        return 0;                                       /* unaligned screen: the original traps */
    ++g_calls_b25a[B25A_MENU_SET_STYLE];
    return 1;
}

static int b25a_menu_set_parent(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    if (!mmr_menu_set_parent(&k_guest, cpu->gpr[4], cpu->gpr[5]))
        return 0;
    ++g_calls_b25a[B25A_MENU_SET_PARENT];
    return 1;
}

static int b25a_menu_set_vertical(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u, v1 = 0u, a1 = 0u;
    (void)address;
    if (!mmr_menu_set_vertical(&k_guest, cpu->gpr[4], cpu->gpr[5], &v0, &v1, &a1))
        return 0;
    cpu->gpr[2] = v0;
    cpu->gpr[3] = v1;
    cpu->gpr[5] = a1;
    ++g_calls_b25a[B25A_MENU_SET_VERTICAL];
    return 1;
}

static int b25a_menu_set_wrap(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u, v1 = 0u, a1 = 0u;
    (void)address;
    if (!mmr_menu_set_wrap(&k_guest, cpu->gpr[4], cpu->gpr[5], &v0, &v1, &a1))
        return 0;
    cpu->gpr[2] = v0;
    cpu->gpr[3] = v1;
    cpu->gpr[5] = a1;
    ++g_calls_b25a[B25A_MENU_SET_WRAP];
    return 1;
}

static int b25a_menu_set_screen_callbacks(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u, v1 = 0u;
    (void)address;
    if (!mmr_menu_set_screen_callbacks(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], cpu->gpr[29], &v0, &v1))
        return 0;
    cpu->gpr[2] = v0;
    cpu->gpr[3] = v1;
    ++g_calls_b25a[B25A_MENU_SET_SCREEN_CALLBACKS];
    return 1;
}

static int b25a_menu_set_input_masks(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u, v1 = 0u, t0 = 0u;
    (void)address;
    if (!mmr_menu_set_input_masks(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], cpu->gpr[29], &v0, &v1, &t0))
        return 0;
    cpu->gpr[2] = v0;
    cpu->gpr[3] = v1;
    cpu->gpr[8] = t0;
    ++g_calls_b25a[B25A_MENU_SET_INPUT_MASKS];
    return 1;
}

static int b25a_menu_set_item_link(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u, v1 = 0u, a0 = 0u, a1 = cpu->gpr[5], a3 = 0u, t0 = cpu->gpr[8];    /* a1 and t0 are left as they were when the item count is 0 */
    (void)address;
    if (!mmr_menu_set_item_link(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], &v0, &v1, &a0, &a1, &a3, &t0))
        return 0;
    cpu->gpr[2] = v0;
    cpu->gpr[3] = v1;
    cpu->gpr[4] = a0;
    cpu->gpr[5] = a1;
    cpu->gpr[7] = a3;
    cpu->gpr[8] = t0;
    ++g_calls_b25a[B25A_MENU_SET_ITEM_LINK];
    return 1;
}

static void register_batch25a(void)
{
    int i;
    for (i = 0; i < B25A_COUNT; ++i)
        g_calls_b25a[i] = 0;
}

/* batch 25 25b: the five menu item builders are called by jal from the menu builders (GAME.BIN and the overlays CHARSEL, FRONTEND, MEMOIRS, RESULTS, TOURNSEL, TRACKSEL: 137 sites, no jalr, no j,
 * no address word). The liveness scan after each site found NO register read before it is written (a0..a3, t0..t7, v0, v1 are all dead; the originals write no s register), so every adapter sets
 * no register. Each one DECLINES (return 0, nothing written, the original runs) where the original takes an address error: a screen pointer that is not 4-aligned, sp + 16 unaligned (Choice). */
enum {
    B25B_MENU_ADD_BACK, B25B_MENU_ADD_LINK, B25B_MENU_ADD_BUTTON, B25B_MENU_ADD_TOGGLE, B25B_MENU_ADD_CHOICE, B25B_COUNT
};
static uint64_t g_calls_b25b[B25B_COUNT];
static const char* const k_b25b_names[B25B_COUNT] = {
    "menu_add_back", "menu_add_link", "menu_add_button", "menu_add_toggle", "menu_add_choice"
};

static int b25b_menu_add_back(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    if (!mmr_menu_add_back(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6]))
        return 0;                                       /* unaligned screen: the original traps */
    ++g_calls_b25b[B25B_MENU_ADD_BACK];
    return 1;
}

static int b25b_menu_add_link(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    if (!mmr_menu_add_link(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]))
        return 0;
    ++g_calls_b25b[B25B_MENU_ADD_LINK];
    return 1;
}

static int b25b_menu_add_button(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    if (!mmr_menu_add_button(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6]))
        return 0;
    ++g_calls_b25b[B25B_MENU_ADD_BUTTON];
    return 1;
}

static int b25b_menu_add_toggle(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    if (!mmr_menu_add_toggle(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]))
        return 0;
    ++g_calls_b25b[B25B_MENU_ADD_TOGGLE];
    return 1;
}

static int b25b_menu_add_choice(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    if (!mmr_menu_add_choice(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], cpu->gpr[29]))
        return 0;                                       /* unaligned screen or sp + 16 */
    ++g_calls_b25b[B25B_MENU_ADD_CHOICE];
    return 1;
}

static void register_batch25b(void)
{
    int i;
    for (i = 0; i < B25B_COUNT; ++i)
        g_calls_b25b[i] = 0;
}

/* batch 25 25c: the four helpers are called by jal only (EXE 0x800228C8 / 0x80043BAC, GAME.BIN 0x8009DC14 / 0x8009DC50 / 0x800BB7E4 / 0x800BB808, PRERACE.BIN 0x800C2BFC; no jalr, no j, no address
 * word). The liveness scan found v0 read after PadMultitapFlagGet / PadPortInUse and a0..a3 passed on after some calls, so every adapter writes each register its original writes (v0, v1, a0 for the
 * flag, v0, a0 for the port, at, a0, a1 for the offset, v0, v1, a0, a1, t0, t1, t2 for the rectangle). Rect8ToVram DECLINES out = 0 (the original `break`s) and an odd out (address error);
 * GteSetScreenOffset DECLINES while the PGXP engine is on (nothing written). */
enum {
    B25C_PAD_MULTITAP_FLAG_GET, B25C_PAD_PORT_IN_USE, B25C_GTE_SET_SCREEN_OFFSET, B25C_RECT8_TO_VRAM, B25C_COUNT
};
static uint64_t g_calls_b25c[B25C_COUNT];
static const char* const k_b25c_names[B25C_COUNT] = {
    "pad_multitap_flag_get", "pad_port_in_use", "gte_set_screen_offset", "rect8_to_vram"
};

static int b25c_pad_multitap_flag_get(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u, v1 = 0u, a0 = 0u;
    (void)address;
    if (!mmr_pad_multitap_flag_get(&k_guest, cpu->gpr[4], &v0, &v1, &a0))
        return 0;
    cpu->gpr[2] = v0;
    cpu->gpr[3] = v1;
    cpu->gpr[4] = a0;
    ++g_calls_b25c[B25C_PAD_MULTITAP_FLAG_GET];
    return 1;
}

static int b25c_pad_port_in_use(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u, a0 = 0u;
    (void)address;
    if (!mmr_pad_port_in_use(&k_guest, cpu->gpr[4], &v0, &a0))
        return 0;
    cpu->gpr[2] = v0;
    cpu->gpr[4] = a0;
    ++g_calls_b25c[B25C_PAD_PORT_IN_USE];
    return 1;
}

static int b25c_gte_set_screen_offset(struct CPUState* cpu, uint32_t address)
{
    uint32_t at = 0u, a0 = 0u, a1 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_gte_set_screen_offset(&k_guest, cpu->gpr[4], cpu->gpr[5], &at, &a0, &a1))
        return 0;                                       /* PGXP on: the original runs */
    cpu->gpr[1] = at;
    cpu->gpr[4] = a0;
    cpu->gpr[5] = a1;
    ++g_calls_b25c[B25C_GTE_SET_SCREEN_OFFSET];
    return 1;
}

static int b25c_rect8_to_vram(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u, v1 = 0u, a0 = 0u, a1 = 0u, t0 = 0u, t1 = 0u, t2 = 0u;
    (void)address;
    if (!mmr_rect8_to_vram(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], cpu->gpr[29], &v0, &v1, &a0, &a1, &t0, &t1, &t2))
        return 0;                                       /* out = 0 (break) or odd (address error) */
    cpu->gpr[2] = v0;
    cpu->gpr[3] = v1;
    cpu->gpr[4] = a0;
    cpu->gpr[5] = a1;
    cpu->gpr[8] = t0;
    cpu->gpr[9] = t1;
    cpu->gpr[10] = t2;
    ++g_calls_b25c[B25C_RECT8_TO_VRAM];
    return 1;
}

static void register_batch25c(void)
{
    int i;
    for (i = 0; i < B25C_COUNT; ++i)
        g_calls_b25c[i] = 0;
}

/* batch 26 26a: the six item effect callbacks are never called by jal or j (no lui / addiu pair builds their addresses): they sit in the callback tables of the effect model sets and are entered by
 * jalr from EffectStart (0x80031200), the per-frame update of 0x800308B8 (0x80030C78) and EffectCallSlot4 (0x80031278), a0 = the owner racer (possibly 0), a1 = the effect. After the jalr the
 * dispatchers read no v register (the end dispatcher returns it to its own caller untouched, which is why the adapters set exactly v0 / v1 as the original leaves them and nothing else; the registers
 * start as the caller's, so a null racer, where the original writes nothing, leaves them alone). Each one DECLINES (return 0, nothing written, the original runs) where the original takes an
 * address error: a racer that is not 4-aligned, a pointer whose +84 access is unaligned (SizeEffectEnd), an odd +56 halfword address (FloatEffectStart). */
enum {
    B26A_RACER_SET_CONFUSED, B26A_RACER_SET_CONFUSED2, B26A_SIZE_EFFECT_END, B26A_CONFUSED_EFFECT_END, B26A_FLOAT_EFFECT_START, B26A_RACER_EFFECT_UNLINK2,
    B26A_EFFECT_FADE_OUT250, B26A_EFFECT_FADE_OUT500, B26A_EFFECT_GROW327, B26A_BLAST_WAVE_EFFECT_END, B26A_STATE34_FX_END, B26A_COUNT
};
static uint64_t g_calls_b26a[B26A_COUNT];
static const char* const k_b26a_names[B26A_COUNT] = {
    "racer_set_confused", "racer_set_confused2", "size_effect_end", "confused_effect_end", "float_effect_start", "racer_effect_unlink2",
    "effect_fade_out250", "effect_fade_out500", "effect_grow327", "blast_wave_effect_end", "state34_fx_end"
};

static int b26a_racer_set_confused(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = cpu->gpr[2];
    (void)address;
    if (!mmr_racer_set_confused(&k_guest, cpu->gpr[4], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b26a[B26A_RACER_SET_CONFUSED];
    return 1;
}

static int b26a_racer_set_confused2(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = cpu->gpr[2];
    (void)address;
    if (!mmr_racer_set_confused(&k_guest, cpu->gpr[4], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b26a[B26A_RACER_SET_CONFUSED2];
    return 1;
}

static int b26a_size_effect_end(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = cpu->gpr[2];
    (void)address;
    if (!mmr_size_effect_end(&k_guest, cpu->gpr[4], cpu->gpr[5], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b26a[B26A_SIZE_EFFECT_END];
    return 1;
}

static int b26a_confused_effect_end(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = cpu->gpr[2], v1 = cpu->gpr[3];
    (void)address;
    if (!mmr_confused_effect_end(&k_guest, cpu->gpr[4], cpu->gpr[5], &v0, &v1))
        return 0;
    cpu->gpr[2] = v0;
    cpu->gpr[3] = v1;
    ++g_calls_b26a[B26A_CONFUSED_EFFECT_END];
    return 1;
}

static int b26a_float_effect_start(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = cpu->gpr[2], v1 = cpu->gpr[3];
    (void)address;
    if (!mmr_float_effect_start(&k_guest, cpu->gpr[4], &v0, &v1))
        return 0;
    cpu->gpr[2] = v0;
    cpu->gpr[3] = v1;
    ++g_calls_b26a[B26A_FLOAT_EFFECT_START];
    return 1;
}

static int b26a_racer_effect_unlink2(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = cpu->gpr[2];
    (void)address;
    if (!mmr_racer_effect_unlink2(&k_guest, cpu->gpr[4], cpu->gpr[5], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b26a[B26A_RACER_EFFECT_UNLINK2];
    return 1;
}

/* batch 26 26a, second part: five callbacks that call core functions (ColorTweenStart, TweenStart16, HitAreaEnd, ObjectExpire, StateGet, RacerControlStateLow run as C). The two fade-outs and Grow327 are timer
 * callbacks (EffectCallSlot16 0x8003112C, called by jal from GAME.BIN 0x800B49A8, which rewrites v0 itself and reads only v0 afterwards); BlastWaveEffectEnd and State34FxEnd are end callbacks (EffectCallSlot4,
 * whose object-system caller at 0x800528C4 reloads v0, a0 and a1 before its next call). So only v0 is set, as the original's last instruction leaves it; the registers the callees leave are dead. The adapters pass sp (the
 * original stores into its frame; the fade-outs write the three zero bytes of the colour below sp). Declines: an unaligned effect / racer / sp / object, where the original takes an address error. */

static int b26a_effect_fade_out250(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = cpu->gpr[2];
    (void)address;
    if (!mmr_effect_fade_out250(&k_guest, cpu->gpr[4], cpu->gpr[29], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b26a[B26A_EFFECT_FADE_OUT250];
    return 1;
}

static int b26a_effect_fade_out500(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = cpu->gpr[2];
    (void)address;
    if (!mmr_effect_fade_out500(&k_guest, cpu->gpr[4], cpu->gpr[29], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b26a[B26A_EFFECT_FADE_OUT500];
    return 1;
}

static int b26a_effect_grow327(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = cpu->gpr[2];
    (void)address;
    if (!mmr_effect_grow327(&k_guest, cpu->gpr[4], cpu->gpr[29], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b26a[B26A_EFFECT_GROW327];
    return 1;
}

static int b26a_blast_wave_effect_end(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = cpu->gpr[2];
    (void)address;
    if (!mmr_blast_wave_effect_end(&k_guest, cpu->gpr[5], cpu->gpr[29], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b26a[B26A_BLAST_WAVE_EFFECT_END];
    return 1;
}

static int b26a_state34_fx_end(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = cpu->gpr[2];
    (void)address;
    if (!mmr_state34_fx_end(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[29], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b26a[B26A_STATE34_FX_END];
    return 1;
}

static void register_batch26a(void)
{
    int i;
    for (i = 0; i < B26A_COUNT; ++i)
        g_calls_b26a[i] = 0;
}

/* batch 26 26b: HudClockIcon is called by jal from HudTimeTrial (0x800B74DC; the next jal sets a0 again and nothing reads v0); the others are entered by jalr: ObjKind53Draw / ObjKind64Draw /
 * ObjKind65Draw from ObjectsCallDraw (0x80023E88, which reloads v0 and s0 after the call; its caller RaceDraw sets a0 and calls on), ObjKind17Reset from ObjectsCallReset (0x80024368; RacerPlaceOnTrack
 * reads no v register after it), State0Update from StateMachineTick (0x80052D04, which reloads a0 and v0 after the call). So only v0 is set (the original's last write); a0..a3, v1 and the t
 * registers the callees leave are dead. ObjKind65Draw is `jr ra ; nop`: it sets nothing. Declines: an unaligned sp / object, and where SpriteDraw3D / SpriteDraw2D do (PGXP on, an overflow of the
 * original, FixMul 6021): the original then runs. */
enum {
    B26B_HUD_CLOCK_ICON, B26B_OBJ_KIND17_RESET, B26B_OBJ_KIND53_DRAW, B26B_OBJ_KIND64_DRAW, B26B_OBJ_KIND65_DRAW, B26B_STATE0_UPDATE, B26B_COUNT
};
static uint64_t g_calls_b26b[B26B_COUNT];
static const char* const k_b26b_names[B26B_COUNT] = {
    "hud_clock_icon", "obj_kind17_reset", "obj_kind53_draw", "obj_kind64_draw", "obj_kind65_draw", "state0_update"
};

static int b26b_hud_clock_icon(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = cpu->gpr[2];
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_hud_clock_icon(&k_guest, cpu->gpr[29], cpu->gpr[4], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b26b[B26B_HUD_CLOCK_ICON];
    return 1;
}

static int b26b_obj_kind17_reset(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = cpu->gpr[2];
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_obj_kind17_reset(&k_guest, cpu->gpr[29], cpu->gpr[4], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b26b[B26B_OBJ_KIND17_RESET];
    return 1;
}

static int b26b_obj_kind53_draw(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = cpu->gpr[2];
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_obj_kind53_draw(&k_guest, cpu->gpr[29], cpu->gpr[4], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b26b[B26B_OBJ_KIND53_DRAW];
    return 1;
}

static int b26b_obj_kind64_draw(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = cpu->gpr[2];
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_obj_kind64_draw(&k_guest, cpu->gpr[29], cpu->gpr[4], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b26b[B26B_OBJ_KIND64_DRAW];
    return 1;
}

static int b26b_obj_kind65_draw(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    (void)cpu;
    if (!mmr_obj_kind65_draw(&k_guest))
        return 0;
    ++g_calls_b26b[B26B_OBJ_KIND65_DRAW];
    return 1;
}

static int b26b_state0_update(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = cpu->gpr[2];
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_state0_update(&k_guest, cpu->gpr[29], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b26b[B26B_STATE0_UPDATE];
    return 1;
}

static void register_batch26b(void)
{
    int i;
    for (i = 0; i < B26B_COUNT; ++i)
        g_calls_b26b[i] = 0;
}

/* batch 26 26c: eight EXE helpers, each entered by jal once (CdBoot 0x8002BE94 / 0x8002BE9C, CircuitLoad 0x80028DC8 / 0x80028E1C, CdFileSectorHandler 0x8002B624, MungSectorHandler3 0x8002B848, RaceSetup
 * 0x8002F64C / 0x8002F720; no j, no jalr, no address word). The liveness scan found only v0 read after CircuitFileName (the a1..a3 it lists are not written by the function that follows) and a0..a3
 * passed on after the others: the adapters set every register the original writes (RaceCharacterMaskBuild: v0 v1 a0..a3 t0..t2 as far as the original writes them, the others keep the caller's
 * value), and only v0 for CircuitFileName and RecordTimesFromProfiles (its callee CircuitCurrent reads no argument register and the code after the call rewrites a0). Declines: an unaligned sp
 * (RecordTimesFromProfiles), a CircuitFileName row above 40 after the remap, a CdModeSet table entry other than the three the EXE holds; the original then runs. */
enum {
    B26C_CD_MODE_SET, B26C_FILE_LOAD_STATE_INIT, B26C_CIRCUIT_FILE_NAME, B26C_CD_TASK_FIELD12_SET, B26C_DESCRIPTOR_FLAG_CLEAR, B26C_SECTOR_HOOK_STUB,
    B26C_RACE_CHARACTER_MASK_BUILD, B26C_RECORD_TIMES_FROM_PROFILES, B26C_COUNT
};
static uint64_t g_calls_b26c[B26C_COUNT];
static const char* const k_b26c_names[B26C_COUNT] = {
    "cd_mode_set", "file_load_state_init", "circuit_file_name", "cd_task_field12_set", "descriptor_flag_clear", "sector_hook_stub",
    "race_character_mask_build", "record_times_from_profiles"
};

static int b26c_cd_mode_set(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = cpu->gpr[2], v1 = cpu->gpr[3];
    (void)address;
    if (!mmr_cd_mode_set(&k_guest, cpu->gpr[4], &v0, &v1))
        return 0;
    cpu->gpr[2] = v0;
    cpu->gpr[3] = v1;
    ++g_calls_b26c[B26C_CD_MODE_SET];
    return 1;
}

static int b26c_file_load_state_init(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u, v1 = 0u;
    (void)address;
    mmr_file_load_state_init(&k_guest, cpu->gpr[4], &v0, &v1);
    cpu->gpr[2] = v0;
    cpu->gpr[3] = v1;
    ++g_calls_b26c[B26C_FILE_LOAD_STATE_INIT];
    return 1;
}

static int b26c_circuit_file_name(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    if (!mmr_circuit_file_name(&k_guest, cpu->gpr[4], cpu->gpr[5], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b26c[B26C_CIRCUIT_FILE_NAME];
    return 1;
}

static int b26c_cd_task_field12_set(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    mmr_cd_task_field12_set(&k_guest, cpu->gpr[4], &v0);
    cpu->gpr[2] = v0;
    ++g_calls_b26c[B26C_CD_TASK_FIELD12_SET];
    return 1;
}

static int b26c_descriptor_flag_clear(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    mmr_descriptor_flag_clear(&k_guest, cpu->gpr[4]);
    ++g_calls_b26c[B26C_DESCRIPTOR_FLAG_CLEAR];
    return 1;
}

static int b26c_sector_hook_stub(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_sector_hook_stub();
    ++g_calls_b26c[B26C_SECTOR_HOOK_STUB];
    return 1;
}

static int b26c_race_character_mask_build(struct CPUState* cpu, uint32_t address)
{
    static const int k_regs[9] = {2, 3, 4, 5, 6, 7, 8, 9, 10};     /* v0 v1 a0 a1 a2 a3 t0 t1 t2 */
    uint32_t r[9];
    int i;
    (void)address;
    for (i = 0; i < 9; ++i)
        r[i] = cpu->gpr[k_regs[i]];
    mmr_race_character_mask_build(&k_guest, r);
    for (i = 0; i < 9; ++i)
        cpu->gpr[k_regs[i]] = r[i];
    ++g_calls_b26c[B26C_RACE_CHARACTER_MASK_BUILD];
    return 1;
}

static int b26c_record_times_from_profiles(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    if (!mmr_record_times_from_profiles(&k_guest, cpu->gpr[29], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b26c[B26C_RECORD_TIMES_FROM_PROFILES];
    return 1;
}

static void register_batch26c(void)
{
    int i;
    for (i = 0; i < B26C_COUNT; ++i)
        g_calls_b26c[i] = 0;
}

/* batch 27 27a: eight EXE functions. The three node callbacks are passed to NodeTreeWalk (0x8004A71C), which calls them by jalr with a0 = the node and reads v0 & 0xFF only; EffectWalkMatch is passed to
 * ObjectWalk (0x8004C6A8), which ignores the result and re-reads every caller-saved register it uses; SheetsReset is entered by jal from CircuitUnload (0x80028F30; a0..a3 pass on untouched); EffectObjectEnd
 * by jal from EffectStart (0x800311A8; v0 and v1 live); SheetsSet / ObjectRecordsSet by jalr from the chunk loader 0x8003C718 (table 0x800650AC), which reads only v0. The adapters set exactly the registers
 * that are read. Declines (the original runs): an unaligned sp (the functions with a frame), an unaligned node / record / chunk, a null effect object, a SheetsSet count above its limit or an unaligned link,
 * and a decline of ClockNow / MessageChannelsInit inside ObjectRecordsSet. */
enum {
    B27A_NODE_SET_SHADE, B27A_NODE_SET_BIAS, B27A_NODE_SET_MESH_FLAGS, B27A_SHEETS_RESET, B27A_SHEETS_SET, B27A_OBJECT_RECORDS_SET, B27A_EFFECT_OBJECT_END, B27A_EFFECT_WALK_MATCH, B27A_COUNT
};
static uint64_t g_calls_b27a[B27A_COUNT];
static const char* const k_b27a_names[B27A_COUNT] = {
    "node_set_shade", "node_set_bias", "node_set_mesh_flags", "sheets_reset", "sheets_set", "object_records_set", "effect_object_end", "effect_walk_match"
};

static int b27a_node_set_shade(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_node_set_shade_callback(&k_guest, cpu->gpr[4]);
    ++g_calls_b27a[B27A_NODE_SET_SHADE];
    return 1;
}

static int b27a_node_set_bias(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_node_set_bias_callback(&k_guest, cpu->gpr[4]);
    ++g_calls_b27a[B27A_NODE_SET_BIAS];
    return 1;
}

static int b27a_node_set_mesh_flags(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    if (!mmr_node_set_mesh_flags_callback(&k_guest, cpu->gpr[4], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b27a[B27A_NODE_SET_MESH_FLAGS];
    return 1;
}

static int b27a_sheets_reset(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_sheets_reset(&k_guest);
    ++g_calls_b27a[B27A_SHEETS_RESET];
    return 1;
}

static int b27a_sheets_set(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    if (!mmr_sheets_set(&k_guest, cpu->gpr[4], cpu->gpr[5], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b27a[B27A_SHEETS_SET];
    return 1;
}

static int b27a_object_records_set(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    if (!mmr_object_records_set(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[29], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b27a[B27A_OBJECT_RECORDS_SET];
    return 1;
}

static int b27a_effect_object_end(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u, v1 = 0u;
    (void)address;
    if (!mmr_effect_object_end(&k_guest, cpu->gpr[4], cpu->gpr[29], &v0, &v1))
        return 0;
    cpu->gpr[2] = v0;
    cpu->gpr[3] = v1;
    ++g_calls_b27a[B27A_EFFECT_OBJECT_END];
    return 1;
}

static int b27a_effect_walk_match(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    if (!mmr_effect_walk_match(&k_guest, cpu->gpr[4], cpu->gpr[29]))
        return 0;
    ++g_calls_b27a[B27A_EFFECT_WALK_MATCH];
    return 1;
}

static void register_batch27a(void)
{
    int i;
    for (i = 0; i < B27A_COUNT; ++i)
        g_calls_b27a[i] = 0;
}

/* batch 27 27b: six EXE functions and two GAME.BIN effect starts. The particle update hooks are called by jalr from ParticleUpdate (0x8003CDD8) with a0 = the particle and only s0 / s1 are read afterwards; the
 * emitter presets by jalr from EmitterStart (0x80031F1C) with a0 = the emitter record, nothing is read afterwards; the effect starts by jalr from EffectStart (0x80031200) with a1 = the effect, which then
 * overwrites v1 and reloads v0. The adapters set exactly the registers the originals write (v0, and v1 for ParticleType20Update and the presets). Declines (the original runs): an odd particle (the half
 * accesses), an unaligned particle / record / effect / sp, an effect record touching the frame of the two starts. */
enum {
    B27B_PARTICLE_TYPE25_UPDATE, B27B_PARTICLE_TYPE9_UPDATE, B27B_PARTICLE_FADE_END_UPDATE, B27B_PARTICLE_TYPE20_UPDATE, B27B_EMITTER_KIND23_PRESET, B27B_EMITTER_KIND6_PRESET,
    B27B_DISC_FLASH_EFFECT6_START, B27B_EFFECT64_START, B27B_COUNT
};
static uint64_t g_calls_b27b[B27B_COUNT];
static const char* const k_b27b_names[B27B_COUNT] = {
    "particle_type25_update", "particle_type9_update", "particle_fade_end_update", "particle_type20_update", "emitter_kind23_preset", "emitter_kind6_preset",
    "disc_flash_effect6_start", "effect64_start"
};

static int b27b_particle_type25_update(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    if (!mmr_particle_type25_update(&k_guest, cpu->gpr[4], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b27b[B27B_PARTICLE_TYPE25_UPDATE];
    return 1;
}

static int b27b_particle_type9_update(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    if (!mmr_particle_type9_update(&k_guest, cpu->gpr[4], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b27b[B27B_PARTICLE_TYPE9_UPDATE];
    return 1;
}

static int b27b_particle_fade_end_update(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    if (!mmr_particle_fade_end_update(&k_guest, cpu->gpr[4], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b27b[B27B_PARTICLE_FADE_END_UPDATE];
    return 1;
}

static int b27b_particle_type20_update(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u, v1 = 0u;
    (void)address;
    if (!mmr_particle_type20_update(&k_guest, cpu->gpr[4], &v0, &v1))
        return 0;
    cpu->gpr[2] = v0;
    cpu->gpr[3] = v1;
    ++g_calls_b27b[B27B_PARTICLE_TYPE20_UPDATE];
    return 1;
}

static int b27b_emitter_kind23_preset(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u, v1 = 0u;
    (void)address;
    if (!mmr_emitter_kind23_preset(&k_guest, cpu->gpr[4], &v0, &v1))
        return 0;
    cpu->gpr[2] = v0;
    cpu->gpr[3] = v1;
    ++g_calls_b27b[B27B_EMITTER_KIND23_PRESET];
    return 1;
}

static int b27b_emitter_kind6_preset(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u, v1 = 0u;
    (void)address;
    if (!mmr_emitter_kind6_preset(&k_guest, cpu->gpr[4], &v0, &v1))
        return 0;
    cpu->gpr[2] = v0;
    cpu->gpr[3] = v1;
    ++g_calls_b27b[B27B_EMITTER_KIND6_PRESET];
    return 1;
}

static int b27b_disc_flash_effect6_start(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    if (!mmr_disc_flash_effect6_start(&k_guest, cpu->gpr[5], cpu->gpr[29], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b27b[B27B_DISC_FLASH_EFFECT6_START];
    return 1;
}

static int b27b_effect64_start(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    if (!mmr_effect64_start(&k_guest, cpu->gpr[5], cpu->gpr[29], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b27b[B27B_EFFECT64_START];
    return 1;
}

static void register_batch27b(void)
{
    int i;
    for (i = 0; i < B27B_COUNT; ++i)
        g_calls_b27b[i] = 0;
}

/* batch 27 27c: seven EXE functions and one GAME.BIN object hook. The four backdrop movers are entered by jal from MenuBackdropDraw (0x8003BDAC, 0x8003BDA0, 0x8003BB20, 0x8003BB34) with a0 = the s16 sprite index; the
 * code after each call loads everything afresh, so the adapters write v0 / v1 as the originals leave them and nothing else. PlayerCircuitOpen (four jal sites, 0x8004231C ..) and OverlaySwitchAllowed (jal from
 * State56Update, 0x800A4644) are read as v0 & 0xFF; Record16Clear (jal from the loop at 0x800447D8) has no result; RaceObjType1Slot0 is a word of a ten-word hook block of GAME.BIN (0x800C0478) and returns
 * what MessagePost left in v0. Declines (the original runs): an unaligned sp (the functions with a frame), an unaligned record / object, a frame touching a cell the function reads, and a decline of
 * FeatureOn / Atan2 / MessagePost. */
enum {
    B27C_BACKDROP_SPRITE_DRIFT, B27C_BACKDROP_SPRITE_WRAP, B27C_BACKDROP_KIND_DAMP, B27C_BACKDROP_KIND_BOUNCE, B27C_PLAYER_CIRCUIT_OPEN, B27C_OVERLAY_SWITCH_ALLOWED, B27C_RECORD16_CLEAR,
    B27C_RACE_OBJ_TYPE1_SLOT0, B27C_COUNT
};
static uint64_t g_calls_b27c[B27C_COUNT];
static const char* const k_b27c_names[B27C_COUNT] = {
    "backdrop_sprite_drift", "backdrop_sprite_wrap", "backdrop_kind_damp", "backdrop_kind_bounce", "player_circuit_open", "overlay_switch_allowed", "record16_clear", "race_obj_type1_slot0"
};

static int b27c_backdrop_sprite_drift(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u, v1 = 0u;
    (void)address;
    if (!mmr_backdrop_sprite_drift(&k_guest, cpu->gpr[4], &v0, &v1))
        return 0;
    cpu->gpr[2] = v0;
    cpu->gpr[3] = v1;
    ++g_calls_b27c[B27C_BACKDROP_SPRITE_DRIFT];
    return 1;
}

static int b27c_backdrop_sprite_wrap(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u, v1 = 0u;
    (void)address;
    if (!mmr_backdrop_sprite_wrap(&k_guest, cpu->gpr[4], &v0, &v1))
        return 0;
    cpu->gpr[2] = v0;
    cpu->gpr[3] = v1;
    ++g_calls_b27c[B27C_BACKDROP_SPRITE_WRAP];
    return 1;
}

static int b27c_backdrop_kind_damp(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u, v1 = 0u;
    (void)address;
    if (!mmr_backdrop_kind_damp(&k_guest, cpu->gpr[4], &v0, &v1))
        return 0;
    cpu->gpr[2] = v0;
    cpu->gpr[3] = v1;
    ++g_calls_b27c[B27C_BACKDROP_KIND_DAMP];
    return 1;
}

static int b27c_backdrop_kind_bounce(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u, v1 = 0u;
    (void)address;
    if (!mmr_backdrop_kind_bounce(&k_guest, cpu->gpr[4], cpu->gpr[29], &v0, &v1))
        return 0;
    cpu->gpr[2] = v0;
    cpu->gpr[3] = v1;
    ++g_calls_b27c[B27C_BACKDROP_KIND_BOUNCE];
    return 1;
}

static int b27c_player_circuit_open(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    if (!mmr_player_circuit_open(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[29], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b27c[B27C_PLAYER_CIRCUIT_OPEN];
    return 1;
}

static int b27c_overlay_switch_allowed(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    if (!mmr_overlay_switch_allowed(&k_guest, cpu->gpr[4], cpu->gpr[29], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b27c[B27C_OVERLAY_SWITCH_ALLOWED];
    return 1;
}

static int b27c_record16_clear(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    if (!mmr_record16_clear(&k_guest, cpu->gpr[4]))
        return 0;
    ++g_calls_b27c[B27C_RECORD16_CLEAR];
    return 1;
}

static int b27c_race_obj_type1_slot0(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    if (!mmr_race_obj_type1_slot0(&k_guest, cpu->gpr[4], cpu->gpr[29], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b27c[B27C_RACE_OBJ_TYPE1_SLOT0];
    return 1;
}

/* batch 28 28a: three EXE functions. PlayerLevelSingle (jal from PlayerLevelsSet 0x80042118, which returns at once) leaves v0 = the level and v1; ProfileFeatureEarned (eight jal sites, each followed by
 * andi v0,v0,0xFF) leaves v0 = 0 / 1; CheatCodeDetector (jal at 0x80047560, a0 = 0) leaves no result. Declines (the original runs): an unaligned sp, an odd cheat code halfword, a frame touching a cell the
 * function reads or writes (the pad tables for the detector). */
enum { B28A_PLAYER_LEVEL_SINGLE, B28A_PROFILE_FEATURE_EARNED, B28A_CHEAT_CODE_DETECTOR, B28A_COUNT };
static uint64_t g_calls_b28a[B28A_COUNT];
static const char* const k_b28a_names[B28A_COUNT] = {"player_level_single", "profile_feature_earned", "cheat_code_detector"};

static int b28a_player_level_single(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u, v1 = 0u;
    (void)address;
    if (!mmr_player_level_single(&k_guest, cpu->gpr[29], &v0, &v1))
        return 0;
    cpu->gpr[2] = v0;
    cpu->gpr[3] = v1;
    ++g_calls_b28a[B28A_PLAYER_LEVEL_SINGLE];
    return 1;
}

static int b28a_profile_feature_earned(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    if (!mmr_profile_feature_earned(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[29], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b28a[B28A_PROFILE_FEATURE_EARNED];
    return 1;
}

static int b28a_cheat_code_detector(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    if (!mmr_cheat_code_detector(&k_guest, cpu->gpr[4], cpu->gpr[29]))
        return 0;
    ++g_calls_b28a[B28A_CHEAT_CODE_DETECTOR];
    return 1;
}

/* batch 28 28b: four EXE functions and one GAME.BIN function. ModelInstanceCopy (jal from GhostLapDone, which reloads every register it uses) leaves no result; VibrationInit (two jal sites) none;
 * PadPortLabelByPort (thirteen jal sites) leaves v0 = the label buffer 0x800765D0; CodeJumpsRelocate (two jal sites of ObjectModulesHook) leaves v0 = 0; HudNop (jal from RaceViewDraw) changes
 * nothing. Declines (the original runs): an unaligned sp / instance / node / word, a frame touching a cell the function reads or writes, the original's `break`, an unknown jump table target, an
 * overflowing add / addi. */
enum { B28B_MODEL_INSTANCE_COPY, B28B_VIBRATION_INIT, B28B_PAD_PORT_LABEL_BY_PORT, B28B_CODE_JUMPS_RELOCATE, B28B_HUD_NOP, B28B_COUNT };
static uint64_t g_calls_b28b[B28B_COUNT];
static const char* const k_b28b_names[B28B_COUNT] = {"model_instance_copy", "vibration_init", "pad_port_label_by_port", "code_jumps_relocate", "hud_nop"};

static int b28b_model_instance_copy(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    if (!mmr_model_instance_copy(&k_guest, cpu->gpr[4], cpu->gpr[5]))
        return 0;
    ++g_calls_b28b[B28B_MODEL_INSTANCE_COPY];
    return 1;
}

static int b28b_vibration_init(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    if (!mmr_vibration_init(&k_guest, cpu->gpr[29]))
        return 0;
    ++g_calls_b28b[B28B_VIBRATION_INIT];
    return 1;
}

static int b28b_pad_port_label_by_port(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    if (!mmr_pad_port_label_by_port(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[29], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b28b[B28B_PAD_PORT_LABEL_BY_PORT];
    return 1;
}

static int b28b_code_jumps_relocate(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    if (!mmr_code_jumps_relocate(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b28b[B28B_CODE_JUMPS_RELOCATE];
    return 1;
}

static int b28b_hud_nop(struct CPUState* cpu, uint32_t address)
{
    (void)cpu;
    (void)address;
    if (!mmr_hud_nop(&k_guest))
        return 0;
    ++g_calls_b28b[B28B_HUD_NOP];
    return 1;
}

/* batch 28 28c: EXE CellPolysCollect, the one jal site in CircuitBlockDraw (a0 = the block, a1 = the row offset, a2 = the visible list output pointer, a3 = the point count; t9 is the caller's, which the original may
 * leave unset). It sets no register: v0 / v1 and the saved ones come back as they were and nothing else is read after the call. Declines (the original runs): see mmr_cell_polys_collect. */
enum { B28C_CELL_POLYS_COLLECT, B28C_COUNT };
static uint64_t g_calls_b28c[B28C_COUNT];
static const char* const k_b28c_names[B28C_COUNT] = {"cell_polys_collect"};

static int b28c_cell_polys_collect(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    if (!mmr_cell_polys_collect(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], cpu->gpr[25]))
        return 0;
    ++g_calls_b28c[B28C_CELL_POLYS_COLLECT];
    return 1;
}

static void register_batch28c(void)
{
    int i;
    for (i = 0; i < B28C_COUNT; ++i)
        g_calls_b28c[i] = 0;
}

/* batch 29 29a: GAME.BIN RacerProbeSegments, the one jal site in RacerUpdate (0x80098384, a0 = the racer, a0 set in its delay slot). The caller reads nothing of the call (the next jal sets a0 in its delay slot; a1 = s1
 * is the caller's, and HI / LO are not read); the adapter gives back v0 / v1 as the original leaves them (the last sum of the points, the z offset) and nothing else. Declines (the original runs): PGXP on, an unaligned
 * sp or racer, a racer or the sine table touching the frame at sp - 88 (see mmr_racer_probe_segments). */
enum { B29A_RACER_PROBE_SEGMENTS, B29A_COUNT };
static uint64_t g_calls_b29a[B29A_COUNT];
static const char* const k_b29a_names[B29A_COUNT] = {"racer_probe_segments"};

static int b29a_racer_probe_segments(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u, v1 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_racer_probe_segments(&k_guest, cpu->gpr[4], cpu->gpr[29], &v0, &v1))
        return 0;
    cpu->gpr[2] = v0;
    cpu->gpr[3] = v1;
    ++g_calls_b29a[B29A_RACER_PROBE_SEGMENTS];
    return 1;
}

static void register_batch29a(void)
{
    int i;
    for (i = 0; i < B29A_COUNT; ++i)
        g_calls_b29a[i] = 0;
}

/* batch 29 29b: GAME.BIN HudTargetMarkers, the one jal site in RaceDraw (0x800A41DC, a nop in the delay slot; no argument). The caller reads nothing of the call: the next jal (RaceViewDraw 0x80099A00) loads what it needs itself, and the
 * callee-saved registers (s0 .. s7, fp, ra, gp) come back as the original reloads them from its frame and from SpriteQuadBuild's saves (the C writes the ten saves for real and reloads them, so a clobbered frame gives the original's values); v0 is 0 as the original leaves it.
 * Declines (the original runs): see mmr_hud_target_markers (an unaligned sp, an access the original would fault on, more than 16 loop turns, a callee that declines). No GTE: PGXP and ws_cull do not matter. */
enum { B29B_HUD_TARGET_MARKERS, B29B_COUNT };
static uint64_t g_calls_b29b[B29B_COUNT];
static const char* const k_b29b_names[B29B_COUNT] = {"hud_target_markers"};

static int b29b_hud_target_markers(struct CPUState* cpu, uint32_t address)
{
    uint32_t regs[11], i;
    (void)address;
    for (i = 0u; i < 8u; ++i)
        regs[i] = cpu->gpr[16u + i];
    regs[8] = cpu->gpr[30];
    regs[9] = cpu->gpr[31];
    regs[10] = cpu->gpr[28];
    if (!mmr_hud_target_markers(&k_guest, cpu->gpr[29], regs))
        return 0;
    for (i = 0u; i < 8u; ++i)
        cpu->gpr[16u + i] = regs[i];
    cpu->gpr[30] = regs[8];
    cpu->gpr[31] = regs[9];
    cpu->gpr[28] = regs[10];
    cpu->gpr[2] = 0u;
    ++g_calls_b29b[B29B_HUD_TARGET_MARKERS];
    return 1;
}

static void register_batch29b(void)
{
    int i;
    for (i = 0; i < B29B_COUNT; ++i)
        g_calls_b29b[i] = 0;
}

/* batch 29 29c: EXE SheetDrawSimple, the one jal site in SheetsDraw (0x800245B0, a0 = the sheet record, set in the delay slot). The caller reads only v0 of the call (SheetsDraw returns it); v1, a1 .. a3, t0 .. t9 and HI / LO are
 * read by no one and the saved registers come back from the original's frame as they were, so the adapter sets v0 (the packet count word 0x80068B00 as the original leaves it) and nothing else. Declines (the original runs):
 * PGXP on or the widescreen cull engaged (the twelve sxy_read_sites inside it; checked at the first GTE instruction), an unaligned sp, an access the original would fault on, one touching the dead register saves, an overflowing
 * add / addi / sub, a table entry that is none of the eight, more than 400000 loop turns, more stores than the undo log holds (see mmr_sheet_draw_simple). */
enum { B29C_SHEET_DRAW_SIMPLE, B29C_COUNT };
static uint64_t g_calls_b29c[B29C_COUNT];
static const char* const k_b29c_names[B29C_COUNT] = {"sheet_draw_simple"};

static int b29c_sheet_draw_simple(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;                                  /* its GTE hooks need the CPU, whatever ran before */
    if (!mmr_sheet_draw_simple(&k_guest, cpu->gpr[29], cpu->gpr[4], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b29c[B29C_SHEET_DRAW_SIMPLE];
    return 1;
}

static void register_batch29c(void)
{
    int i;
    for (i = 0; i < B29C_COUNT; ++i)
        g_calls_b29c[i] = 0;
}

/* batch 30 30a: TOURNSEL.BIN TournselConfirmIconsDraw, the one jal site in the tournament select draw (0x80085AF8; a0 = x and a1 = y as sign-extended halves, a2 = the colour pointer, set in the delay slot `addu a2,s4,zero`). The caller
 * reads nothing of the call: the next instruction is a jal whose delay slot sets a0, v0 / v1 / a1 .. a3 / t0 .. t9 and HI / LO are dead, and s0 .. s4 / ra come back from the original's frame as they were; the adapter sets v0 = 0
 * (the original leaves 0 on every path). Declines (the original runs): an unaligned sp, an access the original would fault on, one touching the frames at sp - 104 .. sp - 1, a SpriteDraw2D that declines (see
 * mmr_tournsel_confirm_icons_draw). The 4-word guard keeps the row off every other overlay that is resident at 0x80085728 (GAME.BIN holds a data table there). */
enum { B30A_TOURNSEL_CONFIRM_ICONS_DRAW, B30A_COUNT };
static uint64_t g_calls_b30a[B30A_COUNT];
static const char* const k_b30a_names[B30A_COUNT] = {"tournsel_confirm_icons_draw"};

static int b30a_tournsel_confirm_icons_draw(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    if (!mmr_tournsel_confirm_icons_draw(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b30a[B30A_TOURNSEL_CONFIRM_ICONS_DRAW];
    return 1;
}

static void register_batch30a(void)
{
    int i;
    for (i = 0; i < B30A_COUNT; ++i)
        g_calls_b30a[i] = 0;
}

/* batch 30 30b: EXE SheetDrawCells, the one jal site in SheetDrawView (0x8001CF74: a0 = the sheet record, a1 = 0, a3 = the corner count (3 .. 12), a2 = 0 set in the delay slot). The caller reads only v0 and v1 (SheetDrawView returns them
 * to SheetsDraw); a1 .. a3, t0 .. t9 and HI / LO are read by no one and the saved registers come back from the original's frame as they were, so the adapter sets v0 and v1 and nothing else. v0 goes in as well: an early exit (no polygon row)
 * leaves the caller's v0, and the original can read t9 before it writes it (every corner on the lowest second word with a first word >= 0x7FFF0000). Declines (the original runs): PGXP on or the widescreen cull engaged (the twelve
 * sxy_read_sites inside it; checked at the first GTE instruction), an unaligned sp, an access the original would fault on, one touching the dead register saves, an overflowing add / addi / sub, a table entry that is none of the eight, more
 * than 400000 loop turns, more stores than the undo log holds (see mmr_sheet_draw_cells). */
enum { B30B_SHEET_DRAW_CELLS, B30B_COUNT };
static uint64_t g_calls_b30b[B30B_COUNT];
static const char* const k_b30b_names[B30B_COUNT] = {"sheet_draw_cells"};

static int b30b_sheet_draw_cells(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = cpu->gpr[2], v1 = 0u;
    (void)address;
    g_b10_cpu = cpu;                                  /* its GTE hooks need the CPU, whatever ran before */
    if (!mmr_sheet_draw_cells(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[7], cpu->gpr[25], &v0, &v1))
        return 0;
    cpu->gpr[2] = v0;
    cpu->gpr[3] = v1;
    ++g_calls_b30b[B30B_SHEET_DRAW_CELLS];
    return 1;
}

static void register_batch30b(void)
{
    int i;
    for (i = 0; i < B30B_COUNT; ++i)
        g_calls_b30b[i] = 0;
}

/* batch 30 30c: EXE MeshDraw, the one jal site in NodeDraw's mesh node (0x80026BBC: a0 = the first record of the model's list, a1 = the flag word & 0x3F, set in the delay slot, a2 / a3 = the signed bias and shade bytes). The original saves v0, v1, s0 .. s7,
 * gp, fp and ra in its frame and gives them back; the code after the call writes v0 first and returns, so no register of the call is read (livecheck30c.py: only v1, which MeshDraw restores) and the adapter sets none; HI / LO are not used.
 * t9 goes in: kind 7 reads it before it writes it. Declines (the original runs): PGXP on or the widescreen cull engaged (the three sxy_read_sites inside it; checked at the first GTE instruction), an unaligned sp, an access the original would fault on,
 * one touching the dead register saves, an overflowing add / addi / sub, a kind that is none of the sixteen drawn ones or a `break`, more than 400000 loop turns, more stores than the undo log holds (see mmr_mesh_draw). */
enum { B30C_MESH_DRAW, B30C_COUNT };
static uint64_t g_calls_b30c[B30C_COUNT];
static const char* const k_b30c_names[B30C_COUNT] = {"mesh_draw"};

static int b30c_mesh_draw(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    g_b10_cpu = cpu;                                  /* its GTE hooks need the CPU, whatever ran before */
    if (!mmr_mesh_draw(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], cpu->gpr[25]))
        return 0;
    ++g_calls_b30c[B30C_MESH_DRAW];
    return 1;
}

static void register_batch30c(void)
{
    int i;
    for (i = 0; i < B30C_COUNT; ++i)
        g_calls_b30c[i] = 0;
}

/* batch 31 31a: SheetDrawView (the one jal site in SheetsDraw, 0x800245C0: a0 = the sheet record) and ProfileApplyFeatures (jal from 0x80042200 and, in FRONTEND.BIN, 0x8008C7D8: a0 = the slot code). SheetsDraw returns the v0 / v1 of its call, so the adapter
 * sets both; the original gives back a0, s0 .. s3, gp, fp, ra and sp, so nothing else is written. The three `cfc2` of SheetDrawView (OFX, OFY, H: the raw words 24 / 25, the helper read of 26) are read here and handed to the C. ProfileApplyFeatures'
 * callers overwrite v0 and read none of the other caller-saved registers, so it sets v0 and v1 only. Declines (the original runs): see mmr_sheet_draw_view and mmr_profile_apply_features. */
enum { B31A_SHEET_DRAW_VIEW, B31A_PROFILE_APPLY_FEATURES, B31A_COUNT };
static uint64_t g_calls_b31a[B31A_COUNT];
static const char* const k_b31a_names[B31A_COUNT] = {"sheet_draw_view", "profile_apply_features"};

static int b31a_sheet_draw_view(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u, v1 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_sheet_draw_view(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gte_ctrl[24], cpu->gte_ctrl[25], gte_read_ctrl(cpu, 26), &v0, &v1))
        return 0;
    cpu->gpr[2] = v0;
    cpu->gpr[3] = v1;
    ++g_calls_b31a[B31A_SHEET_DRAW_VIEW];
    return 1;
}

static int b31a_profile_apply_features(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u, v1 = 0u;
    (void)address;
    if (!mmr_profile_apply_features(&k_guest, cpu->gpr[4], cpu->gpr[29], &v0, &v1))
        return 0;
    cpu->gpr[2] = v0;
    cpu->gpr[3] = v1;
    ++g_calls_b31a[B31A_PROFILE_APPLY_FEATURES];
    return 1;
}

/* batch 31 31b: CircuitBlockDraw (the one jal site, 0x80027D14 in the circuit draw loop: a0 = the block record) and ObjectModulesHook (GAME.BIN, the one jal site 0x800A2FCC, no argument). The circuit draw loop's caller reads v0 / v1 of the call
 * (its own return registers), so CircuitBlockDraw's adapter sets both; the original gives back a0, s0 .. s3, s6, gp, fp, ra and sp. ObjectModulesHook's caller reads nothing of the call: no register is set. Declines (the original runs): see
 * mmr_circuit_block_draw and mmr_object_modules_hook. */
enum { B31B_CIRCUIT_BLOCK_DRAW, B31B_OBJECT_MODULES_HOOK, B31B_COUNT };
static uint64_t g_calls_b31b[B31B_COUNT];
static const char* const k_b31b_names[B31B_COUNT] = {"circuit_block_draw", "object_modules_hook"};

static int b31b_circuit_block_draw(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u, v1 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_circuit_block_draw(&k_guest, cpu->gpr[29], cpu->gpr[4], &v0, &v1))
        return 0;
    cpu->gpr[2] = v0;
    cpu->gpr[3] = v1;
    ++g_calls_b31b[B31B_CIRCUIT_BLOCK_DRAW];
    return 1;
}

static int b31b_object_modules_hook(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    if (!mmr_object_modules_hook(&k_guest, cpu->gpr[29]))
        return 0;
    ++g_calls_b31b[B31B_OBJECT_MODULES_HOOK];
    return 1;
}

/* batch 31 31c: EXE NodeDraw, entered only by jalr from NodeTreeWalk (0x8004A740: a0 = the node, the callback). NodeTreeWalk reads v0 & 0xFF after the call and nothing else (its code at 0x8004A748 .. 0x8004A778, DecompBatch31c.test_callers: v0 only, s0 / s1 / ra come back from the stack; HI / LO read by no one); the original gives back s0, s1, ra and sp, so the adapter
 * sets v0 only (0 = not drawn, 1 = drawn). Declines (the original runs): see mmr_node_draw. */
enum { B31C_NODE_DRAW, B31C_COUNT };
static uint64_t g_calls_b31c[B31C_COUNT];
static const char* const k_b31c_names[B31C_COUNT] = {"node_draw"};

static int b31c_node_draw(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;                                  /* its GTE hooks need the CPU, whatever ran before */
    if (!mmr_node_draw(&k_guest, cpu->gpr[29], cpu->gpr[4], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b31c[B31C_NODE_DRAW];
    return 1;
}

/* batch 32 32a: EXE SheetsDraw (the one jal site 0x800272E8) and CircuitDrawVisible (the one jal site 0x800272F0), both without argument. The code after each call reads no register of the call (livecheck32a.py: only a0 .. a3 as the
 * arguments of the next jal, which sets them first; HI / LO read by no one), so the adapters set none: the original gives back s0 .. s3 (s5), ra and sp. SheetsDraw hands the three GTE control words SheetDrawView saves and restores (OFX, OFY raw,
 * H sign-extended: the helper read) to the C, which calls it for each sheet (the call puts them back, so they are the same for every sheet). Declines (the original runs): see mmr_sheets_draw and mmr_circuit_draw_visible. */
enum { B32A_SHEETS_DRAW, B32A_CIRCUIT_DRAW_VISIBLE, B32A_COUNT };
static uint64_t g_calls_b32a[B32A_COUNT];
static const char* const k_b32a_names[B32A_COUNT] = {"sheets_draw", "circuit_draw_visible"};

/* Another mod watches the game's own code at some places (mmr_hd_areas.c: the entry of the tile upload; mmr_widescreen.c: one instruction
 * of SheetsDraw, one of FrameFlip). The C does not run those hooks: while one is active the original runs, or the HD textures and the
 * 16:9 picture are lost. */
static int b32a_sheets_draw(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    if (psx_mod_instruction_range_has_hook(0x800243BCu, 0x800245F4u))
        return 0;
    g_b10_cpu = cpu;                                  /* its GTE hooks need the CPU, whatever ran before */
    if (!mmr_sheets_draw(&k_guest, cpu->gpr[29], cpu->gte_ctrl[24], cpu->gte_ctrl[25], gte_read_ctrl(cpu, 26)))
        return 0;
    ++g_calls_b32a[B32A_SHEETS_DRAW];
    return 1;
}

static int b32a_circuit_draw_visible(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_circuit_draw_visible(&k_guest, cpu->gpr[29]))
        return 0;
    ++g_calls_b32a[B32A_CIRCUIT_DRAW_VISIBLE];
    return 1;
}

static void register_batch32a(void)
{
    int i;
    for (i = 0; i < B32A_COUNT; ++i)
        g_calls_b32a[i] = 0;
}

/* batch 33 33a: RacerSizeSet (jal sites 0x800A33E8, 0x800AEA90, 0x800AEB10, 0x800AF81C in GAME.BIN, 0x800C24D0 in PRERACE.BIN: a0 = racer, a1 = size; the code after the call reads only v0 (and the tail-call site a v1 that the scan flags at a jr ra, a conservative false positive); the original gives back s0, s1, ra and sp),
 * EaseCurve (jal 0x8003D3E0: a0 = t, a1 = curve; the caller reads v0; Sqrt leaves LZCS / LZCR set, handed to the GTE by the C through the hooks), RacerGravity (GAME.BIN, jal 0x8008EC88: a0 = racer; no register of the call is read; v0 = 1 or 8 is set as the original leaves it) and
 * RaceSettingsFeatureScale (GAME.BIN jal 0x800A3338, no argument and no register read after it: the callees that follow, 0x80093C34 / 0x80038750 / 0x800945F0, load a0 first and never read a1 .. a3 before setting them). livecheck33a.py / hilo33a.py / tabscan33a.py: no HI / LO read, no j, table word or lui pair. Declines: see mmr_racer_size_set and the three others. */
enum { B33A_RACER_SIZE_SET, B33A_EASE_CURVE, B33A_RACER_GRAVITY, B33A_RACE_SETTINGS_FEATURE_SCALE, B33A_COUNT };
static uint64_t g_calls_b33a[B33A_COUNT];
static const char* const k_b33a_names[B33A_COUNT] = {"racer_size_set", "ease_curve", "racer_gravity", "race_settings_feature_scale"};

static int b33a_racer_size_set(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    if (!mmr_racer_size_set(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b33a[B33A_RACER_SIZE_SET];
    return 1;
}

static int b33a_ease_curve(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;                                  /* the Sqrt of the original sets LZCS / LZCR: its GTE hook needs the CPU */
    if (!mmr_ease_curve(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b33a[B33A_EASE_CURVE];
    return 1;
}

static int b33a_racer_gravity(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    if (!mmr_racer_gravity(&k_guest, cpu->gpr[29], cpu->gpr[4], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b33a[B33A_RACER_GRAVITY];
    return 1;
}

static int b33a_race_settings_feature_scale(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    if (!mmr_race_settings_feature_scale(&k_guest, cpu->gpr[29]))
        return 0;
    ++g_calls_b33a[B33A_RACE_SETTINGS_FEATURE_SCALE];
    return 1;
}

static void register_batch33a(void)
{
    int i;
    for (i = 0; i < B33A_COUNT; ++i)
        g_calls_b33a[i] = 0;
}


/* Batch 33 33b: EXE CameraPresetSetTarget (0x800228F4) and RacerSetPosition (0x80034B88), the C callee-calling versions of the originals. Every jal site (checked): the code after each call reads v0 / v1 only (the tail callers hand them on) or
 * a register it sets itself (the a2 / a3 the next call is given are false hits: the callees read fewer arguments or write a3 first). Neither function writes a register other than v0 that a caller keeps: the originals give back s0 .. s6, ra and sp. */
enum { B33B_CAMERA_PRESET_SET_TARGET, B33B_RACER_SET_POSITION, B33B_COUNT };
static uint64_t g_calls_b33b[B33B_COUNT];
static const char* const k_b33b_names[B33B_COUNT] = {"camera_preset_set_target", "racer_set_position"};

static int b33b_camera_preset_set_target(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = cpu->gpr[2];
    (void)address;
    g_b10_cpu = cpu;                                  /* Sqrt sets LZCS / LZCR through the GTE hooks */
    if (!mmr_camera_preset_set_target(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b33b[B33B_CAMERA_PRESET_SET_TARGET];
    return 1;
}

static int b33b_racer_set_position(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = cpu->gpr[2];
    (void)address;
    g_b10_cpu = cpu;                                  /* RacerDistancesAll calls Sqrt */
    if (!mmr_racer_set_position(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b33b[B33B_RACER_SET_POSITION];
    return 1;
}

static void register_batch33b(void)
{
    int i;
    for (i = 0; i < B33B_COUNT; ++i)
        g_calls_b33b[i] = 0;
}


/* batch 33 33c: EXE CameraPoseBuild (three jal sites, a0 = out, a1 = pose; v0 is dead) and RacerCountdownRev (one jal site, a0 = racer; v1 is set where the original sets it, see the header). Declines (the original runs): see mmr_camera_pose_build and
 * mmr_racer_countdown_rev. */
enum { B33C_CAMERA_POSE_BUILD, B33C_RACER_COUNTDOWN_REV, B33C_COUNT };
static uint64_t g_calls_b33c[B33C_COUNT];
static const char* const k_b33c_names[B33C_COUNT] = {"camera_pose_build", "racer_countdown_rev"};

static int b33c_camera_pose_build(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;                                  /* MatrixMul's GTE hooks need the CPU, whatever ran before */
    if (!mmr_camera_pose_build(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b33c[B33C_CAMERA_POSE_BUILD];
    return 1;
}

static int b33c_racer_countdown_rev(struct CPUState* cpu, uint32_t address)
{
    uint32_t v1 = 0u;
    int v1_set = 0;
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_racer_countdown_rev(&k_guest, cpu->gpr[29], cpu->gpr[4], &v1, &v1_set))
        return 0;
    if (v1_set)
        cpu->gpr[3] = v1;
    ++g_calls_b33c[B33C_RACER_COUNTDOWN_REV];
    return 1;
}

static void register_batch33c(void)
{
    int i;
    for (i = 0; i < B33C_COUNT; ++i)
        g_calls_b33c[i] = 0;
}
/* batch 34 34a: PathYawPitchGet (a0 = state, a1 = out, a2 = angle triple), PathMarkValuesGet (a0 = state, a1 = out vector, a2 = flags), ZoneFormationPoint (a0 = out, a1 = marker or 0, a2 = zOffset, a3 = slot). See the header of the batch for the callers. */
enum { B34A_PATH_YAW_PITCH_GET, B34A_PATH_MARK_VALUES_GET, B34A_ZONE_FORMATION_POINT, B34A_COUNT };
static uint64_t g_calls_b34a[B34A_COUNT];
static const char* const k_b34a_names[B34A_COUNT] = {"path_yaw_pitch_get", "path_mark_values_get", "zone_formation_point"};

static int b34a_path_yaw_pitch_get(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;                                  /* the Sqrt of the original sets LZCS / LZCR: its GTE hook needs the CPU */
    if (!mmr_path_yaw_pitch_get(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b34a[B34A_PATH_YAW_PITCH_GET];
    return 1;
}

static int b34a_path_mark_values_get(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    if (!mmr_path_mark_values_get(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b34a[B34A_PATH_MARK_VALUES_GET];
    return 1;
}

static int b34a_zone_formation_point(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;                                  /* MatrixApply's GTE hooks need the CPU, whatever ran before */
    if (!mmr_zone_formation_point(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b34a[B34A_ZONE_FORMATION_POINT];
    return 1;
}

static void register_batch34a(void)
{
    int i;
    for (i = 0; i < B34A_COUNT; ++i)
        g_calls_b34a[i] = 0;
}
/* batch 34 34b: LoadProgress, TransitionBarsDraw (EXE) and RacerYawSpinStep (GAME.BIN, no caller). Callers checked (jal, jalr, j, table words, lui pairs): see the header. Each adapter sets v0 only. */
enum { B34B_LOAD_PROGRESS, B34B_TRANSITION_BARS_DRAW, B34B_RACER_YAW_SPIN_STEP, B34B_COUNT };
static uint64_t g_calls_b34b[B34B_COUNT];
static const char* const k_b34b_names[B34B_COUNT] = {"load_progress", "transition_bars_draw", "racer_yaw_spin_step"};

static int b34b_load_progress(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    if (!mmr_load_progress(&k_guest, cpu->gpr[29], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b34b[B34B_LOAD_PROGRESS];
    return 1;
}

static int b34b_transition_bars_draw(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    if (!mmr_transition_bars_draw(&k_guest, cpu->gpr[29], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b34b[B34B_TRANSITION_BARS_DRAW];
    return 1;
}

static int b34b_racer_yaw_spin_step(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    if (!mmr_racer_yaw_spin_step(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b34b[B34B_RACER_YAW_SPIN_STEP];
    return 1;
}

static void register_batch34b(void)
{
    int i;
    for (i = 0; i < B34B_COUNT; ++i)
        g_calls_b34b[i] = 0;
}
/* batch 35 35a: ArcFlightInit and ObjKind44SlotDraw (GAME.BIN, jal only; callers checked, see the header). Each adapter sets v0 only. */
enum { B35A_ARC_FLIGHT_INIT, B35A_OBJ_KIND44_SLOT_DRAW, B35A_COUNT };
static uint64_t g_calls_b35a[B35A_COUNT];
static const char* const k_b35a_names[B35A_COUNT] = {"arc_flight_init", "obj_kind44_slot_draw"};

static int b35a_arc_flight_init(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    if (!mmr_arc_flight_init(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b35a[B35A_ARC_FLIGHT_INIT];
    return 1;
}

static int b35a_obj_kind44_slot_draw(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = cpu->gpr[2];
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_obj_kind44_slot_draw(&k_guest, cpu->gpr[29], cpu->gpr[4], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b35a[B35A_OBJ_KIND44_SLOT_DRAW];
    return 1;
}

static void register_batch35a(void)
{
    int i;
    for (i = 0; i < B35A_COUNT; ++i)
        g_calls_b35a[i] = 0;
}
/* batch 35 35b: DustEffectStart, EffectDiscDraw and SplashEffectDraw (GAME.BIN effect callbacks, entered by jalr). Callers checked: see the header. Each adapter sets v0 only. */
enum { B35B_DUST_EFFECT_START, B35B_EFFECT_DISC_DRAW, B35B_SPLASH_EFFECT_DRAW, B35B_COUNT };
static uint64_t g_calls_b35b[B35B_COUNT];
static const char* const k_b35b_names[B35B_COUNT] = {"dust_effect_start", "effect_disc_draw", "splash_effect_draw"};

static int b35b_dust_effect_start(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_dust_effect_start(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b35b[B35B_DUST_EFFECT_START];
    return 1;
}

static int b35b_effect_disc_draw(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_effect_disc_draw(&k_guest, cpu->gpr[29], cpu->gpr[5], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b35b[B35B_EFFECT_DISC_DRAW];
    return 1;
}

static int b35b_splash_effect_draw(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_splash_effect_draw(&k_guest, cpu->gpr[29], cpu->gpr[5], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b35b[B35B_SPLASH_EFFECT_DRAW];
    return 1;
}

static void register_batch35b(void)
{
    int i;
    for (i = 0; i < B35B_COUNT; ++i)
        g_calls_b35b[i] = 0;
}
enum { B36A_REENTRY_AURA_EFFECT_DRAW, B36A_RACER_GAUGE_RING_DRAW, B36A_ATTACK_INDICATOR_A_DRAW, B36A_COUNT };
static uint64_t g_calls_b36a[B36A_COUNT];
static const char* const k_b36a_names[B36A_COUNT] = {"reentry_aura_effect_draw", "racer_gauge_ring_draw", "attack_indicator_a_draw"};

static int b36a_reentry_aura_effect_draw(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_reentry_aura_effect_draw(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b36a[B36A_REENTRY_AURA_EFFECT_DRAW];
    return 1;
}

static int b36a_racer_gauge_ring_draw(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_racer_gauge_ring_draw(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b36a[B36A_RACER_GAUGE_RING_DRAW];
    return 1;
}

static int b36a_attack_indicator_a_draw(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_attack_indicator_a_draw(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b36a[B36A_ATTACK_INDICATOR_A_DRAW];
    return 1;
}

static void register_batch36a(void)
{
    int i;
    for (i = 0; i < B36A_COUNT; ++i)
        g_calls_b36a[i] = 0;
}
/* batch 36 36b: RacersSortByDistanceFrom, AttackTargets (GAME.BIN, jal) and ObjKind8Tick (GAME.BIN, jalr). Callers checked: see the header. Each adapter sets v0 only. */
enum { B36B_RACERS_SORT_BY_DISTANCE_FROM, B36B_ATTACK_TARGETS, B36B_OBJ_KIND8_TICK, B36B_COUNT };
static uint64_t g_calls_b36b[B36B_COUNT];
static const char* const k_b36b_names[B36B_COUNT] = {"racers_sort_by_distance_from", "attack_targets", "obj_kind8_tick"};

static int b36b_racers_sort_by_distance_from(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    if (!mmr_racers_sort_by_distance_from(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b36b[B36B_RACERS_SORT_BY_DISTANCE_FROM];
    return 1;
}

static int b36b_attack_targets(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    if (!mmr_attack_targets(&k_guest, cpu->gpr[29], cpu->gpr[4], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b36b[B36B_ATTACK_TARGETS];
    return 1;
}

static int b36b_obj_kind8_tick(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    if (!mmr_obj_kind8_tick(&k_guest, cpu->gpr[29], cpu->gpr[4], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b36b[B36B_OBJ_KIND8_TICK];
    return 1;
}

static void register_batch36b(void)
{
    int i;
    for (i = 0; i < B36B_COUNT; ++i)
        g_calls_b36b[i] = 0;
}
/* batch 37 37a: AttackIndicatorBDraw, Effect64Draw, Effect67Draw (GAME.BIN, jalr through the effect draw tables). Callers checked: see the header. Each adapter sets v0 only. */
enum { B37A_ATTACK_INDICATOR_B_DRAW, B37A_EFFECT64_DRAW, B37A_EFFECT67_DRAW, B37A_COUNT };
static uint64_t g_calls_b37a[B37A_COUNT];
static const char* const k_b37a_names[B37A_COUNT] = {"attack_indicator_b_draw", "effect64_draw", "effect67_draw"};

static int b37a_attack_indicator_b_draw(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_attack_indicator_b_draw(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b37a[B37A_ATTACK_INDICATOR_B_DRAW];
    return 1;
}

static int b37a_effect64_draw(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_effect64_draw(&k_guest, cpu->gpr[29], cpu->gpr[5], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b37a[B37A_EFFECT64_DRAW];
    return 1;
}

static int b37a_effect67_draw(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_effect67_draw(&k_guest, cpu->gpr[29], cpu->gpr[5], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b37a[B37A_EFFECT67_DRAW];
    return 1;
}

static void register_batch37a(void)
{
    int i;
    for (i = 0; i < B37A_COUNT; ++i)
        g_calls_b37a[i] = 0;
}
/* batch 37 37b: Effect5Draw (jalr), SegmentVsBox and PickupsDraw (jal), all GAME.BIN. Callers checked: see the header. Each adapter sets v0 only. */
enum { B37B_EFFECT5_DRAW, B37B_SEGMENT_VS_BOX, B37B_PICKUPS_DRAW, B37B_COUNT };
static uint64_t g_calls_b37b[B37B_COUNT];
static const char* const k_b37b_names[B37B_COUNT] = {"effect5_draw", "segment_vs_box", "pickups_draw"};

static int b37b_effect5_draw(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_effect5_draw(&k_guest, cpu->gpr[29], cpu->gpr[5], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b37b[B37B_EFFECT5_DRAW];
    return 1;
}

static int b37b_segment_vs_box(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_segment_vs_box(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b37b[B37B_SEGMENT_VS_BOX];
    return 1;
}

static int b37b_pickups_draw(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_pickups_draw(&k_guest, cpu->gpr[29], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b37b[B37B_PICKUPS_DRAW];
    return 1;
}

static void register_batch37b(void)
{
    int i;
    for (i = 0; i < B37B_COUNT; ++i)
        g_calls_b37b[i] = 0;
}
/* batch 38 38a: three EXE functions (see the header). */
enum { B38A_RACER_MOVE_REL, B38A_PAD_MAPS_FOR_MENU, B38A_TRANSITION_DRAW, B38A_COUNT };
static uint64_t g_calls_b38a[B38A_COUNT];
static const char* const k_b38a_names[B38A_COUNT] = {"racer_move_rel", "pad_maps_for_menu", "transition_draw"};

static int b38a_racer_move_rel(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_racer_move_rel(&k_guest, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b38a[B38A_RACER_MOVE_REL];
    return 1;
}

static int b38a_pad_maps_for_menu(struct CPUState* cpu, uint32_t address)
{
    (void)address;
    cpu->gpr[2] = mmr_pad_maps_for_menu(&k_guest);
    ++g_calls_b38a[B38A_PAD_MAPS_FOR_MENU];
    return 1;
}

static int b38a_transition_draw(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    if (!mmr_transition_draw(&k_guest, cpu->gpr[29], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b38a[B38A_TRANSITION_DRAW];
    return 1;
}

static void register_batch38a(void)
{
    int i;
    for (i = 0; i < B38A_COUNT; ++i)
        g_calls_b38a[i] = 0;
}
/* batch 38 38b: CameraPathObjectPlace, ObjKind44Reset and ObjKind44Draw (GAME.BIN; callers: see the header). Each adapter sets v0 only. */
enum { B38B_CAMERA_PATH_OBJECT_PLACE, B38B_OBJ_KIND44_RESET, B38B_OBJ_KIND44_DRAW, B38B_COUNT };
static uint64_t g_calls_b38b[B38B_COUNT];
static const char* const k_b38b_names[B38B_COUNT] = {"camera_path_object_place", "obj_kind44_reset", "obj_kind44_draw"};

static int b38b_camera_path_object_place(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_camera_path_object_place(&k_guest, cpu->gpr[29], cpu->gpr[4], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b38b[B38B_CAMERA_PATH_OBJECT_PLACE];
    return 1;
}

static int b38b_obj_kind44_reset(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    if (!mmr_obj_kind44_reset(&k_guest, cpu->gpr[4], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b38b[B38B_OBJ_KIND44_RESET];
    return 1;
}

static int b38b_obj_kind44_draw(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = cpu;
    if (!mmr_obj_kind44_draw(&k_guest, cpu->gpr[29], cpu->gpr[4], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b38b[B38B_OBJ_KIND44_DRAW];
    return 1;
}

static void register_batch38b(void)
{
    int i;
    for (i = 0; i < B38B_COUNT; ++i)
        g_calls_b38b[i] = 0;
}
/* batch 39: functions that call guest code with no C version (MmrCalls). The frame is the one the original has at the call, so the callee finds
 * its stack arguments; the callee restores s0..s7 and sp itself. */
static struct CPUState* g_b39_cpu;
static uint32_t b39_call(uint32_t target, uint32_t site_ra, uint32_t sp, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3)
{
    struct CPUState* cpu = g_b39_cpu;
    const uint32_t saved_sp = cpu->gpr[29];
    cpu->gpr[4] = a0;
    cpu->gpr[5] = a1;
    cpu->gpr[6] = a2;
    cpu->gpr[7] = a3;
    cpu->gpr[29] = sp;
    func_override_guest_call(cpu, target, site_ra);
    mmr_take_interrupts(cpu, site_ra);
    cpu->gpr[29] = saved_sp;
    return cpu->gpr[2];
}
static const MmrCalls k_calls = {b39_call};

enum { B39_RAND_SIGNED, B39_RACER_SOUND_AT, B39_RACER_SOUND_AT_LOW, B39_RACER_LOOP_SOUND_START, B39_COUNT };
static uint64_t g_calls_b39[B39_COUNT];
static const char* const k_b39_names[B39_COUNT] = {"rand_signed", "racer_sound_at", "racer_sound_at_low", "racer_loop_sound_start"};

static int b39_rand_signed(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_rand_signed(&k_calls, cpu->gpr[29], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b39[B39_RAND_SIGNED];
    return 1;
}

static int b39_racer_sound_at(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_racer_sound_at(&k_guest, &k_calls, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b39[B39_RACER_SOUND_AT];
    return 1;
}

static int b39_racer_sound_at_low(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_racer_sound_at_low(&k_guest, &k_calls, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b39[B39_RACER_SOUND_AT_LOW];
    return 1;
}

static int b39_racer_loop_sound_start(struct CPUState* cpu, uint32_t address)
{
    uint32_t v0 = 0u;
    (void)address;
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_racer_loop_sound_start(&k_guest, &k_calls, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b39[B39_RACER_LOOP_SOUND_START];
    return 1;
}

static void register_batch39(void)
{
    int i;
    for (i = 0; i < B39_COUNT; ++i)
        g_calls_b39[i] = 0;
}
/* batch 39 39a: the GAME.BIN player state Enter handlers, (state id, player). One body; the argument is the row of b39a_states. v0 is what the
 * original leaves there. b39_call (above) runs the callees. */
#define B39A_COUNT MMR_B39A_STATES
static uint64_t g_calls_b39a[B39A_COUNT];
static const char* const k_b39a_names[B39A_COUNT] = {
    "state12_enter", "state13_enter", "state53_enter", "state21_enter", "state22_enter", "state24_enter", "state25_enter", "state26_enter",
    "state27_enter", "state28_enter", "state29_enter", "state30_enter", "state32_enter", "state34_enter", "state35_enter", "state31_enter",
    "state36_enter", "state38_enter", "state39_enter", "state40_enter", "state41_enter", "state42_enter", "state43_enter", "state44_enter",
    "state45_enter", "state48_enter", "state49_enter", "state54_enter", "state55_enter", "state46_enter", "state47_enter",
};

static int b39a_run(struct CPUState* cpu, uint32_t state)
{
    uint32_t v0 = 0u;
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b39a_enter(&k_guest, &k_calls, state, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b39a[state];
    return 1;
}

static void register_batch39a(void)
{
    int i;
    for (i = 0; i < B39A_COUNT; ++i)
        g_calls_b39a[i] = 0;
}
/* batch 39 39b: the particle start hooks (through b39_call). */
enum { B39B_PARTICLE_TYPE1_START, B39B_PARTICLE_TYPE15_START, B39B_PARTICLE_TYPE2_START, B39B_PARTICLE_TYPE4_START, B39B_PARTICLE_TYPE24_START, B39B_PARTICLE_TYPE32_START, B39B_PARTICLE_TYPE8_START, B39B_PARTICLE_TYPE10_START, B39B_PARTICLE_TYPE26_START, B39B_PARTICLE_TYPE27_START, B39B_PARTICLE_TYPE28_START, B39B_PARTICLE_TYPE16_START, B39B_PARTICLE_TYPE29_START, B39B_PARTICLE_TYPE11_START, B39B_PARTICLE_TYPE12_START, B39B_PARTICLE_TYPE30_START, B39B_PARTICLE_TYPE20_START, B39B_PARTICLE_TYPE18_START, B39B_PARTICLE_TYPE17_START, B39B_PARTICLE_TYPE25_START, B39B_COUNT };
static uint64_t g_calls_b39b[B39B_COUNT];
static const char* const k_b39b_names[B39B_COUNT] = {"particle_type1_start", "particle_type15_start", "particle_type2_start", "particle_type4_start", "particle_type24_start", "particle_type32_start", "particle_type8_start", "particle_type10_start", "particle_type26_start", "particle_type27_start", "particle_type28_start", "particle_type16_start", "particle_type29_start", "particle_type11_start", "particle_type12_start", "particle_type30_start", "particle_type20_start", "particle_type18_start", "particle_type17_start", "particle_type25_start"};

static int b39b_run(struct CPUState* cpu, int (*f)(const MmrGuest*, const MmrCalls*, uint32_t, uint32_t, uint32_t*), int counter)
{
    uint32_t v0 = 0u;
    g_b10_cpu = g_b39_cpu = cpu;
    if (!f(&k_guest, &k_calls, cpu->gpr[29], cpu->gpr[4], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b39b[counter];
    return 1;
}
static int b39b_particle_type1_start(struct CPUState* cpu, uint32_t address) { (void)address; return b39b_run(cpu, mmr_particle_type1_start, B39B_PARTICLE_TYPE1_START); }
static int b39b_particle_type15_start(struct CPUState* cpu, uint32_t address) { (void)address; return b39b_run(cpu, mmr_particle_type15_start, B39B_PARTICLE_TYPE15_START); }
static int b39b_particle_type2_start(struct CPUState* cpu, uint32_t address) { (void)address; return b39b_run(cpu, mmr_particle_type2_start, B39B_PARTICLE_TYPE2_START); }
static int b39b_particle_type4_start(struct CPUState* cpu, uint32_t address) { (void)address; return b39b_run(cpu, mmr_particle_type4_start, B39B_PARTICLE_TYPE4_START); }
static int b39b_particle_type24_start(struct CPUState* cpu, uint32_t address) { (void)address; return b39b_run(cpu, mmr_particle_type24_start, B39B_PARTICLE_TYPE24_START); }
static int b39b_particle_type32_start(struct CPUState* cpu, uint32_t address) { (void)address; return b39b_run(cpu, mmr_particle_type32_start, B39B_PARTICLE_TYPE32_START); }
static int b39b_particle_type8_start(struct CPUState* cpu, uint32_t address) { (void)address; return b39b_run(cpu, mmr_particle_type8_start, B39B_PARTICLE_TYPE8_START); }
static int b39b_particle_type10_start(struct CPUState* cpu, uint32_t address) { (void)address; return b39b_run(cpu, mmr_particle_type10_start, B39B_PARTICLE_TYPE10_START); }
static int b39b_particle_type26_start(struct CPUState* cpu, uint32_t address) { (void)address; return b39b_run(cpu, mmr_particle_type26_start, B39B_PARTICLE_TYPE26_START); }
static int b39b_particle_type27_start(struct CPUState* cpu, uint32_t address) { (void)address; return b39b_run(cpu, mmr_particle_type27_start, B39B_PARTICLE_TYPE27_START); }
static int b39b_particle_type28_start(struct CPUState* cpu, uint32_t address) { (void)address; return b39b_run(cpu, mmr_particle_type28_start, B39B_PARTICLE_TYPE28_START); }
static int b39b_particle_type16_start(struct CPUState* cpu, uint32_t address) { (void)address; return b39b_run(cpu, mmr_particle_type16_start, B39B_PARTICLE_TYPE16_START); }
static int b39b_particle_type29_start(struct CPUState* cpu, uint32_t address) { (void)address; return b39b_run(cpu, mmr_particle_type29_start, B39B_PARTICLE_TYPE29_START); }
static int b39b_particle_type11_start(struct CPUState* cpu, uint32_t address) { (void)address; return b39b_run(cpu, mmr_particle_type11_start, B39B_PARTICLE_TYPE11_START); }
static int b39b_particle_type12_start(struct CPUState* cpu, uint32_t address) { (void)address; return b39b_run(cpu, mmr_particle_type12_start, B39B_PARTICLE_TYPE12_START); }
static int b39b_particle_type30_start(struct CPUState* cpu, uint32_t address) { (void)address; return b39b_run(cpu, mmr_particle_type30_start, B39B_PARTICLE_TYPE30_START); }
static int b39b_particle_type20_start(struct CPUState* cpu, uint32_t address) { (void)address; return b39b_run(cpu, mmr_particle_type20_start, B39B_PARTICLE_TYPE20_START); }
static int b39b_particle_type18_start(struct CPUState* cpu, uint32_t address) { (void)address; return b39b_run(cpu, mmr_particle_type18_start, B39B_PARTICLE_TYPE18_START); }
static int b39b_particle_type17_start(struct CPUState* cpu, uint32_t address) { (void)address; return b39b_run(cpu, mmr_particle_type17_start, B39B_PARTICLE_TYPE17_START); }
static int b39b_particle_type25_start(struct CPUState* cpu, uint32_t address) { (void)address; return b39b_run(cpu, mmr_particle_type25_start, B39B_PARTICLE_TYPE25_START); }

static void register_batch39b(void)
{
    int i;
    for (i = 0; i < B39B_COUNT; ++i)
        g_calls_b39b[i] = 0;
}

/* batch 40 40a: particle update hooks, pause sounds, PowerUpNUse, race object hooks: one core entry (mmr_b40a), one row each. */
#define B40A_COUNT 39
static uint64_t g_calls_b40a[B40A_COUNT];
static const uint32_t k_b40a_functions[B40A_COUNT] = {
    0x8003E4FCu, 0x8003EEA8u, 0x80040704u, 0x800407C8u, 0x8004088Cu, 0x80040950u,
    0x80040A38u, 0x80040A70u, 0x80040B64u, 0x80040CD0u, 0x80040D54u, 0x80040E84u,
    0x80040EF4u, 0x80040F58u, 0x80040FB0u, 0x80041024u, 0x8004105Cu, 0x8004112Cu,
    0x800411E0u, 0x8009DE8Cu, 0x8009DED4u, 0x8009DF1Cu, 0x8009DF64u, 0x800AF864u,
    0x800AF90Cu, 0x800AF988u, 0x800AFA14u, 0x800AFA9Cu, 0x800BABE4u, 0x800BAE74u,
    0x800BAF68u, 0x800BAFECu, 0x800BB010u, 0x800BB11Cu, 0x800BB1C8u, 0x800BB20Cu,
    0x800BB370u, 0x800BB3ACu, 0x800BB504u,
};
static const char* const k_b40a_names[B40A_COUNT] = {
    "particle_type8_update", "particle_type16_update", "particle_type1_update",
    "particle_type2_update", "particle_type15_update", "particle_type4_update",
    "particle_type3_update", "particle_type24_update", "particle_type26_update",
    "particle_type10_update", "particle_type27_update", "particle_type29_update",
    "particle_type12_update", "particle_type13_update", "particle_type17_update",
    "particle_type18_update", "particle_type19_update", "particle_type21_update",
    "particle_type32_update", "pause_menu_sfx_move", "pause_menu_sfx_value",
    "pause_menu_sfx_select", "pause_menu_sfx_back", "powerup0_use",
    "powerup1_use", "powerup2_use", "powerup3_use",
    "powerup4_use", "race_obj_type5_draw", "race_obj_type1_draw",
    "race_obj_type1_slot8", "race_obj_type1_destroy", "race_obj_type2_slot0",
    "race_obj_type2_slot8", "race_obj_type2_destroy", "race_obj_type4_draw",
    "race_obj_type5_destroy", "race_obj_type6_draw", "race_obj_type6_destroy",
};
static int b40a_run(struct CPUState* cpu, int i)
{
    uint32_t v0 = 0u;
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b40a(&k_guest, &k_calls, k_b40a_functions[i], cpu->gpr[29], cpu->gpr[4], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b40a[i];
    return 1;
}

/* batch 40 40b: the GAME.BIN object kinds (see mmr_decomp_core.c). One adapter, the argument is the MMR_B40B_* function; a0 (and a1 for
 * ObjectAlloc) go in, v0 comes out. b39_call runs the callees. */
static uint64_t g_calls_b40b[MMR_B40B_COUNT];
static const char* const k_b40b_names[MMR_B40B_COUNT] = {
    "obj_create_kind22", "obj_create_kind8", "obj_kind8_reset", "obj_kind8_destroy", "obj_kind7_reset", "obj_create_kind14",
    "obj_kind14_reset", "obj_create_kind17", "obj_create_kind50", "obj_kind50_reset", "obj_kind50_destroy", "obj_create_kind32",
    "obj_kind32_reset", "obj_create_kind62", "obj_create_kind29", "obj_kind29_reset", "obj_create_kind61", "obj_create_kind36",
    "obj_create_kind4", "obj_create_kind1", "obj_create_kind53", "obj_kind53_restart", "obj_create_kind54", "obj_kind54_reset",
    "obj_create_kind44", "obj_create_kind42", "obj_kind42_reset", "obj_kind64_reset", "obj_create_kind64", "obj_create_kind65",
    "obj_create_kind66", "obj_create_kind67", "obj_kind67_destroy", "object_alloc", "obj_type_call_c",
};

static int b40b_run(struct CPUState* cpu, uint32_t fn)
{
    uint32_t v0 = 0u;
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b40b_run(&k_guest, &k_calls, fn, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b40b[fn];
    return 1;
}

static void register_batch40b(void)
{
    int i;
    for (i = 0; i < MMR_B40B_COUNT; ++i)
        g_calls_b40b[i] = 0;
}
/* batch 41 41a: the GAME.BIN effect hooks (through b39_call), one adapter; the argument is the row of the table in mmr_decomp_core.c. */
static uint64_t g_calls_b41a[MMR_B41A_HOOKS];
static const char* const k_b41a_names[MMR_B41A_HOOKS] = {
    "effect36_end", "effect36_timer", "state34_fx_start", "fall_effect9_start", "fall_effect9_update", "fall_effect8_start",
    "stun_effect_start", "stun_effect_update", "stun_effect_draw", "blast_wave_effect_update", "fall_effect1_start", "fall_effect1_end",
    "reentry_effect_start", "reentry_effect_end", "fall_effect9_end", "fall_effect11_update", "fall_effect11_end", "fall_burn_effect_update",
    "fall_burn_effect_end", "fall_effect13_end", "fall_effect14_start", "flatten_effect_start", "flatten_effect_end", "stun_area_update",
    "stun_effect_end", "blast_victim_tint_update", "blast_victim_tint_end", "effect64_update", "wake_trail_effect_start", "wake_trail_effect_end",
    "shrink_effect_update", "shrink_effect_fade", "confuse_effect_draw", "float_effect_begin", "float_effect_end", "power_up2_effect_start",
};

static int b41a_run(struct CPUState* cpu, uint32_t hook)
{
    uint32_t v0 = 0u;
    int done;
    g_b10_cpu = g_b39_cpu = cpu;
    done = mmr_b41a_run(&k_guest, &k_calls, hook, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], &v0);
    if (done == 0)
        return 0;
    if (done == 1)
        cpu->gpr[2] = v0;
    ++g_calls_b41a[hook];
    return 1;
}

static void register_batch41a(void)
{
    int i;
    for (i = 0; i < MMR_B41A_HOOKS; ++i)
        g_calls_b41a[i] = 0;
}
/* batch 41 41b: GAME.BIN player state handlers (ctx, player) and object ticks (object), one body; the argument is the MMR_B41B_* row. v0 is
 * what the original leaves there. b39_call runs the callees. */
static uint64_t g_calls_b41b[MMR_B41B_COUNT];
static const char* const k_b41b_names[MMR_B41B_COUNT] = {
    "state11_enter", "state11_update", "state9_enter", "state9_update", "state9_exit",
    "state3_enter", "state4to6_update", "state2_update", "state3_update", "state3_exit",
    "state4to6_exit", "state52_update", "state50_update", "state0_exit", "state56_exit",
    "state18_19_enter", "state20_exit", "state16_enter", "state23_enter", "state17_enter",
    "state34_exit", "state10_enter", "state10_update", "state7_8_enter", "state7_8_update",
    "state7_8_exit", "camera_path_create", "camera_path_rewind", "obj_kind32_tick", "obj_kind29_tick",
    "obj_kind61_tick", "obj_kind1_tick", "obj_kind53_tick", "obj_kind44_slot_tick", "obj_kind42_tick",
    "obj_kind64_tick", "obj_kind67_tick",
};

static int b41b_run(struct CPUState* cpu, uint32_t fn)
{
    uint32_t v0 = 0u;
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b41b(&k_guest, &k_calls, fn, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b41b[fn];
    return 1;
}

static void register_batch41b(void)
{
    int i;
    for (i = 0; i < MMR_B41B_COUNT; ++i)
        g_calls_b41b[i] = 0;
}
/* batch 42 42a: the object, model, node, effect and particle layer (through b39_call), one adapter; the argument is the MMR_B42A_* function.
 * a0..a3 go in, v0 comes out. */
static uint64_t g_calls_b42a[MMR_B42A_COUNT];
static const char* const k_b42a_names[MMR_B42A_COUNT] = {
    "objects_draw", "objects_clear", "object_link_new", "object_destroy_default", "anim_apply", "anim_update", "model_instance_update",
    "instance_remove", "model_list_draw", "node_create", "node_unlink", "node_pool_create", "node_pool_alloc", "node_pool_release",
    "node_pool_free", "model_set_shade", "model_set_depth_bias", "model_set_mesh_flags", "frame_models_update", "racers_screen_update",
    "effect_spawn", "racer_effect_find", "effects_end_of_owner", "effects_end", "effect_start", "particle_spawn", "hit_area_create",
    "racer_zone_pushes", "ai_hint_pool_create", "ai_hint_pool_free", "ai_hint_spawn", "ai_hints_update", "particle_create",
    "particle_cluster_init", "particle_cluster_morph", "particle_type0_start", "particle_type3_start", "blast_wave_hit",
    "particle_type19_start",
};

static int b42a_run(struct CPUState* cpu, uint32_t fn)
{
    uint32_t v0 = 0u;
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b42a_run(&k_guest, &k_calls, fn, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b42a[fn];
    return 1;
}

static void register_batch42a(void)
{
    int i;
    for (i = 0; i < MMR_B42A_COUNT; ++i)
        g_calls_b42a[i] = 0;
}
/* batch 42 42b: sound voices, vibration, palette / racing line helpers (EXE) and race flow (GAME.BIN), through b39_call, one adapter; the
 * argument is the MMR_B42B_* function. v0 goes in as the caller left it (some paths never write it). */
static uint64_t g_calls_b42b[MMR_B42B_COUNT];
static const char* const k_b42b_names[MMR_B42B_COUNT] = {
    "place_at_point", "line_reset", "fork_choose", "loop_sound_update",
    "flags_clear", "palettes_reset", "line_advance", "loop_sound_stop",
    "vibration_stop_all", "rank_sort", "voice_alloc", "set_volume_both",
    "set_volume", "voice_move", "voice_pitch", "options_apply",
    "sound_stop", "sound_stop_all", "pitch_raw", "mute_except",
    "find_playing", "fall_effect_start", "char_sound", "camera_swing",
    "palettes_thunk", "banner", "target_panel", "end_timer",
    "fall_out", "go_start", "go_update", "music_play",
    "music_stop", "blast_hit", "stun", "effect_attach",
    "item_end",
};

static int b42b_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b42b_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b42b[fn];
    return 1;
}

static void register_batch42b(void)
{
    int i;
    for (i = 0; i < MMR_B42B_COUNT; ++i)
        g_calls_b42b[i] = 0;
}
/* batch 43 43a: GAME.BIN physics, AI, race flow and circuit object helpers (through b39_call), one adapter; the argument is the MMR_B43A_*
 * function. a0..a3 go in, v0 comes out. */
static uint64_t g_calls_b43a[MMR_B43A_COUNT];
static const char* const k_b43a_names[MMR_B43A_COUNT] = {
    "attack_modules_free", "contact_normal", "racer_vs_volumes_run", "ground_cell_probe", "ai_chase_pickup",
    "ai_aim_racing_line", "ai_follow_floor", "ai_catch_up", "racer_stuck_check", "track_node_update",
    "trail_emitter", "racer_jump", "surface_update", "start_boost", "boost_level",
    "floor_update", "wake_attach_once", "wake_attach_or_feed", "wake_slots_clear", "splash_end",
    "effect36_create_b", "item_events", "last_team", "racer_finish", "rank_update",
    "effect_relocate", "bump_effect", "target_warnings", "pick_variant", "ghost_commit",
    "ghost_lap_start", "camera_path_end", "colour_blend", "arc_step", "arc_end",
};

static int b43a_run(struct CPUState* cpu, uint32_t fn)
{
    uint32_t v0 = 0u;
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b43a(&k_guest, &k_calls, fn, cpu->gpr[29], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b43a[fn];
    return 1;
}

static void register_batch43a(void)
{
    int i;
    for (i = 0; i < MMR_B43A_COUNT; ++i)
        g_calls_b43a[i] = 0;
}
/* batch 43 43b: HUD and result panels (GAME.BIN, guarded) and their EXE helpers, through b39_call, one adapter; the argument is the
 * MMR_B43B_* function. v0 goes in as the caller left it (some paths never write it). */
static uint64_t g_calls_b43b[MMR_B43B_COUNT];
static const char* const k_b43b_names[MMR_B43B_COUNT] = {
    "z_average", "lights_load", "lights_clear", "panel_frame",
    "character_mask", "speed_factors", "jitter", "corners",
    "font_chunk", "particle_draw", "voice_start", "voice_reap",
    "pitch_flush", "format_time", "tree_walk", "pool_create",
    "object_create", "bonus_round", "text_roll", "lap_counter",
    "race_time", "panel_position", "sheet_unload", "text_shadow",
    "draw_time", "pause_line", "pause_owner", "result_row",
    "banner_clip", "hud_vs", "hud_vs_teams",
};

static int b43b_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b43b_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b43b[fn];
    return 1;
}

static void register_batch43b(void)
{
    int i;
    for (i = 0; i < MMR_B43B_COUNT; ++i)
        g_calls_b43b[i] = 0;
}
/* batch 44 44a: CD / XA wrappers, MUNG loading, circuit unpack, path cache, sound and clock helpers (EXE; the last two GAME.BIN, guarded),
 * through b39_call, one adapter; the argument is the MMR_B44A_* function. v0 goes in as the caller left it (ClockReset may not write it). */
static uint64_t g_calls_b44a[MMR_B44A_COUNT];
static const char* const k_b44a_names[MMR_B44A_COUNT] = {
    "model_bank", "circuit_unpack", "circuit_unload", "unpack_with",
    "chunk_string", "stall_retry", "pause_boot", "load_async",
    "xa_play", "xa_is_playing", "xa_set_channel", "mng_unload",
    "sound_init", "sound_frame", "path_add", "path_find",
    "clock_reset", "spu_free", "card_start", "sheet_load",
    "circuit_music",
};

static int b44a_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b44a_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b44a[fn];
    return 1;
}

static void register_batch44a(void)
{
    int i;
    for (i = 0; i < MMR_B44A_COUNT; ++i)
        g_calls_b44a[i] = 0;
}
/* batch 44 44b: menu, video setup, draw areas, VRAM ticks, race progress, through b39_call, one adapter; the argument is the
 * MMR_B44B_* function. */
static uint64_t g_calls_b44b[MMR_B44B_COUNT];
static const char* const k_b44b_names[MMR_B44B_COUNT] = {
    "screen_create", "menu_finish", "menu_destroy", "pads_init",
    "prim_buffer_init", "racer_files_unload", "vram_tile_upload", "frame_area_prims",
    "ot_area_set", "set_draw_area", "draw_area_set", "display_mode_set",
    "put_draw_env", "obj_kind14_tick", "obj_kind17_tick", "obj_kind36_tick",
    "palettes_restore", "ghost_lap_done", "transition_start",
    "racer_progress", "menu_row_highlight",
};

static int b44b_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    if (fn == MMR_B44B_VRAM_TILE_UPLOAD && psx_mod_function_entry_has_hook(0x8003C794u))
        return 0;
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b44b_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b44b[fn];
    return 1;
}

static void register_batch44b(void)
{
    int i;
    for (i = 0; i < MMR_B44B_COUNT; ++i)
        g_calls_b44b[i] = 0;
}
/* batch 45 45a: pads, menus, memory card, progress, pause screens, sound voices and loading, through b39_call, one adapter; the argument is
 * the MMR_B45A_* function. */
static uint64_t g_calls_b45a[MMR_B45A_COUNT];
static const char* const k_b45a_names[MMR_B45A_COUNT] = {
    "maps_frontend", "maps_select", "maps_intro", "port_player_count", "buttons_any",
    "menu_goto", "set_cursor", "sheet_copy", "find_item", "input_flags",
    "item_enabled", "character_free", "refresh_texts", "menu_draw", "card_callback",
    "card_close", "card_device_path", "card_exist", "card_accept", "card_format",
    "card_read", "card_write", "card_create", "one_player", "failed_objective",
    "session_records", "pause_flag", "line_ptr", "graphics_enter", "vibration_enter",
    "toggle_row", "toggle_row_b", "sound_enter", "vibration_leave", "value_row",
    "value_row_b", "graphics_leave", "sound_leave", "pause_title", "voice_state",
    "spu_malloc_init", "music_volume", "voice_is_on", "voice_mute", "voice_volume",
    "music2_ch1", "music2_ch0", "voice_refresh", "character_name", "file_record",
    "circuit_remap", "load_weights", "character_set", "display_name", "queue_raw_file",
    "vehicle_selector", "event_force",
};

static int b45a_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b45a_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b45a[fn];
    return 1;
}

static void register_batch45a(void)
{
    int i;
    for (i = 0; i < MMR_B45A_COUNT; ++i)
        g_calls_b45a[i] = 0;
}
/* batch 45 45b: 66 small functions through b39_call, one adapter; the argument is the MMR_B45B_* function. */
static uint64_t g_calls_b45b[MMR_B45B_COUNT];
static const char* const k_b45b_names[MMR_B45B_COUNT] = {
    "ai_hint_move", "anim_off", "anim_current", "anim_queue",
    "attack_gate", "preset_cycle", "preset_copy", "palette_cycle",
    "swap_a", "swap_b", "world_draw", "display_position",
    "draw_sync", "draw_otag", "effects_draw", "clear_otag",
    "emitter_start", "particle_start", "effect36", "matrix_yaw",
    "matrix_axes", "group_off", "group_on", "block_find",
    "angle_step", "banner_init", "hud_challenge", "attack_record",
    "vec_zero", "back_colour_load", "back_colour_get", "nodes_free",
    "light_mask", "key_blend", "z_axis", "slot_size",
    "part_bind", "scroll_on", "yaw_get", "type_a",
    "type_b", "objects_draw", "objects_reset", "effect16",
    "effect4", "effect12", "point_plus", "point_minus14",
    "point_minus30", "kind44_tick", "objects_create", "kind44_spawn",
    "yaw_ahead", "sphere_probe", "marker_get", "object_modules_load",
    "race_frame", "racers_destroy", "attack_modules_load", "banner_band",
    "object_modules_free", "heading_jump", "position_offset", "path_tag",
    "start_jitter", "tuning",
};

static int b45b_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b45b_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b45b[fn];
    return 1;
}

static void register_batch45b(void)
{
    int i;
    for (i = 0; i < MMR_B45B_COUNT; ++i)
        g_calls_b45b[i] = 0;
}
/* batch 46 46a: through b39_call, one adapter; the argument is the MMR_B46A_* function. */
static uint64_t g_calls_b46a[MMR_B46A_COUNT];
static const char* const k_b46a_names[MMR_B46A_COUNT] = {
    "pad_mode_if_ready", "ending_unlocked", "teams_valid", "voice_fade_set",
    "levels_set", "circuit_load", "pause_close", "pause_item_action", "pause_title_alt",
    "slide_banner", "menu_add_choice5", "player_back", "progress_set", "progress_clear",
    "levels_build", "race_leave", "hud_rank_row", "player_panel", "hud_time_trial",
    "sound_play", "player_join",
};

static int b46a_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b46a_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b46a[fn];
    return 1;
}

static void register_batch46a(void)
{
    int i;
    for (i = 0; i < MMR_B46A_COUNT; ++i)
        g_calls_b46a[i] = 0;
}
/* batch 46 46b: one adapter; the argument is the MMR_B46B_* function. */
static uint64_t g_calls_b46b[MMR_B46B_COUNT];
static const char* const k_b46b_names[MMR_B46B_COUNT] = {
    "create11", "type3_draw", "lines", "zone_push", "ai_offsets", "palette14", "effect42", "snap_line", "create7",
    "instance_create", "tween16", "tween32",
    "fall13", "fall11", "fall10", "wedge", "fan",
    "pickups", "reentry", "models",
    "campath", "sparks",
};

static int b46b_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b46b_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b46b[fn];
    return 1;
}

static void register_batch46b(void)
{
    int i;
    for (i = 0; i < MMR_B46B_COUNT; ++i)
        g_calls_b46b[i] = 0;
}
/* ---- b47a adapter begin ---- */
/* batch 47 47a: one adapter; the argument is the MMR_B47A_* function. */
static uint64_t g_calls_b47a[MMR_B47A_COUNT];
static const char* const k_b47a_names[MMR_B47A_COUNT] = {"mng", "apply", "state51_update", "race_view", "kind7", "pause_screen", "state52", "state51", "state50", "port_label", "pause_update", "lap_done", "vibration", "assign", "new_unlocks", "knock_out", "result_panel", "relocate", "backdrop_init"};

static int b47a_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b47a_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b47a[fn];
    return 1;
}

static void register_batch47a(void)
{
    int i;
    for (i = 0; i < MMR_B47A_COUNT; ++i)
        g_calls_b47a[i] = 0;
}
/* ---- b47a adapter end ---- */
/* B47B-adapter begin */
/* batch 47 47b: one adapter; the argument is the MMR_B47B_* function. */
static uint64_t g_calls_b47b[MMR_B47B_COUNT];
static const char* const k_b47b_names[MMR_B47B_COUNT] = {
    "heap_realloc", "particle_update", "attack_start", "color_tween", "vec16_tween", "nearby", "ot_viewport", "sound_play_at", "fall1_update", "power2_end", "lock_cone", "blast_start", "wake_init", "sphere_segment", "tint_ops", "instance_create", "video_mode", "aim_blend", "blast_draw", "shrink_draw",
};

static int b47b_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b47b_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b47b[fn];
    return 1;
}

static void register_batch47b(void)
{
    int i;
    for (i = 0; i < MMR_B47B_COUNT; ++i)
        g_calls_b47b[i] = 0;
}
/* batch 48 48a: one adapter; the argument is the MMR_B48A_* function. */
static uint64_t g_calls_b48a[MMR_B48A_COUNT];
static const char* const k_b48a_names[MMR_B48A_COUNT] = {"place_at_marker", "state20_enter", "ai_control", "trigger_update", "racers_create", "state4to6_enter", "pads_update", "ghost_step", "racer_create", "window_elimination", "hint_react", "racer_update"};

static int b48a_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b48a_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b48a[fn];
    return 1;
}

static void register_batch48a(void)
{
    int i;
    for (i = 0; i < MMR_B48A_COUNT; ++i)
        g_calls_b48a[i] = 0;
}
/* batch 48 48d: one adapter; the argument is the MMR_B48D_* function. */
static uint64_t g_calls_b48d[MMR_B48D_COUNT];
static const char* const k_b48d_names[MMR_B48D_COUNT] = {"camera_init", "point_win_banner", "race_setup", "palette_tint", "draw_text", "model_orient", "racer_turn"};

static int b48d_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b48d_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b48d[fn];
    return 1;
}

static void register_batch48d(void)
{
    int i;
    for (i = 0; i < MMR_B48D_COUNT; ++i)
        g_calls_b48d[i] = 0;
}
/* batch 48 48b: one adapter; the argument is the MMR_B48B_* function. */
static uint64_t g_calls_b48b[MMR_B48B_COUNT];
static const char* const k_b48b_names[MMR_B48B_COUNT] = {
    "ring_draw", "node_lights", "node_transform", "wake_append", "effect36_update", "kind7_test", "range_test",
};

static int b48b_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b48b_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b48b[fn];
    return 1;
}

static void register_batch48b(void)
{
    int i;
    for (i = 0; i < MMR_B48B_COUNT; ++i)
        g_calls_b48b[i] = 0;
}
/* batch 48 48c: one adapter; the argument is the MMR_B48C_* function. */
static uint64_t g_calls_b48c[MMR_B48C_COUNT];
static const char* const k_b48c_names[MMR_B48C_COUNT] = {
    "wake_update", "type13", "type14", "preset", "powerup0", "float_draw", "indicator", "effect36_start", "blend",
};

static int b48c_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b48c_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b48c[fn];
    return 1;
}

static void register_batch48c(void)
{
    int i;
    for (i = 0; i < MMR_B48C_COUNT; ++i)
        g_calls_b48c[i] = 0;
}
/* batch 49 49a: one adapter; the argument is the MMR_B49A_* function. */
static uint64_t g_calls_b49a[MMR_B49A_COUNT];
static const char* const k_b49a_names[MMR_B49A_COUNT] = {"pairs", "bsp_walk", "model_tilt", "collide", "anim_update"};

static int b49a_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b49a_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b49a[fn];
    return 1;
}

static void register_batch49a(void)
{
    int i;
    for (i = 0; i < MMR_B49A_COUNT; ++i)
        g_calls_b49a[i] = 0;
}
/* batch 49 49b: one adapter; the argument is the MMR_B49B_* function. */
static uint64_t g_calls_b49b[MMR_B49B_COUNT];
static const char* const k_b49b_names[MMR_B49B_COUNT] = {"vibration_frame", "menu_backdrop_draw", "racer_item_give"};

static int b49b_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b49b_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b49b[fn];
    return 1;
}

static void register_batch49b(void)
{
    int i;
    for (i = 0; i < MMR_B49B_COUNT; ++i)
        g_calls_b49b[i] = 0;
}
/* batch 50 50a: one adapter; the argument is the MMR_B50A_* function. */
static uint64_t g_calls_b50a[MMR_B50A_COUNT];
static const char* const k_b50a_names[MMR_B50A_COUNT] = {"motion", "speed_update", "put_disp_env"};

static int b50a_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b50a_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b50a[fn];
    return 1;
}

static void register_batch50a(void)
{
    int i;
    for (i = 0; i < MMR_B50A_COUNT; ++i)
        g_calls_b50a[i] = 0;
}
/* batch 50 50b: one adapter; the argument is the MMR_B50B_* function. */
static uint64_t g_calls_b50b[MMR_B50B_COUNT];
static const char* const k_b50b_names[MMR_B50B_COUNT] = {"emitter", "powerup2", "effect36_draw"};

static int b50b_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b50b_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b50b[fn];
    return 1;
}

static void register_batch50b(void)
{
    int i;
    for (i = 0; i < MMR_B50B_COUNT; ++i)
        g_calls_b50b[i] = 0;
}
/* batch 51 51a: RacerVsVolumes */
static uint64_t g_calls_b51a;

static int b51a_run(struct CPUState* cpu)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b51a_run(&k_guest, &k_calls, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b51a;
    return 1;
}
/* batch 51 51b: one adapter; the argument is the MMR_B51B_* function. */
static uint64_t g_calls_b51b[MMR_B51B_COUNT];
static const char* const k_b51b_names[MMR_B51B_COUNT] = {"effect_update", "spu_malloc", "spu_gc"};

static int b51b_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b51b_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b51b[fn];
    return 1;
}

static void register_batch51b(void)
{
    int i;
    for (i = 0; i < MMR_B51B_COUNT; ++i)
        g_calls_b51b[i] = 0;
}
/* batch 52 52a: one adapter; the argument is the MMR_B52A_* function. */
static uint64_t g_calls_b52a[MMR_B52A_COUNT];
static const char* const k_b52a_names[MMR_B52A_COUNT] = {"draw_row", "sfx_move", "sfx_value", "sfx_select", "sfx_back", "title_banner", "window", "sparkle_spawn", "fade_bar", "main_menu", "row", "screen_frame", "prompt_frame", "toggle_row", "player_panel", "title", "position_draw", "position_update", "vibration_draw", "vibration_item", "language_flag", "prompt_row"};

static int b52a_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b52a_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b52a[fn];
    return 1;
}

static void register_batch52a(void)
{
    int i;
    for (i = 0; i < MMR_B52A_COUNT; ++i)
        g_calls_b52a[i] = 0;
}
/* batch 52 52b: one adapter; the argument is the index of the function in k_b52b_names. */
static uint64_t g_calls_b52b[MMR_B52B_COUNT];
static const char* const k_b52b_names[MMR_B52B_COUNT] = {
    "ProfilesReset", "OptionsToWidgets", "OptionEffectsVolume", "OptionMusicVolume",
    "OptionStereo", "OptionLanguage", "OptionScreenPosition", "OptionMinRacers",
    "OptionLaps", "SecretOptionsSyncEnter", "MenuCbGoParent", "FrontendLanguageConfirm",
    "FrontendSlotSelect", "FrontendFreeScreens", "PositionScreenEnter", "OptionOnOffRow",
    "OptionAutoJump", "OptionPowerUps", "SecretOptionsSyncFrame", "SecretOptionRow",
    "MenuCbEmptyA", "MenuCbEmptyB", "ProfileListDrawStart", "MenuCbEmptyC",
    "OptionsCancelRestore", "OptionsBackupSave", "LanguageBackupSave", "LanguageCancelRestore",
    "SecretOptionsCancelRestore", "GraphicsBackupSave", "GraphicsCancelRestore"};

static int b52b_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b52b_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b52b[fn];
    return 1;
}

static void register_batch52b(void)
{
    int i;
    for (i = 0; i < MMR_B52B_COUNT; ++i)
        g_calls_b52b[i] = 0;
}
/* batch 53 53a: one adapter; the argument is the index of the function in k_b53a_names. */
static uint64_t g_calls_b53a[MMR_B53A_COUNT];
static const char* const k_b53a_names[MMR_B53A_COUNT] = {
    "FrontendBuildScreens", "TimeTrialRecordsBuild", "ProgressScreenBuild", "CharStatsScreenBuild",
    "CharStatsDrawStart", "ProgressScreenTitleDraw", "ProgressBackRowDraw", "TimeTrialRecordsEnter",
    "LoadGameScreenEnter", "LoadAllRowDraw", "LoadGameBackRowDraw", "CardFormatYes",
    "CardOverwriteYes", "CardSavePromptNo", "CardMessageContinue"};

static int b53a_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b53a_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b53a[fn];
    return 1;
}

static void register_batch53a(void)
{
    int i;
    for (i = 0; i < MMR_B53A_COUNT; ++i)
        g_calls_b53a[i] = 0;
}
/* batch 53 53b: one adapter; the argument is the MMR_B53B_* function. */
static uint64_t g_calls_b53b[MMR_B53B_COUNT];
static const char* const k_b53b_names[MMR_B53B_COUNT] = {"card_result", "sjis", "card_message", "card_format", "save_prompt", "card_panel", "boot_card", "load_screen", "load_row", "stats_row", "backdrop_bars", "code_text", "record_panel", "records_draw", "records_update", "progress_board", "progress_row", "portrait"};

static int b53b_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b53b_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b53b[fn];
    return 1;
}

static void register_batch53b(void)
{
    int i;
    for (i = 0; i < MMR_B53B_COUNT; ++i)
        g_calls_b53b[i] = 0;
}
/* batch 54 54a: one adapter; the argument is the MMR_B54A_* function. */
static uint64_t g_calls_b54a[MMR_B54A_COUNT];
static const char* const k_b54a_names[MMR_B54A_COUNT] = {
    "b54a_state0",
    "b54a_state1",
    "b54a_stop2",
    "b54a_stop3",
    "b54a_set_depth",
    "b54a_set_current",
    "b54a_vlc_all",
    "b54a_frame_range",
    "b54c_state0",
    "b54c_state1",
    "b54c_state1_exit",
    "b54c_ending_text",
    "b54c_stop",
    "b54c_set_depth",
    "b54c_set_current",
    "b54c_vlc_all",
    "b54c_frame_range"};

static int b54a_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b54a_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b54a[fn];
    return 1;
}

static void register_batch54a(void)
{
    int i;
    for (i = 0; i < MMR_B54A_COUNT; ++i)
        g_calls_b54a[i] = 0;
}
/* batch 54 54b: one adapter; the argument is the MMR_B54B_* function. */
static uint64_t g_calls_b54b[MMR_B54B_COUNT];
static const char* const k_b54b_names[MMR_B54B_COUNT] = {"word_wrap", "page_count", "button_icon", "mng_index", "cursor_sound", "letter_page", "entry_panel", "portrait", "draw", "input", "setup"};

static int b54b_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b54b_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b54b[fn];
    return 1;
}

static void register_batch54b(void)
{
    int i;
    for (i = 0; i < MMR_B54B_COUNT; ++i)
        g_calls_b54b[i] = 0;
}
/* batch 55 55a: one adapter; the argument is the MMR_B55A_* function. */
static uint64_t g_calls_b55a[MMR_B55A_COUNT];
static const char* const k_b55a_names[MMR_B55A_COUNT] = {"sound_move", "sound_value", "sound_confirm", "sound_back", "bonus_round", "rank_medal", "team_medal", "title_bar", "portrait", "wins_player", "wins_team", "player_row", "team_row", "item_draw", "zoom", "lives_panel", "table_draw", "menu_build", "store_records", "decide"};

static int b55a_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b55a_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b55a[fn];
    return 1;
}

static void register_batch55a(void)
{
    int i;
    for (i = 0; i < MMR_B55A_COUNT; ++i)
        g_calls_b55a[i] = 0;
}
/* batch 55 55b: one adapter; the argument is the MMR_B55B_* function. */
static uint64_t g_calls_b55b[MMR_B55B_COUNT];
static const char* const k_b55b_names[MMR_B55B_COUNT] = {"picture_list_set", "style_sound2", "style_sound3", "start", "draw_entry", "button_bar", "wins_screen", "quit_icons", "button", "title_banner", "wins_pips", "player_rows", "panel_frame", "wins_row", "winner"};

static int b55b_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b55b_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b55b[fn];
    return 1;
}

static void register_batch55b(void)
{
    int i;
    for (i = 0; i < MMR_B55B_COUNT; ++i)
        g_calls_b55b[i] = 0;
}
/* batch 56 56a: one adapter; the argument is the MMR_B56A_* function. */
static uint64_t g_calls_b56a[MMR_B56A_COUNT];
static const char* const k_b56a_names[MMR_B56A_COUNT] = {"state_draw0", "state_draw1", "state_draw2", "state_draw3", "state_draw4", "state_draw5", "state_draw6", "state3", "state4", "state5", "markers_chunk", "camera_zones_chunk", "scene_update", "exit", "ai_deadlines", "ai_hurry", "loading_bar", "msg_line", "msg_first_line", "msg_frame", "controller_prompt", "title_bar", "draw_scene", "voice1", "voice3", "footstep", "racer_place", "stage_reset", "load_weights"};

static int b56a_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b56a_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b56a[fn];
    return 1;
}

static void register_batch56a(void)
{
    int i;
    for (i = 0; i < MMR_B56A_COUNT; ++i)
        g_calls_b56a[i] = 0;
}
/* batch 56 56b: one adapter; the argument is the MMR_B56B_* function. */
static uint64_t g_calls_b56b[MMR_B56B_COUNT];
static const char* const k_b56b_names[MMR_B56B_COUNT] = {"quad_g4", "drift_init", "drift_draw", "cell_panel", "cell_ring", "layout", "backdrop", "world_pass", "scene_draw"};

static int b56b_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b56b_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b56b[fn];
    return 1;
}

static void register_batch56b(void)
{
    int i;
    for (i = 0; i < MMR_B56B_COUNT; ++i)
        g_calls_b56b[i] = 0;
}
/* batch 57 57a: one adapter; the argument is the MMR_B57A_* function. */
static uint64_t g_calls_b57a[MMR_B57A_COUNT];
static const char* const k_b57a_names[MMR_B57A_COUNT] = {"tilt", "pose", "input", "hold", "control"};

static int b57a_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b57a_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b57a[fn];
    return 1;
}

static void register_batch57a(void)
{
    int i;
    for (i = 0; i < MMR_B57A_COUNT; ++i)
        g_calls_b57a[i] = 0;
}
/* batch 57 57b: one adapter; the argument is the MMR_B57B_* function. */
static uint64_t g_calls_b57b[MMR_B57B_COUNT];
static const char* const k_b57b_names[MMR_B57B_COUNT] = {"walk_in_end", "walk_in", "final"};

static int b57b_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b57b_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b57b[fn];
    return 1;
}

static void register_batch57b(void)
{
    int i;
    for (i = 0; i < MMR_B57B_COUNT; ++i)
        g_calls_b57b[i] = 0;
}
/* batch 58 58a: one adapter; the argument is the MMR_B58A_* function. */
static uint64_t g_calls_b58a[MMR_B58A_COUNT];
static const char* const k_b58a_names[MMR_B58A_COUNT] = {"rect_step", "sparks_draw", "panel_wobble", "panel_frame", "draw_cell", "mode_title", "hint_confirm", "hint_quit", "draw_hint", "hint_applies", "hint_cycle", "team_screen", "build_available", "draw_grid", "draw_frame"};

static int b58a_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b58a_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b58a[fn];
    return 1;
}

static void register_batch58a(void)
{
    int i;
    for (i = 0; i < MMR_B58A_COUNT; ++i)
        g_calls_b58a[i] = 0;
}
/* batch 58 58b: one adapter; the argument is the MMR_B58B_* function. */
static uint64_t g_calls_b58b[MMR_B58B_COUNT];
static const char* const k_b58b_names[MMR_B58B_COUNT] = {"set_panel_rects", "team_confirm", "count_humans", "level_badge", "char_banner", "pad_icon", "player_frame", "port_label", "prompt_box", "prompt_panel", "team_cursor", "cursor", "prompt_common"};

static int b58b_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b58b_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b58b[fn];
    return 1;
}

static void register_batch58b(void)
{
    int i;
    for (i = 0; i < MMR_B58B_COUNT; ++i)
        g_calls_b58b[i] = 0;
}
/* batch 59 59a: one adapter; the argument is the MMR_B59A_* function. */
static uint64_t g_calls_b59a[MMR_B59A_COUNT];
static const char* const k_b59a_names[MMR_B59A_COUNT] = {"team_to_id", "split_on_select", "assign_ids", "join_on_start", "update_team", "update_char"};

static int b59a_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b59a_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b59a[fn];
    return 1;
}

static void register_batch59a(void)
{
    int i;
    for (i = 0; i < MMR_B59A_COUNT; ++i)
        g_calls_b59a[i] = 0;
}
/* batch 59 59b: one adapter; the argument is the MMR_B59B_* function. */
static uint64_t g_calls_b59b[MMR_B59B_COUNT];
static const char* const k_b59b_names[MMR_B59B_COUNT] = {"step_back", "time_trial", "quit_menu", "another_player", "split"};

static int b59b_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b59b_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b59b[fn];
    return 1;
}

static void register_batch59b(void)
{
    int i;
    for (i = 0; i < MMR_B59B_COUNT; ++i)
        g_calls_b59b[i] = 0;
}
/* batch 60 60a: one adapter; the argument is the MMR_B60A_* function. */
static uint64_t g_calls_b60a[MMR_B60A_COUNT];
static const char* const k_b60a_names[MMR_B60A_COUNT] = {"row_tint", "grid_cell", "mice_easy_cell", "tournament_draw", "panels_draw", "slide_rect_frame", "spin_sprite", "confirm_icons", "quit_icons", "hint_bar", "hint_animate", "bottom_bar", "title_banner", "info_frame"};

static int b60a_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b60a_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b60a[fn];
    return 1;
}

static void register_batch60a(void)
{
    int i;
    for (i = 0; i < MMR_B60A_COUNT; ++i)
        g_calls_b60a[i] = 0;
}
/* batch 60 60b: one adapter; the argument is the MMR_B60B_* function. */
static uint64_t g_calls_b60b[MMR_B60B_COUNT];
static const char* const k_b60b_names[MMR_B60B_COUNT] = {"noop", "style_sound0", "style_sound1", "style_sound2", "style_sound3", "open_tournament", "outline_list_set", "picture_list_set", "circuit_picture_load", "box_rect_set", "panels_settled", "select_panel_player", "destroy_screens", "cursor_to_circuit", "init_panels", "character_allowed", "panel_slide", "rect_tween"};

static int b60b_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b60b_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b60b[fn];
    return 1;
}

static void register_batch60b(void)
{
    int i;
    for (i = 0; i < MMR_B60B_COUNT; ++i)
        g_calls_b60b[i] = 0;
}
/* batch 61 61a: one adapter; the argument is the MMR_B61A_* function. */
static uint64_t g_calls_b61a[MMR_B61A_COUNT];
static const char* const k_b61a_names[MMR_B61A_COUNT] = {"tournament_entry", "tournament_list", "screen_links", "tournament_cell", "cell_badge_zoom", "panel_frame", "completion_glow", "circuit_info", "draw_cell"};

static int b61a_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b61a_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b61a[fn];
    return 1;
}

static void register_batch61a(void)
{
    int i;
    for (i = 0; i < MMR_B61A_COUNT; ++i)
        g_calls_b61a[i] = 0;
}
/* batch 61 61b: one adapter; the argument is the MMR_B61B_* function. */
static uint64_t g_calls_b61b[MMR_B61B_COUNT];
static const char* const k_b61b_names[MMR_B61B_COUNT] = {"unlock_picture_load", "picture_decode", "prize_header_draw", "wins_digits_draw", "panel_screen_draw", "panel_boxes_draw", "result_frame_draw", "change_character", "panel_item_draw", "time_digits_draw"};

static int b61b_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b61b_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b61b[fn];
    return 1;
}

static void register_batch61b(void)
{
    int i;
    for (i = 0; i < MMR_B61B_COUNT; ++i)
        g_calls_b61b[i] = 0;
}
/* batch 62 62a: one adapter; the argument is the MMR_B62A_* function. */
static uint64_t g_calls_b62a[MMR_B62A_COUNT];
static const char* const k_b62a_names[MMR_B62A_COUNT] = {"result_screen", "challenge_result", "level_up_banner"};

static int b62a_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b62a_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b62a[fn];
    return 1;
}

static void register_batch62a(void)
{
    int i;
    for (i = 0; i < MMR_B62A_COUNT; ++i)
        g_calls_b62a[i] = 0;
}
/* batch 62 62b: one adapter; the argument is the MMR_B62B_* function. */
static uint64_t g_calls_b62b[MMR_B62B_COUNT];
static const char* const k_b62b_names[MMR_B62B_COUNT] = {"build_screens", "unlock_announce_draw", "circuit_outline_draw"};

static int b62b_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b62b_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b62b[fn];
    return 1;
}

static void register_batch62b(void)
{
    int i;
    for (i = 0; i < MMR_B62B_COUNT; ++i)
        g_calls_b62b[i] = 0;
}
/* batch 63 63a: one adapter; the argument is the MMR_B63A_* function. */
static uint64_t g_calls_b63a[MMR_B63A_COUNT];
static const char* const k_b63a_names[MMR_B63A_COUNT] = {"panel_draw", "commit", "rank_teams", "row_slots_fill"};

static int b63a_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b63a_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b63a[fn];
    return 1;
}

static void register_batch63a(void)
{
    int i;
    for (i = 0; i < MMR_B63A_COUNT; ++i)
        g_calls_b63a[i] = 0;
}
/* batch 63 63b: one adapter; the argument is the MMR_B63B_* function. */
static uint64_t g_calls_b63b[MMR_B63B_COUNT];
static const char* const k_b63b_names[MMR_B63B_COUNT] = {"grid_side_circuit_draw", "challenge_grid_build"};

static int b63b_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b63b_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b63b[fn];
    return 1;
}

static void register_batch63b(void)
{
    int i;
    for (i = 0; i < MMR_B63B_COUNT; ++i)
        g_calls_b63b[i] = 0;
}
/* batch 63 63c: one adapter; the argument is the MMR_B63C_* function. */
static uint64_t g_calls_b63c[MMR_B63C_COUNT];
static const char* const k_b63c_names[MMR_B63C_COUNT] = {"style_sound0", "style_sound1", "picture_decode", "progress_draw"};

static int b63c_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b63c_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b63c[fn];
    return 1;
}

static void register_batch63c(void)
{
    int i;
    for (i = 0; i < MMR_B63C_COUNT; ++i)
        g_calls_b63c[i] = 0;
}
/* batch 64 64a: one adapter; the argument is the MMR_B64A_* function. */
static uint64_t g_calls_b64a[MMR_B64A_COUNT];
static const char* const k_b64a_names[MMR_B64A_COUNT] = {
    "nop_return",
    "particle_type31_start",
    "particle_type31_update",
    "hit_area_noop",
    "boot_stub_after_prim_init",
    "boot_stub_after_vibration",
    "return_zero_stub",
    "blast_victim_tint_draw",
    "state34_fx_draw",
    "effect64_end",
    "effect66_start",
    "effect66_update",
    "effect66_end",
    "effect66_draw",
    "obj_kind22_tick",
    "obj_create_kind51",
    "race_obj_type3_slot0",
    "race_obj_type4_slot0",
    "race_obj_type5_slot0",
    "race_obj_type5_slot8",
    "race_obj_type6_slot0",
    "race_obj_type6_slot8",
    "effect_draw_nop0",
    "effect_draw_nop1",
    "effect_draw_nop12",
    "effect_end_nop10",
    "effect_end_nop14",
    "race_scene_stub",
    "obj_kind1_reset",
    "obj_kind36_reset",
    "obj_kind51_reset",
    "obj_kind51_destroy",
    "obj_kind61_reset",
    "obj_kind62_reset",
    "obj_kind65_reset",
    "obj_kind67_reset",
    "obj_kind32_speed_set",
    "obj_kind32_scroll_off",
};

static int b64a_run(struct CPUState* cpu, uint32_t fn)
{
    if (!mmr_b64a_run(&k_guest, fn, cpu->gpr[4], cpu->gpr[5], &cpu->gpr[2]))
        return 0;
    ++g_calls_b64a[fn];
    return 1;
}

static void register_batch64a(void)
{
    int i;
    for (i = 0; i < MMR_B64A_COUNT; ++i)
        g_calls_b64a[i] = 0;
}
/* batch 65 65a: one adapter; the argument is the MMR_B65A_* function. */
static uint64_t g_calls_b65a[MMR_B65A_COUNT];
static const char* const k_b65a_names[MMR_B65A_COUNT] = {"menu_sparkle_draw", "cd_stream_stop", "gte_screen_offset_shift"};

static int b65a_run(struct CPUState* cpu, uint32_t fn)
{
    g_b10_cpu = g_b39_cpu = cpu;
    if (fn == MMR_B65A_GTE_SCREEN_OFFSET_SHIFT) {
        static const uint8_t k_regs[6] = {4, 5, 8, 9, 10, 11};      /* a0, a1, t0..t3 */
        uint32_t regs[6];
        int i;
        if (!mmr_gte_screen_offset_shift(&k_guest, cpu->gpr[4], cpu->gpr[5], cpu->gte_ctrl[24], cpu->gte_ctrl[25], regs))
            return 0;
        for (i = 0; i < 6; ++i)
            cpu->gpr[k_regs[i]] = regs[i];
    } else {
        const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
        uint32_t v0 = cpu->gpr[2];
        if (!mmr_b65a_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
            return 0;
        cpu->gpr[2] = v0;
    }
    ++g_calls_b65a[fn];
    return 1;
}

static void register_batch65a(void)
{
    int i;
    for (i = 0; i < MMR_B65A_COUNT; ++i)
        g_calls_b65a[i] = 0;
}
/* batch 65 65b: one adapter; the argument is the MMR_B65B_* function. */
static uint64_t g_calls_b65b[MMR_B65B_COUNT];
static const char* const k_b65b_names[MMR_B65B_COUNT] = {"racer_reset", "race_view_camera", "racer_human_control"};

static int b65b_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b65b_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b65b[fn];
    return 1;
}

static void register_batch65b(void)
{
    int i;
    for (i = 0; i < MMR_B65B_COUNT; ++i)
        g_calls_b65b[i] = 0;
}
/* batch 66 66a: one adapter; the argument is the MMR_B66A_* function. */
static uint64_t g_calls_b66a[MMR_B66A_COUNT];
static const char* const k_b66a_names[MMR_B66A_COUNT] = {"frame_period_set", "cd_wait_idle", "pad_main_mode_set", "player_pad_main_mode_set", "frontend_enter", "frontend_state0_tick"};

static int b66a_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b66a_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b66a[fn];
    return 1;
}

static void register_batch66a(void)
{
    int i;
    for (i = 0; i < MMR_B66A_COUNT; ++i)
        g_calls_b66a[i] = 0;
}
/* batch 67 67a: one adapter; the argument is the MMR_B67A_* function. */
static uint64_t g_calls_b67a[MMR_B67A_COUNT];
static const char* const k_b67a_names[MMR_B67A_COUNT] = {"card_sync_result", "card_check", "save_load", "save_write_new", "save_write", "card_format_slot", "card_slot_poll", "card_boot_probe"};

static int b67a_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b67a_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b67a[fn];
    return 1;
}

static void register_batch67a(void)
{
    int i;
    for (i = 0; i < MMR_B67A_COUNT; ++i)
        g_calls_b67a[i] = 0;
}
/* batch 67 67b: one adapter; the argument is the MMR_B67B_* function. */
static uint64_t g_calls_b67b[MMR_B67B_COUNT];
static const char* const k_b67b_names[MMR_B67B_COUNT] = {"prerace_load_character_set", "prerace_init", "prerace_state0", "prerace_state1", "prerace_state2", "prerace_state6", "prerace_update", "prerace_draw"};

static int b67b_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b67b_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b67b[fn];
    return 1;
}

static void register_batch67b(void)
{
    int i;
    for (i = 0; i < MMR_B67B_COUNT; ++i)
        g_calls_b67b[i] = 0;
}
/* batch 68 68a: one adapter; the argument is the MMR_B68A_* function. */
static uint64_t g_calls_b68a[MMR_B68A_COUNT];
static const char* const k_b68a_names[MMR_B68A_COUNT] = {"card_save_prompt_yes", "card_load_one_start", "card_load_all_start", "load_game_screen_leave", "overwrite_prompt_draw", "card_save_worker", "card_load_worker"};

static int b68a_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b68a_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b68a[fn];
    return 1;
}

static void register_batch68a(void)
{
    int i;
    for (i = 0; i < MMR_B68A_COUNT; ++i)
        g_calls_b68a[i] = 0;
}
/* batch 68 68b: one adapter; the argument is the MMR_B68B_* function. */
static uint64_t g_calls_b68b[MMR_B68B_COUNT];
static const char* const k_b68b_names[MMR_B68B_COUNT] = {"frontend_open_memoirs", "frontend_play_showreel", "frontend_state0_draw", "frontend_draw", "frontend_overlay_tick", "frontend_overlay_apply", "frontend_start_mode", "frontend_update"};

static int b68b_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b68b_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b68b[fn];
    return 1;
}

static void register_batch68b(void)
{
    int i;
    for (i = 0; i < MMR_B68B_COUNT; ++i)
        g_calls_b68b[i] = 0;
}
/* batch 69 69a: one adapter; the argument is the MMR_B69A_* function. */
static uint64_t g_calls_b69a[MMR_B69A_COUNT];
static const char* const k_b69a_names[MMR_B69A_COUNT] = {"tracksel_exit", "tracksel_confirm_circuit", "tracksel_panel_confirm", "tracksel_unlock_announce", "tracksel_grid_input_cb", "tracksel_init", "tracksel_update", "tracksel_draw"};

static int b69a_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b69a_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b69a[fn];
    return 1;
}

static void register_batch69a(void)
{
    int i;
    for (i = 0; i < MMR_B69A_COUNT; ++i)
        g_calls_b69a[i] = 0;
}
/* batch 69 69b: one adapter; the argument is the MMR_B69B_* function. */
static uint64_t g_calls_b69b[MMR_B69B_COUNT];
static const char* const k_b69b_names[MMR_B69B_COUNT] = {"tournsel_exit", "tournsel_continue", "tournsel_init", "tournsel_update", "charsel_leave", "charsel_draw", "charsel_update", "charsel_init"};

static int b69b_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b69b_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b69b[fn];
    return 1;
}

static void register_batch69b(void)
{
    int i;
    for (i = 0; i < MMR_B69B_COUNT; ++i)
        g_calls_b69b[i] = 0;
}
/* batch 70 70a: one adapter; the argument is the MMR_B70A_* function. */
static uint64_t g_calls_b70a[MMR_B70A_COUNT];
static const char* const k_b70a_names[MMR_B70A_COUNT] = {"memoirs_exit", "memoirs_select", "memoirs_frame", "memoirs_update", "results_leave", "results_draw", "results_update"};

static int b70a_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b70a_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b70a[fn];
    return 1;
}

static void register_batch70a(void)
{
    int i;
    for (i = 0; i < MMR_B70A_COUNT; ++i)
        g_calls_b70a[i] = 0;
}
/* batch 70 70b: one adapter; the argument is the MMR_B70B_* function. */
static uint64_t g_calls_b70b[MMR_B70B_COUNT];
static const char* const k_b70b_names[MMR_B70B_COUNT] = {
    "intro_state4_leave",
    "intro_state4_draw",
    "intro_draw",
    "intro_update",
    "intro_state2_logo",
    "intro_state3_movie",
    "str_play",
    "str_open",
    "script_state3_return",
    "script_draw",
    "script_update",
    "script_state2_tick",
    "script_str_open"};

static int b70b_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b70b_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b70b[fn];
    return 1;
}

static void register_batch70b(void)
{
    int i;
    for (i = 0; i < MMR_B70B_COUNT; ++i)
        g_calls_b70b[i] = 0;
}
/* batch 71 71a: one adapter; the argument is the MMR_B71A_* function. */
static uint64_t g_calls_b71a[MMR_B71A_COUNT];
static const char* const k_b71a_names[MMR_B71A_COUNT] = {"state56_update", "state56_enter", "state1_enter", "place_on_track", "scene_build", "pause_menu", "race_update", "race_draw", "row_update", "row_draw"};

static int b71a_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b71a_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b71a[fn];
    return 1;
}

static void register_batch71a(void)
{
    int i;
    for (i = 0; i < MMR_B71A_COUNT; ++i)
        g_calls_b71a[i] = 0;
}
/* batch 71 71b: one adapter; the argument is the MMR_B71B_* function. */
static uint64_t g_calls_b71b[MMR_B71B_COUNT];
static const char* const k_b71b_names[MMR_B71B_COUNT] = {
    "overlay_request",
    "script_request",
    "boot_state_tick",
    "overlay_advance",
    "frame_flip",
    "cd_directory_scan",
    "cd_path_cache_build",
    "cd_boot",
    "engine_boot"};

static int b71b_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    if (fn == MMR_B71B_FRAME_FLIP && psx_mod_instruction_range_has_hook(0x80047F1Cu, 0x800482C4u))
        return 0;
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b71b_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b71b[fn];
    return 1;
}

static void register_batch71b(void)
{
    int i;
    for (i = 0; i < MMR_B71B_COUNT; ++i)
        g_calls_b71b[i] = 0;
}
/* batch 72 72a: one adapter; the argument is the MMR_B72A_* function. */
static uint64_t g_calls_b72a[MMR_B72A_COUNT];
static const char* const k_b72a_names[MMR_B72A_COUNT] = {
    "results_menu_noop",
    "prerace_draw_none",
    "tracksel_mdec_decode_step",
    "tournsel_mdec_decode_step",
    "str_tick",
    "script_str_tick",
    "tracksel_game_over_draw",
    "tracksel_round_info_draw",
    "dct_in_callback",
    "tracksel_portrait_grey",
    "tracksel_pad_port_label_draw"};

/* One pass of a wait loop: its cycles, then pending interrupts with the loop's address as the interrupted pc and the
 * original's frame as sp. The delivery saves and restores the guest registers around the handler. */
static void b72a_wait_pass(uint32_t cycles, uint32_t resume, uint32_t sp)
{
    struct CPUState* cpu = g_b39_cpu;
    const uint32_t saved_sp = cpu->gpr[29];
    cpu->gpr[29] = sp;
    psx_advance_cycles(cycles);
    mmr_take_interrupts(cpu, resume);
    cpu->gpr[29] = saved_sp;
}

static int b72a_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    mmr_b72a_wait_pass = b72a_wait_pass;
    if (!mmr_b72a_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0))
        return 0;
    cpu->gpr[2] = v0;
    ++g_calls_b72a[fn];
    return 1;
}

static void register_batch72a(void)
{
    int i;
    for (i = 0; i < MMR_B72A_COUNT; ++i)
        g_calls_b72a[i] = 0;
}
/* batch 72 72b: one adapter; the argument is the MMR_B72B_* function. These run inside interrupt handlers: the only statics
 * written are g_b10_cpu / g_b39_cpu (one CPUState, the same value from every adapter) and this batch's counters. */
static uint64_t g_calls_b72b[MMR_B72B_COUNT];
static const char* const k_b72b_names[MMR_B72B_COUNT] = {
    "cd_volume_set",
    "xa_stop",
    "mung_task_start",
    "mung_stream_begin",
    "mung_cd_complete",
    "mung_block_sequencer",
    "mung_sector_handler3",
    "cd_command_start",
    "xa_start",
    "xa_sector_handler",
    "cd_position_check",
    "cd_file_sector_handler",
    "cd_task4_start",
    "str_out_dma_done",
    "str_out_dma_done_flip",
    "script_str_out_dma_done",
    "script_str_out_dma_done_flip",
    "tournsel_picture_strip_done",
    "tracksel_picture_strip_done",
    "card_event_callback",
    "card_slot_set_status",
    "load_game_scan_advance"};

static int b72b_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2], cycles = 0u;
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b72b_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0, &cycles))
        return 0;
    if (cycles != 0u)
        psx_advance_cycles(cycles);
    cpu->gpr[2] = v0;
    ++g_calls_b72b[fn];
    return 1;
}

static void register_batch72b(void)
{
    int i;
    for (i = 0; i < MMR_B72B_COUNT; ++i)
        g_calls_b72b[i] = 0;
}
/* batch 73 73a: one adapter; the argument is the row of the core's function table. These also run inside interrupt handlers:
 * the only statics written are g_b10_cpu / g_b39_cpu, the wait hook of batch 72 and this batch's counters. The hardware
 * registers are reached by k_guest (psx_mod_read_word / write_word: the decode of a guest load or store). */
static uint64_t g_calls_b73a[MMR_B73A_COUNT];
static const char* const k_b73a_names[MMR_B73A_COUNT] = {
    "b73a_dec_dctvlc_size",
    "b73a_dec_dctvlc",
    "b73a_dec_dct_reset",
    "b73a_dec_dctin",
    "b73a_dec_dctout",
    "b73a_dec_dctout_callback",
    "b73a_mdec_reset_mode",
    "b73a_mdec_in_start",
    "b73a_mdec_out_start",
    "b73a_mdec_in_sync",
    "b73a_mdec_out_sync",
    "b73a_mdec_status",
    "b73a_mdec_timeout",
    "b73b_mdec_vlc_table_build",
    "b73b_mdec_init",
    "b73b_mdec_in_dma",
    "b73b_mdec_out_dma",
    "b73b_mdec_callback_set",
    "b73b_mdec_reset",
    "b73b_mdec_dma_start_in",
    "b73b_mdec_dma_start_out",
    "b73b_mdec_in_sync",
    "b73b_mdec_out_sync",
    "b73b_mdec_status_read",
    "b73b_mdec_timeout_reset",
    "b73b_mdec_vlc_decode",
    "b73b_mdec_header_read",
    "b73b_mdec_vlc_size_set",
    "b73c_script_dec_dctvlc_size",
    "b73c_script_dec_dctvlc",
    "b73c_script_dec_dct_reset",
    "b73c_script_dec_dctin",
    "b73c_script_dec_dctout",
    "b73c_script_dec_dctin_callback",
    "b73c_script_dec_dctout_callback",
    "b73c_script_mdec_reset_mode",
    "b73c_script_mdec_in_start",
    "b73c_script_mdec_out_start",
    "b73c_script_mdec_in_sync",
    "b73c_script_mdec_out_sync",
    "b73c_script_mdec_status",
    "b73c_script_mdec_timeout",
    "b73d_mdec_vlc_table_build",
    "b73d_mdec_init",
    "b73d_mdec_in_dma",
    "b73d_mdec_out_dma",
    "b73d_mdec_callback_set",
    "b73d_mdec_reset",
    "b73d_mdec_dma_start_in",
    "b73d_mdec_dma_start_out",
    "b73d_mdec_in_sync",
    "b73d_mdec_out_sync",
    "b73d_mdec_status_read",
    "b73d_mdec_timeout_reset",
    "b73d_mdec_vlc_decode",
    "b73d_mdec_header_read",
    "b73d_mdec_vlc_size_set"};

static int b73a_run(struct CPUState* cpu, uint32_t fn)
{
    const uint32_t a[4] = {cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7]};
    uint32_t v0 = cpu->gpr[2], cycles = 0u;
    g_b10_cpu = g_b39_cpu = cpu;
    mmr_b72a_wait_pass = b72a_wait_pass;
    if (!mmr_b73a_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0, &cycles))
        return 0;
    if (cycles != 0u)
        psx_advance_cycles(cycles);
    cpu->gpr[2] = v0;
    ++g_calls_b73a[fn];
    return 1;
}

static void register_batch73a(void)
{
    int i;
    for (i = 0; i < MMR_B73A_COUNT; ++i)
        g_calls_b73a[i] = 0;
}
/* ---- batch 74 74a: the option packages replace these addresses inside the recompiled body, and an override runs before
 * the body: each adapter asks the option first. 1 from the option = it did the whole function (the recompiled entry
 * returns there without charging a cycle, so nothing is charged; pc = 0 as after any handled override, the dispatcher
 * sets the return address itself). 0 = no option, or one that only changed an argument: the registers are read after.
 * The rows are registered with FO_CREDIT_SELF (b74a_option_address), so the credit is charged here. */
#define B74A_FIX_MUL_ADDRESS 0x80019CC0u
#define B74A_FIX_MUL_CREDIT  7u

static int b74a_option(struct CPUState* cpu, uint32_t address)
{
    if (!psx_mod_try_function_replacement(cpu, address))
        return 0;
    cpu->pc = 0u;
    return 1;
}

/* thousands of calls a frame: nothing but the product */
static int ov_b74a_fix_mul(struct CPUState* cpu)
{
    if (b74a_option(cpu, B74A_FIX_MUL_ADDRESS))
        return 1;
    cpu->gpr[2] = mmr_b74a_fix_mul(cpu->gpr[4], cpu->gpr[5]);
    psx_advance_cycles(B74A_FIX_MUL_CREDIT);
    return 1;
}

static const struct { uint32_t address, credit; const char* name; } k_b74a[MMR_B74A_COUNT] = {
    {0x80038F3Cu, 65u, "b74ae_racer_apply_tuning"},
    {0x80042C24u, 25u, "b74ae_player_character_open"},
    {0x80042D5Cu, 26u, "b74ae_character_open"},
    {0x800430E0u, 30u, "b74ae_circuit_open"},
    {0x8002334Cu, 14u, "b74ae_camera_preset_select"},
};
static uint64_t g_calls_b74a[MMR_B74A_COUNT];

static int b74a_option_address(uint32_t address)
{
    uint32_t i;
    for (i = 0; i < MMR_B74A_COUNT; ++i)
        if (k_b74a[i].address == address)
            return 1;
    return address == B74A_FIX_MUL_ADDRESS;
}

static int b74a_run(struct CPUState* cpu, uint32_t fn)
{
    uint32_t a[4], v0, cycles = 0u;
    if (b74a_option(cpu, k_b74a[fn].address))
        return 1;
    a[0] = cpu->gpr[4];
    a[1] = cpu->gpr[5];
    a[2] = cpu->gpr[6];
    a[3] = cpu->gpr[7];
    v0 = cpu->gpr[2];
    g_b10_cpu = g_b39_cpu = cpu;
    if (!mmr_b74a_run(&k_guest, &k_calls, fn, cpu->gpr[29], a, &v0, &cycles))
        return 0;                       /* the original body asks the option again: it answers the same */
    psx_advance_cycles(k_b74a[fn].credit + cycles);
    cpu->gpr[2] = v0;
    ++g_calls_b74a[fn];
    return 1;
}

static int ov_b74a_racer_apply_tuning(struct CPUState* cpu) { return b74a_run(cpu, MMR_B74A_APPLY_TUNING); }
static int ov_b74a_player_character_open(struct CPUState* cpu) { return b74a_run(cpu, MMR_B74A_PLAYER_CHARACTER_OPEN); }
static int ov_b74a_character_open(struct CPUState* cpu) { return b74a_run(cpu, MMR_B74A_CHARACTER_OPEN); }
static int ov_b74a_circuit_open(struct CPUState* cpu) { return b74a_run(cpu, MMR_B74A_CIRCUIT_OPEN); }
static int ov_b74a_camera_preset_select(struct CPUState* cpu) { return b74a_run(cpu, MMR_B74A_CAMERA_PRESET_SELECT); }

static void register_batch74a(void)
{
    int i;
    for (i = 0; i < MMR_B74A_COUNT; ++i)
        g_calls_b74a[i] = 0;
}
/* B47B-adapter end */




static void register_batch31c(void)
{
    int i;
    for (i = 0; i < B31C_COUNT; ++i)
        g_calls_b31c[i] = 0;
}

static void register_batch31b(void)
{
    int i;
    for (i = 0; i < B31B_COUNT; ++i)
        g_calls_b31b[i] = 0;
}

static void register_batch31a(void)
{
    int i;
    for (i = 0; i < B31A_COUNT; ++i)
        g_calls_b31a[i] = 0;
}

static void register_batch28b(void)
{
    int i;
    for (i = 0; i < B28B_COUNT; ++i)
        g_calls_b28b[i] = 0;
}

static void register_batch28a(void)
{
    int i;
    for (i = 0; i < B28A_COUNT; ++i)
        g_calls_b28a[i] = 0;
}

static void register_batch27c(void)
{
    int i;
    for (i = 0; i < B27C_COUNT; ++i)
        g_calls_b27c[i] = 0;
}

static void register_batch18c(void)
{
    int i;
    for (i = 0; i < B18C_COUNT; ++i)
        g_calls_b18c[i] = 0;
}

static void register_batch18b(void)
{
    int i;
    for (i = 0; i < B18B_COUNT; ++i)
        g_calls_b18b[i] = 0;
}

static void register_batch18a(void)
{
    int i;
    for (i = 0; i < B18A_COUNT; ++i)
        g_calls_b18a[i] = 0;
}

static void register_batch17(void)
{
    int i;
    for (i = 0; i < B17_COUNT; ++i)
        g_calls_b17[i] = 0;
}

static void register_batch14(void)
{
    int i;
    for (i = 0; i < B14_COUNT; ++i)
        g_calls_b14[i] = 0;
}

static void register_batch13(void)
{
    int i;
    for (i = 0; i < B13_COUNT; ++i)
        g_calls_b13[i] = 0;
}

static void register_batch12(void)
{
    int i;
    for (i = 0; i < B12_COUNT; ++i)
        g_calls_b12[i] = 0;
}

static void decomp_activate(void)
{
    g_calls_trigger = g_calls_material = 0;
    g_calls_fix_div = g_calls_vec_scale = g_calls_vec_div = g_calls_vec_dot = 0;
    g_calls_vec_cross = g_calls_feature_on = g_calls_pad_action = g_calls_node_get = 0;
    g_calls_material_get = g_calls_move_mode = g_calls_poly_trigger = g_calls_poly_material = 0;
    g_calls_racer_part_node = 0;
    g_calls_racer_at_rank = 0;
    g_calls_racer_root_matrix = 0;
    g_calls_racer_heading_to_node = 0;
    g_calls_pad_is_connected = 0;
    g_calls_pad_port_type = 0;
    g_calls_player_port = 0;
    g_calls_pad_config = 0;
    g_calls_state_get = 0;
    g_calls_state_pending = 0;
    g_calls_state_info_flags = 0;
    g_calls_state_flags_of_slot = 0;
    g_calls_state_just_entered = 0;
    g_calls_matrix_identity = 0;
    g_calls_instance_set_position = 0;
    g_calls_racer_add_external_push = 0;
    register_batch4();
    register_batch5();
    register_batch6();
    register_batch7();
    register_batch8();
    register_batch9();
    register_batch10();
    register_batch11();
    register_batch12();
    register_batch13();
    register_batch14();
    register_batch15();
    register_batch16();
    register_batch17();
    register_batch18a();
    register_batch18b();
    register_batch18c();
    register_batch19a();
    register_batch19b();
    register_batch19c();
    register_batch20a();
    register_batch20b();
    register_batch20c();
    register_batch21a();
    register_batch21b();
    register_batch21c();
    register_batch22a();
    register_batch22b();
    register_batch22c();
    register_batch23a();
    register_batch23b();
    register_batch23c();
    register_batch24a();
    register_batch24b();
    register_batch24c();
    register_batch25a();
    register_batch25b();
    register_batch25c();
    register_batch26a();
    register_batch26b();
    register_batch26c();
    register_batch27a();
    register_batch27b();
    register_batch27c();
    register_batch28a();
    register_batch28b();
    register_batch28c();
    register_batch29a();
    register_batch29b();
    register_batch29c();
    register_batch30a();
    register_batch30b();
    register_batch30c();
    register_batch31a();
    register_batch31b();
    register_batch31c();
    register_batch32a();
    register_batch33a();
    register_batch33b();
    register_batch33c();
    register_batch34a();
    register_batch34b();
    register_batch35a();
    register_batch35b();
    register_batch36a();
    register_batch36b();
    register_batch37a();
    register_batch37b();
    register_batch38a();
    register_batch38b();
    register_batch39();
    register_batch39a();
        register_batch39b();
    for (int i = 0; i < B40A_COUNT; ++i)
        g_calls_b40a[i] = 0;

    register_batch40b();
    register_batch41a();
    register_batch41b();
    register_batch42a();
    register_batch42b();
    register_batch43a();
    register_batch43b();
    register_batch44a();
    register_batch44b();
    register_batch45a();
    register_batch45b();
    register_batch46a();
    register_batch46b();
    /* ---- b47a register begin ---- */
    register_batch47a();
    /* ---- b47a register end ---- */
/* B47B-register begin */
    register_batch47b();
    register_batch48a();
    register_batch48d();
    register_batch48b();
    register_batch48c();
    register_batch49a();
    register_batch49b();
    register_batch50a();
    register_batch50b();
    g_calls_b51a = 0;
    register_batch51b();
    register_batch52a();
    register_batch52b();
    register_batch53a();
    register_batch53b();
    register_batch54a();
    register_batch54b();
    register_batch55a();
    register_batch55b();
    register_batch56a();
    register_batch56b();
    register_batch57a();
    register_batch57b();
    register_batch58a();
    register_batch58b();
    register_batch59a();
    register_batch59b();
    register_batch60a();
    register_batch60b();
    register_batch61a();
    register_batch61b();
    register_batch62a();
    register_batch62b();
    register_batch63a();
    register_batch63b();
    register_batch63c();
    register_batch64a();
    register_batch65a();
    register_batch65b();
    register_batch66a();
    register_batch67a();
    register_batch67b();
    register_batch68a();
    register_batch68b();
    register_batch69a();
    register_batch69b();
    register_batch70a();
    register_batch70b();
    register_batch71a();
    register_batch71b();
    register_batch72a();
    register_batch72b();
    register_batch73a();
    register_batch74a();
/* B47B-register end */
}

static int decomp_stats(const char* args, char* reply, int cap)
{
    (void)args;
    snprintf(reply, (size_t)cap,
             "trigger=%llu material=%llu fix_div=%llu vec_scale=%llu vec_div=%llu vec_dot=%llu "
             "vec_cross=%llu feature_on=%llu pad_action=%llu node_get=%llu material_get=%llu "
             "move_mode=%llu poly_trigger=%llu poly_material=%llu "
             "racer_part_node=%llu racer_at_rank=%llu racer_root_matrix=%llu racer_heading_to_node=%llu pad_is_connected=%llu pad_port_type=%llu player_port=%llu pad_config=%llu state_get=%llu state_pending=%llu state_info_flags=%llu state_flags_of_slot=%llu state_just_entered=%llu matrix_identity=%llu instance_set_position=%llu racer_add_external_push=%llu",
             (unsigned long long)g_calls_trigger, (unsigned long long)g_calls_material,
             (unsigned long long)g_calls_fix_div, (unsigned long long)g_calls_vec_scale,
             (unsigned long long)g_calls_vec_div, (unsigned long long)g_calls_vec_dot,
             (unsigned long long)g_calls_vec_cross, (unsigned long long)g_calls_feature_on,
             (unsigned long long)g_calls_pad_action, (unsigned long long)g_calls_node_get,
             (unsigned long long)g_calls_material_get, (unsigned long long)g_calls_move_mode,
             (unsigned long long)g_calls_poly_trigger, (unsigned long long)g_calls_poly_material,
             (unsigned long long)g_calls_racer_part_node, (unsigned long long)g_calls_racer_at_rank, (unsigned long long)g_calls_racer_root_matrix, (unsigned long long)g_calls_racer_heading_to_node, (unsigned long long)g_calls_pad_is_connected, (unsigned long long)g_calls_pad_port_type, (unsigned long long)g_calls_player_port, (unsigned long long)g_calls_pad_config, (unsigned long long)g_calls_state_get, (unsigned long long)g_calls_state_pending, (unsigned long long)g_calls_state_info_flags, (unsigned long long)g_calls_state_flags_of_slot, (unsigned long long)g_calls_state_just_entered, (unsigned long long)g_calls_matrix_identity, (unsigned long long)g_calls_instance_set_position, (unsigned long long)g_calls_racer_add_external_push);
    {                                                 /* batch 4 counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B4_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b4_names[i],
                                     (unsigned long long)g_calls_b4[i]);
    }
    {                                                 /* batch 5 counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B5_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b5_names[i],
                                     (unsigned long long)g_calls_b5[i]);
    }
    {                                                 /* batch 6 counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B6_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b6_names[i],
                                     (unsigned long long)g_calls_b6[i]);
    }
    {                                                 /* batch 7 counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B7_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b7_names[i],
                                     (unsigned long long)g_calls_b7[i]);
    }
    {                                                 /* batch 8 counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B8_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b8_names[i],
                                     (unsigned long long)g_calls_b8[i]);
    }
    {                                                 /* batch 9 counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B9_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b9_names[i],
                                     (unsigned long long)g_calls_b9[i]);
    }
    {                                                 /* batch 10 counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B10_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b10_names[i],
                                     (unsigned long long)g_calls_b10[i]);
    }
    {                                                 /* batch 11 counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B11_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b11_names[i],
                                     (unsigned long long)g_calls_b11[i]);
    }
    {                                                 /* batch 12 counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B12_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b12_names[i],
                                     (unsigned long long)g_calls_b12[i]);
    }
    {                                                 /* batch 13 counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B13_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b13_names[i],
                                     (unsigned long long)g_calls_b13[i]);
    }
    {                                                 /* batch 14 counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B14_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b14_names[i],
                                     (unsigned long long)g_calls_b14[i]);
    }
    {                                                 /* batch 15 counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B15_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b15_names[i],
                                     (unsigned long long)g_calls_b15[i]);
    }
    {                                                 /* batch 16 counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B16_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b16_names[i],
                                     (unsigned long long)g_calls_b16[i]);
    }
    {                                                 /* batch 17 counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B17_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b17_names[i],
                                     (unsigned long long)g_calls_b17[i]);
    }
    {                                                 /* batch 18 18a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B18A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b18a_names[i],
                                     (unsigned long long)g_calls_b18a[i]);
    }
    {                                                 /* batch 18 18b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B18B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b18b_names[i],
                                     (unsigned long long)g_calls_b18b[i]);
    }
    {                                                 /* batch 18 18c counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B18C_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b18c_names[i],
                                     (unsigned long long)g_calls_b18c[i]);
    }
    {                                                 /* batch 19 19a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B19A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b19a_names[i],
                                     (unsigned long long)g_calls_b19a[i]);
    }
    {                                                 /* batch 19 19b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B19B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b19b_names[i],
                                     (unsigned long long)g_calls_b19b[i]);
    }
    {                                                 /* batch 19 19c counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B19C_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b19c_names[i],
                                     (unsigned long long)g_calls_b19c[i]);
    }
    {                                                 /* batch 20 20a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B20A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b20a_names[i],
                                     (unsigned long long)g_calls_b20a[i]);
    }
    {                                                 /* batch 20 20b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B20B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b20b_names[i],
                                     (unsigned long long)g_calls_b20b[i]);
    }
    {                                                 /* batch 20 20c counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B20C_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b20c_names[i],
                                     (unsigned long long)g_calls_b20c[i]);
    }
    {                                                 /* batch 21 21a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B21A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b21a_names[i],
                                     (unsigned long long)g_calls_b21a[i]);
    }
    {                                                 /* batch 21 21b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B21B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b21b_names[i],
                                     (unsigned long long)g_calls_b21b[i]);
    }
    {                                                 /* batch 21 21c counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B21C_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b21c_names[i],
                                     (unsigned long long)g_calls_b21c[i]);
    }
    {                                                 /* batch 22 22a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B22A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b22a_names[i],
                                     (unsigned long long)g_calls_b22a[i]);
    }
    {                                                 /* batch 22 22b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B22B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b22b_names[i],
                                     (unsigned long long)g_calls_b22b[i]);
    }
    {                                                 /* batch 22 22c counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B22C_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b22c_names[i],
                                     (unsigned long long)g_calls_b22c[i]);
    }
    {                                                 /* batch 23 23a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B23A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b23a_names[i],
                                     (unsigned long long)g_calls_b23a[i]);
    }
    {                                                 /* batch 23 23b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B23B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b23b_names[i],
                                     (unsigned long long)g_calls_b23b[i]);
    }
    {                                                 /* batch 23 23c counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B23C_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b23c_names[i],
                                     (unsigned long long)g_calls_b23c[i]);
    }
    {                                                 /* batch 24 24a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B24A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b24a_names[i],
                                     (unsigned long long)g_calls_b24a[i]);
    }
    {                                                 /* batch 24 24b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B24B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b24b_names[i],
                                     (unsigned long long)g_calls_b24b[i]);
    }
    {                                                 /* batch 24 24c counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B24C_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b24c_names[i],
                                     (unsigned long long)g_calls_b24c[i]);
    }
    {                                                 /* batch 25 25a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B25A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b25a_names[i],
                                     (unsigned long long)g_calls_b25a[i]);
    }
    {                                                 /* batch 25 25b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B25B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b25b_names[i],
                                     (unsigned long long)g_calls_b25b[i]);
    }
    {                                                 /* batch 25 25c counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B25C_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b25c_names[i],
                                     (unsigned long long)g_calls_b25c[i]);
    }
    {                                                 /* batch 26 26a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B26A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b26a_names[i],
                                     (unsigned long long)g_calls_b26a[i]);
    }
    {                                                 /* batch 26 26b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B26B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b26b_names[i],
                                     (unsigned long long)g_calls_b26b[i]);
    }
    {                                                 /* batch 26 26c counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B26C_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b26c_names[i],
                                     (unsigned long long)g_calls_b26c[i]);
    }
    {                                                 /* batch 27 27a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B27A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b27a_names[i],
                                     (unsigned long long)g_calls_b27a[i]);
    }
    {                                                 /* batch 27 27b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B27B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b27b_names[i],
                                     (unsigned long long)g_calls_b27b[i]);
    }
    {                                                 /* batch 27 27c counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B27C_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b27c_names[i],
                                     (unsigned long long)g_calls_b27c[i]);
    }
    {                                                 /* batch 28 28a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B28A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b28a_names[i],
                                     (unsigned long long)g_calls_b28a[i]);
    }
    {                                                 /* batch 28 28b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B28B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b28b_names[i],
                                     (unsigned long long)g_calls_b28b[i]);
    }
    {                                                 /* batch 28 28c counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B28C_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b28c_names[i],
                                     (unsigned long long)g_calls_b28c[i]);
    }
    {                                                 /* batch 29 29a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B29A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b29a_names[i],
                                     (unsigned long long)g_calls_b29a[i]);
    }
    {                                                 /* batch 29 29b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B29B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b29b_names[i],
                                     (unsigned long long)g_calls_b29b[i]);
    }
    {                                                 /* batch 29 29c counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B29C_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b29c_names[i],
                                     (unsigned long long)g_calls_b29c[i]);
    }
    {                                                 /* batch 30 30a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B30A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b30a_names[i],
                                     (unsigned long long)g_calls_b30a[i]);
    }
    {                                                 /* batch 30 30b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B30B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b30b_names[i],
                                     (unsigned long long)g_calls_b30b[i]);
    }
    {                                                 /* batch 30 30c counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B30C_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b30c_names[i],
                                     (unsigned long long)g_calls_b30c[i]);
    }
    {                                                 /* batch 31 31a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B31A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b31a_names[i],
                                     (unsigned long long)g_calls_b31a[i]);
    }
    {                                                 /* batch 31 31b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B31B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b31b_names[i],
                                     (unsigned long long)g_calls_b31b[i]);
    }
    {                                                 /* batch 31 31c counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B31C_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b31c_names[i],
                                     (unsigned long long)g_calls_b31c[i]);
    }
    {                                                 /* batch 32 32a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B32A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b32a_names[i],
                                     (unsigned long long)g_calls_b32a[i]);
    }
    {                                                 /* batch 33 33a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B33A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b33a_names[i],
                                     (unsigned long long)g_calls_b33a[i]);
    }
    {                                                 /* batch 33 33b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B33B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b33b_names[i],
                                     (unsigned long long)g_calls_b33b[i]);
    }
    {                                                 /* batch 33 33c counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B33C_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b33c_names[i],
                                     (unsigned long long)g_calls_b33c[i]);
    }
    {                                                 /* batch 34 34a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B34A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b34a_names[i],
                                     (unsigned long long)g_calls_b34a[i]);
    }
    {                                                 /* batch 34 34b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B34B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b34b_names[i],
                                     (unsigned long long)g_calls_b34b[i]);
    }
    {                                                 /* batch 35 35a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B35A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b35a_names[i],
                                     (unsigned long long)g_calls_b35a[i]);
    }
    {                                                 /* batch 35 35b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B35B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b35b_names[i],
                                     (unsigned long long)g_calls_b35b[i]);
    }
    {
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B36A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b36a_names[i],
                                     (unsigned long long)g_calls_b36a[i]);
    }
    {                                                 /* batch 36 36b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B36B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b36b_names[i],
                                     (unsigned long long)g_calls_b36b[i]);
    }
    {                                                 /* batch 37 37a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B37A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b37a_names[i],
                                     (unsigned long long)g_calls_b37a[i]);
    }
    {                                                 /* batch 37 37b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B37B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b37b_names[i],
                                     (unsigned long long)g_calls_b37b[i]);
    }
    {                                                 /* batch 38 38a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B38A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b38a_names[i],
                                     (unsigned long long)g_calls_b38a[i]);
    }
    {                                                 /* batch 38 38b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B38B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b38b_names[i],
                                     (unsigned long long)g_calls_b38b[i]);
    }
    {                                                 /* batch 39 counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B39_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b39_names[i], (unsigned long long)g_calls_b39[i]);
    }
    {                                                 /* batch 39 39a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B39A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b39a_names[i], (unsigned long long)g_calls_b39a[i]);
    }
    {                                                 /* batch 39 39b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B39B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b39b_names[i],
                                     (unsigned long long)g_calls_b39b[i]);
    }
    {
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < B40A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b40a_names[i], (unsigned long long)g_calls_b40a[i]);
    }

    {                                                 /* batch 40 40b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B40B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b40b_names[i], (unsigned long long)g_calls_b40b[i]);
    }
    {                                                 /* batch 41 41a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B41A_HOOKS && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b41a_names[i], (unsigned long long)g_calls_b41a[i]);
    }
    {                                                 /* batch 41 41b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B41B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b41b_names[i], (unsigned long long)g_calls_b41b[i]);
    }
    {                                                 /* batch 42 42a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B42A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b42a_names[i], (unsigned long long)g_calls_b42a[i]);
    }
    {                                                 /* batch 42 42b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B42B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b42b_names[i], (unsigned long long)g_calls_b42b[i]);
    }
    {                                                 /* batch 43 43a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B43A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b43a_names[i], (unsigned long long)g_calls_b43a[i]);
    }
    {                                                 /* batch 43 43b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B43B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b43b_names[i], (unsigned long long)g_calls_b43b[i]);
    }
    {                                                 /* batch 44 44a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B44A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b44a_names[i], (unsigned long long)g_calls_b44a[i]);
    }
    {                                                 /* batch 44 44b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B44B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b44b_names[i], (unsigned long long)g_calls_b44b[i]);
    }
    {                                                 /* batch 45 45a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B45A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b45a_names[i], (unsigned long long)g_calls_b45a[i]);
    }
    {                                                 /* batch 45 45b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B45B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b45b_names[i], (unsigned long long)g_calls_b45b[i]);
    }
    {                                                 /* batch 46 46a counters, same reply */
        int i;
        size_t used = strlen(reply);
        for (i = 0; i < MMR_B46A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b46a_names[i], (unsigned long long)g_calls_b46a[i]);
    }
    {                                                 /* batch 46 46b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B46B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b46b_names[i], (unsigned long long)g_calls_b46b[i]);
    }
    /* ---- b47a counter begin ---- */
    {                                                 /* batch 47 47a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B47A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b47a_names[i], (unsigned long long)g_calls_b47a[i]);
    }
    /* ---- b47a counter end ---- */
/* B47B-counter begin */
    {                                                 /* batch 47 47b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B47B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b47b_names[i], (unsigned long long)g_calls_b47b[i]);
    }
    {                                                 /* batch 48 48a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B48A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b48a_names[i], (unsigned long long)g_calls_b48a[i]);
    }
    {                                                 /* batch 48 48d counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B48D_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b48d_names[i], (unsigned long long)g_calls_b48d[i]);
    }
    {                                                 /* batch 48 48b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B48B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b48b_names[i], (unsigned long long)g_calls_b48b[i]);
    }
    {                                                 /* batch 48 48c counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B48C_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b48c_names[i], (unsigned long long)g_calls_b48c[i]);
    }
    {                                                 /* batch 49 49a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B49A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b49a_names[i], (unsigned long long)g_calls_b49a[i]);
    }
    {                                                 /* batch 49 49b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B49B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b49b_names[i], (unsigned long long)g_calls_b49b[i]);
    }
    {                                                 /* batch 50 50a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B50A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b50a_names[i], (unsigned long long)g_calls_b50a[i]);
    }
    {                                                 /* batch 50 50b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B50B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b50b_names[i], (unsigned long long)g_calls_b50b[i]);
    }
    {                                                 /* batch 51 51a counter, same reply */
        const size_t used = strlen(reply);
        if (used < (size_t)cap)
            snprintf(reply + used, (size_t)cap - used, " vs_volumes=%llu", (unsigned long long)g_calls_b51a);
    }
    {                                                 /* batch 51 51b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B51B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b51b_names[i], (unsigned long long)g_calls_b51b[i]);
    }
    {                                                 /* batch 52 52a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B52A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b52a_names[i], (unsigned long long)g_calls_b52a[i]);
    }
    {                                                 /* batch 52 52b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B52B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b52b_names[i], (unsigned long long)g_calls_b52b[i]);
    }
    {                                                 /* batch 53 53a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B53A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b53a_names[i], (unsigned long long)g_calls_b53a[i]);
    }
    {                                                 /* batch 53 53b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B53B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b53b_names[i], (unsigned long long)g_calls_b53b[i]);
    }
    {                                                 /* batch 54 54a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B54A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b54a_names[i], (unsigned long long)g_calls_b54a[i]);
    }
    {                                                 /* batch 54 54b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B54B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b54b_names[i], (unsigned long long)g_calls_b54b[i]);
    }
    {                                                 /* batch 55 55a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B55A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b55a_names[i], (unsigned long long)g_calls_b55a[i]);
    }
    {                                                 /* batch 55 55b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B55B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b55b_names[i], (unsigned long long)g_calls_b55b[i]);
    }
    {                                                 /* batch 56 56a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B56A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b56a_names[i], (unsigned long long)g_calls_b56a[i]);
    }
    {                                                 /* batch 56 56b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B56B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b56b_names[i], (unsigned long long)g_calls_b56b[i]);
    }
    {                                                 /* batch 57 57a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B57A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b57a_names[i], (unsigned long long)g_calls_b57a[i]);
    }
    {                                                 /* batch 57 57b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B57B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b57b_names[i], (unsigned long long)g_calls_b57b[i]);
    }
    {                                                 /* batch 58 58a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B58A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b58a_names[i], (unsigned long long)g_calls_b58a[i]);
    }
    {                                                 /* batch 58 58b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B58B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b58b_names[i], (unsigned long long)g_calls_b58b[i]);
    }
    {                                                 /* batch 59 59a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B59A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b59a_names[i], (unsigned long long)g_calls_b59a[i]);
    }
    {                                                 /* batch 59 59b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B59B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b59b_names[i], (unsigned long long)g_calls_b59b[i]);
    }
    {                                                 /* batch 60 60a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B60A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b60a_names[i], (unsigned long long)g_calls_b60a[i]);
    }
    {                                                 /* batch 60 60b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B60B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b60b_names[i], (unsigned long long)g_calls_b60b[i]);
    }
    {                                                 /* batch 61 61a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B61A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b61a_names[i], (unsigned long long)g_calls_b61a[i]);
    }
    {                                                 /* batch 61 61b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B61B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b61b_names[i], (unsigned long long)g_calls_b61b[i]);
    }
    {                                                 /* batch 62 62a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B62A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b62a_names[i], (unsigned long long)g_calls_b62a[i]);
    }
    {                                                 /* batch 62 62b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B62B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b62b_names[i], (unsigned long long)g_calls_b62b[i]);
    }
    {                                                 /* batch 63 63a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B63A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b63a_names[i], (unsigned long long)g_calls_b63a[i]);
    }
    {                                                 /* batch 63 63b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B63B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b63b_names[i], (unsigned long long)g_calls_b63b[i]);
    }
    {                                                 /* batch 63 63c counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B63C_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b63c_names[i], (unsigned long long)g_calls_b63c[i]);
    }
    {                                                 /* batch 64 64a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B64A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b64a_names[i], (unsigned long long)g_calls_b64a[i]);
    }
    {                                                 /* batch 65 65a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B65A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b65a_names[i], (unsigned long long)g_calls_b65a[i]);
    }
    {                                                 /* batch 65 65b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B65B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b65b_names[i], (unsigned long long)g_calls_b65b[i]);
    }
    {                                                 /* batch 66 66a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B66A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b66a_names[i], (unsigned long long)g_calls_b66a[i]);
    }
    {                                                 /* batch 67 67a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B67A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b67a_names[i], (unsigned long long)g_calls_b67a[i]);
    }
    {                                                 /* batch 67 67b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B67B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b67b_names[i], (unsigned long long)g_calls_b67b[i]);
    }
    {                                                 /* batch 68 68a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B68A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b68a_names[i], (unsigned long long)g_calls_b68a[i]);
    }
    {                                                 /* batch 68 68b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B68B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b68b_names[i], (unsigned long long)g_calls_b68b[i]);
    }
    {                                                 /* batch 69 69a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B69A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b69a_names[i], (unsigned long long)g_calls_b69a[i]);
    }
    {                                                 /* batch 69 69b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B69B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b69b_names[i], (unsigned long long)g_calls_b69b[i]);
    }
    {                                                 /* batch 70 70a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B70A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b70a_names[i], (unsigned long long)g_calls_b70a[i]);
    }
    {                                                 /* batch 70 70b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B70B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b70b_names[i], (unsigned long long)g_calls_b70b[i]);
    }
    {                                                 /* batch 71 71a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B71A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b71a_names[i], (unsigned long long)g_calls_b71a[i]);
    }
    {                                                 /* batch 71 71b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B71B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b71b_names[i], (unsigned long long)g_calls_b71b[i]);
    }
    {                                                 /* batch 72 72a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B72A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b72a_names[i], (unsigned long long)g_calls_b72a[i]);
    }
    {                                                 /* batch 72 72b counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B72B_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b72b_names[i], (unsigned long long)g_calls_b72b[i]);
    }
    {                                                 /* batch 73 73a counters, same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B73A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b73a_names[i], (unsigned long long)g_calls_b73a[i]);
    }
    {                                                 /* batch 74 74a counters (FixMul has none), same reply */
        size_t used = strlen(reply);
        int i;
        for (i = 0; i < MMR_B74A_COUNT && used < (size_t)cap; ++i)
            used += (size_t)snprintf(reply + used, (size_t)cap - used, " %s=%llu", k_b74a[i].name, (unsigned long long)g_calls_b74a[i]);
    }
/* B47B-counter end */
    
    return 0;
}

/* Function overrides (runtime/include/func_override.h, package-gated through
 * psx_mod_register_function_override): armed only while the package plan selects the
 * plugin "mmr.decomp.floor". They need no game.toml entry and no regeneration, and the
 * table holds up to 4096 overrides (the old mod_function_entry_funcs path stops at 64).
 * GAME.BIN entries carry the first four instruction words of the original as a residency
 * guard, so nothing fires while another overlay sits at that address.
 * credit = guest cycles charged per handled call: the original's straight-line length up
 * to its jr ra (instructions, a lower bound; loops, loads and mult/div latency are not
 * counted). To be replaced by measured costs for the hot functions. */
static int ov_b4_cell_speed_hint(struct CPUState* cpu) { return b4_cell_speed_hint(cpu, 0u); }
static int ov_b4_object_position_get(struct CPUState* cpu) { return b4_object_position_get(cpu, 0u); }
static int ov_b4_trigger_fall_reason(struct CPUState* cpu) { return b4_trigger_fall_reason(cpu, 0u); }
static int ov_b4_best_lap_compare(struct CPUState* cpu) { return b4_best_lap_compare(cpu, 0u); }
static int ov_b4_angle_midpoint(struct CPUState* cpu) { return b4_angle_midpoint(cpu, 0u); }
static int ov_b4_racer_effect_unlink(struct CPUState* cpu) { return b4_racer_effect_unlink(cpu, 0u); }
static int ov_b4_dust_effect_update(struct CPUState* cpu) { return b4_dust_effect_update(cpu, 0u); }
static int ov_b4_ghost_is_new_best(struct CPUState* cpu) { return b4_ghost_is_new_best(cpu, 0u); }
static int ov_b4_ghost_disarm(struct CPUState* cpu) { return b4_ghost_disarm(cpu, 0u); }
static int ov_b4_target_marks_age(struct CPUState* cpu) { return b4_target_marks_age(cpu, 0u); }
static int ov_b4_find_roach1(struct CPUState* cpu) { return b4_find_roach1(cpu, 0u); }
static int ov_b4_find_waldo(struct CPUState* cpu) { return b4_find_waldo(cpu, 0u); }
static int ov_b4_find_beatbox(struct CPUState* cpu) { return b4_find_beatbox(cpu, 0u); }
static int ov_b4_find_toxin(struct CPUState* cpu) { return b4_find_toxin(cpu, 0u); }
static int ov_b4_find_roach2(struct CPUState* cpu) { return b4_find_roach2(cpu, 0u); }
static int ov_b4_find_vortex(struct CPUState* cpu) { return b4_find_vortex(cpu, 0u); }
static int ov_trigger_code(struct CPUState* cpu) { return trigger_code(cpu, 0u); }
static int ov_material(struct CPUState* cpu) { return material(cpu, 0u); }
static int ov_fix_div(struct CPUState* cpu) { return fix_div(cpu, 0u); }
static int ov_vec_scale(struct CPUState* cpu) { return vec_scale(cpu, 0u); }
static int ov_vec_div(struct CPUState* cpu) { return vec_div(cpu, 0u); }
static int ov_vec_dot(struct CPUState* cpu) { return vec_dot(cpu, 0u); }
static int ov_vec_cross(struct CPUState* cpu) { return vec_cross(cpu, 0u); }
static int ov_feature_on(struct CPUState* cpu) { return feature_on(cpu, 0u); }
static int ov_pad_action(struct CPUState* cpu) { return pad_action(cpu, 0u); }
static int ov_node_get(struct CPUState* cpu) { return node_get(cpu, 0u); }
static int ov_material_get(struct CPUState* cpu) { return material_get(cpu, 0u); }
static int ov_move_mode(struct CPUState* cpu) { return move_mode(cpu, 0u); }
static int ov_poly_trigger(struct CPUState* cpu) { return poly_trigger(cpu, 0u); }
static int ov_poly_material(struct CPUState* cpu) { return poly_material(cpu, 0u); }
static int ov_racer_part_node(struct CPUState* cpu) { return racer_part_node(cpu, 0u); }
static int ov_racer_at_rank(struct CPUState* cpu) { return racer_at_rank(cpu, 0u); }
static int ov_racer_root_matrix(struct CPUState* cpu) { return racer_root_matrix(cpu, 0u); }
static int ov_racer_heading_to_node(struct CPUState* cpu) { return racer_heading_to_node(cpu, 0u); }
static int ov_pad_is_connected(struct CPUState* cpu) { return pad_is_connected(cpu, 0u); }
static int ov_pad_port_type(struct CPUState* cpu) { return pad_port_type(cpu, 0u); }
static int ov_player_port(struct CPUState* cpu) { return player_port(cpu, 0u); }
static int ov_pad_config(struct CPUState* cpu) { return pad_config(cpu, 0u); }
static int ov_state_get(struct CPUState* cpu) { return state_get(cpu, 0u); }
static int ov_state_pending(struct CPUState* cpu) { return state_pending(cpu, 0u); }
static int ov_state_info_flags(struct CPUState* cpu) { return state_info_flags(cpu, 0u); }
static int ov_state_flags_of_slot(struct CPUState* cpu) { return state_flags_of_slot(cpu, 0u); }
static int ov_state_just_entered(struct CPUState* cpu) { return state_just_entered(cpu, 0u); }
static int ov_matrix_identity(struct CPUState* cpu) { return matrix_identity(cpu, 0u); }
static int ov_instance_set_position(struct CPUState* cpu) { return instance_set_position(cpu, 0u); }
static int ov_racer_add_external_push(struct CPUState* cpu) { return racer_add_external_push(cpu, 0u); }

static int ov_b5_set_braking(struct CPUState* cpu) { return b5_set_braking(cpu, 0u); }
static int ov_b5_vibration_is_on(struct CPUState* cpu) { return b5_vibration_is_on(cpu, 0u); }
static int ov_b5_part_position_get(struct CPUState* cpu) { return b5_part_position_get(cpu, 0u); }
static int ov_b5_pad_digital_steer_get(struct CPUState* cpu) { return b5_pad_digital_steer_get(cpu, 0u); }
static int ov_b5_fall_effect14_update(struct CPUState* cpu) { return b5_fall_effect14_update(cpu, 0u); }
static int ov_b5_state34_fx_update(struct CPUState* cpu) { return b5_state34_fx_update(cpu, 0u); }
static int ov_b5_state54_exit(struct CPUState* cpu) { return b5_state54_exit(cpu, 0u); }
static int ov_b5_state55_exit(struct CPUState* cpu) { return b5_state55_exit(cpu, 0u); }
static int ov_b5_state13_53_exit(struct CPUState* cpu) { return b5_state13_53_exit(cpu, 0u); }
static int ov_b5_state33_exit(struct CPUState* cpu) { return b5_state33_exit(cpu, 0u); }
static int ov_b5_state48_exit(struct CPUState* cpu) { return b5_state48_exit(cpu, 0u); }
static int ov_b5_state45_exit(struct CPUState* cpu) { return b5_state45_exit(cpu, 0u); }
static int ov_b5_state37_enter(struct CPUState* cpu) { return b5_state37_enter(cpu, 0u); }
static int ov_b5_pause_owner_claim(struct CPUState* cpu) { return b5_pause_owner_claim(cpu, 0u); }
static int ov_b5_in_attack_or_respawn(struct CPUState* cpu) { return b5_in_attack_or_respawn(cpu, 0u); }
static int ov_b5_is_racing(struct CPUState* cpu) { return b5_is_racing(cpu, 0u); }
static int ov_b5_still_racing(struct CPUState* cpu) { return b5_still_racing(cpu, 0u); }
static int ov_b5_attack_buttons_read(struct CPUState* cpu) { return b5_attack_buttons_read(cpu, 0u); }
static int ov_b5_material_update(struct CPUState* cpu) { return b5_material_update(cpu, 0u); }
static int ov_b5_trigger_code(struct CPUState* cpu) { return b5_trigger_code(cpu, 0u); }

static int ov_b6_external_push(struct CPUState* cpu) { return b6_external_push(cpu, 0u); }
static int ov_b6_stop_motion(struct CPUState* cpu) { return b6_stop_motion(cpu, 0u); }
static int ov_b6_cell_racing_node(struct CPUState* cpu) { return b6_cell_racing_node(cpu, 0u); }
static int ov_b6_racing_node_index(struct CPUState* cpu) { return b6_racing_node_index(cpu, 0u); }
static int ov_b6_cell_progress_state(struct CPUState* cpu) { return b6_cell_progress_state(cpu, 0u); }
static int ov_b6_object_expire(struct CPUState* cpu) { return b6_object_expire(cpu, 0u); }
static int ov_b6_fork_choice(struct CPUState* cpu) { return b6_fork_choice(cpu, 0u); }
static int ov_b6_motion_clear(struct CPUState* cpu) { return b6_motion_clear(cpu, 0u); }
static int ov_b6_splash_release(struct CPUState* cpu) { return b6_splash_release(cpu, 0u); }
static int ov_b6_state11_exit(struct CPUState* cpu) { return b6_state11_exit(cpu, 0u); }
static int ov_b6_state22_exit(struct CPUState* cpu) { return b6_state22_exit(cpu, 0u); }
static int ov_b6_state24_exit(struct CPUState* cpu) { return b6_state24_exit(cpu, 0u); }
static int ov_b6_state40_exit(struct CPUState* cpu) { return b6_state40_exit(cpu, 0u); }
static int ov_b6_state42_exit(struct CPUState* cpu) { return b6_state42_exit(cpu, 0u); }
static int ov_b6_fall8_end(struct CPUState* cpu) { return b6_fall8_end(cpu, 0u); }
static int ov_b6_fall8_update(struct CPUState* cpu) { return b6_fall8_update(cpu, 0u); }
static int ov_b6_shadow_tint(struct CPUState* cpu) { return b6_shadow_tint(cpu, 0u); }
static int ov_b6_avg_progress(struct CPUState* cpu) { return b6_avg_progress(cpu, 0u); }
static int ov_b6_rank_compare(struct CPUState* cpu) { return b6_rank_compare(cpu, 0u); }
static int ov_b6_rank_compare_c12(struct CPUState* cpu) { return b6_rank_compare_c12(cpu, 0u); }

static int ov_b7_clock_now(struct CPUState* cpu) { return b7_clock_now(cpu, 0u); }
static int ov_b7_vec_scale_xy(struct CPUState* cpu) { return b7_vec_scale_xy(cpu, 0u); }
static int ov_b7_vec_length_sq(struct CPUState* cpu) { return b7_vec_length_sq(cpu, 0u); }
static int ov_b7_camera_relative(struct CPUState* cpu) { return b7_camera_relative(cpu, 0u); }
static int ov_b7_pad_stick_directions(struct CPUState* cpu) { return b7_pad_stick_directions(cpu, 0u); }
static int ov_b7_pad_buttons_get(struct CPUState* cpu) { return b7_pad_buttons_get(cpu, 0u); }
static int ov_b7_player_buttons_get(struct CPUState* cpu) { return b7_player_buttons_get(cpu, 0u); }
static int ov_b7_circuit_current(struct CPUState* cpu) { return b7_circuit_current(cpu, 0u); }
static int ov_b7_state_count(struct CPUState* cpu) { return b7_state_count(cpu, 0u); }
static int ov_b7_state_elapsed(struct CPUState* cpu) { return b7_state_elapsed(cpu, 0u); }
static int ov_b7_state_time_left(struct CPUState* cpu) { return b7_state_time_left(cpu, 0u); }
static int ov_b7_state_first_of_state(struct CPUState* cpu) { return b7_state_first_of_state(cpu, 0u); }
static int ov_b7_state_slots_in_sync(struct CPUState* cpu) { return b7_state_slots_in_sync(cpu, 0u); }
static int ov_b7_state_slot_event(struct CPUState* cpu) { return b7_state_slot_event(cpu, 0u); }
static int ov_b7_state_machine_request(struct CPUState* cpu) { return b7_state_machine_request(cpu, 0u); }
static int ov_b7_transition_active(struct CPUState* cpu) { return b7_transition_active(cpu, 0u); }
static int ov_b7_pause_flag_get(struct CPUState* cpu) { return b7_pause_flag_get(cpu, 0u); }
static int ov_b7_racer_control_state(struct CPUState* cpu) { return b7_racer_control_state(cpu, 0u); }
static int ov_b7_racer_control_state_low(struct CPUState* cpu) { return b7_racer_control_state_low(cpu, 0u); }
static int ov_b7_racer_pickup_check(struct CPUState* cpu) { return b7_racer_pickup_check(cpu, 0u); }

static int ov_b8_instance_set_rotation(struct CPUState* cpu) { return b8_instance_set_rotation(cpu, 0u); }
static int ov_b8_instance_set_up_vector(struct CPUState* cpu) { return b8_instance_set_up_vector(cpu, 0u); }
static int ov_b8_instance_hide(struct CPUState* cpu) { return b8_instance_hide(cpu, 0u); }
static int ov_b8_instance_show(struct CPUState* cpu) { return b8_instance_show(cpu, 0u); }
static int ov_b8_node_hide(struct CPUState* cpu) { return b8_node_hide(cpu, 0u); }
static int ov_b8_node_show(struct CPUState* cpu) { return b8_node_show(cpu, 0u); }
static int ov_b8_racer_set_rotation(struct CPUState* cpu) { return b8_racer_set_rotation(cpu, 0u); }
static int ov_b8_racer_show_all(struct CPUState* cpu) { return b8_racer_show_all(cpu, 0u); }
static int ov_b8_racer_hide_all(struct CPUState* cpu) { return b8_racer_hide_all(cpu, 0u); }
static int ov_b8_tween_set16(struct CPUState* cpu) { return b8_tween_set16(cpu, 0u); }
static int ov_b8_color_tween_set(struct CPUState* cpu) { return b8_color_tween_set(cpu, 0u); }
static int ov_b8_transition_result(struct CPUState* cpu) { return b8_transition_result(cpu, 0u); }
static int ov_b8_point_in_triangle_2d(struct CPUState* cpu) { return b8_point_in_triangle_2d(cpu, 0u); }
static int ov_b8_pad_buttons_all_ports(struct CPUState* cpu) { return b8_pad_buttons_all_ports(cpu, 0u); }
static int ov_b8_sound_voice_set_param(struct CPUState* cpu) { return b8_sound_voice_set_param(cpu, 0u); }
static int ov_b8_vibration_set(struct CPUState* cpu) { return b8_vibration_set(cpu, 0u); }
static int ov_b8_vibration_start(struct CPUState* cpu) { return b8_vibration_start(cpu, 0u); }
static int ov_b8_racer_rumble_raw(struct CPUState* cpu) { return b8_racer_rumble_raw(cpu, 0u); }
static int ov_b8_racer_rumble(struct CPUState* cpu) { return b8_racer_rumble(cpu, 0u); }
static int ov_b8_motion_blur_set(struct CPUState* cpu) { return b8_motion_blur_set(cpu, 0u); }

static int ov_b9_anim_play(struct CPUState* cpu) { return b9_anim_play(cpu, 0u); }
static int ov_b9_state_machine_init(struct CPUState* cpu) { return b9_state_machine_init(cpu, 0u); }
static int ov_b9_player_buttons_mapped(struct CPUState* cpu) { return b9_player_buttons_mapped(cpu, 0u); }
static int ov_b9_fix_tan(struct CPUState* cpu) { return b9_fix_tan(cpu, 0u); }
static int ov_b9_arc_sin(struct CPUState* cpu) { return b9_arc_sin(cpu, 0u); }
static int ov_b9_fix_reciprocal(struct CPUState* cpu) { return b9_fix_reciprocal(cpu, 0u); }
static int ov_b9_camera_set_target_pos(struct CPUState* cpu) { return b9_camera_set_target_pos(cpu, 0u); }
static int ov_b9_camera_preset_get(struct CPUState* cpu) { return b9_camera_preset_get(cpu, 0u); }
static int ov_b9_camera_target_get(struct CPUState* cpu) { return b9_camera_target_get(cpu, 0u); }
static int ov_b9_camera_screen_offset_get(struct CPUState* cpu) { return b9_camera_screen_offset_get(cpu, 0u); }
static int ov_b9_vibration_power_budget(struct CPUState* cpu) { return b9_vibration_power_budget(cpu, 0u); }
static int ov_b9_text_get(struct CPUState* cpu) { return b9_text_get(cpu, 0u); }
static int ov_b9_menu_item_setup(struct CPUState* cpu) { return b9_menu_item_setup(cpu, 0u); }
static int ov_b9_racer_empty_hook_a(struct CPUState* cpu) { return b9_racer_empty_hook_a(cpu, 0u); }
static int ov_b9_racer_empty_hook_b(struct CPUState* cpu) { return b9_racer_empty_hook_b(cpu, 0u); }
static int ov_b9_motion_blur_draw(struct CPUState* cpu) { return b9_motion_blur_draw(cpu, 0u); }
static int ov_b9_ghost_arm(struct CPUState* cpu) { return b9_ghost_arm(cpu, 0u); }

static int ov_b10_sqrt(struct CPUState* cpu) { return b10_sqrt(cpu, 0u); }
static int ov_b10_vec_length(struct CPUState* cpu) { return b10_vec_length(cpu, 0u); }
static int ov_b10_vec_length_xy(struct CPUState* cpu) { return b10_vec_length_xy(cpu, 0u); }
static int ov_b10_atan2(struct CPUState* cpu) { return b10_atan2(cpu, 0u); }
static int ov_b10_node_track_distance(struct CPUState* cpu) { return b10_node_track_distance(cpu, 0u); }
static int ov_b10_racer_distances_update(struct CPUState* cpu) { return b10_racer_distances_update(cpu, 0u); }
static int ov_b10_racer_distances_all(struct CPUState* cpu) { return b10_racer_distances_all(cpu, 0u); }
static int ov_b10_model_camera_distance(struct CPUState* cpu) { return b10_model_camera_distance(cpu, 0u); }
static int ov_b10_floor_direction(struct CPUState* cpu) { return b10_floor_direction(cpu, 0u); }
static int ov_b10_shape_push_out(struct CPUState* cpu) { return b10_shape_push_out(cpu, 0u); }
static int ov_b10_shape_push_add(struct CPUState* cpu) { return b10_shape_push_add(cpu, 0u); }
static int ov_b10_zone_push_apply(struct CPUState* cpu) { return b10_zone_push_apply(cpu, 0u); }
static int ov_b10_racer_object_pushes(struct CPUState* cpu) { return b10_racer_object_pushes(cpu, 0u); }
static int ov_b10_racer_heading_vector(struct CPUState* cpu) { return b10_racer_heading_vector(cpu, 0u); }
static int ov_b10_racer_surface_grip(struct CPUState* cpu) { return b10_racer_surface_grip(cpu, 0u); }
static int ov_b10_ai_steer_to_target(struct CPUState* cpu) { return b10_ai_steer_to_target(cpu, 0u); }

static int ov_b11_matrix_apply(struct CPUState* cpu) { return b11_matrix_apply(cpu, 0u); }
static int ov_b11_racer_side_points(struct CPUState* cpu) { return b11_racer_side_points(cpu, 0u); }
static int ov_b11_racer_stick_heading_build(struct CPUState* cpu) { return b11_racer_stick_heading_build(cpu, 0u); }
static int ov_b11_matrix_inverse(struct CPUState* cpu) { return b11_matrix_inverse(cpu, 0u); }
static int ov_b11_rot_matrix_yxz(struct CPUState* cpu) { return b11_rot_matrix_yxz(cpu, 0u); }
static int ov_b11_node_set_pose(struct CPUState* cpu) { return b11_node_set_pose(cpu, 0u); }
static int ov_b11_node_set_pose_bytes(struct CPUState* cpu) { return b11_node_set_pose_bytes(cpu, 0u); }
static int ov_b11_sound_distance_pan(struct CPUState* cpu) { return b11_sound_distance_pan(cpu, 0u); }
static int ov_b11_camera_blend_slot_step(struct CPUState* cpu) { return b11_camera_blend_slot_step(cpu, 0u); }
static int ov_b11_attack_area_has_targets(struct CPUState* cpu) { return b11_attack_area_has_targets(cpu, 0u); }
static int ov_b11_attack_variant_has_targets(struct CPUState* cpu) { return b11_attack_variant_has_targets(cpu, 0u); }
static int ov_b11_tween_start16(struct CPUState* cpu) { return b11_tween_start16(cpu, 0u); }
static int ov_b11_color_tween_start(struct CPUState* cpu) { return b11_color_tween_start(cpu, 0u); }
static int ov_b11_sprite_quad_build(struct CPUState* cpu) { return b11_sprite_quad_build(cpu, 0u); }

static int ov_b12_gte_set_matrix(struct CPUState* cpu) { return b12_gte_set_matrix(cpu, 0u); }
static int ov_b12_gte_set_projection(struct CPUState* cpu) { return b12_gte_set_projection(cpu, 0u); }
static int ov_b12_matrix_mul(struct CPUState* cpu) { return b12_matrix_mul(cpu, 0u); }
static int ov_b12_matrix_scale_by_vec(struct CPUState* cpu) { return b12_matrix_scale_by_vec(cpu, 0u); }
static int ov_b12_tween32_set(struct CPUState* cpu) { return b12_tween32_set(cpu, 0u); }
static int ov_b12_tween32_start(struct CPUState* cpu) { return b12_tween32_start(cpu, 0u); }
static int ov_b12_vec16_tween_start(struct CPUState* cpu) { return b12_vec16_tween_start(cpu, 0u); }
static int ov_b12_instance_set_scale(struct CPUState* cpu) { return b12_instance_set_scale(cpu, 0u); }
static int ov_b12_anim_set_fps(struct CPUState* cpu) { return b12_anim_set_fps(cpu, 0u); }
static int ov_b12_anim_set_track(struct CPUState* cpu) { return b12_anim_set_track(cpu, 0u); }
static int ov_b12_anim_track_next(struct CPUState* cpu) { return b12_anim_track_next(cpu, 0u); }
static int ov_b12_camera_preset_set_screen_offset(struct CPUState* cpu) { return b12_camera_preset_set_screen_offset(cpu, 0u); }
static int ov_b12_racer_set_shading(struct CPUState* cpu) { return b12_racer_set_shading(cpu, 0u); }
static int ov_b12_racer_show_model(struct CPUState* cpu) { return b12_racer_show_model(cpu, 0u); }
static int ov_b12_racer_hide_model(struct CPUState* cpu) { return b12_racer_hide_model(cpu, 0u); }
static int ov_b12_path_advance(struct CPUState* cpu) { return b12_path_advance(cpu, 0u); }
static int ov_b12_effect_follow_owner(struct CPUState* cpu) { return b12_effect_follow_owner(cpu, 0u); }
static int ov_b12_floor_cell_in_block(struct CPUState* cpu) { return b12_floor_cell_in_block(cpu, 0u); }
static int ov_b12_hud_fade_set(struct CPUState* cpu) { return b12_hud_fade_set(cpu, 0u); }
static int ov_b12_racer_targetable_update(struct CPUState* cpu) { return b12_racer_targetable_update(cpu, 0u); }
static int ov_b13_race_view_racer_set(struct CPUState* cpu) { return b13_race_view_racer_set(cpu, 0u); }
static int ov_b13_camera_zone_set_current(struct CPUState* cpu) { return b13_camera_zone_set_current(cpu, 0u); }
static int ov_b13_camera_zone_get(struct CPUState* cpu) { return b13_camera_zone_get(cpu, 0u); }
static int ov_b13_clock_is_running(struct CPUState* cpu) { return b13_clock_is_running(cpu, 0u); }
static int ov_b13_clock_stop(struct CPUState* cpu) { return b13_clock_stop(cpu, 0u); }
static int ov_b13_tween_stop(struct CPUState* cpu) { return b13_tween_stop(cpu, 0u); }
static int ov_b13_node_set_position(struct CPUState* cpu) { return b13_node_set_position(cpu, 0u); }
static int ov_b13_instance_size_get(struct CPUState* cpu) { return b13_instance_size_get(cpu, 0u); }
static int ov_b13_path_state_init(struct CPUState* cpu) { return b13_path_state_init(cpu, 0u); }
static int ov_b13_screen_cover_set(struct CPUState* cpu) { return b13_screen_cover_set(cpu, 0u); }
static int ov_b13_osd_sprite_entry(struct CPUState* cpu) { return b13_osd_sprite_entry(cpu, 0u); }
static int ov_b13_sprite_rect_copy(struct CPUState* cpu) { return b13_sprite_rect_copy(cpu, 0u); }
static int ov_b13_camera_matrix_set(struct CPUState* cpu) { return b13_camera_matrix_set(cpu, 0u); }
static int ov_b13_floor_find(struct CPUState* cpu) { return b13_floor_find(cpu, 0u); }
static int ov_b13_sway_apply(struct CPUState* cpu) { return b13_sway_apply(cpu, 0u); }
static int ov_b13_sprite_packet_build(struct CPUState* cpu) { return b13_sprite_packet_build(cpu, 0u); }
static int ov_b13_sprite3d_begin(struct CPUState* cpu) { return b13_sprite3d_begin(cpu, 0u); }
static int ov_b13_sprite3d_point(struct CPUState* cpu) { return b13_sprite3d_point(cpu, 0u); }
static int ov_b13_sprite3d_triangle(struct CPUState* cpu) { return b13_sprite3d_triangle(cpu, 0u); }
static int ov_b13_sprite3d_triangle_add(struct CPUState* cpu) { return b13_sprite3d_triangle_add(cpu, 0u); }
static int ov_b13_sprite3d_end(struct CPUState* cpu) { return b13_sprite3d_end(cpu, 0u); }
static int ov_b14_camera_z_axis_get(struct CPUState* cpu) { return b14_camera_z_axis_get(cpu, 0u); }
static int ov_b14_gte_set_back_color(struct CPUState* cpu) { return b14_gte_set_back_color(cpu, 0u); }
static int ov_b14_int_sqrt_lzcr(struct CPUState* cpu) { return b14_int_sqrt_lzcr(cpu, 0u); }
static int ov_b14_clock_start(struct CPUState* cpu) { return b14_clock_start(cpu, 0u); }
static int ov_b14_vec16_tween_set(struct CPUState* cpu) { return b14_vec16_tween_set(cpu, 0u); }
static int ov_b14_node_part_bind(struct CPUState* cpu) { return b14_node_part_bind(cpu, 0u); }
static int ov_b14_object_find_by_kind(struct CPUState* cpu) { return b14_object_find_by_kind(cpu, 0u); }
static int ov_b14_object_block_size_get(struct CPUState* cpu) { return b14_object_block_size_get(cpu, 0u); }
static int ov_b14_model_parts_size(struct CPUState* cpu) { return b14_model_parts_size(cpu, 0u); }
static int ov_b14_racer_charge_level_cap(struct CPUState* cpu) { return b14_racer_charge_level_cap(cpu, 0u); }
static int ov_b14_ghost_init(struct CPUState* cpu) { return b14_ghost_init(cpu, 0u); }
static int ov_b14_message_post(struct CPUState* cpu) { return b14_message_post(cpu, 0u); }
static int ov_b14_message_listen(struct CPUState* cpu) { return b14_message_listen(cpu, 0u); }
static int ov_b14_instance_move(struct CPUState* cpu) { return b14_instance_move(cpu, 0u); }
static int ov_b14_model_slot_desc_build(struct CPUState* cpu) { return b14_model_slot_desc_build(cpu, 0u); }
static int ov_b14_sphere_visible(struct CPUState* cpu) { return b14_sphere_visible(cpu, 0u); }
static int ov_b14_sphere_visible_world(struct CPUState* cpu) { return b14_sphere_visible_world(cpu, 0u); }
static int ov_b14_node_set_rotation(struct CPUState* cpu) { return b14_node_set_rotation(cpu, 0u); }
static int ov_b14_node_set_scale(struct CPUState* cpu) { return b14_node_set_scale(cpu, 0u); }
static int ov_b14_racer_screen_position_update(struct CPUState* cpu) { return b14_racer_screen_position_update(cpu, 0u); }
static int ov_b14_sprite_draw_2d(struct CPUState* cpu) { return b14_sprite_draw_2d(cpu, 0u); }
static int ov_b14_model_key_blend(struct CPUState* cpu) { return b14_model_key_blend(cpu, 0u); }
static int ov_b14_path_eval(struct CPUState* cpu) { return b14_path_eval(cpu, 0u); }
static int ov_b14_bsp_segment_cross(struct CPUState* cpu) { return b14_bsp_segment_cross(cpu, 0u); }
static int ov_b15_object_end(struct CPUState* cpu) { return b15_object_end(cpu, 0u); }
static int ov_b15_object_start(struct CPUState* cpu) { return b15_object_start(cpu, 0u); }
static int ov_b15_clut_rect_get(struct CPUState* cpu) { return b15_clut_rect_get(cpu, 0u); }
static int ov_b15_colour_scale7(struct CPUState* cpu) { return b15_colour_scale7(cpu, 0u); }
static int ov_b15_prim_template_copy(struct CPUState* cpu) { return b15_prim_template_copy(cpu, 0u); }
static int ov_b15_ui_colour_get(struct CPUState* cpu) { return b15_ui_colour_get(cpu, 0u); }
static int ov_b15_pad_maps_reset(struct CPUState* cpu) { return b15_pad_maps_reset(cpu, 0u); }
static int ov_b15_pad_map_add(struct CPUState* cpu) { return b15_pad_map_add(cpu, 0u); }
static int ov_b15_pad_multitap_present(struct CPUState* cpu) { return b15_pad_multitap_present(cpu, 0u); }
static int ov_b15_pad_multitap_flag_set(struct CPUState* cpu) { return b15_pad_multitap_flag_set(cpu, 0u); }
static int ov_b15_pad_port_slot_byte(struct CPUState* cpu) { return b15_pad_port_slot_byte(cpu, 0u); }
static int ov_b15_background_set(struct CPUState* cpu) { return b15_background_set(cpu, 0u); }
static int ov_b15_progress_get(struct CPUState* cpu) { return b15_progress_get(cpu, 0u); }
static int ov_b15_progress_any_character(struct CPUState* cpu) { return b15_progress_any_character(cpu, 0u); }
static int ov_b15_marker_for_distance(struct CPUState* cpu) { return b15_marker_for_distance(cpu, 0u); }
static int ov_b15_object_type_of_module(struct CPUState* cpu) { return b15_object_type_of_module(cpu, 0u); }
static int ov_b15_char_entry28_ptr(struct CPUState* cpu) { return b15_char_entry28_ptr(cpu, 0u); }
static int ov_b15_char_entry_table_at(struct CPUState* cpu) { return b15_char_entry_table_at(cpu, 0u); }
static int ov_b15_message_channels_init(struct CPUState* cpu) { return b15_message_channels_init(cpu, 0u); }
static int ov_b15_hit_area_end(struct CPUState* cpu) { return b15_hit_area_end(cpu, 0u); }
static int ov_b15_ai_hop_jump_speed(struct CPUState* cpu) { return b15_ai_hop_jump_speed(cpu, 0u); }
static int ov_b15_model_key_blend_at(struct CPUState* cpu) { return b15_model_key_blend_at(cpu, 0u); }
static int ov_b15_path_yaw_get(struct CPUState* cpu) { return b15_path_yaw_get(cpu, 0u); }
static int ov_b15_elimination_counter_reset(struct CPUState* cpu) { return b15_elimination_counter_reset(cpu, 0u); }
static int ov_b15_hud_sprite_shadow(struct CPUState* cpu) { return b15_hud_sprite_shadow(cpu, 0u); }
static int ov_b15_hud_racer_panel(struct CPUState* cpu) { return b15_hud_racer_panel(cpu, 0u); }
static int ov_b15_hud_score_icons(struct CPUState* cpu) { return b15_hud_score_icons(cpu, 0u); }
static int ov_b15_sprite_draw3d(struct CPUState* cpu) { return b15_sprite_draw3d(cpu, 0u); }
static int ov_b15_projection_setup(struct CPUState* cpu) { return b15_projection_setup(cpu, 0u); }
static int ov_b16_instance_clear_spin(struct CPUState* cpu) { return b16_instance_clear_spin(cpu, 0u); }
static int ov_b16_racer_spin_clear(struct CPUState* cpu) { return b16_racer_spin_clear(cpu, 0u); }
static int ov_b16_instance_set_spin(struct CPUState* cpu) { return b16_instance_set_spin(cpu, 0u); }
static int ov_b16_racer_spin_set(struct CPUState* cpu) { return b16_racer_spin_set(cpu, 0u); }
static int ov_b16_bsp_plane_height_at_point(struct CPUState* cpu) { return b16_bsp_plane_height_at_point(cpu, 0u); }
static int ov_b16_bsp_hits_plane_offsets(struct CPUState* cpu) { return b16_bsp_hits_plane_offsets(cpu, 0u); }
static int ov_b16_model_prims_prepare(struct CPUState* cpu) { return b16_model_prims_prepare(cpu, 0u); }
static int ov_b16_model_load_parts(struct CPUState* cpu) { return b16_model_load_parts(cpu, 0u); }
static int ov_b16_camera_shake(struct CPUState* cpu) { return b16_camera_shake(cpu, 0u); }
static int ov_b16_race_camera_shake(struct CPUState* cpu) { return b16_race_camera_shake(cpu, 0u); }
static int ov_b16_rect_fill(struct CPUState* cpu) { return b16_rect_fill(cpu, 0u); }
static int ov_b16_rect_frame_draw(struct CPUState* cpu) { return b16_rect_frame_draw(cpu, 0u); }
static int ov_b16_hud_score_panel(struct CPUState* cpu) { return b16_hud_score_panel(cpu, 0u); }
static int ov_b16_hud_score_row(struct CPUState* cpu) { return b16_hud_score_row(cpu, 0u); }
static int ov_b16_hud_panel_background(struct CPUState* cpu) { return b16_hud_panel_background(cpu, 0u); }
static int ov_b16_anim_track_is_hold(struct CPUState* cpu) { return b16_anim_track_is_hold(cpu, 0u); }
static int ov_b16_anim_release_hold(struct CPUState* cpu) { return b16_anim_release_hold(cpu, 0u); }
static int ov_b16_path_eval_dual(struct CPUState* cpu) { return b16_path_eval_dual(cpu, 0u); }
static int ov_b16_path_eval_pair(struct CPUState* cpu) { return b16_path_eval_pair(cpu, 0u); }
static int ov_b16_path_seek_tag(struct CPUState* cpu) { return b16_path_seek_tag(cpu, 0u); }
static int ov_b16_path_seek_tag_from_start(struct CPUState* cpu) { return b16_path_seek_tag_from_start(cpu, 0u); }
static int ov_b16_light_matrix_mul(struct CPUState* cpu) { return b16_light_matrix_mul(cpu, 0u); }
static int ov_b16_light_matrix_mul_keep(struct CPUState* cpu) { return b16_light_matrix_mul_keep(cpu, 0u); }
static int ov_b16_light_rows_set(struct CPUState* cpu) { return b16_light_rows_set(cpu, 0u); }
static int ov_b16_instance_attach_matrix(struct CPUState* cpu) { return b16_instance_attach_matrix(cpu, 0u); }
static int ov_b16_instance_matrix_build(struct CPUState* cpu) { return b16_instance_matrix_build(cpu, 0u); }
static int ov_b16_gte_set_light_matrix(struct CPUState* cpu) { return b16_gte_set_light_matrix(cpu, 0u); }
static int ov_b16_gte_set_color_matrix(struct CPUState* cpu) { return b16_gte_set_color_matrix(cpu, 0u); }
static int ov_b16_gte_lights_default(struct CPUState* cpu) { return b16_gte_lights_default(cpu, 0u); }
static int ov_b16_gte_restore_back_color(struct CPUState* cpu) { return b16_gte_restore_back_color(cpu, 0u); }
static int ov_b16_back_color_set_indexed(struct CPUState* cpu) { return b16_back_color_set_indexed(cpu, 0u); }
static int ov_b17_polys_transform(struct CPUState* cpu) { return b17_polys_transform(cpu, 0u); }
static int ov_b17_circuit_flush(struct CPUState* cpu) { return b17_circuit_flush(cpu, 0u); }
static int ov_b17_hud_panel_colour(struct CPUState* cpu) { return b17_hud_panel_colour(cpu, 0u); }
static int ov_b17_hud_panel_rect(struct CPUState* cpu) { return b17_hud_panel_rect(cpu, 0u); }
static int ov_b17_point_win_banner_start(struct CPUState* cpu) { return b17_point_win_banner_start(cpu, 0u); }
static int ov_b17_ai_hint_kill(struct CPUState* cpu) { return b17_ai_hint_kill(cpu, 0u); }
static int ov_b17_effect_object_release(struct CPUState* cpu) { return b17_effect_object_release(cpu, 0u); }
static int ov_b17_model_data_parse(struct CPUState* cpu) { return b17_model_data_parse(cpu, 0u); }
static int ov_b17_character_model_build(struct CPUState* cpu) { return b17_character_model_build(cpu, 0u); }
static int ov_b17_backdrop_sprite_seek(struct CPUState* cpu) { return b17_backdrop_sprite_seek(cpu, 0u); }
static int ov_b17_backdrop_kind_turn_a(struct CPUState* cpu) { return b17_backdrop_kind_turn_a(cpu, 0u); }
static int ov_b17_backdrop_kind_turn_b(struct CPUState* cpu) { return b17_backdrop_kind_turn_b(cpu, 0u); }
static int ov_b17_block_groups_park(struct CPUState* cpu) { return b17_block_groups_park(cpu, 0u); }
static int ov_b17_track_load_blocks(struct CPUState* cpu) { return b17_track_load_blocks(cpu, 0u); }
static int ov_b18a_matrix_mul2(struct CPUState* cpu) { return b18a_matrix_mul2(cpu, 0u); }
static int ov_b18a_matrix_mul3(struct CPUState* cpu) { return b18a_matrix_mul3(cpu, 0u); }
static int ov_b18a_matrix_scale_uniform(struct CPUState* cpu) { return b18a_matrix_scale_uniform(cpu, 0u); }
static int ov_b18a_fix_sqrt(struct CPUState* cpu) { return b18a_fix_sqrt(cpu, 0u); }
static int ov_b18a_arc_cos(struct CPUState* cpu) { return b18a_arc_cos(cpu, 0u); }
static int ov_b18a_vec_div_xy(struct CPUState* cpu) { return b18a_vec_div_xy(cpu, 0u); }
static int ov_b18a_gte_set_rotation(struct CPUState* cpu) { return b18a_gte_set_rotation(cpu, 0u); }
static int ov_b18a_gte_set_translation(struct CPUState* cpu) { return b18a_gte_set_translation(cpu, 0u); }
static int ov_b18b_state10_exit(struct CPUState* cpu) { return b18b_state10_exit(cpu, 0u); }
static int ov_b18b_state12_exit(struct CPUState* cpu) { return b18b_state12_exit(cpu, 0u); }
static int ov_b18b_state14_exit(struct CPUState* cpu) { return b18b_state14_exit(cpu, 0u); }
static int ov_b18b_state50_exit(struct CPUState* cpu) { return b18b_state50_exit(cpu, 0u); }
static int ov_b18b_state51_exit(struct CPUState* cpu) { return b18b_state51_exit(cpu, 0u); }
static int ov_b18b_state52_exit(struct CPUState* cpu) { return b18b_state52_exit(cpu, 0u); }
static int ov_b18c_camera_set_aspect(struct CPUState* cpu) { return b18c_camera_set_aspect(cpu, 0u); }
static int ov_b18c_camera_screen_centre_set(struct CPUState* cpu) { return b18c_camera_screen_centre_set(cpu, 0u); }
static int ov_b18c_camera_preset_move_target(struct CPUState* cpu) { return b18c_camera_preset_move_target(cpu, 0u); }
static int ov_b18c_race_framing_bounds(struct CPUState* cpu) { return b18c_race_framing_bounds(cpu, 0u); }
static int ov_b18c_race_framing_screen_bounds(struct CPUState* cpu) { return b18c_race_framing_screen_bounds(cpu, 0u); }
static int ov_b19a_pads_scan(struct CPUState* cpu) { return b19a_pads_scan(cpu, 0u); }
static int ov_b19a_pad_stick_decode(struct CPUState* cpu) { return b19a_pad_stick_decode(cpu, 0u); }
static int ov_b19a_pad_analog_to_actions(struct CPUState* cpu) { return b19a_pad_analog_to_actions(cpu, 0u); }
static int ov_b19a_pad_maps_for_race(struct CPUState* cpu) { return b19a_pad_maps_for_race(cpu, 0u); }
static int ov_b19a_pad_player_of_port(struct CPUState* cpu) { return b19a_pad_player_of_port(cpu, 0u); }
static int ov_b19b_particle_cluster_draw(struct CPUState* cpu) { return b19b_particle_cluster_draw(cpu, 0u); }
static int ov_b19b_hit_area_update(struct CPUState* cpu) { return b19b_hit_area_update(cpu, 0u); }
static int ov_b19b_dust_effect_draw(struct CPUState* cpu) { return b19b_dust_effect_draw(cpu, 0u); }
static int ov_b19b_racer_ring_sprites_draw(struct CPUState* cpu) { return b19b_racer_ring_sprites_draw(cpu, 0u); }
static int ov_b19c_emitter_kind0_preset(struct CPUState* cpu) { return b19c_emitter_kind0_preset(cpu, 0u); }
static int ov_b19c_emitter_kind1_preset(struct CPUState* cpu) { return b19c_emitter_kind1_preset(cpu, 0u); }
static int ov_b19c_emitter_kind2_preset(struct CPUState* cpu) { return b19c_emitter_kind2_preset(cpu, 0u); }
static int ov_b19c_emitter_kind3_preset(struct CPUState* cpu) { return b19c_emitter_kind3_preset(cpu, 0u); }
static int ov_b19c_emitter_kind4_preset(struct CPUState* cpu) { return b19c_emitter_kind4_preset(cpu, 0u); }
static int ov_b19c_emitter_kind7_preset(struct CPUState* cpu) { return b19c_emitter_kind7_preset(cpu, 0u); }
static int ov_b19c_emitter_kind9_preset(struct CPUState* cpu) { return b19c_emitter_kind9_preset(cpu, 0u); }
static int ov_b19c_emitter_kind10_preset(struct CPUState* cpu) { return b19c_emitter_kind10_preset(cpu, 0u); }
static int ov_b19c_emitter_kind11_preset(struct CPUState* cpu) { return b19c_emitter_kind11_preset(cpu, 0u); }
static int ov_b19c_emitter_kind12_preset(struct CPUState* cpu) { return b19c_emitter_kind12_preset(cpu, 0u); }
static int ov_b20a_emitter_kind8_preset(struct CPUState* cpu) { return b20a_emitter_kind8_preset(cpu, 0u); }
static int ov_b20a_emitter_kind15_preset(struct CPUState* cpu) { return b20a_emitter_kind15_preset(cpu, 0u); }
static int ov_b20a_emitter_kind16_preset(struct CPUState* cpu) { return b20a_emitter_kind16_preset(cpu, 0u); }
static int ov_b20a_emitter_kind18_preset(struct CPUState* cpu) { return b20a_emitter_kind18_preset(cpu, 0u); }
static int ov_b20a_emitter_kind19_preset(struct CPUState* cpu) { return b20a_emitter_kind19_preset(cpu, 0u); }
static int ov_b20a_emitter_kind20_preset(struct CPUState* cpu) { return b20a_emitter_kind20_preset(cpu, 0u); }
static int ov_b20a_emitter_kind22_preset(struct CPUState* cpu) { return b20a_emitter_kind22_preset(cpu, 0u); }
static int ov_b20a_emitter_kind24_preset(struct CPUState* cpu) { return b20a_emitter_kind24_preset(cpu, 0u); }
static int ov_b20a_emitter_kind26_preset(struct CPUState* cpu) { return b20a_emitter_kind26_preset(cpu, 0u); }
static int ov_b20b_racer_ai_speed_zone(struct CPUState* cpu) { return b20b_racer_ai_speed_zone(cpu, 0u); }
static int ov_b20b_racing_node_at(struct CPUState* cpu) { return b20b_racing_node_at(cpu, 0u); }
static int ov_b20b_ai_level_from_circuit(struct CPUState* cpu) { return b20b_ai_level_from_circuit(cpu, 0u); }
static int ov_b20b_bsp_node_edge(struct CPUState* cpu) { return b20b_bsp_node_edge(cpu, 0u); }
static int ov_b20b_anim_init(struct CPUState* cpu) { return b20b_anim_init(cpu, 0u); }
static int ov_b20c_powerup0_effect_start(struct CPUState* cpu) { return b20c_powerup0_effect_start(cpu, 0u); }
static int ov_b20c_powerup0_effect_end(struct CPUState* cpu) { return b20c_powerup0_effect_end(cpu, 0u); }
static int ov_b20c_shrink_effect_start(struct CPUState* cpu) { return b20c_shrink_effect_start(cpu, 0u); }
static int ov_b20c_flatten_effect_update(struct CPUState* cpu) { return b20c_flatten_effect_update(cpu, 0u); }
static int ov_b20c_blast_victim_tint_start(struct CPUState* cpu) { return b20c_blast_victim_tint_start(cpu, 0u); }
static int ov_b20c_effect_grow300(struct CPUState* cpu) { return b20c_effect_grow300(cpu, 0u); }
static int ov_b21a_obj_kind4_tick(struct CPUState* cpu) { return b21a_obj_kind4_tick(cpu, 0u); }
static int ov_b21a_obj_kind54_tick(struct CPUState* cpu) { return b21a_obj_kind54_tick(cpu, 0u); }
static int ov_b21a_obj_kind62_tick(struct CPUState* cpu) { return b21a_obj_kind62_tick(cpu, 0u); }
static int ov_b21a_obj_kind65_tick(struct CPUState* cpu) { return b21a_obj_kind65_tick(cpu, 0u); }
static int ov_b21a_obj_kind61_draw(struct CPUState* cpu) { return b21a_obj_kind61_draw(cpu, 0u); }
static int ov_b21a_obj_kind66_draw(struct CPUState* cpu) { return b21a_obj_kind66_draw(cpu, 0u); }
static int ov_b21b_attack_indicator_a_start(struct CPUState* cpu) { return b21b_attack_indicator_a_start(cpu, 0u); }
static int ov_b21b_attack_indicator_a_update(struct CPUState* cpu) { return b21b_attack_indicator_a_update(cpu, 0u); }
static int ov_b21b_attack_indicator_b_start(struct CPUState* cpu) { return b21b_attack_indicator_b_start(cpu, 0u); }
static int ov_b21b_attack_indicator_b_update(struct CPUState* cpu) { return b21b_attack_indicator_b_update(cpu, 0u); }
static int ov_b21b_stun_area_start(struct CPUState* cpu) { return b21b_stun_area_start(cpu, 0u); }
static int ov_b21b_splash_effect_start(struct CPUState* cpu) { return b21b_splash_effect_start(cpu, 0u); }
static int ov_b21c_fall_effect10_update(struct CPUState* cpu) { return b21c_fall_effect10_update(cpu, 0u); }
static int ov_b21c_fall_effect10_draw(struct CPUState* cpu) { return b21c_fall_effect10_draw(cpu, 0u); }
static int ov_b21c_fall_effect13_update(struct CPUState* cpu) { return b21c_fall_effect13_update(cpu, 0u); }
static int ov_b21c_fall_burn_effect_start(struct CPUState* cpu) { return b21c_fall_burn_effect_start(cpu, 0u); }
static int ov_b21c_reentry_aura_effect_start(struct CPUState* cpu) { return b21c_reentry_aura_effect_start(cpu, 0u); }
static int ov_b21c_reentry_aura_effect_update(struct CPUState* cpu) { return b21c_reentry_aura_effect_update(cpu, 0u); }
static int ov_b22a_state15_exit(struct CPUState* cpu) { return b22a_state15_exit(cpu, 0u); }
static int ov_b22a_state16_exit(struct CPUState* cpu) { return b22a_state16_exit(cpu, 0u); }
static int ov_b22a_state17_exit(struct CPUState* cpu) { return b22a_state17_exit(cpu, 0u); }
static int ov_b22a_state21_exit(struct CPUState* cpu) { return b22a_state21_exit(cpu, 0u); }
static int ov_b22a_state25_exit(struct CPUState* cpu) { return b22a_state25_exit(cpu, 0u); }
static int ov_b22a_state26_exit(struct CPUState* cpu) { return b22a_state26_exit(cpu, 0u); }
static int ov_b22a_state27_exit(struct CPUState* cpu) { return b22a_state27_exit(cpu, 0u); }
static int ov_b22a_state28_exit(struct CPUState* cpu) { return b22a_state28_exit(cpu, 0u); }
static int ov_b22b_state29_exit(struct CPUState* cpu) { return b22b_state29_exit(cpu, 0u); }
static int ov_b22b_state30_exit(struct CPUState* cpu) { return b22b_state30_exit(cpu, 0u); }
static int ov_b22b_state31_exit(struct CPUState* cpu) { return b22b_state31_exit(cpu, 0u); }
static int ov_b22b_state32_exit(struct CPUState* cpu) { return b22b_state32_exit(cpu, 0u); }
static int ov_b22b_state35_exit(struct CPUState* cpu) { return b22b_state35_exit(cpu, 0u); }
static int ov_b22b_state36_exit(struct CPUState* cpu) { return b22b_state36_exit(cpu, 0u); }
static int ov_b22b_state37_exit(struct CPUState* cpu) { return b22b_state37_exit(cpu, 0u); }
static int ov_b22b_state38_exit(struct CPUState* cpu) { return b22b_state38_exit(cpu, 0u); }
static int ov_b22c_pad_buttons_to_actions(struct CPUState* cpu) { return b22c_pad_buttons_to_actions(cpu, 0u); }
static int ov_b22c_frame_delta_ticks(struct CPUState* cpu) { return b22c_frame_delta_ticks(cpu, 0u); }
static int ov_b22c_vsync_pad_scan(struct CPUState* cpu) { return b22c_vsync_pad_scan(cpu, 0u); }
static int ov_b22c_set_ot_window(struct CPUState* cpu) { return b22c_set_ot_window(cpu, 0u); }
static int ov_b22c_circuit_cells_all(struct CPUState* cpu) { return b22c_circuit_cells_all(cpu, 0u); }
static int ov_b23a_state23_exit(struct CPUState* cpu) { return b23a_state23_exit(cpu, 0u); }
static int ov_b23a_state39_exit(struct CPUState* cpu) { return b23a_state39_exit(cpu, 0u); }
static int ov_b23a_state41_exit(struct CPUState* cpu) { return b23a_state41_exit(cpu, 0u); }
static int ov_b23a_state43_exit(struct CPUState* cpu) { return b23a_state43_exit(cpu, 0u); }
static int ov_b23a_state44_exit(struct CPUState* cpu) { return b23a_state44_exit(cpu, 0u); }
static int ov_b23a_state46_exit(struct CPUState* cpu) { return b23a_state46_exit(cpu, 0u); }
static int ov_b23a_state47_exit(struct CPUState* cpu) { return b23a_state47_exit(cpu, 0u); }
static int ov_b23a_state49_exit(struct CPUState* cpu) { return b23a_state49_exit(cpu, 0u); }
static int ov_b23b_state14_enter(struct CPUState* cpu) { return b23b_state14_enter(cpu, 0u); }
static int ov_b23b_state15_enter(struct CPUState* cpu) { return b23b_state15_enter(cpu, 0u); }
static int ov_b23b_state33_enter(struct CPUState* cpu) { return b23b_state33_enter(cpu, 0u); }
static int ov_b23b_state2_enter(struct CPUState* cpu) { return b23b_state2_enter(cpu, 0u); }
static int ov_b23b_state1_update(struct CPUState* cpu) { return b23b_state1_update(cpu, 0u); }
static int ov_b23b_race_obj_type2_draw(struct CPUState* cpu) { return b23b_race_obj_type2_draw(cpu, 0u); }
static int ov_b23c_emitter_kind17_preset(struct CPUState* cpu) { return b23c_emitter_kind17_preset(cpu, 0u); }
static int ov_b23c_emitter_kind21_preset(struct CPUState* cpu) { return b23c_emitter_kind21_preset(cpu, 0u); }
static int ov_b23c_emitter_kind25_preset(struct CPUState* cpu) { return b23c_emitter_kind25_preset(cpu, 0u); }
static int ov_b23c_emitter_kind6_hook(struct CPUState* cpu) { return b23c_emitter_kind6_hook(cpu, 0u); }
static int ov_b23c_particle_type9_start(struct CPUState* cpu) { return b23c_particle_type9_start(cpu, 0u); }
static int ov_b23c_particle_type21_start(struct CPUState* cpu) { return b23c_particle_type21_start(cpu, 0u); }
static int ov_b23c_particle_type28_update(struct CPUState* cpu) { return b23c_particle_type28_update(cpu, 0u); }
static int ov_b24a_floor_dir_patterns_set(struct CPUState* cpu) { return b24a_floor_dir_patterns_set(cpu, 0u); }
static int ov_b24a_floor_dir_patterns_clear(struct CPUState* cpu) { return b24a_floor_dir_patterns_clear(cpu, 0u); }
static int ov_b24a_camera_zones_set(struct CPUState* cpu) { return b24a_camera_zones_set(cpu, 0u); }
static int ov_b24a_camera_zones_clear(struct CPUState* cpu) { return b24a_camera_zones_clear(cpu, 0u); }
static int ov_b24a_floor_trigger_patterns_set(struct CPUState* cpu) { return b24a_floor_trigger_patterns_set(cpu, 0u); }
static int ov_b24a_floor_trigger_patterns_clear(struct CPUState* cpu) { return b24a_floor_trigger_patterns_clear(cpu, 0u); }
static int ov_b24a_floor_material_patterns_set(struct CPUState* cpu) { return b24a_floor_material_patterns_set(cpu, 0u); }
static int ov_b24a_floor_material_patterns_clear(struct CPUState* cpu) { return b24a_floor_material_patterns_clear(cpu, 0u); }
static int ov_b24a_materials_set(struct CPUState* cpu) { return b24a_materials_set(cpu, 0u); }
static int ov_b24a_materials_clear(struct CPUState* cpu) { return b24a_materials_clear(cpu, 0u); }
static int ov_b24b_markers_set(struct CPUState* cpu) { return b24b_markers_set(cpu, 0u); }
static int ov_b24b_markers_clear(struct CPUState* cpu) { return b24b_markers_clear(cpu, 0u); }
static int ov_b24b_racing_line_set(struct CPUState* cpu) { return b24b_racing_line_set(cpu, 0u); }
static int ov_b24b_racing_line_clear(struct CPUState* cpu) { return b24b_racing_line_clear(cpu, 0u); }
static int ov_b24b_pickups_set(struct CPUState* cpu) { return b24b_pickups_set(cpu, 0u); }
static int ov_b24b_pickups_clear(struct CPUState* cpu) { return b24b_pickups_clear(cpu, 0u); }
static int ov_b24b_circuit_pointers_clear(struct CPUState* cpu) { return b24b_circuit_pointers_clear(cpu, 0u); }
static int ov_b24b_race_tuning_default(struct CPUState* cpu) { return b24b_race_tuning_default(cpu, 0u); }
static int ov_b24b_race_tuning_load(struct CPUState* cpu) { return b24b_race_tuning_load(cpu, 0u); }
static int ov_b24c_chunk_blob_tables_clear(struct CPUState* cpu) { return b24c_chunk_blob_tables_clear(cpu, 0u); }
static int ov_b24c_chunk_blobs_register(struct CPUState* cpu) { return b24c_chunk_blobs_register(cpu, 0u); }
static int ov_b24c_chunk_paths_register(struct CPUState* cpu) { return b24c_chunk_paths_register(cpu, 0u); }
static int ov_b24c_tt_chunk_handler(struct CPUState* cpu) { return b24c_tt_chunk_handler(cpu, 0u); }
static int ov_b24c_chunk_set_ptr_800682a4(struct CPUState* cpu) { return b24c_chunk_set_ptr_800682a4(cpu, 0u); }
static int ov_b24c_chunk_set_char_record_ptr(struct CPUState* cpu) { return b24c_chunk_set_char_record_ptr(cpu, 0u); }
static int ov_b24c_object_modules_count(struct CPUState* cpu) { return b24c_object_modules_count(cpu, 0u); }
static int ov_b25a_menu_set_style(struct CPUState* cpu) { return b25a_menu_set_style(cpu, 0u); }
static int ov_b25a_menu_set_parent(struct CPUState* cpu) { return b25a_menu_set_parent(cpu, 0u); }
static int ov_b25a_menu_set_vertical(struct CPUState* cpu) { return b25a_menu_set_vertical(cpu, 0u); }
static int ov_b25a_menu_set_wrap(struct CPUState* cpu) { return b25a_menu_set_wrap(cpu, 0u); }
static int ov_b25a_menu_set_screen_callbacks(struct CPUState* cpu) { return b25a_menu_set_screen_callbacks(cpu, 0u); }
static int ov_b25a_menu_set_input_masks(struct CPUState* cpu) { return b25a_menu_set_input_masks(cpu, 0u); }
static int ov_b25a_menu_set_item_link(struct CPUState* cpu) { return b25a_menu_set_item_link(cpu, 0u); }
static int ov_b25b_menu_add_back(struct CPUState* cpu) { return b25b_menu_add_back(cpu, 0u); }
static int ov_b25b_menu_add_link(struct CPUState* cpu) { return b25b_menu_add_link(cpu, 0u); }
static int ov_b25b_menu_add_button(struct CPUState* cpu) { return b25b_menu_add_button(cpu, 0u); }
static int ov_b25b_menu_add_toggle(struct CPUState* cpu) { return b25b_menu_add_toggle(cpu, 0u); }
static int ov_b25b_menu_add_choice(struct CPUState* cpu) { return b25b_menu_add_choice(cpu, 0u); }
static int ov_b25c_pad_multitap_flag_get(struct CPUState* cpu) { return b25c_pad_multitap_flag_get(cpu, 0u); }
static int ov_b25c_pad_port_in_use(struct CPUState* cpu) { return b25c_pad_port_in_use(cpu, 0u); }
static int ov_b25c_gte_set_screen_offset(struct CPUState* cpu) { return b25c_gte_set_screen_offset(cpu, 0u); }
static int ov_b25c_rect8_to_vram(struct CPUState* cpu) { return b25c_rect8_to_vram(cpu, 0u); }
static int ov_b26a_racer_set_confused(struct CPUState* cpu) { return b26a_racer_set_confused(cpu, 0u); }
static int ov_b26a_racer_set_confused2(struct CPUState* cpu) { return b26a_racer_set_confused2(cpu, 0u); }
static int ov_b26a_size_effect_end(struct CPUState* cpu) { return b26a_size_effect_end(cpu, 0u); }
static int ov_b26a_confused_effect_end(struct CPUState* cpu) { return b26a_confused_effect_end(cpu, 0u); }
static int ov_b26a_float_effect_start(struct CPUState* cpu) { return b26a_float_effect_start(cpu, 0u); }
static int ov_b26a_racer_effect_unlink2(struct CPUState* cpu) { return b26a_racer_effect_unlink2(cpu, 0u); }
static int ov_b26a_effect_fade_out250(struct CPUState* cpu) { return b26a_effect_fade_out250(cpu, 0u); }
static int ov_b26a_effect_fade_out500(struct CPUState* cpu) { return b26a_effect_fade_out500(cpu, 0u); }
static int ov_b26a_effect_grow327(struct CPUState* cpu) { return b26a_effect_grow327(cpu, 0u); }
static int ov_b26a_blast_wave_effect_end(struct CPUState* cpu) { return b26a_blast_wave_effect_end(cpu, 0u); }
static int ov_b26a_state34_fx_end(struct CPUState* cpu) { return b26a_state34_fx_end(cpu, 0u); }
static int ov_b26b_hud_clock_icon(struct CPUState* cpu) { return b26b_hud_clock_icon(cpu, 0u); }
static int ov_b26b_obj_kind17_reset(struct CPUState* cpu) { return b26b_obj_kind17_reset(cpu, 0u); }
static int ov_b26b_obj_kind53_draw(struct CPUState* cpu) { return b26b_obj_kind53_draw(cpu, 0u); }
static int ov_b26b_obj_kind64_draw(struct CPUState* cpu) { return b26b_obj_kind64_draw(cpu, 0u); }
static int ov_b26b_obj_kind65_draw(struct CPUState* cpu) { return b26b_obj_kind65_draw(cpu, 0u); }
static int ov_b26b_state0_update(struct CPUState* cpu) { return b26b_state0_update(cpu, 0u); }
static int ov_b26c_cd_mode_set(struct CPUState* cpu) { return b26c_cd_mode_set(cpu, 0u); }
static int ov_b26c_file_load_state_init(struct CPUState* cpu) { return b26c_file_load_state_init(cpu, 0u); }
static int ov_b26c_circuit_file_name(struct CPUState* cpu) { return b26c_circuit_file_name(cpu, 0u); }
static int ov_b26c_cd_task_field12_set(struct CPUState* cpu) { return b26c_cd_task_field12_set(cpu, 0u); }
static int ov_b26c_descriptor_flag_clear(struct CPUState* cpu) { return b26c_descriptor_flag_clear(cpu, 0u); }
static int ov_b26c_sector_hook_stub(struct CPUState* cpu) { return b26c_sector_hook_stub(cpu, 0u); }
static int ov_b26c_race_character_mask_build(struct CPUState* cpu) { return b26c_race_character_mask_build(cpu, 0u); }
static int ov_b26c_record_times_from_profiles(struct CPUState* cpu) { return b26c_record_times_from_profiles(cpu, 0u); }
static int ov_b27a_node_set_shade(struct CPUState* cpu) { return b27a_node_set_shade(cpu, 0u); }
static int ov_b27a_node_set_bias(struct CPUState* cpu) { return b27a_node_set_bias(cpu, 0u); }
static int ov_b27a_node_set_mesh_flags(struct CPUState* cpu) { return b27a_node_set_mesh_flags(cpu, 0u); }
static int ov_b27a_sheets_reset(struct CPUState* cpu) { return b27a_sheets_reset(cpu, 0u); }
static int ov_b27a_sheets_set(struct CPUState* cpu) { return b27a_sheets_set(cpu, 0u); }
static int ov_b27a_object_records_set(struct CPUState* cpu) { return b27a_object_records_set(cpu, 0u); }
static int ov_b27a_effect_object_end(struct CPUState* cpu) { return b27a_effect_object_end(cpu, 0u); }
static int ov_b27a_effect_walk_match(struct CPUState* cpu) { return b27a_effect_walk_match(cpu, 0u); }
static int ov_b27b_particle_type25_update(struct CPUState* cpu) { return b27b_particle_type25_update(cpu, 0u); }
static int ov_b27b_particle_type9_update(struct CPUState* cpu) { return b27b_particle_type9_update(cpu, 0u); }
static int ov_b27b_particle_fade_end_update(struct CPUState* cpu) { return b27b_particle_fade_end_update(cpu, 0u); }
static int ov_b27b_particle_type20_update(struct CPUState* cpu) { return b27b_particle_type20_update(cpu, 0u); }
static int ov_b27b_emitter_kind23_preset(struct CPUState* cpu) { return b27b_emitter_kind23_preset(cpu, 0u); }
static int ov_b27b_emitter_kind6_preset(struct CPUState* cpu) { return b27b_emitter_kind6_preset(cpu, 0u); }
static int ov_b27b_disc_flash_effect6_start(struct CPUState* cpu) { return b27b_disc_flash_effect6_start(cpu, 0u); }
static int ov_b27b_effect64_start(struct CPUState* cpu) { return b27b_effect64_start(cpu, 0u); }
static int ov_b27c_backdrop_sprite_drift(struct CPUState* cpu) { return b27c_backdrop_sprite_drift(cpu, 0u); }
static int ov_b27c_backdrop_sprite_wrap(struct CPUState* cpu) { return b27c_backdrop_sprite_wrap(cpu, 0u); }
static int ov_b27c_backdrop_kind_damp(struct CPUState* cpu) { return b27c_backdrop_kind_damp(cpu, 0u); }
static int ov_b27c_backdrop_kind_bounce(struct CPUState* cpu) { return b27c_backdrop_kind_bounce(cpu, 0u); }
static int ov_b27c_player_circuit_open(struct CPUState* cpu) { return b27c_player_circuit_open(cpu, 0u); }
static int ov_b27c_overlay_switch_allowed(struct CPUState* cpu) { return b27c_overlay_switch_allowed(cpu, 0u); }
static int ov_b27c_record16_clear(struct CPUState* cpu) { return b27c_record16_clear(cpu, 0u); }
static int ov_b27c_race_obj_type1_slot0(struct CPUState* cpu) { return b27c_race_obj_type1_slot0(cpu, 0u); }
static int ov_b28a_player_level_single(struct CPUState* cpu) { return b28a_player_level_single(cpu, 0u); }
static int ov_b28a_profile_feature_earned(struct CPUState* cpu) { return b28a_profile_feature_earned(cpu, 0u); }
static int ov_b28a_cheat_code_detector(struct CPUState* cpu) { return b28a_cheat_code_detector(cpu, 0u); }
static int ov_b28b_model_instance_copy(struct CPUState* cpu) { return b28b_model_instance_copy(cpu, 0u); }
static int ov_b28b_vibration_init(struct CPUState* cpu) { return b28b_vibration_init(cpu, 0u); }
static int ov_b28b_pad_port_label_by_port(struct CPUState* cpu) { return b28b_pad_port_label_by_port(cpu, 0u); }
static int ov_b28b_code_jumps_relocate(struct CPUState* cpu) { return b28b_code_jumps_relocate(cpu, 0u); }
static int ov_b28b_hud_nop(struct CPUState* cpu) { return b28b_hud_nop(cpu, 0u); }
static int ov_b28c_cell_polys_collect(struct CPUState* cpu) { return b28c_cell_polys_collect(cpu, 0u); }
static int ov_b29a_racer_probe_segments(struct CPUState* cpu) { return b29a_racer_probe_segments(cpu, 0u); }
static int ov_b29b_hud_target_markers(struct CPUState* cpu) { return b29b_hud_target_markers(cpu, 0u); }
static int ov_b29c_sheet_draw_simple(struct CPUState* cpu) { return b29c_sheet_draw_simple(cpu, 0u); }
static int ov_b30a_tournsel_confirm_icons_draw(struct CPUState* cpu) { return b30a_tournsel_confirm_icons_draw(cpu, 0u); }
static int ov_b30b_sheet_draw_cells(struct CPUState* cpu) { return b30b_sheet_draw_cells(cpu, 0u); }
static int ov_b30c_mesh_draw(struct CPUState* cpu) { return b30c_mesh_draw(cpu, 0u); }
static int ov_b31a_sheet_draw_view(struct CPUState* cpu) { return b31a_sheet_draw_view(cpu, 0u); }
static int ov_b31a_profile_apply_features(struct CPUState* cpu) { return b31a_profile_apply_features(cpu, 0u); }
static int ov_b31b_circuit_block_draw(struct CPUState* cpu) { return b31b_circuit_block_draw(cpu, 0u); }
static int ov_b31b_object_modules_hook(struct CPUState* cpu) { return b31b_object_modules_hook(cpu, 0u); }
static int ov_b31c_node_draw(struct CPUState* cpu) { return b31c_node_draw(cpu, 0u); }
static int ov_b32a_sheets_draw(struct CPUState* cpu) { return b32a_sheets_draw(cpu, 0u); }
static int ov_b32a_circuit_draw_visible(struct CPUState* cpu) { return b32a_circuit_draw_visible(cpu, 0u); }
static int ov_b33a_racer_size_set(struct CPUState* cpu) { return b33a_racer_size_set(cpu, 0u); }
static int ov_b33a_ease_curve(struct CPUState* cpu) { return b33a_ease_curve(cpu, 0u); }
static int ov_b33a_racer_gravity(struct CPUState* cpu) { return b33a_racer_gravity(cpu, 0u); }
static int ov_b33a_race_settings_feature_scale(struct CPUState* cpu) { return b33a_race_settings_feature_scale(cpu, 0u); }
static int ov_b33b_camera_preset_set_target(struct CPUState* cpu) { return b33b_camera_preset_set_target(cpu, 0u); }
static int ov_b33b_racer_set_position(struct CPUState* cpu) { return b33b_racer_set_position(cpu, 0u); }
static int ov_b33c_camera_pose_build(struct CPUState* cpu) { return b33c_camera_pose_build(cpu, 0u); }
static int ov_b33c_racer_countdown_rev(struct CPUState* cpu) { return b33c_racer_countdown_rev(cpu, 0u); }
static int ov_b34a_path_yaw_pitch_get(struct CPUState* cpu) { return b34a_path_yaw_pitch_get(cpu, 0u); }
static int ov_b34a_path_mark_values_get(struct CPUState* cpu) { return b34a_path_mark_values_get(cpu, 0u); }
static int ov_b34a_zone_formation_point(struct CPUState* cpu) { return b34a_zone_formation_point(cpu, 0u); }
static int ov_b34b_load_progress(struct CPUState* cpu) { return b34b_load_progress(cpu, 0u); }
static int ov_b34b_transition_bars_draw(struct CPUState* cpu) { return b34b_transition_bars_draw(cpu, 0u); }
static int ov_b34b_racer_yaw_spin_step(struct CPUState* cpu) { return b34b_racer_yaw_spin_step(cpu, 0u); }
static int ov_b35a_arc_flight_init(struct CPUState* cpu) { return b35a_arc_flight_init(cpu, 0u); }
static int ov_b35a_obj_kind44_slot_draw(struct CPUState* cpu) { return b35a_obj_kind44_slot_draw(cpu, 0u); }
static int ov_b35b_dust_effect_start(struct CPUState* cpu) { return b35b_dust_effect_start(cpu, 0u); }
static int ov_b35b_effect_disc_draw(struct CPUState* cpu) { return b35b_effect_disc_draw(cpu, 0u); }
static int ov_b35b_splash_effect_draw(struct CPUState* cpu) { return b35b_splash_effect_draw(cpu, 0u); }
static int ov_b36a_reentry_aura_effect_draw(struct CPUState* cpu) { return b36a_reentry_aura_effect_draw(cpu, 0u); }
static int ov_b36a_racer_gauge_ring_draw(struct CPUState* cpu) { return b36a_racer_gauge_ring_draw(cpu, 0u); }
static int ov_b36a_attack_indicator_a_draw(struct CPUState* cpu) { return b36a_attack_indicator_a_draw(cpu, 0u); }
static int ov_b36b_racers_sort_by_distance_from(struct CPUState* cpu) { return b36b_racers_sort_by_distance_from(cpu, 0u); }
static int ov_b36b_attack_targets(struct CPUState* cpu) { return b36b_attack_targets(cpu, 0u); }
static int ov_b36b_obj_kind8_tick(struct CPUState* cpu) { return b36b_obj_kind8_tick(cpu, 0u); }
static int ov_b37a_attack_indicator_b_draw(struct CPUState* cpu) { return b37a_attack_indicator_b_draw(cpu, 0u); }
static int ov_b37a_effect64_draw(struct CPUState* cpu) { return b37a_effect64_draw(cpu, 0u); }
static int ov_b37a_effect67_draw(struct CPUState* cpu) { return b37a_effect67_draw(cpu, 0u); }
static int ov_b37b_effect5_draw(struct CPUState* cpu) { return b37b_effect5_draw(cpu, 0u); }
static int ov_b37b_segment_vs_box(struct CPUState* cpu) { return b37b_segment_vs_box(cpu, 0u); }
static int ov_b37b_pickups_draw(struct CPUState* cpu) { return b37b_pickups_draw(cpu, 0u); }
static int ov_b38a_racer_move_rel(struct CPUState* cpu) { return b38a_racer_move_rel(cpu, 0u); }
static int ov_b38a_pad_maps_for_menu(struct CPUState* cpu) { return b38a_pad_maps_for_menu(cpu, 0u); }
static int ov_b38a_transition_draw(struct CPUState* cpu) { return b38a_transition_draw(cpu, 0u); }
static int ov_b38b_camera_path_object_place(struct CPUState* cpu) { return b38b_camera_path_object_place(cpu, 0u); }
static int ov_b38b_obj_kind44_reset(struct CPUState* cpu) { return b38b_obj_kind44_reset(cpu, 0u); }
static int ov_b38b_obj_kind44_draw(struct CPUState* cpu) { return b38b_obj_kind44_draw(cpu, 0u); }
static int ov_b39_rand_signed(struct CPUState* cpu) { return b39_rand_signed(cpu, 0u); }
static int ov_b39_racer_sound_at(struct CPUState* cpu) { return b39_racer_sound_at(cpu, 0u); }
static int ov_b39_racer_sound_at_low(struct CPUState* cpu) { return b39_racer_sound_at_low(cpu, 0u); }
static int ov_b39_racer_loop_sound_start(struct CPUState* cpu) { return b39_racer_loop_sound_start(cpu, 0u); }
static int ov_b39a_state12_enter(struct CPUState* cpu) { return b39a_run(cpu, 0u); }
static int ov_b39a_state13_enter(struct CPUState* cpu) { return b39a_run(cpu, 1u); }
static int ov_b39a_state53_enter(struct CPUState* cpu) { return b39a_run(cpu, 2u); }
static int ov_b39a_state21_enter(struct CPUState* cpu) { return b39a_run(cpu, 3u); }
static int ov_b39a_state22_enter(struct CPUState* cpu) { return b39a_run(cpu, 4u); }
static int ov_b39a_state24_enter(struct CPUState* cpu) { return b39a_run(cpu, 5u); }
static int ov_b39a_state25_enter(struct CPUState* cpu) { return b39a_run(cpu, 6u); }
static int ov_b39a_state26_enter(struct CPUState* cpu) { return b39a_run(cpu, 7u); }
static int ov_b39a_state27_enter(struct CPUState* cpu) { return b39a_run(cpu, 8u); }
static int ov_b39a_state28_enter(struct CPUState* cpu) { return b39a_run(cpu, 9u); }
static int ov_b39a_state29_enter(struct CPUState* cpu) { return b39a_run(cpu, 10u); }
static int ov_b39a_state30_enter(struct CPUState* cpu) { return b39a_run(cpu, 11u); }
static int ov_b39a_state32_enter(struct CPUState* cpu) { return b39a_run(cpu, 12u); }
static int ov_b39a_state34_enter(struct CPUState* cpu) { return b39a_run(cpu, 13u); }
static int ov_b39a_state35_enter(struct CPUState* cpu) { return b39a_run(cpu, 14u); }
static int ov_b39a_state31_enter(struct CPUState* cpu) { return b39a_run(cpu, 15u); }
static int ov_b39a_state36_enter(struct CPUState* cpu) { return b39a_run(cpu, 16u); }
static int ov_b39a_state38_enter(struct CPUState* cpu) { return b39a_run(cpu, 17u); }
static int ov_b39a_state39_enter(struct CPUState* cpu) { return b39a_run(cpu, 18u); }
static int ov_b39a_state40_enter(struct CPUState* cpu) { return b39a_run(cpu, 19u); }
static int ov_b39a_state41_enter(struct CPUState* cpu) { return b39a_run(cpu, 20u); }
static int ov_b39a_state42_enter(struct CPUState* cpu) { return b39a_run(cpu, 21u); }
static int ov_b39a_state43_enter(struct CPUState* cpu) { return b39a_run(cpu, 22u); }
static int ov_b39a_state44_enter(struct CPUState* cpu) { return b39a_run(cpu, 23u); }
static int ov_b39a_state45_enter(struct CPUState* cpu) { return b39a_run(cpu, 24u); }
static int ov_b39a_state48_enter(struct CPUState* cpu) { return b39a_run(cpu, 25u); }
static int ov_b39a_state49_enter(struct CPUState* cpu) { return b39a_run(cpu, 26u); }
static int ov_b39a_state54_enter(struct CPUState* cpu) { return b39a_run(cpu, 27u); }
static int ov_b39a_state55_enter(struct CPUState* cpu) { return b39a_run(cpu, 28u); }
static int ov_b39a_state46_enter(struct CPUState* cpu) { return b39a_run(cpu, 29u); }
static int ov_b39a_state47_enter(struct CPUState* cpu) { return b39a_run(cpu, 30u); }
static int ov_b39b_particle_type1_start(struct CPUState* cpu) { return b39b_particle_type1_start(cpu, 0u); }
static int ov_b39b_particle_type15_start(struct CPUState* cpu) { return b39b_particle_type15_start(cpu, 0u); }
static int ov_b39b_particle_type2_start(struct CPUState* cpu) { return b39b_particle_type2_start(cpu, 0u); }
static int ov_b39b_particle_type4_start(struct CPUState* cpu) { return b39b_particle_type4_start(cpu, 0u); }
static int ov_b39b_particle_type24_start(struct CPUState* cpu) { return b39b_particle_type24_start(cpu, 0u); }
static int ov_b39b_particle_type32_start(struct CPUState* cpu) { return b39b_particle_type32_start(cpu, 0u); }
static int ov_b39b_particle_type8_start(struct CPUState* cpu) { return b39b_particle_type8_start(cpu, 0u); }
static int ov_b39b_particle_type10_start(struct CPUState* cpu) { return b39b_particle_type10_start(cpu, 0u); }
static int ov_b39b_particle_type26_start(struct CPUState* cpu) { return b39b_particle_type26_start(cpu, 0u); }
static int ov_b39b_particle_type27_start(struct CPUState* cpu) { return b39b_particle_type27_start(cpu, 0u); }
static int ov_b39b_particle_type28_start(struct CPUState* cpu) { return b39b_particle_type28_start(cpu, 0u); }
static int ov_b39b_particle_type16_start(struct CPUState* cpu) { return b39b_particle_type16_start(cpu, 0u); }
static int ov_b39b_particle_type29_start(struct CPUState* cpu) { return b39b_particle_type29_start(cpu, 0u); }
static int ov_b39b_particle_type11_start(struct CPUState* cpu) { return b39b_particle_type11_start(cpu, 0u); }
static int ov_b39b_particle_type12_start(struct CPUState* cpu) { return b39b_particle_type12_start(cpu, 0u); }
static int ov_b39b_particle_type30_start(struct CPUState* cpu) { return b39b_particle_type30_start(cpu, 0u); }
static int ov_b39b_particle_type20_start(struct CPUState* cpu) { return b39b_particle_type20_start(cpu, 0u); }
static int ov_b39b_particle_type18_start(struct CPUState* cpu) { return b39b_particle_type18_start(cpu, 0u); }
static int ov_b39b_particle_type17_start(struct CPUState* cpu) { return b39b_particle_type17_start(cpu, 0u); }
static int ov_b39b_particle_type25_start(struct CPUState* cpu) { return b39b_particle_type25_start(cpu, 0u); }
static int ov_b40a_particle_type8_update(struct CPUState* cpu) { return b40a_run(cpu, 0); }
static int ov_b40a_particle_type16_update(struct CPUState* cpu) { return b40a_run(cpu, 1); }
static int ov_b40a_particle_type1_update(struct CPUState* cpu) { return b40a_run(cpu, 2); }
static int ov_b40a_particle_type2_update(struct CPUState* cpu) { return b40a_run(cpu, 3); }
static int ov_b40a_particle_type15_update(struct CPUState* cpu) { return b40a_run(cpu, 4); }
static int ov_b40a_particle_type4_update(struct CPUState* cpu) { return b40a_run(cpu, 5); }
static int ov_b40a_particle_type3_update(struct CPUState* cpu) { return b40a_run(cpu, 6); }
static int ov_b40a_particle_type24_update(struct CPUState* cpu) { return b40a_run(cpu, 7); }
static int ov_b40a_particle_type26_update(struct CPUState* cpu) { return b40a_run(cpu, 8); }
static int ov_b40a_particle_type10_update(struct CPUState* cpu) { return b40a_run(cpu, 9); }
static int ov_b40a_particle_type27_update(struct CPUState* cpu) { return b40a_run(cpu, 10); }
static int ov_b40a_particle_type29_update(struct CPUState* cpu) { return b40a_run(cpu, 11); }
static int ov_b40a_particle_type12_update(struct CPUState* cpu) { return b40a_run(cpu, 12); }
static int ov_b40a_particle_type13_update(struct CPUState* cpu) { return b40a_run(cpu, 13); }
static int ov_b40a_particle_type17_update(struct CPUState* cpu) { return b40a_run(cpu, 14); }
static int ov_b40a_particle_type18_update(struct CPUState* cpu) { return b40a_run(cpu, 15); }
static int ov_b40a_particle_type19_update(struct CPUState* cpu) { return b40a_run(cpu, 16); }
static int ov_b40a_particle_type21_update(struct CPUState* cpu) { return b40a_run(cpu, 17); }
static int ov_b40a_particle_type32_update(struct CPUState* cpu) { return b40a_run(cpu, 18); }
static int ov_b40a_pause_menu_sfx_move(struct CPUState* cpu) { return b40a_run(cpu, 19); }
static int ov_b40a_pause_menu_sfx_value(struct CPUState* cpu) { return b40a_run(cpu, 20); }
static int ov_b40a_pause_menu_sfx_select(struct CPUState* cpu) { return b40a_run(cpu, 21); }
static int ov_b40a_pause_menu_sfx_back(struct CPUState* cpu) { return b40a_run(cpu, 22); }
static int ov_b40a_powerup0_use(struct CPUState* cpu) { return b40a_run(cpu, 23); }
static int ov_b40a_powerup1_use(struct CPUState* cpu) { return b40a_run(cpu, 24); }
static int ov_b40a_powerup2_use(struct CPUState* cpu) { return b40a_run(cpu, 25); }
static int ov_b40a_powerup3_use(struct CPUState* cpu) { return b40a_run(cpu, 26); }
static int ov_b40a_powerup4_use(struct CPUState* cpu) { return b40a_run(cpu, 27); }
static int ov_b40a_race_obj_type5_draw(struct CPUState* cpu) { return b40a_run(cpu, 28); }
static int ov_b40a_race_obj_type1_draw(struct CPUState* cpu) { return b40a_run(cpu, 29); }
static int ov_b40a_race_obj_type1_slot8(struct CPUState* cpu) { return b40a_run(cpu, 30); }
static int ov_b40a_race_obj_type1_destroy(struct CPUState* cpu) { return b40a_run(cpu, 31); }
static int ov_b40a_race_obj_type2_slot0(struct CPUState* cpu) { return b40a_run(cpu, 32); }
static int ov_b40a_race_obj_type2_slot8(struct CPUState* cpu) { return b40a_run(cpu, 33); }
static int ov_b40a_race_obj_type2_destroy(struct CPUState* cpu) { return b40a_run(cpu, 34); }
static int ov_b40a_race_obj_type4_draw(struct CPUState* cpu) { return b40a_run(cpu, 35); }
static int ov_b40a_race_obj_type5_destroy(struct CPUState* cpu) { return b40a_run(cpu, 36); }
static int ov_b40a_race_obj_type6_draw(struct CPUState* cpu) { return b40a_run(cpu, 37); }
static int ov_b40a_race_obj_type6_destroy(struct CPUState* cpu) { return b40a_run(cpu, 38); }

static int ov_b40b_obj_create_kind22(struct CPUState* cpu) { return b40b_run(cpu, 0u); }
static int ov_b40b_obj_create_kind8(struct CPUState* cpu) { return b40b_run(cpu, 1u); }
static int ov_b40b_obj_kind8_reset(struct CPUState* cpu) { return b40b_run(cpu, 2u); }
static int ov_b40b_obj_kind8_destroy(struct CPUState* cpu) { return b40b_run(cpu, 3u); }
static int ov_b40b_obj_kind7_reset(struct CPUState* cpu) { return b40b_run(cpu, 4u); }
static int ov_b40b_obj_create_kind14(struct CPUState* cpu) { return b40b_run(cpu, 5u); }
static int ov_b40b_obj_kind14_reset(struct CPUState* cpu) { return b40b_run(cpu, 6u); }
static int ov_b40b_obj_create_kind17(struct CPUState* cpu) { return b40b_run(cpu, 7u); }
static int ov_b40b_obj_create_kind50(struct CPUState* cpu) { return b40b_run(cpu, 8u); }
static int ov_b40b_obj_kind50_reset(struct CPUState* cpu) { return b40b_run(cpu, 9u); }
static int ov_b40b_obj_kind50_destroy(struct CPUState* cpu) { return b40b_run(cpu, 10u); }
static int ov_b40b_obj_create_kind32(struct CPUState* cpu) { return b40b_run(cpu, 11u); }
static int ov_b40b_obj_kind32_reset(struct CPUState* cpu) { return b40b_run(cpu, 12u); }
static int ov_b40b_obj_create_kind62(struct CPUState* cpu) { return b40b_run(cpu, 13u); }
static int ov_b40b_obj_create_kind29(struct CPUState* cpu) { return b40b_run(cpu, 14u); }
static int ov_b40b_obj_kind29_reset(struct CPUState* cpu) { return b40b_run(cpu, 15u); }
static int ov_b40b_obj_create_kind61(struct CPUState* cpu) { return b40b_run(cpu, 16u); }
static int ov_b40b_obj_create_kind36(struct CPUState* cpu) { return b40b_run(cpu, 17u); }
static int ov_b40b_obj_create_kind4(struct CPUState* cpu) { return b40b_run(cpu, 18u); }
static int ov_b40b_obj_create_kind1(struct CPUState* cpu) { return b40b_run(cpu, 19u); }
static int ov_b40b_obj_create_kind53(struct CPUState* cpu) { return b40b_run(cpu, 20u); }
static int ov_b40b_obj_kind53_restart(struct CPUState* cpu) { return b40b_run(cpu, 21u); }
static int ov_b40b_obj_create_kind54(struct CPUState* cpu) { return b40b_run(cpu, 22u); }
static int ov_b40b_obj_kind54_reset(struct CPUState* cpu) { return b40b_run(cpu, 23u); }
static int ov_b40b_obj_create_kind44(struct CPUState* cpu) { return b40b_run(cpu, 24u); }
static int ov_b40b_obj_create_kind42(struct CPUState* cpu) { return b40b_run(cpu, 25u); }
static int ov_b40b_obj_kind42_reset(struct CPUState* cpu) { return b40b_run(cpu, 26u); }
static int ov_b40b_obj_kind64_reset(struct CPUState* cpu) { return b40b_run(cpu, 27u); }
static int ov_b40b_obj_create_kind64(struct CPUState* cpu) { return b40b_run(cpu, 28u); }
static int ov_b40b_obj_create_kind65(struct CPUState* cpu) { return b40b_run(cpu, 29u); }
static int ov_b40b_obj_create_kind66(struct CPUState* cpu) { return b40b_run(cpu, 30u); }
static int ov_b40b_obj_create_kind67(struct CPUState* cpu) { return b40b_run(cpu, 31u); }
static int ov_b40b_obj_kind67_destroy(struct CPUState* cpu) { return b40b_run(cpu, 32u); }
static int ov_b40b_object_alloc(struct CPUState* cpu) { return b40b_run(cpu, 33u); }
static int ov_b40b_obj_type_call_c(struct CPUState* cpu) { return b40b_run(cpu, 34u); }
static int ov_b41a_effect36_end(struct CPUState* cpu) { return b41a_run(cpu, 0u); }
static int ov_b41a_effect36_timer(struct CPUState* cpu) { return b41a_run(cpu, 1u); }
static int ov_b41a_state34_fx_start(struct CPUState* cpu) { return b41a_run(cpu, 2u); }
static int ov_b41a_fall_effect9_start(struct CPUState* cpu) { return b41a_run(cpu, 3u); }
static int ov_b41a_fall_effect9_update(struct CPUState* cpu) { return b41a_run(cpu, 4u); }
static int ov_b41a_fall_effect8_start(struct CPUState* cpu) { return b41a_run(cpu, 5u); }
static int ov_b41a_stun_effect_start(struct CPUState* cpu) { return b41a_run(cpu, 6u); }
static int ov_b41a_stun_effect_update(struct CPUState* cpu) { return b41a_run(cpu, 7u); }
static int ov_b41a_stun_effect_draw(struct CPUState* cpu) { return b41a_run(cpu, 8u); }
static int ov_b41a_blast_wave_effect_update(struct CPUState* cpu) { return b41a_run(cpu, 9u); }
static int ov_b41a_fall_effect1_start(struct CPUState* cpu) { return b41a_run(cpu, 10u); }
static int ov_b41a_fall_effect1_end(struct CPUState* cpu) { return b41a_run(cpu, 11u); }
static int ov_b41a_reentry_effect_start(struct CPUState* cpu) { return b41a_run(cpu, 12u); }
static int ov_b41a_reentry_effect_end(struct CPUState* cpu) { return b41a_run(cpu, 13u); }
static int ov_b41a_fall_effect9_end(struct CPUState* cpu) { return b41a_run(cpu, 14u); }
static int ov_b41a_fall_effect11_update(struct CPUState* cpu) { return b41a_run(cpu, 15u); }
static int ov_b41a_fall_effect11_end(struct CPUState* cpu) { return b41a_run(cpu, 16u); }
static int ov_b41a_fall_burn_effect_update(struct CPUState* cpu) { return b41a_run(cpu, 17u); }
static int ov_b41a_fall_burn_effect_end(struct CPUState* cpu) { return b41a_run(cpu, 18u); }
static int ov_b41a_fall_effect13_end(struct CPUState* cpu) { return b41a_run(cpu, 19u); }
static int ov_b41a_fall_effect14_start(struct CPUState* cpu) { return b41a_run(cpu, 20u); }
static int ov_b41a_flatten_effect_start(struct CPUState* cpu) { return b41a_run(cpu, 21u); }
static int ov_b41a_flatten_effect_end(struct CPUState* cpu) { return b41a_run(cpu, 22u); }
static int ov_b41a_stun_area_update(struct CPUState* cpu) { return b41a_run(cpu, 23u); }
static int ov_b41a_stun_effect_end(struct CPUState* cpu) { return b41a_run(cpu, 24u); }
static int ov_b41a_blast_victim_tint_update(struct CPUState* cpu) { return b41a_run(cpu, 25u); }
static int ov_b41a_blast_victim_tint_end(struct CPUState* cpu) { return b41a_run(cpu, 26u); }
static int ov_b41a_effect64_update(struct CPUState* cpu) { return b41a_run(cpu, 27u); }
static int ov_b41a_wake_trail_effect_start(struct CPUState* cpu) { return b41a_run(cpu, 28u); }
static int ov_b41a_wake_trail_effect_end(struct CPUState* cpu) { return b41a_run(cpu, 29u); }
static int ov_b41a_shrink_effect_update(struct CPUState* cpu) { return b41a_run(cpu, 30u); }
static int ov_b41a_shrink_effect_fade(struct CPUState* cpu) { return b41a_run(cpu, 31u); }
static int ov_b41a_confuse_effect_draw(struct CPUState* cpu) { return b41a_run(cpu, 32u); }
static int ov_b41a_float_effect_begin(struct CPUState* cpu) { return b41a_run(cpu, 33u); }
static int ov_b41a_float_effect_end(struct CPUState* cpu) { return b41a_run(cpu, 34u); }
static int ov_b41a_power_up2_effect_start(struct CPUState* cpu) { return b41a_run(cpu, 35u); }
static int ov_b41b_state11_enter(struct CPUState* cpu) { return b41b_run(cpu, 0u); }
static int ov_b41b_state11_update(struct CPUState* cpu) { return b41b_run(cpu, 1u); }
static int ov_b41b_state9_enter(struct CPUState* cpu) { return b41b_run(cpu, 2u); }
static int ov_b41b_state9_update(struct CPUState* cpu) { return b41b_run(cpu, 3u); }
static int ov_b41b_state9_exit(struct CPUState* cpu) { return b41b_run(cpu, 4u); }
static int ov_b41b_state3_enter(struct CPUState* cpu) { return b41b_run(cpu, 5u); }
static int ov_b41b_state4to6_update(struct CPUState* cpu) { return b41b_run(cpu, 6u); }
static int ov_b41b_state2_update(struct CPUState* cpu) { return b41b_run(cpu, 7u); }
static int ov_b41b_state3_update(struct CPUState* cpu) { return b41b_run(cpu, 8u); }
static int ov_b41b_state3_exit(struct CPUState* cpu) { return b41b_run(cpu, 9u); }
static int ov_b41b_state4to6_exit(struct CPUState* cpu) { return b41b_run(cpu, 10u); }
static int ov_b41b_state52_update(struct CPUState* cpu) { return b41b_run(cpu, 11u); }
static int ov_b41b_state50_update(struct CPUState* cpu) { return b41b_run(cpu, 12u); }
static int ov_b41b_state0_exit(struct CPUState* cpu) { return b41b_run(cpu, 13u); }
static int ov_b41b_state56_exit(struct CPUState* cpu) { return b41b_run(cpu, 14u); }
static int ov_b41b_state18_19_enter(struct CPUState* cpu) { return b41b_run(cpu, 15u); }
static int ov_b41b_state20_exit(struct CPUState* cpu) { return b41b_run(cpu, 16u); }
static int ov_b41b_state16_enter(struct CPUState* cpu) { return b41b_run(cpu, 17u); }
static int ov_b41b_state23_enter(struct CPUState* cpu) { return b41b_run(cpu, 18u); }
static int ov_b41b_state17_enter(struct CPUState* cpu) { return b41b_run(cpu, 19u); }
static int ov_b41b_state34_exit(struct CPUState* cpu) { return b41b_run(cpu, 20u); }
static int ov_b41b_state10_enter(struct CPUState* cpu) { return b41b_run(cpu, 21u); }
static int ov_b41b_state10_update(struct CPUState* cpu) { return b41b_run(cpu, 22u); }
static int ov_b41b_state7_8_enter(struct CPUState* cpu) { return b41b_run(cpu, 23u); }
static int ov_b41b_state7_8_update(struct CPUState* cpu) { return b41b_run(cpu, 24u); }
static int ov_b41b_state7_8_exit(struct CPUState* cpu) { return b41b_run(cpu, 25u); }
static int ov_b41b_camera_path_create(struct CPUState* cpu) { return b41b_run(cpu, 26u); }
static int ov_b41b_camera_path_rewind(struct CPUState* cpu) { return b41b_run(cpu, 27u); }
static int ov_b41b_obj_kind32_tick(struct CPUState* cpu) { return b41b_run(cpu, 28u); }
static int ov_b41b_obj_kind29_tick(struct CPUState* cpu) { return b41b_run(cpu, 29u); }
static int ov_b41b_obj_kind61_tick(struct CPUState* cpu) { return b41b_run(cpu, 30u); }
static int ov_b41b_obj_kind1_tick(struct CPUState* cpu) { return b41b_run(cpu, 31u); }
static int ov_b41b_obj_kind53_tick(struct CPUState* cpu) { return b41b_run(cpu, 32u); }
static int ov_b41b_obj_kind44_slot_tick(struct CPUState* cpu) { return b41b_run(cpu, 33u); }
static int ov_b41b_obj_kind42_tick(struct CPUState* cpu) { return b41b_run(cpu, 34u); }
static int ov_b41b_obj_kind64_tick(struct CPUState* cpu) { return b41b_run(cpu, 35u); }
static int ov_b41b_obj_kind67_tick(struct CPUState* cpu) { return b41b_run(cpu, 36u); }
static int ov_b42a_objects_draw(struct CPUState* cpu) { return b42a_run(cpu, 0u); }
static int ov_b42a_objects_clear(struct CPUState* cpu) { return b42a_run(cpu, 1u); }
static int ov_b42a_object_link_new(struct CPUState* cpu) { return b42a_run(cpu, 2u); }
static int ov_b42a_object_destroy_default(struct CPUState* cpu) { return b42a_run(cpu, 3u); }
static int ov_b42a_anim_apply(struct CPUState* cpu) { return b42a_run(cpu, 4u); }
static int ov_b42a_anim_update(struct CPUState* cpu) { return b42a_run(cpu, 5u); }
static int ov_b42a_model_instance_update(struct CPUState* cpu) { return b42a_run(cpu, 6u); }
static int ov_b42a_instance_remove(struct CPUState* cpu) { return b42a_run(cpu, 7u); }
static int ov_b42a_model_list_draw(struct CPUState* cpu) { return b42a_run(cpu, 8u); }
static int ov_b42a_node_create(struct CPUState* cpu) { return b42a_run(cpu, 9u); }
static int ov_b42a_node_unlink(struct CPUState* cpu) { return b42a_run(cpu, 10u); }
static int ov_b42a_node_pool_create(struct CPUState* cpu) { return b42a_run(cpu, 11u); }
static int ov_b42a_node_pool_alloc(struct CPUState* cpu) { return b42a_run(cpu, 12u); }
static int ov_b42a_node_pool_release(struct CPUState* cpu) { return b42a_run(cpu, 13u); }
static int ov_b42a_node_pool_free(struct CPUState* cpu) { return b42a_run(cpu, 14u); }
static int ov_b42a_model_set_shade(struct CPUState* cpu) { return b42a_run(cpu, 15u); }
static int ov_b42a_model_set_depth_bias(struct CPUState* cpu) { return b42a_run(cpu, 16u); }
static int ov_b42a_model_set_mesh_flags(struct CPUState* cpu) { return b42a_run(cpu, 17u); }
static int ov_b42a_frame_models_update(struct CPUState* cpu) { return b42a_run(cpu, 18u); }
static int ov_b42a_racers_screen_update(struct CPUState* cpu) { return b42a_run(cpu, 19u); }
static int ov_b42a_effect_spawn(struct CPUState* cpu) { return b42a_run(cpu, 20u); }
static int ov_b42a_racer_effect_find(struct CPUState* cpu) { return b42a_run(cpu, 21u); }
static int ov_b42a_effects_end_of_owner(struct CPUState* cpu) { return b42a_run(cpu, 22u); }
static int ov_b42a_effects_end(struct CPUState* cpu) { return b42a_run(cpu, 23u); }
static int ov_b42a_effect_start(struct CPUState* cpu) { return b42a_run(cpu, 24u); }
static int ov_b42a_particle_spawn(struct CPUState* cpu) { return b42a_run(cpu, 25u); }
static int ov_b42a_hit_area_create(struct CPUState* cpu) { return b42a_run(cpu, 26u); }
static int ov_b42a_racer_zone_pushes(struct CPUState* cpu) { return b42a_run(cpu, 27u); }
static int ov_b42a_ai_hint_pool_create(struct CPUState* cpu) { return b42a_run(cpu, 28u); }
static int ov_b42a_ai_hint_pool_free(struct CPUState* cpu) { return b42a_run(cpu, 29u); }
static int ov_b42a_ai_hint_spawn(struct CPUState* cpu) { return b42a_run(cpu, 30u); }
static int ov_b42a_ai_hints_update(struct CPUState* cpu) { return b42a_run(cpu, 31u); }
static int ov_b42a_particle_create(struct CPUState* cpu) { return b42a_run(cpu, 32u); }
static int ov_b42a_particle_cluster_init(struct CPUState* cpu) { return b42a_run(cpu, 33u); }
static int ov_b42a_particle_cluster_morph(struct CPUState* cpu) { return b42a_run(cpu, 34u); }
static int ov_b42a_particle_type0_start(struct CPUState* cpu) { return b42a_run(cpu, 35u); }
static int ov_b42a_particle_type3_start(struct CPUState* cpu) { return b42a_run(cpu, 36u); }
static int ov_b42a_blast_wave_hit(struct CPUState* cpu) { return b42a_run(cpu, 37u); }
static int ov_b42a_particle_type19_start(struct CPUState* cpu) { return b42a_run(cpu, 38u); }
static int ov_b42b_place_at_point(struct CPUState* cpu) { return b42b_run(cpu, 0u); }
static int ov_b42b_line_reset(struct CPUState* cpu) { return b42b_run(cpu, 1u); }
static int ov_b42b_fork_choose(struct CPUState* cpu) { return b42b_run(cpu, 2u); }
static int ov_b42b_loop_sound_update(struct CPUState* cpu) { return b42b_run(cpu, 3u); }
static int ov_b42b_flags_clear(struct CPUState* cpu) { return b42b_run(cpu, 4u); }
static int ov_b42b_palettes_reset(struct CPUState* cpu) { return b42b_run(cpu, 5u); }
static int ov_b42b_line_advance(struct CPUState* cpu) { return b42b_run(cpu, 6u); }
static int ov_b42b_loop_sound_stop(struct CPUState* cpu) { return b42b_run(cpu, 7u); }
static int ov_b42b_vibration_stop_all(struct CPUState* cpu) { return b42b_run(cpu, 8u); }
static int ov_b42b_rank_sort(struct CPUState* cpu) { return b42b_run(cpu, 9u); }
static int ov_b42b_voice_alloc(struct CPUState* cpu) { return b42b_run(cpu, 10u); }
static int ov_b42b_set_volume_both(struct CPUState* cpu) { return b42b_run(cpu, 11u); }
static int ov_b42b_set_volume(struct CPUState* cpu) { return b42b_run(cpu, 12u); }
static int ov_b42b_voice_move(struct CPUState* cpu) { return b42b_run(cpu, 13u); }
static int ov_b42b_voice_pitch(struct CPUState* cpu) { return b42b_run(cpu, 14u); }
static int ov_b42b_options_apply(struct CPUState* cpu) { return b42b_run(cpu, 15u); }
static int ov_b42b_sound_stop(struct CPUState* cpu) { return b42b_run(cpu, 16u); }
static int ov_b42b_sound_stop_all(struct CPUState* cpu) { return b42b_run(cpu, 17u); }
static int ov_b42b_pitch_raw(struct CPUState* cpu) { return b42b_run(cpu, 18u); }
static int ov_b42b_mute_except(struct CPUState* cpu) { return b42b_run(cpu, 19u); }
static int ov_b42b_find_playing(struct CPUState* cpu) { return b42b_run(cpu, 20u); }
static int ov_b42b_fall_effect_start(struct CPUState* cpu) { return b42b_run(cpu, 21u); }
static int ov_b42b_char_sound(struct CPUState* cpu) { return b42b_run(cpu, 22u); }
static int ov_b42b_camera_swing(struct CPUState* cpu) { return b42b_run(cpu, 23u); }
static int ov_b42b_palettes_thunk(struct CPUState* cpu) { return b42b_run(cpu, 24u); }
static int ov_b42b_banner(struct CPUState* cpu) { return b42b_run(cpu, 25u); }
static int ov_b42b_target_panel(struct CPUState* cpu) { return b42b_run(cpu, 26u); }
static int ov_b42b_end_timer(struct CPUState* cpu) { return b42b_run(cpu, 27u); }
static int ov_b42b_fall_out(struct CPUState* cpu) { return b42b_run(cpu, 28u); }
static int ov_b42b_go_start(struct CPUState* cpu) { return b42b_run(cpu, 29u); }
static int ov_b42b_go_update(struct CPUState* cpu) { return b42b_run(cpu, 30u); }
static int ov_b42b_music_play(struct CPUState* cpu) { return b42b_run(cpu, 31u); }
static int ov_b42b_music_stop(struct CPUState* cpu) { return b42b_run(cpu, 32u); }
static int ov_b42b_blast_hit(struct CPUState* cpu) { return b42b_run(cpu, 33u); }
static int ov_b42b_stun(struct CPUState* cpu) { return b42b_run(cpu, 34u); }
static int ov_b42b_effect_attach(struct CPUState* cpu) { return b42b_run(cpu, 35u); }
static int ov_b42b_item_end(struct CPUState* cpu) { return b42b_run(cpu, 36u); }
static int ov_b43a_attack_modules_free(struct CPUState* cpu) { return b43a_run(cpu, 0u); }
static int ov_b43a_contact_normal(struct CPUState* cpu) { return b43a_run(cpu, 1u); }
static int ov_b43a_racer_vs_volumes_run(struct CPUState* cpu) { return b43a_run(cpu, 2u); }
static int ov_b43a_ground_cell_probe(struct CPUState* cpu) { return b43a_run(cpu, 3u); }
static int ov_b43a_ai_chase_pickup(struct CPUState* cpu) { return b43a_run(cpu, 4u); }
static int ov_b43a_ai_aim_racing_line(struct CPUState* cpu) { return b43a_run(cpu, 5u); }
static int ov_b43a_ai_follow_floor(struct CPUState* cpu) { return b43a_run(cpu, 6u); }
static int ov_b43a_ai_catch_up(struct CPUState* cpu) { return b43a_run(cpu, 7u); }
static int ov_b43a_racer_stuck_check(struct CPUState* cpu) { return b43a_run(cpu, 8u); }
static int ov_b43a_track_node_update(struct CPUState* cpu) { return b43a_run(cpu, 9u); }
static int ov_b43a_trail_emitter(struct CPUState* cpu) { return b43a_run(cpu, 10u); }
static int ov_b43a_racer_jump(struct CPUState* cpu) { return b43a_run(cpu, 11u); }
static int ov_b43a_surface_update(struct CPUState* cpu) { return b43a_run(cpu, 12u); }
static int ov_b43a_start_boost(struct CPUState* cpu) { return b43a_run(cpu, 13u); }
static int ov_b43a_boost_level(struct CPUState* cpu) { return b43a_run(cpu, 14u); }
static int ov_b43a_floor_update(struct CPUState* cpu) { return b43a_run(cpu, 15u); }
static int ov_b43a_wake_attach_once(struct CPUState* cpu) { return b43a_run(cpu, 16u); }
static int ov_b43a_wake_attach_or_feed(struct CPUState* cpu) { return b43a_run(cpu, 17u); }
static int ov_b43a_wake_slots_clear(struct CPUState* cpu) { return b43a_run(cpu, 18u); }
static int ov_b43a_splash_end(struct CPUState* cpu) { return b43a_run(cpu, 19u); }
static int ov_b43a_effect36_create_b(struct CPUState* cpu) { return b43a_run(cpu, 20u); }
static int ov_b43a_item_events(struct CPUState* cpu) { return b43a_run(cpu, 21u); }
static int ov_b43a_last_team(struct CPUState* cpu) { return b43a_run(cpu, 22u); }
static int ov_b43a_racer_finish(struct CPUState* cpu) { return b43a_run(cpu, 23u); }
static int ov_b43a_rank_update(struct CPUState* cpu) { return b43a_run(cpu, 24u); }
static int ov_b43a_effect_relocate(struct CPUState* cpu) { return b43a_run(cpu, 25u); }
static int ov_b43a_bump_effect(struct CPUState* cpu) { return b43a_run(cpu, 26u); }
static int ov_b43a_target_warnings(struct CPUState* cpu) { return b43a_run(cpu, 27u); }
static int ov_b43a_pick_variant(struct CPUState* cpu) { return b43a_run(cpu, 28u); }
static int ov_b43a_ghost_commit(struct CPUState* cpu) { return b43a_run(cpu, 29u); }
static int ov_b43a_ghost_lap_start(struct CPUState* cpu) { return b43a_run(cpu, 30u); }
static int ov_b43a_camera_path_end(struct CPUState* cpu) { return b43a_run(cpu, 31u); }
static int ov_b43a_colour_blend(struct CPUState* cpu) { return b43a_run(cpu, 32u); }
static int ov_b43a_arc_step(struct CPUState* cpu) { return b43a_run(cpu, 33u); }
static int ov_b43a_arc_end(struct CPUState* cpu) { return b43a_run(cpu, 34u); }
static int ov_b43b_z_average(struct CPUState* cpu) { return b43b_run(cpu, 0u); }
static int ov_b43b_lights_load(struct CPUState* cpu) { return b43b_run(cpu, 1u); }
static int ov_b43b_lights_clear(struct CPUState* cpu) { return b43b_run(cpu, 2u); }
static int ov_b43b_panel_frame(struct CPUState* cpu) { return b43b_run(cpu, 3u); }
static int ov_b43b_character_mask(struct CPUState* cpu) { return b43b_run(cpu, 4u); }
static int ov_b43b_speed_factors(struct CPUState* cpu) { return b43b_run(cpu, 5u); }
static int ov_b43b_jitter(struct CPUState* cpu) { return b43b_run(cpu, 6u); }
static int ov_b43b_corners(struct CPUState* cpu) { return b43b_run(cpu, 7u); }
static int ov_b43b_font_chunk(struct CPUState* cpu) { return b43b_run(cpu, 8u); }
static int ov_b43b_particle_draw(struct CPUState* cpu) { return b43b_run(cpu, 9u); }
static int ov_b43b_voice_start(struct CPUState* cpu) { return b43b_run(cpu, 10u); }
static int ov_b43b_voice_reap(struct CPUState* cpu) { return b43b_run(cpu, 11u); }
static int ov_b43b_pitch_flush(struct CPUState* cpu) { return b43b_run(cpu, 12u); }
static int ov_b43b_format_time(struct CPUState* cpu) { return b43b_run(cpu, 13u); }
static int ov_b43b_tree_walk(struct CPUState* cpu) { return b43b_run(cpu, 14u); }
static int ov_b43b_pool_create(struct CPUState* cpu) { return b43b_run(cpu, 15u); }
static int ov_b43b_object_create(struct CPUState* cpu) { return b43b_run(cpu, 16u); }
static int ov_b43b_bonus_round(struct CPUState* cpu) { return b43b_run(cpu, 17u); }
static int ov_b43b_text_roll(struct CPUState* cpu) { return b43b_run(cpu, 18u); }
static int ov_b43b_lap_counter(struct CPUState* cpu) { return b43b_run(cpu, 19u); }
static int ov_b43b_race_time(struct CPUState* cpu) { return b43b_run(cpu, 20u); }
static int ov_b43b_panel_position(struct CPUState* cpu) { return b43b_run(cpu, 21u); }
static int ov_b43b_sheet_unload(struct CPUState* cpu) { return b43b_run(cpu, 22u); }
static int ov_b43b_text_shadow(struct CPUState* cpu) { return b43b_run(cpu, 23u); }
static int ov_b43b_draw_time(struct CPUState* cpu) { return b43b_run(cpu, 24u); }
static int ov_b43b_pause_line(struct CPUState* cpu) { return b43b_run(cpu, 25u); }
static int ov_b43b_pause_owner(struct CPUState* cpu) { return b43b_run(cpu, 26u); }
static int ov_b43b_result_row(struct CPUState* cpu) { return b43b_run(cpu, 27u); }
static int ov_b43b_banner_clip(struct CPUState* cpu) { return b43b_run(cpu, 28u); }
static int ov_b43b_hud_vs(struct CPUState* cpu) { return b43b_run(cpu, 29u); }
static int ov_b43b_hud_vs_teams(struct CPUState* cpu) { return b43b_run(cpu, 30u); }
static int ov_b44a_model_bank(struct CPUState* cpu) { return b44a_run(cpu, 0u); }
static int ov_b44a_circuit_unpack(struct CPUState* cpu) { return b44a_run(cpu, 1u); }
static int ov_b44a_circuit_unload(struct CPUState* cpu) { return b44a_run(cpu, 2u); }
static int ov_b44a_unpack_with(struct CPUState* cpu) { return b44a_run(cpu, 3u); }
static int ov_b44a_chunk_string(struct CPUState* cpu) { return b44a_run(cpu, 4u); }
static int ov_b44a_stall_retry(struct CPUState* cpu) { return b44a_run(cpu, 5u); }
static int ov_b44a_pause_boot(struct CPUState* cpu) { return b44a_run(cpu, 6u); }
static int ov_b44a_load_async(struct CPUState* cpu) { return b44a_run(cpu, 7u); }
static int ov_b44a_xa_play(struct CPUState* cpu) { return b44a_run(cpu, 8u); }
static int ov_b44a_xa_is_playing(struct CPUState* cpu) { return b44a_run(cpu, 9u); }
static int ov_b44a_xa_set_channel(struct CPUState* cpu) { return b44a_run(cpu, 10u); }
static int ov_b44a_mng_unload(struct CPUState* cpu) { return b44a_run(cpu, 11u); }
static int ov_b44a_sound_init(struct CPUState* cpu) { return b44a_run(cpu, 12u); }
static int ov_b44a_sound_frame(struct CPUState* cpu) { return b44a_run(cpu, 13u); }
static int ov_b44a_path_add(struct CPUState* cpu) { return b44a_run(cpu, 14u); }
static int ov_b44a_path_find(struct CPUState* cpu) { return b44a_run(cpu, 15u); }
static int ov_b44a_clock_reset(struct CPUState* cpu) { return b44a_run(cpu, 16u); }
static int ov_b44a_spu_free(struct CPUState* cpu) { return b44a_run(cpu, 17u); }
static int ov_b44a_card_start(struct CPUState* cpu) { return b44a_run(cpu, 18u); }
static int ov_b44a_sheet_load(struct CPUState* cpu) { return b44a_run(cpu, 19u); }
static int ov_b44a_circuit_music(struct CPUState* cpu) { return b44a_run(cpu, 20u); }
static int ov_b44b_screen_create(struct CPUState* cpu) { return b44b_run(cpu, 0u); }
static int ov_b44b_menu_finish(struct CPUState* cpu) { return b44b_run(cpu, 1u); }
static int ov_b44b_menu_destroy(struct CPUState* cpu) { return b44b_run(cpu, 2u); }
static int ov_b44b_pads_init(struct CPUState* cpu) { return b44b_run(cpu, 3u); }
static int ov_b44b_prim_buffer_init(struct CPUState* cpu) { return b44b_run(cpu, 4u); }
static int ov_b44b_racer_files_unload(struct CPUState* cpu) { return b44b_run(cpu, 5u); }
static int ov_b44b_vram_tile_upload(struct CPUState* cpu) { return b44b_run(cpu, 6u); }
static int ov_b44b_frame_area_prims(struct CPUState* cpu) { return b44b_run(cpu, 7u); }
static int ov_b44b_ot_area_set(struct CPUState* cpu) { return b44b_run(cpu, 8u); }
static int ov_b44b_set_draw_area(struct CPUState* cpu) { return b44b_run(cpu, 9u); }
static int ov_b44b_draw_area_set(struct CPUState* cpu) { return b44b_run(cpu, 10u); }
static int ov_b44b_display_mode_set(struct CPUState* cpu) { return b44b_run(cpu, 11u); }
static int ov_b44b_put_draw_env(struct CPUState* cpu) { return b44b_run(cpu, 12u); }
static int ov_b44b_obj_kind14_tick(struct CPUState* cpu) { return b44b_run(cpu, 13u); }
static int ov_b44b_obj_kind17_tick(struct CPUState* cpu) { return b44b_run(cpu, 14u); }
static int ov_b44b_obj_kind36_tick(struct CPUState* cpu) { return b44b_run(cpu, 15u); }
static int ov_b44b_palettes_restore(struct CPUState* cpu) { return b44b_run(cpu, 16u); }
static int ov_b44b_ghost_lap_done(struct CPUState* cpu) { return b44b_run(cpu, 17u); }
static int ov_b44b_transition_start(struct CPUState* cpu) { return b44b_run(cpu, 18u); }
static int ov_b44b_racer_progress(struct CPUState* cpu) { return b44b_run(cpu, 19u); }
static int ov_b44b_menu_row_highlight(struct CPUState* cpu) { return b44b_run(cpu, 20u); }
static int ov_b45a_maps_frontend(struct CPUState* cpu) { return b45a_run(cpu, 0u); }
static int ov_b45a_maps_select(struct CPUState* cpu) { return b45a_run(cpu, 1u); }
static int ov_b45a_maps_intro(struct CPUState* cpu) { return b45a_run(cpu, 2u); }
static int ov_b45a_port_player_count(struct CPUState* cpu) { return b45a_run(cpu, 3u); }
static int ov_b45a_buttons_any(struct CPUState* cpu) { return b45a_run(cpu, 4u); }
static int ov_b45a_menu_goto(struct CPUState* cpu) { return b45a_run(cpu, 5u); }
static int ov_b45a_set_cursor(struct CPUState* cpu) { return b45a_run(cpu, 6u); }
static int ov_b45a_sheet_copy(struct CPUState* cpu) { return b45a_run(cpu, 7u); }
static int ov_b45a_find_item(struct CPUState* cpu) { return b45a_run(cpu, 8u); }
static int ov_b45a_input_flags(struct CPUState* cpu) { return b45a_run(cpu, 9u); }
static int ov_b45a_item_enabled(struct CPUState* cpu) { return b45a_run(cpu, 10u); }
static int ov_b45a_character_free(struct CPUState* cpu) { return b45a_run(cpu, 11u); }
static int ov_b45a_refresh_texts(struct CPUState* cpu) { return b45a_run(cpu, 12u); }
static int ov_b45a_menu_draw(struct CPUState* cpu) { return b45a_run(cpu, 13u); }
static int ov_b45a_card_callback(struct CPUState* cpu) { return b45a_run(cpu, 14u); }
static int ov_b45a_card_close(struct CPUState* cpu) { return b45a_run(cpu, 15u); }
static int ov_b45a_card_device_path(struct CPUState* cpu) { return b45a_run(cpu, 16u); }
static int ov_b45a_card_exist(struct CPUState* cpu) { return b45a_run(cpu, 17u); }
static int ov_b45a_card_accept(struct CPUState* cpu) { return b45a_run(cpu, 18u); }
static int ov_b45a_card_format(struct CPUState* cpu) { return b45a_run(cpu, 19u); }
static int ov_b45a_card_read(struct CPUState* cpu) { return b45a_run(cpu, 20u); }
static int ov_b45a_card_write(struct CPUState* cpu) { return b45a_run(cpu, 21u); }
static int ov_b45a_card_create(struct CPUState* cpu) { return b45a_run(cpu, 22u); }
static int ov_b45a_one_player(struct CPUState* cpu) { return b45a_run(cpu, 23u); }
static int ov_b45a_failed_objective(struct CPUState* cpu) { return b45a_run(cpu, 24u); }
static int ov_b45a_session_records(struct CPUState* cpu) { return b45a_run(cpu, 25u); }
static int ov_b45a_pause_flag(struct CPUState* cpu) { return b45a_run(cpu, 26u); }
static int ov_b45a_line_ptr(struct CPUState* cpu) { return b45a_run(cpu, 27u); }
static int ov_b45a_graphics_enter(struct CPUState* cpu) { return b45a_run(cpu, 28u); }
static int ov_b45a_vibration_enter(struct CPUState* cpu) { return b45a_run(cpu, 29u); }
static int ov_b45a_toggle_row(struct CPUState* cpu) { return b45a_run(cpu, 30u); }
static int ov_b45a_toggle_row_b(struct CPUState* cpu) { return b45a_run(cpu, 31u); }
static int ov_b45a_sound_enter(struct CPUState* cpu) { return b45a_run(cpu, 32u); }
static int ov_b45a_vibration_leave(struct CPUState* cpu) { return b45a_run(cpu, 33u); }
static int ov_b45a_value_row(struct CPUState* cpu) { return b45a_run(cpu, 34u); }
static int ov_b45a_value_row_b(struct CPUState* cpu) { return b45a_run(cpu, 35u); }
static int ov_b45a_graphics_leave(struct CPUState* cpu) { return b45a_run(cpu, 36u); }
static int ov_b45a_sound_leave(struct CPUState* cpu) { return b45a_run(cpu, 37u); }
static int ov_b45a_pause_title(struct CPUState* cpu) { return b45a_run(cpu, 38u); }
static int ov_b45a_voice_state(struct CPUState* cpu) { return b45a_run(cpu, 39u); }
static int ov_b45a_spu_malloc_init(struct CPUState* cpu) { return b45a_run(cpu, 40u); }
static int ov_b45a_music_volume(struct CPUState* cpu) { return b45a_run(cpu, 41u); }
static int ov_b45a_voice_is_on(struct CPUState* cpu) { return b45a_run(cpu, 42u); }
static int ov_b45a_voice_mute(struct CPUState* cpu) { return b45a_run(cpu, 43u); }
static int ov_b45a_voice_volume(struct CPUState* cpu) { return b45a_run(cpu, 44u); }
static int ov_b45a_music2_ch1(struct CPUState* cpu) { return b45a_run(cpu, 45u); }
static int ov_b45a_music2_ch0(struct CPUState* cpu) { return b45a_run(cpu, 46u); }
static int ov_b45a_voice_refresh(struct CPUState* cpu) { return b45a_run(cpu, 47u); }
static int ov_b45a_character_name(struct CPUState* cpu) { return b45a_run(cpu, 48u); }
static int ov_b45a_file_record(struct CPUState* cpu) { return b45a_run(cpu, 49u); }
static int ov_b45a_circuit_remap(struct CPUState* cpu) { return b45a_run(cpu, 50u); }
static int ov_b45a_load_weights(struct CPUState* cpu) { return b45a_run(cpu, 51u); }
static int ov_b45a_character_set(struct CPUState* cpu) { return b45a_run(cpu, 52u); }
static int ov_b45a_display_name(struct CPUState* cpu) { return b45a_run(cpu, 53u); }
static int ov_b45a_queue_raw_file(struct CPUState* cpu) { return b45a_run(cpu, 54u); }
static int ov_b45a_vehicle_selector(struct CPUState* cpu) { return b45a_run(cpu, 55u); }
static int ov_b45a_event_force(struct CPUState* cpu) { return b45a_run(cpu, 56u); }
static int ov_b45b_ai_hint_move(struct CPUState* cpu) { return b45b_run(cpu, 0u); }
static int ov_b45b_anim_off(struct CPUState* cpu) { return b45b_run(cpu, 1u); }
static int ov_b45b_anim_current(struct CPUState* cpu) { return b45b_run(cpu, 2u); }
static int ov_b45b_anim_queue(struct CPUState* cpu) { return b45b_run(cpu, 3u); }
static int ov_b45b_attack_gate(struct CPUState* cpu) { return b45b_run(cpu, 4u); }
static int ov_b45b_preset_cycle(struct CPUState* cpu) { return b45b_run(cpu, 5u); }
static int ov_b45b_preset_copy(struct CPUState* cpu) { return b45b_run(cpu, 6u); }
static int ov_b45b_palette_cycle(struct CPUState* cpu) { return b45b_run(cpu, 7u); }
static int ov_b45b_swap_a(struct CPUState* cpu) { return b45b_run(cpu, 8u); }
static int ov_b45b_swap_b(struct CPUState* cpu) { return b45b_run(cpu, 9u); }
static int ov_b45b_world_draw(struct CPUState* cpu) { return b45b_run(cpu, 10u); }
static int ov_b45b_display_position(struct CPUState* cpu) { return b45b_run(cpu, 11u); }
static int ov_b45b_draw_sync(struct CPUState* cpu) { return b45b_run(cpu, 12u); }
static int ov_b45b_draw_otag(struct CPUState* cpu) { return b45b_run(cpu, 13u); }
static int ov_b45b_effects_draw(struct CPUState* cpu) { return b45b_run(cpu, 14u); }
static int ov_b45b_clear_otag(struct CPUState* cpu) { return b45b_run(cpu, 15u); }
static int ov_b45b_emitter_start(struct CPUState* cpu) { return b45b_run(cpu, 16u); }
static int ov_b45b_particle_start(struct CPUState* cpu) { return b45b_run(cpu, 17u); }
static int ov_b45b_effect36(struct CPUState* cpu) { return b45b_run(cpu, 18u); }
static int ov_b45b_matrix_yaw(struct CPUState* cpu) { return b45b_run(cpu, 19u); }
static int ov_b45b_matrix_axes(struct CPUState* cpu) { return b45b_run(cpu, 20u); }
static int ov_b45b_group_off(struct CPUState* cpu) { return b45b_run(cpu, 21u); }
static int ov_b45b_group_on(struct CPUState* cpu) { return b45b_run(cpu, 22u); }
static int ov_b45b_block_find(struct CPUState* cpu) { return b45b_run(cpu, 23u); }
static int ov_b45b_angle_step(struct CPUState* cpu) { return b45b_run(cpu, 24u); }
static int ov_b45b_banner_init(struct CPUState* cpu) { return b45b_run(cpu, 25u); }
static int ov_b45b_hud_challenge(struct CPUState* cpu) { return b45b_run(cpu, 26u); }
static int ov_b45b_attack_record(struct CPUState* cpu) { return b45b_run(cpu, 27u); }
static int ov_b45b_vec_zero(struct CPUState* cpu) { return b45b_run(cpu, 28u); }
static int ov_b45b_back_colour_load(struct CPUState* cpu) { return b45b_run(cpu, 29u); }
static int ov_b45b_back_colour_get(struct CPUState* cpu) { return b45b_run(cpu, 30u); }
static int ov_b45b_nodes_free(struct CPUState* cpu) { return b45b_run(cpu, 31u); }
static int ov_b45b_light_mask(struct CPUState* cpu) { return b45b_run(cpu, 32u); }
static int ov_b45b_key_blend(struct CPUState* cpu) { return b45b_run(cpu, 33u); }
static int ov_b45b_z_axis(struct CPUState* cpu) { return b45b_run(cpu, 34u); }
static int ov_b45b_slot_size(struct CPUState* cpu) { return b45b_run(cpu, 35u); }
static int ov_b45b_part_bind(struct CPUState* cpu) { return b45b_run(cpu, 36u); }
static int ov_b45b_scroll_on(struct CPUState* cpu) { return b45b_run(cpu, 37u); }
static int ov_b45b_yaw_get(struct CPUState* cpu) { return b45b_run(cpu, 38u); }
static int ov_b45b_type_a(struct CPUState* cpu) { return b45b_run(cpu, 39u); }
static int ov_b45b_type_b(struct CPUState* cpu) { return b45b_run(cpu, 40u); }
static int ov_b45b_objects_draw(struct CPUState* cpu) { return b45b_run(cpu, 41u); }
static int ov_b45b_objects_reset(struct CPUState* cpu) { return b45b_run(cpu, 42u); }
static int ov_b45b_effect16(struct CPUState* cpu) { return b45b_run(cpu, 43u); }
static int ov_b45b_effect4(struct CPUState* cpu) { return b45b_run(cpu, 44u); }
static int ov_b45b_effect12(struct CPUState* cpu) { return b45b_run(cpu, 45u); }
static int ov_b45b_point_plus(struct CPUState* cpu) { return b45b_run(cpu, 46u); }
static int ov_b45b_point_minus14(struct CPUState* cpu) { return b45b_run(cpu, 47u); }
static int ov_b45b_point_minus30(struct CPUState* cpu) { return b45b_run(cpu, 48u); }
static int ov_b45b_kind44_tick(struct CPUState* cpu) { return b45b_run(cpu, 49u); }
static int ov_b45b_objects_create(struct CPUState* cpu) { return b45b_run(cpu, 50u); }
static int ov_b45b_kind44_spawn(struct CPUState* cpu) { return b45b_run(cpu, 51u); }
static int ov_b45b_yaw_ahead(struct CPUState* cpu) { return b45b_run(cpu, 52u); }
static int ov_b45b_sphere_probe(struct CPUState* cpu) { return b45b_run(cpu, 53u); }
static int ov_b45b_marker_get(struct CPUState* cpu) { return b45b_run(cpu, 54u); }
static int ov_b45b_object_modules_load(struct CPUState* cpu) { return b45b_run(cpu, 55u); }
static int ov_b45b_race_frame(struct CPUState* cpu) { return b45b_run(cpu, 56u); }
static int ov_b45b_racers_destroy(struct CPUState* cpu) { return b45b_run(cpu, 57u); }
static int ov_b45b_attack_modules_load(struct CPUState* cpu) { return b45b_run(cpu, 58u); }
static int ov_b45b_banner_band(struct CPUState* cpu) { return b45b_run(cpu, 59u); }
static int ov_b45b_object_modules_free(struct CPUState* cpu) { return b45b_run(cpu, 60u); }
static int ov_b45b_heading_jump(struct CPUState* cpu) { return b45b_run(cpu, 61u); }
static int ov_b45b_position_offset(struct CPUState* cpu) { return b45b_run(cpu, 62u); }
static int ov_b45b_path_tag(struct CPUState* cpu) { return b45b_run(cpu, 63u); }
static int ov_b45b_start_jitter(struct CPUState* cpu) { return b45b_run(cpu, 64u); }
static int ov_b45b_tuning(struct CPUState* cpu) { return b45b_run(cpu, 65u); }
static int ov_b46a_pad_mode_if_ready(struct CPUState* cpu) { return b46a_run(cpu, 0u); }
static int ov_b46a_ending_unlocked(struct CPUState* cpu) { return b46a_run(cpu, 1u); }
static int ov_b46a_teams_valid(struct CPUState* cpu) { return b46a_run(cpu, 2u); }
static int ov_b46a_voice_fade_set(struct CPUState* cpu) { return b46a_run(cpu, 3u); }
static int ov_b46a_levels_set(struct CPUState* cpu) { return b46a_run(cpu, 4u); }
static int ov_b46a_circuit_load(struct CPUState* cpu) { return b46a_run(cpu, 5u); }
static int ov_b46a_pause_close(struct CPUState* cpu) { return b46a_run(cpu, 6u); }
static int ov_b46a_pause_item_action(struct CPUState* cpu) { return b46a_run(cpu, 7u); }
static int ov_b46a_pause_title_alt(struct CPUState* cpu) { return b46a_run(cpu, 8u); }
static int ov_b46a_slide_banner(struct CPUState* cpu) { return b46a_run(cpu, 9u); }
static int ov_b46a_menu_add_choice5(struct CPUState* cpu) { return b46a_run(cpu, 10u); }
static int ov_b46a_player_back(struct CPUState* cpu) { return b46a_run(cpu, 11u); }
static int ov_b46a_progress_set(struct CPUState* cpu) { return b46a_run(cpu, 12u); }
static int ov_b46a_progress_clear(struct CPUState* cpu) { return b46a_run(cpu, 13u); }
static int ov_b46a_levels_build(struct CPUState* cpu) { return b46a_run(cpu, 14u); }
static int ov_b46a_race_leave(struct CPUState* cpu) { return b46a_run(cpu, 15u); }
static int ov_b46a_hud_rank_row(struct CPUState* cpu) { return b46a_run(cpu, 16u); }
static int ov_b46a_player_panel(struct CPUState* cpu) { return b46a_run(cpu, 17u); }
static int ov_b46a_hud_time_trial(struct CPUState* cpu) { return b46a_run(cpu, 18u); }
static int ov_b46a_sound_play(struct CPUState* cpu) { return b46a_run(cpu, 19u); }
static int ov_b46a_player_join(struct CPUState* cpu) { return b46a_run(cpu, 20u); }
static int ov_b46b_create11(struct CPUState* cpu) { return b46b_run(cpu, 0u); }
static int ov_b46b_type3_draw(struct CPUState* cpu) { return b46b_run(cpu, 1u); }
static int ov_b46b_lines(struct CPUState* cpu) { return b46b_run(cpu, 2u); }
static int ov_b46b_zone_push(struct CPUState* cpu) { return b46b_run(cpu, 3u); }
static int ov_b46b_ai_offsets(struct CPUState* cpu) { return b46b_run(cpu, 4u); }
static int ov_b46b_palette14(struct CPUState* cpu) { return b46b_run(cpu, 5u); }
static int ov_b46b_effect42(struct CPUState* cpu) { return b46b_run(cpu, 6u); }
static int ov_b46b_snap_line(struct CPUState* cpu) { return b46b_run(cpu, 7u); }
static int ov_b46b_create7(struct CPUState* cpu) { return b46b_run(cpu, 8u); }
static int ov_b46b_instance_create(struct CPUState* cpu) { return b46b_run(cpu, 9u); }
static int ov_b46b_tween16(struct CPUState* cpu) { return b46b_run(cpu, 10u); }
static int ov_b46b_tween32(struct CPUState* cpu) { return b46b_run(cpu, 11u); }
static int ov_b46b_fall13(struct CPUState* cpu) { return b46b_run(cpu, 12u); }
static int ov_b46b_fall11(struct CPUState* cpu) { return b46b_run(cpu, 13u); }
static int ov_b46b_fall10(struct CPUState* cpu) { return b46b_run(cpu, 14u); }
static int ov_b46b_wedge(struct CPUState* cpu) { return b46b_run(cpu, 15u); }
static int ov_b46b_fan(struct CPUState* cpu) { return b46b_run(cpu, 16u); }
static int ov_b46b_pickups(struct CPUState* cpu) { return b46b_run(cpu, 17u); }
static int ov_b46b_reentry(struct CPUState* cpu) { return b46b_run(cpu, 18u); }
static int ov_b46b_models(struct CPUState* cpu) { return b46b_run(cpu, 19u); }
static int ov_b46b_campath(struct CPUState* cpu) { return b46b_run(cpu, 20u); }
static int ov_b46b_sparks(struct CPUState* cpu) { return b46b_run(cpu, 21u); }
/* ---- b47a ov begin ---- */
static int ov_b47a_mng(struct CPUState* cpu) { return b47a_run(cpu, 0u); }
static int ov_b47a_apply(struct CPUState* cpu) { return b47a_run(cpu, 1u); }
static int ov_b47a_state51_update(struct CPUState* cpu) { return b47a_run(cpu, 2u); }
static int ov_b47a_race_view(struct CPUState* cpu) { return b47a_run(cpu, 3u); }
static int ov_b47a_kind7(struct CPUState* cpu) { return b47a_run(cpu, 4u); }
static int ov_b47a_pause_screen(struct CPUState* cpu) { return b47a_run(cpu, 5u); }
static int ov_b47a_state52(struct CPUState* cpu) { return b47a_run(cpu, 6u); }
static int ov_b47a_state51(struct CPUState* cpu) { return b47a_run(cpu, 7u); }
static int ov_b47a_state50(struct CPUState* cpu) { return b47a_run(cpu, 8u); }
static int ov_b47a_port_label(struct CPUState* cpu) { return b47a_run(cpu, 9u); }
static int ov_b47a_pause_update(struct CPUState* cpu) { return b47a_run(cpu, 10u); }
static int ov_b47a_lap_done(struct CPUState* cpu) { return b47a_run(cpu, 11u); }
static int ov_b47a_vibration(struct CPUState* cpu) { return b47a_run(cpu, 12u); }
static int ov_b47a_assign(struct CPUState* cpu) { return b47a_run(cpu, 13u); }
static int ov_b47a_new_unlocks(struct CPUState* cpu) { return b47a_run(cpu, 14u); }
static int ov_b47a_knock_out(struct CPUState* cpu) { return b47a_run(cpu, 15u); }
static int ov_b47a_result_panel(struct CPUState* cpu) { return b47a_run(cpu, 16u); }
static int ov_b47a_relocate(struct CPUState* cpu) { return b47a_run(cpu, 17u); }
static int ov_b47a_backdrop_init(struct CPUState* cpu) { return b47a_run(cpu, 18u); }
/* ---- b47a ov end ---- */
/* B47B-ov begin */
static int ov_b47b_heap_realloc(struct CPUState* cpu) { return b47b_run(cpu, 0u); }
static int ov_b47b_particle_update(struct CPUState* cpu) { return b47b_run(cpu, 1u); }
static int ov_b47b_attack_start(struct CPUState* cpu) { return b47b_run(cpu, 2u); }
static int ov_b47b_color_tween(struct CPUState* cpu) { return b47b_run(cpu, 3u); }
static int ov_b47b_vec16_tween(struct CPUState* cpu) { return b47b_run(cpu, 4u); }
static int ov_b47b_nearby(struct CPUState* cpu) { return b47b_run(cpu, 5u); }
static int ov_b47b_ot_viewport(struct CPUState* cpu) { return b47b_run(cpu, 6u); }
static int ov_b47b_sound_play_at(struct CPUState* cpu) { return b47b_run(cpu, 7u); }
static int ov_b47b_fall1_update(struct CPUState* cpu) { return b47b_run(cpu, 8u); }
static int ov_b47b_power2_end(struct CPUState* cpu) { return b47b_run(cpu, 9u); }
static int ov_b47b_lock_cone(struct CPUState* cpu) { return b47b_run(cpu, 10u); }
static int ov_b47b_blast_start(struct CPUState* cpu) { return b47b_run(cpu, 11u); }
static int ov_b47b_wake_init(struct CPUState* cpu) { return b47b_run(cpu, 12u); }
static int ov_b47b_sphere_segment(struct CPUState* cpu) { return b47b_run(cpu, 13u); }
static int ov_b47b_tint_ops(struct CPUState* cpu) { return b47b_run(cpu, 14u); }
static int ov_b47b_instance_create(struct CPUState* cpu) { return b47b_run(cpu, 15u); }
static int ov_b47b_video_mode(struct CPUState* cpu) { return b47b_run(cpu, 16u); }
static int ov_b47b_aim_blend(struct CPUState* cpu) { return b47b_run(cpu, 17u); }
static int ov_b47b_blast_draw(struct CPUState* cpu) { return b47b_run(cpu, 18u); }
static int ov_b47b_shrink_draw(struct CPUState* cpu) { return b47b_run(cpu, 19u); }
static int ov_b48a_place_at_marker(struct CPUState* cpu) { return b48a_run(cpu, 0u); }
static int ov_b48a_state20_enter(struct CPUState* cpu) { return b48a_run(cpu, 1u); }
static int ov_b48a_ai_control(struct CPUState* cpu) { return b48a_run(cpu, 2u); }
static int ov_b48a_trigger_update(struct CPUState* cpu) { return b48a_run(cpu, 3u); }
static int ov_b48a_racers_create(struct CPUState* cpu) { return b48a_run(cpu, 4u); }
static int ov_b48a_state4to6_enter(struct CPUState* cpu) { return b48a_run(cpu, 5u); }
static int ov_b48a_pads_update(struct CPUState* cpu) { return b48a_run(cpu, 6u); }
static int ov_b48a_ghost_step(struct CPUState* cpu) { return b48a_run(cpu, 7u); }
static int ov_b48a_racer_create(struct CPUState* cpu) { return b48a_run(cpu, 8u); }
static int ov_b48a_window_elimination(struct CPUState* cpu) { return b48a_run(cpu, 9u); }
static int ov_b48a_hint_react(struct CPUState* cpu) { return b48a_run(cpu, 10u); }
static int ov_b48a_racer_update(struct CPUState* cpu) { return b48a_run(cpu, 11u); }
static int ov_b48d_camera_init(struct CPUState* cpu) { return b48d_run(cpu, 0u); }
static int ov_b48d_point_win_banner(struct CPUState* cpu) { return b48d_run(cpu, 1u); }
static int ov_b48d_race_setup(struct CPUState* cpu) { return b48d_run(cpu, 2u); }
static int ov_b48d_palette_tint(struct CPUState* cpu) { return b48d_run(cpu, 3u); }
static int ov_b48d_draw_text(struct CPUState* cpu) { return b48d_run(cpu, 4u); }
static int ov_b48d_model_orient(struct CPUState* cpu) { return b48d_run(cpu, 5u); }
static int ov_b48d_racer_turn(struct CPUState* cpu) { return b48d_run(cpu, 6u); }
static int ov_b48b_ring_draw(struct CPUState* cpu) { return b48b_run(cpu, 0u); }
static int ov_b48b_node_lights(struct CPUState* cpu) { return b48b_run(cpu, 1u); }
static int ov_b48b_node_transform(struct CPUState* cpu) { return b48b_run(cpu, 2u); }
static int ov_b48b_wake_append(struct CPUState* cpu) { return b48b_run(cpu, 3u); }
static int ov_b48b_effect36_update(struct CPUState* cpu) { return b48b_run(cpu, 4u); }
static int ov_b48b_kind7_test(struct CPUState* cpu) { return b48b_run(cpu, 5u); }
static int ov_b48b_range_test(struct CPUState* cpu) { return b48b_run(cpu, 6u); }
static int ov_b48c_wake_update(struct CPUState* cpu) { return b48c_run(cpu, 0u); }
static int ov_b48c_type13(struct CPUState* cpu) { return b48c_run(cpu, 1u); }
static int ov_b48c_type14(struct CPUState* cpu) { return b48c_run(cpu, 2u); }
static int ov_b48c_preset(struct CPUState* cpu) { return b48c_run(cpu, 3u); }
static int ov_b48c_powerup0(struct CPUState* cpu) { return b48c_run(cpu, 4u); }
static int ov_b48c_float_draw(struct CPUState* cpu) { return b48c_run(cpu, 5u); }
static int ov_b48c_indicator(struct CPUState* cpu) { return b48c_run(cpu, 6u); }
static int ov_b48c_effect36_start(struct CPUState* cpu) { return b48c_run(cpu, 7u); }
static int ov_b48c_blend(struct CPUState* cpu) { return b48c_run(cpu, 8u); }
static int ov_b49a_pairs(struct CPUState* cpu) { return b49a_run(cpu, 0u); }
static int ov_b49a_bsp_walk(struct CPUState* cpu) { return b49a_run(cpu, 1u); }
static int ov_b49a_model_tilt(struct CPUState* cpu) { return b49a_run(cpu, 2u); }
static int ov_b49a_collide(struct CPUState* cpu) { return b49a_run(cpu, 3u); }
static int ov_b49a_anim_update(struct CPUState* cpu) { return b49a_run(cpu, 4u); }
static int ov_b49b_vibration_frame(struct CPUState* cpu) { return b49b_run(cpu, 0u); }
static int ov_b49b_menu_backdrop_draw(struct CPUState* cpu) { return b49b_run(cpu, 1u); }
static int ov_b49b_racer_item_give(struct CPUState* cpu) { return b49b_run(cpu, 2u); }
static int ov_b50a_motion(struct CPUState* cpu) { return b50a_run(cpu, 0u); }
static int ov_b50a_speed_update(struct CPUState* cpu) { return b50a_run(cpu, 1u); }
static int ov_b50a_put_disp_env(struct CPUState* cpu) { return b50a_run(cpu, 2u); }
static int ov_b50b_emitter(struct CPUState* cpu) { return b50b_run(cpu, 0u); }
static int ov_b50b_powerup2(struct CPUState* cpu) { return b50b_run(cpu, 1u); }
static int ov_b50b_effect36_draw(struct CPUState* cpu) { return b50b_run(cpu, 2u); }
static int ov_b51a_vs_volumes(struct CPUState* cpu) { return b51a_run(cpu); }
static int ov_b51b_effect_update(struct CPUState* cpu) { return b51b_run(cpu, 0u); }
static int ov_b51b_spu_malloc(struct CPUState* cpu) { return b51b_run(cpu, 1u); }
static int ov_b51b_spu_gc(struct CPUState* cpu) { return b51b_run(cpu, 2u); }
static int ov_b52a_draw_row(struct CPUState* cpu) { return b52a_run(cpu, 0u); }
static int ov_b52a_sfx_move(struct CPUState* cpu) { return b52a_run(cpu, 1u); }
static int ov_b52a_sfx_value(struct CPUState* cpu) { return b52a_run(cpu, 2u); }
static int ov_b52a_sfx_select(struct CPUState* cpu) { return b52a_run(cpu, 3u); }
static int ov_b52a_sfx_back(struct CPUState* cpu) { return b52a_run(cpu, 4u); }
static int ov_b52a_title_banner(struct CPUState* cpu) { return b52a_run(cpu, 5u); }
static int ov_b52a_window(struct CPUState* cpu) { return b52a_run(cpu, 6u); }
static int ov_b52a_sparkle_spawn(struct CPUState* cpu) { return b52a_run(cpu, 7u); }
static int ov_b52a_fade_bar(struct CPUState* cpu) { return b52a_run(cpu, 8u); }
static int ov_b52a_main_menu(struct CPUState* cpu) { return b52a_run(cpu, 9u); }
static int ov_b52a_row(struct CPUState* cpu) { return b52a_run(cpu, 10u); }
static int ov_b52a_screen_frame(struct CPUState* cpu) { return b52a_run(cpu, 11u); }
static int ov_b52a_prompt_frame(struct CPUState* cpu) { return b52a_run(cpu, 12u); }
static int ov_b52a_toggle_row(struct CPUState* cpu) { return b52a_run(cpu, 13u); }
static int ov_b52a_player_panel(struct CPUState* cpu) { return b52a_run(cpu, 14u); }
static int ov_b52a_title(struct CPUState* cpu) { return b52a_run(cpu, 15u); }
static int ov_b52a_position_draw(struct CPUState* cpu) { return b52a_run(cpu, 16u); }
static int ov_b52a_position_update(struct CPUState* cpu) { return b52a_run(cpu, 17u); }
static int ov_b52a_vibration_draw(struct CPUState* cpu) { return b52a_run(cpu, 18u); }
static int ov_b52a_vibration_item(struct CPUState* cpu) { return b52a_run(cpu, 19u); }
static int ov_b52a_language_flag(struct CPUState* cpu) { return b52a_run(cpu, 20u); }
static int ov_b52a_prompt_row(struct CPUState* cpu) { return b52a_run(cpu, 21u); }
static int ov_b52b_ProfilesReset(struct CPUState* cpu) { return b52b_run(cpu, 0u); }
static int ov_b52b_OptionsToWidgets(struct CPUState* cpu) { return b52b_run(cpu, 1u); }
static int ov_b52b_OptionEffectsVolume(struct CPUState* cpu) { return b52b_run(cpu, 2u); }
static int ov_b52b_OptionMusicVolume(struct CPUState* cpu) { return b52b_run(cpu, 3u); }
static int ov_b52b_OptionStereo(struct CPUState* cpu) { return b52b_run(cpu, 4u); }
static int ov_b52b_OptionLanguage(struct CPUState* cpu) { return b52b_run(cpu, 5u); }
static int ov_b52b_OptionScreenPosition(struct CPUState* cpu) { return b52b_run(cpu, 6u); }
static int ov_b52b_OptionMinRacers(struct CPUState* cpu) { return b52b_run(cpu, 7u); }
static int ov_b52b_OptionLaps(struct CPUState* cpu) { return b52b_run(cpu, 8u); }
static int ov_b52b_SecretOptionsSyncEnter(struct CPUState* cpu) { return b52b_run(cpu, 9u); }
static int ov_b52b_MenuCbGoParent(struct CPUState* cpu) { return b52b_run(cpu, 10u); }
static int ov_b52b_FrontendLanguageConfirm(struct CPUState* cpu) { return b52b_run(cpu, 11u); }
static int ov_b52b_FrontendSlotSelect(struct CPUState* cpu) { return b52b_run(cpu, 12u); }
static int ov_b52b_FrontendFreeScreens(struct CPUState* cpu) { return b52b_run(cpu, 13u); }
static int ov_b52b_PositionScreenEnter(struct CPUState* cpu) { return b52b_run(cpu, 14u); }
static int ov_b52b_OptionOnOffRow(struct CPUState* cpu) { return b52b_run(cpu, 15u); }
static int ov_b52b_OptionAutoJump(struct CPUState* cpu) { return b52b_run(cpu, 16u); }
static int ov_b52b_OptionPowerUps(struct CPUState* cpu) { return b52b_run(cpu, 17u); }
static int ov_b52b_SecretOptionsSyncFrame(struct CPUState* cpu) { return b52b_run(cpu, 18u); }
static int ov_b52b_SecretOptionRow(struct CPUState* cpu) { return b52b_run(cpu, 19u); }
static int ov_b52b_MenuCbEmptyA(struct CPUState* cpu) { return b52b_run(cpu, 20u); }
static int ov_b52b_MenuCbEmptyB(struct CPUState* cpu) { return b52b_run(cpu, 21u); }
static int ov_b52b_ProfileListDrawStart(struct CPUState* cpu) { return b52b_run(cpu, 22u); }
static int ov_b52b_MenuCbEmptyC(struct CPUState* cpu) { return b52b_run(cpu, 23u); }
static int ov_b52b_OptionsCancelRestore(struct CPUState* cpu) { return b52b_run(cpu, 24u); }
static int ov_b52b_OptionsBackupSave(struct CPUState* cpu) { return b52b_run(cpu, 25u); }
static int ov_b52b_LanguageBackupSave(struct CPUState* cpu) { return b52b_run(cpu, 26u); }
static int ov_b52b_LanguageCancelRestore(struct CPUState* cpu) { return b52b_run(cpu, 27u); }
static int ov_b52b_SecretOptionsCancelRestore(struct CPUState* cpu) { return b52b_run(cpu, 28u); }
static int ov_b52b_GraphicsBackupSave(struct CPUState* cpu) { return b52b_run(cpu, 29u); }
static int ov_b52b_GraphicsCancelRestore(struct CPUState* cpu) { return b52b_run(cpu, 30u); }
static int ov_b53a_FrontendBuildScreens(struct CPUState* cpu) { return b53a_run(cpu, 0u); }
static int ov_b53a_TimeTrialRecordsBuild(struct CPUState* cpu) { return b53a_run(cpu, 1u); }
static int ov_b53a_ProgressScreenBuild(struct CPUState* cpu) { return b53a_run(cpu, 2u); }
static int ov_b53a_CharStatsScreenBuild(struct CPUState* cpu) { return b53a_run(cpu, 3u); }
static int ov_b53a_CharStatsDrawStart(struct CPUState* cpu) { return b53a_run(cpu, 4u); }
static int ov_b53a_ProgressScreenTitleDraw(struct CPUState* cpu) { return b53a_run(cpu, 5u); }
static int ov_b53a_ProgressBackRowDraw(struct CPUState* cpu) { return b53a_run(cpu, 6u); }
static int ov_b53a_TimeTrialRecordsEnter(struct CPUState* cpu) { return b53a_run(cpu, 7u); }
static int ov_b53a_LoadGameScreenEnter(struct CPUState* cpu) { return b53a_run(cpu, 8u); }
static int ov_b53a_LoadAllRowDraw(struct CPUState* cpu) { return b53a_run(cpu, 9u); }
static int ov_b53a_LoadGameBackRowDraw(struct CPUState* cpu) { return b53a_run(cpu, 10u); }
static int ov_b53a_CardFormatYes(struct CPUState* cpu) { return b53a_run(cpu, 11u); }
static int ov_b53a_CardOverwriteYes(struct CPUState* cpu) { return b53a_run(cpu, 12u); }
static int ov_b53a_CardSavePromptNo(struct CPUState* cpu) { return b53a_run(cpu, 13u); }
static int ov_b53a_CardMessageContinue(struct CPUState* cpu) { return b53a_run(cpu, 14u); }
static int ov_b53b_card_result(struct CPUState* cpu) { return b53b_run(cpu, 0u); }
static int ov_b53b_sjis(struct CPUState* cpu) { return b53b_run(cpu, 1u); }
static int ov_b53b_card_message(struct CPUState* cpu) { return b53b_run(cpu, 2u); }
static int ov_b53b_card_format(struct CPUState* cpu) { return b53b_run(cpu, 3u); }
static int ov_b53b_save_prompt(struct CPUState* cpu) { return b53b_run(cpu, 4u); }
static int ov_b53b_card_panel(struct CPUState* cpu) { return b53b_run(cpu, 5u); }
static int ov_b53b_boot_card(struct CPUState* cpu) { return b53b_run(cpu, 6u); }
static int ov_b53b_load_screen(struct CPUState* cpu) { return b53b_run(cpu, 7u); }
static int ov_b53b_load_row(struct CPUState* cpu) { return b53b_run(cpu, 8u); }
static int ov_b53b_stats_row(struct CPUState* cpu) { return b53b_run(cpu, 9u); }
static int ov_b53b_backdrop_bars(struct CPUState* cpu) { return b53b_run(cpu, 10u); }
static int ov_b53b_code_text(struct CPUState* cpu) { return b53b_run(cpu, 11u); }
static int ov_b53b_record_panel(struct CPUState* cpu) { return b53b_run(cpu, 12u); }
static int ov_b53b_records_draw(struct CPUState* cpu) { return b53b_run(cpu, 13u); }
static int ov_b53b_records_update(struct CPUState* cpu) { return b53b_run(cpu, 14u); }
static int ov_b53b_progress_board(struct CPUState* cpu) { return b53b_run(cpu, 15u); }
static int ov_b53b_progress_row(struct CPUState* cpu) { return b53b_run(cpu, 16u); }
static int ov_b53b_portrait(struct CPUState* cpu) { return b53b_run(cpu, 17u); }
static int ov_b54a_state0(struct CPUState* cpu) { return b54a_run(cpu, MMR_B54A_INTRO_STATE0); }
static int ov_b54a_state1(struct CPUState* cpu) { return b54a_run(cpu, MMR_B54A_INTRO_STATE1); }
static int ov_b54a_stop2(struct CPUState* cpu) { return b54a_run(cpu, MMR_B54A_INTRO_STOP2); }
static int ov_b54a_stop3(struct CPUState* cpu) { return b54a_run(cpu, MMR_B54A_INTRO_STOP3); }
static int ov_b54a_set_depth(struct CPUState* cpu) { return b54a_run(cpu, MMR_B54A_INTRO_SET_DEPTH); }
static int ov_b54a_set_current(struct CPUState* cpu) { return b54a_run(cpu, MMR_B54A_INTRO_SET_CURRENT); }
static int ov_b54a_vlc_all(struct CPUState* cpu) { return b54a_run(cpu, MMR_B54A_INTRO_VLC_ALL); }
static int ov_b54a_frame_range(struct CPUState* cpu) { return b54a_run(cpu, MMR_B54A_INTRO_FRAME_RANGE); }
static int ov_b54c_state0(struct CPUState* cpu) { return b54a_run(cpu, MMR_B54A_SCRIPT_STATE0); }
static int ov_b54c_state1(struct CPUState* cpu) { return b54a_run(cpu, MMR_B54A_SCRIPT_STATE1); }
static int ov_b54c_state1_exit(struct CPUState* cpu) { return b54a_run(cpu, MMR_B54A_SCRIPT_STATE1_EXIT); }
static int ov_b54c_ending_text(struct CPUState* cpu) { return b54a_run(cpu, MMR_B54A_SCRIPT_ENDING_TEXT); }
static int ov_b54c_stop(struct CPUState* cpu) { return b54a_run(cpu, MMR_B54A_SCRIPT_STOP); }
static int ov_b54c_set_depth(struct CPUState* cpu) { return b54a_run(cpu, MMR_B54A_SCRIPT_SET_DEPTH); }
static int ov_b54c_set_current(struct CPUState* cpu) { return b54a_run(cpu, MMR_B54A_SCRIPT_SET_CURRENT); }
static int ov_b54c_vlc_all(struct CPUState* cpu) { return b54a_run(cpu, MMR_B54A_SCRIPT_VLC_ALL); }
static int ov_b54c_frame_range(struct CPUState* cpu) { return b54a_run(cpu, MMR_B54A_SCRIPT_FRAME_RANGE); }
static int ov_b54b_word_wrap(struct CPUState* cpu) { return b54b_run(cpu, 0u); }
static int ov_b54b_page_count(struct CPUState* cpu) { return b54b_run(cpu, 1u); }
static int ov_b54b_button_icon(struct CPUState* cpu) { return b54b_run(cpu, 2u); }
static int ov_b54b_mng_index(struct CPUState* cpu) { return b54b_run(cpu, 3u); }
static int ov_b54b_cursor_sound(struct CPUState* cpu) { return b54b_run(cpu, 4u); }
static int ov_b54b_letter_page(struct CPUState* cpu) { return b54b_run(cpu, 5u); }
static int ov_b54b_entry_panel(struct CPUState* cpu) { return b54b_run(cpu, 6u); }
static int ov_b54b_portrait(struct CPUState* cpu) { return b54b_run(cpu, 7u); }
static int ov_b54b_draw(struct CPUState* cpu) { return b54b_run(cpu, 8u); }
static int ov_b54b_input(struct CPUState* cpu) { return b54b_run(cpu, 9u); }
static int ov_b54b_setup(struct CPUState* cpu) { return b54b_run(cpu, 10u); }
static int ov_b55a_sound_move(struct CPUState* cpu) { return b55a_run(cpu, 0u); }
static int ov_b55a_sound_value(struct CPUState* cpu) { return b55a_run(cpu, 1u); }
static int ov_b55a_sound_confirm(struct CPUState* cpu) { return b55a_run(cpu, 2u); }
static int ov_b55a_sound_back(struct CPUState* cpu) { return b55a_run(cpu, 3u); }
static int ov_b55a_bonus_round(struct CPUState* cpu) { return b55a_run(cpu, 4u); }
static int ov_b55a_rank_medal(struct CPUState* cpu) { return b55a_run(cpu, 5u); }
static int ov_b55a_team_medal(struct CPUState* cpu) { return b55a_run(cpu, 6u); }
static int ov_b55a_title_bar(struct CPUState* cpu) { return b55a_run(cpu, 7u); }
static int ov_b55a_portrait(struct CPUState* cpu) { return b55a_run(cpu, 8u); }
static int ov_b55a_wins_player(struct CPUState* cpu) { return b55a_run(cpu, 9u); }
static int ov_b55a_wins_team(struct CPUState* cpu) { return b55a_run(cpu, 10u); }
static int ov_b55a_player_row(struct CPUState* cpu) { return b55a_run(cpu, 11u); }
static int ov_b55a_team_row(struct CPUState* cpu) { return b55a_run(cpu, 12u); }
static int ov_b55a_item_draw(struct CPUState* cpu) { return b55a_run(cpu, 13u); }
static int ov_b55a_zoom(struct CPUState* cpu) { return b55a_run(cpu, 14u); }
static int ov_b55a_lives_panel(struct CPUState* cpu) { return b55a_run(cpu, 15u); }
static int ov_b55a_table_draw(struct CPUState* cpu) { return b55a_run(cpu, 16u); }
static int ov_b55a_menu_build(struct CPUState* cpu) { return b55a_run(cpu, 17u); }
static int ov_b55a_store_records(struct CPUState* cpu) { return b55a_run(cpu, 18u); }
static int ov_b55a_decide(struct CPUState* cpu) { return b55a_run(cpu, 19u); }
static int ov_b55b_picture_list_set(struct CPUState* cpu) { return b55b_run(cpu, 0u); }
static int ov_b55b_style_sound2(struct CPUState* cpu) { return b55b_run(cpu, 1u); }
static int ov_b55b_style_sound3(struct CPUState* cpu) { return b55b_run(cpu, 2u); }
static int ov_b55b_start(struct CPUState* cpu) { return b55b_run(cpu, 3u); }
static int ov_b55b_draw_entry(struct CPUState* cpu) { return b55b_run(cpu, 4u); }
static int ov_b55b_button_bar(struct CPUState* cpu) { return b55b_run(cpu, 5u); }
static int ov_b55b_wins_screen(struct CPUState* cpu) { return b55b_run(cpu, 6u); }
static int ov_b55b_quit_icons(struct CPUState* cpu) { return b55b_run(cpu, 7u); }
static int ov_b55b_button(struct CPUState* cpu) { return b55b_run(cpu, 8u); }
static int ov_b55b_title_banner(struct CPUState* cpu) { return b55b_run(cpu, 9u); }
static int ov_b55b_wins_pips(struct CPUState* cpu) { return b55b_run(cpu, 10u); }
static int ov_b55b_player_rows(struct CPUState* cpu) { return b55b_run(cpu, 11u); }
static int ov_b55b_panel_frame(struct CPUState* cpu) { return b55b_run(cpu, 12u); }
static int ov_b55b_wins_row(struct CPUState* cpu) { return b55b_run(cpu, 13u); }
static int ov_b55b_winner(struct CPUState* cpu) { return b55b_run(cpu, 14u); }
static int ov_b56a_state_draw0(struct CPUState* cpu) { return b56a_run(cpu, 0u); }
static int ov_b56a_state_draw1(struct CPUState* cpu) { return b56a_run(cpu, 1u); }
static int ov_b56a_state_draw2(struct CPUState* cpu) { return b56a_run(cpu, 2u); }
static int ov_b56a_state_draw3(struct CPUState* cpu) { return b56a_run(cpu, 3u); }
static int ov_b56a_state_draw4(struct CPUState* cpu) { return b56a_run(cpu, 4u); }
static int ov_b56a_state_draw5(struct CPUState* cpu) { return b56a_run(cpu, 5u); }
static int ov_b56a_state_draw6(struct CPUState* cpu) { return b56a_run(cpu, 6u); }
static int ov_b56a_state3(struct CPUState* cpu) { return b56a_run(cpu, 7u); }
static int ov_b56a_state4(struct CPUState* cpu) { return b56a_run(cpu, 8u); }
static int ov_b56a_state5(struct CPUState* cpu) { return b56a_run(cpu, 9u); }
static int ov_b56a_markers_chunk(struct CPUState* cpu) { return b56a_run(cpu, 10u); }
static int ov_b56a_camera_zones_chunk(struct CPUState* cpu) { return b56a_run(cpu, 11u); }
static int ov_b56a_scene_update(struct CPUState* cpu) { return b56a_run(cpu, 12u); }
static int ov_b56a_exit(struct CPUState* cpu) { return b56a_run(cpu, 13u); }
static int ov_b56a_ai_deadlines(struct CPUState* cpu) { return b56a_run(cpu, 14u); }
static int ov_b56a_ai_hurry(struct CPUState* cpu) { return b56a_run(cpu, 15u); }
static int ov_b56a_loading_bar(struct CPUState* cpu) { return b56a_run(cpu, 16u); }
static int ov_b56a_msg_line(struct CPUState* cpu) { return b56a_run(cpu, 17u); }
static int ov_b56a_msg_first_line(struct CPUState* cpu) { return b56a_run(cpu, 18u); }
static int ov_b56a_msg_frame(struct CPUState* cpu) { return b56a_run(cpu, 19u); }
static int ov_b56a_controller_prompt(struct CPUState* cpu) { return b56a_run(cpu, 20u); }
static int ov_b56a_title_bar(struct CPUState* cpu) { return b56a_run(cpu, 21u); }
static int ov_b56a_draw_scene(struct CPUState* cpu) { return b56a_run(cpu, 22u); }
static int ov_b56a_voice3(struct CPUState* cpu) { return b56a_run(cpu, 24u); }
static int ov_b56a_footstep(struct CPUState* cpu) { return b56a_run(cpu, 25u); }
static int ov_b56a_racer_place(struct CPUState* cpu) { return b56a_run(cpu, 26u); }
static int ov_b56a_stage_reset(struct CPUState* cpu) { return b56a_run(cpu, 27u); }
static int ov_b56a_load_weights(struct CPUState* cpu) { return b56a_run(cpu, 28u); }
static int ov_b56b_quad_g4(struct CPUState* cpu) { return b56b_run(cpu, 0u); }
static int ov_b56b_drift_init(struct CPUState* cpu) { return b56b_run(cpu, 1u); }
static int ov_b56b_drift_draw(struct CPUState* cpu) { return b56b_run(cpu, 2u); }
static int ov_b56b_cell_panel(struct CPUState* cpu) { return b56b_run(cpu, 3u); }
static int ov_b56b_cell_ring(struct CPUState* cpu) { return b56b_run(cpu, 4u); }
static int ov_b56b_layout(struct CPUState* cpu) { return b56b_run(cpu, 5u); }
static int ov_b56b_backdrop(struct CPUState* cpu) { return b56b_run(cpu, 6u); }
static int ov_b56b_world_pass(struct CPUState* cpu) { return b56b_run(cpu, 7u); }
static int ov_b56b_scene_draw(struct CPUState* cpu) { return b56b_run(cpu, 8u); }
static int ov_b57a_tilt(struct CPUState* cpu) { return b57a_run(cpu, 0u); }
static int ov_b57a_pose(struct CPUState* cpu) { return b57a_run(cpu, 1u); }
static int ov_b57a_input(struct CPUState* cpu) { return b57a_run(cpu, 2u); }
static int ov_b57a_hold(struct CPUState* cpu) { return b57a_run(cpu, 3u); }
static int ov_b57a_control(struct CPUState* cpu) { return b57a_run(cpu, 4u); }
static int ov_b57b_walk_in_end(struct CPUState* cpu) { return b57b_run(cpu, 0u); }
static int ov_b57b_walk_in(struct CPUState* cpu) { return b57b_run(cpu, 1u); }
static int ov_b57b_final(struct CPUState* cpu) { return b57b_run(cpu, 2u); }
static int ov_b58a_rect_step(struct CPUState* cpu) { return b58a_run(cpu, 0u); }
static int ov_b58a_sparks_draw(struct CPUState* cpu) { return b58a_run(cpu, 1u); }
static int ov_b58a_panel_wobble(struct CPUState* cpu) { return b58a_run(cpu, 2u); }
static int ov_b58a_panel_frame(struct CPUState* cpu) { return b58a_run(cpu, 3u); }
static int ov_b58a_draw_cell(struct CPUState* cpu) { return b58a_run(cpu, 4u); }
static int ov_b58a_mode_title(struct CPUState* cpu) { return b58a_run(cpu, 5u); }
static int ov_b58a_hint_confirm(struct CPUState* cpu) { return b58a_run(cpu, 6u); }
static int ov_b58a_hint_quit(struct CPUState* cpu) { return b58a_run(cpu, 7u); }
static int ov_b58a_draw_hint(struct CPUState* cpu) { return b58a_run(cpu, 8u); }
static int ov_b58a_hint_applies(struct CPUState* cpu) { return b58a_run(cpu, 9u); }
static int ov_b58a_hint_cycle(struct CPUState* cpu) { return b58a_run(cpu, 10u); }
static int ov_b58a_team_screen(struct CPUState* cpu) { return b58a_run(cpu, 11u); }
static int ov_b58a_build_available(struct CPUState* cpu) { return b58a_run(cpu, 12u); }
static int ov_b58a_draw_grid(struct CPUState* cpu) { return b58a_run(cpu, 13u); }
static int ov_b58a_draw_frame(struct CPUState* cpu) { return b58a_run(cpu, 14u); }
static int ov_b58b_set_panel_rects(struct CPUState* cpu) { return b58b_run(cpu, 0u); }
static int ov_b58b_team_confirm(struct CPUState* cpu) { return b58b_run(cpu, 1u); }
static int ov_b58b_count_humans(struct CPUState* cpu) { return b58b_run(cpu, 2u); }
static int ov_b58b_level_badge(struct CPUState* cpu) { return b58b_run(cpu, 3u); }
static int ov_b58b_char_banner(struct CPUState* cpu) { return b58b_run(cpu, 4u); }
static int ov_b58b_pad_icon(struct CPUState* cpu) { return b58b_run(cpu, 5u); }
static int ov_b58b_player_frame(struct CPUState* cpu) { return b58b_run(cpu, 6u); }
static int ov_b58b_port_label(struct CPUState* cpu) { return b58b_run(cpu, 7u); }
static int ov_b58b_prompt_box(struct CPUState* cpu) { return b58b_run(cpu, 8u); }
static int ov_b58b_prompt_panel(struct CPUState* cpu) { return b58b_run(cpu, 9u); }
static int ov_b58b_team_cursor(struct CPUState* cpu) { return b58b_run(cpu, 10u); }
static int ov_b58b_cursor(struct CPUState* cpu) { return b58b_run(cpu, 11u); }
static int ov_b58b_prompt_common(struct CPUState* cpu) { return b58b_run(cpu, 12u); }
static int ov_b59a_team_to_id(struct CPUState* cpu) { return b59a_run(cpu, 0u); }
static int ov_b59a_split_on_select(struct CPUState* cpu) { return b59a_run(cpu, 1u); }
static int ov_b59a_assign_ids(struct CPUState* cpu) { return b59a_run(cpu, 2u); }
static int ov_b59a_join_on_start(struct CPUState* cpu) { return b59a_run(cpu, 3u); }
static int ov_b59a_update_team(struct CPUState* cpu) { return b59a_run(cpu, 4u); }
static int ov_b59a_update_char(struct CPUState* cpu) { return b59a_run(cpu, 5u); }
static int ov_b59b_step_back(struct CPUState* cpu) { return b59b_run(cpu, 0u); }
static int ov_b59b_time_trial(struct CPUState* cpu) { return b59b_run(cpu, 1u); }
static int ov_b59b_quit_menu(struct CPUState* cpu) { return b59b_run(cpu, 2u); }
static int ov_b59b_another_player(struct CPUState* cpu) { return b59b_run(cpu, 3u); }
static int ov_b59b_split(struct CPUState* cpu) { return b59b_run(cpu, 4u); }
static int ov_b60a_row_tint(struct CPUState* cpu) { return b60a_run(cpu, 0u); }
static int ov_b60a_grid_cell(struct CPUState* cpu) { return b60a_run(cpu, 1u); }
static int ov_b60a_mice_easy_cell(struct CPUState* cpu) { return b60a_run(cpu, 2u); }
static int ov_b60a_tournament_draw(struct CPUState* cpu) { return b60a_run(cpu, 3u); }
static int ov_b60a_panels_draw(struct CPUState* cpu) { return b60a_run(cpu, 4u); }
static int ov_b60a_slide_rect_frame(struct CPUState* cpu) { return b60a_run(cpu, 5u); }
static int ov_b60a_spin_sprite(struct CPUState* cpu) { return b60a_run(cpu, 6u); }
static int ov_b60a_confirm_icons(struct CPUState* cpu) { return b60a_run(cpu, 7u); }
static int ov_b60a_quit_icons(struct CPUState* cpu) { return b60a_run(cpu, 8u); }
static int ov_b60a_hint_bar(struct CPUState* cpu) { return b60a_run(cpu, 9u); }
static int ov_b60a_hint_animate(struct CPUState* cpu) { return b60a_run(cpu, 10u); }
static int ov_b60a_bottom_bar(struct CPUState* cpu) { return b60a_run(cpu, 11u); }
static int ov_b60a_title_banner(struct CPUState* cpu) { return b60a_run(cpu, 12u); }
static int ov_b60a_info_frame(struct CPUState* cpu) { return b60a_run(cpu, 13u); }
static int ov_b60b_noop(struct CPUState* cpu) { return b60b_run(cpu, 0u); }
static int ov_b60b_style_sound0(struct CPUState* cpu) { return b60b_run(cpu, 1u); }
static int ov_b60b_style_sound1(struct CPUState* cpu) { return b60b_run(cpu, 2u); }
static int ov_b60b_style_sound2(struct CPUState* cpu) { return b60b_run(cpu, 3u); }
static int ov_b60b_style_sound3(struct CPUState* cpu) { return b60b_run(cpu, 4u); }
static int ov_b60b_open_tournament(struct CPUState* cpu) { return b60b_run(cpu, 5u); }
static int ov_b60b_outline_list_set(struct CPUState* cpu) { return b60b_run(cpu, 6u); }
static int ov_b60b_picture_list_set(struct CPUState* cpu) { return b60b_run(cpu, 7u); }
static int ov_b60b_circuit_picture_load(struct CPUState* cpu) { return b60b_run(cpu, 8u); }
static int ov_b60b_box_rect_set(struct CPUState* cpu) { return b60b_run(cpu, 9u); }
static int ov_b60b_panels_settled(struct CPUState* cpu) { return b60b_run(cpu, 10u); }
static int ov_b60b_select_panel_player(struct CPUState* cpu) { return b60b_run(cpu, 11u); }
static int ov_b60b_destroy_screens(struct CPUState* cpu) { return b60b_run(cpu, 12u); }
static int ov_b60b_cursor_to_circuit(struct CPUState* cpu) { return b60b_run(cpu, 13u); }
static int ov_b60b_init_panels(struct CPUState* cpu) { return b60b_run(cpu, 14u); }
static int ov_b60b_character_allowed(struct CPUState* cpu) { return b60b_run(cpu, 15u); }
static int ov_b60b_panel_slide(struct CPUState* cpu) { return b60b_run(cpu, 16u); }
static int ov_b60b_rect_tween(struct CPUState* cpu) { return b60b_run(cpu, 17u); }
static int ov_b61a_tournament_entry(struct CPUState* cpu) { return b61a_run(cpu, 0u); }
static int ov_b61a_tournament_list(struct CPUState* cpu) { return b61a_run(cpu, 1u); }
static int ov_b61a_screen_links(struct CPUState* cpu) { return b61a_run(cpu, 2u); }
static int ov_b61a_tournament_cell(struct CPUState* cpu) { return b61a_run(cpu, 3u); }
static int ov_b61a_cell_badge_zoom(struct CPUState* cpu) { return b61a_run(cpu, 4u); }
static int ov_b61a_panel_frame(struct CPUState* cpu) { return b61a_run(cpu, 5u); }
static int ov_b61a_completion_glow(struct CPUState* cpu) { return b61a_run(cpu, 6u); }
static int ov_b61a_circuit_info(struct CPUState* cpu) { return b61a_run(cpu, 7u); }
static int ov_b61a_draw_cell(struct CPUState* cpu) { return b61a_run(cpu, 8u); }
static int ov_b61b_unlock_picture_load(struct CPUState* cpu) { return b61b_run(cpu, 0u); }
static int ov_b61b_picture_decode(struct CPUState* cpu) { return b61b_run(cpu, 1u); }
static int ov_b61b_prize_header_draw(struct CPUState* cpu) { return b61b_run(cpu, 2u); }
static int ov_b61b_wins_digits_draw(struct CPUState* cpu) { return b61b_run(cpu, 3u); }
static int ov_b61b_panel_screen_draw(struct CPUState* cpu) { return b61b_run(cpu, 4u); }
static int ov_b61b_panel_boxes_draw(struct CPUState* cpu) { return b61b_run(cpu, 5u); }
static int ov_b61b_result_frame_draw(struct CPUState* cpu) { return b61b_run(cpu, 6u); }
static int ov_b61b_change_character(struct CPUState* cpu) { return b61b_run(cpu, 7u); }
static int ov_b61b_panel_item_draw(struct CPUState* cpu) { return b61b_run(cpu, 8u); }
static int ov_b61b_time_digits_draw(struct CPUState* cpu) { return b61b_run(cpu, 9u); }
static int ov_b62a_result_screen(struct CPUState* cpu) { return b62a_run(cpu, 0u); }
static int ov_b62a_challenge_result(struct CPUState* cpu) { return b62a_run(cpu, 1u); }
static int ov_b62a_level_up_banner(struct CPUState* cpu) { return b62a_run(cpu, 2u); }
static int ov_b62b_build_screens(struct CPUState* cpu) { return b62b_run(cpu, 0u); }
static int ov_b62b_unlock_announce_draw(struct CPUState* cpu) { return b62b_run(cpu, 1u); }
static int ov_b62b_circuit_outline_draw(struct CPUState* cpu) { return b62b_run(cpu, 2u); }
static int ov_b63a_panel_draw(struct CPUState* cpu) { return b63a_run(cpu, 0u); }
static int ov_b63a_commit(struct CPUState* cpu) { return b63a_run(cpu, 1u); }
static int ov_b63a_rank_teams(struct CPUState* cpu) { return b63a_run(cpu, 2u); }
static int ov_b63a_row_slots_fill(struct CPUState* cpu) { return b63a_run(cpu, 3u); }
static int ov_b63b_grid_side_circuit_draw(struct CPUState* cpu) { return b63b_run(cpu, 0u); }
static int ov_b63b_challenge_grid_build(struct CPUState* cpu) { return b63b_run(cpu, 1u); }
static int ov_b63c_style_sound0(struct CPUState* cpu) { return b63c_run(cpu, 0u); }
static int ov_b63c_style_sound1(struct CPUState* cpu) { return b63c_run(cpu, 1u); }
static int ov_b63c_picture_decode(struct CPUState* cpu) { return b63c_run(cpu, 2u); }
static int ov_b63c_progress_draw(struct CPUState* cpu) { return b63c_run(cpu, 3u); }
static int ov_b64a_nop_return(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_NOP_RETURN); }
static int ov_b64a_particle_type31_start(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_PARTICLE_TYPE31_START); }
static int ov_b64a_particle_type31_update(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_PARTICLE_TYPE31_UPDATE); }
static int ov_b64a_hit_area_noop(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_HIT_AREA_NOOP); }
static int ov_b64a_boot_stub_after_prim_init(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_BOOT_STUB_AFTER_PRIM_INIT); }
static int ov_b64a_boot_stub_after_vibration(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_BOOT_STUB_AFTER_VIBRATION); }
static int ov_b64a_return_zero_stub(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_RETURN_ZERO_STUB); }
static int ov_b64a_blast_victim_tint_draw(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_BLAST_VICTIM_TINT_DRAW); }
static int ov_b64a_state34_fx_draw(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_STATE34_FX_DRAW); }
static int ov_b64a_effect64_end(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_EFFECT64_END); }
static int ov_b64a_effect66_start(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_EFFECT66_START); }
static int ov_b64a_effect66_update(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_EFFECT66_UPDATE); }
static int ov_b64a_effect66_end(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_EFFECT66_END); }
static int ov_b64a_effect66_draw(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_EFFECT66_DRAW); }
static int ov_b64a_obj_kind22_tick(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_OBJ_KIND22_TICK); }
static int ov_b64a_obj_create_kind51(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_OBJ_CREATE_KIND51); }
static int ov_b64a_race_obj_type3_slot0(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_RACE_OBJ_TYPE3_SLOT0); }
static int ov_b64a_race_obj_type4_slot0(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_RACE_OBJ_TYPE4_SLOT0); }
static int ov_b64a_race_obj_type5_slot0(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_RACE_OBJ_TYPE5_SLOT0); }
static int ov_b64a_race_obj_type5_slot8(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_RACE_OBJ_TYPE5_SLOT8); }
static int ov_b64a_race_obj_type6_slot0(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_RACE_OBJ_TYPE6_SLOT0); }
static int ov_b64a_race_obj_type6_slot8(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_RACE_OBJ_TYPE6_SLOT8); }
static int ov_b64a_effect_draw_nop0(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_EFFECT_DRAW_NOP0); }
static int ov_b64a_effect_draw_nop1(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_EFFECT_DRAW_NOP1); }
static int ov_b64a_effect_draw_nop12(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_EFFECT_DRAW_NOP12); }
static int ov_b64a_effect_end_nop10(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_EFFECT_END_NOP10); }
static int ov_b64a_effect_end_nop14(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_EFFECT_END_NOP14); }
static int ov_b64a_race_scene_stub(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_RACE_SCENE_STUB); }
static int ov_b64a_obj_kind1_reset(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_OBJ_KIND1_RESET); }
static int ov_b64a_obj_kind36_reset(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_OBJ_KIND36_RESET); }
static int ov_b64a_obj_kind51_reset(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_OBJ_KIND51_RESET); }
static int ov_b64a_obj_kind51_destroy(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_OBJ_KIND51_DESTROY); }
static int ov_b64a_obj_kind61_reset(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_OBJ_KIND61_RESET); }
static int ov_b64a_obj_kind62_reset(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_OBJ_KIND62_RESET); }
static int ov_b64a_obj_kind65_reset(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_OBJ_KIND65_RESET); }
static int ov_b64a_obj_kind67_reset(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_OBJ_KIND67_RESET); }
static int ov_b64a_obj_kind32_speed_set(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_OBJ_KIND32_SPEED_SET); }
static int ov_b64a_obj_kind32_scroll_off(struct CPUState* cpu) { return b64a_run(cpu, MMR_B64A_OBJ_KIND32_SCROLL_OFF); }
static int ov_b65a_menu_sparkle_draw(struct CPUState* cpu) { return b65a_run(cpu, 0u); }
static int ov_b65a_cd_stream_stop(struct CPUState* cpu) { return b65a_run(cpu, 1u); }
static int ov_b65a_gte_screen_offset_shift(struct CPUState* cpu) { return b65a_run(cpu, 2u); }
static int ov_b65b_racer_reset(struct CPUState* cpu) { return b65b_run(cpu, 0u); }
static int ov_b65b_race_view_camera(struct CPUState* cpu) { return b65b_run(cpu, 1u); }
static int ov_b65b_racer_human_control(struct CPUState* cpu) { return b65b_run(cpu, 2u); }
static int ov_b66a_frame_period_set(struct CPUState* cpu) { return b66a_run(cpu, 0u); }
static int ov_b66a_cd_wait_idle(struct CPUState* cpu) { return b66a_run(cpu, 1u); }
static int ov_b66a_pad_main_mode_set(struct CPUState* cpu) { return b66a_run(cpu, 2u); }
static int ov_b66a_player_pad_main_mode_set(struct CPUState* cpu) { return b66a_run(cpu, 3u); }
static int ov_b66a_frontend_enter(struct CPUState* cpu) { return b66a_run(cpu, 4u); }
static int ov_b66a_frontend_state0_tick(struct CPUState* cpu) { return b66a_run(cpu, 5u); }
static int ov_b67a_card_sync_result(struct CPUState* cpu) { return b67a_run(cpu, 0u); }
static int ov_b67a_card_check(struct CPUState* cpu) { return b67a_run(cpu, 1u); }
static int ov_b67a_save_load(struct CPUState* cpu) { return b67a_run(cpu, 2u); }
static int ov_b67a_save_write_new(struct CPUState* cpu) { return b67a_run(cpu, 3u); }
static int ov_b67a_save_write(struct CPUState* cpu) { return b67a_run(cpu, 4u); }
static int ov_b67a_card_format_slot(struct CPUState* cpu) { return b67a_run(cpu, 5u); }
static int ov_b67a_card_slot_poll(struct CPUState* cpu) { return b67a_run(cpu, 6u); }
static int ov_b67a_card_boot_probe(struct CPUState* cpu) { return b67a_run(cpu, 7u); }
static int ov_b67b_prerace_load_character_set(struct CPUState* cpu) { return b67b_run(cpu, 0u); }
static int ov_b67b_prerace_init(struct CPUState* cpu) { return b67b_run(cpu, 1u); }
static int ov_b67b_prerace_state0(struct CPUState* cpu) { return b67b_run(cpu, 2u); }
static int ov_b67b_prerace_state1(struct CPUState* cpu) { return b67b_run(cpu, 3u); }
static int ov_b67b_prerace_state2(struct CPUState* cpu) { return b67b_run(cpu, 4u); }
static int ov_b67b_prerace_state6(struct CPUState* cpu) { return b67b_run(cpu, 5u); }
static int ov_b67b_prerace_update(struct CPUState* cpu) { return b67b_run(cpu, 6u); }
static int ov_b67b_prerace_draw(struct CPUState* cpu) { return b67b_run(cpu, 7u); }
static int ov_b68a_card_save_prompt_yes(struct CPUState* cpu) { return b68a_run(cpu, 0u); }
static int ov_b68a_card_load_one_start(struct CPUState* cpu) { return b68a_run(cpu, 1u); }
static int ov_b68a_card_load_all_start(struct CPUState* cpu) { return b68a_run(cpu, 2u); }
static int ov_b68a_load_game_screen_leave(struct CPUState* cpu) { return b68a_run(cpu, 3u); }
static int ov_b68a_overwrite_prompt_draw(struct CPUState* cpu) { return b68a_run(cpu, 4u); }
static int ov_b68a_card_save_worker(struct CPUState* cpu) { return b68a_run(cpu, 5u); }
static int ov_b68a_card_load_worker(struct CPUState* cpu) { return b68a_run(cpu, 6u); }
static int ov_b68b_frontend_open_memoirs(struct CPUState* cpu) { return b68b_run(cpu, 0u); }
static int ov_b68b_frontend_play_showreel(struct CPUState* cpu) { return b68b_run(cpu, 1u); }
static int ov_b68b_frontend_state0_draw(struct CPUState* cpu) { return b68b_run(cpu, 2u); }
static int ov_b68b_frontend_draw(struct CPUState* cpu) { return b68b_run(cpu, 3u); }
static int ov_b68b_frontend_overlay_tick(struct CPUState* cpu) { return b68b_run(cpu, 4u); }
static int ov_b68b_frontend_overlay_apply(struct CPUState* cpu) { return b68b_run(cpu, 5u); }
static int ov_b68b_frontend_start_mode(struct CPUState* cpu) { return b68b_run(cpu, 6u); }
static int ov_b68b_frontend_update(struct CPUState* cpu) { return b68b_run(cpu, 7u); }
static int ov_b69a_tracksel_exit(struct CPUState* cpu) { return b69a_run(cpu, 0u); }
static int ov_b69a_tracksel_confirm_circuit(struct CPUState* cpu) { return b69a_run(cpu, 1u); }
static int ov_b69a_tracksel_panel_confirm(struct CPUState* cpu) { return b69a_run(cpu, 2u); }
static int ov_b69a_tracksel_unlock_announce(struct CPUState* cpu) { return b69a_run(cpu, 3u); }
static int ov_b69a_tracksel_grid_input_cb(struct CPUState* cpu) { return b69a_run(cpu, 4u); }
static int ov_b69a_tracksel_init(struct CPUState* cpu) { return b69a_run(cpu, 5u); }
static int ov_b69a_tracksel_update(struct CPUState* cpu) { return b69a_run(cpu, 6u); }
static int ov_b69a_tracksel_draw(struct CPUState* cpu) { return b69a_run(cpu, 7u); }
static int ov_b69b_tournsel_exit(struct CPUState* cpu) { return b69b_run(cpu, 0u); }
static int ov_b69b_tournsel_continue(struct CPUState* cpu) { return b69b_run(cpu, 1u); }
static int ov_b69b_tournsel_init(struct CPUState* cpu) { return b69b_run(cpu, 2u); }
static int ov_b69b_tournsel_update(struct CPUState* cpu) { return b69b_run(cpu, 3u); }
static int ov_b70a_memoirs_exit(struct CPUState* cpu) { return b70a_run(cpu, 0u); }
static int ov_b70a_memoirs_select(struct CPUState* cpu) { return b70a_run(cpu, 1u); }
static int ov_b70a_memoirs_frame(struct CPUState* cpu) { return b70a_run(cpu, 2u); }
static int ov_b70a_memoirs_update(struct CPUState* cpu) { return b70a_run(cpu, 3u); }
static int ov_b70c_results_leave(struct CPUState* cpu) { return b70a_run(cpu, 4u); }
static int ov_b70c_results_draw(struct CPUState* cpu) { return b70a_run(cpu, 5u); }
static int ov_b70c_results_update(struct CPUState* cpu) { return b70a_run(cpu, 6u); }
static int ov_b70b_intro_state4_leave(struct CPUState* cpu) { return b70b_run(cpu, 0u); }
static int ov_b70b_intro_state4_draw(struct CPUState* cpu) { return b70b_run(cpu, 1u); }
static int ov_b70b_intro_draw(struct CPUState* cpu) { return b70b_run(cpu, 2u); }
static int ov_b70b_intro_update(struct CPUState* cpu) { return b70b_run(cpu, 3u); }
static int ov_b70b_intro_state2_logo(struct CPUState* cpu) { return b70b_run(cpu, 4u); }
static int ov_b70b_intro_state3_movie(struct CPUState* cpu) { return b70b_run(cpu, 5u); }
static int ov_b70b_str_play(struct CPUState* cpu) { return b70b_run(cpu, 6u); }
static int ov_b70b_str_open(struct CPUState* cpu) { return b70b_run(cpu, 7u); }
static int ov_b70b_script_state3_return(struct CPUState* cpu) { return b70b_run(cpu, 8u); }
static int ov_b70b_script_draw(struct CPUState* cpu) { return b70b_run(cpu, 9u); }
static int ov_b70b_script_update(struct CPUState* cpu) { return b70b_run(cpu, 10u); }
static int ov_b70b_script_state2_tick(struct CPUState* cpu) { return b70b_run(cpu, 11u); }
static int ov_b70b_script_str_open(struct CPUState* cpu) { return b70b_run(cpu, 12u); }
static int ov_b71a_state56_update(struct CPUState* cpu) { return b71a_run(cpu, 0u); }
static int ov_b71a_state56_enter(struct CPUState* cpu) { return b71a_run(cpu, 1u); }
static int ov_b71a_state1_enter(struct CPUState* cpu) { return b71a_run(cpu, 2u); }
static int ov_b71a_place_on_track(struct CPUState* cpu) { return b71a_run(cpu, 3u); }
static int ov_b71a_scene_build(struct CPUState* cpu) { return b71a_run(cpu, 4u); }
static int ov_b71a_pause_menu(struct CPUState* cpu) { return b71a_run(cpu, 5u); }
static int ov_b71a_race_update(struct CPUState* cpu) { return b71a_run(cpu, 6u); }
static int ov_b71a_race_draw(struct CPUState* cpu) { return b71a_run(cpu, 7u); }
static int ov_b71c_row_update(struct CPUState* cpu) { return b71a_run(cpu, 8u); }
static int ov_b71c_row_draw(struct CPUState* cpu) { return b71a_run(cpu, 9u); }
static int ov_b71b_overlay_request(struct CPUState* cpu) { return b71b_run(cpu, 0u); }
static int ov_b71b_script_request(struct CPUState* cpu) { return b71b_run(cpu, 1u); }
static int ov_b71b_boot_state_tick(struct CPUState* cpu) { return b71b_run(cpu, 2u); }
static int ov_b71b_overlay_advance(struct CPUState* cpu) { return b71b_run(cpu, 3u); }
static int ov_b71b_frame_flip(struct CPUState* cpu) { return b71b_run(cpu, 4u); }
static int ov_b71b_cd_directory_scan(struct CPUState* cpu) { return b71b_run(cpu, 5u); }
static int ov_b71b_cd_path_cache_build(struct CPUState* cpu) { return b71b_run(cpu, 6u); }
static int ov_b71b_cd_boot(struct CPUState* cpu) { return b71b_run(cpu, 7u); }
static int ov_b71b_engine_boot(struct CPUState* cpu) { return b71b_run(cpu, 8u); }
static int ov_b72a_results_menu_noop(struct CPUState* cpu) { return b72a_run(cpu, 0u); }
static int ov_b72a_prerace_draw_none(struct CPUState* cpu) { return b72a_run(cpu, 1u); }
static int ov_b72a_tracksel_mdec_decode_step(struct CPUState* cpu) { return b72a_run(cpu, 2u); }
static int ov_b72a_tournsel_mdec_decode_step(struct CPUState* cpu) { return b72a_run(cpu, 3u); }
static int ov_b72a_str_tick(struct CPUState* cpu) { return b72a_run(cpu, 4u); }
static int ov_b72a_script_str_tick(struct CPUState* cpu) { return b72a_run(cpu, 5u); }
static int ov_b72a_tracksel_game_over_draw(struct CPUState* cpu) { return b72a_run(cpu, 6u); }
static int ov_b72a_tracksel_round_info_draw(struct CPUState* cpu) { return b72a_run(cpu, 7u); }
static int ov_b72a_dct_in_callback(struct CPUState* cpu) { return b72a_run(cpu, 8u); }
static int ov_b72a_tracksel_portrait_grey(struct CPUState* cpu) { return b72a_run(cpu, 9u); }
static int ov_b72a_tracksel_pad_port_label_draw(struct CPUState* cpu) { return b72a_run(cpu, 10u); }
static int ov_b72a_prerace_voice1(struct CPUState* cpu) { return b56a_run(cpu, MMR_B56A_VOICE1); }
static int ov_b72b_cd_volume_set(struct CPUState* cpu) { return b72b_run(cpu, 0u); }
static int ov_b72b_xa_stop(struct CPUState* cpu) { return b72b_run(cpu, 1u); }
static int ov_b72b_mung_task_start(struct CPUState* cpu) { return b72b_run(cpu, 2u); }
static int ov_b72b_mung_stream_begin(struct CPUState* cpu) { return b72b_run(cpu, 3u); }
static int ov_b72b_mung_cd_complete(struct CPUState* cpu) { return b72b_run(cpu, 4u); }
static int ov_b72b_mung_block_sequencer(struct CPUState* cpu) { return b72b_run(cpu, 5u); }
static int ov_b72b_mung_sector_handler3(struct CPUState* cpu) { return b72b_run(cpu, 6u); }
static int ov_b72b_cd_command_start(struct CPUState* cpu) { return b72b_run(cpu, 7u); }
static int ov_b72b_xa_start(struct CPUState* cpu) { return b72b_run(cpu, 8u); }
static int ov_b72b_xa_sector_handler(struct CPUState* cpu) { return b72b_run(cpu, 9u); }
static int ov_b72b_cd_position_check(struct CPUState* cpu) { return b72b_run(cpu, 10u); }
static int ov_b72b_cd_file_sector_handler(struct CPUState* cpu) { return b72b_run(cpu, 11u); }
static int ov_b72b_cd_task4_start(struct CPUState* cpu) { return b72b_run(cpu, 12u); }
static int ov_b72b_str_out_dma_done(struct CPUState* cpu) { return b72b_run(cpu, 13u); }
static int ov_b72b_str_out_dma_done_flip(struct CPUState* cpu) { return b72b_run(cpu, 14u); }
static int ov_b72b_script_str_out_dma_done(struct CPUState* cpu) { return b72b_run(cpu, 15u); }
static int ov_b72b_script_str_out_dma_done_flip(struct CPUState* cpu) { return b72b_run(cpu, 16u); }
static int ov_b72b_tournsel_picture_strip_done(struct CPUState* cpu) { return b72b_run(cpu, 17u); }
static int ov_b72b_tracksel_picture_strip_done(struct CPUState* cpu) { return b72b_run(cpu, 18u); }
static int ov_b72b_card_event_callback(struct CPUState* cpu) { return b72b_run(cpu, 19u); }
static int ov_b72b_card_slot_set_status(struct CPUState* cpu) { return b72b_run(cpu, 20u); }
static int ov_b72b_load_game_scan_advance(struct CPUState* cpu) { return b72b_run(cpu, 21u); }
static int ov_b73a_b73a_dec_dctvlc_size(struct CPUState* cpu) { return b73a_run(cpu, 0u); }
static int ov_b73a_b73a_dec_dctvlc(struct CPUState* cpu) { return b73a_run(cpu, 1u); }
static int ov_b73a_b73a_dec_dct_reset(struct CPUState* cpu) { return b73a_run(cpu, 2u); }
static int ov_b73a_b73a_dec_dctin(struct CPUState* cpu) { return b73a_run(cpu, 3u); }
static int ov_b73a_b73a_dec_dctout(struct CPUState* cpu) { return b73a_run(cpu, 4u); }
static int ov_b73a_b73a_dec_dctout_callback(struct CPUState* cpu) { return b73a_run(cpu, 5u); }
static int ov_b73a_b73a_mdec_reset_mode(struct CPUState* cpu) { return b73a_run(cpu, 6u); }
static int ov_b73a_b73a_mdec_in_start(struct CPUState* cpu) { return b73a_run(cpu, 7u); }
static int ov_b73a_b73a_mdec_out_start(struct CPUState* cpu) { return b73a_run(cpu, 8u); }
static int ov_b73a_b73a_mdec_in_sync(struct CPUState* cpu) { return b73a_run(cpu, 9u); }
static int ov_b73a_b73a_mdec_out_sync(struct CPUState* cpu) { return b73a_run(cpu, 10u); }
static int ov_b73a_b73a_mdec_status(struct CPUState* cpu) { return b73a_run(cpu, 11u); }
static int ov_b73a_b73a_mdec_timeout(struct CPUState* cpu) { return b73a_run(cpu, 12u); }
static int ov_b73a_b73b_mdec_vlc_table_build(struct CPUState* cpu) { return b73a_run(cpu, 13u); }
static int ov_b73a_b73b_mdec_init(struct CPUState* cpu) { return b73a_run(cpu, 14u); }
static int ov_b73a_b73b_mdec_in_dma(struct CPUState* cpu) { return b73a_run(cpu, 15u); }
static int ov_b73a_b73b_mdec_out_dma(struct CPUState* cpu) { return b73a_run(cpu, 16u); }
static int ov_b73a_b73b_mdec_callback_set(struct CPUState* cpu) { return b73a_run(cpu, 17u); }
static int ov_b73a_b73b_mdec_reset(struct CPUState* cpu) { return b73a_run(cpu, 18u); }
static int ov_b73a_b73b_mdec_dma_start_in(struct CPUState* cpu) { return b73a_run(cpu, 19u); }
static int ov_b73a_b73b_mdec_dma_start_out(struct CPUState* cpu) { return b73a_run(cpu, 20u); }
static int ov_b73a_b73b_mdec_in_sync(struct CPUState* cpu) { return b73a_run(cpu, 21u); }
static int ov_b73a_b73b_mdec_out_sync(struct CPUState* cpu) { return b73a_run(cpu, 22u); }
static int ov_b73a_b73b_mdec_status_read(struct CPUState* cpu) { return b73a_run(cpu, 23u); }
static int ov_b73a_b73b_mdec_timeout_reset(struct CPUState* cpu) { return b73a_run(cpu, 24u); }
static int ov_b73a_b73b_mdec_vlc_decode(struct CPUState* cpu) { return b73a_run(cpu, 25u); }
static int ov_b73a_b73b_mdec_header_read(struct CPUState* cpu) { return b73a_run(cpu, 26u); }
static int ov_b73a_b73b_mdec_vlc_size_set(struct CPUState* cpu) { return b73a_run(cpu, 27u); }
static int ov_b73a_b73c_script_dec_dctvlc_size(struct CPUState* cpu) { return b73a_run(cpu, 28u); }
static int ov_b73a_b73c_script_dec_dctvlc(struct CPUState* cpu) { return b73a_run(cpu, 29u); }
static int ov_b73a_b73c_script_dec_dct_reset(struct CPUState* cpu) { return b73a_run(cpu, 30u); }
static int ov_b73a_b73c_script_dec_dctin(struct CPUState* cpu) { return b73a_run(cpu, 31u); }
static int ov_b73a_b73c_script_dec_dctout(struct CPUState* cpu) { return b73a_run(cpu, 32u); }
static int ov_b73a_b73c_script_dec_dctin_callback(struct CPUState* cpu) { return b73a_run(cpu, 33u); }
static int ov_b73a_b73c_script_dec_dctout_callback(struct CPUState* cpu) { return b73a_run(cpu, 34u); }
static int ov_b73a_b73c_script_mdec_reset_mode(struct CPUState* cpu) { return b73a_run(cpu, 35u); }
static int ov_b73a_b73c_script_mdec_in_start(struct CPUState* cpu) { return b73a_run(cpu, 36u); }
static int ov_b73a_b73c_script_mdec_out_start(struct CPUState* cpu) { return b73a_run(cpu, 37u); }
static int ov_b73a_b73c_script_mdec_in_sync(struct CPUState* cpu) { return b73a_run(cpu, 38u); }
static int ov_b73a_b73c_script_mdec_out_sync(struct CPUState* cpu) { return b73a_run(cpu, 39u); }
static int ov_b73a_b73c_script_mdec_status(struct CPUState* cpu) { return b73a_run(cpu, 40u); }
static int ov_b73a_b73c_script_mdec_timeout(struct CPUState* cpu) { return b73a_run(cpu, 41u); }
static int ov_b73a_b73d_mdec_vlc_table_build(struct CPUState* cpu) { return b73a_run(cpu, 42u); }
static int ov_b73a_b73d_mdec_init(struct CPUState* cpu) { return b73a_run(cpu, 43u); }
static int ov_b73a_b73d_mdec_in_dma(struct CPUState* cpu) { return b73a_run(cpu, 44u); }
static int ov_b73a_b73d_mdec_out_dma(struct CPUState* cpu) { return b73a_run(cpu, 45u); }
static int ov_b73a_b73d_mdec_callback_set(struct CPUState* cpu) { return b73a_run(cpu, 46u); }
static int ov_b73a_b73d_mdec_reset(struct CPUState* cpu) { return b73a_run(cpu, 47u); }
static int ov_b73a_b73d_mdec_dma_start_in(struct CPUState* cpu) { return b73a_run(cpu, 48u); }
static int ov_b73a_b73d_mdec_dma_start_out(struct CPUState* cpu) { return b73a_run(cpu, 49u); }
static int ov_b73a_b73d_mdec_in_sync(struct CPUState* cpu) { return b73a_run(cpu, 50u); }
static int ov_b73a_b73d_mdec_out_sync(struct CPUState* cpu) { return b73a_run(cpu, 51u); }
static int ov_b73a_b73d_mdec_status_read(struct CPUState* cpu) { return b73a_run(cpu, 52u); }
static int ov_b73a_b73d_mdec_timeout_reset(struct CPUState* cpu) { return b73a_run(cpu, 53u); }
static int ov_b73a_b73d_mdec_vlc_decode(struct CPUState* cpu) { return b73a_run(cpu, 54u); }
static int ov_b73a_b73d_mdec_header_read(struct CPUState* cpu) { return b73a_run(cpu, 55u); }
static int ov_b73a_b73d_mdec_vlc_size_set(struct CPUState* cpu) { return b73a_run(cpu, 56u); }
static int ov_b69c_charsel_leave(struct CPUState* cpu) { return b69b_run(cpu, 4u); }
static int ov_b69c_charsel_draw(struct CPUState* cpu) { return b69b_run(cpu, 5u); }
static int ov_b69c_charsel_update(struct CPUState* cpu) { return b69b_run(cpu, 6u); }
static int ov_b69c_charsel_init(struct CPUState* cpu) { return b69b_run(cpu, 7u); }
/* B47B-ov end */

static const uint32_t g_guard_b4_cell_speed_hint[4] = {0x8C8502E0u, 0x00000000u, 0x10A00008u, 0x00001821u};
static const uint32_t g_guard_b4_object_position_get[4] = {0x8CA20024u, 0x00000000u, 0x84420018u, 0x00000000u};
static const uint32_t g_guard_b4_trigger_fall_reason[4] = {0x2482FFCDu, 0x2C420002u, 0x10400003u, 0x00001821u};
static const uint32_t g_guard_b4_best_lap_compare[4] = {0x3C068007u, 0x24C682C8u, 0x90830000u, 0x90A20000u};
static const uint32_t g_guard_b4_angle_midpoint[4] = {0x00A03021u, 0x00803821u, 0x00052C00u, 0x00052C03u};
static const uint32_t g_guard_b4_racer_effect_unlink[4] = {0x8C8202ACu, 0x00000000u, 0x14450002u, 0x00000000u};
static const uint32_t g_guard_b4_dust_effect_update[4] = {0x8CA20060u, 0x00000000u, 0x14400002u, 0x00000000u};
static const uint32_t g_guard_b4_ghost_is_new_best[4] = {0x3C027FFFu, 0x8C850240u, 0x3442FFFFu, 0x14A20003u};
static const uint32_t g_guard_b4_ghost_disarm[4] = {0x3C05FFFEu, 0x34A5FFFFu, 0x3C02800Cu, 0x8C44F9B4u};
static const uint32_t g_guard_b4_target_marks_age[4] = {0x3C028006u, 0x24435A0Cu, 0x8C620004u, 0x00000000u};
static const uint32_t g_guard_b4_find_roach1[4] = {0x8C83001Cu, 0x24020003u, 0x1462001Bu, 0x24840020u};
static const uint32_t g_guard_b4_find_waldo[4] = {0x8C83001Cu, 0x24020003u, 0x1462001Bu, 0x24840020u};
static const uint32_t g_guard_b4_find_beatbox[4] = {0x8C83001Cu, 0x24020003u, 0x1462001Cu, 0x24840020u};
static const uint32_t g_guard_b4_find_toxin[4] = {0x8C83001Cu, 0x24020003u, 0x1462001Bu, 0x24840020u};
static const uint32_t g_guard_b4_find_roach2[4] = {0x8C83001Cu, 0x24020003u, 0x1462001Bu, 0x24840020u};
static const uint32_t g_guard_b4_find_vortex[4] = {0x8C83001Cu, 0x24020003u, 0x1462001Bu, 0x24840020u};
static const uint32_t g_guard_b5_set_braking[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C00E481u, 0x24050002u};
static const uint32_t g_guard_b5_fall_effect14_update[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00A08021u, 0x3C02800Cu};
static const uint32_t g_guard_b5_state54_exit[4] = {0x27BDFFE8u, 0x3C028007u, 0x244282C8u, 0x00052880u};
static const uint32_t g_guard_b5_state55_exit[4] = {0x27BDFFE8u, 0x3C028007u, 0x244282C8u, 0x00052880u};
static const uint32_t g_guard_b5_state13_53_exit[4] = {0x27BDFFE8u, 0x3C03FF7Fu, 0x3463FFFFu, 0x3C028007u};
static const uint32_t g_guard_b5_state37_enter[4] = {0x27BDFFE8u, 0x3C028007u, 0x244282C8u, 0x00052880u};
static const uint32_t g_guard_b5_state48_exit[4] = {0x27BDFFE8u, 0x3C04FFF7u, 0x3C028007u, 0x244282C8u};
static const uint32_t g_guard_b5_state34_fx_update[4] = {0x27BDFFD8u, 0xAFB20018u, 0x00809021u, 0xAFB3001Cu};
static const uint32_t g_guard_b5_state45_exit[4] = {0x27BDFFE8u, 0x3C04FEFFu, 0x3484FFFFu, 0x3C028007u};
static const uint32_t g_guard_b5_state33_exit[4] = {0x27BDFFE8u, 0x3C0AFEFFu, 0x354AFFFFu, 0x3C09FFEFu};
static const uint32_t g_guard_b5_pause_owner_claim[4] = {0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0xAFB10014u};
static const uint32_t g_guard_b5_in_attack_or_respawn[4] = {0x27BDFFE0u, 0xAFB10014u, 0x00808821u, 0xAFB00010u};
static const uint32_t g_guard_b5_is_racing[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0x3C04800Cu};
static const uint32_t g_guard_b5_attack_buttons_read[4] = {0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0xAFB10014u};
static const uint32_t g_guard_b5_material_update[4] = {0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0xAFBF0018u};
static const uint32_t g_guard_b5_trigger_code[4] = {0x27BDFFE0u, 0xAFB10014u, 0x00808821u, 0xAFBF0018u};
static const uint32_t g_guard_b5_still_racing[4] = {0x27BDFFD0u, 0xAFB50024u, 0x0080A821u, 0xAFB3001Cu};
static const uint32_t g_guard_b6_motion_clear[4] = {0xAC8001D4u, 0xAC8001D8u, 0xAC8001DCu, 0xAC8001E0u};
static const uint32_t g_guard_b6_splash_release[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0xAFBF0014u};
static const uint32_t g_guard_b6_state11_exit[4] = {0x3C0AFFEFu, 0x354AFFFFu, 0x3C09FFDFu, 0x3529FFFFu};
static const uint32_t g_guard_b6_state22_exit[4] = {0x27BDFFF0u, 0x3C06FF7Fu, 0x34C6FFFFu, 0x3C037FFFu};
static const uint32_t g_guard_b6_state24_exit[4] = {0x3C07FFF7u, 0x34E7FFFFu, 0x3C06FFDFu, 0x34C6FFFFu};
static const uint32_t g_guard_b6_state40_exit[4] = {0x3C07FFF7u, 0x34E7FFFFu, 0x3C06FFDFu, 0x34C6FFFFu};
static const uint32_t g_guard_b6_state42_exit[4] = {0x3C07FFF7u, 0x34E7FFFFu, 0x3C06FFDFu, 0x34C6FFFFu};
static const uint32_t g_guard_b6_fall8_end[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0x12000012u};
static const uint32_t g_guard_b6_fall8_update[4] = {0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0xAFB10014u};
static const uint32_t g_guard_b6_shadow_tint[4] = {0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0xAFBF001Cu};
static const uint32_t g_guard_b6_avg_progress[4] = {0x27BDFFD0u, 0xAFB20018u, 0x00009021u, 0xAFB40020u};
static const uint32_t g_guard_b6_rank_compare[4] = {0x27BDFFE0u, 0x3C03800Cu, 0xAFBF001Cu, 0xAFB20018u};
static const uint32_t g_guard_b6_rank_compare_c12[4] = {0x27BDFFE0u, 0x3C03800Cu, 0xAFBF001Cu, 0xAFB20018u};
static const uint32_t g_guard_b7_racer_control_state[4] = {0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0xAFB10014u};
static const uint32_t g_guard_b7_racer_control_state_low[4] = {0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0xAFB10014u};
static const uint32_t g_guard_b7_pause_flag_get[4] = {0x3C02800Cu, 0x9042DED6u, 0x03E00008u, 0x00000000u};
static const uint32_t g_guard_b8_racer_rumble[4] = {0x27BDFFE8u, 0x00803821u, 0x10E00025u, 0xAFBF0010u};
static const uint32_t g_guard_b8_motion_blur_set[4] = {0x308400FFu, 0x10800007u, 0x3C03800Cu, 0x8C62DD58u};
static const uint32_t g_guard_b9_racer_empty_hook_a[4] = {0x03E00008u, 0x00000000u, 0x27BDFFE8u, 0xAFB00010u};
static const uint32_t g_guard_b9_racer_empty_hook_b[4] = {0x03E00008u, 0x00000000u, 0x27BDFFE0u, 0xAFB10014u};
static const uint32_t g_guard_b9_motion_blur_draw[4] = {0x27BDFFF8u, 0x3C0A800Cu, 0x8D43DD58u, 0x24020001u};
static const uint32_t g_guard_b9_ghost_arm[4] = {0x10A00019u, 0x00804021u, 0x3C02800Cu, 0x8C44F9B4u};
static const uint32_t g_guard_b10_racer_heading_vector[4] = {0x27BDFFA8u, 0xAFB20048u, 0x00809021u, 0xAFB3004Cu};
static const uint32_t g_guard_b10_racer_object_pushes[4] = {0x27BDFFC0u, 0x3C028006u, 0xAFB10034u, 0x8C514F5Cu};
static const uint32_t g_guard_b10_racer_surface_grip[4] = {0x27BDFFD8u, 0xAFB10014u, 0x00808821u, 0x24040001u};
static const uint32_t g_guard_b10_ai_steer_to_target[4] = {0x27BDFFD8u, 0xAFB00010u, 0x00808021u, 0xAFB10014u};
static const uint32_t g_guard_b11_racer_side_points[4] = {0x27BDFFB8u, 0xAFB00040u, 0x00808021u, 0x2402FF38u};
static const uint32_t g_guard_b11_attack_area_has_targets[4] = {0x27BDFFB8u, 0xAFB00020u, 0x00808021u, 0xAFBE0040u};
static const uint32_t g_guard_b11_attack_variant_has_targets[4] = {0x27BDFFE0u, 0x00804821u, 0x24A5FFFFu, 0xAFB00018u};
static const uint32_t g_guard_b12_hud_fade_set[4] = {0x27BDFFD8u, 0x24030001u, 0x1083000Fu, 0xAFBF0020u};
static const uint32_t g_guard_b12_racer_targetable_update[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0xAFBF0014u};
static const uint32_t g_guard_b13_screen_cover_set[4] = {0x3C02800Cu, 0x24030001u, 0x14800004u, 0xA043DD80u};
static const uint32_t g_guard_b13_osd_sprite_entry[4] = {0x3C02800Cu, 0x8C46DE60u, 0x00000000u, 0x10C00009u};
static const uint32_t g_guard_b13_sprite_rect_copy[4] = {0x94A20002u, 0x00000000u, 0xA4820014u, 0x94A20000u};
static const uint32_t g_guard_b14_racer_charge_level_cap[4] = {0x00803021u, 0x8CC202A0u, 0x2403F8FFu, 0x00431824u};
static const uint32_t g_guard_b14_ghost_init[4] = {0x3C028008u, 0x90439278u, 0x00000000u, 0x00031902u};
static const uint32_t g_guard_b15_elimination_counter_reset[4] = {0x3C02800Cu, 0x03E00008u, 0xA040DF34u, 0x27BDFFE8u};
static const uint32_t g_guard_b15_hud_sprite_shadow[4] = {0x27BDFFD8u, 0xAFB20020u, 0x00809021u, 0xAFB1001Cu};
static const uint32_t g_guard_b15_hud_racer_panel[4] = {0x27BDFFA8u, 0xAFB3003Cu, 0x00809821u, 0xAFB60048u};
static const uint32_t g_guard_b15_hud_score_icons[4] = {0x27BDFFC0u, 0xAFB20020u, 0x00809021u, 0x8FA40054u};
static const uint32_t g_guard_b16_race_camera_shake[4] = {0x27BDFFE8u, 0x00041880u, 0x3C02800Cu, 0x2442F0DCu};
static const uint32_t g_guard_b16_hud_score_panel[4] = {0x27BDFFC8u, 0x00A04821u, 0x3C02800Cu, 0x3C058008u};
static const uint32_t g_guard_b16_hud_score_row[4] = {0x00804021u, 0x3C02800Cu, 0x3C038008u, 0x84441162u};
static const uint32_t g_guard_b16_hud_panel_background[4] = {0x27BDFFD8u, 0xAFB00020u, 0x00C08021u, 0x3C028006u};
static const uint32_t g_guard_b17_hud_panel_colour[4] = {0x3C028006u, 0x24455A0Cu, 0x8CA20004u, 0x24030001u};
static const uint32_t g_guard_b17_hud_panel_rect[4] = {0x3C028006u, 0x24455A0Cu, 0x8CA20004u, 0x24030001u};
static const uint32_t g_guard_b17_point_win_banner_start[4] = {0x27BDFFE0u, 0x00801821u, 0x3C028007u, 0x244282C8u};
static const uint32_t g_guard_b17_effect_object_release[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0xAFBF0014u};
static const uint32_t g_guard_b18b_state10_exit[4] = {0x3C08FFEFu, 0x3508FFFFu, 0x3C07FFDFu, 0x34E7FFFFu};
static const uint32_t g_guard_b18b_state12_exit[4] = {0x27BDFFE8u, 0x3C06FF7Fu, 0x34C6FFFFu, 0x3C03FEFFu};
static const uint32_t g_guard_b18b_state14_exit[4] = {0x27BDFFE8u, 0x3C08FFEFu, 0x3508FFFFu, 0x3C06FFBFu};
static const uint32_t g_guard_b18b_state50_exit[4] = {0x27BDFFE8u, 0x3C06FEFFu, 0x34C6FFFFu, 0x3C04FFF7u};
static const uint32_t g_guard_b18b_state51_exit[4] = {0x27BDFFE8u, 0x3C06FEFFu, 0x34C6FFFFu, 0x3C04FFF7u};
static const uint32_t g_guard_b18b_state52_exit[4] = {0x27BDFFE8u, 0x3C06FEFFu, 0x34C6FFFFu, 0x3C04FFF7u};
static const uint32_t g_guard_b18c_race_framing_bounds[4] = {0x27BDFFB8u, 0xAFB40030u, 0x0080A021u, 0xAFB10024u};
static const uint32_t g_guard_b18c_race_framing_screen_bounds[4] = {0x27BDFFC8u, 0xAFB50024u, 0x0080A821u, 0xAFB3001Cu};
static const uint32_t g_guard_poly_trigger[4] = {0x9482001Eu, 0x03E00008u, 0x3042003Fu, 0x9482001Eu};
static const uint32_t g_guard_poly_material[4] = {0x9482001Eu, 0x00000000u, 0x00021182u, 0x03E00008u};

/* words: guard words compared, 0 = 4 (almost every row leaves it out) */
typedef struct { uint32_t addr; const char* label; PSXModFunctionOverrideFn fn; const uint32_t* guard; int32_t credit; int words; } MmrOverride;
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"

static const uint32_t g_guard_b19b_dust_effect_draw[4] = {0x27BDFFD8u, 0xAFB1001Cu, 0xAFBF0020u, 0xAFB00018u};
static const uint32_t g_guard_b20b_racer_ai_speed_zone[4] = {0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0xAFBF001Cu};
static const uint32_t g_guard_b20c_powerup0_effect_start[4] = {0x27BDFFD0u, 0xAFB00020u, 0x00808021u, 0xAFB10024u};
static const uint32_t g_guard_b20c_powerup0_effect_end[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00A08021u, 0xAFBF0014u};
static const uint32_t g_guard_b20c_shrink_effect_start[4] = {0x00803021u, 0x10C00017u, 0x00A03821u, 0x3C03800Cu};
static const uint32_t g_guard_b20c_flatten_effect_update[4] = {0x27BDFFC0u, 0xAFB00030u, 0x00808021u, 0xAFB10034u};
static const uint32_t g_guard_b20c_blast_victim_tint_start[4] = {0x27BDFFC0u, 0xAFB10034u, 0x00A08821u, 0xAFB00030u};
static const uint32_t g_guard_b20c_effect_grow300[4] = {0x27BDFFD8u, 0xAFB00020u, 0x00808021u, 0x260400D8u};
static const uint32_t g_guard_b21a_obj_kind4_tick[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0x26040028u};
static const uint32_t g_guard_b21a_obj_kind54_tick[4] = {0x27BDFFD8u, 0xAFB00020u, 0xAFBF0024u, 0x8083005Cu};
static const uint32_t g_guard_b21a_obj_kind62_tick[4] = {0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0xAFBF001Cu};
static const uint32_t g_guard_b21a_obj_kind65_tick[4] = {0x27BDFFE8u, 0xAFB00010u, 0xAFBF0014u, 0x0C00D067u};
static const uint32_t g_guard_b21a_obj_kind61_draw[4] = {0x27BDFFC8u, 0xAFB00020u, 0xAFBF0030u, 0xAFB3002Cu};
static const uint32_t g_guard_b21a_obj_kind66_draw[4] = {0x27BDFFE0u, 0xAFB00018u, 0x00808021u, 0xAFBF001Cu};
static const uint32_t g_guard_b21b_attack_indicator_a_start[4] = {0x27BDFFD0u, 0xAFB00028u, 0x00A08021u, 0x260400B8u};
static const uint32_t g_guard_b21b_attack_indicator_a_update[4] = {0x27BDFFD0u, 0xAFB00028u, 0x00A08021u, 0xAFBF002Cu};
static const uint32_t g_guard_b21b_attack_indicator_b_start[4] = {0x27BDFFD0u, 0xAFB00028u, 0x00A08021u, 0x260400B8u};
static const uint32_t g_guard_b21b_attack_indicator_b_update[4] = {0x27BDFFD0u, 0xAFB00028u, 0x00A08021u, 0xAFBF002Cu};
static const uint32_t g_guard_b21b_stun_area_start[4] = {0x27BDFFC0u, 0xAFB10034u, 0x00A08821u, 0x262400D8u};
static const uint32_t g_guard_b21b_splash_effect_start[4] = {0x27BDFFC8u, 0xAFB00030u, 0x00A08021u, 0xAFBF0034u};
static const uint32_t g_guard_b21c_fall_effect10_update[4] = {0x27BDFFD0u, 0xAFB10024u, 0x00808821u, 0xAFB00020u};
static const uint32_t g_guard_b21c_fall_effect10_draw[4] = {0x27BDFFB8u, 0xAFB00038u, 0x00A08021u, 0xAFBF0044u};
static const uint32_t g_guard_b21c_fall_effect13_update[4] = {0x27BDFFD0u, 0xAFB10024u, 0x00808821u, 0xAFB00020u};
static const uint32_t g_guard_b21c_fall_burn_effect_start[4] = {0x27BDFFC0u, 0xAFB00030u, 0x00808021u, 0xAFB20038u};
static const uint32_t g_guard_b21c_reentry_aura_effect_start[4] = {0x27BDFFC8u, 0xAFB00028u, 0x00A08021u, 0x26040048u};
static const uint32_t g_guard_b21c_reentry_aura_effect_update[4] = {0x27BDFFC8u, 0xAFB1002Cu, 0x00808821u, 0xAFB00028u};
static const uint32_t g_guard_b22a_state15_exit[4] = {0x3C07FFEFu, 0x34E7FFFFu, 0x3C03FFBFu, 0x3463FFFFu};
static const uint32_t g_guard_b22a_state16_exit[4] = {0x27BDFFE8u, 0x3C07FEFFu, 0x34E7FFFFu, 0x3C06FF7Fu};
static const uint32_t g_guard_b22a_state17_exit[4] = {0x27BDFFE0u, 0x3C04FEFFu, 0x3484FFFFu, 0xAFB10014u};
static const uint32_t g_guard_b22a_state21_exit[4] = {0x27BDFFE8u, 0x3C06FF7Fu, 0x34C6FFFFu, 0x3C028007u};
static const uint32_t g_guard_b22a_state25_exit[4] = {0x27BDFFE8u, 0x3C03FEFFu, 0x3463FFFFu, 0x3C06FF7Fu};
static const uint32_t g_guard_b22a_state26_exit[4] = {0x27BDFFE8u, 0x3C06FEFFu, 0x34C6FFFFu, 0x3C04FF7Fu};
static const uint32_t g_guard_b22a_state27_exit[4] = {0x27BDFFE8u, 0x3C08FEFFu, 0x3508FFFFu, 0x3C07FF7Fu};
static const uint32_t g_guard_b22a_state28_exit[4] = {0x27BDFFE8u, 0x3C07FEFFu, 0x34E7FFFFu, 0x3C06FF7Fu};
static const uint32_t g_guard_b22b_state29_exit[4] = {0x27BDFFE8u, 0x3C06FEFFu, 0x34C6FFFFu, 0x3C03FF7Fu};
static const uint32_t g_guard_b22b_state30_exit[4] = {0x27BDFFE8u, 0x3C07FEFFu, 0x34E7FFFFu, 0x3C06FF7Fu};
static const uint32_t g_guard_b22b_state31_exit[4] = {0x27BDFFE8u, 0x3C07FEFFu, 0x34E7FFFFu, 0x3C06FF7Fu};
static const uint32_t g_guard_b22b_state32_exit[4] = {0x27BDFFE8u, 0x3C07FEFFu, 0x34E7FFFFu, 0x3C06FF7Fu};
static const uint32_t g_guard_b22b_state35_exit[4] = {0x3C07FFF7u, 0x34E7FFFFu, 0x3C06FFDFu, 0x34C6FFFFu};
static const uint32_t g_guard_b22b_state36_exit[4] = {0x27BDFFD8u, 0xAFB20018u, 0x00809021u, 0xAFB10014u};
static const uint32_t g_guard_b22b_state37_exit[4] = {0x27BDFFE8u, 0x3C07FEFFu, 0x34E7FFFFu, 0x3C06FFF7u};
static const uint32_t g_guard_b22b_state38_exit[4] = {0x27BDFFE8u, 0x3C06FF7Fu, 0x34C6FFFFu, 0x3C03FEFFu};
static const uint32_t g_guard_b23a_state23_exit[4] = {0x27BDFFE0u, 0x3C07FFF7u, 0x34E7FFFFu, 0x3C06FFBFu};
static const uint32_t g_guard_b23a_state39_exit[4] = {0x27BDFFE8u, 0x3C08FEFFu, 0x3508FFFFu, 0x3C07FF7Fu};
static const uint32_t g_guard_b23a_state41_exit[4] = {0x3C08FFF7u, 0x3508FFFFu, 0x3C07FFDFu, 0x34E7FFFFu};
static const uint32_t g_guard_b23a_state43_exit[4] = {0x27BDFFE8u, 0x3C07FEFFu, 0x34E7FFFFu, 0x3C06FFF7u};
static const uint32_t g_guard_b23a_state44_exit[4] = {0x27BDFFE8u, 0x3C07FEFFu, 0x34E7FFFFu, 0x3C06FFF7u};
static const uint32_t g_guard_b23a_state46_exit[4] = {0x27BDFFE8u, 0x3C07FEFFu, 0x34E7FFFFu, 0x3C06FFF7u};
static const uint32_t g_guard_b23a_state47_exit[4] = {0x3C07FFF7u, 0x34E7FFFFu, 0x3C06FFDFu, 0x34C6FFFFu};
static const uint32_t g_guard_b23a_state49_exit[4] = {0x3C07FFF7u, 0x34E7FFFFu, 0x3C06FFDFu, 0x34C6FFFFu};
static const uint32_t g_guard_b23b_state14_enter[4] = {0x27BDFFE8u, 0x3C028007u, 0x244282C8u, 0x00052880u};
static const uint32_t g_guard_b23b_state15_enter[4] = {0x27BDFFE8u, 0x3C028007u, 0x244282C8u, 0x00052880u};
static const uint32_t g_guard_b23b_state33_enter[4] = {0x27BDFFE0u, 0xAFB10014u, 0x3C028007u, 0x244282C8u};
static const uint32_t g_guard_b23b_state2_enter[4] = {0x27BDFFD8u, 0xAFB20018u, 0x00809021u, 0xAFBF0020u};
static const uint32_t g_guard_b23b_state1_update[4] = {0x27BDFFE0u, 0xAFBF0018u, 0x0C014D5Cu, 0x00000000u};
static const uint32_t g_guard_b23b_race_obj_type2_draw[4] = {0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0xAFBF0018u};
static const uint32_t g_guard_b26a_racer_set_confused[4] = {0x10800005u, 0x00000000u, 0x8C820320u, 0x00000000u};
static const uint32_t g_guard_b26a_racer_set_confused2[4] = {0x10800005u, 0x00000000u, 0x8C820320u, 0x00000000u};
static const uint32_t g_guard_b26a_size_effect_end[4] = {0x1080000Bu, 0x00000000u, 0x8C8202ACu, 0x00000000u};
static const uint32_t g_guard_b26a_confused_effect_end[4] = {0x1080000Au, 0x00000000u, 0x8C8202ACu, 0x00000000u};
static const uint32_t g_guard_b26a_float_effect_start[4] = {0x10800007u, 0x24020008u, 0x8C8302E8u, 0xAC82017Cu};
static const uint32_t g_guard_b26a_racer_effect_unlink2[4] = {0x8C8202ACu, 0x00000000u, 0x14450002u, 0x00000000u};
static const uint32_t g_guard_b26a_effect_fade_out250[4] = {0x27BDFFD0u, 0xAFB00028u, 0x00808021u, 0x26040048u};
static const uint32_t g_guard_b26a_effect_fade_out500[4] = {0x27BDFFD0u, 0xAFB00028u, 0x00808021u, 0x26040048u};
static const uint32_t g_guard_b26a_effect_grow327[4] = {0x27BDFFD8u, 0x24020004u, 0xAFBF0020u, 0xA482010Cu};
static const uint32_t g_guard_b26a_blast_wave_effect_end[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x8CA40104u, 0x0C00CCA5u};
static const uint32_t g_guard_b26a_state34_fx_end[4] = {0x27BDFFE0u, 0xAFB10014u, 0x00808821u, 0xAFB00010u};
static const uint32_t g_guard_b26b_hud_clock_icon[4] = {0x27BDFFD8u, 0xAFB20020u, 0x00809021u, 0x3C02800Cu};
static const uint32_t g_guard_b26b_obj_kind17_reset[4] = {0x27BDFFE0u, 0xAFB10014u, 0x00808821u, 0xAFBF0018u};
static const uint32_t g_guard_b26b_obj_kind53_draw[4] = {0x27BDFFE0u, 0xAFBF0018u, 0x8C820088u, 0x00000000u};
static const uint32_t g_guard_b26b_obj_kind64_draw[4] = {0x27BDFFD8u, 0xAFB3001Cu, 0x00809821u, 0xAFB20018u};
static const uint32_t g_guard_b26b_obj_kind65_draw[4] = {0x03E00008u, 0x00000000u, 0x00000000u, 0x27BDFFE0u};
static const uint32_t g_guard_b26b_state0_update[4] = {0x27BDFFE8u, 0x3C048007u, 0xAFBF0010u, 0x0C026A69u};
static const uint32_t g_guard_b27b_disc_flash_effect6_start[4] = {0x27BDFFC8u, 0xAFB00030u, 0x00A08021u, 0xAFBF0034u};
static const uint32_t g_guard_b27b_effect64_start[4] = {0x27BDFFC8u, 0xAFB00030u, 0x00A08021u, 0x260400C8u};
static const uint32_t g_guard_b27c_race_obj_type1_slot0[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x8C840060u, 0x00000000u};
static const uint32_t g_guard_b28b_hud_nop[4] = {0x03E00008u, 0x00000000u, 0x00000000u, 0x27BDFFC8u};
static const uint32_t g_guard_b29a_racer_probe_segments[4] = {0x27BDFFA8u, 0xAFB00040u, 0x00808021u, 0xAFB20048u};
static const uint32_t g_guard_b29b_hud_target_markers[4] = {0x27BDFF70u, 0x24040001u, 0xAFBF008Cu, 0xAFBE0088u};
/* TOURNSEL.BIN (slot 0, 0x80084B40): the words at 0x80085728 differ in every other overlay image of that slot (GAME.BIN, FRONTEND, CHARSEL, TRACKSEL, INTRO, MEMOIRS); PRERACE / RESULTS sit in slot 1 (0x800C1B60) and do not reach it */
static const uint32_t g_guard_b30a_tournsel_confirm_icons_draw[4] = {0x27BDFFD0u, 0xAFB40028u, 0x00C0A021u, 0xAFB00018u};
static const uint32_t g_guard_b31b_object_modules_hook[4] = {0x27BDFFC8u, 0xAFB10014u, 0x24110001u, 0x3C02800Cu};
/* GAME.BIN RacerGravity (0x80093ED4): the first four words of the original; another overlay in the slot holds other code there. */
static const uint32_t g_guard_b33a_racer_gravity[4] = {0x27BDFFD0u, 0xAFBF0028u, 0xAFB10024u, 0xAFB00020u};
/* GAME.BIN RacerYawSpinStep (0x800948C4): the first four words of the original; another overlay in the slot holds other code there. */
static const uint32_t g_guard_b34b_racer_yaw_spin_step[4] = {0x27BDFFE0u, 0xAFB10014u, 0x00808821u, 0xAFB20018u};
/* GAME.BIN ArcFlightInit (0x800BB8F8) and ObjKind44SlotDraw (0x800BCDA4): the first four words of the originals; another overlay in the slot holds other code there. */
static const uint32_t g_guard_b35a_arc_flight_init[4] = {0x27BDFFD0u, 0x8FA20040u, 0xAFB20018u, 0x00809021u};
static const uint32_t g_guard_b35a_obj_kind44_slot_draw[4] = {0x27BDFFE0u, 0xAFB00018u, 0x00808021u, 0xAFBF001Cu};
/* GAME.BIN DustEffectStart (0x800A5978), EffectDiscDraw (0x800A5CDC), SplashEffectDraw (0x800A80F0): the first four words of the originals; another overlay in the slot holds other code there. */
static const uint32_t g_guard_b35b_dust_effect_start[4] = {0x27BDFFB0u, 0xAFB10044u, 0x00808821u, 0xAFBF004Cu};
static const uint32_t g_guard_b35b_effect_disc_draw[4] = {0x27BDFF98u, 0xAFB7005Cu, 0x00A0B821u, 0x27A40010u};
static const uint32_t g_guard_b35b_splash_effect_draw[4] = {0x27BDFF98u, 0xAFB50054u, 0x00A0A821u, 0x27A40010u};
/* GAME.BIN ReentryAuraEffectDraw (0x800AB610), RacerGaugeRingDraw (0x800AAF6C), AttackIndicatorADraw (0x800A8F4C): the first four words of the originals; another overlay in the slot holds other code there. */
static const uint32_t g_guard_b36a_reentry_aura_effect_draw[4] = {0x27BDFF98u, 0xAFB40050u, 0x00A0A021u, 0xAFBF0060u};
static const uint32_t g_guard_b36a_racer_gauge_ring_draw[4] = {0x27BDFF80u, 0xAFBE0078u, 0x0080F021u, 0xAFB00058u};
static const uint32_t g_guard_b36a_attack_indicator_a_draw[4] = {0x27BDFF70u, 0xAFBF008Cu, 0xAFBE0088u, 0xAFB70084u};
/* GAME.BIN RacersSortByDistanceFrom (0x800B5F4C), AttackTargets (0x800B56BC), ObjKind8Tick (0x800B8AD8): the first four words of the originals; another overlay in the slot holds other code there. */
static const uint32_t g_guard_b36b_racers_sort_by_distance_from[4] = {0x27BDFF90u, 0xAFB70064u, 0x0080B821u, 0xAFB5005Cu};
static const uint32_t g_guard_b36b_attack_targets[4] = {0x27BDFFA0u, 0xAFB20040u, 0x00809021u, 0xAFBF005Cu};
static const uint32_t g_guard_b36b_obj_kind8_tick[4] = {0x27BDFFA8u, 0xAFB20048u, 0x00809021u, 0xAFBF0050u};
/* GAME.BIN AttackIndicatorBDraw (0x800A88DC), Effect64Draw (0x800A5F10), Effect67Draw (0x800A99E4): the first four words of the originals; another overlay in the slot holds other code there. */
static const uint32_t g_guard_b37a_attack_indicator_b_draw[4] = {0x27BDFF70u, 0xAFBF008Cu, 0xAFBE0088u, 0xAFB70084u};
static const uint32_t g_guard_b37a_effect64_draw[4] = {0x27BDFF80u, 0xAFBE0078u, 0x00A0F021u, 0x27A40010u};
static const uint32_t g_guard_b37a_effect67_draw[4] = {0x27BDFF50u, 0xAFB700A4u, 0x00A0B821u, 0xAFB5009Cu};
static const uint32_t g_guard_b37b_effect5_draw[4] = {0x27BDFF48u, 0xAFB500A4u, 0x00A0A821u, 0x27A40010u};
static const uint32_t g_guard_b37b_segment_vs_box[4] = {0x27BDFFC0u, 0xAFB00030u, 0x00A08021u, 0xAFBF0038u};
static const uint32_t g_guard_b37b_pickups_draw[4] = {0x3C028006u, 0x8C425444u, 0x27BDFFC0u, 0xAFBF003Cu};
static const uint32_t g_guard_b38b_camera_path_object_place[4] = {0x27BDFFB8u, 0x2484004Cu, 0x27A50010u, 0xAFB00040u};
static const uint32_t g_guard_b38b_obj_kind44_reset[4] = {0x8C82004Cu, 0x2485006Cu, 0x84420000u, 0x00000000u};
static const uint32_t g_guard_b38b_obj_kind44_draw[4] = {0x27BDFFD8u, 0xAFB20018u, 0x00809021u, 0xAFBF0020u};
/* GAME.BIN player state Enter handlers (batch 39 39a): the first four words; frame 24 (28 states) and frame 32 (State30 / 31 / 32). */
static const uint32_t g_guard_b39a_enter[4] = {0x27BDFFE8u, 0x3C028007u, 0x244282C8u, 0x00052880u};
static const uint32_t g_guard_b39a_enter_windup[4] = {0x27BDFFE0u, 0xAFB10014u, 0x3C028007u, 0x244282C8u};
/* batch 40 40a: the first four words of the 20 GAME.BIN functions */
static const uint32_t g_guard_b40a[20][4] = {
    {0x27BDFFD8u, 0x2402FFFFu, 0xAFA20010u, 0x24020004u},
    {0x27BDFFD8u, 0x2402FFFFu, 0xAFA20010u, 0x24020004u},
    {0x27BDFFD8u, 0x2402FFFFu, 0xAFA20010u, 0x24020004u},
    {0x27BDFFD8u, 0xAFBF0020u, 0x8C820020u, 0x00000000u},
    {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0x1200001Fu},
    {0x27BDFFC8u, 0xAFBF0034u, 0x14800003u, 0xAFB00030u},
    {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0x12000017u},
    {0x27BDFFC8u, 0xAFBF0034u, 0x10800005u, 0xAFB00030u},
    {0x27BDFFC8u, 0xAFBF0034u, 0x14800003u, 0xAFB00030u},
    {0x27BDFFE0u, 0xAFB10014u, 0x00808821u, 0xAFBF0018u},
    {0x27BDFFE0u, 0xAFB10014u, 0x00808821u, 0xAFBF0018u},
    {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0xAFBF0014u},
    {0x27BDFFE8u, 0xAFBF0010u, 0x8C82004Cu, 0x0C0090CBu},
    {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0x24040018u},
    {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0xAFBF0014u},
    {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0xAFBF0014u},
    {0x27BDFFB8u, 0xAFB3003Cu, 0x00809821u, 0x3C028006u},
    {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0xAFBF0014u},
    {0x27BDFFE0u, 0xAFB10014u, 0x00808821u, 0xAFBF0018u},
    {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0xAFBF0014u},
};

/* Batch 40 40b (GAME.BIN): the first four words of the originals. */
static const uint32_t g_guard_b40b_obj_create_kind22[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0x24040016u};
static const uint32_t g_guard_b40b_obj_create_kind8[4] = {0x27BDFFB0u, 0xAFB10044u, 0x00808821u, 0xAFBF0048u};
static const uint32_t g_guard_b40b_obj_kind8_reset[4] = {0x27BDFFC8u, 0xAFB00020u, 0x00808021u, 0xAFB10024u};
static const uint32_t g_guard_b40b_obj_kind8_destroy[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0xAFBF0014u};
static const uint32_t g_guard_b40b_obj_kind7_reset[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0x24020333u};
static const uint32_t g_guard_b40b_obj_create_kind14[4] = {0x27BDFFD8u, 0xAFB3001Cu, 0x00809821u, 0x2404000Eu};
static const uint32_t g_guard_b40b_obj_kind14_reset[4] = {0x27BDFFE0u, 0xAFB20018u, 0x00809021u, 0xAFBF001Cu};
static const uint32_t g_guard_b40b_obj_create_kind17[4] = {0x27BDFFE0u, 0xAFB20018u, 0x00809021u, 0x24040011u};
static const uint32_t g_guard_b40b_obj_create_kind50[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0x24040032u};
static const uint32_t g_guard_b40b_obj_kind50_reset[4] = {0x27BDFFC8u, 0x00803021u, 0xAFBF0030u, 0xAFB3002Cu};
static const uint32_t g_guard_b40b_obj_kind50_destroy[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0xAFBF0014u};
static const uint32_t g_guard_b40b_obj_create_kind32[4] = {0x27BDFFD8u, 0xAFB00018u, 0x00808021u, 0x24040020u};
static const uint32_t g_guard_b40b_obj_kind32_reset[4] = {0x27BDFFE0u, 0xAFB10014u, 0x00808821u, 0xAFBF0018u};
static const uint32_t g_guard_b40b_obj_create_kind62[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0x2404003Eu};
static const uint32_t g_guard_b40b_obj_create_kind29[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0x2404001Du};
static const uint32_t g_guard_b40b_obj_kind29_reset[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0xAFBF0014u};
static const uint32_t g_guard_b40b_obj_create_kind61[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0x2404003Du};
static const uint32_t g_guard_b40b_obj_create_kind36[4] = {0x27BDFFE0u, 0xAFB10014u, 0x00808821u, 0x24040024u};
static const uint32_t g_guard_b40b_obj_create_kind4[4] = {0x27BDFFB0u, 0xAFB10044u, 0x00808821u, 0x27A40018u};
static const uint32_t g_guard_b40b_obj_create_kind1[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0x24040001u};
static const uint32_t g_guard_b40b_obj_create_kind53[4] = {0x27BDFFE0u, 0xAFB20018u, 0x00809021u, 0x24040035u};
static const uint32_t g_guard_b40b_obj_kind53_restart[4] = {0x27BDFFE8u, 0xAFB00010u, 0xAFBF0014u, 0x0C012827u};
static const uint32_t g_guard_b40b_obj_create_kind54[4] = {0x27BDFFB0u, 0xAFB00040u, 0x00808021u, 0xAFBF0048u};
static const uint32_t g_guard_b40b_obj_kind54_reset[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0xAFBF0014u};
static const uint32_t g_guard_b40b_obj_create_kind44[4] = {0x27BDFFE0u, 0xAFB10014u, 0x00808821u, 0xAFBF0018u};
static const uint32_t g_guard_b40b_obj_create_kind42[4] = {0x27BDFFB0u, 0xAFB10044u, 0x00808821u, 0xAFBF0048u};
static const uint32_t g_guard_b40b_obj_kind42_reset[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0xAFBF0014u};
static const uint32_t g_guard_b40b_obj_kind64_reset[4] = {0x24070051u, 0x00003021u, 0x240A0400u, 0x240800C8u};
static const uint32_t g_guard_b40b_obj_create_kind64[4] = {0x27BDFFE0u, 0xAFB20018u, 0x00809021u, 0x24040040u};
static const uint32_t g_guard_b40b_obj_create_kind65[4] = {0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0x24040041u};
static const uint32_t g_guard_b40b_obj_create_kind66[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0x24040042u};
static const uint32_t g_guard_b40b_obj_create_kind67[4] = {0x27BDFFE0u, 0xAFB10014u, 0x00808821u, 0x24040043u};
static const uint32_t g_guard_b40b_obj_kind67_destroy[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0xAFBF0014u};
static const uint32_t g_guard_b40b_object_alloc[4] = {0x27BDFFE8u, 0xAFB00010u, 0xAFBF0014u, 0x0C009005u};
static const uint32_t g_guard_b40b_obj_type_call_c[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x8C85000Cu, 0x00000000u};
static const uint32_t g_guard_b41a_effect36_end[4] = {0x27BDFFE0u, 0xAFB10014u, 0x00A08821u, 0xAFB00010u};
static const uint32_t g_guard_b41a_effect36_timer[4] = {0x27BDFFC8u, 0xAFB1002Cu, 0x00808821u, 0xAFB00028u};
static const uint32_t g_guard_b41a_state34_fx_start[4] = {0x27BDFFD8u, 0xAFB3001Cu, 0x00809821u, 0xAFB00010u};
static const uint32_t g_guard_b41a_fall_effect9_start[4] = {0x27BDFFB0u, 0xAFB1003Cu, 0x00808821u, 0xAFB20040u};
static const uint32_t g_guard_b41a_fall_effect9_update[4] = {0x27BDFFC0u, 0xAFB10034u, 0x00808821u, 0xAFB20038u};
static const uint32_t g_guard_b41a_fall_effect8_start[4] = {0x27BDFFA8u, 0xAFB00048u, 0x00808021u, 0xAFB1004Cu};
static const uint32_t g_guard_b41a_stun_effect_start[4] = {0x27BDFFB8u, 0xAFB00030u, 0x00808021u, 0xAFB20038u};
static const uint32_t g_guard_b41a_stun_effect_update[4] = {0x27BDFFD8u, 0xAFB10014u, 0x00808821u, 0xAFB3001Cu};
static const uint32_t g_guard_b41a_stun_effect_draw[4] = {0x27BDFFB0u, 0x24A50104u, 0xAFBF0048u, 0xAFB30044u};
static const uint32_t g_guard_b41a_blast_wave_effect_update[4] = {0x27BDFFC8u, 0xAFB7002Cu, 0x0080B821u, 0xAFB40020u};
static const uint32_t g_guard_b41a_fall_effect1_start[4] = {0x27BDFFC0u, 0xAFB20038u, 0x00809021u, 0xAFB10034u};
static const uint32_t g_guard_b41a_fall_effect1_end[4] = {0x27BDFFE8u, 0xAFB00010u, 0xAFBF0014u, 0x0C00E48Bu};
static const uint32_t g_guard_b41a_reentry_effect_start[4] = {0x27BDFFC0u, 0xAFB20038u, 0x00809021u, 0xAFB10034u};
static const uint32_t g_guard_b41a_reentry_effect_end[4] = {0x27BDFFE8u, 0xAFB00010u, 0xAFBF0014u, 0x0C00E48Bu};
static const uint32_t g_guard_b41a_fall_effect9_end[4] = {0x27BDFFE8u, 0x10800003u, 0xAFBF0010u, 0x0C00E48Bu};
static const uint32_t g_guard_b41a_fall_effect11_update[4] = {0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0xAFB10014u};
static const uint32_t g_guard_b41a_fall_effect11_end[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0x12000008u};
static const uint32_t g_guard_b41a_fall_burn_effect_update[4] = {0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0xAFB10014u};
static const uint32_t g_guard_b41a_fall_burn_effect_end[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0x12000005u};
static const uint32_t g_guard_b41a_fall_effect13_end[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0xAFBF0014u};
static const uint32_t g_guard_b41a_fall_effect14_start[4] = {0x27BDFFE0u, 0xAFB00018u, 0xAFBF001Cu, 0x0C00E2B4u};
static const uint32_t g_guard_b41a_flatten_effect_start[4] = {0x27BDFFE8u, 0xAFB00010u, 0xAFBF0014u, 0x0C00E442u};
static const uint32_t g_guard_b41a_flatten_effect_end[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C00E48Bu, 0x00000000u};
static const uint32_t g_guard_b41a_stun_area_update[4] = {0x27BDFFC8u, 0xAFB10024u, 0x00A08821u, 0xAFBF0034u};
static const uint32_t g_guard_b41a_stun_effect_end[4] = {0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0xAFB10014u};
static const uint32_t g_guard_b41a_blast_victim_tint_update[4] = {0x27BDFFD8u, 0xAFB10014u, 0x00A08821u, 0xAFB00010u};
static const uint32_t g_guard_b41a_blast_victim_tint_end[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x8CA40108u, 0x0C00E48Bu};
static const uint32_t g_guard_b41a_effect64_update[4] = {0x27BDFFD8u, 0xAFB00020u, 0x00A08021u, 0xAFBF0024u};
static const uint32_t g_guard_b41a_wake_trail_effect_start[4] = {0x27BDFFE0u, 0xAFB20018u, 0x00809021u, 0xAFB10014u};
static const uint32_t g_guard_b41a_wake_trail_effect_end[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x8CA40104u, 0x0C012B91u};
static const uint32_t g_guard_b41a_shrink_effect_update[4] = {0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0xAFB10014u};
static const uint32_t g_guard_b41a_shrink_effect_fade[4] = {0x27BDFFC8u, 0xAFB00030u, 0x00808021u, 0xAFBF0034u};
static const uint32_t g_guard_b41a_confuse_effect_draw[4] = {0x27BDFFB8u, 0xAFB00040u, 0x00A08021u, 0x10800031u};
static const uint32_t g_guard_b41a_float_effect_begin[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0x12000016u};
static const uint32_t g_guard_b41a_float_effect_end[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0x12000014u};
static const uint32_t g_guard_b41a_power_up2_effect_start[4] = {0x27BDFFD0u, 0xAFB10024u, 0x00808821u, 0xAFB00020u};
/* Batch 41 41b (GAME.BIN): the first four words of the originals. */
static const uint32_t g_guard_b41b_state11_enter[4] = {0x27BDFFC8u, 0xAFB20028u, 0x00809021u, 0xAFB3002Cu};
static const uint32_t g_guard_b41b_state11_update[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C014D5Cu, 0x00000000u};
static const uint32_t g_guard_b41b_state9_enter[4] = {0x27BDFFE0u, 0xAFB10014u, 0x3C028007u, 0x244282C8u};
static const uint32_t g_guard_b41b_state9_update[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C014D5Cu, 0x00000000u};
static const uint32_t g_guard_b41b_state9_exit[4] = {0x27BDFFE8u, 0x3C09FFEFu, 0x3529FFFFu, 0x3C08FFDFu};
static const uint32_t g_guard_b41b_state3_enter[4] = {0x27BDFFE0u, 0xAFB10014u, 0x00808821u, 0xAFB20018u};
static const uint32_t g_guard_b41b_state4to6_update[4] = {0x27BDFFD0u, 0xAFB00020u, 0x00808021u, 0xAFB10024u};
static const uint32_t g_guard_b41b_state2_update[4] = {0x27BDFFE0u, 0xAFB10014u, 0x00A08821u, 0xAFBF0018u};
static const uint32_t g_guard_b41b_state3_update[4] = {0x27BDFFE8u, 0xAFBF0014u, 0x0C014D5Cu, 0xAFB00010u};
static const uint32_t g_guard_b41b_state3_exit[4] = {0x27BDFFE8u, 0x3C07FEFFu, 0x34E7FFFFu, 0x3C06FF7Fu};
static const uint32_t g_guard_b41b_state4to6_exit[4] = {0x27BDFFE0u, 0xAFB20018u, 0x00809021u, 0xAFB10014u};
static const uint32_t g_guard_b41b_state52_update[4] = {0x27BDFFE0u, 0x3C028007u, 0x244282C8u, 0x00052880u};
static const uint32_t g_guard_b41b_state50_update[4] = {0x27BDFFD8u, 0xAFB20018u, 0x00809021u, 0xAFB3001Cu};
static const uint32_t g_guard_b41b_state0_exit[4] = {0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0x3C028006u};
static const uint32_t g_guard_b41b_state56_exit[4] = {0x27BDFFE8u, 0x3C07FEFFu, 0x34E7FFFFu, 0x3C06FF7Fu};
static const uint32_t g_guard_b41b_state18_19_enter[4] = {0x27BDFFE0u, 0xAFB10014u, 0xAFB20018u, 0x00A09021u};
static const uint32_t g_guard_b41b_state20_exit[4] = {0x27BDFFD0u, 0xAFB10024u, 0x00808821u, 0x3C04FEFFu};
static const uint32_t g_guard_b41b_state16_enter[4] = {0x27BDFFE0u, 0xAFB10014u, 0xAFB20018u, 0x00A09021u};
static const uint32_t g_guard_b41b_state23_enter[4] = {0x27BDFFE8u, 0x3C028007u, 0x244282C8u, 0x00052880u};
static const uint32_t g_guard_b41b_state17_enter[4] = {0x27BDFFD8u, 0xAFB20018u, 0xAFB3001Cu, 0x00A09821u};
static const uint32_t g_guard_b41b_state34_exit[4] = {0x27BDFFE8u, 0x3C07FFF7u, 0x34E7FFFFu, 0x3C06FFDFu};
static const uint32_t g_guard_b41b_state10_enter[4] = {0x27BDFFE0u, 0xAFB10014u, 0x3C028007u, 0x244282C8u};
static const uint32_t g_guard_b41b_state10_update[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C014D5Cu, 0x00000000u};
static const uint32_t g_guard_b41b_state7_8_enter[4] = {0x27BDFFE0u, 0xAFB10014u, 0x3C028007u, 0x244282C8u};
static const uint32_t g_guard_b41b_state7_8_update[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C014D5Cu, 0x00000000u};
static const uint32_t g_guard_b41b_state7_8_exit[4] = {0x27BDFFE8u, 0x3C09FFEFu, 0x3529FFFFu, 0x3C08FFDFu};
static const uint32_t g_guard_b41b_camera_path_create[4] = {0x27BDFFD8u, 0x00801021u, 0x2404000Du, 0xAFB20018u};
static const uint32_t g_guard_b41b_camera_path_rewind[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0xAFBF0014u};
static const uint32_t g_guard_b41b_obj_kind32_tick[4] = {0x27BDFFE0u, 0xAFB00018u, 0xAFBF001Cu, 0x84830078u};
static const uint32_t g_guard_b41b_obj_kind29_tick[4] = {0x27BDFFC0u, 0xAFB10034u, 0x00808821u, 0xAFBF003Cu};
static const uint32_t g_guard_b41b_obj_kind61_tick[4] = {0x27BDFFB0u, 0xAFBF0048u, 0xAFB50044u, 0xAFB40040u};
static const uint32_t g_guard_b41b_obj_kind1_tick[4] = {0x27BDFFD0u, 0xAFB40020u, 0x0080A021u, 0x3C028006u};
static const uint32_t g_guard_b41b_obj_kind53_tick[4] = {0x27BDFFE8u, 0x00803021u, 0xAFBF0010u, 0x8CC20088u};
static const uint32_t g_guard_b41b_obj_kind44_slot_tick[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0xAFBF0014u};
static const uint32_t g_guard_b41b_obj_kind42_tick[4] = {0x27BDFFC8u, 0xAFB00030u, 0x00808021u, 0x3C05003Eu};
static const uint32_t g_guard_b41b_obj_kind64_tick[4] = {0x27BDFFD0u, 0x3C05003Eu, 0x34A58000u, 0xAFB3001Cu};
static const uint32_t g_guard_b41b_obj_kind67_tick[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0xAFBF0014u};
static const uint32_t g_guard_b42b_fall_effect_start[4] = {0x27BDFFD8u, 0xAFB00020u, 0x00808021u, 0xAFBF0024u};
static const uint32_t g_guard_b42b_char_sound[4] = {0x27BDFFC8u, 0xAFB00020u, 0x00808021u, 0xAFB20028u};
static const uint32_t g_guard_b42b_camera_swing[4] = {0x27BDFFE0u, 0xAFB20018u, 0x00809021u, 0xAFB00010u};
static const uint32_t g_guard_b42b_palettes_thunk[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C00E48Bu, 0x00000000u};
static const uint32_t g_guard_b42b_banner[4] = {0x27BDFFC8u, 0xAFB3002Cu, 0x00809821u, 0xAFB10024u};
static const uint32_t g_guard_b42b_target_panel[4] = {0x27BDFFC8u, 0x3C058008u, 0x24A5924Cu, 0xAFBF0034u};
static const uint32_t g_guard_b42b_end_timer[4] = {0x27BDFFB8u, 0xAFB1003Cu, 0x00808821u, 0x3C04800Cu};
static const uint32_t g_guard_b42b_fall_out[4] = {0x27BDFFE0u, 0xAFB10014u, 0x00808821u, 0xAFB20018u};
static const uint32_t g_guard_b42b_go_start[4] = {0x27BDFFD0u, 0x24040002u, 0xAFBF002Cu, 0xAFB20028u};
static const uint32_t g_guard_b42b_go_update[4] = {0x27BDFFD0u, 0x3C028006u, 0xAFB00028u, 0x24505A0Cu};
static const uint32_t g_guard_b42b_music_play[4] = {0x27BDFFE0u, 0xAFB20018u, 0x000490C2u, 0xAFB10014u};
static const uint32_t g_guard_b42b_music_stop[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C00AF3Fu, 0x00000000u};
static const uint32_t g_guard_b42b_blast_hit[4] = {0x27BDFFD0u, 0xAFB00020u, 0x00808021u, 0xAFB20028u};
static const uint32_t g_guard_b42b_stun[4] = {0x27BDFFD8u, 0xAFB10014u, 0x00808821u, 0xAFB3001Cu};
static const uint32_t g_guard_b42b_effect_attach[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x2CA20044u, 0x10400006u};
static const uint32_t g_guard_b42b_item_end[4] = {0x27BDFFE0u, 0xAFB20018u, 0x00809021u, 0xAFB00010u};
static const uint32_t g_guard_b43a_attack_modules_free[4] = {0x27BDFFE0u, 0x3C028006u, 0x8C425A10u, 0x24030003u};
static const uint32_t g_guard_b43a_contact_normal[4] = {0x27BDFFA8u, 0xAFB3004Cu, 0x00809821u, 0x30E700FFu};
static const uint32_t g_guard_b43a_racer_vs_volumes_run[4] = {0x27BDFFE8u, 0x00803021u, 0x3C048008u, 0x3C028006u};
static const uint32_t g_guard_b43a_ground_cell_probe[4] = {0x27BDFF30u, 0xAFB200C8u, 0x00809021u, 0xAFB100C4u};
static const uint32_t g_guard_b43a_ai_chase_pickup[4] = {0x27BDFFB8u, 0xAFB20038u, 0x00809021u, 0x24040001u};
static const uint32_t g_guard_b43a_ai_aim_racing_line[4] = {0x27BDFFD8u, 0xAFB20018u, 0x00809021u, 0xAFBF0020u};
static const uint32_t g_guard_b43a_ai_follow_floor[4] = {0x27BDFFC0u, 0xAFB00030u, 0x00808021u, 0xAFB20038u};
static const uint32_t g_guard_b43a_ai_catch_up[4] = {0x27BDFFE0u, 0x3C028006u, 0xAFB20018u, 0x24525A0Cu};
static const uint32_t g_guard_b43a_racer_stuck_check[4] = {0x27BDFFD0u, 0xAFB10024u, 0x00808821u, 0xAFBF002Cu};
static const uint32_t g_guard_b43a_track_node_update[4] = {0x27BDFFD0u, 0xAFB1001Cu, 0x00808821u, 0xAFBF0028u};
static const uint32_t g_guard_b43a_trail_emitter[4] = {0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0xAFB20018u};
static const uint32_t g_guard_b43a_racer_jump[4] = {0x27BDFFD8u, 0xAFB00010u, 0x00808021u, 0xAFBF0020u};
static const uint32_t g_guard_b43a_surface_update[4] = {0x27BDFFE0u, 0xAFB10014u, 0x00808821u, 0xAFBF0018u};
static const uint32_t g_guard_b43a_start_boost[4] = {0x27BDFFD0u, 0xAFB10024u, 0x00808821u, 0xAFBF002Cu};
static const uint32_t g_guard_b43a_boost_level[4] = {0x27BDFFD8u, 0xAFBF0020u, 0xAFB3001Cu, 0xAFB20018u};
static const uint32_t g_guard_b43a_floor_update[4] = {0x27BDFFC0u, 0xAFB00038u, 0x00808021u, 0xAFBF003Cu};
static const uint32_t g_guard_b43a_wake_attach_once[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0xAFBF0014u};
static const uint32_t g_guard_b43a_wake_attach_or_feed[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0xAFBF0014u};
static const uint32_t g_guard_b43a_wake_slots_clear[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x8C83017Cu, 0x24020004u};
static const uint32_t g_guard_b43a_splash_end[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C00C37Cu, 0x24050043u};
static const uint32_t g_guard_b43a_effect36_create_b[4] = {0x27BDFFE0u, 0xAFB10014u, 0x00808821u, 0xAFB20018u};
static const uint32_t g_guard_b43a_item_events[4] = {0x27BDFFE8u, 0x3C028007u, 0x244282C8u, 0x00042080u};
static const uint32_t g_guard_b43a_last_team[4] = {0x27BDFFD0u, 0xAFB3001Cu, 0x00009821u, 0xAFB40020u};
static const uint32_t g_guard_b43a_racer_finish[4] = {0x27BDFFE0u, 0xAFB10014u, 0x00808821u, 0x3C037FFFu};
static const uint32_t g_guard_b43a_rank_update[4] = {0x27BDFFE0u, 0x24040001u, 0xAFBF0018u, 0xAFB10014u};
static const uint32_t g_guard_b43a_effect_relocate[4] = {0x3C03800Cu, 0x2463E488u, 0x00041080u, 0x00431021u};
static const uint32_t g_guard_b43a_bump_effect[4] = {0x27BDFFB8u, 0xAFB1003Cu, 0x00808821u, 0x00A03021u};
static const uint32_t g_guard_b43a_target_warnings[4] = {0x27BDFFD8u, 0xAFB00020u, 0x00008021u, 0x02003821u};
static const uint32_t g_guard_b43a_pick_variant[4] = {0x27BDFFE0u, 0xAFB10014u, 0x00808821u, 0xAFBF0018u};
static const uint32_t g_guard_b43a_ghost_commit[4] = {0x27BDFFE0u, 0xAFB00010u, 0x3C10800Cu, 0xAFB10014u};
static const uint32_t g_guard_b43a_ghost_lap_start[4] = {0x27BDFFE0u, 0xAFB10014u, 0x00808821u, 0x3C038007u};
static const uint32_t g_guard_b43a_camera_path_end[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0xAFBF0014u};
static const uint32_t g_guard_b43a_colour_blend[4] = {0x8C820050u, 0x00063300u, 0x00C2001Au, 0x14400002u};
static const uint32_t g_guard_b43a_arc_step[4] = {0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0xAFB10014u};
static const uint32_t g_guard_b43a_arc_end[4] = {0x27BDFFE8u, 0x00803821u, 0x00052C00u, 0xAFBF0010u};
/* Batch 43 43b (GAME.BIN): the first four words of the originals. */
static const uint32_t g_guard_b43b_bonus_round[4] = {0x27BDFFD0u, 0xAFB00018u, 0x00A08021u, 0x24040002u};
static const uint32_t g_guard_b43b_text_roll[4] = {0x27BDFFC0u, 0xAFB60030u, 0x00A0B021u, 0xAFB00018u};
static const uint32_t g_guard_b43b_lap_counter[4] = {0x27BDFFD0u, 0xAFBF002Cu, 0xAFB40028u, 0xAFB30024u};
static const uint32_t g_guard_b43b_race_time[4] = {0x27BDFFD0u, 0xAFB00018u, 0x00808021u, 0x3C02800Cu};
static const uint32_t g_guard_b43b_panel_position[4] = {0x3C028006u, 0x8C425A10u, 0x00000000u, 0x00021182u};
static const uint32_t g_guard_b43b_sheet_unload[4] = {0x27BDFFE8u, 0x3C04800Cu, 0xAFBF0010u, 0x0C00F201u};
static const uint32_t g_guard_b43b_text_shadow[4] = {0x27BDFFD0u, 0xAFB1001Cu, 0x00808821u, 0xAFB20020u};
static const uint32_t g_guard_b43b_draw_time[4] = {0x27BDFFC8u, 0xAFB60030u, 0x0080B021u, 0xAFB40028u};
static const uint32_t g_guard_b43b_pause_line[4] = {0x27BDFFD0u, 0xAFB40028u, 0x0080A021u, 0xAFB20020u};
static const uint32_t g_guard_b43b_pause_owner[4] = {0x27BDFFC0u, 0xAFB3002Cu, 0x00809821u, 0x3C028008u};
static const uint32_t g_guard_b43b_result_row[4] = {0x27BDFFC0u, 0xAFB30034u, 0x00809821u, 0x00C02021u};
static const uint32_t g_guard_b43b_banner_clip[4] = {0x27BDFFE0u, 0x00803021u, 0x28C20002u, 0x10400018u};
static const uint32_t g_guard_b43b_hud_vs[4] = {0x27BDFFC0u, 0xAFB30034u, 0x00809821u, 0xAFBF003Cu};
static const uint32_t g_guard_b43b_hud_vs_teams[4] = {0x27BDFFA8u, 0xAFB60048u, 0x0080B021u, 0xAFB50044u};
static const uint32_t g_guard_b44a_sheet_load[4] = {0x27BDFFE8u, 0x3C048007u, 0xAFB00010u, 0x3C10800Cu};
static const uint32_t g_guard_b44a_circuit_music[4] = {0x27BDFFE0u, 0xAFB00010u, 0x3C10800Cu, 0x2610E45Cu};
/* Batch 44 44b (GAME.BIN): the first four words of the originals. */
static const uint32_t g_guard_b44b_obj_kind14_tick[4] = {0x27BDFFB0u, 0xAFB30044u, 0x00809821u, 0xAFBF0048u};
static const uint32_t g_guard_b44b_obj_kind17_tick[4] = {0x27BDFFB0u, 0xAFB30044u, 0x00809821u, 0xAFB1003Cu};
static const uint32_t g_guard_b44b_obj_kind36_tick[4] = {0x27BDFFC0u, 0xAFB00030u, 0x00808021u, 0x2604004Cu};
static const uint32_t g_guard_b44b_ghost_lap_done[4] = {0x27BDFFE0u, 0x3C038007u, 0x3C028006u, 0x8C425A10u};
static const uint32_t g_guard_b44b_racer_progress[4] = {0x27BDFFC8u, 0xAFB20028u, 0x00809021u, 0xAFBF0030u};
static const uint32_t g_guard_b45a_pause_flag[4] = {0x3C02800Cu, 0x9042DED4u, 0x3C03800Cu, 0x384200FFu};
static const uint32_t g_guard_b45a_line_ptr[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x8CA40000u, 0x0C0271D4u};
static const uint32_t g_guard_b45a_graphics_enter[4] = {0x27BDFFE8u, 0x3C02800Cu, 0x3C03800Cu, 0x3C06800Cu};
static const uint32_t g_guard_b45a_vibration_enter[4] = {0x27BDFFE8u, 0x3C038006u, 0x3C02800Cu, 0x24635A0Cu};
static const uint32_t g_guard_b45a_toggle_row[4] = {0x27BDFFE0u, 0xAFB20018u, 0x00A09021u, 0x02463021u};
static const uint32_t g_guard_b45a_toggle_row_b[4] = {0x27BDFFE0u, 0xAFB20018u, 0x00A09021u, 0x02463021u};
static const uint32_t g_guard_b45a_sound_enter[4] = {0x27BDFFE0u, 0xAFB20018u, 0x3C12800Cu, 0xAFB10014u};
static const uint32_t g_guard_b45a_vibration_leave[4] = {0x27BDFFE8u, 0x30A500FFu, 0x10A00017u, 0xAFBF0010u};
static const uint32_t g_guard_b45a_value_row[4] = {0x27BDFFE0u, 0xAFB10014u, 0x00A08821u, 0x02263021u};
static const uint32_t g_guard_b45a_value_row_b[4] = {0x27BDFFE0u, 0xAFB10014u, 0x00A08821u, 0x02263021u};
static const uint32_t g_guard_b45a_graphics_leave[4] = {0x27BDFFE8u, 0x30A500FFu, 0x10A00015u, 0xAFBF0010u};
static const uint32_t g_guard_b45a_sound_leave[4] = {0x27BDFFE0u, 0x30A500FFu, 0xAFBF001Cu, 0xAFB20018u};
static const uint32_t g_guard_b45a_pause_title[4] = {0x3C02800Cu, 0x8C421200u, 0x27BDFFD0u, 0xAFBF0028u};
static const uint32_t g_guard_b45a_music2_ch1[4] = {0x27BDFFE0u, 0xAFBF0018u, 0xAFB10014u, 0x0C00B0B6u};
static const uint32_t g_guard_b45a_music2_ch0[4] = {0x27BDFFE0u, 0xAFBF0018u, 0xAFB10014u, 0x0C00B0B6u};
/* Batch 45 45b (GAME.BIN): the first four words of the originals. */
static const uint32_t g_guard_b45b_attack_gate[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0xAFBF0014u};
static const uint32_t g_guard_b45b_palette_cycle[4] = {0x27BDFFD8u, 0xAFB20018u, 0x00A09021u, 0xAFB10014u};
static const uint32_t g_guard_b45b_swap_a[4] = {0x27BDFFC8u, 0xAFB30024u, 0x00809821u, 0xAFBF0034u};
static const uint32_t g_guard_b45b_swap_b[4] = {0x27BDFFC8u, 0xAFB30024u, 0x00809821u, 0x24030001u};
static const uint32_t g_guard_b45b_effect36[4] = {0x27BDFFE0u, 0xAFB10014u, 0x00808821u, 0xAFB20018u};
static const uint32_t g_guard_b45b_angle_step[4] = {0x27BDFFE0u, 0xAFB10014u, 0x00808821u, 0xAFB00010u};
static const uint32_t g_guard_b45b_banner_init[4] = {0x3C028008u, 0x84429258u, 0xAC800004u, 0x03E00008u};
static const uint32_t g_guard_b45b_hud_challenge[4] = {0x3C028008u, 0x84429258u, 0x00000000u, 0x00A20018u};
static const uint32_t g_guard_b45b_attack_record[4] = {0x8C8302A0u, 0x90860334u, 0x000314C2u, 0x30420001u};
static const uint32_t g_guard_b45b_scroll_on[4] = {0x24020001u, 0x03E00008u, 0xA4820078u, 0x03E00008u};
static const uint32_t g_guard_b45b_yaw_get[4] = {0x27BDFFE8u, 0x24A4004Cu, 0x00C02821u, 0xAFBF0010u};
static const uint32_t g_guard_b45b_type_a[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x8C85000Cu, 0x00000000u};
static const uint32_t g_guard_b45b_type_b[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x8C85000Cu, 0x00000000u};
static const uint32_t g_guard_b45b_point_plus[4] = {0x27BDFFD0u, 0xAFB10024u, 0x00A08821u, 0xAFB00020u};
static const uint32_t g_guard_b45b_point_minus14[4] = {0x27BDFFD0u, 0xAFB10024u, 0x00A08821u, 0xAFB00020u};
static const uint32_t g_guard_b45b_point_minus30[4] = {0x27BDFFD0u, 0xAFB10024u, 0x00A08821u, 0xAFB00020u};
static const uint32_t g_guard_b45b_kind44_tick[4] = {0x3C028006u, 0x8C424F74u, 0x27BDFFD8u, 0xAFB20018u};
static const uint32_t g_guard_b45b_objects_create[4] = {0x27BDFFE0u, 0xAFB00010u, 0x3C028006u, 0x24454F64u};
static const uint32_t g_guard_b45b_kind44_spawn[4] = {0x3C07800Cu, 0x8CE31348u, 0x00000000u, 0x1060002Cu};
static const uint32_t g_guard_b45b_yaw_ahead[4] = {0x27BDFFC0u, 0xAFB00030u, 0x00A08021u, 0xAFBF003Cu};
static const uint32_t g_guard_b45b_sphere_probe[4] = {0x27BDFFE0u, 0xAFB10014u, 0x00808821u, 0x3C038008u};
static const uint32_t g_guard_b45b_race_frame[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x3C04800Cu, 0x2484E434u};
static const uint32_t g_guard_b45b_banner_band[4] = {0x3C02800Cu, 0x8C421250u, 0x27BDFFD0u, 0xAFB00028u};
static const uint32_t g_guard_b45b_object_modules_free[4] = {0x3C028006u, 0x8C435654u, 0x27BDFFE0u, 0xAFB20018u};
static const uint32_t g_guard_b45b_heading_jump[4] = {0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0xAFB20018u};
/* Batch 46 46a (GAME.BIN): the first four words of the originals. */
static const uint32_t g_guard_b46a_pause_close[4] = {0x3C028007u, 0x90428A9Cu, 0x27BDFFD0u, 0xAFBF0028u};
static const uint32_t g_guard_b46a_pause_item_action[4] = {0x27BDFFE0u, 0xAFB10014u, 0xAFBF0018u, 0xAFB00010u};
static const uint32_t g_guard_b46a_pause_title_alt[4] = {0x27BDFFD0u, 0xAFB1001Cu, 0x00808821u, 0x3C028006u};
static const uint32_t g_guard_b46a_slide_banner[4] = {0x27BDFFD8u, 0xAFB00020u, 0x00808021u, 0x3C03800Cu};
static const uint32_t g_guard_b46a_race_leave[4] = {0x27BDFFE0u, 0x3C028006u, 0xAFB00010u, 0x24505A0Cu};
static const uint32_t g_guard_b46a_hud_rank_row[4] = {0x27BDFFC8u, 0xAFB20028u, 0x00809021u, 0xAFB40030u};
static const uint32_t g_guard_b46a_player_panel[4] = {0x27BDFFB0u, 0x3C058008u, 0x24A5924Cu, 0xAFBF004Cu};
static const uint32_t g_guard_b46a_hud_time_trial[4] = {0x27BDFFC8u, 0xAFB50024u, 0x0080A821u, 0xAFB20018u};
static const uint32_t g_guard_b46b_create11[4] = {0x27BDFFE0u, 0xAFB20018u, 0x00809021u, 0x2404000Bu};
static const uint32_t g_guard_b46b_type3_draw[4] = {0x3C028006u, 0x8C425A10u, 0x27BDFFB0u, 0xAFB20038u};
static const uint32_t g_guard_b46b_palette14[4] = {0x27BDFFC8u, 0xAFB60030u, 0x00A0B021u, 0xAFB30024u};
static const uint32_t g_guard_b46b_effect42[4] = {0x27BDFF90u, 0xAFB3005Cu, 0x00809821u, 0xAFBF0068u};
static const uint32_t g_guard_b46b_snap_line[4] = {0x27BDFFA8u, 0xAFB30044u, 0x00809821u, 0xAFB40048u};
static const uint32_t g_guard_b46b_create7[4] = {0x27BDFF80u, 0xAFB20068u, 0x00809021u, 0xAFBF0078u};
static const uint32_t g_guard_b46b_fall13[4] = {0x27BDFFA8u, 0xAFB00048u, 0x00808021u, 0xAFB1004Cu};
static const uint32_t g_guard_b46b_fall11[4] = {0x27BDFFA8u, 0xAFB1004Cu, 0x00808821u, 0xAFB00048u};
static const uint32_t g_guard_b46b_fall10[4] = {0x27BDFFC0u, 0xAFB20038u, 0x00809021u, 0xAFB00030u};
static const uint32_t g_guard_b46b_wedge[4] = {0x27BDFFB0u, 0xAFB5003Cu, 0x00A0A821u, 0x3C028280u};
static const uint32_t g_guard_b46b_fan[4] = {0x27BDFFB0u, 0xAFB1002Cu, 0x00808821u, 0x3C02800Cu};
static const uint32_t g_guard_b46b_reentry[4] = {0x27BDFF90u, 0xAFB30064u, 0xAFB20060u, 0x00A09021u};
static const uint32_t g_guard_b46b_campath[4] = {0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0x3C04800Cu};
/* ---- b47a guard begin ---- */
static const uint32_t g_guard_b47a_state51_update[4] = {0x27BDFFD8u, 0x3C028007u, 0x244282C8u, 0x00052880u};
static const uint32_t g_guard_b47a_race_view[4] = {0x3C028006u, 0x8C435A10u, 0x27BDFFC0u, 0xAFBF0038u};
static const uint32_t g_guard_b47a_kind7[4] = {0x27BDFFD0u, 0xAFB20018u, 0x00809021u, 0x3C038001u};
static const uint32_t g_guard_b47a_pause_screen[4] = {0x27BDFFB8u, 0xAFBF0044u, 0xAFB60040u, 0xAFB5003Cu};
static const uint32_t g_guard_b47a_state52[4] = {0x27BDFFB8u, 0x3C028007u, 0x244282C8u, 0x00052880u};
static const uint32_t g_guard_b47a_state51[4] = {0x27BDFFA8u, 0xAFB20050u, 0x00809021u, 0x3C038007u};
static const uint32_t g_guard_b47a_state50[4] = {0x27BDFFA8u, 0xAFB20050u, 0x3C028007u, 0x244282C8u};
static const uint32_t g_guard_b47a_pause_update[4] = {0x3C02800Cu, 0x9042DED7u, 0x27BDFFC8u, 0xAFBF0034u};
static const uint32_t g_guard_b47a_lap_done[4] = {0x27BDFFD0u, 0xAFB10024u, 0x00808821u, 0x24040002u};
static const uint32_t g_guard_b47a_knock_out[4] = {0x27BDFFC8u, 0xAFB00010u, 0x00808021u, 0xAFBF0030u};
static const uint32_t g_guard_b47a_result_panel[4] = {0x27BDFFB8u, 0x3C028008u, 0xAFB40030u, 0x2454D3E8u};
static const uint32_t g_guard_b47a_relocate[4] = {0x27BDFFD0u, 0x3C028006u, 0xAFB60028u, 0x24565648u};
static const uint32_t g_guard_b48a_place_at_marker[4] = {0x27BDFFA8u, 0xAFB7004Cu, 0x0080B821u, 0xAFB20038u};
static const uint32_t g_guard_b48a_state20_enter[4] = {0x27BDFF98u, 0x3C028007u, 0x244282C8u, 0x00052880u};
static const uint32_t g_guard_b48a_ai_control[4] = {0x27BDFFC8u, 0xAFB10024u, 0x00808821u, 0x24040004u};
static const uint32_t g_guard_b48a_trigger_update[4] = {0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0x3C02800Cu};
static const uint32_t g_guard_b48a_state4to6_enter[4] = {0x27BDFFC8u, 0xAFB20028u, 0xAFB3002Cu, 0x00A09821u};
static const uint32_t g_guard_b48a_ghost_step[4] = {0x27BDFFD0u, 0xAFB40020u, 0x0080A021u, 0x3C048007u};
static const uint32_t g_guard_b48a_window_elimination[4] = {0x27BDFFA8u, 0xAFB60048u, 0x0000B021u, 0xAFBE0050u};
static const uint32_t g_guard_b48a_racer_update[4] = {0x27BDFFC0u, 0xAFB20038u, 0x00809021u, 0x3C038007u};
static const uint32_t g_guard_b48d_point_win_banner[4] = {0x3C028007u, 0x90428A9Cu, 0x27BDFFC8u, 0xAFB30024u};
static const uint32_t g_guard_b48d_racer_turn[4] = {0x27BDFFC8u, 0xAFB30024u, 0x00809821u, 0x3C050002u};
static const uint32_t g_guard_b49a_pairs[4] = {0x27BDFED8u, 0xAFB7011Cu, 0x0000B821u, 0x24040001u};
static const uint32_t g_guard_b49a_bsp_walk[4] = {0x27BDFFA8u, 0xAFB10034u, 0x00808821u, 0xAFB20038u};
static const uint32_t g_guard_b49a_collide[4] = {0x27BDFFB0u, 0xAFB30034u, 0x00809821u, 0xAFB20030u};
static const uint32_t g_guard_b49a_anim_update[4] = {0x27BDFFC8u, 0xAFB00020u, 0x00808021u, 0x24040001u};
static const uint32_t g_guard_b49b_racer_item_give[4] = {0x27BDFFC0u, 0xAFB20030u, 0x00809021u, 0xAFB00028u};
static const uint32_t g_guard_b50a_motion[4] = {0x27BDFF90u, 0xAFB20060u, 0x00809021u, 0xAFBF0068u};
static const uint32_t g_guard_b50a_speed_update[4] = {0x27BDFF98u, 0xAFB20048u, 0x00809021u, 0xAFB7005Cu};
static const uint32_t g_guard_b50b_powerup2[4] = {0x27BDFF90u, 0xAFB60060u, 0x00A0B021u, 0x24040001u};
static const uint32_t g_guard_b50b_effect36_draw[4] = {0x27BDFF38u, 0xAFB700BCu, 0xAFA500CCu, 0x24B70104u};
static const uint32_t g_guard_b51a_vs_volumes[4] = {0x27BDFE30u, 0xAFB501BCu, 0x0080A821u, 0x3C028006u};
static const uint32_t g_guard_b52a_draw_row[4] = {0x27BDFFE0u, 0x3C028009u, 0x8C42E2C4u, 0x24030010u};
static const uint32_t g_guard_b52a_sfx_move[4] = {0x3C028009u, 0x8C42E304u, 0x27BDFFD0u, 0xAFB00020u};
static const uint32_t g_guard_b52a_sfx_value[4] = {0x3C028009u, 0x8C42E30Cu, 0x27BDFFD0u, 0xAFB10024u};
static const uint32_t g_guard_b52a_sfx_select[4] = {0x27BDFFD8u, 0x2402FFFFu, 0xAFA20010u, 0x3C028006u};
static const uint32_t g_guard_b52a_sfx_back[4] = {0x27BDFFD8u, 0xAFBF0020u, 0x8C820020u, 0x00000000u};
static const uint32_t g_guard_b52a_title_banner[4] = {0x3C028008u, 0x94429258u, 0x27BDFFC0u, 0xAFB50034u};
static const uint32_t g_guard_b52a_window[4] = {0x27BDFFC8u, 0xAFB00020u, 0x00808021u, 0xAFB20028u};
static const uint32_t g_guard_b52a_sparkle_spawn[4] = {0x27BDFFD8u, 0xAFB10014u, 0x3C118009u, 0x8622E31Eu};
static const uint32_t g_guard_b52a_fade_bar[4] = {0x27BDFF90u, 0xAFB10054u, 0x00A08821u, 0xAFB00050u};
static const uint32_t g_guard_b52a_main_menu[4] = {0x27BDFFD8u, 0xAFB00018u, 0x00808021u, 0xAFBF0020u};
static const uint32_t g_guard_b52a_row[4] = {0x27BDFFC8u, 0xAFB5002Cu, 0x00A0A821u, 0xAFB60030u};
static const uint32_t g_guard_b52a_screen_frame[4] = {0x27BDFFD8u, 0xAFB1001Cu, 0x00808821u, 0x3C028009u};
static const uint32_t g_guard_b52a_prompt_frame[4] = {0x00802821u, 0x3C028009u, 0x3C048009u, 0xAC45E320u};
static const uint32_t g_guard_b52a_toggle_row[4] = {0x27BDFFC8u, 0xAFB30024u, 0x00809821u, 0xAFB20020u};
static const uint32_t g_guard_b52a_player_panel[4] = {0x27BDFFD0u, 0xAFB00018u, 0x00808021u, 0xAFB1001Cu};
static const uint32_t g_guard_b52a_title[4] = {0x27BDFFE8u, 0x00052C00u, 0xAFBF0010u, 0x0C0220AAu};
static const uint32_t g_guard_b52a_position_draw[4] = {0x27BDFFA0u, 0xAFBF0058u, 0xAFB30054u, 0xAFB20050u};
static const uint32_t g_guard_b52a_position_update[4] = {0x27BDFFD8u, 0x24040009u, 0x00002821u, 0xAFBF0024u};
static const uint32_t g_guard_b52a_vibration_draw[4] = {0x27BDFFD0u, 0xAFBF002Cu, 0xAFB20028u, 0xAFB10024u};
static const uint32_t g_guard_b52a_vibration_item[4] = {0x27BDFFD0u, 0xAFB00018u, 0x00A08021u, 0xAFB20020u};
static const uint32_t g_guard_b52a_language_flag[4] = {0x27BDFFB8u, 0xAFB5003Cu, 0x0080A821u, 0xAFB30034u};
static const uint32_t g_guard_b52a_prompt_row[4] = {0x27BDFFE0u, 0x24A2FFB0u, 0x00441023u, 0x00021143u};
static const uint32_t g_guard_b52b_ProfilesReset[4] = {0x27BDFFD0u, 0xAFB00010u, 0x3C108006u, 0x26105A0Cu};
static const uint32_t g_guard_b52b_OptionsToWidgets[4] = {0x27BDFFD8u, 0xAFB20018u, 0x00009021u, 0xAFB00010u};
static const uint32_t g_guard_b52b_OptionEffectsVolume[4] = {0x27BDFFD8u, 0xAFB40020u, 0x0080A021u, 0xAFB10014u};
static const uint32_t g_guard_b52b_OptionMusicVolume[4] = {0x27BDFFD8u, 0xAFB40020u, 0x0080A021u, 0xAFB3001Cu};
static const uint32_t g_guard_b52b_OptionStereo[4] = {0x27BDFFD0u, 0xAFB50024u, 0x0080A821u, 0xAFB20018u};
static const uint32_t g_guard_b52b_OptionLanguage[4] = {0x27BDFFD0u, 0xAFB50024u, 0x0080A821u, 0xAFB20018u};
static const uint32_t g_guard_b52b_OptionScreenPosition[4] = {0x27BDFFE8u, 0x30A500FFu, 0x10A0000Eu, 0xAFBF0010u};
static const uint32_t g_guard_b52b_OptionMinRacers[4] = {0x27BDFFD0u, 0xAFB50024u, 0x0080A821u, 0xAFB3001Cu};
static const uint32_t g_guard_b52b_OptionLaps[4] = {0x27BDFFD0u, 0xAFB50024u, 0x0080A821u, 0xAFB3001Cu};
static const uint32_t g_guard_b52b_SecretOptionsSyncEnter[4] = {0x27BDFFD8u, 0xAFB3001Cu, 0x00809821u, 0xAFB00010u};
static const uint32_t g_guard_b52b_MenuCbGoParent[4] = {0x8C830020u, 0x3C028009u, 0x03E00008u, 0xAC43F470u};
static const uint32_t g_guard_b52b_FrontendLanguageConfirm[4] = {0x27BDFFD8u, 0x2402FFFFu, 0xAFA20010u, 0x3C028006u};
static const uint32_t g_guard_b52b_FrontendSlotSelect[4] = {0x90A20004u, 0x3C038009u, 0x2442FFD4u, 0xA462F7F8u};
static const uint32_t g_guard_b52b_FrontendFreeScreens[4] = {0x3C028009u, 0x9042E260u, 0x27BDFFE0u, 0xAFBF0018u};
static const uint32_t g_guard_b52b_PositionScreenEnter[4] = {0x3C028006u, 0x24425A0Cu, 0x904303ACu, 0x904403ADu};
static const uint32_t g_guard_b52b_OptionOnOffRow[4] = {0x27BDFFE0u, 0x3C028006u, 0x00A61821u, 0x24425A0Cu};
static const uint32_t g_guard_b52b_OptionAutoJump[4] = {0x27BDFFE0u, 0x3C088006u, 0x25085A0Cu, 0x00A61821u};
static const uint32_t g_guard_b52b_OptionPowerUps[4] = {0x27BDFFE0u, 0x3C088006u, 0x25085A0Cu, 0x00A61821u};
static const uint32_t g_guard_b52b_SecretOptionsSyncFrame[4] = {0x27BDFFD8u, 0xAFB3001Cu, 0x00809821u, 0xAFB00010u};
static const uint32_t g_guard_b52b_SecretOptionRow[4] = {0x27BDFFE0u, 0x00A61021u, 0xAFBF0018u, 0x9042000Eu};
static const uint32_t g_guard_b52b_MenuCbEmptyA[4] = {0x03E00008u, 0x00000000u, 0x27BDFFC8u, 0xAFB40028u};
static const uint32_t g_guard_b52b_MenuCbEmptyB[4] = {0x03E00008u, 0x00000000u, 0x27BDFFE8u, 0x3C028009u};
static const uint32_t g_guard_b52b_ProfileListDrawStart[4] = {0x27BDFFE8u, 0x3C028009u, 0xAFBF0010u, 0x0C02243Du};
static const uint32_t g_guard_b52b_MenuCbEmptyC[4] = {0x03E00008u, 0x00000000u, 0x27BDFFE8u, 0x30A500FFu};
static const uint32_t g_guard_b52b_OptionsCancelRestore[4] = {0x27BDFFE8u, 0x30A500FFu, 0xAFBF0014u, 0x10A0001Eu};
static const uint32_t g_guard_b52b_OptionsBackupSave[4] = {0x3C038009u, 0x3C028006u, 0x24425A0Cu, 0x2467EA38u};
static const uint32_t g_guard_b52b_LanguageBackupSave[4] = {0x3C028006u, 0x8C435DB0u, 0x3C028009u, 0x03E00008u};
static const uint32_t g_guard_b52b_LanguageCancelRestore[4] = {0x27BDFFE8u, 0x30A500FFu, 0x10A00006u, 0xAFBF0010u};
static const uint32_t g_guard_b52b_SecretOptionsCancelRestore[4] = {0x27BDFFE8u, 0x30A500FFu, 0x10A00006u, 0xAFBF0010u};
static const uint32_t g_guard_b52b_GraphicsBackupSave[4] = {0x3C028006u, 0x90435DBAu, 0x3C028009u, 0x03E00008u};
static const uint32_t g_guard_b52b_GraphicsCancelRestore[4] = {0x27BDFFE8u, 0x30A500FFu, 0x10A00006u, 0xAFBF0010u};
static const uint32_t g_guard_b53a_FrontendBuildScreens[4] = {0x27BDFFB8u, 0x00002021u, 0x2405000Cu, 0x00803021u};
static const uint32_t g_guard_b53a_TimeTrialRecordsBuild[4] = {0x27BDFFE0u, 0x00002021u, 0x24050018u, 0x00803021u};
static const uint32_t g_guard_b53a_ProgressScreenBuild[4] = {0x27BDFFE0u, 0x00002021u, 0x24050019u, 0x00803021u};
static const uint32_t g_guard_b53a_CharStatsScreenBuild[4] = {0x27BDFFD8u, 0x00002021u, 0x2405001Au, 0x00803021u};
static const uint32_t g_guard_b53a_CharStatsDrawStart[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C02243Du, 0x00000000u};
static const uint32_t g_guard_b53a_ProgressScreenTitleDraw[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x8C840004u, 0x0C02253Fu};
static const uint32_t g_guard_b53a_ProgressBackRowDraw[4] = {0x27BDFFE0u, 0x3C028008u, 0x9442925Au, 0x30E700FFu};
static const uint32_t g_guard_b53a_TimeTrialRecordsEnter[4] = {0x3C038009u, 0x24020009u, 0x03E00008u, 0xA462F830u};
static const uint32_t g_guard_b53a_LoadGameScreenEnter[4] = {0x27BDFFE8u, 0x00001821u, 0x3C028009u, 0x2444E3ACu};
static const uint32_t g_guard_b53a_LoadAllRowDraw[4] = {0x27BDFFE0u, 0x240200D7u, 0x30E700FFu, 0xAFBF0018u};
static const uint32_t g_guard_b53a_LoadGameBackRowDraw[4] = {0x27BDFFE0u, 0x240200E1u, 0x30E700FFu, 0xAFBF0018u};
static const uint32_t g_guard_b53a_CardFormatYes[4] = {0x3C028009u, 0x8C44E298u, 0x3C028009u, 0xAC44F470u};
static const uint32_t g_guard_b53a_CardOverwriteYes[4] = {0x3C038009u, 0x24020001u, 0xA062F478u, 0x3C028009u};
static const uint32_t g_guard_b53a_CardSavePromptNo[4] = {0x3C038009u, 0x9462F808u, 0x00000000u, 0x24420001u};
static const uint32_t g_guard_b53a_CardMessageContinue[4] = {0x3C028009u, 0x8C830058u, 0x8C45E2B8u, 0x00000000u};
static const uint32_t g_guard_b53b_card_result[4] = {0x27BDFFE8u, 0x3C028009u, 0x3C038009u, 0x8C45E294u};
static const uint32_t g_guard_b53b_sjis[4] = {0x00001821u, 0x00602821u, 0x2482FFE0u, 0x304200FFu};
static const uint32_t g_guard_b53b_card_message[4] = {0x27BDFFE0u, 0xAFBF0018u, 0x0C014A5Du, 0x2404001Cu};
static const uint32_t g_guard_b53b_card_format[4] = {0x27BDFFE0u, 0xAFBF0018u, 0x0C014A5Du, 0x2404001Cu};
static const uint32_t g_guard_b53b_save_prompt[4] = {0x27BDFFD0u, 0xAFB20020u, 0x00809021u, 0x2404001Cu};
static const uint32_t g_guard_b53b_card_panel[4] = {0x27BDFFC8u, 0xAFB5002Cu, 0x3C158009u, 0xAFB40028u};
static const uint32_t g_guard_b53b_boot_card[4] = {0x27BDFFD0u, 0xAFBF002Cu, 0xAFB00028u, 0x3C058008u};
static const uint32_t g_guard_b53b_load_screen[4] = {0x27BDFFD0u, 0xAFB20020u, 0x00009021u, 0x24050010u};
static const uint32_t g_guard_b53b_load_row[4] = {0x27BDFFC0u, 0xAFB40030u, 0x00A0A021u, 0xAFBF0038u};
static const uint32_t g_guard_b53b_stats_row[4] = {0x27BDFFC8u, 0xAFB40028u, 0x0080A021u, 0xAFB20020u};
static const uint32_t g_guard_b53b_backdrop_bars[4] = {0x3C028009u, 0x9042E262u, 0x27BDFFD0u, 0xAFBF0028u};
static const uint32_t g_guard_b53b_code_text[4] = {0x27BDFFD8u, 0xAFB20018u, 0x00809021u, 0xAFB00010u};
static const uint32_t g_guard_b53b_record_panel[4] = {0x27BDFFB0u, 0xAFB00030u, 0x00808021u, 0xAFBF004Cu};
static const uint32_t g_guard_b53b_records_draw[4] = {0x27BDFFB8u, 0x24050010u, 0xAFBF0044u, 0xAFB20040u};
static const uint32_t g_guard_b53b_records_update[4] = {0x27BDFFD8u, 0x24040009u, 0x3405FFFFu, 0xAFBF0024u};
static const uint32_t g_guard_b53b_progress_board[4] = {0x27BDFFB8u, 0xAFB1002Cu, 0x00008821u, 0xAFBF0044u};
static const uint32_t g_guard_b53b_progress_row[4] = {0x27BDFF90u, 0xAFB20050u, 0x00809021u, 0x3C028008u};
static const uint32_t g_guard_b53b_portrait[4] = {0x27BDFFD8u, 0xAFB1001Cu, 0x00A08821u, 0x30E700FFu};
static const uint32_t g_guard_b54a_state0[4] = {0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0xAFB10014u};
static const uint32_t g_guard_b54a_state1[4] = {0x27BDFFE8u, 0x00003021u, 0xAFBF0010u, 0x0C014CA8u};
static const uint32_t g_guard_b54a_stop2[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C00AF6Bu, 0x00000000u};
static const uint32_t g_guard_b54a_stop3[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C00AF6Bu, 0x00000000u};
static const uint32_t g_guard_b54a_set_depth[4] = {0x03E00008u, 0xAC85002Cu, 0x3C038008u, 0x8C626210u};
static const uint32_t g_guard_b54a_set_current[4] = {0x3C038008u, 0x8C626210u, 0x03E00008u, 0xAC646210u};
static const uint32_t g_guard_b54a_vlc_all[4] = {0x27BDFFE8u, 0xAFBF0014u, 0x0C021676u, 0xAFB00010u};
static const uint32_t g_guard_b54a_frame_range[4] = {0x27BDFFE8u, 0x00801021u, 0x3C038008u, 0x24040001u};
static const uint32_t g_guard_b54c_state0[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0x3C048007u};
static const uint32_t g_guard_b54c_state1[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C014D50u, 0x00000000u};
static const uint32_t g_guard_b54c_state1_exit[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C00AF3Fu, 0x00000000u};
static const uint32_t g_guard_b54c_ending_text[4] = {0x27BDFFA0u, 0xAFB50054u, 0x0080A821u, 0xAFB60058u};
static const uint32_t g_guard_b54c_stop[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C00AF6Bu, 0x00000000u};
static const uint32_t g_guard_b54c_set_depth[4] = {0x03E00008u, 0xAC85002Cu, 0x3C038009u, 0x8C628D18u};
static const uint32_t g_guard_b54c_set_current[4] = {0x3C038009u, 0x8C628D18u, 0x03E00008u, 0xAC648D18u};
static const uint32_t g_guard_b54c_vlc_all[4] = {0x27BDFFE8u, 0xAFBF0014u, 0x0C022138u, 0xAFB00010u};
static const uint32_t g_guard_b54c_frame_range[4] = {0x27BDFFE8u, 0x00801021u, 0x3C038009u, 0x24040001u};
static const uint32_t g_guard_b54b_word_wrap[4] = {0xA0A00000u, 0x80830000u, 0x24020020u, 0x14620008u};
static const uint32_t g_guard_b54b_page_count[4] = {0x27BDFFB0u, 0x00042400u, 0x00041C03u, 0xAFBF0048u};
static const uint32_t g_guard_b54b_button_icon[4] = {0x27BDFFD8u, 0xAFBF0020u, 0x30E700FFu, 0x10E00003u};
static const uint32_t g_guard_b54b_mng_index[4] = {0x10A0000Cu, 0x00003821u, 0x3C028009u, 0x24481018u};
static const uint32_t g_guard_b54b_cursor_sound[4] = {0x27BDFFD8u, 0x3C046666u, 0x3C028006u, 0x90425DB5u};
static const uint32_t g_guard_b54b_letter_page[4] = {0x27BDFFB8u, 0x3C038008u, 0x2463924Cu, 0xAFBF0040u};
static const uint32_t g_guard_b54b_entry_panel[4] = {0x27BDFF88u, 0x240400EBu, 0xAFBF0074u, 0xAFBE0070u};
static const uint32_t g_guard_b54b_portrait[4] = {0x27BDFF10u, 0xAFBF00E8u, 0xAFB700E4u, 0xAFB600E0u};
static const uint32_t g_guard_b54b_draw[4] = {0x27BDFFC8u, 0x3C028008u, 0x2442924Cu, 0xAFBF0034u};
static const uint32_t g_guard_b54b_input[4] = {0x3C028009u, 0x80420C16u, 0x27BDFFD0u, 0xAFB10024u};
static const uint32_t g_guard_b54b_setup[4] = {0x27BDFFC8u, 0x3C048007u, 0x24848A80u, 0xAFB3002Cu};
static const uint32_t g_guard_b55a_sound_move[4] = {0x27BDFFD8u, 0x2402FFFFu, 0xAFA20010u, 0x3C028006u};
static const uint32_t g_guard_b55a_sound_value[4] = {0x27BDFFD8u, 0x2402FFFFu, 0xAFA20010u, 0x3C028006u};
static const uint32_t g_guard_b55a_sound_confirm[4] = {0x27BDFFD8u, 0x2402FFFFu, 0xAFA20010u, 0x3C028006u};
static const uint32_t g_guard_b55a_sound_back[4] = {0x27BDFFD8u, 0x2402FFFFu, 0xAFA20010u, 0x3C028006u};
static const uint32_t g_guard_b55a_bonus_round[4] = {0x27BDFFE0u, 0xAFB10014u, 0x3C11800Cu, 0x8E2452B0u};
static const uint32_t g_guard_b55a_rank_medal[4] = {0x27BDFFD0u, 0x3C028006u, 0x24425A0Cu, 0x00042400u};
static const uint32_t g_guard_b55a_team_medal[4] = {0x27BDFFC8u, 0x3C028006u, 0x24425A0Cu, 0xAFB00018u};
static const uint32_t g_guard_b55a_title_bar[4] = {0x27BDFFC0u, 0xAFB50034u, 0x0080A821u, 0x02A03021u};
static const uint32_t g_guard_b55a_portrait[4] = {0x27BDFFC0u, 0xAFBF003Cu, 0xAFB40038u, 0xAFB30034u};
static const uint32_t g_guard_b55a_wins_player[4] = {0x27BDFFB0u, 0xAFB1002Cu, 0x00808821u, 0x00002021u};
static const uint32_t g_guard_b55a_wins_team[4] = {0x27BDFFB0u, 0xAFB00028u, 0x00808021u, 0x00002021u};
static const uint32_t g_guard_b55a_player_row[4] = {0x27BDFFD8u, 0x00801821u, 0x00031400u, 0xAFB1001Cu};
static const uint32_t g_guard_b55a_team_row[4] = {0x27BDFFC0u, 0xAFB30034u, 0x00809821u, 0xAFBF0038u};
static const uint32_t g_guard_b55a_item_draw[4] = {0x27BDFFC8u, 0xAFB00018u, 0x00808021u, 0xAFB5002Cu};
static const uint32_t g_guard_b55a_zoom[4] = {0x27BDFFB0u, 0xAFB30044u, 0x00809821u, 0x24040001u};
static const uint32_t g_guard_b55a_lives_panel[4] = {0x27BDFFC0u, 0x00002021u, 0xAFBF0038u, 0xAFB70034u};
static const uint32_t g_guard_b55a_table_draw[4] = {0x27BDFFC8u, 0x24040001u, 0xAFBF0034u, 0xAFB60030u};
static const uint32_t g_guard_b55a_menu_build[4] = {0x27BDFFC8u, 0x00002021u, 0x24050020u, 0x00803021u};
static const uint32_t g_guard_b55a_store_records[4] = {0x27BDFFD8u, 0x27A40010u, 0x00002821u, 0xAFBF0020u};
static const uint32_t g_guard_b55a_decide[4] = {0x27BDFFE0u, 0x00002021u, 0xAFBF001Cu, 0xAFB20018u};
static const uint32_t g_guard_b55b_picture_list_set[4] = {0x3C028009u, 0xAC4484C0u, 0x24030028u, 0x8C820000u};
static const uint32_t g_guard_b55b_style_sound2[4] = {0x27BDFFD8u, 0x2402FFFFu, 0xAFA20010u, 0x3C028006u};
static const uint32_t g_guard_b55b_style_sound3[4] = {0x27BDFFD8u, 0x2402FFFFu, 0xAFA20010u, 0x3C028006u};
static const uint32_t g_guard_b55b_start[4] = {0x27BDFFD8u, 0x2402FFFFu, 0xAFB00020u, 0x3C108006u};
static const uint32_t g_guard_b55b_draw_entry[4] = {0x27BDFFE0u, 0xAFBF0018u, 0xAFB10014u, 0x0C00EDF8u};
static const uint32_t g_guard_b55b_button_bar[4] = {0x27BDFFD8u, 0xAFB10014u, 0x00808821u, 0xAFB3001Cu};
static const uint32_t g_guard_b55b_wins_screen[4] = {0x27BDFFD8u, 0xAFB20020u, 0x00809021u, 0x27A40010u};
static const uint32_t g_guard_b55b_quit_icons[4] = {0x27BDFFD0u, 0xAFB40028u, 0x00C0A021u, 0xAFB00018u};
static const uint32_t g_guard_b55b_button[4] = {0x27BDFFD0u, 0xAFB20020u, 0x00809021u, 0xAFB30024u};
static const uint32_t g_guard_b55b_title_banner[4] = {0x27BDFFC0u, 0xAFB40030u, 0x0080A021u, 0xAFB50034u};
static const uint32_t g_guard_b55b_wins_pips[4] = {0x27BDFFC0u, 0xAFB00020u, 0x00808021u, 0x00A04021u};
static const uint32_t g_guard_b55b_player_rows[4] = {0x27BDFFC0u, 0x30830001u, 0x00031040u, 0x00431021u};
static const uint32_t g_guard_b55b_panel_frame[4] = {0x27BDFFC8u, 0xAFB00020u, 0x00808021u, 0xAFB10024u};
static const uint32_t g_guard_b55b_wins_row[4] = {0x27BDFFD8u, 0x00A01021u, 0x00C01821u, 0x30E700FFu};
static const uint32_t g_guard_b55b_winner[4] = {0x27BDFFB8u, 0xAFB20028u, 0x00009021u, 0x3C028006u};
static const uint32_t g_guard_b56a_state_draw0[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C031F37u, 0x00002021u};
static const uint32_t g_guard_b56a_state_draw1[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C031F37u, 0x24040001u};
static const uint32_t g_guard_b56a_state_draw2[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C031F37u, 0x24040001u};
static const uint32_t g_guard_b56a_state_draw3[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C031F37u, 0x24040001u};
static const uint32_t g_guard_b56a_state_draw4[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C031F37u, 0x00002021u};
static const uint32_t g_guard_b56a_state_draw5[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C031F37u, 0x00002021u};
static const uint32_t g_guard_b56a_state_draw6[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C031F37u, 0x00002021u};
static const uint32_t g_guard_b56a_state3[4] = {0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0xAFB10014u};
static const uint32_t g_guard_b56a_state4[4] = {0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0xAFB10014u};
static const uint32_t g_guard_b56a_state5[4] = {0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0xAFB10014u};
static const uint32_t g_guard_b56a_markers_chunk[4] = {0x3C02800Du, 0xAC448770u, 0x00051080u, 0x00451021u};
static const uint32_t g_guard_b56a_camera_zones_chunk[4] = {0x27BDFFE0u, 0xAFB10014u, 0x00808821u, 0xAFB00010u};
static const uint32_t g_guard_b56a_scene_update[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C009C7Cu, 0x24040001u};
static const uint32_t g_guard_b56a_exit[4] = {0x27BDFFE0u, 0xAFB10014u, 0x3C11800Du, 0x922285F0u};
static const uint32_t g_guard_b56a_ai_deadlines[4] = {0x27BDFFE0u, 0xAFB20018u, 0x00009021u, 0x3C02800Du};
static const uint32_t g_guard_b56a_ai_hurry[4] = {0x27BDFFD8u, 0x3C028006u, 0x8C435A10u, 0x00002021u};
static const uint32_t g_guard_b56a_loading_bar[4] = {0x27BDFFD8u, 0xAFB00018u, 0x00A08021u, 0xAFB20020u};
static const uint32_t g_guard_b56a_msg_line[4] = {0x27BDFFD8u, 0xAFB1001Cu, 0x00808821u, 0x30A500FFu};
static const uint32_t g_guard_b56a_msg_first_line[4] = {0x27BDFFD0u, 0xAFB40028u, 0x00A0A021u, 0xAFB30024u};
static const uint32_t g_guard_b56a_msg_frame[4] = {0x27BDFFC0u, 0xAFB50034u, 0x0080A821u, 0x3C028008u};
static const uint32_t g_guard_b56a_controller_prompt[4] = {0x27BDFFE0u, 0xAFB20018u, 0x3C12800Du, 0x96448788u};
static const uint32_t g_guard_b56a_title_bar[4] = {0x27BDFFA0u, 0xAFB60058u, 0x0080B021u, 0xAFBF005Cu};
static const uint32_t g_guard_b56a_draw_scene[4] = {0x27BDFFC8u, 0xAFB3002Cu, 0x3C13800Du, 0x8E628788u};
static const uint32_t g_guard_b56a_voice3[4] = {0x27BDFFC8u, 0xAFB40030u, 0xAFB3002Cu, 0x00A09821u};
static const uint32_t g_guard_b56a_footstep[4] = {0x3C028007u, 0x8C4282C4u, 0x27BDFFD0u, 0xAFB10024u};
static const uint32_t g_guard_b56a_racer_place[4] = {0x27BDFFD0u, 0xAFB50024u, 0x00A0A821u, 0xAFBF002Cu};
static const uint32_t g_guard_b56a_stage_reset[4] = {0x27BDFFE8u, 0x00002021u, 0x3C05800Du, 0x3C028006u};
static const uint32_t g_guard_b56a_load_weights[4] = {0x27BDFFD0u, 0xAFB10014u, 0x00008821u, 0xAFB00010u};
static const uint32_t g_guard_b56b_quad_g4[4] = {0x3C0A8007u, 0x3C028008u, 0x244B924Cu, 0x8D438AFCu};
static const uint32_t g_guard_b56b_drift_init[4] = {0x27BDFFD0u, 0xAFB40020u, 0x0000A021u, 0x3C028001u};
static const uint32_t g_guard_b56b_drift_draw[4] = {0x27BDFFC0u, 0xAFB00038u, 0x00808021u, 0xAFBF003Cu};
static const uint32_t g_guard_b56b_cell_panel[4] = {0x27BDFFE8u, 0x84880004u, 0x8C870088u, 0x2402008Fu};
static const uint32_t g_guard_b56b_cell_ring[4] = {0x27BDFF98u, 0xAFBE0060u, 0x0080F021u, 0x3C02800Du};
static const uint32_t g_guard_b56b_layout[4] = {0x27BDFFC8u, 0xAFBE0030u, 0x0080F021u, 0x2BC20004u};
static const uint32_t g_guard_b56b_backdrop[4] = {0x27BDFE58u, 0xAFB7019Cu, 0x0080B821u, 0xAFB3018Cu};
static const uint32_t g_guard_b56b_world_pass[4] = {0x3C028007u, 0x8C4382C8u, 0x27BDFFB8u, 0xAFBF0040u};
static const uint32_t g_guard_b56b_scene_draw[4] = {0x27BDFF40u, 0xAFBE00B8u, 0x00A0F021u, 0xAFB700B4u};
static const uint32_t g_guard_b57a_tilt[4] = {0x27BDFF98u, 0xAFB40060u, 0x0080A021u, 0xAFB10054u};
static const uint32_t g_guard_b57a_pose[4] = {0x27BDFFB8u, 0xAFB40040u, 0x0080A021u, 0xAFB20038u};
static const uint32_t g_guard_b57a_input[4] = {0x27BDFFC8u, 0xAFB00020u, 0x3C10800Du, 0x92028774u};
static const uint32_t g_guard_b57a_hold[4] = {0x27BDFFC0u, 0xAFB50034u, 0x0080A821u, 0x3C028006u};
static const uint32_t g_guard_b57a_control[4] = {0x27BDFFC0u, 0xAFB50034u, 0x0080A821u, 0xAFB20028u};
static const uint32_t g_guard_b57b_walk_in_end[4] = {0x3C028006u, 0x8C425A10u, 0x27BDFFA0u, 0xAFB20048u};
static const uint32_t g_guard_b57b_walk_in[4] = {0x27BDFF68u, 0x3C04800Du, 0x248486BCu, 0xAFBF0094u};
static const uint32_t g_guard_b57b_final[4] = {0x27BDFF70u, 0xAFB40078u, 0x0000A021u, 0x3C050002u};
static const uint32_t g_guard_b58a_rect_step[4] = {0x00804821u, 0x95220000u, 0x95230002u, 0x00000000u};
static const uint32_t g_guard_b58a_sparks_draw[4] = {0x27BDFFD0u, 0x3C038009u, 0x3C028009u, 0xAFB20020u};
static const uint32_t g_guard_b58a_panel_wobble[4] = {0x00801821u, 0x30620001u, 0x10400010u, 0x00602821u};
static const uint32_t g_guard_b58a_panel_frame[4] = {0x27BDFFA8u, 0x00A06021u, 0x00C06821u, 0xAFBF0054u};
static const uint32_t g_guard_b58a_draw_cell[4] = {0x27BDFFB0u, 0x00804821u, 0x00005021u, 0x3C028009u};
static const uint32_t g_guard_b58a_mode_title[4] = {0x27BDFFC0u, 0xAFB50034u, 0x0080A821u, 0xAFB40030u};
static const uint32_t g_guard_b58a_hint_confirm[4] = {0x27BDFFD0u, 0xAFB40028u, 0x00C0A021u, 0xAFB00018u};
static const uint32_t g_guard_b58a_hint_quit[4] = {0x27BDFFD0u, 0xAFB40028u, 0x00C0A021u, 0xAFB00018u};
static const uint32_t g_guard_b58a_draw_hint[4] = {0x27BDFFD0u, 0xAFB1001Cu, 0x00808821u, 0xAFB20020u};
static const uint32_t g_guard_b58a_hint_applies[4] = {0x27BDFFE0u, 0xAFB00010u, 0x00008021u, 0x00042400u};
static const uint32_t g_guard_b58a_hint_cycle[4] = {0x27BDFFD8u, 0xAFB3001Cu, 0x00809821u, 0xAFB40020u};
static const uint32_t g_guard_b58a_team_screen[4] = {0x27BDFFC8u, 0xAFB20020u, 0x00009021u, 0xAFB40028u};
static const uint32_t g_guard_b58a_build_available[4] = {0x27BDFFC8u, 0xAFB00028u, 0x00008021u, 0x3C028009u};
static const uint32_t g_guard_b58a_draw_grid[4] = {0x27BDFFC0u, 0xAFBF003Cu, 0xAFBE0038u, 0xAFB70034u};
static const uint32_t g_guard_b58a_draw_frame[4] = {0x27BDFFC0u, 0x3C028009u, 0x8443C398u, 0x24020001u};
static const uint32_t g_guard_b58b_set_panel_rects[4] = {0x3C068009u, 0x24C6C3A0u, 0x00042400u, 0x00042403u};
static const uint32_t g_guard_b58b_team_confirm[4] = {0x27BDFFD8u, 0x3C028006u, 0x24445A0Cu, 0x00061040u};
static const uint32_t g_guard_b58b_count_humans[4] = {0x27BDFFE0u, 0x3C028006u, 0x24475A0Cu, 0x3C028009u};
static const uint32_t g_guard_b58b_level_badge[4] = {0x27BDFFC8u, 0x3C028006u, 0x24485A0Cu, 0xAFBF0030u};
static const uint32_t g_guard_b58b_char_banner[4] = {0x27BDFFE0u, 0x3C028009u, 0x8442C398u, 0x00803821u};
static const uint32_t g_guard_b58b_pad_icon[4] = {0x27BDFFC8u, 0x00802821u, 0xAFB00018u, 0x00008021u};
static const uint32_t g_guard_b58b_player_frame[4] = {0x27BDFFD0u, 0xAFB20028u, 0x00809021u, 0x3C028006u};
static const uint32_t g_guard_b58b_port_label[4] = {0x27BDFFC0u, 0x00801021u, 0xAFB00020u, 0x00028400u};
static const uint32_t g_guard_b58b_prompt_box[4] = {0x27BDFFC8u, 0xAFB00020u, 0x00808021u, 0xAFB20028u};
static const uint32_t g_guard_b58b_prompt_panel[4] = {0x27BDFFD0u, 0xAFB3001Cu, 0x00809821u, 0xAFB20018u};
static const uint32_t g_guard_b58b_team_cursor[4] = {0x27BDFFB8u, 0xAFB40038u, 0x00C0A021u, 0x3C028006u};
static const uint32_t g_guard_b58b_cursor[4] = {0x27BDFFC8u, 0xAFB20028u, 0x00C09021u, 0x3C038006u};
static const uint32_t g_guard_b58b_prompt_common[4] = {0x27BDFFB8u, 0xAFB40038u, 0x0080A021u, 0xAFB5003Cu};
static const uint32_t g_guard_b59a_team_to_id[4] = {0x3C028009u, 0x8443C398u, 0x00000000u, 0x18600026u};
static const uint32_t g_guard_b59a_split_on_select[4] = {0x27BDFFD8u, 0xAFB00020u, 0x00808021u, 0x3C028009u};
static const uint32_t g_guard_b59a_assign_ids[4] = {0x27BDFFD8u, 0x27A40010u, 0x00002821u, 0xAFBF0020u};
static const uint32_t g_guard_b59a_join_on_start[4] = {0x3C028006u, 0x8C425A10u, 0x27BDFFD0u, 0xAFB10024u};
static const uint32_t g_guard_b59a_update_team[4] = {0x27BDFFD0u, 0xAFBF002Cu, 0xAFB20028u, 0xAFB10024u};
static const uint32_t g_guard_b59a_update_char[4] = {0x27BDFFC8u, 0x3C028009u, 0xAFB10024u, 0x9451B5B2u};
static const uint32_t g_guard_b59b_step_back[4] = {0x27BDFFC8u, 0xAFB00020u, 0x00808021u, 0x3C048009u};
static const uint32_t g_guard_b59b_time_trial[4] = {0x27BDFFC8u, 0xAFB40030u, 0x00A0A021u, 0xAFB3002Cu};
static const uint32_t g_guard_b59b_quit_menu[4] = {0x27BDFFC8u, 0xAFB20028u, 0x00A09021u, 0xAFB00020u};
static const uint32_t g_guard_b59b_another_player[4] = {0x27BDFFB8u, 0xAFB3002Cu, 0x00809821u, 0xAFB50034u};
static const uint32_t g_guard_b59b_split[4] = {0x27BDFFB8u, 0xAFB3002Cu, 0x00809821u, 0xAFBE0040u};
static const uint32_t g_guard_b60a_row_tint[4] = {0x00041400u, 0x00021403u, 0x24030020u, 0x14430002u};
static const uint32_t g_guard_b60a_grid_cell[4] = {0x3C068009u, 0x3C098009u, 0x8CC807D0u, 0x8D2307CCu};
static const uint32_t g_guard_b60a_mice_easy_cell[4] = {0x27BDFFD8u, 0x24020193u, 0xAFA20010u, 0x240200AFu};
static const uint32_t g_guard_b60a_tournament_draw[4] = {0x27BDFFE0u, 0x2404002Bu, 0xAFBF001Cu, 0x0C014A5Du};
static const uint32_t g_guard_b60a_panels_draw[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C010E52u, 0x00000000u};
static const uint32_t g_guard_b60a_slide_rect_frame[4] = {0x27BDFFE0u, 0xAFB10014u, 0x00808821u, 0x3C02800Au};
static const uint32_t g_guard_b60a_spin_sprite[4] = {0x27BDFFB8u, 0xAFB20040u, 0x00809021u, 0xAFB00038u};
static const uint32_t g_guard_b60a_confirm_icons[4] = {0x27BDFFD0u, 0xAFB40028u, 0x00C0A021u, 0xAFB00018u};
static const uint32_t g_guard_b60a_quit_icons[4] = {0x27BDFFD0u, 0xAFB40028u, 0x00C0A021u, 0xAFB00018u};
static const uint32_t g_guard_b60a_hint_bar[4] = {0x27BDFFD0u, 0xAFB1001Cu, 0x00808821u, 0xAFB30024u};
static const uint32_t g_guard_b60a_hint_animate[4] = {0x27BDFFE0u, 0xAFB10014u, 0x00808821u, 0xAFB00010u};
static const uint32_t g_guard_b60a_bottom_bar[4] = {0x27BDFFD0u, 0x3C058009u, 0x24A500C0u, 0xAFBF002Cu};
static const uint32_t g_guard_b60a_title_banner[4] = {0x27BDFFC0u, 0xAFB50034u, 0x0080A821u, 0x3C078009u};
static const uint32_t g_guard_b60a_info_frame[4] = {0x27BDFFC0u, 0xAFB1002Cu, 0xAFBF003Cu, 0xAFB40038u};
static const uint32_t g_guard_b60b_noop[4] = {0x03E00008u, 0x00000000u, 0x27BDFFE0u, 0xAFB10014u};
static const uint32_t g_guard_b60b_style_sound0[4] = {0x27BDFFD8u, 0x2402FFFFu, 0xAFA20010u, 0x3C028006u};
static const uint32_t g_guard_b60b_style_sound1[4] = {0x27BDFFD8u, 0x2402FFFFu, 0xAFA20010u, 0x3C028006u};
static const uint32_t g_guard_b60b_style_sound2[4] = {0x27BDFFD8u, 0x2402FFFFu, 0xAFA20010u, 0x3C028006u};
static const uint32_t g_guard_b60b_style_sound3[4] = {0x27BDFFD8u, 0x2402FFFFu, 0xAFA20010u, 0x3C028006u};
static const uint32_t g_guard_b60b_open_tournament[4] = {0x27BDFFD8u, 0x2402FFFFu, 0x3C048006u, 0x24845A0Cu};
static const uint32_t g_guard_b60b_outline_list_set[4] = {0x3C028009u, 0xAC440788u, 0x3C028009u, 0xAC45078Cu};
static const uint32_t g_guard_b60b_picture_list_set[4] = {0x3C028009u, 0xAC44079Cu, 0x24030028u, 0x8C820000u};
static const uint32_t g_guard_b60b_circuit_picture_load[4] = {0x27BDFFE0u, 0x3C028009u, 0xAFB10014u, 0x8C510788u};
static const uint32_t g_guard_b60b_box_rect_set[4] = {0x3C09800Au, 0x252928A0u, 0x00042400u, 0x00042403u};
static const uint32_t g_guard_b60b_panels_settled[4] = {0x27BDFFE8u, 0xAFB00010u, 0xAFBF0014u, 0x0C00D067u};
static const uint32_t g_guard_b60b_select_panel_player[4] = {0x00803021u, 0x3C028006u, 0x24425A0Cu, 0x00402821u};
static const uint32_t g_guard_b60b_destroy_screens[4] = {0x27BDFFE0u, 0xAFB10014u, 0x00008821u, 0x3C028009u};
static const uint32_t g_guard_b60b_cursor_to_circuit[4] = {0x27BDFFE8u, 0x00802821u, 0x30A2FFFFu, 0x2C420025u};
static const uint32_t g_guard_b60b_init_panels[4] = {0x27BDFFE0u, 0x27A40010u, 0x00002821u, 0x24060008u};
static const uint32_t g_guard_b60b_character_allowed[4] = {0x27BDFFD0u, 0xAFB10024u, 0x00808821u, 0xAFB00020u};
static const uint32_t g_guard_b60b_panel_slide[4] = {0x00003021u, 0x3C02800Au, 0x244430A0u, 0x00061400u};
static const uint32_t g_guard_b60b_rect_tween[4] = {0x00804821u, 0x95220000u, 0x95230002u, 0x00000000u};
static const uint32_t g_guard_b61a_tournament_entry[4] = {0x3C02800Au, 0x944230A0u, 0x27BDFFD0u, 0xAFBF0028u};
static const uint32_t g_guard_b61a_tournament_list[4] = {0x27BDFFC8u, 0xAFB1001Cu, 0x00008821u, 0x24060032u};
static const uint32_t g_guard_b61a_screen_links[4] = {0x27BDFFC8u, 0xAFBF0034u, 0xAFB20030u, 0xAFB1002Cu};
static const uint32_t g_guard_b61a_tournament_cell[4] = {0x27BDFFA0u, 0xAFB30054u, 0x00A09821u, 0xAFB1004Cu};
static const uint32_t g_guard_b61a_cell_badge_zoom[4] = {0x27BDFFA0u, 0x00804021u, 0xAFB1004Cu, 0x24110074u};
static const uint32_t g_guard_b61a_panel_frame[4] = {0x27BDFFC0u, 0x3C028009u, 0x244700C0u, 0x3C03800Au};
static const uint32_t g_guard_b61a_completion_glow[4] = {0x27BDFFB8u, 0x3C048009u, 0x908300E8u, 0x248500E8u};
static const uint32_t g_guard_b61a_circuit_info[4] = {0x27BDFFB0u, 0xAFBF0048u, 0xAFB30044u, 0xAFB20040u};
static const uint32_t g_guard_b61a_draw_cell[4] = {0x27BDFFA8u, 0xAFBE0050u, 0x00E0F021u, 0xAFB20038u};
static const uint32_t g_guard_b61b_unlock_picture_load[4] = {0x3C028009u, 0x3C038009u, 0x8C420878u, 0x846308C8u};
static const uint32_t g_guard_b61b_picture_decode[4] = {0x27BDFFD0u, 0xAFB50024u, 0x0080A821u, 0xAFB10014u};
static const uint32_t g_guard_b61b_prize_header_draw[4] = {0x27BDFFC0u, 0xAFB50034u, 0x0080A821u, 0x00051040u};
static const uint32_t g_guard_b61b_wins_digits_draw[4] = {0x27BDFFD0u, 0xAFB00018u, 0x3C108008u, 0xAFB1001Cu};
static const uint32_t g_guard_b61b_panel_screen_draw[4] = {0x27BDFFC0u, 0xAFB30034u, 0x3C138009u, 0x866207D4u};
static const uint32_t g_guard_b61b_panel_boxes_draw[4] = {0x27BDFFC8u, 0xAFB00018u, 0x3C108009u, 0x24050010u};
static const uint32_t g_guard_b61b_result_frame_draw[4] = {0x27BDFFC0u, 0x3C028006u, 0xAFB60038u, 0x3C168009u};
static const uint32_t g_guard_b61b_change_character[4] = {0x27BDFFB8u, 0xAFB50034u, 0xAFB20028u, 0x3C128009u};
static const uint32_t g_guard_b61b_panel_item_draw[4] = {0x27BDFFC0u, 0xAFB40030u, 0x00A0A021u, 0xAFB20028u};
static const uint32_t g_guard_b61b_time_digits_draw[4] = {0x27BDFFD8u, 0x3C038006u, 0x3C028009u, 0x844407D4u};
static const uint32_t g_guard_b62a_result_screen[4] = {0x27BDFFC0u, 0xAFBF0038u, 0xAFB30034u, 0xAFB20030u};
static const uint32_t g_guard_b62a_challenge_result[4] = {0x27BDFFB0u, 0x27A40020u, 0x3C028008u, 0xAFBF0048u};
static const uint32_t g_guard_b62a_level_up_banner[4] = {0x27BDFFA0u, 0xAFB30054u, 0x3C138009u, 0xAFB1004Cu};
static const uint32_t g_guard_b62b_build_screens[4] = {0x27BDFFC8u, 0xAFB30024u, 0x00009821u, 0x3C028009u};
static const uint32_t g_guard_b62b_unlock_announce_draw[4] = {0x27BDFFA0u, 0xAFB40048u, 0x0080A021u, 0x240400E9u};
static const uint32_t g_guard_b62b_circuit_outline_draw[4] = {0x27BDFED0u, 0x3C078001u, 0x3C028009u, 0x844307A0u};
static const uint32_t g_guard_b63a_panel_draw[4] = {0x3C028006u, 0x8C425A10u, 0x27BDFFE8u, 0x00021242u};
static const uint32_t g_guard_b63a_commit[4] = {0x3C028006u, 0x8C425A10u, 0x27BDFFE8u, 0xAFBF0014u};
static const uint32_t g_guard_b63a_rank_teams[4] = {0x00002821u, 0x3C028006u, 0x24435A0Cu, 0x8C620004u};
static const uint32_t g_guard_b63a_row_slots_fill[4] = {0x00042400u, 0x00042403u, 0x28820007u, 0x14400020u};
static const uint32_t g_guard_b63b_grid_side_circuit_draw[4] = {0x27BDFFC0u, 0xAFB40030u, 0x0080A021u, 0x3C038009u};
static const uint32_t g_guard_b63b_challenge_grid_build[4] = {0x27BDFFD0u, 0xAFB10014u, 0x00008821u, 0x2405FFFEu};
static const uint32_t g_guard_b63c_style_sound0[4] = {0x27BDFFD8u, 0x2402FFFFu, 0xAFA20010u, 0x3C028006u};
static const uint32_t g_guard_b63c_style_sound1[4] = {0x27BDFFD8u, 0x2402FFFFu, 0xAFA20010u, 0x3C028006u};
static const uint32_t g_guard_b63c_picture_decode[4] = {0x27BDFFD0u, 0xAFB50024u, 0x0080A821u, 0xAFB10014u};
static const uint32_t g_guard_b63c_progress_draw[4] = {0x3C028009u, 0x904284B9u, 0x27BDFFB8u, 0xAFB5003Cu};
static const uint32_t g_guard_b64a_blast_victim_tint_draw[4] = {0x03E00008u, 0x00000000u, 0x27BDFFE8u, 0xAFBF0010u};
static const uint32_t g_guard_b64a_state34_fx_draw[4] = {0x03E00008u, 0x00000000u, 0x27BDFFD0u, 0xAFB00028u};
static const uint32_t g_guard_b64a_effect64_end[4] = {0x03E00008u, 0x00000000u, 0x03E00008u, 0x00000000u};
static const uint32_t g_guard_b64a_effect66_start[4] = {0x03E00008u, 0x00000000u, 0x03E00008u, 0x00000000u};
static const uint32_t g_guard_b64a_effect66_update[4] = {0x03E00008u, 0x00000000u, 0x03E00008u, 0x00000000u};
static const uint32_t g_guard_b64a_effect66_end[4] = {0x03E00008u, 0x00000000u, 0x03E00008u, 0x00000000u};
static const uint32_t g_guard_b64a_effect66_draw[4] = {0x03E00008u, 0x00000000u, 0x27BDFFE0u, 0xAFB20018u};
static const uint32_t g_guard_b64a_obj_kind22_tick[4] = {0x03E00008u, 0x00000000u, 0x27BDFFC0u, 0x3C028006u};
static const uint32_t g_guard_b64a_obj_create_kind51[4] = {0x03E00008u, 0x24820004u, 0x03E00008u, 0x00000000u};
static const uint32_t g_guard_b64a_race_obj_type3_slot0[4] = {0x03E00008u, 0xA4800068u, 0x03E00008u, 0x00000000u};
static const uint32_t g_guard_b64a_race_obj_type4_slot0[4] = {0x03E00008u, 0x00000000u, 0x27BDFFB8u, 0xAFB3003Cu};
static const uint32_t g_guard_b64a_race_obj_type5_slot0[4] = {0x03E00008u, 0xAC80004Cu, 0x03E00008u, 0x00000000u};
static const uint32_t g_guard_b64a_race_obj_type5_slot8[4] = {0x03E00008u, 0x00000000u, 0x27BDFFE8u, 0xAFB00010u};
static const uint32_t g_guard_b64a_race_obj_type6_slot0[4] = {0x03E00008u, 0xAC80004Cu, 0x27BDFFE0u, 0xAFB10014u};
static const uint32_t g_guard_b64a_race_obj_type6_slot8[4] = {0x03E00008u, 0x00000000u, 0x27BDFFE8u, 0xAFB00010u};
static const uint32_t g_guard_b64a_effect_draw_nop0[4] = {0x03E00008u, 0x00000000u, 0x27BDFFE8u, 0xAFB00010u};
static const uint32_t g_guard_b64a_effect_draw_nop1[4] = {0x03E00008u, 0x00000000u, 0x27BDFFE8u, 0xAFB00010u};
static const uint32_t g_guard_b64a_effect_draw_nop12[4] = {0x03E00008u, 0x00000000u, 0x27BDFFE8u, 0xAFB00010u};
static const uint32_t g_guard_b64a_effect_end_nop10[4] = {0x03E00008u, 0x00000000u, 0x27BDFFE0u, 0xAFB00010u};
static const uint32_t g_guard_b64a_effect_end_nop14[4] = {0x03E00008u, 0x00000000u, 0x27BDFFE8u, 0xAFB00010u};
static const uint32_t g_guard_b64a_race_scene_stub[4] = {0x03E00008u, 0x00000000u, 0x27BDFFE0u, 0xAFBF0018u};
static const uint32_t g_guard_b64a_obj_kind1_reset[4] = {0x03E00008u, 0x00000000u, 0x00000000u, 0x27BDFFE0u};
static const uint32_t g_guard_b64a_obj_kind36_reset[4] = {0x03E00008u, 0x00000000u, 0x27BDFFB0u, 0xAFB10044u};
static const uint32_t g_guard_b64a_obj_kind51_reset[4] = {0x03E00008u, 0x00000000u, 0x03E00008u, 0x00000000u};
static const uint32_t g_guard_b64a_obj_kind51_destroy[4] = {0x03E00008u, 0x00000000u, 0x27BDFFE8u, 0xAFB00010u};
static const uint32_t g_guard_b64a_obj_kind61_reset[4] = {0x03E00008u, 0xA4800050u, 0x00000000u, 0x27BDFFE0u};
static const uint32_t g_guard_b64a_obj_kind62_reset[4] = {0x03E00008u, 0x00000000u, 0x27BDFFC0u, 0xAFB10034u};
static const uint32_t g_guard_b64a_obj_kind65_reset[4] = {0x03E00008u, 0xA0800050u, 0x03E00008u, 0x00000000u};
static const uint32_t g_guard_b64a_obj_kind67_reset[4] = {0x03E00008u, 0x00000000u, 0x27BDFFE8u, 0xAFB00010u};
static const uint32_t g_guard_b64a_obj_kind32_speed_set[4] = {0x03E00008u, 0xAC850074u, 0x24020001u, 0x03E00008u};
static const uint32_t g_guard_b64a_obj_kind32_scroll_off[4] = {0x03E00008u, 0xA4800078u, 0x27BDFFD0u, 0x8FA20040u};
static const uint32_t g_guard_b65a_menu_sparkle_draw[4] = {0x27BDFFD0u, 0x3C038009u, 0x3C028009u, 0xAFB20020u};
static const uint32_t g_guard_b65b_race_view_camera[4] = {0x27BDFF78u, 0xAFB00070u, 0x00808021u, 0xAFBF0080u};
static const uint32_t g_guard_b65b_racer_human_control[4] = {0x27BDFFC0u, 0xAFB10024u, 0x00808821u, 0xAFB60038u};
static const uint32_t g_guard_b66a_frontend_enter[4] = {0x27BDFFD0u, 0x24040001u, 0x00002821u, 0x00A03021u};
static const uint32_t g_guard_b66a_frontend_state0_tick[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C014D5Cu, 0x00000000u};
static const uint32_t g_guard_b67a_card_sync_result[4] = {0x27BDFFE0u, 0x00002021u, 0x27A50010u, 0xAFBF0018u};
static const uint32_t g_guard_b67a_card_check[4] = {0x27BDFFD0u, 0x00002021u, 0x27A50010u, 0x27A60014u};
static const uint32_t g_guard_b67a_save_load[4] = {0x27BDFFA8u, 0xAFB40050u, 0x0080A021u, 0xAFB20048u};
static const uint32_t g_guard_b67a_save_write_new[4] = {0x27BDFFC0u, 0xAFB50034u, 0x00A0A821u, 0x00003021u};
static const uint32_t g_guard_b67a_save_write[4] = {0x27BDFFA0u, 0xAFB70054u, 0x0080B821u, 0xAFB5004Cu};
static const uint32_t g_guard_b67a_card_format_slot[4] = {0x3C028009u, 0x8444F7F8u, 0x27BDFFE8u, 0xAFBF0010u};
static const uint32_t g_guard_b67a_card_slot_poll[4] = {0x27BDFFE0u, 0x3C048009u, 0x2484C21Cu, 0xAFBF001Cu};
static const uint32_t g_guard_b67a_card_boot_probe[4] = {0x3C028009u, 0x8444E2F8u, 0x27BDFFD8u, 0xAFBF0024u};
static const uint32_t g_guard_b67b_prerace_load_character_set[4] = {0x27BDFFE8u, 0xAFBF0014u, 0x0C0307B0u, 0xAFB00010u};
static const uint32_t g_guard_b67b_prerace_init[4] = {0x3C02800Du, 0x904285F0u, 0x27BDFFD0u, 0xAFBF0028u};
static const uint32_t g_guard_b67b_prerace_state0[4] = {0x27BDFFD0u, 0xAFB40020u, 0x0080A021u, 0xAFB50024u};
static const uint32_t g_guard_b67b_prerace_state1[4] = {0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0xAFB10014u};
static const uint32_t g_guard_b67b_prerace_state2[4] = {0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0xAFB10014u};
static const uint32_t g_guard_b67b_prerace_state6[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C031C26u, 0x00000000u};
static const uint32_t g_guard_b67b_prerace_update[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C014D50u, 0x00000000u};
static const uint32_t g_guard_b67b_prerace_draw[4] = {0x27BDFFE8u, 0xAFB00010u, 0x3C10800Du, 0x261086BCu};
static const uint32_t g_guard_b68a_card_save_prompt_yes[4] = {0x27BDFFE8u, 0xAFB00010u, 0xAFBF0014u, 0x0C023406u};
static const uint32_t g_guard_b68a_card_load_one_start[4] = {0x27BDFFE0u, 0xAFB00010u, 0x00A08021u, 0xAFB10014u};
static const uint32_t g_guard_b68a_card_load_all_start[4] = {0x27BDFFE8u, 0xAFB00010u, 0xAFBF0014u, 0x0C023406u};
static const uint32_t g_guard_b68a_load_game_screen_leave[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C023406u, 0x00000000u};
static const uint32_t g_guard_b68a_overwrite_prompt_draw[4] = {0x27BDFFD8u, 0xAFB20020u, 0x00809021u, 0xAFBF0024u};
static const uint32_t g_guard_b68a_card_save_worker[4] = {0x27BDFFD0u, 0xAFB20018u, 0x00809021u, 0xAFB50024u};
static const uint32_t g_guard_b68a_card_load_worker[4] = {0x27BDFFE0u, 0xAFB10014u, 0x00808821u, 0x3C028009u};
static const uint32_t g_guard_b68b_frontend_open_memoirs[4] = {0x27BDFFE8u, 0x24040009u, 0x24050001u, 0x3C068004u};
static const uint32_t g_guard_b68b_frontend_play_showreel[4] = {0x27BDFFD8u, 0x3C048009u, 0x2484E2E4u, 0x2485FFE8u};
static const uint32_t g_guard_b68b_frontend_state0_draw[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C021F86u, 0x00000000u};
static const uint32_t g_guard_b68b_frontend_draw[4] = {0x3C028006u, 0x8C425A14u, 0x27BDFFE0u, 0xAFBF0018u};
static const uint32_t g_guard_b68b_frontend_overlay_tick[4] = {0x3C028009u, 0x9042E260u, 0x27BDFFE8u, 0x14400007u};
static const uint32_t g_guard_b68b_frontend_overlay_apply[4] = {0x27BDFFE8u, 0xAFB00010u, 0x3C108009u, 0x2610E250u};
static const uint32_t g_guard_b68b_frontend_start_mode[4] = {0x27BDFFC8u, 0xAFB3002Cu, 0x00A09821u, 0x3C048009u};
static const uint32_t g_guard_b68b_frontend_update[4] = {0x27BDFFC0u, 0xAFB20028u, 0x3C128009u, 0x3C038009u};
static const uint32_t g_guard_b69a_tracksel_exit[4] = {0x27BDFFD0u, 0xAFB00020u, 0x00808021u, 0x3C08001Fu};
static const uint32_t g_guard_b69a_tracksel_confirm_circuit[4] = {0x27BDFFE0u, 0xAFB20018u, 0x00A09021u, 0x3C028006u};
static const uint32_t g_guard_b69a_tracksel_panel_confirm[4] = {0x27BDFFC0u, 0xAFB50034u, 0x00A0A821u, 0xAFB10024u};
static const uint32_t g_guard_b69a_tracksel_unlock_announce[4] = {0x27BDFFE8u, 0x3C028006u, 0x3C058009u, 0x8C435D58u};
static const uint32_t g_guard_b69a_tracksel_grid_input_cb[4] = {0x27BDFFD8u, 0x24040001u, 0xAFBF0020u, 0xAFB3001Cu};
static const uint32_t g_guard_b69a_tracksel_init[4] = {0x27BDFFD0u, 0x00002021u, 0x3C028006u, 0xAFB00020u};
static const uint32_t g_guard_b69a_tracksel_update[4] = {0x27BDFFC0u, 0xAFB00020u, 0x00808021u, 0xAFB50034u};
static const uint32_t g_guard_b69a_tracksel_draw[4] = {0x3C038009u, 0x946207D6u, 0x27BDFFD8u, 0xAFB20018u};
static const uint32_t g_guard_b69b_tournsel_exit[4] = {0x27BDFFE8u, 0x3C028006u, 0x24435A0Cu, 0xAFBF0010u};
static const uint32_t g_guard_b69b_tournsel_continue[4] = {0x27BDFFD0u, 0xAFB20028u, 0x00809021u, 0xAFB00020u};
static const uint32_t g_guard_b69b_tournsel_init[4] = {0x27BDFFD8u, 0x3C048007u, 0x24848A80u, 0xAFB00018u};
static const uint32_t g_guard_b69b_tournsel_update[4] = {0x27BDFFD8u, 0xAFB00010u, 0x00808021u, 0xAFB20018u};
static const uint32_t g_guard_b69c_charsel_leave[4] = {0x27BDFFD0u, 0xAFB00020u, 0x00A08021u, 0x3C048009u};
static const uint32_t g_guard_b69c_charsel_draw[4] = {0x27BDFFE0u, 0xAFBF0018u, 0xAFB10014u, 0x0C00EDF8u};
static const uint32_t g_guard_b69c_charsel_update[4] = {0x27BDFFC0u, 0xAFBF0038u, 0xAFB50034u, 0xAFB40030u};
static const uint32_t g_guard_b69c_charsel_init[4] = {0x27BDFFC0u, 0x24040001u, 0x00002821u, 0x00A03021u};
static const uint32_t g_guard_b70a_memoirs_exit[4] = {0x27BDFFD8u, 0x3C046666u, 0x3C028006u, 0x90425DB5u};
static const uint32_t g_guard_b70a_memoirs_select[4] = {0x3C028009u, 0x80420C16u, 0x27BDFFD0u, 0xAFBF0028u};
static const uint32_t g_guard_b70a_memoirs_frame[4] = {0x27BDFFE8u, 0xAFB00010u, 0x3C108009u, 0x8E040FD8u};
static const uint32_t g_guard_b70a_memoirs_update[4] = {0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0xAFB20018u};
static const uint32_t g_guard_b70c_results_leave[4] = {0x27BDFFD0u, 0xAFB00020u, 0x00A08021u, 0x3C04800Cu};
static const uint32_t g_guard_b70c_results_draw[4] = {0x3C02800Cu, 0x8C445298u, 0x27BDFFE8u, 0xAFBF0010u};
static const uint32_t g_guard_b70c_results_update[4] = {0x27BDFFE0u, 0xAFB20018u, 0x00A09021u, 0xAFBF001Cu};
static const uint32_t g_guard_b70b_intro_state4_leave[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C014D50u, 0x00000000u};
static const uint32_t g_guard_b70b_intro_state4_draw[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C011CECu, 0x00000000u};
static const uint32_t g_guard_b70b_intro_draw[4] = {0x27BDFFE8u, 0xAFB00010u, 0x3C108008u, 0x2610627Cu};
static const uint32_t g_guard_b70b_intro_update[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C014D50u, 0x00000000u};
static const uint32_t g_guard_b70b_intro_state2_logo[4] = {0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0xAFB10014u};
static const uint32_t g_guard_b70b_intro_state3_movie[4] = {0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0xAFB10014u};
static const uint32_t g_guard_b70b_str_play[4] = {0x27BDFFB0u, 0xAFBF004Cu, 0xAFBE0048u, 0xAFB70044u};
static const uint32_t g_guard_b70b_str_open[4] = {0x3C028008u, 0x8C486210u, 0x27BDFFD8u, 0xAFBF0024u};
static const uint32_t g_guard_b70d_script_state3_return[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C014D50u, 0x00000000u};
static const uint32_t g_guard_b70d_script_draw[4] = {0x27BDFFE8u, 0xAFB00010u, 0x3C108009u, 0x26108D74u};
static const uint32_t g_guard_b70d_script_update[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C014D50u, 0x00000000u};
static const uint32_t g_guard_b70d_script_state2_tick[4] = {0x27BDFFB0u, 0xAFB5003Cu, 0x0080A821u, 0xAFBE0048u};
static const uint32_t g_guard_b70d_script_str_open[4] = {0x3C028009u, 0x8C488D18u, 0x27BDFFD8u, 0xAFBF0024u};
static const uint32_t g_guard_b71a_state56_update[4] = {0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0xAFB10014u};
static const uint32_t g_guard_b71a_state56_enter[4] = {0x27BDFFC0u, 0xAFB10034u, 0x3C028007u, 0x244282C8u};
static const uint32_t g_guard_b71a_state1_enter[4] = {0x27BDFFC8u, 0xAFB20028u, 0x00809021u, 0xAFB10024u};
static const uint32_t g_guard_b71a_place_on_track[4] = {0x27BDFFC8u, 0xAFB40030u, 0xAFB3002Cu, 0x00A09821u};
static const uint32_t g_guard_b71a_scene_build[4] = {0x27BDFFE0u, 0xAFBF0018u, 0xAFB10014u, 0x0C0215E4u};
static const uint32_t g_guard_b71a_pause_menu[4] = {0x27BDFFB8u, 0x00002021u, 0x3C03800Cu, 0x3C088006u};
static const uint32_t g_guard_b71a_race_update[4] = {0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0x3C048007u};
static const uint32_t g_guard_b71a_race_draw[4] = {0x27BDFFC0u, 0xAFB30034u, 0x00809821u, 0x00002021u};
static const uint32_t g_guard_b72a_results_menu_noop[4] = {0x03E00008u, 0x00000000u, 0x00000000u, 0x27BDFFB0u};
static const uint32_t g_guard_b72a_prerace_draw_none[4] = {0x03E00008u, 0x00000000u, 0x27BDFFD0u, 0xAFB40020u};
static const uint32_t g_guard_b72a_tracksel_mdec_decode_step[4] = {0x3C0C0001u, 0x358C1020u, 0x03ACE823u, 0x019D6821u};
static const uint32_t g_guard_b72a_tournsel_mdec_decode_step[4] = {0x3C0C0001u, 0x358C1020u, 0x03ACE823u, 0x019D6821u};
static const uint32_t g_guard_b72a_str_tick[4] = {0x27BDFFD8u, 0xAFB1001Cu, 0x3C118008u, 0x8E226214u};
static const uint32_t g_guard_b72a_script_str_tick[4] = {0x27BDFFD8u, 0xAFB1001Cu, 0x3C118009u, 0x8E228D1Cu};
static const uint32_t g_guard_b72a_prerace_voice1[4] = {0x27BDFFC0u, 0xAFB40030u, 0x0080A021u, 0xAFB3002Cu};
static const uint32_t g_guard_b72a_tracksel_game_over_draw[4] = {0x27BDFFC8u, 0xAFB00018u, 0x3C108009u, 0x920206ACu};
static const uint32_t g_guard_b72a_tracksel_round_info_draw[4] = {0x27BDFFB8u, 0x27A40018u, 0x3C028009u, 0x244200C0u};
static const uint32_t g_guard_b72a_dct_in_callback[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x00802821u, 0x0C01556Eu};
static const uint32_t g_guard_b72a_tracksel_portrait_grey[4] = {0x27BDFDD0u, 0xAFB10224u, 0x00808821u, 0xAFBF022Cu};
static const uint32_t g_guard_b72a_tracksel_pad_port_label_draw[4] = {0x27BDFFC0u, 0xAFB10024u, 0x00808821u, 0x3C028009u};
static const uint32_t g_guard_b72b_str_out_dma_done[4] = {0x27BDFFE8u, 0xAFB00010u, 0x3C108008u, 0x8E046210u};
static const uint32_t g_guard_b72b_str_out_dma_done_flip[4] = {0x3C028008u, 0x8C426214u, 0x27BDFFE8u, 0xAFBF0014u};
static const uint32_t g_guard_b72b_script_str_out_dma_done[4] = {0x27BDFFE8u, 0xAFB00010u, 0x3C108009u, 0x8E048D18u};
static const uint32_t g_guard_b72b_script_str_out_dma_done_flip[4] = {0x3C028009u, 0x8C428D1Cu, 0x27BDFFE8u, 0xAFBF0014u};
static const uint32_t g_guard_b72b_tournsel_picture_strip_done[4] = {0x27BDFFE8u, 0x00002021u, 0xAFBF0014u, 0x0C0136F6u};
static const uint32_t g_guard_b72b_tracksel_picture_strip_done[4] = {0x27BDFFE8u, 0x00002021u, 0xAFBF0014u, 0x0C0136F6u};
static const uint32_t g_guard_b72b_card_event_callback[4] = {0x27BDFFE8u, 0x24020001u, 0x10820006u, 0xAFBF0010u};
static const uint32_t g_guard_b72b_card_slot_set_status[4] = {0x27BDFFE8u, 0x24020001u, 0x14A20006u, 0xAFBF0010u};
static const uint32_t g_guard_b72b_load_game_scan_advance[4] = {0x3C038009u, 0x9462F5E0u, 0x27BDFFE0u, 0xAFB20018u};
static const uint32_t g_guard_b73a_b73a_dec_dctvlc_size[4] = {0x3C088009u, 0x250882D0u, 0x2081FFFFu, 0x18200004u};
static const uint32_t g_guard_b73a_b73a_dec_dctvlc[4] = {0x3C088009u, 0x250882D0u, 0x3C068009u, 0x24C68C50u};
static const uint32_t g_guard_b73a_b73a_dec_dct_reset[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0x16000003u};
static const uint32_t g_guard_b73a_b73a_dec_dctin[4] = {0x27BDFFE8u, 0x30A20001u, 0x10400006u, 0xAFBF0010u};
static const uint32_t g_guard_b73a_b73a_dec_dctout[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C0217F0u, 0x00000000u};
static const uint32_t g_guard_b73a_b73a_dec_dctout_callback[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x00802821u, 0x0C01556Eu};
static const uint32_t g_guard_b73a_b73a_mdec_reset_mode[4] = {0x27BDFFE8u, 0x00802821u, 0x10A00006u, 0xAFBF0010u};
static const uint32_t g_guard_b73a_b73a_mdec_in_start[4] = {0x27BDFFE0u, 0xAFB10014u, 0x00808821u, 0xAFB00010u};
static const uint32_t g_guard_b73a_b73a_mdec_out_start[4] = {0x27BDFFE0u, 0xAFB10014u, 0x00808821u, 0xAFB00010u};
static const uint32_t g_guard_b73a_b73a_mdec_in_sync[4] = {0x27BDFFE0u, 0x3C038009u, 0x8C638444u, 0x3C020010u};
static const uint32_t g_guard_b73a_b73a_mdec_out_sync[4] = {0x27BDFFE0u, 0x3C038009u, 0x8C638424u, 0x3C020010u};
static const uint32_t g_guard_b73a_b73a_mdec_status[4] = {0x3C028009u, 0x8C428444u, 0x00000000u, 0x8C420000u};
static const uint32_t g_guard_b73a_b73a_mdec_timeout[4] = {0x27BDFFE8u, 0x00802821u, 0x3C048008u, 0x24844D5Cu};
static const uint32_t g_guard_b73a_b73b_mdec_vlc_table_build[4] = {0x00001821u, 0x3C078009u, 0x24E78630u, 0x00803021u};
static const uint32_t g_guard_b73a_b73b_mdec_init[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0x16000003u};
static const uint32_t g_guard_b73a_b73b_mdec_in_dma[4] = {0x27BDFFE8u, 0x30A20001u, 0x10400006u, 0xAFBF0010u};
static const uint32_t g_guard_b73a_b73b_mdec_out_dma[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C021FAFu, 0x00000000u};
static const uint32_t g_guard_b73a_b73b_mdec_callback_set[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x00802821u, 0x0C01556Eu};
static const uint32_t g_guard_b73a_b73b_mdec_reset[4] = {0x27BDFFE8u, 0x00802821u, 0x10A00006u, 0xAFBF0010u};
static const uint32_t g_guard_b73a_b73b_mdec_dma_start_in[4] = {0x27BDFFE0u, 0xAFB10014u, 0x00808821u, 0xAFB00010u};
static const uint32_t g_guard_b73a_b73b_mdec_dma_start_out[4] = {0x27BDFFE0u, 0xAFB10014u, 0x00808821u, 0xAFB00010u};
static const uint32_t g_guard_b73a_b73b_mdec_in_sync[4] = {0x27BDFFE0u, 0x3C038009u, 0x8C639584u, 0x3C020010u};
static const uint32_t g_guard_b73a_b73b_mdec_out_sync[4] = {0x27BDFFE0u, 0x3C038009u, 0x8C639564u, 0x3C020010u};
static const uint32_t g_guard_b73a_b73b_mdec_status_read[4] = {0x3C028009u, 0x8C429584u, 0x00000000u, 0x8C420000u};
static const uint32_t g_guard_b73a_b73b_mdec_timeout_reset[4] = {0x27BDFFE8u, 0x00802821u, 0x3C048008u, 0x248453E4u};
static const uint32_t g_guard_b73a_b73b_mdec_vlc_decode[4] = {0x3C088009u, 0x25089590u, 0x20C60800u, 0x3C010001u};
static const uint32_t g_guard_b73a_b73b_mdec_header_read[4] = {0x94820000u, 0x03E00008u, 0x00000000u, 0x00000000u};
static const uint32_t g_guard_b73a_b73b_mdec_vlc_size_set[4] = {0x3C088009u, 0x250895C0u, 0x2081FFFFu, 0x18200004u};
static const uint32_t g_guard_b73a_b73c_script_dec_dctvlc_size[4] = {0x3C088009u, 0x25088F08u, 0x2081FFFFu, 0x18200004u};
static const uint32_t g_guard_b73a_b73c_script_dec_dctvlc[4] = {0x3C088009u, 0x25088F08u, 0x3C068009u, 0x24C69888u};
static const uint32_t g_guard_b73a_b73c_script_dec_dct_reset[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0x16000003u};
static const uint32_t g_guard_b73a_b73c_script_dec_dctin[4] = {0x27BDFFE8u, 0x30A20001u, 0x10400006u, 0xAFBF0010u};
static const uint32_t g_guard_b73a_b73c_script_dec_dctout[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C0222B2u, 0x00000000u};
static const uint32_t g_guard_b73a_b73c_script_dec_dctin_callback[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x00802821u, 0x0C01556Eu};
static const uint32_t g_guard_b73a_b73c_script_dec_dctout_callback[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x00802821u, 0x0C01556Eu};
static const uint32_t g_guard_b73a_b73c_script_mdec_reset_mode[4] = {0x27BDFFE8u, 0x00802821u, 0x10A00006u, 0xAFBF0010u};
static const uint32_t g_guard_b73a_b73c_script_mdec_in_start[4] = {0x27BDFFE0u, 0xAFB10014u, 0x00808821u, 0xAFB00010u};
static const uint32_t g_guard_b73a_b73c_script_mdec_out_start[4] = {0x27BDFFE0u, 0xAFB10014u, 0x00808821u, 0xAFB00010u};
static const uint32_t g_guard_b73a_b73c_script_mdec_in_sync[4] = {0x27BDFFE0u, 0x3C038009u, 0x8C63907Cu, 0x3C020010u};
static const uint32_t g_guard_b73a_b73c_script_mdec_out_sync[4] = {0x27BDFFE0u, 0x3C038009u, 0x8C63905Cu, 0x3C020010u};
static const uint32_t g_guard_b73a_b73c_script_mdec_status[4] = {0x3C028009u, 0x8C42907Cu, 0x00000000u, 0x8C420000u};
static const uint32_t g_guard_b73a_b73c_script_mdec_timeout[4] = {0x27BDFFE8u, 0x00802821u, 0x3C048008u, 0x24847654u};
static const uint32_t g_guard_b73a_b73d_mdec_vlc_table_build[4] = {0x00001821u, 0x3C078009u, 0x24E708D0u, 0x00803021u};
static const uint32_t g_guard_b73a_b73d_mdec_init[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0x16000003u};
static const uint32_t g_guard_b73a_b73d_mdec_in_dma[4] = {0x27BDFFE8u, 0x30A20001u, 0x10400006u, 0xAFBF0010u};
static const uint32_t g_guard_b73a_b73d_mdec_out_dma[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x0C023EABu, 0x00000000u};
static const uint32_t g_guard_b73a_b73d_mdec_callback_set[4] = {0x27BDFFE8u, 0xAFBF0010u, 0x00802821u, 0x0C01556Eu};
static const uint32_t g_guard_b73a_b73d_mdec_reset[4] = {0x27BDFFE8u, 0x00802821u, 0x10A00006u, 0xAFBF0010u};
static const uint32_t g_guard_b73a_b73d_mdec_dma_start_in[4] = {0x27BDFFE0u, 0xAFB10014u, 0x00808821u, 0xAFB00010u};
static const uint32_t g_guard_b73a_b73d_mdec_dma_start_out[4] = {0x27BDFFE0u, 0xAFB10014u, 0x00808821u, 0xAFB00010u};
static const uint32_t g_guard_b73a_b73d_mdec_in_sync[4] = {0x27BDFFE0u, 0x3C038009u, 0x8C631824u, 0x3C020010u};
static const uint32_t g_guard_b73a_b73d_mdec_out_sync[4] = {0x27BDFFE0u, 0x3C038009u, 0x8C631804u, 0x3C020010u};
static const uint32_t g_guard_b73a_b73d_mdec_status_read[4] = {0x3C028009u, 0x8C421824u, 0x00000000u, 0x8C420000u};
static const uint32_t g_guard_b73a_b73d_mdec_timeout_reset[4] = {0x27BDFFE8u, 0x00802821u, 0x3C048008u, 0x24844CBCu};
static const uint32_t g_guard_b73a_b73d_mdec_vlc_decode[4] = {0x3C088009u, 0x25081830u, 0x20C60800u, 0x3C010001u};
static const uint32_t g_guard_b73a_b73d_mdec_header_read[4] = {0x94820000u, 0x03E00008u, 0x00000000u, 0x00000000u};
static const uint32_t g_guard_b73a_b73d_mdec_vlc_size_set[4] = {0x3C088009u, 0x25081860u, 0x2081FFFFu, 0x18200004u};
static const uint32_t k_b48c_g_wake_update[4] = {0x27BDFF68u, 0xAFB40080u, 0x0080A021u, 0x24040001u};
static const uint32_t k_b48c_g_powerup0[4] = {0x27BDFFA8u, 0xAFB10044u, 0x00A08821u, 0xAFBF0054u};
static const uint32_t k_b48c_g_float_draw[4] = {0x27BDFF70u, 0xAFB30074u, 0x00809821u, 0x27A40038u};
static const uint32_t k_b48c_g_indicator[4] = {0x27BDFFD8u, 0xAFB20018u, 0x00809021u, 0x24040001u};
static const uint32_t k_b48c_g_effect36_start[4] = {0x27BDFFC0u, 0xAFB20038u, 0x00A09021u, 0x3C03C7FFu};
static const uint32_t k_b48b_g_ring_draw[4] = {0x27BDFFA0u, 0xAFB00038u, 0x00808021u, 0xAFB1003Cu};
static const uint32_t k_b48b_g_wake_append[4] = {0x27BDFF90u, 0xAFB00060u, 0x00808021u, 0xAFB20068u};
static const uint32_t k_b48b_g_effect36_update[4] = {0x27BDFFB8u, 0xAFB40038u, 0x00A0A021u, 0xAFB30034u};
static const uint32_t k_b48b_g_kind7_test[4] = {0x3C028006u, 0x8C425A10u, 0x27BDFF98u, 0xAFB3004Cu};
/* ---- b47a guard end ---- */
/* B47B-guard begin */
static const uint32_t k_b47b_g_attack_start[4] = {0x27BDFFE0u, 0xAFB20018u, 0x00809021u, 0xAFB00010u};
static const uint32_t k_b47b_g_nearby[4] = {0x27BDFFC8u, 0xAFB00020u, 0x00808021u, 0x3C06FBFFu};
static const uint32_t k_b47b_g_fall1_update[4] = {0x27BDFF90u, 0xAFB30064u, 0xAFB20060u, 0x00A09021u};
static const uint32_t k_b47b_g_power2_end[4] = {0x27BDFFE8u, 0xAFB00010u, 0x00A08021u, 0xAFBF0014u};
static const uint32_t k_b47b_g_lock_cone[4] = {0x27BDFFB0u, 0xAFB30034u, 0x00809821u, 0xAFBE0048u};
static const uint32_t k_b47b_g_blast_start[4] = {0x27BDFFB0u, 0xAFB50044u, 0x0080A821u, 0xAFB3003Cu};
static const uint32_t k_b47b_g_wake_init[4] = {0x27BDFF88u, 0xAFB10064u, 0x00808821u, 0xAFB3006Cu};
static const uint32_t k_b47b_g_aim_blend[4] = {0x27BDFFA8u, 0xAFB1003Cu, 0x00808821u, 0xAFB30044u};
static const uint32_t k_b47b_g_blast_draw[4] = {0x27BDFF98u, 0xAFB00040u, 0x00808021u, 0xAFB40050u};
static const uint32_t k_b47b_g_shrink_draw[4] = {0x27BDFF80u, 0xAFB1005Cu, 0x00A08821u, 0xAFBF007Cu};
/* B47B-guard end */
static const MmrOverride k_overrides[] = {
    {0x80093FD4u, "b4_cell_speed_hint", ov_b4_cell_speed_hint, g_guard_b4_cell_speed_hint, 15},
    {0x8009449Cu, "b4_object_position_get", ov_b4_object_position_get, g_guard_b4_object_position_get, 15},
    {0x80094594u, "b4_trigger_fall_reason", ov_b4_trigger_fall_reason, g_guard_b4_trigger_fall_reason, 23},
    {0x800A2EE8u, "b4_best_lap_compare", ov_b4_best_lap_compare, g_guard_b4_best_lap_compare, 14},
    {0x800AB85Cu, "b4_angle_midpoint", ov_b4_angle_midpoint, g_guard_b4_angle_midpoint, 43},
    {0x800ABD58u, "b4_racer_effect_unlink", ov_b4_racer_effect_unlink, g_guard_b4_racer_effect_unlink, 7},
    {0x800AD160u, "b4_dust_effect_update", ov_b4_dust_effect_update, g_guard_b4_dust_effect_update, 7},
    {0x800B7804u, "b4_ghost_is_new_best", ov_b4_ghost_is_new_best, g_guard_b4_ghost_is_new_best, 7},
    {0x800B7F6Cu, "b4_ghost_disarm", ov_b4_ghost_disarm, g_guard_b4_ghost_disarm, 14},
    {0x800B7210u, "b4_target_marks_age", ov_b4_target_marks_age, g_guard_b4_target_marks_age, 41},
    {0x800B3868u, "b4_find_roach1", ov_b4_find_roach1, g_guard_b4_find_roach1, 32},
    {0x800B38E8u, "b4_find_waldo", ov_b4_find_waldo, g_guard_b4_find_waldo, 32},
    {0x800B3968u, "b4_find_beatbox", ov_b4_find_beatbox, g_guard_b4_find_beatbox, 33},
    {0x800B39ECu, "b4_find_toxin", ov_b4_find_toxin, g_guard_b4_find_toxin, 32},
    {0x800B3A6Cu, "b4_find_roach2", ov_b4_find_roach2, g_guard_b4_find_roach2, 32},
    {0x800B3AECu, "b4_find_vortex", ov_b4_find_vortex, g_guard_b4_find_vortex, 32},
    {0x80029330u, "trigger_code", ov_trigger_code, NULL, 16},
    {0x800293ACu, "material", ov_material, NULL, 16},
    {0x80019CDCu, "fix_div", ov_fix_div, NULL, 12},
    {0x8001A60Cu, "vec_scale", ov_vec_scale, NULL, 30},
    {0x8001A684u, "vec_div", ov_vec_div, NULL, 38},
    {0x8001A6A0u, "vec_dot", ov_vec_dot, NULL, 31},
    {0x8001A520u, "vec_cross", ov_vec_cross, NULL, 59},
    {0x8002FB10u, "feature_on", ov_feature_on, NULL, 24},
    {0x8002E500u, "pad_action", ov_pad_action, NULL, 23},
    {0x800294C4u, "node_get", ov_node_get, NULL, 14},
    {0x8002A678u, "material_get", ov_material_get, NULL, 7},
    {0x80039204u, "move_mode", ov_move_mode, NULL, 10},
    {0x80093DD0u, "poly_trigger", ov_poly_trigger, g_guard_poly_trigger, 3},
    {0x80093DDCu, "poly_material", ov_poly_material, g_guard_poly_material, 5},
    {0x80039260u, "racer_part_node", ov_racer_part_node, NULL, 24},
    {0x80038EE0u, "racer_at_rank", ov_racer_at_rank, NULL, 23},
    {0x80039040u, "racer_root_matrix", ov_racer_root_matrix, NULL, 5},
    {0x8003976Cu, "racer_heading_to_node", ov_racer_heading_to_node, NULL, 4},
    {0x8002E6A8u, "pad_is_connected", ov_pad_is_connected, NULL, 6},
    {0x8002E720u, "pad_port_type", ov_pad_port_type, NULL, 7},
    {0x8002E73Cu, "player_port", ov_player_port, NULL, 8},
    {0x8002E8F4u, "pad_config", ov_pad_config, NULL, 11},
    {0x80053360u, "state_get", ov_state_get, NULL, 10},
    {0x80053388u, "state_pending", ov_state_pending, NULL, 13},
    {0x800533C4u, "state_info_flags", ov_state_info_flags, NULL, 6},
    {0x800533DCu, "state_flags_of_slot", ov_state_flags_of_slot, NULL, 13},
    {0x80053540u, "state_just_entered", ov_state_just_entered, NULL, 12},
    {0x8001A960u, "matrix_identity", ov_matrix_identity, NULL, 16},
    {0x80026840u, "instance_set_position", ov_instance_set_position, NULL, 10},
    {0x8003356Cu, "racer_add_external_push", ov_racer_add_external_push, NULL, 16},
    /* batch 5: credit = mean number of instructions the original executes (callees and delay slots
     * included) over the test cases of tools/tests/test_decomp.py DecompBatch5, rounded; an instruction
     * count is a lower bound of the cycle cost (loads, mult / div latency not counted) */
    {0x800449DCu, "b5_vibration_is_on", ov_b5_vibration_is_on, NULL, 23},
    {0x800390B0u, "b5_part_position_get", ov_b5_part_position_get, NULL, 52},
    {0x80039650u, "b5_pad_digital_steer_get", ov_b5_pad_digital_steer_get, NULL, 47},
    {0x8009412Cu, "b5_set_braking", ov_b5_set_braking, g_guard_b5_set_braking, 17},
    {0x800ACD10u, "b5_fall_effect14_update", ov_b5_fall_effect14_update, g_guard_b5_fall_effect14_update, 26},
    {0x800ABA98u, "b5_state34_fx_update", ov_b5_state34_fx_update, g_guard_b5_state34_fx_update, 50},
    {0x800B34C0u, "b5_state54_exit", ov_b5_state54_exit, g_guard_b5_state54_exit, 23},
    {0x800B350Cu, "b5_state55_exit", ov_b5_state55_exit, g_guard_b5_state55_exit, 23},
    {0x800B24C4u, "b5_state13_53_exit", ov_b5_state13_53_exit, g_guard_b5_state13_53_exit, 27},
    {0x800B2B2Cu, "b5_state33_exit", ov_b5_state33_exit, g_guard_b5_state33_exit, 46},
    {0x800B3320u, "b5_state48_exit", ov_b5_state48_exit, g_guard_b5_state48_exit, 31},
    {0x800B32ACu, "b5_state45_exit", ov_b5_state45_exit, g_guard_b5_state45_exit, 32},
    {0x800B1D94u, "b5_state37_enter", ov_b5_state37_enter, g_guard_b5_state37_enter, 33},
    {0x8009DDDCu, "b5_pause_owner_claim", ov_b5_pause_owner_claim, g_guard_b5_pause_owner_claim, 25},
    {0x800A2F20u, "b5_in_attack_or_respawn", ov_b5_in_attack_or_respawn, g_guard_b5_in_attack_or_respawn, 54},
    {0x800A2D88u, "b5_is_racing", ov_b5_is_racing, g_guard_b5_is_racing, 36},
    {0x800A2214u, "b5_still_racing", ov_b5_still_racing, g_guard_b5_still_racing, 103},
    {0x800B7100u, "b5_attack_buttons_read", ov_b5_attack_buttons_read, g_guard_b5_attack_buttons_read, 68},
    {0x80093DF0u, "b5_material_update", ov_b5_material_update, g_guard_b5_material_update, 34},
    {0x80093C88u, "b5_trigger_code", ov_b5_trigger_code, g_guard_b5_trigger_code, 38},
    /* batch 6: credit = mean number of instructions the original executes (callees and delay slots included) over the
     * test cases of tools/tests/test_decomp.py DecompBatch6, rounded (a lower bound of the cycle cost) */
    {0x800334B8u, "b6_external_push", ov_b6_external_push, NULL, 42},
    {0x80038AD0u, "b6_stop_motion", ov_b6_stop_motion, NULL, 26},
    {0x8002963Cu, "b6_cell_racing_node", ov_b6_cell_racing_node, NULL, 16},
    {0x8002968Cu, "b6_racing_node_index", ov_b6_racing_node_index, NULL, 14},
    {0x800296DCu, "b6_cell_progress_state", ov_b6_cell_progress_state, NULL, 7},
    {0x80031F64u, "b6_object_expire", ov_b6_object_expire, NULL, 2},
    {0x80037680u, "b6_fork_choice", ov_b6_fork_choice, NULL, 50},
    {0x800BBCACu, "b6_motion_clear", ov_b6_motion_clear, g_guard_b6_motion_clear, 7},
    {0x80093C34u, "b6_splash_release", ov_b6_splash_release, g_guard_b6_splash_release, 17},
    {0x80086274u, "b6_state11_exit", ov_b6_state11_exit, g_guard_b6_state11_exit, 36},
    {0x800B264Cu, "b6_state22_exit", ov_b6_state22_exit, g_guard_b6_state22_exit, 38},
    {0x800B2998u, "b6_state24_exit", ov_b6_state24_exit, g_guard_b6_state24_exit, 21},
    {0x800B306Cu, "b6_state40_exit", ov_b6_state40_exit, g_guard_b6_state40_exit, 21},
    {0x800B310Cu, "b6_state42_exit", ov_b6_state42_exit, g_guard_b6_state42_exit, 30},
    {0x800AC810u, "b6_fall8_end", ov_b6_fall8_end, g_guard_b6_fall8_end, 9},
    {0x800AC6FCu, "b6_fall8_update", ov_b6_fall8_update, g_guard_b6_fall8_update, 61},
    {0x80086828u, "b6_shadow_tint", ov_b6_shadow_tint, g_guard_b6_shadow_tint, 44},
    {0x800A26CCu, "b6_avg_progress", ov_b6_avg_progress, g_guard_b6_avg_progress, 120},
    {0x800A2850u, "b6_rank_compare", ov_b6_rank_compare, g_guard_b6_rank_compare, 101},
    {0x800A2AD0u, "b6_rank_compare_c12", ov_b6_rank_compare_c12, g_guard_b6_rank_compare_c12, 104},
    /* batch 7: credit = mean number of instructions the original executes (callees and delay slots included) over the
     * test cases of tools/tests/test_decomp.py DecompBatch7, rounded (a lower bound of the cycle cost; the pad
     * functions are pulled up by the "all ports" case, 9, which the tests draw more often than the game does) */
    {0x8004A5A0u, "b7_clock_now", ov_b7_clock_now, NULL, 25},
    {0x8001A4ACu, "b7_vec_scale_xy", ov_b7_vec_scale_xy, NULL, 23},
    {0x8001A71Cu, "b7_vec_length_sq", ov_b7_vec_length_sq, NULL, 28},
    {0x80023384u, "b7_camera_relative", ov_b7_camera_relative, NULL, 18},
    {0x8002CE0Cu, "b7_pad_stick_directions", ov_b7_pad_stick_directions, NULL, 83},
    {0x8002CF94u, "b7_pad_buttons_get", ov_b7_pad_buttons_get, NULL, 102},
    {0x8002E568u, "b7_player_buttons_get", ov_b7_player_buttons_get, NULL, 105},
    {0x8002FCA0u, "b7_circuit_current", ov_b7_circuit_current, NULL, 18},
    {0x80053410u, "b7_state_count", ov_b7_state_count, NULL, 54},
    {0x80053468u, "b7_state_elapsed", ov_b7_state_elapsed, NULL, 40},
    {0x800534B8u, "b7_state_time_left", ov_b7_state_time_left, NULL, 28},
    {0x80053570u, "b7_state_first_of_state", ov_b7_state_first_of_state, NULL, 92},
    {0x80053608u, "b7_state_slots_in_sync", ov_b7_state_slots_in_sync, NULL, 50},
    {0x80052B7Cu, "b7_state_slot_event", ov_b7_state_slot_event, NULL, 43},
    {0x800532A0u, "b7_state_machine_request", ov_b7_state_machine_request, NULL, 111},
    {0x8003419Cu, "b7_transition_active", ov_b7_transition_active, NULL, 4},
    {0x80029D48u, "b7_racer_pickup_check", ov_b7_racer_pickup_check, NULL, 173},
    {0x800A44E8u, "b7_racer_control_state", ov_b7_racer_control_state, g_guard_b7_racer_control_state, 86},
    {0x800A448Cu, "b7_racer_control_state_low", ov_b7_racer_control_state_low, g_guard_b7_racer_control_state_low, 79},
    {0x8009DE60u, "b7_pause_flag_get", ov_b7_pause_flag_get, g_guard_b7_pause_flag_get, 4},
    /* batch 8: credit = mean number of instructions the original executes (callees and delay slots included) over the
     * test cases of tools/tests/test_decomp.py DecompBatch8, rounded (a lower bound of the cycle cost) */
    {0x800268A8u, "b8_instance_set_rotation", ov_b8_instance_set_rotation, NULL, 15},
    {0x800268F0u, "b8_instance_set_up_vector", ov_b8_instance_set_up_vector, NULL, 8},
    {0x80026984u, "b8_instance_hide", ov_b8_instance_hide, NULL, 9},
    {0x800269A8u, "b8_instance_show", ov_b8_instance_show, NULL, 9},
    {0x80026EB8u, "b8_node_hide", ov_b8_node_hide, NULL, 6},
    {0x80026ED8u, "b8_node_show", ov_b8_node_show, NULL, 6},
    {0x80038830u, "b8_racer_set_rotation", ov_b8_racer_set_rotation, NULL, 34},
    {0x80038DB4u, "b8_racer_show_all", ov_b8_racer_show_all, NULL, 50},
    {0x80038E5Cu, "b8_racer_hide_all", ov_b8_racer_hide_all, NULL, 46},
    {0x8003A784u, "b8_tween_set16", ov_b8_tween_set16, NULL, 15},
    {0x8003AA38u, "b8_color_tween_set", ov_b8_color_tween_set, NULL, 24},
    {0x800341ACu, "b8_transition_result", ov_b8_transition_result, NULL, 7},
    {0x80033C5Cu, "b8_point_in_triangle_2d", ov_b8_point_in_triangle_2d, NULL, 30},
    {0x8002D0DCu, "b8_pad_buttons_all_ports", ov_b8_pad_buttons_all_ports, NULL, 32},
    {0x8004667Cu, "b8_sound_voice_set_param", ov_b8_sound_voice_set_param, NULL, 15},
    {0x80044840u, "b8_vibration_set", ov_b8_vibration_set, NULL, 9},
    {0x80044864u, "b8_vibration_start", ov_b8_vibration_start, NULL, 129},
    {0x8003917Cu, "b8_racer_rumble_raw", ov_b8_racer_rumble_raw, NULL, 49},
    {0x800B3B70u, "b8_racer_rumble", ov_b8_racer_rumble, g_guard_b8_racer_rumble, 43},
    {0x8009A9ECu, "b8_motion_blur_set", ov_b8_motion_blur_set, g_guard_b8_motion_blur_set, 8},
    /* batch 9: credit = mean number of instructions the original executes (callees and delay slots included) over the
     * test cases of tools/tests/test_decomp.py DecompBatch9, rounded (a lower bound of the cycle cost) */
    {0x80024B78u, "b9_anim_play", ov_b9_anim_play, NULL, 65},
    {0x8005313Cu, "b9_state_machine_init", ov_b9_state_machine_init, NULL, 227},
    {0x8002E0A4u, "b9_player_buttons_mapped", ov_b9_player_buttons_mapped, NULL, 143},
    {0x80019E18u, "b9_fix_tan", ov_b9_fix_tan, NULL, 25},
    {0x80019D94u, "b9_arc_sin", ov_b9_arc_sin, NULL, 15},
    {0x80019D0Cu, "b9_fix_reciprocal", ov_b9_fix_reciprocal, NULL, 5},
    {0x8002315Cu, "b9_camera_set_target_pos", ov_b9_camera_set_target_pos, NULL, 41},
    {0x8002333Cu, "b9_camera_preset_get", ov_b9_camera_preset_get, NULL, 4},
    {0x8002345Cu, "b9_camera_target_get", ov_b9_camera_target_get, NULL, 15},
    {0x80023498u, "b9_camera_screen_offset_get", ov_b9_camera_screen_offset_get, NULL, 15},
    {0x80043DCCu, "b9_vibration_power_budget", ov_b9_vibration_power_budget, NULL, 36},
    {0x80052974u, "b9_text_get", ov_b9_text_get, NULL, 15},
    {0x80062390u, "b9_menu_item_setup", ov_b9_menu_item_setup, NULL, 76},
    {0x80093C2Cu, "b9_racer_empty_hook_a", ov_b9_racer_empty_hook_a, g_guard_b9_racer_empty_hook_a, 2},
    {0x80093C80u, "b9_racer_empty_hook_b", ov_b9_racer_empty_hook_b, g_guard_b9_racer_empty_hook_b, 2},
    {0x80099614u, "b9_motion_blur_draw", ov_b9_motion_blur_draw, g_guard_b9_motion_blur_draw, 72},
    {0x800B7660u, "b9_ghost_arm", ov_b9_ghost_arm, g_guard_b9_ghost_arm, 37},
    /* batch 10: credit = mean number of instructions the original executes (callees and delay slots included) over the test
     * cases of tools/tests/test_decomp.py DecompBatch10, rounded (a lower bound of the cycle cost) */
    {0x80019D20u, "b10_sqrt", ov_b10_sqrt, NULL, 24},
    {0x8001A78Cu, "b10_vec_length", ov_b10_vec_length, NULL, 62},
    {0x8001A44Cu, "b10_vec_length_xy", ov_b10_vec_length_xy, NULL, 46},
    {0x80049EC8u, "b10_atan2", ov_b10_atan2, NULL, 35},
    {0x8002958Cu, "b10_node_track_distance", ov_b10_node_track_distance, NULL, 80},
    {0x80038B38u, "b10_racer_distances_update", ov_b10_racer_distances_update, NULL, 358},
    {0x800363ECu, "b10_racer_distances_all", ov_b10_racer_distances_all, NULL, 1561},
    {0x800233CCu, "b10_model_camera_distance", ov_b10_model_camera_distance, NULL, 88},
    {0x80029258u, "b10_floor_direction", ov_b10_floor_direction, NULL, 20},
    {0x80032A10u, "b10_shape_push_out", ov_b10_shape_push_out, NULL, 186},
    {0x800332ACu, "b10_shape_push_add", ov_b10_shape_push_add, NULL, 218},
    {0x80033390u, "b10_zone_push_apply", ov_b10_zone_push_apply, NULL, 109},
    {0x8008DEF0u, "b10_racer_heading_vector", ov_b10_racer_heading_vector, g_guard_b10_racer_heading_vector, 317},
    {0x800B89D0u, "b10_racer_object_pushes", ov_b10_racer_object_pushes, g_guard_b10_racer_object_pushes, 205},
    {0x800932D4u, "b10_racer_surface_grip", ov_b10_racer_surface_grip, g_guard_b10_racer_surface_grip, 108},
    {0x8008E050u, "b10_ai_steer_to_target", ov_b10_ai_steer_to_target, g_guard_b10_ai_steer_to_target, 164},
    /* batch 11: credit = mean number of instructions the original executes (callees and delay slots included) over the test
     * cases of tools/tests/test_decomp.py DecompBatch11, rounded (a lower bound of the cycle cost) */
    {0x8001A7C0u, "b11_matrix_apply", ov_b11_matrix_apply, NULL, 60},
    {0x8009234Cu, "b11_racer_side_points", ov_b11_racer_side_points, g_guard_b11_racer_side_points, 223},
    {0x800366BCu, "b11_racer_stick_heading_build", ov_b11_racer_stick_heading_build, NULL, 600},
    {0x800491B8u, "b11_matrix_inverse", ov_b11_matrix_inverse, NULL, 411},
    {0x80048FACu, "b11_rot_matrix_yxz", ov_b11_rot_matrix_yxz, NULL, 229},
    {0x80026D94u, "b11_node_set_pose", ov_b11_node_set_pose, NULL, 254},
    {0x80026D24u, "b11_node_set_pose_bytes", ov_b11_node_set_pose_bytes, NULL, 257},
    {0x8004521Cu, "b11_sound_distance_pan", ov_b11_sound_distance_pan, NULL, 147},
    {0x80021C30u, "b11_camera_blend_slot_step", ov_b11_camera_blend_slot_step, NULL, 43},
    {0x800B4C54u, "b11_attack_area_has_targets", ov_b11_attack_area_has_targets, g_guard_b11_attack_area_has_targets, 120},
    {0x800B4B1Cu, "b11_attack_variant_has_targets", ov_b11_attack_variant_has_targets, g_guard_b11_attack_variant_has_targets, 144},
    {0x8003A7C0u, "b11_tween_start16", ov_b11_tween_start16, NULL, 65},
    {0x8003AA98u, "b11_color_tween_start", ov_b11_color_tween_start, NULL, 68},
    {0x80048D48u, "b11_sprite_quad_build", ov_b11_sprite_quad_build, NULL, 101},
    /* batch 12: credit = mean number of instructions the original executes (callees and delay slots included) over the test
     * cases of tools/tests/test_decomp.py DecompBatch12, rounded (a lower bound of the cycle cost) */
    {0x8001AA6Cu, "b12_matrix_mul", ov_b12_matrix_mul, NULL, 114},
    {0x8001A9A0u, "b12_matrix_scale_by_vec", ov_b12_matrix_scale_by_vec, NULL, 131},
    {0x8001A8E0u, "b12_gte_set_matrix", ov_b12_gte_set_matrix, NULL, 17},
    {0x8001AC00u, "b12_gte_set_projection", ov_b12_gte_set_projection, NULL, 11},
    {0x8003AB60u, "b12_tween32_set", ov_b12_tween32_set, NULL, 14},
    {0x8003AB98u, "b12_tween32_start", ov_b12_tween32_start, NULL, 64},
    {0x8003A92Cu, "b12_vec16_tween_start", ov_b12_vec16_tween_start, NULL, 80},
    {0x80026910u, "b12_instance_set_scale", ov_b12_instance_set_scale, NULL, 10},
    {0x80025288u, "b12_anim_set_fps", ov_b12_anim_set_fps, NULL, 9},
    {0x800250ECu, "b12_anim_set_track", ov_b12_anim_set_track, NULL, 35},
    {0x80024D38u, "b12_anim_track_next", ov_b12_anim_track_next, NULL, 53},
    {0x800230F4u, "b12_camera_preset_set_screen_offset", ov_b12_camera_preset_set_screen_offset, NULL, 22},
    {0x80039568u, "b12_racer_set_shading", ov_b12_racer_set_shading, NULL, 29},
    {0x80038D50u, "b12_racer_show_model", ov_b12_racer_show_model, NULL, 11},
    {0x80038D80u, "b12_racer_hide_model", ov_b12_racer_hide_model, NULL, 12},
    {0x800280CCu, "b12_path_advance", ov_b12_path_advance, NULL, 71},
    {0x8002FF54u, "b12_effect_follow_owner", ov_b12_effect_follow_owner, NULL, 48},
    {0x800276ACu, "b12_floor_cell_in_block", ov_b12_floor_cell_in_block, NULL, 109},
    {0x8009ADA4u, "b12_hud_fade_set", ov_b12_hud_fade_set, g_guard_b12_hud_fade_set, 58},
    {0x8009AF30u, "b12_racer_targetable_update", ov_b12_racer_targetable_update, g_guard_b12_racer_targetable_update, 49},
    /* batch 13: credit = mean number of instructions the original executes (callees and delay slots included) over the test
     * cases of tools/tests/test_decomp.py DecompBatch13, rounded (a lower bound of the cycle cost) */
    {0x80023628u, "b13_camera_matrix_set", ov_b13_camera_matrix_set, NULL, 162},
    {0x8002121Cu, "b13_sprite3d_begin", ov_b13_sprite3d_begin, NULL, 38},
    {0x800212C8u, "b13_sprite3d_point", ov_b13_sprite3d_point, NULL, 41},
    {0x80021370u, "b13_sprite3d_triangle", ov_b13_sprite3d_triangle, NULL, 14},
    {0x800213A8u, "b13_sprite3d_triangle_add", ov_b13_sprite3d_triangle_add, NULL, 47},
    {0x80021464u, "b13_sprite3d_end", ov_b13_sprite3d_end, NULL, 346},
    {0x80048B58u, "b13_sprite_packet_build", ov_b13_sprite_packet_build, NULL, 74},
    {0x800B932Cu, "b13_sprite_rect_copy", ov_b13_sprite_rect_copy, g_guard_b13_sprite_rect_copy, 25},
    {0x800278ACu, "b13_floor_find", ov_b13_floor_find, NULL, 283},
    {0x80038D44u, "b13_race_view_racer_set", ov_b13_race_view_racer_set, NULL, 3},
    {0x80023668u, "b13_camera_zone_set_current", ov_b13_camera_zone_set_current, NULL, 3},
    {0x80029428u, "b13_camera_zone_get", ov_b13_camera_zone_get, NULL, 14},
    {0x8004A630u, "b13_clock_is_running", ov_b13_clock_is_running, NULL, 13},
    {0x8004A424u, "b13_clock_stop", ov_b13_clock_stop, NULL, 19},
    {0x8003A890u, "b13_tween_stop", ov_b13_tween_stop, NULL, 3},
    {0x80026BDCu, "b13_node_set_position", ov_b13_node_set_position, NULL, 8},
    {0x800269F4u, "b13_instance_size_get", ov_b13_instance_size_get, NULL, 14},
    {0x800283D8u, "b13_path_state_init", ov_b13_path_state_init, NULL, 7},
    {0x80023990u, "b13_sway_apply", ov_b13_sway_apply, NULL, 136},
    {0x8009A9A4u, "b13_screen_cover_set", ov_b13_screen_cover_set, g_guard_b13_screen_cover_set, 13},
    {0x8009AFE4u, "b13_osd_sprite_entry", ov_b13_osd_sprite_entry, g_guard_b13_osd_sprite_entry, 12},
    /* batch 14: credit = mean number of instructions the original executes (callees and delay slots included) over the test
     * cases of tools/tests/test_decomp.py DecompBatch14, rounded (a lower bound of the cycle cost) */
    {0x80023430u, "b14_camera_z_axis_get", ov_b14_camera_z_axis_get, NULL, 11},
    {0x8001A338u, "b14_gte_set_back_color", ov_b14_gte_set_back_color, NULL, 15},
    {0x800209B4u, "b14_int_sqrt_lzcr", ov_b14_int_sqrt_lzcr, NULL, 23},
    {0x8004A3D4u, "b14_clock_start", ov_b14_clock_start, NULL, 10},
    {0x8003A89Cu, "b14_vec16_tween_set", ov_b14_vec16_tween_set, NULL, 36},
    {0x80039404u, "b14_node_part_bind", ov_b14_node_part_bind, NULL, 291},
    {0x800242D8u, "b14_object_find_by_kind", ov_b14_object_find_by_kind, NULL, 30},
    {0x80024238u, "b14_object_block_size_get", ov_b14_object_block_size_get, NULL, 24},
    {0x80025D8Cu, "b14_model_parts_size", ov_b14_model_parts_size, NULL, 21},
    {0x800B3C60u, "b14_racer_charge_level_cap", ov_b14_racer_charge_level_cap, g_guard_b14_racer_charge_level_cap, 31},
    {0x800B7EB0u, "b14_ghost_init", ov_b14_ghost_init, g_guard_b14_ghost_init, 47},
    {0x80025328u, "b14_message_post", ov_b14_message_post, NULL, 42},
    {0x800253A4u, "b14_message_listen", ov_b14_message_listen, NULL, 13},
    {0x80026868u, "b14_instance_move", ov_b14_instance_move, NULL, 16},
    {0x80024140u, "b14_model_slot_desc_build", ov_b14_model_slot_desc_build, NULL, 55},
    {0x80020FACu, "b14_sphere_visible", ov_b14_sphere_visible, NULL, 23},
    {0x80020FC4u, "b14_sphere_visible_world", ov_b14_sphere_visible_world, NULL, 135},
    {0x80026BFCu, "b14_node_set_rotation", ov_b14_node_set_rotation, NULL, 261},
    {0x80026C7Cu, "b14_node_set_scale", ov_b14_node_set_scale, NULL, 155},
    {0x80038C64u, "b14_racer_screen_position_update", ov_b14_racer_screen_position_update, NULL, 206},
    {0x80051ED0u, "b14_sprite_draw_2d", ov_b14_sprite_draw_2d, NULL, 89},
    {0x800246D0u, "b14_model_key_blend", ov_b14_model_key_blend, NULL, 171},
    {0x8001AC78u, "b14_path_eval", ov_b14_path_eval, NULL, 166},
    {0x8001AE7Cu, "b14_bsp_segment_cross", ov_b14_bsp_segment_cross, NULL, 65},
    /* batch 15: credit = mean number of instructions the original executes (callees and delay slots included) over the test
     * cases of tools/tests/test_decomp.py DecompBatch15, rounded (a lower bound of the cycle cost) */
    {0x80052598u, "b15_object_end", ov_b15_object_end, NULL, 7},
    {0x800525F8u, "b15_object_start", ov_b15_object_start, NULL, 9},
    {0x80048AE8u, "b15_clut_rect_get", ov_b15_clut_rect_get, NULL, 19},
    {0x800489E8u, "b15_colour_scale7", ov_b15_colour_scale7, NULL, 27},
    {0x80048940u, "b15_prim_template_copy", ov_b15_prim_template_copy, NULL, 115},
    {0x8002CC6Cu, "b15_ui_colour_get", ov_b15_ui_colour_get, NULL, 10},
    {0x8002E598u, "b15_pad_maps_reset", ov_b15_pad_maps_reset, NULL, 88},
    {0x8002E5F8u, "b15_pad_map_add", ov_b15_pad_map_add, NULL, 24},
    {0x8002E658u, "b15_pad_multitap_present", ov_b15_pad_multitap_present, NULL, 16},
    {0x8002E87Cu, "b15_pad_multitap_flag_set", ov_b15_pad_multitap_flag_set, NULL, 12},
    {0x8002E920u, "b15_pad_port_slot_byte", ov_b15_pad_port_slot_byte, NULL, 10},
    {0x80048864u, "b15_background_set", ov_b15_background_set, NULL, 28},
    {0x8004296Cu, "b15_progress_get", ov_b15_progress_get, NULL, 39},
    {0x80042B0Cu, "b15_progress_any_character", ov_b15_progress_any_character, NULL, 307},
    {0x8002A4B0u, "b15_marker_for_distance", ov_b15_marker_for_distance, NULL, 370},
    {0x8002A864u, "b15_object_type_of_module", ov_b15_object_type_of_module, NULL, 60},
    {0x80039A28u, "b15_char_entry28_ptr", ov_b15_char_entry28_ptr, NULL, 9},
    {0x80039510u, "b15_char_entry_table_at", ov_b15_char_entry_table_at, NULL, 19},
    {0x800252ACu, "b15_message_channels_init", ov_b15_message_channels_init, NULL, 303},
    {0x80033294u, "b15_hit_area_end", ov_b15_hit_area_end, NULL, 6},
    {0x80033C54u, "b15_ai_hop_jump_speed", ov_b15_ai_hop_jump_speed, NULL, 2},
    {0x80024654u, "b15_model_key_blend_at", ov_b15_model_key_blend_at, NULL, 175},
    {0x8002848Cu, "b15_path_yaw_get", ov_b15_path_yaw_get, NULL, 212},
    {0x800A2D7Cu, "b15_elimination_counter_reset", ov_b15_elimination_counter_reset, g_guard_b15_elimination_counter_reset, 3},
    {0x8009AAA8u, "b15_hud_sprite_shadow", ov_b15_hud_sprite_shadow, g_guard_b15_hud_sprite_shadow, 207},
    {0x80098E64u, "b15_hud_racer_panel", ov_b15_hud_racer_panel, g_guard_b15_hud_racer_panel, 1051},
    {0x80098878u, "b15_hud_score_icons", ov_b15_hud_score_icons, g_guard_b15_hud_score_icons, 1357},
    {0x8001B2B4u, "b15_sprite_draw3d", ov_b15_sprite_draw3d, NULL, 144},
    {0x80028790u, "b15_projection_setup", ov_b15_projection_setup, NULL, 1113},
    {0x80026964u, "b16_instance_clear_spin", ov_b16_instance_clear_spin, NULL, 8},
    {0x80039108u, "b16_racer_spin_clear", ov_b16_racer_spin_clear, NULL, 20},
    {0x80026938u, "b16_instance_set_spin", ov_b16_instance_set_spin, NULL, 11},
    {0x80039138u, "b16_racer_spin_set", ov_b16_racer_spin_set, NULL, 28},
    {0x8001B1B0u, "b16_bsp_plane_height_at_point", ov_b16_bsp_plane_height_at_point, NULL, 63},
    {0x8001AFA4u, "b16_bsp_hits_plane_offsets", ov_b16_bsp_hits_plane_offsets, NULL, 372},
    {0x800253D8u, "b16_model_prims_prepare", ov_b16_model_prims_prepare, NULL, 278},
    {0x80025B4Cu, "b16_model_load_parts", ov_b16_model_load_parts, NULL, 674},
    {0x80023674u, "b16_camera_shake", ov_b16_camera_shake, NULL, 7},
    {0x800B3C20u, "b16_race_camera_shake", ov_b16_race_camera_shake, g_guard_b16_race_camera_shake, 22},
    {0x8005146Cu, "b16_rect_fill", ov_b16_rect_fill, NULL, 68},
    {0x8002CCDCu, "b16_rect_frame_draw", ov_b16_rect_frame_draw, NULL, 375},
    {0x80098A90u, "b16_hud_score_panel", ov_b16_hud_score_panel, g_guard_b16_hud_score_panel, 2348},
    {0x80098BC4u, "b16_hud_score_row", ov_b16_hud_score_row, g_guard_b16_hud_score_row, 2265},
    {0x8009AB24u, "b16_hud_panel_background", ov_b16_hud_panel_background, g_guard_b16_hud_panel_background, 1183},
    {0x8002521Cu, "b16_anim_track_is_hold", ov_b16_anim_track_is_hold, NULL, 18},
    {0x800251D8u, "b16_anim_release_hold", ov_b16_anim_release_hold, NULL, 32},
    {0x8001AC6Cu, "b16_path_eval_dual", ov_b16_path_eval_dual, NULL, 167},
    {0x800285B4u, "b16_path_eval_pair", ov_b16_path_eval_pair, NULL, 361},
    {0x80028414u, "b16_path_seek_tag", ov_b16_path_seek_tag, NULL, 295},
    {0x800283F4u, "b16_path_seek_tag_from_start", ov_b16_path_seek_tag_from_start, NULL, 155},
    {0x80020798u, "b16_light_matrix_mul", ov_b16_light_matrix_mul, NULL, 60},
    {0x80020888u, "b16_light_matrix_mul_keep", ov_b16_light_matrix_mul_keep, NULL, 75},
    {0x8002054Cu, "b16_light_rows_set", ov_b16_light_rows_set, NULL, 244},
    {0x800240A0u, "b16_instance_attach_matrix", ov_b16_instance_attach_matrix, NULL, 382},
    {0x80026340u, "b16_instance_matrix_build", ov_b16_instance_matrix_build, NULL, 789},
    {0x8001A3D0u, "b16_gte_set_light_matrix", ov_b16_gte_set_light_matrix, NULL, 11},
    {0x8001A3FCu, "b16_gte_set_color_matrix", ov_b16_gte_set_color_matrix, NULL, 11},
    {0x8001A3A8u, "b16_gte_lights_default", ov_b16_gte_lights_default, NULL, 10},
    {0x8001A428u, "b16_gte_restore_back_color", ov_b16_gte_restore_back_color, NULL, 9},
    {0x800298E0u, "b16_back_color_set_indexed", ov_b16_back_color_set_indexed, NULL, 27},
    /* batch 17: credit = mean number of instructions the original executes (callees and delay slots included) over the test
     * cases of tools/tests/test_decomp.py DecompBatch17, rounded (a lower bound of the cycle cost) */
    {0x8001B6A0u, "b17_polys_transform", ov_b17_polys_transform, NULL, 271},
    {0x80028C48u, "b17_circuit_flush", ov_b17_circuit_flush, NULL, 352},
    {0x8009AEBCu, "b17_hud_panel_colour", ov_b17_hud_panel_colour, g_guard_b17_hud_panel_colour, 17},
    {0x8009AE54u, "b17_hud_panel_rect", ov_b17_hud_panel_rect, g_guard_b17_hud_panel_rect, 16},
    {0x800A0568u, "b17_point_win_banner_start", ov_b17_point_win_banner_start, g_guard_b17_point_win_banner_start, 163},
    {0x80033AD8u, "b17_ai_hint_kill", ov_b17_ai_hint_kill, NULL, 6},
    {0x800AB944u, "b17_effect_object_release", ov_b17_effect_object_release, g_guard_b17_effect_object_release, 25},
    {0x80024E8Cu, "b17_model_data_parse", ov_b17_model_data_parse, NULL, 159},
    {0x800341D0u, "b17_character_model_build", ov_b17_character_model_build, NULL, 1103},
    {0x8003AF54u, "b17_backdrop_sprite_seek", ov_b17_backdrop_sprite_seek, NULL, 66},
    {0x8003B0E8u, "b17_backdrop_kind_turn_a", ov_b17_backdrop_kind_turn_a, NULL, 151},
    {0x8003B2ACu, "b17_backdrop_kind_turn_b", ov_b17_backdrop_kind_turn_b, NULL, 151},
    {0x80027FB4u, "b17_block_groups_park", ov_b17_block_groups_park, NULL, 64},
    {0x8002740Cu, "b17_track_load_blocks", ov_b17_track_load_blocks, NULL, 1977},
    {0x8001A11Cu, "b18a_matrix_mul2", ov_b18a_matrix_mul2, NULL, 75},
    {0x8001A248u, "b18a_matrix_mul3", ov_b18a_matrix_mul3, NULL, 60},
    {0x8001A9E8u, "b18a_matrix_scale_uniform", ov_b18a_matrix_scale_uniform, NULL, 128},
    {0x8001A0A8u, "b18a_fix_sqrt", ov_b18a_fix_sqrt, NULL, 24},
    {0x80019E00u, "b18a_arc_cos", ov_b18a_arc_cos, NULL, 21},
    {0x8001A508u, "b18a_vec_div_xy", ov_b18a_vec_div_xy, NULL, 27},
    {0x8001A924u, "b18a_gte_set_rotation", ov_b18a_gte_set_rotation, NULL, 11},
    {0x8001A950u, "b18a_gte_set_translation", ov_b18a_gte_set_translation, NULL, 4},
    {0x800B7610u, "b18b_state10_exit", ov_b18b_state10_exit, g_guard_b18b_state10_exit, 20},
    {0x800B2444u, "b18b_state12_exit", ov_b18b_state12_exit, g_guard_b18b_state12_exit, 111},
    {0x800B2524u, "b18b_state14_exit", ov_b18b_state14_exit, g_guard_b18b_state14_exit, 126},
    {0x800A0E1Cu, "b18b_state50_exit", ov_b18b_state50_exit, g_guard_b18b_state50_exit, 103},
    {0x800A0E88u, "b18b_state51_exit", ov_b18b_state51_exit, g_guard_b18b_state51_exit, 103},
    {0x800A0EF4u, "b18b_state52_exit", ov_b18b_state52_exit, g_guard_b18b_state52_exit, 103},
    {0x800234D4u, "b18c_camera_set_aspect", ov_b18c_camera_set_aspect, NULL, 1167},
    {0x80023598u, "b18c_camera_screen_centre_set", ov_b18c_camera_screen_centre_set, NULL, 102},
    {0x80023220u, "b18c_camera_preset_move_target", ov_b18c_camera_preset_move_target, NULL, 65},
    {0x80096668u, "b18c_race_framing_bounds", ov_b18c_race_framing_bounds, g_guard_b18c_race_framing_bounds, 260},
    {0x80096858u, "b18c_race_framing_screen_bounds", ov_b18c_race_framing_screen_bounds, g_guard_b18c_race_framing_screen_bounds, 228},
    {0x8002DB1Cu, "b19a_pads_scan", ov_b19a_pads_scan, NULL, 226},
    {0x8002D7F8u, "b19a_pad_stick_decode", ov_b19a_pad_stick_decode, NULL, 109},
    {0x8002DA00u, "b19a_pad_analog_to_actions", ov_b19a_pad_analog_to_actions, NULL, 54},
    {0x8003AC74u, "b19a_pad_maps_for_race", ov_b19a_pad_maps_for_race, NULL, 155},
    {0x8002E75Cu, "b19a_pad_player_of_port", ov_b19a_pad_player_of_port, NULL, 31},
    {0x8003D4BCu, "b19b_particle_cluster_draw", ov_b19b_particle_cluster_draw, NULL, 781},
    {0x8003313Cu, "b19b_hit_area_update", ov_b19b_hit_area_update, NULL, 31},
    {0x800A5BB4u, "b19b_dust_effect_draw", ov_b19b_dust_effect_draw, g_guard_b19b_dust_effect_draw, 505},
    {0x800382F4u, "b19b_racer_ring_sprites_draw", ov_b19b_racer_ring_sprites_draw, NULL, 1479},
    {0x80031F6Cu, "b19c_emitter_kind0_preset", ov_b19c_emitter_kind0_preset, NULL, 22},
    {0x80031FC4u, "b19c_emitter_kind1_preset", ov_b19c_emitter_kind1_preset, NULL, 22},
    {0x8003201Cu, "b19c_emitter_kind2_preset", ov_b19c_emitter_kind2_preset, NULL, 19},
    {0x800320B0u, "b19c_emitter_kind3_preset", ov_b19c_emitter_kind3_preset, NULL, 20},
    {0x80032068u, "b19c_emitter_kind4_preset", ov_b19c_emitter_kind4_preset, NULL, 18},
    {0x800321F0u, "b19c_emitter_kind7_preset", ov_b19c_emitter_kind7_preset, NULL, 21},
    {0x800322E8u, "b19c_emitter_kind9_preset", ov_b19c_emitter_kind9_preset, NULL, 19},
    {0x8003268Cu, "b19c_emitter_kind10_preset", ov_b19c_emitter_kind10_preset, NULL, 17},
    {0x800326D0u, "b19c_emitter_kind11_preset", ov_b19c_emitter_kind11_preset, NULL, 22},
    {0x8003276Cu, "b19c_emitter_kind12_preset", ov_b19c_emitter_kind12_preset, NULL, 16},
    /* batch 20 20a: credit = the original's straight-line length (kind 8: the mean of its two paths, rounded) */
    {0x80032244u, "b20a_emitter_kind8_preset", ov_b20a_emitter_kind8_preset, NULL, 29},
    {0x80032100u, "b20a_emitter_kind15_preset", ov_b20a_emitter_kind15_preset, NULL, 29},
    {0x80032174u, "b20a_emitter_kind16_preset", ov_b20a_emitter_kind16_preset, NULL, 31},
    {0x8003237Cu, "b20a_emitter_kind18_preset", ov_b20a_emitter_kind18_preset, NULL, 20},
    {0x800323CCu, "b20a_emitter_kind19_preset", ov_b20a_emitter_kind19_preset, NULL, 25},
    {0x80032468u, "b20a_emitter_kind20_preset", ov_b20a_emitter_kind20_preset, NULL, 21},
    {0x80032508u, "b20a_emitter_kind22_preset", ov_b20a_emitter_kind22_preset, NULL, 30},
    {0x80032628u, "b20a_emitter_kind24_preset", ov_b20a_emitter_kind24_preset, NULL, 25},
    {0x800327ACu, "b20a_emitter_kind26_preset", ov_b20a_emitter_kind26_preset, NULL, 32},
    /* batch 20 20b: credit = the mean instruction count of the original over the test cases (callees and delay slots included) */
    {0x80093688u, "b20b_racer_ai_speed_zone", ov_b20b_racer_ai_speed_zone, g_guard_b20b_racer_ai_speed_zone, 77},
    {0x80029504u, "b20b_racing_node_at", ov_b20b_racing_node_at, NULL, 292},
    {0x8002E990u, "b20b_ai_level_from_circuit", ov_b20b_ai_level_from_circuit, NULL, 86},
    {0x8001ADE0u, "b20b_bsp_node_edge", ov_b20b_bsp_node_edge, NULL, 39},
    {0x80024F80u, "b20b_anim_init", ov_b20b_anim_init, NULL, 43},
    /* batch 20 20c: credit = the mean instruction count of the original over the test cases (callees and delay slots included) */
    {0x800B00A8u, "b20c_powerup0_effect_start", ov_b20c_powerup0_effect_start, g_guard_b20c_powerup0_effect_start, 419},
    {0x800B020Cu, "b20c_powerup0_effect_end", ov_b20c_powerup0_effect_end, g_guard_b20c_powerup0_effect_end, 331},
    {0x800AFB1Cu, "b20c_shrink_effect_start", ov_b20c_shrink_effect_start, g_guard_b20c_shrink_effect_start, 27},
    {0x800ACE2Cu, "b20c_flatten_effect_update", ov_b20c_flatten_effect_update, g_guard_b20c_flatten_effect_update, 110},
    {0x800AD294u, "b20c_blast_victim_tint_start", ov_b20c_blast_victim_tint_start, g_guard_b20c_blast_victim_tint_start, 238},
    {0x800B01B8u, "b20c_effect_grow300", ov_b20c_effect_grow300, g_guard_b20c_effect_grow300, 78},
    /* batch 21 21a: credit = the mean instruction count of the original over the test cases (callees and delay slots included) */
    {0x800BC58Cu, "b21a_obj_kind4_tick", ov_b21a_obj_kind4_tick, g_guard_b21a_obj_kind4_tick, 224},
    {0x800BCA04u, "b21a_obj_kind54_tick", ov_b21a_obj_kind54_tick, g_guard_b21a_obj_kind54_tick, 73},
    {0x800BBD08u, "b21a_obj_kind62_tick", ov_b21a_obj_kind62_tick, g_guard_b21a_obj_kind62_tick, 32},
    {0x800BD4BCu, "b21a_obj_kind65_tick", ov_b21a_obj_kind65_tick, g_guard_b21a_obj_kind65_tick, 31},
    {0x800BC098u, "b21a_obj_kind61_draw", ov_b21a_obj_kind61_draw, g_guard_b21a_obj_kind61_draw, 141},
    {0x800BD528u, "b21a_obj_kind66_draw", ov_b21a_obj_kind66_draw, g_guard_b21a_obj_kind66_draw, 104},
    /* batch 21 21b: credit = the mean instruction count of the original over the test cases (callees and delay slots included) */
    {0x800ABB94u, "b21b_attack_indicator_a_start", ov_b21b_attack_indicator_a_start, g_guard_b21b_attack_indicator_a_start, 264},
    {0x800ABC98u, "b21b_attack_indicator_a_update", ov_b21b_attack_indicator_a_update, g_guard_b21b_attack_indicator_a_update, 109},
    {0x800ABD74u, "b21b_attack_indicator_b_start", ov_b21b_attack_indicator_b_start, g_guard_b21b_attack_indicator_b_start, 156},
    {0x800ABE00u, "b21b_attack_indicator_b_update", ov_b21b_attack_indicator_b_update, g_guard_b21b_attack_indicator_b_update, 162},
    {0x800ACF04u, "b21b_stun_area_start", ov_b21b_stun_area_start, g_guard_b21b_stun_area_start, 291},
    {0x800AD47Cu, "b21b_splash_effect_start", ov_b21b_splash_effect_start, g_guard_b21b_splash_effect_start, 212},
    /* batch 21 21c: credit = the mean instruction count of the original over the test cases (callees and delay slots included) */
    {0x800AC4B4u, "b21c_fall_effect10_update", ov_b21c_fall_effect10_update, g_guard_b21c_fall_effect10_update, 113},
    {0x800AC608u, "b21c_fall_effect10_draw", ov_b21c_fall_effect10_draw, g_guard_b21c_fall_effect10_draw, 361},
    {0x800A8764u, "b21c_fall_effect13_update", ov_b21c_fall_effect13_update, g_guard_b21c_fall_effect13_update, 234},
    {0x800AC940u, "b21c_fall_burn_effect_start", ov_b21c_fall_burn_effect_start, g_guard_b21c_fall_burn_effect_start, 392},
    {0x800AC2B0u, "b21c_reentry_aura_effect_start", ov_b21c_reentry_aura_effect_start, g_guard_b21c_reentry_aura_effect_start, 236},
    {0x800AC36Cu, "b21c_reentry_aura_effect_update", ov_b21c_reentry_aura_effect_update, g_guard_b21c_reentry_aura_effect_update, 80},
    /* batch 22 22a: credit = the mean instruction count of the original over the test cases (callees and delay slots included) */
    {0x800B3390u, "b22a_state15_exit", ov_b22a_state15_exit, g_guard_b22a_state15_exit, 22},
    {0x800B2BD8u, "b22a_state16_exit", ov_b22a_state16_exit, g_guard_b22a_state16_exit, 118},
    {0x800B33E8u, "b22a_state17_exit", ov_b22a_state17_exit, g_guard_b22a_state17_exit, 56},
    {0x800B25E4u, "b22a_state21_exit", ov_b22a_state21_exit, g_guard_b22a_state21_exit, 52},
    {0x800B26E4u, "b22a_state25_exit", ov_b22a_state25_exit, g_guard_b22a_state25_exit, 111},
    {0x800B2768u, "b22a_state26_exit", ov_b22a_state26_exit, g_guard_b22a_state26_exit, 116},
    {0x800B2A80u, "b22a_state27_exit", ov_b22a_state27_exit, g_guard_b22a_state27_exit, 120},
    {0x800B29ECu, "b22a_state28_exit", ov_b22a_state28_exit, g_guard_b22a_state28_exit, 135},
    /* batch 22 22b: credit = the mean instruction count of the original over the test cases (callees and delay slots included) */
    {0x800B2918u, "b22b_state29_exit", ov_b22b_state29_exit, g_guard_b22b_state29_exit, 111},
    {0x800B2800u, "b22b_state30_exit", ov_b22b_state30_exit, g_guard_b22b_state30_exit, 116},
    {0x800B2D10u, "b22b_state31_exit", ov_b22b_state31_exit, g_guard_b22b_state31_exit, 115},
    {0x800B288Cu, "b22b_state32_exit", ov_b22b_state32_exit, g_guard_b22b_state32_exit, 113},
    {0x800B2CCCu, "b22b_state35_exit", ov_b22b_state35_exit, g_guard_b22b_state35_exit, 17},
    {0x800B2D9Cu, "b22b_state36_exit", ov_b22b_state36_exit, g_guard_b22b_state36_exit, 168},
    {0x800B2EA4u, "b22b_state37_exit", ov_b22b_state37_exit, g_guard_b22b_state37_exit, 114},
    {0x800B2F30u, "b22b_state38_exit", ov_b22b_state38_exit, g_guard_b22b_state38_exit, 114},
    /* batch 22 22c (EXE, no guard): credit = the mean instruction count of the original over the test cases (callees and delay slots included); VSyncPadScan at the game's 1 to 4 pads, CircuitCellsAll over lists of at most 400 words (the real lists are not known offline) */
    {0x8002D1D8u, "b22c_pad_buttons_to_actions", ov_b22c_pad_buttons_to_actions, NULL, 245},
    {0x800241E4u, "b22c_frame_delta_ticks", ov_b22c_frame_delta_ticks, NULL, 60},
    {0x80047294u, "b22c_vsync_pad_scan", ov_b22c_vsync_pad_scan, NULL, 346},
    {0x8001FF80u, "b22c_set_ot_window", ov_b22c_set_ot_window, NULL, 22},
    {0x80028044u, "b22c_circuit_cells_all", ov_b22c_circuit_cells_all, NULL, 233},
    /* batch 23 23a: credit = the mean instruction count of the original over the test cases (callees and delay slots included) */
    {0x800B0F58u, "b23a_state23_exit", ov_b23a_state23_exit, g_guard_b23a_state23_exit, 186},
    {0x800B2FC0u, "b23a_state39_exit", ov_b23a_state39_exit, g_guard_b23a_state39_exit, 121},
    {0x800B30C0u, "b23a_state41_exit", ov_b23a_state41_exit, g_guard_b23a_state41_exit, 19},
    {0x800B3184u, "b23a_state43_exit", ov_b23a_state43_exit, g_guard_b23a_state43_exit, 118},
    {0x800B3220u, "b23a_state44_exit", ov_b23a_state44_exit, g_guard_b23a_state44_exit, 114},
    {0x800B3558u, "b23a_state46_exit", ov_b23a_state46_exit, g_guard_b23a_state46_exit, 117},
    {0x800B35F4u, "b23a_state47_exit", ov_b23a_state47_exit, g_guard_b23a_state47_exit, 17},
    {0x800B347Cu, "b23a_state49_exit", ov_b23a_state49_exit, g_guard_b23a_state49_exit, 17},
    /* batch 23 23b: credit = the mean instruction count of the original over the test cases (callees and delay slots included) */
    {0x800B139Cu, "b23b_state14_enter", ov_b23b_state14_enter, g_guard_b23b_state14_enter, 34},
    {0x800B21E8u, "b23b_state15_enter", ov_b23b_state15_enter, g_guard_b23b_state15_enter, 34},
    {0x800B1A14u, "b23b_state33_enter", ov_b23b_state33_enter, g_guard_b23b_state33_enter, 94},
    {0x8009B3C4u, "b23b_state2_enter", ov_b23b_state2_enter, g_guard_b23b_state2_enter, 191},
    {0x8009C26Cu, "b23b_state1_update", ov_b23b_state1_update, g_guard_b23b_state1_update, 108},
    {0x800BB0A4u, "b23b_race_obj_type2_draw", ov_b23b_race_obj_type2_draw, g_guard_b23b_race_obj_type2_draw, 223},
    /* batch 23 23c: all EXE (no guard). Credits: the presets' straight-line length (every case runs it all); kind 6 two paths (24 / 28), mean rounded up;
     * the particle handlers the mean of the test sample (callees and delay slots included) */
    {0x80032334u, "b23c_emitter_kind17_preset", ov_b23c_emitter_kind17_preset, NULL, 18},
    {0x800324BCu, "b23c_emitter_kind21_preset", ov_b23c_emitter_kind21_preset, NULL, 19},
    {0x80032728u, "b23c_emitter_kind25_preset", ov_b23c_emitter_kind25_preset, NULL, 17},
    {0x800325B8u, "b23c_emitter_kind6_hook", ov_b23c_emitter_kind6_hook, NULL, 26},
    {0x80040C28u, "b23c_particle_type9_start", ov_b23c_particle_type9_start, NULL, 175},
    {0x800410A4u, "b23c_particle_type21_start", ov_b23c_particle_type21_start, NULL, 133},
    {0x80040E18u, "b23c_particle_type28_update", ov_b23c_particle_type28_update, NULL, 52},
    /* batch 24 24a: all EXE (no guard). Credits: the straight-line length of each original up to its jr ra, delay slot included (no branch, no loop: every call runs it all) */
    {0x80029224u, "b24a_floor_dir_patterns_set", ov_b24a_floor_dir_patterns_set, NULL, 8},
    {0x80029244u, "b24a_floor_dir_patterns_clear", ov_b24a_floor_dir_patterns_clear, NULL, 5},
    {0x800293F8u, "b24a_camera_zones_set", ov_b24a_camera_zones_set, NULL, 7},
    {0x80029414u, "b24a_camera_zones_clear", ov_b24a_camera_zones_clear, NULL, 5},
    {0x80029300u, "b24a_floor_trigger_patterns_set", ov_b24a_floor_trigger_patterns_set, NULL, 7},
    {0x8002931Cu, "b24a_floor_trigger_patterns_clear", ov_b24a_floor_trigger_patterns_clear, NULL, 5},
    {0x8002937Cu, "b24a_floor_material_patterns_set", ov_b24a_floor_material_patterns_set, NULL, 7},
    {0x80029398u, "b24a_floor_material_patterns_clear", ov_b24a_floor_material_patterns_clear, NULL, 5},
    {0x8002A648u, "b24a_materials_set", ov_b24a_materials_set, NULL, 7},
    {0x8002A664u, "b24a_materials_clear", ov_b24a_materials_clear, NULL, 5},
    /* batch 24 24b: all EXE (no guard). Credits: the instruction count of each original up to its jr ra, delay slot included, on the shortest path (RacingLineSet with a count
     * <= 0; RaceTuningLoad with 44 words that need no conversion; the others have no branch and no loop) */
    {0x8002A474u, "b24b_markers_set", ov_b24b_markers_set, NULL, 10},
    {0x8002A49Cu, "b24b_markers_clear", ov_b24b_markers_clear, NULL, 5},
    {0x80029474u, "b24b_racing_line_set", ov_b24b_racing_line_set, NULL, 10},
    {0x800294A8u, "b24b_racing_line_clear", ov_b24b_racing_line_clear, NULL, 7},
    {0x8002A050u, "b24b_pickups_set", ov_b24b_pickups_set, NULL, 37},
    {0x8002A0E4u, "b24b_pickups_clear", ov_b24b_pickups_clear, NULL, 5},
    {0x80027D50u, "b24b_circuit_pointers_clear", ov_b24b_circuit_pointers_clear, NULL, 7},
    {0x800299F8u, "b24b_race_tuning_default", ov_b24b_race_tuning_default, NULL, 5},
    {0x80029910u, "b24b_race_tuning_load", ov_b24b_race_tuning_load, NULL, 500},
    /* batch 24 24c: all EXE (no guard). Credits: the instruction count of each original up to its jr ra, delay slot included, on the shortest path that does not decline (the
     * blob / path registers with a count <= 0, ObjectModulesCount with a count <= 0 and an empty mask; the others have no branch or loop) */
    {0x80028380u, "b24c_chunk_blob_tables_clear", ov_b24c_chunk_blob_tables_clear, NULL, 62},
    {0x800282C0u, "b24c_chunk_blobs_register", ov_b24c_chunk_blobs_register, NULL, 9},
    {0x80028320u, "b24c_chunk_paths_register", ov_b24c_chunk_paths_register, NULL, 9},
    {0x800291E8u, "b24c_tt_chunk_handler", ov_b24c_tt_chunk_handler, NULL, 14},
    {0x80039A94u, "b24c_chunk_set_ptr_800682a4", ov_b24c_chunk_set_ptr_800682a4, NULL, 5},
    {0x80039A54u, "b24c_chunk_set_char_record_ptr", ov_b24c_chunk_set_char_record_ptr, NULL, 16},
    {0x8002A8A8u, "b24c_object_modules_count", ov_b24c_object_modules_count, NULL, 245},
    /* batch 25 25a: all EXE (no guard). Credits: the instruction count of each original up to its jr ra, delay slot included, on the shortest path that does not decline (MenuSetItemLink
     * with an item count of 0; the others have no branch and no loop) */
    {0x8006248Cu, "b25a_menu_set_style", ov_b25a_menu_set_style, NULL, 2},
    {0x800625F0u, "b25a_menu_set_parent", ov_b25a_menu_set_parent, NULL, 2},
    {0x800624F4u, "b25a_menu_set_vertical", ov_b25a_menu_set_vertical, NULL, 8},
    {0x800624D0u, "b25a_menu_set_wrap", ov_b25a_menu_set_wrap, NULL, 9},
    {0x800628C8u, "b25a_menu_set_screen_callbacks", ov_b25a_menu_set_screen_callbacks, NULL, 8},
    {0x80062AE4u, "b25a_menu_set_input_masks", ov_b25a_menu_set_input_masks, NULL, 15},
    {0x800625F8u, "b25a_menu_set_item_link", ov_b25a_menu_set_item_link, NULL, 15},
    /* batch 25 25b: all EXE (no guard). Credits: the instruction count of each original up to its jr ra, delay slot included (no branch except two fixed 8-pass loops, no early exit) */
    {0x800612C0u, "b25b_menu_add_back", ov_b25b_menu_add_back, NULL, 112},
    {0x80061410u, "b25b_menu_add_link", ov_b25b_menu_add_link, NULL, 119},
    {0x80060F10u, "b25b_menu_add_button", ov_b25b_menu_add_button, NULL, 224},
    {0x800610ECu, "b25b_menu_add_toggle", ov_b25b_menu_add_toggle, NULL, 222},
    {0x80060B40u, "b25b_menu_add_choice", ov_b25b_menu_add_choice, NULL, 227},
    /* batch 25 25c: all EXE (no guard). Credits: the instruction count of each original up to its jr ra, delay slot included (the handled path of Rect8ToVram, 37 minus the 3 instructions of its `break` block; the break and odd-out paths decline) */
    {0x8002E8D4u, "b25c_pad_multitap_flag_get", ov_b25c_pad_multitap_flag_get, NULL, 8},
    {0x8002E948u, "b25c_pad_port_in_use", ov_b25c_pad_port_in_use, NULL, 10},
    {0x8001AC04u, "b25c_gte_set_screen_offset", ov_b25c_gte_set_screen_offset, NULL, 10},
    {0x80048A54u, "b25c_rect8_to_vram", ov_b25c_rect8_to_vram, NULL, 34},
    /* batch 26 26a: GAME.BIN (4-word guards). Credits: the instruction count of each original up to its jr ra, delay slot included, on the shortest path that does not decline (the null racer for the five
     * that test it, 4; RacerEffectUnlink2 has no null test: lw, nop, bne, nop, jr, nop = 6) */
    {0x800AFD98u, "b26a_racer_set_confused", ov_b26a_racer_set_confused, g_guard_b26a_racer_set_confused, 4},
    {0x800AFDB8u, "b26a_racer_set_confused2", ov_b26a_racer_set_confused2, g_guard_b26a_racer_set_confused2, 4},
    {0x800AFD60u, "b26a_size_effect_end", ov_b26a_size_effect_end, g_guard_b26a_size_effect_end, 4},
    {0x800AFF10u, "b26a_confused_effect_end", ov_b26a_confused_effect_end, g_guard_b26a_confused_effect_end, 4},
    {0x800AFFBCu, "b26a_float_effect_start", ov_b26a_float_effect_start, g_guard_b26a_float_effect_start, 4},
    {0x800ABEC0u, "b26a_racer_effect_unlink2", ov_b26a_racer_effect_unlink2, g_guard_b26a_racer_effect_unlink2, 6},
    /* batch 26 26a, second part (the five that call core functions): credits = the shortest handled path of the original, callees and delay slots included */
    {0x800AFEBCu, "b26a_effect_fade_out250", ov_b26a_effect_fade_out250, g_guard_b26a_effect_fade_out250, 80},
    {0x800AFFE4u, "b26a_effect_fade_out500", ov_b26a_effect_fade_out500, g_guard_b26a_effect_fade_out500, 80},
    {0x800B040Cu, "b26a_effect_grow327", ov_b26a_effect_grow327, g_guard_b26a_effect_grow327, 76},
    {0x800AD270u, "b26a_blast_wave_effect_end", ov_b26a_blast_wave_effect_end, g_guard_b26a_blast_wave_effect_end, 15},
    {0x800ABB0Cu, "b26a_state34_fx_end", ov_b26a_state34_fx_end, g_guard_b26a_state34_fx_end, 36},
    /* batch 26 26b: GAME.BIN (4-word guards). Credits: the instruction count of the original on the shortest path it handles, callees included (ObjKind65Draw: jr ra, nop = 2) */
    {0x8009AD0Cu, "b26b_hud_clock_icon", ov_b26b_hud_clock_icon, g_guard_b26b_hud_clock_icon, 78},
    {0x800BA7CCu, "b26b_obj_kind17_reset", ov_b26b_obj_kind17_reset, g_guard_b26b_obj_kind17_reset, 37},
    {0x800BC930u, "b26b_obj_kind53_draw", ov_b26b_obj_kind53_draw, g_guard_b26b_obj_kind53_draw, 10},
    {0x800BD3F4u, "b26b_obj_kind64_draw", ov_b26b_obj_kind64_draw, g_guard_b26b_obj_kind64_draw, 69},
    {0x800BD51Cu, "b26b_obj_kind65_draw", ov_b26b_obj_kind65_draw, g_guard_b26b_obj_kind65_draw, 2},
    {0x800A4550u, "b26b_state0_update", ov_b26b_state0_update, g_guard_b26b_state0_update, 24},
    /* batch 26 26c: all EXE (no guard). Credits: the instruction count of the original on the shortest path it handles (callee included) */
    {0x8002C3BCu, "b26c_cd_mode_set", ov_b26c_cd_mode_set, NULL, 5},
    {0x8002FF0Cu, "b26c_file_load_state_init", ov_b26c_file_load_state_init, NULL, 18},
    {0x8002FDD0u, "b26c_circuit_file_name", ov_b26c_circuit_file_name, NULL, 13},
    {0x8002C13Cu, "b26c_cd_task_field12_set", ov_b26c_cd_task_field12_set, NULL, 3},
    {0x8002E970u, "b26c_descriptor_flag_clear", ov_b26c_descriptor_flag_clear, NULL, 2},
    {0x8002E978u, "b26c_sector_hook_stub", ov_b26c_sector_hook_stub, NULL, 2},
    {0x8002F0A8u, "b26c_race_character_mask_build", ov_b26c_race_character_mask_build, NULL, 22},
    {0x8002EBD0u, "b26c_record_times_from_profiles", ov_b26c_record_times_from_profiles, NULL, 21},
    /* batch 27 27a: all EXE (no guard). Credits: the instruction count of the original on the shortest path it handles (callees included) */
    {0x80027190u, "b27a_node_set_shade", ov_b27a_node_set_shade, NULL, 6},
    {0x800271A8u, "b27a_node_set_bias", ov_b27a_node_set_bias, NULL, 6},
    {0x800271C0u, "b27a_node_set_mesh_flags", ov_b27a_node_set_mesh_flags, NULL, 12},
    {0x80024630u, "b27a_sheets_reset", ov_b27a_sheets_reset, NULL, 9},
    {0x800245F4u, "b27a_sheets_set", ov_b27a_sheets_set, NULL, 8},
    {0x80023FA0u, "b27a_object_records_set", ov_b27a_object_records_set, NULL, 237},
    {0x80031290u, "b27a_effect_object_end", ov_b27a_effect_object_end, NULL, 23},
    {0x80031330u, "b27a_effect_walk_match", ov_b27a_effect_walk_match, NULL, 10},
    /* batch 27 27b: six EXE (no guard) and two GAME.BIN (4-word guard). Credits: the instruction count of the original on the shortest path it handles (callees included) */
    {0x80040B50u, "b27b_particle_type25_update", ov_b27b_particle_type25_update, NULL, 5},
    {0x80040CBCu, "b27b_particle_type9_update", ov_b27b_particle_type9_update, NULL, 5},
    {0x800406E8u, "b27b_particle_fade_end_update", ov_b27b_particle_fade_end_update, NULL, 6},
    {0x80040F90u, "b27b_particle_type20_update", ov_b27b_particle_type20_update, NULL, 7},
    {0x80032430u, "b27b_emitter_kind23_preset", ov_b27b_emitter_kind23_preset, NULL, 14},
    {0x80032580u, "b27b_emitter_kind6_preset", ov_b27b_emitter_kind6_preset, NULL, 14},
    {0x800AD17Cu, "b27b_disc_flash_effect6_start", ov_b27b_disc_flash_effect6_start, g_guard_b27b_disc_flash_effect6_start, 147},
    {0x800AD518u, "b27b_effect64_start", ov_b27b_effect64_start, g_guard_b27b_effect64_start, 407},
    /* batch 27 27c: seven EXE (no guard) and one GAME.BIN (4-word guard). Credits: the instruction count of the original on the shortest path it handles (callees included) */
    {0x8003B72Cu, "b27c_backdrop_sprite_drift", ov_b27c_backdrop_sprite_drift, NULL, 35},
    {0x8003AE70u, "b27c_backdrop_sprite_wrap", ov_b27c_backdrop_sprite_wrap, NULL, 39},
    {0x8003B1CCu, "b27c_backdrop_kind_damp", ov_b27c_backdrop_kind_damp, NULL, 42},
    {0x8003B490u, "b27c_backdrop_kind_bounce", ov_b27c_backdrop_kind_bounce, NULL, 82},
    {0x80042FBCu, "b27c_player_circuit_open", ov_b27c_player_circuit_open, NULL, 39},
    {0x80047A18u, "b27c_overlay_switch_allowed", ov_b27c_overlay_switch_allowed, NULL, 31},
    {0x80044824u, "b27c_record16_clear", ov_b27c_record16_clear, NULL, 7},
    {0x800BAE48u, "b27c_race_obj_type1_slot0", ov_b27c_race_obj_type1_slot0, g_guard_b27c_race_obj_type1_slot0, 28},
    /* batch 28 28a: three EXE (no guard). Credits: the instruction count of the original on the shortest path it handles (callees included), measured by DecompBatch28a.test_zz_credits. */
    {0x80041E58u, "b28a_player_level_single", ov_b28a_player_level_single, NULL, 132},
    {0x800434F0u, "b28a_profile_feature_earned", ov_b28a_profile_feature_earned, NULL, 31},
    {0x8002C634u, "b28a_cheat_code_detector", ov_b28a_cheat_code_detector, NULL, 64},
    /* batch 28 28b: four EXE (no guard) and one GAME.BIN (4-word guard). Credits: the instruction count of the original on the shortest path it handles (callees included), measured by DecompBatch28b.test_zz_credits. */
    {0x800260E8u, "b28b_model_instance_copy", ov_b28b_model_instance_copy, NULL, 64},
    {0x800447ACu, "b28b_vibration_init", ov_b28b_vibration_init, NULL, 142},
    {0x8002F860u, "b28b_pad_port_label_by_port", ov_b28b_pad_port_label_by_port, NULL, 54},
    {0x8002114Cu, "b28b_code_jumps_relocate", ov_b28b_code_jumps_relocate, NULL, 4},
    {0x8009B034u, "b28b_hud_nop", ov_b28b_hud_nop, g_guard_b28b_hud_nop, 2},
    /* batch 28 28c: one EXE (no guard). Credit: the instruction count of the original on the shortest path it handles, measured by DecompBatch28c.test_zz_credits. */
    {0x8001C330u, "b28c_cell_polys_collect", ov_b28c_cell_polys_collect, NULL, 130},
    /* batch 29 29a: one GAME.BIN (4-word guard). Credit: the instruction count of the original on its one path (the 12 MatrixApply calls included), measured by DecompBatch29a.test_zz_credits. */
    {0x8009250Cu, "b29a_racer_probe_segments", ov_b29a_racer_probe_segments, g_guard_b29a_racer_probe_segments, 1123},
    /* batch 29 29b: one GAME.BIN (4-word guard). Credit: the instruction count of the original on the shortest path it handles (ClockNow included, no racer drawn), measured by DecompBatch29b.test_zz_credits. */
    {0x800B6668u, "b29b_hud_target_markers", ov_b29b_hud_target_markers, g_guard_b29b_hud_target_markers, 100},
    /* batch 29 29c: one EXE (no guard). Credit: the instruction count of the original on the shortest path it handles, measured by DecompBatch29c.test_zz_credits. */
    {0x8001E0E0u, "b29c_sheet_draw_simple", ov_b29c_sheet_draw_simple, NULL, 75},
    /* batch 30 30a: one TOURNSEL.BIN overlay function (4-word guard that matches only TOURNSEL). Credit: the instruction count of the original on the shortest path it handles (no player flag: no draw), measured by DecompBatch30a.test_zz_credits. */
    {0x80085728u, "b30a_tournsel_confirm_icons_draw", ov_b30a_tournsel_confirm_icons_draw, g_guard_b30a_tournsel_confirm_icons_draw, 39},
    /* batch 30 30b: one EXE (no guard). Credit: the instruction count of the original on the shortest path it handles, measured by DecompBatch30b.test_zz_credits. */
    {0x8001CFB4u, "b30b_sheet_draw_cells", ov_b30b_sheet_draw_cells, NULL, 117},
    /* batch 30 30c: one EXE (no guard). Credit: the instruction count of the original on the shortest path it handles, measured by DecompBatch30c.test_zz_credits. */
    {0x8001EBC4u, "b30c_mesh_draw", ov_b30c_mesh_draw, NULL, 73},
    /* batch 31 31a: two EXE functions (no guard). Credit: the instruction count of the original on the shortest path it handles, measured by DecompBatch31a.test_zz_credits. */
    {0x8001CBB0u, "b31a_sheet_draw_view", ov_b31a_sheet_draw_view, NULL, 1271},
    {0x800439A0u, "b31a_profile_apply_features", ov_b31a_profile_apply_features, NULL, 3699},
    /* batch 31 31b: one EXE function (no guard) and one GAME.BIN overlay function (4-word guard). Credit: the instruction count of the original on the shortest path it handles, measured by DecompBatch31b.test_zz_credits. */
    {0x80020A28u, "b31b_circuit_block_draw", ov_b31b_circuit_block_draw, NULL, 1288},
    {0x80085B38u, "b31b_object_modules_hook", ov_b31b_object_modules_hook, g_guard_b31b_object_modules_hook, 18925},
    /* batch 31 31c: one EXE function (no guard). Credit: the instruction count of the original on the shortest path it handles, measured by DecompBatch31c.test_zz_credits. */
    {0x80026A2Cu, "b31c_node_draw", ov_b31c_node_draw, NULL, 18},
    /* batch 32 32a: two EXE functions (no guard). Credit: the instruction count of the original on the shortest path it handles (an empty list), measured by DecompBatch32a.test_zz_credits. */
    {0x800243BCu, "b32a_sheets_draw", ov_b32a_sheets_draw, NULL, 25},
    {0x80027A5Cu, "b32a_circuit_draw_visible", ov_b32a_circuit_draw_visible, NULL, 184},
    /* batch 33 33a: three EXE functions (no guard) and one GAME.BIN overlay function (4-word guard). Credit: the instruction count of the original on the shortest path it handles, measured by DecompBatch33a.test_zz_credits. */
    {0x80039988u, "b33a_racer_size_set", ov_b33a_racer_size_set, NULL, 51},
    {0x8003A684u, "b33a_ease_curve", ov_b33a_ease_curve, NULL, 15},
    {0x80035C8Cu, "b33a_race_settings_feature_scale", ov_b33a_race_settings_feature_scale, NULL, 15},
    {0x80093ED4u, "b33a_racer_gravity", ov_b33a_racer_gravity, g_guard_b33a_racer_gravity, 33},
    /* batch 33 33b: two EXE functions (no guard). Credit: the instruction count of the original on the shortest path it handles (CameraPresetSetTarget: a preset of 12 or more; RacerSetPosition: no instance), measured by DecompBatch33b.test_zz_credits. */
    {0x800228F4u, "b33b_camera_preset_set_target", ov_b33b_camera_preset_set_target, NULL, 32},
    {0x80034B88u, "b33b_racer_set_position", ov_b33b_racer_set_position, NULL, 32},
    /* batch 33 33c: two EXE functions (no guard). Credit: the instruction count of the original on the shortest path it handles, measured by DecompBatch33c.test_zz_credits. */
    {0x800219D4u, "b33c_camera_pose_build", ov_b33c_camera_pose_build, NULL, 401},
    {0x8003689Cu, "b33c_racer_countdown_rev", ov_b33c_racer_countdown_rev, NULL, 17},
    /* batch 34 34a: three EXE functions (no guard). Credit: the instruction count of the original on the shortest path it handles (callees counted), measured by DecompBatch34a.test_zz_credits. */
    {0x80028508u, "b34a_path_yaw_pitch_get", ov_b34a_path_yaw_pitch_get, NULL, 250},
    {0x8002864Cu, "b34a_path_mark_values_get", ov_b34a_path_mark_values_get, NULL, 30},
    {0x8002A0F8u, "b34a_zone_formation_point", ov_b34a_zone_formation_point, NULL, 133},
    /* batch 34 34b: two EXE functions (no guard) and one GAME.BIN overlay function (4-word guard). Credit: the instruction count of the original on the shortest path it handles (LoadProgress: started >= count; TransitionBarsDraw: both bars, mode 0 colour; RacerYawSpinStep: interval not reached; ClockNow included), measured by DecompBatch34b.test_zz_credits. */
    {0x8002A9A8u, "b34b_load_progress", ov_b34b_load_progress, NULL, 17},
    {0x80033D1Cu, "b34b_transition_bars_draw", ov_b34b_transition_bars_draw, NULL, 101},
    {0x800948C4u, "b34b_racer_yaw_spin_step", ov_b34b_racer_yaw_spin_step, g_guard_b34b_racer_yaw_spin_step, 48},
    /* batch 35 35a: two GAME.BIN overlay functions (4-word guards). Credit: the instruction count of the original on the shortest path it handles (callees counted), measured by DecompBatch35a.test_zz_credits. */
    {0x800BB8F8u, "b35a_arc_flight_init", ov_b35a_arc_flight_init, g_guard_b35a_arc_flight_init, 158},
    {0x800BCDA4u, "b35a_obj_kind44_slot_draw", ov_b35a_obj_kind44_slot_draw, g_guard_b35a_obj_kind44_slot_draw, 62},
    /* batch 35 35b: three GAME.BIN overlay functions (4-word guards). Credit: the instruction count of the original on the shortest path it handles (callees counted), measured by DecompBatch35b.test_zz_credits. */
    {0x800A5978u, "b35b_dust_effect_start", ov_b35b_dust_effect_start, g_guard_b35b_dust_effect_start, 206},
    {0x800A5CDCu, "b35b_effect_disc_draw", ov_b35b_effect_disc_draw, g_guard_b35b_effect_disc_draw, 325},
    {0x800A80F0u, "b35b_splash_effect_draw", ov_b35b_splash_effect_draw, g_guard_b35b_splash_effect_draw, 327},
    /* batch 36 36a: three GAME.BIN overlay functions (4-word guards). Credit: the instruction count of the original on the shortest path it handles (callees counted), measured by DecompBatch36a.test_zz_credits. */
    {0x800AB610u, "b36a_reentry_aura_effect_draw", ov_b36a_reentry_aura_effect_draw, g_guard_b36a_reentry_aura_effect_draw, 27},
    {0x800AAF6Cu, "b36a_racer_gauge_ring_draw", ov_b36a_racer_gauge_ring_draw, g_guard_b36a_racer_gauge_ring_draw, 368},
    {0x800A8F4Cu, "b36a_attack_indicator_a_draw", ov_b36a_attack_indicator_a_draw, g_guard_b36a_attack_indicator_a_draw, 346},
    /* batch 36 36b: three GAME.BIN overlay functions (4-word guards). Credit: the instruction count of the original on the shortest path it handles (callees counted), measured by DecompBatch36b.test_zz_credits. */
    {0x800B5F4Cu, "b36b_racers_sort_by_distance_from", ov_b36b_racers_sort_by_distance_from, g_guard_b36b_racers_sort_by_distance_from, 65},
    {0x800B56BCu, "b36b_attack_targets", ov_b36b_attack_targets, g_guard_b36b_attack_targets, 52},
    {0x800B8AD8u, "b36b_obj_kind8_tick", ov_b36b_obj_kind8_tick, g_guard_b36b_obj_kind8_tick, 128},
    /* batch 37 37a: three GAME.BIN overlay functions (4-word guards). Credit: the instruction count of the original on the shortest path it handles (callees counted), measured by DecompBatch37a.test_zz_credits. */
    {0x800A88DCu, "b37a_attack_indicator_b_draw", ov_b37a_attack_indicator_b_draw, g_guard_b37a_attack_indicator_b_draw, 346},
    {0x800A5F10u, "b37a_effect64_draw", ov_b37a_effect64_draw, g_guard_b37a_effect64_draw, 467},
    {0x800A99E4u, "b37a_effect67_draw", ov_b37a_effect67_draw, g_guard_b37a_effect67_draw, 210},
    /* batch 37 37b: three GAME.BIN rows with 4-word guards. Credits: the instruction count of the original on the shortest path it handles (callees included), measured by DecompBatch37b (test_zz_credits). */
    {0x800A4A60u, "b37b_effect5_draw", ov_b37b_effect5_draw, g_guard_b37b_effect5_draw, 327},
    {0x8008D2BCu, "b37b_segment_vs_box", ov_b37b_segment_vs_box, g_guard_b37b_segment_vs_box, 71},
    {0x80099CDCu, "b37b_pickups_draw", ov_b37b_pickups_draw, g_guard_b37b_pickups_draw, 26},
    /* batch 38 38a: three EXE functions (no guard). Credit: the instruction count of the original on the shortest path it handles (callees counted), measured by DecompBatch38a.test_zz_credits. */
    {0x80038A54u, "b38a_racer_move_rel", ov_b38a_racer_move_rel, NULL, 60},
    {0x8003AD3Cu, "b38a_pad_maps_for_menu", ov_b38a_pad_maps_for_menu, NULL, 109},
    {0x80033DF4u, "b38a_transition_draw", ov_b38a_transition_draw, NULL, 53},
    {0x800B8840u, "b38b_camera_path_object_place", ov_b38b_camera_path_object_place, g_guard_b38b_camera_path_object_place, 577},
    {0x800BCC10u, "b38b_obj_kind44_reset", ov_b38b_obj_kind44_reset, g_guard_b38b_obj_kind44_reset, 8},
    {0x800BCD1Cu, "b38b_obj_kind44_draw", ov_b38b_obj_kind44_draw, g_guard_b38b_obj_kind44_draw, 20},
    /* batch 39: EXE functions that call guest code (no guard). Credit: the original's OWN instructions on the shortest path it handles; the callees
     * charge themselves (test_decomp.py DecompBatch39). */
    {0x8003D028u, "b39_rand_signed", ov_b39_rand_signed, NULL, 14},
    {0x800398D4u, "b39_racer_sound_at", ov_b39_racer_sound_at, NULL, 22},
    {0x8003992Cu, "b39_racer_sound_at_low", ov_b39_racer_sound_at_low, NULL, 23},
    {0x80039808u, "b39_racer_loop_sound_start", ov_b39_racer_loop_sound_start, NULL, 12},
    /* batch 39 39a: GAME.BIN player state Enter handlers. Credit: the original's OWN instructions on the shortest path (DecompBatch39a). */
    {0x800B1260u, "b39a_state12_enter", ov_b39a_state12_enter, g_guard_b39a_enter, 17},
    {0x800B12CCu, "b39a_state13_enter", ov_b39a_state13_enter, g_guard_b39a_enter, 17},
    {0x800B1338u, "b39a_state53_enter", ov_b39a_state53_enter, g_guard_b39a_enter, 17},
    {0x800B1410u, "b39a_state21_enter", ov_b39a_state21_enter, g_guard_b39a_enter, 17},
    {0x800B1480u, "b39a_state22_enter", ov_b39a_state22_enter, g_guard_b39a_enter, 17},
    {0x800B14F8u, "b39a_state24_enter", ov_b39a_state24_enter, g_guard_b39a_enter, 17},
    {0x800B1590u, "b39a_state25_enter", ov_b39a_state25_enter, g_guard_b39a_enter, 17},
    {0x800B1618u, "b39a_state26_enter", ov_b39a_state26_enter, g_guard_b39a_enter, 17},
    {0x800B16A4u, "b39a_state27_enter", ov_b39a_state27_enter, g_guard_b39a_enter, 17},
    {0x800B171Cu, "b39a_state28_enter", ov_b39a_state28_enter, g_guard_b39a_enter, 17},
    {0x800B17A4u, "b39a_state29_enter", ov_b39a_state29_enter, g_guard_b39a_enter, 17},
    {0x800B181Cu, "b39a_state30_enter", ov_b39a_state30_enter, g_guard_b39a_enter_windup, 31},
    {0x800B1924u, "b39a_state32_enter", ov_b39a_state32_enter, g_guard_b39a_enter_windup, 31},
    {0x800B1B28u, "b39a_state34_enter", ov_b39a_state34_enter, g_guard_b39a_enter, 17},
    {0x800B1BA4u, "b39a_state35_enter", ov_b39a_state35_enter, g_guard_b39a_enter, 17},
    {0x800B1C10u, "b39a_state31_enter", ov_b39a_state31_enter, g_guard_b39a_enter_windup, 31},
    {0x800B1D10u, "b39a_state36_enter", ov_b39a_state36_enter, g_guard_b39a_enter, 17},
    {0x800B1DF8u, "b39a_state38_enter", ov_b39a_state38_enter, g_guard_b39a_enter, 17},
    {0x800B1E68u, "b39a_state39_enter", ov_b39a_state39_enter, g_guard_b39a_enter, 17},
    {0x800B1ED4u, "b39a_state40_enter", ov_b39a_state40_enter, g_guard_b39a_enter, 17},
    {0x800B1F4Cu, "b39a_state41_enter", ov_b39a_state41_enter, g_guard_b39a_enter, 17},
    {0x800B1FB8u, "b39a_state42_enter", ov_b39a_state42_enter, g_guard_b39a_enter, 17},
    {0x800B2030u, "b39a_state43_enter", ov_b39a_state43_enter, g_guard_b39a_enter, 17},
    {0x800B20A8u, "b39a_state44_enter", ov_b39a_state44_enter, g_guard_b39a_enter, 17},
    {0x800B2114u, "b39a_state45_enter", ov_b39a_state45_enter, g_guard_b39a_enter, 17},
    {0x800B2184u, "b39a_state48_enter", ov_b39a_state48_enter, g_guard_b39a_enter, 17},
    {0x800B225Cu, "b39a_state49_enter", ov_b39a_state49_enter, g_guard_b39a_enter, 17},
    {0x800B22C8u, "b39a_state54_enter", ov_b39a_state54_enter, g_guard_b39a_enter, 17},
    {0x800B2314u, "b39a_state55_enter", ov_b39a_state55_enter, g_guard_b39a_enter, 17},
    {0x800B2360u, "b39a_state46_enter", ov_b39a_state46_enter, g_guard_b39a_enter, 17},
    {0x800B23D8u, "b39a_state47_enter", ov_b39a_state47_enter, g_guard_b39a_enter, 17},
    /* batch 39 39b: EXE particle start hooks (no guard). Credit: the instruction count of the original on the shortest path (its callees left out), measured by DecompBatch39b.test_zz_credits. */
    {0x8003DAF0u, "b39b_particle_type1_start", ov_b39b_particle_type1_start, NULL, 68},
    {0x8003DC00u, "b39b_particle_type15_start", ov_b39b_particle_type15_start, NULL, 74},
    {0x8003DD38u, "b39b_particle_type2_start", ov_b39b_particle_type2_start, NULL, 73},
    {0x8003DE5Cu, "b39b_particle_type4_start", ov_b39b_particle_type4_start, NULL, 118},
    {0x8003E28Cu, "b39b_particle_type24_start", ov_b39b_particle_type24_start, NULL, 70},
    {0x800405D0u, "b39b_particle_type32_start", ov_b39b_particle_type32_start, NULL, 70},
    {0x8003E3A4u, "b39b_particle_type8_start", ov_b39b_particle_type8_start, NULL, 71},
    {0x8003E708u, "b39b_particle_type10_start", ov_b39b_particle_type10_start, NULL, 73},
    {0x8003E82Cu, "b39b_particle_type26_start", ov_b39b_particle_type26_start, NULL, 90},
    {0x8003E9A0u, "b39b_particle_type27_start", ov_b39b_particle_type27_start, NULL, 102},
    {0x8003EB38u, "b39b_particle_type28_start", ov_b39b_particle_type28_start, NULL, 112},
    {0x8003ED04u, "b39b_particle_type16_start", ov_b39b_particle_type16_start, NULL, 105},
    {0x8003F044u, "b39b_particle_type29_start", ov_b39b_particle_type29_start, NULL, 85},
    {0x8003D824u, "b39b_particle_type11_start", ov_b39b_particle_type11_start, NULL, 89},
    {0x8003D98Cu, "b39b_particle_type12_start", ov_b39b_particle_type12_start, NULL, 88},
    {0x8003FD44u, "b39b_particle_type30_start", ov_b39b_particle_type30_start, NULL, 88},
    {0x8003FEA8u, "b39b_particle_type20_start", ov_b39b_particle_type20_start, NULL, 140},
    {0x800400E8u, "b39b_particle_type18_start", ov_b39b_particle_type18_start, NULL, 91},
    {0x80040470u, "b39b_particle_type17_start", ov_b39b_particle_type17_start, NULL, 84},
    {0x80040A9Cu, "b39b_particle_type25_start", ov_b39b_particle_type25_start, NULL, 35},
    {0x8003E4FCu, "b40a_particle_type8_update", ov_b40a_particle_type8_update, NULL, 21},
    {0x8003EEA8u, "b40a_particle_type16_update", ov_b40a_particle_type16_update, NULL, 32},
    {0x80040704u, "b40a_particle_type1_update", ov_b40a_particle_type1_update, NULL, 19},
    {0x800407C8u, "b40a_particle_type2_update", ov_b40a_particle_type2_update, NULL, 19},
    {0x8004088Cu, "b40a_particle_type15_update", ov_b40a_particle_type15_update, NULL, 19},
    {0x80040950u, "b40a_particle_type4_update", ov_b40a_particle_type4_update, NULL, 19},
    {0x80040A38u, "b40a_particle_type3_update", ov_b40a_particle_type3_update, NULL, 13},
    {0x80040A70u, "b40a_particle_type24_update", ov_b40a_particle_type24_update, NULL, 11},
    {0x80040B64u, "b40a_particle_type26_update", ov_b40a_particle_type26_update, NULL, 19},
    {0x80040CD0u, "b40a_particle_type10_update", ov_b40a_particle_type10_update, NULL, 17},
    {0x80040D54u, "b40a_particle_type27_update", ov_b40a_particle_type27_update, NULL, 19},
    {0x80040E84u, "b40a_particle_type29_update", ov_b40a_particle_type29_update, NULL, 20},
    {0x80040EF4u, "b40a_particle_type12_update", ov_b40a_particle_type12_update, NULL, 24},
    {0x80040F58u, "b40a_particle_type13_update", ov_b40a_particle_type13_update, NULL, 13},
    {0x80040FB0u, "b40a_particle_type17_update", ov_b40a_particle_type17_update, NULL, 19},
    {0x80041024u, "b40a_particle_type18_update", ov_b40a_particle_type18_update, NULL, 13},
    {0x8004105Cu, "b40a_particle_type19_update", ov_b40a_particle_type19_update, NULL, 13},
    {0x8004112Cu, "b40a_particle_type21_update", ov_b40a_particle_type21_update, NULL, 14},
    {0x800411E0u, "b40a_particle_type32_update", ov_b40a_particle_type32_update, NULL, 11},
    {0x8009DE8Cu, "b40a_pause_menu_sfx_move", ov_b40a_pause_menu_sfx_move, g_guard_b40a[0], 18},
    {0x8009DED4u, "b40a_pause_menu_sfx_value", ov_b40a_pause_menu_sfx_value, g_guard_b40a[1], 18},
    {0x8009DF1Cu, "b40a_pause_menu_sfx_select", ov_b40a_pause_menu_sfx_select, g_guard_b40a[2], 18},
    {0x8009DF64u, "b40a_pause_menu_sfx_back", ov_b40a_pause_menu_sfx_back, g_guard_b40a[3], 21},
    {0x800AF864u, "b40a_powerup0_use", ov_b40a_powerup0_use, g_guard_b40a[4], 11},
    {0x800AF90Cu, "b40a_powerup1_use", ov_b40a_powerup1_use, g_guard_b40a[5], 10},
    {0x800AF988u, "b40a_powerup2_use", ov_b40a_powerup2_use, g_guard_b40a[6], 11},
    {0x800AFA14u, "b40a_powerup3_use", ov_b40a_powerup3_use, g_guard_b40a[7], 10},
    {0x800AFA9Cu, "b40a_powerup4_use", ov_b40a_powerup4_use, g_guard_b40a[8], 10},
    {0x800BABE4u, "b40a_race_obj_type5_draw", ov_b40a_race_obj_type5_draw, g_guard_b40a[9], 23},
    {0x800BAE74u, "b40a_race_obj_type1_draw", ov_b40a_race_obj_type1_draw, g_guard_b40a[10], 14},
    {0x800BAF68u, "b40a_race_obj_type1_slot8", ov_b40a_race_obj_type1_slot8, g_guard_b40a[11], 21},
    {0x800BAFECu, "b40a_race_obj_type1_destroy", ov_b40a_race_obj_type1_destroy, g_guard_b40a[12], 9},
    {0x800BB010u, "b40a_race_obj_type2_slot0", ov_b40a_race_obj_type2_slot0, g_guard_b40a[13], 15},
    {0x800BB11Cu, "b40a_race_obj_type2_slot8", ov_b40a_race_obj_type2_slot8, g_guard_b40a[14], 19},
    {0x800BB1C8u, "b40a_race_obj_type2_destroy", ov_b40a_race_obj_type2_destroy, g_guard_b40a[15], 13},
    {0x800BB20Cu, "b40a_race_obj_type4_draw", ov_b40a_race_obj_type4_draw, g_guard_b40a[16], 24},
    {0x800BB370u, "b40a_race_obj_type5_destroy", ov_b40a_race_obj_type5_destroy, g_guard_b40a[17], 13},
    {0x800BB3ACu, "b40a_race_obj_type6_draw", ov_b40a_race_obj_type6_draw, g_guard_b40a[18], 23},
    {0x800BB504u, "b40a_race_obj_type6_destroy", ov_b40a_race_obj_type6_destroy, g_guard_b40a[19], 13},

    {0x800B8940u, "b40b_obj_create_kind22", ov_b40b_obj_create_kind22, g_guard_b40b_obj_create_kind22, 34},
    {0x800B8F10u, "b40b_obj_create_kind8", ov_b40b_obj_create_kind8, g_guard_b40b_obj_create_kind8, 79},
    {0x800B9074u, "b40b_obj_kind8_reset", ov_b40b_obj_kind8_reset, g_guard_b40b_obj_kind8_reset, 49},
    {0x800B91ACu, "b40b_obj_kind8_destroy", ov_b40b_obj_kind8_destroy, g_guard_b40b_obj_kind8_destroy, 19},
    {0x800B9D60u, "b40b_obj_kind7_reset", ov_b40b_obj_kind7_reset, g_guard_b40b_obj_kind7_reset, 23},
    {0x800BA3BCu, "b40b_obj_create_kind14", ov_b40b_obj_create_kind14, g_guard_b40b_obj_create_kind14, 40},
    {0x800BA548u, "b40b_obj_kind14_reset", ov_b40b_obj_kind14_reset, g_guard_b40b_obj_kind14_reset, 29},
    {0x800BA5E8u, "b40b_obj_create_kind17", ov_b40b_obj_create_kind17, g_guard_b40b_obj_create_kind17, 191},
    {0x800BB550u, "b40b_obj_create_kind50", ov_b40b_obj_create_kind50, g_guard_b40b_obj_create_kind50, 25},
    {0x800BB5B4u, "b40b_obj_kind50_reset", ov_b40b_obj_kind50_reset, g_guard_b40b_obj_kind50_reset, 45},
    {0x800BB674u, "b40b_obj_kind50_destroy", ov_b40b_obj_kind50_destroy, g_guard_b40b_obj_kind50_destroy, 13},
    {0x800BB7A0u, "b40b_obj_create_kind32", ov_b40b_obj_create_kind32, g_guard_b40b_obj_create_kind32, 38},
    {0x800BB838u, "b40b_obj_kind32_reset", ov_b40b_obj_kind32_reset, g_guard_b40b_obj_kind32_reset, 39},
    {0x800BBCC8u, "b40b_obj_create_kind62", ov_b40b_obj_create_kind62, g_guard_b40b_obj_create_kind62, 16},
    {0x800BBF30u, "b40b_obj_create_kind29", ov_b40b_obj_create_kind29, g_guard_b40b_obj_create_kind29, 19},
    {0x800BBF7Cu, "b40b_obj_kind29_reset", ov_b40b_obj_kind29_reset, g_guard_b40b_obj_kind29_reset, 18},
    {0x800BC3B0u, "b40b_obj_create_kind61", ov_b40b_obj_create_kind61, g_guard_b40b_obj_create_kind61, 15},
    {0x800BC3F8u, "b40b_obj_create_kind36", ov_b40b_obj_create_kind36, g_guard_b40b_obj_create_kind36, 25},
    {0x800BC4C0u, "b40b_obj_create_kind4", ov_b40b_obj_create_kind4, g_guard_b40b_obj_create_kind4, 51},
    {0x800BC600u, "b40b_obj_create_kind1", ov_b40b_obj_create_kind1, g_guard_b40b_obj_create_kind1, 15},
    {0x800BC750u, "b40b_obj_create_kind53", ov_b40b_obj_create_kind53, g_guard_b40b_obj_create_kind53, 41},
    {0x800BC8ACu, "b40b_obj_kind53_restart", ov_b40b_obj_kind53_restart, g_guard_b40b_obj_kind53_restart, 33},
    {0x800BC988u, "b40b_obj_create_kind54", ov_b40b_obj_create_kind54, g_guard_b40b_obj_create_kind54, 31},
    {0x800BCAA4u, "b40b_obj_kind54_reset", ov_b40b_obj_kind54_reset, g_guard_b40b_obj_kind54_reset, 23},
    {0x800BCB00u, "b40b_obj_create_kind44", ov_b40b_obj_create_kind44, g_guard_b40b_obj_create_kind44, 27},
    {0x800BD068u, "b40b_obj_create_kind42", ov_b40b_obj_create_kind42, g_guard_b40b_obj_create_kind42, 53},
    {0x800BD13Cu, "b40b_obj_kind42_reset", ov_b40b_obj_kind42_reset, g_guard_b40b_obj_kind42_reset, 23},
    {0x800BD2E0u, "b40b_obj_kind64_reset", ov_b40b_obj_kind64_reset, g_guard_b40b_obj_kind64_reset, 69},
    {0x800BD37Cu, "b40b_obj_create_kind64", ov_b40b_obj_create_kind64, g_guard_b40b_obj_create_kind64, 34},
    {0x800BD460u, "b40b_obj_create_kind65", ov_b40b_obj_create_kind65, g_guard_b40b_obj_create_kind65, 23},
    {0x800BD5FCu, "b40b_obj_create_kind66", ov_b40b_obj_create_kind66, g_guard_b40b_obj_create_kind66, 13},
    {0x800BD7DCu, "b40b_obj_create_kind67", ov_b40b_obj_create_kind67, g_guard_b40b_obj_create_kind67, 25},
    {0x800BD848u, "b40b_obj_kind67_destroy", ov_b40b_obj_kind67_destroy, g_guard_b40b_obj_kind67_destroy, 13},
    {0x800B92C0u, "b40b_object_alloc", ov_b40b_object_alloc, g_guard_b40b_object_alloc, 27},
    {0x800BADE0u, "b40b_obj_type_call_c", ov_b40b_obj_type_call_c, g_guard_b40b_obj_type_call_c, 14},
    {0x80096390u, "b41a_effect36_end", ov_b41a_effect36_end, g_guard_b41a_effect36_end, 21},
    {0x80096478u, "b41a_effect36_timer", ov_b41a_effect36_timer, g_guard_b41a_effect36_timer, 15},
    {0x800A57C0u, "b41a_state34_fx_start", ov_b41a_state34_fx_start, g_guard_b41a_state34_fx_start, 30},
    {0x800A6730u, "b41a_fall_effect9_start", ov_b41a_fall_effect9_start, g_guard_b41a_fall_effect9_start, 115},
    {0x800A6960u, "b41a_fall_effect9_update", ov_b41a_fall_effect9_update, g_guard_b41a_fall_effect9_update, 21},
    {0x800A6B94u, "b41a_fall_effect8_start", ov_b41a_fall_effect8_start, g_guard_b41a_fall_effect8_start, 83},
    {0x800A7088u, "b41a_stun_effect_start", ov_b41a_stun_effect_start, g_guard_b41a_stun_effect_start, 61},
    {0x800A724Cu, "b41a_stun_effect_update", ov_b41a_stun_effect_update, g_guard_b41a_stun_effect_update, 39},
    {0x800A747Cu, "b41a_stun_effect_draw", ov_b41a_stun_effect_draw, g_guard_b41a_stun_effect_draw, 18},
    {0x800A7918u, "b41a_blast_wave_effect_update", ov_b41a_blast_wave_effect_update, g_guard_b41a_blast_wave_effect_update, 58},
    {0x800ABEDCu, "b41a_fall_effect1_start", ov_b41a_fall_effect1_start, g_guard_b41a_fall_effect1_start, 63},
    {0x800AC034u, "b41a_fall_effect1_end", ov_b41a_fall_effect1_end, g_guard_b41a_fall_effect1_end, 19},
    {0x800AC0ACu, "b41a_reentry_effect_start", ov_b41a_reentry_effect_start, g_guard_b41a_reentry_effect_start, 72},
    {0x800AC1F8u, "b41a_reentry_effect_end", ov_b41a_reentry_effect_end, g_guard_b41a_reentry_effect_end, 27},
    {0x800AC490u, "b41a_fall_effect9_end", ov_b41a_fall_effect9_end, g_guard_b41a_fall_effect9_end, 7},
    {0x800AC878u, "b41a_fall_effect11_update", ov_b41a_fall_effect11_update, g_guard_b41a_fall_effect11_update, 16},
    {0x800AC900u, "b41a_fall_effect11_end", ov_b41a_fall_effect11_end, g_guard_b41a_fall_effect11_end, 9},
    {0x800ACA58u, "b41a_fall_burn_effect_update", ov_b41a_fall_burn_effect_update, g_guard_b41a_fall_burn_effect_update, 12},
    {0x800ACB68u, "b41a_fall_burn_effect_end", ov_b41a_fall_burn_effect_end, g_guard_b41a_fall_burn_effect_end, 9},
    {0x800ACB9Cu, "b41a_fall_effect13_end", ov_b41a_fall_effect13_end, g_guard_b41a_fall_effect13_end, 23},
    {0x800ACC20u, "b41a_fall_effect14_start", ov_b41a_fall_effect14_start, g_guard_b41a_fall_effect14_start, 27},
    {0x800ACD58u, "b41a_flatten_effect_start", ov_b41a_flatten_effect_start, g_guard_b41a_flatten_effect_start, 45},
    {0x800ACEE4u, "b41a_flatten_effect_end", ov_b41a_flatten_effect_end, g_guard_b41a_flatten_effect_end, 8},
    {0x800AD004u, "b41a_stun_area_update", ov_b41a_stun_area_update, g_guard_b41a_stun_area_update, 34},
    {0x800AD1F8u, "b41a_stun_effect_end", ov_b41a_stun_effect_end, g_guard_b41a_stun_effect_end, 24},
    {0x800AD348u, "b41a_blast_victim_tint_update", ov_b41a_blast_victim_tint_update, g_guard_b41a_blast_victim_tint_update, 27},
    {0x800AD458u, "b41a_blast_victim_tint_end", ov_b41a_blast_victim_tint_end, g_guard_b41a_blast_victim_tint_end, 9},
    {0x800AD628u, "b41a_effect64_update", ov_b41a_effect64_update, g_guard_b41a_effect64_update, 12},
    {0x800AD6E0u, "b41a_wake_trail_effect_start", ov_b41a_wake_trail_effect_start, g_guard_b41a_wake_trail_effect_start, 284},
    {0x800AD798u, "b41a_wake_trail_effect_end", ov_b41a_wake_trail_effect_end, g_guard_b41a_wake_trail_effect_end, 9},
    {0x800AFB88u, "b41a_shrink_effect_update", ov_b41a_shrink_effect_update, g_guard_b41a_shrink_effect_update, 12},
    {0x800AFCD4u, "b41a_shrink_effect_fade", ov_b41a_shrink_effect_fade, g_guard_b41a_shrink_effect_fade, 12},
    {0x800AFDD8u, "b41a_confuse_effect_draw", ov_b41a_confuse_effect_draw, g_guard_b41a_confuse_effect_draw, 9},
    {0x800AFF44u, "b41a_float_effect_begin", ov_b41a_float_effect_begin, g_guard_b41a_float_effect_begin, 9},
    {0x800B0038u, "b41a_float_effect_end", ov_b41a_float_effect_end, g_guard_b41a_float_effect_end, 9},
    {0x800B0344u, "b41a_power_up2_effect_start", ov_b41a_power_up2_effect_start, g_guard_b41a_power_up2_effect_start, 12},
    {0x80086020u, "b41b_state11_enter", ov_b41b_state11_enter, g_guard_b41b_state11_enter, 59},
    {0x80086240u, "b41b_state11_update", ov_b41b_state11_update, g_guard_b41b_state11_update, 11},
    {0x800866BCu, "b41b_state9_enter", ov_b41b_state9_enter, g_guard_b41b_state9_enter, 26},
    {0x80086764u, "b41b_state9_update", ov_b41b_state9_update, g_guard_b41b_state9_update, 11},
    {0x80086798u, "b41b_state9_exit", ov_b41b_state9_exit, g_guard_b41b_state9_exit, 35},
    {0x8009BA30u, "b41b_state3_enter", ov_b41b_state3_enter, g_guard_b41b_state3_enter, 27},
    {0x8009C0B4u, "b41b_state4to6_update", ov_b41b_state4to6_update, g_guard_b41b_state4to6_update, 30},
    {0x8009C2B8u, "b41b_state2_update", ov_b41b_state2_update, g_guard_b41b_state2_update, 14},
    {0x8009C3D4u, "b41b_state3_update", ov_b41b_state3_update, g_guard_b41b_state3_update, 11},
    {0x8009C454u, "b41b_state3_exit", ov_b41b_state3_exit, g_guard_b41b_state3_exit, 26},
    {0x8009C4C4u, "b41b_state4to6_exit", ov_b41b_state4to6_exit, g_guard_b41b_state4to6_exit, 48},
    {0x8009FBF8u, "b41b_state52_update", ov_b41b_state52_update, g_guard_b41b_state52_update, 39},
    {0x800A0D2Cu, "b41b_state50_update", ov_b41b_state50_update, g_guard_b41b_state50_update, 42},
    {0x800A4574u, "b41b_state0_exit", ov_b41b_state0_exit, g_guard_b41b_state0_exit, 23},
    {0x800A468Cu, "b41b_state56_exit", ov_b41b_state56_exit, g_guard_b41b_state56_exit, 25},
    {0x800B0458u, "b41b_state18_19_enter", ov_b41b_state18_19_enter, g_guard_b41b_state18_19_enter, 42},
    {0x800B0A18u, "b41b_state20_exit", ov_b41b_state20_exit, g_guard_b41b_state20_exit, 41},
    {0x800B0BD8u, "b41b_state16_enter", ov_b41b_state16_enter, g_guard_b41b_state16_enter, 32},
    {0x800B0DB4u, "b41b_state23_enter", ov_b41b_state23_enter, g_guard_b41b_state23_enter, 34},
    {0x800B1088u, "b41b_state17_enter", ov_b41b_state17_enter, g_guard_b41b_state17_enter, 29},
    {0x800B2C70u, "b41b_state34_exit", ov_b41b_state34_exit, g_guard_b41b_state34_exit, 23},
    {0x800B754Cu, "b41b_state10_enter", ov_b41b_state10_enter, g_guard_b41b_state10_enter, 24},
    {0x800B75DCu, "b41b_state10_update", ov_b41b_state10_update, g_guard_b41b_state10_update, 11},
    {0x800B815Cu, "b41b_state7_8_enter", ov_b41b_state7_8_enter, g_guard_b41b_state7_8_enter, 26},
    {0x800B8204u, "b41b_state7_8_update", ov_b41b_state7_8_update, g_guard_b41b_state7_8_update, 11},
    {0x800B8238u, "b41b_state7_8_exit", ov_b41b_state7_8_exit, g_guard_b41b_state7_8_exit, 35},
    {0x800B86C4u, "b41b_camera_path_create", ov_b41b_camera_path_create, g_guard_b41b_camera_path_create, 52},
    {0x800B8798u, "b41b_camera_path_rewind", ov_b41b_camera_path_rewind, g_guard_b41b_camera_path_rewind, 29},
    {0x800BB6A8u, "b41b_obj_kind32_tick", ov_b41b_obj_kind32_tick, g_guard_b41b_obj_kind32_tick, 56},
    {0x800BBDC8u, "b41b_obj_kind29_tick", ov_b41b_obj_kind29_tick, g_guard_b41b_obj_kind29_tick, 20},
    {0x800BC1E4u, "b41b_obj_kind61_tick", ov_b41b_obj_kind61_tick, g_guard_b41b_obj_kind61_tick, 29},
    {0x800BC63Cu, "b41b_obj_kind1_tick", ov_b41b_obj_kind1_tick, g_guard_b41b_obj_kind1_tick, 26},
    {0x800BC7F4u, "b41b_obj_kind53_tick", ov_b41b_obj_kind53_tick, g_guard_b41b_obj_kind53_tick, 14},
    {0x800BCE14u, "b41b_obj_kind44_slot_tick", ov_b41b_obj_kind44_slot_tick, g_guard_b41b_obj_kind44_slot_tick, 29},
    {0x800BCE90u, "b41b_obj_kind42_tick", ov_b41b_obj_kind42_tick, g_guard_b41b_obj_kind42_tick, 74},
    {0x800BD198u, "b41b_obj_kind64_tick", ov_b41b_obj_kind64_tick, g_guard_b41b_obj_kind64_tick, 78},
    {0x800BD630u, "b41b_obj_kind67_tick", ov_b41b_obj_kind67_tick, g_guard_b41b_obj_kind67_tick, 21},
    {0x80023690u, "b42a_objects_draw", ov_b42a_objects_draw, NULL, 48},
    {0x80023EDCu, "b42a_objects_clear", ov_b42a_objects_clear, NULL, 32},
    {0x80024014u, "b42a_object_link_new", ov_b42a_object_link_new, NULL, 32},
    {0x8002432Cu, "b42a_object_destroy_default", ov_b42a_object_destroy_default, NULL, 13},
    {0x800247E0u, "b42a_anim_apply", ov_b42a_anim_apply, NULL, 22},
    {0x80024948u, "b42a_anim_update", ov_b42a_anim_update, NULL, 16},
    {0x8002661Cu, "b42a_model_instance_update", ov_b42a_model_instance_update, NULL, 14},
    {0x800269CCu, "b42a_instance_remove", ov_b42a_instance_remove, NULL, 10},
    {0x80026CD8u, "b42a_model_list_draw", ov_b42a_model_list_draw, NULL, 19},
    {0x80026DF8u, "b42a_node_create", ov_b42a_node_create, NULL, 12},
    {0x80026E98u, "b42a_node_unlink", ov_b42a_node_unlink, NULL, 8},
    {0x80026EF8u, "b42a_node_pool_create", ov_b42a_node_pool_create, NULL, 12},
    {0x80026F40u, "b42a_node_pool_alloc", ov_b42a_node_pool_alloc, NULL, 18},
    {0x80027034u, "b42a_node_pool_release", ov_b42a_node_pool_release, NULL, 14},
    {0x80027094u, "b42a_node_pool_free", ov_b42a_node_pool_free, NULL, 12},
    {0x8002710Cu, "b42a_model_set_shade", ov_b42a_model_set_shade, NULL, 11},
    {0x80027138u, "b42a_model_set_depth_bias", ov_b42a_model_set_depth_bias, NULL, 11},
    {0x80027164u, "b42a_model_set_mesh_flags", ov_b42a_model_set_mesh_flags, NULL, 11},
    {0x800271F0u, "b42a_frame_models_update", ov_b42a_frame_models_update, NULL, 15},
    {0x80027374u, "b42a_racers_screen_update", ov_b42a_racers_screen_update, NULL, 24},
    {0x80030C9Cu, "b42a_effect_spawn", ov_b42a_effect_spawn, NULL, 26},
    {0x80030DF0u, "b42a_racer_effect_find", ov_b42a_racer_effect_find, NULL, 17},
    {0x80030E34u, "b42a_effects_end_of_owner", ov_b42a_effects_end_of_owner, NULL, 9},
    {0x80030E58u, "b42a_effects_end", ov_b42a_effects_end, NULL, 18},
    {0x80031188u, "b42a_effect_start", ov_b42a_effect_start, NULL, 16},
    {0x800313C4u, "b42a_particle_spawn", ov_b42a_particle_spawn, NULL, 20},
    {0x80033058u, "b42a_hit_area_create", ov_b42a_hit_area_create, NULL, 13},
    {0x80033320u, "b42a_racer_zone_pushes", ov_b42a_racer_zone_pushes, NULL, 26},
    {0x80033A84u, "b42a_ai_hint_pool_create", ov_b42a_ai_hint_pool_create, NULL, 11},
    {0x80033AB0u, "b42a_ai_hint_pool_free", ov_b42a_ai_hint_pool_free, NULL, 10},
    {0x80033AF0u, "b42a_ai_hint_spawn", ov_b42a_ai_hint_spawn, NULL, 21},
    {0x80033B7Cu, "b42a_ai_hints_update", ov_b42a_ai_hints_update, NULL, 19},
    {0x8003C9C4u, "b42a_particle_create", ov_b42a_particle_create, NULL, 19},
    {0x8003D0B4u, "b42a_particle_cluster_init", ov_b42a_particle_cluster_init, NULL, 20},
    {0x8003D2D4u, "b42a_particle_cluster_morph", ov_b42a_particle_cluster_morph, NULL, 18},
    {0x8003D604u, "b42a_particle_type0_start", ov_b42a_particle_type0_start, NULL, 130},
    {0x8003E04Cu, "b42a_particle_type3_start", ov_b42a_particle_type3_start, NULL, 139},
    {0x8003FBACu, "b42a_blast_wave_hit", ov_b42a_blast_wave_hit, NULL, 24},
    {0x80040264u, "b42a_particle_type19_start", ov_b42a_particle_type19_start, NULL, 131},
    {0x8002A2C8u, "b42b_place_at_point", ov_b42b_place_at_point, NULL, 65},
    {0x80036580u, "b42b_line_reset", ov_b42b_line_reset, NULL, 60},
    {0x80037774u, "b42b_fork_choose", ov_b42b_fork_choose, NULL, 85},
    {0x800385ACu, "b42b_loop_sound_update", ov_b42b_loop_sound_update, NULL, 16},
    {0x80038750u, "b42b_flags_clear", ov_b42b_flags_clear, NULL, 10},
    {0x8003922Cu, "b42b_palettes_reset", ov_b42b_palettes_reset, NULL, 13},
    {0x800396D8u, "b42b_line_advance", ov_b42b_line_advance, NULL, 30},
    {0x80039894u, "b42b_loop_sound_stop", ov_b42b_loop_sound_stop, NULL, 12},
    {0x80044974u, "b42b_vibration_stop_all", ov_b42b_vibration_stop_all, NULL, 138},
    {0x80044A18u, "b42b_rank_sort", ov_b42b_rank_sort, NULL, 17},
    {0x80044BA0u, "b42b_voice_alloc", ov_b42b_voice_alloc, NULL, 28},
    {0x80045774u, "b42b_set_volume_both", ov_b42b_set_volume_both, NULL, 11},
    {0x80045870u, "b42b_set_volume", ov_b42b_set_volume, NULL, 11},
    {0x800459B0u, "b42b_voice_move", ov_b42b_voice_move, NULL, 17},
    {0x80045C38u, "b42b_voice_pitch", ov_b42b_voice_pitch, NULL, 14},
    {0x80045EE4u, "b42b_options_apply", ov_b42b_options_apply, NULL, 30},
    {0x80045F9Cu, "b42b_sound_stop", ov_b42b_sound_stop, NULL, 11},
    {0x8004630Cu, "b42b_sound_stop_all", ov_b42b_sound_stop_all, NULL, 612},
    {0x80046448u, "b42b_pitch_raw", ov_b42b_pitch_raw, NULL, 10},
    {0x800464F8u, "b42b_mute_except", ov_b42b_mute_except, NULL, 402},
    {0x80046734u, "b42b_find_playing", ov_b42b_find_playing, NULL, 14},
    {0x80093AF8u, "b42b_fall_effect_start", ov_b42b_fall_effect_start, g_guard_b42b_fall_effect_start, 14},
    {0x80094794u, "b42b_char_sound", ov_b42b_char_sound, g_guard_b42b_char_sound, 26},
    {0x80097134u, "b42b_camera_swing", ov_b42b_camera_swing, g_guard_b42b_camera_swing, 20},
    {0x8009AFC4u, "b42b_palettes_thunk", ov_b42b_palettes_thunk, g_guard_b42b_palettes_thunk, 8},
    {0x8009B040u, "b42b_banner", ov_b42b_banner, g_guard_b42b_banner, 59},
    {0x8009B814u, "b42b_target_panel", ov_b42b_target_panel, g_guard_b42b_target_panel, 125},
    {0x8009ECF8u, "b42b_end_timer", ov_b42b_end_timer, g_guard_b42b_end_timer, 22},
    {0x800A1150u, "b42b_fall_out", ov_b42b_fall_out, g_guard_b42b_fall_out, 19},
    {0x800A3AD4u, "b42b_go_start", ov_b42b_go_start, g_guard_b42b_go_start, 16},
    {0x800A3C30u, "b42b_go_update", ov_b42b_go_update, g_guard_b42b_go_update, 18},
    {0x800A46F8u, "b42b_music_play", ov_b42b_music_play, g_guard_b42b_music_play, 15},
    {0x800A47D4u, "b42b_music_stop", ov_b42b_music_stop, g_guard_b42b_music_stop, 8},
    {0x800A7E48u, "b42b_blast_hit", ov_b42b_blast_hit, g_guard_b42b_blast_hit, 19},
    {0x800A7FB4u, "b42b_stun", ov_b42b_stun, g_guard_b42b_stun, 28},
    {0x800AB908u, "b42b_effect_attach", ov_b42b_effect_attach, g_guard_b42b_effect_attach, 10},
    {0x800B497Cu, "b42b_item_end", ov_b42b_item_end, g_guard_b42b_item_end, 92},
    {0x80085D0Cu, "b43a_attack_modules_free", ov_b43a_attack_modules_free, g_guard_b43a_attack_modules_free, 17},
    {0x80087320u, "b43a_contact_normal", ov_b43a_contact_normal, g_guard_b43a_contact_normal, 25},
    {0x8008DB34u, "b43a_racer_vs_volumes_run", ov_b43a_racer_vs_volumes_run, g_guard_b43a_racer_vs_volumes_run, 14},
    {0x8008DB6Cu, "b43a_ground_cell_probe", ov_b43a_ground_cell_probe, g_guard_b43a_ground_cell_probe, 61},
    {0x8008E1C0u, "b43a_ai_chase_pickup", ov_b43a_ai_chase_pickup, g_guard_b43a_ai_chase_pickup, 26},
    {0x8008E340u, "b43a_ai_aim_racing_line", ov_b43a_ai_aim_racing_line, g_guard_b43a_ai_aim_racing_line, 22},
    {0x8008E488u, "b43a_ai_follow_floor", ov_b43a_ai_follow_floor, g_guard_b43a_ai_follow_floor, 22},
    {0x8008E864u, "b43a_ai_catch_up", ov_b43a_ai_catch_up, g_guard_b43a_ai_catch_up, 23},
    {0x8008EDB0u, "b43a_racer_stuck_check", ov_b43a_racer_stuck_check, g_guard_b43a_racer_stuck_check, 47},
    {0x8008FA38u, "b43a_track_node_update", ov_b43a_track_node_update, g_guard_b43a_track_node_update, 20},
    {0x80092110u, "b43a_trail_emitter", ov_b43a_trail_emitter, g_guard_b43a_trail_emitter, 18},
    {0x80092C78u, "b43a_racer_jump", ov_b43a_racer_jump, g_guard_b43a_racer_jump, 28},
    {0x80093470u, "b43a_surface_update", ov_b43a_surface_update, g_guard_b43a_surface_update, 43},
    {0x80093800u, "b43a_start_boost", ov_b43a_start_boost, g_guard_b43a_start_boost, 16},
    {0x800939B4u, "b43a_boost_level", ov_b43a_boost_level, g_guard_b43a_boost_level, 26},
    {0x80094010u, "b43a_floor_update", ov_b43a_floor_update, g_guard_b43a_floor_update, 43},
    {0x800945F0u, "b43a_wake_attach_once", ov_b43a_wake_attach_once, g_guard_b43a_wake_attach_once, 12},
    {0x80094670u, "b43a_wake_attach_or_feed", ov_b43a_wake_attach_or_feed, g_guard_b43a_wake_attach_or_feed, 12},
    {0x80094700u, "b43a_wake_slots_clear", ov_b43a_wake_slots_clear, g_guard_b43a_wake_slots_clear, 10},
    {0x80094768u, "b43a_splash_end", ov_b43a_splash_end, g_guard_b43a_splash_end, 10},
    {0x800965E0u, "b43a_effect36_create_b", ov_b43a_effect36_create_b, g_guard_b43a_effect36_create_b, 22},
    {0x800987ECu, "b43a_item_events", ov_b43a_item_events, g_guard_b43a_item_events, 14},
    {0x800A0F60u, "b43a_last_team", ov_b43a_last_team, g_guard_b43a_last_team, 33},
    {0x800A1790u, "b43a_racer_finish", ov_b43a_racer_finish, g_guard_b43a_racer_finish, 43},
    {0x800A2E20u, "b43a_rank_update", ov_b43a_rank_update, g_guard_b43a_rank_update, 27},
    {0x800A565Cu, "b43a_effect_relocate", ov_b43a_effect_relocate, g_guard_b43a_effect_relocate, 71},
    {0x800AB9A4u, "b43a_bump_effect", ov_b43a_bump_effect, g_guard_b43a_bump_effect, 61},
    {0x800B6530u, "b43a_target_warnings", ov_b43a_target_warnings, g_guard_b43a_target_warnings, 21},
    {0x800B7068u, "b43a_pick_variant", ov_b43a_pick_variant, g_guard_b43a_pick_variant, 24},
    {0x800B7748u, "b43a_ghost_commit", ov_b43a_ghost_commit, g_guard_b43a_ghost_commit, 47},
    {0x800B7FA4u, "b43a_ghost_lap_start", ov_b43a_ghost_lap_start, g_guard_b43a_ghost_lap_start, 40},
    {0x800B88C8u, "b43a_camera_path_end", ov_b43a_camera_path_end, g_guard_b43a_camera_path_end, 18},
    {0x800B9E08u, "b43a_colour_blend", ov_b43a_colour_blend, g_guard_b43a_colour_blend, 50},
    {0x800BBAA0u, "b43a_arc_step", ov_b43a_arc_step, g_guard_b43a_arc_step, 22},
    {0x800BBBC4u, "b43a_arc_end", ov_b43a_arc_end, g_guard_b43a_arc_end, 50},
    {0x8001ABD0u, "b43b_z_average", ov_b43b_z_average, NULL, 12},
    {0x80029700u, "b43b_lights_load", ov_b43b_lights_load, NULL, 32},
    {0x8002986Cu, "b43b_lights_clear", ov_b43b_lights_clear, NULL, 9},
    {0x8002CAB4u, "b43b_panel_frame", ov_b43b_panel_frame, NULL, 110},
    {0x8002EAD4u, "b43b_character_mask", ov_b43b_character_mask, NULL, 1729},
    {0x800395A4u, "b43b_speed_factors", ov_b43b_speed_factors, NULL, 118},
    {0x8003B390u, "b43b_jitter", ov_b43b_jitter, NULL, 60},
    {0x8003B650u, "b43b_corners", ov_b43b_corners, NULL, 55},
    {0x8003C8FCu, "b43b_font_chunk", ov_b43b_font_chunk, NULL, 24},
    {0x8003CE24u, "b43b_particle_draw", ov_b43b_particle_draw, NULL, 9},
    {0x80044DC0u, "b43b_voice_start", ov_b43b_voice_start, NULL, 113},
    {0x80045B74u, "b43b_voice_reap", ov_b43b_voice_reap, NULL, 347},
    {0x80045D30u, "b43b_pitch_flush", ov_b43b_pitch_flush, NULL, 342},
    {0x8004681Cu, "b43b_format_time", ov_b43b_format_time, NULL, 27},
    {0x8004A71Cu, "b43b_tree_walk", ov_b43b_tree_walk, NULL, 12},
    {0x8005249Cu, "b43b_pool_create", ov_b43b_pool_create, NULL, 15},
    {0x800524F4u, "b43b_object_create", ov_b43b_object_create, NULL, 22},
    {0x80085EC8u, "b43b_bonus_round", ov_b43b_bonus_round, g_guard_b43b_bonus_round, 85},
    {0x8008DCD8u, "b43b_text_roll", ov_b43b_text_roll, g_guard_b43b_text_roll, 55},
    {0x800992D0u, "b43b_lap_counter", ov_b43b_lap_counter, g_guard_b43b_lap_counter, 21},
    {0x80099440u, "b43b_race_time", ov_b43b_race_time, g_guard_b43b_race_time, 63},
    {0x8009A638u, "b43b_panel_position", ov_b43b_panel_position, g_guard_b43b_panel_position, 14},
    {0x8009A97Cu, "b43b_sheet_unload", ov_b43b_sheet_unload, g_guard_b43b_sheet_unload, 10},
    {0x8009AA20u, "b43b_text_shadow", ov_b43b_text_shadow, g_guard_b43b_text_shadow, 34},
    {0x8009ABD0u, "b43b_draw_time", ov_b43b_draw_time, g_guard_b43b_draw_time, 73},
    {0x8009C750u, "b43b_pause_line", ov_b43b_pause_line, g_guard_b43b_pause_line, 46},
    {0x8009CAC4u, "b43b_pause_owner", ov_b43b_pause_owner, g_guard_b43b_pause_owner, 103},
    {0x8009E4E8u, "b43b_result_row", ov_b43b_result_row, g_guard_b43b_result_row, 91},
    {0x8009FDCCu, "b43b_banner_clip", ov_b43b_banner_clip, g_guard_b43b_banner_clip, 24},
    {0x800B8060u, "b43b_hud_vs", ov_b43b_hud_vs, g_guard_b43b_hud_vs, 26},
    {0x800B82C8u, "b43b_hud_vs_teams", ov_b43b_hud_vs_teams, g_guard_b43b_hud_vs_teams, 28},
    {0x80023870u, "b44a_model_bank", ov_b44a_model_bank, NULL, 37},
    {0x80028C70u, "b44a_circuit_unpack", ov_b44a_circuit_unpack, NULL, 39},
    {0x80028EF8u, "b44a_circuit_unload", ov_b44a_circuit_unload, NULL, 19},
    {0x800290A8u, "b44a_unpack_with", ov_b44a_unpack_with, NULL, 12},
    {0x80029130u, "b44a_chunk_string", ov_b44a_chunk_string, NULL, 24},
    {0x8002AF70u, "b44a_stall_retry", ov_b44a_stall_retry, NULL, 17},
    {0x8002BEF4u, "b44a_pause_boot", ov_b44a_pause_boot, NULL, 23},
    {0x8002BF70u, "b44a_load_async", ov_b44a_load_async, NULL, 35},
    {0x8002C1D4u, "b44a_xa_play", ov_b44a_xa_play, NULL, 28},
    {0x8002C2D8u, "b44a_xa_is_playing", ov_b44a_xa_is_playing, NULL, 15},
    {0x8002C334u, "b44a_xa_set_channel", ov_b44a_xa_set_channel, NULL, 26},
    {0x8003C804u, "b44a_mng_unload", ov_b44a_mng_unload, NULL, 18},
    {0x80044AB4u, "b44a_sound_init", ov_b44a_sound_init, NULL, 427},
    {0x80046068u, "b44a_sound_frame", ov_b44a_sound_frame, NULL, 520},
    {0x80046924u, "b44a_path_add", ov_b44a_path_add, NULL, 36},
    {0x80046DCCu, "b44a_path_find", ov_b44a_path_find, NULL, 34},
    {0x8004A4CCu, "b44a_clock_reset", ov_b44a_clock_reset, NULL, 19},
    {0x800542FCu, "b44a_spu_free", ov_b44a_spu_free, NULL, 12},
    {0x80055BCCu, "b44a_card_start", ov_b44a_card_start, NULL, 28},
    {0x8009A93Cu, "b44a_sheet_load", ov_b44a_sheet_load, g_guard_b44a_sheet_load, 16},
    {0x800A47F4u, "b44a_circuit_music", ov_b44a_circuit_music, g_guard_b44a_circuit_music, 22},
    {0x800609A8u, "b44b_screen_create", ov_b44b_screen_create, NULL, 135},
    {0x8006224Cu, "b44b_menu_finish", ov_b44b_menu_finish, NULL, 34},
    {0x8006232Cu, "b44b_menu_destroy", ov_b44b_menu_destroy, NULL, 22},
    {0x8002E3B8u, "b44b_pads_init", ov_b44b_pads_init, NULL, 1204},
    {0x80048720u, "b44b_prim_buffer_init", ov_b44b_prim_buffer_init, NULL, 15},
    {0x80038778u, "b44b_racer_files_unload", ov_b44b_racer_files_unload, NULL, 29},
    {0x8003C794u, "b44b_vram_tile_upload", ov_b44b_vram_tile_upload, NULL, 24},
    {0x80047B2Cu, "b44b_frame_area_prims", ov_b44b_frame_area_prims, NULL, 106},
    {0x80048600u, "b44b_ot_area_set", ov_b44b_ot_area_set, NULL, 25},
    {0x8004E794u, "b44b_set_draw_area", ov_b44b_set_draw_area, NULL, 32},
    {0x80053E60u, "b44b_draw_area_set", ov_b44b_draw_area_set, NULL, 61},
    {0x80048774u, "b44b_display_mode_set", ov_b44b_display_mode_set, NULL, 43},
    {0x8004E174u, "b44b_put_draw_env", ov_b44b_put_draw_env, NULL, 41},
    {0x800BA488u, "b44b_obj_kind14_tick", ov_b44b_obj_kind14_tick, g_guard_b44b_obj_kind14_tick, 18},
    {0x800BA718u, "b44b_obj_kind17_tick", ov_b44b_obj_kind17_tick, g_guard_b44b_obj_kind17_tick, 41},
    {0x800BC45Cu, "b44b_obj_kind36_tick", ov_b44b_obj_kind36_tick, g_guard_b44b_obj_kind36_tick, 23},
    {0x80036A48u, "b44b_palettes_restore", ov_b44b_palettes_restore, NULL, 55},
    {0x800B7D6Cu, "b44b_ghost_lap_done", ov_b44b_ghost_lap_done, g_guard_b44b_ghost_lap_done, 48},
    {0x80033FF0u, "b44b_transition_start", ov_b44b_transition_start, NULL, 12},
    {0x800A2044u, "b44b_racer_progress", ov_b44b_racer_progress, g_guard_b44b_racer_progress, 18},
    {0x8002C824u, "b44b_menu_row_highlight", ov_b44b_menu_row_highlight, NULL, 164},
    /* batch 45 45a. Credit: the original's own instructions on the shortest path (DecompBatch45a.test_zz_credits). */
    {0x8003AE28u, "b45a_maps_frontend", ov_b45a_maps_frontend, NULL, 8},
    {0x8003AE48u, "b45a_maps_select", ov_b45a_maps_select, NULL, 8},
    {0x8003AE04u, "b45a_maps_intro", ov_b45a_maps_intro, NULL, 9},
    {0x80042130u, "b45a_port_player_count", ov_b45a_port_player_count, NULL, 136},
    {0x8002E7E0u, "b45a_buttons_any", ov_b45a_buttons_any, NULL, 152},
    {0x80062B20u, "b45a_menu_goto", ov_b45a_menu_goto, NULL, 3},
    {0x80062494u, "b45a_set_cursor", ov_b45a_set_cursor, NULL, 5},
    {0x8003C530u, "b45a_sheet_copy", ov_b45a_sheet_copy, NULL, 236},
    {0x80062718u, "b45a_find_item", ov_b45a_find_item, NULL, 8},
    {0x80062514u, "b45a_input_flags", ov_b45a_input_flags, NULL, 26},
    {0x80062694u, "b45a_item_enabled", ov_b45a_item_enabled, NULL, 15},
    {0x80041A0Cu, "b45a_character_free", ov_b45a_character_free, NULL, 10},
    {0x80062920u, "b45a_refresh_texts", ov_b45a_refresh_texts, NULL, 18},
    {0x800629FCu, "b45a_menu_draw", ov_b45a_menu_draw, NULL, 22},
    {0x80056C04u, "b45a_card_callback", ov_b45a_card_callback, NULL, 5},
    {0x80056498u, "b45a_card_close", ov_b45a_card_close, NULL, 13},
    {0x80056FA4u, "b45a_card_device_path", ov_b45a_card_device_path, NULL, 22},
    {0x80055C7Cu, "b45a_card_exist", ov_b45a_card_exist, NULL, 16},
    {0x80056000u, "b45a_card_accept", ov_b45a_card_accept, NULL, 16},
    {0x80056E30u, "b45a_card_format", ov_b45a_card_format, NULL, 17},
    {0x800564DCu, "b45a_card_read", ov_b45a_card_read, NULL, 18},
    {0x80056744u, "b45a_card_write", ov_b45a_card_write, NULL, 18},
    {0x80056D34u, "b45a_card_create", ov_b45a_card_create, NULL, 26},
    {0x80043948u, "b45a_one_player", ov_b45a_one_player, NULL, 15},
    {0x800432F0u, "b45a_failed_objective", ov_b45a_failed_objective, NULL, 25},
    {0x80043858u, "b45a_session_records", ov_b45a_session_records, NULL, 524},
    {0x8009DE70u, "b45a_pause_flag", ov_b45a_pause_flag, g_guard_b45a_pause_flag, 7},
    {0x8009DFB8u, "b45a_line_ptr", ov_b45a_line_ptr, g_guard_b45a_line_ptr, 9},
    {0x8009E1ECu, "b45a_graphics_enter", ov_b45a_graphics_enter, g_guard_b45a_graphics_enter, 14},
    {0x8009E3FCu, "b45a_vibration_enter", ov_b45a_vibration_enter, g_guard_b45a_vibration_enter, 25},
    {0x8009DFDCu, "b45a_toggle_row", ov_b45a_toggle_row, g_guard_b45a_toggle_row, 29},
    {0x8009E174u, "b45a_toggle_row_b", ov_b45a_toggle_row_b, g_guard_b45a_toggle_row_b, 29},
    {0x8009E2BCu, "b45a_sound_enter", ov_b45a_sound_enter, g_guard_b45a_sound_enter, 30},
    {0x8009E460u, "b45a_vibration_leave", ov_b45a_vibration_leave, g_guard_b45a_vibration_leave, 12},
    {0x8009E054u, "b45a_value_row", ov_b45a_value_row, g_guard_b45a_value_row, 28},
    {0x8009E0E4u, "b45a_value_row_b", ov_b45a_value_row_b, g_guard_b45a_value_row_b, 28},
    {0x8009E224u, "b45a_graphics_leave", ov_b45a_graphics_leave, g_guard_b45a_graphics_leave, 18},
    {0x8009E334u, "b45a_sound_leave", ov_b45a_sound_leave, g_guard_b45a_sound_leave, 22},
    {0x8009C84Cu, "b45a_pause_title", ov_b45a_pause_title, g_guard_b45a_pause_title, 60},
    {0x80046800u, "b45a_voice_state", ov_b45a_voice_state, NULL, 7},
    {0x800546CCu, "b45a_spu_malloc_init", ov_b45a_spu_malloc_init, NULL, 7},
    {0x80046624u, "b45a_music_volume", ov_b45a_music_volume, NULL, 22},
    {0x800466D8u, "b45a_voice_is_on", ov_b45a_voice_is_on, NULL, 14},
    {0x800465B0u, "b45a_voice_mute", ov_b45a_voice_mute, NULL, 11},
    {0x800463A0u, "b45a_voice_volume", ov_b45a_voice_volume, NULL, 11},
    {0x800A48E8u, "b45a_music2_ch1", ov_b45a_music2_ch1, g_guard_b45a_music2_ch1, 26},
    {0x800A49A4u, "b45a_music2_ch0", ov_b45a_music2_ch0, g_guard_b45a_music2_ch0, 26},
    {0x80045DE8u, "b45a_voice_refresh", ov_b45a_voice_refresh, NULL, 10},
    {0x8002FEF0u, "b45a_character_name", ov_b45a_character_name, NULL, 7},
    {0x800290D8u, "b45a_file_record", ov_b45a_file_record, NULL, 10},
    {0x8002FC28u, "b45a_circuit_remap", ov_b45a_circuit_remap, NULL, 7},
    {0x8002C4DCu, "b45a_load_weights", ov_b45a_load_weights, NULL, 8},
    {0x8002FE54u, "b45a_character_set", ov_b45a_character_set, NULL, 19},
    {0x8002FD28u, "b45a_display_name", ov_b45a_display_name, NULL, 15},
    {0x8002C408u, "b45a_queue_raw_file", ov_b45a_queue_raw_file, NULL, 22},
    {0x8002F774u, "b45a_vehicle_selector", ov_b45a_vehicle_selector, NULL, 33},
    {0x800479DCu, "b45a_event_force", ov_b45a_event_force, NULL, 7},
    {0x80033C30u, "b45b_ai_hint_move", ov_b45b_ai_hint_move, NULL, 9},
    {0x80024F6Cu, "b45b_anim_off", ov_b45b_anim_off, NULL, 3},
    {0x8002527Cu, "b45b_anim_current", ov_b45b_anim_current, NULL, 3},
    {0x80025080u, "b45b_anim_queue", ov_b45b_anim_queue, NULL, 9},
    {0x800B71A4u, "b45b_attack_gate", ov_b45b_attack_gate, g_guard_b45b_attack_gate, 13},
    {0x80021928u, "b45b_preset_cycle", ov_b45b_preset_cycle, NULL, 40},
    {0x80022AF0u, "b45b_preset_copy", ov_b45b_preset_copy, NULL, 52},
    {0x800BA810u, "b45b_palette_cycle", ov_b45b_palette_cycle, g_guard_b45b_palette_cycle, 22},
    {0x800BA0FCu, "b45b_swap_a", ov_b45b_swap_a, g_guard_b45b_swap_a, 47},
    {0x800BA258u, "b45b_swap_b", ov_b45b_swap_b, g_guard_b45b_swap_b, 48},
    {0x8002729Cu, "b45b_world_draw", ov_b45b_world_draw, NULL, 50},
    {0x80048850u, "b45b_display_position", ov_b45b_display_position, NULL, 5},
    {0x8004DBD8u, "b45b_draw_sync", ov_b45b_draw_sync, NULL, 19},
    {0x8004E104u, "b45b_draw_otag", ov_b45b_draw_otag, NULL, 21},
    {0x8003977Cu, "b45b_effects_draw", ov_b45b_effects_draw, NULL, 14},
    {0x8004DFFCu, "b45b_clear_otag", ov_b45b_clear_otag, NULL, 35},
    {0x80031F1Cu, "b45b_emitter_start", ov_b45b_emitter_start, NULL, 16},
    {0x8003D068u, "b45b_particle_start", ov_b45b_particle_start, NULL, 17},
    {0x80096558u, "b45b_effect36", ov_b45b_effect36, g_guard_b45b_effect36, 22},
    {0x80030EA0u, "b45b_matrix_yaw", ov_b45b_matrix_yaw, NULL, 9},
    {0x80030FC4u, "b45b_matrix_axes", ov_b45b_matrix_axes, NULL, 9},
    {0x80027EECu, "b45b_group_off", ov_b45b_group_off, NULL, 7},
    {0x80027F50u, "b45b_group_on", ov_b45b_group_on, NULL, 7},
    {0x80027D6Cu, "b45b_block_find", ov_b45b_block_find, NULL, 29},
    {0x800944D8u, "b45b_angle_step", ov_b45b_angle_step, g_guard_b45b_angle_step, 37},
    {0x8009B020u, "b45b_banner_init", ov_b45b_banner_init, g_guard_b45b_banner_init, 5},
    {0x80086570u, "b45b_hud_challenge", ov_b45b_hud_challenge, g_guard_b45b_hud_challenge, 45},
    {0x800B6FA4u, "b45b_attack_record", ov_b45b_attack_record, g_guard_b45b_attack_record, 12},
    {0x80028780u, "b45b_vec_zero", ov_b45b_vec_zero, NULL, 4},
    {0x8001ABA8u, "b45b_back_colour_load", ov_b45b_back_colour_load, NULL, 9},
    {0x8001A374u, "b45b_back_colour_get", ov_b45b_back_colour_get, NULL, 13},
    {0x800270E0u, "b45b_nodes_free", ov_b45b_nodes_free, NULL, 7},
    {0x80029890u, "b45b_light_mask", ov_b45b_light_mask, NULL, 20},
    {0x80024678u, "b45b_key_blend", ov_b45b_key_blend, NULL, 16},
    {0x80039054u, "b45b_z_axis", ov_b45b_z_axis, NULL, 23},
    {0x80024260u, "b45b_slot_size", ov_b45b_slot_size, NULL, 30},
    {0x8003930Cu, "b45b_part_bind", ov_b45b_part_bind, NULL, 16},
    {0x800BB8E4u, "b45b_scroll_on", ov_b45b_scroll_on, g_guard_b45b_scroll_on, 3},
    {0x800942A0u, "b45b_yaw_get", ov_b45b_yaw_get, g_guard_b45b_yaw_get, 10},
    {0x800BAD40u, "b45b_type_a", ov_b45b_type_a, g_guard_b45b_type_a, 11},
    {0x800BAD90u, "b45b_type_b", ov_b45b_type_b, g_guard_b45b_type_b, 11},
    {0x80023E88u, "b45b_objects_draw", ov_b45b_objects_draw, NULL, 11},
    {0x80024368u, "b45b_objects_reset", ov_b45b_objects_reset, NULL, 11},
    {0x8003112Cu, "b45b_effect16", ov_b45b_effect16, NULL, 11},
    {0x80031230u, "b45b_effect4", ov_b45b_effect4, NULL, 12},
    {0x800312C8u, "b45b_effect12", ov_b45b_effect12, NULL, 12},
    {0x800942C8u, "b45b_point_plus", ov_b45b_point_plus, g_guard_b45b_point_plus, 39},
    {0x80094364u, "b45b_point_minus14", ov_b45b_point_minus14, g_guard_b45b_point_minus14, 39},
    {0x80094400u, "b45b_point_minus30", ov_b45b_point_minus30, g_guard_b45b_point_minus30, 39},
    {0x800BCB6Cu, "b45b_kind44_tick", ov_b45b_kind44_tick, g_guard_b45b_kind44_tick, 21},
    {0x800B91F8u, "b45b_objects_create", ov_b45b_objects_create, g_guard_b45b_objects_create, 17},
    {0x800BCC54u, "b45b_kind44_spawn", ov_b45b_kind44_spawn, g_guard_b45b_kind44_spawn, 7},
    {0x800941C0u, "b45b_yaw_ahead", ov_b45b_yaw_ahead, g_guard_b45b_yaw_ahead, 53},
    {0x8008BE7Cu, "b45b_sphere_probe", ov_b45b_sphere_probe, g_guard_b45b_sphere_probe, 82},
    {0x8002A570u, "b45b_marker_get", ov_b45b_marker_get, NULL, 8},
    {0x8002A79Cu, "b45b_object_modules_load", ov_b45b_object_modules_load, NULL, 21},
    {0x80099930u, "b45b_race_frame", ov_b45b_race_frame, g_guard_b45b_race_frame, 26},
    {0x80038960u, "b45b_racers_destroy", ov_b45b_racers_destroy, NULL, 28},
    {0x8002A69Cu, "b45b_attack_modules_load", ov_b45b_attack_modules_load, NULL, 19},
    {0x800A0418u, "b45b_banner_band", ov_b45b_banner_band, g_guard_b45b_banner_band, 66},
    {0x80085DF8u, "b45b_object_modules_free", ov_b45b_object_modules_free, g_guard_b45b_object_modules_free, 18},
    {0x8009414Cu, "b45b_heading_jump", ov_b45b_heading_jump, g_guard_b45b_heading_jump, 29},
    {0x80038894u, "b45b_position_offset", ov_b45b_position_offset, NULL, 23},
    {0x80028620u, "b45b_path_tag", ov_b45b_path_tag, NULL, 11},
    {0x8002A5A8u, "b45b_start_jitter", ov_b45b_start_jitter, NULL, 208},
    {0x80029A0Cu, "b45b_tuning", ov_b45b_tuning, NULL, 703},
    /* batch 46 46a */
    {0x8002E6C0u, "b46a_pad_mode_if_ready", ov_b46a_pad_mode_if_ready, NULL, 17},
    {0x800433D0u, "b46a_ending_unlocked", ov_b46a_ending_unlocked, NULL, 890},
    {0x80041AE8u, "b46a_teams_valid", ov_b46a_teams_valid, NULL, 215},
    {0x800461E0u, "b46a_voice_fade_set", ov_b46a_voice_fade_set, NULL, 11},
    {0x80041FF4u, "b46a_levels_set", ov_b46a_levels_set, NULL, 139},
    {0x80028D90u, "b46a_circuit_load", ov_b46a_circuit_load, NULL, 60},
    {0x8009D63Cu, "b46a_pause_close", ov_b46a_pause_close, g_guard_b46a_pause_close, 87},
    {0x8009C5D8u, "b46a_pause_item_action", ov_b46a_pause_item_action, g_guard_b46a_pause_item_action, 20},
    {0x8009C948u, "b46a_pause_title_alt", ov_b46a_pause_title_alt, g_guard_b46a_pause_title_alt, 72},
    {0x8009A758u, "b46a_slide_banner", ov_b46a_slide_banner, g_guard_b46a_slide_banner, 61},
    {0x80060D28u, "b46a_menu_add_choice5", ov_b46a_menu_add_choice5, NULL, 227},
    {0x800414D8u, "b46a_player_back", ov_b46a_player_back, NULL, 15},
    {0x80042520u, "b46a_progress_set", ov_b46a_progress_set, NULL, 68},
    {0x80042758u, "b46a_progress_clear", ov_b46a_progress_clear, NULL, 57},
    {0x80041C14u, "b46a_levels_build", ov_b46a_levels_build, NULL, 86107},
    {0x8009EAA8u, "b46a_race_leave", ov_b46a_race_leave, g_guard_b46a_race_leave, 45},
    {0x80086308u, "b46a_hud_rank_row", ov_b46a_hud_rank_row, g_guard_b46a_hud_rank_row, 103},
    {0x8009B5ACu, "b46a_player_panel", ov_b46a_player_panel, g_guard_b46a_player_panel, 151},
    {0x800B72B8u, "b46a_hud_time_trial", ov_b46a_hud_time_trial, g_guard_b46a_hud_time_trial, 70},
    {0x80044F84u, "b46a_sound_play", ov_b46a_sound_play, NULL, 32},
    {0x8004120Cu, "b46a_player_join", ov_b46a_player_join, NULL, 55},
    {0x800BA8E8u, "b46b_create11", ov_b46b_create11, g_guard_b46b_create11, 62},
    {0x800BAA0Cu, "b46b_type3_draw", ov_b46b_type3_draw, g_guard_b46b_type3_draw, 24},
    {0x8002174Cu, "b46b_lines", ov_b46b_lines, NULL, 111},
    {0x8003282Cu, "b46b_zone_push", ov_b46b_zone_push, NULL, 13},
    {0x800361F4u, "b46b_ai_offsets", ov_b46b_ai_offsets, NULL, 54},
    {0x800B9EE0u, "b46b_palette14", ov_b46b_palette14, g_guard_b46b_palette14, 39},
    {0x800B3638u, "b46b_effect42", ov_b46b_effect42, g_guard_b46b_effect42, 22},
    {0x8008F7D0u, "b46b_snap_line", ov_b46b_snap_line, g_guard_b46b_snap_line, 24},
    {0x800B9AF8u, "b46b_create7", ov_b46b_create7, g_guard_b46b_create7, 152},
    {0x80023C1Cu, "b46b_instance_create", ov_b46b_instance_create, NULL, 88},
    {0x80039AA8u, "b46b_tween16", ov_b46b_tween16, NULL, 16},
    {0x8003A3E4u, "b46b_tween32", ov_b46b_tween32, NULL, 16},
    {0x800A84DCu, "b46b_fall13", ov_b46b_fall13, g_guard_b46b_fall13, 88},
    {0x800A6DE8u, "b46b_fall11", ov_b46b_fall11, g_guard_b46b_fall11, 181},
    {0x800AB354u, "b46b_fall10", ov_b46b_fall10, g_guard_b46b_fall10, 134},
    {0x800A0194u, "b46b_wedge", ov_b46b_wedge, g_guard_b46b_wedge, 156},
    {0x8009FEE0u, "b46b_fan", ov_b46b_fan, g_guard_b46b_fan, 874},
    {0x80029AC8u, "b46b_pickups", ov_b46b_pickups, NULL, 19},
    {0x800AA99Cu, "b46b_reentry", ov_b46b_reentry, g_guard_b46b_reentry, 84},
    {0x80034418u, "b46b_models", ov_b46b_models, NULL, 147},
    {0x800B8440u, "b46b_campath", ov_b46b_campath, g_guard_b46b_campath, 29},
    {0x80038064u, "b46b_sparks", ov_b46b_sparks, NULL, 677},
    /* ---- b47a row begin ---- */
    {0x8003C570u, "b47a_mng", ov_b47a_mng, NULL, 29},
    {0x80052EA8u, "b47a_apply", ov_b47a_apply, NULL, 27},
    {0x8009F674u, "b47a_state51_update", ov_b47a_state51_update, g_guard_b47a_state51_update, 54},
    {0x80099A00u, "b47a_race_view", ov_b47a_race_view, g_guard_b47a_race_view, 49},
    {0x800B980Cu, "b47a_kind7", ov_b47a_kind7, g_guard_b47a_kind7, 86},
    {0x8009DAE4u, "b47a_pause_screen", ov_b47a_pause_screen, g_guard_b47a_pause_screen, 88},
    {0x8009F8D0u, "b47a_state52", ov_b47a_state52, g_guard_b47a_state52, 34},
    {0x8009F2C4u, "b47a_state51", ov_b47a_state51, g_guard_b47a_state51, 55},
    {0x8009EED8u, "b47a_state50", ov_b47a_state50, g_guard_b47a_state50, 116},
    {0x800416E0u, "b47a_port_label", ov_b47a_port_label, NULL, 81},
    {0x8009D7B0u, "b47a_pause_update", ov_b47a_pause_update, g_guard_b47a_pause_update, 52},
    {0x800A1928u, "b47a_lap_done", ov_b47a_lap_done, g_guard_b47a_lap_done, 30},
    {0x80043A74u, "b47a_vibration", ov_b47a_vibration, NULL, 31},
    {0x8002ED3Cu, "b47a_assign", ov_b47a_assign, NULL, 32},
    {0x8004219Cu, "b47a_new_unlocks", ov_b47a_new_unlocks, NULL, 35},
    {0x800A2344u, "b47a_knock_out", ov_b47a_knock_out, g_guard_b47a_knock_out, 28},
    {0x8009E710u, "b47a_result_panel", ov_b47a_result_panel, g_guard_b47a_result_panel, 101},
    {0x80085790u, "b47a_relocate", ov_b47a_relocate, g_guard_b47a_relocate, 242},
    {0x8003C138u, "b47a_backdrop_init", ov_b47a_backdrop_init, NULL, 177},
    /* ---- b47a row end ---- */
    /* B47B-row begin */
    {0x8004AC74u, "b47b_heap_realloc", ov_b47b_heap_realloc, NULL, 23},
    {0x8003CB9Cu, "b47b_particle_update", ov_b47b_particle_update, NULL, 16},
    {0x800B5434u, "b47b_attack_start", ov_b47b_attack_start, k_b47b_g_attack_start, 45},
    {0x8003A0A0u, "b47b_color_tween", ov_b47b_color_tween, NULL, 16},
    {0x80039D48u, "b47b_vec16_tween", ov_b47b_vec16_tween, NULL, 16},
    {0x8008E58Cu, "b47b_nearby", ov_b47b_nearby, k_b47b_g_nearby, 39},
    {0x800482C4u, "b47b_ot_viewport", ov_b47b_ot_viewport, NULL, 148},
    {0x8004542Cu, "b47b_sound_play_at", ov_b47b_sound_play_at, NULL, 35},
    {0x800AAC50u, "b47b_fall1_update", ov_b47b_fall1_update, k_b47b_g_fall1_update, 84},
    {0x800AF530u, "b47b_power2_end", ov_b47b_power2_end, k_b47b_g_power2_end, 12},
    {0x800B6220u, "b47b_lock_cone", ov_b47b_lock_cone, k_b47b_g_lock_cone, 55},
    {0x800A75D0u, "b47b_blast_start", ov_b47b_blast_start, k_b47b_g_blast_start, 122},
    {0x800AA254u, "b47b_wake_init", ov_b47b_wake_init, k_b47b_g_wake_init, 195},
    {0x800305C0u, "b47b_sphere_segment", ov_b47b_sphere_segment, NULL, 53},
    {0x800372B8u, "b47b_tint_ops", ov_b47b_tint_ops, NULL, 57},
    {0x80025DB0u, "b47b_instance_create", ov_b47b_instance_create, NULL, 31},
    {0x80047C3Cu, "b47b_video_mode", ov_b47b_video_mode, NULL, 160},
    {0x800969F0u, "b47b_aim_blend", ov_b47b_aim_blend, k_b47b_g_aim_blend, 74},
    {0x800A7AE8u, "b47b_blast_draw", ov_b47b_blast_draw, k_b47b_g_blast_draw, 44},
    {0x800AD7C0u, "b47b_shrink_draw", ov_b47b_shrink_draw, k_b47b_g_shrink_draw, 26},
    {0x800A1C64u, "b48a_place_at_marker", ov_b48a_place_at_marker, g_guard_b48a_place_at_marker, 150},
    {0x800B0628u, "b48a_state20_enter", ov_b48a_state20_enter, g_guard_b48a_state20_enter, 23},
    {0x8008E9ECu, "b48a_ai_control", ov_b48a_ai_control, g_guard_b48a_ai_control, 57},
    {0x80092EBCu, "b48a_trigger_update", ov_b48a_trigger_update, g_guard_b48a_trigger_update, 20},
    {0x80035DD4u, "b48a_racers_create", ov_b48a_racers_create, NULL, 41},
    {0x8009BC58u, "b48a_state4to6_enter", ov_b48a_state4to6_enter, g_guard_b48a_state4to6_enter, 43},
    {0x8002DC14u, "b48a_pads_update", ov_b48a_pads_update, NULL, 618},
    {0x800B78DCu, "b48a_ghost_step", ov_b48a_ghost_step, g_guard_b48a_ghost_step, 46},
    {0x800346C8u, "b48a_racer_create", ov_b48a_racer_create, NULL, 166},
    {0x800A12C0u, "b48a_window_elimination", ov_b48a_window_elimination, g_guard_b48a_window_elimination, 82},
    {0x800335ACu, "b48a_hint_react", ov_b48a_hint_react, NULL, 25},
    {0x800982D4u, "b48a_racer_update", ov_b48a_racer_update, g_guard_b48a_racer_update, 20},
    {0x80022C2Cu, "b48d_camera_init", ov_b48d_camera_init, NULL, 701},
    {0x800A0754u, "b48d_point_win_banner", ov_b48d_point_win_banner, g_guard_b48d_point_win_banner, 31},
    {0x8002F180u, "b48d_race_setup", ov_b48d_race_setup, NULL, 73},
    {0x80036BE8u, "b48d_palette_tint", ov_b48d_palette_tint, NULL, 64},
    {0x80053780u, "b48d_draw_text", ov_b48d_draw_text, NULL, 29},
    {0x80037920u, "b48d_model_orient", ov_b48d_model_orient, NULL, 19},
    {0x8008EFB0u, "b48d_racer_turn", ov_b48d_racer_turn, g_guard_b48d_racer_turn, 75},
    {0x800A53C8u, "b48b_ring_draw", ov_b48b_ring_draw, k_b48b_g_ring_draw, 67},
    {0x800202ACu, "b48b_node_lights", ov_b48b_node_lights, NULL, 12},
    {0x8001FFD8u, "b48b_node_transform", ov_b48b_node_transform, NULL, 40},
    {0x800AA598u, "b48b_wake_append", ov_b48b_wake_append, k_b48b_g_wake_append, 216},
    {0x80095024u, "b48b_effect36_update", ov_b48b_effect36_update, k_b48b_g_effect36_update, 340},
    {0x800B9390u, "b48b_kind7_test", ov_b48b_kind7_test, k_b48b_g_kind7_test, 30},
    {0x80030128u, "b48b_range_test", ov_b48b_range_test, NULL, 30},
    {0x800A9548u, "b48c_wake_update", ov_b48c_wake_update, k_b48c_g_wake_update, 222},
    {0x8003F198u, "b48c_type13", ov_b48c_type13, NULL, 147},
    {0x8003F66Cu, "b48c_type14", ov_b48c_type14, NULL, 145},
    {0x80022410u, "b48c_preset", ov_b48c_preset, NULL, 31},
    {0x800AE09Cu, "b48c_powerup0", ov_b48c_powerup0, k_b48c_g_powerup0, 20},
    {0x800ADBA0u, "b48c_float_draw", ov_b48c_float_draw, k_b48c_g_float_draw, 59},
    {0x800B4E84u, "b48c_indicator", ov_b48c_indicator, k_b48c_g_indicator, 41},
    {0x800949B0u, "b48c_effect36_start", ov_b48c_effect36_start, k_b48c_g_effect36_start, 26},
    {0x80021D88u, "b48c_blend", ov_b48c_blend, NULL, 193},
    {0x8008CA8Cu, "b49a_pairs", ov_b49a_pairs, g_guard_b49a_pairs, 67},
    {0x80086990u, "b49a_bsp_walk", ov_b49a_bsp_walk, g_guard_b49a_bsp_walk, 34},
    {0x80034DBCu, "b49a_model_tilt", ov_b49a_model_tilt, NULL, 21},
    {0x8008BFC8u, "b49a_collide", ov_b49a_collide, g_guard_b49a_collide, 211},
    {0x800915C8u, "b49a_anim_update", ov_b49a_anim_update, g_guard_b49a_anim_update, 24},
    {0x80043EFCu, "b49b_vibration_frame", ov_b49b_vibration_frame, NULL, 16},
    {0x8003B7E0u, "b49b_menu_backdrop_draw", ov_b49b_menu_backdrop_draw, NULL, 354},
    {0x800B3DA4u, "b49b_racer_item_give", ov_b49b_racer_item_give, g_guard_b49b_racer_item_give, 51},
    {0x800971F0u, "b50a_motion", ov_b50a_motion, g_guard_b50a_motion, 75},
    {0x8008FC5Cu, "b50a_speed_update", ov_b50a_speed_update, g_guard_b50a_speed_update, 130},
    {0x8004E268u, "b50a_put_disp_env", ov_b50a_put_disp_env, NULL, 97},
    {0x800315F4u, "b50b_emitter", ov_b50b_emitter, NULL, 20},
    {0x800AE580u, "b50b_powerup2", ov_b50b_powerup2, g_guard_b50b_powerup2, 31},
    {0x80095440u, "b50b_effect36_draw", ov_b50b_effect36_draw, g_guard_b50b_effect36_draw, 30},
    {0x8008746Cu, "b51a_vs_volumes", ov_b51a_vs_volumes, g_guard_b51a_vs_volumes, 155},
    {0x800308B8u, "b51b_effect_update", ov_b51b_effect_update, NULL, 18},
    {0x80050B38u, "b51b_spu_malloc", ov_b51b_spu_malloc, NULL, 50},
    {0x8005AE18u, "b51b_spu_gc", ov_b51b_spu_gc, NULL, 25},
    {0x8008922Cu, "b52a_draw_row", ov_b52a_draw_row, g_guard_b52a_draw_row, 21},
    {0x80087F40u, "b52a_sfx_move", ov_b52a_sfx_move, g_guard_b52a_sfx_move, 23},
    {0x80087FF0u, "b52a_sfx_value", ov_b52a_sfx_value, g_guard_b52a_sfx_value, 36},
    {0x800880D8u, "b52a_sfx_select", ov_b52a_sfx_select, g_guard_b52a_sfx_select, 27},
    {0x80088144u, "b52a_sfx_back", ov_b52a_sfx_back, g_guard_b52a_sfx_back, 10},
    {0x800882A8u, "b52a_title_banner", ov_b52a_title_banner, g_guard_b52a_title_banner, 88},
    {0x8008840Cu, "b52a_window", ov_b52a_window, g_guard_b52a_window, 153},
    {0x80088670u, "b52a_sparkle_spawn", ov_b52a_sparkle_spawn, g_guard_b52a_sparkle_spawn, 51},
    {0x80088868u, "b52a_fade_bar", ov_b52a_fade_bar, g_guard_b52a_fade_bar, 136},
    {0x80088A88u, "b52a_main_menu", ov_b52a_main_menu, g_guard_b52a_main_menu, 40},
    {0x80088D10u, "b52a_row", ov_b52a_row, g_guard_b52a_row, 78},
    {0x800890F4u, "b52a_screen_frame", ov_b52a_screen_frame, g_guard_b52a_screen_frame, 41},
    {0x800891A4u, "b52a_prompt_frame", ov_b52a_prompt_frame, g_guard_b52a_prompt_frame, 32},
    {0x800892C4u, "b52a_toggle_row", ov_b52a_toggle_row, g_guard_b52a_toggle_row, 62},
    {0x800893C4u, "b52a_player_panel", ov_b52a_player_panel, g_guard_b52a_player_panel, 65},
    {0x800894FCu, "b52a_title", ov_b52a_title, g_guard_b52a_title, 9},
    {0x80089520u, "b52a_position_draw", ov_b52a_position_draw, g_guard_b52a_position_draw, 182},
    {0x8008975Cu, "b52a_position_update", ov_b52a_position_update, g_guard_b52a_position_update, 39},
    {0x80089948u, "b52a_vibration_draw", ov_b52a_vibration_draw, g_guard_b52a_vibration_draw, 81},
    {0x80089A8Cu, "b52a_vibration_item", ov_b52a_vibration_item, g_guard_b52a_vibration_item, 53},
    {0x80089BA8u, "b52a_language_flag", ov_b52a_language_flag, g_guard_b52a_language_flag, 101},
    {0x80089284u, "b52a_prompt_row", ov_b52a_prompt_row, g_guard_b52a_prompt_row, 16},
    {0x80086B98u, "b52b_ProfilesReset", ov_b52b_ProfilesReset, g_guard_b52b_ProfilesReset, 2847},
    {0x80084F40u, "b52b_OptionsToWidgets", ov_b52b_OptionsToWidgets, g_guard_b52b_OptionsToWidgets, 774},
    {0x80089E74u, "b52b_OptionEffectsVolume", ov_b52b_OptionEffectsVolume, g_guard_b52b_OptionEffectsVolume, 49},
    {0x80089F64u, "b52b_OptionMusicVolume", ov_b52b_OptionMusicVolume, g_guard_b52b_OptionMusicVolume, 63},
    {0x8008A08Cu, "b52b_OptionStereo", ov_b52b_OptionStereo, g_guard_b52b_OptionStereo, 54},
    {0x8008A168u, "b52b_OptionLanguage", ov_b52b_OptionLanguage, g_guard_b52b_OptionLanguage, 53},
    {0x8008A270u, "b52b_OptionScreenPosition", ov_b52b_OptionScreenPosition, g_guard_b52b_OptionScreenPosition, 11},
    {0x8008A30Cu, "b52b_OptionMinRacers", ov_b52b_OptionMinRacers, g_guard_b52b_OptionMinRacers, 49},
    {0x8008A3D0u, "b52b_OptionLaps", ov_b52b_OptionLaps, g_guard_b52b_OptionLaps, 51},
    {0x8008A54Cu, "b52b_SecretOptionsSyncEnter", ov_b52b_SecretOptionsSyncEnter, g_guard_b52b_SecretOptionsSyncEnter, 328},
    {0x8008A9C4u, "b52b_MenuCbGoParent", ov_b52b_MenuCbGoParent, g_guard_b52b_MenuCbGoParent, 4},
    {0x8008A858u, "b52b_FrontendLanguageConfirm", ov_b52b_FrontendLanguageConfirm, g_guard_b52b_FrontendLanguageConfirm, 35},
    {0x8008A834u, "b52b_FrontendSlotSelect", ov_b52b_FrontendSlotSelect, g_guard_b52b_FrontendSlotSelect, 9},
    {0x800870CCu, "b52b_FrontendFreeScreens", ov_b52b_FrontendFreeScreens, g_guard_b52b_FrontendFreeScreens, 12},
    {0x8008A23Cu, "b52b_PositionScreenEnter", ov_b52b_PositionScreenEnter, g_guard_b52b_PositionScreenEnter, 13},
    {0x8008A2D0u, "b52b_OptionOnOffRow", ov_b52b_OptionOnOffRow, g_guard_b52b_OptionOnOffRow, 15},
    {0x8008A49Cu, "b52b_OptionAutoJump", ov_b52b_OptionAutoJump, g_guard_b52b_OptionAutoJump, 22},
    {0x8008A4F4u, "b52b_OptionPowerUps", ov_b52b_OptionPowerUps, g_guard_b52b_OptionPowerUps, 22},
    {0x8008A61Cu, "b52b_SecretOptionsSyncFrame", ov_b52b_SecretOptionsSyncFrame, g_guard_b52b_SecretOptionsSyncFrame, 324},
    {0x8008A6DCu, "b52b_SecretOptionRow", ov_b52b_SecretOptionRow, g_guard_b52b_SecretOptionRow, 11},
    {0x8008A708u, "b52b_MenuCbEmptyA", ov_b52b_MenuCbEmptyA, g_guard_b52b_MenuCbEmptyA, 2},
    {0x8008A808u, "b52b_MenuCbEmptyB", ov_b52b_MenuCbEmptyB, g_guard_b52b_MenuCbEmptyB, 2},
    {0x8008A810u, "b52b_ProfileListDrawStart", ov_b52b_ProfileListDrawStart, g_guard_b52b_ProfileListDrawStart, 9},
    {0x8008A8E4u, "b52b_MenuCbEmptyC", ov_b52b_MenuCbEmptyC, g_guard_b52b_MenuCbEmptyC, 2},
    {0x8008A8ECu, "b52b_OptionsCancelRestore", ov_b52b_OptionsCancelRestore, g_guard_b52b_OptionsCancelRestore, 9},
    {0x8008A984u, "b52b_OptionsBackupSave", ov_b52b_OptionsBackupSave, g_guard_b52b_OptionsBackupSave, 16},
    {0x8008A9D4u, "b52b_LanguageBackupSave", ov_b52b_LanguageBackupSave, g_guard_b52b_LanguageBackupSave, 5},
    {0x8008A9E8u, "b52b_LanguageCancelRestore", ov_b52b_LanguageCancelRestore, g_guard_b52b_LanguageCancelRestore, 8},
    {0x8008AA1Cu, "b52b_SecretOptionsCancelRestore", ov_b52b_SecretOptionsCancelRestore, g_guard_b52b_SecretOptionsCancelRestore, 8},
    {0x8008AA50u, "b52b_GraphicsBackupSave", ov_b52b_GraphicsBackupSave, g_guard_b52b_GraphicsBackupSave, 5},
    {0x8008AA64u, "b52b_GraphicsCancelRestore", ov_b52b_GraphicsCancelRestore, g_guard_b52b_GraphicsCancelRestore, 8},
    {0x80085394u, "b53a_FrontendBuildScreens", ov_b53a_FrontendBuildScreens, g_guard_b53a_FrontendBuildScreens, 1767},
    {0x8008D894u, "b53a_TimeTrialRecordsBuild", ov_b53a_TimeTrialRecordsBuild, g_guard_b53a_TimeTrialRecordsBuild, 54},
    {0x8008DE64u, "b53a_ProgressScreenBuild", ov_b53a_ProgressScreenBuild, g_guard_b53a_ProgressScreenBuild, 66},
    {0x8008DFC8u, "b53a_CharStatsScreenBuild", ov_b53a_CharStatsScreenBuild, g_guard_b53a_CharStatsScreenBuild, 262},
    {0x8008E120u, "b53a_CharStatsDrawStart", ov_b53a_CharStatsDrawStart, g_guard_b53a_CharStatsDrawStart, 8},
    {0x8008DF6Cu, "b53a_ProgressScreenTitleDraw", ov_b53a_ProgressScreenTitleDraw, g_guard_b53a_ProgressScreenTitleDraw, 9},
    {0x8008DF90u, "b53a_ProgressBackRowDraw", ov_b53a_ProgressBackRowDraw, g_guard_b53a_ProgressBackRowDraw, 14},
    {0x8008D96Cu, "b53a_TimeTrialRecordsEnter", ov_b53a_TimeTrialRecordsEnter, g_guard_b53a_TimeTrialRecordsEnter, 4},
    {0x8008BC88u, "b53a_LoadGameScreenEnter", ov_b53a_LoadGameScreenEnter, g_guard_b53a_LoadGameScreenEnter, 113},
    {0x8008C048u, "b53a_LoadAllRowDraw", ov_b53a_LoadAllRowDraw, g_guard_b53a_LoadAllRowDraw, 10},
    {0x8008C070u, "b53a_LoadGameBackRowDraw", ov_b53a_LoadGameBackRowDraw, g_guard_b53a_LoadGameBackRowDraw, 10},
    {0x8008C098u, "b53a_CardFormatYes", ov_b53a_CardFormatYes, g_guard_b53a_CardFormatYes, 10},
    {0x8008D080u, "b53a_CardOverwriteYes", ov_b53a_CardOverwriteYes, g_guard_b53a_CardOverwriteYes, 13},
    {0x8008BE84u, "b53a_CardSavePromptNo", ov_b53a_CardSavePromptNo, g_guard_b53a_CardSavePromptNo, 19},
    {0x8008C0C0u, "b53a_CardMessageContinue", ov_b53a_CardMessageContinue, g_guard_b53a_CardMessageContinue, 21},
    {0x8008C3E0u, "b53b_card_result", ov_b53b_card_result, g_guard_b53b_card_result, 35},
    {0x8008C2D0u, "b53b_sjis", ov_b53b_sjis, g_guard_b53b_sjis, 21},
    {0x8008BFA4u, "b53b_card_message", ov_b53b_card_message, g_guard_b53b_card_message, 41},
    {0x8008C148u, "b53b_card_format", ov_b53b_card_format, g_guard_b53b_card_format, 49},
    {0x8008B9C0u, "b53b_save_prompt", ov_b53b_save_prompt, g_guard_b53b_save_prompt, 77},
    {0x8008AA98u, "b53b_card_panel", ov_b53b_card_panel, g_guard_b53b_card_panel, 64},
    {0x800872B4u, "b53b_boot_card", ov_b53b_boot_card, g_guard_b53b_boot_card, 70},
    {0x8008ABECu, "b53b_load_screen", ov_b53b_load_screen, g_guard_b53b_load_screen, 241},
    {0x8008AD94u, "b53b_load_row", ov_b53b_load_row, g_guard_b53b_load_row, 64},
    {0x8008A710u, "b53b_stats_row", ov_b53b_stats_row, g_guard_b53b_stats_row, 30},
    {0x80087400u, "b53b_backdrop_bars", ov_b53b_backdrop_bars, g_guard_b53b_backdrop_bars, 23},
    {0x8008D0B8u, "b53b_code_text", ov_b53b_code_text, g_guard_b53b_code_text, 226},
    {0x8008D1FCu, "b53b_record_panel", ov_b53b_record_panel, g_guard_b53b_record_panel, 142},
    {0x8008D504u, "b53b_records_draw", ov_b53b_records_draw, g_guard_b53b_records_draw, 151},
    {0x8008D768u, "b53b_records_update", ov_b53b_records_update, g_guard_b53b_records_update, 19},
    {0x8008D980u, "b53b_progress_board", ov_b53b_progress_board, g_guard_b53b_progress_board, 67},
    {0x8008DB84u, "b53b_progress_row", ov_b53b_progress_row, g_guard_b53b_progress_row, 1852},
    {0x8008E140u, "b53b_portrait", ov_b53b_portrait, g_guard_b53b_portrait, 32},
    {0x80085640u, "b54a_state0", ov_b54a_state0, g_guard_b54a_state0, 17},
    {0x80085684u, "b54a_state1", ov_b54a_state1, g_guard_b54a_state1, 9},
    {0x80085754u, "b54a_stop2", ov_b54a_stop2, g_guard_b54a_stop2, 41},
    {0x800858A4u, "b54a_stop3", ov_b54a_stop3, g_guard_b54a_stop3, 41},
    {0x800855ACu, "b54a_set_depth", ov_b54a_set_depth, g_guard_b54a_set_depth, 2},
    {0x800855B4u, "b54a_set_current", ov_b54a_set_current, g_guard_b54a_set_current, 4},
    {0x800855C4u, "b54a_vlc_all", ov_b54a_vlc_all, g_guard_b54a_vlc_all, 11},
    {0x80085604u, "b54a_frame_range", ov_b54a_frame_range, g_guard_b54a_frame_range, 15},
    {0x800882BCu, "b54c_state0", ov_b54c_state0, g_guard_b54c_state0, 27},
    {0x80088334u, "b54c_state1", ov_b54c_state1, g_guard_b54c_state1, 11},
    {0x80088374u, "b54c_state1_exit", ov_b54c_state1_exit, g_guard_b54c_state1_exit, 8},
    {0x80087B6Cu, "b54c_ending_text", ov_b54c_ending_text, g_guard_b54c_ending_text, 100},
    {0x80088394u, "b54c_stop", ov_b54c_stop, g_guard_b54c_stop, 41},
    {0x80088228u, "b54c_set_depth", ov_b54c_set_depth, g_guard_b54c_set_depth, 2},
    {0x80088230u, "b54c_set_current", ov_b54c_set_current, g_guard_b54c_set_current, 4},
    {0x80088240u, "b54c_vlc_all", ov_b54c_vlc_all, g_guard_b54c_vlc_all, 11},
    {0x80088280u, "b54c_frame_range", ov_b54c_frame_range, g_guard_b54c_frame_range, 15},
    {0x800905A4u, "b54b_word_wrap", ov_b54b_word_wrap, g_guard_b54b_word_wrap, 16},
    {0x800906C8u, "b54b_page_count", ov_b54b_page_count, g_guard_b54b_page_count, 14},
    {0x8008F030u, "b54b_button_icon", ov_b54b_button_icon, g_guard_b54b_button_icon, 22},
    {0x80090AB8u, "b54b_mng_index", ov_b54b_mng_index, g_guard_b54b_mng_index, 4},
    {0x80090AF4u, "b54b_cursor_sound", ov_b54b_cursor_sound, g_guard_b54b_cursor_sound, 30},
    {0x8008F2F8u, "b54b_letter_page", ov_b54b_letter_page, g_guard_b54b_letter_page, 224},
    {0x8008F608u, "b54b_entry_panel", ov_b54b_entry_panel, g_guard_b54b_entry_panel, 222},
    {0x8008FAB0u, "b54b_portrait", ov_b54b_portrait, g_guard_b54b_portrait, 406},
    {0x80090104u, "b54b_draw", ov_b54b_draw, g_guard_b54b_draw, 52},
    {0x800902B8u, "b54b_input", ov_b54b_input, g_guard_b54b_input, 13},
    {0x80090770u, "b54b_setup", ov_b54b_setup, g_guard_b54b_setup, 143},
    {0x800C4A0Cu, "b55a_sound_move", ov_b55a_sound_move, g_guard_b55a_sound_move, 27},
    {0x800C4A78u, "b55a_sound_value", ov_b55a_sound_value, g_guard_b55a_sound_value, 27},
    {0x800C4AE4u, "b55a_sound_confirm", ov_b55a_sound_confirm, g_guard_b55a_sound_confirm, 27},
    {0x800C4B50u, "b55a_sound_back", ov_b55a_sound_back, g_guard_b55a_sound_back, 27},
    {0x800C4930u, "b55a_bonus_round", ov_b55a_bonus_round, g_guard_b55a_bonus_round, 21},
    {0x800C21C8u, "b55a_rank_medal", ov_b55a_rank_medal, g_guard_b55a_rank_medal, 76},
    {0x800C26A8u, "b55a_team_medal", ov_b55a_team_medal, g_guard_b55a_team_medal, 80},
    {0x800C2B70u, "b55a_title_bar", ov_b55a_title_bar, g_guard_b55a_title_bar, 88},
    {0x800C27F4u, "b55a_portrait", ov_b55a_portrait, g_guard_b55a_portrait, 104},
    {0x800C1E70u, "b55a_wins_player", ov_b55a_wins_player, g_guard_b55a_wins_player, 101},
    {0x800C22FCu, "b55a_wins_team", ov_b55a_wins_team, g_guard_b55a_wins_team, 109},
    {0x800C2CD0u, "b55a_player_row", ov_b55a_player_row, g_guard_b55a_player_row, 41},
    {0x800C2E44u, "b55a_team_row", ov_b55a_team_row, g_guard_b55a_team_row, 77},
    {0x800C3054u, "b55a_item_draw", ov_b55a_item_draw, g_guard_b55a_item_draw, 30},
    {0x800C4BC8u, "b55a_zoom", ov_b55a_zoom, g_guard_b55a_zoom, 101},
    {0x800C4D84u, "b55a_lives_panel", ov_b55a_lives_panel, g_guard_b55a_lives_panel, 247},
    {0x800C3244u, "b55a_table_draw", ov_b55a_table_draw, g_guard_b55a_table_draw, 58},
    {0x800C4678u, "b55a_menu_build", ov_b55a_menu_build, g_guard_b55a_menu_build, 158},
    {0x800C3A24u, "b55a_store_records", ov_b55a_store_records, g_guard_b55a_store_records, 31},
    {0x800C3FF8u, "b55a_decide", ov_b55a_decide, g_guard_b55a_decide, 86},
    {0x800875E4u, "b55b_picture_list_set", ov_b55b_picture_list_set, g_guard_b55b_picture_list_set, 210},
    {0x800877A4u, "b55b_style_sound2", ov_b55b_style_sound2, g_guard_b55b_style_sound2, 27},
    {0x80087810u, "b55b_style_sound3", ov_b55b_style_sound3, g_guard_b55b_style_sound3, 27},
    {0x8008787Cu, "b55b_start", ov_b55b_start, g_guard_b55b_start, 54},
    {0x80087570u, "b55b_draw_entry", ov_b55b_draw_entry, g_guard_b55b_draw_entry, 19},
    {0x80085BF4u, "b55b_button_bar", ov_b55b_button_bar, g_guard_b55b_button_bar, 51},
    {0x80087954u, "b55b_wins_screen", ov_b55b_wins_screen, g_guard_b55b_wins_screen, 55},
    {0x800858CCu, "b55b_quit_icons", ov_b55b_quit_icons, g_guard_b55b_quit_icons, 39},
    {0x80085A70u, "b55b_button", ov_b55b_button, g_guard_b55b_button, 26},
    {0x80085DA4u, "b55b_title_banner", ov_b55b_title_banner, g_guard_b55b_title_banner, 86},
    {0x800868E8u, "b55b_wins_pips", ov_b55b_wins_pips, g_guard_b55b_wins_pips, 68},
    {0x80086A98u, "b55b_player_rows", ov_b55b_player_rows, g_guard_b55b_player_rows, 49},
    {0x80085EFCu, "b55b_panel_frame", ov_b55b_panel_frame, g_guard_b55b_panel_frame, 143},
    {0x80086138u, "b55b_wins_row", ov_b55b_wins_row, g_guard_b55b_wins_row, 15},
    {0x800864A0u, "b55b_winner", ov_b55b_winner, g_guard_b55b_winner, 254},
    {0x800C2550u, "b56a_state_draw0", ov_b56a_state_draw0, g_guard_b56a_state_draw0, 8},
    {0x800C25F0u, "b56a_state_draw1", ov_b56a_state_draw1, g_guard_b56a_state_draw1, 8},
    {0x800C267Cu, "b56a_state_draw2", ov_b56a_state_draw2, g_guard_b56a_state_draw2, 8},
    {0x800C26F4u, "b56a_state_draw3", ov_b56a_state_draw3, g_guard_b56a_state_draw3, 8},
    {0x800C2768u, "b56a_state_draw4", ov_b56a_state_draw4, g_guard_b56a_state_draw4, 8},
    {0x800C27DCu, "b56a_state_draw5", ov_b56a_state_draw5, g_guard_b56a_state_draw5, 8},
    {0x800C2838u, "b56a_state_draw6", ov_b56a_state_draw6, g_guard_b56a_state_draw6, 8},
    {0x800C269Cu, "b56a_state3", ov_b56a_state3, g_guard_b56a_state3, 18},
    {0x800C2714u, "b56a_state4", ov_b56a_state4, g_guard_b56a_state4, 17},
    {0x800C2788u, "b56a_state5", ov_b56a_state5, g_guard_b56a_state5, 17},
    {0x800C8424u, "b56a_markers_chunk", ov_b56a_markers_chunk, g_guard_b56a_markers_chunk, 7},
    {0x800C8440u, "b56a_camera_zones_chunk", ov_b56a_camera_zones_chunk, g_guard_b56a_camera_zones_chunk, 15},
    {0x800C8404u, "b56a_scene_update", ov_b56a_scene_update, g_guard_b56a_scene_update, 8},
    {0x800C226Cu, "b56a_exit", ov_b56a_exit, g_guard_b56a_exit, 12},
    {0x800C8384u, "b56a_ai_deadlines", ov_b56a_ai_deadlines, g_guard_b56a_ai_deadlines, 158},
    {0x800C4980u, "b56a_ai_hurry", ov_b56a_ai_hurry, g_guard_b56a_ai_hurry, 21},
    {0x800C22E4u, "b56a_loading_bar", ov_b56a_loading_bar, g_guard_b56a_loading_bar, 44},
    {0x800C847Cu, "b56a_msg_line", ov_b56a_msg_line, g_guard_b56a_msg_line, 34},
    {0x800C8514u, "b56a_msg_first_line", ov_b56a_msg_first_line, g_guard_b56a_msg_first_line, 55},
    {0x800C826Cu, "b56a_msg_frame", ov_b56a_msg_frame, g_guard_b56a_msg_frame, 70},
    {0x800C2BC8u, "b56a_controller_prompt", ov_b56a_controller_prompt, g_guard_b56a_controller_prompt, 60},
    {0x800C2858u, "b56a_title_bar", ov_b56a_title_bar, g_guard_b56a_title_bar, 76},
    {0x800C7CDCu, "b56a_draw_scene", ov_b56a_draw_scene, g_guard_b56a_draw_scene, 42},
    {0x800C2FA4u, "b56a_voice3", ov_b56a_voice3, g_guard_b56a_voice3, 31},
    {0x800C2CB8u, "b56a_footstep", ov_b56a_footstep, g_guard_b56a_footstep, 17},
    {0x800C5AD0u, "b56a_racer_place", ov_b56a_racer_place, g_guard_b56a_racer_place, 24},
    {0x800C4780u, "b56a_stage_reset", ov_b56a_stage_reset, g_guard_b56a_stage_reset, 368},
    {0x800C1C00u, "b56a_load_weights", ov_b56a_load_weights, g_guard_b56a_load_weights, 284},
    {0x800C4AF0u, "b56b_quad_g4", ov_b56b_quad_g4, g_guard_b56b_quad_g4, 17},
    {0x800C7EB0u, "b56b_drift_init", ov_b56b_drift_init, g_guard_b56b_drift_init, 1270},
    {0x800C7FA4u, "b56b_drift_draw", ov_b56b_drift_draw, g_guard_b56b_drift_draw, 2174},
    {0x800C4FB0u, "b56b_cell_panel", ov_b56b_cell_panel, g_guard_b56b_cell_panel, 44},
    {0x800C4C28u, "b56b_cell_ring", ov_b56b_cell_ring, g_guard_b56b_cell_ring, 3335},
    {0x800C57F0u, "b56b_layout", ov_b56b_layout, g_guard_b56b_layout, 98},
    {0x800C5150u, "b56b_backdrop", ov_b56b_backdrop, g_guard_b56b_backdrop, 120},
    {0x800C6264u, "b56b_world_pass", ov_b56b_world_pass, g_guard_b56b_world_pass, 96},
    {0x800C5C8Cu, "b56b_scene_draw", ov_b56b_scene_draw, g_guard_b56b_scene_draw, 41},
    {0x800C3624u, "b57a_tilt", ov_b57a_tilt, g_guard_b57a_tilt, 152},
    {0x800C3100u, "b57a_pose", ov_b57a_pose, g_guard_b57a_pose, 104},
    {0x800C38F8u, "b57a_input", ov_b57a_input, g_guard_b57a_input, 23},
    {0x800C64A8u, "b57a_hold", ov_b57a_hold, g_guard_b57a_hold, 49},
    {0x800C3E34u, "b57a_control", ov_b57a_control, g_guard_b57a_control, 137},
    {0x800C6D70u, "b57b_walk_in_end", ov_b57b_walk_in_end, g_guard_b57b_walk_in_end, 48},
    {0x800C678Cu, "b57b_walk_in", ov_b57b_walk_in, g_guard_b57b_walk_in, 45},
    {0x800C7098u, "b57b_final", ov_b57b_final, g_guard_b57b_final, 127},
    {0x80084E64u, "b58a_rect_step", ov_b58a_rect_step, g_guard_b58a_rect_step, 19},
    {0x800852E0u, "b58a_sparks_draw", ov_b58a_sparks_draw, g_guard_b58a_sparks_draw, 5926},
    {0x80085408u, "b58a_panel_wobble", ov_b58a_panel_wobble, g_guard_b58a_panel_wobble, 37},
    {0x800854D8u, "b58a_panel_frame", ov_b58a_panel_frame, g_guard_b58a_panel_frame, 140},
    {0x80085718u, "b58a_draw_cell", ov_b58a_draw_cell, g_guard_b58a_draw_cell, 126},
    {0x800859DCu, "b58a_mode_title", ov_b58a_mode_title, g_guard_b58a_mode_title, 92},
    {0x80085B4Cu, "b58a_hint_confirm", ov_b58a_hint_confirm, g_guard_b58a_hint_confirm, 35},
    {0x80085CE4u, "b58a_hint_quit", ov_b58a_hint_quit, g_guard_b58a_hint_quit, 35},
    {0x80085E7Cu, "b58a_draw_hint", ov_b58a_draw_hint, g_guard_b58a_draw_hint, 27},
    {0x8008605Cu, "b58a_hint_applies", ov_b58a_hint_applies, g_guard_b58a_hint_applies, 19},
    {0x800861A8u, "b58a_hint_cycle", ov_b58a_hint_cycle, g_guard_b58a_hint_cycle, 54},
    {0x80088220u, "b58a_team_screen", ov_b58a_team_screen, g_guard_b58a_team_screen, 218},
    {0x8008502Cu, "b58a_build_available", ov_b58a_build_available, g_guard_b58a_build_available, 66},
    {0x80086774u, "b58a_draw_grid", ov_b58a_draw_grid, g_guard_b58a_draw_grid, 2183},
    {0x80086344u, "b58a_draw_frame", ov_b58a_draw_frame, g_guard_b58a_draw_frame, 202},
    {0x800899B8u, "b58b_set_panel_rects", ov_b58b_set_panel_rects, g_guard_b58b_set_panel_rects, 38},
    {0x80089920u, "b58b_team_confirm", ov_b58b_team_confirm, g_guard_b58b_team_confirm, 17},
    {0x80089A50u, "b58b_count_humans", ov_b58b_count_humans, g_guard_b58b_count_humans, 276},
    {0x80086D1Cu, "b58b_level_badge", ov_b58b_level_badge, g_guard_b58b_level_badge, 31},
    {0x80086B68u, "b58b_char_banner", ov_b58b_char_banner, g_guard_b58b_char_banner, 72},
    {0x80086E80u, "b58b_pad_icon", ov_b58b_pad_icon, g_guard_b58b_pad_icon, 104},
    {0x800872CCu, "b58b_player_frame", ov_b58b_player_frame, g_guard_b58b_player_frame, 89},
    {0x80087048u, "b58b_port_label", ov_b58b_port_label, g_guard_b58b_port_label, 70},
    {0x8008A040u, "b58b_prompt_box", ov_b58b_prompt_box, g_guard_b58b_prompt_box, 144},
    {0x8008A280u, "b58b_prompt_panel", ov_b58b_prompt_panel, g_guard_b58b_prompt_panel, 84},
    {0x800883DCu, "b58b_team_cursor", ov_b58b_team_cursor, g_guard_b58b_team_cursor, 30},
    {0x800874DCu, "b58b_cursor", ov_b58b_cursor, g_guard_b58b_cursor, 24},
    {0x8008A464u, "b58b_prompt_common", ov_b58b_prompt_common, g_guard_b58b_prompt_common, 29},
    {0x80084DB4u, "b59a_team_to_id", ov_b59a_team_to_id, g_guard_b59a_team_to_id, 7},
    {0x80087978u, "b59a_split_on_select", ov_b59a_split_on_select, g_guard_b59a_split_on_select, 18},
    {0x80084C20u, "b59a_assign_ids", ov_b59a_assign_ids, g_guard_b59a_assign_ids, 22},
    {0x800877A0u, "b59a_join_on_start", ov_b59a_join_on_start, g_guard_b59a_join_on_start, 23},
    {0x8008800Cu, "b59a_update_team", ov_b59a_update_team, g_guard_b59a_update_team, 33},
    {0x80087B08u, "b59a_update_char", ov_b59a_update_char, g_guard_b59a_update_char, 57},
    {0x80089E60u, "b59b_step_back", ov_b59b_step_back, g_guard_b59b_step_back, 62},
    {0x8008B1C0u, "b59b_time_trial", ov_b59b_time_trial, g_guard_b59b_time_trial, 26},
    {0x8008A958u, "b59b_quit_menu", ov_b59b_quit_menu, g_guard_b59b_quit_menu, 33},
    {0x8008ABCCu, "b59b_another_player", ov_b59b_another_player, g_guard_b59b_another_player, 58},
    {0x8008AEA4u, "b59b_split", ov_b59b_split, g_guard_b59b_split, 58},
    {0x80084CD0u, "b60a_row_tint", ov_b60a_row_tint, g_guard_b60a_row_tint, 33},
    {0x80088568u, "b60a_grid_cell", ov_b60a_grid_cell, g_guard_b60a_grid_cell, 37},
    {0x800885FCu, "b60a_mice_easy_cell", ov_b60a_mice_easy_cell, g_guard_b60a_mice_easy_cell, 19},
    {0x80088648u, "b60a_tournament_draw", ov_b60a_tournament_draw, g_guard_b60a_tournament_draw, 31},
    {0x800884DCu, "b60a_panels_draw", ov_b60a_panels_draw, g_guard_b60a_panels_draw, 128},
    {0x8008B230u, "b60a_slide_rect_frame", ov_b60a_slide_rect_frame, g_guard_b60a_slide_rect_frame, 27},
    {0x80086C7Cu, "b60a_spin_sprite", ov_b60a_spin_sprite, g_guard_b60a_spin_sprite, 21},
    {0x80085918u, "b60a_confirm_icons", ov_b60a_confirm_icons, g_guard_b60a_confirm_icons, 39},
    {0x80085ABCu, "b60a_quit_icons", ov_b60a_quit_icons, g_guard_b60a_quit_icons, 39},
    {0x80085C60u, "b60a_hint_bar", ov_b60a_hint_bar, g_guard_b60a_hint_bar, 29},
    {0x80085EA0u, "b60a_hint_animate", ov_b60a_hint_animate, g_guard_b60a_hint_animate, 48},
    {0x8008607Cu, "b60a_bottom_bar", ov_b60a_bottom_bar, g_guard_b60a_bottom_bar, 50},
    {0x80085490u, "b60a_title_banner", ov_b60a_title_banner, g_guard_b60a_title_banner, 92},
    {0x80085294u, "b60a_info_frame", ov_b60a_info_frame, g_guard_b60a_info_frame, 59},
    {0x8008B228u, "b60b_noop", ov_b60b_noop, g_guard_b60b_noop, 2},
    {0x8008EBC0u, "b60b_style_sound0", ov_b60b_style_sound0, g_guard_b60b_style_sound0, 27},
    {0x8008EC2Cu, "b60b_style_sound1", ov_b60b_style_sound1, g_guard_b60b_style_sound1, 27},
    {0x8008EC98u, "b60b_style_sound2", ov_b60b_style_sound2, g_guard_b60b_style_sound2, 27},
    {0x8008ED04u, "b60b_style_sound3", ov_b60b_style_sound3, g_guard_b60b_style_sound3, 27},
    {0x8008ED70u, "b60b_open_tournament", ov_b60b_open_tournament, g_guard_b60b_open_tournament, 35},
    {0x8008BCA0u, "b60b_outline_list_set", ov_b60b_outline_list_set, g_guard_b60b_outline_list_set, 11},
    {0x8008BCE8u, "b60b_picture_list_set", ov_b60b_picture_list_set, g_guard_b60b_picture_list_set, 210},
    {0x8008BD10u, "b60b_circuit_picture_load", ov_b60b_circuit_picture_load, g_guard_b60b_circuit_picture_load, 32},
    {0x800886C8u, "b60b_box_rect_set", ov_b60b_box_rect_set, g_guard_b60b_box_rect_set, 30},
    {0x8008C1A0u, "b60b_panels_settled", ov_b60b_panels_settled, g_guard_b60b_panels_settled, 12},
    {0x8008C25Cu, "b60b_select_panel_player", ov_b60b_select_panel_player, g_guard_b60b_select_panel_player, 28},
    {0x8008C478u, "b60b_destroy_screens", ov_b60b_destroy_screens, g_guard_b60b_destroy_screens, 83},
    {0x8008C780u, "b60b_cursor_to_circuit", ov_b60b_cursor_to_circuit, g_guard_b60b_cursor_to_circuit, 32},
    {0x8008C300u, "b60b_init_panels", ov_b60b_init_panels, g_guard_b60b_init_panels, 45},
    {0x80088CF0u, "b60b_character_allowed", ov_b60b_character_allowed, g_guard_b60b_character_allowed, 37},
    {0x8008BFC0u, "b60b_panel_slide", ov_b60b_panel_slide, g_guard_b60b_panel_slide, 291},
    {0x8008D4F8u, "b60b_rect_tween", ov_b60b_rect_tween, g_guard_b60b_rect_tween, 29},
    {0x80087E94u, "b61a_tournament_entry", ov_b61a_tournament_entry, g_guard_b61a_tournament_entry, 17},
    {0x800879CCu, "b61a_tournament_list", ov_b61a_tournament_list, g_guard_b61a_tournament_list, 63},
    {0x800861DCu, "b61a_screen_links", ov_b61a_screen_links, g_guard_b61a_screen_links, 84},
    {0x80087BB8u, "b61a_tournament_cell", ov_b61a_tournament_cell, g_guard_b61a_tournament_cell, 47},
    {0x80086D9Cu, "b61a_cell_badge_zoom", ov_b61a_cell_badge_zoom, g_guard_b61a_cell_badge_zoom, 38},
    {0x80085600u, "b61a_panel_frame", ov_b61a_panel_frame, g_guard_b61a_panel_frame, 164},
    {0x80084D8Cu, "b61a_completion_glow", ov_b61a_completion_glow, g_guard_b61a_completion_glow, 353},
    {0x8008643Cu, "b61a_circuit_info", ov_b61a_circuit_info, g_guard_b61a_circuit_info, 103},
    {0x8008708Cu, "b61a_draw_cell", ov_b61a_draw_cell, g_guard_b61a_draw_cell, 100},
    {0x8008F6A8u, "b61b_unlock_picture_load", ov_b61b_unlock_picture_load, g_guard_b61b_unlock_picture_load, 21},
    {0x8008BE70u, "b61b_picture_decode", ov_b61b_picture_decode, g_guard_b61b_picture_decode, 82},
    {0x8008F55Cu, "b61b_prize_header_draw", ov_b61b_prize_header_draw, g_guard_b61b_prize_header_draw, 83},
    {0x80089DB8u, "b61b_wins_digits_draw", ov_b61b_wins_digits_draw, g_guard_b61b_wins_digits_draw, 52},
    {0x80088B28u, "b61b_panel_screen_draw", ov_b61b_panel_screen_draw, g_guard_b61b_panel_screen_draw, 113},
    {0x80088904u, "b61b_panel_boxes_draw", ov_b61b_panel_boxes_draw, g_guard_b61b_panel_boxes_draw, 137},
    {0x80089F80u, "b61b_result_frame_draw", ov_b61b_result_frame_draw, g_guard_b61b_result_frame_draw, 141},
    {0x80088E84u, "b61b_change_character", ov_b61b_change_character, g_guard_b61b_change_character, 192},
    {0x800892A4u, "b61b_panel_item_draw", ov_b61b_panel_item_draw, g_guard_b61b_panel_item_draw, 35},
    {0x8008972Cu, "b61b_time_digits_draw", ov_b61b_time_digits_draw, g_guard_b61b_time_digits_draw, 340},
    {0x8008AFACu, "b62a_result_screen", ov_b62a_result_screen, g_guard_b62a_result_screen, 21},
    {0x8008A948u, "b62a_challenge_result", ov_b62a_challenge_result, g_guard_b62a_challenge_result, 206},
    {0x8008A1B8u, "b62a_level_up_banner", ov_b62a_level_up_banner, g_guard_b62a_level_up_banner, 124},
    {0x8008D8F4u, "b62b_build_screens", ov_b62b_build_screens, g_guard_b62b_build_screens, 1510},
    {0x8008EE00u, "b62b_unlock_announce_draw", ov_b62b_unlock_announce_draw, g_guard_b62b_unlock_announce_draw, 101},
    {0x8008B2A0u, "b62b_circuit_outline_draw", ov_b62b_circuit_outline_draw, g_guard_b62b_circuit_outline_draw, 253},
    {0x800C2A10u, "b63a_panel_draw", ov_b63a_panel_draw, g_guard_b63a_panel_draw, 46},
    {0x800C1BA8u, "b63a_commit", ov_b63a_commit, g_guard_b63a_commit, 19},
    {0x800C3794u, "b63a_rank_teams", ov_b63a_rank_teams, g_guard_b63a_rank_teams, 126},
    {0x800C3D60u, "b63a_row_slots_fill", ov_b63a_row_slots_fill, g_guard_b63a_row_slots_fill, 15},
    {0x8008783Cu, "b63b_grid_side_circuit_draw", ov_b63b_grid_side_circuit_draw, g_guard_b63b_grid_side_circuit_draw, 39},
    {0x8008CDB8u, "b63b_challenge_grid_build", ov_b63b_challenge_grid_build, g_guard_b63b_challenge_grid_build, 4391},
    {0x800876CCu, "b63c_style_sound0", ov_b63c_style_sound0, g_guard_b63c_style_sound0, 27},
    {0x80087738u, "b63c_style_sound1", ov_b63c_style_sound1, g_guard_b63c_style_sound1, 27},
    {0x800854A8u, "b63c_picture_decode", ov_b63c_picture_decode, g_guard_b63c_picture_decode, 82},
    {0x80086CC8u, "b63c_progress_draw", ov_b63c_progress_draw, g_guard_b63c_progress_draw, 28},
    {0x8003AE68u, "b64a_nop_return", ov_b64a_nop_return, NULL, 2},
    {0x80041094u, "b64a_particle_type31_start", ov_b64a_particle_type31_start, NULL, 2},
    {0x8004109Cu, "b64a_particle_type31_update", ov_b64a_particle_type31_update, NULL, 2},
    {0x8003328Cu, "b64a_hit_area_noop", ov_b64a_hit_area_noop, NULL, 2},
    {0x8002E980u, "b64a_boot_stub_after_prim_init", ov_b64a_boot_stub_after_prim_init, NULL, 2},
    {0x8002E988u, "b64a_boot_stub_after_vibration", ov_b64a_boot_stub_after_vibration, NULL, 2},
    {0x80042194u, "b64a_return_zero_stub", ov_b64a_return_zero_stub, NULL, 2},
    {0x800AD450u, "b64a_blast_victim_tint_draw", ov_b64a_blast_victim_tint_draw, g_guard_b64a_blast_victim_tint_draw, 2},
    {0x800ABB8Cu, "b64a_state34_fx_draw", ov_b64a_state34_fx_draw, g_guard_b64a_state34_fx_draw, 2},
    {0x800AD6B8u, "b64a_effect64_end", ov_b64a_effect64_end, g_guard_b64a_effect64_end, 2},
    {0x800AD6C0u, "b64a_effect66_start", ov_b64a_effect66_start, g_guard_b64a_effect66_start, 2},
    {0x800AD6C8u, "b64a_effect66_update", ov_b64a_effect66_update, g_guard_b64a_effect66_update, 2},
    {0x800AD6D0u, "b64a_effect66_end", ov_b64a_effect66_end, g_guard_b64a_effect66_end, 2},
    {0x800AD6D8u, "b64a_effect66_draw", ov_b64a_effect66_draw, g_guard_b64a_effect66_draw, 2},
    {0x800B89C8u, "b64a_obj_kind22_tick", ov_b64a_obj_kind22_tick, g_guard_b64a_obj_kind22_tick, 2},
    {0x800BB538u, "b64a_obj_create_kind51", ov_b64a_obj_create_kind51, g_guard_b64a_obj_create_kind51, 2},
    {0x800BB1FCu, "b64a_race_obj_type3_slot0", ov_b64a_race_obj_type3_slot0, g_guard_b64a_race_obj_type3_slot0, 2},
    {0x800BB204u, "b64a_race_obj_type4_slot0", ov_b64a_race_obj_type4_slot0, g_guard_b64a_race_obj_type4_slot0, 2},
    {0x800BB360u, "b64a_race_obj_type5_slot0", ov_b64a_race_obj_type5_slot0, g_guard_b64a_race_obj_type5_slot0, 2},
    {0x800BB368u, "b64a_race_obj_type5_slot8", ov_b64a_race_obj_type5_slot8, g_guard_b64a_race_obj_type5_slot8, 2},
    {0x800BB3A4u, "b64a_race_obj_type6_slot0", ov_b64a_race_obj_type6_slot0, g_guard_b64a_race_obj_type6_slot0, 2},
    {0x800BB4FCu, "b64a_race_obj_type6_slot8", ov_b64a_race_obj_type6_slot8, g_guard_b64a_race_obj_type6_slot8, 2},
    {0x800AC1F0u, "b64a_effect_draw_nop0", ov_b64a_effect_draw_nop0, g_guard_b64a_effect_draw_nop0, 2},
    {0x800AC02Cu, "b64a_effect_draw_nop1", ov_b64a_effect_draw_nop1, g_guard_b64a_effect_draw_nop1, 2},
    {0x800ACB60u, "b64a_effect_draw_nop12", ov_b64a_effect_draw_nop12, g_guard_b64a_effect_draw_nop12, 2},
    {0x800AC6F4u, "b64a_effect_end_nop10", ov_b64a_effect_end_nop10, g_guard_b64a_effect_end_nop10, 2},
    {0x800ACD50u, "b64a_effect_end_nop14", ov_b64a_effect_end_nop14, g_guard_b64a_effect_end_nop14, 2},
    {0x8009C264u, "b64a_race_scene_stub", ov_b64a_race_scene_stub, g_guard_b64a_race_scene_stub, 2},
    {0x800BC744u, "b64a_obj_kind1_reset", ov_b64a_obj_kind1_reset, g_guard_b64a_obj_kind1_reset, 2},
    {0x800BC4B8u, "b64a_obj_kind36_reset", ov_b64a_obj_kind36_reset, g_guard_b64a_obj_kind36_reset, 2},
    {0x800BB540u, "b64a_obj_kind51_reset", ov_b64a_obj_kind51_reset, g_guard_b64a_obj_kind51_reset, 2},
    {0x800BB548u, "b64a_obj_kind51_destroy", ov_b64a_obj_kind51_destroy, g_guard_b64a_obj_kind51_destroy, 2},
    {0x800BC3ECu, "b64a_obj_kind61_reset", ov_b64a_obj_kind61_reset, g_guard_b64a_obj_kind61_reset, 2},
    {0x800BBDC0u, "b64a_obj_kind62_reset", ov_b64a_obj_kind62_reset, g_guard_b64a_obj_kind62_reset, 2},
    {0x800BD514u, "b64a_obj_kind65_reset", ov_b64a_obj_kind65_reset, g_guard_b64a_obj_kind65_reset, 2},
    {0x800BD840u, "b64a_obj_kind67_reset", ov_b64a_obj_kind67_reset, g_guard_b64a_obj_kind67_reset, 2},
    {0x800BB8DCu, "b64a_obj_kind32_speed_set", ov_b64a_obj_kind32_speed_set, g_guard_b64a_obj_kind32_speed_set, 2},
    {0x800BB8F0u, "b64a_obj_kind32_scroll_off", ov_b64a_obj_kind32_scroll_off, g_guard_b64a_obj_kind32_scroll_off, 2},
    {0x80088740u, "b65a_menu_sparkle_draw", ov_b65a_menu_sparkle_draw, g_guard_b65a_menu_sparkle_draw, 4884},
    {0x8002BDACu, "b65ae_cd_stream_stop", ov_b65a_cd_stream_stop, NULL, 36},
    {0x8001AC2Cu, "b65ae_gte_screen_offset_shift", ov_b65a_gte_screen_offset_shift, NULL, 16},
    {0x800357DCu, "b65b_racer_reset", ov_b65b_racer_reset, NULL, 315},
    {0x80096D08u, "b65b_race_view_camera", ov_b65b_race_view_camera, g_guard_b65b_race_view_camera, 50},
    {0x80090F3Cu, "b65b_racer_human_control", ov_b65b_racer_human_control, g_guard_b65b_racer_human_control, 161},
    {0x800488D4u, "b66ae_frame_period_set", ov_b66a_frame_period_set, NULL, 27},
    {0x8002C0B4u, "b66ae_cd_wait_idle", ov_b66a_cd_wait_idle, NULL, 16},
    {0x8002E428u, "b66ae_pad_main_mode_set", ov_b66a_pad_main_mode_set, NULL, 26},
    {0x8002E4D0u, "b66ae_player_pad_main_mode_set", ov_b66a_player_pad_main_mode_set, NULL, 12},
    {0x80086D4Cu, "b66a_frontend_enter", ov_b66a_frontend_enter, g_guard_b66a_frontend_enter, 59},
    {0x80087DB0u, "b66a_frontend_state0_tick", ov_b66a_frontend_state0_tick, g_guard_b66a_frontend_state0_tick, 18},
    {0x8008D018u, "b67a_card_sync_result", ov_b67a_card_sync_result, g_guard_b67a_card_sync_result, 11},
    {0x8008C84Cu, "b67a_card_check", ov_b67a_card_check, g_guard_b67a_card_check, 29},
    {0x8008C668u, "b67a_save_load", ov_b67a_save_load, g_guard_b67a_save_load, 57},
    {0x8008C918u, "b67a_save_write_new", ov_b67a_save_write_new, g_guard_b67a_save_write_new, 235},
    {0x8008CC9Cu, "b67a_save_write", ov_b67a_save_write, g_guard_b67a_save_write, 230},
    {0x8008D044u, "b67a_card_format_slot", ov_b67a_card_format_slot, g_guard_b67a_card_format_slot, 13},
    {0x8008B19Cu, "b67a_card_slot_poll", ov_b67a_card_slot_poll, g_guard_b67a_card_slot_poll, 15},
    {0x8008520Cu, "b67a_card_boot_probe", ov_b67a_card_boot_probe, g_guard_b67a_card_boot_probe, 44},
    {0x800C2394u, "b67b_prerace_load_character_set", ov_b67b_prerace_load_character_set, g_guard_b67b_prerace_load_character_set, 27},
    {0x800C1EC0u, "b67b_prerace_init", ov_b67b_prerace_init, g_guard_b67b_prerace_init, 12},
    {0x800C241Cu, "b67b_prerace_state0", ov_b67b_prerace_state0, g_guard_b67b_prerace_state0, 25},
    {0x800C2570u, "b67b_prerace_state1", ov_b67b_prerace_state1, g_guard_b67b_prerace_state1, 23},
    {0x800C2610u, "b67b_prerace_state2", ov_b67b_prerace_state2, g_guard_b67b_prerace_state2, 20},
    {0x800C27FCu, "b67b_prerace_state6", ov_b67b_prerace_state6, g_guard_b67b_prerace_state6, 13},
    {0x800C21ECu, "b67b_prerace_update", ov_b67b_prerace_update, g_guard_b67b_prerace_update, 14},
    {0x800C2238u, "b67b_prerace_draw", ov_b67b_prerace_draw, g_guard_b67b_prerace_draw, 13},
    {0x8008BDF4u, "b68a_card_save_prompt_yes", ov_b68a_card_save_prompt_yes, g_guard_b68a_card_save_prompt_yes, 23},
    {0x8008BEF0u, "b68a_card_load_one_start", ov_b68a_card_load_one_start, g_guard_b68a_card_load_one_start, 41},
    {0x8008B390u, "b68a_card_load_all_start", ov_b68a_card_load_all_start, g_guard_b68a_card_load_all_start, 192},
    {0x8008BD34u, "b68a_load_game_screen_leave", ov_b68a_load_game_screen_leave, g_guard_b68a_load_game_screen_leave, 10},
    {0x8008BB44u, "b68a_overwrite_prompt_draw", ov_b68a_overwrite_prompt_draw, g_guard_b68a_overwrite_prompt_draw, 31},
    {0x8008B544u, "b68a_card_save_worker", ov_b68a_card_save_worker, g_guard_b68a_card_save_worker, 29},
    {0x8008B828u, "b68a_card_load_worker", ov_b68a_card_load_worker, g_guard_b68a_card_load_worker, 23},
    {0x800881BCu, "b68b_frontend_open_memoirs", ov_b68b_frontend_open_memoirs, g_guard_b68b_frontend_open_memoirs, 17},
    {0x80088200u, "b68b_frontend_play_showreel", ov_b68b_frontend_play_showreel, g_guard_b68b_frontend_play_showreel, 41},
    {0x80087DF8u, "b68b_frontend_state0_draw", ov_b68b_frontend_state0_draw, g_guard_b68b_frontend_state0_draw, 8},
    {0x80087E18u, "b68b_frontend_draw", ov_b68b_frontend_draw, g_guard_b68b_frontend_draw, 19},
    {0x80087D10u, "b68b_frontend_overlay_tick", ov_b68b_frontend_overlay_tick, g_guard_b68b_frontend_overlay_tick, 12},
    {0x80087D58u, "b68b_frontend_overlay_apply", ov_b68b_frontend_overlay_apply, g_guard_b68b_frontend_overlay_apply, 20},
    {0x80084C48u, "b68b_frontend_start_mode", ov_b68b_frontend_start_mode, g_guard_b68b_frontend_start_mode, 670},
    {0x80087540u, "b68b_frontend_update", ov_b68b_frontend_update, g_guard_b68b_frontend_update, 38},
    {0x8008C538u, "b69a_tracksel_exit", ov_b69a_tracksel_exit, g_guard_b69a_tracksel_exit, 65},
    {0x8008C8D0u, "b69a_tracksel_confirm_circuit", ov_b69a_tracksel_confirm_circuit, g_guard_b69a_tracksel_confirm_circuit, 32},
    {0x8008C9F8u, "b69a_tracksel_panel_confirm", ov_b69a_tracksel_panel_confirm, g_guard_b69a_tracksel_panel_confirm, 55},
    {0x8008D2C0u, "b69a_tracksel_unlock_announce", ov_b69a_tracksel_unlock_announce, g_guard_b69a_tracksel_unlock_announce, 35},
    {0x8008D74Cu, "b69a_tracksel_grid_input_cb", ov_b69a_tracksel_grid_input_cb, g_guard_b69a_tracksel_grid_input_cb, 26},
    {0x8008E028u, "b69a_tracksel_init", ov_b69a_tracksel_init, g_guard_b69a_tracksel_init, 143},
    {0x8008E248u, "b69a_tracksel_update", ov_b69a_tracksel_update, g_guard_b69a_tracksel_update, 28},
    {0x8008E90Cu, "b69a_tracksel_draw", ov_b69a_tracksel_draw, g_guard_b69a_tracksel_draw, 146},
    {0x800855F8u, "b69b_tournsel_exit", ov_b69b_tournsel_exit, g_guard_b69b_tournsel_exit, 25},
    {0x80087A30u, "b69b_tournsel_continue", ov_b69b_tournsel_continue, g_guard_b69b_tournsel_continue, 52},
    {0x800870A0u, "b69b_tournsel_init", ov_b69b_tournsel_init, g_guard_b69b_tournsel_init, 168},
    {0x8008737Cu, "b69b_tournsel_update", ov_b69b_tournsel_update, g_guard_b69b_tournsel_update, 32},
    {0x80090B6Cu, "b70a_memoirs_exit", ov_b70a_memoirs_exit, g_guard_b70a_memoirs_exit, 40},
    {0x8008F160u, "b70a_memoirs_select", ov_b70a_memoirs_select, g_guard_b70a_memoirs_select, 12},
    {0x80090A44u, "b70a_memoirs_frame", ov_b70a_memoirs_frame, g_guard_b70a_memoirs_frame, 16},
    {0x800909ACu, "b70a_memoirs_update", ov_b70a_memoirs_update, g_guard_b70a_memoirs_update, 31},
    {0x800C3634u, "b70c_results_leave", ov_b70c_results_leave, g_guard_b70c_results_leave, 58},
    {0x800C1E14u, "b70c_results_draw", ov_b70c_results_draw, g_guard_b70c_results_draw, 15},
    {0x800C1D68u, "b70c_results_update", ov_b70c_results_update, g_guard_b70c_results_update, 21},
    {0x80085948u, "b70b_intro_state4_leave", ov_b70b_intro_state4_leave, g_guard_b70b_intro_state4_leave, 11},
    {0x80085984u, "b70b_intro_state4_draw", ov_b70b_intro_state4_draw, g_guard_b70b_intro_state4_draw, 8},
    {0x80085578u, "b70b_intro_draw", ov_b70b_intro_draw, g_guard_b70b_intro_draw, 13},
    {0x8008552Cu, "b70b_intro_update", ov_b70b_intro_update, g_guard_b70b_intro_update, 14},
    {0x800856A8u, "b70b_intro_state2_logo", ov_b70b_intro_state2_logo, g_guard_b70b_intro_state2_logo, 25},
    {0x800857F8u, "b70b_intro_state3_movie", ov_b70b_intro_state3_movie, g_guard_b70b_intro_state3_movie, 25},
    {0x80085274u, "b70b_str_play", ov_b70b_str_play, g_guard_b70b_str_play, 168},
    {0x80084F54u, "b70b_str_open", ov_b70b_str_open, g_guard_b70b_str_open, 62},
    {0x800A45E0u, "b71a_state56_update", ov_b71a_state56_update, g_guard_b71a_state56_update, 15},
    {0x800A37ACu, "b71a_state56_enter", ov_b71a_state56_enter, g_guard_b71a_state56_enter, 26},
    {0x8009B174u, "b71a_state1_enter", ov_b71a_state1_enter, g_guard_b71a_state1_enter, 44},
    {0x800A30E8u, "b71a_place_on_track", ov_b71a_place_on_track, g_guard_b71a_place_on_track, 197},
    {0x800A2FB8u, "b71a_scene_build", ov_b71a_scene_build, g_guard_b71a_scene_build, 76},
    {0x8009CC74u, "b71a_pause_menu", ov_b71a_pause_menu, g_guard_b71a_pause_menu, 558},
    {0x800A3E1Cu, "b71a_race_update", ov_b71a_race_update, g_guard_b71a_race_update, 29},
    {0x800A40E8u, "b71a_race_draw", ov_b71a_race_draw, g_guard_b71a_race_draw, 45},
    {0x800211B4u, "b71c_row_update", ov_b71c_row_update, NULL, 13},
    {0x800211E8u, "b71c_row_draw", ov_b71c_row_draw, NULL, 13},
    {0x800478A4u, "b71b_overlay_request", ov_b71b_overlay_request, NULL, 43},
    {0x80047788u, "b71b_script_request", ov_b71b_script_request, NULL, 41},
    {0x80047AC8u, "b71b_boot_state_tick", ov_b71b_boot_state_tick, NULL, 17},
    {0x800473B0u, "b71b_overlay_advance", ov_b71b_overlay_advance, NULL, 19},
    {0x80047F1Cu, "b71b_frame_flip", ov_b71b_frame_flip, NULL, 39183},
    {0x80046B0Cu, "b71b_cd_directory_scan", ov_b71b_cd_directory_scan, NULL, 45},
    {0x80046F50u, "b71b_cd_path_cache_build", ov_b71b_cd_path_cache_build, NULL, 86},
    {0x8002BE5Cu, "b71b_cd_boot", ov_b71b_cd_boot, NULL, 30},
    {0x8004714Cu, "b71b_engine_boot", ov_b71b_engine_boot, NULL, 77},
    {0x800C4BBCu, "b72a_results_menu_noop", ov_b72a_results_menu_noop, g_guard_b72a_results_menu_noop, 2, 2},   /* two words say it all */
    {0x800C2414u, "b72a_prerace_draw_none", ov_b72a_prerace_draw_none, g_guard_b72a_prerace_draw_none, 2, 2},   /* two words say it all */
    {0x8008EB00u, "b72a_tracksel_mdec_decode_step", ov_b72a_tracksel_mdec_decode_step, g_guard_b72a_tracksel_mdec_decode_step, 30},
    {0x8008760Cu, "b72a_tournsel_mdec_decode_step", ov_b72a_tournsel_mdec_decode_step, g_guard_b72a_tournsel_mdec_decode_step, 30},
    {0x80085120u, "b72a_str_tick", ov_b72a_str_tick, g_guard_b72a_str_tick, 17},
    {0x80087A18u, "b72a_script_str_tick", ov_b72a_script_str_tick, g_guard_b72a_script_str_tick, 17},
    {0x8002C148u, "b72b_cd_volume_set", ov_b72b_cd_volume_set, NULL, 19},
    {0x8002BCFCu, "b72b_xa_stop", ov_b72b_xa_stop, NULL, 36},
    {0x8002AE68u, "b72b_mung_task_start", ov_b72b_mung_task_start, NULL, 18},
    {0x8002ABB0u, "b72b_mung_stream_begin", ov_b72b_mung_stream_begin, NULL, 57},
    {0x8002BB78u, "b72b_mung_cd_complete", ov_b72b_mung_cd_complete, NULL, 23},
    {0x8002B120u, "b72b_mung_block_sequencer", ov_b72b_mung_block_sequencer, NULL, 41},
    {0x8002B7B0u, "b72b_mung_sector_handler3", ov_b72b_mung_sector_handler3, NULL, 27},
    {0x8002AA90u, "b72b_cd_command_start", ov_b72b_cd_command_start, NULL, 52},
    {0x8002ACC8u, "b72b_xa_start", ov_b72b_xa_start, NULL, 50},
    {0x8002C560u, "b72b_xa_sector_handler", ov_b72b_xa_sector_handler, NULL, 22},
    {0x8002B038u, "b72b_cd_position_check", ov_b72b_cd_position_check, NULL, 16},
    {0x8002B4E4u, "b72b_cd_file_sector_handler", ov_b72b_cd_file_sector_handler, NULL, 22},
    {0x8002ADB0u, "b72b_cd_task4_start", ov_b72b_cd_task4_start, NULL, 36},
    {0x80084D70u, "b72c_str_out_dma_done", ov_b72b_str_out_dma_done, g_guard_b72b_str_out_dma_done, 29},
    {0x80084E20u, "b72c_str_out_dma_done_flip", ov_b72b_str_out_dma_done_flip, g_guard_b72b_str_out_dma_done_flip, 51},
    {0x80087668u, "b72d_script_str_out_dma_done", ov_b72b_script_str_out_dma_done, g_guard_b72b_script_str_out_dma_done, 29},
    {0x80087718u, "b72d_script_str_out_dma_done_flip", ov_b72b_script_str_out_dma_done_flip, g_guard_b72b_script_str_out_dma_done_flip, 51},
    {0x800853F8u, "b72e_tournsel_picture_strip_done", ov_b72b_tournsel_picture_strip_done, g_guard_b72b_tournsel_picture_strip_done, 32},
    {0x8008BDC0u, "b72f_tracksel_picture_strip_done", ov_b72b_tracksel_picture_strip_done, g_guard_b72b_tracksel_picture_strip_done, 32},
    {0x8008C21Cu, "b72g_card_event_callback", ov_b72b_card_event_callback, g_guard_b72b_card_event_callback, 14},
    {0x8008BD5Cu, "b72g_card_slot_set_status", ov_b72b_card_slot_set_status, g_guard_b72b_card_slot_set_status, 21},
    {0x8008B0ACu, "b72g_load_game_scan_advance", ov_b72b_load_game_scan_advance, g_guard_b72b_load_game_scan_advance, 125},
    {0x800859A8u, "b73a_dec_dctvlc_size", ov_b73a_b73a_dec_dctvlc_size, g_guard_b73a_b73a_dec_dctvlc_size, 8},
    {0x800859D8u, "b73a_dec_dctvlc", ov_b73a_b73a_dec_dctvlc, g_guard_b73a_b73a_dec_dctvlc, 49},
    {0x80085D28u, "b73a_dec_dct_reset", ov_b73a_b73a_dec_dct_reset, g_guard_b73a_b73a_dec_dct_reset, 11},
    {0x80085D5Cu, "b73a_dec_dctin", ov_b73a_b73a_dec_dctin, g_guard_b73a_b73a_dec_dctin, 22},
    {0x80085DD8u, "b73a_dec_dctout", ov_b73a_b73a_dec_dctout, g_guard_b73a_b73a_dec_dctout, 8},
    {0x80085E1Cu, "b73a_dec_dctout_callback", ov_b73a_b73a_dec_dctout_callback, g_guard_b73a_b73a_dec_dctout_callback, 9},
    {0x80085E40u, "b73a_mdec_reset_mode", ov_b73a_b73a_mdec_reset_mode, g_guard_b73a_b73a_mdec_reset_mode, 16},
    {0x80085F30u, "b73a_mdec_in_start", ov_b73a_b73a_mdec_in_start, g_guard_b73a_b73a_mdec_in_start, 36},
    {0x80085FC0u, "b73a_mdec_out_start", ov_b73a_b73a_mdec_out_start, g_guard_b73a_b73a_mdec_out_start, 35},
    {0x8008604Cu, "b73a_mdec_in_sync", ov_b73a_b73a_mdec_in_sync, g_guard_b73a_b73a_mdec_in_sync, 15},
    {0x800860E0u, "b73a_mdec_out_sync", ov_b73a_b73a_mdec_out_sync, g_guard_b73a_b73a_mdec_out_sync, 15},
    {0x80086174u, "b73a_mdec_status", ov_b73a_b73a_mdec_status, g_guard_b73a_b73a_mdec_status, 6},
    {0x8008618Cu, "b73a_mdec_timeout", ov_b73a_b73a_mdec_timeout, g_guard_b73a_b73a_mdec_timeout, 31},
    {0x80087B58u, "b73b_mdec_vlc_table_build", ov_b73a_b73b_mdec_vlc_table_build, g_guard_b73a_b73b_mdec_vlc_table_build, 8},
    {0x80087C48u, "b73b_mdec_init", ov_b73a_b73b_mdec_init, g_guard_b73a_b73b_mdec_init, 11},
    {0x80087C7Cu, "b73b_mdec_in_dma", ov_b73a_b73b_mdec_in_dma, g_guard_b73a_b73b_mdec_in_dma, 22},
    {0x80087CF8u, "b73b_mdec_out_dma", ov_b73a_b73b_mdec_out_dma, g_guard_b73a_b73b_mdec_out_dma, 8},
    {0x80087D18u, "b73b_mdec_callback_set", ov_b73a_b73b_mdec_callback_set, g_guard_b73a_b73b_mdec_callback_set, 9},
    {0x80087D3Cu, "b73b_mdec_reset", ov_b73a_b73b_mdec_reset, g_guard_b73a_b73b_mdec_reset, 16},
    {0x80087E2Cu, "b73b_mdec_dma_start_in", ov_b73a_b73b_mdec_dma_start_in, g_guard_b73a_b73b_mdec_dma_start_in, 36},
    {0x80087EBCu, "b73b_mdec_dma_start_out", ov_b73a_b73b_mdec_dma_start_out, g_guard_b73a_b73b_mdec_dma_start_out, 35},
    {0x80087F48u, "b73b_mdec_in_sync", ov_b73a_b73b_mdec_in_sync, g_guard_b73a_b73b_mdec_in_sync, 15},
    {0x80087FDCu, "b73b_mdec_out_sync", ov_b73a_b73b_mdec_out_sync, g_guard_b73a_b73b_mdec_out_sync, 15},
    {0x80088070u, "b73b_mdec_status_read", ov_b73a_b73b_mdec_status_read, g_guard_b73a_b73b_mdec_status_read, 6},
    {0x80088088u, "b73b_mdec_timeout_reset", ov_b73a_b73b_mdec_timeout_reset, g_guard_b73a_b73b_mdec_timeout_reset, 31},
    {0x80088108u, "b73b_mdec_vlc_decode", ov_b73a_b73b_mdec_vlc_decode, g_guard_b73a_b73b_mdec_vlc_decode, 48},
    {0x80088458u, "b73b_mdec_header_read", ov_b73a_b73b_mdec_header_read, g_guard_b73a_b73b_mdec_header_read, 3},
    {0x80088468u, "b73b_mdec_vlc_size_set", ov_b73a_b73b_mdec_vlc_size_set, g_guard_b73a_b73b_mdec_vlc_size_set, 8},
    {0x800884B0u, "b73c_script_dec_dctvlc_size", ov_b73a_b73c_script_dec_dctvlc_size, g_guard_b73a_b73c_script_dec_dctvlc_size, 8},
    {0x800884E0u, "b73c_script_dec_dctvlc", ov_b73a_b73c_script_dec_dctvlc, g_guard_b73a_b73c_script_dec_dctvlc, 49},
    {0x80088830u, "b73c_script_dec_dct_reset", ov_b73a_b73c_script_dec_dct_reset, g_guard_b73a_b73c_script_dec_dct_reset, 11},
    {0x80088864u, "b73c_script_dec_dctin", ov_b73a_b73c_script_dec_dctin, g_guard_b73a_b73c_script_dec_dctin, 22},
    {0x800888E0u, "b73c_script_dec_dctout", ov_b73a_b73c_script_dec_dctout, g_guard_b73a_b73c_script_dec_dctout, 8},
    {0x80088900u, "b73c_script_dec_dctin_callback", ov_b73a_b73c_script_dec_dctin_callback, g_guard_b73a_b73c_script_dec_dctin_callback, 9},
    {0x80088924u, "b73c_script_dec_dctout_callback", ov_b73a_b73c_script_dec_dctout_callback, g_guard_b73a_b73c_script_dec_dctout_callback, 9},
    {0x80088948u, "b73c_script_mdec_reset_mode", ov_b73a_b73c_script_mdec_reset_mode, g_guard_b73a_b73c_script_mdec_reset_mode, 16},
    {0x80088A38u, "b73c_script_mdec_in_start", ov_b73a_b73c_script_mdec_in_start, g_guard_b73a_b73c_script_mdec_in_start, 36},
    {0x80088AC8u, "b73c_script_mdec_out_start", ov_b73a_b73c_script_mdec_out_start, g_guard_b73a_b73c_script_mdec_out_start, 35},
    {0x80088B54u, "b73c_script_mdec_in_sync", ov_b73a_b73c_script_mdec_in_sync, g_guard_b73a_b73c_script_mdec_in_sync, 15},
    {0x80088BE8u, "b73c_script_mdec_out_sync", ov_b73a_b73c_script_mdec_out_sync, g_guard_b73a_b73c_script_mdec_out_sync, 15},
    {0x80088C7Cu, "b73c_script_mdec_status", ov_b73a_b73c_script_mdec_status, g_guard_b73a_b73c_script_mdec_status, 6},
    {0x80088C94u, "b73c_script_mdec_timeout", ov_b73a_b73c_script_mdec_timeout, g_guard_b73a_b73c_script_mdec_timeout, 31},
    {0x8008F748u, "b73d_mdec_vlc_table_build", ov_b73a_b73d_mdec_vlc_table_build, g_guard_b73a_b73d_mdec_vlc_table_build, 8},
    {0x8008F838u, "b73d_mdec_init", ov_b73a_b73d_mdec_init, g_guard_b73a_b73d_mdec_init, 11},
    {0x8008F86Cu, "b73d_mdec_in_dma", ov_b73a_b73d_mdec_in_dma, g_guard_b73a_b73d_mdec_in_dma, 22},
    {0x8008F8E8u, "b73d_mdec_out_dma", ov_b73a_b73d_mdec_out_dma, g_guard_b73a_b73d_mdec_out_dma, 8},
    {0x8008F908u, "b73d_mdec_callback_set", ov_b73a_b73d_mdec_callback_set, g_guard_b73a_b73d_mdec_callback_set, 9},
    {0x8008F92Cu, "b73d_mdec_reset", ov_b73a_b73d_mdec_reset, g_guard_b73a_b73d_mdec_reset, 16},
    {0x8008FA1Cu, "b73d_mdec_dma_start_in", ov_b73a_b73d_mdec_dma_start_in, g_guard_b73a_b73d_mdec_dma_start_in, 36},
    {0x8008FAACu, "b73d_mdec_dma_start_out", ov_b73a_b73d_mdec_dma_start_out, g_guard_b73a_b73d_mdec_dma_start_out, 35},
    {0x8008FB38u, "b73d_mdec_in_sync", ov_b73a_b73d_mdec_in_sync, g_guard_b73a_b73d_mdec_in_sync, 15},
    {0x8008FBCCu, "b73d_mdec_out_sync", ov_b73a_b73d_mdec_out_sync, g_guard_b73a_b73d_mdec_out_sync, 15},
    {0x8008FC60u, "b73d_mdec_status_read", ov_b73a_b73d_mdec_status_read, g_guard_b73a_b73d_mdec_status_read, 6},
    {0x8008FC78u, "b73d_mdec_timeout_reset", ov_b73a_b73d_mdec_timeout_reset, g_guard_b73a_b73d_mdec_timeout_reset, 31},
    {0x8008FCF8u, "b73d_mdec_vlc_decode", ov_b73a_b73d_mdec_vlc_decode, g_guard_b73a_b73d_mdec_vlc_decode, 48},
    {0x80090048u, "b73d_mdec_header_read", ov_b73a_b73d_mdec_header_read, g_guard_b73a_b73d_mdec_header_read, 3},
    {0x80090058u, "b73d_mdec_vlc_size_set", ov_b73a_b73d_mdec_vlc_size_set, g_guard_b73a_b73d_mdec_vlc_size_set, 8},
    {0x80019CC0u, "b74ae_fix_mul", ov_b74a_fix_mul, NULL, 7},
    {0x80038F3Cu, "b74ae_racer_apply_tuning", ov_b74a_racer_apply_tuning, NULL, 65},
    {0x80042C24u, "b74ae_player_character_open", ov_b74a_player_character_open, NULL, 25},
    {0x80042D5Cu, "b74ae_character_open", ov_b74a_character_open, NULL, 26},
    {0x800430E0u, "b74ae_circuit_open", ov_b74a_circuit_open, NULL, 30},
    {0x8002334Cu, "b74ae_camera_preset_select", ov_b74a_camera_preset_select, NULL, 14},
    {0x80088438u, "b70d_script_state3_return", ov_b70b_script_state3_return, g_guard_b70d_script_state3_return, 16},
    {0x800881F4u, "b70d_script_draw", ov_b70b_script_draw, g_guard_b70d_script_draw, 13},
    {0x800881A8u, "b70d_script_update", ov_b70b_script_update, g_guard_b70d_script_update, 14},
    {0x80087E44u, "b70d_script_state2_tick", ov_b70b_script_state2_tick, g_guard_b70d_script_state2_tick, 39},
    {0x8008784Cu, "b70d_script_str_open", ov_b70b_script_str_open, g_guard_b70d_script_str_open, 62},
    {0x80089818u, "b69c_charsel_leave", ov_b69c_charsel_leave, g_guard_b69c_charsel_leave, 50},
    {0x800896C4u, "b69c_charsel_draw", ov_b69c_charsel_draw, g_guard_b69c_charsel_draw, 111},
    {0x8008906Cu, "b69c_charsel_update", ov_b69c_charsel_update, g_guard_b69c_charsel_update, 34},
    {0x8008868Cu, "b69c_charsel_init", ov_b69c_charsel_init, g_guard_b69c_charsel_init, 877},
    /* B47B-row end */

};

/* One address, two screens: the engine holds one row per address. The row in k_overrides stays; the function of the other
 * screen is here, in the same shape. Such an address is registered without a guard and with FO_CREDIT_SELF: the adapter
 * compares the words itself (untraced, as the engine's guard does), runs the resident function and charges its credit. */
static const MmrOverride k_shared_second[] = {
    {0x800C2E44u, "b72a_prerace_voice1", ov_b72a_prerace_voice1, g_guard_b72a_prerace_voice1, 33},
    {0x80088230u, "b72a_tracksel_game_over_draw", ov_b72a_tracksel_game_over_draw, g_guard_b72a_tracksel_game_over_draw, 153},
    {0x80086990u, "b72a_tracksel_round_info_draw", ov_b72a_tracksel_round_info_draw, g_guard_b72a_tracksel_round_info_draw, 49},
    {0x80085DF8u, "b72a_dct_in_callback", ov_b72a_dct_in_callback, g_guard_b72a_dct_in_callback, 9},
    {0x8008800Cu, "b72a_tracksel_portrait_grey", ov_b72a_tracksel_portrait_grey, g_guard_b72a_tracksel_portrait_grey, 46},
    {0x80088740u, "b72a_tracksel_pad_port_label_draw", ov_b72a_tracksel_pad_port_label_draw, g_guard_b72a_tracksel_pad_port_label_draw, 47},
};
#define B72A_SHARED (sizeof k_shared_second / sizeof k_shared_second[0])
static const MmrOverride* s_shared_first[B72A_SHARED];
static uint64_t s_shared_calls[B72A_SHARED][2];                /* the engine counts by address; these tell the two functions apart */

static int b72a_resident(const MmrOverride* o)
{
    uint32_t w;
    for (w = 0; w < 4u; ++w)
        if (psx_peek_word_untraced(o->addr + 4u * w) != o->guard[w])
            return 0;
    return 1;
}

static int b72a_shared(struct CPUState* cpu, unsigned i)
{
    const MmrOverride* o = &k_shared_second[i];
    int first = 0;
    if (!b72a_resident(o)) {
        o = s_shared_first[i];
        if (!b72a_resident(o))
            return 0;
        first = 1;
    }
    if (!o->fn(cpu))
        return 0;
    ++s_shared_calls[i][first];
    psx_advance_cycles((uint32_t)o->credit);
    return 1;
}

/* TCP: {"cmd":"mod_cmd","name":"mmr_decomp_shared"}: how often each function of a shared address ran */
static int decomp_shared(const char* args, char* reply, int cap)
{
    size_t used = 0, i;
    (void)args;
    for (i = 0; i < B72A_SHARED && used < (size_t)cap; ++i)
        used += (size_t)snprintf(reply + used, (size_t)cap - used, "%s=%llu %s=%llu ", k_shared_second[i].label,
                                 (unsigned long long)s_shared_calls[i][0], s_shared_first[i] ? s_shared_first[i]->label : "none",
                                 (unsigned long long)s_shared_calls[i][1]);
    return 1;
}

static int b72a_shared0(struct CPUState* cpu) { return b72a_shared(cpu, 0u); }
static int b72a_shared1(struct CPUState* cpu) { return b72a_shared(cpu, 1u); }
static int b72a_shared2(struct CPUState* cpu) { return b72a_shared(cpu, 2u); }
static int b72a_shared3(struct CPUState* cpu) { return b72a_shared(cpu, 3u); }
static int b72a_shared4(struct CPUState* cpu) { return b72a_shared(cpu, 4u); }
static int b72a_shared5(struct CPUState* cpu) { return b72a_shared(cpu, 5u); }
static const PSXModFunctionOverrideFn k_shared_adapters[B72A_SHARED] = {
    b72a_shared0, b72a_shared1, b72a_shared2, b72a_shared3, b72a_shared4, b72a_shared5};

/* The runtime arms a package's overrides all or nothing: one row past the table's capacity
 * stops the package (and the game) at activation. The pinned framework holds 4096
 * (FO_MAX_OVERRIDES, func_override.h; 128 before 0.5.0). Register only what the framework this
 * plugin is built against can hold: rows past it (the newest batches) are skipped and those
 * functions run their original instructions. */
static void register_overrides(void)
{
    char id[64];
    size_t n = sizeof k_overrides / sizeof k_overrides[0];
    if (n > (size_t)FO_MAX_OVERRIDES) {
        fprintf(stderr, "mmr.decomp: the framework holds %d function overrides; %zu of %zu registered, "
                "the newest %zu run as original code\n", FO_MAX_OVERRIDES, (size_t)FO_MAX_OVERRIDES, n,
                n - (size_t)FO_MAX_OVERRIDES);
        n = (size_t)FO_MAX_OVERRIDES;
    }
    for (size_t i = 0; i < n; i++) {
        const MmrOverride* o = &k_overrides[i];
        size_t j = 0;
        snprintf(id, sizeof id, "mmr.decomp.floor:%s", o->label);
        while (j < B72A_SHARED && k_shared_second[j].addr != o->addr)
            ++j;
        if (j < B72A_SHARED) {
            s_shared_first[j] = o;
            psx_mod_register_function_override(id, o->addr, k_shared_adapters[j], NULL, 0, FO_CREDIT_SELF);
        } else if (b74a_option_address(o->addr)) {                  /* batch 74: the adapter charges the credit itself */
            psx_mod_register_function_override(id, o->addr, o->fn, NULL, 0, FO_CREDIT_SELF);
        } else {
            psx_mod_register_function_override(id, o->addr, o->fn, o->guard, o->guard ? (o->words ? o->words : 4) : 0, o->credit);
        }
    }
}

PSX_MOD_CONSTRUCTOR(mmr_decomp_register)
{
    psx_mod_register_activation_plugin("mmr.decomp.floor", decomp_activate);
    register_overrides();
    psx_mod_register_command("mmr_decomp_stats", decomp_stats);
    psx_mod_register_command("mmr_decomp_shared", decomp_shared);
}
