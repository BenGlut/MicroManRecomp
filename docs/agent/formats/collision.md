# Collision volumes and BSP trees

Code: `mm_model.collision_volumes`, checks in `track_problems`; builder
`make_mod.edge_volume`. Source: handler 0x80089100 (GAME), walker 0x80086990 (GAME), edge
fetch 0x8001ADE0 and table 0x8001ADA0 (EXE), polygon normal 0x80087320 (GAME).

## Volume table (block +0xAC, count at +0x9E)

u32 offsets from the table to records. Type = byte 6 & 0x7F (bit 7 = a flag). Counts on the
41 circuits: type 1: 2094, 7: 247, 2+130: 166, 3+131: 163, 4: 93, 5: 41, 6: 23.

## Type 1, 6, 7 record (0x44 bytes, then nodes)

| Offset | Field |
|---|---|
| 0x00 | s16 min x, y, z; u8 type; u8 0 |
| 0x08 | s16 max x, y, z; s16 0 |
| 0x10 | MATRIX diag(4096, 4096, -4096), pad 0xCDCD; 0x24 3 x s32 0 |
| 0x30 | u32 node count of both trees |
| 0x34 | u32 0; 0x38 u32 0xF000 |
| 0x3C | u32 tree 1 offset from the record (0 = none); 0x40 u32 tree 2 offset |

Other types, read in `RacerVsVolumes` 0x8008746C (dispatch at 0x800891D8, batch 4):

| Type | Record | Test |
|---|---|---|
| 2 | 12 bytes {s16 nx, ny, nz (4096 = 1); u8 type (0x82 or 2); u8 flags; s32 distance} | infinite plane: the room's floor (0, 0, -4096) and its four walls, 166 on the 41 circuits |
| 3 | 0x44 bytes like type 1, matrix at +0x10 (diagonal 4096), translation at +0x24 | oriented box; the contact kind comes from the face normal; material byte at +0x30 |
| 4 | 16 bytes {s16 min x, y, z; u8 4; u8 flags; s16 max x, y, z; s16 ?} | axis-aligned box, `SegmentVsBox` 0x8008D2BC with the racer's half height |
| 5 | 0x44 bytes, rotation matrix at +0x10, translation at +0x24 | oriented box: the motion is turned into the box frame (0x8001A7C0), then `SegmentVsBox` |
| 1, 6, 7 | 0x44 bytes + BSP trees (below) | polygon soup through the two trees (`BspWalk`) |
The same typed records are used by characters (chunk 2, loader 0x80025B80).

## BSP node (8 bytes)

`{u16 polygon, u16 flags, u16 front, u16 back}`

- polygon = word offset (x 4 bytes) from the block's first polygon list
  (grid table + smallest non-zero cell offset). Its record starts with the vertices.
- The splitting line is an **edge** of that polygon, in 2D (x, y), seen from above:
  selector = (flags & 3) | ((flags & 0x40) >> 4) -> vertex byte offsets from 0x8001ADA0:
  triangles 0-1, 1-2, 2-0; quads (flags & 0x40) 0-1, 1-3, 3-2, 2-0.
- Point P is in **front** when cross(B - A, P - A) < 0 (right of A->B, x right, y up).
- flags & 4: front is a leaf, `front` = a polygon (offset) or 0xFFFF = empty.
  flags & 8: same for back. Otherwise front/back are node indices (root = 0).
- Other flag bits (0x20, 0x80, 0x100): meaning open; copy the game's patterns.

The walker tests a segment (racer motion) against each line, descends, records hits in a
list at 0x800C0928 (56-byte entries, contact polygon at +52); 0x80087320 turns the contact
polygon into a normal (racer +124).

## How the game encodes a solid region

Convex region of a polygon whose vertices run counter-clockwise seen from above: one node
per edge; front = empty leaf (outside), back = next node; the last node's back leaf = the
polygon itself (flags like 0x2E or 0x6F). Tree 1 leaves are mostly upward faces and walls
(the surface under the racer), tree 2 leaves walls and undersides.

## Proven

All 453,554 nodes of the 41 circuits valid. In game, a box built with one 4-edge region
(`box-add`) stops the racers and can be driven on; without it they drive through it.
