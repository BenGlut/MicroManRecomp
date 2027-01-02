<h1 align="center">Micro Maniacs Recompiled</h1>

<p align="center">
  <b>The 2000 PlayStation party racer, running as a native game on your computer.</b><br>
  Online multiplayer, HD textures, 16:9 widescreen. Built from <i>your own</i> disc.
</p>

<p align="center">
  <a href="https://benglut.github.io/Recomp-Playstation-Games-PSX/games/micro-maniacs/"><img src="docs/readme/site.svg" width="460" alt="Visit the game page: videos, features and install guide"></a>
</p>

<p align="center">
  <a href="https://benglut.github.io/Recomp-Playstation-Games-PSX/games/micro-maniacs/install/macos/"><img src="docs/readme/macos.svg" height="44" alt="Install on macOS"></a>
  <a href="https://benglut.github.io/Recomp-Playstation-Games-PSX/games/micro-maniacs/install/windows/"><img src="docs/readme/windows.svg" height="44" alt="Install on Windows"></a>
  <a href="https://benglut.github.io/Recomp-Playstation-Games-PSX/games/micro-maniacs/install/linux/"><img src="docs/readme/linux.svg" height="44" alt="Install on Linux"></a>
  <a href="https://discord.gg/Ad9BwSzctP"><img src="docs/readme/discord.svg" height="44" alt="Join the Discord"></a>
</p>

<div align="center">

<!-- retcomm-readme-metrics -->
[![GitHub downloads (all assets, all releases)](https://img.shields.io/github/downloads/BenGlut/MicroManRecomp/total)](https://github.com/BenGlut/MicroManRecomp/releases)
[![GitHub downloads (latest release)](https://img.shields.io/github/downloads/BenGlut/MicroManRecomp/latest/total)](https://github.com/BenGlut/MicroManRecomp/releases/latest)
[![GitHub release](https://img.shields.io/github/v/release/BenGlut/MicroManRecomp)](https://github.com/BenGlut/MicroManRecomp/releases/latest)
<!-- /retcomm-readme-metrics -->

</div>

<p align="center">
  <img src="docs/readme/hero.webp" alt="A race on a birthday table. A line moves across the picture: original textures on its left, HD textures on its right" width="880">
</p>

<p align="center"><sub>Recorded from this port, widescreen on. Left of the line: the original textures. Right: <b>DualPass HD</b>, made from your own disc.</sub></p>

<div align="center">

| <img src="docs/readme/netplay.svg" width="36" height="36" alt=""> | <img src="docs/readme/players.svg" width="36" height="36" alt=""> | <img src="docs/readme/widescreen.svg" width="36" height="36" alt=""> | <img src="docs/readme/resolution.svg" width="36" height="36" alt=""> | <img src="docs/readme/mods.svg" width="36" height="36" alt=""> | <img src="docs/readme/cheats.svg" width="36" height="36" alt=""> |
|:---:|:---:|:---:|:---:|:---:|:---:|
| **Online play** | **1 to 8 players** | **16:9** | **High resolution, HD textures** | **Circuit editor** | **Cheats** |

**The decompilation is finished:** 1,681 of the 1,686 functions of the game are written in C, 1,467 of them seen running ([more](#reforged-branch-decompilation-and-mods)).

**Languages in the game:** 🇬🇧 English · 🇫🇷 French · 🇩🇪 German · 🇪🇸 Spanish · 🇮🇹 Italian

**The disc you need:** `Micro Maniacs (Europe) (En,Fr,De,Es,It)`, reference SLES-01921. The reference is printed on the disc and on its box.

</div>

<p align="center">
  The guide in your language:
  <a href="https://benglut.github.io/Recomp-Playstation-Games-PSX/games/micro-maniacs/">English</a> ·
  <a href="https://benglut.github.io/Recomp-Playstation-Games-PSX/fr/games/micro-maniacs/">Français</a> ·
  <a href="https://benglut.github.io/Recomp-Playstation-Games-PSX/de/games/micro-maniacs/">Deutsch</a> ·
  <a href="https://benglut.github.io/Recomp-Playstation-Games-PSX/es/games/micro-maniacs/">Español</a> ·
  <a href="https://benglut.github.io/Recomp-Playstation-Games-PSX/it/games/micro-maniacs/">Italiano</a> ·
  <a href="https://benglut.github.io/Recomp-Playstation-Games-PSX/pt/games/micro-maniacs/">Português</a> ·
  <a href="https://benglut.github.io/Recomp-Playstation-Games-PSX/pl/games/micro-maniacs/">Polski</a> ·
  <a href="https://benglut.github.io/Recomp-Playstation-Games-PSX/ru/games/micro-maniacs/">Русский</a> ·
  <a href="https://benglut.github.io/Recomp-Playstation-Games-PSX/zh/games/micro-maniacs/">中文</a> ·
  <a href="https://benglut.github.io/Recomp-Playstation-Games-PSX/ja/games/micro-maniacs/">日本語</a>
</p>

> [!IMPORTANT]
> **You need your own copy of the game.** This project contains no game code or data. On the
> first start, the game is built on your computer from your disc image.

| | | |
|---|---|---|
| <img src="docs/readme/i-disc.svg" width="24" height="24" alt=""> | Game | Micro Maniacs, Codemasters, 2000 |
| <img src="docs/readme/i-region.svg" width="24" height="24" alt=""> | Disc | Europe (PAL), SLES-01921 |
| <img src="docs/readme/i-players.svg" width="24" height="24" alt=""> | Players | 1–8 (two multitaps, online netplay) |
| <img src="docs/readme/i-systems.svg" width="24" height="24" alt=""> | Release kits | Windows x64, Linux x64, macOS (Apple Silicon) |
| <img src="docs/readme/i-systems.svg" width="24" height="24" alt=""> | Tested on Windows | Version 0.9.0 on a Windows 11 PC (Core i5-6500, Intel HD Graphics 530), by a script: built in 9 minutes, the menus, and the first 12 seconds of a race at normal speed. The memory card, HD textures and the sound were not tested there |

## Contents

- [Play in four steps](#play-in-four-steps)
- [Once it is installed](#once-it-is-installed)
- [Controls](#controls)
- [HD textures](#hd-textures)
- [Troubleshooting](#troubleshooting)
- [Features](#features)
- [Reforged branch: decompilation and mods](#reforged-branch-decompilation-and-mods)
- [Retro Launcher](#retro-launcher)
- For developers: [building from source](#building-from-source), [releasing](#releasing),
  [repository layout](#repository-layout)
- [Credits](#credits), [license](#license) and [legal](#legal)

<a id="playing"></a>

## Play in four steps

### 1. Download the game for your system

| <img src="https://img.shields.io/badge/-macOS-000000?style=flat-square&logo=apple&logoColor=white" alt="macOS"> | <img src="https://img.shields.io/badge/-Windows-0078D6?style=flat-square&logo=windows&logoColor=white" alt="Windows"> | <img src="https://img.shields.io/badge/-Linux-FCC624?style=flat-square&logo=linux&logoColor=black" alt="Linux"> |
|:---:|:---:|:---:|
| Apple Silicon (M1 or newer), macOS 13+ | Windows 10 (1803 or later) / 11, 64-bit | x64 (also for Wine / Proton) |
| `…-macos-arm64.zip` | `…-windows-x64.zip` | `…-linux-x64.zip` |

The public 0.10.0 Linux kit was [compiled and started on Ubuntu 24.04.5 x64](docs/validation/2027-01-02-linux-start.md) with the European disc. The laboratory intro was visually checked. This proves compilation and startup only; interactive play, frame rate, sound, HD, saves and settings were not tested on Linux.

All three are on the **[latest release page](https://github.com/BenGlut/MicroManRecomp/releases/latest)**
(about 55 MB). Unzip it into a folder of its own, for example `Micro Maniacs` in your home folder.

### 2. Have your disc image ready

You need the **European (PAL) disc, SLES-01921**, as a **CUE + BIN** image with its **2 tracks**.
Keep the `.cue` and the `.bin` side by side, and use an unmodified image: other regions are
not supported.

### 3. Install the build tools (once)

The game is compiled on your computer, so it needs a C compiler and a few tools. You do this
only once.

| System | What to do |
|---|---|
| **macOS** | Open **Terminal** and run the line below. It opens an Apple installer: click *Install*. That is all: the setup downloads CMake, Ninja and Python for you. |
| **Windows** | Nothing: on the first start, the setup downloads a portable toolchain (CMake, Clang, Python) for you. |
| **Linux** | A compiler, CMake, Ninja, Python 3.11 or newer and some libraries: the Ubuntu 24.04 command below installs them. On another system, install the same packages under the names they have there. With only Python 3 installed, the setup offers to download the portable toolchain instead. |

```bash
xcode-select --install
```

**Ubuntu 24.04** (tried on a fresh one with the kit of Micro Machines V3: installed, built and started):

```bash
sudo apt install build-essential cmake ninja-build pkg-config python3 zlib1g-dev \
  libgl1-mesa-dev libopengl0 libx11-dev libxext-dev libxrandr-dev libxcursor-dev \
  libxfixes-dev libxi-dev libxss-dev libxtst-dev libxkbcommon-dev libwayland-dev \
  wayland-protocols libdecor-0-dev libasound2-dev libpulse-dev libudev-dev
```

### 4. Start the game and let it build itself

1. In the folder you unzipped, open **`Micro_Maniacs__Recompiled`** (`Micro_Maniacs__Recompiled.exe`
   on Windows). On macOS it opens in a Terminal window: keep that window open.
2. The **first-run setup** opens:
   - **PlayStation BIOS**: leave it as it is. The free OpenBIOS is included; no BIOS file needed.
   - **Disc image**: click **Browse** and choose your `.cue` file.
   - Click **Generate & rebuild…**. If the setup offers to download the toolchain, accept.
3. Wait while the game is built: **3 to 4 minutes** on an Apple M1 Mac, a few
   minutes elsewhere. The launcher then restarts by itself.
4. Click **PLAY**. Have fun!

> [!TIP]
> **macOS says the app "cannot be opened" or "is damaged"?** The download is not signed by
> Apple. Control-click `Micro_Maniacs__Recompiled` and choose **Open**, or run this once in
> Terminal on the folder you unzipped (adjust the path), then open the game again:
> ```bash
> xattr -dr com.apple.quarantine ~/"Micro Maniacs"
> ```

## Once it is installed

- **Start the game**: open `Micro_Maniacs__Recompiled` again; it goes straight to the launcher.
- **Controllers**: player 1 starts on the keyboard. Pick your controller in the launcher's
  **PLAYER 1** tab, and the other players in their own tabs.
- **Widescreen 16:9 and the other mods**: launcher → **Mods**. They are all off by default.
- **HD textures**: launcher → **Mods** → *DualPass HD textures (from your disc)*. See
  [HD textures](#hd-textures).
- **Resolution and filtering**: launcher → **Settings**. Tick *Skip launcher on
  boot* to go straight into the game next time.
- **Online play**: launcher → **NETPLAY**.
- **Your saves** (`card1.mcd`, `card2.mcd`) are inside the kit's folder: in `saves`, or in
  `build-release/saves` if the setup window was opened before the install or a setting was
  changed there.
- **A new version**: unzip it over the old folder and open the game. The setup says which version is there: click
  **Generate & rebuild** and it builds the new one. Your saves, settings, mods and HD textures stay. If you prefer a new folder, run the setup there
  with your disc, start the game once, quit, and copy your two old card files over the new ones.

## Controls

The game's own default controls, on a PlayStation pad:

| Button | What it does |
|---|---|
| D-pad | Steer; move in the menus |
| Left stick | Steer |
| Cross | Run; choose in the menus |
| Square | Brake and go back |
| Triangle or R1 | Jump; Triangle goes back in the menus |
| L1, L2, R2 or Circle | Use the power you picked up |
| Start | Pause; skip a film |

Player 1 starts on the keyboard: choose your controller in the launcher's **PLAYER 1** tab.

## HD textures

Turn on **DualPass HD textures (from your disc)** in the launcher's **Mods** page. The launcher makes
the pack on your computer, from your own disc, with a progress bar and a Cancel button. This is done
once and takes a few minutes: 6 and a half on an Apple M1 Mac. Then click **PLAY**.

Each picture of the pack is 4 times larger than on the disc, made in two passes:

1. A clean-up rounds the outlines (2 times larger).
2. An AI smooths the clean picture (2 times larger again). It downloads
   [Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN) once, about 50 MB, and needs a graphics card
   with Vulkan or Metal.

Without such a card, or with the *Pass 2* option off, the clean-up does the whole job: also 4 times
larger, with harder edges.

- **Disk space**: about 410 MB for the finished pack.
- **Memory**: the game took up to 1.43 GB, measured on an Apple Silicon Mac over 40 circuits in one session.
- **Renderer**: OpenGL only.
- **A pack of your own**: put it in `build-release/mods/texture-packs/SLES-01921`, inside the kit's
  folder, and turn on *HD Texture Packs*. It is never changed, and it comes first.
- **How much is HD**: at least 99.76 % of the textured pieces on each of the 41 circuits, counted in the running
  game on macOS for 18 seconds each ([all figures](docs/hd-coverage.json)).
- **Known limits**: very faint patterns, such as the stitches on the barbecue tablecloth, are partly lost.
- **Tested** on macOS. On Windows and Linux only the tool was checked, on made-up files.

This project includes no texture. The pack made from your disc is for your own use: do not share it.

## Troubleshooting

<details>
<summary><b>"Native build tools are missing"</b></summary>

Step 3 is not done yet, or a tool is not found. On macOS run `xcode-select --install`, then
check the tools again from the setup. On Linux check that `cmake`, `ninja`, `python3` (3.11 or newer) and a
C/C++ compiler work in a terminal, or let the setup download its portable toolchain.
</details>

<details>
<summary><b>The setup does not accept my disc</b></summary>

The game is checked against the European disc SLES-01921. Choose the `.cue` file (not the
`.bin`), keep it next to its `.bin`, and use an unmodified image with both tracks. Other
regions (US, Japan) are not supported.
</details>

<details>
<summary><b>macOS asks whether Terminal may access Documents or Downloads</b></summary>

The game reads your disc image from that folder: click **Allow**. You can also keep the disc
image in the game's own folder.
</details>

<details>
<summary><b>My controller does nothing</b></summary>

Player 1 starts on the keyboard. In the launcher, open the **PLAYER 1** tab and choose your
controller.
</details>

<details>
<summary><b>Still stuck?</b></summary>

[Open an issue](https://github.com/BenGlut/MicroManRecomp/issues) with your system, the step
where it stops, and the last lines shown by the setup (on macOS, in the Terminal window).
</details>

## Features

- **Native recompilation**: the game runs as native code, not under an emulator.
- **Online multiplayer** (netplay) and local play for up to 8 players with two multitaps
  (6 to 8 players: not tested in a race yet).
- **Enhancements**, all optional and chosen per player unless noted:
  - [HD textures](#hd-textures), made on your computer from your own disc;
  - internal resolution and texture filtering;
  - dithering off, PGXP, CRT and post-processing effects;
  - widescreen 16:9 (mod `mmr.widescreen`; in netplay the host's choice applies to everyone);
  - cheats (mod `mmr.cheats`; in netplay the host's choice applies to everyone).
- **Circuit editor** for modders: change an existing circuit in Blender and play it as a mod, also
  larger than the original. It runs from this repository, not from the release kits
  ([guide](docs/track-editor.md)).

### Speed and pictures per second

The European game runs at 50 steps a second. On an Apple M1 Mac with HD textures, the seven circuits measured
with version 0.6.1 ran at 49.4 to 49.8. A race draws 25 new pictures a second, as on the PlayStation. No option changes this yet.

## Reforged branch: decompilation and mods

This part of the project documents how the game works and adds gameplay mods on top
of the port. It contains no game code or data either: every tool reads your own disc.

**Decompilation.** The game has 1686 functions of its own. All of them are described and the role of each is written
down; where a part of it is a guess, its note says so (how this is counted: [`described/README.md`](docs/agent/decomp/described/README.md)).
**1681 of them (99 %) are rewritten in C**; 38 of
these are empty or store one value. Each one is compared with the original instructions by a test, and 1467 were also
seen running in the game; the others are in [this list](docs/agent/decomp/tested-only.md). 5 functions stay in their original form,
[each with its reason](docs/agent/decomp/stays-original.md): `main` and `GameLoop`, which hold the whole game and never return, and
`TrackselGridCellDraw`, `MenuPromptFrameDrawBody` and `AttackLevelCap3`, second halves of functions that are in C already. The decompilation
is finished.

The C runs instead of the original code when you turn on *Game functions in C* (**Mods** page, experimental, off by
default). You see no difference in the game: it is there for people who want to read or change how it works. It takes 1.3 to
1.9 ms more processor time for each frame on an Apple Silicon Mac (measured with 0.6.1 and its interrupt repair), of the 20 ms there are. The options that
change the gravity, the race, the unlocked characters or the camera work with it on or off.

**What you gain from it.**

- **As a player:** nothing you can see today. The picture, the sound and the speed of the game are the same with the option off or on.
- **As a modder:** a rule of the game is readable C with names (`mods/plugins/mmr_decomp_core.c`, `symbols.toml`) instead of MIPS
  instructions. You change it by editing that C and [building from source](#building-from-source); your version runs while
  *Game functions in C* is on. The test of each function (`tools/tests/`) runs it beside the original on the same inputs.

The names live in
`symbols.toml`; the write-ups per system live in `docs/agent/decomp/` (race states, racer
physics and locomotion, AI, collisions, camera, HUD, power-ups, menus, memory card,
drawing, models, animation, sound, circuit objects, save data). Start with
[`docs/agent/README.md`](docs/agent/README.md); the current numbers are in
[`docs/agent/STATUS.md`](docs/agent/STATUS.md).

**What can be changed, and where.**
[`docs/agent/decomp/reforged-hooks.md`](docs/agent/decomp/reforged-hooks.md) indexes every
mod-relevant address (display, camera, gameplay tuning, AI, unlocks and cheats, circuits,
characters, sound, save layout, renderer hook points), each marked as checked in game,
read in the code, or a guess.

**Mods** (launcher, **Mods** page; all off by default):

| Group | Mod | Options | Checked in game |
|---|---|---|---|
| Race | Race Tuning | top speed, acceleration and steering, computer speed, computer catch-up on/off | demo race, by measurement |
| Physics | Gravity | 10-300 % | gravity steps replaced; feel not judged yet |
| Camera | Chase Camera (one player), experimental | distance, height | one circuit (HEART BYPASS) |
| Unlocks | All Characters, All Bonus Circuits | | yes (all 12 characters, bonus circuit cells) |
| Cheats | Infinite Lives (Player 1), Unlock All Secret Options | lives | not recorded |
| Visual | Widescreen, experimental | aspect ratio | yes (edges of the picture compared on all 41 circuits, macOS) |
| Visual | DualPass HD textures (from your disc) | second pass on/off | yes (all 41 circuits counted on macOS; demo races at full speed) |
| Decompilation | Game functions in C, experimental | | yes (1467 of 1681 functions seen running, races and menus, macOS) |

The game-specific mods are trusted static plugins in `mods/plugins/` with their packages in
`mods/preloaded/packages/`. Most replace one game function through
`mod_function_entry_funcs` in `game.toml`
([`docs/agent/workflows/decompilation.md`](docs/agent/workflows/decompilation.md)).
Changing that list needs a regenerate and a rebuild; old save states then stop working.

**Data mods.** `tools/reforged/make_mod.py` edits circuit files on a copy of the disc
(race settings, camera zones, added blocks, model scale and palettes)
([`docs/agent/workflows/modding.md`](docs/agent/workflows/modding.md)).

**Tests.** `python3 -m unittest discover -s tools/tests -p 'test_*.py'` (needs your disc
in `disc/`).

<!-- retcomm-readme-launcher -->
## Retro Launcher

You can run this title **standalone** (download the release zip, point it at
your disc; the first start generates and builds the game locally), or manage installs, updates, and disc/BIOS wiring with
**[Retro Launcher](https://github.com/RetroPortingToolKit/Retro-Launcher)** —
the Retro Compilation Manager hub for self-compiling recomps.

[Downloads](https://github.com/RetroPortingToolKit/Retro-Launcher/releases) ·
[Full README & features](https://github.com/RetroPortingToolKit/Retro-Launcher#readme)

<p align="center">
  <img src="https://raw.githubusercontent.com/RetroPortingToolKit/Retro-Launcher/main/docs/screenshots/hub-and-game-launcher.png" alt="Retro hub with a background build, next to a title’s recomp-ui launcher" width="720">
</p>

<p align="center">
  <img src="https://raw.githubusercontent.com/RetroPortingToolKit/Retro-Launcher/main/docs/screenshots/queue-and-background-build.png" alt="Background cmake build with titles queued" width="720">
</p>

Retro checks for updates, installs the prebuilt release zips, and automates
BIOS/ROM/save plumbing so you are not stuck repeating each game’s first run by hand.
<!-- /retcomm-readme-launcher -->

## Building from source

The project uses the New Project Layout; see
`psxrecomp/docs/GAME_PROJECT_SETUP.md` for the full flow.

```bash
git submodule update --init --recursive
./psxrecomp/tools/ci/build_emitters.sh
python3 psxrecomp/psxrecomp_cli.py generate \
  --config game.toml --project-root . --disc disc/<your>.cue
python3 psxrecomp/psxrecomp_cli.py rebuild \
  --config game.toml --project-root . --build-dir build-release --no-pgo
```

- `generated/` stays local (gitignored): never commit it.
- `rebuild` configures, builds and stages `overlay_toolchain/` beside the runtime,
  so streamed overlays can be compiled to native shards. A bare `cmake` build
  skips that stage and leaves every overlay gap interpreted.

### macOS

Players can use the macOS self-compile kit ([Play in four steps](#play-in-four-steps)). The
developer flow above also builds and runs natively on Apple Silicon. Tested on an
Apple M1, macOS 26.2, Apple clang 17, Homebrew CMake 4.3 and Ninja 1.13:
boot, menus, races, Vs, FMVs, sound, memory card save and load, and netplay
between two instances on one Mac. Races hold 25 fps; rendering is OpenGL 4.1
on Metal.

```bash
xcode-select --install          # Apple clang
brew install cmake ninja
```

Then run the commands above and start the game with
`./build-release/Micro_Maniacs__Recompiled --game game.toml --disc disc/<your>.cue`.

**Controllers.** A wired Xbox Series controller (USB) is not reported through
Apple's GameController framework, so SDL sees no joystick. Start the game with
SDL's IOKit backend instead:

```bash
SDL_JOYSTICK_MFI=0 ./build-release/Micro_Maniacs__Recompiled --game game.toml --disc disc/<your>.cue
```

Player 1 defaults to the keyboard; to use the pad, set it in
`build-release/settings.toml`:

```toml
[controller]
p1_device = "auto"
```

## Releasing

### Official optimized releases (Windows, Linux)

They use the maintained shared builder with the title disc available. Commit the
desired `VERSION`, source and framework pins, then run:

```bash
scripts/package_release.sh --channel public
# --channel playtest for a non-public package; --platform selects Windows/Linux.
```

On Windows PowerShell: `psxrecomp/tools/package_title_release.ps1 --channel public`.

- The generated `packaging/release.toml` and player instructions define the
  title payload.
- The shared builder owns regeneration, qualified build defaults, fresh private
  PGO boot training on supported native toolchains, staging and verification.
  Boot training is a build step, not gameplay qualification or a performance claim.
- See `psxrecomp/docs/RELEASING_A_TITLE.md`.

### Self-compile kits

Built by the *Setup kit* workflow (`.github/workflows/setup-kit.yml`): pushing a
tag `vX.Y.Z` builds the Linux, Windows and macOS kits and attaches them to that
release. Local packaging: `scripts/package_setup_kit.sh [linux-x64|windows-x64|macos-arm64]`
(on macOS, run it with bash 4+). On Linux,
`scripts/build_kit_local.sh windows-x64|linux-x64` builds those kits locally (MinGW-w64 / podman) into `dist/`.

### Prebuilt packages

`scripts/package_prebuilt_release.sh` (from the project scaffold) packages a build
made from committed `generated/` C, without PGO training. This repository does not
commit `generated/`, so there is no disc-less prebuilt or CI release path.

### Studio

Studio's current Export action still uses the old prebuilt argument contract.
Use the shared command above for optimized releases until Studio adopts the
recipe/channel interface. Its packager detection and `packaging/` warning also
need that adoption; the generated recipe is maintained configuration, not a
forked packager.

## Repository layout

| Path | Contents |
|---|---|
| `game.toml`, `seeds/`, `aot/`, `mods/` | Title configuration, seeds, AOT profile, mods |
| `symbols.toml` | Progressive symbol map |
| `psxrecomp/`, `recomp-ui/` | Framework submodules |
| `scripts/` | Release and kit packaging |
| `tools/` | Helper scripts; `tools/re/` reverse-engineering tools, `tools/reforged/` data mods, `tools/tests/`; `tools/mmtrack/` and `tools/blender/` track editor ([guide](docs/track-editor.md)) |
| `docs/agent/` | Decompilation notes, workflows, file formats (Reforged branch) |
| `patches/psxrecomp/` | Framework changes not upstream yet (optional) |
| `assets/` | App icon, logo (`assets/logo/`) |

### Symbols

`symbols.toml` → `python3 tools/sync_symbols.py` → `psx_symbols.h` (`PSX_FN_*`).
See `psxrecomp/docs/SYMBOLS.md`.

### Framework pins

- Submodule gitlinks (`psxrecomp`, optional `recomp-ui`, nested `recomp-net`)
  are authoritative.
- `framework_pins.txt` is an optional scaffold snapshot; release CI logs SHAs
  with `record_pins.sh` but builds whatever the gitlinks resolve to.
- Bump submodules deliberately: do not float on `main`/`master` in release CI.

### Icon and box art

- Logo and app icon: original artwork made for this project (chip with a tiny
  racer on a track), not taken from the game. Sources in `assets/logo/`
  (`icon.svg`, `banner.svg`, `social.svg`; text converted to paths).
- The app icon `assets/psxrecomp.ico` / `.png` / `.svg` is rendered from
  `icon.svg`. Windows builds embed it via `APP_ICON`; Linux uses the PNG as
  window and desktop icon.
- `assets/logo/social-preview.png` is meant for GitHub's social preview
  (Settings → General).
- Optional box art under `launcher_assets/img/` may come from
  [libretro-thumbnails](https://github.com/libretro-thumbnails/libretro-thumbnails)
  (`Named_Boxarts`); see `BOXART_SOURCE.txt` when present.

## Credits

Micro Maniacs Recompiled was started by [Taktloss](https://github.com/Taktloss), who built the
original port, [Taktloss/MicroManRecomp](https://github.com/Taktloss/MicroManRecomp): the
recompilation setup, online multiplayer, the release kits and the first mods. This repository
continues that work. Thank you, Taktloss, for the original port.

The framework is [psxrecomp](https://github.com/RetroPortingToolKit/psxrecomp) and the launcher
interface [recomp-ui](https://github.com/RetroPortingToolKit/recomp-ui), both by RetroPortingToolKit.
[rages4calm](https://github.com/rages4calm) corrected, in our copy of the engine, HD pictures that stayed on screen over a later draw.

## License

The work added in this repository by BenGlut is licensed under the
[PolyForm Noncommercial License 1.0.0](https://polyformproject.org/licenses/noncommercial/1.0.0)
(see [LICENSE](LICENSE)), the same license as the [psxrecomp](https://github.com/RetroPortingToolKit/psxrecomp)
framework it builds on. You may use, modify and share it for any noncommercial purpose; selling it
or using it commercially is not allowed. The license covers only that work:
it grants no rights to the original game, its assets or its trademarks. The parts that come from
[Taktloss/MicroManRecomp](https://github.com/Taktloss/MicroManRecomp) remain the work of Taktloss.

## Legal

- You must own the original game.
- Disc images under `disc/` are gitignored and must never be committed.
- Retail BIOS dumps are not redistributed and no C derived from one may be
  committed; releases run on the bundled MIT OpenBIOS.
- `generated/` (the recompiled game C) is **not** committed: it is derived from
  the copyrighted disc. This repository holds only configuration (game.toml,
  seeds, AOT profile, mods) and the framework. On first start the setup wizard
  asks for your own disc, generates the game C locally and rebuilds; developers
  run `psxrecomp_cli.py generate` themselves.
- This is a fan project, not affiliated with or endorsed by Codemasters.
  Micro Maniacs is a trademark of its respective owner.

<!-- retcomm-readme-raid -->
---

<p align="center">
  <sub><b>R.A.I.D. — Retro AI Development</b> · a Discord for AI-assisted retro reverse-engineering, decomp &amp; recomp</sub>
</p>

<p align="center">
  <a href="https://discord.gg/Ad9BwSzctP"><img src=".github/raid-discord.png" alt="Join the Retro AI Development (R.A.I.D.) Discord" width="200"></a>
</p>
<!-- /retcomm-readme-raid -->
