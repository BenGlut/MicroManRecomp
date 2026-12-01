#!/usr/bin/env python3
"""Read the game's own code from the player's disc: a small R3000 disassembler and
cross-reference finder over the main executable (SLES_019.21) and the race overlay
(BIN/GAME.BIN, loaded whole at 0x80084B40, see aot/overlays.json).

  mips.py dis 0x800276AC [count]      disassemble (EXE or GAME.BIN by address)
  mips.py calls 0x800278AC            every `jal` to a function
  mips.py refs 0x80065050             every lui+offset access to a global
  mips.py loads 0xAC [--op lw]        every load/store with that immediate offset
  mips.py word 0x8001ADA0 [count]     raw words (tables)
  --overlay FRONTEND.BIN              read another overlay at its slot (default GAME.BIN)

The disc track is found in disc/ or given with --track1 / MM_TRACK1. The code is cached in
the system temp folder (never in the repo: it is game data). Standard library only.

Only loads and stores are annotated in generated/*.c, which is why this tool exists: the
recompiled C has no readable control flow, the original MIPS does.
"""
import argparse
import glob
import os
import struct
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), "reforged"))

GAME_BASE = 0x80084B40
R = ['zero', 'at', 'v0', 'v1', 'a0', 'a1', 'a2', 'a3', 't0', 't1', 't2', 't3', 't4', 't5', 't6', 't7',
     's0', 's1', 's2', 's3', 's4', 's5', 's6', 's7', 't8', 't9', 'k0', 'k1', 'gp', 'sp', 'fp', 'ra']
LOADS = {32: 'lb', 33: 'lh', 34: 'lwl', 35: 'lw', 36: 'lbu', 37: 'lhu', 38: 'lwr', 40: 'sb', 41: 'sh',
         42: 'swl', 43: 'sw', 46: 'swr', 50: 'lwc2', 58: 'swc2'}


class Code:
    """The EXE and GAME.BIN as two address ranges."""

    def __init__(self, track1, overlay="GAME.BIN"):
        cache = os.path.join(tempfile.gettempdir(), "mm-re-cache")
        os.makedirs(cache, exist_ok=True)
        files = {}
        for name, path in (("EXE", "/SLES_019.21"), ("GAME", "/MANIACS/BIN/" + overlay)):
            name = name if name == "EXE" else overlay
            p = os.path.join(cache, name.replace(".", "_"))
            if not os.path.exists(p):
                import make_mod
                d = make_mod.Disc(track1)
                lba, size = d.find(path)
                with open(p, "wb") as fh:
                    fh.write(d.read(lba, size))
            with open(p, "rb") as fh:
                files[name] = fh.read()
        exe = files["EXE"]
        base = 0x800C1B60 if overlay in ("PRERACE.BIN", "RESULTS.BIN") else GAME_BASE
        # the overlay first: the EXE image reserves the overlay slots (zeros) in its range
        self.ranges = [(overlay.replace(".BIN", ""), base, files[overlay]),
                       ("EXE", struct.unpack_from("<I", exe, 0x18)[0], exe[0x800:])]

    def word(self, a):
        for _, base, img in self.ranges:
            if base <= a < base + len(img):
                return struct.unpack_from("<I", img, a - base)[0]
        raise ValueError("0x%08X is outside the EXE and GAME.BIN" % a)

    def all_words(self):
        for name, base, img in self.ranges:
            for i in range(len(img) // 4):
                yield name, base + 4 * i, struct.unpack_from("<I", img, 4 * i)[0]


def s16(x):
    return x - 0x10000 if x & 0x8000 else x


def dis(a, w):
    op, rs, rt, rd = w >> 26, (w >> 21) & 31, (w >> 16) & 31, (w >> 11) & 31
    sh, fn, im = (w >> 6) & 31, w & 63, w & 0xFFFF
    si = s16(im)
    if w == 0:
        return "nop"
    if op == 0:
        if fn in (0, 2, 3):
            return "%s %s,%s,%d" % ({0: "sll", 2: "srl", 3: "sra"}[fn], R[rd], R[rt], sh)
        if fn in (4, 6, 7):
            return "%s %s,%s,%s" % ({4: "sllv", 6: "srlv", 7: "srav"}[fn], R[rd], R[rt], R[rs])
        if fn == 8:
            return "jr %s" % R[rs]
        if fn == 9:
            return "jalr %s,%s" % (R[rd], R[rs])
        if fn in (16, 18):
            return "%s %s" % ({16: "mfhi", 18: "mflo"}[fn], R[rd])
        if fn in (24, 25, 26, 27):
            return "%s %s,%s" % ({24: "mult", 25: "multu", 26: "div", 27: "divu"}[fn], R[rs], R[rt])
        n = {32: "add", 33: "addu", 34: "sub", 35: "subu", 36: "and", 37: "or", 38: "xor", 39: "nor",
             42: "slt", 43: "sltu"}.get(fn)
        return "%s %s,%s,%s" % (n, R[rd], R[rs], R[rt]) if n else "special.%d" % fn
    if op == 1:
        return "%s %s,0x%08X" % ({0: "bltz", 1: "bgez", 16: "bltzal", 17: "bgezal"}.get(rt, "regimm"), R[rs], a + 4 + si * 4)
    if op in (2, 3):
        return "%s 0x%08X" % ("j" if op == 2 else "jal", (a & 0xF0000000) | ((w & 0x3FFFFFF) << 2))
    if op in (4, 5):
        return "%s %s,%s,0x%08X" % ("beq" if op == 4 else "bne", R[rs], R[rt], a + 4 + si * 4)
    if op in (6, 7):
        return "%s %s,0x%08X" % ("blez" if op == 6 else "bgtz", R[rs], a + 4 + si * 4)
    if op in (8, 9, 10, 11):
        return "%s %s,%s,%d" % ({8: "addi", 9: "addiu", 10: "slti", 11: "sltiu"}[op], R[rt], R[rs], si)
    if op in (12, 13, 14):
        return "%s %s,%s,0x%X" % ({12: "andi", 13: "ori", 14: "xori"}[op], R[rt], R[rs], im)
    if op == 15:
        return "lui %s,0x%04X" % (R[rt], im)
    if op == 18:
        if rs in (0, 2, 4, 6):
            return "%s %s,$%d" % ({0: "mfc2", 2: "cfc2", 4: "mtc2", 6: "ctc2"}[rs], R[rt], rd)
        return "cop2 0x%07X (GTE)" % (w & 0x1FFFFFF)
    if op == 16:
        return "cop0 %s %s,$%d" % ({0: "mfc0", 4: "mtc0"}.get(rs, "?"), R[rt], rd)
    if op in LOADS:
        return "%s %s,%d(%s)" % (LOADS[op], R[rt] if op not in (50, 58) else "$%d" % rt, si, R[rs])
    return ".word 0x%08X" % w


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--overlay", default="GAME.BIN", help="overlay mapped at its slot (default GAME.BIN)")
    ap.add_argument("--track1", default=os.environ.get("MM_TRACK1") or next(iter(glob.glob(os.path.join(REPO, "disc", "*Track 1*.bin"))), None))
    sub = ap.add_subparsers(dest="cmd", required=True)
    for name in ("dis", "word"):
        s = sub.add_parser(name)
        s.add_argument("addr")
        s.add_argument("count", nargs="?", type=int, default=64)
    sub.add_parser("calls").add_argument("addr")
    sub.add_parser("refs").add_argument("addr")
    s = sub.add_parser("loads")
    s.add_argument("offset")
    s.add_argument("--op", choices=sorted(LOADS.values()))
    a = ap.parse_args(argv)
    if not a.track1:
        sys.exit("no data track: put it in disc/ or pass --track1")
    code = Code(a.track1, a.overlay)
    if a.cmd in ("dis", "word"):
        start = int(a.addr, 16)
        for i in range(a.count):
            w = code.word(start + 4 * i)
            print("%08X: %08X  %s" % (start + 4 * i, w, dis(start + 4 * i, w) if a.cmd == "dis" else ""))
    elif a.cmd == "calls":
        jal = 0x0C000000 | ((int(a.addr, 16) >> 2) & 0x3FFFFFF)
        for name, addr, w in code.all_words():
            if w == jal:
                print("%s %08X" % (name, addr))
    elif a.cmd == "refs":
        g = int(a.addr, 16)
        hi, lo = ((g + 0x8000) >> 16) & 0xFFFF, g & 0xFFFF
        window = []
        for name, addr, w in code.all_words():
            window = (window + [(addr, w)])[-8:]
            op = w >> 26
            if (op in LOADS or op == 9) and (w & 0xFFFF) == lo:
                rs = (w >> 21) & 31
                if any(v >> 26 == 15 and (v >> 16) & 31 == rs and v & 0xFFFF == hi for _, v in window[:-1]):
                    print("%s %08X  %s" % (name, addr, dis(addr, w)))
    elif a.cmd == "loads":
        off = int(a.offset, 0)
        for name, addr, w in code.all_words():
            op = w >> 26
            if op in LOADS and (w & 0xFFFF) == off and (not a.op or LOADS[op] == a.op):
                print("%s %08X  %s" % (name, addr, dis(addr, w)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
