# Plan: replacing models with detailed ones (engine side)

Status: researched, not started. Goal: draw a high-detail model (any polygon count, large
textures) instead of a game model, without the PS1's 2 MB RAM / 1 MB VRAM limits.

## What the engine offers (psxrecomp)

- `docs/HOST_GPU_DRAW.md`: a trusted plugin can build complete GPU draw packets (GP0
  polygons 0x20-0x3F, environment commands E1-E6) in allocated memory
  (`psx_mod_alloc_gpu_dma_memory`, `psx_mod_write_gpu_draw_memory`) and register them as
  host work (`psx_mod_set_host_gpu_draw_range`, 2 slots).
- `docs/RETAINED-TERRAIN-EXPERIMENT.md` (experimental): texture banks outside VRAM (16-bit
  ids, up to 1024x512 words each, 256 MiB total), a GT3 packet extension carrying the bank
  id and fractional XY / reciprocal depth, a GPU-DMA aperture at physical 0x00800000-
  0x00FFFFFF, `psx_mod_read_disc_file`. First used for a Crash Bandicoot level (slower
  than stock: not production-ready).
- Function entry hooks / replacements (decompilation.md) to run C where the game draws.
- The renderer is OpenGL at high internal resolution (`internal-resolution` package),
  with PGXP (sub-pixel precision) and widescreen already working for this game.

## Steps

1. Find the function that draws one character part: it walks chunk 2 part lists
   (formats/characters.md), loads the part's joint matrix into the GTE and writes
   GT3/GT4 packets into the ordering table. Start from the model loader 0x80025B80 and the
   racer struct (racer pointers come from the race code in GAME.BIN); confirm with a RAM
   read of the racer's model pointer.
2. Hook it with a function-entry callback: read the GTE rotation/translation the game set
   (or recompute them from the racer and joint data), skip the stock part, and emit our own
   triangles for that part, projected the same way, with a texture bank.
3. Start with one static part (the head of one character), then a whole character, then
   animations (joint i drives part i: reuse the game's joint matrices).
4. Assets: an OBJ/glTF per part, converted by a tool next to `tools/mm_model.py export`
   (which already writes the stock parts as OBJ with their textures).

## Risks

- Projection must match the game's (screen offset, PGXP, widescreen) or parts float.
- Ordering-table depth (OT) placement for correct sorting.
- Performance of many host polygons (the Crash experiment was slower).
- Netplay/rollback: host-only drawing must not change guest state.

Hook points (decompilation batches 7 and 11): `ModelListDraw` 0x80026CD8,
`NodeTransformUpdate` 0x8001FFD8 (world matrices), `NodeDraw` 0x80026A2C and `MeshDraw`
0x8001EBC4 (polygons); node layout and polygon kinds in `decomp/models.md`.
