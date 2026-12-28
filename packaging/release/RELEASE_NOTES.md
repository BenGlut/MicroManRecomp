Self-compile kits for **Linux x64**, **Windows x64** and **macOS (Apple Silicon)**.

The kits contain no game code and no disc data. Choose your own Micro Maniacs PAL disc (SLES-01921, CUE/BIN with 2 tracks):
the game is built from it on your computer. See the [README](https://github.com/BenGlut/MicroManRecomp#play-in-four-steps).

### Micro Maniacs Recompiled 0.7.0: the version of the finished decompilation

**1,681 of the 1,686 functions of the game are written in C, 1,467 of them seen running.** The others were compared with the original
instructions by tests only; 38 are empty or store one value. 0.6.1 had 1,492.

Five functions stay in their original form: `main` and `GameLoop`, which hold the whole game and never return, and `TrackselGridCellDraw`,
`MenuPromptFrameDrawBody` and `AttackLevelCap3`, which are second halves of functions that are in C already
([reasons](https://github.com/BenGlut/MicroManRecomp/blob/official-psxrecomp/docs/agent/decomp/stays-original.md)).

This is for people who want to read or change the game. The C runs when you turn on **Game functions in C** (**Mods** page, experimental, off by
default); the game plays the same with it.

For every player:

- **HD textures and 16:9 with *Game functions in C* on.** Since 0.5.0, turning it on removed the HD textures and part of the 16:9 picture.
- **Whole messages.** Some long messages, such as the question before saving on the memory card, were cut inside a word and lost a letter.
- **Simpler updates.** Unzip this version over your old folder: the setup says which version is there and builds the new one.

See the [changelog](https://github.com/BenGlut/MicroManRecomp/blob/official-psxrecomp/CHANGELOG.md).

### Updating

- Over an older folder: unzip, open the game, click **Generate & rebuild**. The whole game is compiled again, which takes some minutes. Memory
  cards, settings, mods and HD textures stay.
- A save state made with 0.6.1 loads. Save states made before 0.5.0 do not: save on the memory card before you update.

### What was tested

On Apple Silicon Macs: races, menus, memory card and films with the C on; the same speed with the C off and on; the four options with
the C off and on.

Not tested: the game itself on Windows and Linux (only setup or build), a race with 6 to 8 players, online play.
