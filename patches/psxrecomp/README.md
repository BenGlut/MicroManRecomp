# psxrecomp on the common kit branch

Since 0.5.0 the `psxrecomp` submodule is pinned to
[BenGlut/psxrecomp `kit-common`](https://github.com/BenGlut/psxrecomp/tree/kit-common):
the official [RetroPortingToolKit/psxrecomp](https://github.com/RetroPortingToolKit/psxrecomp)
`master` of 2026-12-25 plus the same few commits for every game of this series.
`framework_pins.txt` names the exact commit.

| What the branch adds to `master` | Used here |
|---|---|
| The first-run setup host for kits that compile themselves on the player's computer | yes |
| One place for a kit's memory cards | yes |
| `sio`: a read command brings full multitap reports back after another command | yes: without it no player has any input |
| Portable toolchain fallback on Linux and macOS (by Taktloss) | yes |
| A fallback HD texture pack behind the player's own, also when the player's folder is refused | yes: DualPass HD textures |
| HD menu code of one game, behind `[video] hd_menu_profile` | no, off by default |

`recomp-ui` is pinned to upstream plus one commit, the build tools step of the setup window.

## What came back with this framework

- `[widescreen.cull] sxy_read_sites` in `game.toml` (RetroPortingToolKit/psxrecomp#1074). The
  frameworks of 0.2.0 to 0.4.0 did not know this key and ignored it without a message, so the 16:9
  picture lacked the circuit polygons that lie wholly beside the 4:3 picture.
- The function override table holds 4096 rows instead of 128, so every function of
  `mmr.decomp` runs.

- FSR 1 upscaling is upstream now (RetroPortingToolKit/psxrecomp#1082, `[video] upscaler`); it was
  `de784845` in the fork.

## Not on this framework

These came from [Taktloss/psxrecomp `micro-maniacs`](https://github.com/Taktloss/psxrecomp/tree/micro-maniacs):

| Fork commit | What is missing here |
|---|---|
| `531e47b3` `[video] offer_frame_generation` | the framework retired its frame generation |
| `b70c538b` cdrom: distance-based seek time (Beetle CalcSeekTime) | relocated ReadN/ReadS seek in a fixed time |
| `5fbfb0ac` netplay: enforce identical BIOS boot plan | no boot-plan check between peers |
| `de869762` sio: DualShock config replies match Beetle | `master` has its own config-mode replies |
