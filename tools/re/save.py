#!/usr/bin/env python3
"""Read and edit the game's save (the player's own memory card image, 128 KB .mcd).

  save.py show saves/card1.mcd [--all]           options, progress per mode and character,
                                                 best times, what is unlocked
  save.py unlock IN.mcd OUT.mcd [--mode 0,2,3] [--character 0] [--circuits 0-36] [--level 1]
                                                 mark circuits as won (sets the 2-bit flags) and
                                                 write a new card with a valid checksum

The save file is BESLES-01921-MANAICS: a 512-byte header (title, icon), then one profile of
1080 bytes (the game keeps 8 in RAM at 0x80065DBC + 1080 * profile), then the checksum as text.
Layout and the unlock rules: docs/agent/decomp/save-data.md. OUT must differ from IN; nothing
is written into the repo unless asked. Circuit and character names come from the disc when it
is found (disc/ or MM_TRACK1). Standard library only.
"""
import argparse
import glob
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))

FILE_NAME = b"BESLES-01921-MANAICS"
BLOCK = 8192
HEADER = 512
PROFILE = 1080
OPTIONS = 20                    # +0x00: copy of the options (game state +0x39C..+0x3AF)
PROGRESS = 0x14                 # 5 modes x 12 characters x 48 circuits x 2 bits
MODES, CHARACTERS, SLOTS = 5, 12, 48
RECORDS = 0x2E4                 # 41 x {s32 best time, u8 character, 3 bytes}
N_CIRCUITS = 41
NO_TIME = 0x7FFFFFFF
UNLOCK_MODES = (0, 2, 3)        # modes that count for unlocks


def checksum_text(data):
    """What the game appends after the profile: sprintf("%x", (signed char) xor of the bytes).
    A negative xor prints as 8 characters (ffffffXX); the loader compares the first 2 only."""
    x = 0
    for b in data:
        x ^= b
    return ("%x" % (x if x < 128 else 0xFFFFFF00 | x)).encode()


def find_save(card):
    """(offset of the save's first block in the card, directory frame index) or None."""
    if len(card) != 128 * 1024:
        raise ValueError("not a 128 KB memory card image (%d bytes)" % len(card))
    for i in range(1, 16):
        e = card[0x80 * i:0x80 * i + 0x80]
        if struct.unpack_from("<I", e, 0)[0] == 0x51 and e[10:30] == FILE_NAME:
            return BLOCK * i, i
    return None


def profile(card):
    where = find_save(card)
    if not where:
        raise ValueError("no %s save on this card" % FILE_NAME.decode())
    o = where[0] + HEADER
    return card[o:o + PROFILE], card[o + PROFILE:o + PROFILE + 9].split(b"\0")[0]


def with_profile(card, data):
    o = find_save(card)[0] + HEADER
    tail = checksum_text(data) + b"\0"
    out = bytearray(card)
    out[o:o + PROFILE] = data
    out[o + PROFILE:o + PROFILE + len(tail)] = tail
    return bytes(out)


def flag(data, mode, character, circuit):
    o = PROGRESS + mode * 144 + character * 12 + 4 * (circuit // 16)
    return (struct.unpack_from("<I", data, o)[0] >> (2 * (circuit % 16))) & 3


def set_flag(data, mode, character, circuit, value):
    o = PROGRESS + mode * 144 + character * 12 + 4 * (circuit // 16)
    w = struct.unpack_from("<I", data, o)[0]
    sh = 2 * (circuit % 16)
    struct.pack_into("<I", data, o, (w & ~(3 << sh)) | ((value & 3) << sh))


def won_any(data, mode, circuit):
    """The game's 0x80042B0C: the flags of every character OR-ed together."""
    v = 0
    for c in range(CHARACTERS):
        v |= flag(data, mode, c, circuit)
    return v


def unlocks(data):
    """What this one profile unlocks, by the rules of the EXE (save-data.md). The game also
    counts the 7 other profiles in RAM (other players' cards) for circuits and characters."""
    def group(first, mode):
        return all(won_any(data, mode, c) & 1 for c in range(first, first + 4))
    out = {}
    for k in range(4):
        out["circuit %d" % (33 + k)] = any(group(8 * k, m) for m in UNLOCK_MODES)
        out["character %d" % (8 + k)] = any(group(8 * k + 4, m) for m in UNLOCK_MODES)
        out["feature %d" % (8 + k)] = any(all(won_any(data, m, k + 4 * j) & 1 for j in range(8))
                                          for m in UNLOCK_MODES)
    return out


def names():
    track1 = os.environ.get("MM_TRACK1") or next(iter(glob.glob(
        os.path.join(os.path.dirname(os.path.dirname(HERE)), "disc", "*Track 1*.bin"))), None)
    if not track1:
        return None, None
    sys.path.insert(0, HERE)
    import content
    exe = content.Exe(track1)
    return [c["name"] for c in content.circuits(exe)], content.characters(exe)


def show(data, stored, circuit_names=None, character_names=None, all_rows=False):
    cn = circuit_names or ["circuit %d" % i for i in range(N_CIRCUITS)]
    ch = character_names or ["character %d" % i for i in range(CHARACTERS)]
    good = stored[:2] == checksum_text(data)[:2]
    print("checksum %s (stored %s): %s" % (checksum_text(data).decode(), stored.decode("latin1"),
                                         "ok" if good else "BAD, the game refuses this save"))
    print("options +0x00:", data[:OPTIONS].hex(" "))
    for m in range(MODES):
        rows = []
        for c in range(CHARACTERS):
            won = [i for i in range(SLOTS) if flag(data, m, c, i)]
            if won or all_rows:
                rows.append("  %-10s %s" % (ch[c], ", ".join(
                    "%d%s" % (i, "" if flag(data, m, c, i) == 1 else "(x%d)" % flag(data, m, c, i))
                    for i in won) or "-"))
        print("mode %d: %s" % (m, "" if rows else "nothing won"))
        for r in rows:
            print(r)
    times = [(i, struct.unpack_from("<iB", data, RECORDS + 8 * i)) for i in range(N_CIRCUITS)]
    times = [(i, t, c) for i, (t, c) in times if t != NO_TIME]
    print("best times: %s" % ("none" if not times else ""))
    for i, t, c in times:
        print("  %-22s %d (%s)" % (cn[i], t, ch[c] if c < CHARACTERS else c))
    extra = struct.unpack_from("<BxxxII", data, 0x42C)
    print("+0x42C %d, +0x430 0x%X, +0x434 announced unlocks 0x%X" % extra)
    for k, v in unlocks(data).items():
        label = k
        if k.startswith("circuit"):
            label = "%s (%s)" % (k, cn[int(k.split()[1])])
        elif k.startswith("character"):
            label = "%s (%s)" % (k, ch[int(k.split()[1])])
        print("  %-36s %s" % (label, "unlocked" if v else "locked"))


def parse_range(text):
    out = []
    for part in text.split(","):
        a, _, b = part.partition("-")
        out += list(range(int(a), int(b or a) + 1))
    return out


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    sub = ap.add_subparsers(dest="cmd", required=True)
    s = sub.add_parser("show")
    s.add_argument("card")
    s.add_argument("--all", action="store_true", help="list characters with nothing won too")
    s = sub.add_parser("unlock")
    s.add_argument("card")
    s.add_argument("out")
    s.add_argument("--mode", default="0,2,3")
    s.add_argument("--character", default="0")
    s.add_argument("--circuits", default="0-36")
    s.add_argument("--level", type=int, default=1, choices=(1, 2, 3))
    a = ap.parse_args(argv)
    with open(a.card, "rb") as fh:
        card = fh.read()
    data, stored = profile(card)
    if a.cmd == "show":
        show(data, stored, *names(), all_rows=a.all)
        return 0
    if os.path.abspath(a.out) == os.path.abspath(a.card):
        sys.exit("write to a new file: OUT must differ from IN")
    data = bytearray(data)
    for m in parse_range(a.mode):
        for c in parse_range(a.character):
            for i in parse_range(a.circuits):
                set_flag(data, m, c, i, max(flag(data, m, c, i), a.level))
    with open(a.out, "wb") as fh:
        fh.write(with_profile(card, bytes(data)))
    print("written", a.out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
