#!/usr/bin/env python3
"""Call graph of the EXE + one overlay (default GAME.BIN), from `jal` instructions.

  callgraph.py path 0x800A40E8 0x80094010      shortest call chains from A to B
  callgraph.py tree 0x800A40E8 --depth 2       what A calls, recursively
  callgraph.py reach 0x800A40E8 --refs 0x800682C8   functions reachable from A that touch a global
"""
import argparse
import collections
import glob
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import funcs  # noqa: E402
import mips  # noqa: E402


def build(track1, overlay):
    segs = [s for s in funcs.segments(track1) if s[0] in ("EXE", overlay)]
    for name, base, img in funcs.segments(track1):
        if name != "EXE":
            for i in range(len(img) // 4):
                x = struct.unpack_from("<I", img, 4 * i)[0]
                if x >> 26 == 3:
                    funcs._EXTRA.add((base & 0xF0000000) | ((x & 0x3FFFFFF) << 2))
    starts, words = {}, {}
    for name, base, img in segs:
        st, w = funcs.functions(base, img)
        starts[name] = st
        for i, x in enumerate(w):
            words[base + 4 * i] = (name, x)
    graph = collections.defaultdict(set)
    owner = {}
    for name, base, img in segs:
        st = starts[name]
        k = 0
        for i in range(len(img) // 4):
            a = base + 4 * i
            while k + 1 < len(st) and st[k + 1] <= a:
                k += 1
            if not st or st[k] > a:
                continue
            owner[a] = st[k]
            x = words[a][1]
            if x >> 26 == 3:
                graph[st[k]].add((a & 0xF0000000) | ((x & 0x3FFFFFF) << 2))
    return graph, owner, words


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--track1", default=os.environ.get("MM_TRACK1") or next(iter(glob.glob(os.path.join(funcs.REPO, "disc", "*Track 1*.bin"))), None))
    ap.add_argument("--overlay", default="GAME.BIN")
    sub = ap.add_subparsers(dest="cmd", required=True)
    s = sub.add_parser("path"); s.add_argument("a"); s.add_argument("b")
    s = sub.add_parser("tree"); s.add_argument("a"); s.add_argument("--depth", type=int, default=2)
    s = sub.add_parser("reach"); s.add_argument("a"); s.add_argument("--refs", required=True)
    a = ap.parse_args(argv)
    graph, owner, words = build(a.track1, a.overlay)
    syms = funcs.load_symbols()

    def nm(x):
        f = syms.get(("EXE", x)) or syms.get((a.overlay, x))
        return "%08X %s" % (x, f["name"] if f else "")
    start = int(a.a, 16)
    if a.cmd == "path":
        goal, prev, q = int(a.b, 16), {start: None}, collections.deque([start])
        while q:
            f = q.popleft()
            if f == goal:
                chain = []
                while f is not None:
                    chain.append(nm(f))
                    f = prev[f]
                print("\n  -> ".join(reversed(chain)))
                return 0
            for g in sorted(graph.get(f, ())):
                if g not in prev:
                    prev[g] = f
                    q.append(g)
        print("no path")
    elif a.cmd == "tree":
        def walk(f, d, seen):
            print("  " * d + nm(f))
            if d < a.depth:
                for g in sorted(graph.get(f, ())):
                    if g not in seen:
                        seen.add(g)
                        walk(g, d + 1, seen)
        walk(start, 0, {start})
    else:
        g_addr = int(a.refs, 16)
        hi, lo = ((g_addr + 0x8000) >> 16) & 0xFFFF, g_addr & 0xFFFF
        users = set()
        prevw = {}
        for addr, (name, x) in words.items():
            if (x >> 26 in mips.LOADS or x >> 26 == 9) and (x & 0xFFFF) == lo:
                rs = (x >> 21) & 31
                for k in range(1, 8):
                    w = words.get(addr - 4 * k)
                    if w and w[1] >> 26 == 15 and (w[1] >> 16) & 31 == rs and w[1] & 0xFFFF == hi:
                        if addr in owner:
                            users.add(owner[addr])
                        break
        seen, q = {start}, collections.deque([start])
        while q:
            f = q.popleft()
            for g in graph.get(f, ()):
                if g not in seen:
                    seen.add(g)
                    q.append(g)
        for f in sorted(users & seen):
            print(nm(f))
    return 0


if __name__ == "__main__":
    sys.exit(main())
