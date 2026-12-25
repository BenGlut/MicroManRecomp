# psxrecomp on the official framework

This branch pins the `psxrecomp` submodule to
[BenGlut/psxrecomp `micro-maniacs-official`](https://github.com/BenGlut/psxrecomp/tree/micro-maniacs-official):
the official [RetroPortingToolKit/psxrecomp](https://github.com/RetroPortingToolKit/psxrecomp)
`master` plus the commits below. When the framework has them all, the submodule goes back to
the official repository.

| Commit on the branch | Why | Status |
|---|---|---|
| Register the audited region cache and debug transport tool tests with ctest | `master` does not configure without it (`check_test_registration.cmake`) | RetroPortingToolKit/psxrecomp#1068 |
| cdrom: answer a command only after the controller's latency | the controller answered a command at the register write; Beetle keeps it busy ~22k cycles (Micro Machines V3 loaded its front end one sector late) | RetroPortingToolKit/psxrecomp#1070 |
| package_setup_host: stage default title files, keep vendored generated/ headers | the self-compile kit failed: the packager refused references into `generated/` (written by the player's first start) and dropped vendored `generated/` headers | RetroPortingToolKit/psxrecomp#1086 |
| launcher: hide Smooth motion, and remove its method row | the options do nothing since the framework retired its frame generation | this branch; `master` has both changes |
| runtime: a fallback HD texture pack behind the player's own | the DualPass HD pack made on the player's computer must not replace a pack that the player chose | this branch only, shared with MicroMachinesV3Recomp |
| runtime: numeric texture names in replacements/ load, and an empty pack says so | goes with the commit above | this branch only, shared with MicroMachinesV3Recomp |

The old patch `0001-cdrom-start-a-queued-command-after-the-ack.patch` (intro-movie freeze with
two multitaps) is not needed: `master` picks up a held command after the ack (issue #873).

## Not on the official framework yet

These came from [Taktloss/psxrecomp `micro-maniacs`](https://github.com/Taktloss/psxrecomp/tree/micro-maniacs)
and do not apply to `master` as they are. Until each one is rewritten for `master` and merged
there, this branch runs without it.

| Fork commit | What is missing here |
|---|---|
| `de784845` Add FSR 1 upscaling and `[widescreen.cull] sxy_read_sites` | `[widescreen.cull]` in `game.toml` is ignored (no error): the widescreen mod does not fill the revealed edges of the track; no FSR 1 filter |
| `531e47b3` `[video] offer_frame_generation` | the framework retired its frame generation: the option does nothing, and the launcher no longer shows it (0.3.0 still did) |
| `b70c538b` cdrom: distance-based seek time (Beetle CalcSeekTime) | relocated ReadN/ReadS seek in a fixed time |
| `5fbfb0ac` netplay: enforce identical BIOS boot plan | no boot-plan check between peers |
| `de869762` sio: DualShock config replies match Beetle | `master` has its own config-mode replies; to compare |
| `46ae0977` Linux/macOS portable toolchain fallback | `master` has its own fallback; to compare |
| `eea891a2` package_setup_host: default title files | to compare with `master` packaging |
