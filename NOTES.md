# NOTES.md – Project log Micro Maniacs Recomp

## Start here
This file is a long log (150 KB): read this part, then search for the word you need instead of reading it whole.

**State (2026-12-29).** Release 0.10.0 is public. The framework is `kit-common`, the same for all our games.
The decompilation is finished: 1,681 of the 1,686 functions are written in C, 1,467 of them seen running; five stay original.

**What the C functions give.** A player sees nothing: *Game functions in C* (off by default) does what the original does and
costs some processor time. A modder reads a rule of the game as C with names instead of MIPS, changes it in
`mods/plugins/mmr_decomp_core.c` and builds again; each function has a test that runs it beside the original.

**In work:** the move to `kit-common-next-4`, then the HD recount; 50 new pictures a second is still open.

**Traps**
- The framework pin and `framework_pins.txt` move together; never commit the submodule pointer by accident.
- Up to and including 0.4.0 only the first 128 override rows were armed; since 0.5.0 all are (4,096 places).
- One override row for each address; code in the GAME overlay (0x80084B40) needs its residency guard.
- The game's millisecond counter 0x80069584 counts interrupts of root counter 2 (handler 0x8004A6C4). The recompiled code
  takes them at its block edges; C has none, so pulses were lost and the race clock ran about 7 % slow with *Game functions
  in C* (0.5.0). `mmr_take_interrupts` now takes them after every call to guest code and every GTE command. It must put
  `cpu->pc` back: delivery leaves the resume address there, and the caller of a replaced function jumps to a pc that is not 0
  (the race then ended by itself after about 460 frames). A new way for C to call guest code needs the same step.
- What *Game functions in C* costs (two rounds on circuits 5 and 28, 2026-12-26 and 27, this repair included): 1.3 to 1.9 ms of
  processor time more for each frame (8.3 to 9.2 ms without, 9.5 to 11.1 ms with it; a frame has 20 ms), always 50 frames a second.
- Textures arrive as tiles of 32 x 32 halfwords (`VramTileUpload` 0x8003C794); 45 % of the polygons cross tiles.
- No game data in the repository: no disc image, save, extracted or enlarged texture.

**Where to look:** `docs/agent/README.md` (index), `docs/agent/workflows/decompilation.md`,
`docs/agent/formats/` (files of the disc), `TESTS.md`.

## Status
| Phase | Topic                       | Status       | Date |
|-------|-----------------------------|--------------|-------|
| 0     | Preparation / read the docs | done         | 2026-11-05 |
| 1     | Build the framework         | done         | 2026-11-05 |
| 2     | Create the game project     | done         | 2026-11-05 |
| 3     | Running properly            | done         | 2026-11-05 |
| 4     | Netplay 2 players           | in progress  | 2026-11-06 |
| 5     | Multitap / more players     | in progress  | 2026-11-06 |
| 6     | Graphics improvements       | in progress  | 2026-11-06 |
| 7     | Later / optional            | in progress  | 2026-12-13 |

Status values: open · in progress · blocked · done

**VR (Pico 4) is a version of its own:** branch `vr` = `master` plus the VR commits
(report `docs/research/vr-pico4.md`; the Android/VR code is in the local spike repo
`~/Projects/MicroManAndroidSpike`, never pushed). After every merge into `master`:
`git rebase master vr` and push `vr` with `--force-with-lease`. VR work only on `vr`.

## Current state
<!-- 2–5 sentences: where do we stand, what is the next step? -->
Phase 4 finished locally (2 players), open: lobby/real online (user).
Phase 5 finished locally: netplay with 3–8 players without a desync; since 2026-12-13
8 players (two multitaps) thanks to the CD fix from fork PR #2 (BenGlut), tap pads
digital. Phase 6 finished locally: graphics options through built-in mods,
widescreen mod mmr.widescreen (in netplay the host's choice applies to all), FSR 1.
Phase 7 (state v0.1.3, 2026-12-13): smooth motion finished (spike and
result screen fixes), kits for Linux/Windows/macOS through CI and release.
Open: first build on real Windows (user), macOS checked only by
BenGlut; overlay coverage: what is left in the interpreter is the OpenBIOS kernel in RAM
and MNG code in the heap (~3–9k instructions/s, little benefit, framework work) –
the user decides.
Track editor part 2 finished (2026-12-15):
track folder (export/build/pack), walls/floor/textures/racing line,
Blender add-on (tools/blender, guide docs/track-editor.md), proven in the game
and in netplay. Proposal for part 3 under "Open questions".
Track editor part 3a finished (2026-12-15): larger
`.GT` through the plugin `mmr_tracks` + package resource (framework: default with size/sha256),
limit per track measured (netplay with 8, 5 figures) minus the figure surcharge (data block, SA_BIN, driver blocks; bees + placement) minus 16 KB, 3 tracks 0,
proven in the game, Vs 8 and netplay.
Track editor part 3b (8 MB of RAM, same branch, 2026-12-15): plugin `mmr_ram8` + package
`mmr.ram8` move heap/stack into 8 MB; above the 2 MB limit `pack` sets the requirement,
second limit +6 291 456. Single player, rollback 2 peers, Vs 8 proven. Not pushed/merged
(the user said "continue" without naming push/merge).
Track editor part 4 (2026-12-15): invisible walls and
obstacles. `track.json` `blocks` (polygon, height, optional section), the build cuts into convex
pieces, per piece one box with a chain tree over invisible carrier polygons in chunk 0;
checks (shape, one floor plane, 1000 objects, 16 pre-filters per point). Blender: objects with
`mm_block = 1`, button "Mark as obstacle". Evidence: single race (stop, slide, L),
netplay 2 and 8 peers desync 0, heap exactly by the data block growth. Guide
docs/track-editor.md "Adding walls and obstacles". Merged and pushed.
Track editor part 5 (2026-12-16): visible obstacles.
Visible by default: walls (tiled) and top as a copy of an original wall of the track
(`style`: texture name or `lit`, otherwise the nearest original wall), hung into the
grid cell of their centre (`insert.add_to_cell`); `visible: false` = part 4; height ≤ 3000.
Tree leaves are unsigned (part 4 limit 0x7FFF corrected to 0xFFFF). Blender: block
preview, wall style menu, visible switch. Evidence: single race (visible, stops like invisible),
netplay 2 and 8 peers desync 0, heap exactly by the data growth. Merged and pushed (2026-12-16).
Track editor part 6 (2026-12-19): coloured, opaque obstacles.
Wall style `color:RRGGBB`: copy of an opaque kind 20 polygon of the track (Gouraud quad,
GPU code 0x38), all corners in one colour, walls shaded by direction in whole numbers, tiles
1024 × 1024. Without an original wall style but with a colour template: default grey. Blender: "Choose
colour …" (colour dialog), preview in the colour. Evidence under "Part 6: evidence". Merged and
pushed (2026-12-19).
Track editor part 7 (2026-12-20): racing line of the computer drivers.
`track.json` `racing_line` in driving direction with `id` (new points without), any number of points
(3–255; grid cells store the number in one byte), old format with `next` still valid with the same number of points; unchanged numbers →
byte-identical (41/41). Renumbered line → the build relabels the cell grids of all sections
(`line.retag`, finding "Part 7: spike on the racing line"). `line CUE DIR` / Blender button "Route racing line
around obstacles": detour 300 around every obstacle (convex hull, shorter valid side);
`build`/`pack`/Blender export report a line through an obstacle. Evidence under "Part 7: evidence".
Merged and pushed (2026-12-20).
Track editor part 8 (2026-12-20): start grid. `track.json`
`start` {x, y, z, angle} = chunk 11 node 0 (anchor of the whole grid, both entries;
dz stays). Unchanged → byte-identical. Build errors: slot in one of your own obstacles (same plane)
or in a wall box; notes: >2048 from line point 0, direction >90° against the line. No
floor note (unreliable, see evidence). Blender: arrow `mm_start` with a direction cone and four
slot spheres, warning on export. Evidence under "Part 8: evidence". Merged and pushed (2026-12-20).
Track editor part 9 (2026-12-20): decor (variant B). Any
meshes in Blender "Mark as decor" → `track.json` `decor` → only drawn, no collision.
Look per face through the material (`mm_tex_<texture>`, `mm_color_rrggbb`, `mm_lit`,
without = automatic). `decor.py`: every face twice (both sides), edge at most 1024,
hung into the cell of the face centre (section by x/y, above the grid the topmost cell).
Without `decor` byte-identical. Evidence under "Part 9: spike on decor" and "Part 9: evidence". Merged and pushed (2026-12-20).
Track editor part 10 (2026-12-20): your own images. Blender
material `mm_image_<name>` → PNG `textures/custom/<name>.png` + `track.json` `images` (size after
shrinking) → style `image:<name>` for decor and obstacles. `images.py`: at most
256 × 256, 15 colours + transparent (median cut), 4 bit, own palette; tiles in places that
other original tracks use (`ORIGINAL_TILES`, 184; `check` compares with the disc), in both
entries; `pack` allows additional tiles only there. Without `images` byte-identical. Evidence under
"Part 10: spike on custom textures" and "Part 10: evidence". Merged and pushed (2026-12-20).
Track editor part 11 (2026-12-20): colour levels per image (16, 16
dithered, 256). Evidence under "Part 11: spike on 8-bit images" and "Part 11: evidence". Merged and
pushed (2026-12-21).
Track editor part 12 (2026-12-21): block palettes (one 16-colour palette per
block of 64 × 64, faces are cut at block borders). Evidence under "Part 12:
spike on block palettes" and "Part 12: evidence". Merged and pushed (2026-12-22, 9bcf892).
Track editor part 13 (2026-12-23): drivable floors and surface.
Merged and pushed (2026-12-23, 5691818). Blender "Mark as drivable" → `track.json` `drivable` →
`drive.py`: per upward-facing face (≤ 60°) one invisible carrier polygon and one type 1 object; `special`
(normal, 3 jumps, deadly) and `material` are in the surface word; the build chooses the section. Without
`drivable` byte-identical. Findings and evidence under "Part 13: findings in the code", "Part 13: evidence" and "Part 13:
spike on seams", leftovers under "Open questions". Guide docs/track-editor.md.
(2026-12-23: the editor, its messages, its `track.json` keys and this log were translated into English. Every part
was developed on a branch of its own; the raw notes of the experiments are private to the author of the editor.)

## Decisions
<!-- Format: date – decision – reason -->
- 2026-11-05 – Framework reference checkout under ~/Projects/psxrecomp (separate
  from the pinned submodule in the game repo) – for testing/building without the project pin.
- 2026-11-05 – Scaffold with --players 8 – the multitap is active only from 5 (single)
  or 8 (double); avoids a new configuration in phase 5.
- 2026-11-05 – Scaffold in an intermediate folder, without generate/build, then moved to
  ~/Projects/MicroManRecomp; generate + rebuild only at the final place –
  CMake builds contain absolute paths.
- 2026-11-05 – No retail BIOS (OpenBIOS), netplay on, lobby default
  ws://netplay.retcomm.net:8765, recomp-ui + setup wizard on, no CI, no
  GitHub repo, no box art (can be added later).
- 2026-11-08 (user) – Public repo github.com/Taktloss/MicroManRecomp;
  framework through the fork Taktloss/psxrecomp (branch micro-maniacs), the submodule URL
  points there. Release = setup host kit without game code (generates it on first
  start from the player's own disc), no finished EXE.
- 2026-12-05 (user, branch official-psxrecomp) – Framework switched to the official
  RetroPortingToolKit/psxrecomp master instead of the fork; improvements go
  to the official project as PRs. The submodule points to BenGlut/psxrecomp
  (branch micro-maniacs-official = master + #1068 + #1070) until both are
  merged. Taktloss's fork commits (FSR, [widescreen.cull], smooth motion,
  CD seek time, netplay boot plan, …) do not run on master and are missing here
  until they are rewritten for master and merged; list in
  patches/psxrecomp/README.md.
- 2026-11-05 – Reference material to docs/reference/; video and psx-spx copy
  excluded through .gitignore (third-party material, large).

- 2026-11-05 (user): nothing copyrighted into the repo. All of generated/
  (game C + AOT overlay C, derived from the disc) and docs/reference/
  (cheats and the like) are gitignored – a deviation from the scaffold, which wants to
  commit generated/. Every player provides their own disc; on first
  start the setup wizard asks for it, creates generated/ locally and builds
  again. Consequence: no prebuilt/CI release without a disc. Only
  configuration/facts are committed (game.toml, seeds, symbols, aot/overlays.json with
  hashes/offsets/file names, mods) and the framework.
- game.toml `disc = "disc/game.cue"` (placeholder, disc/ gitignored); the
  wizard's disc choice ends up in the user settings. Locally always
  pass `--disc <cue>` to generate/rebuild/game.
- Tested: a fresh clone without generated/ builds the setup host; the launcher shows
  "First-run setup", disc "Needed", Generate & rebuild only after choosing a disc.

## Findings
<!-- Technical facts about the game/framework that have been confirmed.
     E.g. RAM addresses, overlay files, peculiarities of Vs mode. -->

### Framework (psxrecomp @ d9605697, read 2026-11-05)
- Game repo layout: psxrecomp/ + recomp-ui/ as root submodules (pinned through
  gitlink). Game code (game.toml, seeds/, codegen_setup.c, mods/preloaded/) in the root.
- According to the framework generated/ (game C) IS committed (release CI builds from it).
  Disc, BIOS dumps, logs, overlay_captures.json, memory cards stay gitignored.
- Flow: setup_project.sh (--disc) → probe_disc.py fills game.toml, seeds,
  catalog_identity.json → psxrecomp_cli.py generate → psxrecomp_cli.py rebuild
  (not just cmake --build, otherwise overlay_toolchain/ is missing).
- 3 execution tiers: static (EXE+BIOS) → native overlays (capture → compile
  → cache) → dirty RAM interpreter as the safety net.
- AOT sharding: declarative profile aot/overlays.json ("psxrecomp AOT methods
  v1"), tools/aot_overlay_pipeline.py; with "static_output" an
  overlays_static.c is built along with generate. First prove the load mechanism of the overlays
  (file, load address, transform), no captures as input.
- Oracle: psx-beetle (Beetle PSX, own process, TCP 4380) vs psx-runtime
  (TCP 4370), same JSON protocol. Debug server only in RelWithDebInfo/Debug.
- No printf/log file diagnostics in framework code (use the TCP debug server).
- Release build: OpenBIOS by default; retail BIOS optional.
- Netplay: -DPSX_NETPLAY=ON, rollback by default (delay sync can be turned off),
  lobby default ws://netplay.retcomm.net:8765. Netplay only with players >= 2.
  With a multi-track disc: [netplay] require_cue, required_tracks, required_disc_fp.
  Every peer needs their own identical disc image (same track geometry,
  TOC fingerprint) and the same release state. The BIOS is agreed on at start
  (retail only when all have the same dump, otherwise OpenBIOS).
- Netplay graphics: dual raster – the software renderer at 1x is the authority (digests,
  rollback), OpenGL resolution free per player. Since 2026-10-24 graphics options are
  built-in "host_only" mods (CRT filter, Image Filtering,
  Internal Resolution, Enhanced Audio, Rewind) → automatically per player.
- Widescreen in netplay: "local_view" mods; the cull margin in the shared
  simulation stays 0 (stock), only the player's own view is wide.
- Multitap: SIO0 already supports SCPH-1070 – single from PSX_MAX_PLAYERS >= 5,
  double (8 pads) from PSX_MAX_PLAYERS >= 8 (runtime/src/sio.c). Netplay with
  >2 seats forces the multitap. game.toml: multitap_port.
- Graphics: perspective_texturing is released (through the PGXP precision mod);
  geometry_correction is known to be broken (cracks) and must NOT be offered or
  set as the default. supersampling/internal_resolution = game baseline,
  the player chooses through the Internal Resolution mod.

### Game project (scaffold 2026-11-05)
- Pins: psxrecomp d9605697, recomp-ui 839a6f9, recomp-net 7a4d330,
  retcomm-rbengine 28a2a47.
- probe_disc: SLES-01921, boot EXE SLES_019.21 (763904 bytes), load 0x80010000,
  entry 0x80050ED0, text 0xBA000, 648 JAL seeds, 2 tracks,
  disc_fp 58b1ce19…; game.toml [netplay] filled automatically.
- Track 1: MD5 4c99e78b0218cbf75967a9a33daae8e5, CRC32 b63b5ce0.
- Generate: 1523 functions (1208 through jr $ra, 71 through JAL, 5 pointer table,
  235 alias entries), 36 shards, 1.92 million lines, dispatch 1678 entries,
  generated/ = 56 MB. Warnings only in vendored fmt/toml11 (clang).
- There is no build.sh any more (PLAN.md outdated): build =
  `python3 psxrecomp/psxrecomp_cli.py rebuild --config game.toml
  --project-root . --build-dir build-release --no-pgo`.
- Emitter build in the game repo: build-recompiler/ (clang, static).

### First boot (2026-11-05, release build, OpenGL, OpenBIOS)
- Start: `build-release/Micro_Maniacs__Recompiled --no-launcher --game game.toml
  --disc <cue>`. The release build has no TCP debug server (RelWithDebInfo for that).
- Flow without input: the intro FMV (MDEC) runs ~3 min, then the main menu in
  German (Challenge, Time Trial, Vs, Vs Teams [greyed out],
  Options, Memoirs, Load Game; "1 player"). No crash in 190 s.
- Log: PAL detected (50 Hz), BIOS boot HLE (shell skipped), BIOS kernel LLE,
  thread scheduler HLE, internal resolution 4x, overlay autocompile active (gcc),
  overlay_captures.json in build-release/ (ignored).
- GPU according to the log: AMD Radeon RX 9070 XT (radeonsi), panel 175 Hz – CLAUDE.md
  says RX 6800 XT.
- Screenshots: spectacle -b -n -a (KDE Wayland) works.

### Phase 3 – tests (2026-11-05)
- Debug server also in the release build: `PSX_DEBUG_SERVER=1`, port 4370 (only
  127.0.0.1). Helper script in the scratchpad (dbg.py): press/seq/shot/ram.
  `press` takes the PS1 button word active-low (Start 0xFFF7, X 0xBFFF).
- `rebuild --cmake-extra=-DCMAKE_BUILD_TYPE=RelWithDebInfo` → build-dev/, but
  PSX_DEBUG_TOOLS stays OFF (the CLI sets it). build-dev deleted on 2026-11-08;
  build-release has the debug server (PSX_DEBUG_SERVER=1 --debug-port N).
- Helper scripts were in the scratchpad (/tmp) and are gone after the reboot;
  debug server: one TCP connection per command, one JSON line.
- Start skips the intro → language selection (X = English preselected) →
  main menu in English. Without input the game ended up in German.
- Challenge: character selection, track selection (Mice N Easy, Training), opponent
  introduction (3D models), PRESS START, race with HUD/time/positions,
  Race Results, "Training Round Failed", next load – all without a crash.
- Before AOT: dispatch_native 1.99 million / interp_fallback 0.90 million (~31 %).
- First AOT attempt: INTRO.BIN (3093) and SCRIPT.BIN (2) UNSUPPORTED in the
  generated C audit – the heuristic ran into data. Fixed in the profile with
  supplemental_entries=false for these two files → 12/12 audited.

- AOT included: CMake `GAME_OVERLAY_STATIC_C` with an absolute path
  (`${CMAKE_CURRENT_SOURCE_DIR}/generated/...`) and BEFORE `CODEGEN_SETUP_SOURCES`
  – after it, it is swallowed as a source file (link error codegen_host_*),
  relative it is resolved against build-release/.
- After AOT in the Vs race: dispatch_native 205 427 / interp_fallback 700
  (~0.3 %); dirty RAM interpreter 24 instructions. Log without errors.
- Vs mode: player 2 through Start on port 2 ("1-B"), shared character selection,
  track selection, opponent introduction (both PRESS START), fly-by, shared
  screen, "POINT WIN!" – works. VS TEAMS greyed out (probably needs a
  multitap/more players → phase 5).
- Memory card: LOAD GAME shows slot 1-A and slot 2 "No Micro Maniacs game data
  found". On a normal start the cards are in <project>/saves/card1.mcd,
  card2.mcd (gitignored), not next to the EXE; save entry
  "BESLES-01921-MANAICS" (spelling from the game).
  Options OK does not save. Saving/loading confirmed by the user by hand
  (2026-11-05).
- Sound: confirmed by the user (intro audible).

### Cheats (2026-11-06)
- Only the two PS1 codes from docs/reference/Cheats.txt are usable; the rest is
  Mega Drive ("Micro Machines"). The game itself knows the button combinations
  (Secret Options), nothing to add.
- 30065A22 nn = u8 lives of player 1 (Challenge). Checked: the game sets 3 at the
  start of the challenge; wrote 9 → after a lost training round 8 lives.
- 80065DA0 FFFF = u16 unlock mask of the secret options. Checked: an empty
  list before, 12 entries after (Unlock all characters/tracks, Infinite power-ups,
  Motion blur, Slow CPUs, Tanks, Tough guys, Ultimate AI, Aussie mode, Turbo
  vs freeplay, Nanomaniacs, Super slippy), each "Off".
- Implementation: package mods/preloaded/packages/mmr.cheats (2 features, off by
  default, option Lives 1–99, default 9) + trusted static plugin
  mods/plugins/mmr_cheats.c (VBlank write access, only after the game has started;
  through target_sources in CMakeLists.txt). Not host_only → in netplay the
  host's plan applies to all (netplay principle).
- Test with the plugin: Lives=5 → RAM 5, after a lost round 5 lives;
  mask FFFF. Activated locally through build-release/mods/state.toml and
  reset again.
- Secret Options unlock real game modes (e.g. Turbo, Slow CPUs);
  saving to the memory card probably keeps the unlock (not checked).

### Phase 4 – netplay (2026-11-06)
- Local 2-peer test: two instances, `--net-slot 0/1 --net-bind
  127.0.0.1:7777/7778 --net-peer … --net-session-id 4242 --debug-port
  4370/4371`. The connection is up, 2 players, ticks equal, desync 0. The CLI
  starts delay sync; rollback through `PSX_NET_MODE=rollback`.
- In netplay: "mods cleared for netplay (vanilla session)" – so cheats are off in
  LAN/CLI netplay (host plan only online with content_negotiation).
- **BLOCKER: the intro hangs in netplay** (delay and rollback, both peers
  identical → no desync but a deterministic hang). The first video
  (24 bit) plays, black from the second one on (confirmed by the user). Measurement:
  - offline: MDEC decodes continuously (1069 decodes), gp0_copy rises steadily,
    second video from LBA ~975, mode 0xC0.
  - netplay: no GPU commands any more from frame ~639; mdec_decode_count 1;
    DMA ch1 (MDEC→RAM) started 20×, finished 19× – the last start from
    INTRO.BIN 0x80086034 never finishes (MDEC output_size 0); ch0 (RAM→MDEC)
    only 3×. The CD goes on reading the same sectors at the same pace as offline.
  - Pad polling normal (both ports digital pad). No CD speed mod
    active offline. Start during the first video does not skip.
  - Cause (2026-11-06, measured, REPRODUCIBLE OFFLINE):
    1. The trigger is the pad setup, not netplay. Offline default:
       multitap on port 1 + P1 digital, port 2 empty. Netplay (2 players):
       no multitap, 2 direct pads, as configurable DualShock in
       digital mode (psx_netplay.c sets config_capable=1). From SIO byte ~10360 the
       game probes for DualShock through 0x43/0x47/0x4C → different
       SIO duration → from frame 383 +11 376 cycles, logo end 6 frames earlier.
       (The earlier statement "pads identical" was wrong – the comparison ended at
       byte 9108, just before the deviation.)
    2. Offline reproduction with a local measuring patch (PSX_NPX=64: digital pads
       configurable; settings.toml p2_device=keyboard, multitap=false):
       cycles EXACTLY like netplay (CD command 256 @259357412, Setloc INTRO
       @429384378) and the intro hangs just the same. Without the patch (2 SCPH-1080 pads):
       Setloc @429384787, the intro plays. Analog mode: the intro plays.
    3. Special netplay paths (present shift gpu.c, interrupt hold
       rules interrupts.c) switched off one by one with a measuring switch: no
       influence on the cycles. Mods, renderer, STR mode: no influence.
    4. Mechanism: between Setmode(0xC0) and ReadS one more
       logo sector arrives; its INT1 is delivered after the INT3 ack, ReadS
       "queued". The game handles the stale INT1 and leaves BFRD
       (request 0x80) set. On the first INTRO sector a running
       CD DMA immediately pulls 1312 bytes, then the handler sets BFRD 0→0x80
       (position 0) and the DMA reads the start of the sector again → broken picture
       → MDEC 319/320 blocks → the game waits forever.
    5. DuckStation (src/core/cdrom.cpp) behaves the same in exactly this
       situation (INT1 delivered after the ack, the command waits; clearing BFRD sets
       position 0). So the CD model is not obviously wrong.
       Open question: does the intro play on real hardware/DuckStation with 2
       DualShock (analog off)? If so, the timing (SIO or
       CD) differs from real hardware somewhere → oracle comparison needed
       (PCSX-Redux not installed; DuckStation available as a Flatpak).
  - Oracle comparison PCSX-Redux (2026-11-06; ~/.local/opt/pcsx-redux, dev
    build de62106d, OpenBIOS, interpreter, 2× DualShock digital, Lua logger
    for CD registers): the intro plays. Same command sequence as ours, but:
    1. Seek time: ReadS from LBA ~185655 (logo end) to 527 (INTRO)
       takes ~19.4 million cycles (~0.57 s) in Redux, ~0.45 million
       (13 ms) in ours. For ReadN/ReadS the framework has no seek that depends
       on the distance (initial_read_delay_cycles = a fixed 1 sector period at 1x).
       DuckStation (GetTicksForSeek) calculates ~0.67 s for this sled seek.
    2. Command response: Redux/DuckStation raise INT3 only after a drive
       latency (DuckStation 25 000 cycles with a disc; psx-spx: GetStat avg. 0xC4E1
       = 50 401, min 0x4A73 = 19 059). A sector arriving in that time
       (INT1) comes first, the command waits. Framework: the command is executed
       immediately, irq_flag set immediately, only the INTC delivery +5000
       (CDROM_IRQ_PRESENT_DELAY). This flips the order.
  - Experimental patches (not committed, framework reset):
    scratchpad cd_timing_experiment.patch
    * PSX_NPX_ACK (only a longer INTC delay): still hangs.
    * PSX_NPX_CMDLAT=20000 (command executed with a delay): offline ok,
      netplay still hangs (the race is only shifted).
    * PSX_NPX_SEEK=1 (DuckStation seek model for ReadN/ReadS after
      Setloc): the intro plays in netplay AND offline, no desync, the race condition
      no longer occurs (0 overwrites).
  - Fix (2026-11-06, approved by the user, psxrecomp not
    committed yet): cdrom.c read_seek_cycles() after Beetle's CalcSeekTime
    (distance * clk/324000, min 20000; >= 2250 sectors +0.3 s; motor off
    +1 s from LBA 0), added to ReadN/ReadS after Setloc, through
    apply_read_speed (CD speed mods still work). Default behaviour, no
    game.toml switch (psxrecomp/CLAUDE.md Rule -1). Counters
    read_seek_count/read_seek_cycles in cdrom_timing.
    Checked: the intro plays in netplay and offline, netplay through language selection,
    memory card, main menu, figure, track up to the race introduction, desync 0.
  - Open questions: Beetle's random part (0–25000) left out on purpose
    (determinism). Beetle's penalty when resuming from pause and
    SeekL/SeekP (still seek_complete_delay_cycles) not yet after Beetle.
    Command response latency (2) stays open in case more problems appear.
  - Netplay tests after the fix (2026-11-06, locally 127.0.0.1, delay mode):
    complete Vs race, 2 races one after the other, mixed renderers
    (OpenGL/software), dropped connection: all without a desync, or clean.
    Open: lobby through the launcher (by hand), real online, forcing
    settings relevant to the logic, cheats in netplay (TESTS G).
  - game.toml [netplay] content_negotiation = true (2026-11-06): needed so that
    cheats apply in netplay (otherwise a vanilla session). Direct connection:
    same plan → cheats active on both peers, desync 0; different plan
    → "LAN content differs between peers", start refused, back to the
    lobby after 20 s. The lobby publishes the host plan (not checked).
  - Boot plan gap fixed (2026-11-06, approved; psxrecomp 5fbfb0ac
    on the local branch cdrom-read-seek-timing): the lobby host publishes
    bios_hle/fast_boot, the guest takes them over for the session only; every peer
    folds its actual boot plan (call_hle, boot_skip) into the
    content gate; delay sync compares core digests per tick, 3 deviating
    ticks end the session ("netplay_state_desync"). netplay_status:
    core_desync, core_mismatch_ticks, core_desync_tick.
    Checked: guest PSX_BIOS_HLE=0 → content_mismatch, no frame runs;
    normal session intro+menus+race ~10 000 ticks, 0 deviations;
    write_ram only on the guest in the race → both sides report a desync at sim
    5623 and go to the lobby. Unit tests exit_reason/content_gate/
    bios_hle_plan ok. The takeover through the lobby itself not checked (needs a lobby).
  - Known (framework design): during 24-bit video with an active MDEC
    no core digests are produced; so the language menu (video
    background) has no desync detection either.
  - Note on the debug command press/set_input: buttons active-low (0xFFFF = nothing
    pressed, e.g. Cross = 0xBFFF).
  - More videos on the disc: SHOWREEL.STR, 13× figure STR – they can
    hit the same race condition, not checked.

### Phase 5 – multitap / more players (2026-11-06)
- Number of players clarified: the main menu offers Vs for 1–8 players and
  Vs Teams for 3–8 players → the PAL version can do 8 players (two multitaps).
- Joining: in the character selection every further player has to press Start
  (the screen says so), otherwise the pads share one
  figure ("Gemeinsame Controller", shared controllers) and the computer drives the remaining slots.
  Start too early (while the selection is loading) goes back to the main menu.
  Before the race ("PRESS START") every player has to press Start.
- Framework: a LAN session with 3+ slots = host as hub (slot 0 without
  --net-peer, guests dial 127.0.0.1:7777, PSX_NET_SLOTS=N on all),
  architecture=host_relay. The multitap is forced (the game sees ID 0x80 on
  port 1, pads A–D, display "1-A".."1-D").
- 3 players locally: race Mice N Easy complete, ~31 900 ticks, desync 0,
  core_mismatch 0 on all three peers.
- BUG found: with multitap_analog = true (launcher default, stored in
  settings.toml and written into the build's game.toml) pad 1-A
  on the multitap permanently reports 0xF3 (configuration mode). The game sends
  43 01 / 45 / 4C to slot A every frame and never leaves the mode → the buttons of
  player 1 do not arrive (the menu reacts only to 1-B/1-C). With
  multitap_analog = false everything works. Cause (game vs. framework
  emulation of DualShock on the multitap) still open → check against Beetle.
  For the test settings.toml + build-release/game.toml temporarily set to
  false (backup in the scratchpad).
- 4 players locally: race Mice N Easy complete (points, win, result),
  ~42 000 ticks, desync 0, core_mismatch 0 on all four peers.
- 8 players locally (two multitaps): the intro hangs again (black picture, the CD
  stops after 3840 sectors, MDEC 1 decode/319 blocks, at frame 748 ReadS
  after Setmode(0xC0) "queued") – the same pattern as the old intro hang.
  The seek fix only moved the time window; the longer pad polling
  with two taps hits it again. The real cause is probably the missing
  command response latency: Beetle (cdc.cpp) executes commands only after
  10500+rand(0..3000)+1815 cycles, postpones them further as long as a
  sector IRQ is not acknowledged yet (CDCReadyReceiveCounter), and delivers
  asynchronous IRQs (AsyncIRQPending) only after the acknowledgement. The
  framework executes commands immediately. User: 8 players not needed.
  Open: framework fix after Beetle (needs consent); the same gap
  can also appear with fewer players under other pad/timing
  conditions.
- Reproduction (2026-11-06): hang also with 5 players (both taps active).
  Comparison of frames 740–748: 4 players → Setloc, Setmode(C0), ReadS executed
  immediately, the intro plays (167 decodes). 5 players → one more logo sector (INT1)
  between Setmode and ReadS, ReadS "queued", the intro hangs.
- 8 players in addition: once a standstill of all peers at tick 877
  (stall=wait_confirm), then "other player left" (logs scratchpad/logs8).
  Not followed up (8 players not needed).
- Analysis against Beetle's cdc.cpp: the command delay alone does not explain it
  (with Beetle's latency the window would rather be larger). Difference in the
  data path: Beetle copies the sector ONLY when BFRD (0x80) is written
  into the DMA buffer (and only when it is empty); new sectors land in the
  sector buffer and can be read only after the next 0x80. With BFRD set the framework
  automatically loads new sectors (load_data_fifo(0)
  on delivery and DMA continuation) → a running DMA pulls 1312 bytes of the
  first INTRO sector. Attempt "no automatic reload" (test switch only):
  the game hangs even before the intro (the framework's DMA model relies on the
  reload). The real solution = rebuild the CD data path (BFRD/DMA) after Beetle
  – a larger framework change that affects all games.
- User decision (2026-11-06): limit to 5 players (players = 5 in
  game.toml, MAX_PLAYERS 5 in CMakeLists.txt). Below 5 the framework has
  no multitap (sio.c: PSX_MAX_PLAYERS >= 5), with 8 two taps are
  used (hang). With 5: one tap on port 1 (1-A..1-D) + a pad on port 2.
  Checked: the intro plays with 5 players (451 decodes, ReadS immediately), race
  with 5 players ~5 min, desync 0, core_mismatch 0. The CD data path rebuild
  stays open (framework).
- Lifted 2026-12-13: fork PR #2 (BenGlut, "cdrom: start a queued
  command after the ack, not inside it") fixes the cause – a command written during
  an unacknowledged INT started synchronously inside the
  acknowledgement; now 2000 cycles after it (like Beetle's CDCReadyReceiveCounter /
  DuckStation's UpdateCommandEvent). players = 8, MAX_PLAYERS 8.
- multitap_analog cause (2026-11-06): trace with a DualShock on the tap:
  the game sends 43 01, 45, 4C, 47 directly to slot A and never 43 00; in
  collective mode only 42 per slot (no hidden exit). On direct ports
  the full sequence runs (43 01, 45, 4C 01, 47, 4C 00, 46 00, 46 01, …) and
  ends. Deviations of the framework's responses (sio.c, modern SM) from Beetle
  (frontio.c DualShock):
  * 45: framework 03,<analog>,01,02,01,00 – Beetle 01,02,<analog>,02,01,00
  * 46 index 1: framework like index 0 (00,01,02,00,0A) – Beetle 00,01,01,01,14
  * 47 index ≠ 0: framework 00,02,00,01,00 – Beetle only zeros
  * 4C index 1: framework 04 – Beetle 07
  Whether these deviations cause the failure on the tap is not
  proven yet (fix + test needed, framework → consent).
- Fix (2026-11-06, approved by the user, psxrecomp sio.c, not committed):
  responses 45/46/47/4C after Beetle (45 layout, index-dependent tails for
  46/47/4C in the modern state machine; legacy path unchanged). New
  unit test sio_dualshock_config_replies_test ok; rumble/jogcon/negcon
  tests ok. 2 players direct: intro 457 decodes, menu, desync 0.
  Result on the tap: responses now equal to Beetle, the loop stays. Full
  trace: the first setup (slot A through tap method 1) runs completely
  including 43 00. As soon as the tap is in collective mode, the game starts a
  second setup: 43 01, 45, 4C 00, 47 01 once each per frame, never
  43 00. Cause open (game code/libpad or tap behaviour) → would need
  disassembly or an oracle with multitap+DualShock (DuckStation/Redux).
- Decision: game.toml [controller] multitap_analog = false (tap pads
  digital). Careful: the launcher's settings.toml overrides game.toml;
  if it says true, pad 1 on the tap is dead again. Netplay takes over the
  host's value (match_caps.multitap_analog).

### Phase 6 – graphics (2026-11-06)
- Existing options (framework, built-in mods, all "host_only" = per
  player, not in the netplay comparison): Internal Resolution (Native…8K,
  mod default 4x), Image Filtering (smoothing, texture filter Nearest/Bilinear/
  xBR, FMV filter, dithering Off/Native/Fine), CRT filter, Post Processing
  (FXAA, bloom, .pfx shaders), PGXP (perspective textures).
- Comparison from the same race save state (Mice N Easy, OpenGL): dithering off
  works (238k pixels slightly changed, pattern gone), perspective_texturing
  changes only large floor areas slightly, Bilinear/xBR work. No artefacts.
- Defaults: game.toml stays true to the original (4:3, no filters, no
  PGXP); the player chooses improvements through the mods. geometry_correction
  stays off/hidden (framework: known to be broken, cracks).
- FSR 1 (with consent, generic in the framework, psxrecomp uncommitted):
  EASU as a present mode (only when the picture is smaller than the output),
  RCAS as the first post stage. Mod Image Filtering: option "upscaling"
  (default/off/fsr1) and "fsr_sharpness" (0–100, default 90); game.toml
  `[video] upscaler`/`fsr_sharpness`; debug command `upscaler`. Per player
  (host_only, purely visual). Works only at a low internal resolution
  (1x/2x); at 4x it has no effect (nothing to upscale). Amplifies the
  PS1 dither pattern → recommended with dithering off. GL test gl_fsr 21/21.
- Widescreen: game.toml `[video] aspect_ratio` alone no longer works
  (widescreen has belonged to the mod catalogue since S1). New package mmr.widescreen
  (mods/preloaded/packages, plugin mods/plugins/mmr_widescreen.c): on
  activation it sets 16:9 or "Fit to window"; the framework renders native-wide.
  game.toml `[widescreen] gte_game_mode = true` needed, otherwise the race is
  detected as a 2D scene and shown in 4:3 with borders (game_mode 0).
- Missing polygons at the edge (solved): the floor/track renderers in the EXE
  (0x8001b6xx–0x8001eexx, 8 functions) read the SXY words through mfc2,
  combine them with AND and discard the polygon at `and mask 0xF3008600;
  bnez` (all X < 0, all X ≥ 512 or all Y outside). New generic
  cull kind in the framework `[widescreen.cull] sxy_read_sites`: an X read
  in the uncovered band [-m,0) counts as 0, in [W,W+m) as W-1; otherwise
  unchanged, identity at 4:3 (m=0). game.toml: 60 mfc2 sites,
  clip_edge_width = 512. Checked: accumulator dead after the branch, no
  further fold sites in the EXE, none in the overlays (the mask is missing there).
  A/B in the same picture (debug ws_margin 0 vs. 85): black share at the left
  edge 22.8 % → 2.2 %. At 4:3 without the mod x_margin 0.
  Only drawing affected (polygon list), game logic unchanged; in netplay
  the host's aspect ratio choice applies to all → deterministic.
  Old save states no longer fit after the rebuild (execution profile).
- Vs elimination: on Mice N Easy a player falling behind was eliminated at the bottom
  edge inside the 4:3 area – the elimination border stays that of the
  original (logic unchanged). In the wide picture you see more track at the
  sides → affects the visible area in Vs → netplay principle: plugin
  without a netplay class, the host plan applies to all.
- Netplay tests (2 peers locally, the second peer from build-release/peerB with
  its own mods/state.toml):
  - "local_view": in the plan comparison anyway with content_negotiation = true →
    content_mismatch (the framework counts local_view features in direct mode).
  - "host_only" (test): host 16:9, guest 4:3, whole Vs race desync 0 –
    technically possible but violates the principle → rejected.
  - Final (without a class): both 16:9, whole Vs race up to the result,
    desync 0; host 16:9 + guest 4:3 → the session does not start (content_mismatch).
- The HUD stays at the 4:3 positions (not moved to the wide corners).

### Disc
- Redump dump, 2 tracks: track 1 MODE2/2352 (data), track 2 AUDIO.
  → for netplay: require_cue = true, required_tracks = 2.
- PAL → 50 Hz.

### Phase 1 build (framework ~/Projects/psxrecomp @ d9605697)
- Fedora packages (dnf) needed/recommended in addition to the README:
  - present: gcc-c++, cmake, ninja-build, python3, pkgconf, git,
    SDL3-devel 3.4.18 (the system SDL3 is used), zlib-ng-compat-devel,
    libglvnd-devel (enough for OpenGL), vulkan-headers, vulkan-loader-devel,
    openssl-devel, libcurl-devel
  - installed later (2026-11-05): glibc-static (required for test fixtures: fixture_link.py reads
    libc.a, otherwise libc functions become abort() stubs → rc=-6),
    glslc (Vulkan shaders; without → Vulkan only a software stub), ccache (optional)
- Recompiler: 0 warnings. The runtime binary is called runtime/build/PSXRecomp
  (target psx-runtime). 1 warning, only in third_party/stb_image.h (GCC false alarm).
- regen_bios OpenBIOS: EMIT OK, 651 functions, 4 skipped (data words
  at 0xBFC095F8/0xBFC22674/0xBFC227D4/0xBFC227E4); output byte-identical
  to the committed generated/ → reproducible.
- The build writes into tracked files under overlay_toolchain/ (staging,
  compiler.txt → /usr/bin/gcc). Never commit in the framework.
- `PSXRecomp --help` prints no help but starts the runtime.
- ctest (161 registered): the upstream CI does NOT run ctest (only BIOS stamps,
  CLI release). Failures:
  - fixed by glibc-static: dma_gpu_list_cpu_hold,
    syscall_change_thread_self, syscall_closed_thread_context
  - still rc=-6, but upstream drift (the fixture does not provide new mod
    seams): interp_cop0_read_sample (psx_mod_immediate_patch),
    interp_refused_game_text (psx_mod_try_function_replacement)
  - upstream drift (tests do not match the source / harness link error):
    bios_module_build (undefined g_psx_func_override_hook), overlay_segment_keys
    + overlay_segment_gate (undefined psx_mod_memory_address),
    bundled_release_layout (package_title_release.sh instead of package_game_release.sh),
    mod_owned_display_controls, frame_interpolation_flip_source,
    gl_internal_scale_guards, native_wide_line_batching,
    overlay_candidate_capacity, aot_overlay_discovery
  - compile_overlays_static_tail: the error disappeared after the runtime build
    (the codegen hash header was missing before).
- Upstream commit 2026-11-05 "Expose dithering in the Image Filtering mod" –
  dithering can be turned off (relevant for phase 6).

### Host
- Nobara, present: dnf, gcc/g++, clang, cmake 4.3.0, ninja, python 3.14.8,
  pkg-config, git.

### Memory card / RAM addresses
| Address | Meaning | Source (cheat code, debugger, ...) | confirmed? |
|---------|-----------|------------------------------------|------------|

### Overlays
| File on disc | Load address | Loaded when | compiled natively? |
|----------------|-------------|--------------|-------------------|
| (no code in the EXE) | – | – | The EXE holds only the header word 5 at 0x80084B40; real EXE bytes end at 0x8006FF9C, BSS above that (corrected 2026-11-08) |
| MANIACS/BIN/INTRO.BIN (84352) | 0x80084B40 (slot 0) | intro/FMV | AOT (35 func., supplemental_entries=false) |
| MANIACS/BIN/FRONTEND.BIN (44288) | 0x80084B40 (slot 0) | main menu | AOT |
| MANIACS/BIN/GAME.BIN (247840) | 0x80084B40 (slot 0) | race | AOT (confirmed in RAM during the race) |
| MANIACS/BIN/CHARSEL.BIN (32024) | 0x80084B40 (slot 0) | character selection | AOT |
| MANIACS/BIN/TRACKSEL.BIN (124328) | 0x80084B40 (slot 0) | track selection | AOT |
| MANIACS/BIN/TOURNSEL.BIN (88800) | 0x80084B40 (slot 0) | tournament selection | AOT |
| MANIACS/BIN/SCRIPT.BIN (87528) | 0x80084B40 (slot 0) | story/texts | AOT (33 func., supplemental_entries=false) |
| MANIACS/BIN/MEMOIRS.BIN (50456) | 0x80084B40 (slot 0) | Memoirs | AOT |
| MANIACS/BIN/PRERACE.BIN (29976) | 0x800C1B60 (slot 1) | before the race (with GAME) | AOT + composition GAME+PRERACE |
| MANIACS/BIN/RESULTS.BIN (14488) | 0x800C1B60 (slot 1) | result (with GAME) | AOT + composition GAME+RESULTS |
| MANIACS/BIN/DOB_BIN.MNG (32 modules), SA_BIN.MNG (12 modules) | heap, changing (e.g. SA 0x8019B21C…, DOB 0x801AB668) | race | no – MUNG container, per entry one data block = code module; linked for 0x800C9880, on loading only J26 (j/jal into the module) relocated; interpreted (~4k instructions/s) |

Overlay evidence (SLES_019.21): table 0x800689B8, 16-byte records {slot, BIN*,
MNG*, id}; slot base table 0x8006331C = [0x80084B40, 0x800C1B60]; loader code
0x80047444..0x80047A68. Files are loaded completely including the 8-byte header (u32 id, 0).
Data track SHA256 ddfdbf86…a62166.

### Track editor – evidence (from 2026-12-14)

Tool: `tools/mmtrack/`.

**Disc inventory (PAL SLES-01921):**
- `MANIACS/TRACK/` holds 41 `.GT` (tracks, 370–1894 KB, sizes are multiples of 2048)
  and 37 `.TT` (51200 bytes each), all one after the other without gaps (LBA 190167–217778).
- There is no free space after any file. So through a disc overlay a changed track can
  be at most as large as the original (the rest is padded).
- `disc_sha256` for mod targets = SHA-256 of the data track file
  (psxrecomp `runtime/include/disc_content_hash.h`). Value of this disc: `ddfdbf86…a0d62166`.

**Load path (read statically in the EXE, proven in the code, not yet in the running game):**
- `0x80028D90` loads the track:
  - name through `0x8002FDD0(track & 0x3F, …)`, then `sprintf` with `"\MANIACS\TRACK\%s.GT;1"`
    (string `0x800634C0`),
  - then load through `0x8002BF70(path, 0, 0x8006512C, mode)`.
- The `.TT` is loaded there too (`0x800634F4`), but only when bits 6–8 of
  `*(0x80065A10)` == 3. The target is `0x800761A4`.
- `0x8002BF70` looks the file up with `0x80046DCC(&CdlFILE, path)`. Signature and use
  ({pos, size} on the stack, size rounded to sectors) match Psy-Q's `CdSearchFile`.
  The game takes **place and size from the ISO directory**, not from a table of its own.
  An overlay of the original size fits that.
- Open: whether the load size has a heap limit (mode 3 = streamed through the
  handler at `0x8006512C`). Relevant only when tracks are to become larger.

**Mod path proven in the game (2026-12-14, `python3 -m tools.mmtrack pack`):**
- Mice N Easy (first challenge track) = `RATMAZE1.GT`. Proven through the RAM: chunk 9
  is at `0x80190BD4` during the race, identical in both MUNG entries. Chunks 0 and 13
  were not found verbatim in RAM; they are probably rebuilt on loading.
- Test mod: all polygon colours in chunk 0 red, as a `disc_user` overlay (`offset = lba*2048`,
  padded to the original size), folder to `build-release/mods/installed/`, feature
  turned on in `mods/state.toml`. In the race the crumb decals and the wall edges are red,
  without the mod brown and grey. Floor and wall faces stay unchanged, so they come from
  other data (candidate: chunk 13, plan task 7). The mod path works.
- Netplay (LAN, delay, `content_negotiation = true`):
  - Both peers with the same package: the session starts, both show the red track,
    race ~25 s at full speed, tick 5554, desync 0, core_desync 0.
  - Guest without the mod: "LAN content differs between peers", `stall=content_mismatch`, no
    frame runs. So the mod is forced for all.
- Note on colours: for polygons with one colour per corner (kind 16/20/24/28) the
  last colour is not in the colour block but in a padding field of the corners (mm_model.py).
  `gt.py` no longer lets records grow but reports an error.

**Chunk 9 = AI racing line (proven 2026-12-14):**
- 20 bytes per node `{s16 x,y,z, u16 a, u16 next, s16 b, u32 distance, u16 w1, u16 w2}`,
  the same in both MUNG entries of all 41 tracks.
- `next` is the following node. On every track the nodes form a circle.
- `distance` is the way from the start, node 0 carries the lap length. On RATMAZE1
  node 1 is at 1378, which matches the distance from node 0 to 1.
- Change test through RAM, save state in a running race, chunk 9 is at `0x80190D1C`
  and is used directly. Driver positions: s16 x,y,z at `0x801694FC + i*0xC38`
  (only in this run, the heap changes with the opponents).
  - Nodes 6–8 (lower straight, y 6537) moved by +500 in y: AI drivers there on average
    at y 6903 instead of 6550, at most 7079.
  - The same change to chunk 11: no effect (6549 versus 6550).
- `a` (0/1) and `w2` changed on nodes 5–8 (a=0 or w2=24576): no measurable
  effect in 20 s (with w2 the AI spreads a little less, not conclusive).
  - `b`: almost always -1, only on NURSERY node 28 (→30) and RATMAZE2 node 1 (→2) a
    node number. Probably a branch, not proven.
  - `w1` is always 4096.
  - The fields stay unnamed (`gt.RacingNode`).

**Track editor part 7: spike on the racing line (2026-12-20, RATMAZE1, mod path, offscreen):**
- **Cell grid per section (proven in the code and in the game):** the section head carries a second
  grid: cell width/height u16 `+0xB0/+0xB2`, columns/rows u16 `+0xB4/+0xB6`, offset u32
  `+0xB8` (from the start of the section) to `columns × rows` records of 8 bytes (row by row).
  Position: local = M·pos/4096 + T (`+0x3C` matrix, `+0x50` s32 ×3) + `+0xBC` (s16 ×3); cell =
  local / cell size (`0x800276AC`). RATMAZE1 section 1: origin (4718, 5767), cell 525,
  20 × 10.
- Record: byte 0 flags (bit 0 = no roadway, `0x8002963C` then returns 0), byte 2 =
  **number of the line point you are heading for in this cell** (0xFF = none), rest open.
  The driver stores the record under its feet (`racer+0x2E0`, `0x800940DC`).
- AI progress (`0x8008FA38`): point from the cell under the driver; only when it is `next` or
  `b` of the current point does the AI move on. Driver structure: current points u32 at
  `racer+0xCC/+0xD0/+0xD4/+0xD8` (in the 0xC38 slot from the position: `+0x8E8…`).
- Consequence: **inserting points without relabelling cells breaks the AI** (drivers swing back and forth at the start
  or hang at point 0; proven by inserting after points 0, 1, 2; "append at the end and
  link in through next" hangs at point 0). Inserting after point 6 only worked by chance.
  Deleting (point 1, points 7+12) also worked without relabelling.
- **With relabelling it works:** cells of a stretch A→B are assigned to the nearest
  new partial stretch (number = its end point), then new numbers. Variant with
  17 points (2 extra points at the start, detour with 2 points 300 beside a 400 block,
  point 7 inside the block deleted): the AI drives whole laps over all points, at the block only on the
  detour side (y 7050–7250, line 7037, block up to 6737), 0 sample points inside the block.
  Netplay 2 peers with this mod: desync 0, core_desync 0 (1500 ticks).
- A distance of 300 is enough: at the detour the AI deviates from the line by up to about +200.
- **AI and obstacles:** with the original line the AI drivers got stuck on the edge of a visible
  400 block (height 600) (x ≈ 10200) instead of driving through.
- Chunk 20 (64 B per entry, getter `0x80029330` = `table[i*64 + j]`) does **not** belong to the
  line: only on RATMAZE1 and one other track are there as many entries as points.
- All 41 tracks: grid values other than 0xFF are below the number of points (checked by script).
- Test tools: `t7run.sh`, `t7slotrun.sh`, `t7drive.py`, `t7slot.py`,
  `t7retag.py`; without a monitor with `SDL_VIDEODRIVER=offscreen`.

**Chunk 11 (not proven):**
- 20 bytes per entry `{s16 x,y,z, s16 dx,dy (unit direction, 4096 = 1.0), s16 ?, u32 distance
  (24 bits used), u16 768, u16 819/410/1229/41, s16 -12851}`.
- The game registers it at `0x8002A474` (pointer `0x80065570`, count `0x80065574`).
- `0x8002A4B0` looks up the entry for a track distance, `0x8002A570` fetches entry i.
- Does not control the AI line (test above).
- Hypothesis: respawn points after a fall. Node 0 (9293, 10240) is 230 beside the
  player's start position (9284, 10010).

**Chunk 13:** build stamp, e.g. `.\ratmaze1..wed v8937 22/02/00 14:32:59`. The two
MUNG entries are two builds a few seconds apart. On BARBEQUE chunk 0
differs too.

**Start grid (spike part 8, 2026-12-20, RATMAZE1, mod path, offscreen):**
- Driver positions: slots 0xC38 apart from `0x80169F4C` (s16 x, y, z), the address is the same at
  every start. Tools `t8start.sh` (records positions from loading
  on, `t8poll.py`), `t8gas.py` (driving direction when setting off).
- Original grid RATMAZE1 (4 slots, player first): (9307, 9991), (9148, 10170),
  (9277, 10173), (9302, 10308), z -4194. The HUD shows 5 drivers; slot 4 holds no
  position (5th driver elsewhere, open).
- **Chunk 11 node 0 determines the start grid:** x +1000 → all slots exactly +1000.
  Direction (dx, dy) from (4096, 0) to (0, -4096) → all slots turned by the same angle around
  node 0 (offsets (14,-249), (-145,-70), (-16,-67), (9,68) with direction +x), and
  the player sets off in the new direction (-y instead of +x).
- Chunk 9 node 0 (racing line) by +1000: no effect on the grid.
- The offsets of the single slots are not in chunk 11 (probably in the code, per
  number of players); so single slots cannot be placed freely. Vs mode with 8 drivers
  not checked.
- The write trace (`wtrace`) does not record writes from overlay code (overlays built with
  `PSX_NO_DEBUG_TOOLS`); hence change tests instead of a trace.

**Track editor part 8: evidence (2026-12-20):**
- Real path: `export` RATMAZE1 → `start` x +1000, angle 270 → `pack` → mod `t8.e2e`, offscreen.
  Measured slots (10044, 10226), (10223, 10384), (10226, 10255), (10360, 10231) =
  `start.slots` ±1. Full speed: (10044, 10226) → (10044, 9611), so setting off in -y as turned.
  The race runs (LAP 1, the time counts). A whole lap was not driven with the tools
  (open).
- Floor detection under the original grids (start +1 unit, full check):
  `blocks.floors_xy` finds no horizontal floor under 29/41; track polygons (without
  the section shift) not within 500 under 14/41. Hence no floor note.
- Originals: BONUS1 start direction deviates by 101° from line 0→1 (original, no error; only
  a changed start is checked anyway).

**Track editor part 9: spike on decor (2026-12-20, RATMAZE1, mod path, offscreen):**
- Tools: generator `/tmp/.../t9/gen.py` (throwaway), `t9run.sh <name> <variant>`
  (race, screenshot at the start and per driving step). Decor shifts the heap, the driver slots
  are then no longer at `0x80169F4C`.
- **Back sides are missing:** the game draws free faces from one side only. Plates with
  reversed winding (same place) are invisible, and so are vertical boards with one winding
  (seen from behind). With both windings (second face a,d,c,b, normal negated)
  everything is visible. → Decor: every face twice.
- Visible side of a horizontal plate: ring counter-clockwise in x/y (like the original floors),
  with the normal (0, 0, -4096) = −(v1−v0)×(v2−v0).
- **Slanted (45°) and floating:** drawn, colour as set.
- **Edge length:** faces with edges of 1024, 2048 and 4096 are drawn, also partly outside
  the picture. But a plate 4096 long and 15 above the floor hides the driver as soon as it drives over the
  rear half (sorting by average depth). In tiles of 1024 (also 512, 256)
  the driver stays visible in all pictures. → Limit 1024.
- **Cells:** three boards in three cells (one across a cell border) all visible; hanging them into
  the cell of the face centre is enough. Section 0 instead of 1 for the same place: also visible.
- **Texture:** crumb texture (8, 8608) of a floor face as the template visible on a floating plate;
  half the UV gives visibly stretched crumbs. Glass plate (`lit`, kind 4) visible when vertical.
- **Load:** 2000 decor faces: p50 20 007 µs as without the mod (fps 29.7), heap tail 325 832 → 213 832
  (exactly the data growth). 4000 faces in section 1: format limit of the tree indices (`insert`
  reports "polygon 65557 … limit 65534").

**"Surface flags" in chunk 0 (structural finding 2026-12-14; corrected 2026-12-22, part 13):**
- **Correction:** "always 0 for quads" was a reading error: `+0x26` was read. The surface word is
  at `+0x1E` for triangles **and** quads (for quads the pad of the 4th corner) and is never 0. Layout and
  meaning: "Part 13: findings in the code". `gt.py` is corrected (62921e9), and so is `tools/mm_model.py`
  (it read `+0x26`).
  The following points are the old state.
- The u16 after the normal is 0 for all quads (kinds 4/12/20/28) on all 41
  tracks.
- For all triangles (kinds 0/8/16/24) it is `0xC000`, for some of them additionally with
  bits 6–11 and 0–5.
- So the groups in `mm_model.py track` mainly separate triangles from quads.
  Material (grip, wall, sound) is probably not there, or not only there.
- Candidates for the place that reads it: 2 accesses `lh/lhu 0x1E(...)` in the EXE, 26 in
  GAME.BIN (0x1E/0x26). Not evaluated.
- Candidates for material data: chunks 10, 12 and 15.
- `gt.Poly.surface_group` forms the group like mm_model, without a meaning.

**Chunk handlers (proven in the code, 2026-12-14):**
- Table `0x800650AC`, 23 entries (`0x80065108`), index = chunk type:

  | Type | Handler | Type | Handler | Type | Handler |
  |---|---|---|---|---|---|
  | 0 | `0x8002740C` | 9 | `0x80029474` | 15 | `0x800282C0` |
  | 1 | `0x80023FA0` | 10 | `0x800245F4` | 18 | `0x80029910` |
  | 2 | `0x80029700` | 11 | `0x8002A474` | 19 | `0x80028320` |
  | 4 | `0x80029224` | 12 | `0x80023870` | 20 | `0x80029300` |
  | 5 | `0x800293F8` | 13 | `0x80029130` | 21 | `0x8002937C` |
  | 6 | `0x8002A050` | 14 | `0x8002A648` | | |

  Types 3, 7, 8, 16, 17 and 22 have no handler.
- **Chunk 0** (`0x8002740C`): list of sections, number = chunk `count`, chained through
  `+0x00` (offset to the next section). Per section:
  - grid sizes at `+0x08/+0x0C/+0x10/+0x14`,
  - cell table through offset `+0x18` (`+0x14*+0x10` entries, entries ≠ 0 become pointers),
  - offset `+0xB8`,
  - objects: number `+0x9E` (u16), offset table `+0xAC`. Per object type byte `+6`; for type 1
    or 6–7 the offsets `+0x3C/+0x40` are converted.
  - The game turns all offsets into pointers. That is why chunk 0 is not in RAM verbatim.
  - After that comes `0x80027FB4`. Basis for plan task 6 (spatial index).

**Spatial index in chunk 0 (decoded 2026-12-14, `tools/mmtrack/spatial.py`):**
- Chunk 0 is a chain of sections. Their number is the chunk's `count`; this holds for all
  41 tracks.
- Section head, 0xCC bytes:

  | Offset | Content |
  |---|---|
  | `+0x00` | u32 section size (the last section may have 0) |
  | `+0x08` | u32 nx, ny, nz (grid size) |
  | `+0x14` | u32 nx·ny |
  | `+0x18` | u32 offset of the cell table |
  | `+0x1C` / `+0x30` | matrix 9×s16 + translation 3×s32: local → world (assumed, counterpart) |
  | `+0x3C` / `+0x50` | matrix 9×s16 + translation 3×s32: world → local (4096 = 1.0) |
  | `+0x9E` / `+0xAC` | objects: number (u16) and offset table |
  | `+0xB8` | another offset |

- Cell table: nx·ny·nz entries (u32) with index `ix + iy·nx + iz·nx·ny`. Every entry is
  the offset of a polygon list from the start of the table, 0 = empty. No list is shared by two
  cells.
- Assignment rule:
  1. Take the mean of all corners of the list.
  2. Convert it with the world→local transformation.
  3. Divide by 2048, round down, clamp to the grid.
- Result: all 5784 cells of all tracks are reproduced exactly. `spatial.build` gives
  the original bytes for all 82 MUNG entries.
- Consequence for finding lists: the list starts from the cell table are authoritative.
  - The earlier heuristic (like `mm_model.py`) lost a whole list on STUDENT (0x1E200,
    171 polygons of kind 0, with a GPU code outside 0x20–0x3F).
  - On RESTAURA it found a false hit 0x24 before the real list.
  - Now 237 771 polygons are found in entry 0 of all tracks.
- Sections without a grid (nx=0, moving parts?) have their polygons only through the
  object table. That one is still read heuristically.
- Proven by comparing data and by the handler `0x8002740C`, not by a test in the game.
  Because `build` is byte-identical, no functional substitute proof is needed.

**Further chunks and `.TT` (inventory 2026-12-14):**
- Chunks in entry 0 of all 41 `.GT` (type: record size, number):

  | Type | Size, number | Type | Size, number |
  |---|---|---|---|
  | -3 | 8 B, 7–98 | 12 | variable, 34 tracks |
  | 1 | variable, 1–167 | 13 | build stamp |
  | 2 | 24 B, 3–4; twice per entry, differs between the entries | 14 | 16 B |
  | 4 | 64 B | 15 | variable, 37 tracks |
  | 5 | 8 B | 18 | 4 B, always 44 |
  | 6 | 16 B, 36 tracks | 19 | variable, 1–3 |
  | 9 | racing line | 20 | 64 B, 2–283 |
  | 10 | variable, 40 tracks | 21 | 64 B |
  | 11 | 20 B | 22 | 8 B, 1–3, without a handler in the table `0x800650AC` |

- Except for 0, 2, 10 and 13 all chunks are the same in both MUNG entries.
- Handler addresses: see the table above. The meaning is not proven.
- `.TT`: 37 files of 51 200 bytes each. There is no `.TT` for BONUS1–4.
  - Layout: MUNG, 2 entries with one chunk of type 0 each (count 1, 24 008 bytes of payload).
  - Head u16 `0, 342, 20000, 512`, then about 1200 records of 20 bytes with slowly
    rising values.
  - The two entries differ.
  - The file is loaded only when bits 6–8 of `*(0x80065A10)` = 3 (target
    `0x800761A4`).
  - Hypothesis: ghost or replay recording for Time Trial. Not proven.

**State of track editor part 1 (2026-12-14):**
- Finished and proven:
  - Reading and byte-identical writing of all 41 `.GT`.
  - Packing as a disc overlay mod; the game loads it, also in netplay.
  - Racing line (chunk 9, the AI follows it).
  - Spatial index: assignment and rebuild byte-identical.
- Open: start grid, surface and material data, chunk 11 (respawn points?), smaller
  chunks, `.TT`, adding polygons (the section structure then has to be laid out anew).
- Proposal for plan part 2 (changing + Blender):
  1. Blender add-on: import and export of a track through `mmtrack`. Move corners,
     change textures/UV/colours, racing line as a curve. Export calls `spatial.build` and
     `pack`.
  2. Size rule: the track must not become larger than the original. At first only
     changes without new polygons.
  3. Then add and remove polygons. For that rebuild sections (head offsets
     `+0xAC/+0xB8`, objects) and make room on the disc (clear up a mod mechanism for larger
     files).
  4. In parallel: prove start grid and material with change tests (find the driver structure through
     pointers).

**Derived values (track editor part 2, 2026-12-14, `tools/mmtrack/derive.py`):**
- **Polygon normal:**
  - Probably −(v1−v0)×(v2−v0), normalised to 4096 (for quads too the first three corners).
  - The rule is exact only for 29 % of the triangles (rounding) and 78 % of the quads.
  - Angle to the stored normal over all 41 tracks (about 237 700 polygons):
    - 111 381 below 0.05°,
    - 89 338 below 0.5°,
    - 30 489 below 2°,
    - 4265 below 10°,
    - 2227 above that,
    - 3 flipped.
  - 64 polygons are degenerate.
  - So the normals were calculated before the corners were quantised. Single ones deviate
    more, perhaps on purpose.
  - 4143 stored normals have the length 4088 instead of 4096.
- **Distance of the racing line:**
  - 3D sum along `next`, node 0 = lap length.
  - Recalculated with rounding down it is exact to at most 4 units (0.9 %), but not byte-identical.
  - NURSERY (branch at node 28) deviates by up to 668. The rule for branches is open.
- **Consequence for the build:**
  - Stored values stay as long as nothing changes.
  - If a polygon is only moved (same orientation ±0.05°), its normal stays.
  - Otherwise it is calculated anew.
  - Distances are calculated anew only when the line has changed.
  - Lines with a branch are refused.

**Textures of the tracks (2026-12-14, `tools/mmtrack/vram.py`):**
- Both MUNG entries carry the same VRAM tiles, laid out the same way on all 41 tracks.
- Textures by (tpage, clut) over all tracks:
  - 4688 combinations: 4687 with 4 bit, 1 with 8 bit, none with 15 bit.
  - Reading and writing back all textures unchanged gives a byte-identical VRAM (41/41).
  - One texture (FLYONBY, page y 0) lies outside the track's own tiles. It comes from
    shared VRAM and cannot be edited.
- Writing rule:
  - Every colour is set to the nearest colour of the existing palette; on a tie
    the smallest index counts.
  - Alpha < 128 gives colour 0 (transparent).
  - Unchanged texels keep their index.
  - Several textures can share texels (same page, other CLUT). Painting over them then
    affects all of them.

**Game test part 2, task 4 (2026-12-14, incomplete):**
- The mod is loaded; this is proven:
  - The changed polygon records from chunk 0 are in the game's RAM (20 of 20 samples found, original 0).
  - The GPU VRAM in the texture area (x 512–575, y 128–255) equals the built mod in 8192 of 8192 halfwords.
- Chunk 0 is **not** the track that is driven:
  - Test: floor at the start (x 8500–10500, y 9600–10900, 78 corners) raised by 400, so a good half of the wall height. In the fly-by and in the race floor and walls stay unchanged.
  - The drivers drive through this area with an unchanged z = -4194.
  - The raised polygons (kind 12, texture `0008_2160`) are the crumb decals. This fits the finding from part 1: colouring chunk 0 red colours only crumbs and wall edges.
  - Consequence: floor, walls and collision are in other data. Candidates by size: chunk 12 (24 904 B), 10 (9 336 B), 15 (2 708 B). Not proven.
- Textures:
  - Bounding box rectangles overlap across texture borders. `0008_21a0` (5 polygons) has the rectangle (0,128,128,128) and so covers texels of `0008_2160`.
  - Solved: only texels that the UV triangles really cover are exported and written (`vram.coverage`).
  - A changed texel that another texture with another palette also uses is an error in the build.
  - Palettes are never overwritten (`Vram.protect`).
  - Cross-check with the disc: export+build byte-identical for 41 of 41 tracks.
- Driver array in the race: 5 slots of `0xC38` bytes each. The base changes with the opponents (seen: `0x80169FC8`, `0x8016AD68`, `0x80169F4C`). The s16 triple there follows the racing line with a fixed z; whether it is the body position is not proven.

**Research: floor, walls, collision in RATMAZE1 (2026-12-14, mod tests in the fly-by and at full speed):**
- Live changes in RAM after loading have no effect (floor, boxes). The game builds its own data on loading. Valid tests work only through a changed `.GT` as a mod.
- **Floor** = a plane object in section 1 of chunk 0 (object 0, type `0x3483`, 52 bytes):
  - Layout: origin (4719, 5767, -4194), width 10485, depth 5242, matrix, translation (-4719, -5767, 4194).
  - Test: z and translation raised by 400. The walls look lower, the drivers stand at z = -4594.
  - Proven: the plane is picture and floor height at once.
  - Behind the edge (x > 15204) you fall down to z = 0.
- **Visible walls** = polygons in chunk 0:
  - Test: all corners at z = -4948 raised by 300. The walls become higher.
  - Wall piece 34 turned across the track as a barrier: the barrier is visible, but the player's figure and the AI drive through it.
  - Proven: chunk 0 polygons are no collision.
- **Wall collision** hangs on the box objects (type 1, 100 bytes; section 1 has 36 of them):
  - Driving straight on at full speed the player's figure stops at x ≈ 15095. That is in front of box 4 (x 15122–15286).
  - Box 4 moved inwards by 1000: the figure drives through the new and the old place and falls off the floor edge at 15204.
  - Proven: box 4 is the end wall.
  - At the new place it did not collide because the wall line comes from the footprint polygon. The polygon had not been moved along. Cleared up in the section "Wall collision: code" below.
- The edge planes in sections 2–5 (rotated, type `0x3483`, e.g. x = 15204) are not the end wall: moved by 1000, nothing changes.
- The AI drivers do not check walls; they drive through boxes and barriers.
- Chunk 15 set to zero in RAM: no visible effect (not conclusive because of the first point).
- Chunk 12 = 2 size-prefixed blocks. The handler `0x80023870` puts them into an array at `0x800702E4` (step `0x268`); probably models. Not proven.

**Second grid per section (code proven 2026-12-14, meaning partly open):**
- Function `0x800276ac(section, point, out)`:
  - Converts the point into section coordinates with the world→local matrix (`+0x3C`, `+0x50`) and adds the offset `+0xBC/+0xBE/+0xC0`.
  - Divides by the cell size `+0xB0/+0xB2`. The number of cells is at `+0xB4/+0xB6`.
  - Returns the pointer `+0xB8 + 8*(y*nx+x)`. Into `*out` it writes the 8×8 sub-position in the cell (byte = sy*8+sx).
- RATMAZE1, section 1:
  - 20×10 cells of 525 units, offset (-101, -82, -754). This covers the floor area (10485 × 5242).
  - Table at payload `0x22a98`, directly after the 36 boxes, up to the end of the section.
- Cell entry, 8 bytes `00 10 NN KK 00 00 00|01 00|01`:
  - NN (0–13) follows the course of the track. Assumption: nearest racing line node (14 nodes), so progress or placing. Not proven.
  - KK has the values 0, 1, 2, 3, 6, 8, 0x0b, 0x0c, 0x0d. Meaning open.
  - The last two bytes are flags. Meaning open.
- The other sections: section 0 has 10×9 cells of 2098; the edge sections 2–5 have 40×2 or 20×2 cells of 263.
- In the EXE only the loader `0x8002740C` reads the fields `+0x9E/+0xAC`. But the physics in `GAME.BIN` read them every frame (see below).

**Wall collision: code (proven 2026-12-15, disassembly plus mod test):**
- The race code is in the overlay `MANIACS/BIN/GAME.BIN`. It has no head and is loaded to `0x80084B40`.
- The physics function per driver is `0x8008746C` (about 19 KB).
  - The position is a 32-bit value at `+0/+4/+8`; divided by 32 it gives world coordinates.
  - The function runs over all sections (`0x80065050`) and their objects (`+0x9E` number, `+0xAC` table).
  - It branches by the type byte `+6 & 0x7F`:
    - 3 = floor plane;
    - 2 = infinite plane (normal `+0..+4`, distance `+8`);
    - 5 and 4 = not evaluated yet;
    - 1, 6 and 7 = box, code from `0x8008A1FC`.
- Box check:
  1. Pre-filter with the box rectangle. In x and y a margin of 245 applies, in z the span from min-1960 to max+245.
  2. Then follows the edge tree behind `+0x40` (function `0x80086990`). Type 7 has an additional tree behind `+0x3C`.
     - In the file the pointer is relative to the box. For box 4 it is `0x44`, so the tree follows directly after the head.
- Tree nodes, 8 bytes `u16 poly, u16 flags, s16 a, s16 b`:
  - `poly × 4` is an offset from the polygon area of the section. On RATMAZE1, section 1, the area is at section+0x114. The pointer is found through a chain from `+0x18`.
  - `flags & 3` and `flags & 0x40` choose an edge of the polygon. The edge table is at `0x8001ADA0`; triangles have edges 0–2, quads 4–7 with the corner order 0-1-3-2.
  - `flags & 4` and `flags & 8` mark leaves.
  - a and b are child indices.
  - The check is two-dimensional (cross product in x/y). The z values count only in the pre-filter.
- Box 4 refers with 4 nodes to a quad (kind 4) at payload `0x1CFB0`. Its corners are exactly the box rectangle (15122/15286 × 8348/10527, z = -4194). So the wall is the border of this footprint polygon.
- Mod tests (straight on at full speed):
  - Box rectangle and footprint polygon both moved inwards by 1000: the figure stops at x ≈ 14113 instead of ≈ 15100. **The wall is moved.**
  - Only the polygon moved: the figure drives through both lines and falls down behind the floor edge. So the pre-filter with the rectangle is needed.
- Consequence for the editor: a wall consists of the box object (rectangle plus edge tree) and the footprint polygon in chunk 0. When moving, both must move along. For new walls the edge tree has to be created.
- Leaves (code `0x800870E8`/`0x800871AC`):
  - When the search ends at a leaf, the game creates a hit (array `0x800C0928`, 0x38 bytes each). At `+0x34` is the child value.
  - -1 means free. Any other value is a polygon index and means solid; the physics remember this polygon (driver `+0x70/+0x74`).
- All 36 objects of RATMAZE1, section 1, evaluated:
  - 35 boxes (type 1) and 1 floor plane.
  - 32 trees are the template for a convex quad: chain of 4 nodes, flags `0x48, 0x49, 0x4A, 0xDF`, a = next node, b = -1. In the last node a is the polygon index.
  - 3 trees have 14–16 nodes.
  - The bits 0x10, 0x80 and 0x100 appear only on leaf nodes. The tree code does not read them. When creating trees they are set as in the original.
- Test slanted wall: corner 1 of the footprint of box 4 set to x = 14122, the rectangle pulled along.
  - The figure hits the slant at x ≈ 14335 (y 9947), slides along it and comes to rest in the corner (15114, 8301).
  - Proven: slanted edges work, sliding along the edge works.
- Open:
  - types 4 and 5;
  - whether the polygon area is at +0x114 in all sections (code: chain from `+0x18`, see `0x80088F10`).

**Walls and floor in the editor core (task 4, 2026-12-15, `tools/mmtrack/objects.py`):**
- The base of the polygon indices is the first occupied cell of the cell table, in table order. This is how the code at `0x80088F10` runs.
  - When polygons are moved into other cells, the base can change. The build then recalculates the tree indices and leaf values.
  - If the base were behind a footprint, that footprint could not be reached, because the indices are unsigned. The build reports this.
- Check over all 41 tracks:
  - 4410 objects with an edge tree. Every tree reference hits a polygon start.
  - Export/build byte-identical 41/41.
- Only 368 trees are the template of 4. 4042 are real BSP trees:
  - a = next node, b = later node;
  - up to over 4000 nodes (RUNONCAR);
  - mostly behind `+0x3C` (1806 trees, `+0x40`: 836).
- What the `+0x3C` trees stand for exactly (floor, ramps?) is open. The code calls the same edge test for them.
- Consequence for part 2: template walls can be reshaped freely as long as they stay convex with the same winding. Move polygons of large trees only together. Creating BSP trees anew belongs to part 3.
- Floor: `floors` in `track.json` (all type 3 planes); z and translation change by the same amount.

**Game test of the changed track (part 2, task 5, 2026-12-15):**
- RATMAZE1 changed only through the track folder (`export`, a script changes `track.json` and one PNG, `build`/`pack`):
  - floor section 1: z -4194 → -4394 (200 higher);
  - end wall: footprint of box 4 and all 71 polygons in its rectangle moved inwards by 350 (-x);
  - texture `0008_21a0`: checkerboard (1076 texels) in the brightest existing palette colour;
  - racing line nodes 6–8 (lower straight): y 6537 → 7037.
- The build refuses the end wall by 500 (as in the plan): list 41 (its centre moves) ends up in the same grid cell as another list. 450 and 400: the same message for another list. 350 builds cleanly. Limit of part 2 (no new grid cells), the message is understandable.
- Two builds and two packages from the same folder: byte-identical (`.GT` sha256 `ae72f6cb…`).
- Single race (Mice N Easy):
  - The player's figure stands at z = -4394 (before -4194). The floor follows.
  - Driving straight on it stops at x ≈ 14765 (before ≈ 15095, wall 350 further in). In the picture the wall is visibly further in.
  - The GPU VRAM (x 512–575, y 128–255) equals the mod in 8192 of 8192 halfwords; 439 changed halfwords, all as in the mod.
  - AI on the lower straight (x 9000–11500, 40 s, 4 AI slots): with the mod mean y 7022 (6961–7129), without the mod 6537 (6507–6597). The AI follows the new line.
- Netplay (LAN, 2 peers, delay): peer B ran from a second copy of the program (symlinks, its own `mods/`), with a separately built package (byte-identical to A).
  - Vs with 2 players on Mice N Easy; both peers have the floor at z = -4394 in RAM.
  - Both figures at full speed: they stop at the new wall (x ≈ 14760).
  - Player 1 drives the track, player 2 stays behind: round decided (wins 1:0).
  - Tick 12 361, desync 0, core_desync 0, core_mismatch_ticks 0 on both peers.
- Not tested: Vs with 2 local pads without netplay (the netplay Vs is the same game with 2 pads; multitap input cannot be scripted locally).

**Track editor part 3a: memory limit (tasks 1–2, 2026-12-15):**
- Load path:
  - `0x80028D90` gets the file name through `0x8002FDD0` from the track table `0x8006581C` (41 entries of 12 bytes: display name, file name, flags).
  - Then `0x8002BF70(path, 0, 0x8006512C, mode)`: CdSearchFile `0x80046DCC`, job (malloc 0x18) into the queue `0x800656C0`. Mode ≠ 0 → kind 3 (streamed, jump table `0x80063614` → `0x8002ADB0`).
  - The lower nibble of the flags (`+8`) chooses the vehicle figure file through `0x8002FE54` (`SKATE/RIDE/RUNSL/RUN.GC` under `\MANIACS\DATA\`).
- Heap (first fit, `0x8004AB74`): head `*(0x8006959C)`, start `0x800C9878`, end `*(0x80050ECC)` = `0x801FFF00` (≈ 1.27 MB). Block `{size, prev, next}`, data from +0xC. No room → `break` (crash), no clean error.
- `.GT`: the game streams the file. The VRAM and sound parts go into VRAM/SPU. In the heap exactly **one** data block of one entry remains in its exact size (FLYONBEE 468 112 = largest, BONUS3 141 376 = smallest).
- Free room at the end of the heap in the race (tail; gaps in between ≤ 5 KB):

  | Mode | Track (data block) | Tail free |
  |---|---|---|
  | Time Trial, 1 driver | RATMAZE2 (262 708) | ≈ 533 KB |
  | Challenge, 5 drivers | RATMAZE1 (186 476) | ≈ 335 KB |
  | Challenge, 5 drivers | FLYONBEE (468 112)¹ | 161 080 |
  | Vs 1P (2 drivers) | FLYONBEE | 299 600 |
  | Netplay 8 peers, 5 figures | RATMAZE1 | 325 552 |
  | Netplay 8 peers, 5 figures | FLYONBEE | 150 636 |
  | Netplay 8 peers, 5 figures | GREENHOU (461 204) | **43 340** |

  ¹ Track table in RAM redirected to FLYONBEE through the debug server (measurement only).
- Netplay runs: 8 peers, desync 0 / core_desync 0. Tail on GREENHOU stable for 40 s in the race (43 340), new small blocks come from gaps.
- The character selection limits different figures (after 5 different ones the others are crossed out). So the game calculates its budget before the track selection.
- Model: tail ≈ K(vehicle type, drivers, figures) − data block − small track remainder (≈ 7.5 KB difference RATMAZE1/GREENHOU).
  - Type 0 (runners, figure blocks ≈ 60 KB): K ≈ 505–512 KB with 8 players.
  - Type 2 (bees and others, figure blocks ≈ 31 KB): K ≈ 619 KB.
  - The worst mode is 8 players with 5 different figures.
- Result (user, 2026-12-15: variant A, limit per track, 16 KB reserve):
  - Every track measured in the worst case: Vs through netplay, 8 peers, 5 different figures (8P). Bonus tracks (challenge only): 5 drivers, track table in RAM redirected (H5).
  - "free" = tail in the race in bytes. "Type" = flags & 0xF (vehicle type: 0 RUN.GC, 1 RUNSL.GC, 2 RIDE.GC, 3 SKATE.GC).
  - Figures (code 0x80034440..0x800347BC, allocator trace `fntrace` + heap runs, 2026-12-15). Per different figure (at most 5):
    - data block of the vehicle `.GC` (12 entries, index = figure; grid of the character selection by column: row c%4, column c//4);
    - entry from `MANIACS/BIN/SA_BIN.MNG` (same index, for all vehicles: 18 816, 13 640, 13 248, 17 456, 16 648, 4 224, 10 624, 11 728, 9 440, 13 392, 10 544, 17 376);
    - 16·(1 + three skeleton counters) in one shared block (counters in the data block at structure+0x18, structure at 0 or behind the 0xFFFFFFFE head; the same in all four `.GC`: 12/12/0, figures 7 and 11 13/13/0, figure 9 16/16/0).
    - Per driver: 1156 + 140·n, n = counter + 2 (+1 for figure 8), function 0x800346C8, table 0x80076664 + 0x268·figure (+0x21C). SKATE and RIDE have a fixed surcharge per driver (408 and 1248) that cancels out.
  - The 8-player runs drove the drivers 4 4 1 5 2 2 6 6. "Figure surcharge" = heaviest choice (5 figures, the 3 remaining drivers on the one with the largest driver block) minus the measured choice; bonus: heaviest 5 − lightest 5.
  - Bees (RIDE.GC): the blocks land in other gaps; free was up to 1 776 below the model. "Placement" subtracts that (`LAYOUT`).
  - "Limit" = max(0, free − figure surcharge − placement − 16 384) = allowed growth of the data block (`tools/mmtrack/limits.py`).
  - Cross-checks: GREENHOU in two sessions and RATMAZE1 fresh/after several races equal to the byte. Several races one after the other do not distort anything.
  - Tightest tracks: SCALECTR, CROQUET, GREENHOU may not grow at all: even with the original only 7 476 / 10 032 / 13 160 stay free in the worst case (measured, figures 0 2 3 4 9 9 9 9), less than the 16 KB reserve. 19 tracks are below 32 KB.
  - Check runs with the worst choice (8 peers, desync 0), free measured / model: SCALECTR 7 476 / 7 348, CROQUET 10 032 / 9 904, GREENHOU 13 160 / 13 032, FLUME 45 096 / 44 936, SK8BOARD 94 796 / 94 668, RAMPSTEP 172 104 / 171 976, JETSKI 253 784 / 253 844, FLYONBEE 124 688 / 126 336. Otherwise the model is 128–160 on the careful side (the skeleton block sits in an earlier gap). With figures 0 0 8 8 9 9 10 11: RATMAZE1 321 680 (model +160), FLUME and SK8BOARD exact, FLYONBEE 1 776 below.

  | No. | File | Type | Mode | free | Figure surcharge + placement | Limit |
  |---|---|---|---|---|---|---|
  | 0 | BATH | 0 | 8P | 119716 | 30308 | 73024 |
  | 1 | JETSKI | 2 | 8P | 278144 | 26076 | 235684 |
  | 2 | DARKROOM | 0 | 8P | 151596 | 30308 | 104904 |
  | 3 | GREENHOU | 0 | 8P | 43340 | 30308 | 0 |
  | 4 | FIGEIGHT | 0 | 8P | 63420 | 30308 | 16728 |
  | 5 | FLYONBEE | 2 | 8P | 150636 | 26076 | 108176 |
  | 6 | HANDHURD | 0 | 8P | 130076 | 30308 | 83384 |
  | 7 | CROQUET | 0 | 8P | 40212 | 30308 | 0 |
  | 8 | SLICDICE | 0 | 8P | 80872 | 30308 | 34180 |
  | 9 | TOYSWEEP | 0 | 8P | 76120 | 30308 | 29428 |
  | 10 | KIDPARTY | 0 | 8P | 54540 | 30308 | 7848 |
  | 11 | DIY | 0 | 8P | 132640 | 30308 | 85948 |
  | 12 | CONSOLE | 0 | 8P | 48452 | 30308 | 1760 |
  | 13 | SK8BOARD | 3 | 8P | 124160 | 29492 | 78284 |
  | 14 | RUNONCAR | 0 | 8P | 59572 | 30308 | 12880 |
  | 15 | DOMESTIC | 0 | 8P | 62172 | 30308 | 15480 |
  | 16 | OPERATIN | 0 | 8P | 51012 | 30308 | 4320 |
  | 17 | FROZENPO | 0 | 8P | 49984 | 30308 | 3292 |
  | 18 | RAMPSTEP | 2 | 8P | 196276 | 26076 | 153816 |
  | 19 | BATHROOM | 0 | 8P | 73580 | 30308 | 26888 |
  | 20 | STUDENT | 0 | 8P | 82724 | 30308 | 36032 |
  | 21 | LASER | 0 | 8P | 101512 | 30308 | 54820 |
  | 22 | TRAIN1 | 0 | 8P | 53236 | 30308 | 6544 |
  | 23 | FLUME | 1 | 8P | 78348 | 33412 | 28552 |
  | 24 | ROLLERCO | 0 | 8P | 120920 | 30308 | 74228 |
  | 25 | WEBWARS | 0 | 8P | 79236 | 30308 | 32544 |
  | 26 | WARGAME | 0 | 8P | 146488 | 30308 | 99796 |
  | 27 | RESTAURA | 0 | 8P | 47892 | 30308 | 1200 |
  | 28 | NURSERY | 0 | 8P | 62760 | 30308 | 16068 |
  | 29 | SCALECTR | 0 | 8P | 37656 | 30308 | 0 |
  | 30 | SCAFFOLD | 0 | 8P | 203984 | 30308 | 157292 |
  | 31 | BARBEQUE | 0 | 8P | 52860 | 30308 | 6168 |
  | 32 | RATMAZE1 | 0 | 8P | 325552 | 30308 | 278860 |
  | 33 | JAP | 0 | 8P | 60472 | 30308 | 13780 |
  | 34 | TURBOTUR | 2 | 8P | 210132 | 26076 | 167672 |
  | 35 | TRAIN2 | 0 | 8P | 87912 | 30308 | 41220 |
  | 36 | RATMAZE2 | 0 | 8P | 232712 | 30308 | 186020 |
  | 37 | BONUS1 | 0 | H5 | 363216 | 50028 | 296804 |
  | 38 | BONUS2 | 0 | H5 | 341188 | 50028 | 274776 |
  | 39 | BONUS3 | 0 | H5 | 375636 | 50028 | 309224 |
  | 40 | BONUS4 | 0 | H5 | 363692 | 50028 | 297280 |

- So `pack` does not check the file size but the largest data block of the entries against original + limit (the VRAM and sound parts are not in the heap). Which of the two entries the game takes is open; the larger one counts.
- Evidence for the plugin path (task 5, 2026-12-15, Challenge Mice N Easy, 5 drivers):
  - RATMAZE1 with +300 000 bytes of data block (file 1 046 528 instead of 448 512), marker in the last 64 bytes; package through `pack` (plugin `mmr.track.ratmaze1`, resource `gt`).
  - Heap: data block 486 476 (original 186 476); the marker is at the end of the block in RAM (`0x801E57F8`). Driven for 42 s, stable; `mmr_tracks.replace_failed` never counted.
  - Free in the race 18 156 / 25 820 / 32 900 in three runs; without the mod 329 400. The spread comes only from the changing opponents (figure blocks of different size); after subtracting it the heap grows by exactly the 300 000. Hence the figure surcharge.
  - Cross-check of the overlay path (unchanged RATMAZE1, original size): data block 186 476, fly-by and race as without the mod.
  - With the figure correction the limit for RATMAZE1 is 298 680; `pack` now refuses a package with +300 000. After the complete figure model (review, 2026-12-15) it is 278 860; the evidence with +298 000 / +300 000 ran with lighter figures and lies above today's limit.
- Evidence Vs/netplay (task 6, 2026-12-15, test package RATMAZE1 +298 000 bytes of data block, just below the limit 298 680, marker at the end of the block):
  - Two separately built packages (`pack` twice) byte-identical (`diff -r` empty).
  - 8 peers (netplay, 5 figures): data block 484 476, free in the race 27 552 (= 325 552 − 298 000, exactly as predicted from the measurement). Marker on peers 0/3/7 in RAM. 60 s full speed of all 8: desync 0, core_desync 0.
  - 2 peers, guest from its own copy of the program (`build-release/peerB`, symlinks, its own `mods/` with a separate package): Challenge, marker on both peers, one lap of the leader in 48.90 s, tick 10 528, desync 0, core_mismatch_ticks 0. Free in the race 16 616 (opponents with heavy figures). That is 448 bytes below the model (325 552 − 298 000 − 10 488 = 17 064): the figures' side blocks (≈ 1.3 KB) are missing in the surcharge. At the limit (+298 680) ≈ 15 936 would stay free, so less than the 16 KB reserve; for the stack effectively ≈ 14.7–15 KB remain. The user chose the complete surcharge (2026-12-15): see the figure model above; with it the limit for RATMAZE1 is 278 860.
  - Guest without the package and guest with another package (overlay of the original size): start refused, "LAN content differs between peers; choose matching mods, options and media before restarting.", then `stall=content_mismatch` and back to the lobby.
  - Overlay package and plugin package for RATMAZE1 on at the same time: the plugin wins (data block 484 476, marker in RAM). There is no warning about the double assignment.
  - File 1 byte above the limit: `pack` stops (exit 2) and writes nothing: "the track is too large: data block 485157 bytes, 1 bytes over the limit (original 186476 + allowed 298680 = 485156 bytes, measured in the worst mode)".
- Netplay desync (finding, 2026-12-15): in the first 8-player measuring session the match broke off on LASER after 10 clean races. Peer 3 deviated from sim 138 658 on; CPU, RAM and dirty equal, only `clk` and `tim` different (clock/timer). Then "returning to lobby" on peer 3, the others reported that it left. LASER ran cleanly in the second session. 8 instances on one machine, debug server input only on the host. The logs were in the scratchpad (`desync_2026-12-15/`), cause open (see open questions).
- Variant C, 8 MB (examined; built in part 3b, see below):
  - The framework already has the built-in package `psx.8mb-ram` (`psx_mod_set_main_ram_8mb`, can also be forced through `[[requirement]]`). The netplay checksum takes the real RAM size; the host plan applies to all.
  - Game: heap start fixed at `0x800C9878` (lui/addiu in `0x8004AB74`), end = data word `0x80050ECC` (`0x801FFF00`), only read (allocator `0x8004ABEC`, free check `0x8002B498`). Stack: the start code `0x80050EDC` sets `$sp = 0x801FFFF0`, so it grows into the rest of the heap.
  - At the start a plugin would have to set `$sp` to `0x807FFFF0` (instruction hook after `lui/ori $sp`, site in `game.toml` `mod_instruction_sites`) and the heap end to `0x807FFF00`: about 6 MB more heap.
  - Open: whether the game relies on the 2 MB mirroring; how much the 4× larger netplay snapshots burden the rollback. `0x80050F48` calculates the size of the libc heap (`0x80050EC4`) with 2 MB; whether that one is used is open.
- Part 3b, 8 MB (built from 2026-12-15):
  - Spike (2026-12-15): RATMAZE1 +1 500 000 bytes of data block (file 3.4 MB) with the heap in 8 MB. Single player: block 1 686 476 at `0x8016CFFC`, marker at the end in RAM, lap driven, 5.1 MB free. 8 peers (delay sync), figures 0 2 3 4 9 9 9 9: 50 ticks/s, desync 0, free 5 086 828 (model 5 086 700). 2 peers rollback, separately built byte-identical packages: 50 ticks/s, desync 0, core_mismatch_ticks 0, marker on both.
  - Plugin `mmr.ram8.heap` (`mods/plugins/mmr_ram8.c`, site `0x80050EEC` in `game.toml`), package `mods/preloaded/packages/mmr.ram8` (feature `heap8`, hidden, requires `psx.enhancement.8mb-ram`). Checked 2026-12-15 (frame 300 after the start): without mods heap end `0x801FFF00`, no counter; only `heap8` on: log "8mb-ram activated implicitly (required by mmr.ram8/heap8)", heap end `0x807FFF00`, `mmr_ram8.applied` 1; only `8mb-ram` on: RAM separate (0x1FFF00 ≠ 0x7FFF00), heap end stays `0x801FFF00`, Challenge RATMAZE1 loads (4.4 s) and drives normally.
  - Evidence with real packages (2026-12-15, `python3 -m tools.mmtrack pack`):
    - RATMAZE1 +1 500 000: `pack` reports that the package requires 8 MB of RAM (mmr.ram8), manifest with `[[requirement]]` on `mmr.ram8/heap8`. Log: heap8 activated implicitly (by `test.r8/circuit-ratmaze1`), then 8mb-ram (by `mmr.ram8/heap8`). 2 peers rollback, guest from `peerB` with a separately built byte-identical package: loads in 3.7 s, heap end `0x807FFF00` on both, marker at `0x80309838` (above 2 MB) on both, 50 ticks/s, desync 0, core_mismatch_ticks 0, the leader finishes lap 1 in 47.88 s.
    - SCALECTR +100 000 (2 MB limit 0): 8 peers, figures 0 2 3 4 9 9 9 9, delay sync: data block 564 088, marker in RAM, desync 0 on all 8, 50 ticks/s, tail_gap 6 198 932 = model (7 476 − 100 000 + 6 291 456) exactly.
    - Guest with the 2 MB package of the same track (RATMAZE1 +200 000) and guest without the package: "LAN content differs between peers; …", `stall=content_mismatch`, back to the lobby.
    - RATMAZE1 1 byte above the 8 MB limit: exit 2, nothing written, "… 1 bytes over the limit (original 186476 + allowed 6570316 = 6756792 bytes with 8 MB of RAM, measured in the worst mode)".

**Track editor part 4: spike (2026-12-15, RATMAZE1 section 1, mod tests straight on at full speed):**
- **Wall template** (tree behind `+0x40`, 4 nodes, all 41 tracks):
  - 113 boxes, all with the same head `+0x00..+0x43` except the rectangle (`+0/+8`) and the tree offset (`+0x40`).
  - Head as hex, rectangle and `+0x40` zeroed:
    `000000000000010000000000000000000010000000000000001000000000000000f0cdcd000000000000000000000000040000000000000000f000000000000000000000`.
  - Footprint kind 4, normal (0, 0, 4096), `surface_flags` 0.
  - Corners at the floor height of the section. Winding: `objects._cross_signs` all −1 (game coordinates, ring 0-1-3-2).
  - Height: rectangle z from floor − 754 to floor. 754 is also the z span in the section head.
  - The 71 templates behind `+0x3C` (flags `0x44 …`, kinds 12/28, winding +1) are not walls (visible faces, meaning open).
- **Edge table** `0x8001ADA0`, function `0x8001ADE0`:
  - Edge = `(flags & 3) | ((flags & 0x40) >> 4)`.
  - Triangle: 0 = v0→v1, 1 = v1→v2, 2 = v2→v0.
  - Quad (stored 0-1-3-2, ring r0..r3): 4 = r0→r1, 5 = r1→r2, 6 = r2→r3, 7 = r3→r0.
  - Leaf bits: 8 = b is a leaf, 4 = a is a leaf. 0x10/0x80 only decorate the leaves.
  - The tree walk `0x80086990` stops after 1000 nodes.
- **Insertion (way A) proven:**
  - New polygon list without a grid cell directly before the object table. To adjust: section size `+0x00`, `+0xAC`, `+0xB8`. Object table +4 bytes, entries +4, object before the second grid (`+0xB8`), `+0x9E` +1.
  - Other section head fields are not offsets. In the head there are 8 corner points (rectangle of the section) from `+0x5C`.
  - Other chunks do not point into chunk 0: comparison of all u32 with list and object starts, only chance hits.
  - Consequence for the editor: `spatial.build` would assign the new list to a cell. The cell table stays the same, `build` must not recalculate the index afterwards.
- **Mod tests:**
  - Crossbar (kind 4, 13000–13200 × 8348–10527): the figure stops at x ≈ 12990, slides to the end of the bar and drives past; then the end wall as usual (≈ 15110).
  - Invisible: the game picture in front of the bar shows normal floor (`screenshot_file` of the debug server).
  - Triangle (kind 0, flags `0x08, 0x09, 0x1E`, like the only original SK8BOARD section 30 object 0): the figure hits the 45° edge at x ≈ 13109, slides to −y, drives around the tip.
  - **Convex octagon as one box:** chain over 8 outer edges, spread over 3 quads (fan). The figure hits the slanted side at x ≈ 12548 (calculated ≈ 12546), slides to −y. So chains over several polygons work; they do not occur in the original.
- **Hit limit:**
  - Every box whose pre-filter the figure stands in takes one hit (array `0x800C0928`, 0x38 bytes each, counter `0x800C1098`), even without contact.
  - The game takes at most 34 (`sltiu 0x22`). **Corrected 2026-12-22 (part 13):** the limit applies per object, not
    to all boxes together; the counter is set to 0 before every object (`0x8008A358`). Proven: 41 objects at one
    point, the one checked last still works (experiment E6). So the build limit of
    16 overlapping pre-filters for obstacles is more careful than necessary; it stays for now.
  - Originals: at most 14 overlapping pre-filter rectangles at one point (STUDENT), median 7 (z not taken into account).
- **Number of objects and memory** (single race, 10 s full speed, `perf` and heap tail):
  - without the mod: p50 20.0 ms, 29.7 fps, tail 325 832;
  - +50 pillars: tail −7 600;
  - +200: −30 400;
  - +964 (1000 objects in the section): −146 528, frame time unchanged.
  - Per box with a chain of 4: 152 bytes (list 48 + table 4 + object 100). Only the data block grows, by exactly its growth.
  - Whether the recompiler charges guest cycles for the physics is not checked. The frame time shows only the host.

**Track editor part 4: evidence (2026-12-15, RATMAZE1, the figure drives at y ≈ 9990 in +x):**
- Blender (MCP, add-on linked): folder imported (48 lists), L obstacle drawn, "Mark as obstacle", "Build mod" → `blocks` in track.json, package built.
- Folder with three obstacles (crosswall 13000–13200 × 9500–10700; 45° slant from (12000, 10700) to (13000, 9700), 141 wide; L 12000–12800 × 9600–10600, legs 150/200), `pack` twice: byte-identical (sha256 over all files `5b4f72ce…9f27`). Data block 186 476 → 187 084 (+608, 4 boxes: L = 2 convex pieces).
- Single race, straight on at full speed (one obstacle each):
  - Crosswall: stops at x ≈ 12 980 (wall from 13 000), rocks there 12 815–12 984.
  - Slant: hits the edge at x 12 562, slides along to −y (13 056, 9 587), then on around the end (15 049, 9 567).
  - L: stops at the vertical leg at x ≈ 12 590 (leg from 12 600), between the legs (y 9 762–9 891).
  - Pictures: footprints invisible, the floor looks as in the original.
- Netplay 2 peers (guest from `peerB`), Vs, crosswall: both figures stop at x ≈ 12 990, same positions on both peers, tick 7 321, `desync 0`, `core_desync 0`, `core_mismatch_ticks 0`.
- Netplay 8 peers, Vs, 5 figures, package with three obstacles: heap tail in the race 324 944 versus 325 552 without the mod = −608, exactly the growth of the data block; the boxes take no further heap at run time. `desync 0`, `core_desync 0` (host and peer 7).
- Note on the test scripts: with 8 peers the language selection appears, with 1–2 peers it does not (stored setting); `np8vs.sh` chooses German.

**Track editor part 5: spike (2026-12-16, RATMAZE1, single race, `screenshot_file`):**
- **Kinds 0/4 are visible.** The assumption "0, 4: invisible, collision only" (`tools/mm_model.py`) is wrong. The vertical glass walls of RATMAZE1 are kind 4/0 without colour and without texture. The game lights them at run time through the normal and draws them see-through. The wall caps on top are kind 20/16 (Gouraud). Only what hangs in no grid cell is invisible (carrier list part 4).
- **Other tracks:** 2034 vertical textured wall quads on the disc (kind 12: 1194, kind 28: 840; GPU code 0x2C/0x3C, semi-transparent 0x2E/0x3E only 14, JAP and WARGAME). The texel density varies per track (STUDENT ≈ 12 × 21 units per texel, GREENHOU ≈ 4 × 7). Consequence: a tile takes on the world size of its template instead of a fixed density.
- **Hanging in proven:**
  - (a) Appended as a new group to the list of the cell (before `FFFF FFFF`): visible. The centre stays in the cell, `spatial.build` is the same.
  - (b) As a new list in an empty cell (RATMAZE1 section 0, cell 60, list at the insertion place of part 4): visible.
  - What has to be adjusted is the same as in part 4: section size, `+0xAC`, `+0xB8`, cells, tree indices. With (b) additionally the cell entry.
  - Careful with the base: if the new cell comes before the first occupied one in table order, it becomes the polygon base. Then the new list must go before the old base list. That way all old indices stay shifted evenly. Not tested in the game.
  - On RATMAZE1 section 1 all 18 cells are occupied; on the disc 16 059 of 21 845 cells are empty.
- **Style:**
  - Glass: kind 4 + top kind 20, copy of the end wall and of the wall cap; looks like the original walls.
  - Texture: kind 12, copy of a pipe quad; opaque, hides the figure correctly.
  - Block across a cell border (hung into the cell of its centre): completely visible.
- **Back sides:** a block with reversed corner order and normal is also visible. The game does not leave out back sides; the normal determines only the light.
- **Height:** 754, 1500 and 3000 are drawn, not cut off. Proven limit: 3000.
- **Load** (blocks of 5 faces, 220 bytes each): without the mod p50 20.04 ms, tail 325 832.
  - 100 blocks: p50 20.04 ms, tail −22 000;
  - 400: 20.04 ms, −88 000;
  - 800 (4000 faces): 20.26 ms, −176 000.
  - Original walls stay complete, no crash. The memory falls by exactly the data growth.
- **Format limit:** with 1600 blocks (352 KB) the tree indices run over 0xFFFF (index × 4 from the polygon base); new faces push the polygons after them further back. The game reads leaves as unsigned: the originals have 10 116 leaf values above 0x7FFF (e.g. BATH 42 214). So the limit is < 0xFFFF, that is just under 256 KB of polygon data between the base and the last wall; the build reports it (correction 2026-12-16: the part 4 limit 0x7FFF was too strict).

**Track editor part 5: evidence (2026-12-16, RATMAZE1):**
- Folder with three visible obstacles as in part 4 (crosswall 13000–13200 × 9500–10700; slant from (12000, 10700) to (13000, 9700); L 12000–12800 × 9600–10600, 1500 high), style automatic = `lit` (RATMAZE1 has only glass walls).
  - Build twice byte-identical; `pack` twice byte-identical (GT sha256 `2a4c21f6bb18…`).
  - Built through the Blender add-on (headless, real disc): the same GT.
  - Data block +3340 bytes (invisible: +608).
- Single race: the obstacles are visible as high glass walls, the figure stops in front of the L (x 11786–11990 with the wall at x = 12000). Cross-check with `visible: false`: x 11777–11942. So the visible faces do not change the collision.
- Frame time p50: without the mod 20 040 µs, visible 20 036 µs, invisible 20 043 µs (fps 29.68).
- The heap tail in the single race varies per run by up to ±12 KB (allocations during the race):
  - visible 322 492 / 314 336 / 314 336;
  - invisible 317 028 / 337 704 / 325 224;
  - without the mod 325 832.
  - One run each hits the data growth exactly (−3340 and −608).
- Netplay:
  - 2 peers, Vs: both figures stop in front of the visible walls, desync 0, core_desync 0.
  - 8 peers (`np8vs.sh`): tail 325 552 → 322 212 (−3340, exactly the data growth), desync 0, core_desync 0.
- Disc run over the textured styles (per track with kind 12/28 walls one visible 400 block in the middle of the first floor plane, first textured style):
  - 19 build and can be read in again;
  - 4 messages from part 4 (CONSOLE, GREENHOU, TRAIN2: section without polygon lists; SCALECTR: the block sticks out over the floor);
  - 11 without a horizontal floor plane;
  - no crash.

**Track editor part 7: evidence (2026-12-20):**
- Export → build without a change: 41/41 byte-identical (39 new format, NURSERY/RATMAZE2 with
  a branch stay in the old format).
- Relabelling versus spike variant `mehrr2` (RATMAZE1, proven in the game): chunk 9 equal,
  cell grid equal except for one border cell (column 9 row 0: 10 instead of 11; the spike calculated
  with approximate grid sizes).
- `line` on the user's folder RATMAZE1 (block 8888–10888 × 6010–6989): "no room to get
  around it" – correct, 161/269 remain up to the walls at y 5849/7258. Copy with a block
  400 × 400 (9800–10200 × 6337–6737, height 600): 2 points at y 7037 inserted, point 7
  removed; second run 0. `pack` twice byte-identical.
- Per track one 400 block on the line: 11 detour, 5 message (3 no room, 2 point 0 too
  close), 25 skipped without a suitable horizontal floor plane/with a fork, 0 crashes; all detours
  free of crossings and unchanged in the second run.
- Original boxes that the original line drives through are not walls (BATHROOM: steps 188
  high); they do not count for the detour.
- Single race (offscreen, the player drives through auto steering): three computer drivers with three
  passes each at the block, 0 samples inside the block, the race ends (result list 47.39 / 56.06 /
  1:10.85).
- Netplay 2 peers Vs with the package: the race runs, desync 0, core_desync 0.

**Track editor part 6: spike and evidence (2026-12-19, RATMAZE1):**
- Reason: a visible block of the user's was hardly visible on Mice N Easy. Cause: the track
  has only `lit` (glass, kind 4) as a wall style, and the game draws it see-through like the
  glass panes. No faces are missing (screenshot in the game).
- Textures on RATMAZE1: only crumb floor (`0008_2160`, `0008_21a0`) and two 16 × 1 gradients; useless
  as a wall.
- Kind 20 (Gouraud quad, 52 bytes): 4 × (x, y, z, u16) + normal + 3 colour words (code in the
  first: 0x38 opaque, 0x3A semi-transparent). The fourth corner colour is in the u16 of v0
  (r, g) and v1 (b, 0); checked on four original faces (e.g. d5e7ff/d9ecff/d3e7ff, v0/v1 =
  d9ec/ff00). The u16 of v2/v3 (e.g. 9403/80c0) stay from the template (meaning open).
- Templates: 38 of 41 tracks have an opaque kind 20 polygon, 29 of them vertical. Without:
  BONUS2, JAP, JETSKI.
- Disc run (coloured 400 block in the middle of the first floor plane): 22 build and can be read in
  again, 3 without a colour template, 5 messages from part 4 (BONUS3, CONSOLE, GREENHOU, TRAIN2:
  section without polygon lists; SCALECTR: sticks out over the floor), 11 without a horizontal floor plane,
  no crash.
- The user's folder plus one block in front of the start (`color:c05030`, `color:30a050`, height 1000):
  `pack` twice byte-identical (GT sha256 `8df1cc8664dd…`, invisible `045ffc2299d2…`; after the
  top fix `fce1e42cb8a5…`, again equal twice). Data block +936 bytes visible (after the
  fix +988, top tiled), +304 invisible.
- Single race: blocks visible, opaque and shaded. Stop in front of the edge x = 11400: visible
  x 11365–11398, invisible 11330–11397 (same start lane).
- Netplay: 2 peers Vs, both see the block and stop in front of it, desync 0, core_desync 0;
  8 peers (`np8vs.sh`) in the race, all 8 desync 0 / core_desync 0, block in the picture.
  On the first attempt the menu scripts did not get into the race (character/track selection hung),
  on the second they did; the cause is timing, not the track. Both netplay runs were before the
  top fix (only drawn faces changed, no collision).
- **Tops had been invisible since part 5** (review finding checked): all 590 original floors with
  the normal up run counter-clockwise in x/y (ring 0-1-3-2), our tops ran
  clockwise; the game discards them. In the game only the walls could be seen, at every
  size and also inside one cell. Fix: tops counter-clockwise and cut on a grid of
  1024. After that visible and opaque in the game (block across a cell border and
  2500 × 2500). Part 5 builds with visible blocks change their bytes because of this.

**Track editor part 10: spike on custom textures (2026-12-20, RATMAZE1, offscreen):**
- Tools: `t10run.sh` (like t9run, the game goes on running afterwards),
  `vramdump.py <prefix>` (whole VRAM as PNG/.bin; `vram_peek` returns at most 128 wide).
- VRAM in the race: x 0–511 two frame buffers; track textures from x 512, y 128. Every track puts
  its tiles (32 × 32 halfwords) there; on all 41 tracks both MUNG entries carry
  the same places. RATMAZE1 12 tiles (x 512–607, y 128–255), DOMESTIC 184 = the union of all. The union of all 41 tracks covers x 512–1023, y 128–511 almost completely.
  What a small track leaves free are leftovers of the menu (figure pictures of the selection); large tracks
  overwrite it with their own textures.
- Free areas on RATMAZE1 that stay untouched in the race (single race and Vs alike), among others
  x 800–895 × y 256–511 (a whole 4-bit page x 832, y 256).
- **More tiles work:** until now `pack` forbade a larger VRAM part (untested caution).
  With a workaround (throwaway script): 3 duplicated tiles per entry → race normal; 3 new
  tiles at (832, 256), (832, 288) (image 64 × 64, 4 bit) and (864, 256) (palette, 16 colours)
  → are in the game's VRAM exactly like that. The VRAM part costs no heap (tail 8 peers 325 336,
  before 325 552; difference = decor polygons).
- **Image in the game:** decor plate (floating) and vertical sign with a kind 12 template, tpage
  on page 13 | 0x10 (4 bit), CLUT (864, 256), UV 0..63, colour 128: test image sharp and
  with correct colours, both sides. 8 runs of the single race: 7 into the race; the first one hung on the
  figure picture after loading (the animation ran, buttons without effect). Its first picture still
  showed the menu, so menu inputs that slipped; did not happen again (open).
- Vs 8 peers (`np8vs.sh`, 5 figures): race, image visible, tiles and palette intact in
  VRAM, desync 0, core_desync 0.

**Track editor part 13: findings in the code (2026-12-22/23):**
- **Surface word** u16 `+0x1E` of every polygon: `0xC000 | B << 6 | A`. A = effect (jump table `0x80085268`), B =
  material. Meaning of bits 14–15 open.
- **Driver fields:** position s32 `+0x184/+0x188/+0x18C` (world × 32), contact section `+0x1F0`, floor polygon `+0x1F4` (0 on
  planes), grid cell `+0x2E0`, `+0x31C` (bit 3 floor contact, bit 15 eliminated), jump `+0x35C`, A `+0x374`,
  B `+0x375`, remembered node `+0xCC`.
- **Material:** chunk 14, 16 bytes per entry, index B, not checked by the game. Byte 7 = top speed factor
  (256 − b)/128, 0xFF = unchanged (proven in the game: 0xC0 halves it). Byte 6 is a factor on `+0x128/+0x144`, without
  effect when driving straight. With a floor polygon its B always applies, also 0 (`0x800935B4`): "material 0" is entry 0.
- **Second grid per section** (`+0xB0…+0xC2`, cells of 8 bytes): byte 0 bit 5 = the shortcut counts, byte 2 = node of the
  racing line, byte 3 → chunk 20 = A, byte 7 → chunk 21 = B, 8 × 8 parts each.
- **Contact:** `0x80094010` looks for the cell in the contact section, otherwise in all (`0x800278AC`, highest grid below the
  point z − 40). More than 57 above it the figure loses contact, without a grid it is eliminated (`0x800940D4`).
- **Deadly values:** `0x80093470` takes A from the face, with 0 from the cell. Only with contact: 1, 15, 20, 51, 53; also in
  the air: 11, 44, 52, 54, 63; 30 only with `+0x210` ≠ 0; 48 works only from the polygon.
- **Nodes of the racing line:** `0x8008FA38` only follows to neighbouring nodes. If the cell names another one and has bit 5,
  a figure with contact is eliminated; without bit 5 the remembered one stays and can be too old when landing.
- **Section flag (only code read, not measured):** if the contact section has the value 2 set in `+0xAA`,
  `0x8008BDB8…0x8008BDDC` replaces it with the section of the nearest floor. On the disc 82 of 796 sections on 18
  tracks carry it. `drive.py` does not take this into account.
- **Elimination on large faces (calculated, straight paths, not driven; leftovers after 8f043c7):** 400 × 400: 1 on the
  face and 3 afterwards of 1070 paths; 1400 × 1400: 5 and 22 of 813. Often without a note; the guide says so.

**Track editor part 13: evidence (2026-12-23, offscreen, real path folder → `build`/`pack` → game):**
- Tools (private to the author)
  (`gen.py`, `game.sh`, `fahr.py`, `raster.py`, `np.sh`, `bl.py`, `grid2.py`), and a report.
  All tracks except RATMAZE1 (and GREENHOU in Vs) reached only through `allto.py` (track table in RAM, measurement only).
- **RATMAZE1 without `section` (proven):** visible ramp 0→300 from 4 triangles with an own image, plateau 300,
  material 2 (`+0x375` = 2), invisible plateau 60, deadly face (elimination, restart). Plateau 3000
  (corners raised, teleport): stands and drives at z −7194 without hopping. Nobody gets through under the plateau,
  not even the AI: the floor is a block down to the ground (the edge note says so).
- **Jumps (proven):** `jump`/`jump2`/`jump3` with `+0x35C` = 0.5/0.75/1.0 × speed, peak
  103/209/353 above the ground.
- **Face exactly on the type 3 plane (proven):** the face wins, minimum height 0. Material, jump and
  deadly work at height 0, material and deadly also when landing. At heights 0 to 6 z stays on the
  plane, from 8 (measured) it lies on the face.
- **BARBEQUE (proven):** visible ramp 0→200 drivable, the speed rises. Near the lower corners the
  patch of the original floor shows through a little (picture sorting).
- **Blender path (proven):** box and ramp wedge (scale y = −1) marked headless, "Build mod", driven:
  the upper sides are floor, the sides drawn.
- **Split face (proven):** notch drawn = driven (in the notch z −4194, behind it −4254); bent
  quad 1000 × 1000 with a cut line of 1414: the driven height follows the drawn diagonal, the figure is not
  less visible than on whole faces. But: a **whole** face 1000 × 1000 hides the legs in the
  corner far from the camera, 850 too, 512 and 700 do not. The cut line of concave quads is never
  longer than the edges.
- **Floor without floor contact (proven, fixed in 1d5c830):** if the floor was in a section whose grid2
  (`+0xB0…+0xC2`) does not cover the point, it carried, but bit 3 of `+0x31C` was missing: accelerating had no effect. Code:
  `0x80094010` looks for the cell in the section of the contact (`0x800276AC`), otherwise over all sections
  (`0x800278AC`); if the driver point (z − 40) is more than 57 above it, it clears the bit (`0x800940E8…0x80094108`).
  Now without `section`: SCAFFOLD S4 (before S0: 950 → 30; now 1224 → 1810, with material 2 1012 → 1791),
  GREENHOU S2 (before S0: 1642 → 1002; now 1643 → 2078). Both `.GT` are byte-identical to those driven before with
  `section`; GREENHOU was additionally driven anew in Vs.
- **Retest 1d5c830 (proven):** RUNONCAR S3 (1561 → 1813) and OPERATIN S5 (1584 → 1816) with contact. The same
  faces in S0, the old choice: contact yes, but the figure is eliminated immediately (cause in the next point).
  Ramps whose contact hangs on the grid of another section (GREENHOU, STUDENT, JAP; reserve down to
  3–9 units), at speed 1900–2450: no loss of contact on the ramp, the figure was at most 3 above
  the face. Floating by 20 did not occur, so the case "floating larger than the reserve" is not checked.
- **Bug: a "normal" face can be deadly (proven, deadly ground fixed in 4844e2a, node choice in 8f043c7):**
  With A = 0 the game takes A from the grid of the contact section (`0x80093470`: cell byte 3 → chunk 20). In enclosing sections it often says "deadly" there. Automatic
  choice, without a message: WEBWARS start (S0) and a ramp on JAP (S2, away from the racing line) → elimination at
  the first touch. By hand `"section": 0` on RUNONCAR/OPERATIN likewise. Other values are inherited too
  (STUDENT: A 34). Calculated (floor 400 × 400, 60 above every point of the racing line, **not driven**): 87 of 1210
  points on 17 tracks (WEBWARS 19, SCALECTR 12, DOMESTIC 9, SK8BOARD 9 …), before 1d5c830 314; for 68 of the 87
  there is another, non-deadly section. Experiment with A = 36 instead of 0 (without an action of its own in the game): both
  faces are then drivable, but on WEBWARS the figure is eliminated shortly after landing behind the floor
  (without the floor it is not). The cause is not the deadly cell of S0 (earlier assumption, disproved) but the
  node jump in the point after next.
- **Retest 4844e2a (proven; figure moved through RAM, node/cell/viewing direction set to match where necessary; without `section`, contact, lives on the face and on afterwards):** WEBWARS start (S4)
  1973 → 2259, lands at x 15491, lives on up to x 5200 (beside the track there). JAP ramp (S0) 2454 → 2478, lands at y 19620, lives
  up to y 32500; the cells name nodes 4/30, without bit 5, that does no harm. STUDENT ramp (S0) 1894 → 2035, lives on for
  8000. Newly chosen: SK8BOARD S16 1757 → 1917; SCALECTR S16 (start standing on the face) 0 → 1994, lands in S26.
  Did not work: SK8BOARD S14 (the figure did not get onto the face).
- **Elimination through a node jump (code read, proven in the game; choice changed in 8f043c7, leftovers see retest):** `0x8008FA38`: if the cell (byte 2) names a
  node that is not a neighbour of the remembered one (`+0xCC`), the remembered one stays; with floor contact and byte 0
  bit 5 of the cell the figure is eliminated (bit 15 of `+0x31C`). A face inherits node and bit 5 of its section.
  - **Already on the face**, independent of the length: WEBWARS x 7839–8439, y 2703–3703, 60 high, choice before 8f043c7 S6
    (names 5, bit 5; the floor S4 names 11): remembered 11, bit 15 at the latest 120 behind the edge. Cross-check
    `"section": 4`: drives through, lives up to y 10200 (deadly original floor there). The build did not report this (only the note about
    the ground beside it, also in the cross-check).
  - **When landing:** FROZENPO from x 12302, y 7094, ramp 400 + n × 500, choice before 8f043c7 S0 (always names 24, no bit 5). Total length
    900, 1400, 1900: lives. 2400: lands at x 15034 on node 26, remembered 24, bit 15. Cross-check last two faces
    `"section": 1`: lives. What matters is whether a whole node area is skipped, not a fixed length.
  - Calculated (straight paths, 60 high, 600 wide, pieces of 500, **not driven** except the two): death on the face for
    9 of 953 paths with length 500 (FLUME, WEBWARS), 7–11 at 1000–3000; when landing only from 1500 (2 of 766), 2500: 5 of 585.
- **Retest 8f043c7 (final state of the section choice, nodes of the racing line count too; proven where not noted otherwise):**
  - WEBWARS x 7839–8439 (now S4) and FROZENPO 2400 (last two faces now S1) build byte-identically to the
    cross-checks driven above, which live; not driven again. RATMAZE1 main scene also byte-identical to the one driven.
  - Newly chosen and driven: FROZENPO x 6782–5882, y 13897 (S0 → S1), twice: contact, lands at x 5586/5633, node 8 → 9, lives up to
    x ≈ 2700 (deadly original floor). SLICDICE x 8671–7571, y 4420 (S0 → S2): contact, 2043 → 2160, lives on the face; behind it
    the figure falls over the track edge (the road turns off), so landing is not shown there.
  - Long floors through curves, 2800 each, along the racing line: FROZENPO (115°, S1, nodes 14–17) 0 → 2192 and TURBOTUR (81°, S10/S3/S9)
    0 → 2391 and 0 → 2420: contact, land, live on afterwards.
  - New note "count as a shortcut": SK8BOARD x 14199–14799, y 10719–9319 (S0 names 6 with bit 5, floor S32 names 8/9): the figure
    really is eliminated there (twice, bit 15 at y 10577/10574, about 140 behind the start of the ramp). Without the floor on the same lane it lives.
  - Vs 2 peers on GREENHOU: both figures with contact over the floor, `desync 0`, `core_desync 0`, 314 of 314 checksums
    (core and RAM) equal, 19 of them in the race.
  - Calculated, not driven: at length 3000 there remain 14 paths with death on the face and 4 when landing of 987 (before 20 and 34).
- **Note "the ground beside the face is deadly" (proven; since 8f043c7 also for the JAP ramp, TRAIN2 still; the rest of this point
  describes the state before):** it read the grid of the face's section, not the
  real floor beside it. False alarm: SCALECTR down sideways over the reported cells (S16 A 44, real floor S26
  A 60): nothing happens. Rightly: TRAIN2 end at x 14000 (floor S14 A 1): eliminated when landing
  (but A 44 from S0 is reported). **Was missing:**
  JAP ramp: behind it the original floor (S2) is deadly up to y 19460; at 1793 the figure lands at y 19360 and is
  eliminated, at 2478 it jumps over it; the build reported nothing. Calculated per point of the racing line (400 × 400, 60 high):
  173 notes without deadly real floor, 36 with, 10 places without a note despite deadly floor (JAP, NURSERY, TRAIN2;
  5 of the 10 are the abyss plane of JAP).
- **Last step of the section choice:** at 31 points of TRAIN1 (and STUDENT 11) the face lies below the real
  floor: TRAIN1 z −60 with the plane at −131. It has no effect, does no harm and the build says nothing (proven, one point each).
  60 above the real floor (TRAIN1 z −191, S0): contact, 2164 → 2208 (proven). JAP S20 (not searched): contact,
  1296 → 1529 (proven).
- **Vs 2 peers on GREENHOU (proven, through the normal menu):** both figures with contact over the floor,
  1463 → 2061; `desync 0`, `core_desync 0`, 168 of 168 checksums equal.
- **Vs 2 peers (proven):** both over material, ramp, plateau and deadly face; `desync 0`,
  `core_desync 0`, 209 of 209 checksums (core and RAM, every 32 frames) equal in both logs.

**Track editor part 13: spike on seams (2026-12-22, RATMAZE1 section 1 and BARBEQUE section 0, offscreen):**
- Tools (private to the author): `cap_chain`/`add_face` in
  `common.py`, `gen13.py` (n1, n1y, n2, n3), `genb.py` (n4), `runb.sh` (BARBEQUE through Challenge
  plus `allto.py 31`, measurement only), `m13b.py`, `ana13.py`, `scan3c.py`/`scanwind.py` (originals).
- **Chain rule (proven from all 41 tracks):** 1806 `+0x3C` trees, 74 quad and 14
  triangle tops among them with exactly one polygon. Node k checks edge e (triangle e = k, quad e = 4 + k),
  flags `(e & 3) | ((e & 4) << 4) | 0x04`, a = −1, b = k + 1; last node `| 0x08`, b = polygon index.
  Decorative bits as in the original: first node `0x100` (original partly without), last `0x20`, for the quad
  additionally `0x100`. All originals counter-clockwise in x/y, normal z < 0.

  | Node | Quad (polygon, flag, a, b) | Triangle (polygon, flag, a, b) |
  |---|---|---|
  | 0 | (i, `0x144`, −1, 1) | (i, `0x104`, −1, 1) |
  | 1 | (i, `0x45`, −1, 2) | (i, `0x05`, −1, 2) |
  | 2 | (i, `0x46`, −1, 3) | (i, `0x2E`, −1, i) |
  | 3 | (i, `0x16F`, −1, i) | – |
- **n1** ramp 0→300 over 2000 (8.5°) from 4 triangle objects (strips y 9000–10500/10500–11500),
  plateau 300 from 2 quad objects (seam x 14000): z monotonic; change across the diagonal between
  two objects at x ≈ 11700 (`+0x1F4` changes), then up to 19.6 above the plane, otherwise ≤ 10.8
  below; speed 1810 → 1816 at the seam. Seam x 14000: z −4494 equal, only `+0x1F4` changes, speed
  rises (1676 → 1692). Upper edge x 13000 (triangle → quad = bend): hop 13 above the plateau,
  2 samples without floor. **proven** (`logs/n1.json`). Comparison E2 (original template, one object with a
  BSP): up to 12.2 above and 14.2 below the plane, the same jump at the diagonal → seams between
  objects behave like the original diagonal. **proven**.
- **n1y** like n1, strip border y 10000, the figure drives 9 beside it (y 9991): no change, no jerk,
  z ≤ 13.2 above the plane. **proven**. Single-frame flicker between the samples (≈ 2.5 frames) not
  ruled out.
- Speed drop −11 % at x ≈ 13500 with a y shift 9991 → 9846 in n1 and E2: also occurs without a floor on
  the ground (E1a, x 13600) → track/input, not the seam. **proven**.
- **n2** one triangle object 60 high: z −4254 from x 11548 to the edge (target 12844, sample 12883).
  **proven**: triangle chain drivable.
- **n3** plateau 60 with A = 46: `+0x35C` = −1299 at speed 1732 (= −0.75 v), peak 230 above
  the ground, landing ≈ 900 further on. A = 47: −1858 at 1858 (= −v), peak 388, landing ≈ 1300 further on.
  With A = 45 (−v/2): 45/46/47 = 0.5/0.75/1.0 × speed. **proven**.
- **n4** BARBEQUE section 0 (no type 3 plane, ground z 0 from a type 2 plane): ramp 0→200 over 1200
  from 2 triangle objects, rectangle z max = 35 = largest z of the lower section corners (`+0x80…+0x98`).
  The figure drives up, z monotonic, up to 14.7 below the plane, diagonal change without a jerk, the speed rises.
  **proven**. That another z max would fail: not checked.
- Assumption: the deviation below the plane (10–15) is a lag of about one frame, not a seam error.
- Gate: seams ok, triangle chain ok, A 46 ok, A 47 ok.

**Track editor part 12: evidence (2026-12-22, offscreen):**
- Test folder by script (`gen.py`, private to the author): RATMAZE1 with signs `blk` (16B, test image 256 × 256), `blkr` (16BR), `flach` (16)
  and an obstacle 1024 × 300 × 1024 with `image:blk`. Build 3.1 s; 41 new tiles (2 × 16 image,
  8 flat, 1 palette tile with 33 palettes). Blender path (16B → `block_palettes`, build, import) in the
  smoke test.
- Race 4x, Nearest and Bilinear: signs, obstacle walls and top smooth, no cracks between
  the pieces, no coloured fringes at block borders, image correctly aligned on wall and top;
  16BR with a fine pattern. VRAM: 41 new tiles in the game byte-identical to the build.
- The part 11 folder (photo 256, gradient 16R, flat 16) builds byte-identically before and after part 12 (`cmp`).
- SCALECTR: block image 128 × 128 on decor built and packed; `pack` requires 8 MB and shows the
  block note. Not driven (the menu path to SCALECTR is missing in the test tool, as in part 10).
- Vs 8 peers (`np8vs.sh`, EXTRA_STATE `t12.st`): obstacle visible, desync 0,
  core_desync 0, 41 new tiles on peers 0 and 7 byte-identical; heap end in the race 318 612 free.

**Track editor part 12: spike on block palettes (2026-12-21, RATMAZE1, offscreen):**
- Throwaway script (scratchpad `t12/spike.py`): test image 256 × 256 (colour wheel over x, brightness
  over y, two white spots) once as 16 separate images 64 × 64 (15 colours each, own palette)
  without gaps at VRAM (512..575, 256..511) and 16 partial faces of 250 × 250 (UV 0..63 each), beside it
  the same image as one image with one palette (576, 256). 17 palettes in one tile (640, 256).
- Race Nearest and Bilinear (`PSX_TEXTURE_FILTER=1`), 4x each: the block version is clearly smoother,
  the single palette has broad colour areas. No filter seams at the block borders; reason in the renderer:
  `fetch_texel`/`stable_texel` (`gpu_gl_renderer.c`) clamp every fetch to the UV limits of the
  face (`v_limits`, `gpu_uv.h`). Only GL checked in the code; Vulkan/software share `gpu_uv.h`.
- Visible: slight colour steps at some block borders (palettes of the neighbouring blocks independent).
- Cost: quad 52 bytes, decor double-sided; 16 partial faces ≈ 1.6 KB instead of 0.1 KB. Reserve
  (`limits.max_data_growth`, 2 MB): RATMAZE1 278 860, DOMESTIC 15 480, SCALECTR 0 (8 MB: > 6 MB).
- Result: block palettes 64 × 64 hold up; match neighbouring blocks in the build.

**Track editor part 11: spike on 8-bit images (2026-12-20, RATMAZE1, offscreen):**
- Throwaway script (scratchpad `t11/spike.py`): `images.layout` replaced by hand. Image a 256 × 64
  (8 bit, gradient red to the right, 4 bands, 129 colours, black lines at u 0/64/128/255)
  at VRAM (640, 128), so across two 64 columns (u0 0); image b 64 × 64 (checkerboard) at
  (608, 128), u0 64; both 256 palettes in the strip (608..863, 192..193). tpage bit 7 set.
- Race: a smooth, all 4 lines in place, bands correct; b undistorted, sharp.
  VRAM dump: a, b and strip byte-identical to the build (0 deviations).
- Result: no restriction needed – 8-bit images may span two 64 columns and
  begin inside the page.

**Track editor part 11: evidence (2026-12-20, offscreen):**
- Real path in Blender (headless, real disc, scratchpad `t11/st.py`): `export` RATMAZE1 →
  import → three signs at x 11300: "photo" (JPG 512 × 256, colour wheel gradient with two
  circles of light) at 256, "gradient" (the same image) at 16 dithered, "flat" (PNG, stripes with a
  black border) at 16 → the export writes `colors: 256` and `dither: true` → `build` 3.1 s →
  `pack` `t11.st`. 53 tiles per entry (12 own + 16 photo + 8 strip + 8 gradient + 8 flat +
  1 palette tile).
- Single race (`t11run.sh`): 256 smooth with soft circles, dithered as a dot pattern without
  steps (grainy with a full rainbow at 16 colours), 16 as in part 10. VRAM dump: all 53
  tiles byte-identical to the build.
- Vs 8 peers (`np8vs.sh`, EXTRA_STATE with `t11.st`): photo sign visible, the 41 new
  tiles on peers 0 and 7 byte-identical to the build, desync 0, core_desync 0 (also after driving);
  heap tail in the race 325 224.

**Track editor part 10: evidence (2026-12-20, offscreen):**
- Full load RATMAZE1 (`export` → 14 images: 8 × 256², 5 × 256 × 128, 1 × 128 × 96 as
  vertical decor signs at x 12500, plus an obstacle 1024 × 300 with `image:b00` → `build`,
  `pack` `t10.voll`): 184 tiles per entry (12 own + 172 new), both equal; head 768 bytes.
- Single race 4 runs (`t10run.sh`): race start every time, no hang. Images sharp and with
  correct colours (check, diagonal, black border), obstacle as a red-checked box. VRAM dump:
  all 184 tiles byte-identical to the build. Area outside the track tiles (x ≥ 512): the same
  as without the mod (2 runs without the mod, 2 with; a dump later in the race differs at x 576–831,
  y 0–127, time-dependent without the mod too).
- Vs 8 peers (`np8vs.sh`, EXTRA_STATE with `t10.voll`): race, obstacle image visible after
  driving, tiles on peers 0 and 7 byte-identical to the build, desync 0, core_desync 0 (also after
  driving); heap tail in the race 323 664.
- SCALECTR: image 128 × 224 takes exactly the 8 free tiles (one column x 0x1e, y tile
  8–15, 7 image + 1 palette); `pack` accepts it. Not driven (the menu path to SCALECTR is missing in the
  script). DOMESTIC: "Images: 8 tiles are missing (free 0, needed 8)".
- Blender (smoke): JPG 300 × 200 on `mm_image_wood` → PNG 300 × 200, `size` [256, 171], build,
  re-import with the material, style menu `image:wood`, second export byte-identical.

**Track editor part 9: evidence (2026-12-20):**
- Real path: `export` RATMAZE1 → `decor` with a slanted crumb board (texture `0008_21a0`, UV
  one quarter → enlarged), orange arch (`color:ff8000`, 3 faces, across the cell border
  x 10761) and glass plate (`lit`) in front of the start → `pack` `t9.e2e`; `build` twice
  byte-identical (GT sha256 `b88b047f9575…` before the UV change).
- Single race offscreen: all three parts visible, arch and glass shaded correctly, the
  driver drives through the arch, no flicker in 5 pictures.
- All textures of RATMAZE1 are transparent stickers (coverage 12–14 %): a texture board lying
  flat on the floor can hardly be seen. That is the texture, not the path.
- Netplay 2 peers Vs on the decor track (`np2race.sh`, `EXTRA_STATE` with `t9.e2e`):
  the race runs, tick 6 482, desync 0, core_desync 0 on both. The final picture shows
  another place of the track (decor not in the picture).
- Load (spike): 2000 faces without loss of frame time; 4000 faces in one section break the
  format limit, the build reports it.

## Open questions / uncertain assumptions
<!-- Everything that is not cleared up yet. Move finished items to "Findings"
     or "Decisions". -->
- Track editor part 13 (drivable floors):
  - ~~Blender loses the `section` of a `drivable` entry when writing the folder~~ → fixed (2026-12-23):
    object property `mm_section`, visible in the panel when set. Entries with the same name (decor and drivable), of which
    the import kept only one, are now numbered (`convert.unique_names`). Test: `blender_smoke.py`.
  - The section choice uses the racing line before it is rerouted (`drive.apply` runs before the new line is built in, matching the
    grids at that moment). Own floors with a rerouted racing line: not driven.
  - Does the section flag `+0xAA` (value 2) act on own floors? Only code read; it could replace the chosen section.
  - How often is the figure really eliminated on large or long floors? Only calculated, curves are missing in the calculation.
  - The note can miss narrow deadly strips beside a face (samples every 50 units).
  - Does the figure float further above the face on a ramp than the substitute grid reaches (57)? Never occurred, not checked.
  - Face exactly at floor height: driven only on type 3 planes, not on polygon floors. Steps between 75 and 90 unchecked.
  - Hiding by large faces (recommendation 700): only RATMAZE1, one camera direction.
  - What sets bit 0x80 of `+0x31C` (springs A 33–35)? Which chunk 11 nodes are respawn points?
  - Netplay with more than 2 peers on own floors not driven.
- Track editor part 10 (custom textures):
  - Do tiles in places that other tracks use stay untouched in the race on all tracks?
    Proven for RATMAZE1 with a full load (single race, Vs 8 peers); SCALECTR only built.
  - A single hang after loading in the first spike run (probably menu timing of the script);
    did not occur again in part 10 (4 single races, 1 Vs with a full load).
  - Do texture animations (data chunk −2) of a track read or write outside its own
    tiles? Then they could overwrite custom images. Not examined.
  - Still open (review): import/export in Blender throws instead of reporting when `images`/`decor` was broken
    by hand; large photos are slow (Python loops); `pack` does not refuse duplicate additional tiles
    of a .GT built by hand.
- Track editor part 9 (decor):
  - Decor above the grid height (wall height) hangs in the topmost cell of its column; whether the game
    hides it there too early when the camera pans is checked in the picture only for heights up to 700.
  - More faces than ~2000 per section: the exact limit depends on the place in the list (format limit
    of the tree indices); only reported, not spread out.
- Track editor part 8 (start grid):
  - Where does the 5th driver stand (slot 4 without a position)? Grid in Vs mode with up to 8 drivers?
    The check knows only the four measured slots (RATMAZE1 offsets, assumed for all tracks).
  - Are the offsets the same on all tracks? Only RATMAZE1 measured.
  - Does a lap count correctly with the start moved far away? Are the other chunk 11 nodes respawn points?
- Track editor part 4 (spike):
  - Cost of many boxes on real hardware (guest cycles) not measured; 1000 objects run in the recompiler without loss of frame time.
  - Meaning of the 8 corner points in the section head (`+0x5C`); obstacles higher than the z span of the section are not tested.
  - ~~Which other objects take hits, hence a reserve below 34~~ → The limit applies per object (part 13). Open: relax the
    build limit of 16 pre-filters?
- Track editor part 5 (spike):
  - New list in a cell that comes before the previous polygon base: rule derived, not tested in the game.
  - Flicker/depth checked only on still pictures, not on video.
  - Textured wall styles (kinds 12/28) through the finished build not seen in the game; the test scripts drive only RATMAZE1 (only glass walls). In the spike a copied kind 12 wall was visible on RATMAZE1.
  - Top triangles as quads with a doubled corner: not checked separately in the game (all test blocks had quad tops; the L consists of two quads).
  - Obstacles on tracks with overlapping floor planes (bridges, several storeys): tested only synthetically, not in the game.
  - The AI drives through new obstacles (proven according to the design); there is no automatic racing line around them.
- Track editor part 3a:
  - Which of the two `.GT` entries does the game keep in the heap? (`pack` carefully takes the larger one.)
  - How deep does the stack reach into the rest of the heap? The 16 KB reserve covers it as well, it is not measured.
  - Bee tracks: the placement deviation (up to 1 776) is measured on two choices, not derived. Other choices could shift a little more; the reserve covers it as well.
  - Overlay and plugin package for the same track: the plugin wins, but without a hint. Should the framework warn here (in general: two features replace the same disc file)?
  - Next part (new geometry): how much heap do rebuilt chunks need in addition to the data block (work buffers, BSP)? The limit in `limits.py` covers only the data block.
  - 8 MB (part 3b, built): open are (1) rollback cost over a real network – locally hardly any resimulations, the 4× larger states are not measured under load; (2) whether any read access relies on the 2 MB mirroring – menus, Challenge, Vs 8 and rollback ran without anything unusual, but it is not ruled out; (3) `0x80050F48` calculates the size of the libc heap (`0x80050EC4`) with 2 MB; whether that one is used is open.
  - Is the limit of 5 different figures a fixed number or a memory budget? With heavy figures it could be fewer (then the calculation would be more careful than necessary).
  - Netplay desync with 8 peers (only `clk`/`tim` different, sim 138 658): cause? Once, not reproduced.
- Track editor:
  - Where is the start grid?
  - ~~Where is the material (grip, wall, sound)?~~ → surface word and chunk 14 (part 13); grip byte open.
  - What do chunks 11 (respawn points?), 1, 2, 4, 5, 6, 10, 12, 14, 15, 18–22 and -3 mean?
  - Are the `.TT` Time Trial ghosts?
  - What do the fields a, b, w2 of the racing line mean?
  - Does the game accept a smaller `.GT` that `pack` pads with zeros to the original
    size? Only a file of the same size was tested.
  - ~~What do the `+0x3C` trees stand for?~~ → floors and ramps (part 13). Open: object types 4 and 5.
  - Grid cells: a moved list must not fall into an occupied cell (grid of 2048).
    May the build occupy new cells or split lists without the game losing something?
    Not tested.
  - Racing lines with a branch (`b` ≠ -1, NURSERY/RATMAZE2): distance rule unknown, cannot be edited.
  - Vs with a mod on 2 local pads (multitap) not tested, only in netplay.
  - Evidence and hypotheses: section "Track editor – evidence".
  - **Proposal for part 3:**
    1. New walls: create box objects and edge trees (template of 4 proven), then
       rebuild BSP trees so that large walls can be reshaped freely too.
    2. New geometry and assets: add polygons and lists (assign the grid anew,
       size up to the original file), textures into free VRAM areas, own palettes.
    3. Prove start grid and material (grip, sound), then offer them in the editor.
    4. After that the browser viewer from the spec.
- DOB_BIN.MNG/SA_BIN.MNG: format cleared up (see findings 2026-12-13).
  Open: where is the relocation routine in the game code, and is the
  heap placement deterministic per track/mode (a finite list)? Only
  then is a generic AOT method (link base + J26) in the framework worth it.
- OpenBIOS kernel code in RAM (0x281C, 0x357C, 0xDFAC–0xDFD4) runs in the
  interpreter. Is there a resident recipe for OpenBIOS as for SCPH-1001
  (tools/aot_overlay_spike/bios_resident_code.json)? Framework topic.
- Before the text size fix a measurement showed segment_alias_interp 0 in the race,
  now ~22k/20 s (kernel 0x281C). Depends on the race state? Not cleared up.
- ~~Does the runtime (SIO0) already support a multitap?~~ → Yes (see
  findings). Open: how many players/multitaps does Micro Maniacs
  PAL support exactly (4 on one tap? 8 on two?) – check on the original in DuckStation.
- ~~Does every netplay player need their own identical disc image?~~ → Yes.
- setup_project.sh stops when the target folder exists – our folder
  MicroManRecomp/ already exists (PLAN/NOTES/…). Clear up the place for the scaffold.
- --players at setup: the multitap is active only from 5 (single) or 8 (double).
  Proposal: --players 8 right away, otherwise a new configuration is needed later.
- The framework's own CLAUDE.md contains workflows internal to its owner (F:/ paths, Ghidra MCP,
  a chat, a Beads database, "BIOS first / no game until phase 5" of the v4 development).
  Assumption: applies to framework development, not to our game repo.
- Reference emulator: the framework requires Beetle (psx-beetle), our CLAUDE.md names
  DuckStation. Assumption: Beetle for the oracle comparison, DuckStation/PCSX-Redux for
  visual comparison and debugging.
- Cheats.txt: the "FFxxxx:yyyy" codes are in Mega Drive format ("Micro Machines"),
  not PS1 – unusable. Only 80065DA0 / 30065A22 are in PS1 format, unconfirmed.
- ~~game.toml contains the absolute disc path~~ → done 2026-11-05:
  placeholder disc/game.cue.
- ~~The Git history contains removed files~~ → done 2026-11-06: removed
  generated/ and docs/reference/ from all commits with filter-branch,
  cleaned up reflog/gc (pack 633 KB). All commit hashes have changed.
- Is track 1 verified by Redump? (compare the MD5 above with redump.org)
- The FMV picture ends ~25 px (at a window width of 1127 px) before the right edge,
  not on the left → compare with DuckStation (display area/offset?).
- Language: the game started directly in German without a language selection – where does
  the choice come from (BIOS language setting of OpenBIOS? memory card?) →
  check against DuckStation.
- ~~Sound in the intro cannot be checked by me~~ → done: the user has confirmed the sound (2026-11-05).
- PLAN.md once says "SSLES-01921" – probably a typo for SLES-01921.
- ~~Are players eliminated at the edge of the picture in Vs mode?~~ Yes, at the
  original 4:3 border (with widescreen too, logic unchanged). Checked only on
  Mice N Easy (elimination at the bottom); elimination at the sides on
  other tracks unchecked.
- ~~Widescreen: missing polygons at the left edge~~ → solved through
  sxy_read_sites (phase 6). Netplay checked with the new cull
  (2026-11-06: Vs, both 16:9, x_margin 85 on both, ~4 min desync 0,
  core_mismatch 0, pictures of both peers equal); other tracks unchecked.
- Framework tool: wtrace does not see write accesses from native code
  (it hangs only on the slow memory path). Not fixed, a framework change.
- Framework tests: 13 recompiler tests already fail without my changes
  (upstream drift), a standalone runtime build stops at dma.c
  (timespec_get) – not from me, not touched.
- Menus/character selection with widescreen not looked at systematically
  (loading picture 3D wide, looked ok).

## Known bugs
| No. | Description | Where/when | Status |
|-----|--------------|---------|--------|

## Session log
- 2026-12-26 – 0.5.0: move to `BenGlut/psxrecomp` `kit-common` 64bb62cd (upstream 5756c2ed plus the common kit commits).
  - 16:9: the frameworks of 0.2.0 to 0.4.0 did not know `[widescreen.cull] sxy_read_sites` and said nothing, so polygons
    beside the 4:3 picture were missing. `kit-common` knows the key. The 28 instruction hooks written meanwhile are dropped.
  - Is the plugin's wider circuit view (corner rays, sheets) still needed? States saved in the demo of all 41 circuits,
    184 moments, 102 of them just after a sheet was added; each replayed for 8 frames with and without it. In 183 the scenery is the
    same (only the glow of a bonus moves). Circuit 30, 802 frames in: without it a row of triangles of the ground is
    missing at the left edge. Kept. Longer replays cannot be compared: more scenery costs guest time and the races part.
  - Multitap: with upstream 162963d67 no player had any input (the game sends 43h once and never clears REQ, so the tap
    stayed in its short answer). Cured in 64bb62cd, sent upstream as RetroPortingToolKit/psxrecomp#1202. One button of each
    of the eight seats read back in the game's words at 0x80076548 (u16 each), alone and together.
  - Save states of earlier versions are refused (no build record). Memory cards are not touched by the move.
<!-- Short per session, newest on top. Summarise older entries from time to
     time so that the file stays clear. -->
- 2026-12-20 – Track editor part 9 (decor): spike (back sides are missing → double; large
  faces hide drivers → edge ≤ 1024), `decor.py`, `track.json` `decor`, Blender "Mark as
  decor", evidence in the game and netplay 2 peers. Waiting for the OK.
- 2026-12-20 – Track editor part 8 (start grid): spike (chunk 11 node 0 = anchor),
  `start.py`, `track.json` `start`, build check, Blender arrow, evidence in the game. Waiting for the OK.
- 2026-12-20 – Track editor part 7 (racing line): spike (cell grids carry line point numbers),
  `line.py` (format with id, relabelling, detour), CLI `line`, Blender button, evidence
  single race and netplay. VR on its own branch `vr`. Waiting for the OK.
- 2026-12-15 – Track editor part 3b (8 MB): spike (hook `0x80050EEC`), spec/plan, `limits.max_data_growth_8mb`,
  `pack` with a requirement on `mmr.ram8`, plugin + package `mmr.ram8`, evidence (rollback 2 peers, Vs 8 SCALECTR, refusal).
  Game tests faster: `quick8.sh` (frame 300 instead of the menu), start immediately after loading.
- 2026-12-15 – Track editor part 3a: memory limit of all 41 tracks measured,
  variant C examined, framework resource with size/sha256, `pack` plugin path with a limit,
  plugin `mmr_tracks`, evidence single player/Vs 8/netplay, figure surcharge. Waiting for the OK.
- 2026-12-15 – Track editor part 2 finished: game test of the changed
  RATMAZE1 (floor, end wall, texture, racing line; single race and netplay Vs,
  desync 0), Blender add-on (import/export/build mod, smoke test, real wall moved in Blender
  → the figure stops there), guide docs/track-editor.md. Check:
  check 41/41, export/build 41/41, mesh round trip 41/41.
- 2026-12-14 – Kits built locally instead of by CI (user's wish: Actions quota):
  workflow only by hand from now on (f809f72). New scripts/build_kit_local.sh:
  clean worktree of HEAD (submodules from local copies). windows-x64:
  cross build with toolchain-mingw-w64.cmake (Fedora mingw64-gcc-c++,
  winpthreads-static), static, stripped → 48 MB, only system DLLs; same
  file list as the first local attempt; check as in CI ok; under Wine
  the launcher starts (like the CI kit). linux-x64: in the Ubuntu 24.04 container
  (podman), because glibc is 2.43 locally (otherwise the kit does not run on older distros) –
  not run yet (needs an image download, user's OK). macOS: only on
  a Mac.
- 2026-12-14 – Phase 7 item 4, OpenBIOS resident code (framework locally,
  not committed yet): the kernel code in the interpreter is not from OpenBIOS
  but installed by the game: SLES-01921 copies a 28-word helper program
  from its EXE (0x8006068C) to 0x8000DF80 and patches the kernel slots
  0x281C (jalr 0x3554) and 0x357C (jr 0xA000DFAC). The code at DF80 is
  word for word the SCPH-1001 recipe (CRC 0x4EE6AC69, 5 states, 2 sessions).
  Entry through KSEG1 (uncached) → needs a KSEG1 variant. Changes:
  bios_resident_code.json OpenBIOS entry with dispatch_entry_segments
  (kseg1 DFAC/DFC0/DFD4); extract_generic: optional dispatch_entry_segments
  (checked) + default ROM PSXRECOMP_BIOS_ROM → SCPH1001.BIN → openbios.bin
  (in aot_overlay_pipeline too); test extended. Game: aot/overlays.json
  bios_resident=true, expected_records 13. Measured with an empty run-time cache:
  A000DFAC 9400 native calls, helper program no longer interpreted (before
  ~188k instructions while booting). 0x281C/0x357C stay interpreted (declared
  install_slots, ~70k instructions, only in the first ~15 s). Note: the
  run-time compiler had already translated the kernel page and helper program itself earlier
  (cache 11-08); the recipe makes it native from the first
  start. The race runs, pad inputs ok. Left in the race: MNG code in the heap.
- 2026-12-13 – Smooth motion spike found and fixed (framework, locally,
  user's OK for the counters; fix not committed yet): diagnostic counters stretch_*
  in the frame_gen command + PSX_FG_STRETCH_SHOT=PX (in-between picture with a distorted
  triangle as PNG). Hits at the race start/camera move, when the drivers stand
  close together: fit_view pairs corners one by one with the nearest equal identifier;
  figures share identifiers → one corner pairs with the neighbouring figure (pushed as OBJECT
  from the neighbour, or left standing as "world" when the wrong
  partner happened to be at rest) → a long line between two figures. Fix in
  fg_cam_fit: in moving triangles with three paired corners, two
  agreeing corners outvote a third one whose movement deviates by more than 1.5 × the longest
  edge → this position NEIGHBOUR in all triangles (mispaired).
  Test test_mispaired_instance (red without the fix, green with it), frame_gen_test
  2070/0. gl_frame_gen_test: p05 checksums identical to the state without the fix; 33
  failures of the present thread variants without the fix too (environment). In the game
  150 s at 16:9: stretch_max 123 → 66 px, in-between pictures > 60 px 64+ → 2
  (one outside the picture, one in the starting camera move with vertical
  white stripes – probably a light effect, unchecked).
  Result screen (user: "looks strange"): the game itself has a
  trailing effect there (without smooth motion too). With smooth motion it pulses
  (in-between pictures 1–3 almost sharp, 4–5 double): the game blends the
  previous picture over the new one, the in-between pictures do not read it properly (known
  limit in FRAME_GENERATION.md). Open; idea: do not interpolate such
  pictures.
- 2026-12-13 – Result screen solved (framework, locally, not
  committed yet): pictures with a textured draw command whose texels are in a
  display buffer (framebuffer feedback) are not interpolated
  (rejected_feedback, "samples a display buffer"). Measured: race 80 s fully
  interpolated, rejected_feedback +0; from the result screen on every picture
  rejected (real pictures, no pulsing). Some intro/transition pictures are
  affected too (98 at the start). gl_frame_gen_test: checksums identical.
- 2026-12-13 – Phase 7 item 1, open smooth motion tests: (1) netplay
  with unequal settings (peer 0 PSX_RENDER_THREAD=1 PSX_FRAME_GEN=1,
  peer 1 off): the framework never starts the render thread in netplay
  (gl_rth_eligible: !psx_netplay_active()), log "render thread requested but
  not started" → smooth motion always off in netplay, no desync risk.
  The README claimed "each netplay player may choose it freely" → corrected.
  (2) Offline 16:9 (mmr.widescreen) + smooth motion, Challenge Mice N
  Easy at full speed, 40 s: 25 flips/s, 147 generated + 24.5 real pictures/s
  (175 Hz), trips 0, gen ~0.6–1 ms, present_shot shows 16:9 correctly.
  mods/state.toml reset afterwards. (3) The user rarely sees a
  long spike coming out of a model → probably an in-between picture
  (object vertex paired/estimated wrongly; frame gen is tuned for R4).
  Not caught yet; tool: PSX_PRESENT_SHOT_BURST=N. Open.
- 2026-12-13 – Fork PR #2 (CD command after the acknowledgement) merged, number of players
  5 → 8 (game.toml players, CMakeLists MAX_PLAYERS, README). Checked: CD
  unit tests (sector_fifo, irq_mask, getlocl, resident_sector, lid_state)
  green; offline 8-player build with multitap=true: the intro decodes completely (320/200
  macroblocks, before 319/320 + hang), main menu. Netplay locally 8 peers
  (host_relay): the intro runs, language, Vs, all 8 joined (1-A..
  1-D, 2-A..2-D), Mice N Easy with 8 drivers, ~2 min full speed; up to tick 15292
  desync 0, core_mismatch 0, stall ok on all peers. The earlier standstill
  at tick 877 did not occur again. Note: the CDF5 save state extension
  of the PR collides with upstream master (there CDF5 = CD audio volume);
  when switching to upstream drop the PR commit, take upstream bb487397.
  The old slot 9 save state does not load with the new build (LOAD FAILED, as
  already after earlier code changes) → for players: save states from v0.1.1
  are invalid after the update; memory card files are separate
  (not checked separately).
- 2026-12-13 – Phase 7 item 4, MNG code: with tools/mung.py (BenGlut)
  unpacked DOB_BIN.MNG (32 entries) and SA_BIN.MNG (12): only data blocks,
  one code module each. Layout: 0x14-byte head {0, 1, length, module ID (DOB
  0x23…, SA 0x17…), 0}, then MIPS code, end 0xFFFFFFFF. In the race (slot 9,
  Mice N Easy) found 6 modules in the heap through read_ram (SA 00/01/02/04/05,
  DOB 06). Comparison word for word: all deviations are j/jal with a target in the
  module, linked for base 0x800C9880 and moved to the load address
  (DOB 1, SA 59/39/29/52/11 places, 0 errors); all other words
  equal to the file, no HI16/LO16 relocation. So an AOT method would be
  possible, but only for known heap placements (like
  counted_relocated_members); new placements would stay interpreted.
  Little benefit (~4k instructions/s in the interpreter), framework work needed →
  not implemented, the user decides.
- 2026-11-08 – Phase 7 item 4 (overlay coverage): (1) game.toml
  [game] text_size 0xBA000 → 0x60000: the EXE bytes end at 0x8006FF9C,
  above that BSS into which GAME.BIN/PRERACE are loaded. With the old value
  the static analysis took the BSS for EXE code; the stale text guard
  therefore sent calls into GAME.BIN to the interpreter. (2) Because of this
  the generic raw code heuristic put SCALECTR.TT/WARGAME.TT (track data,
  "MUNG") at 0x800C452C → into aot/overlays.json generic_exclude_files.
  (3) Framework (user's OK): resolve_self_limited_jump_table now also accepts
  `add` instead of `addu` in the table address → 6 jump tables in
  0x8001D7E0..0x8001E954 (floor renderers, 8 cases each) native; test
  computed_stride_jump_codegen extended (red without the fix, green with it);
  ctest: 12 failures with the fix versus 14 in the starting state, no new failure.
  (4) seeds/ghidra_funcs.txt: call_root 0x8001ADE0 (jal target from overlays,
  before it a halfword data table). Measurement 20 s race (Mice N Easy):
  before fallback 52997, after 26579 blocks; 0x8001D800/0x8001DDD4/
  0x8001ADE0 no longer interpreted. Left: OpenBIOS kernel in RAM
  (0x281C/0x357C/0xDFxx, ~3k instructions/s) and MNG code in the heap (~4k instructions/s).
  Slot 9 save state made anew (countdown). Warnings in the release build: 35.
  Cross-check: regeneration reproducible (42 files equal); boot,
  language, title, main menu, mode, character and track selection: in the
  interpreter only the OpenBIOS kernel 0x281C (~4k instructions/s); race at full speed up to the
  result screen (RESULTS) ran through, there ~9k instructions/s (kernel +
  MNG code, this time at 0x801AF9EC). MNG loader and OpenBIOS kernel parked as
  framework topics (little benefit).
- 2026-11-08 – Phase 7 item 1 (60 fps, experimental): the framework's
  frame generation (redraw, docs/FRAME_GENERATION.md) runs without adaptation.
  The race flips every 2 VBlanks (25 Hz); at 175 Hz 6 in-between pictures/flip,
  gen ~0.26 ms, camera fit 170–290 inliers of 230–420 pairs, 48 s of driving with
  steering: 0 breakers, game speed 25 flips/s unchanged; scene change →
  "few inliers"/"no projections" → real picture (correct fallback).
  The launcher line "Smooth motion" was always hidden for PSX → new
  generic key [video] offer_frame_generation (user's OK,
  psxrecomp locally); game.toml sets it. The player's way through settings.toml
  (render_thread + frame_generation) checked. Slot 9 save state invalid after the
  rebuild → made anew (Challenge, Mice N Easy, countdown).
  Open: netplay test with unequal settings, widescreen combination,
  visual test by the user.
- 2026-11-08 – Phase 7 item 3 (user's OK for the framework change): the Linux kit
  now needs only Python 3. Without system tools the setup page offers the
  download of cmake-clang-v1 (only after confirmation, or `ensure-toolchain`,
  or RETCOMM_TOOLCHAIN_DOWNLOAD=1; rebuild never downloads unasked). System
  tools still come first. Framework psxrecomp 46ae0977, also
  fixed: the host ignored RETCOMM_TOOLCHAIN_CACHE as the target; the self-check
  toolchain_ready was always false on Linux; the sysroot build took
  the system OpenSSL (openssl/evp.h was missing) → now a portable SHA-256.
  Checked without cmake/ninja/gcc in the PATH: CLI ensure-toolchain + generate +
  rebuild → the game boots (50 fps, no libcrypto), forwarding OK;
  wizard download (C path called through gdb) installs into an isolated
  cache, toolchain_ready true; four self-check cases correct. Test
  test_setup_bios_assets adapted to the new rule (24+2 tests OK).
  Open: click test of the wizard by the user; kits not published
  again yet (v0.1.0 has the old state).
- 2026-11-08 – The workflow .github/workflows/setup-kit.yml builds the Linux and
  Windows kits (tag vX.Y.Z → release, otherwise an artifact). Both attached to v0.1.0;
  CI Linux kit checked with an own disc (boots, forwarding), Windows kit
  under Wine up to the launcher (the toolchain download needs curl.exe = Win10 1803+,
  Wine has none). User: "runs well".
- 2026-11-08 – Cleaned up: deleted the test folder ~/Projects/mmr-release (disc copy,
  generated code), build-dev, the netplay test peer build-release/peerB,
  __pycache__; renamed the framework branch locally to micro-maniacs.
- 2026-11-08 – Published: repo Taktloss/MicroManRecomp (public), fork
  Taktloss/psxrecomp (branch micro-maniacs). Kit packer in the framework
  repaired (project files, rabbitizer headers, generated/ check);
  kit scripts/package_setup_kit.sh: freshly unpacked → generate + rebuild
  with an own disc → boots into the intro, the setup EXE forwards.
- 2026-11-06 – Phase 6 addendum: FSR 1 into the framework (generic), new
  cull kind sxy_read_sites + 60 sites in game.toml → edge polygons are there.
  OpenBIOS stamps and docs/TCP_COMMANDS.md generated anew. Waiting for the OK.
- 2026-11-06 – Phase 6: graphics options checked, widescreen mod mmr.widescreen
  built, Vs netplay with widescreen desync 0. Waiting for the OK.
- 2026-11-05 – Phase 2 done: scaffold (--players 8, netplay, OpenBIOS),
  moved into the project folder, generate (1523 functions) + rebuild ok,
  boot up to the main menu proven by screenshots. No commit yet.
- 2026-11-05 – Phase 1 done: packages installed later, runtime rebuilt with
  Vulkan, ctest 149/161 (rest = upstream drift, documented).
- 2026-11-05 – Phase 1 begun: framework cloned + built (recompiler,
  OpenBIOS, runtime), ctest 146/161. Waiting for dnf install glibc-static glslc ccache.
- 2026-11-05 – Phase 0: read the psxrecomp docs (CLAUDE, AGENTS, CONTRIBUTING,
  GETTING_STARTED, GAME_PROJECT_SETUP, EXECUTION_MODEL, AOT_SHARDING, BUILDING,
  NETPLAY, WIDESCREEN, ENHANCEMENTS), games table + web search: no
  Micro Maniacs project. Changed nothing in the project except NOTES.md.
