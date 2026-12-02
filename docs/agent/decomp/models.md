# How models are drawn: nodes, skeletons, lighting, meshes (read in batch 11)

Read from the code (EXE 0x8001EBC4..0x80026EF0). Part format: `formats/characters.md`.
"(?)" = one reading, not confirmed. Batch 7 had two names swapped: the transform pass is
0x8001FFD8 and the lighting pass 0x800202AC (fixed here and in `drawing.md`).

## Node (scene graph, at least 0x8C bytes)

Every drawn model is a tree of nodes; racer models live inside the racer (a node at racer
+0x42C, since the batch-2 write trace saw this pass write racer +0x45C.. (?)).

| Offset | What |
|---|---|
| +0x04 | parent |
| +0x08 | first child |
| +0x0C | next sibling |
| +0x10 | local MATRIX (3 x 3 s16, translation s32 x 3 at +0x24) |
| +0x30 | world MATRIX (translation at +0x44), written by `NodeTransformUpdate` |
| +0x50 | flags (u16): 0x01 mesh, 0x02 hidden, 0x08 light node, 0x10 sprite, 0x18 = cull test, 0x40 visible this frame (computed), 0x80 skip |
| +0x52 | bit 0: take the parent's world matrix as is (cleared by `NodeSetPosition`) |
| +0x54 | sprite parameters (3 x u16) |
| +0x60 | bounding sphere for the cull test (x, y in +0x60, z and radius in +0x64) |
| +0x6C | s8 depth bias (x8 on the ordering-table depth), +0x6D s8 shading parameter, bits 22-23 of the word: light group |
| +0x6E | u16: bits 0-5 mesh flags (semi-transparency, ...) (?), above: lights to use |
| +0x6F | 255 = default lighting |
| +0x70 | pointer to the mesh (`{u32 part list, ...}`) or to the sprite object |
| +0x78 | light matrix (18 bytes) computed by `NodeLightsUpdate` |

Helpers: `NodeCreate` 0x80026DF8, `NodeSetPosition` 0x80026BDC, `NodeSetPoseBytes`
0x80026D24 (3 angle bytes x 16 + 3 s8 offsets x 2, an animation key), `NodeSetPose`
0x80026D94 (angle bytes + s16 offsets), `NodeHide` 0x80026EB8 / `NodeShow` 0x80026ED8
(flag 0x02).

## ModelListDraw(root) EXE 0x80026CD8

```
CameraMatrixSet(0x80070260)          0x80023628: GTE rotation/translation from the camera
NodeTransformUpdate(root)            0x8001FFD8, recursive:
    world = parent world x local (GTE), or the parent's world when +0x52 bit 0
    flags: clear 0x40; skip 0x82; with 0x18 test the bounding sphere (0x80020FAC);
    visible -> set 0x40, recurse into the children
NodeLightsUpdate(root)               0x800202AC, recursive, visible nodes only:
    light node (0x08): walk the light list [0x80068B74] (records {next, r, g, b, flags,
    position or direction, radius}), keep the lights of the node's group, build the light
    directions (+0x78) and colours (0x80068B9C); mesh nodes with +0x6F != 255: rotate the
    light matrix into the node's frame (0x8002054C)
NodeTreeWalk(root, NodeDraw)         0x8004A71C: pre-order walk, the callback says whether
                                     to go down
```

`NodeDraw` 0x80026A2C, per node, only when `(flags & 0x42) == 0x40`:

- light node: selects light group `(+0x6C >> 22) & 3` (0x800298E0) and copies its light
  matrix to the scratchpad 0x1F800000 for the subtree;
- sprite (0x10): copies the world position into the sprite object and draws it with
  0x8001B2B4 (the 2D path);
- mesh (0x01): world x camera matrix (0x8001AA6C) -> GTE, lights (default 0x8001A3A8, or
  the node's +0x78 with 0x8001A3D0 / 0x8001A3FC / 0x8001A428), then
  `MeshDraw(part list, +0x6E & 0x3F, +0x6C, +0x6D)`.

## MeshDraw(list, flags, bias, shade) EXE 0x8001EBC4

Reads `{u16 kind, u16 count}` headers until FFFF FFFF and jumps through the table at
0x8001EB44 (32 entries); writes GPU packets into the primitive buffer [0x80078B00] (at most
3000) and the ordering-table window set by `SetOtWindow` (0x80064C48..0x80064C50).
Polygons behind the camera or with depth < 32 are dropped.

| Kind | Record bytes | GPU primitive |
|---|---|---|
| 0 / 16 | 32 | F3 flat triangle |
| 1 / 17 | 40 | F4 flat quad |
| 2 / 18 | 44 | FT3 textured triangle |
| 3 / 19 | 52 | FT4 textured quad |
| 4 / 20 | 40 / 56 | G3 gouraud triangle |
| 5 / 21 | 52 / 52 | G4 gouraud quad |
| 6 / 22 | 52 / 68 | GT3 gouraud textured triangle |
| 7 / 23 | 64 / 88 | GT4 gouraud textured quad |
| 8-15, 24-31 | | not drawn |

Bit 0 = quad, bit 1 = textured, bit 2 = gouraud, bit 4 = lit by the light matrix (normals
in the record; the unlit kinds carry ready colours). Characters use 2, 6, 18 and 22. The
sizes match every part of the 4 .GC files (`test_disc.test_character_parts_match_mesh_draw`)
and `mm_model.MESH_DRAW_KINDS`. Circuits do not use this path (`drawing.md`, PolysTransform).

## What it means for "Reforged"

- **Replace a character model**: hook `NodeDraw` (or `MeshDraw`) for the racer's mesh
  nodes; the world matrix at node +0x30 is final after `NodeTransformUpdate`, so a native
  renderer can draw its own mesh there and skip the PSX polygons.
- **New PSX-side models**: any of the 16 kinds above; quads (odd kinds) halve the record
  count for the same surface, and lit kinds (16+) follow the race lights.
- **Hide or show parts**: flag 0x02 (`NodeHide` / `NodeShow`).

## Not read yet

The cull test 0x80020FAC, the light record flags in detail, the sprite object, the
primitive flags (+0x6E) and `MeshDraw`'s per-kind code (clipping, colour, texture page).
