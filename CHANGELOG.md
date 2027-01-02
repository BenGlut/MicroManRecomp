# Changelog

What changed for players in each version of Micro Maniacs Recompiled, newest first.

## 0.11.0 (2027-01-02)

- Newer engine, shared with our other games, with two corrections for the HD textures: a picture sent to the video memory no longer stays
  on screen after the game has drawn over it (correction by rages4calm), and the see-through parts of an HD picture no longer weigh on
  its edges when the texture filter is on.
- The same engine brings: a sound that sets its loop point while it plays keeps it; a picture list the game sends in a loop is not
  drawn again and again; the Windows setup says at once when it cannot build in a folder, and takes longer folder names; a failed
  download during the Linux setup no longer leaves the game slow.
- The setup kits no longer carry the memory cards that the engine's own tests use.

## 0.10.0 (2026-12-29)

- The trails of the blur behind the race results are drawn at the internal resolution, not in the console's own pixels. The game makes
  this blur by copying the screen back over the next picture. The *MOTION BLUR* cheat uses the same copy.
- HD small print is cleaner: *st*, *nd*, *BEST*, *WINS* and the other small grey letters, figures and signs keep the first pass, because
  the AI pass bent their strokes. 36 pictures. The launcher updates an existing pack at the first start.
- The console's dithering is now off by default: enlarged, it covered the picture with a checker pattern that hid the grain of the HD
  textures. It can be turned back on in the settings (*Dithering*).
- Newer engine: 0.9.0's with this one change (`screen_reads_hires`).
- Correction: the pause menu shows the race in HD. The notes of the earlier versions said it was an original copy of the screen.

## 0.9.0 (2026-12-28)

- Newer engine, shared with our other games: less processor work for the HD textures (flat shapes are filled a row at a time, and pictures
  sent to the video memory no longer make the HD texture code ask for memory), and the CD drive names the right track when it is stopped.

## 0.8.0 (2026-12-28)

- **The first screen is in HD.** The logo screen is no texture: the game sends it straight to the screen. The HD tool now adds it to the pack
  and the engine shows it in place of the original. A pack made with 0.7.0 is completed: only this picture is made. It keeps the
  first HD pass only: the AI pass broke its small print.
- Newer engine, shared with our other games: PAL interlaced video fields have their exact length (312.5 lines), less work for HD textures
  while the game writes to video memory, and a new CMake generator no longer deletes saves.

## 0.7.0 (2026-12-28)

- **The decompilation is finished: 1,681 of the 1,686 functions of the game are written in C, 1,467 of them seen running** (0.6.1 had 1,492).
  The others were only compared with the original instructions ([list](docs/agent/decomp/tested-only.md)); 38 are empty or store one value.
  Five stay original: `main` and `GameLoop`, which hold the whole game and never return, and three second halves of functions that are in C
  already, `TrackselGridCellDraw`, `MenuPromptFrameDrawBody` and `AttackLevelCap3` ([reasons](docs/agent/decomp/stays-original.md)).
- New among them: the main menu and its screens, the memory card, the films, the pause menu and the results. *Game functions in C* stays
  experimental and off by default. It takes about 1.2 ms more processor time for each picture (measured with 0.6.1). The options for gravity, race, unlocked
  characters and camera work with it on or off.
- **HD textures and 16:9 work with *Game functions in C* on.** Since 0.5.0, turning it on removed the HD textures, and the widescreen picture
  lost the parts of the circuit at its sides: the C did not call those two mods.
- **The messages of the game are whole again.** Some long messages, such as the question before saving on the memory card, were cut inside a
  word and lost a letter ("DATA TO ME / ORY CARD"). The free BIOS that comes with the game counted the length of words wrongly.
- **Updating is simpler.** Unzip a new version over the old folder: the setup says which version is there and builds the new one. Before, the
  old game started and nothing said so. The whole game is compiled again; saves, settings, mods and HD textures stay.
- Newer engine, shared with our other games: the setup downloads its tools also with a Python that has no certificates (python.org on macOS),
  the game still starts after its folder was moved, and a short gap in the sound the first time a part of the game is played on a Mac is repaired.
- README: the packages that the setup needs on Ubuntu.

## 0.6.1 (2026-12-27)

- **Play works right after the HD textures are made.** In 0.6.0 the launcher refused the first *Play* after making the pack
  ("Mod catalog or saved selections changed after loading") until it was closed and opened again.
- **The game is built without the engine's recorders for developers.** The kits had them on: they read the picture back from the
  graphics chip at each step and kept what they saw in memory. Measured on an Apple Silicon Mac against 0.6.0: 1.23 GB of memory
  instead of 1.77 GB after 14 circuits with HD textures, and about 1.3 ms less processor time for each picture on the two
  circuits measured (8.0 and 7.6 ms instead of 9.3 and 8.9).
- With *Game functions in C* on, a picture now takes 9.1 and 8.8 ms on these two circuits (0.6.0: 10.5 and 10.2).

## 0.6.0 (2026-12-27)

- For makers: **1492 of the game's 1686 functions are now rewritten in C** (88 %; 0.5.1 had 1234). 38 of them are empty or
  store one value. 1254 were seen running in the game, the others were only compared with the original instructions
  ([list](docs/agent/decomp/tested-only.md)). The 169 functions that stay original are listed with their reasons
  ([list](docs/agent/decomp/stays-original.md)).
- **The race clock is right with *Game functions in C*.** In 0.5.0 and 0.5.1 it ran about 7 % slow with that option. Measured in
  the menu and on seven circuits, it is now within 1 % of the original code. The option takes about 1.3 ms more
  processor time for each picture, of the 20 ms there are; it stays experimental and off by default.
- Newer engine, shared with our other games. **Playable Replays is now off by default**, so the game no longer records your
  races unless you turn it on (**Mods** page). Files already in `saves/replays` may be deleted.

## 0.5.1 (2026-12-26)

- **DualPass HD textures: the missing pictures are added.** The 41 circuit pictures of the track screen are compressed on
  the disc and stayed in their original form, as did a round shadow that the menus and races share.
- **Textures that 0.5.0 left in their original form on some circuits.** JET SET GO! was hit most: about one
  textured piece in six, almost always an effect of the vehicles. On APIARY JAPERY it was about one in 27, mostly the
  flying dandelion seeds. On ICE TO SEE YOU the twinkling stars were missing, on other circuits a few moving objects.
  Now at least 99.76 % is HD on each of the 41 circuits, counted in the running game
  ([all figures](docs/hd-coverage.json)).
- A pack that you already have is completed the next time you press *Play*: a short run, your pictures stay.
- For makers: `tools/assets/mmr_hdpack.py` lists the parts of the files that it does not read.

## 0.5.0 (2026-12-26)

- **The 16:9 picture is repaired.** With *Widescreen* on, versions 0.2.0 to 0.4.0 left holes at the left
  and right: pieces of the circuit beside the original 4:3 picture were missing. The game had the right
  setting, but the framework of those versions ignored it without a message.
- In 16:9 the lap, the times and the rank list now sit at the edges of the picture.
- For makers: *Game functions in C* now runs all 1310 functions. Before, only the first 128 were used.
  Still experimental and off by default: the race clock runs about 7 % slow with it.
- Newer framework and launcher, the same as our other games.
- **Save states of earlier versions no longer load. Save on the memory card before you update.**
  Memory cards are kept: see [Once it is installed](README.md#once-it-is-installed).

## 0.4.0 (2026-12-25)

- **HD textures with one switch.** Turn on *DualPass HD textures (from your disc)* in the launcher's
  **Mods** page. The launcher makes the pack on your computer, once, with a progress bar and a Cancel
  button: a few minutes and about 410 MB. Every texture becomes 4 times larger. OpenGL renderer only.
  - Two passes: a clean-up that rounds the outlines, then an AI that smooths them. The second pass
    downloads Real-ESRGAN once (about 50 MB) and needs a graphics card with Vulkan or Metal. Without
    one, the pack is made with the clean-up only.
  - A pack of your own is never changed, and it comes first.
  - No picture is included in the kit.
- The launcher no longer shows **Smooth motion** and its method, which did nothing.
- Old save states no longer load. Memory cards are kept: see
  [Once it is installed](README.md#once-it-is-installed).
- Tested in races on macOS. On Windows and Linux the kit's tools ran without a disc; the game itself was
  not played.

## 0.3.0 (2026-12-25)

- **Up to 8 local players**, instead of 5. The two multitaps are on by default. A race with 6 to 8 people
  was not tested.
- New logo and icon, a step-by-step guide in the README, and the whole project in English.
- For makers: a circuit editor in the repository, and 1277 game functions rewritten in C.
- Old save states no longer load. Memory cards are kept.

## 0.2.1 (2026-12-12)

- The kits no longer contain two programs that nothing used.
- For makers: 370 game functions rewritten in C.

## 0.2.0 (2026-12-12)

- First release from this repository, which continues
  [Taktloss/MicroManRecomp](https://github.com/Taktloss/MicroManRecomp).
- Self-compile kits for Linux x64, Windows x64 and macOS (Apple Silicon).
- Built on the official [psxrecomp](https://github.com/RetroPortingToolKit/psxrecomp) framework.
- Mods page in the launcher, all off by default: Race Tuning, Gravity, Chase Camera, All Characters, All
  Bonus Circuits, Infinite Lives, Unlock All Secret Options, Widescreen.
