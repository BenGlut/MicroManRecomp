Self-compile kits for **Linux x64**, **Windows x64** and **macOS (Apple Silicon)**.

The kits contain no game code and no disc data. Choose your own Micro Maniacs PAL disc (SLES-01921, CUE/BIN with 2 tracks):
the game is built from it on your computer. See the [README](https://github.com/BenGlut/MicroManRecomp#play-in-four-steps).

### Micro Maniacs Recompiled 0.6.0: the game's code, readable

If you only play, this version looks and plays like 0.5.1.

For people who want to read or change the game, 1492 of its 1686 functions (88 %) are now rewritten in C; 38 of them are empty
or store one value. **Game functions in C** (launcher, **Mods** page) runs them. It is experimental, off by default and not
tested online.

- **The race clock is right with this option:** within 1 % of the original code. In 0.5.0 and 0.5.1 it ran about 7 % slow.
- **Cost:** about 1.3 ms more processor time for each picture on an Apple Silicon Mac, of the 20 ms there are.
- **Proof:** a test compares each function with the original. 1254 were also seen running in the game;
  [the others are listed](https://github.com/BenGlut/MicroManRecomp/blob/official-psxrecomp/docs/agent/decomp/tested-only.md).
- 169 functions stay original, [each with its reason](https://github.com/BenGlut/MicroManRecomp/blob/official-psxrecomp/docs/agent/decomp/stays-original.md). 25 are still open.

**Playable Replays is now off by default** (**Mods** page). Files already in `saves/replays` may be deleted.

### Updating

- Unzip into a new folder, run the setup, start the game once and quit. Then copy your two old cards over the new ones
  ([where they are](https://github.com/BenGlut/MicroManRecomp#once-it-is-installed)).
- A card and a save state of 0.5.1 load in this version. Save states made before 0.5.0 do not.
- To keep your HD textures, copy the folder `SLES-01921-dualpass` from `build-release/mods/texture-packs` to the same place.

### What was tested

On an Apple Silicon Mac: the setup, a challenge race from menu to results, full speed and sound without gaps with the
C option off and on, and 14 circuits with HD textures (up to 1.8 GB of memory).

Not tested: the game itself on Windows and Linux (only setup or build), a race with 6 to 8 players, online play.

Every change since the first version is in the
[changelog](https://github.com/BenGlut/MicroManRecomp/blob/official-psxrecomp/CHANGELOG.md).
