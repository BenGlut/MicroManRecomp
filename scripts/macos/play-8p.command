#!/bin/sh
# Micro Maniacs for up to 8 players (two multitaps), experimental build build-8p:
#   python3 psxrecomp/psxrecomp_cli.py rebuild --config game.toml --project-root . \
#     --build-dir build-8p --no-pgo --cmake-extra="-DMM_MAX_PLAYERS=8"
# PSX_MTAP_DUAL_AFTER=fmv keeps the second multitap unplugged until the intro video has
# ended or been skipped (with both taps from power-on the intro freezes).
# Controllers 1-4 = multitap 1 (1-A..1-D), 5-8 = multitap 2 (2-A..2-D).
# On each start, build-8p/settings.toml gets multitap = true and p1..p8_device = "auto"
# in [controller] unless those keys are already set (your own values are kept).
cd "$(dirname "$0")/../.." || exit 1
[ -x build-8p/Micro_Maniacs__Recompiled ] || { echo "Build build-8p first (see above)."; exit 1; }
DISC="${DISC:-$(ls disc/*.cue 2>/dev/null | head -1)}"
[ -n "$DISC" ] || { echo "No .cue in disc/"; exit 1; }
python3 - build-8p/settings.toml <<'PY'
import re, sys
path = sys.argv[1]
want = {"multitap": "true", **{f"p{i}_device": '"auto"' for i in range(1, 9)}}
try:
    lines = open(path).read().splitlines()
except FileNotFoundError:
    lines = []
start = next((i for i, l in enumerate(lines) if l.strip() == "[controller]"), None)
if start is None:
    if lines and lines[-1].strip():
        lines.append("")
    lines.append("[controller]")
    start = len(lines) - 1
end = next((i for i in range(start + 1, len(lines)) if lines[i].lstrip().startswith("[")), len(lines))
have = {m.group(1) for l in lines[start + 1:end] if (m := re.match(r"\s*([A-Za-z0-9_]+)\s*=", l))}
added = [f"{k} = {v}" for k, v in want.items() if k not in have]
if added:
    while end > start + 1 and not lines[end - 1].strip():
        end -= 1
    lines[end:end] = added
    open(path, "w").write("\n".join(lines) + "\n")
    print("settings.toml: added " + ", ".join(a.split(" =")[0] for a in added))
if any(re.match(r"\s*multitap\s*=\s*false", l) for l in lines[start + 1:end + len(added)]):
    print("settings.toml: multitap = false, so players 3-8 cannot join")
PY
PSX_MTAP_DUAL_AFTER=fmv SDL_JOYSTICK_MFI=0 exec ./build-8p/Micro_Maniacs__Recompiled \
  --no-launcher --game game8.toml --disc "$DISC"
