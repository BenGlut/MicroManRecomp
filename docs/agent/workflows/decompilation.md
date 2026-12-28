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
| Hooks | function overrides, registered in `mmr_decomp.c` (`k_overrides`): no `game.toml` entry, no regeneration |
| Offline test | `tools/tests/test_decomp.py` (builds the core as a shared library; batch 2 compares every function with the original MIPS code, executed from the disc's EXE / GAME.BIN bytes by a small R3000 interpreter in the test, on v0 and all of memory) |

Runtime API: function overrides (`psxrecomp/runtime/include/func_override.h`, package-gated
through `psx_mod_register_function_override` in `mod_plugins.h`), the framework's tier for
progressive decompilation. Registered from the plugin constructor under
`mmr.decomp.floor:<name>`, armed only while the package plan selects the plugin. The hook is
consulted by the dispatcher before every game backend, so it covers the EXE, overlays and the
interpreter; it is call-site keyed (a `j` / `jr` tail transfer into the address does not
reach it). `int fn(struct CPUState* cpu)`: arguments in `cpu->gpr[4..7]`, result in
`cpu->gpr[2]`; return 1 when done (the guest resumes at `$ra`), 0 to let the original run
(then change nothing). Guest memory: `psx_mod_read_word/half/byte`, `psx_mod_write_*`.
GAME.BIN overrides carry the first four words of the original as a residency guard. Each one
states a cycle `credit` (charged per handled call): today the original's straight-line length
up to its `jr ra`, a lower bound; hot functions should get a measured cost (sample the cycle
delta across the call with the override declined, LLE as the oracle, see `func_override.h`).
The framework's override table holds 4096 rows (`FO_MAX_OVERRIDES`); `mmr.decomp` registers 1757. Versions 0.2.0 to 0.4.0
were built on a framework with 128 rows, so they ran only the first 128 functions; the older batch notes below still
say so. The runtime arms a package's overrides all or nothing (one refused row stops the game at activation), so
`register_overrides` registers at most `FO_MAX_OVERRIDES` rows of the framework it is built against. Check what is armed: `{"cmd":"func_override"}` on the
debug server. Its `calls` count every dispatch, declined ones included; the plugin's own counters (`mmr_decomp_stats`) count only the calls the C handled, and they decide the `live` level. Until 2026-12-06 the C used `mod_function_entry_funcs` +
`psx_mod_set_function_replacement` (64 at most, a regeneration per function, no cycles).

## Steps for one more function

1. Read it: `python3 tools/re/mips.py dis <addr> 80`; note every edge case (masks, signed
   loads, out-of-range returns, `break`).
2. Write it in `mmr_decomp_core.c` behind a `MmrGuest` reader (no engine calls), comment the
   original address and instructions it mirrors.
3. Test it offline in `tools/tests/test_decomp.py` against the data formats (all circuits).
4. Add a callback and a `k_overrides` row (address, label, credit, guard for GAME.BIN) in
   `mmr_decomp.c`, rebuild **the test copy** (no regeneration needed), enable `mmr.decomp`,
   run a race, read the counters: `{"cmd":"mod_cmd","name":"mmr_decomp_stats"}` and
   `{"cmd":"func_override"}`.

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

### Race test before a function counts as finished (since 2026-12-26)
A function that passes its offline test can still change the race: it can make the game miss timer interrupts. From one saved
race, with the C functions on and off, compare two things: the millisecond counter 0x80069584 against the game's own vertical
blanks (20 for each blank; the original gives 986 to 990 of 1000), and that the game still answers after 1,000 frames. A function
that loops for more than a millisecond loses ticks: leave it out or let it stop at the original's block edges. See `NOTES.md`, Traps.

### A callee with no C version (since batch 39)

The C can run the original callee: `MmrCalls.call(target, site_ra, sp, a0, a1, a2, a3)` in `mmr_decomp_core.h`, in the game
`func_override_guest_call` of the framework. Rules:

1. **Every check that can decline comes before the first call.** A call cannot be undone; after it the function has to finish.
2. `sp` is the original's own frame at the call, `site_ra` the address after the delay slot of its `jal`. The C writes the stack
   arguments (`sp + 16` and up) itself. Register saves stay out, as everywhere.
3. Memory read before a call is read again after it wherever the original does: the callee may have changed it.
4. The credit counts the replaced instructions only; the callee charges its own cycles.
5. Not for a function that waits for a frame or holds a main loop. Savestates, rewind and online snapshots all wait while an override
   is running (`psx_irq_resume_context_snapshot_safe_at`), so such a function would block them.
6. A callee that has a C version can be called either way before the first guest call; after it, only through `call`.

Tests: `CalleeScript` answers the callee for both sides (`run_mips(..., calls=script)` and `script.table(ram)`), logs each call and may
change memory. Compare the logs, v0 and memory. `DecompBatch39` is the example.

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
| 0x80093FD4 (GAME.BIN) | `RacerCellSpeedHint`: u16 racer+0x382 = byte 5 of the floor cell `[racer+0x2E0]` when `[racer+0x31C]` bit 3 and a cell exist, else 0; returns it | C; `test_racer_cell_speed_hint` |
| 0x8009449C (GAME.BIN) | `ObjectPositionGet`: out[0..2] = s16 +0x18..+0x1C of `[obj+0x24]` as words, instance pointer re-read before each load; returns the last | C; `test_object_position_get` (out overlapping the object) |
| 0x80094594 (GAME.BIN) | `TriggerFallReason`: trigger code to fall-out reason (51-52 -> 5, 53-54 -> 6, 11 / 63 -> 1, 15 -> 12, else 0) | C; `test_trigger_fall_reason` (0..299, edge and random 32-bit) |
| 0x800A2EE8 (GAME.BIN) | `BestLapCompare`: sort comparator, best lap (+0x240) of racer `table[*a]` minus that of `table[*b]` | C; `test_best_lap_compare` |
| 0x800AB85C (GAME.BIN) | `AngleMidpoint`: shortest-way mean of two 4096-per-turn angles; **declines** the inputs on which the original loops forever (a near 0x7FFF / 0x8000, a loop not ended after 16 steps) | C; `test_angle_midpoint` (decline checked both ways: the C declines exactly when the interpreter never returns) |
| 0x800ABD58 (GAME.BIN) | `RacerEffectUnlink`: racer+0x2AC = 0 when it holds the effect; returns the old value | C; `test_racer_effect_unlink_and_dust_update` |
| 0x800AD160 (GAME.BIN) | `DustEffectUpdate`: effect+4 = 0 when effect+0x60 is 0; returns effect+0x60 | C; `test_racer_effect_unlink_and_dust_update` |
| 0x800B7804 (GAME.BIN) | `GhostIsNewBest`: does the finished lap replace the ghost (time trial: best lap == last lap, and faster than the ghost when state+8 bit 21; other modes: strictly faster than the best lap of the first n racers) | C; `test_ghost_is_new_best` (all outcomes of both modes) |
| 0x800B7F6C (GAME.BIN) | `GhostDisarm`: clears bit 16 of the flag word (+4) of both ghost buffers (0x800BF9B4 then 0x800BF9B0); returns the last new flag word | C; `test_ghost_disarm` (both pointers equal, overlapping the globals) |
| 0x800B7210 (GAME.BIN) | `TargetMarksAge`: per racer, item word +0x2A0 bits 28-29 move to 30-31, then 28-29 cleared; returns 0 | C; `test_target_marks_age` (zero entries, the same racer twice, the racer count word inside the item word) |
| 0x800B3868 / 0x800B38E8 / 0x800B3968 / 0x800B39EC / 0x800B3A6C / 0x800B3AEC (GAME.BIN) | `EffectOldestFind` Roach1 / Waldo / Beatbox / Toxin / Roach2 / Vortex: effect-walker callbacks keeping the smallest age word in the record at 0x80076604 (id byte, signed tag byte; Beatbox accepts tag <= wanted, the others tag == wanted) | C (one routine, six entry points); `test_effect_oldest_find` (3000 random effects each) |
| 0x8009412C (GAME.BIN) | `RacerSetBraking`: `RacerSetMoveMode(racer, 2)`, v0 = 4096 | C; `test_racer_set_braking_and_vibration` (callee run from its original instructions) |
| 0x800449DC | `VibrationIsOn`: motor halfword of the port record `0x80078DE8 + 16 * PlayerPort((s16) player)` non-zero | C; same test |
| 0x800390B0 | `RacerPartPositionGet`: `RacerPartNode(racer, id)`; no node: 0, else out[0..2] = node +0x44/+0x48/+0x4C (load, store, in order; out may overlap the node), 1 | C; `test_racer_part_position_get` |
| 0x80039650 | `PadDigitalSteerGet`: 0 when player record word +0x3C is set, else `PadAction(p, 7, 0) \| PadAction(p, 8, 0)` (signed bytes) | C; `test_pad_digital_steer_get` |
| 0x800ACD10 (GAME.BIN) | `FallEffect14Update`: effect+4 = 0 unless `StateGet(0x800BE434, u16 racer+0x336)` is 17; returns the state | C; `test_fall_effect_and_state34_update` |
| 0x800ABA98 (GAME.BIN) | `State34FxUpdate`: effect+4 = 0 unless the current or the pending state is 34; v0 = last callee result | C; same test |
| 0x800B34C0 / 0x800B350C (GAME.BIN) | `State54Exit` / `State55Exit` (identical code): racer = table[idx]; `RacerSetMoveMode(racer, 1)` when racer+0x31C bit 0, else v0 = 0 | C; `test_state_exits_and_enter` (also with the racer record overlapping the table and its own flags) |
| 0x800B24C4 (GAME.BIN) | `State13_53Exit`: +0x31C loses bits 23, 24 (stored first), move mode restored when the old bit 0 | C; same test |
| 0x800B2B2C / 0x800B3320 / 0x800B32AC (GAME.BIN) | `State33Exit` / `State48Exit` / `State45Exit`: clear control-state flag bits of +0x31C (and one bit of +0x320 / +0x320 / +0x324), re-read +0x31C bit 0 to restore the move mode; v0 = 4096 or the new word | C; same test |
| 0x800B1D94 (GAME.BIN) | `State37Enter(ctx, idx)`: `StateJustEntered(ctx)` (a0 passed through): racer +0x31C \|= bits 19, 23, 24, v0 = new word | C; same test |
| 0x8009DDDC (GAME.BIN) | `RacerPauseOwnerClaim`: owner byte `0x800BDED4` != 255: 255; racer +0x31C bit 10: 1; else `StateFlagsOfSlot & 1`, and the slot becomes owner when 1 | C; `test_racer_pause_owner_claim` |
| 0x800A2F20 (GAME.BIN) | `RacerInAttackOrRespawnState`: current or pending state (slot re-read) is 12, 13, 22 or 55 | C; `test_racer_state_predicates` |
| 0x800A2D88 (GAME.BIN) | `RacerIsRacing`: state flags bit 2, then the mode-dependent test of `+0x31C` bit 6 / game mode word `0x80065A10` | C; same test |
| 0x800A2214 (GAME.BIN) | `RacersStillRacing(exclude)`: count of the other racers that pass the RacerIsRacing test (inline copy; racer count re-read every pass) | C; same test |
| 0x800B7100 (GAME.BIN) | `AttackButtonsRead(racer, a, b)`: zeroes both outputs, reads pad actions 14 / 15 (edge) when item bits 21-23 are 0 or +0x320 bit 11; v0 = last action or 0 | C; `test_attack_buttons_read` (outputs overlapping the racer record) |
| 0x80093DF0 (GAME.BIN) | `RacerMaterialUpdate`: bytes +0x375 / +0x376 from the contact polygon, floor polygon or floor cell (`PolyMaterial`, chunk 21 pattern); v0 = +0x375; **declines** when the pattern table is not registered | C; `test_racer_material_update` |
| 0x80093C88 (GAME.BIN) | `RacerTriggerCode`: byte +0x374 from contact polygon, floor polygon, volume byte +0x20D, floor cell (chunk 20 pattern); declines like the one above; the last stage reads `PolyTrigger([racer+0x1FC])` even for a null pointer (address 0x1E, as the original) | C; `test_racer_trigger_code` (all six outcomes) |
| 0x800334B8 | `RacerExternalPush`: racer +0x108 / +0x10C / +0x110 = (x / 32 towards zero + push +0x3C8 / +0x3CC / +0x3D0) * 32, reads before stores, v0 = last stored | C; `test_racer_external_push` (negative and extreme words) |
| 0x80038AD0 | `RacerStopMotion`: zeroes velocity, wanted velocity, +0x1A8..+0x1D0, +0x108..+0x110, +0x120, clears +0x31C bit 4 (read first); v0 = new +0x31C | C; `test_racer_stop_motion` |
| 0x8002963C | `CellRacingNode(cell, out)`: racing-line node `[0x80065350] + 20 * byte cell+2`, stored at out (before the flag byte is read), 0 for a null cell or flag bit 0 | C; `test_racing_line_cells` (out aliasing the cell) |
| 0x8002968C | `RacingNodeIndex`: (node - table) / 20 as the inverse multiply, -1 when the table or node is null | C; same test |
| 0x800296DC | `CellProgressState`: floor byte 0 bit 0 -> 2, bit 1 -> 1, else 0 | C; same test |
| 0x80031F64 | `ObjectExpire`: [object+4] = 0; never writes v0 (the override leaves it alone) | C; `test_object_expire_motion_clear_splash_release` |
| 0x80037680 | `ForkChoiceProbability(costA, costB)`: chance 4.12 to take branch A, FixMul inline, 2^x from the table `0x80063DB8`, FixDiv; **declines** when the FixMul argument is 6021 (gravity mod) or the divisor is 0 | C; `test_fork_choice_probability` (6000 pairs, decline checked both ways) |
| 0x800BBCAC (GAME.BIN) | `RacerMotionClear`: zeroes +0x1D4..+0x1DC and +0x1E0..+0x1E8; no register touched | C; same test as ObjectExpire |
| 0x80093C34 (GAME.BIN) | `RacerSplashRelease`: ends the emitter object +0x3A4 (`ObjectExpire`) and clears the pointer unless null or locomotion 4; v0 = 4 | C; same test |
| 0x80086274 (GAME.BIN) | `State11Exit`: +0x31C bits 17-22 and +0x320 bit 17 cleared, then u16 `[[[racer+0x2E4]+4]+0x50] &= ~2` (pointer chain read after the +0x320 store) | C; `test_state_exits` (model chain aliasing the flag words) |
| 0x800B264C / 0x800B2998 / 0x800B306C / 0x800B310C (GAME.BIN) | `State22Exit` / `State24Exit` / `State40Exit` / `State42Exit`: clear control-state flag bits of +0x31C / +0x320 / +0x324 (State22 also byte +0xF6 = 0 and +0x360 = +0x1A4 + 3072; State42 stores +0x324 then +0x31C); v0 = last stored word | C; same test (racer record overlapping the table) |
| 0x800AC810 (GAME.BIN) | `FallEffect8End`: part-1 node object half +0x50 &= ~2, +0x31C bit 23 cleared; **declines** a null racer (v0 undefined there) | C; `test_fall_effect8` |
| 0x800AC6FC (GAME.BIN) | `FallEffect8Update`: control state 17: phase +0x104 += 2 * ticks, `FixMul(sin[phase], 122)` added to the model node word +0x2C; other states: End body and [effect+0xC] = 0; ends the effect for a null racer with +0xDC = 0; v0 = [effect+0xDC]; **declines** (phase put back) on a sine value of 6021 | C; `test_fall_effect8` (all four paths, decline) |
| 0x80086828 (GAME.BIN) | `RacerShadowTintUpdate`: bytes +0x308..+0x30A eased (1/8 or 1/4 step) towards 0, 48, 96 - abs(+0x318 * 96 / 2048); v0 = 1 when the unclamped value was below 97 | C; `test_racer_shadow_tint_update` |
| 0x800A26CC (GAME.BIN) | `RaceAverageProgress`: mean of byte +0x25A * [0x80065358] + [+0x230] over the racers still racing into `0x80065D9C`; v0 = 0x80060000 | C; `test_race_average_progress` |
| 0x800A2850 / 0x800A2AD0 (GAME.BIN) | `RacerRankCompare` / `RacerRankCompareCircuit12`: race position sort comparators (stopped first, racing, lap line, laps left, +0x25B, [+0x262, +0x261 in the circuit 12 variant], progress +0x230); return -1 / 1 / differences | C; `test_rank_compare` (12000 random pairs, forced ties) |
| 0x8004A5A0 | `ClockNow(id)`: stopwatch 0-3: `base[id]`, plus `free - start[id]` while its bit of the run mask `0x80069574` is set; **declines** id >= 4 (the original hits a `break`) | C; `test_clock_now` (both modes, all four ids, declined ids checked against the original's `break`) |
| 0x8001A4AC | `VecScaleXY`: `out.xy = v.xy * s >> 12`, returns s; both inputs read before the first store | C; `test_small_helpers` (out aliasing v) |
| 0x8001A71C | `VecLengthSq`: sum of the three squares, each `>> 12`, wrapping sum | C; `test_small_helpers` |
| 0x80023384 | `CameraRelative`: `out = pos - camera position (0x800702D4..)`, load / load / store per component, returns the z difference | C; `test_small_helpers` (out overlapping pos and the camera record) |
| 0x8002CE0C | `PadStickDirections(pad, edge)`: stick bytes of `0x80076588` to d-pad bits (>= 93: 0x20 / 0x40, < -92: 0x80 / 0x10); pad 9 = OR of the 8 pads, edge removes the bits already decoded in `0x800765B8` (single pad: its own u16, index not cut to 16 bits) | C; `test_pad_words` (pads 0-10, 255, 0x1000x, all edge / stick values) |
| 0x8002CF94 | `PadButtonsGet(port, mask)`: held u16 `0x80076548` plus the stick bits for a port record of type 1; mask bits report only new presses (held now, clear in `0x80076568`); port 9 ORs the 8 ports | C; `test_pad_words` |
| 0x8002E568 | `PlayerButtonsGet(player, mask)`: `PadButtonsGet(byte 0x80076488[player], mask & 0xFFFF) & 0xFFFF` (no sign extension) | C; `test_pad_words` |
| 0x8002FCA0 | `CircuitCurrent`: circuit = state word +4 bits 0-5, clamped to 12 from 41, remap table `0x80067FB8` when state +0xC bit 1 is set and mode (bits 6-8) < 4 | C; `test_circuit_current` |
| 0x80053410 | `StateCount(ctx, state)`: slots whose state (entry bits 7-13) equals the argument | C; `test_state_queries` |
| 0x80053468 | `StateElapsed(ctx)`: `ClockNow(id = [ctx] bits 24-27) - [entry+4]` of the slot being run; **declines** a clock id of 4 or more | C; `test_state_queries` |
| 0x800534B8 | `StateTimeLeft(ctx)`: entry bit 30: 0x7FFFFFFF; queued priority not 0: 0; else `[entry+8] - ClockNow(id)`; declines a clock id of 4 or more on that last path only | C; `test_state_queries` |
| 0x80053570 | `StateFirstOfState(ctx)`: 1 when no lower slot is in the state of the slot being run | C; `test_state_queries` |
| 0x80053608 | `StateSlotsInSync(ctx)`: **0 when a slot above the one being run is in the same state, else 1** (the symbol note says the opposite) | C; `test_state_queries` |
| 0x80052B7C | `StateSlotEvent(ctx, slot, event, priority)`: refused (0) when `priority <= queued priority`; event 1 queues the previous state, 2 the current one, other events go through the rule list `[ctx+8]` (first rule whose event / state / group match, 255 = any) and queue its target; the entry is stored twice | C; `test_state_events` (all outcomes of the three event kinds) |
| 0x800532A0 | `StateMachineRequest(ctx, slot or -1, event, priority)`: one slot: `StateSlotEvent & 0xFF`; -1: every slot (count re-read each pass), 1 when all accepted | C; `test_state_events` |
| 0x8003419C | `TransitionActive`: byte `0x800681B4` not 0 | C; `test_small_helpers` |
| 0x80029D48 | `RacerPickupCheck(racer)`: first untaken pickup record of `[0x80065444]` within 163 of the racer in z (against `[+0x18C] / 32` or `[+0x1A4]`) and whose FixMul squared x / y distance is below `FixMul(163, 163)`: marks it taken, stamps +8 with `ClockNow(1)` (minus 1800 unless the racer item nibbles or the kind 12..21 allow it), returns its kind (0 for kinds 12..21 outside race modes 0 / 1); **declines** (nothing written) when a FixMul first argument is 6021 | C; `test_racer_pickup_check` (6000 worlds; the decline is compared with a copy of the original whose FixMul records a first argument of 6021, both ways) |
| 0x800A44E8 (GAME.BIN) | `RacerControlState(racer, event, priority)`: 0 unless `RacerIsRacing`, else `StateMachineRequest(0x800BE434, u16 [racer+0x336], event, priority) & 0xFF` | C; `test_racer_control_state` |
| 0x800A448C (GAME.BIN) | `RacerControlStateLow(racer, event)`: the same with priority 1 | C; same test |
| 0x8009DE60 (GAME.BIN) | `PauseFlagGet`: byte `0x800BDED6` | C; `test_small_helpers` |
| 0x800268A8 | `InstanceSetRotation(inst, a, b, c)`: s16 +0x10 / +0x12 / +0x14 = a / b / c, only +0x10 = c when u16 +0x38 bit 0 is set; then bit 0 of u16 `[[inst+4]+0x52]` cleared; returns inst | C; `test_instance_functions` |
| 0x800268F0 | `InstanceSetUpVector(inst, x, y, z)`: s16 +0x12..+0x16, u16 +0x38 \|= 1 (read before the stores); returns inst | C; same test |
| 0x80026984 / 0x800269A8 | `InstanceHide` / `InstanceShow`: u16 +0x38 bit 4 cleared / set, node half `[inst+4]+0x50` bit 1 set / cleared (node pointer read first); v0 = new node half | C; same test |
| 0x80026EB8 / 0x80026ED8 | `NodeHide` / `NodeShow`: node half +0x50 bit 1 set / cleared; a null node leaves v0 as the caller had it | C; `test_node_hide_show` |
| 0x80038830 | `RacerSetRotation(racer, rx, ry, yaw)`: `InstanceSetRotation(model +0x2E4, ...)` then u16 +0x13E = yaw; 0 when there is no model | C; `test_racer_set_rotation` |
| 0x80038DB4 / 0x80038E5C | `RacerShowAll` / `RacerHideAll`: +0x31C bit 5, model, shadow node and second instance shown / hidden, +0x324 bit 0; null racer leaves v0 alone | C; `test_racer_show_hide_all` |
| 0x8003A784 | `TweenSet16(tween, value)`: a 16-bit tween set to a fixed value (both ends, step 0) | C; `test_tweens` |
| 0x8003AA38 | `ColorTweenSet(tween, rgb)`: the three colour triplets set to rgb (re-read for each copy), step 0 | C; `test_tweens` (rgb overlapping the tween) |
| 0x800341AC | `TransitionResult`: word `0x800681B0` (the "else 2" path tests a link-time address and never runs) | C; `test_transition_result_and_point_in_triangle` |
| 0x80033C5C | `PointInTriangle2D(point, tri)`: three edge cross products, **strict** (a point on an edge returns 0) | C; same test (points exactly on edges) |
| 0x8002D0DC | `PadButtonsAllPorts(pad, edge)`: pad 9 ORs the 8 held words (edge: AND the OR of the new presses), other pads their own word | C; `test_pad_buttons_all_ports` |
| 0x8004667C | `SoundVoiceSetParam(owner, voice, value)`: u16 `0x80078EF8 + 28 voice` = value when the voice is valid, owned and active, else -1 | C; `test_sound_voice_set_param` |
| 0x80044840 | `VibrationSet(motors, port)`: port record `0x80078DE8 + 16 port` bytes +0 / +1 | C; `test_vibration_set_and_start` |
| 0x80044864 | `VibrationStart(motors, player, ms)`: starts a pulse when the motors are off; when they run, the original compares with the word at **address 8** (`lw 8(s1)`, s1 still 0: a game bug, reproduced); v0 = ms clock or 0 | C; same test |
| 0x8003917C | `RacerRumbleRaw(racer, motors, ms)`: busy / pad-lock / enable-bit gates, then `VibrationStart`; busy returns 0x80060000 (delay-slot `lui`) | C; `test_racer_rumble` |
| 0x800B3B70 (GAME.BIN) | `RacerRumble(racer, line)`: the same gates (enable bit from the player record byte +0x4A), motors and duration from the table `0x800BF050`; null racer leaves v0 alone | C; same test |
| 0x8009A9EC (GAME.BIN) | `MotionBlurSet(on)`: word `0x800BDD58` = 1 when it was 0, or 0; v0 = 1, or 0x800C0000 when clearing | C; `test_transition_result_and_point_in_triangle` |
| 0x80024B78 | `AnimPlay(anim, index, force, fps)`: same animation without force only sets the speed bits; otherwise restarts it (speed, flag 0x20, track and frame fields zeroed, start time = `ClockNow(1)`, previous index kept); v0 = 1 on a (re)start | C; `test_anim_play` |
| 0x8005313C | `StateMachineInit(ctx, slots, state, group)`: slot count, then every 12-byte entry set to `state` with `group`, start time and end time; **declines** a clock id >= 4 (the original hits a `break` in `ClockNow`) and entries overlapping byte ctx+3 | C; `test_state_machine_init` |
| 0x8002E0A4 | `PlayerButtonsMapped(slot, edge)`: the player's pad word through `PadButtonsAllPorts`, split-pad remapping and stick-to-d-pad bits | C; `test_player_buttons_mapped` |
| 0x80019E18 / 0x80019D94 / 0x80019D0C | `FixTan` (tail jump into `FixDiv`), `ArcSin` (table, clamped), `FixReciprocal` (0x01000000 / x); **decline** the inputs where the original overflows (`addi` / `sub` exception) or divides by zero | C; `test_fix_tan`, `test_arc_sin`, `test_fix_reciprocal` |
| 0x8002315C | `CameraPresetSetTargetPos(preset, blend, pos)`: per changed axis, slot duration then record word; z takes 300 ms for preset 6 when the mode is 2 or more and **blend is 0**; v0 = new z or 0x80070000 | C; `test_camera_presets` |
| 0x8002333C / 0x8002345C / 0x80023498 | `CameraPresetGet`, `CameraPresetTargetGet(out)`, `CameraPresetScreenOffsetGet(out)` (4 unaligned bytes copied, v0 = record address) | C; same test |
| 0x80043DCC | `VibrationPowerBudget(port)`: the shared motor budget (small motor 10, large 20 above strength 30); -1 when it does not fit | C; `test_vibration_power_budget` |
| 0x80052974 | `TextGet(id)`: text pointer of the current language, a fallback string when id >= count (signed) | C; `test_text_get` |
| 0x80062390 | `MenuItemSetup(screen, drawCb, confirmCb, id)`: last item's id and callbacks, then an empty spin loop (kept in the credit) | C; `test_menu_item_setup` |
| 0x80093C2C / 0x80093C80 (GAME.BIN) | `RacerEmptyHookA` / `B`: empty; v0 left as the caller had it | C; `test_racer_empty_hooks` |
| 0x80099614 (GAME.BIN) | `MotionBlurDraw`: state 1 links one 40-byte quad and moves to 2; state 2 emits the grid of 128 x 128 sprite packets; state 0 nothing | C; `test_motion_blur_draw` |
| 0x800B7660 (GAME.BIN) | `GhostArm(racer, ghost)`: arms the ghost buffers at a lap start; v0 untouched when both are 0 | C; `test_ghost_arm` |
| 0x80019D20 | `Sqrt(x)`: integer square root from the GTE leading-zero count and a table; the C also leaves LZCS / LZCR (GTE data 30 / 31) as `mtc2 a0,$30` does, through `MmrGuest.gte_set` | C; `test_sqrt`, `test_gte_lzcr_rule` |
| 0x8001A78C / 0x8001A44C | `VecLength(v)`, `VecLengthXY(v)`: `Sqrt` of the dot product; GTE registers as above | C; `test_vec_length_and_xy` |
| 0x80049EC8 | `Atan2(x, y)` (4096 per turn, table): **declines** a zero divisor (x = 0 and y = INT_MIN, or the reverse) | C; `test_atan2` |
| 0x8002958C | `NodeTrackDistance(node, pos)`: node distance minus the length to pos, wrapped to the lap length | C; `test_node_track_distance` |
| 0x80038B38 / 0x800363EC | `RacerDistancesUpdate(racer)`, `RacerDistancesAll()`: distance to every other racer at +0x338 + 4 j, **stored for every racer** (the store is in the delay slot of the compare); v0 = the smallest / 0 | C; `test_racer_distances` |
| 0x800233CC | `ModelCameraDistance(pos)`: length to the camera position 0x800702D4 (model LOD) | C; `test_model_camera_distance` |
| 0x80029258 | `FloorDirection(cell, sub, ...)`: direction angle of a cell; **declines** the `break` (byte + 1 >= 16 without a block list) | C; `test_floor_direction` |
| 0x80032A10 | `ShapePushOut(shape, pos, div, out)`: the 12 push shapes through the jump table read from 0x80063CAC at run time; **declines** FixMul 6021, divide by zero, kind >= 12, and an unknown table target; the `MatrixApply` (GTE) sub-path of kind 2 runs in C since batch 11 | C; `test_shape_push_out`, `test_shape_push_out_unknown_target`, `test_shape_push_out_matrix` |
| 0x800332AC / 0x80033390 | `ShapePushAdd(shape, pos, acc, radius)`, `ZonePushApply(zone, racer)`: same declines | C; `test_shape_push_add_and_zone` |
| 0x8008DEF0 (GAME.BIN) | `RacerHeadingVector(racer)`: wanted velocity = heading in the floor plane x speed; **declines** a zero cross product | C; `test_racer_heading_vector` |
| 0x800B89D0 (GAME.BIN) | `RacerObjectPushes(racer)`: moving objects of type 22 push the racer sphere; a later decline restores +0x108..+0x110 | C; `test_racer_object_pushes` |
| 0x800932D4 (GAME.BIN) | `RacerSurfaceGrip(racer)`: grip limit, grip and speed scale from the material record; **declines** a FixMul first argument of 6021 | C; `test_racer_surface_grip` |
| 0x8008E050 (GAME.BIN) | `AiSteerToTarget(racer)`: wanted heading and distance to the target, the confusion wobble (jump table 0x800851E8), the angle fold 0x80062CD0 in C | C; `test_ai_steer_to_target`, `test_ai_steer_unknown_wobble_target` |
| 0x8001A7C0 | `MatrixApply(out, v, m)`: out = M * v >> 12 on the GTE (high / low split of each s32, two MVMVA, no translation); the C issues the same `ctc2` / `mtc2` / `mfc2` / `cop2` through `MmrGuest.gte_*`, so every GTE word ends as the original leaves it; **declines** while the PGXP engine is on | C; `test_matrix_apply`, `test_matrix_apply_formula`, `test_gte_model_formula`, `test_gte_model_runtime`, `test_pgxp_on_declines_every_gte_path` |
| 0x8009234C (GAME.BIN) | `RacerSidePoints(racer)`: left / right points (-200 / +200, 0, 0) turned by the heading through `MatrixApply`, + position / 32 | C; `test_racer_side_points` |
| 0x800366BC | `RacerStickHeadingBuild(racer)`: stick (both axes negated) turned by the normalised camera rows, heading and clamped length; **declines** a zero `VecDiv` length (a centred stick), the `Atan2` break, PGXP on; restores the GTE words with `gte_mark` / `gte_undo` | C; `test_racer_stick_heading_build` |
| 0x800491B8 | `MatrixInverse(out, m)`: cofactors x `FixReciprocal(det)`, translation through `MatrixApply`; **declines** a FixMul first argument of 6021 (checked before any write) | C; `test_matrix_inverse` |
| 0x80048FAC / 0x80026D94 / 0x80026D24 | `RotMatrixYXZ(out, rx, ry, rz)`, `NodeSetPose(key, mat)`, `NodeSetPoseBytes(key, mat)`: rotation from the sine table 0x80017CC0 and the animation key translation | C; `test_rot_matrix_and_node_pose` |
| 0x8004521C | `SoundDistancePan(volume, vec, left, right)`: fall-off 2048-8192, mono or stereo gains; **declines** a vector component of 6021 and the `Atan2` break | C; `test_sound_distance_pan` |
| 0x80021C30 | `CameraBlendSlotStep(slot, now)`: accelerate / brake / snap of one blend slot; **declines** FixMul 6021 and a zero `FixDiv` divisor | C; `test_camera_blend_slot_step` |
| 0x800B4C54 / 0x800B4B1C (GAME.BIN) | `AttackAreaHasTargets(racer, radius, height, half angle; mode at sp+16)`, `AttackVariantHasTargets(racer, level, variant)`: is a targetable racer in the attack area; **declines** the `Atan2` break (bit 27 of +0x2A0 restored) | C; `test_attack_area_has_targets`, `test_attack_variant_has_targets` |
| 0x8003A7C0 / 0x8003AA98 | `TweenStart16`, `ColorTweenStart`: curve, a, b are the low bytes of the stack words sp+16 / +20 / +24 | C; `test_tween_start16`, `test_color_tween_start` |
| 0x80048D48 | `SpriteQuadBuild(desc, sub, points, colour; ot at sp+16)`: FT4 packet(s) into the ordering table (two when the colour mode byte is below 128); **declines** every add of the original that would overflow (a trap on hardware) | C; `test_sprite_quad_build` |
| 0x8001AA6C / 0x8001A9A0 | `MatrixMul(out, a, b)`, `MatrixScaleByVec(out, m, vec)`: product through the light matrix and the `MatrixApply` tail; return out + 20; **decline** while the PGXP engine is on | C; `test_matrix_mul`, `test_matrix_mul_formula`, `test_matrix_scale_by_vec` |
| 0x8001A8E0 / 0x8001AC00 | `GteSetMatrix(m)`, `GteSetProjection(x, y, h)`: GTE rotation / translation, H and screen offset (plus the two halves stored at 0x8001ABCC); leave v0; **decline** with PGXP on | C; `test_gte_set_matrix_and_projection`, `test_gte_set_projection_values`, `test_gte_functions_decline_under_pgxp` |
| 0x8003AB60 / 0x8003AB98 / 0x8003A92C | `Tween32Set`, `Tween32Start`, `Vec16TweenStart`: stack bytes sp+16 / +20 / +24 | C; `test_tween32_set`, `test_tween32_start`, `test_vec16_tween_start` |
| 0x80026910 / 0x80025288 / 0x800250EC / 0x80024D38 | `InstanceSetScale`, `AnimSetFps`, `AnimSetTrack`, `AnimTrackNext` | C; `test_instance_set_scale`, `test_anim_set_fps`, `test_anim_set_track`, `test_anim_track_next` |
| 0x800230F4 | `CameraPresetSetScreenOffset(preset, ms, xy)`: writes a half only when it changes | C; `test_camera_preset_set_screen_offset` |
| 0x80039568 / 0x80038D50 / 0x80038D80 | `RacerSetShading`, `RacerShowModel`, `RacerHideModel`; **declines** a node list of 1 024 or more (stores undone) | C; `test_racer_set_shading`, `test_racer_set_shading_endless_list`, `test_racer_show_hide_model` |
| 0x800280CC | `PathAdvance(state, delta, end, stride)`: clamp / wrap / bounce, last tag crossed going up, 0x8000 at an end | C; `test_path_advance`, `test_path_advance_by_hand` |
| 0x8002FF54 | `EffectFollowOwner(body, owner)`: anchor by flags bits 4-6; **declines** a part without a model node | C; `test_effect_follow_owner` |
| 0x800276AC | `FloorCellInBlock`: cell and 8x8 sub-cell; **declines** a zero cell size (break, GTE restored) and PGXP on with a block | C; `test_floor_cell_in_block`, `test_floor_cell_in_block_by_hand` |
| 0x8009ADA4 / 0x8009AF30 (GAME.BIN) | `HudFadeSet(mode)` (**declines** a mode above 3), `RacerTargetableUpdate(racer)` (returns 0x100000 when bit 20 is already set) | C; `test_hud_fade_set`, `test_racer_targetable_update` |
| 0x80023628 | `CameraMatrixSet(m)`: GTE matrix = m (0 = the camera matrix 0x800702A0) scaled by the screen scale vector; **declines** with PGXP on | C; `test_camera_matrix_set` |
| 0x8002121C / 0x800212C8 / 0x80021370 / 0x800213A8 / 0x80021464 | `Sprite3DBegin`, `Sprite3DPoint`, `Sprite3DTriangle`, `Sprite3DTriangleAdd`, `Sprite3DEnd`: projected vertices (RTPS) and G3 / GT3 packets (AVSZ3 depth) built from state kept below the caller's sp; **decline** with PGXP on, on their breaks, on an add that would overflow, and `Sprite3DEnd` on an empty batch (it reads its own saved registers) | C; `test_sprite3d_begin`, `test_sprite3d_point`, `test_sprite3d_triangles`, `test_sprite3d_end`, `test_sprite3d_sequences`, `test_gte_model_runtime_batch13`, `test_gte_model_divide_all`, `test_gte_model_rtps_formula` |
| 0x80048B58 | `SpritePacketBuild`: SPRT packet with its E1 word; returns 0; **declines** an add that would overflow | C; `test_sprite_packet_build` |
| 0x800278AC | `FloorFind`: highest floor block under a point, then its cell; **declines** with PGXP on, the `FloorCellInBlock` break (stores undone) and a list of more than 400 blocks | C; `test_floor_find`, `test_floor_find_cyclic_and_long`, `test_floor_find_break_decline` |
| 0x80023990 | `SwayApply(pos, tilt)`: wave motion of circuit objects; **declines** a zero divisor, INT_MIN / -1 and a FixMul 6021 at any of its four calls (stores undone) | C; `test_sway_apply`, `test_sway_apply_gravity_args` |
| 0x80029428 / 0x80023668 / 0x8004A630 / 0x8004A424 | `CameraZoneGet` (**declines** a null table), `CameraZoneSetCurrent`, `ClockIsRunning` (**declines** a clock of 4 or more), `ClockStop` | C; `test_camera_zone_and_clocks` |
| 0x80038D44 / 0x8003A890 / 0x80026BDC / 0x800269F4 / 0x800283D8 | `RaceViewRacerSet`, `TweenStop`, `NodeSetPosition`, `InstanceSizeGet`, `PathStateInit` | C; `test_setters` |
| 0x800B932C / 0x8009A9A4 / 0x8009AFE4 (GAME.BIN) | `SpriteRectCopy`, `ScreenCoverSet`, `OsdSpriteEntry` | C; `test_gamebin_small` |
| 0x80020FAC / 0x80020FC4 | `SphereVisible`, `SphereVisibleWorld`: sphere against the frustum record 0x80076140 after an MVMVA by the camera rotation; **decline** with PGXP on and on every add that would overflow | C; `test_sphere_visible` |
| 0x80038C64 | `RacerScreenPositionUpdate(racer, z)`: RTPS of the model position, screen x / y and the on-screen bit 2 of +0x31C; **declines** with PGXP on | C; `test_racer_screen_position_update` |
| 0x80051ED0 | `SpriteDraw2D`: textured rectangle through `SpritePacketBuild`; returns 0 | C; `test_sprite_draw_2d` |
| 0x8001AE7C | `BspSegmentCross(p, b, c, d)`: crossing of a line and a segment, third axis by GPL; **declines** with PGXP on, on a sub that would overflow, a zero divisor and INT_MIN / -1 | C; `test_bsp_segment_cross`, `test_bsp_segment_cross_boundaries`, `test_gte_model_runtime_batch14`, `test_gte_model_gpl_formula` |
| 0x80026BFC / 0x80026C7C | `NodeSetRotation` (**declines** a FixMul 6021), `NodeSetScale` (**declines** with PGXP on) | C; `test_node_set_rotation`, `test_node_set_scale` |
| 0x800246D0 / 0x8001AC78 | `ModelKeyBlend` (**declines** a stream without an end), `PathEval` (position and derivative; **declines** an add that would overflow) | C; `test_model_key_blend`, `test_model_key_blend_no_end`, `test_path_eval` |
| 0x80039404 / 0x80024140 | `NodePartBind` (**declines** after 8 192 turns), `ModelSlotDescBuild` | C; `test_node_part_bind`, `test_model_slot_desc_build` |
| 0x800242D8 / 0x80025328 / 0x800253A4 | `ObjectFindByKind`, `MessagePost`, `MessageListen`; **decline** walks that do not end | C; `test_object_find_and_message_post`, `test_list_cycles` |
| 0x80023430 / 0x8001A338 / 0x800209B4 / 0x8004A3D4 / 0x8003A89C / 0x80024238 / 0x80025D8C / 0x80026868 | `CameraZAxisGet`, `GteSetBackColor`, `IntSqrtLzcr` (same C as `Sqrt`), `ClockStart`, `Vec16TweenSet`, `ObjectBlockSizeGet`, `ModelPartsSize`, `InstanceMove` | C; `test_small_getters_and_setters`, `test_int_sqrt_lzcr` |
| 0x800B3C60 / 0x800B7EB0 (GAME.BIN) | `RacerChargeLevelCap` (**declines** an unknown jump-table target), `GhostInit` | C; `test_racer_charge_level_cap`, `test_ghost_init` |
| 0x8001B2B4 | `SpriteDraw3D(desc, colour, layer, matrix)`: billboard (RTPS) or quad (RTPT), four paths; **declines** with PGXP on, an add that would overflow and the declines of its callees | C; `test_sprite_draw3d`, `test_gte_model_runtime_batch15`, `test_gte_model_rtpt_formula` |
| 0x80028790 | `ProjectionSetup`: H, view angles and the frustum cull record; **declines** with PGXP on, FixMul 6021, a zero FixDiv divisor, the div break (stores and GTE undone) | C; `test_projection_setup` |
| 0x80098E64 / 0x80098878 / 0x8009AAA8 / 0x800A2D7C (GAME.BIN) | `HudRacerPanel`, `HudScoreIcons`, `HudSpriteShadow`, `EliminationCounterReset`; late declines of their callees undone | C; `test_hud_racer_panel`, `test_hud_score_icons`, `test_hud_sprite_shadow`, `test_elimination_counter_reset` |
| 0x8002848C / 0x80024654 | `PathYawGet`, `ModelKeyBlendAt` | C; `test_path_yaw_get`, `test_model_key_blend_at` |
| 0x8002E598 / 0x8002E5F8 / 0x8002E658 / 0x8002E87C / 0x8002E920 | `PadMapsReset`, `PadMapAdd`, `PadMultitapPresent`, `PadMultitapFlagSet`, `PadPortSlotByte` (memory tables only) | C; `test_pad_tables` |
| 0x8004296C / 0x80042B0C | `ProgressGet`, `ProgressAnyCharacter` | C; `test_progress` |
| 0x8002A4B0 / 0x8002A864 | `MarkerForDistance`, `ObjectTypeOfModule` (**declines** after 4 000 bytes) | C; `test_marker_and_module_type`, `test_object_type_of_module` |
| 0x800252AC / 0x80048940 / 0x8002CC6C | `MessageChannelsInit`, `PrimTemplateCopy` (walk limits), `UiColourGet` (**declines** an unknown jump-table target) | C; `test_message_channels_init`, `test_prim_template_copy`, `test_ui_colour_get` |
| 0x80052598 / 0x800525F8 / 0x80048AE8 / 0x800489E8 / 0x80048864 / 0x80039A28 / 0x80039510 / 0x80033294 / 0x80033C54 | `ObjectEnd`, `ObjectStart`, `ClutRectGet`, `ColourScale7`, `BackgroundSet`, `CharEntry28Ptr`, `CharEntryTableAt`, `HitAreaEnd`, `AiHopJumpSpeed` | C; `test_object_flags_and_setters`, `test_background_set` |
| 0x80026964 / 0x80039108 / 0x80026938 / 0x80039138 | `InstanceClearSpin`, `RacerSpinClear`, `InstanceSetSpin`, `RacerSpinSet` | C; `test_spin` |
| 0x8001AFA4 / 0x8001B1B0 | `BspHitsPlaneOffsets` (**declines** a zero divisor, an overflow, more than 64 hits), `BspPlaneHeightAtPoint` (private register ABI) | C; `test_bsp_hits_plane_offsets`, `test_bsp_plane_height_at_point` |
| 0x800253D8 / 0x80025B4C | `ModelPrimsPrepare` (**declines** a block type that breaks, an unknown table entry), `ModelLoadParts` (stores logged, room checked) | C; `test_model_prims_prepare`, `test_model_prims_prepare_limits`, `test_model_prims_prepare_table_and_log`, `test_model_load_parts` |
| 0x80023674 / 0x800B3C20 (GAME.BIN) | `CameraShake`, `RaceCameraShake` | C; `test_camera_shake` |
| 0x8005146C / 0x8002CCDC | `RectFill`, `RectFrameDraw` | C; `test_rect_fill`, `test_rect_frame_draw` |
| 0x80098A90 / 0x80098BC4 / 0x8009AB24 (GAME.BIN) | `HudScorePanel`, `HudScoreRow` (**declines** a points-to-win value the original breaks on), `HudPanelBackground` | C; `test_hud_score_panel`, `test_hud_score_row`, `test_hud_panel_background` |
| 0x8002521C / 0x800251D8 | `AnimTrackIsHold`, `AnimReleaseHold` | C; `test_anim_hold` |
| 0x8001AC6C / 0x800285B4 / 0x80028414 / 0x800283F4 | `PathEvalDual` (shares the `PathEval` body), `PathEvalPair`, `PathSeekTag`, `PathSeekTagFromStart` | C; `test_path_eval_dual`, `test_path_eval_pair`, `test_path_seek_tag` |
| 0x80020798 / 0x80020888 / 0x8002054C | `LightMatrixMul`, `LightMatrixMulKeep`, `LightRowsSet` (**declines** a zero-length row); PGXP on declines | C; `test_light_matrix_mul`, `test_light_rows_set`, `test_gte_model_runtime_batch16`, `test_gte_model_sqr_formula` |
| 0x800240A0 / 0x80026340 | `InstanceAttachMatrix`, `InstanceMatrixBuild` (**decline** FixMul 6021, a zero length) | C; `test_instance_attach_matrix`, `test_instance_matrix_build` |
| 0x8001A3D0 / 0x8001A3FC / 0x8001A3A8 / 0x8001A428 / 0x800298E0 | `GteSetLightMatrix`, `GteSetColorMatrix`, `GteLightsDefault`, `GteRestoreBackColor`, `BackColorSetIndexed` | C; `test_gte_setters`, `test_gte_hook_classification_batch16` |
| 0x8001B6A0 / 0x80028C48 | `PolysTransform` (mechanical lift of the 803 reachable instructions), `CircuitFlush`; **decline** while the widescreen cull is engaged, PGXP on, an add / sub overflow, a block type above 28, 400 000 turns, a full store log | C; `test_polys_transform`, `test_polys_transform_single_kinds`, `test_polys_transform_overlap`, `test_polys_transform_declines`, `test_polys_transform_odd_type`, `test_polys_transform_walk_limits`, `test_polys_transform_widescreen_reads`, `test_circuit_flush` |
| 0x8009AE54 / 0x8009AEBC / 0x800A0568 (GAME.BIN) | `HudPanelRect`, `HudPanelColour`, `PointWinBannerStart` (**declines** a zero divisor) | C; `test_hud_panel`, `test_point_win_banner_start` |
| 0x80033AD8 / 0x800AB944 (GAME.BIN) | `AiHintKill`, `EffectObjectRelease` | C; `test_effect_object_release` |
| 0x80024E8C / 0x800341D0 | `ModelDataParse`, `CharacterModelBuild` (**declines** a `ModelLoadParts` decline, an unknown jump-table case) | C; `test_model_data_parse`, `test_character_model_build`, `test_character_model_build_log` |
| 0x8003AF54 / 0x8003B0E8 / 0x8003B2AC | `BackdropSpriteSeek`, `BackdropKindTurnA`, `BackdropKindTurnB` (**decline** `Atan2(INT_MIN, 0)`) | C; `test_backdrop_sprite_seek`, `test_backdrop_kind_turn` |
| 0x80027FB4 / 0x8002740C | `BlockGroupsPark` (**declines** more than 400 blocks), `TrackLoadBlocks` (**declines** more than 30 000 cells or entries, a full store log) | C; `test_block_groups_park`, `test_block_groups_park_limit`, `test_track_load_blocks`, `test_track_load_blocks_limits` |
| 0x8001A11C / 0x8001A248 / 0x8001A9E8 | `MatrixMul2`, `MatrixMul3` (reached only from a dead wrapper), `MatrixScaleUniform`; PGXP on declines | C; `DecompBatch18a` |
| 0x8001A0A8 / 0x80019E00 / 0x8001A508 | `FixSqrt` (the `Sqrt` C), `ArcCos` (**declines** 0x80000000), `VecDivXY` (**declines** a zero divisor); no callers for the last two | C; `DecompBatch18a` |
| 0x8001A924 / 0x8001A950 | `GteSetRotation` (matrix in a2), `GteSetTranslation`; no callers; PGXP on declines | C; `DecompBatch18a` |
| 0x800B7610 / 0x800B2444 / 0x800B2524 / 0x800A0E1C / 0x800A0E88 / 0x800A0EF4 (GAME.BIN) | `State10Exit`, `State12Exit`, `State14Exit`, `State50Exit`, `State51Exit`, `State52Exit`: racer state exits, never decline | C; `DecompBatch18b` |
| 0x800234D4 / 0x80023598 / 0x80023220 | `CameraSetAspect` (**declines** a zero divisor and the `ProjectionSetup` declines), `CameraScreenCentreSet`, `CameraPresetMoveTarget` | C; `DecompBatch18c` |
| 0x80096668 / 0x80096858 (GAME.BIN) | `RaceFramingBounds`, `RaceFramingScreenBounds` | C; `DecompBatch18c` |
| 0x8002DB1C / 0x8002D7F8 / 0x8002DA00 / 0x8003AC74 / 0x8002E75C | `PadsScan` (multitap id 0x80 included), `PadStickDecode`, `PadAnalogToActions`, `PadMapsForRace`, `PadPlayerOfPort`; never decline | C; `DecompBatch19a` |
| 0x8003D4BC / 0x8003313C / 0x800A5BB4 (GAME.BIN) / 0x800382F4 | `ParticleClusterDraw`, `HitAreaUpdate`, `DustEffectDraw`, `RacerRingSpritesDraw`; **decline** where `SpriteDraw3D` and `RotMatrixYXZ` do, PGXP on | C; `DecompBatch19b` |
| 0x80031F6C ... 0x8003276C | `EmitterKind0/1/2/3/4/7/9/10/11/12Preset`: one table-driven helper `mmr_emitter_preset`; never decline | C; `DecompBatch19c` |
| 0x80032244 / 0x80032100 ... 0x800327AC | `EmitterKind8/15/16/18/19/20/22/24/26Preset`: a second table (`mmr_emitter_preset_b`), kind 8 on its own (two paths); never decline | C; `DecompBatch20a` |
| 0x80093688 (GAME.BIN) / 0x80029504 / 0x8002E990 / 0x8001ADE0 / 0x80024F80 | `RacerAiSpeedZone` (**declines** an unknown jump-table target), `RacingNodeAt` (**declines** where `FloorFind` does), `AiLevelFromCircuit`, `BspNodeEdge` (**declines** an add overflow), `AnimInit` | C; `DecompBatch20b` |
| 0x800B00A8 / 0x800B020C / 0x800AFB1C / 0x800ACE2C / 0x800AD294 / 0x800B01B8 (GAME.BIN) | `PowerUp0EffectStart`, `PowerUp0EffectEnd`, `ShrinkEffectStart`, `FlattenEffectUpdate` (PGXP on declines), `BlastVictimTintStart` (**declines** where `RacerSetShading` does), `EffectGrow300` | C; `DecompBatch20c` |
| 0x800BC58C / 0x800BCA04 / 0x800BBD08 / 0x800BD4BC / 0x800BC098 / 0x800BD528 (GAME.BIN) | `ObjKind4Tick` (**declines** where `SwayApply` does), `ObjKind54Tick`, `ObjKind62Tick` (**declines** an endless object list), `ObjKind65Tick`, `ObjKind61Draw`, `ObjKind66Draw` (**decline** where `SpriteDraw3D` / `SphereVisible` do) | C; `DecompBatch21a` |
| 0x800ABB94 / 0x800ABC98 / 0x800ABD74 / 0x800ABE00 / 0x800ACF04 / 0x800AD47C (GAME.BIN) | `AttackIndicatorAStart` (**declines** a zero byte +279, where the original breaks), `AttackIndicatorAUpdate`, `AttackIndicatorBStart`, `AttackIndicatorBUpdate`, `StunAreaStart`, `SplashEffectStart` | C; `DecompBatch21b` |
| 0x800AC4B4 / 0x800AC608 / 0x800A8764 / 0x800AC940 / 0x800AC2B0 / 0x800AC36C (GAME.BIN) | `FallEffect10Update`, `FallEffect10Draw` (**declines** where `SpriteDraw3D` does), `FallEffect13Update`, `FallBurnEffectStart` (**declines** where `RacerSetShading` does), `ReentryAuraEffectStart`, `ReentryAuraEffectUpdate` | C; `DecompBatch21c` |
| 0x800B3390 ... 0x800B2F30 (GAME.BIN) | `State15/16/17/21/25/26/27/28Exit` and `State29/30/31/32/35/36/37/38Exit`: racer state exits (State30/31/32/37 share one body); never decline | C; `DecompBatch22a`, `DecompBatch22b` |
| 0x8002D1D8 / 0x800241E4 / 0x80047294 / 0x8001FF80 / 0x80028044 | `PadButtonsToActions` (**declines** an unaligned map), `FrameDeltaTicks`, `VSyncPadScan`, `SetOtWindow` (**declines** the add / addi traps), `CircuitCellsAll` (**declines** an unaligned block or list) | C; `DecompBatch22c` |
| 0x800B0F58 ... 0x800B35F4 (GAME.BIN) | `State23/39/41/43/44/46/47/49Exit`: the last racer state exits (State39 = State27, State44 = State30, State47/49 = State35, State43/46 share one body); never decline | C; `DecompBatch23a` |
| 0x800B139C / 0x800B21E8 / 0x800B1A14 / 0x8009B3C4 / 0x8009C26C / 0x800BB0A4 | `State14Enter` = `State15Enter`, `State33Enter` and `State2Enter` (**decline** where `StateElapsed` does), `State1Update`, `RaceObjType2Draw` (**declines** under PGXP, where `CameraMatrixSet` or `SphereVisible` do, and on a local + 20 overflow) | C; `DecompBatch23b` |
| 0x80032334 / 0x800324BC / 0x80032728 / 0x800325B8 / 0x80040C28 / 0x800410A4 / 0x80040E18 | `EmitterKind17/21/25Preset`, `EmitterKind6Hook`, `ParticleType9Start`, `ParticleType21Start`, `ParticleType28Update`; never decline | C; `DecompBatch23c` |
| 0x800293F8 ... 0x8002A664 (10 functions) | `CameraZonesSet/Clear`, `FloorDirPatternsSet/Clear`, `FloorTriggerPatternsSet/Clear`, `FloorMaterialPatternsSet/Clear`, `MaterialsSet/Clear`: circuit chunk handlers and their unload; never decline | C; `DecompBatch24a` |
| 0x8002A474 ... 0x80029910 (9 functions) | `MarkersSet/Clear`, `RacingLineSet/Clear` (**declines** count > 0 with unaligned points), `PickupsSet/Clear`, `CircuitPointersClear`, `RaceTuningDefault`, `RaceTuningLoad` (**declines** words != 44, where the original runs `break`, and an unaligned record) | C; `DecompBatch24b` |
| 0x80028380 / 0x800282C0 / 0x80028320 / 0x800291E8 / 0x80039A94 / 0x80039A54 / 0x8002A8A8 | `ChunkBlobTablesClear`, `ChunkBlobsRegister` and `ChunkPathsRegister` (**decline** count >= 8 / >= 4, `break`), `TtChunkHandler` (**declines** a1 != 1, `break`), `ChunkSetPtr_800682A4`, `ChunkSetCharRecordPtr`, `ObjectModulesCount` (**declines** a type outside 1..68 or 6 modules, `break`, and a record over its own counters); all decline unaligned data | C; `DecompBatch24c` |
| 0x8006248C ... 0x80062AE4 (7 functions) | `MenuSetStyle`, `MenuSetParent`, `MenuSetVertical`, `MenuSetWrap`, `MenuSetScreenCallbacks`, `MenuSetInputMasks`, `MenuSetItemLink`: menu screen setters (**decline** an unaligned screen or stack word) | C; `DecompBatch25a` |
| 0x800612C0 / 0x80061410 / 0x80060F10 / 0x800610EC / 0x80060B40 | `MenuAddBack`, `MenuAddLink`, `MenuAddButton`, `MenuAddToggle`, `MenuAddChoice`: menu item builders; no caller reads a register after them (**decline** an unaligned screen or stack word) | C; `DecompBatch25b` |
| 0x8002E8D4 / 0x8002E948 / 0x8001AC04 / 0x80048A54 | `PadMultitapFlagGet`, `PadPortInUse`, `GteSetScreenOffset` (**declines** under PGXP), `Rect8ToVram` (**declines** out = 0, where the original runs `break`, and an odd out) | C; `DecompBatch25c` |
| 0x800ABB0C ... 0x800B040C (GAME.BIN, 11 functions) | `RacerSetConfused`, `RacerSetConfused2`, `SizeEffectEnd`, `ConfusedEffectEnd`, `FloatEffectStart`, `RacerEffectUnlink2`, `EffectFadeOut250/500`, `EffectGrow327`, `BlastWaveEffectEnd`, `State34FxEnd`: item effect callbacks, the last five calling C callees (**decline** unaligned data and where their callees do) | C; `DecompBatch26a` |
| 0x8009AD0C / 0x800BA7CC / 0x800BC930 / 0x800BD3F4 / 0x800BD51C / 0x800A4550 (GAME.BIN) | `HudClockIcon`, `ObjKind17Reset`, `ObjKind53Draw`, `ObjKind64Draw`, `ObjKind65Draw`, `State0Update` (the state 0 draw handler) (**decline** unaligned data and where `SpriteDraw2D`, `SpriteDraw3D` decline, PGXP included) | C; `DecompBatch26b` |
| 0x8002C3BC / 0x8002FF0C / 0x8002FDD0 / 0x8002C13C / 0x8002E970 / 0x8002E978 / 0x8002F0A8 / 0x8002EBD0 | `CdModeSet` (**declines** an unknown jump-table case), `FileLoadStateInit`, `CircuitFileName` (**declines** a remapped row above 40), `CdTaskField12Set`, `DescriptorFlagClear`, `SectorHookStub`, `RaceCharacterMaskBuild`, `RecordTimesFromProfiles` (**declines** an unaligned sp) | C; `DecompBatch26c` |
| 0x80027190 / 0x800271A8 / 0x800271C0 / 0x80024630 / 0x800245F4 / 0x80023FA0 / 0x80031290 / 0x80031330 | `NodeSetShadeCallback`, `NodeSetBiasCallback`, `NodeSetMeshFlagsCallback`, `SheetsReset`, `SheetsSet` (**declines** a count above 4096), `ObjectRecordsSet` (calls the C `ClockNow` and `MessageChannelsInit`), `EffectObjectEnd`, `EffectWalkMatch`; all **decline** unaligned data and data over their own frame | C; `DecompBatch27a` |
| 0x80040B50 / 0x80040CBC / 0x800406E8 / 0x80040F90 / 0x80032430 / 0x80032580 / 0x800AD17C / 0x800AD518 | `ParticleType25/9/20Update`, `ParticleFadeEndUpdate`, `EmitterKind23Preset` (a 19c table row), `EmitterKind6Preset`, `DiscFlashEffect6Start` and `Effect64Start` (GAME.BIN, call the C tween functions); all **decline** unaligned data | C; `DecompBatch27b` |
| 0x8003B72C / 0x8003AE70 / 0x8003B1CC / 0x8003B490 / 0x80042FBC / 0x80047A18 / 0x80044824 / 0x800BAE48 | `BackdropSpriteDrift`, `BackdropSpriteWrap`, `BackdropKindDamp`, `BackdropKindBounce`, `PlayerCircuitOpen`, `OverlaySwitchAllowed`, `Record16Clear`, `RaceObjType1Slot0` (GAME.BIN); C callees called directly; **decline** unaligned data, data over their frame and where their callees do | C; `DecompBatch27c` |
| 0x80041E58 / 0x800434F0 / 0x8002C634 | `PlayerLevelSingle`, `ProfileFeatureEarned`, `CheatCodeDetector`; C callees called directly; **decline** an unaligned sp, an odd code address and data under their callees' frames | C; `DecompBatch28a` |
| 0x800260E8 / 0x800447AC / 0x8002F860 / 0x8002114C / 0x8009B034 | `ModelInstanceCopy` (**declines** a short destination list, where the original hangs), `VibrationInit`, `PadPortLabelByPort`, `CodeJumpsRelocate` (**declines** the add / addi traps), `HudNop` (GAME.BIN) | C; `DecompBatch28b` |
| 0x8001C330 | `CellPolysCollect`: the cells under a footprint, as polygon list pointers; a mechanical lift through the logging guest, stack in RAM or in the scratchpad; **declines** unaligned or unmapped accesses, its saved registers, add / sub overflows and runaway loops | C; `DecompBatch28c` |
| 0x8009250C (GAME.BIN) | `RacerProbeSegments`: 12 ground probe points in 4 segments, rotated by the heading through the C `MatrixApply`; **declines** under PGXP, unaligned data and the record or sine table over its frame | C; `DecompBatch29a` |
| 0x800B6668 (GAME.BIN) | `HudTargetMarkers`: corner brackets around targeted racers, mechanical lift calling the C `ClockNow` and `SpriteQuadBuild`; **declines** unaligned sp, unmapped accesses, faulting pointers, a changed saved ra and its callees' declines | C; `DecompBatch29b` |
| 0x8001E0E0 | `SheetDrawSimple`: one GPU packet per visible sheet cell, mechanical lift with three texture switches; **declines** under PGXP, while the widescreen cull is engaged (its 12 mfc2 are cull sites), unmapped accesses, overflows and an unknown switch word | C; `DecompBatch29c` |
| 0x80085728 (TOURNSEL.BIN) | `TournselConfirmIconsDraw`: the first row outside GAME.BIN, its guard unique over the nine overlay images; calls the C `SpriteDraw2D`; **declines** unaligned or unmapped data and data under its callees' frames | C; `DecompBatch30a` |
| 0x8001CFB4 | `SheetDrawCells`: scan-converts a corner polygon over a sheet and draws the cells as `SheetDrawSimple`; mechanical lift, scratchpad stack; **declines** under PGXP, while the widescreen cull is engaged, unmapped accesses, overflows and an unknown switch word | C; `DecompBatch30b` |
| 0x8001EBC4 | `MeshDraw`: the model polygon list, 16 drawn kinds (8 lit through NCCS / NCCT); mechanical lift; **declines** under PGXP, while the widescreen cull is engaged, unmapped accesses, overflows and a `break` kind | C; `DecompBatch30c` |
| 0x8001CBB0 / 0x800439A0 | `SheetDrawView` (projects a sheet box, clips its edges and calls the C `SheetDrawCells`; **declines** under PGXP and with its callee, the widescreen cull included), `ProfileApplyFeatures` (calls the C `ProfileFeatureEarned`) | C; `DecompBatch31a` |
| 0x80020A28 / 0x80085B38 (GAME.BIN) | `CircuitBlockDraw` (calls the C `MatrixMul`, `GteSetMatrix` and `CellPolysCollect`; **declines** under PGXP and a scratchpad stack too low for its frame), `ObjectModulesHook` (calls the C `ObjectTypeOfModule` and `CodeJumpsRelocate`) | C; `DecompBatch31b` |
| 0x80026A2C | `NodeDraw`: light, sprite or mesh node, calling the C `MeshDraw` and `SpriteDraw3D`; **declines** with its callees (PGXP, the widescreen cull) and a stack too low for their frames | C; `DecompBatch31c` |
| 0x800243BC / 0x80027A5C | `SheetsDraw` (projects every sheet's 4 corners, lists the visible ones and calls the C `SheetDrawSimple` or `SheetDrawView`), `CircuitDrawVisible` (projects every block's 8 corners, lists the visible ones and calls the C `CircuitCellsAll` or `CircuitBlockDraw`); **decline** under PGXP, on INT_MIN / -1 and with their callees, the widescreen cull included | C; `DecompBatch32a` |
| 0x80039988 / 0x8003A684 / 0x80035C8C / 0x80093ED4 | `RacerSizeSet` (size factor table 0x80068344, 57 or 114 with feature 10), `EaseCurve` (the jump table of curve shapes), `RaceSettingsFeatureScale` (the chained FixMul scaling of the race settings), `RacerGravity` (**only the early returns**: its gravity path is FixMul(6021), the gravity mod's hook, and always declines) | C; `DecompBatch33a` |
| 0x800228F4 / 0x80034B88 | `CameraPresetSetTarget` (jump table 0x800633C8, 12 preset slots of 36 bytes, Atan2 and Sqrt for the vector target), `RacerSetPosition` (instance position with the character offset table 0x80063D24, the shifted points and RacerDistancesAll) | C; `DecompBatch33b` |
| 0x800219D4 / 0x8003689C | `CameraPoseBuild` (the camera pose of a racer), `RacerCountdownRev` (the countdown throttle from the pad stick bit) | C; `DecompBatch33c` |
| 0x80028508 / 0x8002864C / 0x8002A0F8 | `PathYawPitchGet` (pitch and yaw of the path tangent, Atan2 and Sqrt), `PathMarkValuesGet` (the speed ramp toward the next marked key), `ZoneFormationPoint` (the start-grid slot offset of a formation) | C; `DecompBatch34a` |
| 0x8002A9A8 / 0x80033D1C / 0x800948C4 | `LoadProgress` (the pre-race load progress in 4.12), `TransitionBarsDraw` (the two letterbox bars of the transition, RectFill), `RacerYawSpinStep` (the timed yaw spin; no caller, never runs) | C; `DecompBatch34b` |
| 0x800BB8F8 / 0x800BCDA4 | `ArcFlightInit` (a ballistic throw: start point, velocity words by FixDiv), `ObjKind44SlotDraw` (one slot of the kind 44 object, SpriteDraw3D) | C; `DecompBatch35a` |
| 0x800A5978 / 0x800A5CDC / 0x800A80F0 | `DustEffectStart` (a dust part on the racer), `EffectDiscDraw` (a flat disc ring of Sprite3D triangles), `SplashEffectDraw` (the two rings of a splash) | C; `DecompBatch35b` |
| 0x800AB610 / 0x800AAF6C / 0x800A8F4C | `ReentryAuraEffectDraw` (the re-entry aura ring), `RacerGaugeRingDraw` (the special attack gauge ring), `AttackIndicatorADraw` (the attack sector ring) | C; `DecompBatch36a` |
| 0x800B5F4C / 0x800B56BC / 0x800B8AD8 | `RacersSortByDistanceFrom` (sorts the racers by distance to a point), `AttackTargets` (picks the racers an attack locks on), `ObjKind8Tick` (the type 8 circuit object tick) | C; `DecompBatch36b` |
| 0x800A88DC / 0x800A5F10 / 0x800A99E4 | `AttackIndicatorBDraw` (the locked-target ring), `Effect64Draw` (three passes of textured bands), `Effect67Draw` (the jet-ski wake) | C; `DecompBatch37a` |
| 0x800A4A60 / 0x8008D2BC / 0x80099CDC | `Effect5Draw` (the stun area ring), `SegmentVsBox` (swept point against a box), `PickupsDraw` (the pickup sprites) | C; `DecompBatch37b` |
| 0x80038A54 / 0x8003AD3C / 0x80033DF4 | `RacerMoveRel`, `PadMapsForMenu` (the pad maps of the pause menu), `TransitionDraw` (the screen transition) | C; `DecompBatch38a` |
| 0x800B8840 / 0x800BCC10 / 0x800BCD1C | `CameraPathObjectPlace`, `ObjKind44Reset`, `ObjKind44Draw` | C; `DecompBatch38b` |
| 0x8003D028 / 0x800398D4 / 0x8003992C / 0x80039808 | `RandSigned`, `RacerSoundAt`, `RacerSoundAtLow`, `RacerLoopSoundStart`: the first functions that call code with no C version | C; `DecompBatch39` |
| 0x800B1260 .. 0x800B23D8 (GAME.BIN) | 31 player state Enter handlers (`State12Enter` .. `State55Enter`): one body and a table | C; `DecompBatch39a` |
| 0x8003D824 .. 0x80040A9C | 20 particle start hooks (`ParticleType1Start` .. `ParticleType32Start`) | C; `DecompBatch39b` |
| 0x8003E4FC .. 0x800411E0 / 0x8009DE8C .. 0x8009DF64 / 0x800AF864 .. 0x800AFA9C / 0x800BABE4 .. 0x800BB504 | 19 particle update hooks, 4 pause menu sounds, `PowerUp0Use` .. `PowerUp4Use`, 11 race object hooks | C; `DecompBatch40a` |
| 0x800B8940 .. 0x800BD848 (GAME.BIN) | `ObjectAlloc`, `ObjTypeCallC` and the create / reset / destroy functions of 20 circuit object kinds (33 functions) | C; `DecompBatch40b` |
| 0x80096390 .. 0x800B0344 (GAME.BIN) | 36 racer effect hooks: falls, stun, re-entry, blast wave, burn, wake trail, shrink, confuse, float, flatten | C; `DecompBatch41a` |
| 0x80086020 .. 0x800BD630 (GAME.BIN) | 26 player state Update / Exit / Enter handlers, `CameraPathObjectCreate` / `Rewind`, 9 circuit object ticks | C; `DecompBatch41b` |
| 0x80023690 .. 0x80040264 | 39 object / model / node / effect / particle functions: object pass and clear, animation, levels of detail, node pool, effect and particle creation, AI hints, particle clusters | C; `DecompBatch42a` |
| 0x8002A2C8 .. 0x800B497C (EXE and GAME.BIN) | 37 sound voice, vibration, racing line and race flow functions: voice allocation, volume, pitch and stop, fork choice, fall out, stun, GO and end of race, music | C; `DecompBatch42b` |
| 0x80085D0C .. 0x800BBBC4 (GAME.BIN) | 35 racer physics, AI steering, start boost, wake trail, team, rank, ghost and circuit object functions | C; `DecompBatch43a` |
| 0x8001ABD0 .. 0x800B82C8 (EXE and GAME.BIN) | 31 race HUD, panel, pause and result drawing functions with their helpers: window frame, sound voice start and reap, time text, tree walk, object pool, particle draw | C; `DecompBatch43b` |
| 0x80023870 .. 0x800A47F4 (EXE and GAME.BIN) | 21 loading, CD, XA, sound, SPU heap, path cache, clock and memory card start functions | C; `DecompBatch44a` |
| 0x8002C824 .. 0x800BC45C (EXE and GAME.BIN) | 21 menu screen, video setup, draw area, VRAM palette, ghost lap, transition and race progress functions | C; `DecompBatch44b` |
| 0x800290D8 .. 0x800A49A4 (EXE and GAME.BIN) | 57 pad, menu, memory card, progress, pause screen, sound voice and loading functions | C; `DecompBatch45a` |
| 0x8001A374 .. 0x800BCC54 (EXE and GAME.BIN) | 66 object, effect, camera, model, race frame, attack, module and draw list functions | C; `DecompBatch45b` |
| 0x80028D90 .. 0x800B72B8 (EXE and GAME.BIN) | 21 pad, menu, pause screen, progress, HUD, sound and loading functions | C; `DecompBatch46a` |
| 0x8002174C .. 0x800BAA0C (EXE and GAME.BIN) | 22 race object, effect, item, model, tween, camera path and banner functions | C; `DecompBatch46b` |
| 0x8002ED3C .. 0x800B980C (EXE and GAME.BIN) | 19 state machine, finish state, race view, pause, result panel, pad, unlock and loading functions | C; `DecompBatch47a` |
| 0x80025DB0 .. 0x800B6220 (EXE and GAME.BIN) | 20 heap, particle, tween, effect, attack, collision, camera zone, sound and video functions | C; `DecompBatch47b` |
| 0x8002DC14 .. 0x800B78DC (EXE and GAME.BIN) | 12 race start, racer creation and update, AI, triggers, pads, ghost, elimination and state entry functions | C; `DecompBatch48a` |
| 0x8001FFD8 .. 0x800B9390 (EXE and GAME.BIN) | 7 scene node, light, ring, wake trail, slow effect and trigger volume functions | C; `DecompBatch48b` |
| 0x80021D88 .. 0x800B4E84 (EXE and GAME.BIN) | 9 particle type, wake trail, attack release, power-up, float effect and camera functions | C; `DecompBatch48c` |
| 0x80022C2C .. 0x800A0754 (EXE and GAME.BIN) | 7 camera, race setup, text, palette, winner banner, racer orientation and turning functions | C; `DecompBatch48d` |
| 0x80034DBC .. 0x800915C8 (EXE and GAME.BIN) | 5 racer collision, 2D BSP walk, model tilt and rider animation functions | C; `DecompBatch49a` |
| 0x8003B7E0 .. 0x800B3DA4 (EXE and GAME.BIN) | 3 pad vibration, menu backdrop and racer item functions | C; `DecompBatch49b` |
| 0x8004E268 .. 0x800971F0 (EXE and GAME.BIN) | 3 racer motion, racer speed and display setting functions | C; `DecompBatch50a` |
| 0x800315F4 .. 0x800AE580 (EXE and GAME.BIN) | 3 particle emitter, second bonus and lightning arc functions | C; `DecompBatch50b` |
| 0x8008746C .. 0x8008746C (GAME.BIN) | 1 racer against scenery and moving objects function | C; `DecompBatch51a` |
| 0x800308B8 .. 0x8005AE18 (EXE) | 3 effect update and SPU heap functions | C; `DecompBatch51b` |
| 0x80087F40 .. 0x80089BA8 (FRONTEND.BIN) | 22 main menu drawing and menu sound functions | C; `DecompBatch52a` |
| 0x80084F40 .. 0x8008AA64 (FRONTEND.BIN) | 31 option row, option screen and backup / restore callbacks | C; `DecompBatch52b` |
| 0x80085394 .. 0x8008E120 (FRONTEND.BIN) | 15 main menu screen builders and card / record screen callbacks | C; `DecompBatch53a` |
| 0x800872B4 .. 0x8008E140 (FRONTEND.BIN) | 18 drawing of the card prompts, load and stats rows, time trial records and 1P progress | C; `DecompBatch53b` |
| 0x800855AC .. 0x800858A4 (INTRO.BIN) | 8 intro state ticks and the helpers of the film player | C; `DecompBatch54a` |
| 0x80087B6C .. 0x80088394 (SCRIPT.BIN) | 9 ending state ticks and the same film helpers | C; `DecompBatch54a` |
| 0x8008F030 .. 0x80090AF4 (MEMOIRS.BIN) | 11 memoirs screen: word wrap, pages, letters, portraits, input and setup | C; `DecompBatch54b` |
| 0x800C1E70 .. 0x800C4D84 (RESULTS.BIN) | 20 results screen: table, rows, medals, lives, menu and its sounds, the decision after the race | C; `DecompBatch55a` |
| 0x800858CC .. 0x80087954 (TOURNSEL.BIN) | 15 tournament screen: title, buttons, players, wins, winner, sounds | C; `DecompBatch55b` |
| 0x800C1C00 .. 0x800C8514 (PRERACE.BIN) | 28 pre-race states, texts, voices, loading bar, title bar, racer placing | C; `DecompBatch56a` |
| 0x800C4AF0 .. 0x800C7FA4 (PRERACE.BIN) | 9 pre-race scenery: layout, cells, drifting shapes, backdrop, world pass | C; `DecompBatch56b` |
| 0x800C3100 .. 0x800C64A8 (PRERACE.BIN) | 5 pre-race racers: lean, pose, input, ready press, hold scene | C; `DecompBatch57a` |
| 0x800C678C .. 0x800C7098 (PRERACE.BIN) | 3 pre-race camera flights: two walk-ins and the last scene | C; `DecompBatch57b` |
| 0x80084E64 .. 0x80088220 (CHARSEL.BIN) | 15 character screen: scenery, grid, frames, hints, titles | C; `DecompBatch58a` |
| 0x80086B68 .. 0x8008A464 (CHARSEL.BIN) | 13 character screen: banners, badges, cursors, prompt box and panel | C; `DecompBatch58b` |
| 0x80084C20 .. 0x8008800C (CHARSEL.BIN) | 6 character screen: joining, splitting, ids and player updates | C; `DecompBatch59a` |
| 0x80089E60 .. 0x8008B1C0 (CHARSEL.BIN) | 5 character screen: step back, quit, split and time trial prompts | C; `DecompBatch59b` |
| 0x80084CD0 .. 0x8008B230 (TRACKSEL.BIN) | 14 track screen: bars, icons, small cells | C; `DecompBatch60a` |
| 0x800886C8 .. 0x8008ED70 (TRACKSEL.BIN) | 18 track screen: cursor, panels, ids and sounds | C; `DecompBatch60b` |
| 0x80084D8C .. 0x80087E94 (TRACKSEL.BIN) | 9 track screen: grid cells, tournament cells, glow | C; `DecompBatch61a` |
| 0x80088904 .. 0x8008F6A8 (TRACKSEL.BIN) | 10 track screen: panels, digits, pictures | C; `DecompBatch61b` |
| 0x8008A1B8 .. 0x8008AFAC (TRACKSEL.BIN) | 3 track screen: results, challenge result, level-up banner | C; `DecompBatch62a` |
| 0x8008B2A0 .. 0x8008EE00 (TRACKSEL.BIN) | 3 track screen: its screens, unlock text, circuit outline | C; `DecompBatch62b` |
| 0x800C1BA8 .. 0x800C3D60 (RESULTS.BIN) | 4 results screen: panel, commit, team ranking, row slots | C; `DecompBatch63a` |
| 0x8008783C .. 0x8008CDB8 (TRACKSEL.BIN) | 2 track screen: side circuit, challenge grid | C; `DecompBatch63b` |
| 0x800854A8 .. 0x80087738 (TOURNSEL.BIN) | 4 tournament screen: sounds, picture, progress screen | C; `DecompBatch63c` |
| 0x8002E980 .. 0x800BD840 (7 in the EXE, 31 in GAME.BIN) | 38 functions that are empty or store one value | C; `DecompBatch64a` |
| 0x80088740 .. 0x80088740 (FRONTEND.BIN) | 1 menu sparkles | C; `DecompBatch65a` |
| 0x8001AC2C .. 0x8002BDAC (EXE) | 2 CD stream stop, GTE screen shift | C; `DecompBatch65a` |
| 0x800357DC .. 0x80096D08 (GAME.BIN) | 3 racer reset (EXE), race camera, human control of a racer | C; `DecompBatch65b` |
| 0x80086D4C .. 0x80087DB0 (FRONTEND.BIN) | 2 main menu entry and its first state | C; `DecompBatch66a` |
| 0x8002C0B4 .. 0x800488D4 (EXE) | 4 frame period, disc wait, pad mode | C; `DecompBatch66a` |
| 0x8008520C .. 0x8008D044 (FRONTEND.BIN) | 8 memory card: check, load, save, format | C; `DecompBatch67a` |
| 0x800C1EC0 .. 0x800C27FC (PRERACE.BIN) | 8 screen before the race | C; `DecompBatch67b` |
| 0x8008B390 .. 0x8008BEF0 (FRONTEND.BIN) | 7 save and load workers, prompts | C; `DecompBatch68a` |
| 0x80084C48 .. 0x80088200 (FRONTEND.BIN) | 8 main menu frame | C; `DecompBatch68b` |
| 0x8008C538 .. 0x8008E90C (TRACKSEL.BIN) | 8 leave, confirm and frame of the circuit screen | C; `DecompBatch69a` |
| 0x800855F8 .. 0x80087A30 (TOURNSEL.BIN) | 4 leave and frame of the tournament screen | C; `DecompBatch69b` |
| 0x8008868C .. 0x80089818 (CHARSEL.BIN) | 4 leave and frame of the character screen | C; `DecompBatch69b` |
| 0x8008F160 .. 0x80090B6C (MEMOIRS.BIN) | 4 screen functions of the memoirs | C; `DecompBatch70a` |
| 0x80084F54 .. 0x80085984 (INTRO.BIN) | 8 intro states and the film player | C; `DecompBatch70b` |
| 0x800C1D68 .. 0x800C3634 (RESULTS.BIN) | 3 screen functions of the results | C; `DecompBatch70a` |
| 0x8008784C .. 0x80088438 (SCRIPT.BIN) | 5 film states and film opening | C; `DecompBatch70b` |
| 0x8009B174 .. 0x800A45E0 (GAME.BIN) | 8 states and frame functions of the race, the pause menu | C; `DecompBatch71a` |
| 0x800211B4 .. 0x800211E8 (EXE) | 2 race rows of the results menu | C; `DecompBatch71a` |
| 0x8002BE5C .. 0x80047F1C (EXE) | 9 boot, disc list, overlay switch and frame flip | C; `DecompBatch71b` |
| 0x80085120 .. 0x800C4BBC (PRERACE, RESULTS, TRACKSEL, TOURNSEL, INTRO, SCRIPT) | 12 empty functions, addresses shared by two screens, decoder steps that wait for an interrupt | C; `DecompBatch72a` |
| 0x8002AA90 .. 0x8002C560 (EXE) | 13 disc, music and film streaming tasks run from interrupts | C; `DecompBatch72b` |
| 0x80084D70 .. 0x8008BDC0 (INTRO, SCRIPT, TOURNSEL, TRACKSEL) | 6 film and picture output callbacks | C; `DecompBatch72b` |
| 0x8008B0AC .. 0x8008C21C (FRONTEND) | 3 memory card callbacks | C; `DecompBatch72b` |
| 0x800859A8 .. 0x8008618C (INTRO) | 13 film decoder of the opening film | C; `DecompBatch73a` |
| 0x80087B58 .. 0x80088468 (TOURNSEL) | 15 picture decoder of the tournament screen | C; `DecompBatch73a` |
| 0x800884B0 .. 0x80088C94 (SCRIPT) | 14 film decoder of the showreel and the endings | C; `DecompBatch73a` |
| 0x8008F748 .. 0x80090058 (TRACKSEL) | 15 picture decoder of the circuit screen | C; `DecompBatch73a` |
| 0x80019CC0 .. 0x800430E0 (EXE) | 6 functions that an option package replaces too | C; `DecompBatch74a` |

Batch 2 (12 functions above, counters in the same `mmr_decomp_stats` reply): the addresses are
to be added to `mod_function_entry_funcs` by the person who builds the test copy. `FixDiv` and `VecDiv`
decline a zero divisor (hardware `div` by zero leaves lo = -1,
not reproduced); `FeatureOn` declines a jump-table target other than `0x8002FB68` / `0x8002FC18`.
The two `Poly*` functions live in GAME.BIN; the other overlays have no function at those
addresses (checked), so keying the replacement on the address is safe.

## Other replacements

The six functions that these packages replace (`FixMul`, `RacerApplyTuning`, `PlayerCharacterOpen`, `CharacterOpen`, `CircuitOpen`,
`CameraPresetSelect`) are in C since batch 74. The C asks the package first and runs only when the package leaves the call alone, so
the options work with *Game functions in C* on or off. Where a batch before 74 says that one of them stays original, that was true then.

`mods/plugins/mmr_unlocks.c` (package `mmr.unlocks`, off by default) replaces the lock tests `CharacterOpen` 0x80042D5C, `PlayerCharacterOpen` 0x80042C24 and `CircuitOpen` 0x800430E0 with C that returns 1; the three entries are in `mod_function_entry_funcs`. Tested in game on 2026-12-03 (`decomp/reforged-hooks.md`, "Verified in game so far"). TCP: `{"cmd":"mod_cmd","name":"mmr_unlocks_stats"}`.

`mods/plugins/mmr_tuning.c` (package `mmr.tuning`, feature `gravity`, option `percent`, default 50) replaces `FixMul` 0x80019CC0 and rescales only the gravity calls (first argument 6021); every other call runs the original. TCP: `{"cmd":"mod_cmd","name":"mmr_tuning_stats"}`.

`mods/plugins/mmr_race.c` (package `mmr.race`, feature `tuning`) rescales the race settings record and the computer player factors from a VBlank plugin, and replaces `RacerApplyTuning` 0x80038F3C only to change its factor argument when the caller is the catch-up step (it returns 0, so the original runs with the new argument). TCP: `{"cmd":"mod_cmd","name":"mmr_race_stats"}`.

Batch 3 (16 functions, all in the EXE below 0x80084B40, so no overlay can share the address): racer helpers, pad / player port
tables, the engine state-machine tables and three small writers. None declines: every path of the original is
reproduced. The addresses are to be added to `mod_function_entry_funcs` by the person who builds the test copy;
counters are appended to the `mmr_decomp_stats` reply (`racer_part_node=`, `racer_at_rank=`, ... `racer_add_external_push=`).
The test class `DecompBatch3` runs the original instructions from the disc's EXE and compares v0 and all of RAM.

Batch 4 (16 functions, all race code in GAME.BIN, none in the EXE): the 16 addresses above marked GAME.BIN are to be added to
`mod_function_entry_funcs` by the person who builds the test copy. Overlay check: no other overlay (INTRO, SCRIPT,
FRONTEND, TRACKSEL, TOURNSEL, CHARSEL, MEMOIRS at 0x80084B40; PRERACE / RESULTS at 0x800C1B60, above all these addresses) has
a function start at any of them (`funcs.py list` plus the start finder on every overlay). Counters are appended to the
`mmr_decomp_stats` reply by name (`racer_cell_speed_hint=` ... `effect_oldest_find_vortex=`). Only `AngleMidpoint` can decline;
the others reproduce every path, and the v0 they return is what the MIPS leaves (every path of these functions sets v0).
Test class `DecompBatch4`: the original instructions run in the interpreter with GAME.BIN mapped at 0x80084B40.

Batch 5 (20 functions that call other functions, first step above the leaves; 3 in the EXE, 17 in GAME.BIN): every callee is
already C, and the C calls the callee C directly with the same arguments (no `FixMul`, no GTE, no function pointer, no stack
argument). Nothing of the original's stack frame is reproduced (saved ra / s registers). Two decline (return 0, original
runs, nothing written): `RacerMaterialUpdate` and `RacerTriggerCode` when the floor-grid pattern table is not registered.
Interpreter: `run_mips` now follows `jal` / `jalr` / `jr ra` so callees run their own original instructions
(`InterpreterCalls` tests the nesting, the link register and the count), and can report the number of instructions executed
(`counter=`); `_OriginalVsC.check` ignores the interpreter's own stack frame (0x801EF000-0x801F0000) when comparing RAM.
The `credit` of each batch-5 row is the **mean instruction count** of the original (callees and delay slots included) over
the test cases (a lower bound of the cycle cost; branch coverage in the tests is deliberately uniform, so a real mean can
differ); `OverrideTable` checks that the GAME.BIN guards equal the disc words and that no address is used twice or is one of the
other mods' hooks. Overlay check: none of the 17 GAME.BIN addresses is a function start in any other overlay (INTRO, SCRIPT,
FRONTEND, TRACKSEL, TOURNSEL, CHARSEL, MEMOIRS, PRERACE, RESULTS). Counters appended to the `mmr_decomp_stats` reply by name
(`racer_set_braking=` ... `racer_trigger_code=`). Test class `DecompBatch5`.

Batch 6 (20 functions from the racer update: speed / progress bookkeeping, locomotion state exits, effects, rank sort; 7 in the EXE,
13 in GAME.BIN): the override table now holds 86 of its 128 slots. Every callee is C (`RacerPartNode`, `StateGet`, `StateFlagsOfSlot`,
`PolyTrigger`, `FixDiv`, `ObjectExpire`) except `FixMul`, which is computed inline (`fixmul`, bits 12..43 of the signed product).
`FixMul` is also the gravity mod's hook (it rescales the calls whose first argument is 6021), so a function whose first argument is
data **declines** when that argument is 6021: `ForkChoiceProbability` (the difference of the two costs) and `FallEffect8Update` (a
sine-table value, never 6021 in the real table; the phase store is undone before declining). No function of the batch passes the
literal 6021 (`RacerGravity`, `RacerApplyTuning` and everything that calls `FixMul(6021, ...)` stay original). Other declines:
`ForkChoiceProbability` on a zero `FixDiv` divisor, `FallEffect8End` on a null racer (v0 undefined there). `ObjectExpire` and
`RacerMotionClear` never write v0, so their overrides leave it as the caller had it. Overlay check (`funcs.functions` on INTRO,
SCRIPT, FRONTEND, TRACKSEL, TOURNSEL, CHARSEL, MEMOIRS, PRERACE, RESULTS): none of the 13 GAME.BIN addresses is a function start in
another overlay; all are below 0x800C1B60. The test class `DecompBatch6` adds a coverage check on top of the batch-5 comparison:
`run_mips` can record the executed addresses (`trace=`), and `assert_all_executed` requires every reachable instruction of each
original (branches followed, `break` excluded, a few documented impossible ones allowed) to run in at least one case. A mutation
(swapping the orientation of one key in the circuit 12 comparator) is caught. `credit` = mean instruction count over the test
cases (the rank comparators and `RaceAverageProgress` vary with the path: 79-170 and 30-270 instructions). Counters appended to the
`mmr_decomp_stats` reply by name (`racer_external_push=` ... `racer_rank_compare_circuit12=`).

Batch 7 (20 functions that run in an ordinary race: the engine clock, the state machine that drives every racer, the pad words, the pickup test,
a few vector / camera helpers; 17 in the EXE, 3 in GAME.BIN): the override table now holds 106 of its 128 slots. Every callee is C
(`ClockNow`, `StateGet`, `StateSlotEvent`, `StateMachineRequest`, `PadStickDirections`, `PadButtonsGet`, `RacerIsRacing`) except `FixMul`, computed
inline in `RacerPickupCheck`, the only function of the batch that passes data to it (the two squared distances; the third call is the constant
163): it **declines** when one of those first arguments is 6021, before it wrote anything (the original then runs and the gravity mod sees its
calls as before; the test runs a copy of the original whose FixMul records a first argument of 6021 and requires the C to decline exactly
then). `ClockNow`, `StateElapsed` and `StateTimeLeft` decline a clock id of 4 or more (the original hits a `break`). Frequency: `RacerUpdate`
calls `RacerPickupCheck`, `StateMachineRequest`, `PlayerButtonsGet`, `ClockNow` for each racer every frame; `StateMachineTick` calls
`StateSlotEvent` and `ClockNow`; `VSyncPadScan` calls `PadButtonsGet` (and so `PadStickDirections`) at every vsync; `RaceUpdate` / `RaceFrameUpdate` /
`RaceDraw` / `RaceRankUpdate` call `TransitionActive`, `PauseFlagGet`, `StateFirstOfState`, `StateSlotsInSync`, `CircuitCurrent`; `SoundFrameUpdate`
calls `CameraRelative`; `VecLength` calls `VecLengthSq`; `RacerMotion` calls `VecScaleXY`. Overlay check (`funcs.functions` on INTRO, SCRIPT, FRONTEND,
TRACKSEL, TOURNSEL, CHARSEL, MEMOIRS, PRERACE, RESULTS): none of the 3 GAME.BIN addresses is a function start in another overlay (all below
0x800C1B60); the EXE ones are always resident, and the menus that call them reach the same C. `RacerControlState` and `RacerControlStateLow` have the
same first four words (the guard cannot tell them apart; their addresses differ). `credit` = mean instruction count over the test cases
(the pad functions are pulled up by the "all ports" case, 9, that the tests draw about one time in five). The test class `DecompBatch7`
uses the same comparison and coverage check as batch 6; spot mutations (queued priority `<` for `<=`, the edge index of a single pad, the
6021 test, the clock's start index, the priority test of `StateTimeLeft`) are all caught. Counters appended to the `mmr_decomp_stats` reply by name
(`clock_now=` ... `racer_pickup_check=`).

Batch 8 (20 functions: model show / hide / rotation, tweens, rumble, pad words, the AI's point-in-triangle test, motion blur; 18 in the
EXE, 2 in GAME.BIN): the override table now holds 126 of its 128 slots, so this batch still runs on the official framework pin. Every
callee is C (`InstanceShow` / `Hide`, `NodeShow` / `Hide`, `InstanceSetRotation`, `PlayerPort`, `VibrationIsOn`, `ClockNow`,
`VibrationStart`), no function needs `FixMul`, the GTE or a function pointer, and none declines. Five functions leave v0 as the caller
had it on one path (`NodeHide` / `NodeShow` with a null node, `RacerShowAll` / `RacerHideAll` / `RacerRumble` with a null racer):
their adapters write `gpr[2]` only on the other paths, and the tests start the original from a v0 marker to check it. `VibrationStart`
reads the word at address 8 where the port record's end time was meant (a bug of the game, kept). Overlay check: the two GAME.BIN
addresses are function starts only in GAME.BIN (TRACKSEL.BIN holds data at 0x8009A9EC, which the guard rejects); no `j` tail transfer,
function pointer or address constant reaches any of the 20 entries, so call-site keying covers every use. `credit` = mean
instruction count over the test cases (6 to 129). Test class `DecompBatch8` (same comparison and coverage as batch 7; the only
excluded instructions are the dead "return 2" path of `TransitionResult`); spot mutations caught: a store added on the bit-0 path of
`InstanceSetRotation`, `<=` on one edge of `PointInTriangle2D` (caught once the tests drew points on the edges), a comparison of
`VibrationStart`, a load hoisted in `RacerHideAll`, `rgb` read once in `ColorTweenSet`, a shift in `RacerRumble`. In game (demo
race, growable-table build): 11 of the 20 took real calls (`PointInTriangle2D` 36 000 in 80 s); `InstanceShow` / `Hide`, `NodeShow` /
`Hide` also ran, as C, inside `RacerShowAll` / `RacerHideAll`, but are not counted live until a caller reaches their own entry.
The `mmr_decomp_stats` reply no longer fits the debug server's 1 KB `mod_cmd` buffer (it is cut after the batch-4 counters); use
`{"cmd":"func_override"}` (`handled` per entry) for the full picture.

Batch 9 (17 functions: racer animation start, the state machine init, camera preset accessors, math helpers, motion blur drawing,
rumble power budget, menu text and items, ghost arming; 13 in the EXE, 4 in GAME.BIN): the plugin now registers 143 overrides, past
the official table's 128, so this batch needs the growable table (PR 1084); on the official pin the plugin registers only the first 128 rows
(checked: 128 armed, the demo race runs) and the rest run as original code. Three picked functions were dropped because they take stack arguments (`TweenStart16`, `ColorTweenStart`: curve, a, b
at sp+16..24; `SpriteQuadBuild`: the ordering table at sp+16). Every callee is C (`ClockNow`, `FixDiv`, `PadButtonsAllPorts`,
`PadStickDirections`). Declines: `StateMachineInit` with a clock id >= 4 (a `break` in `ClockNow`) or entries overlapping its clock
byte; `FixTan` / `ArcSin` on the inputs where the original's `addi` / `sub` overflows (an exception on hardware; the interpreter does
not model it, so these are checked against the arithmetic); `FixReciprocal` with x = 0. Three functions leave v0 as the caller had
it on some path (`RacerEmptyHookA` / `B` always, `GhostArm` with both arguments 0). `run_mips` gained lwl / lwr / swl / swr for
`CameraPresetScreenOffsetGet`. Overlay check: the four GAME.BIN addresses are function starts only in GAME.BIN (INTRO, SCRIPT,
TOURNSEL and TRACKSEL hold data there, which the guards reject). Test class `DecompBatch9`; spot mutations caught: a bound in
`AnimPlay`, the blend test of `CameraPresetSetTargetPos`, a shift and the pool limit of `MotionBlurDraw`, the stick threshold of
`PlayerButtonsMapped`, the strength threshold of `VibrationPowerBudget`, a signed compare of `TextGet`, a hoisted store in
`GhostArm`, the 0xFFFF duration test of `StateMachineInit` (caught once the tests drew durations near it). In game (demo race,
growable-table build): 14 of the 17 took real calls (`TextGet` 135 000, `AnimPlay` 9 800, `FixReciprocal` 8 400 in the run), none
missed a guard; `PlayerButtonsMapped` (menus and pause), `RacerEmptyHookB` (a hop marker) and `GhostArm` (Time Trial) were not reached.

Batch 10 (16 functions, the physics and AI foundations: square root and vector lengths, `Atan2`, track and racer distances, the
floor direction, the collision pushes, and in GAME.BIN the heading vector, object pushes, surface grip and AI steering; 12 in the EXE,
4 in GAME.BIN): the plugin registers 159 overrides (the official pin arms the first 128, the batch-10 rows run as original code
there). `Sqrt` reads the GTE leading-zero count (`mtc2 a0,$30`, `mfc2 $31`), so every C function that calls it also sets GTE data
registers 30 / 31 to what the last `Sqrt` left (the hook `MmrGuest.gte_set`, NULL allowed; a declined call leaves them untouched); the
test interpreter models `mtc2` / `mfc2` of 30 / 31 with its own LZCR rule and compares both registers for every function. Two picked
functions stay in MIPS: `RacerGravity` (its `FixMul(6021, ...)` is the gravity mod's hook) and `RacerZonePushes` (0x80052470 is a thin
tail into the object walker 0x8004C6A8 with a callback, not a plain function). Three non-override helpers became private C:
the angle fold 0x80062CD0 and the large-vector length / normalise 0x80049C04 / 0x80049D54. Declines: divide by zero (`Atan2`,
`FixDiv` / `VecDiv` in the push shapes and the heading vector), `break` (`FloorDirection`, a push kind >= 12), a FixMul first
argument of 6021 on any path, a jump-table word (read from guest memory at run time) that is not one of the known targets, and
the `MatrixApply` (GTE `RTV`) sub-path of push kind 2; `RacerObjectPushes` and `RacerSurfaceGrip` restore what they stored before a
later decline. No call site reads HI / LO after any of the 16. Three symbol notes corrected from the code: the racer distance
table is written for every racer (only the returned minimum is conditional), and the AI wobble at 0x800851E8 is a jump table, not a
table of values. Test class `DecompBatch10` (15 tests, up to 12 600 cases per function); ten spot mutations caught (the LZCR mask,
the LZCS value, an `Atan2` offset, a block shift, a conditional distance store, an AI threshold, a heading shift, the grip memory
time, a push falloff, the 6021 decline). Overlay check: the four GAME.BIN addresses are function starts only in GAME.BIN; FRONTEND
has code mid-function at two of them and other overlays hold data, which the guards reject. In game (demo race, growable-table
build): 13 of the 16 took real calls (`VecLength` 68 000, `Atan2` 63 600, `ModelCameraDistance` 18 600, every per-racer function
about 9 000), none missed a guard; the races run to the finish at the usual top speeds. `ShapePushOut`, `ShapePushAdd` and
`ZonePushApply` were not reached (no push zone or pushing object on the demo circuit). With the gravity mod at 50 % on top, its 6021
steps still run (4 249 in the run) and the races finish.

Batch 11 (14 functions, the GTE matrix layer and what is built on it: `MatrixApply`, the racer side points and stick heading,
`MatrixInverse`, `RotMatrixYXZ` and the two animation pose setters, the sound distance pan, a camera blend slot, the two attack-area
tests in GAME.BIN, two tweens and the sprite quad; 11 in the EXE, 3 in GAME.BIN): the plugin registers 173 overrides (the official pin
arms the first 128; the newest 45 rows run as original code there). `MatrixApply` is the one function that runs GTE commands on game
data. The C does not re-implement the GTE: `MmrGuest` gains `gte_ctc2`, `gte_mtc2`, `gte_mfc2`, `gte_cop2`, which the plugin maps to
the calls the recompiled code makes for those instructions (a plain store into `gte_ctrl`, `gte_write_ctrl` for control 12,
`gte_write_data`, a read of the backing word, `gte_execute`), so every GTE word, `FLAG` and the derived registers end exactly as the
original leaves them. The old `gte_set` hook of `Sqrt` now calls `gte_write_data(cpu, 30, ...)` too (before, it wrote words 30 / 31
only and skipped the normalisation of the aliased words). PGXP keeps host-only precision shadows that only the generated code's hooks
feed, so while the PGXP engine is on (`pgxp_enabled() || pgxp_active()`, off by default; the texture / geometry / precise NCLIP /
native wide projection options switch it on) every path that would issue a GTE instruction declines before any write (`gte_ok`). A
function that can decline after it issued GTE instructions (`RacerStickHeadingBuild`, `RacerObjectPushes` with a matrix object)
brackets them with `gte_mark` / `gte_undo` (GTE words and command completion time). The kind-2 matrix push of `ShapePushOut` now runs
in C, so `ShapePushAdd`, `ZonePushApply` and `RacerObjectPushes` no longer decline it. Stack arguments are allowed: the adapter reads
the caller's words at sp + 16, + 20, + 24 and hands them to the C (the callee reads them before its own frame is set). Declines: PGXP
on, FixMul first argument 6021, a zero `VecDiv` / `FixDiv` divisor, the `Atan2` break, and in `SpriteQuadBuild` every `add` / `addi`
that would overflow (the interpreter's `trap=True` mode is the oracle). No call site reads HI / LO after any of the 14. Symbol notes
corrected from the code: `MatrixApply` adds no translation; `RacerStickHeadingBuild` negates both stick axes and builds its rows from
the camera record pairs; `SpriteQuadBuild` emits two packets when the colour mode byte is below 128; the tween curve nibble is bits
24-27 of word +0xC. Tests: the interpreter models COP2 with its own `Gte` class written from `gte.cpp` and the GTE specification,
checked against the real `gte.cpp` compiled with PGXP stubbed off (`test_gte_model_runtime`, 6 000 random states, needs a C++
compiler, skips otherwise); every test of every batch compares all 64 GTE words. Test class `DecompBatch11` (19 tests, 4 000 to 13 000
cases per function, no excluded instruction); 24 of 25 spot mutations caught (the survivor was an equivalent mutant, replaced).
Overlay check: the three GAME.BIN addresses are function starts only in GAME.BIN; INTRO, SCRIPT, TOURNSEL and TRACKSEL hold data at
0x8009234C, which the guard rejects. In game (demo race, growable-table build): 13 of the 14 took real calls (`MatrixApply` 692 700,
`SpriteQuadBuild` 180 000, `NodeSetPoseBytes` 110 600, `CameraBlendSlotStep` 44 500 with 108 declined, `RotMatrixYXZ` 16 700, the
per-racer `RacerSidePoints` and `MatrixInverse` about 6 000, the attack tests 165 and 53), none missed a guard; the races run at the
usual top speeds and the attract loop moves on to the next demo as with the stock build. `RacerStickHeadingBuild` was not reached (it
reads a human player's stick). With the gravity mod at 50 % on top, its 6021 steps still run (2 757 in the run), `MatrixApply` handled
570 300 calls and the races run. That run also reached the push functions: `ShapePushOut` 8 calls and `ZonePushApply` 1, all handled
in C; the batch-10 gravity run had already reached them (`ShapePushOut` 1 374, `ShapePushAdd` 384, `ZonePushApply` 92, all handled),
which the batch-10 text above missed, so the three are `live`. On the official pin (`build-release`) the plugin arms 128 of 173 rows
(stderr: "128 of 173 registered, the newest 45 run as original code"), none of batch 11, and the demo race runs as with the stock
build.

Batch 12 (20 functions built on the GTE layer and helpers whose callees were all in C: `MatrixMul`, `MatrixScaleByVec`,
`GteSetMatrix`, `GteSetProjection`, the s32 and vec16 tweens, the animation track and fps setters, `InstanceSetScale`, the camera
preset screen offset, the racer shading / show / hide, `PathAdvance`, `EffectFollowOwner`, `FloorCellInBlock`, and in GAME.BIN
`HudFadeSet` and `RacerTargetableUpdate`; 18 in the EXE, 2 in GAME.BIN): the plugin registers 193 overrides (the official pin arms the
first 128; the newest 65 rows run as original code there). `FixMul` and `CameraPresetSelect` stay out: `mmr.tuning` and `mmr.camera`
hook them. The `MatrixApply` C is split so that `MatrixMul` reuses its tail (the original jumps into 0x8001A7F4). The plugin's `ctc2`
/ `mtc2` / `mfc2` hooks now go through the runtime helpers for exactly the registers the recompiler sends there (masks 0xEC101010,
0xF08FFFAA, 0xB08F8FAA from `gte_register_classification.h`, a test checks they match) and store or load the word directly for the
others; batch 11 only used registers where the two rules agree. `GteSetProjection` also stores two halves into the EXE text image at
0x8001ABCC / 0x8001ABCE, as the original does, through the same write path. Declines: PGXP on for every path that issues GTE work
(`FloorCellInBlock` with a null block needs none and still runs), a zero cell width or height in `FloorCellInBlock` (break; GTE words
restored with `gte_mark` / `gte_undo`), a `HudFadeSet` mode above 3 (break), an `EffectFollowOwner` part with no model node (the
original then copies three words of its own stack frame), and a `RacerSetShading` node list of 1 024 or more without an end (the
original never returns; every store is undone). Two sibling entries of `MatrixScaleByVec` (0x8001A9E8, 0x8001AA24) reach `MatrixMul`
with a `j`; they run the original code. No call site reads HI / LO after any of the 20. Symbol notes corrected from the code:
`Tween32Start` keeps the curve in bits 8-11 and a in bits 12-15 of word +0x14, b in byte +0x14; `PathAdvance` keeps the last non-zero
tag crossed going up, not an OR of all of them; `EffectFollowOwner` divides the x32 anchor by 32 towards zero; `RacerTargetableUpdate`
also clears bit 17 before the time and returns 0x100000 when bit 20 is already set; `MatrixMul` and `MatrixScaleByVec` return out +
20. Tests: the `Gte` model gains `ctc2` 24 / 25 / 26 and `mtc2` 0 / 1, checked against the real `gte.cpp`
(`test_gte_model_runtime_batch12`, 6 000 random states) and against a closed form of MVMVA on V0 with its saturation and 44-bit
overflow edges (`test_gte_model_v0_formula`). Test class `DecompBatch12` (29 tests, 2 000 to 9 000 cases per function, overlapping
pointers wherever the original interleaves loads and stores; excluded instructions: the unreachable sub-cell index store and the
INT_MIN / -1 checks of `FloorCellInBlock`, the break jump of `HudFadeSet`); 32 spot mutations caught (two equivalent mutants
replaced). Not caught offline: how the hooks use the masks, which the demo race covers. Overlay check: the two GAME.BIN addresses are
function starts only in GAME.BIN; TRACKSEL holds data there, which the guards reject. In game (demo race, growable-table build,
2026-12-11): 193 armed, 15 of the 20 took real calls (`MatrixScaleByVec` 109 800, `GteSetMatrix` 77 700, `MatrixMul` 49 700,
`FloorCellInBlock` 2 177, `RacerTargetableUpdate` 1 702, `InstanceSetScale` 543, `CameraPresetSetScreenOffset` 432, `GteSetProjection`
413, then the tweens, animation tracks, `EffectFollowOwner`, `RacerShowModel` and `HudFadeSet`), all handled, none missed a guard;
batch 11 still runs (`MatrixApply` 225 200 handled) and the racers reach the usual top speeds (about 1 650). Not reached:
`Vec16TweenStart`, `AnimSetFps`, `RacerSetShading`, `RacerHideModel`, `PathAdvance`. The official pin was not rebuilt for this batch:
the row order is unchanged, so it arms the same first 128.

Batch 13 (21 functions: the Sprite3D batch builder, the camera matrix, the sprite packet, `FloorFind`, the camera zones, the
stopwatches and a few setters; 18 in the EXE, 3 in GAME.BIN): the plugin registers 214 overrides (the official pin arms the first 128;
the newest 86 rows run as original code there). `NodeLightMaskGet` stays out: it calls the nearest-lights sort 0x800495F4, which is
not in C. The Sprite3D functions and `FloorFind` use RTPS and AVSZ3; as before, the C issues the same GTE instructions through the
hooks, and the test model gains RTPS (any sf / lm, UNR divide from the specification's closed-form table, divide overflow, SZ and SXY
FIFO shifts, the IR3 flag quirk) and AVSZ3, checked against the real `gte.cpp` (`test_gte_model_runtime_batch13`, 24 000 random states
that raise every flag bit of both commands; `test_gte_model_divide_all`, every SZ3 for seven values of H) and against closed forms
(`test_gte_model_rtps_formula`). The fov-scale, widescreen-squash and render-pose branches of the runtime's RTPS are off in the
offline model; in game the C issues the same `gte_execute`, so it follows them. The Sprite3D builder keeps its state below the
caller's stack pointer (16 bytes below sp and the records below sp - 56), so the adapters hand the C the caller's sp, and the offline
test compares that stack area. `Sprite3DEnd` with no triangle builds a packet from its own saved registers, and the C declines it (and
any read of those ten saved words); the 9-word packet leaves one word from t9, which the C takes from the caller. Declines: PGXP on
wherever GTE work is issued; the breaks of `CameraZoneGet` (null table), `ClockIsRunning` (clock 4 or more), `Sprite3DBegin` (SZ
range), `Sprite3DPoint` (triangle count byte) and `Sprite3DEnd` (type below 128 and not 0); every add that would overflow in the
sprite builders; `SwayApply` divide by zero, INT_MIN / -1 and a FixMul 6021 at any of its four calls; the `FloorCellInBlock` break
inside `FloorFind` and a block list of more than 400 or without an end. Stores made before a late decline are undone, and the GTE
words restored. No call site reads HI / LO after any of the 21, and a scan of the 272 call sites found no reader of the temporaries
the originals leave. Test class `DecompBatch13` (19 tests); 30 spot mutations caught, after two gaps found by the first set were
closed with new tests (the undo of the `FloorFind` break decline, the check of the fourth FixMul argument of `SwayApply`). Overlay
check: the three GAME.BIN addresses are function starts only in GAME.BIN; TRACKSEL holds data at two of them, which the guards reject.
In game (demo race, growable-table build, 2026-12-11): 214 armed, 15 of the 21 took real calls (`CameraMatrixSet` 89 100,
`SpritePacketBuild` 25 300, `ClockIsRunning` 11 600, `Sprite3DTriangle` 7 350, `Sprite3DPoint` 6 900, the camera zones about 630 each,
`Sprite3DEnd` 411, `Sprite3DBegin` 322, `Sprite3DTriangleAdd` 228, `ScreenCoverSet` 18, `FloorFind` 7, then `InstanceSizeGet`,
`PathStateInit` and `RaceViewRacerSet`), all handled, none missed a guard, and the racers reach the usual top speeds. A second demo
race with the 16:9 widescreen mod on (native wide projection) arms the same 214, handles every call of batches 11 to 13 (`MatrixApply`
216 900, `CameraMatrixSet` 59 100) and draws normally. Not reached: `SpriteRectCopy`, `ClockStop`, `TweenStop`, `NodeSetPosition`,
`SwayApply`, `OsdSpriteEntry`.

Batch 14 (24 functions: the frustum tests, the racer screen position, the 2D sprite, the BSP segment crossing, the node rotation and
scale, model key blending, path evaluation, the message channels and a set of small getters; 22 in the EXE, 2 in GAME.BIN): the plugin
registers 238 overrides (the official pin arms the first 128; the newest 110 rows run as original code there). `SpriteDraw3D` was left
for a later batch: it needs RTPT and four paths over the caller's dead stack. `BspSegmentCross` uses GPL; the test model gains GPL (sf
and lm), `mtc2` of IR0 and MAC1-3 and `swc2` of MAC1-3, checked against the real `gte.cpp` (`test_gte_model_runtime_batch14`, 30 000
random states raising each of its flag bits) and against closed forms (`test_gte_model_gpl_formula`); the runtime's GPL raises none of
the 44-bit MAC overflow flags the specification lists, and the model follows the runtime. `IntSqrtLzcr` is instruction for instruction
the same as `Sqrt` and uses the same C. Declines: PGXP on wherever GTE work is issued; every add or sub that would overflow in the
frustum tests, `PathEval` and `BspSegmentCross` (checked before any GTE instruction), a zero divisor and INT_MIN / -1 in
`BspSegmentCross`; a FixMul 6021 through `RotMatrixYXZ` in `NodeSetRotation`; an unknown jump-table target in `RacerChargeLevelCap`;
walks that do not end (`ObjectFindByKind` 16 000 nodes, `MessagePost` 2 000, `ModelKeyBlend` 1 000 entries or 2 000 groups,
`NodePartBind` 8 192 turns), stores undone. One call site reads LO after `IntSqrtLzcr` (0x80020430, after its own divu); neither the
original nor the C touches HI / LO, so it is unaffected. Test class `DecompBatch14` (21 tests, 2 000 to 12 000 cases per function, no
excluded instruction); 46 of 51 spot mutations caught, three survivors equivalent, the other two closing a real gap at the exact
+-0x80000 edge of the `BspSegmentCross` numerator (`test_bsp_segment_cross_boundaries`). Symbol notes corrected from the code:
`NodePartBind` stores the palette in bits 16-21 of word +108 and finds the racer model at 0x80076664 + 616 * byte +0x334;
`MessagePost` maps the id to a channel through 0x80074FEC; `PathEval` gives the derivative as its second output. In game (demo race,
growable-table build, 2026-12-12): 238 armed, 15 of the 24 took real calls (`IntSqrtLzcr` 111 900, `SpriteDraw2D` 26 200,
`SphereVisibleWorld` 16 600, `SphereVisible` 10 300, `RacerScreenPositionUpdate` 4 920, `GteSetBackColor` 3 060, `CameraZAxisGet` 2
930, `BspSegmentCross` 1 277, then the tweens, the charge cap, the object and message lookups), all handled, none missed a guard, and
the racers reach the usual top speeds; a second race with the widescreen mod on handles every call of the batch too. Not reached:
`NodePartBind`, `ObjectBlockSizeGet`, `GhostInit`, `MessagePost`, `InstanceMove`, `NodeSetRotation`, `NodeSetScale`, `ModelKeyBlend`,
`PathEval`.

Batch 15 (29 functions: `SpriteDraw3D` and `ProjectionSetup`, the racer HUD panel, score icons and sprite shadow, path yaw, key
blending at a time, the pad maps and multitap flags, save progress queries, and a set of small object, colour and character helpers;
25 in the EXE, 4 in GAME.BIN): the plugin registers 267 overrides (the official pin arms the first 128; the newest 139 rows run as
original code there). `AiOffsetsBuild` stays out: it calls `BiosRand`, a BIOS call. `SpriteDraw3D` has four paths, a billboard by RTPS
with or without the camera matrix and a quad by RTPT with the current matrix or one built by `RotMatrixYXZ`; the test model gains RTPT
(three RTPS vertices, flags accumulated, MAC0 / IR0 from the last), checked against the real `gte.cpp`
(`test_gte_model_runtime_batch15`, 30 000 states) and against closed forms (`test_gte_model_rtpt_formula`). The body of
`CameraMatrixSet` moved into a helper without its own `gte_mark` / `gte_undo`, so that `SpriteDraw3D` can call it inside its own mark;
`CameraMatrixSet` behaves as before. Late declines in the three HUD functions and `ProjectionSetup` are undone through a logging copy
of every nested write. Declines: PGXP on (`SpriteDraw3D` except its early no-room return, `ProjectionSetup`); every add that would
overflow in `SpriteDraw3D`; a decline of `RotMatrixYXZ`, `SpriteQuadBuild` or `SpritePacketBuild`; a FixMul 6021, a zero FixDiv
divisor, a div break or INT_MIN / -1, an `Atan2` decline; a null rect or colour mode 2 / 3 in `ClutRectGet`; an unknown jump-table
target in `UiColourGet`; walk limits in `PrimTemplateCopy` (16 000 words), `MessageChannelsInit` (12 000 ids) and `ObjectTypeOfModule`
(4 000 bytes). Test class `DecompBatch15` (20 tests, 210 in the file); 56 of 59 spot mutations caught, two survivors equivalent, the
third closing a real gap at the 4 000-byte edge of `ObjectTypeOfModule`. In game (demo race, growable-table build, 2026-12-12): 267
armed, 14 of the 29 took real calls (`SpriteDraw3D` 14 800, `UiColourGet` 1 415, `ProjectionSetup` 418, `CharEntryTableAt` 359,
`ObjectStart` / `ObjectEnd` about 300 each, then the module type, progress, background, marker, pad map reset, message channel, hit
area and elimination counter), all handled, none missed a guard, and the racers reach the usual top speeds; a second race with the
widescreen mod handles every call too. Not reached: the HUD panel, score icons and sprite shadow (the attract demo shows no race HUD),
the pad map and multitap functions other than the reset, `PathYawGet`, `ModelKeyBlendAt`, `ClutRectGet`, `ColourScale7`,
`PrimTemplateCopy`, `ProgressGet`, `CharEntry28Ptr`, `AiHopJumpSpeed`.

Batch 16 (31 functions, callee first: the instance and racer spin, the animation hold, the camera shake, the path pair / dual / tag
search, the GTE light and colour matrix setters, the light matrix product and `LightRowsSet`, the instance matrix build and attach,
`RectFill` / `RectFrameDraw`, the VS score panels, the BSP plane offsets and the model primitive lists and parts; 27 in the EXE, 4 in
GAME.BIN): the plugin registers 298 overrides (the official pin arms the first 128; the newest 170 rows run as original code there).
None dropped. The GTE model gains SQR, ctc2 of the colour matrix 16..19 and mfc2 of IR1..3, checked against the real `gte.cpp`
(`test_gte_model_runtime_batch16`, 30 000 states) and a closed form. `PathEvalDual` is `ori t1,0x44 ; j 0x8001AC80`: it enters the
body of `PathEval` after its `t1 = 0x24 ; a3 = 0`, at a split piece that has no override, so the `PathEval` override is not reached by
it and not affected; the C body is shared (stride and byte offset parameters). Nested callers keep one undo log (a logging copy passed
down is kept; the log holds 33 000 stores); `ModelLoadParts` checks the room before each part and list. Declines: PGXP on, a FixMul
6021 in `RotMatrixYXZ`, a zero length / zero determinant / zero divisor, every add / sub that would overflow in the BSP offsets,
`PathEval`, a points-to-win value other than 8 / 12 / 16 / 20 in `HudScoreRow`, a primitive block type the original breaks on, walk
limits (3 000 keys, 600 blocks, 8 000 records, 64 hits), an unaligned frame in `HudScorePanel`. `BspPlaneHeightAtPoint` has a private
ABI (inputs in registers, v1 / t4 / t5 returned); its only caller is `BspHitsPlaneOffsets`, whose C does the work, so its own row runs
only after that one declines. Test class `DecompBatch16` (26 tests, 236 in the file); 49 spot mutations, all caught in the end after
two real gaps were closed (random ordering-table slots for `RectFill`, the undo-log capacity of `ModelLoadParts`). Symbol notes
corrected from the code: the `HudPanelBackground` flag is a3, not a2; `InstanceAttachMatrix` multiplies local by parent;
`LightMatrixMul` takes its third column from MAC1-3; 0x80019E54 is the back-colour copy, not a default. In game (demo race,
growable-table build, 2026-12-12): 298 armed, 10 of the 31 took real calls (`LightRowsSet` and the three light / colour / back-colour
setters about 54 500 each, `RectFill` 11 200, `BspHitsPlaneOffsets` 6 530, `InstanceMatrixBuild` 5 370, `BackColorSetIndexed` 4 500,
`LightMatrixMul` 195, `ModelLoadParts` 7), all handled except 195 `LightRowsSet` calls with a zero-length row, which run the original;
none missed a guard; the racers reach the usual top speeds and the attract loop returns to the main menu, which draws normally. A
second race with the widescreen mod on handles every call too. Not reached: the spin setters, the camera shake, the animation hold,
the path pair / dual / tag search, the VS score panels, `RectFrameDraw`, `ModelPrimsPrepare`, `InstanceAttachMatrix`,
`LightMatrixMulKeep`, `GteLightsDefault`, `BspPlaneHeightAtPoint`.


Batch 17 (14 functions, callee first: `PolysTransform` and its caller `CircuitFlush`, the HUD panel rectangle / colour and the
point-win banner that reads them, the AI hint kill and the effect object release, the model data parse and the character model build,
the backdrop sprite seek with its two turn functions, the floor block parking and the track block loader; 10 in the EXE, 4 in
GAME.BIN): the plugin registers 312 overrides (the official pin arms the first 128; the newest 184 rows run as original code there).
None dropped. `PolysTransform` (803 instructions, eight record kinds behind the jump table 0x8001B620, software-pipelined loops, RTPT
/ NCLIP / AVSZ3 / AVSZ4 / RTPS) is the instruction-for-instruction lift of the original (`lift.py`: named registers, the branch delay
slots, the add / addi / sub traps as declines, the GTE instructions through the guest hooks), checked on 4 700 random lists plus the
overlap, decline and limit cases and on every instruction of its reachable code. The test model gains NCLIP and AVSZ4, checked against
the real `gte.cpp` (`test_gte_model_runtime_batch17`, 30 000 states) and against closed forms. Widescreen cull: every `mfc2` of
SXY0..2 of `PolysTransform` (28 instructions, all of them listed in `[widescreen.cull] sxy_read_sites`) is emitted by the fork's
recompiler as `psx_ws_sxy_read_x(value, 512)`, the identity unless `psx_ws_x_margin() > 0` (an X in [-m, 0) reads 0, in [512, 512 + m)
reads 511); the official pin ignores the key and emits a plain `mfc2`. The C cannot reproduce it on both frameworks, so
`PolysTransform` / `CircuitFlush` decline (the original runs) when the new `MmrGuest.ws_cull` hook (`psx_ws_x_margin() > 0`) says the
cull is engaged, checked when the first block is handled; `test_polys_transform_widescreen_reads` applies the helper, written from its
specification, to the original and shows that the walk differs with a margin and not without. Declines: PGXP on; the widescreen cull
as above; an add / addi / sub that would overflow, a block type other than 0 .. 28 (the original breaks, or takes an address error for
an odd one), more than 400 000 turns, more stores than the undo log holds (33 000) in `PolysTransform`; a zero divisor in
`PointWinBannerStart`; a `ModelLoadParts` decline or a jump-table target that is not one of the eight cases (or the default) in
`CharacterModelBuild`; an `Atan2` decline (`Atan2(INT_MIN, 0)`) in the two backdrop turns; a list of more than 400 blocks in
`BlockGroupsPark`; more than 30 000 cells or entries in `TrackLoadBlocks`. Late declines undo their stores and the GTE words; the
limits are `#ifndef` macros so that the tests build copies with small limits and check the edges against the original cut at the
instruction count. No call site reads HI / LO after any of the 14 (17 call sites; `PointWinBannerStart` divides and `TrackLoadBlocks`
multiplies); the liveness scan finds only `jr ra` returns of v1 and false positives (a3 into a callee that does not read it, a0 / a1
into `BiosRand`). `TrackLoadBlocks` is also called by `jalr` from the chunk loader (0x8003C718, handler table 0x800650AC), which reads
only v0. Test class `DecompBatch17` (23 tests, 259 in the file); 35 spot mutations, 33 caught, 2 equivalent (a redundant second clear
of +0x9C in `TrackLoadBlocks`, and the alignment check of the jump table read, whose unaligned read can match no case anyway); four
real gaps found by the first set were closed (a nested `gte_mark` in `CircuitFlush` found by a late decline test, the undo-log
headroom of `CharacterModelBuild`, the exact turn count of the limit, a live v0 delay-slot value in `BackdropSpriteSeek`). Symbol
notes corrected from the code: `CharacterModelBuild(character, column, dst)` takes the palette column (a1: the half +0x238 = (column
<< 2) & 0x3C) and the part record destination (a2), not an index; the 8 jump-table cases set bits 20-28 of the word +0x238;
`TrackLoadBlocks` is a chunk handler called through the table at 0x800650AC; the grid pass of `TrackLoadBlocks` numbers the words
without bit 31 in runs. In game (demo race, growable-table build, 2026-12-12): 312 armed, 8 of the 14 took real calls
(`BackdropSpriteSeek` 6 718, `BackdropKindTurnA` / `B` about 5 200 each, `CircuitFlush` 894, whose C does the `PolysTransform` work
itself), none declined; in the 16:9 race `CircuitFlush` and `PolysTransform` declined all 757 calls, as designed, and the original
drew the widened scene.

Batch 18 (19 functions, done for the first time as three small groups, each by a fresh worker with a short brief and only its own test
class: 18a the matrix and vector maths, 18b six GAME.BIN racer state exits, 18c the camera aspect, screen centre, preset target and
the two race framing walks): the plugin registers 331 overrides (the official pin arms the first 128; the newest 203 rows run as
original code there). None dropped. Selection lesson: the eight 18a functions turned out to be dead code (no caller of any kind, or
only a dead wrapper), so candidates are now filtered on a jal caller or an address reference (`rank_refs.py`). `CameraSetAspect` needs
no widescreen decline: mmr.widescreen only sets the host aspect, checked by `test_widescreen_changes_nothing`. Declines: PGXP on,
`ArcCos` of 0x80000000, a zero divisor in `VecDivXY` and `CameraSetAspect`, the `ProjectionSetup` declines. Test classes
`DecompBatch18a`, `DecompBatch18b`, `DecompBatch18c` (35 tests, 294 in the file); 73 spot mutations, 63 caught, 9 equivalent, 1 not
compiled; 28 mutations of the camera group are still to run. Symbol notes corrected: `GteSetRotation` takes its matrix in a2;
`MatrixMul3` reads its last column through MAC1-3, `MatrixMul2` through IR1-3; `CameraScreenCentreSet` also writes 0x800700AC /
0x800700AE and the blend slots. In game (growable-table build, 2026-12-12): 331 armed; in the demo and 16:9 races
`CameraScreenCentreSet` took about 1 300 calls, `CameraSetAspect` 2 and `State14Exit` 2, none declined.

Batch 19 (19 functions in three small groups: 19a the pad path, 19b the effect drawing, 19c ten emitter presets): the plugin registers
350 overrides (the official pin arms the first 128; the newest 222 rows run as original code there). None dropped. The emitter presets
share one shape, so one table holds the per-kind constants and one helper writes them; the adapters also set v1 and a1 because the
presets are reached through a function pointer. `SpriteDraw3D` marks the GTE itself, so callers that call it several times mark once
and hand it a logging copy with the mark and undo cleared; its early declines come before its own log, so callers undo on any 0
return. No widescreen cull site falls inside these functions. Test classes `DecompBatch19a`, `DecompBatch19b`, `DecompBatch19c` (27
tests, 321 in the file); 77 spot mutations, 75 caught, 2 equivalent. The 28 camera mutations left from batch 18 also ran: 19 caught, 1
not compiled, 6 survived (the race framing walks and the preset target blend word), so the `DecompBatch18c` cases are being widened.
Symbol note corrected: `PadAnalogToActions` clamps and negates the stick bytes when the record word +0x3C is not 0 (the note had it
reversed). In game (demo race, growable-table build, 2026-12-12): 350 armed, 9 of the 19 took real calls (`RacerRingSpritesDraw` 3
916, `ParticleClusterDraw` 2 510, `DustEffectDraw` 2 187, `HitAreaUpdate` 432, four emitter presets, `PadMapsForRace`), none declined.

Batch 20 (20 functions in three small groups: 20a the nine remaining emitter presets, 20b the race and physics helpers, 20c six
GAME.BIN power-up effect handlers): the plugin registers 370 overrides (the official pin arms the first 128; the newest 242 rows run
as original code there). None dropped. The 20a kinds clear flag bits and store the word +0x54 and the half +0x50, so they use a second
table rather than the 19c one; kind 8 branches on (count & 0xF00) == 0x200 and has its own C. The effect handlers are reached only
through the effect tables by jalr and their callers read no register afterwards. Test classes `DecompBatch20a`, `DecompBatch20b`,
`DecompBatch20c` (40 tests, 362 in the file); 85 spot mutations, 82 caught, 3 equivalent. Symbol notes corrected: `AnimInit` sets bit
1 of +0x38 and loads track 0 when the model has tracks (the note had it the other way); `EmitterKind8Preset` only reads bits 0xF00 of
the count word. Worker trap: a recompiler draft cut with `head` hid a whole path of `AnimInit`; the brief now says to read the whole
draft. In game (demo race, growable-table build, 2026-12-12): 370 armed, 4 of the 20 took real calls (`BspNodeEdge` 51 706,
`RacerAiSpeedZone` 3 068, `AnimInit` 9, `AiLevelFromCircuit` 2), none declined.

Batch 21 (18 GAME.BIN functions in three small groups: 21a six circuit object ticks and draws, 21b the attack indicators, the stun
area and the splash, 21c the fall effects and the re-entry aura): the plugin registers 388 overrides (the official pin arms the first
128; the newest 260 rows run as original code there). None dropped. All are reached through the object or effect tables, each row has
a 4-word guard and the adapters set only v0. Test trap found by 21a: a shared sprite descriptor sits in the range the test helper
`unsafe` rejects, so a first version silently skipped every overlap case; every test now asserts a minimum number of real cases. Test
classes `DecompBatch21a`, `DecompBatch21b`, `DecompBatch21c` (54 tests, 416 in the file); 87 spot mutations, 76 caught, 11 equivalent.
Symbol notes corrected: `FallEffect10Update` blinks the racer in state 17; `FallEffect13Update` moves one node; the halo sprite of
`ObjKind61Draw` / `ObjKind66Draw` comes from the word at 0x800BDDB4. In game (demo race, growable-table build, 2026-12-13): 388 armed,
4 of the 18 took real calls (`ReentryAuraEffectUpdate` 239, `AttackIndicatorAUpdate` 158, `ReentryAuraEffectStart` 4,
`AttackIndicatorAStart` 3), none declined.

Batch 22 (21 functions in three small groups: 22a and 22b sixteen GAME.BIN racer state exits, 22c the button-to-action map, the frame
delta, the VSync pad scan, the ordering-table window and the circuit cell walk): the plugin registers 409 overrides (the official pin
arms the first 128; the newest 281 rows run as original code there). None dropped. Trap: several exits return 4096 or 0 from a final
bit test, not the v0 of their last callee. `VSyncPadScan` is not an interrupt callback: 0x8004D9B8 stores its pointer and a mask and
the polling loop 0x8004D8B8 calls it by jalr and reads only v0. Test classes `DecompBatch22a`, `DecompBatch22b`, `DecompBatch22c` (40
tests, 456 in the file); 76 spot mutations, 62 caught, 13 equivalent, 1 not compiled. Symbol note corrected: `FrameDeltaTicks` is
delta * 204 >> 12, not / 20. In game (demo race, growable-table build, 2026-12-13): 409 armed, 4 of the 21 took real calls
(`PadButtonsToActions` 29 552, `SetOtWindow` 5 906, `FrameDeltaTicks` 835, `CircuitCellsAll` 581), none declined; `VecDiv` declined 18
zero divisors by design in one run (the demo race differs from run to run: `ShapePushOut` took 0 to 2 867 calls across batches 16-22).

Batch 23 (21 functions in three small groups: 23a the last eight GAME.BIN racer state exits, 23b four state enters, the state 1 update
and the type 2 race object draw, 23c three emitter presets, an emitter hook and three particle types): the plugin registers 430
overrides (the official pin arms the first 128; the newest 302 rows run as original code there). None dropped. Every racer state exit
is now in C; several share a body (State39 with State27, State44 with State30, State47 and State49 with State35, State43 with State46,
State14Enter with State15Enter). Finding: `mmr_matrix_scale_by_vec` does not decline when its local + 20 overflows; that needs sp near
0x80000000, so only `RaceObjType2Draw` guards it. Symbol notes corrected: `EmitterKind25Preset` stores the count word before the half
+0x4E = 40, which replaces its upper half; `ParticleType28Update` restarts its tween every frame while the life is <= 200. Test
classes `DecompBatch23a`, `DecompBatch23b`, `DecompBatch23c` (52 tests, 508 in the file); 78 spot mutations, 71 caught, 7 equivalent.
In game (demo race and 16:9 race, 2026-12-13): 430 armed, 6 of the 21 took real calls (`State14Enter` 189, `State1Update` 60,
`State2Enter` 4, `State49Exit` 3, `EmitterKind17Preset` 3, `EmitterKind21Preset` 1), none declined.

Batch 24 (26 functions in three small groups, all from the circuit load and unload: 24a and 24b the chunk handlers and their Clear
functions for camera zones, floor patterns, materials, markers, the racing line, pickups and the race tuning, 24c the blob and path
tables, the .TT and vehicle handlers and the object module count): the plugin registers 456 overrides (the official pin arms the first
128; the newest 328 rows run as original code there). Dropped: `ObjectRecordsSet`, which calls `ClockNow` and `MessageChannelsInit`.
The loader 0x8003C718 calls the Set handlers by jalr through the chunk table 0x800650AC and reads only v0; `CircuitUnload` calls the
Clear functions by jal. Rule applied to every load: where the original would take an address error on an unaligned lw or lh, or run
`break` on a bad count, the C declines before any store. Test classes `DecompBatch24a`, `DecompBatch24b`, `DecompBatch24c` (33 tests,
541 in the file); 89 spot mutations, 83 caught, 5 equivalent, 1 not compiled. In game (demo race and 16:9 race, 2026-12-13): 456
armed, 25 of the 26 took real calls (one per circuit load, `ChunkSetCharRecordPtr` 4), none declined; only `TtChunkHandler` was not
reached.

Batch 25 (16 functions in three small groups: 25a the seven menu screen setters, 25b the five menu item builders, 25c two pad helpers,
the GTE screen offset and the 8-bit rect to VRAM): the plugin registers 472 overrides (the official pin arms the first 128; the newest
344 rows run as original code there). Dropped: `PadMapsForMenu`, `NodeLightMaskGet`, `RacersDestroy` and `MusicVolumeSet`, which call
game functions. The menu functions are called only by jal, from 203 and 137 sites over GAME.BIN and six overlays; a liveness scan of
every site decides which registers each adapter writes (none for the item builders). Test classes `DecompBatch25a`, `DecompBatch25b`,
`DecompBatch25c` (24 tests, 565 in the file); 144 spot mutations, 139 caught, 5 equivalent. In game (demo race and 16:9 race,
2026-12-13): 472 armed, 12 of the 16 took real calls (the main menu is now built by the C: `MenuAddButton` 78, `MenuAddToggle` 58,
`MenuSetScreenCallbacks` 46; `GteSetScreenOffset` 2 597), none declined.

Batch 26 (25 functions in three small groups: 26a eleven GAME.BIN item effect callbacks, 26b the HUD clock icon, four object callbacks
and the state 0 draw, 26c eight EXE loading and race-setup helpers): the plugin registers 497 overrides (the official pin arms the
first 128; the newest 369 rows run as original code there). Five 26a functions were first dropped because they call game functions,
then done: each callee already had a C version (`ColorTweenStart`, `TweenStart16`, `HitAreaEnd`, `ObjectExpire`, `StateGet`,
`RacerControlStateLow`), and the C calls it directly as in batch 5; the worker brief now says so. Left out: `PauseMenuTitle` (its text
callees have no C) and `AttackLevelCap3`, which is not a function but a jump-table case of `RacerChargeLevelCap`. `State0Update` is
the state 0 draw handler, not an update. Test classes `DecompBatch26a`, `DecompBatch26b`, `DecompBatch26c` (50 tests, 615 in the
file); 179 spot mutations, 171 caught, 8 equivalent. In game (demo race and 16:9 race, 2026-12-13): 497 armed, 7 of the 25 took real
calls (the loading helpers and the state 0 draw), none declined; no item effect fired in the demo race.

Batch 27 (24 functions in three small groups: 27a node callbacks, the sheet tables, `ObjectRecordsSet` and two effect helpers, 27b
four particle updates, two emitter presets and two GAME.BIN effect starts, 27c the four menu backdrop movers, three helpers and a race
object hook): the plugin registers 521 overrides (the official pin arms the first 128; the newest 393 rows run as original code
there). None dropped: every callee was already in C and is called directly, `ObjectRecordsSet` included (dropped in batch 24 by
mistake). New decline kind: a record that overlaps the function's own stack frame, where the original would read its saved registers.
Symbol notes corrected: `EffectWalkMatch` stores the record, `ParticleFadeEndUpdate` tests the colour tween duration,
`RaceObjType1Slot0` is a hook word, not the create slot. Test classes `DecompBatch27a`, `DecompBatch27b`, `DecompBatch27c` (48 tests,
663 in the file); 199 spot mutations, 193 caught, 6 equivalent. In game (demo race and 16:9 race, 2026-12-13): 521 armed, 11 of the 24
took real calls (`BackdropSpriteDrift` and `BackdropSpriteWrap` 75 540, `NodeSetBiasCallback` 52 255, `BackdropKindDamp` 3 450,
`ParticleFadeEndUpdate` 997), none declined; `VecDiv` declined 7 zero divisors by design in the 16:9 run.

Batch 28 (9 functions in three groups: 28a three save and menu helpers, 28b five model, pad, code and HUD helpers, 28c
`CellPolysCollect` alone, 544 instructions): the plugin registers 530 overrides (the official pin arms the first 128; the newest 402
rows run as original code there). Left out: `PlayerCharacterOpen`, a `mod_function_entry_funcs` hook of mmr.unlocks (a function
override runs before that hook, so a row would silently disable the mod); the candidate ranking now skips those hooks. Trap: the first
`CellPolysCollect` declined every one of its 10 854 calls in game while all its tests passed. A probe on the first decline showed sp =
0x1F800128: the circuit renderer runs with its stack in the 1 KB scratchpad, and the C accepted only the 2 MB RAM. It now accepts
aligned scratchpad words (kuseg and kseg0 images), and its tests model the scratchpad as memory of its own. A function whose in-game
declines equal its calls has a check that is too strict. Test classes `DecompBatch28a`, `DecompBatch28b`, `DecompBatch28c` (49 tests,
712 in the file); 111 spot mutations, 100 caught, 11 equivalent. In game (demo race and 16:9 race, 2026-12-13): 530 armed, 5 of the 9
took real calls (`CellPolysCollect` 10 952, `CheatCodeDetector` 5 542, `HudNop` 895, `CodeJumpsRelocate` 5, `VibrationInit` 3), none
declined.

Batch 29 (three large functions, one per group: 29a `RacerProbeSegments`, 475 instructions; 29b `HudTargetMarkers`, 591; 29c
`SheetDrawSimple`, 665): the plugin registers 533 overrides (the official pin arms the first 128; the newest 405 rows run as original
code there). None dropped. The two drawing lifts accept a stack in the scratchpad from the start (the batch 28 trap). Symbol notes
decoded or corrected: the probe segment layout, the target marker sizes and conditions, and the whole sheet cell packet loop. Test
classes `DecompBatch29a`, `DecompBatch29b`, `DecompBatch29c` (48 tests, 760 in the file); 129 spot mutations, 107 caught, 17
equivalent, 1 not compiled, and 4 survivors in `HudTargetMarkers` not proven equivalent (its undo-log margin checks, probably
redundant behind its earlier checks). In game (demo race and 16:9 race, 2026-12-13): 533 armed, `RacerProbeSegments` 3 041 calls and
`HudTargetMarkers` 894, none declined; `SheetDrawSimple` was not reached in either race.

Batch 30 (3 functions in three groups: 30a `TournselConfirmIconsDraw`, 30b `SheetDrawCells`, 1 099 instructions, 30c `MeshDraw`, 1
263): the plugin registers 536 overrides (the official pin arms the first 128; the newest 408 rows run as original code there). 30a
opens the other overlays: a row outside GAME.BIN carries a guard checked against all nine overlay images (`OverrideTable.test_table`
skips the rows listed in `B30_OVERLAY_ROWS`, whose own class checks them). Dropped in 30a: `ResultsDraw`, `ResultsUpdate` and
`TrackselTitleBannerDraw` (menu, overlay and text callees have no C), `StrOpen` and `StrVlcAll` (CD and MDEC). Trap:
`draft_from_generated.sh` picks the EXE function at an overlay address; use `mips.py --overlay`. Three reachable `SheetDrawCells`
mutations survived the first worker; a second worker caught them with fixed-seed worlds and a direct test of the R3000 `div` helper.
`MeshDraw` kind 5 reads its bias at 88(s0) where the others read 88(sp), a slip of the original kept as is. Test classes
`DecompBatch30a`, `DecompBatch30b`, `DecompBatch30c` (67 tests, 827 in the file); 257 spot mutations, 215 caught, 42 equivalent. In
game (2026-12-13): the demo race ran `MeshDraw` 50 549 times and `SheetDrawCells` 2 094 times with no decline, and a mid-race
screenshot renders normally; in 16:9 both decline while the cull is engaged, by design.

Batch 31 (5 functions in three groups, the callers of the batch 28-30 draws: 31a `SheetDrawView` and `ProfileApplyFeatures`, 31b
`CircuitBlockDraw` and `ObjectModulesHook`, 31c `NodeDraw`): the plugin registers 541 overrides (the official pin arms the first 128;
the newest 413 rows run as original code there). Dropped: `AiOffsetsBuild`, whose entry hoists into a body of about 100 instructions
that calls `BiosRand` (a rand call cannot be undone after a decline), and `RacerSetSpeedFactors`, its caller. Fix: the 29c, 30b and
30c adapters used the GTE hooks without setting `g_b10_cpu = cpu`; they worked only because another adapter had set it first, and now
set it themselves. Test classes `DecompBatch31a`, `DecompBatch31b`, `DecompBatch31c` (64 tests, 891 in the file); 104 spot mutations
run, 76 caught, 23 equivalent, 5 not proven equivalent (two t9 cases no clamped footprint reaches, a gp reload, an undo-log bound
masked by a halfword store), and 7 not run. In game (demo race and 16:9 race, 2026-12-13): 541 armed, 4 of the 5 took real calls
(`NodeDraw` 68 657, `CircuitBlockDraw` 7 391, `SheetDrawView` 2 118, `ObjectModulesHook` 1), none declined in the demo race, and a
mid-race screenshot renders normally; in 16:9 the drawing ones decline while the cull is engaged, by design.

Batch 32 (2 functions, the two draw passes above the batch 31 callers: 32a `SheetsDraw` and `CircuitDrawVisible`): the plugin
registers 543 overrides (the official pin arms the first 128; the newest 415 rows run as original code there). Both call the C
versions of their callees directly and share one GTE mark and undo. Test class `DecompBatch32a` (25 tests, 916 in the file); 42 spot
mutations run, 38 caught, 4 equivalent (a redundant stack check, a redundant GTE mark, a depth that is never 0 after its replacement,
an unused RTPS opcode bit); two of the catches need overlapping records, the only way a listed flag can hold something other than 0 or
1. Known gap left as is: the batch 22 `CircuitCellsAll` reads its cell list without a RAM check, which real block records never need.
In game (demo race and 16:9 race, 2026-12-14): 543 armed, both took real calls (894 each in the demo race, none declined), and a
mid-race screenshot renders normally; in 16:9 `SheetsDraw` declines while the cull is engaged, by design. With these the directly
convertible candidates are used up: the rest wait on callees with no C version, touch the CD hardware, or call `BiosRand`.

Batch 33 (8 functions, the first ones unlocked by computing FixMul inline: `FixMul` itself stays a mod hook with no row, and the C
runs the same fx12 product with `fixmul()`, declining wherever the first argument comes from data and equals 6021, the gravity mod's
marker; 34 candidates had FixMul as their only missing callee): 33a `RacerSizeSet`, `EaseCurve`, `RaceSettingsFeatureScale`,
`RacerGravity`; 33b `CameraPresetSetTarget`, `RacerSetPosition`; 33c `CameraPoseBuild`, `RacerCountdownRev`. The plugin registers 551
overrides (the official pin arms the first 128; the newest 423 rows run as original code there). `RacerGravity` is only partly in C:
its early returns are, while its gravity path is FixMul(6021) and always declines to the original. Test classes `DecompBatch33a` (14
tests), `DecompBatch33b` (17) and `DecompBatch33c` (28), 975 in the file. Mutations: 33a 71 run, 67 caught, 4 equivalent; 33b 42 run,
37 caught, 5 equivalent (an alignment the frame base already gives, a mask the reader repeats, a re-read of an unchanged word, a
reordered read of a word no store touches, one no-op); 33c 18 spot mutations run, 15 caught, 3 equivalent (two overlap ranges the next
range covers, an angle boundary that sets nothing). In game (demo race and 16:9 race, 2026-12-16): 551 armed, all eight took real
calls (from 1 for RaceSettingsFeatureScale to 4241 for RacerSetPosition in the demo race), only RacerGravity declined (its gravity
path, by design), and a mid-race screenshot renders normally.

Batch 34 (6 functions, more FixMul-only candidates): 34a `PathYawPitchGet`, `PathMarkValuesGet`, `ZoneFormationPoint`; 34b
`LoadProgress`, `TransitionBarsDraw`, `RacerYawSpinStep`. The plugin registers 557 overrides (the official pin arms the first 128; the
newest 429 rows run as original code there). `TransitionBarsDraw` takes no argument (the old note said it took the progress), and
`RacerYawSpinStep` has no caller anywhere, so it is in C but never runs. Test classes `DecompBatch34a` (23 tests) and `DecompBatch34b`
(21), 1022 tests in the file. Mutations: 34a 41 run, 39 caught (3 after new tests), 2 equivalent; 34b 55 run, 46 caught (2 after a new
test and a re-run), 8 equivalent, 1 that did not compile. In the demo race 3 of the 6 run: `ZoneFormationPoint`, `LoadProgress` and
`TransitionBarsDraw`; the two path functions belong to path followers that the demo course does not use, and `RacerYawSpinStep` has no
caller.

Batch 35 (5 functions, more FixMul-only candidates): 35a `ArcFlightInit`, `ObjKind44SlotDraw`; 35b `DustEffectStart`,
`EffectDiscDraw`, `SplashEffectDraw`. `SwayApplyBody` was on the list but is the body half of `SwayApply` (C since batch 13), listed
in `tools/re/nonfunc.toml`: candidate lists must leave out the non-functions. The plugin registers 562 overrides (the official pin
arms the first 128; the newest 434 rows run as original code there). `EffectDiscDraw` and `SplashEffectDraw` take the effect in a1,
not a0. Test classes `DecompBatch35a` (18 tests) and `DecompBatch35b` (14), 1054 tests in the file. Mutations: 35a 83 run, 75 caught
(5 after new tests), 8 equivalent; 35b 40 run, 33 caught, 5 equivalent, 2 defensive log-room guards no test can observe.
DustEffectStart runs live in the demo race (88 calls); the other four did not come up in the demo.

Batch 36 (6 functions, more FixMul-only candidates): 36a `ReentryAuraEffectDraw`, `RacerGaugeRingDraw`, `AttackIndicatorADraw`; 36b
`RacersSortByDistanceFrom`, `AttackTargets`, `ObjKind8Tick`. The 36b functions call their callees' C directly (Atan2, ModelKeyBlendAt,
PathAdvance, PathYawGet, SwayApply, the InstanceSet helpers), with the undo entries kept across callees that reset the log. The plugin
registers 568 overrides (the official pin arms the first 128; the newest 440 rows run as original code there). Test classes
`DecompBatch36a` (18 tests) and `DecompBatch36b` (24), 1096 tests in the file. Mutations: 36a 105 run, 87 caught (5 after new tests or
a compiling variant), 16 equivalent, 2 defensive log-room margins no test can observe; 36b 112 run, 106 caught (10 after new tests), 6
equivalent. ReentryAuraEffectDraw and AttackIndicatorADraw run live in the 16:9 race (239 and 76 calls); the other four did not come
up in the races.

Batch 37 (6 functions, the larger FixMul-only candidates): 37a `AttackIndicatorBDraw`, `Effect64Draw`, `Effect67Draw`; 37b
`Effect5Draw`, `SegmentVsBox`, `PickupsDraw`. The three 37b functions are lifted mechanically, one C statement per instruction, each
with its address, and are not yet rewritten in readable form. Both groups keep their own longer undo log, because their batches store
more than the shared one holds. The plugin registers 574 overrides (the official pin arms the first 128; the newest 446 rows run as
original code there). Test classes `DecompBatch37a` (24 tests) and `DecompBatch37b` (24), 1144 tests in the file. Mutations: 37a 207
run, 175 caught (11 after new tests or a compiling variant), 24 equivalent, 8 safety margins (undo log room, distance to the frame) no
test can observe; 37b 127 run, 108 caught, 19 equivalent. PickupsDraw runs live in the demo race (664 calls) and the 16:9 race (324);
the other five did not come up in the races.

Batch 38 (6 functions, the last ones ready without a new method): 38a `RacerMoveRel`, `PadMapsForMenu`, `TransitionDraw`; 38b
`CameraPathObjectPlace`, `ObjKind44Reset`, `ObjKind44Draw`. Left out because a callee has no C version: `NodeLightMaskGet`,
`MusicVolumeSet`, `TrackselTitleBannerDraw`, `ResultsUpdate`, `ResultsDraw`; `AttackLevelCap3` is a case of a jump table already in C;
`PlayerCharacterOpen` stays with the package mmr.unlocks, which replaces it. The plugin registers 580 overrides (the official pin arms
the first 128; the newest 452 rows run as original code there). Test classes `DecompBatch38a` (10 tests) and `DecompBatch38b` (21),
1175 in the file. Mutations: 38a 25 run, 21 caught, 4 equivalent; 38b 36 run, 33 caught, 3 equivalent. Demo and 16:9 races:
`TransitionDraw` ran (4904 / 3622 calls, no decline), the other five were not reached.

Batch 39 (55 functions, the first whose C calls original code through `MmrCalls`): 4 example functions (`RandSigned`, `RacerSoundAt`,
`RacerSoundAtLow`, `RacerLoopSoundStart`); 39a the 31 player state Enter handlers, one body and a table; 39b 20 particle start hooks.
The plugin registers 635 overrides (the official pin arms the first 128; the newest 507 rows run as original code there). Test classes
`DecompBatch39` (5 tests), `DecompBatch39a` (5) and `DecompBatch39b` (6), 1191 in the file. Mutations: 39 21 run, all caught; 39a 75
run, 73 caught, 2 equivalent; 39b 69 run, 68 caught, 1 equivalent. In the two demo races all 635 rows are armed; RandSigned runs 1806
/ 1668 times, RacerLoopSoundStart 9 / 9, particle types 1, 4, 15 and 18 and State27Enter also run, no decline; the other 48 were not
reached.

Batch 40 (74 functions, all with callees run through `MmrCalls`): 40a 19 particle update hooks, 4 pause menu sounds, 5 power-up start
functions and 11 race object hooks; 40b the circuit object kinds with `ObjectAlloc`. The plugin registers 709 overrides (the official
pin arms the first 128; the newest 581 rows run as original code there). Test classes `DecompBatch40a` (10 tests) and `DecompBatch40b`
(8), 1209 in the file. Mutations: 40a 82 run, all caught; 40b 78 run, 74 caught, 4 equivalent. In the two demo races all 709 rows are
armed; particle update types 1 and 4 run 969 / 642 and 506 / 464 times, ObjectAlloc 6 / 6, ObjTypeCallC and the three functions of
kind 50 also run, no decline; the other 67 were not reached.

Batch 41 (73 functions, all with callees run through `MmrCalls`): 41a 36 racer effect hooks behind one table; 41b 26 player state
handlers, the camera path object and 9 circuit object ticks. The plugin registers 782 overrides (the official pin arms the first 128;
the newest 654 rows run as original code there). Test classes `DecompBatch41a` (6 tests) and `DecompBatch41b` (5), 1220 in the file.
Mutations: 41a 75 run, 70 caught, 5 equivalent; 41b 64 run, 63 caught, 1 equivalent. In the two demo races all 782 rows are armed and
13 of the 73 are reached (states 0, 2, 4 to 6 and 9, the stun effect, the camera path).

Batch 42 (76 functions, all with callees run through `MmrCalls`): 42a 39 EXE functions of the object, model, node, effect and particle
layer; 42b 37 sound voice, racing line and race flow functions. The plugin registers 858 overrides (the official pin arms the first
128; the newest 730 rows run as original code there). Test classes `DecompBatch42a` (6 tests) and `DecompBatch42b` (4), 1230 in the
file. Mutations: 42a 75 run, 74 caught, 1 equivalent; 42b 84 run, 83 caught, 1 equivalent. The review found one wrong read width
(State2TargetPanel compares the whole word 0x80069910, the C read its low half): the test only filled the low half, so every batch is
now also checked for reads whose width differs from the original. Live check: demo races in 4:3 and 16:9 normal, 55 of the 76
functions reached, none of them declined a call.

Batch 43 (66 functions, all with callees run through `MmrCalls`): 43a 35 GAME.BIN functions of the racer physics, AI, start boost,
wake trails, race flow, ghosts and circuit objects; 43b 31 race HUD, panel and pause drawing functions with their EXE helpers. The
plugin registers 924 overrides (the official pin arms the first 128; the newest 796 rows run as original code there). Test classes
`DecompBatch43a` (10 tests) and `DecompBatch43b` (4), 1246 tests in the file. Mutations: 43a 74 run, 71 caught, 3 equivalent; 43b 78
run, 76 caught, 2 equivalent. Five functions stay in MIPS because they wait for a frame: ObjCreateKind11, ResultsRowUpdate,
ResultsRowDraw, State1Enter and State56Update; five others were put off (RacerProgressUpdate, GhostLapDone, PadMainModeSet,
PlayerPadMainModeSet, MusicPlayForCircuit). VSync(-1), which the CD and GPU polling loops call, only reads a counter and is not such a
wait. Offline tests do not see the plugin adapter: the first version of this batch passed them all and crashed the demo race. The GTE
writes go through a CPU pointer that was still empty when GteSetZAverage, the first C function at boot, ran, so ZSF3 stayed at 341
instead of 1365 and Sprite3DEnd linked near effects before the ordering table, over the primitive buffer pointers. Every adapter that
reaches the GTE now sets the pointer first (test class DecompGteCpuPointer), and without it the original code runs.

Batch 44 (42 functions, all with callees run through `MmrCalls`): 44a 21 functions of model and circuit loading, CD and XA commands,
sound setup and per-frame panning, SPU heap, path cache, clocks and memory card start; 44b 21 functions of menu screens, video setup,
draw areas, VRAM palettes, ghost lap end, transition start and race progress. The plugin registers 966 overrides (the official pin
arms the first 128; the newest 838 rows run as original code there). Test classes `DecompBatch44a` and `DecompBatch44b`, 1254 tests in
the file. Mutations: 44a 78 run, 77 caught, 1 equivalent; 44b 83 run, 80 caught, 3 equivalent. Twelve functions of the CD group stay
in MIPS because the CD interrupt callback MungCdCompleteCallback reaches them: CdCommandStart, CdPositionCheck, MungStreamBegin,
XaStart, CdTask4Start, MungTaskStart, XaStop, CdVolumeSet, HeapRealloc, SpuSetTransferStartAddr, CdGetSector and SpuWrite.
StateMachineTick 0x80052D04 was written, tested and taken out: it calls the state handlers through the state table, and State1Enter
waits for a frame (CdWaitIdle). A scan that follows only direct calls does not see such a wait, so the targets of every jalr are
checked too. In the demo races 35 of the 42 run live; the end images are normal in 4:3 and 16:9. 34
functions of earlier batches ran live for the first time in the same races.

Batch 45 (123 functions, all with callees run through `MmrCalls`): 45a 57 small functions of the pads, menus, memory card start,
session progress, pause screens, sound voices and loading; 45b 66 small functions of the objects, effects, camera presets, models,
race frame, attacks, code modules, physics helpers and draw list. The plugin registers 1089 overrides (the official pin arms the first
128; the newest 961 rows run as original code there). Test classes `DecompBatch45a` and `DecompBatch45b`, 1269 tests in the file.
Mutations: 45a 80 run, 78 caught, 2 equivalent; 45b 88 run, 82 caught, 6 equivalent. Five functions stay in MIPS: MemCardStop (its
loop waits for the card interrupt), MemCardEventToResult and SpuSetTransferMode (also run from an interrupt callback), BiosRand (a
jump into the BIOS) and GteScreenOffsetShift (reads GTE control registers, never called); AttackLevelCap3 is a jump-table case of
RacerChargeLevelCap, not a function. The targets of every jalr that can be read from the images were scanned for frame waits; the
callbacks of the attack modules loaded from the disc were not. In the demo races (4:3 and 16:9) 43 of the 123 ran live; the pause
screens, the card data commands, the camera presets and the sound voice functions did not.

Batch 46 (43 functions of 24 to 179 instructions, all with callees run through `MmrCalls`): 46a 21 functions of the pads, menus, pause
screens, progress, HUD, sound and loading; 46b 22 functions of the race objects, fall effects, item spawner, models, tweens, camera
path, sparks and point-win banner. The plugin registers 1132 overrides (the official pin arms the first 128; the newest 1004 rows run
as original code there). Test classes `DecompBatch46a` and `DecompBatch46b`, 1283 tests in the file. Mutations: 46a 70 run, 69 caught,
1 equivalent; 46b 168 run, 161 caught, 6 equivalent, 1 decline limit (4096 item spots) not pinned. Six functions stay in MIPS:
ResultsRowDraw (RaceDraw reaches StateMachineDrawAll, whose table word of state 56 waits in OverlayAdvance), MemCardSync (its loop
waits for the card interrupt), MemCardOpen and MemCardGetDirentry (retry loops around it), PadMainModeSet and PlayerPadMainModeSet
(poll the pad state); E_8002C3F4 is a jump-table case of CdModeSet, not a function. The pointer calls the batch reaches were listed:
the hooks of ObjCreateKind11 and the two chunk handlers of MngUnpack do not wait. In game: 1132 armed, 466 live in the demo race and
472 in the 16:9 race; 15 functions of this batch ran, none declined.

Batch 47 (39 functions of 116 to 254 instructions, all with callees run through `MmrCalls`): 47a 19 functions of the state machine,
finish states, race view, pause, result panel, pads, unlocks and loading; 47b 20 functions of the heap, particles, tweens, effects,
attacks, collision, camera zones, sound and video mode. The plugin registers 1171 overrides (the official pin arms the first 128; the
newest 1043 rows run as original code there). Test classes `DecompBatch47a` and `DecompBatch47b`, 1291 tests in the file. Mutations:
47a 70 run, 61 caught, 9 equivalent; 47b 72 run, 70 caught, 2 equivalent. The pointer calls the batch reaches were listed and none
waits for a frame: the exit handlers (row word +12) of every state table that StateMachineApply is given (race, main loop, FRONTEND,
INTRO, PRERACE), the use functions of the five power-ups, the particle hooks 0x8006868C and the menu hooks of PauseMenuBuild. The
attack hooks of the character modules, loaded at run time, were not listed. In game: 1171 armed, 527 live in the demo race and 445 in
the 16:9 race; 19 functions of this batch ran, none declined.

Batch 48 (35 functions of 165 to 520 instructions, all with callees run through `MmrCalls`): 48a 12 race start,
racer creation and update, AI, triggers, pads, ghost, elimination and state entry functions; 48b 7 scene node, light, ring, wake
trail, slow effect and trigger volume functions; 48c 9 particle type, wake trail, attack release, power-up, float effect and camera
functions; 48d 7 camera, race setup, text, palette, winner banner, racer orientation and turning functions. The plugin registers 1206
overrides (the official pin arms the first 128; the newest 1078 rows run as original code there). Test classes `DecompBatch48a`,
`DecompBatch48b`, `DecompBatch48c`, `DecompBatch48d`, 1313 tests in the file. Mutations: 266 (72 + 56 + 66 + 72), 253 caught, 13
equivalent. EffectUpdate 0x800308B8 stays in MIPS: it calls through per-set update tables that are partly inside the attack modules,
and those handlers are not listed yet. In the demo and 16:9 races 22 of the 35 run, none declines a call.

Batch 49 (8 functions of 524 to 758 instructions, the longest so far, all with callees run through `MmrCalls`): 49a 5 racer collision,
2D BSP walk, model tilt and rider animation functions; 49b 3 pad vibration, menu backdrop and racer item functions. The plugin
registers 1214 overrides (the official pin arms the first 128; the newest 1086 rows run as original code there). Test classes
`DecompBatch49a`, `DecompBatch49b`, 1327 tests in the file. Mutations: 139 (77 + 62), 133 caught, 6 equivalent. Three more were
studied and stay in MIPS: PauseMenuBuild 0x8009CC74 and PlayerPadMainModeSet 0x8002E4D0 (both reach PadMainModeSet, which polls the
pad state until it settles) and MenuInput 0x8006170C (the item and screen callbacks of the menu overlays reach OverlayRequest or
CdWaitIdle, which wait for frames). In the demo and 16:9 races all 8 run, none declines a call.

Batch 50 (6 functions of 318 to 1208 instructions, the longest so far, all with callees run through `MmrCalls`): 50a 3 racer motion,
racer speed and display setting functions; 50b 3 particle emitter, second bonus and lightning arc functions. The plugin registers 1220
overrides (the official pin arms the first 128; the newest 1092 rows run as original code there). Test classes `DecompBatch50a`,
`DecompBatch50b`, 1340 tests in the file. Mutations: 204 (98 + 106), 199 caught by the tests, 5 equivalent or not distinguishable on
arm64. In the demo races (4:3 and 16:9) four of the six ran and none declined; PowerUp2EffectUpdate and Effect36Draw were not reached.

Batch 51 (4 functions of 177 to 4740 instructions, RacerVsVolumes being the longest of the game, with callees run through `MmrCalls`):
51a 1 racer against scenery and moving objects function; 51b 3 effect update and SPU heap functions. The plugin registers 1224
overrides (the official pin arms the first 128; the newest 1096 rows run as original code there). Test classes `DecompBatch51a`,
`DecompBatch51b`, 1340 tests in the file. Mutations: 149 (51a 72, 51b 77), 146 caught, 3 equivalent. In the demo races (4:3 and 16:9)
all four run in C, no call handed back to the original; the 51a function runs about 3000 times per race. Reading it corrected the
meaning of the contact kind +0x210 (racer-physics.md section 8).

Batch 52 (53 functions, the first of the main menu overlay FRONTEND.BIN; each row carries a four-word guard, so it only answers while
that overlay is loaded; callees run through `MmrCalls`): 52a 22 main menu drawing and menu sound functions; 52b 31 option row, option
screen and backup / restore callbacks. The plugin registers 1277 overrides (the official pin arms the first 128; the newest 1149 rows
run as original code there). Test classes `DecompBatch52a`, `DecompBatch52b`, 1411 tests in the file. Mutations: 165 (52a 89, 52b 76),
163 caught, 2 equivalent. In game, five scripted routes through the menus (options, player stats, load game and memoirs, time trial, a
finished challenge race with results and save) ran 45 of the 53, and 114 functions of older batches that the two races never reach:
788 live.

Batch 53 (33 more functions of the main menu overlay FRONTEND.BIN; callees run through `MmrCalls`; the functions that wait for the
card, or that its interrupt calls, stay original): 53a 15 main menu screen builders and card / record screen callbacks; 53b 18 drawing
of the card prompts, load and stats rows, time trial records and 1P progress. The plugin registers 1310 overrides (the official pin
arms the first 128; the newest 1182 rows run as original code there). Test classes `DecompBatch53a`, `DecompBatch53b`, 1451 tests in
the file. Mutations: 53a 61, 59 caught, 2 equivalent; 53b 107, 105 caught, 1 hangs the test (counted as caught), 1 equivalent. In
game: demo race 4:3 and 16:9 and five menu routes on 2026-12-25, no crash, 26 of the 33 ran.

Batch 54 (28 functions of three small overlays; callees run through `MmrCalls`; the functions that wait for the film decoder or the CD
stay original): INTRO.BIN 8 intro state ticks and the helpers of the film player; SCRIPT.BIN 9 ending state ticks and the same film
helpers; MEMOIRS.BIN 11 memoirs screen: word wrap, pages, letters, portraits, input and setup. The plugin registers 1338 overrides.
Test classes `DecompBatch54a`, `DecompBatch54b`, 1468 tests in the file. Mutations: 162 mutants, 161 caught, one equivalent. In the
game: demo race, 16:9 race and five menu routes without a crash; 15 of the 28 ran, the other 13 (ending text and films, memoir
entries) are listed in `decomp/tested-only.md`.


Batch 55 (35 functions of two overlays; callees run through `MmrCalls`): RESULTS.BIN 20 results screen; TOURNSEL.BIN 15 tournament
screen. The plugin registers 1373 overrides. Test classes `DecompBatch55a`, `DecompBatch55b`, 1507 tests in the file. Mutations: 152,
149 caught, 3 equivalent. In the game (run with batch 56): 11 of the 20 results functions ran in the challenge route; the tournament
screen is on no recorded route yet, so its 15 are only tested (`decomp/tested-only.md`).

Batch 56 (38 functions of PRERACE.BIN, 37 of them registered; callees run through `MmrCalls`): 56a states, texts, voices and placing;
56b scenery. The framework holds one C function per guest address and RESULTS.BIN is loaded at the same place: `PreraceVoice1`
(0x800C2E44) has the address of `ResultsTeamRowDraw`, so its C is written and tested but not registered. A second row at one address
stops the whole package when it is switched on. The plugin registers 1410 overrides. Test classes `DecompBatch56a`, `DecompBatch56b`,
1549 tests in the file. Mutations: 170, 167 caught, 3 equivalent. In the game: demo race, 16:9 race and five menu routes without a
crash; 32 of the 37 ran.

Batch 57 (8 functions of PRERACE.BIN; callees run through `MmrCalls`): 57a racers, 57b camera flights. The plugin registers 1418
overrides. Test classes `DecompBatch57a`, `DecompBatch57b`, 1565 tests in the file. Mutations: 176, 173 caught, 3 equivalent. In the
game: demo race, 16:9 race and five menu routes without a crash; all 8 ran.

Batch 58 (28 functions of CHARSEL.BIN; callees run through `MmrCalls`): 58a scenery and grid, 58b banners, badges, cursors and
prompts. The plugin registers 1446 overrides. Test classes `DecompBatch58a`, `DecompBatch58b`, 1597 tests in the file. Mutations: 143,
139 caught, 2 did not compile, 2 make no difference for the 8 players there are. In the game: demo race, 16:9 race and five menu
routes without a crash; 24 of the 28 ran there, the four of the team screen in the team route below.

Batch 59 (11 functions of CHARSEL.BIN; callees run through `MmrCalls`): 59a joining, splitting a controller, ids and player updates,
59b step back, quit, another player, split and time trial prompts. The plugin registers 1457 overrides. Test classes `DecompBatch59a`,
`DecompBatch59b`, 1612 tests in the file. Mutations: 121 tried, 112 caught at once, 3 change nothing; cases for the other 6 come with
batch 60. In the game: 6 of the 11 run on the recorded menu routes; the team, split, step back and quit prompts have not been reached
yet.

Batch 60 (32 functions of TRACKSEL.BIN; callees run through `MmrCalls`): 60a bars, icons and small cells of the track screen, 60b its
cursor, panels, ids and sounds. The plugin registers 1489 overrides. Test classes `DecompBatch60a`, `DecompBatch60b`, 1648 tests in
the file. Mutations: 134 tried, 129 caught at once, 3 change nothing, 2 caught by the two cases added afterwards. In the game: 27 of
the 32 run on the recorded menu routes; two sounds, the empty function, the character check and the way into the tournament screen
have not been reached yet.

Batch 61 (19 functions of TRACKSEL.BIN; callees run through `MmrCalls`): 61a grid cells, tournament cells, links and glow of the track
screen, 61b its panels, digits and pictures. The picture decoder is C, its step that waits for the MDEC interrupt stays original. The
plugin registers 1508 overrides. Test classes `DecompBatch61a`, `DecompBatch61b`, 1672 tests in the file. Mutations: 158 tried, 148
caught, 10 change nothing. In the game: 11 of the 19 run on the recorded menu routes; the tournament entry and list, the unlock
picture and header, the digits and frame of the results, and the change of character have not been reached yet.

Batch 62 (6 large functions of TRACKSEL.BIN; callees run through `MmrCalls`): 62a the result screen, the challenge result and the
level-up banner, 62b the building of the screens, the unlock text and the circuit outline. The plugin registers 1514 overrides. Test
classes `DecompBatch62a`, `DecompBatch62b`, 1684 tests in the file. Mutations: 171 tried, 170 caught, 1 changes nothing. In the game:
In the menu routes 5 of the 6 run (UnlockAnnounceDraw does not), none declines a call.

Batch 63 (10 functions, the last free ones of the menus; callees run through `MmrCalls`): 63a panel, commit, team ranking and row
slots of RESULTS.BIN, 63b side circuit and challenge grid of TRACKSEL.BIN, 63c two menu sounds, the picture decoder and the progress
screen of TOURNSEL.BIN. The plugin registers 1524 overrides. Test classes `DecompBatch63a`, `DecompBatch63b`, `DecompBatch63c`, 1703
tests in the file. Mutations: 233 tried, 229 caught, 4 change nothing. In the game: 5 of the 10 run on the recorded menu routes
(panel, commit and row slots of the results, side circuit, challenge grid); the team ranking and the four of the tournament screen
have not been reached yet.

Batch 64 (38 functions): what was left of the smallest ones. They return at once, or store one value and return. All 38 go through one
entry, `mmr_b64a_run`. They were written by a script from a table; each guard holds the whole body, so whatever code it accepts does
the same thing, and a test proves that it refuses a different function at the same address. When a text quotes the count, it says that
38 of the functions are of this kind. The plugin registers 1562 overrides. Test class `DecompBatch64a`, 1706 tests in the file.
Mutations: 24 of 24 caught. In the game: 5 of the 38 run on the recorded races and menu routes; the others belong to screens and
objects not reached yet, or nothing calls them. The functions that stay in their original form are listed with their reasons in
`docs/agent/decomp/stays-original.md`.

Batch 65 (6 functions, the last ones that do not wait for a frame, the disc or a pad; callees run through `MmrCalls`): 65a menu
sparkles (FRONTEND.BIN), CdStreamStop and GteScreenOffsetShift (EXE), 65b RacerReset (EXE), RaceViewCamera and RacerHumanControl
(GAME.BIN). The mods for race settings and camera change memory that this C reads at the same points as the original. The plugin
registers 1568 overrides. Test classes `DecompBatch65a`, `DecompBatch65b`, 1714 tests in the file. Mutations: 118 tried, 113 caught, 5
change nothing. In the game: 5 of the 6 run in races and menus, none declines a call; nothing calls GteScreenOffsetShift.

Batch 66 (6 functions, the first ones that wait): FramePeriodSet, CdWaitIdle, PadMainModeSet and PlayerPadMainModeSet (EXE),
FrontendEnter and FrontendState0Tick (FRONTEND.BIN). The wait itself stays inside the original VSync, reached through `MmrCalls`; the
C repeats the original's test around it. This replaces the older rule that a function which waits for a frame, the disc or the pad
stays original: the older batches above still name it as their reason. A save state asked for during such a wait is made when the
function returns. The plugin registers 1574 overrides. Test class `DecompBatch66a`, 1721 tests in the file. Mutations: 61 tried, all
caught. In the game: all 6 run in races and menus, none declines a call; save states asked for during loading are made and load.

Batch 67 (16 functions that wait): the memory card functions of the main menu (CardSyncResult, CardCheck, SaveLoad, SaveWriteNew,
SaveWrite, CardFormatSlot, CardSlotPoll, CardBootProbe; FRONTEND.BIN) and the screen before the race (PreraceLoadCharacterSet,
PreraceInit, PreraceState0, 1, 2 and 6, PreraceUpdate, PreraceDraw; PRERACE.BIN). The waits stay inside MemCardSync, CdWaitIdle and
OverlayAdvance. `mmr_fall_effect8_end` (batch 6) now also handles a null racer, the only value the game gives it. The plugin registers
1590 overrides. Test classes `DecompBatch67a` and `DecompBatch67b`, 1739 tests in the file. Mutations: 138 tried, all caught. In the
game: all 16 run in races, menu routes and the memory card route, none declines a call.

Batch 68 (15 functions of FRONTEND.BIN): the rest of the memory card screens (CardSavePromptYes, CardLoadOneStart, CardLoadAllStart,
LoadGameScreenLeave, OverwritePromptDraw, CardSaveWorker, CardLoadWorker) and the frame of the main menu (FrontendOpenMemoirs,
FrontendPlayShowreel, FrontendState0Draw, FrontendDraw, FrontendOverlayTick, FrontendOverlayApply, FrontendStartMode, FrontendUpdate).
The waits stay inside the original callees. The plugin registers 1605 overrides. Test classes `DecompBatch68a` and `DecompBatch68b`,
1752 tests in the file. Mutations: 147 tried, 146 caught, 1 without effect. In the game: all 15 run in races, menu routes, the memory
card routes and the film from the options, none declines a call.

Batch 69 (16 functions): the leave, confirm and frame functions of three menu screens. TRACKSEL.BIN: TrackselExit,
TrackselConfirmCircuit, TrackselPanelConfirm, TrackselUnlockAnnounce, TrackselGridInputCb, TrackselInit, TrackselUpdate, TrackselDraw.
TOURNSEL.BIN: TournselExit, TournselContinue, TournselInit, TournselUpdate. CHARSEL.BIN: CharselLeave, CharselInit, CharselDraw,
CharselUpdate. The waits stay inside the original callees. The plugin registers 1621 overrides. Test classes `DecompBatch69a` and
`DecompBatch69b`, 1768 tests in the file. Mutations: 171 tried, 168 caught, 3 without effect. In the game: the demo race, a 16:9 race,
five menu routes, a tournament for two and the character screen left backwards: no crash, no call declined; 15 of the 16 functions
ran, CharselLeave has not been seen running.

Batch 70 (20 functions): the film player, the memoirs and the results screen. INTRO.BIN: IntroState4Leave, IntroState4Draw, IntroDraw,
IntroUpdate, IntroState2CodemastersLogo, IntroState3IntroMovie, StrPlay, StrOpen. SCRIPT.BIN: ScriptState3Return, ScriptDraw,
ScriptUpdate, ScriptState2Tick, ScriptStrOpen. MEMOIRS.BIN: MemoirsExit, MemoirsSelect, MemoirsFrame, MemoirsUpdate. RESULTS.BIN:
ResultsLeave, ResultsDraw, ResultsUpdate. The waits stay inside the original callees. The plugin registers 1641 overrides. Test
classes `DecompBatch70a` and `DecompBatch70b`, 1782 tests in the file. Mutations: 151 tried, 147 caught, 4 without effect. In the
game: the demo race, a 16:9 race and eight menu routes, among them the show reel, an ending film and the memoirs left with EXIT: no
crash, no call declined; all 20 functions ran.

Batch 71 (19 functions): the frame functions of the race, the boot and the frame flip. GAME.BIN: RacerPlaceOnTrack, State1Enter,
State56Enter, State56Update, RaceSceneBuild, PauseMenuBuild, RaceUpdate, RaceDraw. EXE: ResultsRowUpdate, ResultsRowDraw,
OverlayRequest, ScriptRequest, BootStateTick, OverlayAdvance, FrameFlip, CdDirectoryScan, CdPathCacheBuild, CdBoot, EngineBoot. `main`
and `GameLoop` stay original: they hold the main loop and never return. The plugin registers 1660 overrides. Test classes
`DecompBatch71a` and `DecompBatch71b`, 1802 tests in the file. Mutations: 149 tried, 147 caught, 2 without effect. In the game: the
demo race, a 16:9 race and eleven menu routes, among them the pause menu, a restarted race, a tournament for two and the films: no
crash, no call declined; all 19 functions ran. The pace of the pictures is the same with and without the C (501 flips in 1001 and 1002
picture periods of a race, none late).

Batch 72 (34 functions): the functions left out until now because they run from an interrupt, wait for one, share their address with
another screen's function, or are empty: ResultsMenuNoop, PreraceDrawNone, PreraceVoice1, TrackselGameOverDraw, TrackselRoundInfoDraw,
DecDCTinCallback, TrackselPortraitGrey, TrackselPadPortLabelDraw, TrackselMdecDecodeStep, TournselMdecDecodeStep, StrTick,
ScriptStrTick, StrOutDmaDone, StrOutDmaDoneFlip, ScriptStrOutDmaDone, ScriptStrOutDmaDoneFlip, TournselPictureStripDone,
TrackselPictureStripDone, CardEventCallback, CardSlotSetStatus, LoadGameScanAdvance, CdVolumeSet, XaStop, MungTaskStart,
MungStreamBegin, MungCdCompleteCallback, MungBlockSequencer, MungSectorHandler3, CdCommandStart, XaStart, XaSectorHandler,
CdPositionCheck, CdFileSectorHandler, CdTask4Start. The engine allows all of it. An address holds one registration, so the six shared
ones are registered without a guard: the adapter compares the four words itself, runs the C of the function that is there and charges
its own cycles (`k_shared_second[]`; the TCP command `mmr_decomp_shared` counts the two functions apart). A row can compare fewer than
four words (`words`), for the functions of two instructions. A loop on a word that only an interrupt changes hands each pass to
`mmr_b72a_wait_pass`: it charges the cycles of the pass and lets pending interrupts in. The table test now checks the guard of every
row, also those of batches 40, 47 and 48. The plugin registers 1694 functions at 1688 addresses. Test classes `DecompBatch72a` and
`DecompBatch72b`, 1816 tests in the file. Mutations: 156 tried, 154 caught, 2 without effect. In the game: 31 of the 34 ran in two
races and 13 menu routes (saves, the opening film, the showreel, an ending, a tournament) with no call refused; not reached:
StrOutDmaDone, ScriptStrOutDmaDone (the films use the flip variant) and TrackselPortraitGrey. The pace of the race and of a film is
the same with and without the C, with no sound gap.

Batch 73 (57 functions): the film and picture decoder of Sony's library (libpress), linked into INTRO, TOURNSEL, SCRIPT and TRACKSEL.
They are 16 different functions: one C body each, with a table of addresses per overlay (`k_b73a_libs[]`). VLC decoders for films and
for pictures, the builder of the VLC table, MDEC and DMA set-up, waits, callbacks and the time-out. The hardware registers are reached
through the pointer words the library keeps, with plain guest reads and writes. The decoders and the table builder run for a large
part of a frame, so they charge their cycles about every 1024 instructions and let pending interrupts in there (`b73a_step`); the test
checks that the original is at the same address after exactly as many instructions. The plugin registers 1751 functions at 1745
addresses. Test class `DecompBatch73a`, 1825 tests in the file. Mutations: 94 tried, 92 caught, 2 without effect. In the game: 49 of
the 57 ran in two races and ten menu routes (the opening film, the showreel, an ending, a tournament, the circuit pictures) with no
call refused; not called there: the two status and time-out functions of each overlay. A film of 30 s shows the same 747 pictures with
and without the C, with no sound gap, and the pace of a race is the same.

Batch 74 (6 functions): FixMul, RacerApplyTuning, PlayerCharacterOpen, CharacterOpen, CircuitOpen and CameraPresetSelect. The options
mmr.tuning, mmr.race, mmr.unlocks and mmr.camera replace the same addresses, from inside the recompiled body, and an override runs
before the body. So each adapter asks the option first (`b74a_option`): when it did the work, nothing else runs and no cycle is
charged, as in the recompiled body; when it only changed an argument, the C reads the arguments again after it. The rows charge their
credit themselves (`FO_CREDIT_SELF`). No caller of FixMul reads the registers it leaves behind (hi, lo, t0, t1), so the C sets the
result only. The plugin registers 1757 functions at 1751 addresses. Test class `DecompBatch74a`, 1835 tests in the file. Mutations: 57
of the C, 53 caught and 4 without effect; 15 of the adapters, all caught. In the game: all six ran, with the four options off and on.

Longer routes (2026-12-26): demo races on all 41 circuits, with and without the AI's charged attacks and own weapons, and menu routes
for VS to the winner screen, an ending film, a time trial record from the pause menu, the bonus track, the team screen and the camera
flight. They reached 350 functions that had only been tested against the original code; 184 are left
(`docs/agent/decomp/tested-only.md`).

What the numbers mean: 1757 rows in all. 1681 of them are among the 1686 functions counted by `tools/re/funcs.py`; the other 76 lie in
the library part of the executable (from 0x80049000: clock, state machine, menu, text, memory card, sound memory) that this count
leaves out. Until batch 54 the texts gave the whole number of rows as a share of the 1686, which was too high by these 76.