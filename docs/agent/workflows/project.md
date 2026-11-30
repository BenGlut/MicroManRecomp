# Project, branches, machines

## Paths and builds (owner's MacBook)

- Checkout: `~/Documents/MicroManRecomp` (`disc/` and `generated/` are game-derived: never
  commit). The disc dump also lives in `~/Downloads/Micro Maniacs (Europe) (EnFrDeEsIt)/`.
- Player build: `build-release` (do not enable test mods there). 8-player build: `build-8p`
  + `game8.toml`.
- Rebuild: `python3 psxrecomp/psxrecomp_cli.py rebuild --config game.toml --project-root .
  --build-dir build-release --no-pgo --no-toolchain-download`.
- Run: `./build-release/Micro_Maniacs__Recompiled --no-launcher --game game.toml --disc
  "disc/Micro Maniacs (Europe) (En,Fr,De,Es,It).cue"`. Pads on macOS need
  `SDL_JOYSTICK_MFI=0` and `p1_device = "auto"` in `build-release/settings.toml`.

## Branches

| Branch | Content |
|---|---|
| `master` | equal to upstream Taktloss/MicroManRecomp |
| `mac-8p` | local: 8-player option, earlier format tools |
| `reforged-sandbox` | this work (from mac-8p): tools, tests, docs. Local only |

Upstream PRs #1-#6 (Taktloss/MicroManRecomp, from BenGlut) were open on 2026-11-30.
Parity check: `console/check-upstream.sh` (local).

## Git identity

```bash
git -c user.name=BenGlut -c user.email=53098087+BenGlut@users.noreply.github.com commit ...
GH_TOKEN=$(gh auth token --user BenGlut) gh ...        # the active gh account is another one
```

No AI attribution anywhere. Push only with the owner's go-ahead.
