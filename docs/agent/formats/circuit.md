# Circuit geometry (chunk 0 of a .GT data block)

Code: `mm_model.track_blocks`, `grid_lists`, `track_records`, `track_problems`.
Source: loader 0x8002740C, lookups 0x800276AC / 0x800278AC. Checked on all 41 circuits.

## Block chain

Chunk 0 count = number of blocks; each block = one object with its own frame (block 0 = the
whole ground, others = planks, tables, toys...). Next block = start + length. Offsets below
are from the block start.

| Offset | Field |
|---|---|
| 0x00 | u32 length |
| 0x04 | u32 0 |
| 0x08 | u32 gx, gy, gz: coarse grid size; 0x14 u32 gx*gy |
| 0x18 | u32 offset of the coarse grid table (0xCC in every block) |
| 0x1C | MATRIX local->world (9 s16 + s16 pad, 151 seen) + 0x30 3 x s32 position (the block origin = its top) |
| 0x3C | MATRIX world->local (pad 4128 seen) + 0x50 3 x s32 |
| 0x5C | 8 corners {s16 x, y, z, pad}: world box |
| 0x9C | u16 coarse cell size (2048); 0x9E u16 collision volume count |
| 0xA0 | 6 x s16, seen (0, 0, -4, 32767 or other, 4096, 0): meaning open |
| 0xAC | u32 offset of the collision volume table (collision.md) |
| 0xB0 | u16 floor cell size x, y; 0xB4 u16 floor grid nx, ny; 0xB8 u32 floor grid offset |
| 0xBC | 3 x s16 floor origin offset (local); 0xC2 s16 1 = the block is a floor |

## Coordinates

World coordinates, **z up is negative** (lawn at about 0, objects above it < 0).
local = inverse * world + inverse_position.

## Coarse grid

At 0x18: gx*gy*gz u32, cell = x + y*gx + z*gx*gy over the local box from the origin, cell
size 2048. Value = offset (from the table) of that cell's polygon lists, 0 = empty (the
loader turns empty cells into skip counts at run time). Every polygon is in exactly one
cell: the one holding its centre. Lists follow the table, in cell order.

## Polygon lists

{u16 kind, u16 count, records...} repeated, ended by FFFF FFFF. Coordinates are absolute.

| Kind | Bytes | Vertices | Content |
|---|---|---|---|
| 8 | 44 | 3 | textured, flat colour |
| 24 | 52 | 3 | textured, colour per vertex |
| 12 | 52 | 4 | textured quad |
| 28 | 64 | 4 | textured quad, colour per vertex |
| 16 | 40 | 3 | untextured, colour per vertex |
| 20 | 52 | 4 | untextured quad, colour per vertex (GPU code 0x38) |
| 0 | 32 | 3 | flat triangle, drawn as F3 (GPU code 0x20/0x22 in the v1 pad; colour r = v0 pad low byte, g = v0 pad high byte, b = v1 pad low byte). Scenery, verified on renders (see below) |
| 4 | 40 | 4 | flat quad, drawn as F4 (GPU code 0x28/0x2A, same colour layout) |

Record: vertices {s16 x, y, z, u16 pad}, normal {s16 x, y, z, u16}, colours
{r, g, b, code} (the last colour or the uv of vertex 2/3 live in the vertex pads), then for
textured kinds {u8 u0, v0, u16 clut} {u8 u1, v1, u16 tpage}. Quad order 0 1 2 3 = two
triangles (0,1,2) and (1,3,2); its perimeter is 0-1-3-2.
Kind 20 pads: v0 pad = (r, g) and v1 pad = (b, 0) of colour 4; v2/v3 pads copied from the
game's quads (146, 1), (192, 192).

Kinds 0 and 4 have no colour/uv tail: the 32/40 bytes are exactly vertices (8 each) plus the
normal record, so the colour sits in the pads (kind 20 does the same for its fourth colour).
Verdict (batch 52, `mm_model.track_polygons` now exports them as flat colour): they are
visible scenery, not collision skins or shadows. BATH.GT: 1112 triangles and 670 quads; 540 of
the quads are one olive (56,64,40) tiled grid of 1155-unit cells at z=7578 spanning x/y
-3351..24355, a ground plane far larger than the tub, with material 0; the rest are
colourful (173 distinct colours) outlines and props around the course. GREENHOU.GT: 869
triangles, 72 quads, 270 distinct colours, in orange/brown outlines (pot rims, a frame, a
bar-shaped object) lying on the floor of the circuit. Top-down renders with and without
them (flat grey for everything else) differ exactly by those objects and the ground. Not
checked in game; collision flags are unaffected (`track_collision` still reports them as
"hidden" in the collision OBJ, which is now only a label).

Surface word: u16 at +0x1E of **every** kind (after a triangle's normal, in the pad of a quad's
vertex 3), 0xC000 | material << 6 | trigger. Bits 0-5 = trigger code (jump table 0x80085268,
`RacerTriggerUpdate`), bits 6-11 = material index (chunk 14). Readers: `PolyTrigger` 0x80093DD0,
`PolyMaterial` 0x80093DDC. Corrected 2026-12-23 after Taktloss's track editor notes: quads were
read at +0x26, which is always 0. On the 41 circuits 13577 of 30430 quads have a material
above 0 and 571 have a trigger code.

Editing circuits in Blender: `docs/strecken-editor.md` (German) and `tools/mmtrack`.

## Building a block

`make_mod.make_block` writes a valid block from scratch (one grid cell, one-cell floor, an
optional collision volume). See modding.md for the size limit.
