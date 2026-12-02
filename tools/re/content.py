#!/usr/bin/env python3
"""The game's content tables, read from the player's disc (EXE data): circuits (display name,
file, character set), character sets (.GC files) and character names.

  content.py circuits | sets | characters | music   (--track1 or MM_TRACK1, default disc/*Track 1*)

Addresses and meaning: docs/agent/decomp/content-tables.md. Standard library only.
"""
import argparse
import glob
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import funcs  # noqa: E402

CIRCUITS, N_CIRCUITS = 0x8006581C, 41
SETS, N_SETS = 0x8006804C, 4
NAMES, N_NAMES = 0x80067F88, 12
MUSIC = 0x800BE45C              # GAME.BIN: one byte per circuit, (file << 3) | XA channel
MUSIC_FILES = ["\\MANIACS\\MUSIC1.XA;1", "\\MANIACS\\MUSIC2.XA;1"]


class Exe:
    def __init__(self, track1):
        for name, base, img in funcs.segments(track1):
            if name == "EXE":
                self.base, self.img = base, img

    def word(self, a):
        return struct.unpack_from("<I", self.img, a - self.base)[0]

    def string(self, a):
        o = a - self.base
        return self.img[o:self.img.index(b"\0", o)].decode("latin1")


def circuits(exe):
    out = []
    for i in range(N_CIRCUITS):
        a = CIRCUITS + 12 * i
        out.append({"index": i, "name": exe.string(exe.word(a)), "file": exe.string(exe.word(a + 4)),
                    "flags": exe.word(a + 8), "set": exe.word(a + 8) & 0xF})
    return out


def character_sets(exe):
    return [exe.string(exe.word(SETS + 4 * i)) for i in range(N_SETS)]


def characters(exe):
    return [exe.string(exe.word(NAMES + 4 * i)) for i in range(N_NAMES)]


def circuit_music(track1):
    """[(file name, XA channel)] per circuit, from the race overlay's table read by
    MusicPlayForCircuit (GAME.BIN 0x800A47F4)."""
    for name, base, img in funcs.segments(track1):
        if name == "GAME.BIN":
            raw = img[MUSIC - base:MUSIC - base + N_CIRCUITS]
            return [(MUSIC_FILES[b >> 3], b & 7) for b in raw]
    raise ValueError("no GAME.BIN on this disc")


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("what", choices=["circuits", "sets", "characters", "music"])
    ap.add_argument("--track1", default=os.environ.get("MM_TRACK1") or next(iter(glob.glob(
        os.path.join(funcs.REPO, "disc", "*Track 1*.bin"))), None))
    a = ap.parse_args(argv)
    if not a.track1:
        sys.exit("no data track: put it in disc/ or pass --track1")
    exe = Exe(a.track1)
    if a.what == "circuits":
        sets = character_sets(exe)
        for c in circuits(exe):
            print("%2d  %-20s %-9s flags %#04x  %s" % (c["index"], c["name"], c["file"], c["flags"],
                                                    sets[c["set"]].split("\\")[-1].split(";")[0]))
    elif a.what == "music":
        for c, (f, ch) in zip(circuits(exe), circuit_music(a.track1)):
            print("%2d  %-20s %s channel %d" % (c["index"], c["name"], f.split("\\")[-1].split(";")[0], ch))
    elif a.what == "sets":
        print("\n".join(character_sets(exe)))
    else:
        print("\n".join("%2d %s" % (i, n) for i, n in enumerate(characters(exe))))


if __name__ == "__main__":
    sys.exit(main())
