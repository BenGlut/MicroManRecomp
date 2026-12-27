# Status (2026-12-01)

## Proven in game (headless demo race, test copy; images in console/screenshots/reforged/)

| # | Result | How |
|---|---|---|
| 1-2 | Menu textures changed | `make_mod --file /MANIACS/DATA/FE.MNG --edit vram-swap-rb` |
| 3-4 | Runner recolour and 3D model edit | `RUN.GC` `clut-swap-rb` (palette copies in the data block patched too), `model-scale` |
| 5 | Circuit recolour | `TRACK/GREENHOU.GT` `clut-swap-rb` |
| 6 | Object moved (planter to the start line, racers climb on it) | `block-move --block 15 --dx 6940 --dy 4947 --dz 41` |
| 7 | Race camera pulled back | `camera-zones --factor 1.8` |
| 8 | New object added (box built from scratch) | `box-add --at 16400 19300` |
| 9 | Collision of an added object: racers blocked, top drivable | `box-add --at 16900 19650 --size 500 600 200` (vs `--no-collision`: they drive through) |
| 11 | 8 MB RAM: 160 boxes (+135,680 bytes) race fine, circuit data at 0x80296B4C | `box-add --scatter 160 --size 160 160 120 --grow --big-heap` (without `--big-heap` the game crashes: out of heap) |
| 12 | First decompiled game function running in game (C instead of MIPS) | package `mmr.decomp` (test copy regenerated with `mod_function_entry_funcs`), counters via `mod_cmd mmr_decomp_stats` |
| 13 | Handling changed: base top speed and acceleration/turn rate x1.5 on GREENHOU: racer stats 1701/69 -> 2552/104 as computed, mean speed +23%, track distance +17% in the first 15 s of racing | `race-tuning --set speed=3360 --set accel=137` |
| 10 | Bigger circuit file: 20-box slalom (+16,960 bytes, +16 sectors) | `box-add --at 16700 19350 --size 220 220 150 --count 20 --step 260 900 --grow` (file moved to the end of the track, directory patched) |

## Decoded and checked on all 41 circuits (unit tests in tools/tests)

- Chunk 18 = race settings (44 values, converted at load): base top speed 1920-3840, acceleration/turn 91, AI speed factor 3112-4505.

- MUNG containers: every file rebuilds byte-identical.
- Chunk 0: block chain, headers, frames, coarse grid (every polygon in exactly one cell).
- Floor grid: all byte meanings except bytes 5-6; lookup matches the racing line for 90%
  of the nodes.
- Collision volumes type 1/6/7 and both BSP trees (453,554 nodes valid).
- Camera zones (chunk 5), materials (14), direction/trigger/material patterns (4/20/21),
  racing line (9).
- Characters: models and animations of every .GC load.

## Probable (not proven in game)

- Chunk 19 intro camera path. (Chunk 6 pickups, chunk 11 track markers and the .TT ghost files were listed here as probable; corrected: chunk 6 is documented in full from the code in `decomp/items-triggers.md` and marked (C) in `formats/tables.md`, chunk 11 is (C partly) in `formats/tables.md`, and the .TT files are decoded fully in `formats/ghost.md` (two ghost laps, 80-bit samples, `test_ghost_files`). Not proven in game, as for most of the code readings.)
- Material factors f1-f3 = grip / bounce / speed.
- BSP tree 1 = ground under the racer, tree 2 = walls and undersides.

## Decompilation progress

`python3 tools/re/funcs.py status`: 1871 game functions (Sony SDK set aside), 1337 named,
1686 real functions (1871 starts minus 185 non-functions listed in `tools/re/nonfunc.toml`): 1686 described (100%), 1686 understood or better (100%, `tools/re/funcs.py status`; where a part of a role is a guess, its note says so), 1584 in C, 1381 live, plus 76 in C and 74 live in the library part that this count leaves out (1660 rows in all; 2026-12-27; the five State* queries of 0x80053360-0x80053540 sit in the range funcs.py counts as SDK; two counters: `decomp/described/README.md`). Plan: `decomp/README.md`; game
structure (main loop, states, overlays, race tree): `decomp/game-structure.md`; driving
model (steering, grip, skid, bumps) and where to change the handling: `decomp/racer-physics.md`.

## Open, by priority for "Reforged"

1. Room: solved for disc (`--grow`, about 300 KB more per file) and RAM (`--big-heap`:
   the runtime's 8 MB RAM, heap moved to 0x80200000-0x807FFF00 = 6 MB). Next limits: disc
   room for files larger than +300 KB (native plugin `psx_mod_append_disc_extent`), VRAM
   (1 MB, textures) and the SPU (512 KB, sounds), both untouched so far.
2. Collision for arbitrary geometry: build BSP trees for any convex/concave shape (only one
   convex region is generated today), and walls between floor heights.
3. Engine-side detailed models: plan in `plans/model-replacement.md`. Decompilation: grow
   `mmr_decomp_core.c` function by function (`workflows/decompilation.md`).
4. New polygon counts for characters (model import from OBJ), then new characters (game
   tables in code).
5. Floor bytes 5 and 6, header 0xA0-0xAB, volume types 2/3/4/5, trigger codes (64-way switch
   in the racer update), chunks 10, 12 (moving props), 18, 22, 13, 15, 1.
6. (.TT per-frame layout: done, 80-bit sample in `formats/ghost.md`; open: what the unknown sample fields mean.) What each circuit object type is in game (chunk 1 and its DOB_BIN modules mapped, batch 32); item codes of pickups.
7. Mobile port (iOS/Android): not started.

## Where the history is

`git log -- docs/agent tools symbols.toml`; each decompilation batch is listed in `decomp/README.md`.
