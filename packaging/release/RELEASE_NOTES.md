Self-compile kits for **Linux x64**, **Windows x64** and **macOS (Apple Silicon)**.

The kits contain no game code and no disc data. Choose your own Micro Maniacs PAL disc (SLES-01921, CUE/BIN with 2 tracks):
the game is built from it on your computer. See the [README](https://github.com/BenGlut/MicroManRecomp#play-in-four-steps).

### Micro Maniacs Recompiled 0.9.0: newer engine

- Newer engine, shared with our other games: less processor work for the HD textures (flat shapes are filled a row at a time, and
  pictures sent to the video memory no longer make the HD texture code ask for memory), and the CD drive names the right track when it
  is stopped.
- Nothing else changes: same game code, same HD pictures, same menus.

See the [changelog](https://github.com/BenGlut/MicroManRecomp/blob/official-psxrecomp/CHANGELOG.md).

Still in the original form with *DualPass HD textures* on: the race behind the results and the pause menu (a copy of the screen) and the
memory card icon, which only the memory card manager shows.

### Updating

- Over an older folder: unzip, open the game, click **Generate & rebuild**. The game is compiled again, which takes some minutes. Memory
  cards, settings, mods and the HD pack stay.

### What was tested

On an Apple Silicon Mac mini, with the macOS kit:

- The update of an installed 0.8.0: the game is rebuilt; memory cards, settings and HD pack files are unchanged; a 0.8.0 save state
  loads; 30 seconds of race ran at 49.7 pictures a second with HD and no sound gap.
- A 30.9-minute run by script with nothing else running on the Mac: races on 14 circuits, then again on 8 of them, at 49.7 to 49.8 steps
  a second, 99.98 to 100 % of draws in HD, no sound gap, no fault. Memory went up to 1.6 GB, as in 0.8.0 on the same circuits.

The 30-minute run of 0.8.0 had 4 short gaps in the sound; this one had none. That run of 0.8.0 was made while the Mac was also doing
other work, so this does not show whether the newer engine or the quiet machine removed them.

Not tested: a new setup from an empty folder; the game itself on Windows and Linux (only setup or build); the circuits not in the run; a
race with 6 to 8 players; online play; the CD track report; how much processor time the engine change saves.
