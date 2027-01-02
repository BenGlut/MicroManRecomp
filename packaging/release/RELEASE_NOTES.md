Self-compile kits for **Linux x64**, **Windows x64** and **macOS (Apple Silicon)**.

The kits contain no game code and no disc data. Choose your own Micro Maniacs PAL disc (SLES-01921, CUE/BIN with 2 tracks):
the game is built from it on your computer. See the [README](https://github.com/BenGlut/MicroManRecomp#play-in-four-steps).

### Micro Maniacs Recompiled 0.11.0: a newer engine, two corrections for the HD textures

- A picture the game sends to the video memory no longer stays on screen after the game has drawn over it (correction by
  rages4calm).
- With the texture filter on, the see-through parts of an HD picture no longer weigh on its edges.
- A sound that sets its loop point while it plays keeps it.
- The Windows setup says at once when it cannot build in a folder, and takes longer folder names. A failed download during the
  Linux setup no longer leaves the game slow.
- The kits no longer carry the memory cards that the engine's own tests use.
- Nothing else changes: same game code, same menus, same HD pack (a 0.10.0 pack is kept as it is).

See the [changelog](https://github.com/BenGlut/MicroManRecomp/blob/official-psxrecomp/CHANGELOG.md).

Still in the original form with *DualPass HD textures* on: the memory card icon, which only the memory card manager shows.

Known: on the birthday table (circuit 10), a thin dotted green line can show for a moment by a streamer with *DualPass HD
textures* on. 0.10.0 has it too.

### Updating

- Over an older folder: unzip, open the game, click **Generate & rebuild**. The game is compiled again, which takes some minutes. Memory
  cards, settings, mods and the HD pack stay.

### What was tested

On one Mac (Apple Silicon), with the final macOS kit:

- The public 0.10.0 with its HD pack, updated by unzipping 0.11.0 over it and clicking **Generate & rebuild**: program and compiler
  are the same as in a new setup of the same zip. Memory cards, settings, mods and the HD pack are the same before and after.
- A quick save made with 0.10.0 loads, and the game goes on.
- Five and a half minutes with races on four circuits after the update: 49.7 game pictures a second (the disc is PAL), no sound gap,
  1004 MB of memory at most.
- A race of 250 frames on each of 14 circuits with HD textures: 99.98 to 100 % of the draws are HD, 49.5 to 49.9 game pictures a
  second, no sound gap, 1139 MB of memory at most.

On an earlier build of 0.11.0, before its last change of engine: one race on circuit 10 compared picture for picture with 0.10.0
(450 still pictures): no difference beyond the edges, and no blinking found against the original.

Linux: the final kit was set up on a fresh Ubuntu 24.04 x64 (a container with a software picture): the game was built and ran
through its opening sequence. Speed, sound, HD, saves and settings were not tried there.

Windows: the kit is built by GitHub and passes its start-up test; 0.11.0 was **not** played on Windows (0.9.0 was started on a
Windows 11 PC: see the README). Not tested either: the *MOTION BLUR* cheat, the blur in 16:9 and in multiplayer.

