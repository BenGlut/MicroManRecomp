# HD textures from the player's disc (DualPass HD)

The switch is the package `mmr.hd-textures`. The player's computer makes the pack from the player's disc. No picture
is ever committed, put in a kit or posted.

| Part | File |
|---|---|
| Reads the disc, finds every texture area | `tools/assets/mmr_textures.py` |
| Decodes the 41 circuit pictures of the track screen | `tools/assets/mmr_stills.py` |
| Makes the pictures and `areas.txt` | `tools/assets/mmr_hdpack.py` |
| Test on made-up files, as the command line and as the launcher | `tools/assets/selftest_hdpack.py` |
| Runs the tool before the game starts, loads the pack | `mods/plugins/mmr_hd_textures.cpp` |
| Sends each texture area as one upload | `mods/plugins/mmr_hd_areas.c` |

## Why `areas.txt`
The game sends its textures as tiles of 32 x 32 halfwords (`VramTileUpload` 0x8003C794). The framework finds a picture by the
CRC-32 of one upload, and 45 % of the polygons use a texture that lies across several tiles. So the plugin sends every known area
again as one rectangle, with the words that are already in video memory. The CRC-32 of each area is checked first.

Two kinds of area do not belong to a scene and stand on `picture` lines:
- **The circuit pictures** (128 x 64, 16 bits, at (512,0)). `TRACKSEL.MNG` and `TOURNSEL.MNG` hold them compressed; the game decodes one
  when the player moves to a circuit and sends it in strips of 16 pixels. The plugin watches the counter of the picture decoder and
  sends the whole picture three frames after the last strip. `mmr_stills.py` decodes them bit for bit as the console does: the CRC must match.
- **The round shadow** of the menu files at (960,336). Its sprite record says 32 x 21 texels, but the game draws 21 x 32, over the
  edge of the sprites below. It stays in video memory for the races.

## Pictures that no polygon or sprite record of a file names
Both were found by counting in the game, then searching the words of each texture drawn without HD in all files of the disc.
- **The objects of a circuit** (chunk 1 of a `.GT` file). 15 of the object types carry records {u16 page, u16 palette, u8 u, v, width,
  height} at fixed places: `OBJECT_PICTURES` in `mmr_textures.py`. Examples: the dandelion seeds of FLYONBEE (type 56), the stars of FROZENPO (53).
- **The vehicles** reach over the edge of their own two tiles into those of `WORLD.MNG`, which is always loaded with them, so the tool lays
  `VEHICLES.MNG` over it. An effect of the second vehicle has a 16 x 16 sprite, but the game draws 64 x 32 texels from the same corner.
  This was nearly all that JET SET GO! missed before: 131,693 of 132,507 draws.
- **Two areas that overlap cannot both stay.** An upload drops every older one that it touches (`hashed_texture_pack_invalidate`), and the
  plugin sends `WORLD.MNG` and `VEHICLES.MNG` one after the other. Three places overlap: the effect above, and the figures of block 0 with one
  row of `WORLD.MNG` (APIARY JAPERY). `join` makes each group one area, and the list names it as a `picture`, which is sent last. Before that
  the effect was in the pack and still missing in the game, so prove a repair by a count in the running game, never by the pack alone.

## Parts of the files that the tool does not read
The tool prints them by type. Until 0.5.1 this list also named chunk 1 of the `.GT` files as "no picture". That was wrong: only samples
had been looked at. So on 2026-12-26 every part below was searched whole for a palette of the file next to a page of the file, also for
palettes that no known picture uses. With the table of the object records taken out, the same search finds all 15 types again. In the
parts below it found only chance hits, in packed pixels, dates and coordinates. The count in the running game has the last word.

| File | Chunk types | What they are |
|---|---|---|
| all | -3 | sounds |
| `.GT` | 4, 5, 6, 9, 11, 14, 18 to 21 | floor, cameras, racing line, materials, pickups, settings (`formats/tables.md`) |
| `.GT` | 2, 13, 15, 22 | records of 84 bytes with lights and colours (2), the file's name and date (13), small number records (15, 22; meaning open) |
| `.MNG` | 0, 1 | fonts (the table of glyphs, the pixels are sprites) and texts, outlines of the circuits |

## Small print keeps pass 1
Real-ESRGAN bends the strokes of letters that are a few texels high: *nd* and *st* of the results lost their shape. `small_print` in the
tool names these areas (paletted, cut out, every colour grey, at most 10 x 32 texels): 35 areas, 36 palette pictures. They get no
`T-PPPPPPPP.png`, so the game shows the `T-index.png` of pass 1. Coloured digits (the white and blue ones of the race) came out well
and keep pass 2.

## Rules
- Add pictures: raise `VERSION` in the tool **and** `kToolVersion` in the plugin. The launcher then runs the tool once more, which keeps
  the pictures of the pack and makes the missing ones. Change how the pictures look: raise `PICTURES` too, and all are made again.
- After a change, count the draws with HD in the running game, scene by scene: `docs/hd-coverage.json`.
- The pack has its own folder, `mods/texture-packs/SLES-01921-dualpass`. A pack of the player in `SLES-01921` comes first.
- Test the tool as the launcher starts it, with stdin held open. Run `python3 tools/assets/selftest_hdpack.py`.
- Compare original and HD from the same saved state: two runs of a race drift apart.

## Known limits
- OpenGL only.
- Very faint patterns, such as the stitches of the barbecue tablecloth, are partly lost in pass 2.
- An area drawn with two palettes gets one picture for each; each is made for the whole area.
- 222 polygons of FLYONBEE keep their original texture.
- Not textures: the first screen `CODIES.TIM` (the game copies it to the display, nothing draws it; the pack holds a picture of it that the
  engine shows in its place since 0.8.0) and the memory card icon in the program at 0x80015BFC (only the console's own card menu shows it).
- The blur behind the results is not in the pack: each picture, the game draws the last one back over the new one (a grid of 15-bit
  sprites, `MotionBlurDraw` 0x80099614). `[video] screen_reads_hires` in `game.toml` makes the engine copy it at the internal resolution.
  The draw counter shows these sprites as draws without HD (8 for each picture).
