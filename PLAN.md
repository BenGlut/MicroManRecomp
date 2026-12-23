# Project: [Micro Maniacs] (PS1, [SSLES-01921]) with PSXRecomp

## Game
Micro Maniacs (PS1, Codemasters 2000), my disc: [SLES-01921]
Goal: a native version with online multiplayer for friends.
Enable netplay in the setup script (-DPSX_NETPLAY=ON), keep the lobby
default.

## Goal
A playable native build of Micro Maniacs (PS1, Codemasters 2000) for
Linux (Nobara/Fedora), later Windows too, based on the framework
PSXRecomp (https://github.com/RetroPortingToolKit/psxrecomp) – with
online multiplayer for friends and sensible graphics improvements.
Disc image (my own copy): [~/dumps/Micro Maniacs(Europe)(En,Fr,De,Es,It)/Micro Maniacs (Europe) (En,Fr,De,Es,It).cue]
Project folder: [~/Projects/MicroManRecomp/]

## Preparation – read first, change nothing
In the psxrecomp repo read: CLAUDE.md, AGENTS.md, CONTRIBUTING.md,
docs/GETTING_STARTED.md, docs/GAME_PROJECT_SETUP.md,
docs/EXECUTION_MODEL.md, docs/AOT_SHARDING.md and docs/BUILDING.md.
Summarise briefly the rules that apply to a new game project and
follow them strictly. Also check whether a community project for this
game already exists (README, games table).


## Way of working
- Work in phases. After every phase a short status report, then wait for my
  OK before the next one starts.
- This file (PLAN.md) is the plan. Progress, findings, open questions and
  uncertain assumptions go into NOTES.md. Tick off finished phases
  there.
- At the start of every session: read PLAN.md and NOTES.md and continue
  with the current phase.
- No guessing: document uncertain assumptions instead of making them silently.

## Rules
- NEVER edit generated code by hand – fix the cause in the recompiler or in
  game.toml/seeds and generate again.
- Game-specific things belong in the game repo, not in the framework. Changes
  to the framework only generic and after asking me.
- The CLAUDE.md in the psxrecomp folder belongs to the framework – do not
  overwrite it, but follow it.
- No game data, BIOS dumps or overlay_captures.json in the git repo
  (check .gitignore). License of PSXRecomp: PolyForm Noncommercial.
- Check errors against the reference emulator (Beetle oracle according to
  CONTRIBUTING.md), do not guess.
  
---
 
## Phase 0 – Preparation (read only, change nothing)
- In the psxrecomp repo read: CLAUDE.md, AGENTS.md, CONTRIBUTING.md,
  docs/GETTING_STARTED.md, docs/GAME_PROJECT_SETUP.md,
  docs/EXECUTION_MODEL.md, docs/AOT_SHARDING.md, docs/BUILDING.md,
  docs/NETPLAY.md, docs/WIDESCREEN.md, docs/ENHANCEMENTS.md
- Summarise briefly the rules for a new game project
- Check whether a project for Micro Maniacs already exists (README,
  games table)
- Result: summary + confirmation of this plan or
  proposed changes
  
## Phase 1 – Build the framework
- Find the dependencies for Fedora/Nobara with dnf (the README names only apt),
  or use the toolchain package that comes with it (tools/fetch_toolchain.sh)
- Build the recompiler, generate the OpenBIOS backend with tools/regen_bios.sh,
  build the runtime – exactly in the order of the README
- Result: the framework builds without errors

## Phase 2 – Create the game project
- Run tools/new_project_layout/setup_project.sh with my .cue,
  confirm Generate, OpenBIOS (no retail BIOS)
- Enable netplay in the setup (-DPSX_NETPLAY=ON), keep the lobby default
- Build with build.sh
- Result: the game boots to the title screen

## Phase 3 – Running properly
- Test menus, single-player races and Vs mode locally
- Capture overlays, set up AOT sharding for known overlays
  according to docs/AOT_SHARDING.md
- Check saving/loading (memory card)
- Result: the game is stable and playable locally

## Phase 4 – Netplay with 2 players
- Summarise docs/NETPLAY.md: rollback, disc gates, what every
  player needs (their own identical disc image?)
- Test Vs mode with 2 players locally, then online
- Document desyncs and look for the cause instead of building workarounds
- Result: a stable 2-player online race

## Phase 5 – More than 2 players (multitap)
- Micro Maniacs supports up to 8 players with a multitap
- Clear up first: does the runtime (SIO0) already support a multitap?
  If not: propose a concept for adding a multitap to the framework in a
  generic way (not game-specific!), and wait for my OK
- Then extend netplay to 3–4, later up to 8 players
- Result: multiplayer online with more than 2 players

## Phase 6 – Graphics improvements
- Separate strictly: purely visual (each player may choose freely) vs.
  relevant to the logic (force the same for all in netplay)
- Visual: test supersampling, geometry_correction, perspective_texturing in
  game.toml and set sensible defaults
- Check whether dithering can be turned off (24-bit output), otherwise add it
  to the renderer in a generic way
- Optional: texture filters and CRT shaders as post-processing options
- FSR 1 only as an optional upscaler for weak hardware; no FSR 2+
  (no motion vectors/depth on the PS1)
- Widescreen: find the cull sites; check whether a wider picture in Vs mode
  changes the gameplay (elimination at the screen edge) – then make it possible
  to turn it off in Vs mode and synchronise it in netplay
- Result: graphics options in the launcher, netplay still in sync

## Phase 7 – Later / optional
- 60 FPS: only by interpolating in-between frames, never change the logic timing
- Windows build
- Installer package: setup program (without game code) + psxrecomp tools +
  configuration; asks for the player's own disc on first start, generates the
  game code locally, fetches the toolchain if needed (cmake-clang-v1) and builds
  the game. The player needs only Python 3. For Linux and Windows together.
- Push overlay coverage towards 100 % native
