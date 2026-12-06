"""Hand-decompiled C (mods/plugins/mmr_decomp_core.c) against the data formats.

The C core is built as a shared library (skipped without a C compiler) and run on a
guest-memory image holding the floor pattern tables of every circuit on the player's disc
(skipped without the disc) or of a synthetic table.
"""
import ctypes
import os
import random
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.dirname(HERE))
import mung  # noqa: E402
import test_disc  # noqa: E402

CC = shutil.which("cc") or shutil.which("gcc") or shutil.which("clang")
READ_W = ctypes.CFUNCTYPE(ctypes.c_uint32, ctypes.c_uint32)
READ_H = ctypes.CFUNCTYPE(ctypes.c_uint16, ctypes.c_uint32)
READ_B = ctypes.CFUNCTYPE(ctypes.c_uint8, ctypes.c_uint32)


WRITE_W = ctypes.CFUNCTYPE(None, ctypes.c_uint32, ctypes.c_uint32)
WRITE_H = ctypes.CFUNCTYPE(None, ctypes.c_uint32, ctypes.c_uint16)
WRITE_B = ctypes.CFUNCTYPE(None, ctypes.c_uint32, ctypes.c_uint8)


class Guest(ctypes.Structure):
    _fields_ = [("read_word", READ_W), ("read_half", READ_H), ("read_byte", READ_B),
                ("write_word", WRITE_W), ("write_half", WRITE_H), ("write_byte", WRITE_B)]


class Ram:
    """2 MB of guest RAM (KSEG0 and mirrors masked), as the C core's reader/writer and as
    the memory of the MIPS interpreter below."""
    SIZE = 0x200000

    def __init__(self):
        self.m = bytearray(self.SIZE)

    def copy(self):
        r = Ram()
        r.m[:] = self.m
        return r

    def load(self, addr, data):
        off = addr & 0x1FFFFF
        self.m[off:off + len(data)] = data

    def rd(self, addr, n):
        off = addr & 0x1FFFFF
        return int.from_bytes(self.m[off:off + n], "little") if off + n <= self.SIZE else 0

    def wr(self, addr, n, v):
        off = addr & 0x1FFFFF
        if off + n <= self.SIZE:
            self.m[off:off + n] = (v & ((1 << (8 * n)) - 1)).to_bytes(n, "little")

    def guest(self):
        g = Guest(READ_W(lambda a: self.rd(a, 4)), READ_H(lambda a: self.rd(a, 2)), READ_B(lambda a: self.rd(a, 1)),
                  WRITE_W(lambda a, v: self.wr(a, 4, v)), WRITE_H(lambda a, v: self.wr(a, 2, v)),
                  WRITE_B(lambda a, v: self.wr(a, 1, v)))
        return g


SENTINEL = 0xDEAD0000


def s32(x):
    x &= 0xFFFFFFFF
    return x - (1 << 32) if x & 0x80000000 else x


def run_mips(ram, pc, args, limit=2000):
    """Run the ORIGINAL MIPS code found in `ram` from `pc` with a0..a3 = args until it
    returns to the sentinel; returns v0. A small R3000 interpreter (integer subset, branch
    delay slots, hi/lo) so the C is compared with the real instructions from the disc."""
    r = [0] * 32
    for i, a in enumerate(args):
        r[4 + i] = a & 0xFFFFFFFF
    r[29] = 0x801F0000
    r[31] = SENTINEL
    hi = lo = 0
    npc = pc + 4
    for _ in range(limit):
        if pc == SENTINEL:
            return r[2]
        x = ram.rd(pc, 4)
        op, rs, rt, rd, sh, fn = x >> 26, (x >> 21) & 31, (x >> 16) & 31, (x >> 11) & 31, (x >> 6) & 31, x & 63
        imm = x & 0xFFFF
        simm = imm - 0x10000 if imm & 0x8000 else imm
        tgt = None                                   # branch / jump target, taken after the delay slot
        a, b = r[rs], r[rt]
        w = None                                     # (register, value)
        if op == 0:
            if fn == 0: w = (rd, b << sh)
            elif fn == 2: w = (rd, b >> sh)
            elif fn == 3: w = (rd, s32(b) >> sh)
            elif fn == 4: w = (rd, b << (a & 31))
            elif fn == 6: w = (rd, b >> (a & 31))
            elif fn == 7: w = (rd, s32(b) >> (a & 31))
            elif fn == 8: tgt = a
            elif fn == 0x10: w = (rd, hi)
            elif fn == 0x12: w = (rd, lo)
            elif fn == 0x18:
                p = s32(a) * s32(b); lo, hi = p & 0xFFFFFFFF, (p >> 32) & 0xFFFFFFFF
            elif fn == 0x19:
                p = a * b; lo, hi = p & 0xFFFFFFFF, p >> 32
            elif fn == 0x1A:
                if s32(b) == 0:
                    raise AssertionError("division by zero in the original")
                q = abs(s32(a)) // abs(s32(b))
                q = q if (s32(a) < 0) == (s32(b) < 0) else -q
                lo, hi = q & 0xFFFFFFFF, (s32(a) - q * s32(b)) & 0xFFFFFFFF
            elif fn in (0x20, 0x21): w = (rd, a + b)
            elif fn in (0x22, 0x23): w = (rd, a - b)
            elif fn == 0x24: w = (rd, a & b)
            elif fn == 0x25: w = (rd, a | b)
            elif fn == 0x26: w = (rd, a ^ b)
            elif fn == 0x27: w = (rd, ~(a | b))
            elif fn == 0x2A: w = (rd, int(s32(a) < s32(b)))
            elif fn == 0x2B: w = (rd, int(a < b))
            else: raise AssertionError("opcode %08X at %08X" % (x, pc))
        elif op == 1:
            if (rt & 1) == (s32(a) >= 0): tgt = npc + 4 * simm
            if rt in (0x10, 0x11): raise AssertionError("bal")
        elif op == 2: tgt = (npc & 0xF0000000) | ((x & 0x3FFFFFF) << 2)
        elif op == 4:
            if a == b: tgt = npc + 4 * simm
        elif op == 5:
            if a != b: tgt = npc + 4 * simm
        elif op == 6:
            if s32(a) <= 0: tgt = npc + 4 * simm
        elif op == 7:
            if s32(a) > 0: tgt = npc + 4 * simm
        elif op in (8, 9): w = (rt, a + simm)
        elif op == 10: w = (rt, int(s32(a) < simm))
        elif op == 11: w = (rt, int(a < (simm & 0xFFFFFFFF)))
        elif op == 12: w = (rt, a & imm)
        elif op == 13: w = (rt, a | imm)
        elif op == 14: w = (rt, a ^ imm)
        elif op == 15: w = (rt, imm << 16)
        elif op == 0x20: v = ram.rd(a + simm, 1); w = (rt, v - 256 if v & 0x80 else v)
        elif op == 0x21: v = ram.rd(a + simm, 2); w = (rt, v - 65536 if v & 0x8000 else v)
        elif op == 0x23: w = (rt, ram.rd(a + simm, 4))
        elif op == 0x24: w = (rt, ram.rd(a + simm, 1))
        elif op == 0x25: w = (rt, ram.rd(a + simm, 2))
        elif op == 0x28: ram.wr(a + simm, 1, b)
        elif op == 0x29: ram.wr(a + simm, 2, b)
        elif op == 0x2B: ram.wr(a + simm, 4, b)
        else: raise AssertionError("opcode %08X at %08X" % (x, pc))
        if w and w[0]:
            r[w[0]] = w[1] & 0xFFFFFFFF
        pc, npc = npc, (tgt if tgt is not None else npc + 4)   # a taken branch runs its delay slot first
    raise AssertionError("did not return")


@unittest.skipUnless(CC, "no C compiler")
class Decomp(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.mkdtemp()
        lib = os.path.join(cls.tmp, "core.so")
        src = os.path.join(REPO, "mods", "plugins", "mmr_decomp_core.c")
        subprocess.check_call([CC, "-shared", "-fPIC", "-O2", "-o", lib, src])
        cls.core = ctypes.CDLL(lib)
        cls.core.mmr_pattern_byte.restype = ctypes.c_int

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp)

    def run_core(self, mem, table, pattern, sub):
        ram = Ram()
        ram.m[:len(mem)] = mem
        g = ram.guest()
        out = ctypes.c_uint32(0xDEAD)
        ok = self.core.mmr_pattern_byte(ctypes.byref(g), table, pattern, sub, ctypes.byref(out))
        return ok, out.value

    def memory(self, patterns, count, table=0x80065340, at=0x80100000):
        mem = bytearray(0x110000)
        struct.pack_into("<IH", mem, table - 0x80000000, at if patterns is not None else 0, count)
        if patterns:
            mem[at - 0x80000000:at - 0x80000000 + len(patterns)] = patterns
        return mem

    def test_synthetic(self):
        pats = bytes(range(256)) * 2                      # 8 patterns of 64 bytes
        mem = self.memory(pats, 8)
        for p in range(8):
            for sub in (0, 1, 63, 0x105):                 # sub is masked to a byte
                self.assertEqual(self.run_core(mem, 0x80065340, p, sub), (1, pats[p * 64 + (sub & 0xFF)]))
        self.assertEqual(self.run_core(mem, 0x80065340, 8, 0), (1, 0))          # out of range -> 0
        self.assertEqual(self.run_core(mem, 0x80065340, 0x10002, 5), (1, pats[2 * 64 + 5]))  # u16 mask
        self.assertEqual(self.run_core(self.memory(None, 0), 0x80065340, 0, 0)[0], 0)  # decline

    @unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
    def test_every_circuit(self):
        n = 0
        for p in test_disc.circuits():
            data = mung.parse(test_disc.read(p), p)["blocks"][0][2]
            for ctype, table in ((20, 0x80065338), (21, 0x80065340)):
                chunk = [(c, data[o + 12:o + ln]) for t, c, o, ln in mung.data_chunks(data) if t == ctype]
                if not chunk:
                    continue
                count, pats = chunk[0]
                mem = self.memory(pats, count, table)
                for pat in range(count + 1):
                    for sub in range(64):
                        want = pats[pat * 64 + sub] if pat < count else 0
                        self.assertEqual(self.run_core(mem, table, pat, sub), (1, want))
                        n += 1
        self.assertGreater(n, 100000)


def exe_image():
    d = test_disc.disc()[0]
    lba, size = d.find("/SLES_019.21")
    exe = d.read(lba, size)
    return struct.unpack_from("<I", exe, 0x18)[0], exe[0x800:]


def game_bin():
    for p, _, _ in test_disc.disc()[1]:
        if p.endswith("/BIN/GAME.BIN"):
            return test_disc.read(p)
    raise KeyError("GAME.BIN")


STATE = 0x80065A0C


@unittest.skipUnless(CC, "no C compiler")
@unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
class DecompBatch2(unittest.TestCase):
    """Each C function runs on the same guest memory as the ORIGINAL MIPS code (executed by
    the interpreter above from the EXE / GAME.BIN bytes of the disc): v0 and every byte of
    memory must come out identical, on random inputs plus every edge case."""

    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.mkdtemp()
        lib = os.path.join(cls.tmp, "core.so")
        src = os.path.join(REPO, "mods", "plugins", "mmr_decomp_core.c")
        subprocess.check_call([CC, "-std=c99", "-Wall", "-Werror", "-shared", "-fPIC", "-O2", "-o", lib, src])
        cls.core = ctypes.CDLL(lib)
        u32 = ctypes.c_uint32
        for name in ("mmr_fix_div", "mmr_vec_div", "mmr_feature_on"):
            getattr(cls.core, name).restype = ctypes.c_int
        for name in ("mmr_vec_scale", "mmr_vec_dot", "mmr_pad_action", "mmr_node_get", "mmr_material_get",
                     "mmr_racer_set_move_mode", "mmr_poly_trigger", "mmr_poly_material"):
            getattr(cls.core, name).restype = u32
        base, img = exe_image()
        cls.base = Ram()
        cls.base.load(base, img)
        cls.base.load(0x80084B40, game_bin())          # the race overlay slot
        cls.rng = random.Random(20261206)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp)

    def check(self, ram, entry, args, call, v0=True):
        """Original MIPS on one copy of `ram`, the C (`call(guest)` -> v0) on another."""
        ref = ram.copy()
        want = run_mips(ref, entry, args)
        got = ram.copy()
        have = call(got.guest())
        if v0:
            self.assertEqual(have, want, "v0 for %s" % [hex(a) for a in args])
        self.assertEqual(got.m == ref.m, True, "memory differs for %s" % [hex(a) for a in args])
        return want

    def rnd32(self):
        r = self.rng
        return r.choice([0, 1, 0xFFFFFFFF, 0x7FFFFFFF, 0x80000000, 0x1000, 0xFFFFF000, 0x1000000,
                         r.getrandbits(32), r.getrandbits(20), -r.getrandbits(20) & 0xFFFFFFFF, r.getrandbits(32)])

    def vectors(self, ram, n=3):
        """n random vectors at random 4-byte aligned addresses (they may overlap)."""
        addrs = [0x80100000 + 4 * self.rng.randrange(0, 40) for _ in range(n)]
        for a in addrs:
            for k in range(3):
                ram.wr(a + 4 * k, 4, self.rnd32())
        return addrs

    def test_fix_div(self):
        fd = self.core.mmr_fix_div
        out = ctypes.c_uint32()
        self.assertEqual(fd(0x1000, 0x2000, ctypes.byref(out)), 1)
        self.assertEqual(out.value, 0x800)                 # 1.0 / 2.0 = 0.5 in 20.12
        self.assertEqual(fd(0x1000, 0, ctypes.byref(out)), 0)   # divide by zero: declined
        ram = self.base
        for _ in range(3000):
            a, b = self.rnd32(), self.rnd32() or 1
            want = run_mips(ram.copy(), 0x80019CDC, (a, b))
            self.assertEqual(fd(a, b, ctypes.byref(out)), 1)
            self.assertEqual(out.value, want, (hex(a), hex(b)))

    def test_vec_scale(self):
        for _ in range(1500):
            ram = self.base.copy()
            o, i, _x = self.vectors(ram)
            if self.rng.random() < 0.3:
                o = i                                       # out aliases in
            s = self.rnd32()
            self.check(ram, 0x8001A60C, (o, i, s), lambda g: self.core.mmr_vec_scale(ctypes.byref(g), o, i, s))

    def test_vec_div(self):
        q = ctypes.c_uint32()

        def call(g, o, i, d):
            self.assertEqual(self.core.mmr_vec_div(ctypes.byref(g), o, i, d, ctypes.byref(q)), 1)
            return q.value
        for _ in range(1500):
            ram = self.base.copy()
            o, i, _x = self.vectors(ram)
            if self.rng.random() < 0.3:
                o = i
            d = self.rnd32() or 3
            self.check(ram, 0x8001A684, (o, i, d), lambda g: call(g, o, i, d))
        g = self.base.copy().guest()                       # divide by zero: declined
        self.assertEqual(self.core.mmr_vec_div(ctypes.byref(g), 0x80100000, 0x80100010, 0, ctypes.byref(q)), 0)

    def test_vec_dot(self):
        for _ in range(1500):
            ram = self.base.copy()
            a, b, _x = self.vectors(ram)
            self.check(ram, 0x8001A6A0, (a, b), lambda g: self.core.mmr_vec_dot(ctypes.byref(g), a, b))

    def test_vec_cross(self):
        for _ in range(1500):
            ram = self.base.copy()
            a, b, o = self.vectors(ram)
            r = self.rng.random()
            if r < 0.15:
                o = a
            elif r < 0.3:
                o = b
            self.check(ram, 0x8001A520, (o, a, b),
                       lambda g: self.core.mmr_vec_cross(ctypes.byref(g), o, a, b), v0=False)

    def test_feature_on(self):
        out = ctypes.c_uint32()

        def call(g, n):
            self.assertEqual(self.core.mmr_feature_on(ctypes.byref(g), n, ctypes.byref(out)), 1)
            return out.value
        rng = self.rng
        seen = set()
        for k in range(6000):
            ram = self.base.copy()
            for off in (0x394, 0x398):
                ram.wr(STATE + off, 4, rng.choice([0, 0xFFFFFFFF, rng.getrandbits(32), rng.getrandbits(32)]))
            ram.wr(STATE + 4, 4, rng.choice([rng.getrandbits(32), rng.randrange(0, 0x200), rng.randrange(0, 64) | (rng.randrange(8) << 6)]))
            ram.wr(STATE + 0xC, 4, rng.getrandbits(32))
            if k % 3 == 0:                                  # random remap table, values around the 31-entry range
                for e in range(41):
                    ram.wr(0x80067FB8 + 4 * e, 4, rng.choice([rng.randrange(0, 45), rng.randrange(0, 5), rng.getrandbits(32)]))
            n = rng.choice([5, 5, 5, 5, rng.randrange(0, 48), rng.getrandbits(32), 37, 0x105])
            self.check(ram, 0x8002FB10, (n,), lambda g: call(g, n))
            seen.add((n == 5, (ram.rd(STATE + 4, 4) >> 6) & 7))
        self.assertGreater(len(seen), 8)
        # a jump-table entry the original does not have: declined, nothing written
        ram = self.base.copy()
        ram.wr(STATE + 4, 4, 7)                              # mode 0, index 7 - 1 = 6
        ram.wr(STATE + 0xC, 4, 0)
        ram.wr(0x80063C24 + 4 * 6, 4, 0x80012345)
        got = ram.copy()
        self.assertEqual(self.core.mmr_feature_on(ctypes.byref(got.guest()), 5, ctypes.byref(out)), 0)
        self.assertEqual(got.m == ram.m, True)

    def test_pad_action(self):
        rng = self.rng
        for _ in range(4000):
            ram = self.base.copy()
            for k in range(100):
                cur = rng.getrandbits(8)
                ram.wr(0x800763C8 + k, 1, cur)
                ram.wr(0x80076308 + k, 1, cur if rng.random() < 0.4 else rng.getrandbits(8))
            player = rng.choice([0, 1, 2, 3, rng.randrange(4), rng.getrandbits(32), 0xFFFFFFFF])
            action = rng.choice([rng.randrange(21), rng.randrange(21), rng.getrandbits(32), 0xFFFFFFFF])
            if player > 4:
                action = rng.randrange(21)                  # keep the address inside the 2 MB model
                player = rng.randrange(5)
            edge = rng.choice([0, 1, 2, 0x100, 0xFF, 0x1FF, 0xFFFFFF00, rng.getrandbits(32)])
            self.check(ram, 0x8002E500, (player, action, edge),
                       lambda g: self.core.mmr_pad_action(ctypes.byref(g), player, action, edge))

    def test_node_and_material_get(self):
        rng = self.rng
        for _ in range(3000):
            ram = self.base.copy()
            ram.wr(0x80065350, 4, rng.choice([0, 0x80100000, rng.getrandbits(32), 0xFFFFFFF0]))
            ram.wr(0x80065354, 4, rng.choice([0, 1, 5, 100, rng.getrandbits(32), 0xFFFFFFFF]))
            ram.wr(0x800655A0, 4, rng.choice([0, 0x80100000, rng.getrandbits(32), 0xFFFFFFF0]))
            i = rng.choice([0, 1, 4, 5, 99, 100, rng.getrandbits(32), 0xFFFFFFFF, rng.getrandbits(8), 0x10000000])
            self.check(ram, 0x800294C4, (i,), lambda g: self.core.mmr_node_get(ctypes.byref(g), i))
            self.check(ram, 0x8002A678, (i,), lambda g: self.core.mmr_material_get(ctypes.byref(g), i))

    def test_racer_set_move_mode(self):
        rng = self.rng
        for _ in range(2000):
            ram = self.base.copy()
            racer = 0x80120000 + 4 * rng.randrange(0, 1000)
            for off in range(0x120, 0x380, 4):
                ram.wr(racer + off, 4, rng.getrandbits(32))
            mode = rng.choice([1, 2, 8, 0, 0xFF, 0x101, 0xFF01, rng.getrandbits(32), 1])
            self.check(ram, 0x80039204, (racer, mode),
                       lambda g: self.core.mmr_racer_set_move_mode(ctypes.byref(g), racer, mode))

    def test_poly_trigger_and_material(self):
        rng = self.rng
        ram = self.base.copy()
        addrs = [0x80090000 + 2 * k for k in range(0, 0x8000, 7)] + [0x80120000 + 2 * rng.randrange(0, 5000) for _ in range(500)]
        for poly in addrs:
            self.check(ram, 0x80093DD0, (poly,), lambda g: self.core.mmr_poly_trigger(ctypes.byref(g), poly))
            self.check(ram, 0x80093DDC, (poly,), lambda g: self.core.mmr_poly_material(ctypes.byref(g), poly))
        ram.wr(0x80120000 + 0x1E, 2, 0xFFFF)                # all bits set: both fields 0x3F
        self.assertEqual(self.core.mmr_poly_trigger(ctypes.byref(ram.guest()), 0x80120000), 0x3F)
        self.assertEqual(self.core.mmr_poly_material(ctypes.byref(ram.guest()), 0x80120000), 0x3F)
        ram.wr(0x80120000 + 0x1E, 2, 0x1234)
        self.assertEqual(self.core.mmr_poly_trigger(ctypes.byref(ram.guest()), 0x80120000), 0x34)
        self.assertEqual(self.core.mmr_poly_material(ctypes.byref(ram.guest()), 0x80120000), (0x1234 >> 6) & 0x3F)


if __name__ == "__main__":
    unittest.main()
