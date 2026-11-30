# Floor grid (per block, header 0xB0-0xC2)

Code: `mm_model.floor_grid`, `floor_to_world`; `make_mod.floor_below` (the game's lookup).
Source: 0x800276AC, 0x800278AC, decoders 0x80029258-0x800296DC, racer update 0x80094010.

## Lookup (what the game does every frame)

1. For every block with +0xC2 set: local = inverse * p + inverse_position + floor offset
   (+0xBC). Keep blocks where 0 <= x < nx*sx, 0 <= y < ny*sy and local z <= 0 (the point
   is above the block's top), take the one with the largest local z (the nearest floor).
2. Cell = (y // sy) * nx + x // sx, 8 bytes at +0xB8. Sub-cell = ((y mod sy) * 8 // sy) * 8
   + (x mod sx) * 8 // sx (an 8x8 subdivision of the cell).
3. Stored on the racer: block +0x1F0, cell +0x2E0, sub-cell +0x36A.

## Cell bytes

| Byte | Meaning | Table |
|---|---|---|
| 0 | flags: bits 0-1 race-progress state (0x800296DC: bit 0 -> 2, bit 1 -> 1); bits 2-4 rotation 0-7 of the direction pattern; bit 5 = landing here means falling off (racer reset; set on the lawn under raised track) | |
| 1 | direction: 0-15 fixed (angle = 2048 - 256 d, 4096 per turn); 16+n = pattern n of chunk 4, one direction per sub-cell, remapped by rotation via the 8x16 table at 0x800652B8 | chunk 4 |
| 2 | nearest racing-line node (race position); 255 = none | chunk 9 |
| 3 | trigger pattern: one code 0-63 per sub-cell -> racer +0x374, 64-way switch in the racer update (0 = nothing) | chunk 20 |
| 4 | camera zone | chunk 5 (tables.md) |
| 5 | copied to the racer +0x382 in some states; meaning open | |
| 6 | copied to the racer's model +0x6F, 0-7 or 255; meaning open (lighting?) | |
| 7 | material pattern: one material index per sub-cell -> racer +0x375 -> chunk 14 | chunk 21 |

Patterns (chunks 4, 20, 21) are 64 bytes = one byte per sub-cell, row by row.

## Checks

- Every byte stays below its table's count on all 41 circuits (`track_problems`).
- Under 1179 of 1210 racing-line nodes a floor is found; for 90% the cell's byte 2 is that
  node (+-2). TRAIN1 is raced on a moving train (chunk 12) and has no fixed floor there.

## Preview

`mm_model.py track` writes `<name>_floor.json` and `<name>_floor.png` (cells coloured by
race position, fall-off cells dark red).
