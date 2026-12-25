# MUNG containers (.MNG .GC .GT .TT)

Code: `tools/mung.py` (`parse`, `build`, `data_chunks`). Tests: every MUNG file on the disc
rebuilds byte-identical.

## Layout (little-endian, blocks padded to 2048-byte sectors)

```
0x000 "MUNG", u8 0, u8 4, u16 N entries
0x008 N x {u32 vram, u32 sound, u32 data}   block sizes
....  u16 tile[sum(vram)/2048]              VRAM placement of each 2048-byte VRAM sector
0x800 per entry: vram block, sound block, data block (each padded to a sector)
```

- VRAM tile t = 32x32 halfwords at x = (t & 0xFF) * 32, y = (t >> 8) * 32.
  A CLUT id c sits at x = (c & 0x3F) * 16, y = c >> 6.
- Sound: raw SPU-ADPCM; offsets and rates in data chunk -3.
- Data: chain of chunks {i32 type, u32 count, u32 length incl. 12-byte header}, ended by
  type -1. Chunk payload = chunk start + 12.
- Chunk -2 = 2-D sprites, `count` records of 28 bytes: u32 0, s16 x, y (halfword and row of the picture in VRAM),
  s16 w, h (texels), s16 palette x, y, s16 palette colours, 512, u16 clut, u16 tpage, u8 u0, v0, u1, v1 (u1, v1 included).
- Chunk 10 (.GT) = ground sheets: u32 length first; cells across at +104, down at +120; then from +128 one record of
  12 bytes for each cell: {u8 r, g, b, GPU code}, {u8 u, v, u16 clut}, {u8 width - 1, height - 1, u16 tpage in bits 0-8
  (the high bits turn or mirror the cell)}. Length = 128 + 12 x cells on every circuit.
- Chunk 12 (.GT) = `count` object models: {u32 size, then `size` bytes in the layout of characters.md} (`ModelBankLoad` 0x80023870).
- Read together with the circuit polygons, these explain nearly every texture tile of the 41 circuits (menus and
  vehicles the same way; `VEHICLES.MNG` chunk 0 is a model). Open: 222 polygons of FLYONBEE use page (512, 0), which its file does not fill.
- Non-zero padding ("slack") exists in some files; `build` keeps it to stay identical.

## Files

| File | Content |
|---|---|
| `DATA/FE.MNG` etc. | menus (textures, sounds, data) |
| `DATA/*.GC` | characters: chunk 2 = model (see characters.md) |
| `TRACK/*.GT` (41) | circuits, 2 entries (two data copies, both must be edited) |
| `TRACK/*.TT` (37) | time-trial ghosts (corrected: decoded fully in `ghost.md`, batch 44): two entries per file, one chunk 0 {u16 index, u16 sample count, u32 flags} + up to 2400 samples of 80 bits |
| `BIN/*.MNG` | code modules: one data chunk (type 0) per entry = `{u32 id, u32 0}` + MIPS code; SA_BIN = 12 special attacks (one per character, ids 23-34), DOB_BIN = 32 modules (ids 35-66); linked at 0x800C9878, copied to the heap with internal j / jal moved (`tools/re/mngcode.py`, `decomp/items-triggers.md`) |
| `BIN/*.BIN` | code overlays (not MUNG): {u32 id, u32 0} + code, loaded whole at 0x80084B40 (GAME.BIN and others) or 0x800C1B60 (PRERACE, RESULTS) |

## Size limit and growth

Files sit back to back on the disc (circuits LBA 190167-216854, then the 37 .TT files,
then 150 free sectors up to the end of the data track at 217929). The game finds files
through the ISO directory (CdSearchFile, names like `\MANIACS\TRACK\GREENHOU.GT;1`), so a
file can move: overlay its bytes elsewhere and patch its directory record (bytes 2-17:
LBA and size, little then big endian). `make_mod --grow` does this (modding.md).
Free room without moving = sector padding at the end of each block (`mung.pad(n) - n`).
