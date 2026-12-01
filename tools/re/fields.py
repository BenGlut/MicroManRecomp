#!/usr/bin/env python3
"""Which game function writes each field of a racer, and how the field moves over time.

  fields.py run <test-copy> out/fields --seconds 2        record (debug-tools build, see trace.py)
  fields.py summary out/fields.json [--slot 0] [--only-changing]

run enters the demo race as testgame.py does, arms the debug server's RAM-write trace
(wtrace_range, one entry per store with its function and pc) over the racer structures
(table at 0x800682C8, 0xDC4 bytes each), samples the structures with read_ram while the race
runs, then dumps the trace frame by frame. summary prints, per field (offset, store width):
the writing functions (names from symbols.toml), the number of writes, the value range and a
few samples, so a field's meaning can be guessed and then confirmed in the code.
Standard library only.
"""
import argparse
import bisect
import collections
import glob
import json
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import funcs  # noqa: E402
import testgame as tg  # noqa: E402
from trace import big  # noqa: E402

RACER_TABLE = 0x800682C8
RACER_SIZE = 0xDC4


def cmd_run(a):
    out = os.path.abspath(a.out)
    os.makedirs(os.path.dirname(out), exist_ok=True)
    env = dict(os.environ, PSX_DEBUG_SERVER="1", PSX_HOST_MUTE="1")
    with open(out + ".log", "w") as log:
        p = subprocess.Popen(["./build-debug/Micro_Maniacs__Recompiled", "--no-launcher", "--headless",
                              "--game", "game.toml", "--disc", os.path.join(tg.REPO, "disc", tg.CUE),
                              "--debug-port", str(a.port)], cwd=a.copy, env=env, stdout=log,
                             stderr=subprocess.STDOUT)
    d = tg.Debug(a.port)
    try:
        for _ in range(80):
            if d.q("ping"):
                break
            time.sleep(0.5)
        d.q("turbo", enabled=1)
        for _ in range(14):
            time.sleep(3)
            d.q("press", buttons=8, frames=4)
        for _ in range(3):
            time.sleep(2)
            d.q("press", buttons=16384, frames=4)
        for _ in range(150):
            time.sleep(2)
            r = d.q("read_ram", addr="0x80065050", len=4)
            if r and r.get("hex", "00000000") != "00000000":
                break
        time.sleep(a.delay)
        d.q("turbo", enabled=0)
        raw = bytes.fromhex(d.q("read_ram", addr="0x%08X" % RACER_TABLE, len=32)["hex"])
        racers = [int.from_bytes(raw[4 * i:4 * i + 4], "little") for i in range(8)]
        live = [r for r in racers if r]
        lo = live[min(a.slot, len(live) - 1)]
        hi = lo + RACER_SIZE                     # one racer: the dump returns at most 2048 per call
        d.q("wtrace_range", lo="0x%08X" % lo, hi="0x%08X" % hi)
        d.q("wtrace_clear")
        samples, t0 = [], time.time()
        while time.time() - t0 < a.seconds:
            row = []
            for r in live:
                row.append(d.q("read_ram", addr="0x%08X" % r, len=RACER_SIZE)["hex"])
            samples.append({"t": round(time.time() - t0, 3), "racers": row})
            time.sleep(a.every)
        d.q("wtrace_range", lo="0x0", hi="0x0")
        writes, f0 = [], None
        probe = big(a.port, "wtrace_dump", addr_lo="0x%08X" % lo, addr_hi="0x%08X" % hi, count=1)
        last = big(a.port, "wtrace_dump", addr_lo="0x%08X" % lo, addr_hi="0x%08X" % hi, count=1, newest=1)
        if probe.get("entries"):
            f0, f1 = probe["entries"][0]["frame"], last["entries"][0]["frame"]
            f = f0
            while f <= f1:
                r = big(a.port, "wtrace_dump", addr_lo="0x%08X" % lo, addr_hi="0x%08X" % hi,
                        frame_lo=f, frame_hi=f, count=2048)
                e = r.get("entries", [])
                writes += [[int(x["addr"], 16), x["w"], int(x["new"], 16), int(x["func"], 16),
                            int(x["pc"], 16), x["frame"], int(x["ra"], 16)] for x in e]
                if len(e) >= 2048:
                    print("warning: frame %d has more than 2048 writes, some are missing" % f)
                f += 1
        with open(out + ".json", "w") as fh:
            json.dump({"racers": racers, "slot": a.slot, "size": RACER_SIZE, "samples": samples,
                       "writes": writes}, fh)
        print("%d racers, %d samples, %d writes -> %s.json" % (len(live), len(samples), len(writes), out))
    finally:
        d.q("quit")
        time.sleep(2)
        p.kill()


def signed(v, w):
    bits = 8 * w
    v &= (1 << bits) - 1
    return v - (1 << bits) if v >> (bits - 1) else v


def cmd_summary(a):
    data = json.load(open(a.trace))
    racers = [r for r in data["racers"] if r]
    slot = data.get("slot", a.slot)
    base = racers[slot] & 0x1FFFFFFF
    syms = funcs.load_symbols()
    starts = {}
    track1 = None if a.no_disc else (os.environ.get("MM_TRACK1") or next(iter(
        glob.glob(os.path.join(tg.REPO, "disc", "*Track 1*.bin"))), None))
    if track1:
        for name, b, img in funcs.segments(track1):
            if name in ("EXE", "GAME.BIN"):
                starts[name] = funcs.functions(b, img)[0]

    def owner(pc):                       # (segment, start of the function holding pc)
        seg = "GAME.BIN" if pc >= 0x80084B40 else "EXE"
        st = starts.get(seg, [])
        i = bisect.bisect_right(st, pc) - 1
        return seg, st[i] if i >= 0 else pc

    def nm(pc):
        pc |= 0x80000000
        seg, f = owner(pc)
        s = syms.get((seg, f))
        return "%08X@%08X%s" % (pc, f, " " + s["name"] if s else "")
    fields = collections.defaultdict(lambda: {"fn": collections.Counter(), "vals": []})
    for addr, w, new, fn, pc, frame, ra in data["writes"]:
        off = (addr & 0x1FFFFFFF) - base
        if not 0 <= off < data["size"]:
            continue
        k = (off, w)
        if fn < 0x80010000 or fn >= 0xA0000000 or fn >= funcs.LIB_START and fn < 0x80060000:
            fn = ra                      # BIOS / SDK copy: credit the game code that called it
        fields[k]["fn"][fn] += 1
        fields[k]["vals"].append(signed(new, w))
    # values sampled with read_ram, for fields nobody wrote during the trace
    samp = [bytes.fromhex(s["racers"][slot]) for s in data["samples"]]
    for (off, w), f in sorted(fields.items()):
        v = f["vals"]
        if a.only_changing and len(set(v)) < 2:
            continue
        sv = [signed(int.from_bytes(s[off:off + w], "little"), w) for s in samp]
        print("+%03X w%d  n=%-5d %-11s min %-11d max %-11d samples %s | %s" % (
            off, w, len(v), "const" if len(set(v)) == 1 else "%d vals" % len(set(v)), min(v), max(v),
            " ".join(str(x) for x in sv[:: max(1, len(sv) // 6)][:6]),
            ", ".join("%s x%d" % (nm(fn), c) for fn, c in f["fn"].most_common(3))))


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    sub = ap.add_subparsers(dest="cmd", required=True)
    s = sub.add_parser("run")
    s.add_argument("copy")
    s.add_argument("out")
    s.add_argument("--port", type=int, default=45581)
    s.add_argument("--delay", type=float, default=15)
    s.add_argument("--seconds", type=float, default=2)
    s.add_argument("--every", type=float, default=0.1)
    s.add_argument("--slot", type=int, default=0, help="racer whose writes are traced")
    s.set_defaults(fn=cmd_run)
    s = sub.add_parser("summary")
    s.add_argument("trace")
    s.add_argument("--slot", type=int, default=0)
    s.add_argument("--only-changing", action="store_true")
    s.add_argument("--no-disc", action="store_true", help="do not resolve writers to functions")
    s.set_defaults(fn=cmd_summary)
    a = ap.parse_args(argv)
    return a.fn(a) or 0


if __name__ == "__main__":
    sys.exit(main())
