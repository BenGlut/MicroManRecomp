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
| 0 | 32 | 3 | flat triangle, drawn (batch 51: GPU codes 0x20/0x22 and real colours; first read as collision only; `mm_model.track_polygons` still skips kinds 0 and 4, check with a screenshot) |
| 4 | 40 | 4 | flat quad, drawn (batch 51, GPU codes 0x28/0x2A; see kind 0) |

Record: vertices {s16 x, y, z, u16 pad}, normal {s16 x, y, z, u16 surface flags}, colours
{r, g, b, code} (the last colour or the uv of vertex 2/3 live in the vertex pads), then for
textured kinds {u8 u0, v0, u16 clut} {u8 u1, v1, u16 tpage}. Quad order 0 1 2 3 = two
triangles (0,1,2) and (1,3,2); its perimeter is 0-1-3-2.
Kind 20 pads: v0 pad = (r, g) and v1 pad = (b, 0) of colour 4; v2/v3 pads copied from the
game's quads (146, 1), (192, 192).

Surface flags: bits 6-11 = material index (chunk 14), bits 14-15 = 3 when set.

## Building a block

`make_mod.make_block` writes a valid block from scratch (one grid cell, one-cell floor, an
optional collision volume). See modding.md for the size limit.
