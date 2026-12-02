# Decompilation campaign

Goal: understand every game function well enough to modify the game completely
("Reforged"). Progress is measured, not guessed:

```bash
python3 tools/re/funcs.py status            # per segment: functions, named, understood, C, live
python3 tools/re/funcs.py list GAME.BIN --todo
python3 tools/re/funcs.py callers 0x800278AC
python3 tools/re/funcs.py callees 0x80094010
```

## Scale (2026-12-01)

| Segment | Functions | Role |
|---|---|---|
| EXE (below 0x80049000) | 750 | engine: loading, circuits, floor, camera, models, memory |
| EXE (from 0x80049000) | ~1000 | Sony SDK (libgte, libgpu, libcd, libspu, libc, BIOS stubs 1997-98): documented, **not** decompiled |
| GAME.BIN | 606 | the race: racers, physics, collision, AI, items |
| FRONTEND, TRACKSEL, TOURNSEL, CHARSEL | 131 + 98 + 47 + 45 | menus and selections |
| PRERACE, RESULTS, INTRO, SCRIPT, MEMOIRS | 60 + 37 + 40 + 38 + 19 | before/after races, intro, scripted scenes, gallery |
| **Game total** | **1871** | |

Counts are found by scanning the code (calls, stack frames, returns); a few are data words
or split functions. Refine as functions are read.

Structure found so far: `game-structure.md` (main loop, states, overlays, race objects).

## Levels (field `level` in `symbols.toml`)

| Level | Meaning | Evidence required |
|---|---|---|
| named | role known | a caller or data use that shows it |
| understood | arguments, return, side effects, data formats documented | notes + the format doc it touches |
| c | rewritten in `mods/plugins/mmr_decomp_core.c` | offline test against data (`tools/tests/test_decomp.py`) |
| live | the C runs in the game instead of the original | in-game run on the test copy, counters |

Only "understood" and above count as done.

## Order (what unlocks "Reforged" first)

1. **Race core (GAME.BIN)**: racer structure (`racer-struct.md`), per-frame update, physics
   (speed, grip from materials f1-f3), collision response, respawn. Unlocks handling changes,
   new rules.
2. **AI**: how racers follow the racing line and markers. Unlocks new circuits with AI.
3. **Items and triggers**: the 64-way trigger switch, pickups (chunk 6), weapons.
4. **Loading and tables**: which code lists characters, circuits, cups (needed to *add*
   characters or circuits rather than replace them).
5. **Drawing**: model and circuit drawing (prerequisite of `plans/model-replacement.md`).
6. **Menus and progression**: FRONTEND, TRACKSEL, TOURNSEL, CHARSEL, save data.
7. Remaining engine functions, then sound and the rest.

## Batches done

| Batch | Result | Progress after |
|---|---|---|
| 1 | Main loop, state and overlay tables, racer table, race tree (`game-structure.md`) | 51 named, 29 understood |
| 2 | Inside `RacerUpdate`: AI (racing line, jitter, 6 modes), speed curve, heading, laps, input action layer; ~70 racer fields (`racer-struct.md`), write-trace tool `fields.py` | 67 named, 43 understood |
| 3 | Driving model: turning, grip and skid, locomotion states, move modes from actions, racer-vs-racer bumps and knocks (`racer-physics.md`) | 74 named, 51 understood |
| 3b | In-game test: race settings (chunk 18) found and editable (`race-tuning`), handling changed and measured | 77 named, 55 understood |
| 4 | World collision mapped (volume types 2 plane, 3/5 oriented box, 4 box, 1/6/7 BSP; contact kinds), push forces (zones, moving objects, external), locomotion states 1, 2, 4, 6-8 | 85 named, 60 understood |
| 5 | Pickups (chunk 6 format, kinds), item events, voice lines, the 64 floor trigger codes (fall-outs, jump pads, speed ramps) (`items-triggers.md`) | 91 named, 64 understood |
| 6 | Content tables: 41 circuits (names, files, character set), 4 character sets, 12 characters, game state word; what adding content needs (`content-tables.md`, tool `tools/re/content.py`) | 94 named, 67 understood |
| 7 | Drawing of a race frame: view camera, world passes in ordering-table windows, circuit blocks gathered then GTE-transformed, model lists with skeleton and hierarchy draw (`drawing.md`) | 106 named, 70 understood |
| 8 | Menus (state rows) and save data: card file, 512-byte header, 1080-byte slots at EXE 0x80065DBC, writer/reader in FRONTEND (`menus-save.md`) | 111 named, 70 understood |
| 9 | Save profile mapped: 8 profiles, progress flags (5 modes x 12 characters x 48 circuits x 2 bits), best times, text checksum; unlock rules for characters 8-11, circuits 33-36, features 8-11 (`save-data.md`, tool `tools/re/save.py`) | 126 named, 84 understood |
| 10 | Game modes named (VS, VS TEAMS, CHALLENGE, TIME-TRIAL, bonus round), human player count, bonus round draw, Challenge grid rules: why circuits 33-36 cannot be picked alone; unlocked card checked in game (`game-modes.md`) | 130 named, 86 understood |
| 11 | Model drawing: node layout (scene graph, local/world matrices, flags), transform and cull pass, lighting pass, draw callback, `MeshDraw` with its 16 polygon kinds checked against every .GC part; two batch-7 names were swapped and are fixed (`models.md`) | 139 named, 94 understood |
| 12 | Character animation: animator fields, play / update / apply, key layout read from the code (the exporter read keys 2 bytes late and is fixed), racer animation calls (`animation.md`) | 143 named, 97 understood |
| 13 | Race camera: state, 12 presets and who picks them, preset select/aim, zone presets; joint rotation order read from code (`mm_model.rotate` follows it) (`camera.md`) | 147 named, 100 understood |
| 14 | Sound effects, first pass: bank layout, `SoundPlay` (99 callers), positional sounds, voice table (24 voices), volume option; music not read (`sound.md`) | 154 named, 101 understood |
| 15 | Music: 3 XA files of 8 channels, the per-circuit music table (checked against the XA sectors), XA play / channel switch, ENDMUSIC uses (`sound.md`, `content.py music`) | 161 named, 103 understood |
| 16 | Power-ups and charge attacks: item word bits, 5 power-up types (durations, effects; table checked by a test), per-character charge attack records (`items-triggers.md`) | 165 named, 105 understood |
| 17 | Attack record decoded from the code and the data: area radius / height / angle, locked targets, durations for all 96 charge attacks (test), attack start and targeting (`items-triggers.md`) | 167 named, 107 understood |
| 18 | Attack targets marked on each racer (locked / area), warning sound, lock-on marker (?), effect objects (pool, model set); knock note fixed (0x80039040 is the root matrix getter); what an attack does to its targets still not found (`items-triggers.md`) | 169 named, 108 understood |
| 19 | Target marks are display only (aged every frame, HUD lock-on markers); attacks go through the per-player control state machine (states 13, 14, 6); the attack's action itself is still not found (`items-triggers.md`) | 172 named, 109 understood |
| 20 | Live trace of AI attacks in the demo race: the 57-state control table of the racers (start, attacks, reactions, respawn, finish), checked by a test; attacks send victims to reaction states (`items-triggers.md`) | 172 named, 109 understood |
| 21 | Coverage push: 49 small helpers read and documented (circuit table registration, GTE, instances, model-wide settings, power-up effect callbacks: confusion, floating, size), 39 named functions promoted after their docs were checked (`helpers.md`) | 221 named, 196 understood (10.5%) |
| 22 | Coverage push through the game's function tables: 114 racer control state handlers, 24 object kind presets, race object types 1-6, object constructors, effect timers and small racer/object helpers (`helpers.md`) | 419 named, 376 understood (20.1%) |

Twenty-two batches are done (2026-12-02). Next, by value for "Reforged": go
deeper where only roles are known (`RacerVsVolumes` wall slide, `PolysTransform`,
`MeshDraw` per kind), and start rewriting the understood functions in C (`workflows/decompilation.md`).

## Method per function (see workflows/reverse-engineering.md, workflows/decompilation.md)

1. `funcs.py callees` / `callers` to place it; `mips.py dis` to read it.
2. Name it in `symbols.toml` (segment, subsystem, level, note), then
   `python3 tools/sync_symbols.py` (updates `psx_symbols.h`).
3. Document the data it touches (formats/ or `racer-struct.md`).
4. Rewrite in C when it is worth changing or when it clarifies the logic; test offline; put
   it live through `mmr_decomp.c` (runtime limit: 64 replacements; the framework's
   `func_override_add` allows 128 and can be raised in our psxrecomp copy).

## Rate and honesty

Reading a function well takes from minutes (accessors) to hours (the 9 KB collision
handler). Expect weeks of sessions for the race core, months for everything. Keep each
session's batch small, committed and measurable (`funcs.py status` before/after).
