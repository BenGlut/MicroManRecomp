# Characters (chunk 2 of a .GC data block)

Code: `mm_model.part_table`, `primitives`, `animations`, `load_model`, `cmd_export`.
Loader in the game: 0x80025B80. Tests: every .GC model loads.

Offsets from the chunk payload (chunk start + 12):

- Header: u32 part_table, u32 anim_index, u32 anim_tracks, u16 parts, u16 parts_low ...
- part_table: {u32 offset, u16 0, u16 part_id} per part; two detail levels of 12 parts (high
  then low), sometimes extra parts.
- Part: lists {u16 kind, u16 count, records} ended by FFFF FFFF. Record = 3 x {s16 x, y, z,
  u16 pad} (first pad = uv2), normals (3 x 8 when smooth, else 1), colours + GPU code
  (3 x 4 or 1 x 4), {u8 u0, v0, u16 clut} {u8 u1, v1, u16 tpage}.
  Kinds: 22 = 68 bytes (0x34), 18 and 2 = 44 (0x24 / 0x26), 6 = 52 (0x34, one normal).
- anim_index: {u16 first_track, s8 tracks, u8 flags} per animation (0, 0 = none); flags bit
  0 = not restarted when asked again.
- anim_tracks: {u32 offset, u32 0xCDCDCDCD, u16 flags (0x10: hold the last frame), u8
  frames, u8 key format}; at offset: frames x 12 joints x 6 bytes, joint by joint:
  {u8 rx, ry, rz (256 per turn), s8 x, y, z (the game doubles them)}; key format 1 would be
  10 bytes with s16 offsets (unused). Layout read from the game's player
  (`decomp/animation.md`); until batch 12 the exporter read it 2 bytes late, taking rx and
  ry from the next key. Track 0 = rest pose; part i of the high set belongs to joint i;
  rotation: about Y, then X, then Z, by the negated angles (`decomp/camera.md`).

## Palettes

The game rewrites racer palettes at race time (player colours) from copies inside the data
block: a recolour must patch the VRAM palettes and those copies (`make_mod clut-swap-rb`).

Every part names a palette on row 0, 9, 18 ... 63 of its block; the 8 rows below each hold the same palette in
the 8 player colours (node +0x6E bits 0-3 add the row, `decomp/drawing.md`). In the 48 blocks of the 4 .GC files
every texture area and every palette lies in the block's own 8 tiles. The 4 files hold the same textures.
A race puts the block of racer n 64 n halfwords to the right (24 saved races, 5 racers).

## Open

New polygon counts (import from OBJ), new characters (character tables are in the code).
