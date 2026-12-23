# CLAUDE.md – Micro Maniacs Recomp

## At the start of every session
1. Read PLAN.md (goal, phases, rules)
2. Read NOTES.md (current state, open questions)
3. Continue with the current phase and say briefly where we stand
4. When behaviour changes: go through TESTS.md

## Environment
- Operating system: Linux, Nobara (Fedora-based) – packages with dnf, not apt
- GPU: AMD Radeon RX 9070 XT (Mesa radeonsi, according to the runtime log), 175 Hz panel, 32 GB RAM
- Reference emulator for comparison: DuckStation
- Debuggers: PCSX-Redux (native, can be automated through Lua / GDB server –
  use it first), no$psx (through Wine, only by hand by me)
- Disc image: [~/dumps/Micro Maniacs(Europe)(En,Fr,De,Es,It)/Micro Maniacs (Europe) (En,Fr,De,Es,It).cue] – serial number: [SLES-01921]

## Project structure
- psxrecomp/ and recomp-ui/ are submodules (framework). Their own
  CLAUDE.md applies there as well and is followed.
- Game code (game.toml, seeds, CMake, mods) lives in the root directory.
- docs/reference/ holds helper material: psx-spx, cheat codes,
  screenshots/videos of the original, manual.

## Fixed rules
- NEVER edit generated code by hand. Fix the cause in the recompiler or in
  game.toml/seeds and generate again.
- No changes to psxrecomp/ or recomp-ui/ without my consent.
  Framework changes only generic, never game-specific.
- Never commit game data, BIOS dumps, disc images or overlay_captures.json.
  Check .gitignore and git status before every commit.
- Do not guess: write uncertain assumptions into NOTES.md under "Open questions".
  Check errors against DuckStation / the Beetle oracle.
- After every phase: status report, then wait for my OK.

## Netplay principle
- Purely visual settings: each player may choose freely.
- Everything that touches game logic, timing or the visible area in Vs mode:
  force it to be identical for all players in netplay.

## Communication
- Everything written in the project (code, messages, docs, notes) is in English.
- Short status reports: what was done, what was checked, what is open.
