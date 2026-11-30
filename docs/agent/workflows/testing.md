# Testing

## Unit tests (run after every change to tools/)

```bash
python3 -m unittest discover -s tools/tests -v
```

- `test_synthetic.py`: a circuit built in memory (one ground block, tables); reader, floor
  lookup, problem detection, box-add (with and without collision), block-move,
  camera-zones, colour swap, MUNG round trip and slack. No game data needed.
- `test_disc.py`: needs the data track (`disc/*Track 1*.bin` or `MM_TRACK1`), skipped
  otherwise. Every MUNG file rebuilds byte-identical; all 41 circuits pass
  `track_problems` (blocks, grid, floor bytes, collision trees); floor under the racing
  line; camera zone ranges; every character loads; every make_mod edit builds a same-size
  package with a correct manifest and a consistent circuit; `--grow` moves a grown circuit
  and the patched disc reads back right (and growth is refused without the flag).
- `make_mod.py` itself refuses to write an edited circuit that fails `track_problems`.

## In-game tests (headless, on a test copy)

```bash
python3 tools/re/testgame.py copy ~/mm-test            # once (about 1 GB)
python3 tools/reforged/make_mod.py --track1 "disc/... (Track 1).bin" \
    --file /MANIACS/TRACK/GREENHOU.GT --edit box-add --at 16900 19650 --size 500 600 200 \
    --id reforged.test.box --build ~/mm-test/build-release
python3 tools/re/testgame.py enable ~/mm-test reforged.test.box
python3 tools/re/testgame.py race ~/mm-test out/box --shots 30 --step 0.7 --delay 12
python3 tools/re/testgame.py reset ~/mm-test           # always restore the stock state
python3 tools/re/testgame.py tile out/cmp.png out/box_4.png out/box_22.png
```

- The idle demo race is Straight n Marrow (`TRACK/GREENHOU.GT`) and loads `DATA/RUN.GC`,
  so circuit and runner edits show without driving the menus.
- Start line: marker at (15941, 19914, z -4096), racers drive towards +x; on screen +x is
  up-left. The countdown camera is the same every run: compare there. After "GO" the AI
  differs per run.
- `--delay 12 --step 0.7 --shots 30` covers the countdown and the first seconds.
- Look at every image you claim something about; keep proof images in
  `console/screenshots/reforged/` (local only).

## What counts as proven

A visible difference against an unchanged run (or a RAM read that shows the edited bytes
in use), on the real runtime. Everything else is "probable".
