# Status (2026-11-30)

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
| 10 | Bigger circuit file: 20-box slalom (+16,960 bytes, +16 sectors) | `box-add --at 16700 19350 --size 220 220 150 --count 20 --step 260 900 --grow` (file moved to the end of the track, directory patched) |

## Decoded and checked on all 41 circuits (unit tests in tools/tests)

- MUNG containers: every file rebuilds byte-identical.
- Chunk 0: block chain, headers, frames, coarse grid (every polygon in exactly one cell).
- Floor grid: all byte meanings except bytes 5-6; lookup matches the racing line for 90%
  of the nodes.
- Collision volumes type 1/6/7 and both BSP trees (453,554 nodes valid).
- Camera zones (chunk 5), materials (14), direction/trigger/material patterns (4/20/21),
  racing line (9).
- Characters: models and animations of every .GC load.

## Probable (not proven in game)

- Chunk 6 pickups, 11 track markers, 19 intro camera path, .TT = two ghost laps.
- Material factors f1-f3 = grip / bounce / speed.
- BSP tree 1 = ground under the racer, tree 2 = walls and undersides.

## Open, by priority for "Reforged"

1. Room: disc room is solved (`--grow`, modding.md). The real limit is now RAM: about
   100 KB of heap stay free during a race (measured on the demo, 4 racers). Check the
   heap in other modes (Vs, 8 players) before bigger circuits; beyond it, data must be
   made smaller elsewhere or the heap layout changed (code). Bigger still (whole new
   circuits): a native psxrecomp plugin can append disc extents (`psx_mod_append_disc_extent`).
2. Collision for arbitrary geometry: build BSP trees for any convex/concave shape (only one
   convex region is generated today), and walls between floor heights.
3. New polygon counts for characters (model import from OBJ), then new characters (game
   tables in code).
4. Floor bytes 5 and 6, header 0xA0-0xAB, volume types 2/3/4/5, trigger codes (64-way switch
   in the racer update), chunks 10, 12 (moving props), 18, 22, 13, 15, 1.
5. .TT per-frame layout; DOB_BIN.MNG / SA_BIN.MNG layout; item codes of pickups.
6. Mobile port (iOS/Android): not started.

## Where the history is

`git log reforged-sandbox` (local) and `console/ROADMAP.md` (local, git-excluded).
