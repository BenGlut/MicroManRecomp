#!/usr/bin/env bash
# Self-compile kit (setup host, no game code) for Micro Maniacs Recompiled.
# The zip holds the runtime setup host, the framework sources/emitters and
# OpenBIOS; the player's first start generates the game C from their own disc
# and builds it locally. Nothing disc-derived is packaged.
# Usage (repo root, fresh clone with submodules, no generated/):
#   scripts/package_setup_kit.sh [linux-x64|windows-x64|macos-arm64]
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "${ROOT}"
ARTIFACT="${1:-linux-x64}"
if [[ -d generated ]]; then
  echo "error: generated/ exists; package the kit from a clean checkout" >&2
  exit 1
fi
host_cmake_args=()
if [[ "$(uname -s)" == Darwin ]]; then
  # The framework packaging scripts need bash 4+; macOS ships bash 3.2.
  if (( BASH_VERSINFO[0] < 4 )); then
    echo "error: bash 4+ needed (macOS ships 3.2): brew install bash, then run" >&2
    echo "  \"\$(brew --prefix)/bin/bash\" $0 $*" >&2
    exit 1
  fi
  # The kit must start on a Mac without Homebrew: link SDL3 in from the
  # pinned source, and leave out the optional Homebrew OpenSSL (a portable
  # SHA-256 is used instead) and FreeType/HarfBuzz (colour emoji only).
  export MACOSX_DEPLOYMENT_TARGET="${MACOSX_DEPLOYMENT_TARGET:-13.0}"
  host_cmake_args+=(
    -DCMAKE_OSX_DEPLOYMENT_TARGET="${MACOSX_DEPLOYMENT_TARGET}"
    -DCMAKE_DISABLE_FIND_PACKAGE_SDL3=ON
    -DCMAKE_DISABLE_FIND_PACKAGE_OpenSSL=ON
    -DCMAKE_DISABLE_FIND_PACKAGE_Freetype=ON
  )
fi
# SKIP_BUILD=1: package an existing build-recompiler/ + build-ci/ (CI builds
# them in its own steps, e.g. llvm-mingw emitters on Windows).
if [[ "${SKIP_BUILD:-0}" != 1 ]]; then
  psxrecomp/tools/ci/build_emitters.sh --build-dir build-recompiler
  cmake -S . -B build-ci -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DPSX_SETUP_WIZARD=ON -DPSXRECOMP_FORCE_SETUP_HOST=ON -DPSX_SDL_BACKEND=SDL3 \
    ${host_cmake_args[@]+"${host_cmake_args[@]}"}
  cmake --build build-ci
fi
if [[ "$(uname -s)" == Darwin ]]; then
  # Refuse a kit that would only start where Homebrew libraries are installed.
  if otool -L build-ci/Micro_Maniacs__Recompiled build-recompiler/psxrecomp-game \
       build-recompiler/psxrecomp-bios 2>/dev/null | grep -E '/opt/homebrew/|/usr/local/'; then
    echo "error: the kit links Homebrew libraries (listed above)" >&2
    exit 1
  fi
fi
args=()
for f in CMakeLists.txt game.toml game_options.toml VERSION LICENSE codegen_setup.c \
         codegen_setup.h psx_symbols.h symbols.toml catalog_identity.json \
         disc_probe.json README.md .recomp.json assets/psxrecomp.ico \
         assets/psxrecomp.png; do
  args+=(--project-file "$f")
done
# tools/assets makes the HD texture pack from the player's disc (mmr_hdpack.py); it reads the files with the two modules above it.
for d in seeds aot tools/assets; do args+=(--project-dir "$d"); done
for f in tools/mung.py tools/mm_model.py; do args+=(--project-file "$f"); done
MMR_RELEASE_VERSION="$(cat VERSION)" psxrecomp/tools/package_setup_host.sh \
  --build-dir build-ci --artifact "${ARTIFACT}" \
  --zip-prefix MicroManiacsRecomp --exe-name Micro_Maniacs__Recompiled \
  --display-name "Micro Maniacs Recompiled" \
  --recompiler-build build-recompiler --version-env MMR_RELEASE_VERSION \
  --exclude-dev-mods \
  --disc-hint "your legally owned Micro Maniacs (Europe) disc, SLES-01921, CUE/BIN" \
  "${args[@]}"

# The framework base tracks two MSYS2-built emitters (overlay_toolchain/psxrecomp-game.exe, psxrecomp-bios.exe) without
# their libstdc++ / libgcc DLLs. Nothing in the kit uses them: rebuild stages the overlay toolchain from the static
# emitters in psxrecomp/recompiler/build. Drop them from the zip (Python, because the Windows runner has no zip tool).
PY="$(command -v python3 || command -v python)"
for Z in dist/*.zip; do
  "${PY}" - "${Z}" <<'PYEOF'
import sys, os, re, zipfile, shutil
z = sys.argv[1]; drop = re.compile(r'^psxrecomp/overlay_toolchain/psxrecomp-(game|bios)\.exe$')
with zipfile.ZipFile(z) as src:
    names = [i for i in src.infolist() if drop.match(i.filename)]
    if not names: sys.exit(0)
    with zipfile.ZipFile(z + '.tmp', 'w', zipfile.ZIP_DEFLATED) as dst:
        for i in src.infolist():
            if not drop.match(i.filename): dst.writestr(i, src.read(i.filename))
os.replace(z + '.tmp', z)
print('removed from %s: %s' % (z, ', '.join(i.filename for i in names)))
PYEOF
done

# No memory card and no save state in a kit: the framework's own tests carry some. Test sources stay, the runtime SDK needs them.
for Z in dist/*.zip; do "${PY}" tools/strip_setup_test_data.py "${Z}"; done
