#!/usr/bin/env python3
"""Which game functions really run during a race, who calls them, with which arguments.

  trace.py run <test-copy> out/trace --seconds 0.5     record (debug-tools build needed)
  trace.py summary out/trace.json [--racers]           functions by call depth, callers, racer args

Needs a debug-tools build of the test copy (the release build compiles the trace out):
  python3 psxrecomp/psxrecomp_cli.py rebuild --config game.toml --project-root . \\
      --build-dir build-debug --no-pgo --no-toolchain-download --cmake-extra=-DPSX_DEBUG_TOOLS=ON
The demo race is entered as in testgame.py; the trace (debug server fn_filter with virtual
addresses, fn_entry_dump) covers EXE game code and the race overlay. Standard library only.
"""
import argparse
import bisect
import collections
import glob
import json
import os
import socket
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import funcs  # noqa: E402
import testgame as tg  # noqa: E402


def big(port, cmd, **kw):
    with socket.create_connection(("localhost", port), timeout=120) as s:
        s.sendall((json.dumps(dict(id=1, cmd=cmd, **kw)) + "\n").encode())
        buf = b""
        while not buf.endswith(b"\n"):
            x = s.recv(1 << 22)
            if not x:
                break
            buf += x
    return json.loads(buf.decode().splitlines()[0])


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
        d.q("fn_filter", lo="0x%08X" % a.lo, hi="0x%08X" % a.hi)
        time.sleep(a.seconds)
        d.q("pause")
        racers = d.q("read_ram", addr="0x800682C8", len=32)
        tot = d.q("fn_stats")["entry_total"]
        entries, seq = [], max(0, tot - 262144)
        while seq < tot:
            r = big(a.port, "fn_entry_dump", seq_lo=str(seq), seq_hi=str(min(tot, seq + 20000)), count=20000)
            e = r.get("entries", [])
            if not e:
                break
            entries += e
            seq = int(e[-1]["seq"]) + 1
        rac = [int.from_bytes(bytes.fromhex(racers["hex"])[4 * i:4 * i + 4], "little") for i in range(8)]
        with open(out + ".json", "w") as fh:
            json.dump({"racers": [r for r in rac if r], "entries": entries}, fh)
        print("%d entries, frames %s-%s -> %s.json" % (len(entries), entries[0]["frame"] if entries else "-",
                                                       entries[-1]["frame"] if entries else "-", out))
    finally:
        d.q("quit")
        time.sleep(2)
        p.kill()


def cmd_summary(a):
    data = json.load(open(a.trace))
    E, racers = data["entries"], set(data.get("racers", []))
    syms = funcs.load_symbols()

    def nm(f):
        s = syms.get(("EXE", f)) or syms.get(("GAME.BIN", f))
        return "%08X %s" % (f, s["name"] if s else "")
    cnt = collections.Counter(int(e["func"], 16) for e in E)
    ras = collections.defaultdict(collections.Counter)
    dep = collections.defaultdict(set)
    rac = collections.Counter()
    for e in E:
        f = int(e["func"], 16)
        ras[f][int(e["ra"], 16)] += 1
        dep[f].add(e["depth"])
        if int(e["a0"], 16) in racers or int(e["s0"], 16) in racers or int(e["s1"], 16) in racers:
            rac[f] += 1
    for f in sorted(cnt, key=lambda f: (min(dep[f]), f)):
        if a.racers and not rac[f]:
            continue
        if f < 0x80084B40 and not rac[f] and not a.all:
            continue
        print("d%-3s %-36s x%-6d ra %s%s" % (min(dep[f]), nm(f), cnt[f],
                                            ",".join("%08X" % r for r, _ in ras[f].most_common(2)),
                                            "  RACER" if rac[f] else ""))


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    sub = ap.add_subparsers(dest="cmd", required=True)
    s = sub.add_parser("run")
    s.add_argument("copy")
    s.add_argument("out")
    s.add_argument("--port", type=int, default=45580)
    s.add_argument("--delay", type=float, default=15)
    s.add_argument("--seconds", type=float, default=0.5)
    s.add_argument("--lo", type=lambda x: int(x, 16), default=0x80010000)
    s.add_argument("--hi", type=lambda x: int(x, 16), default=0x800C1360)
    s.set_defaults(fn=cmd_run)
    s = sub.add_parser("summary")
    s.add_argument("trace")
    s.add_argument("--racers", action="store_true", help="only functions called with a racer")
    s.add_argument("--all", action="store_true", help="include EXE functions without a racer argument")
    s.set_defaults(fn=cmd_summary)
    a = ap.parse_args(argv)
    return a.fn(a) or 0


if __name__ == "__main__":
    sys.exit(main())
