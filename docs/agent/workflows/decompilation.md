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
| Offline test | `tools/tests/test_decomp.py` (builds the core as a shared library, compares on every circuit) |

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

## Other replacements

`mods/plugins/mmr_unlocks.c` (package `mmr.unlocks`, off by default) replaces the lock tests `CharacterOpen` 0x80042D5C, `PlayerCharacterOpen` 0x80042C24 and `CircuitOpen` 0x800430E0 with C that returns 1; the three entries are in `mod_function_entry_funcs`. Tested in game on 2026-12-03 (`decomp/reforged-hooks.md`, "Verified in game so far"). TCP: `{"cmd":"mod_cmd","name":"mmr_unlocks_stats"}`.

`mods/plugins/mmr_tuning.c` (package `mmr.tuning`, feature `gravity`, option `percent`, default 50) replaces `FixMul` 0x80019CC0 and rescales only the gravity calls (first argument 6021); every other call runs the original. TCP: `{"cmd":"mod_cmd","name":"mmr_tuning_stats"}`.

`mods/plugins/mmr_race.c` (package `mmr.race`, feature `tuning`) rescales the race settings record and the computer player factors from a VBlank plugin, and replaces `RacerApplyTuning` 0x80038F3C only to change its factor argument when the caller is the catch-up step (it returns 0, so the original runs with the new argument). TCP: `{"cmd":"mod_cmd","name":"mmr_race_stats"}`.
