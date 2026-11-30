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
| `box-add` | `--at X Y --size W D H [--no-collision]` | new solid box object |
| `mung-identity` | | rebuild unchanged (sanity) |

Library functions for new edits: `make_block`, `edge_volume`, `quad`, `floor_below`,
`surface_z`, `add_block`, `move_blocks`, `camera_zones`, `is_circuit`.

## Limits

- Same file size: additions must fit in the data block padding (GREENHOU: 1644 bytes per
  entry; a solid 10-quad box = 848). See STATUS.md item 1.
- A new block holds at most 2047 units per side (one grid cell).
- Collision is generated for one convex region (the box top) only.
- Texture upgrades are better done as runtime HD texture packs than as disc edits.
