# Race-flow states (GAME.BIN, read in batch 35)

States 0-11, 16-20, 50-52 and 56 of the per-racer control state machine (context GAME.BIN
0x800BE434, table 0x800BE098, rule list 0x800BDF78: `items-triggers.md`). Every claim carries
the address that proves it; "(?)" marks a role inferred from context. Text numbers are
entries of the English text table (EXE 0x80010000, `game-modes.md`). Animation, sound and
effect numbers are quoted as the code passes them; the game's own names for them are not
known.

## 1. How the handlers are run (corrects the "enter / update" names)

| Record field | Called by | When | Proof |
|---|---|---|---|
| +4 (`State<N>Enter`) | `StateMachineTick` | **every logic tick** the slot is in the state, not once | jalr at EXE 0x80052E60 (`lw s5,4(rec)`), `RaceUpdate` 0x800A3EC0 |
| +8 (`State<N>Update`) | EXE 0x800536D4 (not named yet), from `RaceDraw` | **every draw pass**: these handlers draw HUD, text and fades | jalr at EXE 0x80053740 (`lw v0,8(rec)`), caller 0x800A41B4 |
| +12 (`State<N>Exit`) | EXE 0x80052EA8 (the transition step, from `RaceDraw` 0x800A43B4) | once, when the slot leaves the state | jalr at EXE 0x80052F60 (`lw v0,12(rec)`) |

So every "Enter" is really the per-tick logic. One-time work is guarded with
`StateJustEntered` (this racer's first tick) or `StateFirstOfState` (first racer of the state:
work done once for everybody). The names are kept; read "Enter" as "per-tick logic" and
"Update" as "draw".

**Info byte 3 (flags) of the state records** (`items-triggers.md` called it "flags (?)"). The
readers found, by `StateFlagsOfSlot` EXE 0x800533DC:

| Bit | Value | Meaning | Reader |
|---|---|---|---|
| 0 | 0x01 | the human may start the pause menu (?): the slot is stored in the pause-owner byte 0x800BDED4 | `G_8009DDDC` 0x8009DE34, called from `RacerUpdate` 0x80098774 |
| 1 | 0x02 | the racer takes part in the shared-screen framing: camera zones and the off-screen test that decides who fell behind | `RaceViewCamera` 0x80096EA0, `G_800965E0` 0x800966DC, `RacerFallOut` 0x800A13D4 |
| 2 | 0x04 | the racer counts as "still racing" (survivor count `G_800A2214`, the three `G_800A26CC` tests, `G_800A2D88`) | 0x800A2280, 0x800A252C, 0x800A272C, 0x800A2DA0 |
| 3 | 0x08 | the race HUD is drawn for this racer (not in 0-4 and 56) | `RaceViewDraw` 0x80099AD8 |

Flag byte per state, read from the table: 0, 1, 56 = 0x00; 2, 3, 4 = 0x01; 5, 6, 18, 19,
50 = 0x09; 7-10, 12, 14, 15 = 0x1F; 11, 13, 53 = 0x1D (no bit 1); 16, 17 = 0x19; 20 = 0x0D;
51, 52 = 0x08. Bit 4 (0x10) has no reader found. State 11 (bonus round) has no bit 1, so
the bonus round skips the shared-screen test (?: the consequence for falls was not read).

Timeouts (info bits 0-15 = 1000 ms and bits 16-23 = event): states 4, 5, 6 (event 0) and 20
(event 6). Nothing else in this document times out through the table; the others end by an
event sent from their own code.

## 2. The states

Ordering follows a normal race: 0, 1, 2, 3, 4, 5, 6, racing, then the end. `mode` = game mode
(state word bits 6-8, 0 VS, 1 VS TEAMS, 2 CHALLENGE, 3 TIME-TRIAL, 4 bonus round);
`humans` = state word bits 13-16; `racers` = bits 9-12; "demo" = `0x80065A14` bit 22 (attract
mode: it also draws "DEMO MODE - PRESS ANY BUTTON", `RaceDraw` 0x800A41FC).

### Start sequence

| State | What it does | Flags, sounds, camera | How it ends |
|---|---|---|---|
| **0** race start (`RacerPlaceOnTrack` 0x800A30E8, update 0x800A4550, exit 0x800A4574) | First racer: resets the race clock 2 (EXE 0x8004A4CC), clears the GO / banner times (+0x354 / +0x358 of the state, 0x800A3160), the first time only (byte 0x800BE428 == 0) builds the race scene (`G_800A2FB8` 0x800A2FB8: object modules, node pool of 32, particle pool, HUD tween `G_8009ADA4(0)`, `RacerSetSpeedFactors`, then sets 0x800BE428 = 1), while on a restart (event 4) it releases the OSD resources instead so that state 1 loads them again (0x800A319C..0x800A31E8); sets the camera zone and preset 9 with its target on a marker: TT = the last marker and the zone under it (0x800A3210..0x800A32B8), other modes = the first marker and the last zone of the circuit's zone table (0x800A32C0..0x800A3310); then `CameraPresetSelect(9, 0)` and `CameraPresetSetTargetPos(9, 0)` (0x800A3320..0x800A3334). Each racer: resets effects, slot >= humans gets the AI bit (+0x31C bit 0, 0x800A337C), lap counter +0x259 = number of laps (state bits 21-24, 0x800A33FC..0x800A3404), +0x25A / +0x25B = 0, lap start +0x238 = 0x7FFFFFFF in TT, 0 otherwise (0x800A3414..0x800A3428), best lap of the player record = "none" except in the bonus round (0x800A3440..0x800A345C). Places the racer on its grid marker (`0x800A1C64`, section 3), plays animation 25 and sets controls locked + reaction animation (+0x31C bits 24 and 23, 0x800A360C..0x800A3638). Update: requests the screen cover with a constant colour (`G_8009A9A4`, 0x800A455C) | no sound; camera preset 9 + zone camera; +0x31C bits 23, 24 set | one tick: sends event 0 to itself, so state 1 (0x800A3780: `StateMachineRequest(a2=0, a3=2)`). **TT only**: a racer that is not the current TT player (slot != state word +8 bits 12-15) gets its model hidden and event 11 (priority 3, 0x800A36C8..0x800A36DC): state 18 |
| **1** fade-in and load (`State1Enter` 0x8009B174, update 0x8009C26C) | First tick: starts loading `\MANIACS\DATA\OSD.MNG;1` (and `DEMOLOGO.MNG` in demo mode) with `E_8002BF70` (0x8009B1C8, 0x8009B1FC; the strings are at 0x80085580 / 0x80085598), starts a 255 -> 0 tween of 500 ms in 0x800C11D8 (0x8009B220). Every tick sets a per-racer value (0..8191, rising as the tween falls) with `0x800385AC` (0x8009B290; a brightness fade-in (?)), and the update requests the screen cover with the tween value as grey (`G_8009A9A4`, 0x8009C2A0; a fade-in from black (?)). Once the load reports 3 (`E_8002C0B4(1)`, 0x8009B29C; meaning of 3 not read (?)) and the tween has reached 0 (0x8009B2B4), unpacks the file with `0x8003C570` into the 24-byte records 0x800BDE3C (and 0x800BDE6C): +16 -> 0x800BDE60 (sprite sheet used by the countdown, GO, HUD) and +24 -> 0x800BDE68 (sound bank used by every race sound) (0x8009B2DC..0x8009B310, 0x8009B324..0x8009B334) | none | event 0 to every slot (priority 3, 0x8009B388): state 2 |
| **2** pre-roll (`State2Enter` 0x8009B3C4, update 0x8009C2B8) | Waits for a button: `E_8002CF94(pad)` (any button but bits 1-2, mask 0xFFF9) with pad 9 (all) or, in TT, the TT player's pad (0x8009B42C). The update blinks the text "PRESS ANY BUTTON TO SKIP FLY-BY" (192) or, in TT, "PRESS ANY BUTTON TO START TIME-TRIAL" (191) (0x8009C30C..0x8009C310, blink = `clock % 1000 < 500`, 0x8009C360). In TT with one human the update also draws the target panel (`0x8009B814`: text 84 "TARGET" and a time, 0x8009B894); with several humans it draws a panel per racer (`0x8009B5AC`, uses text 223 "FIRST PLAYER", 0x8009B660) (0x8009C384..0x8009C3B8) | none | **demo or button**: event 5 (priority 3, 0x8009B4C4) to every slot (TT: only the TT player): state 4. **Otherwise** (not TT) after 2000 ms (`StateElapsed`, 0x8009B510): event 0 to every slot (0x8009B570): state 3. TT waits for the button without limit |
| **3** fly-by (`State3Enter` 0x8009BA30, update 0x8009C3D4, exit 0x8009C454) | Locks the controls (+0x31C bits 24, 23, 0x8009BA84). If not TT, starts the scripted camera `E_80025328(0x03E80016)` (script id 22 of group 1000 (?), 0x8009BB04..0x8009BB10) and the music 15 (`MusicPlay`, 0x8009BB34); the script's result is kept in the byte 0x800BDE64. Each tick: if the camera preset is no longer 7, or there is no script (TT), or a button was pressed, it stops the script (`E_80025328(0x03E80017)`, 0x8009BB60) and selects preset 9 (0x8009BB70); then ends. For AI racers outside TT it applies the tuning factor 4096 (`RacerApplyTuning`, 0x8009BC34..0x8009BC38). Update: the same blinking text 192. Exit: clears +0x31C bits 8, 24, 23, sets speed +0x120 = 0, and `MusicStop` (0x8009C4A4..0x8009C4AC) | music 15, scripted camera (preset 7 while the script runs: the test is at 0x8009BB94) | event 5 to every slot (priority 3, 0x8009BBD8): state 4. Fly-by length = the camera script's |
| **4, 5, 6** countdown (`State4to6Enter` 0x8009BC58, update 0x8009C0B4, exit 0x8009C4C4) | Locks the controls (+0x31C bits 24, 23, 19 on the first tick, 0x8009BC9C..0x8009BCB8). Each of the three states: sound 0, 1, 2 respectively through the OSD bank (outside TT, 0x8009BD64..0x8009BE00), and a 255 -> 0 tween of 750 ms (0x8009BE08..0x8009BE24). State 5 also restarts the HUD tween 0x800C1158 (`G_8009ADA4(2)`, 0x8009BDB4: 2048 -> 0 in 1 s). Racers play animation 16 (AI at once, 0x8009BE78..0x8009BE90; for a human under conditions on speed and the pad that were not fully read (?), 0x8009BE98..0x8009BF04). The update draws the numeral sprite 2, 1, 0 (offset 2100 + 28 * n of the OSD sprite sheet, 0x8009C16C..0x8009C1F4) with the tween as alpha, and tints the racer by the same tween (`0x80036BE8`, 0x8009C244). The exit clears bits 8, 19, 23, 24, gives AI racers a grace time +0x288 = clock + 5000 (0x8009C570), and in state 6 starts the camera swing `0x80097134(2000, 1)` (0x8009C5B8). **Start-boost bookkeeping** (humans only): moving in state 4 flags a false start (bit of 0x800C11F0); in state 5 moving with 800 ms or less left (`0x800534B8` = time left) marks 0x800C11FA, otherwise false start; in state 6 moving between 100 and 600 ms after entry marks 0x800C11F8, otherwise false start (0x8009BF7C..0x8009C094). `G_800939B4` turns these marks into boost level 0, 1 or 2 | sounds 0, 1, 2; numerals 3, 2, 1 (?: which sprite is which digit was not checked); camera unchanged (preset 9) until the swing at the end of state 6 | timeout 1000 ms with event 0 (info 0x...03E8): 4 -> 5 -> 6 -> racing state of the mode (rules 6, 7, 8..12 of the list). **TT**: no sounds, no numerals, and `StateMachineRequest(event 0, priority 4)` is sent every tick (0x8009BE50), so 4, 5 and 6 pass in one tick each |
| **7, 8, 9** racing: VS, VS TEAMS, CHALLENGE (`State7_8*` 0x800B815C, `State9*` 0x800866BC) | **Byte-identical code** (the 168 + 52 + 144 bytes of State 9 equal those of State 7/8). First racer: `RaceGoStart` (section 3). First tick: +0x31C bits 18, 19, 21, 22 set (0x6C0000: can be knocked, 19, wall-hit reaction, push zones) and +0x320 bit 17 (pickups) (0x800B81AC..0x800B81E4). Every tick `RacerTargetableUpdate`. Update: `0x800A3C30` (GO banner). Exit: clears bits 17-22 of +0x31C and bit 17 of +0x320, and `G_8009AFC4` = `0x8003922C(racer)` | race music, GO sound (via `RaceGoStart`) | none by itself: left by events (attacks 7, 8, 13, 14; reactions 15-41; falls 9, 10; warp 11, 12; finish 43, 44; end 3) |
| **10** racing: TIME-TRIAL (`State10*` 0x800B754C) | Same as above but the first tick sets +0x31C bits 19, 20, 21, 22 (0x780000: **targetable always, not knockable**) and does **not** set +0x320 bit 17 (no pickups) (0x800B759C..0x800B75C4); no `RacerTargetableUpdate`. Exit clears bits 19-22 | as above | events only |
| **11** racing: bonus round (`State11*` 0x80086020) | `RaceGoStart`, then +0x31C: bits 20 and 21 cleared, 22 and 19 set, 18 and 17 cleared (not knockable, not targetable, no wall-hit reaction, push zones on) and +0x320 bit 17 set (pickups) (0x800860B4..0x800860E4). **Time limit** from the table at 0x800BD880 `{60000, 50000, 40000, 0}` ms indexed by state word +0xC bits 27-28 (0x800860F0..0x80086104; what that index is: not read (?)): compares the race clock 2 (`ClockNow`) with it. Beeps: a counter at 0x800BD88C is set to 10 during the first 10 s (0x80086150..0x80086164); when clock >= limit - counter * 1000 it plays sound 10 and decrements (0x80086168..0x800861E8): ten beeps, one per second in the last ten seconds. **Time up** (clock > limit): sound 14 and event 44 (0x80086118..0x8008614C). **All tokens collected** (`0x80065A25` = tokens picked up == `0x80065448` = pickups on the circuit, 0x800861F4..0x80086200): `ClockStop(2)` and event 43 (0x80086208..0x8008621C). Both with priority 4 | sounds 14, 10 | events 43 (success, state 51) and 44 (failure, state 52) |

### Respawn and warp

| State | What it does | Flags, sounds, animations | How it ends |
|---|---|---|---|
| **16** fall (`State16Enter` 0x800B0BD8, exit 0x800B2BD8) | First tick: end power-up, `RacerSplashRelease`, animation 24, +0x31C bits 24, 23, `G_80094794(racer, 4, 1)` (0x800B0C18..0x800B0C5C). After 1000 ms in VS with one human or in any multi-human race that is not TT (0x800B0C70..0x800B0CAC), if the racer is not marked "out" (+0x320 bit 2) and someone is still racing (`G_800A2214(0)` > 0), it runs the VS scoring `0x800A2344` (section 4). When the racer lies on a floor (+0x31C bit 3 set, bit 8 clear, 0x800B0CF4): requests event 0 (-> 17), sets +0x31C bit 8, clears +0x154 / +0x158, picks the **fall reason** +0x3B4: `TriggerFallReason(trigger code +0x374)`, else 3 when the height above the stored ground (+0x18C >> 5 minus +0x364) is at least 6145, 4 when at least 1229 (0x800B0D40..0x800B0D90); then `FallEffectStart` (0x800B0D94). Exit: clears bits 8, 24, 23, and if the pending state is not 17, animation back to idle (0x800B2C20..0x800B2C5C) | animation 24; fall effect | event 0 once on the floor: state 17 |
| **17** landed, waiting to respawn (`State17Enter` 0x800B1088, exit 0x800B33E8) | First tick: end power-up, `RacerSplashRelease`; fall reason 12: `RacerStopMotion` and animation 40 (0x800B10DC..0x800B1120); +0x31C bit 24. After 1000 ms (0x800B1140) it requests **event 11 (-> state 18) or event 12 (-> state 19)**, priority 4 (0x800B11C4). In a knock-out mode (VS with one human, or several humans outside TT; the test is 0x800B1148..0x800B1180) with the racer not marked out and nobody else racing (`G_800A2214(0)` == 0) the code sets s1 = 1 (0x800B11A8) and sends 12; on every other path it tests `s1`, which this function never writes: it still holds the caller's s1, and `StateMachineTick` keeps the slot number there (EXE 0x80052E64), so there slot 0 sends 11 and slots 1-3 send 12 (read from 0x800B1088..0x800B11BC; the gameplay effect is only the wait rule of 18 / 19 below). Same `0x800A2344` call as state 16 afterwards (0x800B121C..0x800B1240). Exit: clears bits 8, 24, 23; for reason 12 plays the idle animation; clears +0x3B4 and +0x320 bit 23 (0x800B3438..0x800B3464) | animation 40 (reason 12 only) | events 11 / 12 |
| **18, 19** off-track wait (`State18_19Enter` 0x800B0458) | First tick: clears bit 20 of the item word +0x2A0 (not targetable), ends the power-up, **hides the model** (`RacerHideModel`), stops the racer's sound (`VibrationStart`), plays the idle animation, zeroes +0x400 and +0x377, clears +0x320 bit 9, and stores the marker nearest to the best track distance +0x234: `MarkerForDistance` -> 0x8006556C (0x800B0498..0x800B051C). Then waits: in VS single human or any multi-human non-TT race it proceeds when **every racer is in state 18** (`StateCount(18)` == slots), or when every racer is in 18 or 19 and this racer is in 19 (0x800B055C..0x800B059C); it then sends event 0 (-> 20) and sets 0x80064F74 = 1 (0x800B05A4..0x800B05C4). What happens to a racer left in 18 when only the 19s go on was not worked out (?); in the other modes (CHALLENGE, TEAMS with one human, bonus) event 0 at once; in TT only the current TT player (or a racer with +0x31C bit 10) goes on, the hidden ghosts stay here (0x800B05C8..0x800B0608) | model hidden | event 0 -> state 20 |
| **20** re-entry (`State20Enter` 0x800B0628, exit 0x800B0A18) | Event 6 after 1000 ms (info 0x0D0603E8). First tick: `MarkerForDistance(+0x234)`, end power-up, show the model (`RacerShowModel`), place the racer on that marker with `0x800A1C64`, reset animation, `RacerSetMoveMode(0)`, set the zone camera preset 6 on the new position (0x800B09C4..0x800B09F4). Exit: clears +0x31C bits 8 and 24; AI racers get +0x288 = clock + 5000; **the racer is untargetable for 3 s** (+0x28C = clock + 3000, read by `RacerTargetableUpdate`; not when the locomotion state is 1-4, where +0x28C = 0) and gets effect 7 (`RacerEffectAttach`, 0x800B0A84..0x800B0B64); with `FeatureOn(5)` it gets a kind-16 pickup instead and sound 15 (0x800B0AA0..0x800B0B38); in VS with one human, or in a multi-human race outside TT (the test of state 16), it starts the camera swing `0x80097134(2000, 0)` (0x800B0B78..0x800B0BB4) | model shown, effect 7, camera preset 6 | timeout event 6 after 1000 ms: racing state of the mode (rule 13-17) |

### Event shots and end of race

| State | What it does | Camera, sounds, animations | How it ends |
|---|---|---|---|
| **50** "POINT WIN" (`State50Enter` 0x8009EED8, update 0x800A0D2C, exit 0x800A0E1C) | Entered by event 42, sent by `0x800A2344` to the **surviving racer** of a VS round (0x800A2614). Camera preset 8 (750 ms) in front of the racer: position +0x190.., angle = racer heading + 2048 (0x8009EF1C..0x8009EFF8). First tick: lock the controls, end power-up, stop voices, `G_8009ADA4(3)` (HUD fade in), sound 11 at the racer, locomotion 5 reset (0x8009F018..0x8009F0F4). Animation 19 for locomotion states 0, 2, 5-9 or 71 for 1, 3, 4 (jump table 0x80085600; racer-physics.md names 1 floating, 3 ground, 4 splash, so the split is not simply ground / water), blend 10, held for 3000 ms (+0x378 = 3000, 0x8009F1F8..0x8009F23C). Update: draws the text 184 "POINT WIN" (0x800A0D84, 0x800A0D8C) and runs the banner animation `0x800A0754` (a phase counter 0x800C1248 in 4096ths over 3 phases, then a 2000 ms tail, 0x800A07FC..0x800A0820) (?). Exit: clears bits 24, 23, 19, idle animation | camera preset 8; sound 11; anim 19 / 71 | `0x800A0754` returns non-zero (end of the banner animation (?), 0x800A0DE0): event 0 -> state 18 (rule 64) |
| **51** winner / success (`State51Enter` 0x8009F2C4, update 0x8009F674, exit 0x800A0E88) | Event 43: first place in modes 1-2 (`0x800A1790`), the best of a 2-racer VS, a TT lap better than the record or target, or all bonus tokens. Same camera shot as 50, sound 26 at the racer, animation 21 (blend 20; locomotion 0, 2, 5-9) or 71 (locomotion 1, 3, 4) from the table 0x80085628 (0x8009F5EC..0x8009F654), controls locked. Update: single-human TT with a target (state word +8 bit 21): text 82 "A NEW RECORD!" if the best lap beats the circuit's stored record (+0x1A8 of the table, 0x8009F700..0x8009F710) else 203 "WELL DONE!", plus 84 "TARGET" in the panel `0x8009E710`; TT free play: 82 or 204 "BEST TIME SO FAR!"; bonus round: 203 "WELL DONE!"; other modes: a banner sprite that blinks 300 ms per second (0x8009F7DC..0x8009F850). Then `0x8009ECF8` | camera preset 8, then preset 11 (fast orbit) after 2 s; sound 26 | `0x8009ECF8`: after 5000 ms (elapsed passed by the update) it calls `0x8009EAA8`, which sends event 3 -> state 56 (below) |
| **52** loser / failure (`State52Enter` 0x8009F8D0, update 0x8009FBF8, exit 0x800A0EF4) | Event 44: any other finish, a TT lap slower than the record or target, or a bonus-round time up. Same shot; animation 18 (blend 15) for locomotion 0, 2, 5-9 (0x8009FB74..0x8009FBBC); in CHALLENGE when the racer finished second (+0x258 == 1) the table 0x80085650 gives animation 19 (locomotion 0, 2, 5-9, blend 15) or 71 (1, 3, 4) instead (0x8009FAF0..0x8009FB68); outside CHALLENGE it also sets +0x31C bit 12 (stop, 0x8009FA94..0x8009FAA0); +0x378 = 1500. Update (humans only, `+0x31C` bit 0 clear): bonus round: text 159 "TIME UP"; TT single human: 205 "TOO SLOW!" with 84 "TARGET" (challenge) or 126 "RECORD" (free play); TT several humans: 205 with 183 "BEST LAP"; modes 0-2: the ordinal 63 + rank ("1ST".."8TH", rank = byte +0x258) (0x8009FC88..0x8009FD38). Then `0x8009ECF8` | camera preset 8 then 11; no sound of its own | same 5 s timer, event 3 |
| **56** end of race (`State56Enter` 0x800A37AC, update 0x800A45E0, exit 0x800A468C) | Every racer: end power-up, `RacerSplashEnd`, `RacerSplashRelease`, lock the controls (+0x31C bits 24, 23), animation 0 for AI racers (0x800A37E8..0x800A3844). First racer, first tick: frees the OSD resources `E_8003C804(0x800BDE3C)` (and 0x800BDE6C in demo), `MusicStop`, calls `E_80030E34(0)` and `E_8004630C` (not read), starts a screen fade (`0x80033FF0`, one form when the end code 0x800BE42C is 4, another otherwise), and hands the two end codes 0x800BE42C / 0x800BE430 to `E_800478A4` (0x800A38A8..0x800A3928). A small sequencer in 0x800BE448 then, when the top-level state 0x80068A70 is 5, parks the camera on the first marker / zone, cuts to preset 9 and loops two scripted camera cues (`E_80025328(0x03E80016)` and `0x03E8001A`, 1 s apart) as a background (0x800A3974..0x800A3AB4). Update: when every racer is in this state (`0x80053608`) and the fade is done, sets the **race-over flag 0x800BE429 = 1** (0x800A4674). Exit: clears +0x31C bits 8, 24, 23 and `E_8004A278(0)` | scripted camera loop | event 3 from `0x8009EAA8` (normal end, codes 4 / 1), `RaceUpdate` (demo ended by a button or after 30 s, 0x800A40B8: codes 1 / 1), 0x8009C5D8, SCRIPT 0x800882BC. The top-level machine leaves the race when 0x800BE429 is set (the reader was not read, (?)) |

## 3. Functions behind the states

| Function | Role | Proof |
|---|---|---|
| `RaceGoStart` 0x800A3AD4 | One-time race start, run by the first racer of any racing state. If the race clock 2 is not running (`ClockIsRunning(2)`, EXE 0x8004A630): starts it (`ClockStart(2)`, EXE 0x8004A3D4), plays sound 3 (the GO sound) from the OSD bank, starts a 255 -> 0 tween of 1000 ms on 0x800C11D8, starts the circuit music (`MusicPlayForCircuit`), stores the GO time state +0x354 = `ClockNow(1)` and clears +0x358, and with `FeatureOn(5)` gives every human a kind-16 pickup (type 2, 15 s power-up) and plays sound 15 | 0x800A3AE8..0x800A3C14 |
| `0x800A3C30` | Race overlay drawn from every racing state's update: for 1000 ms after +0x354, the GO sprite (OSD sprite sheet offset 5488, alpha from the tween); for 5000 ms after +0x358 (written by the playoff rule below) a banner that blinks 300 ms per second and plays sound 10 on its second blink | 0x800A3C44..0x800A3E08 |
| `RacerTargetableUpdate` 0x8009AF30 | While the clock is before +0x28C the racer is untargetable (clears +0x31C bit 20, and bit 17 when the item word bit 20 is clear); afterwards sets bits 20 and 17. +0x28C is written by `State20Exit` (clock + 3000) | 0x8009AF40..0x8009AFB0, 0x800B0B54 |
| `0x800A1C64(marker table, index, racer, flags)` | Puts a racer on a marker: position from `0x8002A2C8`, `RacerCollide`, and if another racer is within 40 units tries the next grid slot up to 9 times (`index + 1` modulo `racers`), then floor update, model position, floor cell, and the track distance +0x230 (lap length - 1 when the table is the circuit's marker table, else `RacerProgressUpdate`) with the lap-line bit +0x31C bit 11. Used by state 0 and state 20 | 0x800A1C64..0x800A2040 |
| `0x800A1790(racer, finish time)` | Finish of a racer in modes 1-4: stores the finish time +0x248, sets +0x31C bit 12 (stop), and sends event 43 or 44 (priority 4) and counts the finisher in 0x800BE444. Mode 1 and 2: 43 when rank +0x258 is 0. Mode 3, one human: 43 when best lap +0x240 is below the record (+0x1A8 table) or, in a TT challenge (state +8 bit 21), below the target 0x800BF9B8; several humans: by rank. Mode 4: unreachable (a `BREAK` word at 0x800A18E0). Called from `RacerLapDone` | 0x800A1790..0x800A1920, call 0x800A1C18 |
| `RacerLapDone` end part 0x800A1A60..0x800A1C04 | +0x259 is **laps left**: decremented per lap (15 = not counting), 0 = finished. In VS (mode 0) it decides the two racers by the point bytes 0x80065D70 / 0x80065D71 (state +0x364 + player): more points -> event 43 to that racer and 44 to the other; **a tie with state byte +0xB bit 0 set starts a playoff** (both +0x259 = 15 and the banner time +0x358 = clock, text 123 "PLAYOFF" (?)). Other modes call `0x800A1790` | 0x800A1B10..0x800A1C18 |
| `0x8009ECF8(racer, humanFlag, elapsed)` | Common tail of states 51 and 52: first tick `E_8003922C(racer)`, `G_8009ADA4(3)` (not in the bonus round); at 2000 ms with camera preset 8 cuts to preset 11 aimed at the racer's front; at 5000 ms calls `0x8009EAA8`. AI racers (flag 0) do none of it | 0x8009ECF8..0x8009EED0 |
| `0x8009EAA8` | Leaves the race. TT: moves to the next TT player (state +8 bits 12-15 + 1, 0x8009EAE0..0x8009EB10); if that index is below `humans`, `MusicStop` and event 4 (restart: state 0) for every slot (0x8009EB78..0x8009EB94) and nothing else. Otherwise it stores each player's rank (record +0x4B = racer +0x258) and, in TT, the best lap (record +0x40 = racer +0x240) or, in the other modes, the finish time (+0x248; 0x7FFFFFFF in CHALLENGE when the racer did not finish) in the player records at state +0x30 * player (0x8009EBB8..0x8009EC94); then event 3 (priority 4) to every slot, the end codes 0x800BE42C = 4 and 0x800BE430 = 1, and clears state +8 bits 12-15 (0x8009ECA0..0x8009ECE0) | 0x8009EAB8..0x8009ECE4 |
| `0x8009E710(racer, text A, text B)` | Draws the result panel: a framed box with the text A line and, when B is given, the text B line, plus the formatted time (`E_8004681C`); for several humans a line per player | 0x8009E710..0x8009EA70 |
| `ClockNow(n)` EXE 0x8004A5A0, `ClockStart(n)` 0x8004A3D4, `ClockStop(n)` 0x8004A424, `ClockIsRunning(n)` 0x8004A630, `ClockReset(n, run)` 0x8004A4CC | Four stopwatches on the timer 0x80069584: running bits 0x80069574, offsets 0x80069554, start times 0x80069564. `ClockNow` returns offset (+ elapsed since start while running). Clock 1 is the free ms clock used for banners and blinks, clock 2 the **race clock** (reset in state 0, started by `RaceGoStart`, stopped when the bonus round is won, read by state 11) | EXE 0x8004A5A0..0x8004A62C, 0x8004A3D4..0x8004A41C |
| `G_800939B4` 0x800939B4 | **Start boost level 0-2** of a racer: AI random draw against race settings +0xA8 / +0xAC (2, then 1); human: 2 if marked in 0x800C11F8, 1 if marked in 0x800C11FA, 0 otherwise and always 0 in TT | 0x800939B4..0x80093AF4 |
| `0x80093800` | Applies the start boost once, from `RacerUpdate` within 1000 ms after GO (state +0x354) and only when +0x320 bit 29 is still clear (it then sets it): level 1 sets the speed +0x120 to `FixMul(+0x114, 1433)` (35%), level 2 to `+0x114` (full), spawns a particle, sound 20 and (humans) racer rumble 31 / 32; level 0 sets the speed to 0. The function only runs when +0x320 bit 31 is set (`bgez` at 0x80093820), a bit whose setter is `RacerPlaceAtPoint` EXE 0x8002A2C8 (corrected: see racer-physics.md batch 63; `or v0,v0,0x80000000` at 0x8002A410, store at 0x8002A414, for racers whose +0x31C bit 0 is clear = humans; AI take it from bit 0 of a halfword of the table 0x8006544C, 0x8002A3F0-0x8002A404) | 0x80098330..0x8009836C, 0x80093800..0x800939AC |
| `0x80097134(ms, force)` | Starts a camera transition of `ms` milliseconds towards the zone camera (preset 6): stores the current preset target in 0x800BDD14, the duration in 0x800BDD10 and the start time in 0x800BDD08; cuts to preset 6 when the current one is not 6 (?: the blend itself was not read) | 0x80097134..0x800971E4 |
| `G_8009ADA4(n)` 0x8009ADA4 | HUD alpha tween 0x800C1158: 0 = jump to 2048, 1 = jump to 0, 2 = fade 2048 -> 0 in 1000 ms, 3 = fade 0 -> 2048 | 0x8009ADA4..0x8009AE4C |
| `G_8009A9A4(colour*)` 0x8009A9A4 | Requests the screen cover for the frame (flag 0x800BDD80 = 1; the colour pointer decides 0x800BDD81) (?) | 0x8009A9A4..0x8009A9BC |
| `0x80053608(ctx)` EXE | 1 when every slot above the one being run is in the same state as it (so slot 0 sees "all slots"); used by state 0's exit and state 56 | EXE 0x80053608..0x800536A0 |
| `0x800534B8(ctx)` EXE | Time left before the current state's deadline (0x7FFFFFFF without a deadline) | EXE 0x800534B8..0x80053538 |
| `0x800A2214(exclude)` | Number of racers other than `exclude` that are in a state with info bit 2 (+ a mode-dependent AI filter) | 0x800A2214..0x800A233C |

## 4. VS knock-out and points (`0x800A2344`, called from states 16 and 17)

Read, not fully worked out. `0x800A2344(racer)` is the scoring of one fall in a VS race. It
returns 0 at once for a racer already marked out (+0x320 bit 2, 0x800A2370). Otherwise it
takes the points of the elimination order from the signed byte table 0x800BDF3C (stride 8,
row `racers - 2`: {-1, 1}, {-1, 0, 1}, {-2, -1, 1, 2}, {-2, -1, 0, 1, 2}, read from the
data), adds them to the player's byte at state +0x364 + player (player = slot, or +0x2C in
VS TEAMS), stores the elimination order in +0x260, the time clock + 2000 in +0x25C and marks
the racer out (+0x320 bit 2) (0x800A2380..0x800A24B4). When all racers but one have fallen
(counter 0x800BDF34 == racers - 1) it finds the survivor and calls itself for it; if the
result says the match is won it sends **event 43** to the survivor (state 51), otherwise
**event 42** (state 50 "POINT WIN"), resets the counter and copies the survivor's lap fields
(+0x259, +0x25A, +0x25B) to every racer (0x800A24D0..0x800A26A0). The win threshold comes
from state word +8 bits 25-29 (0x800A2454). The states 16 / 17 call it only in VS-style races.

## 5. What differs per mode

| Aspect | VS (0) | VS TEAMS (1) | CHALLENGE (2) | TIME-TRIAL (3) | Bonus round (4) |
|---|---|---|---|---|---|
| Racing state | 7 | 8 (same code as 7) | 9 (same code as 7) | 10 | 11 |
| Racing flags | knockable, wall-hit, push zones, pickups, targetable by timer | same | same | targetable always, wall-hit, push zones; not knockable, **no pickups**, no targeting timer | push zones, pickups; not knockable, not targetable, no wall-hit |
| Grid | slot = marker | team (+0x2C of the player record) picks the grid slot and the point byte | slot | camera zone from the last marker; only the current TT player (state +8 bits 12-15) is visible, the others are hidden in state 18 | slot |
| Pre-roll | state 2 for 2 s, fly-by in 3 | same | same | state 2 waits for the TT player's button ("START TIME-TRIAL"), **no fly-by**, target panel | as VS |
| Countdown 4-6 | beeps 0, 1, 2 and numerals | same | same | **none** (one tick per state, no sound) | as VS |
| After a fall (16, 17) | VS scoring `0x800A2344`; warp waits for all racers (18/19) | same | no scoring; warp at once | no scoring; ghosts stay hidden | no scoring |
| Time limit | none | none | none | none (best lap against record) | 60 / 50 / 40 s by table index, beeps in the last 10 s |
| Finish | `RacerLapDone`: points of racers 0 and 1 decide 43 / 44 (tie + playoff bit: playoff); knock-out: 42 / 43 | `0x800A1790`, rank 0 = 43 | `0x800A1790`, rank 0 = 43 | `0x800A1790`: lap vs record or target; next TT player in `0x8009EAA8` | 43 when all tokens, 44 on time up |
| Result text (state 52) | "1ST".."8TH" | same | same | "TOO SLOW!" + TARGET / RECORD / BEST LAP | "TIME UP" |
| Result text (state 51) | banner sprite | same | same | "A NEW RECORD!" / "WELL DONE!" / "BEST TIME SO FAR!" | "WELL DONE!" |
| Demo (attract mode) | skips state 2 and 3 (state +8 bit 22), draws "DEMO MODE - PRESS ANY BUTTON", ends after 30 s or a button with event 3 (0x800A4084..0x800A40B8) | | | | |

Rules of the list at 0x800BDF78 that matter here (decoded, rule numbers from 0): event 0
from 6 goes to 7 + mode for groups 0-4 (rules 8-12); event 6 goes to 7 + mode from any state
for groups 0-4 (rules 13-17); event 0 from 20 goes to 7 + mode for groups 0-3 only
(rules 26-29). In the bonus round (group 4) state 20 therefore leaves by its timeout (event 6,
info byte 2 of state 20), never by event 0.

**Per-mode modules.** `RaceViewDraw` picks the per-racer HUD routine with a jump table indexed
by the mode (0x800854F0, `jr` at 0x80099B1C; the HUD is drawn only for racers whose state has
info bit 3 and while the HUD tween 0x800C1158 is below 2048, 0x80099AE0..0x80099AEC):

| Mode | HUD routine (called with context, slot) | Racing state handlers nearby |
|---|---|---|
| 0 VS | 0x800B8060 (0x80099B28) | `State7_8*` 0x800B815C |
| 1 VS TEAMS | 0x800B82C8 (0x80099B3C) | (shares `State7_8*`) |
| 2 CHALLENGE | 0x80086570 (0x80099B50) | `State9*` 0x800866BC |
| 3 TIME-TRIAL | 0x800B72B8 (0x80099B64) | `State10*` 0x800B754C |
| 4 bonus round | 0x80085EC8 (0x80099B78) | `State11*` 0x80086020 |

So each mode has a small module of its own (HUD plus racing state), as the layout of GAME.BIN
shows: the modes' functions sit side by side. The HUD routines were not read (named from the
jump table only).

## 6. Open questions

1. `0x80093820`: the start boost runs only when +0x320 bit 31 is set, and the only writers of
   a bit 31 found (states 21-23) set +0x31C, not +0x320. Either a setter was missed or the
   boost never fires; check in game (a perfect start in state 6).
   **Answered (corrected: see racer-physics.md batch 63):** the setter is in EXE `RacerPlaceAtPoint`
   0x8002A2C8, disassembled again: 0x8002A408-0x8002A414 (`lw`, `lui v1,0x8000` at 0x8002A40C, `or`,
   `sw` to +0x320) for humans, 0x8002A3F0-0x8002A404 (table bit 0 << 31) for AI. The "bit 31 of +0x31C"
   writers of states 21-23 are a different word. Whether a perfect start boosts in game stays untested.
2. The words 0x0000000D (`BREAK`) at 0x800B0CE8, 0x800B1240 and 0x800A18E0 are executed when
   `0x800A2344` returns non-zero (match won) or for mode 4 in `0x800A1790`. What the BIOS
   does with them in this game is not known.
3. Meaning of the indices: state word +0xC bits 27-28 (bonus time limit row), +8 bits 25-29
   (points to win), +0xB bit 0 (playoff rule), +8 bit 21 (TT challenge: `TT CHALLENGE` text
   195 exists), +8 bit 19 (cleared by state 0's exit).
4. Which scripted camera cues are 0x03E80016, 0x03E80017, 0x03E8001A (fly-by start, stop,
   end-of-race loop (?)): `E_80025328` was not read.
5. The numerals drawn by states 4-6 and the GO / banner sprites are OSD sprite sheet
   offsets 2100, 2128, 2156, 5376, 5460, 5488; which picture each is was not checked.
6. Who reads the race-over flag 0x800BE429 and the codes 0x800BE42C / 0x800BE430 (the
   top-level state machine 0x80068A70 and `E_800478A4`).
7. Info byte bit 0x10 and the exact meaning of bit 0x01 (pause owner (?)).
8. States 12-15, 21-49 and 53-55 are not part of this batch (see `items-triggers.md`).
9. Animations 10, 18, 19, 21, 24, 25, 40, 71 have no names yet (`animation.md`).

## 7. Addendum (batches 38 and 43): links to the AI and the tournament

- The AI mode +0xF6 is cleared by `State20Enter` (0x800B082C) and `State22Exit` (0x800B2680), as well as by `AttackStart`: a respawn
  sends the AI back to the racing line (`ai.md` section 2).
- Event 43 / 44 only choose the banner (states 51 / 52). What is saved after a one-player race is decided separately by
  `PlayerFailedObjective` (CHALLENGE: first or second place passes, only first on circuits 28-31): `tournament.md` section 4.
- A race winner (rank byte 0) gets `+0x4D += 1` in RESULTS (0x800C45C0..0x800C45CC); a VS tournament ends when a player's wins reach
  state +4 bits 28-31 (`tournament.md` section 2). The "state +8 bit 21 (TT challenge)" question above: bit 21 only selects the
  target (0x800BF9B8) in `RacerFinish`; the time-trial target of `PlayerFailedObjective` is `state +0x20`, written by `GhostInit`.
- `RaceSetup` (EXE 0x8002F180) fixes the numbers of racers, AI and laps before each race (CHALLENGE one human: 5 racers, 4 AI, 3 laps;
  bonus round: one racer): `tournament.md` section 3.
