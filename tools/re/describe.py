#!/usr/bin/env python3
"""Mechanical descriptions of game functions, read from the player's disc ("described" level).

  describe.py one EXE 0x8002A5A8 [0x...]         print descriptions
  describe.py batch --max 100 [--apply]           every unnamed, real function of up to --max
                                                  instructions: writes docs/agent/decomp/described/
                                                  <segment>.md and, with --apply, adds them to
                                                  symbols.toml as level "described"
  describe.py sample N                            N random described functions with their code,
                                                  for a by-hand check

A description says what the code touches, not why: arguments read, calls (with constant
arguments), globals read and written (game state offsets named), fields written through the
arguments, racer flag words set or cleared, loops and calls through pointers. A "real" function
is a call target, a word in a pointer table, or starts with a stack frame; the remaining starts
of funcs.py (code right after a return) are left alone. Names are neutral: <TAG>_<address>,
to be replaced when the role is understood. Standard library only.
"""
import argparse
import bisect
import collections
import glob
import os
import random
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)
import funcs  # noqa: E402
import mips  # noqa: E402

TAGS = {"EXE": "E", "GAME.BIN": "G", "FRONTEND.BIN": "FE", "TRACKSEL.BIN": "TS", "TOURNSEL.BIN": "TN",
        "CHARSEL.BIN": "CS", "PRERACE.BIN": "PR", "RESULTS.BIN": "RS", "INTRO.BIN": "IN", "SCRIPT.BIN": "SC",
        "MEMOIRS.BIN": "ME"}
STATE, STATE_END = 0x80065A0C, 0x80065A0C + 0x3B0 + 8 * 1080
KNOWN = {0x800682C8: "racers[]", 0x80065050: "circuit", 0x80065440: "race settings*", 0x8006FFAC: "camera preset",
         0x80065444: "pickups*", 0x80065448: "pickup count"}
FLAGS = (0x31C, 0x320, 0x324)


class Game:
    def __init__(self, track1):
        self.seg = {n: (b, i) for n, b, i in funcs.segments(track1)}
        self.syms = funcs.load_symbols()
        self._starts = {}

    def starts(self, seg):
        if seg not in self._starts:
            base, img = self.seg[seg]
            self._starts[seg] = funcs.functions(base, img)[0]
        return self._starts[seg]

    def name(self, seg, a):
        f = self.syms.get((seg, a)) or self.syms.get(("EXE", a))
        return f["name"] if f else "0x%08X" % a

    def end(self, seg, a):
        st = self.starts(seg)
        i = bisect.bisect_right(st, a)
        base, img = self.seg[seg]
        return min(st[i] if i < len(st) else a + 0x400, base + len(img))

    def complete(self, seg, a):
        """the body ends with a return or a jump (else funcs.py cut it in two)"""
        e = self.end(seg, a)
        tail = [self.word(seg, p) for p in (e - 8, e - 4) if p >= a]
        return any(w >> 26 == 2 or (w >> 26 == 0 and (w & 63) == 8) for w in tail)

    def word(self, seg, a):
        base, img = self.seg[seg]
        return struct.unpack_from("<I", img, a - base)[0]

    def real_starts(self, seg):
        """unnamed starts that are call targets, pointer-table words or stack frames"""
        base, img = self.seg[seg]
        words = {n: [struct.unpack_from("<I", im, 4 * i)[0] for i in range(len(im) // 4)]
                 for n, (b, im) in self.seg.items()}
        jal, data = set(), set()
        for n, ws in words.items():
            if seg != "EXE" and n != seg:
                continue
            b = self.seg[n][0]
            for x in ws:
                if x >> 26 == 3:
                    jal.add((b & 0xF0000000) | ((x & 0x3FFFFFF) << 2))
                data.add(x)
        out = []
        for a in self.starts(seg):
            if seg == "EXE" and a >= funcs.LIB_START:
                continue
            if (seg, a) in self.syms:
                continue
            x = self.word(seg, a)
            if a in jal or a in data or (x >> 16 == 0x27BD and x & 0x8000):
                out.append(a)
        return out


def gname(a):
    if STATE <= a < STATE_END:
        return "state+0x%X" % (a - STATE)
    return KNOWN.get(a, "0x%08X" % a)


def describe(g, seg, f):
    """dict with the mechanical facts of one function"""
    e = g.end(seg, f)
    n = (e - f) // 4
    hi, cst = {}, {}
    written, used_args = set(), []
    calls = collections.Counter()
    greads, gwrites, fields = set(), set(), collections.OrderedDict()
    flag = {}
    jalr = loops = switch = 0
    val = {}
    after_call = False
    alias = {}                      # register -> argument number it copies
    for k in range(n):
        p = f + 4 * k
        w = g.word(seg, p)
        op, rs, rt, rd = w >> 26, (w >> 21) & 31, (w >> 16) & 31, (w >> 11) & 31
        im = w & 0xFFFF
        si = im - 0x10000 if im & 0x8000 else im
        fn = w & 63
        srcs = []
        if op == 0:
            srcs = [rs, rt]
        elif op in mips.LOADS or op in (8, 9, 10, 11, 12, 13, 14, 4, 5, 6, 7, 1):
            srcs = [rs] + ([rt] if op in (4, 5) or (op in mips.LOADS and mips.LOADS[op].startswith("s")) else [])
        for r in srcs:
            if 4 <= r <= 7 and r not in written and r not in used_args:
                used_args.append(r)
        dst = None
        pop_args = after_call
        after_call = False
        if op == 15:
            hi[rt] = im << 16
            cst[rt] = im << 16
            dst = rt
        elif op == 13 and rs == rt and rs in cst and rs not in val:
            cst[rt] = cst[rt] | im
            hi.pop(rt, None)
            dst = rt
        elif op in (9, 13) and rs == 0:
            cst[rt] = si if op == 9 else im
            dst = rt
        elif op == 9 and rs in hi:
            hi[rt] = (hi[rs] + si) & 0xFFFFFFFF
            cst.pop(rt, None)
            dst = rt
        elif op in mips.LOADS:
            name = mips.LOADS[op]
            if rs in hi:
                a = (hi[rs] + si) & 0xFFFFFFFF
                (gwrites if name.startswith("s") else greads).add(a)
            if not name.startswith("s"):
                cst.pop(rt, None)
                hi.pop(rt, None)
            base_arg = rs - 4 if 4 <= rs <= 7 and rs not in written else alias.get(rs)
            if name.startswith("s") and base_arg is not None and rs not in hi:
                v = cst.get(rt, 0 if rt == 0 else None)
                fields["a%d+0x%X" % (base_arg, si & 0xFFFF)] = v
            if name == "lw" and si in FLAGS:
                val[rt] = [0, 0, si]
            if name == "sw" and si in FLAGS and rt in val and val[rt][2] == si:
                s0, c0 = flag.get(si, (0, 0))
                flag[si] = (s0 | val[rt][0], (c0 | val[rt][1]) & ~val[rt][0])
            if not name.startswith("s"):
                dst = rt
        elif op == 3:
            t = (p & 0xF0000000) | ((w & 0x3FFFFFF) << 2)
            w2 = g.word(seg, p + 4)
            if w2 >> 26 == 9:
                v2 = w2 & 0xFFFF
                v2 = v2 - 0x10000 if v2 & 0x8000 else v2
                r2s, r2t = (w2 >> 21) & 31, (w2 >> 16) & 31
                if r2s == 0:
                    cst[r2t] = v2
                elif r2s in hi:
                    hi[r2t] = (hi[r2s] + v2) & 0xFFFFFFFF
                    cst.pop(r2t, None)
            args = ",".join(["a%d=%d" % (r - 4, cst[r]) for r in (4, 5, 6, 7) if r in cst and -65536 < cst[r] < 65536] +
                            ["a%d=&%s" % (r - 4, gname(hi[r])) for r in (4, 5, 6, 7) if r in hi and r not in cst])
            calls[g.name(seg, t) + ("(%s)" % args if args else "")] += 1
            for r in (4, 5, 6, 7, 2, 3):
                cst.pop(r, None)
            written.update((2, 3))
            after_call = True
            continue
        elif op in (4, 5, 6, 7, 1) and si < 0:
            loops += 1
        if op == 0 and fn == 9:
            jalr += 1
        if op == 0 and fn == 8 and rs != 31:
            switch += 1
        if op == 2 and ((p & 0xF0000000) | ((w & 0x3FFFFFF) << 2)) < p:
            loops += 1
        if op == 13 and rs in val:
            val[rt] = [val[rs][0] | im, val[rs][1] & ~im, val[rs][2]]
        if op == 12 and rs in val:
            val[rt] = [val[rs][0] & im, val[rs][1] | (~im & 0xFFFFFFFF), val[rs][2]]
        if op == 0 and fn in (36, 37):
            a_, b_ = (rs, rt) if rs in val else (rt, rs)
            if a_ in val and b_ in cst:
                s0, c0, o = val[a_]
                m = cst[b_] & 0xFFFFFFFF
                val[rd] = [s0 & m, c0 | (~m & 0xFFFFFFFF), o] if fn == 36 else [s0 | m, c0 & ~m, o]
            elif fn == 37 and a_ in val and b_ in val:
                val[rd] = [val[a_][0] | val[b_][0], val[a_][1], val[a_][2]]
            else:
                dst = rd
        elif op == 0:
            dst = rd
            if fn in (33, 37) and rt == 0 and 4 <= rs <= 7 and rs not in written:
                alias[rd] = rs - 4
                written.add(rd)
                dst = None
        elif op in (8, 10, 11, 12, 14) or (op in (9, 13) and rs != 0 and rs not in hi):
            dst = rt
        if pop_args:
            for r in (4, 5, 6, 7):
                cst.pop(r, None)
        if dst:
            alias.pop(dst, None)
            written.add(dst)
            if dst not in (rt,) or op not in (9, 13, 15):
                cst.pop(dst, None) if dst not in (rt,) else None
            if op == 0 or op in (8, 10, 11, 12, 14):
                hi.pop(dst, None)
                cst.pop(dst, None)
    return {"n": n, "args": ["a%d" % (r - 4) for r in sorted(used_args)], "calls": calls, "jalr": jalr,
            "loops": loops, "switch": switch, "greads": sorted(greads - gwrites), "gwrites": sorted(gwrites), "fields": fields,
            "flags": flag}


def text(d):
    parts = ["%d instructions" % d["n"]]
    if d["args"]:
        parts.append("reads %s" % ", ".join(d["args"]))
    if d["calls"]:
        parts.append("calls " + ", ".join(c + (" x%d" % k if k > 1 else "") for c, k in d["calls"].items()))
    if d["jalr"]:
        parts.append("%d call(s) through a pointer" % d["jalr"])
    if d["switch"]:
        parts.append("%d switch(es) through a jump table" % d["switch"])
    if d["loops"]:
        parts.append("%d loop(s)" % d["loops"])
    if d["greads"]:
        parts.append("reads " + ", ".join(gname(a) for a in d["greads"][:8]) + (" ..." if len(d["greads"]) > 8 else ""))
    if d["gwrites"]:
        parts.append("writes " + ", ".join(gname(a) for a in d["gwrites"][:8]) + (" ..." if len(d["gwrites"]) > 8 else ""))
    if d["fields"]:
        parts.append("stores " + ", ".join("%s%s" % (k, "" if v is None else "=%d" % v)
                                          for k, v in list(d["fields"].items())[:10]))
    for off, (s, c) in sorted(d["flags"].items()):
        if s or (c and c != 0xFFFFFFFF):
            parts.append("flags +0x%X%s%s" % (off, " set 0x%X" % s if s else "",
                                              " cleared 0x%X" % c if c and c != 0xFFFFFFFF else ""))
    return "; ".join(parts)


def track():
    return os.environ.get("MM_TRACK1") or next(iter(glob.glob(os.path.join(REPO, "disc", "*Track 1*.bin"))), None)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    sub = ap.add_subparsers(dest="cmd", required=True)
    s = sub.add_parser("one")
    s.add_argument("segment")
    s.add_argument("addr", nargs="+")
    s = sub.add_parser("batch")
    s.add_argument("--max", type=int, default=100)
    s.add_argument("--apply", action="store_true")
    s = sub.add_parser("sample")
    s.add_argument("count", type=int)
    s.add_argument("--seed", type=int, default=1)
    a = ap.parse_args(argv)
    if a.cmd == "batch" and a.apply:
        path = os.path.join(REPO, "symbols.toml")
        src = open(path).read()
        blocks = re.split(r"(?m)^(?=\[\[func\]\])", src)
        kept = [b for b in blocks if 'subsystem = "described"' not in b]
        open(path, "w").write("".join(kept).rstrip() + "\n")
    g = Game(track())
    if a.cmd == "one":
        for x in a.addr:
            print(x, text(describe(g, a.segment, int(x, 16))))
        return 0
    if a.cmd == "sample":
        pool = [(s_, pc) for (s_, pc), f in g.syms.items() if f.get("level") == "described" and f["name"].startswith(tuple(t + "_" for t in TAGS.values()))]
        random.Random(a.seed).shuffle(pool)
        for s_, pc in pool[:a.count]:
            print("== %s %08X %s" % (s_, pc, text(describe(g, s_, pc))))
            for k in range(min((g.end(s_, pc) - pc) // 4, 40)):
                w = g.word(s_, pc + 4 * k)
                print("   %08X  %s" % (pc + 4 * k, mips.dis(pc + 4 * k, w)))
        return 0
    outdir = os.path.join(REPO, "docs", "agent", "decomp", "described")
    os.makedirs(outdir, exist_ok=True)
    rows = []
    for seg in TAGS:
        if seg not in g.seg:
            continue
        lines = []
        for pc in g.real_starts(seg):
            if not g.complete(seg, pc):
                continue
            d = describe(g, seg, pc)
            if d["n"] > a.max:
                continue
            name = "%s_%08X" % (TAGS[seg], pc)
            lines.append("| `%s` | %08X | %s |" % (name, pc, text(d).replace("|", "/")))
            rows.append((pc, name, seg, text(d)))
        if lines:
            with open(os.path.join(outdir, seg.replace(".BIN", "").lower() + ".md"), "w") as fh:
                fh.write("# %s: described functions (generated by tools/re/describe.py)\n\n" % seg)
                fh.write("What each function's code touches, not why. Regenerate with `describe.py batch`;\n"
                         "rename a function in symbols.toml once its role is understood.\n\n")
                fh.write("| Name | Address | Description |\n|---|---|---|\n" + "\n".join(lines) + "\n")
    print("%d functions described" % len(rows))
    if a.apply:
        src = open(os.path.join(REPO, "symbols.toml")).read().rstrip() + "\n"
        for pc, name, seg, t in rows:
            note = t.replace('"', "'").replace("\\", "/")
            if len(note) > 400:
                note = note[:397] + "..."
            src += ('\n[[func]]\npc = 0x%08X\nname = "%s"\nsegment = "%s"\nsubsystem = "described"\n'
                    'level = "described"\nemit = false\nstatus = "guessed"\nnote = "%s"\n' % (pc, name, seg, note))
        open(os.path.join(REPO, "symbols.toml"), "w").write(src)
        print("added to symbols.toml")
    return 0


if __name__ == "__main__":
    sys.exit(main())
