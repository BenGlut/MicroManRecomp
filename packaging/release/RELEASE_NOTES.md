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

TO CHECK
