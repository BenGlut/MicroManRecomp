# Linux startup validation — 2 January 2027

The public v0.10.0 Linux kit compiled and started on Ubuntu 24.04.5 x86_64 with the European PAL disc (SLES-01921).

## Kit identity

- Release: [v0.10.0](https://github.com/BenGlut/MicroManRecomp/releases/tag/v0.10.0).
- Archive: `MicroManiacsRecomp-0.10.0-linux-x64.zip`, 60,760,062 bytes.
- SHA-256: `cf5ae31f0faa472c1cf866dc523367dc327c590714bb964a88b13b6aeb186dd0`.
- The archive matched the public release asset digest; its bytes were unchanged.
- Tested program: `Micro_Maniacs__Recompiled`.

## Result

The documented Linux dependencies and setup libraries passed their checks. **Generate & rebuild** completed the build after 615 seconds and relaunched the game automatically. The game reached frame counter 6214, compiled six code files during execution, and the test exited with status 0. Two actual intro captures were visually checked, including the laboratory scene.

The earlier trial clicked above **Generate & rebuild**. Checking the actual button location in this kit and correcting the click was sufficient. The game, engine, kit and disc were unchanged.

## Limits

This establishes compilation and startup only. Interactive play, frame rate, sound, HD textures, saves and settings were not tested on Linux. No new release or runtime change was needed.
