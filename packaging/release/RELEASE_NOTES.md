Self-compile kits for **Linux x64**, **Windows x64** and **macOS (Apple Silicon)**.

The kits contain no game code and no disc data. Choose your own Micro Maniacs PAL disc (SLES-01921, CUE/BIN with 2 tracks):
the game is built from it on your computer. See the [README](https://github.com/BenGlut/MicroManRecomp#play-in-four-steps).

### Micro Maniacs Recompiled 0.8.0: the first screen in HD

- **The first screen is in HD** with *DualPass HD textures* on: the logo screen at the start, which the game sends straight to the screen.
- Newer engine, shared with our other games: PAL interlaced video fields have their exact length, less work for HD textures, and changing
  the CMake generator no longer deletes saves.

See the [changelog](https://github.com/BenGlut/MicroManRecomp/blob/official-psxrecomp/CHANGELOG.md).

Still in the original form with HD on: the race behind the results and the pause menu (a copy of the screen) and the memory card icon,
which only the memory card manager shows.

### Updating

- Over an older folder: unzip, open the game, click **Generate & rebuild**. The whole game is compiled again, which takes some minutes. Memory
  cards, settings and mods stay. An HD pack made before is completed: only the new picture is made.

### What was tested

On an Apple Silicon Mac, with the macOS kit: the update of an installed 0.7.0 (same program as a new setup; saves, settings and HD
textures unchanged; a 0.7.0 save state loads), the HD pack completed at Play and the first screen shown from it, and 5 minutes of races
with the C, HD and 16:9 on (49.7 to 49.8 pictures a second, no sound gap).

A 30-minute run by script on a Mac mini (M6) ended without a crash but had 4 short gaps in the sound, and one race fell to 48.1 steps a
second, while the machine was also doing other work. Two circuits, that one included, were then raced again on the same Mac with nothing
else running: 7 minutes, 49.7 to 49.8 steps a second, no gap. The cause of the 4 gaps is not proven.

Not tested: the game itself on Windows and Linux (only setup or build), a race with 6 to 8 players, online play.
