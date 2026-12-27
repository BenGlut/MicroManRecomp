cmake_minimum_required(VERSION 3.20)
set(PSXRECOMP_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/psxrecomp" CACHE PATH
    "Path to psxrecomp")
if(NOT EXISTS "${PSXRECOMP_ROOT}/runtime/runtime.cmake")
    message(FATAL_ERROR
        "PSXRecomp runtime is missing: ${PSXRECOMP_ROOT}/runtime/runtime.cmake\n"
        "This project expects the psxrecomp framework checkout at ${PSXRECOMP_ROOT}.\n"
        "Run: git submodule update --init --recursive\n"
        "If psxrecomp/ is not a submodule, set -DPSXRECOMP_ROOT=<path-to-psxrecomp>.")
endif()

project(Micro_Maniacs_Recomp LANGUAGES C CXX)

# --- Opt-in product surfaces (OFF by default in the framework) -------------
# Scaffold prompts / flags fill these. Without recomp-ui, PSX_RECOMP_UI is OFF.
# The wizard (WIZARD_CMAKE_BLOCK / ENABLE_SETUP_WIZARD) is the first-run disc
# picker. MicroManRecomp commits no game C (it is derived from the copyrighted
# disc): without generated/ this builds the setup host, which asks for the
# player's own disc, generates the game C locally and rebuilds.
# recomp-ui submodule present (PSX_RECOMP_UI defaults ON).
if(EXISTS "${PSXRECOMP_ROOT}/lib/recomp-net/CMakeLists.txt")
    set(PSX_NETPLAY ON CACHE BOOL
        "Link recomp-net delay-sync (opt-in; needs recomp-net)" FORCE)
endif()
set(PSX_SETUP_WIZARD ON CACHE BOOL
    "Advertise first-run setup wizard + Generate & rebuild in recomp-ui" FORCE)
# The launcher shows a progress view while mods prepare their content. Our only
# preparer, mmr_hd_textures.cpp, uses no UI, GL or main-thread service.
set(PSX_LAUNCHER_MOD_COMMIT_WORKER_SAFE ON CACHE BOOL
    "Run mod preparation on the launcher's worker, with progress" FORCE)
include("${PSXRECOMP_ROOT}/runtime/runtime.cmake")

# A program for players leaves out the engine's diagnostic recorders: they read the
# video memory back at each field and fill up to 600 MB of memory little by little.
# Set after runtime.cmake, whose release mode wants every BIOS translated already,
# which a setup kit cannot have. For development: -DPSX_BUILD_MODE=quick.
if(NOT PSX_BUILD_MODE AND NOT PSX_DEBUG_TOOLS)
    set(PSX_BUILD_MODE release)
endif()

# This project's own mod catalog. The FRAMEWORK stages it -- together with its
# builtin psx.* packages -- into <exe-dir>/mods/bundled, and refuses to
# configure if a catalog exists here but is not declared. Shared Internal
# Resolution is included even with a builtin allowlist, enabled at 4x on fresh
# profiles, with 1x..32x choices; do not supply a title-local copy of that id.
# Never copy the catalog by hand: five titles did, and framework 4cc04be3's rename of the staged
# directory broke all five silently (bead beads-eio.3.101).
set(PSX_PRELOADED_MODS "${CMAKE_CURRENT_SOURCE_DIR}/mods/preloaded")
if(NOT IS_DIRECTORY "${PSX_PRELOADED_MODS}")
    set(PSX_PRELOADED_MODS "NONE")
endif()

# Local experiment: player count overridable per build dir (-DMM_MAX_PLAYERS=8).
set(MM_MAX_PLAYERS 8 CACHE STRING "Players the runtime can host (5 = one multitap, 8 = two)")
psxrecomp_add_game_runtime(psx-runtime
    PRELOADED_MODS_DIR "${PSX_PRELOADED_MODS}"
    ENABLE_NETPLAY_IF_PRESENT
    NETPLAY_LOBBY_URL "ws://netplay.retcomm.net:8765"
    ENABLE_SETUP_WIZARD
    TCP_DEBUG_RELEASE   # opens no port by itself: only PSX_DEBUG_SERVER=1 or the TCP Debug Server mod, for the tests of a kit
    WINDOW_TITLE "Micro Maniacs  Recompiled"
    DEFAULT_GAME_CONFIG_PATH "game.toml"
    MAX_PLAYERS ${MM_MAX_PLAYERS}
    # LAUNCHER_BOXART "${CMAKE_CURRENT_SOURCE_DIR}/launcher_assets/img/boxart.tga"
    APP_ICON "${CMAKE_CURRENT_SOURCE_DIR}/assets/psxrecomp.ico"
    # Game C from the player's own disc (psxrecomp_cli.py generate / setup
    # wizard); gitignored. Never configure with -DPSXRECOMP_REQUIRE_GAME_C=ON
    # for a fresh checkout: without game C it must build the setup host.
    # AOT overlay shard from aot/overlays.json (static_output); psxrecomp_cli.py
    # generate writes it from the original disc. See docs/AOT_SHARDING.md.
    # Must stay before CODEGEN_SETUP_SOURCES (multi-value; would swallow it).
    GAME_OVERLAY_STATIC_C "${CMAKE_CURRENT_SOURCE_DIR}/generated/overlays_static.c"
    GEN_MARKER "generated/SLES_019.21_dispatch.c"
    GEN_FULL_GLOB "generated/SLES_019.21_full_*.c"
    CODEGEN_SETUP_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/codegen_setup.c"
)

# Title-owned trusted plugins (statically linked; activated only through the
# packages in mods/preloaded, or by mmtrack packages). Game logic cheats:
# mmr.cheats; own-view widescreen: mmr.widescreen; circuits larger than the
# original file: mmr.track.<name> (tools/mmtrack pack).
target_sources(psx-runtime PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/mods/plugins/mmr_cheats.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/mods/plugins/mmr_tracks.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/mods/plugins/mmr_ram8.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/mods/plugins/mmr_widescreen.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/mods/plugins/mmr_unlocks.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/mods/plugins/mmr_tuning.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/mods/plugins/mmr_camera.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/mods/plugins/mmr_race.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/mods/plugins/mmr_hd_areas.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/mods/plugins/mmr_hd_textures.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/mods/plugins/mmr_decomp_core.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/mods/plugins/mmr_decomp.c")
# DualPass HD textures made from the player's disc: mmr_hd_textures.cpp runs
# tools/assets/mmr_hdpack.py with the Python that builds the game.
find_package(Python3 COMPONENTS Interpreter)
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/mods/plugins/mmr_hd_textures.cpp" PROPERTIES
    COMPILE_DEFINITIONS "MMR_PYTHON=\"${Python3_EXECUTABLE}\";MMR_SOURCE_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}\"")

# Stage runtime configs next to the exe for direct build/ launches. Only copy
# files that exist — never fail POST_BUILD when game_options.toml is absent.
foreach(_PSX_RUNTIME_CONFIG game.toml game_options.toml)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${_PSX_RUNTIME_CONFIG}")
        add_custom_command(TARGET psx-runtime POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${CMAKE_CURRENT_SOURCE_DIR}/${_PSX_RUNTIME_CONFIG}"
                "$<TARGET_FILE_DIR:psx-runtime>/${_PSX_RUNTIME_CONFIG}"
            COMMENT "Staging ${_PSX_RUNTIME_CONFIG}"
            VERBATIM)
    endif()
endforeach()
