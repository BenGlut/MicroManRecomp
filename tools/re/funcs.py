#!/usr/bin/env python3
"""Decompilation campaign: every game function, and how far each one is understood.

  funcs.py status                      progress per segment (from symbols.toml)
  funcs.py list GAME.BIN [--todo]      functions of a segment (with names when known)
  funcs.py callers 0x800278AC          who calls a function (all segments)
  funcs.py callees 0x80094010          what a function calls

Functions are found in the code read from the player's disc (never stored in the repo):
`jal` targets, stack-frame prologues (addiu sp,sp,-N) and the first instruction after each
`jr ra` + delay slot. Segments: EXE (SLES_019.21; Sony SDK libraries from LIB_START on) and
the overlays BIN/*.BIN (loaded whole at 0x80084B40, PRERACE/RESULTS at 0x800C1B60).

Knowledge lives in symbols.toml, one [[func]] per function:
  pc, name (C identifier), segment ("EXE" or the overlay file name), subsystem,
  level: named (role known) < described (what the code does: calls, fields and flags it
         touches, generated from the code then spot-checked; its role in the game may be
         unknown) < understood (role, arguments, effects and data documented)
         < c (rewritten in mods/plugins/mmr_decomp_core.c, tested) < live (runs in game),
  status (framework field: guessed | confirmed), note.
Starts that are not functions (body halves, fragments after a `jr ra`, jump-table cases,
branch targets, data) are listed in tools/re/nonfunc.toml, one [[start]] each (segment, pc,
kind, evidence); `status` leaves them out of every count, so the percentages are over real
functions, and `list` shows their kind instead of a level.
Standard library only.
"""
import argparse
import glob
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), "reforged"))
sys.path.insert(0, HERE)

LIB_START = 0x80049000          # approximate: Sony SDK (libgte, libgpu, libcd, libc, BIOS stubs)
SLOT1 = {"PRERACE.BIN", "RESULTS.BIN"}
LEVELS = ["named", "described", "understood", "c", "live"]


def segments(track1):
    import make_mod
    d = make_mod.Disc(track1)
    lba, size = d.find("/SLES_019.21")
    exe = d.read(lba, size)
    out = [("EXE", struct.unpack_from("<I", exe, 0x18)[0], exe[0x800:])]
    _EXTRA.add(struct.unpack_from("<I", exe, 0x10)[0])      # entry point (jumped to by the BIOS)
    for path, lba, size in sorted(d.files()):
        if path.endswith(".BIN") and "/BIN/" in path:
            name = os.path.basename(path)
            out.append((name, 0x800C1B60 if name in SLOT1 else 0x80084B40, d.read(lba, size)))
    return out


_EXTRA = set()                  # jal targets from the overlays into the EXE (overlays share
                                # one address range, so only the EXE takes outside calls)


def functions(base, img):
    n = len(img) // 4
    w = [struct.unpack_from("<I", img, 4 * i)[0] for i in range(n)]
    end = base + 4 * n
    starts = set()
    for i, x in enumerate(w):
        if x >> 26 == 3:                                   # jal
            t = (base & 0xF0000000) | ((x & 0x3FFFFFF) << 2)
            if base <= t < end:
                starts.add(t)
        elif x & 0xFFFF8000 == 0x27BD8000:                 # addiu sp,sp,-N
            starts.add(base + 4 * i)
        elif x == 0x03E00008 and i + 2 < n:                # jr ra ; delay ; next
            j = i + 2
            while j < n and w[j] == 0:
                j += 1
            if j < n:
                starts.add(base + 4 * j)
    if base < 0x80084B40:
        starts |= {t for t in _EXTRA if base <= t < end}
    if base == 0x80084B40 or base == 0x800C1B60:
        starts.discard(base)                               # the 8-byte file header
    return sorted(starts), w


def load_symbols():
    try:
        import tomllib
    except ModuleNotFoundError:
        sys.exit("needs Python 3.11+ (tomllib)")
    with open(os.path.join(REPO, "symbols.toml"), "rb") as fh:
        data = tomllib.load(fh)
    out = {}
    for f in data.get("func", []):
        pc = f["pc"] if isinstance(f["pc"], int) else int(f["pc"], 0)
        out[(f.get("segment", "EXE"), pc)] = f
    return out


def load_nonfunc():
    import tomllib
    path = os.path.join(HERE, "nonfunc.toml")
    if not os.path.exists(path):
        return {}
    with open(path, "rb") as fh:
        data = tomllib.load(fh)
    out = {}
    for e in data.get("start", []):
        pc = e["pc"] if isinstance(e["pc"], int) else int(e["pc"], 0)
        out[(e.get("segment", "EXE"), pc)] = e
    return out


def seg_of(segs, addr):
    for name, base, img in segs:
        if base <= addr < base + len(img):
            yield name, base, img


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--track1", default=os.environ.get("MM_TRACK1") or next(iter(glob.glob(os.path.join(REPO, "disc", "*Track 1*.bin"))), None))
    sub = ap.add_subparsers(dest="cmd", required=True)
    sub.add_parser("status")
    s = sub.add_parser("list")
    s.add_argument("segment")
    s.add_argument("--todo", action="store_true", help="only functions without a symbol")
    sub.add_parser("callers").add_argument("addr")
    sub.add_parser("callees").add_argument("addr")
    a = ap.parse_args(argv)
    if not a.track1:
        sys.exit("no data track: put it in disc/ or pass --track1")
    segs = segments(a.track1)
    for name, base, img in segs:                           # calls from overlays into the EXE
        if name == "EXE":
            continue
        for i in range(len(img) // 4):
            x = struct.unpack_from("<I", img, 4 * i)[0]
            if x >> 26 == 3:
                _EXTRA.add((base & 0xF0000000) | ((x & 0x3FFFFFF) << 2))
    syms = load_symbols()
    nonfunc = load_nonfunc()
    if a.cmd == "status":
        print("%-14s %6s %6s %6s %6s %6s %6s %6s %7s %7s" % ("segment", "starts", "funcs", "named", "descr", "underst",
                                                             "C", "live", "descr%", "done%"))
        tot = [0] * 7
        for name, base, img in segs:
            starts, _ = functions(base, img)
            if name == "EXE":
                lib = [s for s in starts if s >= LIB_START]
                starts = [s for s in starts if s < LIB_START]
                print("%-14s %6d   (Sony SDK, not decompiled)" % ("EXE libraries", len(lib)))
            real = [s for s in starts if (name, s) not in nonfunc]
            have = [syms.get((name, s)) for s in real]
            counts = [len(starts), len(real)] + [sum(1 for f in have if f and LEVELS.index(f.get("level", "named")) >= k)
                                                 for k in range(5)]
            tot = [x + y for x, y in zip(tot, counts)]
            print("%-14s %6d %6d %6d %6d %6d %6d %6d %6.1f%% %6.1f%%" % (name, *counts, 100.0 * counts[3] / max(counts[1], 1),
                                                                   100.0 * counts[4] / max(counts[1], 1)))
        print("%-14s %6d %6d %6d %6d %6d %6d %6d %6.1f%% %6.1f%%" % ("GAME TOTAL", *tot, 100.0 * tot[3] / max(tot[1], 1),
                                                               100.0 * tot[4] / max(tot[1], 1)))
        print("starts = found by the scan; funcs = starts minus the non-functions of tools/re/nonfunc.toml")
        print("descr% = described or better, done% = understood or better, both over funcs "
              "(columns count that level or better)")
    elif a.cmd == "list":
        for name, base, img in segs:
            if name != a.segment:
                continue
            starts, _ = functions(base, img)
            for s in starts:
                f = syms.get((name, s))
                nf = nonfunc.get((name, s))
                if a.todo and (f or nf):
                    continue
                level = ("not-fn:" + nf.get("kind", "?")) if nf else (f.get("level", "named") if f else "-")
                print("%08X %-12s %-28s %s" % (s, level, f["name"] if f else "",
                                              f.get("subsystem", "") if f else ""))
    else:
        target = int(a.addr, 16)
        for name, base, img in segs:
            starts, w = functions(base, img)
            for i, x in enumerate(w):
                if x >> 26 != 3:
                    continue
                t = (base & 0xF0000000) | ((x & 0x3FFFFFF) << 2)
                here = base + 4 * i
                fn = max([s for s in starts if s <= here], default=base)
                if a.cmd == "callers" and t == target:
                    f = syms.get((name, fn)) or syms.get(("EXE", fn))
                    print("%-12s call at %08X in %08X %s" % (name, here, fn, f["name"] if f else ""))
                if a.cmd == "callees" and fn == target:
                    f = syms.get(("EXE", t)) or syms.get((name, t))
                    print("%-12s %08X -> %08X %s" % (name, here, t, f["name"] if f else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main())
