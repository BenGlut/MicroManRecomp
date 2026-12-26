Self-compile kits for **Linux x64**, **Windows x64** and **macOS (Apple Silicon)**.

The kits contain no game code and no disc data. On first start, choose your own Micro Maniacs PAL
disc (SLES-01921, CUE/BIN with 2 tracks): the game code is generated from it and built on your
computer. See the [README](https://github.com/BenGlut/MicroManRecomp#play-in-four-steps).

### Micro Maniacs Recompiled 0.5.1: the missing HD textures

With **DualPass HD textures** on (launcher, **Mods** page), 0.5.0 left some textures in their original form.
On the circuit JET SET GO! that was about one textured piece in six, almost always an effect of the vehicles.
On APIARY JAPERY it was mostly the flying dandelion seeds, on ICE TO SEE YOU the twinkling stars.

- At least 99.76 % of the textured pieces are now HD on each of the 41 circuits, counted in the running game
  ([all figures](https://github.com/BenGlut/MicroManRecomp/blob/official-psxrecomp/docs/hd-coverage.json)).
- The 41 circuit pictures of the track screen are HD too, and the round shadow in menus and races.
- The logo screen at the start stays original, and so does the race behind the results: it is a copy of the
  screen, made by the game each time.

On screen the change is small: these textures are mostly thin water trails, shadows and small flying objects.
Nothing else in the game changes.

### Updating

- Save on the memory card before you update. The engine is the one of 0.5.0: three save states of 0.5.0
  were loaded in 0.5.1 (on macOS) and the races went on. Those of older versions do not load.
- Unzip into a new folder, run the setup again, start the game once and quit. Then copy your two old
  cards (`card1.mcd`, `card2.mcd`) over the new ones. See
  [where they are](https://github.com/BenGlut/MicroManRecomp#once-it-is-installed).
- To keep your HD textures, copy the folder `SLES-01921-dualpass` too, from `build-release/mods/texture-packs`
  of the old folder to the same place in the new one. The next *Play* adds only what is missing.

### What was tested

On an Apple Silicon Mac: the kit was set up from the disc and played. A finished HD pack of 0.5.0 was completed from the launcher in 42 seconds: 133 pictures added, the 16,904 old ones unchanged. A race then ran at full speed with the HD textures on, without a gap in the sound.
The HD count ran on all 41 circuits, 18 seconds each, and in the menus in five languages.

On Windows only the setup was checked, without a disc, and on Linux only the build: the game itself was not
played there. A race with 6 to 8 players was not tested.

Every change since the first version is in the
[changelog](https://github.com/BenGlut/MicroManRecomp/blob/official-psxrecomp/CHANGELOG.md).
