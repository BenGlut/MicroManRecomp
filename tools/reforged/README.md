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

## Next

- Texture upgrades are better done with the runtime's HD texture packs (no disc edit).
- Model replacement with the same vertex count (import from OBJ), then new polygon counts.
- Circuit edits: rebuild the coarse grid from edited geometry (new polygon counts), then
  the floor grid for new drivable surfaces; decode the collision trees.
