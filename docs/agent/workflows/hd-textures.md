# HD textures from the player's disc (DualPass HD)

The switch is the package `mmr.hd-textures`. The player's computer makes the pack from the player's disc. No picture
is ever committed, put in a kit or posted.

| Part | File |
|---|---|
| Reads the disc, finds every texture area | `tools/assets/mmr_textures.py` |
| Makes the pictures and `areas.txt` | `tools/assets/mmr_hdpack.py` |
| Test on made-up files, as the command line and as the launcher | `tools/assets/selftest_hdpack.py` |
| Runs the tool before the game starts, loads the pack | `mods/plugins/mmr_hd_textures.cpp` |
| Sends each texture area as one upload | `mods/plugins/mmr_hd_areas.c` |

## Why `areas.txt`
The game sends its textures as tiles of 32 x 32 halfwords (`VramTileUpload` 0x8003C794). The framework finds a picture by the
CRC-32 of one upload, and 45 % of the polygons use a texture that lies across several tiles. So the plugin sends every known area
again as one rectangle, with the words that are already in video memory. The CRC-32 of each area is checked first.

## Rules
- Change what the pictures look like: raise `VERSION` in the tool **and** `kToolVersion` in the plugin. The launcher then makes the pack again.
- The pack has its own folder, `mods/texture-packs/SLES-01921-dualpass`. A pack of the player in `SLES-01921` comes first.
- Test the tool as the launcher starts it, with stdin held open. Run `python3 tools/assets/selftest_hdpack.py`.
- Compare original and HD from the same saved state: two runs of a race drift apart.

## Known limits
- OpenGL only.
- Very faint patterns, such as the stitches of the barbecue tablecloth, are partly lost in pass 2.
- An area drawn with two palettes gets one picture for each; each is made for the whole area.
- 222 polygons of FLYONBEE and the picture CODIES.TIM keep their original texture.
