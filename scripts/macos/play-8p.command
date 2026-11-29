#!/bin/sh
# Micro Maniacs for up to 8 players (two multitaps), experimental build build-8p:
#   python3 psxrecomp/psxrecomp_cli.py rebuild --config game.toml --project-root . \
#     --build-dir build-8p --no-pgo --cmake-extra="-DMM_MAX_PLAYERS=8"
# PSX_MTAP_DUAL_AFTER=fmv keeps the second multitap unplugged until the intro video has
# ended or been skipped (with both taps from power-on the intro freezes).
# Controllers 1-4 = multitap 1 (1-A..1-D), 5-8 = multitap 2 (2-A..2-D); set
# multitap = true and p1_device..p8_device = "auto" in build-8p/settings.toml.
cd "$(dirname "$0")/../.." || exit 1
DISC="${DISC:-$(ls disc/*.cue 2>/dev/null | head -1)}"
[ -n "$DISC" ] || { echo "No .cue in disc/"; exit 1; }
PSX_MTAP_DUAL_AFTER=fmv SDL_JOYSTICK_MFI=0 exec ./build-8p/Micro_Maniacs__Recompiled \
  --no-launcher --game game8.toml --disc "$DISC"
