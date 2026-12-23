# TESTS.md – Test checklist Micro Maniacs Recomp

After every change that can affect behaviour or display, go through the
matching sections. Record the result briefly in NOTES.md
(session log). On deviations: compare with DuckStation
and use the screenshots from docs/reference/.

## A – Basics (always)
- [ ] The project builds without errors and without new warnings
- [ ] Generated code is reproducible unchanged (generating again gives
      no diff)
- [ ] The game boots to the title screen
- [ ] The main menu can be used (keyboard and gamepad)
- [ ] git status: no game data, disc images, BIOS or
      overlay_captures.json staged for the commit

## B – Game flow
- [ ] A single-player race starts, runs to the end, the result screen appears
- [ ] At least two different tracks tested
- [ ] Weapons/items work
- [ ] Music and sound effects play, no crackling
- [ ] Cutscenes/FMVs (if any) play
- [ ] Saving to and loading from the memory card works
- [ ] No crash and no hang after 15 minutes of play

## C – Local multiplayer
- [ ] Vs mode with 2 gamepads
- [ ] Vs Teams
- [ ] (from phase 5) Vs with 3–4 players through a multitap
      (2026-11-06 checked only through local netplay: 3, 4 and 5 players,
      further players press Start in the character selection)
- [ ] (from phase 5) Vs with up to 8 players
      (dropped: limited to 5 players, two multitaps make the intro
      hang – framework CD data path, see NOTES.md)

## D – Netplay (from phase 4)
- [ ] Creating and joining a lobby works
- [ ] A complete 2-player race online without a desync
      (2026-11-06 ok locally over 127.0.0.1: duel Mice N Easy to the
      winner picture/result, desync 0; real online still open)
- [ ] Several races in a row without a desync
      (2026-11-06 locally: 2 races one after the other, ~4 min, desync 0)
- [x] Clean behaviour when the connection drops (no crash)
      (2026-11-06: guest ended with kill -9, the host reports "The match ended:
      the other player left or stopped responding." and exits without a
      crash/core dump)
- [ ] Settings relevant to the logic are forced for all players
      (2026-11-06: mod plan and BIOS boot plan are compared, on a
      difference the session does not start (content_mismatch); taking over the
      host's values through the lobby still to be checked by hand)
- [ ] Different visual settings of the players cause
      no desync
      (2026-11-06 partly: host OpenGL, guest software renderer, whole
      race desync 0; Vulkan falls back to software in netplay)

- [ ] (from phase 5) Netplay with 3–5 players without a desync
      (2026-11-06 locally over 127.0.0.1, host as hub: 3 players race
      complete, 4 players race complete with result, 5 players ~5 min;
      each desync 0, core_mismatch 0; real online still open)
- [ ] Pad 1 on the multitap responds (multitap_analog = false; dead with true)

## G – Cheats (package mmr.cheats)
- [ ] Infinite Lives on: after a lost round the lives stay at the
      chosen value (option "Lives")
- [ ] Secret Options on: all 12 entries under Options > Secret Options
- [ ] Both off: the game behaves like the original (lives go down)
- [ ] (from phase 4) Netplay: the host's cheat selection applies to all, no desync
      (2026-11-06 direct connection ok: same plan → lives 5 and mask ffff
      on both peers, desync 0; host plan through the lobby not checked yet)

## E – Graphics (from phase 6)
- [ ] Supersampling 1x / 2x / 4x: correct display, no artefacts
- [ ] geometry_correction on/off: no more polygon wobble, nothing broken
- [ ] perspective_texturing on/off: floor textures no longer distorted
      (2026-11-06: slight effect on large floor areas, no artefacts)
- [ ] Dithering off (mod Image Filtering): dither pattern gone
      (2026-11-06: works, compared from a save state)
- [ ] 4:3 output with the improvements turned off identical to the original
- [ ] Widescreen: no missing objects at the screen edge (culling)
      (2026-11-06 mod mmr.widescreen: edge filled after the sxy_read_sites fix,
      A/B black share on the left 22.8 % → 2.2 %; only Mice N Easy checked)
- [ ] FSR 1 (Image Filtering → Upscaling): sharper at internal resolution
      1x/2x, no artefacts; inactive at 4x; dithering off recommended
      (2026-11-06: checked at 1x, can be switched live)
- [ ] Widescreen in Vs mode: behaves as decided in NOTES.md
      (2026-11-06: elimination at the 4:3 border as in the original; netplay:
      the host's choice applies to all, both 16:9 whole race desync 0,
      different choice → the session does not start; with the sxy_read_sites cull
      again ~4 min Vs desync 0)
- [ ] Options can be changed in the launcher and are saved

- [ ] Smooth motion (experimental, Render thread + Smooth motion in the
      launcher): in-between frames up to the display rate, game speed unchanged
      (race 25 flips/s), no breaker trips (`frame_gen` trips 0)
- [ ] Smooth motion + widescreen 16:9: no artefacts at the edge
- [ ] Netplay: only one player with Smooth motion → no desync

## F – Performance
- [ ] Full frame rate in the race (50 Hz PAL or 60 Hz NTSC)
- [ ] No stutter when new areas load (overlays)
- [ ] Share of interpreter vs. native noted (goal: interpreter as empty as possible)
