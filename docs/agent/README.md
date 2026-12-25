# Micro Maniacs reverse-engineering notes

Notes on how Micro Maniacs (PAL, SLES-01921) works, written while reading its code and
data, plus the tools used to read them. Every file is short and covers one topic; read only
what the task needs. Nothing here changes the game build: the names in `symbols.toml` are
catalogue entries (`emit = false`).

## Rules

1. Never commit or publish anything derived from the disc (files, textures, models, RAM
   dumps, screenshots). Only code and notes go into git; every tool reads your own disc in
   `disc/`.
2. Test edited game files and mods on a copy of the project, never on the build you play
   (`tools/re/testgame.py copy`, see `workflows/testing.md`).
3. Facts carry their evidence: "proven in game", "checked on all 41 circuits",
   "probable", "(?)". Never upgrade "probable" without a test.

## Reading order

| Need | File |
|---|---|
| Where is what (repository and game code addresses) | `CODEMAP.md` |
| What is done, proven, open | `STATUS.md` |
| **Decompilation: scale, levels, order, progress, every batch** | `decomp/README.md` |
| **What to change for a mod, and where** | `decomp/reforged-hooks.md` |
| Container files (.MNG .GC .GT .TT) | `formats/mung.md` |
| Circuit geometry: blocks, grid, polygons | `formats/circuit.md` |
| Floor grid: direction, progress, triggers, camera, materials | `formats/floor-grid.md` |
| Collision volumes and BSP trees | `formats/collision.md` |
| Other circuit tables (camera, pickups, racing line, race settings) | `formats/tables.md` |
| Characters: models and animations | `formats/characters.md` |
| HD textures made from the disc: tool, plugins, rules | `workflows/hd-textures.md` |
| Time-trial ghost files (.TT) | `formats/ghost.md` |
| Main loop, states, overlays, race objects | `decomp/game-structure.md` |
| Race states (countdown, racing, reactions, end) | `decomp/race-states.md` |
| Racer structure (fields known so far) | `decomp/racer-struct.md` |
| How a racer drives: input, steering, speed, grip, skid, bumps | `decomp/racer-physics.md`, `decomp/locomotion.md` |
| Computer racers | `decomp/ai.md` |
| Collisions between racers and with the world | `decomp/collisions.md` |
| Race camera presets and state, joint rotation order | `decomp/camera.md` |
| Race HUD | `decomp/hud.md` |
| Power-ups, charge attacks, pickups, floor triggers | `decomp/power-ups.md`, `decomp/items-triggers.md` |
| Circuit objects and their code modules | `decomp/circuit-objects.md` |
| How a race frame is drawn (world passes, circuit, models, hook points) | `decomp/drawing.md` |
| Models, animation, particles | `decomp/models.md`, `decomp/animation.md`, `decomp/particles.md` |
| Sound effects and music | `decomp/sound.md` |
| Menus: front end, character and circuit selection, tournament, intro, results | `decomp/frontend.md`, `decomp/charsel.md`, `decomp/tracksel.md`, `decomp/tournament.md`, `decomp/intro-script.md`, `decomp/results-prerace.md` |
| Memory card, save profile, unlock rules | `decomp/memcard.md`, `decomp/menus-save.md`, `decomp/save-data.md` |
| Game modes, bonus round, Challenge grid rules | `decomp/game-modes.md` |
| Circuit / character tables, game state word, how to add content | `decomp/content-tables.md` |
| Described functions (generated) and the two counters | `decomp/described/README.md` |
| How to find things in the game code | `workflows/reverse-engineering.md` |
| Unit tests and in-game tests | `workflows/testing.md` |
| Building mods from edited game files | `workflows/modding.md` |
| Rewriting game functions in C | `workflows/decompilation.md` |
| Plan: detailed models drawn by the engine | `plans/model-replacement.md` |

## Tools

```bash
python3 tools/re/funcs.py status                         # functions per segment: described, understood
python3 tools/re/mips.py dis 0x800278AC 40               # read game code (GAME.BIN mapped by default)
python3 tools/re/describe.py one EXE 0x8002A5A8          # what a function touches
python3 tools/mm_model.py track <unpacked>/00_data.bin --out out/   # circuit export
python3 tools/reforged/make_mod.py --help                # edit a game file into a mod
python3 tools/re/testgame.py --help                      # run it in the game, headless
python3 -m unittest discover -s tools/tests -p 'test_*.py'          # needs the disc in disc/
```

All tools use the Python standard library only.
