"""Hand-decompiled C (mods/plugins/mmr_decomp_core.c) against the data formats.

The C core is built as a shared library (skipped without a C compiler) and run on a
guest-memory image holding the floor pattern tables of every circuit on the player's disc
(skipped without the disc) or of a synthetic table.
"""
import ctypes
import os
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


class Guest(ctypes.Structure):
    _fields_ = [("read_word", READ_W), ("read_half", READ_H), ("read_byte", READ_B)]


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
        def rd(addr, n):
            off = addr - 0x80000000
            return int.from_bytes(mem[off:off + n], "little")
        g = Guest(READ_W(lambda a: rd(a, 4)), READ_H(lambda a: rd(a, 2)), READ_B(lambda a: rd(a, 1)))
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


if __name__ == "__main__":
    unittest.main()
