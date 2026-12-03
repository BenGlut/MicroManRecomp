#!/usr/bin/env python3
"""List the code modules of BIN/SA_BIN.MNG and BIN/DOB_BIN.MNG and what they call.

Each MUNG entry of these two files holds one data chunk (type 0) whose payload is a small
code overlay: {u32 id, u32 0} then MIPS code, like the BIN/*.BIN overlays. SA_BIN has 12
entries, one per character (index = character, ids 23-34): the special attacks. DOB_BIN has
32 entries (ids 35-66). Every module is linked with its payload at LINK = 0x800C9878 (code
at 0x800C9880); the loader copies it to the heap and moves only the j / jal whose target is
inside the module (seen in RAM, batch 30). Calls into the EXE and GAME.BIN are absolute and
are listed with the constant a1 seen just before them (event numbers for the state machine
calls). The race effect table (GAME.BIN 0x800BE9D8, 5 x 68 callbacks) holds link addresses
for effects 21-59: each belongs to one character's module.

  python3 tools/re/mngcode.py              # summary of every module
  python3 tools/re/mngcode.py SA 2         # one module
  python3 tools/re/mngcode.py SA 2 --dis   # disassembly at the link address

For DOB modules it prints the object types that use the module (EXE table 0x800655A8), the
five callbacks of each type (GAME.BIN 0x800BF9C8 + type * 40: create, reset, tick, draw,
destroy, see items-triggers.md) and the circuits that contain such objects (chunk 1 of the .GT).

For SA modules it also prints each attack's entry function (the pointer after the four level
records of the character's attack, GAME.BIN 0x800BF170 + character * 176 + attack * 88 + 80)
and the effects that function attaches.
"""
import argparse
import collections
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.dirname(HERE))

import content  # noqa: E402
import describe  # noqa: E402
import make_mod  # noqa: E402
import mips  # noqa: E402
import mung  # noqa: E402

LINK = 0x800C9878
EFFECT_TABLE = 0x800BE9D8
FILES = {"SA": "/MANIACS/BIN/SA_BIN.MNG", "DOB": "/MANIACS/BIN/DOB_BIN.MNG"}
CHARACTERS = ["V4", "VORTEX", "TWISTER", "MESME", "WALDO", "PYRA", "BEATBOX", "MAW MAW",
              "DYNAMO", "ROACH", "TOXIN", "PROJECT X"]
# calls whose a1 is worth showing (event, effect id, reason, voice)
WATCH = {0x800A448C: "RacerControlStateLow", 0x800A44E8: "RacerControlState",
         0x800532A0: "StateMachineRequest", 0x800A7FB4: "RacerStun", 0x800A1150: "RacerFallOut",
         0x800AB908: "RacerEffectAttach", 0x800B3B70: "RacerRumble"}


def modules(track1, kind):
    d = make_mod.Disc(track1)
    lba, size = d.find(FILES[kind])
    m = mung.parse(d.read(lba, size))
    out = []
    for i, (vram, sound, data) in enumerate(m["blocks"]):
        chunks = mung.data_chunks(data)
        t, cnt, off, ln = chunks[0]
        out.append((i, data[off + 12:off + ln]))
    return out


def calls(payload):
    """[(target, a1 constant or None)] for every jal in the module"""
    w = lambda k: struct.unpack_from("<I", payload, k)[0]
    out = []
    for k in range(8, len(payload) - 3, 4):
        x = w(k)
        if x >> 26 != 3:
            continue
        a1 = None
        for j in range(-8, 2):
            if 8 <= k + 4 * j < len(payload) - 3:
                s = mips.dis(0, w(k + 4 * j))
                if s.startswith(("addiu a1,zero,", "ori a1,zero,")):
                    a1 = int(s.split(",")[-1], 0)
        out.append((0x80000000 | ((x & 0x3FFFFFF) << 2), a1))
    return out


def summary(i, kind, payload):
    c = collections.Counter()
    for t, a1 in calls(payload):
        if t in WATCH:
            c["%s(%s)" % (WATCH[t], "?" if a1 is None else a1)] += 1
    ident = struct.unpack_from("<I", payload, 0)[0]
    who = " %s" % CHARACTERS[i] if kind == "SA" else ""
    return "%s %2d%s: id %d, %d bytes; %s" % (kind, i, who, ident, len(payload),
                                             ", ".join("%s x%d" % (k, n) if n > 1 else k for k, n in sorted(c.items())) or "-")


def effects(track1, payload):
    """{effect id: {slot: link address}} for the race effects this module attaches whose
    callbacks are inside it"""
    g = describe.Game(track1)
    attached = {a1 for t, a1 in calls(payload) if t == 0x800AB908 and a1 is not None}
    out = {}
    for e in sorted(attached):
        cbs = {}
        for t, slot in zip((0, 3, 1, 2, 4), ("start", "end", "update", "draw", "timer")):
            # set struct GAME.BIN 0x800BEF28: +0 start, +4 end, +8 update, +0xC draw, +0x10 timer;
            # the tables lie in memory in the order start, update, draw, end, timer
            a = g.word("GAME.BIN", EFFECT_TABLE + 0x110 * t + 4 * e)
            if a:
                cbs[slot] = a
        if cbs and all(8 <= a - LINK < len(payload) for a in cbs.values()):
            out[e] = cbs
    return out


ATTACK_RECORDS = 0x800BF170


def attack_functions(track1):
    """[(character, attack 1 or 2, link address)]: the function after the four level records of
    each charge attack (GAME.BIN record table, 12 characters x 2 attacks x 88 bytes)"""
    g = describe.Game(track1)
    return [(c, v + 1, g.word("GAME.BIN", ATTACK_RECORDS + c * 176 + v * 88 + 80))
            for c in range(12) for v in range(2)]


def attached_by(payload, addr):
    """effect ids passed to RacerEffectAttach by the function at addr (a first `j` is followed,
    the scan stops at the first `jr ra`)"""
    w = lambda k: struct.unpack_from("<I", payload, k)[0]
    k = addr - LINK
    if w(k) >> 26 == 2:
        k = (0x80000000 | ((w(k) & 0x3FFFFFF) << 2)) - LINK
    out = []
    while k < len(payload) - 3 and w(k) != 0x03E00008:
        if w(k) >> 26 == 3 and (0x80000000 | ((w(k) & 0x3FFFFFF) << 2)) == 0x800AB908:
            for j in range(-8, 2):
                s = mips.dis(0, w(k + 4 * j))
                if s.startswith(("addiu a1,zero,", "ori a1,zero,")):
                    out.append(int(s.split(",")[-1], 0))
                    break
        k += 4
    return out


OBJECT_TYPE_MODULE = 0x800655A8      # EXE: 68 signed bytes, DOB module of an object type or -1
OBJECT_HOOKS = 0x800BF9C8            # GAME.BIN: 40 bytes per type, 5 link addresses then 5 relocated
OBJECT_SLOTS = ("create", "reset", "tick", "draw", "destroy")


def object_types(track1):
    """{DOB module: [object types]} from the EXE table"""
    g = describe.Game(track1)
    base, img = g.seg["EXE"]
    out = {}
    for ty, m in enumerate(struct.unpack_from("<68b", img, OBJECT_TYPE_MODULE - base)):
        if m >= 0:
            out.setdefault(m, []).append(ty)
    return out


def object_slots(track1, ty):
    """the five callbacks (link addresses, 0 = none) of an object type, in OBJECT_SLOTS order"""
    g = describe.Game(track1)
    return [g.word("GAME.BIN", OBJECT_HOOKS + ty * 40 + 4 * k) for k in range(5)]


_CIRCUIT_OBJECTS = {}


def circuit_objects(track1):
    """{circuit file name: {object type: count}} read from chunk 1 of every .GT"""
    if track1 in _CIRCUIT_OBJECTS:
        return _CIRCUIT_OBJECTS[track1]
    d = make_mod.Disc(track1)
    exe = content.Exe(track1)
    out = {}
    for c in content.circuits(exe):
        name = c["file"]
        lba, size = d.find("/MANIACS/TRACK/%s.GT" % name)
        data = mung.parse(d.read(lba, size))["blocks"][0][2]
        count = collections.Counter()
        for t, cnt, off, ln in mung.data_chunks(data):
            if t == 1:
                k = off + 12
                for _ in range(cnt):
                    ty, sz = struct.unpack_from("<HH", data, k)
                    count[ty] += 1
                    k += sz
        out[name] = dict(count)
    _CIRCUIT_OBJECTS[track1] = out
    return out


def disassemble(payload):
    for k in range(0, len(payload) - 3, 4):
        w = struct.unpack_from("<I", payload, k)[0]
        print("%08X  %08X  %s" % (LINK + k, w, mips.dis(LINK + k, w)))


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("kind", nargs="?", choices=sorted(FILES))
    ap.add_argument("index", nargs="?", type=int)
    ap.add_argument("--dis", action="store_true")
    a = ap.parse_args(argv)
    t = describe.track()
    for kind in [a.kind] if a.kind else sorted(FILES, reverse=True):
        for i, p in modules(t, kind):
            if a.index is None or a.index == i:
                print(summary(i, kind, p))
                if kind == "SA":
                    for e, cbs in sorted(effects(t, p).items()):
                        print("    effect %d: %s" % (e, ", ".join("%s 0x%08X" % kv for kv in cbs.items())))
                if kind == "DOB":
                    use = circuit_objects(t)
                    for ty in object_types(t).get(i, []):
                        circuits = ", ".join("%s x%d" % (n, c[ty]) for n, c in use.items() if ty in c)
                        slots = ", ".join("%s %s" % (nm, "0x%08X" % a if a else "-")
                                          for nm, a in zip(OBJECT_SLOTS, object_slots(t, ty)))
                        print("    type %d: %s; circuits: %s" % (ty, slots, circuits or "none"))
                if kind == "SA":
                    for c, v, fn in attack_functions(t):
                        if c == i:
                            print("    attack %d: function 0x%08X attaches effect(s) %s" % (
                                v, fn, ", ".join(map(str, attached_by(p, fn))) or "-"))
                if a.dis:
                    disassemble(p)
    return 0


if __name__ == "__main__":
    sys.exit(main())
