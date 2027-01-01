# Code map

## Repository (what to open for what)

| Path | Role |
|---|---|
| `docs/validation/2027-01-02-linux-start.md` | Exact public Linux kit identity, startup evidence and limits |
| `tools/mung.py` | MUNG container: parse/build (byte-identical), unpack/repack, VRAM preview, sounds |
| `tools/mm_model.py` | Characters (chunk 2) and circuits (chunk 0 and tables): readers, OBJ/PNG export, `track_problems` checker. Module docstring = format reference |
| `tools/reforged/make_mod.py` | Edits a disc file and writes a disc-overlay mod package. Edits: `vram-swap-rb`, `clut-swap-rb`, `model-scale`, `block-move`, `camera-zones`, `box-add`, `mung-identity` |
| `tools/reforged/README.md` | Sandbox results table (what was proven in game) and limits |
| `tools/re/mips.py` | R3000 disassembler and xrefs over the EXE and GAME.BIN, read from the disc |
| `tools/re/funcs.py` | Function inventory of every segment + progress from `symbols.toml` (status, list, callers, callees) |
| `symbols.toml` → `psx_symbols.h` | Names, segment, subsystem and level of every identified function (`tools/sync_symbols.py`) |
| `tools/re/callgraph.py` | Static call graph EXE + one overlay: `path A B`, `tree A`, `reach A --refs GLOBAL` |
| `tools/re/trace.py` | In-game function trace (debug-tools build): which functions run, callers, racer arguments |
| `tools/re/content.py` | Content tables from the EXE: circuits (name, file, character set), character sets, characters |
| `tools/re/fields.py` | In-game write trace of one racer: which function writes each field, value ranges (debug-tools build) |
| `tools/re/testgame.py` | Test copy, enable mods, headless demo race with screenshots / RAM dump, PNG tiling |
| `tools/tests/test_synthetic.py` | Tests on a circuit built in memory (no game data) |
| `tools/tests/test_disc.py` | Tests on the player's disc: all files, all circuits, every edit |
| `mods/plugins/mmr_decomp_core.c` + `mmr_decomp.c` | Hand-decompiled game functions (pure C core + plugin that installs them); package `mods/preloaded/packages/mmr.decomp` |
| `mods/plugins/mmr_cheats.c`, `mmr_widescreen.c` | Upstream title plugins (examples of the plugin API) |
| `tools/tests/test_decomp.py` | Builds the C core and checks it against every circuit |
| `aot/overlays.json` | Upstream: overlay slots (GAME.BIN at 0x80084B40, slot 1 at 0x800C1B60) |
| `generated/*.c` | Recompiled code (do not edit). Loads/stores are annotated with the MIPS word |
| `psxrecomp/` | Framework submodule; debug server in `runtime/src/debug_server.c` |
| `console/` (local only) | ROADMAP.md, screenshots (`console/screenshots/reforged/1-9`), launch scripts |

## Game code (addresses; EXE = main executable, GAME = BIN/GAME.BIN race overlay)

| Address | Where | What |
|---|---|---|
| 0x8002740C | EXE | chunk 0 loader: offsets to pointers, empty grid cells to skip counts, volume trees |
| 0x800276AC | EXE | floor-grid cell + 8x8 sub-cell for a point in one block |
| 0x800278AC | EXE | highest floor block under a point (walks blocks with +0xC2 set) |
| 0x80029224 / 0x80029258 | EXE | register chunk 4 / direction of a cell (remap table 0x800652B8) |
| 0x80029300 / 0x80029330 | EXE | register chunk 20 / trigger code of a sub-cell |
| 0x8002937C / 0x800293AC | EXE | register chunk 21 / material of a sub-cell |
| 0x800293F8 / 0x80029428 | EXE | register chunk 5 / camera zone record |
| 0x80029474 / 0x80029504 | EXE | register chunk 9 / racing-line node of a point (cell byte 2) |
| 0x800296DC | EXE | cell byte 0 bits 0-1 -> 2 / 1 / 0 (race progress state) |
| 0x8002A474 / 0x8002A4B0 | EXE | register chunk 11 (track markers) / marker for a distance |
| 0x8002A678 | EXE | material record (chunk 14) by index |
| 0x80023668 | EXE | set current camera zone record (global 0x800700A8) |
| 0x8002255C, 0x800228F4 | EXE | camera preset from a zone; set preset target and blend (12 presets at 0x800700B0) |
| 0x80025B80 | EXE | character model loader (chunk 2 parts, typed volume records) |
| 0x8001ADE0 / 0x8001AE7C | EXE | BSP: edge of a node's polygon (table 0x8001ADA0) / segment-edge intersection |
| 0x80086990 | GAME | BSP walker (2D, seen from above): fills the hit list 0x800C0928 (56-byte hits) |
| 0x80087320 | GAME | normal of a polygon given its word offset (contact normal -> racer +124) |
| 0x80089100 | GAME | racer vs collision volumes of a block, switch on volume type |
| 0x80094010 | GAME | racer floor update: cell -> racer +0x2E0, sub-cell -> +0x36A, block -> +0x1F0 |
| 0x80050ED0 | EXE | startup (crt0): BIOS InitHeap (0x8005B128 = A(39h)) on 0x80084B44, SetMem(2) (0x8005B118 = A(9Fh)), stack to the scratchpad 0x1F800400, then main 0x800472DC |
| 0x8004AB74 | EXE | game malloc: first fit, blocks {u32 size, prev, next} + data; base 0x800C9878 (lui 0x800D / -26504 at 0x8004AB98, 0x8004ABB8), end = word 0x80050ECC |
| 0x8002B480 | EXE | heap pointer bounds check (base and end) |

## RAM globals (race running)

| Address | Content |
|---|---|
| 0x80065050 | first chunk 0 block (0 = no circuit loaded) |
| 0x800652B0/B4 | chunk 4 pointer / count |
| 0x80065338/3C, 0x80065340/44 | chunk 20, chunk 21 pointer / count |
| 0x80065348/4C, 0x80065350/54 | chunk 5, chunk 9 pointer / count |
| 0x80065570/74 | chunk 11 pointer / count |
| 0x800700A8 | current camera zone record |
| 0x800C10E0 / 0x800C10A8 | BSP walk: polygon list base / node base |
| racer +0x2E0, +0x36A, +0x374, +0x375 | floor cell, sub-cell, trigger code, material |
| heap | linked blocks {u32 size, u32 prev, u32 next, ...} from 0x800C9878 to the word at 0x80050ECC (0x801FFF00); the circuit data block comes early (about 0x8016084C), about 100 KB stay free in a race. With `--big-heap`: 0x80200000-0x807FFF00 |
| 0x80063324 | holds 0x800C9878 but belongs to the overlay slot table (0x8006331C): do not change (boot crashes) |
| sp in a race | scratchpad 0x1F8002xx; SYSTEM.CNF STACK=801FFFF0 only for startup |
