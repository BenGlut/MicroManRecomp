Self-compile kits for **Linux x64**, **Windows x64** and **macOS (Apple Silicon)**.

The kits contain no game code and no disc data. Choose your own Micro Maniacs PAL disc (SLES-01921, CUE/BIN with 2 tracks):
the game is built from it on your computer. See the [README](https://github.com/BenGlut/MicroManRecomp#play-in-four-steps).

### Micro Maniacs Recompiled 0.10.0: sharp trails behind the results

- The blur behind the race results is now as sharp as the race: the game draws the last picture back over the new one, and this copy
  is made at the internal resolution. Before, the trails were in the console's own pixels. The *MOTION BLUR* cheat uses the same copy.
- Correction: the pause menu shows the race in HD. The 0.9.0 notes said it was an original copy of the screen.
- Small print is cleaner with *DualPass HD textures* on: *st*, *nd*, *BEST*, *WINS* and the other small grey letters and figures no
  longer go through the AI pass, which bent their strokes (36 pictures). The launcher updates your pack at the first start.
- The picture is cleaner: the console's dithering is now off by default. Enlarged, it covered everything with a checker pattern that
  hid the grain of the HD textures. To get the console's look back, turn *Dithering* on in the settings.
- Nothing else changes: same game code, same menus.

See the [changelog](https://github.com/BenGlut/MicroManRecomp/blob/official-psxrecomp/CHANGELOG.md).

Still in the original form with *DualPass HD textures* on: the memory card icon, which only the memory card manager shows.

### Updating

- Over an older folder: unzip, open the game, click **Generate & rebuild**. The game is compiled again, which takes some minutes. Memory
  cards, settings, mods and the HD pack stay.

### What was tested

Not yet: the results of the tests on the final kits are added here before the release.
