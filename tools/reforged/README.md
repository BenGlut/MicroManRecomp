# Reforged sandbox

Branch `reforged-sandbox`: experiments towards a "Reforged" Micro Maniacs (edited textures,
models and circuits). Everything here builds **from the player's own disc**; no file derived
from the disc is committed. Test packages are written into a game build's
`mods/installed/` and enabled in that build's `mods/state.toml`.

## How an edit reaches the game

`make_mod.py` reads one file from the disc image, edits it, rebuilds the MUNG container with
`tools/mung.py` (byte-identical when nothing changes) and writes a mod package whose
`[[overlay]]` (`target = "disc_user"`, offset = LBA x 2048) makes the runtime serve the edited
bytes whenever the game reads that file. The disc image is never modified. The rebuilt file
must keep the original size (same sectors).

## Proven in game (2026-11-30, headless runs with the debug server)

| Test | File | Result |
|---|---|---|
| Unchanged rebuild | `DATA/FE.MNG` | byte-identical to the disc |
| Textures, crude | `DATA/FE.MNG`, `vram-swap-rb` | language and main menus change |
| Character recolour | `DATA/RUN.GC`, `clut-swap-rb` | runners in the demo race turn blue |
| Character 3D model | `DATA/RUN.GC`, `model-scale --part 0 --factor 2` | the 4 racers loaded in RAM carry the edited vertices, no stock copy |
| Circuit recolour | `TRACK/GREENHOU.GT`, `clut-swap-rb` | wood and soil of the demo circuit turn blue |
| Move an object | `TRACK/GREENHOU.GT`, `block-move --block 15 --dx 6940 --dy 4947 --dz 41` | the green planter stands on the start line at the countdown; racers drive onto it (its floor grid moved with it) |
| Race camera | `TRACK/GREENHOU.GT`, `camera-zones --factor 1.8` | the camera is pulled back over the whole bench from the countdown on |
| Handling | `TRACK/GREENHOU.GT`, `race-tuning --set speed=3360 --set accel=137` | racers' top speed 1701 -> 2552, acceleration and turn rate 69 -> 104; mean speed +23% over the first 15 s; one racer overshoots corners |
| Add an object | `TRACK/GREENHOU.GT`, `box-add --at 16400 19300` | a new yellow and magenta box (a new chunk 0 block built from scratch) stands by the start line |
| 8 MB RAM | `box-add --scatter 160 --size 160 160 120 --grow --big-heap` | 160 boxes (+135 KB): the heap moves above 2 MB, the race runs (crashes without `--big-heap`) |
| Bigger file | `box-add ... --count 20 --step 260 900 --grow` | a 20-box slalom (+16,960 bytes): the file moves to the end of the track, its directory entry is patched, the race runs |
| Solid added object | `box-add --at 16900 19650 --size 500 600 200` | racers are stopped by the box and one drives on top; with `--no-collision` they drive through it |

The demo race (idle at the main menu) loads `RUN.GC` and `GREENHOU.GT`, so these can be
checked without driving the menus.

## Lessons

- The game rewrites character palettes at race time (player colours) from copies kept in
  each entry's data block: a recolour must patch the VRAM palette **and** those copies.
- Palette ids in models and circuits map to VRAM tiles through the MUNG tile list
  (tile t = VRAM x (t & 0xFF) * 32, y (t >> 8) * 32).
- Vertex edits that keep the polygon count work as-is.
- A circuit is a chain of object blocks (`tools/mm_model.py` notes). Moving a whole block
  only needs its polygons, frame, box and collision-volume boxes shifted: both grids are
  local to the block. The demo race's AI differs from run to run, so compare at the start
  countdown, whose camera is fixed.
- Not checked yet: whether the moved object's collision trees (block +0xAC) follow it, and
  the lawn's fall-off cells under a raised object that moved.

## Limits found

- A file cannot grow: the next file starts right after it on the disc. An added object must
  fit in the sector padding of the data block (1644 bytes on GREENHOU: a 10-quad box is 744).
  Bigger additions need room made elsewhere in the same file.
- The added box gets one collision region (a 2D BSP over its top face, see
  docs/agent/formats/collision.md); other shapes need their own trees.
- `make_mod.py` re-checks every edited circuit with `mm_model.track_problems` and refuses to
  write one that fails.

## Tests

    python3 -m unittest discover -s tools/tests -v

`test_synthetic.py` builds a small circuit in memory (no game data). `test_disc.py` runs on
the player's own disc (found in `disc/` or given with `MM_TRACK1`, skipped otherwise):
every MUNG file rebuilds byte-identical, all 41 circuits pass the format checks, the floor
is found under the racing line (cell byte 2 = nearest node for 90% of the nodes), camera
zones are in range, every character loads, and each sandbox edit builds a same-size package
with a correct manifest. 28 tests, about 20 seconds. Full guide: docs/agent/README.md.

## Next

- Texture upgrades are better done with the runtime's HD texture packs (no disc edit).
- Model replacement with the same vertex count (import from OBJ), then new polygon counts.
- Circuit edits: rebuild the coarse grid from edited geometry (new polygon counts), then
  the floor grid for new drivable surfaces; decode the collision trees.
