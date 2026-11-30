# Finding things in the game code

The recompiled C (`generated/*.c`) only annotates loads and stores with the original MIPS
word (`/* 0x8002787C: 0x8E0300B8 */` = `lw v1,184(s0)`); control flow is unreadable there.
Read the original MIPS with `tools/re/mips.py` instead.

## Tools

```bash
python3 tools/re/mips.py dis 0x80086990 120     # disassemble (EXE or GAME.BIN by address)
python3 tools/re/mips.py calls 0x800278AC       # callers (jal)
python3 tools/re/mips.py refs 0x80065050        # lui+offset accesses to a global
python3 tools/re/mips.py loads 0xAC --op lw     # every lw x,0xAC(y): find users of a struct field
python3 tools/re/mips.py word 0x8001ADA0 16     # data tables in the code
python3 tools/re/testgame.py race ~/mm-test out/r --shots 1 --ram   # RAM dump during a race
```

Memory map: EXE text from its header (+0x18, data at file 0x800), GAME.BIN (race overlay)
loaded whole at 0x80084B40 during races, PRERACE/RESULTS at 0x800C1B60
(`aot/overlays.json`). Library calls seen everywhere: 0x8001A7C0 transforms a point by a
MATRIX (checked). Probable from their use, not checked one by one: 0x80019CC0 fixed-point
multiply, 0x80049D54 normalise, 0x80049EC8 atan2, 0x80019D20 sqrt, 0x8001A520 cross
product, 0x8001A60C / 0x8001A6A0 vector ops. `cop2` = GTE.

## Method that worked (in this order)

1. **Shape of the data first**: count records, look for offsets that point inside the file,
   relative to what (record, table, block start). Validate a guess on every file.
2. **Find the loader**: search code that reads a header field (`mips.py loads 0xB8`), then
   the loader turns offsets into pointers: that tells which fields are offsets and from
   where.
3. **Find a consumer**: once a pointer lands in a RAM global, `mips.py refs` on the global
   gives every user. Registration functions (store pointer + count) sit next to their
   getters (e.g. 0x80029224 ... 0x800296DC).
4. **Confirm in RAM**: dump RAM during the demo race, search the chunk's bytes, then search
   for pointers to that address (gives the global). See CODEMAP.md for known globals.
5. **Confirm in game**: change the field with a mod and compare screenshots at the start
   countdown (testing.md).

## Debug server (runtime, `PSX_DEBUG_SERVER=1`, `--debug-port N`, JSON lines over TCP)

Used: `ping`, `turbo enabled=1`, `press buttons=8 (Start) / 16384 (Cross) frames=4`,
`screenshot_file path=` (absolute path), `read_ram addr="0x..." len<=65536` (hex),
`quit`. Also exists: `disasm`, `frame`, `perf`, `cd_read_log`, `fmv_state`, rtrace (MMIO
only), `PSX_RECORD_FRAME` + `PSX_READ_WATCH=lo,hi` (records reads of a RAM range during one
frame, without the reading PC: not enough to find a walker).

## Pitfalls met

- A field may be relative to the table, the record, the block, or the first list
  (the BSP polygons are word offsets from the first polygon list).
- Two data copies per .GT (entries 0 and 1): edit both.
- "Planes" in the BSP are polygon edges picked by flag bits, not polygon planes.
- Records reached from a tree root differ from "count" records (the count covers both
  trees); walk from the root.
- The demo race (idle at the main menu) is GREENHOU with random racers: loading time
  varies, wait for RAM 0x80065050 != 0 before capturing.
