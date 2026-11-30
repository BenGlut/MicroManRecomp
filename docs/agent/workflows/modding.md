# Building mods from edited game files (`tools/reforged/make_mod.py`)

## How an edit reaches the game

make_mod reads one file from the disc image (ISO 9660 over MODE2/2352), edits it, rebuilds
the MUNG container (`mung.build`, same size enforced), checks circuits
(`track_problems`) and writes a package:

```
<build>/mods/installed/<id>/0.1.0/manifest.toml   format_version 11
<build>/mods/installed/<id>/0.1.0/assets/<FILE>
```

The manifest has one `[[overlay]]` with `target = "disc_user"`, `offset = LBA * 2048`,
`sha256` of the new file, `expected_sha256` of the original, and a `[[target]]` with
`game_id = "SLES-01921"` and `disc_sha256` of the data track. The runtime serves those bytes
whenever the game reads that file; the disc is untouched. A package is enabled in
`mods/state.toml` (format_version 2, `[[package]]` + `[[feature]]` id `test`).
Netplay peers need identical mod states.

## Edits

| Edit | Arguments | Effect |
|---|---|---|
| `vram-swap-rb` | | swap red/blue of every VRAM halfword (crude visible test) |
| `clut-swap-rb` | | recolour model/circuit palettes and their copies in data |
| `model-scale` | `--part N --factor F` | scale one part of every character model |
| `block-move` | `--block N ... --dx --dy --dz` | move whole circuit objects |
| `camera-zones` | `--factor F --turn T` | race camera distance / yaw |
| `box-add` | `--at X Y --size W D H [--no-collision] [--count N --step DX DY]` | new solid box object(s); with DX != 0 the boxes alternate between y and y + DY (slalom) |
| `mung-identity` | | rebuild unchanged (sanity) |

Library functions for new edits: `make_block`, `edge_volume`, `quad`, `floor_below`,
`surface_z`, `add_block`, `move_blocks`, `camera_zones`, `is_circuit`; packaging:
`plan_growth`, `dir_patch`, `verify_writes`, `PatchedDisc`, `write_package`.

## Growing a file (`--grow`)

Without `--grow` the edited file must keep its sector count. With it, `plan_growth`:
1. writes the grown file at the end of the data track, over the last files before the free
   tail (the .TT ghosts) and the tail;
2. writes those files back to back into the grown file's old slot;
3. patches each moved file's directory record (LBA, size) with a guarded `[[patch]]`.
`verify_writes` then re-reads the whole disc through the patched directory (`PatchedDisc`)
and refuses the package unless every other file is unchanged and nothing overlaps.
Assets are named `NN_<lba>.bin`; `00_` is the edited file.

## Limits

- RAM: the circuit data lives in a linked-list heap (block headers {u32 size, prev, next})
  right before other race data; about 100 KB stay free before the stack during the demo
  race. Measured: +16,960 bytes left 101 KB. Keep growth well below.
- Disc: up to about 300 KB more per file with the current plan (tail + .TT area).
- A new block holds at most 2047 units per side (one grid cell).
- Collision is generated for one convex region (the box top) only.
- Texture upgrades are better done as runtime HD texture packs than as disc edits.
