Self-compile kits for **Linux x64**, **Windows x64** and **macOS (Apple Silicon)**.

The kits contain no game code and no disc data. Choose your own Micro Maniacs PAL disc (SLES-01921, CUE/BIN with 2 tracks):
the game is built from it on your computer. See the [README](https://github.com/BenGlut/MicroManRecomp#play-in-four-steps).

### Micro Maniacs Recompiled 0.7.0: whole messages, simpler updates, the game's functions in C

**Whole messages.** Some long messages, such as the question before saving on the memory card, were cut inside a word and lost a letter. They are
whole again.

**Simpler updates.** Unzip this version over your old folder: the setup says which version is there and builds the new one.

**1681 of the game's 1686 functions are rewritten in C** (99 %; 0.6.1 had 1492). 38 of them are empty or store one value. 1467 were seen
running in the game; the others were only compared with the original instructions. The five that stay original
[each have their reason](https://github.com/BenGlut/MicroManRecomp/blob/official-psxrecomp/docs/agent/decomp/stays-original.md).
This is for people who want to read or change the game: the C runs when you turn on **Game functions in C** (**Mods** page, experimental, off by
default). The game looks and plays the same with it.

See the [changelog](https://github.com/BenGlut/MicroManRecomp/blob/official-psxrecomp/CHANGELOG.md).

### Updating

- Over an older folder: unzip, open the game, click **Generate & rebuild**. Memory cards, settings, mods and HD textures stay.
- A save state made with 0.6.1 loads. Save states made before 0.5.0 do not: save on the memory card before you update.

### What was tested

On Apple Silicon Macs: races, menus, memory card and films with the C on; the same speed with the C off and on; the four options with
the C off and on.

Not tested: the game itself on Windows and Linux (only setup or build), a race with 6 to 8 players, online play.
