Self-compile kits for **Linux x64**, **Windows x64** and **macOS (Apple Silicon)**.

The kits contain no game code and no disc data. On first start, choose your own Micro Maniacs PAL
disc (SLES-01921, CUE/BIN with 2 tracks): the game code is generated from it and built on your
computer. See the [README](https://github.com/BenGlut/MicroManRecomp#play-in-four-steps).

### New: the 16:9 picture is repaired

With **Widescreen** on (launcher, **Mods** page), versions 0.2.0 to 0.4.0 left holes at the left and right:
pieces of the circuit beside the original 4:3 picture were missing. The circuit now reaches both edges, and
the lap, the times and the rank list sit at the edges of the picture.

### Also

- *Game functions in C* (**Mods** page, experimental) runs all 1,310 functions rewritten in C. Before, only
  the first 128 were used. The race clock runs about 7 % slow with it: leave it off to play.
- Newer framework and launcher, the same as our other games.

### Updating

- **Save states of earlier versions no longer load. Save on the memory card before you update.**
- Unzip into a new folder, run the setup again, start the game once and quit. Then copy your two old
  cards (`card1.mcd`, `card2.mcd`) over the new ones. See
  [where they are](https://github.com/BenGlut/MicroManRecomp#once-it-is-installed).
- The HD texture pack is made again in the new folder, if you use it.

### What was tested

The macOS kit, installed like a new player's: a race started from the launcher, 33 circuits in one run of
41 minutes at 49.5 to 50 pictures a second, one button of each of the eight seats, and a memory card saved
with 0.4.0. All 41 circuits in 16:9. HD textures: made by the kit from the disc (8 minutes on an Apple
Silicon Mac), then a race with them on, with another pack, and off.

On Windows only the setup was checked, without a disc, and on Linux only the build: the game itself was not
played there. A race with 6 to 8 players was not tested.

Every change since the first version is in the
[changelog](https://github.com/BenGlut/MicroManRecomp/blob/official-psxrecomp/CHANGELOG.md).
