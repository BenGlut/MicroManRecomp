# Agent guide — Micro Maniacs reverse engineering and "Reforged" sandbox

Start here. This folder lets an AI agent (or a person) resume the work without redoing it.
Every file is short and covers one topic; read only what the task needs.

## What this is

- The repository is a fork of Taktloss/MicroManRecomp: a native PC/Mac port of the PS1 game
  Micro Maniacs (PAL, SLES-01921) made with psxrecomp (static recompilation).
- Branch `reforged-sandbox` (local, not pushed) adds: data-format decoding (`tools/`),
  a mod builder for edited game files (`tools/reforged/`), reverse-engineering helpers
  (`tools/re/`), unit tests (`tools/tests/`) and these docs.
- Goal of the owner: reverse-engineer as much as possible, build a "Reforged" version
  (better models, textures, circuits, new content), later a mobile port. All of it is
  still a sandbox.

## Rules (do not break)

1. Never commit or publish anything derived from the disc (files, textures, models, RAM
   dumps, screenshots). Only code and notes go into git. `console/` is git-excluded and
   is where local images and notes live.
2. Never test mods on the player's own build (`build-release/mods/state.toml`). Use a
   test copy (`tools/re/testgame.py copy`), see `workflows/testing.md`.
3. Commits: author `BenGlut <53098087+BenGlut@users.noreply.github.com>`, English
   messages, no AI attribution of any kind (no Co-Authored-By, no "generated with").
   Nothing is pushed or sent upstream without the owner's go-ahead.
4. Facts carry their evidence: "proven in game", "checked on all 41 circuits",
   "probable". Never upgrade "probable" without a test.
5. The owner reads French; code, comments, docs and commits are in English.

## Reading order

| Need | File |
|---|---|
| Where is what (repo + game code addresses) | `CODEMAP.md` |
| What is done, proven, open; next steps | `STATUS.md` |
| Container files (.MNG .GC .GT .TT) | `formats/mung.md` |
| Circuit geometry: blocks, grid, polygons | `formats/circuit.md` |
| Floor grid: direction, progress, triggers, camera, materials | `formats/floor-grid.md` |
| Collision volumes and BSP trees | `formats/collision.md` |
| Other circuit tables (camera, pickups, racing line...) | `formats/tables.md` |
| Characters: models and animations | `formats/characters.md` |
| How to find things in the game code | `workflows/reverse-engineering.md` |
| Unit tests and in-game tests | `workflows/testing.md` |
| Building mods from edited files | `workflows/modding.md` |
| Rewriting game functions in C (decompilation) | `workflows/decompilation.md` |
| **Decompilation campaign: scale, levels, order, progress** | `decomp/README.md` |
| Racer structure (fields known so far) | `decomp/racer-struct.md` |
| Menus, memory card file and save slots | `decomp/menus-save.md` |
| Save profile layout, unlock rules, save editor (`tools/re/save.py`) | `decomp/save-data.md` |
| Game modes, bonus round, Challenge grid rules | `decomp/game-modes.md` |
| Model nodes, skeleton and light passes, polygon kinds | `decomp/models.md` |
| Character animation player, key layout, racer animation numbers | `decomp/animation.md` |
| Race camera presets and state, joint rotation order | `decomp/camera.md` |
| Sound effects and music: banks, play functions, voices, XA music per circuit | `decomp/sound.md` |
| Power-ups and charge attacks | `decomp/items-triggers.md` |
| Small helpers: table registration, GTE, instances, effect callbacks | `decomp/helpers.md` |
| Described functions (generated, what the code touches), the two counters | `decomp/described/README.md` |
| How a race frame is drawn (world passes, circuit, models, hook points) | `decomp/drawing.md` |
| Circuit / character tables, game state word, how to add content | `decomp/content-tables.md` |
| Pickups, item events, rumble lines (were "voice lines"), the 64 floor trigger codes | `decomp/items-triggers.md` |
| How a racer drives: input, steering, speed, grip, skid, bumps; what to patch for handling | `decomp/racer-physics.md` |
| Plan: detailed models drawn by the engine | `plans/model-replacement.md` |
| Git, branches, upstream, machines | `workflows/project.md` |

## Quick commands

```bash
python3 -m unittest discover -s tools/tests -v          # 31 tests, ~15 s (needs disc/ and a C compiler for some)
python3 tools/mm_model.py track <unpacked>/00_data.bin --out out/   # circuit export
python3 tools/re/mips.py dis 0x800278AC 40               # read game code
python3 tools/reforged/make_mod.py --help                # build a test mod
python3 tools/re/testgame.py --help                      # run it in the game, headless
```
