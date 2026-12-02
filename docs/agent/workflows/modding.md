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
| `race-tuning` | `--set speed=N --set accel=N --set ai=N` (or `--set 0-43=N`), game units | a circuit's race settings (chunk 18): top speed, acceleration and turn rate, AI speed factor |
| `box-add` | `--at X Y --size W D H [--no-collision] [--count N --step DX DY] [--scatter N]` | new solid box object(s); with DX != 0 the boxes alternate between y and y + DY (slalom); `--scatter N` spreads N boxes on a grid around X Y, on a floor, 450+ units from the racing line |
| `mung-identity` | | rebuild unchanged (sanity) |

Library functions for new edits: `make_block`, `edge_volume`, `quad`, `floor_below`,
`surface_z`, `add_block`, `move_blocks`, `camera_zones`, `is_circuit`; packaging:
`plan_growth`, `dir_patch`, `verify_writes`, `PatchedDisc`, `write_package`.

Saves are not a disc edit: `tools/re/save.py unlock IN.mcd OUT.mcd` marks circuits as won
in a copy of a memory card (unlock rules: `decomp/save-data.md`).

## Growing a file (`--grow`)

Without `--grow` the edited file must keep its sector count. With it, `plan_growth`:
1. writes the grown file at the end of the data track, over the last files before the free
   tail (the .TT ghosts) and the tail;
2. writes those files back to back into the grown file's old slot;
3. patches each moved file's directory record (LBA, size) with a guarded `[[patch]]`.
`verify_writes` then re-reads the whole disc through the patched directory (`PatchedDisc`)
and refuses the package unless every other file is unchanged and nothing overlaps.
Assets are named `NN_<lba>.bin`; `00_` is the edited file.

## More RAM (`--big-heap`)

Adds a `[[requirement]]` on the bundled `psx.enhancement.8mb-ram` package (the runtime then
emulates 8 MB of main RAM, like the development kits) and guarded `main_exe` patches that
move the game's heap base to 0x80200000 and its end to 0x807FFF00 (`BIG_HEAP` in
make_mod.py; each stock word is checked against the player's executable). Patched code runs
through the runtime's interpreter path, the rest stays native. Proven: a circuit 135 KB
bigger races with its data at 0x80296B4C; without the flag the same circuit crashes.

## Limits

- RAM: without `--big-heap`, about 100 KB of heap stay free during the demo race
  (+16,960 bytes left 101 KB; +135 KB crashes). With it, 6 MB.
- Disc: up to about 300 KB more per file with the current plan (tail + .TT area).
- A new block holds at most 2047 units per side (one grid cell).
- Collision is generated for one convex region (the box top) only.
- Texture upgrades are better done as runtime HD texture packs than as disc edits.
