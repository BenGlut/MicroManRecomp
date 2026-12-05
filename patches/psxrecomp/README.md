# psxrecomp patches not upstream yet

This branch pins the `psxrecomp` submodule to the public `micro-maniacs` branch of
[Taktloss/psxrecomp](https://github.com/Taktloss/psxrecomp/tree/micro-maniacs). Framework
changes that are not there yet are kept here as patches.

| Patch | What it does | Status |
|---|---|---|
| `0001-cdrom-start-a-queued-command-after-the-ack.patch` | A CD command queued behind an unacknowledged INT starts 2000 cycles after the ack instead of inside it. Fixes the intro-movie freeze with two multitaps (8-player build, `-DMM_MAX_PLAYERS=8`); 5-player builds are unchanged. | sent as Taktloss/psxrecomp#2; RetroPortingToolKit/psxrecomp master has its own equivalent (bb487397) |

Apply with `git -C psxrecomp am ../patches/psxrecomp/<patch>`. The 8-player build also needs
`players = 8` in `build-8p/game.toml` (the build copies `game.toml`, which says 5).
