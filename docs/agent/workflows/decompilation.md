# Progressive decompilation (game functions rewritten in C)

Goal: replace recompiled MIPS functions, one by one, with readable C that the game runs
instead. Once a function is C, it can be changed freely (no PS1 limits). Same path as the
N64 decompilation projects that ended in native PC ports.

## How it is wired

| Piece | Where |
|---|---|
| Pure C (no engine dependency), one function per original | `mods/plugins/mmr_decomp_core.c` / `.h` |
| Plugin: registers C replacements at activation, counts calls | `mods/plugins/mmr_decomp.c` (plugin id `mmr.decomp.floor`) |
| Package that switches it on | `mods/preloaded/packages/mmr.decomp/1.0.0/manifest.toml` (feature `floor`, off by default) |
| Build | `CMakeLists.txt` `target_sources(psx-runtime ...)` |
| Hooks | `game.toml` `[recompiler] mod_function_entry_funcs = ["0x80029330", "0x800293AC"]` |
| Offline test | `tools/tests/test_decomp.py` (builds the core as a shared library; batch 2 compares every function with the original MIPS code, executed from the disc's EXE / GAME.BIN bytes by a small R3000 interpreter in the test, on v0 and all of memory) |

Runtime API (`psxrecomp/runtime/include/mod_plugins.h`, `docs/MOD_FUNCTION_REPLACEMENTS.md`):
`psx_mod_set_function_replacement(address, cb)` with
`int cb(struct CPUState* cpu, uint32_t address)`: arguments in `cpu->gpr[4..7]`, result in
`cpu->gpr[2]`; return 1 when done (the runtime returns to `$ra`), 0 to let the original run
(then change nothing). Guest memory: `psx_mod_read_word/half/byte`, `psx_mod_write_*`.
Max 64 replaced functions. No emulated cycles are charged.

## Steps for one more function

1. Read it: `python3 tools/re/mips.py dis <addr> 80`; note every edge case (masks, signed
   loads, out-of-range returns, `break`).
2. Write it in `mmr_decomp_core.c` behind a `MmrGuest` reader (no engine calls), comment the
   original address and instructions it mirrors.
3. Test it offline in `tools/tests/test_decomp.py` against the data formats (all circuits).
4. Add the address to `mod_function_entry_funcs`, register the replacement in
   `mmr_decomp.c`, regenerate and rebuild **the test copy** (below), enable `mmr.decomp`,
   run a race, read the counters: `{"cmd":"mod_cmd","name":"mmr_decomp_stats"}`.

```bash
cd <test-copy>
python3 psxrecomp/psxrecomp_cli.py generate --config game.toml --project-root . \
    --disc "<repo>/disc/Micro Maniacs (Europe) (En,Fr,De,Es,It).cue" --no-toolchain-download
python3 psxrecomp/psxrecomp_cli.py rebuild --config game.toml --project-root . \
    --build-dir build-release --no-pgo --no-toolchain-download
```

Regeneration changes the generated code signature: old save states become unusable.
Functions that use the GTE (matrix transforms) need exact GTE rounding in C; start with
memory-only functions.

## Done

| Address | Function | Status |
|---|---|---|
| 0x80029330 | trigger code of a floor sub-cell | C, offline test on all circuits; runs in game (160 calls in the first seconds of the demo race, race normal) |
| 0x800293AC | material of a floor sub-cell | C, offline test on all circuits; hooked, not reached in the first seconds of the demo (called only in some racer states) |
| 0x80019CDC | `FixDiv`: `a * (0x1000000 / b) >> 12` (20.12 divide); declines b = 0 (the original then runs) | C; `test_fix_div` (3000 random + edge inputs vs the original MIPS run in the interpreter) |
| 0x8001A60C | `VecScale`: `out[i] = in[i] * s >> 12`, returns s; reads the three components before writing (out may alias in) | C; `test_vec_scale` (aliasing and overlap, memory compared) |
| 0x8001A684 | `VecDiv`: `VecScale(out, in, 0x1000000 / d)`, returns the quotient; declines d = 0 | C; `test_vec_div` |
| 0x8001A6A0 | `VecDot`: fixed-point dot product, each term `>> 12`, sum wraps | C; `test_vec_dot` |
| 0x8001A520 | `VecCross`: fixed-point cross product into `out`, no return value | C; `test_vec_cross` (out aliasing a or b) |
| 0x8002FB10 | `FeatureOn`: bit n of `state+0x394 & state+0x398` (state 0x80065A0C); feature 5 has the extra mode / remap-table / jump-table rules; declines a jump-table target the original does not have | C; `test_feature_on` (6000 random states incl. random remap table, plus a declined case) |
| 0x8002E500 | `PadAction`: action byte of a player (signed 8 bit), with edge only when it changed since the previous frame | C; `test_pad_action` |
| 0x800294C4 | `NodeGet`: racing-line node pointer `base + 20 i`, 0 when unset or i >= count | C; `test_node_and_material_get` |
| 0x8002A678 | `MaterialGet`: chunk 14 record pointer `base + 16 i`, 0 when unset (no range check) | C; `test_node_and_material_get` |
| 0x80039204 | `RacerSetMoveMode`: racer +0x369 = old +0x368, +0x368 = mode, mode 1 sets +0x134 = 4096; v0 = 4096 | C; `test_racer_set_move_mode` (memory compared) |
| 0x80093DD0 (GAME.BIN) | `PolyTrigger`: polygon u16 +0x1E & 0x3F | C; `test_poly_trigger_and_material` (also over the real GAME.BIN bytes) |
| 0x80093DDC (GAME.BIN) | `PolyMaterial`: (polygon u16 +0x1E >> 6) & 0x3F | C; `test_poly_trigger_and_material` |
| 0x80039260 | `RacerPartNode`: node of the racer's model whose part byte (+6 of the 8-byte list entries) equals the id, 0 when none | C; `test_racer_part_node` (random part lists and node chains vs the original MIPS) |
| 0x80038EE0 | `RacerAtRank`: first racer (of the count in `0x80065A10` bits 9-12) whose +0x258 equals the rank, else racer 0 | C; `test_racer_at_rank` |
| 0x80039040 | `RacerRootMatrix`: `[[racer+0x2E4]+4] + 16` | C; `test_racer_root_matrix_and_heading` |
| 0x8003976C | `RacerHeadingToNode`: u16 `[[racer+0x30C]+0x58] = [racer+0x13E]`, returns it | C; `test_racer_root_matrix_and_heading` (memory compared, node aliasing the heading) |
| 0x8002E6A8 | `PadIsConnected`: bit (slot & 31) of `0x80076540` | C; `test_pad_and_port_tables` |
| 0x8002E720 | `PadPortType`: u16 at `0x800764E8 + 4 port + 2` | C; `test_pad_and_port_tables` |
| 0x8002E73C | `PlayerPort`: byte `0x80076488[(s16) player]` | C; `test_pad_and_port_tables` (sign extension of the low 16 bits) |
| 0x8002E8F4 | `PadConfig`: port record type of the player's port (no sign extension here) | C; `test_pad_and_port_tables` |
| 0x80053360 | `StateGet`: bits 7-13 of the slot's 12-byte entry | C; `test_state_functions` |
| 0x80053388 | `StatePending`: bits 14-20 of the entry when bits 21-23 are not 0, else 255 | C; `test_state_functions` |
| 0x800533C4 | `StateInfoFlags`: byte 3 of the 16-byte state record | C; `test_state_functions` |
| 0x800533DC | `StateFlagsOfSlot`: byte 3 of the record of the slot's current state | C; `test_state_functions` |
| 0x80053540 | `StateJustEntered`: bit 31 of the entry of the slot at `[ctx]` bits 12-23 | C; `test_state_functions` |
| 0x8001A960 | `MatrixIdentity`: 4096 on the diagonal (s16), translation words 0, returns m (+18 untouched) | C; `test_matrix_identity` (memory compared, unaligned m) |
| 0x80026840 | `InstanceSetPosition`: s16 x/y/z at +0x18..+0x1C, bit 0 of `[inst+4]+0x52` cleared (read after the stores), returns inst | C; `test_instance_set_position` (root flags overlapping the position) |
| 0x8003356C | `RacerAddExternalPush`: racer +0x3C8..+0x3D0 += vec, load/add/store in order, returns the last sum | C; `test_racer_add_external_push` (vec overlapping the sums) |

Batch 2 (12 functions above, counters in the same `mmr_decomp_stats` reply): the addresses are
to be added to `mod_function_entry_funcs` by the person who builds the test copy. `FixDiv` and `VecDiv`
decline a zero divisor (hardware `div` by zero leaves lo = -1,
not reproduced); `FeatureOn` declines a jump-table target other than `0x8002FB68` / `0x8002FC18`.
The two `Poly*` functions live in GAME.BIN; the other overlays have no function at those
addresses (checked), so keying the replacement on the address is safe.

## Other replacements

`mods/plugins/mmr_unlocks.c` (package `mmr.unlocks`, off by default) replaces the lock tests `CharacterOpen` 0x80042D5C, `PlayerCharacterOpen` 0x80042C24 and `CircuitOpen` 0x800430E0 with C that returns 1; the three entries are in `mod_function_entry_funcs`. Tested in game on 2026-12-03 (`decomp/reforged-hooks.md`, "Verified in game so far"). TCP: `{"cmd":"mod_cmd","name":"mmr_unlocks_stats"}`.

`mods/plugins/mmr_tuning.c` (package `mmr.tuning`, feature `gravity`, option `percent`, default 50) replaces `FixMul` 0x80019CC0 and rescales only the gravity calls (first argument 6021); every other call runs the original. TCP: `{"cmd":"mod_cmd","name":"mmr_tuning_stats"}`.

`mods/plugins/mmr_race.c` (package `mmr.race`, feature `tuning`) rescales the race settings record and the computer player factors from a VBlank plugin, and replaces `RacerApplyTuning` 0x80038F3C only to change its factor argument when the caller is the catch-up step (it returns 0, so the original runs with the new argument). TCP: `{"cmd":"mod_cmd","name":"mmr_race_stats"}`.

Batch 3 (16 functions, all in the EXE below 0x80084B40, so no overlay can share the address): racer helpers, pad / player port
tables, the engine state-machine tables and three small writers. None declines: every path of the original is
reproduced. The addresses are to be added to `mod_function_entry_funcs` by the person who builds the test copy;
counters are appended to the `mmr_decomp_stats` reply (`racer_part_node=`, `racer_at_rank=`, ... `racer_add_external_push=`).
The test class `DecompBatch3` runs the original instructions from the disc's EXE and compares v0 and all of RAM.
