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

## Batch 64: model bank, instance create / copy / update, level of detail, node pool

Read from the code (EXE 0x80023870..0x80027374, static reading, nothing run); the header values
come from `mm_model.py`-style reads of the four character data blocks. "(?)" = inferred.
Callers and addresses are the proof. Companion section: `animation.md` "Batch 64".

### Corrections to earlier text

1. `models.md` "Node (at least 0x8C bytes)": a node is **exactly 0x8C = 140 bytes**; the pool
   slot is 144 (4-byte block header + node), `NodePoolCreate` 0x80026F14 (`addiu a1,zero,144`),
   and `InstanceSizeGet` 0x800269F4 computes `0x80 + 0x8C * (parts + 1)` (0x80026A10-0x80026A28).
2. `large-functions.md` row "`ModelPrimsPrepare(list, du, dv, mode)`" is wrong on the arguments:
   the two adders are **not texture coordinates**. `a1` is added to the halfword at record +42
   (the **texture page** word of the 44-byte kind, 0x80025460-0x80025474) and `a2` to the halfword
   at +38 (the **CLUT** word), nothing is added to u / v. The loader passes `a2 & 0xF` and
   `(a2 << 2) & 0x3C` (0x80025B4C-0x80025B5C): one **VRAM column offset** n in 64-pixel pages,
   applied to the page (n) and to the palette position (4 n, units of 16 pixels). The colour
   bytes are set to 128, the GPU code byte (+35) is `(code & 0xFF or 0xFE) | (2 if mode 1)`:
   mode 2 clears bit 0 (texture modulated, not raw), mode 1 sets bit 1 (semi-transparent). The
   rename is `ModelPrimsPrepare(list, pageAdd, clutAdd, mode)` (name kept). Only the 44- and
   52-byte cases were read; the other kinds go through the same jump table 0x80063440.
3. `ModelDataAnimOff` 0x80024F6C and 0x80024F78 are **tail labels of `ModelDataParse`**
   0x80024E8C (branch target of 0x80024EEC and the return of the track-overflow path), not
   functions: nothing calls them. The symbol on 0x80024F6C should go; 0x80024FF8 is likewise the
   second half of `AnimInit` 0x80024F80 (branch target of 0x80024FD4).
4. `models.md` "+0x6D shading parameter" and "+0x6C depth bias": confirmed as the defaults
   written by `NodeCreate` (-4 and -1, below).

### Character model chunk header (chunk 2 payload, `formats/characters.md`)

Fields the loaders read (offsets from the payload start, 0x0C of the chunk header already skipped):

| Offset | What | Proof |
|---|---|---|
| +0x00 | u32 offset of the part table | `ModelLoadParts` 0x80025B90-0x80025B9C |
| +0x04 | u32 offset of the animation index | `ModelDataParse` 0x80024ED4-0x80024EE0 |
| +0x08 | u32 offset of the track table | 0x80024EF4-0x80024F00 |
| +0x0C, +0x0E, +0x10 | u16 part counts of three **detail sets**: high, low, extra. In the shipped files 12 / 12 / 0 (13 / 13 and 16 / 16 for three models) | 0x80024E90-0x80024EC0, loop 0x80025BD0 |
| +0x12 | u16, 2..9 per model; **not read** by the loaders read here | open |
| +0x14 | u16 animation count (95 in all 48 models read) | 0x80024EC8-0x80024ED0 |
| +0x16 | u16 track count (all models of one .GC file share it: RIDE 17, SKATE 46, RUN 60-68, RUNSL 88-94); at 128 or more `ModelDataParse` gives up (0x80024F1C-0x80024F20) | 0x80024F04-0x80024F10 |
| +0x18..+0x1F | 4 x s16: **bounding sphere** (x, y, z, radius), e.g. (3, 101, -19, 187); copied to the root node +0x60 | 0x800241AC-0x800241C8, 0x80023CA4-0x80023CC0 |
| +0x20 | u32, 248..320 in the files read; **not read** here | open |
| +0x24 | u32 offset of a list of 16-byte per-part records (0 in the character files) | 0x80025BA0-0x80025BB0 |
| +0x28 | u16 count of **extra parts** (1 for three models), loaded only when the loader's 5th argument is non-zero | 0x80025CE0-0x80025CF0 |
| +0x30 | u32 offset of a list of variable-size blocks `{u32 size, ...}` (0 in the character files) | 0x80025BB4-0x80025BC4 |

### Loaded-model struct (0x260 bytes, what an instance points to at +0x08)

Built by `ModelDataParse(chunk, struct)` 0x80024E8C (called with `struct = slot + 8`): +0x000
animation index pointer, +0x004 track table pointer, +0x008 + 4 i key pointer of track i (chunk
base + track record u32; up to 128 tracks), +0x208 = 2 when the model has tracks (else 0),
+0x20C animation count, +0x210 track count, +0x214 / +0x216 / +0x218 the three part counts,
+0x21C / +0x220 / +0x224 (words) the **cumulative start index** of each set (0, n0, n0 + n1).
Returns the struct, or 0 when there are no tracks or 128 or more (the fields are still filled).

### Model bank and slots

- `ModelBankLoad(list, count, hdr)` 0x80023870: for `count` models in a list of `{u32 size, chunk}`
  it fills **model slots** at 0x800702E4, **616 bytes each** (0x80023C64-0x80023C80): slot +0 chunk
  pointer, +4 pointer to the part records, +8 the loaded-model struct above (0x260 bytes, so
  616 = 8 + 608). Pass 1 sums `ModelPartsSize` (0x80025D8C: `(n0 + n1 + n2) * 16`) over the models
  and asks `HeapAlloc` for it (0x800238F4); pass 2 runs `ModelLoadParts` then `ModelDataParse` for
  each. Slot count word 0x80064DD0. Returns `hdr + [hdr + 8]` (the end of the block).
- `ModelLoadParts(chunk, dst, vramColumn, mode, withExtra)` 0x80025B4C builds, for every part of
  the three sets, a **16-byte part record** at `dst`: +0 pointer to the primitive list
  (chunk + part table offset), +4 pointer to the part table entry, +8 pointer to the per-part
  16-byte record of the +0x24 list (advanced by 16 per part), +12 pointer into the +0x30 list
  (set 0 only, with its +0x3C / +0x40 pointer fix-ups for block types 1, 6 and 7). Each part's
  primitives go through `ModelPrimsPrepare` with the VRAM column offset. With `withExtra`
  (5th argument; passed 1 by the vehicle loader at 0x8003467C, 0 by the character bank) the extra
  parts of +0x28 follow, with +8 and +12 zero. Returns the end of the written records
  (`HeapAlloc` cursor for the next model, 0x800682A8 for the vehicle).

### Instance descriptor (the 5th parameter block of `ModelInstanceCreate`)

Built on the stack by the callers (`ModelSlotDescBuild` 0x80024140 for circuit objects;
`RacerCreateFromDescriptor` 0x800346C8 for racers):

| Offset | What |
|---|---|
| +0x00 | flags: bit 3 = give each part node its part record, bit 4 = all part nodes share one record (the cursor is not advanced) |
| +0x04 | cursor into the part records (slot +4); advanced inside the create call |
| +0x08 | parent node of the instance root (`[0x80065048]` for objects, 20552 at 0x80024144) |
| +0x0C | loaded-model struct (slot + 8) |
| +0x14 | detail set number (0, 1, 2) |
| +0x1C | 8 bytes copied to the root node +0x60 (bounding sphere, chunk +0x18) |
| +0x24 | u16, low 6 bits copied to the root and part nodes' mesh flags (`NodeDraw` +0x6E, CLUT row) |

### ModelInstanceCreate(desc, mem, nodeFlags, extra) EXE 0x80025DB0

Returns `mem` (an **instance**, size `InstanceSizeGet`) or 0 when the list push fails.

1. Links the instance at the head of the **instance list** 0x80065030 (`[+0]` head, `[+4]` count)
   through `ListPush` 0x8004C258 (0x80025DDC-0x80025DEC); instance +0 = next.
2. Creates the **root node** at `mem + 0x80` with `NodeCreate(desc +8, node, nodeFlags | 8)`
   (light node, 0x80025E48-0x80025E5C), copies the bounding sphere, sets root mesh flags from
   desc +0x24, clears root +0x68 and +0x74.
3. Creates one **part node** of 0x8C bytes per part of the chosen set (count taken from the loaded
   struct, kept in instance flags bits 26-31), flags `nodeFlags | 5`, starting at `mem + 0x10C`
   (0x80025FF4-0x80026008). `NodeCreate` makes each new node the **first child**, so the
   children list is in **reverse creation order**: the first child is the last part. Node `k`
   (counting from the first child) is part `n - 1 - k` (also the joint index, `animation.md`).
4. With desc flag 3: node +0x70 = part record (cursor, advanced 16 per node unless flag 4),
   node +0x68 = record +8, node +0x74 = record +12, node +0x6C byte = -4 (depth bias), +0x6D byte =
   -1, mesh flags = desc +0x24 (0x80026014-0x80026090).
5. Calls `AnimInit` (0x800260AC) and returns the instance.

Instance fields (0x80 bytes before the root node):

| Offset | What |
|---|---|
| +0x00 | next instance in the list |
| +0x04 | root node (`mem + 0x80`) |
| +0x08 | loaded-model struct |
| +0x0C | base of the part records (set 0 start); the set start is added while building (0x80025F90-0x80025FA0) |
| +0x10 / +0x12 / +0x14 | s16 angles (x, y, z) for `RotMatrixYXZ`; in up-vector mode +0x10 is the **heading** (12-bit angle) |
| +0x12 / +0x14 / +0x16 | s16 **up vector** in up-vector mode (`InstanceSetUpVector`) |
| +0x18 / +0x1A / +0x1C | s16 position (root node translation +0x24 / +0x28 / +0x2C) |
| +0x20 / +0x22 / +0x24 | s16 spin angles; +0x26 / +0x28 / +0x2A their rates |
| +0x2C / +0x30 / +0x34 | s32 scale, 4096 = 1.0 (set to 4096 at creation, 0x80025ED4-0x80025EE0) |
| +0x38 | flags, below |
| +0x3C..+0x58 | animator (`animation.md`) |
| +0x5C..+0x7B | 32-byte copy of the instance matrix (3 x 3 s16 + translation), see below |
| +0x7C | parent instance to attach to (0 = none) |

Flags (+0x38): bit 0 up-vector mode, **bit 1 the model has animations** (set by `AnimInit` from
loaded struct +0x20C), **bit 4 visible / updated** (`InstanceShow` 0x800269B0 sets it,
`InstanceHide` 0x8002698C clears it and sets node flag 0x02; `ModelInstanceUpdate` skips hidden
instances **and freezes their animation**), bit 5 animator started (`AnimPlay`), bit 8 spin,
bits 16-17 detail set, 18-24 frames per second, 25 go on past a held track, 26-31 part count.
Creation writes the low halfword 0x0010 (visible), 0x80025F20.

### ModelInstanceUpdate() EXE 0x8002661C, per frame

For each instance of the list 0x80065030 that has flag bit 4:

1. **Level of detail** (root flag 0x08): `d = CameraDistance(root world translation +0x44)`
   (`E_800233CC` 0x800233CC = `VecLength(point - camera position at 0x800702D4)`); thresholds
   **3687** and **5735** (0x8002669C, 0x800266A4): `d < 3687` set 0; `3687 <= d < 5735` set 1
   when the low set (+0x216) is not empty, else 0; `d >= 5735` set 2 when the low set is not
   empty, else 0 (0x80026698-0x800266F0). On a change it writes bits 16-17 and **re-points
   every part node's mesh pointer (+0x70)** (0x80026704-0x800267DC): set 0 = high-detail record;
   set 1 = low-detail record **except the part whose id is 1** (the head, `power-ups.md` "Part
   ids"), which keeps the high-detail one (part id read at 0x800267A0-0x800267AC); set 2 = the
   low-detail record for every part. High and low records match by index (both pointers step
   back 16 per node). The part count and the node tree do not change.
2. `InstanceMatrixBuild` (0x80026340, below).
3. If `ClockIsRunning(1)` (0x800267E8) and flag bit 5: `AnimUpdate` (0x80026810). A paused game
   therefore freezes every animation.

### InstanceMatrixBuild(inst) EXE 0x80026340

Writes the **root node local matrix** (node +0x10) and position, then clears root +0x52 bit 0
(matrix changed):

- flag bit 0 clear: `RotMatrixYXZ(root + 0x10, +0x10, +0x12, +0x14)` (0x80026380-0x8002638C).
- flag bit 0 set (**up-vector mode**, `E_800268F0`): with `h` = +0x10 (12-bit angle, sine table at
  0x80017CC0 as `lui 0x8001, +31936`), `A` = (+0x12, +0x14, +0x16), `B = (sin h, sin(h + 1024),
  0)`: right = normalise(A x B), forward = right x A... the matrix columns are **{right, A, B'}**
  with `B' = right x A` (stores at 0x800264E4-0x80026548; `VecCross` 0x8001A520, `VecLength`
  0x8001A78C, `VecDiv` 0x8001A684). So A is the model's own up axis and h only turns it about
  that axis (the rider's floor-aligned tilt; `RacerModelTilt` writes A, `locomotion.md`).
  With flag bit 8 (**spin**) `B` is first rotated by a matrix built from +0x20..+0x24 and the
  angles then grow by +0x26..+0x2A every update (0x80026438-0x800264A0): a tumble of the heading
  reference (?).
- both: the matrix is scaled by +0x2C..+0x34 (`E_8001A9A0` 0x80026550), the translation is
  +0x18..+0x1C (s16, 0x80026558-0x80026578).
- if +0x7C is 0 the root matrix (32 bytes of node +0x10..+0x2F) is copied to instance +0x5C;
  otherwise `E_800240A0` 0x800240A0 rebuilds the local matrix from the three angles and
  position and stores `parent root matrix x local` at +0x5C (`MatrixMul` 0x8001AA6C, a2 x a1);
  the node tree itself is not re-parented (?). No caller of +0x7C = non-zero was found in the
  EXE (open).

### Other instance and node functions

| Function | What |
|---|---|
| `ModelInstanceCopy(dst, src)` 0x800260E8 | copies the instance fields +0x08..+0x37 (the animator is not copied), the detail set and part count, then walks both trees in parallel (first child, next sibling +0x0C) copying per node: flags +0x50, sprite parameters +0x54..+0x5F, bounding sphere +0x60, +0x68, depth bias / shade bytes, mesh flags, +0x6F, **mesh pointers +0x70 / +0x74**, light matrix +0x78..+0x88. Local and world matrices are not copied. Only caller `GhostLapDone` 0x800B7E48: the time-trial ghost takes the **player's character look**, then `ModelSetMeshFlags` fixes the root (0x800B7E5C) |
| `InstanceSetUpVector(inst, x, y, z)` 0x800268F0 | writes +0x12 / +0x14 / +0x16 and sets flag bit 0. Callers: `RacerModelTilt` 0x800357B8, `RacerModelOrient` 0x80037D58, `RacerCreateFromDescriptor`, `GhostStep` 0x800B7A08, `ObjKind42Tick` |
| `InstanceSetSpin(inst, rx, ry, rz)` 0x80026938 | angles +0x20..+0x24 = 0, rates +0x26..+0x2A = args, flag bit 8. Only through `E_80039138` 0x80039138 (racer wrapper; callers `State28Enter`, `State50Enter`, `State51Enter`, `State52Enter`, `FallEffect9Start`) |
| `InstanceClearSpin(inst)` 0x80026964 | zeroes the three angles, clears flag bit 8; wrapper `E_80039108` |
| `InstanceRemove(inst)` 0x800269CC | `ListRemove(0x80065030, inst)` (0x8004C324). Callers: `E_80038968` (racers destroy: instances +0x2E4 and +0x2E8, then `NodeUnlink` on +0x30C, then the racer block), `ObjKind8Destroy` |
| `InstanceSizeGet(desc)` 0x800269F4 | `0x80 + 0x8C * (partCount[desc +0x14] + 1)` bytes |
| `ModelSlotDescBuild(desc, slot)` 0x80024140 | fills a descriptor for a bank slot (flags 8, parent `[0x80065048]`, cursor slot +4, struct slot +8, sphere from chunk +0x18) and returns the instance size |
| `ModelSlotInstanceCreate(out, pos, ang, scale, slot, mem)` 0x80023C1C | builds that descriptor on the stack, scales the sphere radius by the scale, calls `ModelInstanceCreate(desc, mem, 0x20, -1)`, stores the instance at `*out`, clears the root mesh flags, registers it in a **32-entry table at 0x80064DD8** (count word, 12 bytes per entry `{instance, 32767, 32767, 32767}`; the use of the table is not read), then `InstanceSetPosition` / `SetRotation` / `SetScale` from three s16 vectors. Returns the size. Callers: `ObjCreateKind7`, `ObjCreateKind8`, `ObjCreateKind42`, `ObjCreateKind54` |
| `FrameModelsUpdate(flag)` 0x800271F0 | `CameraPresetUpdate(1)`; with `flag`, projects every racer on screen (`E_80038C64` 0x80038C64: RTPS of the racer position into racer +0x328, flag +0x31C bit 2) and runs `ModelInstanceUpdate`. Callers: `G_80099930`, PRERACE scenes |

### Nodes: constructor, pool, helpers

- `NodeCreate(parent, node, flags)` 0x80026DF8 (a thin wrapper over `E_8004C1B0`): pushes the node on
  the global node list 0x80069594, links it as the **first child** of `parent` (parent +8, old
  first child to node +0x0C, node +4 = parent), flags (+0x50) = `flags`, +0x52 = 1, both matrices
  identity, then sets +0x6C byte = -4 (depth bias), +0x6D byte = -1 (shade, no semi-transparency),
  mesh flags 0, +0x6F = 0, mesh pointer +0x70 = 0, **light group (+0x6C bits 22-23) = 1**
  (0x80026E30-0x80026E7C). Returns the node, or 0 for a null parent or node.
- `NodeUnlink(node)` 0x80026E98 -> `0x8004A914`: removes the node from the list 0x80069594 and from
  its parent's child chain.
- **Node pool** at word 0x80065040: `NodePoolCreate` 0x80026EF8 (`0x8004C3F8(count, 144)`, one pool),
  `NodePoolAlloc(parent, flags)` 0x80026F40 (a free block, `NodeCreate`-like set-up on block + 4,
  returns the **block**, node = block + 4; break on a null parent), `NodePoolRelease(block)`
  0x80027034 (`NodeUnlink`, then give the block back), `NodePoolFree` 0x80027094 (destroy the pool;
  `RaceDraw` 0x800A4458), `NodePoolFreeCount` 0x800270E0 (`32 - used`, -1 without a pool; no
  caller found; the 32 is the constant at 0x80027100, the real capacity comes from the creator's
  count argument, which was not traced). Only user found: `FallEffect13Start` 0x800A8548 (parent
  `[0x80065044]`, flags 0x21) with `NodeSetRotation` / `NodeSetScale` in `FallEffect13Update`.
- `NodeSetRotation(node, x, y, z)` 0x80026BFC: `RotMatrixYXZ` into node +0x10, remembers the angles at
  +0x54 / +0x56 / +0x58, clears +0x52 bit 0, returns the node. `NodeSetScale(node, x, y, z)`
  0x80026C7C: remembers (x, y, z) at +0x5A / +0x5C / +0x5E and scales the **existing** local matrix
  (`E_8001A9A0`), clears +0x52 bit 0. The +0x54..+0x5E words are therefore the node's last
  rotation / scale, and not only sprite parameters.

### What a modern renderer needs

- Per racer / object: the instance (`racer + 0x2E4` is a racer's, `*out` of
  `ModelSlotInstanceCreate` an object's): its **root world matrix** (node +0x30 after
  `NodeTransformUpdate`), the instance scale +0x2C, its **detail set** (flags bits 16-17: pick
  the high or low mesh yourself and ignore the PSX distances 3687 / 5735, which are in world
  units of the 12-bit PSX space), its visibility (bit 4).
- Per part: node `k` = part `n - 1 - k`, mesh from node +0x70 -> record +0, world matrix at node
  +0x30; hide with flag 0x02. Animation drives only the local matrices (`animation.md`).
- A new character: add a part table entry and a record (chunk is relocatable; every offset is
  chunk-relative), keep n0 = n1 or accept that the LOD pairing is by index.
- A mod that swaps the mesh of a part can patch node +0x70 after `ModelInstanceUpdate` (the
  LOD switch rewrites it only when the set changes).

### Open

- The meaning of chunk header +0x12 and +0x20, of the +0x24 and +0x30 lists (empty in character
  files; probably circuit-object models), of the 32-entry table at 0x80064DD8, of node flags 0x04
  and 0x20 (set on every part and root node by the create calls), and of the instance +0x7C attach.
- `ModelPrimsPrepare` kinds other than the 44- and 52-byte cases.
- Whether set 2 (the +0x10 count, 0 in all shipped models) is ever non-empty: the update code
  uses the low set (+0x216) for both levels 1 and 2, and a non-empty extra set would never be
  selected by `ModelInstanceUpdate` (but would still be sized and loaded).
