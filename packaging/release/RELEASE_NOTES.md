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

On one Mac (Apple Silicon), with the final macOS kit:

- A public 0.9.0 with its HD pack, updated by unzipping 0.10.0 over it and clicking **Generate & rebuild**: built again in 78 s.
  Memory cards, settings, mods and the HD pack: 16980 files, the same before and after the update.
- A save state made with 0.9.0 in the main menu loads and the game goes on. Right after loading it, pictures can show without HD
  textures until the game loads them again.
- The HD pack is updated at Play (16968 to 16932 pictures), then a race.
- Five minutes of races on four circuits with HD textures: 49.7 to 49.8 game pictures a second (the disc is PAL), no sound gap,
  1012 MB of memory at most. Dithering is off in the running game.

On earlier builds of 0.10.0, which differ by the dithering default and, for the oldest, by the small print:

- The sharp trails were seen on a 0.9.0 build carrying the same engine change.
- One race after an update, on a Mac busy with other builds, ran at 48.4 pictures a second with 3 sound gaps. The same check on a
  free Mac has none.
- A new setup from the disc with the first 0.10.0 macOS kit: built in 211 s, a race at 49.7 pictures a second, no sound gap.

Windows and Linux: the kits are built by GitHub, and the Windows kit passes its start-up test. The 0.10.0 game itself was **not**
played on Windows or Linux (0.9.0 was started on a Windows 11 PC: see the README). Not tested either: the *MOTION BLUR* cheat, the blur in 16:9 and in multiplayer.

The macOS kit was built on our own Mac.
