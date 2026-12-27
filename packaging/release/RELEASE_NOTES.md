Self-compile kits for **Linux x64**, **Windows x64** and **macOS (Apple Silicon)**.

The kits contain no game code and no disc data. Choose your own Micro Maniacs PAL disc (SLES-01921, CUE/BIN with 2 tracks):
the game is built from it on your computer. See the [README](https://github.com/BenGlut/MicroManRecomp#play-in-four-steps).

### Micro Maniacs Recompiled 0.6.1: two repairs

**Play works right after the HD textures are made.** In 0.6.0, after making the HD textures, the first **Play** was refused with "Mod catalog or saved selections changed after
loading", until the launcher was closed and opened again. Now the game starts at once.

**Less memory.** The kits built the game with the engine's recorders for developers on. They read the picture back from the
graphics chip at each step and filled the memory little by little. They are now left out.

Nothing changes in the game itself.

New in 0.6.0, for those who come from 0.5.1: 1492 of the game's 1686 functions rewritten in C (88 %; 38 of them are empty or
store one value), a right race clock with the experimental option **Game functions in C**, and Playable Replays off by default.
See the [changelog](https://github.com/BenGlut/MicroManRecomp/blob/official-psxrecomp/CHANGELOG.md).

### Updating

- Unzip into a new folder, run the setup, start the game once and quit. Then copy your two old cards over the new ones
  ([where they are](https://github.com/BenGlut/MicroManRecomp#once-it-is-installed)).
- A card and a save state of 0.5.1 load in 0.6.0, whose game code is the same. Save states made before 0.5.0 do not.
- To keep your HD textures, copy the folder `SLES-01921-dualpass` from `build-release/mods/texture-packs` to the same place.

### What was tested

With this version, on an Apple Silicon Mac: the setup as a new player, the HD textures made from the disc, then **Play**
at once without closing the launcher, and a race with these textures.

With 0.6.0, not repeated: a challenge race from menu to results, full speed and sound without gaps with the C option off and
on, and 14 circuits with HD textures (up to 1.8 GB of memory).

Not tested: the game itself on Windows and Linux (only setup or build), a race with 6 to 8 players, online play.
