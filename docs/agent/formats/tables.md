# Other circuit tables (.GT data block chunks)

Rows below are `_chunk_rows`-style fixed records. Status: (C) from code, (P) probable.

| Chunk | Record | Meaning |
|---|---|---|
| 1 | variable: {u16 type 1-68, u16 size, ...} | (C) circuit objects. Type 13 is in every circuit; the types with code get a module of `BIN/DOB_BIN.MNG` through the EXE table 0x800655A8 (type -> module, -1 = none; at most 5 modules per circuit), counted by 0x8002A8A8 at load (`decomp/items-triggers.md`) |
| 5 | 8: {s16 a, s16 b, u16 yaw, u16 0} | (C) race camera zones, picked by floor byte 4. Camera at offset (0, a, b) from its target: distance sqrt(a^2+b^2) (2531-11727), pitch atan2(a, b) (3-80 deg), world yaw 2048 - yaw. Blends to a new zone (duration 2400). Not a rail. Proven: scaling (a, b) pulls the camera back |
| 9 | 20: {s16 x, y, z, u16, u16 index, s16, u32 distance, u16, u16} | (C) racing line; node 0's distance = lap length |
| 4, 20, 21 | 64 | (C) floor patterns: directions, trigger codes, materials (floor-grid.md) |
| 14 | 16: {u8 sound[4], base_sound, 0xFF, f1, f2, f3, special, 0xFF 0xFF, r, g, b, particle} | (C) materials (indexed by polygon flags bits 6-11 and chunk 21); f1-f3 (P) grip / bounce / speed; r g b particle = dust colour |
| -3 | 8: {u32 offset, u16 11025, u16 0} | (C) sound table into the entry's sound block |
| 6 | 16: {s16 x, y, z, u8 kind, u8 flags, u32 respawn time, u16 state, u16 0} | (C) pickups: kind 1/2 charge, 4 bonus token (bonus circuits: 30), 12-21 weapons; taken within 163 units (`decomp/items-triggers.md`) |
| 11 | 20: {s16 x, y, z, s16 dx, dy, dz, u24 distance, u8 1 or 3, u16 0-1229, u16 0xCDCD} | (C partly) track markers; 0x8002A4B0 finds the marker for a distance (u24 at +12) |
| 19 | {u16 size, 0, ?, keys} + keys {s16 x, y, z, 0} | (P) intro camera path |
| 18 | 44 x s32, one record | (C) race settings, converted at load by 0x80029910 with the type table 0x80065414 (0 raw, 1 /128, 2 /360, 3 x1000/4096, 4 >>12). Known: [1] base top speed (x128 on disc; 1920-3840), [4] acceleration and turn rate (x360; 91), [35] AI speed factor (raw, 4096 = 1; 3112-4505). Default record in the EXE at 0x80065364. Edit: `make_mod --edit race-tuning` |
| 10, 12, 13, 15, 22, 1, 2 | | open (12 = moving props, probable) |

Registration globals (pointer, count) are listed in CODEMAP.md.
