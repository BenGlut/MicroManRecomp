#!/usr/bin/env python3
"""Run edited game files in the real game, headless, on a TEST COPY of the project (never the
player's own build: its mods/state.toml stays untouched).

  testgame.py copy  ~/mm-test                    make a test copy (rsync of this checkout,
                                                 without the big intermediate folders)
  testgame.py enable ~/mm-test reforged.test.x  reset mods/state.toml to stock, enable those
  testgame.py reset ~/mm-test                    back to the stock mods/state.toml
  testgame.py race ~/mm-test out/shot --shots 20 --step 1.0 --delay 8 [--ram]
        boot headless, press through the intro to the main menu, idle into the demo race
        (Straight n Marrow = TRACK/GREENHOU.GT, its racers change every run), wait until
        the circuit is loaded (RAM 0x80065050 != 0), wait --delay s, take --shots
        screenshots every --step s (out_1.png ...), with --ram also dump main RAM (2 MB) to
        out.ram; the log goes to out.log
  testgame.py tile out.png a.png b.png ...       put PNGs side by side

The demo AI differs from run to run: compare runs at the start countdown (fixed camera).
Uses the runtime's debug server (PSX_DEBUG_SERVER=1, JSON lines on --debug-port).
Standard library only.
"""
import argparse
import json
import os
import shutil
import socket
import struct
import subprocess
import sys
import time
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
CUE = "Micro Maniacs (Europe) (En,Fr,De,Es,It).cue"
EXCLUDE = ["build-8p", "build-recompiler", "generated", ".git", "console", "psxrecomp/.git"]


def state_paths(copy):
    st = os.path.join(copy, "build-release", "mods", "state.toml")
    return st, st + ".stock"


def cmd_copy(a):
    os.makedirs(a.dest, exist_ok=True)
    args = ["rsync", "-a", "--delete"] + sum([["--exclude", e] for e in EXCLUDE], []) + [REPO + "/", a.dest + "/"]
    subprocess.check_call(args)
    st, stock = state_paths(a.dest)
    if os.path.exists(st) and not os.path.exists(stock):
        shutil.copy(st, stock)
    print("test copy ready:", a.dest)


def cmd_reset(a):
    st, stock = state_paths(a.copy)
    shutil.copy(stock, st)


def cmd_enable(a):
    cmd_reset(a)
    st, _ = state_paths(a.copy)
    with open(st, "a") as fh:
        for pid in a.ids:
            fh.write('\n[[package]]\nid = "%s"\nversion = "0.1.0"\n\n[[feature]]\npackage_id = "%s"\n'
                     'id = "test"\nenabled = true\n' % (pid, pid))


class Debug:
    def __init__(self, port):
        self.port, self.n = port, 0

    def q(self, cmd, **kw):
        self.n += 1
        msg = dict(id=self.n, cmd=cmd, **kw)
        try:
            with socket.create_connection(("localhost", self.port), timeout=10) as s:
                s.sendall((json.dumps(msg) + "\n").encode())
                buf = b""
                while not buf.endswith(b"\n"):
                    part = s.recv(1 << 20)
                    if not part:
                        break
                    buf += part
            return json.loads(buf.decode().splitlines()[0]) if buf else None
        except (OSError, ValueError):
            return None


PAD_START, PAD_CROSS = 0xFFF7, 0xBFFF


def cmd_race(a):
    out = os.path.abspath(a.out)
    os.makedirs(os.path.dirname(out), exist_ok=True)
    env = dict(os.environ, PSX_DEBUG_SERVER="1", PSX_HOST_MUTE="1")
    disc = os.path.join(REPO, "disc", CUE)
    with open(out + ".log", "w") as log:
        p = subprocess.Popen(["./build-release/Micro_Maniacs__Recompiled", "--no-launcher", "--headless",
                              "--game", "game.toml", "--disc", disc, "--debug-port", str(a.port)],
                             cwd=a.copy, env=env, stdout=log, stderr=subprocess.STDOUT)
    d = Debug(a.port)
    try:
        for _ in range(60):
            if d.q("ping"):
                break
            time.sleep(0.5)
        d.q("turbo", enabled=1)
        # The debug server sends the word as is to the pad, which is active low: a pressed
        # button is a 0 bit (Start = 0xFFF7, Cross = 0xBFFF). Passing the button's bit alone
        # presses every other button instead.
        for _ in range(14):                    # Start through the intro and the title
            time.sleep(3)
            d.q("press", buttons=PAD_START, frames=4)
        time.sleep(2)
        d.q("press", buttons=PAD_CROSS, frames=4)   # Cross once: the language, then idle on
                                                    # the main menu until the demo starts
        for _ in range(120):                   # idle until the demo race has its circuit
            time.sleep(2)
            r = d.q("read_ram", addr="0x80065050", len=4)
            if r and r.get("hex", "00000000") != "00000000":
                break
        time.sleep(a.delay)
        for k in range(1, a.shots + 1):
            time.sleep(a.step)
            d.q("screenshot_file", path="%s_%d.png" % (out, k))
        if a.ram:
            buf = b""
            for k in range(32):
                r = d.q("read_ram", addr="0x%08X" % (0x80000000 + k * 65536), len=65536)
                buf += bytes.fromhex(r["hex"])
            with open(out + ".ram", "wb") as fh:
                fh.write(buf)
        d.q("quit")
        time.sleep(2)
    finally:
        p.kill()
    print("done:", out)


def read_png(path):
    data, i, idat = open(path, "rb").read(), 8, b""
    while i < len(data):
        ln, = struct.unpack(">I", data[i:i + 4])
        t, c = data[i + 4:i + 8], data[i + 8:i + 8 + ln]
        if t == b"IHDR":
            w, h, ct = struct.unpack(">II", c[:8]) + (c[9],)
        elif t == b"IDAT":
            idat += c
        i += 12 + ln
    raw, bpp = zlib.decompress(idat), (3 if ct == 2 else 4)
    stride, rows, prev, p = w * bpp, [], bytearray(w * bpp), 0
    for _ in range(h):
        f, line = raw[p], bytearray(raw[p + 1:p + 1 + stride])
        p += 1 + stride
        for x in range(stride):
            left = line[x - bpp] if x >= bpp else 0
            up, ul = prev[x], (prev[x - bpp] if x >= bpp else 0)
            if f == 1:
                line[x] = (line[x] + left) & 255
            elif f == 2:
                line[x] = (line[x] + up) & 255
            elif f == 3:
                line[x] = (line[x] + (left + up) // 2) & 255
            elif f == 4:
                pa, pb, pc = abs(up - ul), abs(left - ul), abs(left + up - 2 * ul)
                line[x] = (line[x] + (left if pa <= pb and pa <= pc else up if pb <= pc else ul)) & 255
        rows.append(bytes(line) if bpp == 3 else bytes(v for k in range(w) for v in line[4 * k:4 * k + 3]))
        prev = line
    return w, h, rows


def cmd_tile(a):
    ims = [read_png(p) for p in a.pngs]
    h = min(i[1] for i in ims)
    rows = [b"".join(i[2][y] for i in ims) for y in range(h)]
    w = sum(i[0] for i in ims)

    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
    with open(a.out, "wb") as fh:
        fh.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
                 + chunk(b"IDAT", zlib.compress(b"".join(b"\0" + r for r in rows), 9)) + chunk(b"IEND", b""))


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    sub = ap.add_subparsers(dest="cmd", required=True)
    s = sub.add_parser("copy"); s.add_argument("dest"); s.set_defaults(fn=cmd_copy)
    s = sub.add_parser("reset"); s.add_argument("copy"); s.set_defaults(fn=cmd_reset)
    s = sub.add_parser("enable"); s.add_argument("copy"); s.add_argument("ids", nargs="+"); s.set_defaults(fn=cmd_enable)
    s = sub.add_parser("race")
    s.add_argument("copy"); s.add_argument("out")
    s.add_argument("--port", type=int, default=45490)
    s.add_argument("--shots", type=int, default=16)
    s.add_argument("--step", type=float, default=1.0)
    s.add_argument("--delay", type=float, default=0)
    s.add_argument("--ram", action="store_true")
    s.set_defaults(fn=cmd_race)
    s = sub.add_parser("tile"); s.add_argument("out"); s.add_argument("pngs", nargs="+"); s.set_defaults(fn=cmd_tile)
    a = ap.parse_args(argv)
    a.fn(a)
    return 0


if __name__ == "__main__":
    sys.exit(main())
