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
- anim_index: {u16 first_track, u16 tracks} per animation (0, 0 = none).
- anim_tracks: {u32 offset, u32 0xCDCDCDCD, u16 flags, u16 frames}; at offset + 2: frames x
  12 joints x 6 bytes, joint by joint: {s8 rz, s8 x, y, z, s8 rx, s8 ry}; y up, 256 per
  turn; track 0 = rest pose; part i of the high set belongs to joint i (axis order read by
  eye, not from code).

## Palettes

The game rewrites racer palettes at race time (player colours) from copies inside the data
block: a recolour must patch the VRAM palettes and those copies (`make_mod clut-swap-rb`).

## Open

New polygon counts (import from OBJ), new characters (character tables are in the code),
one character's head texture lives in another file.
