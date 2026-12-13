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
GTE_SET = ctypes.CFUNCTYPE(None, ctypes.c_uint32, ctypes.c_uint32)    # MmrGuest.gte_set(lzcs, lzcr)
GTE_REG_W = ctypes.CFUNCTYPE(None, ctypes.c_uint32, ctypes.c_uint32)  # gte_ctc2(reg, value) / gte_mtc2(reg, value)
GTE_REG_R = ctypes.CFUNCTYPE(ctypes.c_uint32, ctypes.c_uint32)        # gte_mfc2(reg)
GTE_CMD = ctypes.CFUNCTYPE(None, ctypes.c_uint32)                     # gte_cop2(command)
GTE_OK = ctypes.CFUNCTYPE(ctypes.c_int)                               # gte_ok()
GTE_VOID = ctypes.CFUNCTYPE(None)                                     # gte_mark() / gte_undo()


class Guest(ctypes.Structure):
    _fields_ = [("read_word", READ_W), ("read_half", READ_H), ("read_byte", READ_B),
                ("write_word", WRITE_W), ("write_half", WRITE_H), ("write_byte", WRITE_B), ("gte_set", GTE_SET),
                ("gte_ctc2", GTE_REG_W), ("gte_mtc2", GTE_REG_W), ("gte_mfc2", GTE_REG_R), ("gte_cop2", GTE_CMD),
                ("gte_ok", GTE_OK), ("gte_mark", GTE_VOID), ("gte_undo", GTE_VOID),
                ("ws_cull", GTE_OK)]


def gte_lzcr(v):
    """The GTE rule for LZCR, written independently of the C: the number of leading bits equal to bit 31 (1..32)."""
    v &= 0xFFFFFFFF
    if v & 0x80000000:
        v ^= 0xFFFFFFFF
    return 32 - v.bit_length()


GTE_MARK = (0xA5A5A5A5, 0x1F)                  # LZCS / LZCR before the call: a function that does not run Sqrt leaves them


def _h16(x):
    x &= 0xFFFF
    return x - 0x10000 if x & 0x8000 else x


def _w32(x):
    x &= 0xFFFFFFFF
    return x - (1 << 32) if x & 0x80000000 else x


class Gte:
    """The GTE as THIS runtime keeps it, written from psxrecomp runtime/src/gte.cpp and the psx-spx GTE spec, not from the C under
    test: CPUState.gte_data / gte_ctrl are 32 raw backing words each, gte_write_data / gte_write_ctrl first normalise every
    aliased word (`canonical`), and gte_execute imports all 64 words, runs the command and exports all of them again (the same
    normalisation, the derived words IRGB / ORGB / SXYP / LZCR, FLAG with bit 31 from its error mask). Only what the code under
    test uses is modelled: ctc2 of $0..$15, mtc2 of IR1..3 and LZCS, mfc2 of MAC1..3 and LZCR, and MVMVA with a rotation, light
    or light-colour matrix, any of the four vectors, translation TR, BK or none. test_gte_model_* checks the model against the
    formula of the spec and, when a C++ compiler is there, against the real gte.cpp."""
    DATA_U16 = (7, 16, 17, 18, 19)
    DATA_S16 = (1, 3, 5, 8, 9, 10, 11)
    CTRL_S16 = (4, 12, 20, 26, 27, 29, 30)

    def __init__(self, d=None, c=None):
        self.d = list(d) if d else [0] * 32
        self.c = list(c) if c else [0] * 32

    def copy(self):
        return Gte(self.d, self.c)

    def irgb(self):
        r = 0
        for i, reg in enumerate((9, 10, 11)):
            ir = _h16(self.d[reg])
            r |= (0 if ir <= 0 else min(ir >> 7, 31)) << (5 * i)
        return r

    def canonical(self):
        d, c = self.d, self.c
        for r in self.DATA_U16:
            d[r] &= 0xFFFF
        for r in self.DATA_S16:
            d[r] = _h16(d[r]) & 0xFFFFFFFF
        d[15] = d[14]
        d[28] = d[29] = self.irgb()
        d[31] = gte_lzcr(d[30])
        for r in self.CTRL_S16:
            c[r] = _h16(c[r]) & 0xFFFFFFFF

    def ctc2(self, reg, val):
        """What the recompiled code does for `ctc2`: a plain store, except the aliased words (a helper that normalises)."""
        val &= 0xFFFFFFFF
        if reg in self.CTRL_S16:
            self.canonical()
            self.c[reg] = _h16(val) & 0xFFFFFFFF
        elif reg in (0, 1, 2, 3, 5, 6, 7, 8, 9, 10, 11, 13, 14, 15, 16, 17, 18, 19, 24, 25, 28):    # 16..19: the colour matrix, plain stores (batch 16)
            self.c[reg] = val
        else:
            raise AssertionError("ctc2 $%d not modelled" % reg)

    def mtc2(self, reg, val):
        val &= 0xFFFFFFFF
        if reg == 0:                                              # VXY0: the recompiler emits a plain store, no normalisation
            self.d[0] = val
            return
        if reg in (2, 4):                                         # VXY1 / VXY2: plain stores as well
            self.d[reg] = val
            return
        if reg in (25, 26, 27):                                   # MAC1..3: a plain store too
            self.d[reg] = val
            return
        self.canonical()
        if reg in (1, 3, 5):                                      # VZ0 / VZ1 / VZ2: the helper, a sign-extended half
            self.d[reg] = _h16(val) & 0xFFFFFFFF
        elif reg == 8:                                            # IR0: the helper, a sign-extended half
            self.d[8] = _h16(val) & 0xFFFFFFFF
        elif reg in (9, 10, 11):
            self.d[reg] = _h16(val) & 0xFFFFFFFF
            self.d[28] = self.d[29] = self.irgb()
        elif reg in (17, 18, 19):                                 # SZ1..SZ3: the helper keeps the low half, unsigned
            self.d[reg] = val & 0xFFFF
        elif reg == 30:
            self.d[30] = val
            self.d[31] = gte_lzcr(val)
        else:
            raise AssertionError("mtc2 $%d not modelled" % reg)

    def mfc2(self, reg):
        if reg in (12, 13, 14, 24, 25, 26, 27):                   # the backing word as it is (the plugin's hook; swc2 reads the same word)
            return self.d[reg]
        if reg in (9, 10, 11):                                    # IR1..3: the helper read, a sign-extended half (batch 16)
            return _h16(self.d[reg]) & 0xFFFFFFFF
        if reg in (7, 17, 18, 19):                                # OTZ / SZ1..SZ3: the helper read, an unsigned half
            return self.d[reg] & 0xFFFF
        if reg == 31:
            return gte_lzcr(self.d[30])
        raise AssertionError("mfc2 $%d not modelled" % reg)

    def swc2(self, reg):
        """swc2 stores the backing word as it is (the recompiled code reads gte_data[reg])."""
        if reg in (12, 13, 14, 25, 26, 27):
            return self.d[reg]
        raise AssertionError("swc2 $%d not modelled" % reg)

    def cop2(self, cmd):
        c = cmd & 0x3F
        if c == 0x12:
            self.mvmva(cmd)
        elif c == 0x01:
            self.rtps(cmd)
        elif c == 0x30:
            self.rtpt(cmd)
        elif c == 0x2D:
            self.avsz3()
        elif c == 0x3E:
            self.gpl(cmd)
        elif c == 0x28:
            self.sqr(cmd)
        elif c == 0x06:
            self.nclip()
        elif c == 0x2E:
            self.avsz4()
        else:
            raise AssertionError("GTE command %02X not modelled" % c)

    @staticmethod
    def unr_table():
        """The reciprocal seed table of the spec (psx-spx, GTE division inaccuracy): max(0, (0x40000 / (i + 0x100) + 1) / 2 - 0x101)
        for i = 0..0x100, written in closed form (the runtime builds the same values with a Newton iteration)."""
        return [max(0, (0x40000 // (i + 0x100) + 1) // 2 - 0x101) for i in range(0x101)]

    UNR = None

    def divide(self, h, sz3, flag):
        """H / SZ3 as the hardware does it, a 17-bit result; returns (quotient, flag). The spec's steps: overflow when H >= 2 * SZ3;
        else shift both left by the leading zeros of SZ3, two Newton steps from the seed, then (n * d + 0x8000) >> 16, at most 0x1FFFF."""
        if Gte.UNR is None:
            Gte.UNR = self.unr_table()
        if h >= 2 * sz3:
            return 0x1FFFF, flag | (1 << 17)
        z = 16 - sz3.bit_length()
        n, d = h << z, sz3 << z
        u = Gte.UNR[(d - 0x7FC0) >> 7] + 0x101
        d = (0x2000080 - d * u) >> 8
        d = (0x0000080 + d * u) >> 8
        return min(0x1FFFF, (n * d + 0x8000) >> 16), flag

    def rtps(self, cmd):
        """RTPS on V0: one vertex, MAC0 / IR0 set (see rtps_vertex)."""
        self.canonical()                                          # the import of all words
        self.rtp_finish(self.rtps_vertex(cmd, 0, True, 0))

    def rtpt(self, cmd):
        """RTPT: the three vertices V0, V1, V2 one after the other (gte_rtpt: FLAG cleared once, the SZ and SXY FIFOs shift three times, the
        divide, the flags and the MAC / IR results of each vertex as RTPS makes them, MAC0 / IR0 only from the last one)."""
        self.canonical()
        flag = 0
        for vi in range(3):
            flag = self.rtps_vertex(cmd, vi, vi == 2, flag)
        self.rtp_finish(flag)

    def rtp_finish(self, flag):
        d = self.d
        d[28] = d[29] = self.irgb()
        if flag & 0x7F87E000:
            flag |= 0x80000000
        self.c[31] = flag

    def rtps_vertex(self, cmd, vi, set_mac0, flag):
        """One RTPS vertex (V0, V1 or V2) as the runtime computes it (gte.cpp gte_rtps_internal, the spec's formulas): MAC1..3 = (TR * 4096 + RT * V0) >> sf
        (each partial sum of a row cut to 44 bits with its flag, the last one not), IR1..2 clamped by lm, IR3 flagged as if lm = 0 from
        MAC3 >> 12, then clamped by lm; SZ3 = MAC3 >> 12 pushed into the FIFO (0..0xFFFF, flag bit 18); the divide; SX2 / SY2 =
        (OFX + IR1 * q) >> 16 and (OFY + IR2 * q) >> 16, saturated to -0x400..0x3FF (flags 14 / 13, and bit 16 / 15 for a 32-bit overflow of
        the accumulator), pushed into the SXY FIFO; MAC0 = DQA * q + DQB, IR0 = MAC0 >> 12 clamped to 0..0x1000 (flag 12)."""
        sf = 12 if (cmd >> 19) & 1 else 0
        lm = (cmd >> 10) & 1
        d, c = self.d, self.c
        rt = self.matrix(0)
        v = [_h16(d[2 * vi]), _h16(d[2 * vi] >> 16), _h16(d[2 * vi + 1])]
        mac = []
        for row in range(3):
            acc = _w32(c[5 + row]) * 4096 + rt[row][0] * v[0]
            for k in (1, 2):
                if acc > (1 << 43) - 1:
                    flag |= 1 << (30 - row)
                if acc < -(1 << 43):
                    flag |= 1 << (27 - row)
                acc &= (1 << 44) - 1
                acc = acc - (1 << 44) if acc >> 43 else acc
                if k == 1:
                    acc += rt[row][1] * v[1]
            acc += rt[row][2] * v[2]
            if acc > (1 << 43) - 1:
                flag |= 1 << (30 - row)
            if acc < -(1 << 43):
                flag |= 1 << (27 - row)
            mac.append(acc)
        macs = [_w32(m >> sf) for m in mac]
        lo = 0 if lm else -0x8000
        ir = []
        for row in range(2):
            m = macs[row]
            if m < lo or m > 0x7FFF:
                flag |= 1 << (24 - row)
            ir.append(min(max(m, lo), 0x7FFF))
        z12 = _w32(mac[2] >> 12)
        if z12 < -0x8000 or z12 > 0x7FFF:
            flag |= 1 << 22
        ir.append(min(max(macs[2], lo), 0x7FFF))
        sz = z12
        if sz < 0 or sz > 0xFFFF:
            flag |= 1 << 18
        sz = min(max(sz, 0), 0xFFFF)
        d[16], d[17], d[18], d[19] = d[17], d[18], d[19], sz
        q, flag = self.divide(c[26] & 0xFFFF, sz, flag)
        sxy = []
        for ofs, irv in ((_w32(c[24]), ir[0]), (_w32(c[25]), ir[1])):
            acc = ofs + irv * q
            if acc > 0x7FFFFFFF:
                flag |= 1 << 16
            if acc < -0x80000000:
                flag |= 1 << 15
            sxy.append(acc >> 16)
        sat = []
        for k, val in enumerate(sxy):
            if val < -0x400:
                val = -0x400
                flag |= 1 << (14 - k)
            elif val > 0x3FF:
                val = 0x3FF
                flag |= 1 << (14 - k)
            sat.append(val & 0xFFFF)
        d[12], d[13] = d[13], d[14]
        d[14] = sat[0] | (sat[1] << 16)
        d[15] = d[14]
        if set_mac0:
            mac0 = _h16(c[27]) * q + _w32(c[28])
            if mac0 > 0x7FFFFFFF:
                flag |= 1 << 16
            if mac0 < -0x80000000:
                flag |= 1 << 15
            d[24] = mac0 & 0xFFFFFFFF
            i0 = _w32(mac0 >> 12)
            if i0 < 0 or i0 > 0x1000:
                flag |= 1 << 12
            d[8] = min(max(i0, 0), 0x1000)
        for k in range(3):
            d[25 + k] = macs[k] & 0xFFFFFFFF
            d[9 + k] = ir[k] & 0xFFFFFFFF
        return flag

    def gpl(self, cmd):
        """GPL as gte.cpp computes it (gte_gpl; the 44-bit MAC overflow flags the spec has are NOT raised there): MAC = ((MAC << 12 if sf)
        + IR0 * IR) >> 12 if sf, cut to 32 bits; IR1..3 = MAC clamped by lm (flags 24 / 23 / 22); the colour FIFO is pushed with
        (MAC >> 4) clamped to 0..255 (flags 21 / 20 / 19) and the code byte of RGBC."""
        sf = (cmd >> 19) & 1
        lm = (cmd >> 10) & 1
        self.canonical()
        d = self.d
        flag = 0
        ir0 = _h16(d[8])
        macs, irs, cols = [], [], []
        for k in range(3):
            m = _w32(d[25 + k])
            v = (m * 4096 if sf else m) + ir0 * _h16(d[9 + k])
            if sf:
                v >>= 12
            m = _w32(v)
            macs.append(m)
            lo = 0 if lm else -0x8000
            if m < lo or m > 0x7FFF:
                flag |= 1 << (24 - k)
            irs.append(min(max(m, lo), 0x7FFF))
            col = m >> 4
            if col < 0 or col > 255:
                flag |= 1 << (21 - k)
            cols.append(min(max(col, 0), 255))
        d[20], d[21] = d[21], d[22]
        d[22] = ((d[6] >> 24) << 24) | (cols[2] << 16) | (cols[1] << 8) | cols[0]
        for k in range(3):
            d[25 + k] = macs[k] & 0xFFFFFFFF
            d[9 + k] = irs[k] & 0xFFFFFFFF
        d[28] = d[29] = self.irgb()
        if flag & 0x7F87E000:
            flag |= 0x80000000
        self.c[31] = flag

    def sqr(self, cmd):
        """SQR (batch 16): MAC1..3 = IR1..3 squared (>> 12 with sf), IR1..3 = MAC clamped by lm (flags 24 / 23 / 22; the squares are not
        negative, so only the upper bound can be hit), no 44-bit overflow possible, FLAG rebuilt from nothing."""
        sf = 12 if (cmd >> 19) & 1 else 0
        lm = (cmd >> 10) & 1
        self.canonical()
        d = self.d
        flag = 0
        macs, irs = [], []
        for k in range(3):
            ir = _h16(d[9 + k])
            mac = (ir * ir) >> sf
            lo = 0 if lm else -0x8000
            if mac < lo or mac > 0x7FFF:
                flag |= 1 << (24 - k)
            macs.append(mac)
            irs.append(min(max(mac, lo), 0x7FFF))
        for k in range(3):
            d[25 + k] = macs[k] & 0xFFFFFFFF
            d[9 + k] = irs[k] & 0xFFFFFFFF
        d[28] = d[29] = self.irgb()
        if flag & 0x7F87E000:
            flag |= 0x80000000
        self.c[31] = flag

    def avsz3(self):
        """AVSZ3: MAC0 = ZSF3 * (SZ1 + SZ2 + SZ3) (flags 16 / 15 on a 32-bit overflow), OTZ = MAC0 >> 12 clamped to 0..0xFFFF (flag 18)."""
        self.canonical()
        d, c = self.d, self.c
        flag = 0
        mac0 = _h16(c[29]) * (d[17] + d[18] + d[19])
        if mac0 > 0x7FFFFFFF:
            flag |= 1 << 16
        if mac0 < -0x80000000:
            flag |= 1 << 15
        d[24] = mac0 & 0xFFFFFFFF
        otz = _w32(mac0 >> 12)
        if otz < 0 or otz > 0xFFFF:
            flag |= 1 << 18
        d[7] = min(max(otz, 0), 0xFFFF)
        if flag & 0x7F87E000:
            flag |= 0x80000000
        c[31] = flag

    def nclip(self):
        """NCLIP (batch 17): MAC0 = SX0 * (SY1 - SY2) + SX1 * (SY2 - SY0) + SX2 * (SY0 - SY1) over the three SXY words (signed halves), the flags 16 / 15
        for a result outside 32 bits (MAC0 keeps the low 32 bits), FLAG rebuilt from nothing (so bit 31 only with those). Nothing else changes."""
        self.canonical()
        d = self.d
        sx = [_h16(d[12 + k]) for k in range(3)]
        sy = [_h16(d[12 + k] >> 16) for k in range(3)]
        mac0 = sx[0] * (sy[1] - sy[2]) + sx[1] * (sy[2] - sy[0]) + sx[2] * (sy[0] - sy[1])
        flag = 0
        if mac0 > 0x7FFFFFFF:
            flag |= 1 << 16
        if mac0 < -0x80000000:
            flag |= 1 << 15
        d[24] = mac0 & 0xFFFFFFFF
        if flag & 0x7F87E000:
            flag |= 0x80000000
        self.c[31] = flag

    def avsz4(self):
        """AVSZ4 (batch 17): MAC0 = ZSF4 * (SZ0 + SZ1 + SZ2 + SZ3) (flags 16 / 15 on a 32-bit overflow), OTZ = MAC0 >> 12 clamped to 0..0xFFFF (flag 18)."""
        self.canonical()
        d, c = self.d, self.c
        flag = 0
        mac0 = _h16(c[30]) * (d[16] + d[17] + d[18] + d[19])
        if mac0 > 0x7FFFFFFF:
            flag |= 1 << 16
        if mac0 < -0x80000000:
            flag |= 1 << 15
        d[24] = mac0 & 0xFFFFFFFF
        otz = _w32(mac0 >> 12)
        if otz < 0 or otz > 0xFFFF:
            flag |= 1 << 18
        d[7] = min(max(otz, 0), 0xFFFF)
        if flag & 0x7F87E000:
            flag |= 0x80000000
        c[31] = flag

    def matrix(self, base):
        c = self.c
        h = []
        for k in range(4):
            h += [_h16(c[base + k]), _h16(c[base + k] >> 16)]
        h.append(_h16(c[base + 4]))
        return [h[0:3], h[3:6], h[6:9]]

    def mvmva(self, cmd):
        d, c = self.d, self.c
        sf = 12 if (cmd >> 19) & 1 else 0
        lm = (cmd >> 10) & 1
        mx, vv, tv = (cmd >> 17) & 3, (cmd >> 15) & 3, (cmd >> 13) & 3
        if mx == 3 or tv == 2:
            raise AssertionError("MVMVA garbage matrix / FC bug not modelled")
        m = self.matrix((0, 8, 16)[mx])
        if vv < 3:
            v = [_h16(d[2 * vv]), _h16(d[2 * vv] >> 16), _h16(d[2 * vv + 1])]
        else:
            v = [_h16(d[9]), _h16(d[10]), _h16(d[11])]
        t = [0, 0, 0] if tv == 3 else [_w32(c[(5 if tv == 0 else 13) + i]) * 4096 for i in range(3)]
        flag = 0
        macs, irs = [], []
        for row in range(3):
            acc = t[row]
            for col in range(3):                                  # each partial sum is cut to 44 bits, overflow flagged
                acc += m[row][col] * v[col]
                if acc > (1 << 43) - 1:
                    flag |= 1 << (30 - row)
                if acc < -(1 << 43):
                    flag |= 1 << (27 - row)
                acc &= (1 << 44) - 1
                acc = acc - (1 << 44) if acc >> 43 else acc
            mac = _w32(acc >> sf)
            lo = 0 if lm else -0x8000
            if mac < lo or mac > 0x7FFF:
                flag |= 1 << (24 - row)
            macs.append(mac)
            irs.append(min(max(mac, lo), 0x7FFF))
        if flag & 0x7F87E000:
            flag |= 0x80000000
        self.canonical()                                          # the export of all 64 words
        d[25], d[26], d[27] = [x & 0xFFFFFFFF for x in macs]
        d[9], d[10], d[11] = [x & 0xFFFFFFFF for x in irs]
        d[28] = d[29] = self.irgb()
        c[31] = flag


class Ram:
    """2 MB of guest RAM (KSEG0 and mirrors masked), as the C core's reader/writer and as
    the memory of the MIPS interpreter below."""
    SIZE = 0x200000

    def __init__(self):
        self.m = bytearray(self.SIZE)
        self.gx = Gte()                    # the GTE: what the code under test touches is compared as a whole (all 64 words)
        self.gx.d[30], self.gx.d[31] = GTE_MARK
        self.pgxp = False                  # the PGXP engine is on (the plugin's gte_ok hook then says no)
        self.ws = False                    # the widescreen cull is engaged (psx_ws_x_margin() > 0; the plugin's ws_cull hook says yes)
        self.saved = None                  # gte_mark / gte_undo
        self.hook_calls = 0                # GTE instructions the C issued through the hooks

    @property
    def gte(self):
        """LZCS and LZCR (data words 30 / 31), the two registers batch 10 looks at."""
        return [self.gx.d[30], self.gx.d[31]]

    def copy(self):
        r = Ram()
        r.m[:] = self.m
        r.gx = self.gx.copy()
        r.pgxp = self.pgxp
        r.ws = self.ws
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
        def gte_set(lzcs, lzcr):                                   # the plugin: gte_write_data(cpu, 30, lzcs)
            self.gx.mtc2(30, lzcs)
            assert self.gx.d[31] == lzcr

        def gte_mark():
            self.saved = self.gx.copy()

        def gte_undo():
            self.gx = self.saved

        def count(f):
            def hook(*a):
                self.hook_calls += 1
                return f(*a)
            return hook

        g = Guest(READ_W(lambda a: self.rd(a, 4)), READ_H(lambda a: self.rd(a, 2)), READ_B(lambda a: self.rd(a, 1)),
                  WRITE_W(lambda a, v: self.wr(a, 4, v)), WRITE_H(lambda a, v: self.wr(a, 2, v)),
                  WRITE_B(lambda a, v: self.wr(a, 1, v)), GTE_SET(gte_set),
                  GTE_REG_W(count(lambda r, v: self.gx.ctc2(r, v))), GTE_REG_W(count(lambda r, v: self.gx.mtc2(r, v))),
                  GTE_REG_R(lambda r: self.gx.mfc2(r)), GTE_CMD(count(lambda c: self.gx.cop2(c))),
                  GTE_OK(lambda: 0 if self.pgxp else 1), GTE_VOID(gte_mark), GTE_VOID(gte_undo),
                  GTE_OK(lambda: 1 if self.ws else 0))
        g._keep = (gte_set, gte_mark, gte_undo)
        return g


SENTINEL = 0xDEAD0000


def s32(x):
    x &= 0xFFFFFFFF
    return x - (1 << 32) if x & 0x80000000 else x


def run_mips(ram, pc, args, limit=20000, counter=None, trace=None, v0=0, trap=False, sp=0x801F0000, regs=None, regs_out=None, mfc2_hook=None):
    """Run the ORIGINAL MIPS code found in `ram` from `pc` with a0..a3 = args until it
    returns to the sentinel; returns v0. A small R3000 interpreter (integer subset, branch
    delay slots, hi/lo, jal / jalr with the link in ra, so callees run their own original
    instructions and `jr ra` nests) so the C is compared with the real instructions from the
    disc. `counter`, a list, receives the number of instructions executed (delay slots and
    callees included): a lower bound of the cycle cost, used for the override credits. `trace`, a set,
    receives every address executed (the tests check that each instruction of a function ran at least once). `v0` is the
    value of v0 on entry (a test that wants to know whether the function writes v0 at all starts it from a marker). `sp`: the stack pointer on entry; `regs`: {register number: value} for other registers on entry; `regs_out`, a list, receives all 32 registers at the return (batch 13: the 3D sprite macros keep their state below the caller's sp). `trap`: raise
    (AssertionError) where `add` / `addi` / `sub` would overflow, which is an exception on real hardware (the recompiler wraps)."""
    r = [0] * 32
    r[2] = v0
    for i, a in enumerate(args):
        r[4 + i] = a & 0xFFFFFFFF
    for k, val in (regs or {}).items():                  # any other register the caller had set (t9 ...)
        r[k] = val & 0xFFFFFFFF
    r[29] = sp
    r[31] = SENTINEL
    hi = lo = 0
    npc = pc + 4
    for n in range(limit):
        if pc == SENTINEL:
            if counter is not None:
                counter.append(n)
            if regs_out is not None:
                regs_out[:] = r
            return r[2]
        if trace is not None:
            trace.add(pc)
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
            elif fn == 9: tgt = a; w = (rd, npc + 4)             # jalr: link = address after the delay slot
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
            elif fn in (0x20, 0x21):
                if trap and fn == 0x20 and not -(1 << 31) <= s32(a) + s32(b) < (1 << 31): raise AssertionError("add overflows at %08X" % pc)
                w = (rd, a + b)
            elif fn in (0x22, 0x23):
                if trap and fn == 0x22 and not -(1 << 31) <= s32(a) - s32(b) < (1 << 31): raise AssertionError("sub overflows at %08X" % pc)
                w = (rd, a - b)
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
        elif op == 3: tgt = (npc & 0xF0000000) | ((x & 0x3FFFFFF) << 2); w = (31, npc + 4)   # jal
        elif op == 4:
            if a == b: tgt = npc + 4 * simm
        elif op == 5:
            if a != b: tgt = npc + 4 * simm
        elif op == 6:
            if s32(a) <= 0: tgt = npc + 4 * simm
        elif op == 7:
            if s32(a) > 0: tgt = npc + 4 * simm
        elif op in (8, 9):
            if trap and op == 8 and not -(1 << 31) <= s32(a) + simm < (1 << 31): raise AssertionError("addi overflows at %08X" % pc)
            w = (rt, a + simm)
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
        elif op in (0x22, 0x26):                                       # lwl / lwr (little endian: the rest of the aligned word)
            ad = a + simm; k = ad & 3; wd = ram.rd(ad & ~3, 4)
            if op == 0x22: w = (rt, (b & ((1 << (8 * (3 - k))) - 1)) | ((wd << (8 * (3 - k))) & 0xFFFFFFFF))
            else: w = (rt, (wd >> (8 * k)) | (b & ~(0xFFFFFFFF >> (8 * k)) & 0xFFFFFFFF))
        elif op in (0x2A, 0x2E):                                       # swl / swr
            ad = a + simm; k = ad & 3; wd = ram.rd(ad & ~3, 4)
            if op == 0x2A: wd = (wd & ((0xFFFFFFFF << (8 * (k + 1))) & 0xFFFFFFFF)) | (b >> (8 * (3 - k)))
            else: wd = (wd & ((1 << (8 * k)) - 1)) | ((b << (8 * k)) & 0xFFFFFFFF)
            ram.wr(ad & ~3, 4, wd)
        elif op == 0x12:                                               # COP2: transfers and commands go to the GTE model
            if rs == 0:
                mv = ram.gx.mfc2(rd)
                w = (rt, mfc2_hook(pc, rd, mv) if mfc2_hook else mv)
            elif rs == 4: ram.gx.mtc2(rd, b)
            elif rs == 6: ram.gx.ctc2(rd, b)
            elif rs & 0x10: ram.gx.cop2(x & 0x1FFFFFF)
            else: raise AssertionError("cop2 %08X at %08X" % (x, pc))
        elif op == 0x28: ram.wr(a + simm, 1, b)
        elif op == 0x29: ram.wr(a + simm, 2, b)
        elif op == 0x2B: ram.wr(a + simm, 4, b)
        elif op == 0x32: ram.gx.mtc2(rt, ram.rd(a + simm, 4))          # lwc2: the recompiled code stores gte_data[0] and goes through the helper for the others
        elif op == 0x3A: ram.wr(a + simm, 4, ram.gx.swc2(rt))           # swc2 stores the backing word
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
BATCH3_U32 = ('mmr_racer_part_node', 'mmr_racer_at_rank', 'mmr_racer_root_matrix', 'mmr_racer_heading_to_node',
              'mmr_pad_is_connected', 'mmr_pad_port_type', 'mmr_player_port', 'mmr_pad_config', 'mmr_state_get',
              'mmr_state_pending', 'mmr_state_info_flags', 'mmr_state_flags_of_slot', 'mmr_state_just_entered',
              'mmr_matrix_identity', 'mmr_instance_set_position', 'mmr_racer_add_external_push')

BATCH4_U32 = ('mmr_racer_cell_speed_hint', 'mmr_object_position_get', 'mmr_trigger_fall_reason',
              'mmr_best_lap_compare', 'mmr_racer_effect_unlink', 'mmr_dust_effect_update',
              'mmr_ghost_is_new_best', 'mmr_ghost_disarm', 'mmr_target_marks_age',
              'mmr_effect_oldest_find_roach1', 'mmr_effect_oldest_find_waldo', 'mmr_effect_oldest_find_beatbox',
              'mmr_effect_oldest_find_toxin', 'mmr_effect_oldest_find_roach2', 'mmr_effect_oldest_find_vortex')

BATCH5_U32 = ('mmr_racer_set_braking', 'mmr_vibration_is_on', 'mmr_racer_part_position_get', 'mmr_pad_digital_steer_get',
              'mmr_fall_effect14_update', 'mmr_state34_fx_update', 'mmr_state54_exit', 'mmr_state55_exit',
              'mmr_state13_53_exit', 'mmr_state33_exit', 'mmr_state48_exit', 'mmr_state45_exit', 'mmr_state37_enter',
              'mmr_racer_pause_owner_claim', 'mmr_racer_in_attack_or_respawn_state', 'mmr_racer_is_racing',
              'mmr_racers_still_racing', 'mmr_attack_buttons_read')


BATCH6_U32 = ('mmr_racer_external_push', 'mmr_racer_stop_motion', 'mmr_cell_racing_node', 'mmr_racing_node_index',
              'mmr_cell_progress_state', 'mmr_racer_splash_release', 'mmr_state11_exit', 'mmr_state22_exit',
              'mmr_state24_exit', 'mmr_state40_exit', 'mmr_state42_exit', 'mmr_racer_shadow_tint_update',
              'mmr_race_average_progress', 'mmr_racer_rank_compare', 'mmr_racer_rank_compare_circuit12')
BATCH6_INT = ('mmr_fork_choice_probability', 'mmr_fall_effect8_end', 'mmr_fall_effect8_update')
BATCH6_VOID = ('mmr_object_expire', 'mmr_racer_motion_clear')
BATCH7_U32 = ('mmr_vec_scale_xy', 'mmr_vec_length_sq', 'mmr_camera_relative', 'mmr_pad_stick_directions',
              'mmr_pad_buttons_get', 'mmr_player_buttons_get', 'mmr_circuit_current', 'mmr_state_count',
              'mmr_state_first_of_state', 'mmr_state_slots_in_sync', 'mmr_state_slot_event',
              'mmr_state_machine_request', 'mmr_transition_active', 'mmr_pause_flag_get', 'mmr_racer_control_state',
              'mmr_racer_control_state_low')
BATCH7_INT = ('mmr_clock_now', 'mmr_state_elapsed', 'mmr_state_time_left', 'mmr_racer_pickup_check')
BATCH8_U32 = ('mmr_instance_set_rotation', 'mmr_instance_set_up_vector', 'mmr_instance_hide', 'mmr_instance_show',
              'mmr_racer_set_rotation', 'mmr_tween_set16', 'mmr_color_tween_set', 'mmr_transition_result',
              'mmr_point_in_triangle_2d', 'mmr_pad_buttons_all_ports', 'mmr_sound_voice_set_param', 'mmr_vibration_set',
              'mmr_vibration_start', 'mmr_racer_rumble_raw', 'mmr_motion_blur_set')
BATCH8_KEEP = ('mmr_node_hide', 'mmr_node_show', 'mmr_racer_show_all', 'mmr_racer_hide_all', 'mmr_racer_rumble')
BATCH9_U32 = ('mmr_anim_play', 'mmr_player_buttons_mapped', 'mmr_camera_preset_set_target_pos', 'mmr_camera_preset_get',
              'mmr_camera_preset_target_get', 'mmr_camera_preset_screen_offset_get', 'mmr_vibration_power_budget',
              'mmr_text_get', 'mmr_menu_item_setup', 'mmr_motion_blur_draw')
BATCH9_INT = ('mmr_state_machine_init', 'mmr_fix_tan', 'mmr_arc_sin', 'mmr_fix_reciprocal', 'mmr_racer_empty_hook',
              'mmr_ghost_arm')


BATCH10_U32 = ('mmr_sqrt', 'mmr_vec_length', 'mmr_vec_length_xy', 'mmr_node_track_distance', 'mmr_racer_distances_update',
               'mmr_racer_distances_all', 'mmr_model_camera_distance')
BATCH11_INT = ('mmr_matrix_apply', 'mmr_racer_side_points', 'mmr_racer_stick_heading_build', 'mmr_matrix_inverse',
               'mmr_rot_matrix_yxz', 'mmr_node_set_pose', 'mmr_node_set_pose_bytes', 'mmr_sound_distance_pan',
               'mmr_camera_blend_slot_step', 'mmr_attack_area_has_targets', 'mmr_attack_variant_has_targets',
               'mmr_sprite_quad_build')
BATCH11_U32 = ('mmr_tween_start16', 'mmr_color_tween_start')
BATCH10_INT = ('mmr_atan2', 'mmr_floor_direction', 'mmr_shape_push_out', 'mmr_shape_push_add', 'mmr_zone_push_apply',
               'mmr_racer_object_pushes', 'mmr_racer_heading_vector', 'mmr_racer_surface_grip', 'mmr_ai_steer_to_target')
BATCH12_INT = ('mmr_gte_set_matrix', 'mmr_gte_set_projection', 'mmr_matrix_mul', 'mmr_matrix_scale_by_vec',
               'mmr_racer_set_shading', 'mmr_racer_show_model', 'mmr_racer_hide_model', 'mmr_effect_follow_owner',
               'mmr_floor_cell_in_block', 'mmr_hud_fade_set')
BATCH13_INT = ('mmr_camera_zone_get', 'mmr_clock_is_running', 'mmr_clock_stop', 'mmr_camera_matrix_set', 'mmr_floor_find',
               'mmr_sway_apply', 'mmr_sprite_packet_build', 'mmr_sprite3d_begin', 'mmr_sprite3d_point', 'mmr_sprite3d_triangle',
               'mmr_sprite3d_triangle_add', 'mmr_sprite3d_end')
BATCH13_U32 = ('mmr_race_view_racer_set', 'mmr_camera_zone_set_current', 'mmr_node_set_position', 'mmr_instance_size_get',
               'mmr_path_state_init', 'mmr_screen_cover_set', 'mmr_osd_sprite_entry', 'mmr_sprite_rect_copy')
BATCH14_INT = ('mmr_gte_set_back_color', 'mmr_object_find_by_kind', 'mmr_message_post', 'mmr_node_part_bind', 'mmr_sphere_visible',
               'mmr_sphere_visible_world', 'mmr_node_set_rotation', 'mmr_node_set_scale', 'mmr_racer_screen_position_update',
               'mmr_sprite_draw_2d', 'mmr_model_key_blend', 'mmr_path_eval', 'mmr_racer_charge_level_cap', 'mmr_bsp_segment_cross')
BATCH14_U32 = ('mmr_camera_z_axis_get', 'mmr_clock_start', 'mmr_vec16_tween_set', 'mmr_object_block_size_get', 'mmr_model_parts_size',
               'mmr_message_listen', 'mmr_instance_move', 'mmr_model_slot_desc_build', 'mmr_ghost_init')
BATCH15_INT = ('mmr_object_start', 'mmr_object_type_of_module', 'mmr_clut_rect_get', 'mmr_prim_template_copy', 'mmr_ui_colour_get', 'mmr_message_channels_init',
               'mmr_model_key_blend_at', 'mmr_path_yaw_get', 'mmr_projection_setup', 'mmr_hud_sprite_shadow', 'mmr_hud_racer_panel', 'mmr_hud_score_icons')
BATCH15_U32 = ('mmr_object_end', 'mmr_colour_scale7', 'mmr_pad_maps_reset', 'mmr_pad_map_add', 'mmr_pad_multitap_present',
               'mmr_pad_multitap_flag_set', 'mmr_pad_port_slot_byte', 'mmr_background_set', 'mmr_progress_get',
               'mmr_progress_any_character', 'mmr_marker_for_distance', 'mmr_char_entry28_ptr',
               'mmr_char_entry_table_at', 'mmr_hit_area_end', 'mmr_ai_hop_jump_speed', 'mmr_elimination_counter_reset')
BATCH12_U32 = ('mmr_tween32_set', 'mmr_tween32_start', 'mmr_vec16_tween_start', 'mmr_instance_set_scale', 'mmr_anim_set_fps',
               'mmr_anim_set_track', 'mmr_anim_track_next', 'mmr_camera_preset_set_screen_offset', 'mmr_path_advance',
               'mmr_racer_targetable_update')


def reachable(ram, entry):
    """Addresses of the instructions of the function at `entry` that can run (branches followed, `jal` stepped over,
    delay slots included), `break` excluded: the tests require every one of them to be executed by some case."""
    seen, work = set(), [entry]
    while work:
        a = work.pop()
        while a not in seen:
            x = ram.rd(a, 4)
            op, fn = x >> 26, x & 63
            if op == 0 and fn == 0x0D:
                break
            seen.add(a)
            imm = x & 0xFFFF
            simm = imm - 0x10000 if imm & 0x8000 else imm
            if op == 0 and fn == 8:
                seen.add(a + 4)
                break
            if op == 2:
                seen.add(a + 4)
                work.append(((a + 4) & 0xF0000000) | ((x & 0x3FFFFFF) << 2))
                break
            if op in (1, 4, 5, 6, 7):
                seen.add(a + 4)
                work.append(a + 4 + 4 * simm)
                a += 8
                continue
            if op == 3:
                seen.add(a + 4)
                a += 8
                continue
            a += 4
    return seen


class _OriginalVsC:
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
        for name in ("mmr_fix_div", "mmr_vec_div", "mmr_feature_on", "mmr_angle_midpoint",
                     "mmr_racer_material_update", "mmr_racer_trigger_code", *BATCH6_INT, *BATCH7_INT, *BATCH8_KEEP, *BATCH9_INT, *BATCH10_INT, *BATCH11_INT, *BATCH12_INT, *BATCH13_INT, *BATCH14_INT, *BATCH15_INT):
            getattr(cls.core, name).restype = ctypes.c_int
        for name in (*BATCH6_VOID, 'mmr_tween_stop'):
            getattr(cls.core, name).restype = None
        for name in ("mmr_vec_scale", "mmr_vec_dot", "mmr_pad_action", "mmr_node_get", "mmr_material_get",
                     "mmr_racer_set_move_mode", "mmr_poly_trigger", "mmr_poly_material",
                     *BATCH3_U32, *BATCH4_U32, *BATCH5_U32, *BATCH6_U32, *BATCH7_U32, *BATCH8_U32, *BATCH9_U32, *BATCH10_U32, *BATCH11_U32, *BATCH12_U32, *BATCH13_U32, *BATCH14_U32, *BATCH15_U32):
            getattr(cls.core, name).restype = u32
        base, img = exe_image()
        cls.base = Ram()
        cls.base.load(base, img)
        cls.base.load(0x80084B40, game_bin())          # the race overlay slot
        cls.rng = random.Random(20261206)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp)

    STACK = (0x801EF000 & 0x1FFFFF, 0x801F0000 & 0x1FFFFF)       # the interpreter's stack: register saves
    LIMIT = 20000                                                  # instructions the interpreter may run before "did not return"
    icounts = {}                                                   # tag -> instruction counts of the original
    covered = {}                                                   # tag -> addresses executed by the original

    def check(self, ram, entry, args, call, v0=True, tag=None, v0init=0):
        """Original MIPS on one copy of `ram`, the C (`call(guest)` -> v0) on another. The original's own
        stack frame (saved ra / s registers, below 0x801F0000) is not compared: no caller can read it."""
        ref = ram.copy()
        counter = []
        want = run_mips(ref, entry, args, counter=counter, trace=self.covered.setdefault(tag, set()) if tag else None,
                        v0=v0init, limit=self.LIMIT)
        if tag:
            self.icounts.setdefault(tag, []).append(counter[0])
        got = ram.copy()
        have = call(got.guest())
        lo, hi = self.STACK
        ref.m[lo:hi] = got.m[lo:hi]
        if v0:
            self.assertEqual(have, want, "v0 for %s" % [hex(a) for a in args])
        self.assertEqual(got.m == ref.m, True, "memory differs for %s" % [hex(a) for a in args])
        self.assertEqual((got.gx.d, got.gx.c), (ref.gx.d, ref.gx.c), "GTE words differ for %s" % [hex(a) for a in args])
        return want

    def assert_all_executed(self, tag, entry, impossible=()):
        """Every instruction of the original at `entry` that can run was run by some case of this test. `impossible`:
        addresses that no input reaches (a rounding fix for a value that is never negative, a guard that cannot fail)."""
        missing = reachable(self.base, entry) - self.covered.get(tag, set()) - set(impossible)
        self.assertEqual(sorted("%08X" % a for a in missing), [], "instructions never executed for %s" % tag)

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



@unittest.skipUnless(CC, "no C compiler")
@unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
class DecompBatch2(_OriginalVsC, unittest.TestCase):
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


@unittest.skipUnless(CC, "no C compiler")
@unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
class DecompBatch3(_OriginalVsC, unittest.TestCase):
    """Batch 3: the same comparison (v0 and all of RAM) against the original MIPS code."""

    def c(self, name):
        return getattr(self.core, name)

    def rand_ptr(self, lo=0x80100000, span=0x4000):
        return lo + 4 * self.rng.randrange(0, span // 4)

    def test_racer_part_node(self):
        rng = self.rng
        seen = set()
        for k in range(3000):
            ram = self.base.copy()
            racer = 0x80120000 + 0x400 * rng.randrange(0, 4)
            model, plist, nodes, root = 0x80130000, 0x80131000, 0x80132000, 0x80133000
            count = rng.choice([0, 1, 2, 3, 5, 8, rng.randrange(0, 16), rng.randrange(0, 64)])
            ram.wr(racer + 0x2E4, 4, model)
            ram.wr(model + 0x38, 4, (count << 26) | rng.getrandbits(26))
            ram.wr(model + 12, 4, plist)
            ram.wr(model + 4, 4, root)
            ram.wr(plist + 4, 4, plist + 0x40)
            ids = [rng.randrange(0, 6) for _ in range(count)]
            for i, v in enumerate(ids):                       # 8-byte entries, id at +6
                for b in range(8):
                    ram.wr(plist + 0x40 + 8 * i + b, 1, rng.getrandbits(8))
                ram.wr(plist + 0x40 + 8 * i + 6, 1, v)
            # linked list of nodes: node[i].next at +12 (a few lists end early or hold 0)
            ram.wr(root + 8, 4, nodes)
            for i in range(80):
                nxt = nodes + 0x20 * (i + 1) if rng.random() > 0.03 else rng.choice([0, nodes])
                ram.wr(nodes + 0x20 * i + 12, 4, nxt)
            key = rng.choice([0, 1, 2, 3, 4, 5, 6, 7, 255, 256, 0x100, 0xFFFFFFFF, rng.getrandbits(32)])
            want = self.check(ram, 0x80039260, (racer, key),
                              lambda g: self.c('mmr_racer_part_node')(ctypes.byref(g), racer, key))
            seen.add((count > 0 and key in ids, want == 0))
        self.assertEqual(len(seen), 3)                        # found / not found / found-but-walk-fails all met

    def test_racer_at_rank(self):
        rng = self.rng
        seen = set()
        for _ in range(3000):
            ram = self.base.copy()
            n = rng.choice([0, 1, 2, 4, 6, 8, rng.randrange(0, 16)])
            ram.wr(0x80065A10, 4, (rng.getrandbits(32) & ~0x1E00) | (n << 9))
            racers = [0x80120000 + 0x400 * i for i in range(16)]
            for i in range(16):
                ram.wr(0x800682C8 + 4 * i, 4, racers[i])
                ram.wr(racers[i] + 0x258, 1, rng.choice([rng.randrange(0, 8), rng.getrandbits(8)]))
            rank = rng.choice([0, 1, 2, 3, 7, 8, 255, 0x100, 0xFFFFFFFF, rng.randrange(0, 8)])
            want = self.check(ram, 0x80038EE0, (rank,), lambda g: self.c('mmr_racer_at_rank')(ctypes.byref(g), rank))
            seen.add((n > 0, want == racers[0]))
        self.assertGreaterEqual(len(seen), 3)

    def test_racer_root_matrix_and_heading(self):
        rng = self.rng
        for _ in range(1000):
            ram = self.base.copy()
            racer = 0x80120000 + 4 * rng.randrange(0, 2000)
            model = 0x80140000 + 4 * rng.randrange(0, 100)
            ram.wr(racer + 0x2E4, 4, model)
            ram.wr(model + 4, 4, rng.choice([0x80150000, 0xFFFFFFF8, rng.getrandbits(32)]))
            self.check(ram, 0x80039040, (racer,), lambda g: self.c('mmr_racer_root_matrix')(ctypes.byref(g), racer))
            node = 0x80160000 + 4 * rng.randrange(0, 100)
            ram.wr(racer + 0x30C, 4, node if rng.random() < 0.9 else racer + 0x13E - 0x58)   # node aliasing the heading
            ram.wr(racer + 0x13E, 2, rng.getrandbits(16))
            for off in range(0, 0x80, 2):
                ram.wr(node + off, 2, rng.getrandbits(16))
            self.check(ram, 0x8003976C, (racer,), lambda g: self.c('mmr_racer_heading_to_node')(ctypes.byref(g), racer))

    def test_pad_and_port_tables(self):
        rng = self.rng
        for _ in range(3000):
            ram = self.base.copy()
            ram.wr(0x80076540, 4, rng.choice([0, 0xFFFFFFFF, rng.getrandbits(32), rng.getrandbits(32)]))
            for i in range(16):
                ram.wr(0x800764E8 + 4 * i, 4, rng.getrandbits(32))
            for i in range(32):
                ram.wr(0x80076488 + i, 1, rng.choice([rng.randrange(0, 4), rng.getrandbits(8)]))
            slot = rng.choice([0, 1, 2, 3, 31, 32, 33, 0xFFFFFFFF, rng.getrandbits(32)])
            self.check(ram, 0x8002E6A8, (slot,), lambda g: self.c('mmr_pad_is_connected')(ctypes.byref(g), slot))
            port = rng.choice([0, 1, 2, 3, 4, 15, rng.randrange(0, 16), 0x40000000, 0xFFFFFFFF])
            self.check(ram, 0x8002E720, (port,), lambda g: self.c('mmr_pad_port_type')(ctypes.byref(g), port))
            player = rng.choice([0, 1, 2, 3, 7, 31, 0x10001, 0x1FFFF, 0xFFFF, 0xFFFFFFFF, 0x8000, rng.randrange(0, 32)])
            self.check(ram, 0x8002E73C, (player,), lambda g: self.c('mmr_player_port')(ctypes.byref(g), player))
            player = rng.choice([0, 1, 2, 3, 7, 31, rng.randrange(0, 32), 0xFFFFFFFF, 0x80000000])
            self.check(ram, 0x8002E8F4, (player,), lambda g: self.c('mmr_pad_config')(ctypes.byref(g), player))

    def state_ctx(self, ram):
        rng = self.rng
        ctx, entries, records = 0x80120000, 0x80121000, 0x80122000
        ram.wr(ctx, 4, rng.getrandbits(32))
        ram.wr(ctx + 4, 4, entries)
        ram.wr(ctx + 12, 4, records)
        for i in range(64):
            ram.wr(entries + 4 * i, 4, rng.getrandbits(32))
        for i in range(0x800):
            ram.wr(records + i, 1, rng.getrandbits(8))
        return ctx

    def test_state_functions(self):
        rng = self.rng
        outcomes = set()
        for _ in range(3000):
            ram = self.base.copy()
            ctx = self.state_ctx(ram)
            slot = rng.choice([0, 1, 2, 3, 7, rng.randrange(0, 16)])
            state = rng.choice([0, 1, 5, 0x7F, rng.randrange(0, 0x7F)])
            self.check(ram, 0x80053360, (ctx, slot), lambda g: self.c('mmr_state_get')(ctypes.byref(g), ctx, slot))
            if rng.random() < 0.3:                            # priority bits 21..23 zero: the 255 path
                e = ram.rd(0x80121000 + 12 * slot, 4) & ~(7 << 21)
                ram.wr(0x80121000 + 12 * slot, 4, e)
            outcomes.add(self.check(ram, 0x80053388, (ctx, slot),
                                    lambda g: self.c('mmr_state_pending')(ctypes.byref(g), ctx, slot)) == 255)
            self.check(ram, 0x800533C4, (ctx, state), lambda g: self.c('mmr_state_info_flags')(ctypes.byref(g), ctx, state))
            self.check(ram, 0x800533DC, (ctx, slot), lambda g: self.c('mmr_state_flags_of_slot')(ctypes.byref(g), ctx, slot))
            ram.wr(ctx, 4, (rng.getrandbits(32) & ~(0xFFF << 12)) | (slot << 12))
            want = self.check(ram, 0x80053540, (ctx,), lambda g: self.c('mmr_state_just_entered')(ctypes.byref(g), ctx))
            outcomes.add(("entered", want))
        self.assertEqual(outcomes, {True, False, ("entered", 0), ("entered", 1)})

    def test_matrix_identity(self):
        rng = self.rng
        for _ in range(500):
            ram = self.base.copy()
            m = 0x80120000 + 2 * rng.randrange(0, 4000)
            if rng.random() < 0.5:
                m &= ~3
            for off in range(-4, 40, 2):
                ram.wr(m + off, 2, rng.getrandbits(16))
            want = self.check(ram, 0x8001A960, (m,), lambda g: self.c('mmr_matrix_identity')(ctypes.byref(g), m))
            self.assertEqual(want, m)

    def test_instance_set_position(self):
        rng = self.rng
        for _ in range(2000):
            ram = self.base.copy()
            inst = 0x80120000 + 4 * rng.randrange(0, 1000)
            root = rng.choice([0x80140000 + 4 * rng.randrange(0, 100), inst + 4 * rng.randrange(0, 20) - 0x52 + 0x14,
                               inst - 0x52 + 0x18 + rng.randrange(0, 8)])   # the root flags may overlap the position
            for off in range(0, 0x60, 2):
                ram.wr(inst + off, 2, rng.getrandbits(16))
                ram.wr((root & ~1) + off, 2, rng.getrandbits(16))
            ram.wr(inst + 4, 4, root & ~1)
            x, y, z = (rng.choice([0, 1, 0xFFFF, 0x10000, 0xFFFFFFFF, rng.getrandbits(32)]) for _ in range(3))
            want = self.check(ram, 0x80026840, (inst, x, y, z),
                              lambda g: self.c('mmr_instance_set_position')(ctypes.byref(g), inst, x, y, z))
            self.assertEqual(want, inst)

    def test_racer_add_external_push(self):
        rng = self.rng
        for _ in range(2000):
            ram = self.base.copy()
            racer = 0x80120000 + 4 * rng.randrange(0, 1000)
            vec = rng.choice([0x80150000 + 4 * rng.randrange(0, 50), racer + 0x3C8, racer + 0x3C4,
                              racer + 0x3CC, racer + 0x3D0 - 8, racer + 0x3D4])  # overlapping the sums
            for off in range(0x3B8, 0x3E8, 4):
                ram.wr(racer + off, 4, self.rnd32())
            for off in range(0, 12, 4):
                ram.wr(vec + off, 4, self.rnd32())
            self.check(ram, 0x8003356C, (racer, vec),
                       lambda g: self.c('mmr_racer_add_external_push')(ctypes.byref(g), racer, vec))


@unittest.skipUnless(CC, "no C compiler")
@unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
class DecompBatch4(_OriginalVsC, unittest.TestCase):
    """Batch 4: race code from GAME.BIN (mapped at 0x80084B40 in the interpreter's memory). Same
    comparison as the other batches: v0 and every byte of RAM against the original instructions."""

    def c(self, name):
        return getattr(self.core, name)

    def test_racer_cell_speed_hint(self):
        rng = self.rng
        seen = set()
        for _ in range(3000):
            ram = self.base.copy()
            racer = 0x80120000 + 4 * rng.randrange(0, 1000)
            cell = rng.choice([0, 0x80150000 + rng.randrange(0, 0x1000), racer + 0x100, racer + 0x380 - 5, 0xFFFFFFFB])
            for off in range(0x2D0, 0x390, 4):
                ram.wr(racer + off, 4, rng.getrandbits(32))
            ram.wr(racer + 0x2E0, 4, cell)
            ram.wr(racer + 0x31C, 4, rng.getrandbits(32) | (8 if rng.random() < 0.6 else 0))
            for off in range(0, 16):
                ram.wr(cell + off, 1, rng.getrandbits(8))
            want = self.check(ram, 0x80093FD4, (racer,), lambda g: self.c('mmr_racer_cell_speed_hint')(ctypes.byref(g), racer))
            seen.add((cell != 0, (ram.rd(racer + 0x31C, 4) >> 3) & 1))
        self.assertEqual(len(seen), 4)                        # (cell?, bit 3?): all four combinations

    def test_object_position_get(self):
        rng = self.rng
        for _ in range(3000):
            ram = self.base.copy()
            obj = 0x80120000 + 4 * rng.randrange(0, 1000)
            inst = 0x80150000 + 4 * rng.randrange(0, 500)
            ram.wr(obj + 0x24, 4, inst)
            for off in range(0, 0x30, 2):
                ram.wr(inst + off, 2, rng.getrandbits(16))
            out = rng.choice([0x80160000 + 4 * rng.randrange(0, 50), obj + 0x24, obj + 0x20, obj + 0x1C, inst + 0x18,
                              inst + 0x14, inst + 0x1A - 4, 0x80170000])
            self.check(ram, 0x8009449C, (rng.getrandbits(32), obj, out),
                       lambda g: self.c('mmr_object_position_get')(ctypes.byref(g), obj, out))

    def test_trigger_fall_reason(self):
        results = set()
        for code in list(range(0, 300)) + [0xFFFFFFFF, 0xFFFFFFCD, 0x80000033, 0x100000B, 0x1000003F, 0xFFFFFFF5]:
            want = run_mips(self.base.copy(), 0x80094594, (code,))
            self.assertEqual(self.c('mmr_trigger_fall_reason')(code), want, hex(code))
            results.add(want)
        for _ in range(2000):
            code = self.rng.getrandbits(32)
            self.assertEqual(self.c('mmr_trigger_fall_reason')(code), run_mips(self.base.copy(), 0x80094594, (code,)))
        self.assertEqual(results, {0, 1, 5, 6, 12})

    def test_best_lap_compare(self):
        rng = self.rng
        for _ in range(3000):
            ram = self.base.copy()
            racers = [0x80120000 + 0x400 * i for i in range(16)]
            for i in range(16):
                ram.wr(0x800682C8 + 4 * i, 4, racers[i])
                ram.wr(racers[i] + 0x240, 4, rng.choice([0, 0x7FFFFFFF, 0x80000000, rng.getrandbits(32), rng.randrange(0, 5000)]))
            pa, pb = 0x80110000 + rng.randrange(0, 0x100), 0x80110200 + rng.randrange(0, 0x100)
            if rng.random() < 0.2:
                pb = pa
            ram.wr(pa, 1, rng.randrange(16))
            ram.wr(pb, 1, rng.randrange(16))
            self.check(ram, 0x800A2EE8, (pa, pb), lambda g: self.c('mmr_best_lap_compare')(ctypes.byref(g), pa, pb))

    def test_angle_midpoint(self):
        rng = self.rng
        pairs = [(a, b) for a in (0, 1, 2047, 2048, 4095, 0x7FFF, 0x8000, 0xFFFF, 0xF800, 0xFFFFF800, 0x12345)
                 for b in (0, 1, 2047, 2048, 2049, 0x7FFF, 0x8000, 0x8001, 0xFFFF, 0xF000, 0xF7FF, 0xF800, 0xFFFFFFFF, 0x7FFFFFFF)]
        pairs += [(rng.getrandbits(16), rng.getrandbits(16)) for _ in range(3000)]
        pairs += [(rng.getrandbits(32), rng.getrandbits(32)) for _ in range(3000)]
        pairs += [(a, (a + rng.randrange(-6000, 6000)) & 0xFFFF) for a in (rng.getrandbits(16) for _ in range(2000))]
        branches, declined = set(), 0
        out = ctypes.c_uint32(0xDEAD)
        for a, b in pairs:
            ram = self.base.copy()
            try:
                want = run_mips(ram, 0x800AB85C, (a, b))
            except AssertionError as e:
                self.assertEqual(str(e), "did not return")   # the original never ends: the C must decline
                self.assertEqual(self.c('mmr_angle_midpoint')(a, b, ctypes.byref(out)), 0, (hex(a), hex(b)))
                declined += 1
                continue
            self.assertEqual(self.c('mmr_angle_midpoint')(a, b, ctypes.byref(out)), 1, (hex(a), hex(b)))
            self.assertEqual(out.value, want, (hex(a), hex(b)))
            sa, sb = (a & 0xFFFF) - (0x10000 if a & 0x8000 else 0), (b & 0xFFFF) - (0x10000 if b & 0x8000 else 0)
            branches.add((sa + 2048 < sb, sb < sa - 2048))
        self.assertEqual(len(branches), 3)                    # wrapped down, wrapped up, untouched
        self.assertGreater(declined, 3)                       # endless loops of the original, all declined
        # and the other way: whenever the C declines, the original really does not end
        for a, b in ((0x7FFF, 0), (0x8000, 0x7FFF), (0x7FFF, 0x5000)):
            self.assertEqual(self.c('mmr_angle_midpoint')(a, b, ctypes.byref(out)), 0)
            with self.assertRaises(AssertionError):
                run_mips(self.base.copy(), 0x800AB85C, (a, b), limit=20000)

    def test_racer_effect_unlink_and_dust_update(self):
        rng = self.rng
        seen = set()
        for _ in range(2000):
            ram = self.base.copy()
            racer = 0x80120000 + 4 * rng.randrange(0, 1000)
            effect = rng.choice([0, 0x80150000, rng.getrandbits(32)])
            held = effect if rng.random() < 0.5 else rng.choice([0, 0x80150004, rng.getrandbits(32)])
            for off in range(0x2A0, 0x2B8, 4):
                ram.wr(racer + off, 4, rng.getrandbits(32))
            ram.wr(racer + 0x2AC, 4, held)
            self.check(ram, 0x800ABD58, (racer, effect), lambda g: self.c('mmr_racer_effect_unlink')(ctypes.byref(g), racer, effect))
            seen.add(held == effect)
            fx = 0x80140000 + 4 * rng.randrange(0, 1000)
            for off in range(0, 0x70, 4):
                ram.wr(fx + off, 4, rng.getrandbits(32))
            ram.wr(fx + 0x60, 4, rng.choice([0, 0, 1, rng.getrandbits(32)]))
            self.check(ram, 0x800AD160, (rng.getrandbits(32), fx), lambda g: self.c('mmr_dust_effect_update')(ctypes.byref(g), fx))
        self.assertEqual(seen, {True, False})
        # the effect pointer 0 matches an empty slot: the write still happens (a zero over a zero)
        ram = self.base.copy()
        self.check(ram, 0x800ABD58, (0x80120000, 0), lambda g: self.c('mmr_racer_effect_unlink')(ctypes.byref(g), 0x80120000, 0))

    def ghost_setup(self, ram):
        rng = self.rng
        racers = [0x80120000 + 0x400 * i for i in range(16)]
        n = rng.choice([0, 1, 2, 4, 6, rng.randrange(0, 16)])
        mode = rng.choice([1, 1, 1, 0, 2, 3, rng.randrange(0, 16)])
        ram.wr(STATE + 4, 4, (rng.getrandbits(32) & ~(0xF << 13)) | (mode << 13))
        ram.wr(STATE + 8, 4, (rng.getrandbits(32) & ~((1 << 21) | (0xF << 12))) | (rng.randrange(2) << 21) | (n << 12))
        times = [rng.choice([0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, 0, rng.randrange(0, 60), rng.getrandbits(32)]) for _ in range(16)]
        for i in range(16):
            ram.wr(0x800682C8 + 4 * i, 4, racers[i])
            ram.wr(racers[i] + 0x240, 4, times[i])
            ram.wr(racers[i] + 0x23C, 4, times[i] if rng.random() < 0.6 else rng.randrange(0, 60))
        ram.wr(0x800BF9B8, 4, rng.choice([0, 30, 59, rng.getrandbits(32), 0x7FFFFFFF]))
        return racers

    def test_ghost_is_new_best(self):
        rng = self.rng
        seen = set()
        for _ in range(6000):
            ram = self.base.copy()
            racers = self.ghost_setup(ram)
            racer = racers[rng.randrange(0, 16)]
            want = self.check(ram, 0x800B7804, (racer,), lambda g: self.c('mmr_ghost_is_new_best')(ctypes.byref(g), racer))
            mode = (ram.rd(STATE + 4, 4) >> 13) & 0xF
            seen.add((mode == 1, (ram.rd(STATE + 8, 4) >> 21) & 1 if mode == 1 else (ram.rd(STATE + 8, 4) >> 12) & 0xF == 0, want))
        # every outcome of both modes was met
        self.assertTrue({(True, 0, 0), (True, 0, 1), (True, 1, 0), (True, 1, 1), (False, True, 1), (False, False, 0), (False, False, 1)} <= seen, sorted(seen))

    def test_ghost_disarm(self):
        rng = self.rng
        for _ in range(1500):
            ram = self.base.copy()
            a = 0x80130000 + 4 * rng.randrange(0, 200)
            b = a if rng.random() < 0.2 else 0x80138000 + 4 * rng.randrange(0, 200)
            if rng.random() < 0.1:
                a = 0x800BF9AC                                # the second buffer's flag word overlaps a pointer
            ram.wr(0x800BF9B0, 4, a)
            ram.wr(0x800BF9B4, 4, b)
            for p in (a, b):
                ram.wr(p + 4, 4, rng.getrandbits(32))
            ram.wr(0x800BF9B0, 4, a)
            ram.wr(0x800BF9B4, 4, b)
            self.check(ram, 0x800B7F6C, (), lambda g: self.c('mmr_ghost_disarm')(ctypes.byref(g)))

    def test_target_marks_age(self):
        rng = self.rng
        for _ in range(2500):
            ram = self.base.copy()
            n = rng.choice([0, 1, 2, 4, 6, 8, rng.randrange(0, 16)])
            ram.wr(0x80065A10, 4, (rng.getrandbits(32) & ~0x1E00) | (n << 9))
            racers = [0x80120000 + 0x400 * i for i in range(16)]
            for i in range(16):
                r = racers[i]
                if rng.random() < 0.15:
                    r = 0
                elif rng.random() < 0.1:
                    r = racers[rng.randrange(16)]            # the same racer twice: aged twice
                elif rng.random() < 0.03:
                    r = 0x80065A10 - 0x2A0                    # its item word is the racer count itself
                ram.wr(0x800682C8 + 4 * i, 4, r)
                ram.wr(racers[i] + 0x2A0, 4, rng.getrandbits(32))
            self.check(ram, 0x800B7210, (), lambda g: self.c('mmr_target_marks_age')(ctypes.byref(g)))

    FIND = (('roach1', 0x800B3868, 0x146, 0x10C), ('waldo', 0x800B38E8, 0x116, 0x104),
            ('beatbox', 0x800B3968, 0x11C, 0x104), ('toxin', 0x800B39EC, 0x108, 0x104),
            ('roach2', 0x800B3A6C, 0x138, 0x104), ('vortex', 0x800B3AEC, 0x10E, 0x104))

    def test_effect_oldest_find(self):
        rng = self.rng
        for name, entry, tag_off, age_off in self.FIND:
            seen = set()
            for _ in range(3000):
                ram = self.base.copy()
                fx = 0x80130000 + 4 * rng.randrange(0, 400)
                e = fx + 32
                for off in range(0, 0x160, 4):
                    ram.wr(e + off, 4, rng.getrandbits(32))
                ram.wr(fx + 28, 4, rng.choice([3, 3, 3, 3, 0, 2, rng.getrandbits(32)]))
                idv = rng.choice([0, 1, 5, 0xFF, 0x100, 0xFFFFFFFF])
                ram.wr(0x80076604 + 8, 4, idv)
                ram.wr(e + 0xF8, 1, idv if rng.random() < 0.85 and idv < 256 else rng.choice([0, 1, 5, 0xFF]))
                tagv = rng.choice([0, 1, 2, 0xFFFFFFFF, 0x80, 0xFF, 7])
                ram.wr(0x80076604 + 12, 4, tagv)
                ram.wr(e + tag_off, 1, (tagv & 0xFF) if rng.random() < 0.6 else rng.choice([0, 1, 2, 0x7F, 0x80, 0xFF, 5]))
                ram.wr(0x80076604, 4, rng.choice([0, 0, 0x80140000, 0x80150000]))
                ram.wr(0x80076604 + 0x14, 4, rng.choice([0, 100, 0x7FFFFFFF, 0x80000000, rng.getrandbits(32)]))
                ram.wr(e + age_off, 4, rng.choice([0, 99, 100, 101, 0x80000000, 0x7FFFFFFF, rng.getrandbits(32)]))
                want = self.check(ram, entry, (fx,), lambda g: self.c('mmr_effect_oldest_find_' + name)(ctypes.byref(g), fx))
                seen.add((ram.rd(0x80076604, 4) != self.check_after(ram, entry, fx)))
            self.assertEqual(seen, {True, False}, name)       # the best record was both replaced and left alone

    def check_after(self, ram, entry, fx):
        ref = ram.copy()
        run_mips(ref, entry, (fx,))
        return ref.rd(0x80076604, 4)


if __name__ == "__main__":
    unittest.main()


def _mips_i(op, rs, rt, imm):
    return (op << 26) | (rs << 21) | (rt << 16) | (imm & 0xFFFF)


def _mips_r(rs, rt, rd, sh, fn):
    return (rs << 21) | (rt << 16) | (rd << 11) | (sh << 6) | fn


class InterpreterCalls(unittest.TestCase):
    """The interpreter runs callees: `jal` links ra after the delay slot, `jr ra` returns into the
    caller, calls nest, and the instruction count includes the callees and the delay slots."""

    def test_jal_nesting_and_count(self):
        ram = Ram()
        outer, inner = 0x80100000, 0x80100100
        code = [
            _mips_i(9, 29, 29, -8),                      # addiu sp,sp,-8
            _mips_i(0x2B, 29, 31, 0),                    # sw ra,0(sp)
            (3 << 26) | ((inner >> 2) & 0x3FFFFFF),      # jal inner
            _mips_i(9, 4, 4, 1),                         #   delay: a0 += 1 (runs before inner)
            (3 << 26) | ((inner >> 2) & 0x3FFFFFF),      # jal inner
            _mips_r(2, 0, 4, 0, 0x21),                   #   delay: a0 = v0 + 0 (v0 from the first call)
            _mips_i(0x23, 29, 31, 0),                    # lw ra,0(sp)
            _mips_i(9, 29, 29, 8),                       # addiu sp,sp,8
            _mips_r(31, 0, 0, 0, 8),                     # jr ra
            0,                                           #   nop
        ]
        callee = [_mips_r(31, 0, 0, 0, 8),               # jr ra
                  _mips_r(0, 4, 2, 1, 0)]                #   delay: v0 = a0 << 1
        ram.load(outer, b"".join(struct.pack("<I", w) for w in code))
        ram.load(inner, b"".join(struct.pack("<I", w) for w in callee))
        for a0 in (5, 0, 0x7FFFFFFF):
            counter = []
            v0 = run_mips(ram, outer, (a0,), counter=counter)
            self.assertEqual(v0, (((a0 + 1) << 1) << 1) & 0xFFFFFFFF)   # inner(a0 + 1), then inner of that
            self.assertEqual(counter, [14])                              # 10 outer + 2 + 2 inner
        # the caller's return address and stack survive the nested calls
        self.assertEqual(ram.rd(0x801F0000 - 8, 4), SENTINEL)

    def test_jalr_links_after_delay_slot(self):
        ram = Ram()
        base, target = 0x80100000, 0x80100100
        code = [_mips_i(15, 0, 8, 0x8010), _mips_i(13, 8, 8, 0x0100),   # t0 = target
                _mips_i(9, 31, 16, 0),                                     # s0 = ra (saved by hand)
                _mips_r(8, 0, 31, 0, 9),                                   # jalr ra,t0
                _mips_i(9, 0, 5, 7),                                       #   delay: a1 = 7
                _mips_r(16, 0, 31, 0, 0x21),                               # ra = s0
                _mips_r(31, 0, 0, 0, 8), 0]                                # jr ra ; nop
        callee = [_mips_r(31, 0, 0, 0, 8), _mips_r(5, 4, 2, 0, 0x21)]      # jr ra ; v0 = a0 + a1
        ram.load(base, b"".join(struct.pack("<I", w) for w in code))
        ram.load(target, b"".join(struct.pack("<I", w) for w in callee))
        self.assertEqual(run_mips(ram, base, (35,)), 42)


STATE_CTX = 0x800BE434
RACERS = [0x80130000 + 0x400 * i for i in range(4)]
SPECIAL_STATES = (12, 13, 17, 22, 34, 55)


@unittest.skipUnless(CC, "no C compiler")
@unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
class DecompBatch5(_OriginalVsC, unittest.TestCase):
    """Batch 5: functions that call other functions. The original instructions run in the interpreter
    callees included (the callee C is then what the C of the function calls directly); v0 and every
    byte of RAM must come out identical, except the original's own stack frame."""

    def c(self, name):
        return getattr(self.core, name)

    def world(self, ram, n=4):
        """Racer table (4 racers of 0x400 random bytes), the racing state context at its real address
        (12-byte entries, 16-byte state records) and the game mode words."""
        rng = self.rng
        for i, r in enumerate(RACERS[:n]):
            ram.wr(0x800682C8 + 4 * i, 4, r)
            for off in range(0, 0x400, 4):
                ram.wr(r + off, 4, rng.getrandbits(32))
            ram.wr(r + 0x336, 2, rng.choice([0, 1, 2, 3, rng.randrange(0, 24)]))      # state slot
        entries, records = 0x80121000, 0x80122000
        ram.wr(STATE_CTX, 4, rng.getrandbits(32))
        ram.wr(STATE_CTX + 4, 4, entries)
        ram.wr(STATE_CTX + 12, 4, records)
        for s in range(32):
            st = rng.choice(SPECIAL_STATES + (rng.randrange(128),))
            pend = rng.choice(SPECIAL_STATES + (rng.randrange(128),))
            prio = rng.choice([0, 0, 1, 3, 7])
            e = (rng.getrandbits(1) << 31) | (prio << 21) | (pend << 14) | (st << 7) | rng.getrandbits(7)
            ram.wr(entries + 12 * s, 4, e)
        for i in range(128 * 16):
            ram.wr(records + i, 1, rng.getrandbits(8))
        ram.wr(0x80065A10, 4, rng.getrandbits(32))                                      # game mode word
        ram.wr(0x80068A9C, 1, rng.choice([0, 1, 5]))
        return ram

    def racer_flags(self, ram, racer, off, bits=(), p=0.5):
        """Random bits in the word at racer+off, each of `bits` forced with probability p."""
        w = self.rng.getrandbits(32)
        for b in bits:
            w = (w | (1 << b)) if self.rng.random() < p else (w & ~(1 << b))
        ram.wr(racer + off, 4, w)

    def test_racer_set_braking_and_vibration(self):
        rng = self.rng
        for _ in range(500):
            ram = self.world(self.base.copy())
            racer = rng.choice(RACERS)
            want = self.check(ram, 0x8009412C, (racer,), lambda g: self.c('mmr_racer_set_braking')(ctypes.byref(g), racer),
                              tag="set_braking")
            self.assertEqual(want, 4096)
        seen = set()
        for _ in range(1500):
            ram = self.base.copy()
            for k in range(8):
                ram.wr(0x80076488 + k, 1, rng.randrange(0, 4))
            for k in range(4):
                ram.wr(0x80078DE8 + 16 * k, 2, rng.choice([0, 0, 1, 0x8000, rng.getrandbits(16)]))
            player = rng.choice([0, 1, 2, 3, 0x10002, 0xFFFF0001, rng.randrange(0, 5)])
            want = self.check(ram, 0x800449DC, (player,), lambda g: self.c('mmr_vibration_is_on')(ctypes.byref(g), player),
                              tag="vibration_is_on")
            seen.add(want)
        self.assertEqual(seen, {0, 1})

    def test_racer_part_position_get(self):
        rng = self.rng
        seen = set()
        for _ in range(2500):
            ram = self.world(self.base.copy())
            racer = RACERS[0]
            model, plist, nodes, root = 0x80140000, 0x80141000, 0x80142000, 0x80143000
            count = rng.choice([0, 1, 2, 3, 5, rng.randrange(0, 12)])
            ram.wr(racer + 0x2E4, 4, model)
            ram.wr(model + 0x38, 4, (count << 26) | rng.getrandbits(26))
            ram.wr(model + 12, 4, plist)
            ram.wr(model + 4, 4, root)
            ram.wr(plist + 4, 4, plist + 0x40)
            ids = [rng.randrange(0, 5) for _ in range(count)]
            for i, v in enumerate(ids):
                for b in range(8):
                    ram.wr(plist + 0x40 + 8 * i + b, 1, rng.getrandbits(8))
                ram.wr(plist + 0x40 + 8 * i + 6, 1, v)
            ram.wr(root + 8, 4, nodes)
            for i in range(40):
                for off in range(0, 0x60, 4):
                    ram.wr(nodes + 0x80 * i + off, 4, rng.getrandbits(32))
                ram.wr(nodes + 0x80 * i + 12, 4, nodes + 0x80 * (i + 1) if rng.random() > 0.05 else 0)
            key = rng.choice([0, 1, 2, 3, 4, 7, 0x100, rng.getrandbits(32)])
            # the output may overlap the node it is copied from (loads and stores interleave)
            out = rng.choice([0x80150000, 0x80150010, nodes + 0x44 - 4, nodes + 0x44 + 4, nodes + 0x80 * 2 + 0x40, nodes + 0x80 * 3 + 0x4C - 8])
            seen.add(self.check(ram, 0x800390B0, (racer, out, key),
                                lambda g: self.c('mmr_racer_part_position_get')(ctypes.byref(g), racer, out, key),
                                tag="racer_part_position_get"))
        self.assertEqual(seen, {0, 1})

    def test_pad_digital_steer_get(self):
        rng = self.rng
        seen = set()
        for _ in range(3000):
            ram = self.base.copy()
            for k in range(100):
                cur = rng.choice([0, 0, rng.getrandbits(8)])
                ram.wr(0x800763C8 + k, 1, cur)
                ram.wr(0x80076308 + k, 1, cur if rng.random() < 0.4 else rng.getrandbits(8))
            for p in range(4):
                ram.wr(0x80065A0C + 48 * p + 0x3C, 4, rng.choice([0, 0, 0, 1, 0x80000000, rng.getrandbits(32)]))
            player = rng.randrange(0, 4)
            v = self.check(ram, 0x80039650, (player,), lambda g: self.c('mmr_pad_digital_steer_get')(ctypes.byref(g), player),
                           tag="pad_digital_steer_get")
            seen.add((ram.rd(0x80065A0C + 48 * player + 0x3C, 4) != 0, v == 0))
        self.assertEqual(len(seen), 3)                        # locked / free and zero / free and non-zero

    def test_fall_effect_and_state34_update(self):
        rng = self.rng
        seen = set()
        for _ in range(3000):
            ram = self.world(self.base.copy())
            racer = rng.choice(RACERS)
            fx = rng.choice([0x80160000, 0x80160100, racer + 0x300, racer + 0x336 - 4])
            ram.wr(fx + 4, 4, rng.getrandbits(32) | 1)
            v = self.check(ram, 0x800ACD10, (racer, fx), lambda g: self.c('mmr_fall_effect14_update')(ctypes.byref(g), racer, fx),
                           tag="fall_effect14_update")
            seen.add(("14", v == 17))
            ram.wr(fx + 4, 4, rng.getrandbits(32) | 1)
            v = self.check(ram, 0x800ABA98, (racer, fx), lambda g: self.c('mmr_state34_fx_update')(ctypes.byref(g), racer, fx),
                           tag="state34_fx_update")
            seen.add(("34", v == 34))
        self.assertEqual(len(seen), 4)

    def test_state_exits_and_enter(self):
        rng = self.rng
        funcs = [(0x800B34C0, 'mmr_state54_exit', "state54_exit"), (0x800B350C, 'mmr_state55_exit', "state55_exit"),
                 (0x800B24C4, 'mmr_state13_53_exit', "state13_53_exit"), (0x800B2B2C, 'mmr_state33_exit', "state33_exit"),
                 (0x800B3320, 'mmr_state48_exit', "state48_exit"), (0x800B32AC, 'mmr_state45_exit', "state45_exit")]
        seen = set()
        for k in range(3000):
            ram = self.world(self.base.copy())
            idx = rng.randrange(0, 4)
            racer = RACERS[idx]
            aliased = rng.random() < 0.15
            if aliased:                                       # the racer record overlaps the table / its own flags
                ram.wr(0x800682C8 + 4 * idx, 4, 0x800682C8 - 0x31C + 4 * rng.randrange(0, 6))
            racer = ram.rd(0x800682C8 + 4 * idx, 4)
            self.racer_flags(ram, racer, 0x31C, bits=(0,))
            for entry, name, tag in funcs:
                r = ram.copy()
                v = self.check(r, entry, (rng.getrandbits(32), idx),
                               lambda g: self.c(name)(ctypes.byref(g), idx), tag=tag)
                if not aliased:
                    seen.add((name, ram.rd(racer + 0x31C, 4) & 1, v == 4096))
            # StateJustEntered is a0 = the context of the original call, not read from the table
            ctx = rng.choice([STATE_CTX, 0x80124000])
            if ctx != STATE_CTX:
                ram.wr(ctx, 4, (rng.getrandbits(32) & ~(0xFFF << 12)) | (rng.randrange(0, 32) << 12))
                ram.wr(ctx + 4, 4, 0x80121000)
                ram.wr(ctx + 12, 4, 0x80122000)
            else:
                ram.wr(ctx, 4, (rng.getrandbits(32) & ~(0xFFF << 12)) | (rng.randrange(0, 32) << 12))
            v = self.check(ram, 0x800B1D94, (ctx, idx), lambda g: self.c('mmr_state37_enter')(ctypes.byref(g), ctx, idx),
                           tag="state37_enter")
            seen.add(("enter", v != 0, None))
        for _, name, _ in funcs:                          # bit 0 clear: no call (v0 != 4096 unless the word says so); set: v0 = 4096
            self.assertEqual({(bit, called) for n, bit, called in seen if n == name and bit == 1}, {(1, True)})
            self.assertIn((name, 0, False), seen)
        self.assertIn(("enter", True, None), seen)
        self.assertIn(("enter", False, None), seen)

    def test_racer_pause_owner_claim(self):
        rng = self.rng
        seen = set()
        for _ in range(3000):
            ram = self.world(self.base.copy())
            owner = rng.choice([255, 255, 255, 0, 3, rng.getrandbits(8)])
            ram.wr(0x800BDED4, 1, owner)
            slot = rng.randrange(0, 4)
            for r in RACERS:
                self.racer_flags(ram, r, 0x31C, bits=(10,))
            ram.wr(RACERS[slot] + 0x336, 2, rng.randrange(0, 24))
            bit10 = (ram.rd(RACERS[slot] + 0x31C, 4) >> 10) & 1
            v = self.check(ram, 0x8009DDDC, (slot,), lambda g: self.c('mmr_racer_pause_owner_claim')(ctypes.byref(g), slot),
                           tag="racer_pause_owner_claim")
            seen.add("owned" if owner != 255 else "bit 10" if bit10 else "claimed" if v == 1 else "refused")
            self.assertEqual(v, 255 if owner != 255 else 1 if bit10 else v)
        self.assertEqual(seen, {"owned", "bit 10", "claimed", "refused"})

    def test_racer_state_predicates(self):
        rng = self.rng
        seen = set()
        for _ in range(4000):
            ram = self.world(self.base.copy())
            racer = rng.choice(RACERS)
            v = self.check(ram, 0x800A2F20, (racer,), lambda g: self.c('mmr_racer_in_attack_or_respawn_state')(ctypes.byref(g), racer),
                           tag="racer_in_attack_or_respawn_state")
            seen.add(("attack", v))
            for r in RACERS:
                self.racer_flags(ram, r, 0x31C, bits=(6,))
            v = self.check(ram, 0x800A2D88, (racer,), lambda g: self.c('mmr_racer_is_racing')(ctypes.byref(g), racer),
                           tag="racer_is_racing")
            mode = (ram.rd(0x80065A10, 4) >> 6) & 7
            seen.add(("racing", v, ram.rd(0x80068A9C, 1) != 0, mode == 3, mode == 0))
            n = rng.randrange(0, 5)
            ram.wr(0x80065A10, 4, (ram.rd(0x80065A10, 4) & ~(0xF << 9)) | (n << 9))
            exclude = rng.choice(RACERS + [0, 0x1234])
            v = self.check(ram, 0x800A2214, (exclude,), lambda g: self.c('mmr_racers_still_racing')(ctypes.byref(g), exclude),
                           tag="racers_still_racing")
            seen.add(("still", v))
        self.assertTrue({("attack", 0), ("attack", 1)} <= seen)
        self.assertTrue({("still", i) for i in range(4)} <= seen)
        racing = {k[1:] for k in seen if k[0] == "racing"}
        for flag in (0, 1):                                   # mode byte clear, mode 3, mode 0, other: both results
            self.assertIn((flag, False, False, False), racing)
            self.assertIn((flag, True, True, False), racing)
            self.assertIn((flag, True, False, True), racing)
        self.assertIn((1, True, False, False), racing)

    def test_attack_buttons_read(self):
        rng = self.rng
        seen = set()
        for _ in range(3000):
            ram = self.world(self.base.copy())
            racer = rng.choice(RACERS)
            for k in range(100):
                cur = rng.getrandbits(8)
                ram.wr(0x800763C8 + k, 1, cur)
                ram.wr(0x80076308 + k, 1, cur if rng.random() < 0.4 else rng.getrandbits(8))
            ram.wr(racer + 0x336, 2, rng.randrange(0, 4))
            item = rng.getrandbits(32) & ~(7 << 21)
            if rng.random() < 0.5:
                item |= rng.randrange(1, 8) << 21
            ram.wr(racer + 0x2A0, 4, item)
            self.racer_flags(ram, racer, 0x320, bits=(11,))
            oa, ob = rng.choice([(0x80170000, 0x80170004), (racer + 0x336, 0x80170004), (0x80170000, racer + 0x336),
                                 (racer + 0x2A0, 0x80170008), (0x80170008, racer + 0x320)])
            ram.wr(oa, 4, rng.getrandbits(32))
            ram.wr(ob, 4, rng.getrandbits(32))
            v = self.check(ram, 0x800B7100, (racer, oa, ob), lambda g: self.c('mmr_attack_buttons_read')(ctypes.byref(g), racer, oa, ob),
                           tag="attack_buttons_read")
            reads = ((item >> 21) & 7) == 0 or (ram.rd(racer + 0x320, 4) >> 11) & 1
            seen.add(bool(reads))
        self.assertEqual(seen, {True, False})

    def floor_tables(self, ram, registered=True):
        """Floor-grid pattern tables: 4 patterns of 64 bytes for the trigger code (0x80065338) and the
        material (0x80065340)."""
        rng = self.rng
        for table, at in ((0x80065338, 0x80180000), (0x80065340, 0x80181000)):
            ram.wr(table, 4, at if registered else 0)
            ram.wr(table + 4, 2, rng.choice([4, 4, 2, 8]))
            for i in range(8 * 64):
                ram.wr(at + i, 1, rng.choice([0, 0, rng.getrandbits(8)]))

    def physics_world(self, ram):
        """A racer whose polygons / cells are random pointers (zero half of the time) to random data."""
        rng = self.rng
        self.world(ram)
        racer = rng.choice(RACERS)
        for k, off in enumerate((0x1F0, 0x1F4, 0x1FC, 0x210, 0x2E0)):
            ram.wr(racer + off, 4, rng.choice([0, 0, 0x80190000 + 0x100 * k]) if off != 0x2E0 else rng.choice([0, 0x80198000]))
        for k in range(8):
            ram.wr(0x80190000 + 0x100 * k + 0x1E, 2, rng.getrandbits(16) if rng.random() < 0.8 else
                   rng.choice([0x30, 0x1E, 0xC0, 0xC0 | 0x30, 0x1E | 0x40, 0]))
        for k in range(16):
            ram.wr(0x80198000 + k, 1, rng.choice([0, 1, 2, 3, rng.getrandbits(8)]))
        ram.wr(racer + 0x20C, 1, rng.choice([0, 0, rng.getrandbits(8)]))
        ram.wr(racer + 0x20D, 1, rng.choice([0, 0, rng.getrandbits(8)]))
        ram.wr(racer + 0x36A, 1, rng.randrange(0, 64))
        ram.wr(racer + 0x31C, 4, ram.rd(racer + 0x31C, 4) & ~0x18 | (8 if rng.random() < 0.7 else 0) | (16 if rng.random() < 0.3 else 0))
        # the flag bits may also be those of the data blocks: leave the rest random
        return racer

    def test_racer_material_update(self):
        rng = self.rng
        seen = set()
        for _ in range(4000):
            ram = self.base.copy()
            racer = self.physics_world(ram)
            self.floor_tables(ram)
            v = self.check(ram, 0x80093DF0, (racer,), lambda g: self.material_call(g, racer), tag="racer_material_update")
            seen.add((ram.rd(racer + 0x31C, 4) >> 3 & 1, ram.rd(racer + 0x1F4, 4) != 0, ram.rd(racer + 0x1F0, 4) != 0,
                      ram.rd(racer + 0x2E0, 4) != 0, ram.rd(racer + 0x210, 4) != 0, ram.rd(racer + 0x1FC, 4) != 0,
                      ram.rd(racer + 0x20C, 1) != 0, v != 0))
        self.assertGreater(len(seen), 40)
        # table not registered: the C declines and writes nothing (the original would hit its break)
        ram = self.base.copy()
        racer = self.physics_world(ram)
        self.floor_tables(ram, registered=False)
        ram.wr(racer + 0x31C, 4, ram.rd(racer + 0x31C, 4) | 8)
        ram.wr(racer + 0x1F4, 4, 0)
        ram.wr(racer + 0x1F0, 4, 0x80190000)
        ram.wr(racer + 0x2E0, 4, 0x80198000)
        got = ram.copy()
        out = ctypes.c_uint32(0)
        self.assertEqual(self.c('mmr_racer_material_update')(ctypes.byref(got.guest()), racer, ctypes.byref(out)), 0)
        self.assertEqual(got.m == ram.m, True)

    def material_call(self, g, racer):
        out = ctypes.c_uint32(0)
        self.assertEqual(self.c('mmr_racer_material_update')(ctypes.byref(g), racer, ctypes.byref(out)), 1)
        return out.value

    def trigger_call(self, g, racer):
        out = ctypes.c_uint32(0)
        self.assertEqual(self.c('mmr_racer_trigger_code')(ctypes.byref(g), racer, ctypes.byref(out)), 1)
        return out.value

    def test_racer_trigger_code(self):
        rng = self.rng
        seen = set()
        for _ in range(6000):
            ram = self.base.copy()
            racer = self.physics_world(ram)
            self.floor_tables(ram)
            ram.wr(0x1E, 2, rng.choice([0x30, 0x1E, 0x31, 0, 0xFFF0]))   # what PolyTrigger(0) reads (address 0x1E)
            v = self.check(ram, 0x80093C88, (racer,), lambda g: self.trigger_call(g, racer), tag="racer_trigger_code")
            p = lambda off: ram.rd(racer + off, 4)
            poly = lambda a: ram.rd(a + 0x1E, 2) & 0x3F
            if p(0x210) and p(0x1FC) and poly(p(0x1FC)):
                seen.add("contact")
            elif p(0x1F4) and poly(p(0x1F4)):
                seen.add("floor polygon")
            elif ram.rd(racer + 0x20D, 1):
                seen.add("volume byte")
            elif v in (0x30, 0x1E) and p(0x210) and p(0x1FC) == 0:
                seen.add("contact 48 / 30")                  # PolyTrigger(0) read at address 0x1E
            elif v:
                seen.add("cell")
            else:
                seen.add("none")
        self.assertEqual(seen, {"contact", "floor polygon", "volume byte", "cell", "contact 48 / 30", "none"})
        ram = self.base.copy()
        racer = self.physics_world(ram)
        self.floor_tables(ram, registered=False)
        ram.wr(racer + 0x1F4, 4, 0)
        ram.wr(racer + 0x210, 4, 0)
        ram.wr(racer + 0x20D, 1, 0)
        ram.wr(racer + 0x31C, 4, ram.rd(racer + 0x31C, 4) & ~0x10)
        ram.wr(racer + 0x1F0, 4, 0x80190000)
        ram.wr(racer + 0x2E0, 4, 0x80198000)
        got = ram.copy()
        out = ctypes.c_uint32(0)
        self.assertEqual(self.c('mmr_racer_trigger_code')(ctypes.byref(got.guest()), racer, ctypes.byref(out)), 0)
        self.assertEqual(got.m == ram.m, True)


@unittest.skipUnless(CC, "no C compiler")
@unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
class DecompBatch6(_OriginalVsC, unittest.TestCase):
    """Batch 6: racer physics, locomotion states, laps and progress. Same comparison as batch 5 (v0 and every byte of
    RAM against the original instructions, callees included), plus a coverage check: every instruction of each original
    that can run is executed by at least one case (`assert_all_executed`)."""

    c = DecompBatch5.c
    world = DecompBatch5.world
    racer_flags = DecompBatch5.racer_flags
    physics_world = DecompBatch5.physics_world

    def small(self):
        r = self.rng
        return r.choice([0, 1, 2, 0xFF, 0xFFFFFFFF, 31, 32, 33, 0xFFFFFFE1, 0xFFFFFFE0, 0x7FFFFFFF, 0x80000000,
                         r.randrange(0, 5000), (-r.randrange(0, 5000)) & 0xFFFFFFFF, r.getrandbits(32)])

    def test_racer_external_push(self):
        rng = self.rng
        for _ in range(1500):
            ram = self.world(self.base.copy())
            racer = rng.choice(RACERS)
            for off in (0x108, 0x10C, 0x110, 0x3C8, 0x3CC, 0x3D0):
                ram.wr(racer + off, 4, self.small())
            self.check(ram, 0x800334B8, (racer,), lambda g: self.c('mmr_racer_external_push')(ctypes.byref(g), racer),
                       tag="racer_external_push")
        self.assert_all_executed("racer_external_push", 0x800334B8)

    def test_racer_stop_motion(self):
        rng = self.rng
        for _ in range(500):
            ram = self.world(self.base.copy())
            racer = rng.choice(RACERS)
            self.check(ram, 0x80038AD0, (racer,), lambda g: self.c('mmr_racer_stop_motion')(ctypes.byref(g), racer),
                       tag="racer_stop_motion")
        self.assert_all_executed("racer_stop_motion", 0x80038AD0)

    def test_racing_line_cells(self):
        rng = self.rng
        cell = 0x80150000
        for _ in range(3000):
            ram = self.base.copy()
            base = rng.choice([0, 0x80160000, 0x80160004, rng.getrandbits(32)])
            ram.wr(0x80065350, 4, base)
            for k in range(8):
                ram.wr(cell + k, 1, rng.getrandbits(8))
            ram.wr(cell + 2, 1, rng.choice([0, 1, 7, 255, rng.getrandbits(8)]))
            ptr = rng.choice([0, cell, cell, cell + 1])
            out = rng.choice([0, 0x80170000, 0x80170004, cell, cell + 1, cell + 2, cell - 3])
            ram.wr(0x80170000, 4, rng.getrandbits(32))
            self.check(ram, 0x8002963C, (ptr, out), lambda g: self.c('mmr_cell_racing_node')(ctypes.byref(g), ptr, out),
                       tag="cell_racing_node")
            node = rng.choice([0, base, base + 20 * rng.randrange(0, 300), base - 20 * rng.randrange(1, 9), self.small(),
                               (base + 20 * rng.randrange(0, 300)) & 0xFFFFFFFF])
            self.check(ram, 0x8002968C, (node,), lambda g: self.c('mmr_racing_node_index')(ctypes.byref(g), node),
                       tag="racing_node_index")
            self.check(ram, 0x800296DC, (cell,), lambda g: self.c('mmr_cell_progress_state')(ctypes.byref(g), cell),
                       tag="cell_progress_state")
        self.assert_all_executed("cell_racing_node", 0x8002963C)
        self.assert_all_executed("racing_node_index", 0x8002968C)
        self.assert_all_executed("cell_progress_state", 0x800296DC)

    def test_object_expire_motion_clear_splash_release(self):
        rng = self.rng
        for _ in range(1500):
            ram = self.world(self.base.copy())
            racer = rng.choice(RACERS)
            obj = rng.choice([0x80170000, 0x80170040, racer + 0x3A4 - 4, racer + 0x100])
            ram.wr(obj + 4, 4, rng.getrandbits(32))
            self.check(ram, 0x80031F64, (obj,), lambda g: self.c('mmr_object_expire')(ctypes.byref(g), obj), v0=False,
                       tag="object_expire")
            self.check(ram, 0x800BBCAC, (racer,), lambda g: self.c('mmr_racer_motion_clear')(ctypes.byref(g), racer), v0=False,
                       tag="racer_motion_clear")
            ram.wr(racer + 0x3A4, 4, rng.choice([0, obj, obj]))
            ram.wr(racer + 0x17C, 4, rng.choice([4, 4, 0, 1, rng.getrandbits(32)]))
            v = self.check(ram, 0x80093C34, (racer,), lambda g: self.c('mmr_racer_splash_release')(ctypes.byref(g), racer),
                           tag="racer_splash_release")
            self.assertEqual(v, 4)
        self.assert_all_executed("object_expire", 0x80031F64)
        self.assert_all_executed("racer_motion_clear", 0x800BBCAC)
        self.assert_all_executed("racer_splash_release", 0x80093C34)

    def test_fork_choice_probability(self):
        rng = self.rng
        ok = declined = 0
        for k in range(6000):
            ram = self.base.copy()
            a = rng.choice([0, 0x1000, 0x2000, 0x7FFFFFFF, 0x80000000, rng.getrandbits(32), rng.randrange(0, 0x8000),
                            (-rng.randrange(0, 0x8000)) & 0xFFFFFFFF])
            b = rng.choice([a, (a + rng.randrange(-0x4000, 0x4000)) & 0xFFFFFFFF, (a + 6021) & 0xFFFFFFFF,
                            (a - 6021) & 0xFFFFFFFF, rng.getrandbits(32), rng.randrange(0, 0x8000)])
            diff = (a - b) & 0xFFFFFFFF if s32(b) < s32(a) else (b - a) & 0xFFFFFFFF
            got = ctypes.c_uint32(0xDEAD)
            took = self.c('mmr_fork_choice_probability')(ctypes.byref(ram.guest()), a, b, ctypes.byref(got))
            if not took:                                      # 6021 (gravity mod) or a zero divisor: the original runs
                self.assertTrue(diff == 6021 or k >= 0)
                if diff != 6021:
                    with self.assertRaises(AssertionError):   # the original divides by zero
                        run_mips(ram.copy(), 0x80037680, (a, b))
                else:
                    run_mips(ram.copy(), 0x80037680, (a, b))  # runs fine: only the C declines
                declined += 1
                continue
            self.check(ram, 0x80037680, (a, b), lambda g: got.value, tag="fork_choice_probability")
            self.assertEqual(got.value, run_mips(ram.copy(), 0x80037680, (a, b)))
            ok += 1
        self.assertGreater(ok, 4000)
        self.assertGreater(declined, 0)
        # 0x800376B0 / 0x8003771C: the +127 rounding of a value just masked with 0xFFF, never negative
        self.assert_all_executed("fork_choice_probability", 0x80037680, impossible=(0x800376B0, 0x8003771C))

    def test_state_exits(self):
        rng = self.rng
        funcs = [(0x800B264C, 'mmr_state22_exit', "state22_exit"), (0x800B2998, 'mmr_state24_exit', "state24_exit"),
                 (0x800B306C, 'mmr_state40_exit', "state40_exit"), (0x800B310C, 'mmr_state42_exit', "state42_exit"),
                 (0x80086274, 'mmr_state11_exit', "state11_exit")]
        for k in range(2500):
            ram = self.world(self.base.copy())
            idx = rng.randrange(0, 4)
            if rng.random() < 0.15:                           # the racer record overlaps the table / its own flags
                ram.wr(0x800682C8 + 4 * idx, 4, 0x800682C8 - 0x31C + 4 * rng.randrange(0, 6))
            racer = ram.rd(0x800682C8 + 4 * idx, 4)
            for entry, name, tag in funcs:
                r = ram.copy()
                if name == 'mmr_state11_exit':                # model chain: [racer+0x2E4] -> +4 -> node with a half at +0x50
                    model = rng.choice([0x80174000, 0x80174000, racer + 0x31C, racer + 0x31C - 4])
                    r.wr(racer + 0x2E4, 4, model)
                    r.wr(0x80174004, 4, 0x80175000)
                    if model != 0x80174000:                   # the pointer is read back from the flag words just stored
                        r.wr(racer + 0x320, 4, 0x80175000 | (1 << 17) | rng.choice([0, 1]))
                        r.wr(racer + 0x31C, 4, 0x80175000 | (rng.getrandbits(32) & 0x7E0000))
                    r.wr(0x80175050, 2, rng.getrandbits(16))
                self.check(r, entry, (rng.getrandbits(32), idx),
                           lambda g: self.c(name)(ctypes.byref(g), idx), tag=tag)
        for entry, name, tag in funcs:
            self.assert_all_executed(tag, entry)

    def effect_world(self, ram, racer_with_node=True):
        """An effect record (+0xC owner model chain, +0x104 phase, +0xDC, +4), and a racer whose part 1 node exists
        (or not) and whose node object [node+8] has the half at +0x50."""
        rng = self.rng
        effect, holder, p, n = 0x80170000, 0x80171000, 0x80172000, 0x80173000
        ram.wr(effect + 0x104, 4, rng.choice([0, 0xFFF, rng.getrandbits(32), rng.randrange(0, 0x1000)]))
        ram.wr(effect + 0xC, 4, holder)
        ram.wr(effect + 4, 4, rng.getrandbits(32) | 1)
        ram.wr(effect + 0xDC, 4, rng.choice([0, 0, 5, rng.getrandbits(32)]))
        ram.wr(holder + 0x2E4, 4, p)
        ram.wr(p + 4, 4, n)
        ram.wr(n + 0x2C, 4, rng.getrandbits(32))
        ram.wr(0x80079270, 2, rng.choice([0, 1, 2, 3, 40, rng.randrange(0, 200), rng.getrandbits(16)]))
        racer = RACERS[0]
        model, plist, nodes, root = 0x80140000, 0x80141000, 0x80142000, 0x80143000
        count = rng.choice([0, 1, 2, 3, 4])
        ram.wr(racer + 0x2E4, 4, model)
        ram.wr(model + 0x38, 4, (count << 26) | rng.getrandbits(26))
        ram.wr(model + 12, 4, plist)
        ram.wr(model + 4, 4, root)
        ram.wr(plist + 4, 4, plist + 0x40)
        for i in range(count):
            for b in range(8):
                ram.wr(plist + 0x40 + 8 * i + b, 1, rng.getrandbits(8))
            ram.wr(plist + 0x40 + 8 * i + 6, 1, rng.choice([1, 1, 0, 2, 3]))
        ram.wr(root + 8, 4, nodes)
        for i in range(8):
            for off in range(0, 0x60, 4):
                ram.wr(nodes + 0x80 * i + off, 4, rng.getrandbits(32))
            ram.wr(nodes + 0x80 * i + 12, 4, nodes + 0x80 * (i + 1))
            ram.wr(nodes + 0x80 * i + 8, 4, rng.choice([0, 0x80160000 + 0x40 * i, 0x80160000 + 0x40 * i]))
            ram.wr(0x80160000 + 0x40 * i + 0x50, 2, rng.getrandbits(16))
        return racer, effect

    def test_fall_effect8(self):
        rng = self.rng
        seen = set()
        for _ in range(4000):
            ram = self.world(self.base.copy())
            racer, effect = self.effect_world(ram)
            racer = rng.choice([racer, racer, racer, 0])
            if racer:
                ram.wr(racer + 0x336, 2, rng.choice([0, 1, 2, 3, rng.randrange(0, 24)]))
                for i in range(32):                           # the control state of the slots: 17 often
                    st = rng.choice([17, 17, 12, 34, rng.randrange(0, 128)])
                    ram.wr(0x80121000 + 12 * i, 4, (rng.getrandbits(1) << 31) | (rng.choice([0, 1, 3]) << 21) |
                           (rng.randrange(0, 128) << 14) | (st << 7) | rng.getrandbits(7))
            got = ctypes.c_uint32(0)

            def update(g):
                self.assertEqual(self.c('mmr_fall_effect8_update')(ctypes.byref(g), racer, effect, ctypes.byref(got)), 1)
                return got.value
            v = self.check(ram, 0x800AC6FC, (racer, effect), update, tag="fall_effect8_update")
            seen.add((racer != 0, v == 0))
            if racer:
                ram2 = ram.copy()
                got2 = ctypes.c_uint32(0)

                def end(g):
                    self.assertEqual(self.c('mmr_fall_effect8_end')(ctypes.byref(g), racer, ctypes.byref(got2)), 1)
                    return got2.value
                self.check(ram2, 0x800AC810, (racer, effect), end, tag="fall_effect8_end")
        self.assertEqual(len(seen), 4)
        # a null racer: End declines, nothing written
        ram = self.world(self.base.copy())
        got = ram.copy()
        out = ctypes.c_uint32(0)
        self.assertEqual(self.c('mmr_fall_effect8_end')(ctypes.byref(got.guest()), 0, 0x80170000, ctypes.byref(out)), 0)
        self.assertEqual(got.m == ram.m, True)
        # a sine value of 6021 (never in the real table): Update declines and puts the phase back
        for _ in range(50):
            ram = self.world(self.base.copy())
            racer, effect = self.effect_world(ram)
            ram.wr(racer + 0x336, 2, 0)
            ram.wr(0x80121000, 4, 17 << 7)
            phase = (ram.rd(effect + 0x104, 4) + 2 * ram.rd(0x80079270, 2)) & 0xFFF
            ram.wr(0x80017CC0 + 2 * phase, 2, 6021)
            got = ram.copy()
            self.assertEqual(self.c('mmr_fall_effect8_update')(ctypes.byref(got.guest()), racer, effect, ctypes.byref(out)), 0)
            self.assertEqual(got.m == ram.m, True)
        self.assert_all_executed("fall_effect8_update", 0x800AC6FC)
        self.assert_all_executed("fall_effect8_end", 0x800AC810)

    def test_racer_shadow_tint_update(self):
        rng = self.rng
        seen = set()
        for _ in range(5000):
            ram = self.world(self.base.copy())
            racer = rng.choice(RACERS)
            self.physics_world(ram)
            ram.wr(racer + 0x1F0, 4, rng.choice([0, 0x80190000]))
            ram.wr(racer + 0x1F8, 4, rng.choice([0, 0x80190000 + 0x100 * rng.randrange(0, 8), 0x80190000 + 0x100 * rng.randrange(0, 8)]))
            for k in range(8):
                ram.wr(0x80190000 + 0x100 * k + 0x1E, 2, rng.choice([6, 3, 0, 0x46, 0x43, rng.getrandbits(16)]))
            ram.wr(racer + 0x318, 4, rng.choice([0, 2047, 2048, 0xFFFFF800, 0x7FFFFF, 0x800000, 0x80000000, 0x7FFFFFFF,
                                                 rng.randrange(-4000, 4000) & 0xFFFFFFFF, rng.getrandbits(32),
                                                 rng.randrange(0, 0x7FFFFF), (-rng.randrange(0, 0x7FFFFF)) & 0xFFFFFFFF]))
            ram.wr(racer + 0x17C, 4, rng.choice([1, 1, 0, 4, rng.getrandbits(32)]))
            ram.wr(racer + 0x374, 1, rng.choice([6, 0, 3, rng.getrandbits(8)]))
            ram.wr(racer + 0x308, 1, rng.choice([0, 96, 255, rng.randrange(0, 97), rng.randrange(0, 97), rng.getrandbits(8)]))
            v = self.check(ram, 0x80086828, (racer,), lambda g: self.c('mmr_racer_shadow_tint_update')(ctypes.byref(g), racer),
                           tag="racer_shadow_tint_update")
            seen.add(v)
        self.assertEqual(seen, {0, 1})
        self.assert_all_executed("racer_shadow_tint_update", 0x80086828)

    def test_race_average_progress(self):
        rng = self.rng
        seen = set()
        for _ in range(3000):
            ram = self.world(self.base.copy())
            n = rng.randrange(0, 5)
            ram.wr(0x80065A10, 4, (ram.rd(0x80065A10, 4) & ~(0xF << 9)) | (n << 9))
            ram.wr(0x80065358, 4, rng.choice([0, 1, 1000, 0x10000, rng.getrandbits(32), rng.randrange(0, 5000)]))
            ram.wr(0x80065D9C, 4, rng.getrandbits(32))
            for r in RACERS:
                self.racer_flags(ram, r, 0x31C, bits=(6,))
                ram.wr(r + 0x25A, 1, rng.choice([0, 1, 3, 255, rng.getrandbits(8)]))
                ram.wr(r + 0x230, 4, rng.choice([0, rng.getrandbits(32), (-rng.randrange(0, 100000)) & 0xFFFFFFFF, rng.randrange(0, 100000)]))
            v = self.check(ram, 0x800A26CC, (), lambda g: self.c('mmr_race_average_progress')(ctypes.byref(g)),
                           tag="race_average_progress")
            self.assertEqual(v, 0x80060000)
            seen.add(n)
        self.assertEqual(seen, {0, 1, 2, 3, 4})
        # 0x800A280C / 0x800A2810: the INT_MIN / -1 overflow test of the signed divide, the divisor is positive here
        self.assert_all_executed("race_average_progress", 0x800A26CC, impossible=(0x800A280C, 0x800A2810))

    def test_rank_compare(self):
        rng = self.rng
        results = set()
        for k in range(12000):
            ram = self.world(self.base.copy())
            pa, pb = 0x80170000, 0x80170001
            ia, ib = rng.randrange(0, 4), rng.randrange(0, 4)
            ram.wr(pa, 1, ia)
            ram.wr(pb, 1, ib)
            racers = [ram.rd(0x800682C8 + 4 * i, 4) for i in (ia, ib)]
            for r in set(racers):
                self.racer_flags(ram, r, 0x31C, bits=(6, 11, 12))
                for off in (0x258, 0x259, 0x25B, 0x261, 0x262):
                    ram.wr(r + off, 1, rng.choice([0, 1, 2, 15, 15, 255, rng.getrandbits(8)]))
                ram.wr(r + 0x230, 4, rng.choice([0, 5, rng.getrandbits(32), rng.randrange(0, 1000)]))
            if rng.random() < 0.3:                            # force equal keys down the chain
                a, b = racers
                for off in (0x259, 0x25B, 0x261, 0x262):
                    ram.wr(b + off, 1, ram.rd(a + off, 1))
                w = ram.rd(a + 0x31C, 4)
                ram.wr(b + 0x31C, 4, (ram.rd(b + 0x31C, 4) & ~0x1840) | (w & 0x1840))
            for entry, name, tag in ((0x800A2850, 'mmr_racer_rank_compare', "racer_rank_compare"),
                                     (0x800A2AD0, 'mmr_racer_rank_compare_circuit12', "racer_rank_compare_circuit12")):
                v = self.check(ram, entry, (pa, pb), lambda g: self.c(name)(ctypes.byref(g), pa, pb), tag=tag)
                results.add((tag, v if v in (1, 0xFFFFFFFF) else "other"))
        for tag in ("racer_rank_compare", "racer_rank_compare_circuit12"):
            for v in (1, 0xFFFFFFFF, "other"):
                self.assertIn((tag, v), results)
        self.assert_all_executed("racer_rank_compare", 0x800A2850)
        self.assert_all_executed("racer_rank_compare_circuit12", 0x800A2AD0)



@unittest.skipUnless(CC, "no C compiler")
@unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
class DecompBatch7(_OriginalVsC, unittest.TestCase):
    """Batch 7: functions of an ordinary race (clock, state machine, pad words, pickups, vector / camera helpers).
    Same comparison as batch 6 (v0 and every byte of RAM against the original instructions, callees included) and the
    same coverage check. A function that declines is checked on both sides: the C wrote nothing, and the original really
    reaches the thing the C refuses (a `break`, or a FixMul call with 6021)."""

    c = DecompBatch5.c
    world = DecompBatch5.world
    racer_flags = DecompBatch5.racer_flags

    CTX = 0x80144000

    def check_int(self, ram, entry, args, name, tag):
        """C function `name(g, *args, &out)` -> 1 (out = v0) or 0 (declined, nothing written). Returns v0, or None."""
        probe = ram.copy()
        out = ctypes.c_uint32(0xDEAD)
        took = self.c(name)(ctypes.byref(probe.guest()), *args, ctypes.byref(out))
        if not took:
            self.assertEqual(probe.m == ram.m, True, "declined but wrote")
            return None
        got = ctypes.c_uint32(0)

        def call(g):
            self.assertEqual(self.c(name)(ctypes.byref(g), *args, ctypes.byref(got)), 1)
            return got.value
        return self.check(ram, entry, args, call, tag=tag)

    def breaks(self, ram, entry, args):
        """The original breaks (the interpreter has no `break`)."""
        with self.assertRaises(AssertionError):
            run_mips(ram.copy(), entry, args)

    def state_world(self, ram, ctx=None):
        """A state machine context ([ctx] clock id / slot / count, [ctx+4] 12-byte entries, [ctx+8] rule list) whose
        values come from small sets, so that states, groups and rules match often."""
        rng = self.rng
        ctx = ctx or self.CTX
        n, slot = rng.randrange(0, 9), rng.randrange(0, 11)
        ram.wr(ctx, 4, (rng.getrandbits(4) << 28) | (rng.choice([0, 1, 2, 3, 3, 1, 4, 7, 15]) << 24) | (slot << 12) | n)
        entries, rules = ctx + 0x100, ctx + 0x800
        ram.wr(ctx + 4, 4, entries)
        ram.wr(ctx + 8, 4, rules)
        for k in range(24):
            e = ((rng.getrandbits(1) << 31) | (rng.getrandbits(1) << 30) | (rng.choice([0, 1, 2, 63, 5]) << 24) |
                 (rng.choice([0, 0, 1, 3, 7, rng.randrange(0, 8)]) << 21) | (rng.getrandbits(7) << 14) |
                 (rng.choice([0, 1, 2, 3, 40]) << 7) | rng.getrandbits(7))
            ram.wr(entries + 12 * k, 4, e)
            ram.wr(entries + 12 * k + 4, 4, rng.choice([0, rng.getrandbits(32), rng.randrange(0, 5000)]))
            ram.wr(entries + 12 * k + 8, 4, rng.choice([0, rng.getrandbits(32), rng.randrange(0, 5000)]))
        self.rule_list(ram, rules)
        return ctx

    def rule_list(self, ram, rules):
        rng = self.rng
        k = rng.choice([0, 1, 2, 3, 4, 6])
        for i in range(k):
            ram.wr(rules + 4 * i, 1, rng.choice([1, 2, 3, 4, 5, 255, 0, 13, 6]))
            ram.wr(rules + 4 * i + 1, 1, rng.choice([0, 1, 2, 3, 255, 255, 40]))
            ram.wr(rules + 4 * i + 2, 1, rng.choice([0, 1, 2, 5, 255, 255, 63]))
            ram.wr(rules + 4 * i + 3, 1, rng.choice([rng.getrandbits(8), 0x80 | rng.getrandbits(7), 5, 17]))
        ram.wr(rules + 4 * k, 4, 0xFFFFFFFF)

    def test_clock_now(self):
        rng = self.rng
        seen = set()
        for _ in range(3000):
            ram = self.base.copy()
            ram.wr(0x80069574, 4, rng.choice([0, 0xF, 0xFFFFFFFF, rng.getrandbits(32), rng.getrandbits(4)]))
            for k in range(4):
                ram.wr(0x80069554 + 4 * k, 4, rng.getrandbits(32))
                ram.wr(0x80069564 + 4 * k, 4, rng.getrandbits(32))
            ram.wr(0x80069584, 4, rng.getrandbits(32))
            cid = rng.choice([0, 1, 2, 3, 0, 1, 2, 3, 4, 5, 15, 16, 0x80000001, 0xFFFFFFFF, rng.getrandbits(32)])
            v = self.check_int(ram, 0x8004A5A0, (cid,), 'mmr_clock_now', "clock_now")
            if v is None:
                self.assertGreaterEqual(cid, 4)
                self.breaks(ram, 0x8004A5A0, (cid,))
            seen.add((cid if cid < 4 else "declined", bool(ram.rd(0x80069574, 4) >> (cid & 31) & 1) if cid < 4 else None))
        self.assertEqual(len(seen), 4 * 2 + 1)
        self.assert_all_executed("clock_now", 0x8004A5A0)

    def test_state_queries(self):
        rng = self.rng
        declined = set()
        for _ in range(4000):
            ram = self.base.copy()
            ctx = self.state_world(ram)
            st = rng.choice([0, 1, 2, 3, 40, 0x80, 0xFFFFFF, rng.getrandbits(32)])
            self.check(ram, 0x80053410, (ctx, st), lambda g: self.c('mmr_state_count')(ctypes.byref(g), ctx, st),
                       tag="state_count")
            self.check(ram, 0x80053570, (ctx,), lambda g: self.c('mmr_state_first_of_state')(ctypes.byref(g), ctx),
                       tag="state_first_of_state")
            self.check(ram, 0x80053608, (ctx,), lambda g: self.c('mmr_state_slots_in_sync')(ctypes.byref(g), ctx),
                       tag="state_slots_in_sync")
            for entry, name, tag in ((0x80053468, 'mmr_state_elapsed', "state_elapsed"),
                                     (0x800534B8, 'mmr_state_time_left', "state_time_left")):
                v = self.check_int(ram, entry, (ctx,), name, tag)
                if v is None:
                    self.assertGreaterEqual((ram.rd(ctx, 4) >> 24) & 15, 4)
                    self.breaks(ram, entry, (ctx,))
                    declined.add(tag)
        self.assertEqual(declined, {"state_elapsed", "state_time_left"})
        for tag, entry in (("state_count", 0x80053410), ("state_first_of_state", 0x80053570),
                           ("state_slots_in_sync", 0x80053608), ("state_elapsed", 0x80053468),
                           ("state_time_left", 0x800534B8)):
            self.assert_all_executed(tag, entry)

    def test_state_events(self):
        rng = self.rng
        results = set()
        for _ in range(5000):
            ram = self.base.copy()
            ctx = self.state_world(ram)
            slot = rng.choice([0, 1, 2, 3, 5, 7, rng.randrange(0, 20), 0xFFFFFFFF, 0xFFFFFFFF])
            event = rng.choice([1, 2, 3, 4, 5, 6, 13, 255, 0, 0x103])
            prio = rng.choice([0, 1, 2, 3, 4, 7, 8, 9, rng.getrandbits(32)])
            if slot != 0xFFFFFFFF:
                v = self.check(ram, 0x80052B7C, (ctx, slot, event, prio),
                               lambda g: self.c('mmr_state_slot_event')(ctypes.byref(g), ctx, slot, event, prio),
                               tag="state_slot_event")
                results.add(("event", min(event, 3), v))
            v = self.check(ram, 0x800532A0, (ctx, slot, event, prio),
                           lambda g: self.c('mmr_state_machine_request')(ctypes.byref(g), ctx, slot, event, prio),
                           tag="state_machine_request")
            results.add(("request", slot == 0xFFFFFFFF, v))
        for e in (1, 2, 3):
            self.assertIn(("event", e, 0), results)
            self.assertIn(("event", e, 1), results)
        for a in (True, False):
            for v in (0, 1):
                self.assertIn(("request", a, v), results)
        self.assert_all_executed("state_slot_event", 0x80052B7C)
        self.assert_all_executed("state_machine_request", 0x800532A0)

    def test_racer_control_state(self):
        rng = self.rng
        seen = set()
        for _ in range(4000):
            ram = self.world(self.base.copy())
            self.rule_list(ram, 0x80143000)
            ram.wr(0x800BE434 + 8, 4, 0x80143000)
            for r in RACERS:
                self.racer_flags(ram, r, 0x31C, bits=(6,), p=0.8)
                ram.wr(r + 0x336, 2, rng.choice([0, 1, 2, 3, rng.randrange(0, 24)]))
            for k in range(24):                               # small state / group sets, so the rules match
                ram.wr(0x80121000 + 12 * k, 4, (rng.getrandbits(1) << 31) | (rng.choice([0, 1, 2, 5, 63]) << 24) |
                       (rng.choice([0, 0, 1, 3, 7]) << 21) | (rng.getrandbits(7) << 14) | (rng.choice([0, 1, 2, 3, 40]) << 7) |
                       rng.getrandbits(7))
            racer = rng.choice(RACERS)
            event = rng.choice([1, 2, 3, 4, 5, 6, 13, 255, 0x103])
            prio = rng.choice([0, 1, 2, 3, 7, 9, rng.getrandbits(32)])
            v = self.check(ram, 0x800A44E8, (racer, event, prio),
                           lambda g: self.c('mmr_racer_control_state')(ctypes.byref(g), racer, event, prio),
                           tag="racer_control_state")
            seen.add(("full", v))
            v = self.check(ram, 0x800A448C, (racer, event),
                           lambda g: self.c('mmr_racer_control_state_low')(ctypes.byref(g), racer, event),
                           tag="racer_control_state_low")
            seen.add(("low", v))
        self.assertEqual(seen, {("full", 0), ("full", 1), ("low", 0), ("low", 1)})
        self.assert_all_executed("racer_control_state", 0x800A44E8)
        self.assert_all_executed("racer_control_state_low", 0x800A448C)

    def pad_world(self, ram):
        rng = self.rng
        stick = lambda: rng.choice([0, 92, 93, 94, 0x7F, 0x80, 0xFF, 0xA3, 0xA4, 0xA5, 0x9C, rng.getrandbits(8)])
        for k in range(8):
            ram.wr(0x80076548 + 2 * k, 2, rng.getrandbits(16))
            ram.wr(0x80076568 + 2 * k, 2, rng.getrandbits(16))
            ram.wr(0x800765B8 + 2 * k, 2, rng.choice([0, 0xFFFF, rng.getrandbits(16), 0x00F0, 0x0050, 0x00A0]))
            ram.wr(0x800764E8 + 4 * k + 2, 2, rng.choice([1, 1, 0, 2, 4, 0xFFFF]))
            for b in range(4):
                ram.wr(0x80076588 + 4 * k + b, 1, stick())
        for k in range(8):
            ram.wr(0x80076488 + k, 1, rng.choice([0, 1, 2, 3, 4, 5, 6, 7, 9, 9, rng.getrandbits(8)]))

    def test_pad_words(self):
        rng = self.rng
        results = set()
        for _ in range(5000):
            ram = self.base.copy()
            self.pad_world(ram)
            pad = rng.choice([0, 1, 2, 3, 4, 5, 6, 7, 9, 9, 9, 8, 10, 255, 0x10003, 0x10009])
            edge = rng.choice([0, 1, 0xFF, 0x100, 0x1FF, rng.getrandbits(32)])
            v = self.check(ram, 0x8002CE0C, (pad, edge),
                           lambda g: self.c('mmr_pad_stick_directions')(ctypes.byref(g), pad, edge), tag="pad_stick_directions")
            results.add(("stick", pad == 9, bool(edge & 0xFF), v != 0))
            mask = rng.choice([0, 0xFFFF, 0xFFFFFFFF, 0xFF, 0xF0F0, 0x00FF, rng.getrandbits(16), rng.getrandbits(32),
                               0x100, 0xF0])
            v = self.check(ram, 0x8002CF94, (pad, mask),
                           lambda g: self.c('mmr_pad_buttons_get')(ctypes.byref(g), pad, mask), tag="pad_buttons_get")
            results.add(("buttons", pad == 9, v != 0))
            player = rng.choice([0, 1, 2, 3, 4, 5, 6, 7, 8, 100, 255])
            pmask = rng.choice([0, 0xFFFF, 0xFFFFFFFF, 0xFF, 0x1FFFF, rng.getrandbits(16), rng.getrandbits(32), 0xF0])
            self.check(ram, 0x8002E568, (player, pmask),
                       lambda g: self.c('mmr_player_buttons_get')(ctypes.byref(g), player, pmask), tag="player_buttons_get")
        for a in (True, False):
            self.assertIn(("buttons", a, True), results)
            self.assertIn(("buttons", a, False), results) if not a else None
            for edge in (True, False):
                self.assertIn(("stick", a, edge, True), results)
        self.assertIn(("stick", True, True, False), results)           # all pads, edge: the decoded bits are removed
        self.assertIn(("stick", False, True, False), results)
        self.assert_all_executed("pad_stick_directions", 0x8002CE0C)
        self.assert_all_executed("pad_buttons_get", 0x8002CF94)
        self.assert_all_executed("player_buttons_get", 0x8002E568)

    def test_circuit_current(self):
        rng = self.rng
        seen = set()
        for _ in range(3000):
            ram = self.base.copy()
            w4 = rng.choice([rng.getrandbits(32), rng.randrange(0, 64) | (rng.randrange(0, 8) << 6) | (rng.getrandbits(20) << 9)])
            ram.wr(0x80065A0C + 4, 4, w4)
            ram.wr(0x80065A0C + 0xC, 4, rng.getrandbits(32))
            for k in range(64):
                ram.wr(0x80067FB8 + 4 * k, 4, rng.getrandbits(32))
            v = self.check(ram, 0x8002FCA0, (), lambda g: self.c('mmr_circuit_current')(ctypes.byref(g)), tag="circuit_current")
            seen.add((bool(ram.rd(0x80065A0C + 0xC, 4) & 2), (w4 & 63) < 41, ((w4 >> 6) & 7) < 4))
        self.assertGreaterEqual(len(seen), 6)
        # 0x8002FCE0: the signed test of a value masked with 7 (never negative)
        self.assert_all_executed("circuit_current", 0x8002FCA0, impossible=(0x8002FCE0, 0x8002FCE4))

    def test_small_helpers(self):
        rng = self.rng
        for _ in range(1500):
            ram = self.base.copy()
            o, i, _x = self.vectors(ram)
            if rng.random() < 0.3:
                o = i
            s = self.rnd32()
            self.check(ram, 0x8001A4AC, (o, i, s), lambda g: self.c('mmr_vec_scale_xy')(ctypes.byref(g), o, i, s),
                       tag="vec_scale_xy")
            self.check(ram, 0x8001A71C, (i,), lambda g: self.c('mmr_vec_length_sq')(ctypes.byref(g), i), tag="vec_length_sq")
            for k in range(8):
                ram.wr(0x800702C0 + 4 * k, 4, self.rnd32())
            out = rng.choice([o, i, 0x80100000, 0x800702C0 + 0x10, 0x800702C0 + 0x14, 0x800702C0 + 0x18, 0x800702C0 + 0x10,
                              0x80100004 + 4 * rng.randrange(0, 8)])
            pos = rng.choice([i, i, 0x800702C0, 0x800702C0 + 0x14, o])
            self.check(ram, 0x80023384, (out, pos), lambda g: self.c('mmr_camera_relative')(ctypes.byref(g), out, pos),
                       tag="camera_relative")
            ram.wr(0x800681B4, 1, rng.choice([0, 1, 2, 0xFF, rng.getrandbits(8)]))
            ram.wr(0x800BDED6, 1, rng.choice([0, 1, 2, 0xFF, rng.getrandbits(8)]))
            self.check(ram, 0x8003419C, (), lambda g: self.c('mmr_transition_active')(ctypes.byref(g)), tag="transition_active")
            self.check(ram, 0x8009DE60, (), lambda g: self.c('mmr_pause_flag_get')(ctypes.byref(g)), tag="pause_flag_get")
        for tag, entry in (("vec_scale_xy", 0x8001A4AC), ("vec_length_sq", 0x8001A71C), ("camera_relative", 0x80023384),
                           ("transition_active", 0x8003419C), ("pause_flag_get", 0x8009DE60)):
            self.assert_all_executed(tag, entry)

    FIXMUL_SPY = 0x801FFE00
    SPY_FLAG = 0x801FFF00

    def spy_on_fixmul(self, ram):
        """FixMul (0x80019CC0) that also stores 6021 at SPY_FLAG when its first argument is 6021: the original code then
        tells whether the gravity mod would see one of its calls."""
        spy = [0x240A1785, 0x148A0004, 0, 0x3C0B801F, 0x356BFF00, 0xAD6A0000]
        spy += [ram.rd(0x80019CC0 + 4 * k, 4) for k in range(7)]
        ram.load(self.FIXMUL_SPY, b"".join(struct.pack("<I", w) for w in spy))
        ram.load(0x80019CC0, struct.pack("<II", 0x08000000 | ((self.FIXMUL_SPY & 0x0FFFFFFF) >> 2), 0))
        ram.wr(self.SPY_FLAG, 4, 0)

    def test_racer_pickup_check(self):
        rng = self.rng
        seen = set()
        for k in range(6000):
            ram = self.base.copy()
            racer = 0x80130000
            for off in range(0, 0x400, 4):
                ram.wr(racer + off, 4, rng.getrandbits(32))
            cx, cy, cz = (rng.randrange(-3000, 3000) for _ in range(3))
            for off, c in ((0x184, cx), (0x188, cy), (0x18C, cz)):
                ram.wr(racer + off, 4, (c * 32 + rng.choice([0, 1, 31, -1, -31, rng.randrange(-31, 32)])) & 0xFFFFFFFF)
            ram.wr(racer + 0x1A4, 4, (cz + rng.choice([0, 100, -100, 161, 162, 163, -162, -163, 400, rng.randrange(-300, 300)])) & 0xFFFFFFFF)
            ram.wr(racer + 0x2A0, 4, rng.choice([0, 0x10, 0x21, 0x12, 0x33, rng.getrandbits(32)]))
            n = rng.choice([0, 1, 2, 4, 6, 12])
            table = 0x80150000
            ram.wr(0x80065444, 4, rng.choice([table, table, table, table, 0]))
            ram.wr(0x80065448, 4, n)
            ram.wr(0x80065A10, 4, (ram.rd(0x80065A10, 4) & ~(7 << 6)) | (rng.choice([0, 1, 2, 3, 4, 7, 0, 1]) << 6))
            ram.wr(0x80069574, 4, rng.getrandbits(32))
            ram.wr(0x80069554 + 4, 4, rng.getrandbits(32))
            ram.wr(0x80069564 + 4, 4, rng.getrandbits(32))
            ram.wr(0x80069584, 4, rng.getrandbits(32))
            for j in range(n):
                rec = table + 16 * j
                near = rng.random() < 0.8
                dx = rng.choice([0, 5, -5, 60, -60, 100, 156, -157, 170, rng.randrange(-200, 200)]) if near else rng.randrange(-400, 400)
                dy = rng.choice([0, 5, -5, 60, -60, 100, 155, -157, 170, rng.randrange(-200, 200)]) if near else rng.randrange(-400, 400)
                if rng.random() < 0.03:
                    dx = 6021 - 0 if rng.random() < 0.5 else dx
                if rng.random() < 0.03:
                    dy = 6021
                dz = rng.choice([0, 100, -100, 161, 162, 163, -162, -163, 400, rng.randrange(-300, 300)])
                zbase = cz if rng.random() < 0.6 else (ram.rd(racer + 0x1A4, 4) | (-(ram.rd(racer + 0x1A4, 4) & 0x80000000))) % (1 << 32)
                ram.wr(rec, 2, (cx + dx) & 0xFFFF)
                ram.wr(rec + 2, 2, (cy + dy) & 0xFFFF)
                ram.wr(rec + 4, 2, (zbase + dz) & 0xFFFF)
                ram.wr(rec + 6, 1, rng.choice([3, 0, 1, 2, 11, 12, 13, 21, 22, 30, rng.getrandbits(8)]))
                ram.wr(rec + 8, 4, rng.getrandbits(32))
                ram.wr(rec + 0xC, 2, rng.choice([0, 0, 0, 1, 0xFFFF, 0xFFFE, rng.getrandbits(16)]))
            spied = ram.copy()
            self.spy_on_fixmul(spied)
            run_mips(spied, 0x80029D48, (racer,))
            hit6021 = spied.rd(self.SPY_FLAG, 4) != 0
            v = self.check_int(ram, 0x80029D48, (racer,), 'mmr_racer_pickup_check', "racer_pickup_check")
            self.assertEqual(v is None, hit6021, "declines exactly when the original passes 6021 to FixMul")
            seen.add(("declined",) if v is None else ("kind", v if v in (0, 3) else "other", ram.rd(0x80065444, 4) != 0))
        self.assertIn(("declined",), seen)
        self.assertTrue({("kind", 0, True), ("kind", 0, False), ("kind", "other", True)} <= seen)
        self.assert_all_executed("racer_pickup_check", 0x80029D48)


@unittest.skipUnless(CC, "no C compiler")
@unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
class DecompBatch8(_OriginalVsC, unittest.TestCase):
    """Batch 8: instance / node show, hide and rotation, racer visibility, tweens, vibration, a pad word, a sound word, the
    blur flag. Same comparison as batch 7 (v0 and every byte of RAM against the original instructions, callees included) and
    the same coverage check. The functions whose null case leaves v0 untouched are run from a v0 marker: the C must say
    "untouched" exactly when the original returns the marker."""

    c = DecompBatch5.c
    pad_world = DecompBatch7.pad_world

    KEEP = 0xCAFE0001                       # v0 marker for the functions that may not write v0
    INST, NODES, TWEEN = 0x80140000, 0x80142000, 0x80148000

    def fill(self, ram, lo, n):
        ram.load(lo, self.rng.getrandbits(8 * n).to_bytes(n, "little"))

    def inst_world(self, ram):
        """8 instances (0x100 apart) with random flags and a node pointer, 16 nodes with random flag halfwords."""
        rng = self.rng
        self.fill(ram, self.INST, 0x3000)
        for k in range(8):
            inst = self.INST + 0x100 * k
            ram.wr(inst + 0x38, 2, rng.choice([0, 1, 0x10, 0x11, 0xFFFF, 0xFFEF, rng.getrandbits(16), rng.getrandbits(16) | 1]))
            ram.wr(inst + 4, 4, self.node_ptr(inst))
        for k in range(16):
            ram.wr(self.NODES + 0x100 * k + 0x50, 2, rng.choice([0, 2, 0xFFFF, 0xFFFD, rng.getrandbits(16)]))

    def node_ptr(self, inst):
        """A node pointer: a node of the node pool, or one placed so that its flag halfwords overlap the instance's own
        fields (the stores of the original are then visible to its later loads)."""
        rng = self.rng
        if rng.random() < 0.55:
            return self.NODES + 0x100 * rng.randrange(16)
        return inst + rng.choice([0x10 - 0x52, 0x12 - 0x52, 0x14 - 0x52, 0x38 - 0x50, 0x38 - 0x52, 0x37 - 0x50 + 1, 4 - 0x50,
                                  2 * rng.randrange(-0x32, 0x10)]) // 2 * 2

    def inst_ptr(self):
        return self.INST + 0x100 * self.rng.randrange(8)

    def check_keep(self, ram, entry, args, name, tag):
        """C function `name(g, *args, &v0)` -> 1 (v0 set) or 0 (original leaves v0 alone): compared with the original
        started from the KEEP marker, memory included. Returns True when the C wrote v0."""
        got = ctypes.c_uint32(0)
        wrote = []

        def call(g):
            r = self.c(name)(ctypes.byref(g), *args, ctypes.byref(got))
            wrote.append(r)
            return got.value if r else self.KEEP
        self.check(ram, entry, args, call, tag=tag, v0init=self.KEEP)
        return bool(wrote[0])

    def test_instance_functions(self):
        for _ in range(2500):
            ram = self.base.copy()
            self.inst_world(ram)
            inst = self.inst_ptr()
            a, b, c = self.rnd32(), self.rnd32(), self.rnd32()
            v = self.check(ram, 0x800268A8, (inst, a, b, c),
                           lambda g: self.c('mmr_instance_set_rotation')(ctypes.byref(g), inst, a, b, c), tag="instance_set_rotation")
            self.assertEqual(v, inst)
            v = self.check(ram, 0x800268F0, (inst, a, b, c),
                           lambda g: self.c('mmr_instance_set_up_vector')(ctypes.byref(g), inst, a, b, c), tag="instance_set_up_vector")
            self.assertEqual(v, inst)
            self.check(ram, 0x80026984, (inst,), lambda g: self.c('mmr_instance_hide')(ctypes.byref(g), inst), tag="instance_hide")
            self.check(ram, 0x800269A8, (inst,), lambda g: self.c('mmr_instance_show')(ctypes.byref(g), inst), tag="instance_show")
        for tag, entry in (("instance_set_rotation", 0x800268A8), ("instance_set_up_vector", 0x800268F0),
                           ("instance_hide", 0x80026984), ("instance_show", 0x800269A8)):
            self.assert_all_executed(tag, entry)

    def test_node_hide_show(self):
        rng = self.rng
        seen = set()
        for _ in range(1500):
            ram = self.base.copy()
            self.inst_world(ram)
            node = rng.choice([0, 0, self.NODES + 0x100 * rng.randrange(16), self.NODES + 0x100 * rng.randrange(16) + 0x10])
            ram.wr(node + 0x50, 2, rng.choice([0, 2, 0xFFFF, 0xFFFD, rng.getrandbits(16)]))
            for name, entry in (('mmr_node_hide', 0x80026EB8), ('mmr_node_show', 0x80026ED8)):
                wrote = self.check_keep(ram, entry, (node,), name, name)
                self.assertEqual(wrote, node != 0)
                seen.add((name, wrote))
        self.assertEqual(len(seen), 4)
        self.assert_all_executed('mmr_node_hide', 0x80026EB8)
        self.assert_all_executed('mmr_node_show', 0x80026ED8)

    PROTECTED = ((0x2E4, 8), (0x30C, 4))          # racer pointer fields: a store that lands there would redirect later stores

    def racer_world(self, ram):
        """A racer (random words) whose model / node / second-instance pointers are 0, pool objects or objects placed inside
        the racer record itself (so their stores can hit the flag words +0x31C..+0x327 and the yaw halfword +0x13E that the
        original reads or writes afterwards); never on the pointer fields. Returns the racer."""
        rng = self.rng
        while True:
            self.inst_world(ram)
            racer = rng.choice(RACERS)
            self.fill(ram, racer, 0x400)
            ptrs = []
            for _ in range(2):
                p = rng.choice([0, self.inst_ptr(), self.inst_ptr(), racer + 4 * rng.randrange(0x38, 0xB0)])
                if racer <= p < racer + 0x400:
                    ram.wr(p + 4, 4, self.node_ptr(p))
                    ram.wr(p + 0x38, 2, rng.getrandbits(16) | rng.choice([0, 1]))
                ptrs.append(p)
            node = rng.choice([0, self.NODES + 0x100 * rng.randrange(16), racer + 0x2D0 + 2 * rng.randrange(0, 0x30)])
            ram.wr(racer + 0x2E4, 4, ptrs[0])
            ram.wr(racer + 0x2E8, 4, ptrs[1])
            ram.wr(racer + 0x30C, 4, node)
            touched = []                           # (address, size) of every halfword the show / hide / rotation can store
            for p in ptrs + [node]:
                if not p:
                    continue
                touched += [(p + 0x10, 6), (p + 0x38, 2), (p + 0x50, 4)]
                if p != node:
                    n = ram.rd(p + 4, 4)
                    touched += [(n + 0x50, 4), (n + 0x52, 2)]
            if all(not (lo < racer + po + sz and racer + po < lo + n) for po, sz in self.PROTECTED for lo, n in touched):
                return racer

    def test_racer_set_rotation(self):
        rng = self.rng
        seen = set()
        for _ in range(2500):
            ram = self.base.copy()
            racer = self.racer_world(ram)
            if rng.random() < 0.3:
                inst = rng.choice([racer + 0x13E - 0x10, racer + 0x13E - 0x12, racer + 0x13E - 0x14, racer + 0x13C - 0x12,
                                   racer + 0x13C])
                ram.wr(inst + 4, 4, self.node_ptr(inst))
                ram.wr(racer + 0x2E4, 4, inst)
            args = (racer, self.rnd32(), self.rnd32(), self.rnd32())
            v = self.check(ram, 0x80038830, args, lambda g: self.c('mmr_racer_set_rotation')(ctypes.byref(g), *args),
                           tag="racer_set_rotation")
            seen.add(v == 0)
            if v != 0:
                self.assertEqual(v, racer)
        self.assertEqual(seen, {True, False})
        self.assert_all_executed("racer_set_rotation", 0x80038830)

    def test_racer_show_hide_all(self):
        rng = self.rng
        seen = set()
        for _ in range(3000):
            ram = self.base.copy()
            racer = self.racer_world(ram)
            if rng.random() < 0.08:
                racer = 0
            for name, entry in (('mmr_racer_show_all', 0x80038DB4), ('mmr_racer_hide_all', 0x80038E5C)):
                wrote = self.check_keep(ram, entry, (racer,), name, name)
                self.assertEqual(wrote, racer != 0)
                seen.add((name, wrote))
                if racer:
                    seen.add((name, "second", bool(ram.rd(racer + 0x2E8, 4)), bool(ram.rd(racer + 0x320, 4) >> 30 & 1)))
        self.assertTrue({('mmr_racer_show_all', False), ('mmr_racer_show_all', True), ('mmr_racer_hide_all', False),
                         ('mmr_racer_hide_all', True), ('mmr_racer_show_all', "second", True, True),
                         ('mmr_racer_show_all', "second", True, False)} <= seen)
        self.assert_all_executed('mmr_racer_show_all', 0x80038DB4)
        self.assert_all_executed('mmr_racer_hide_all', 0x80038E5C)

    def test_tweens(self):
        rng = self.rng
        for _ in range(2000):
            ram = self.base.copy()
            self.fill(ram, self.TWEEN, 0x200)
            tween = self.TWEEN + 4 * rng.randrange(0, 16)
            value = self.rnd32()
            v = self.check(ram, 0x8003A784, (tween, value), lambda g: self.c('mmr_tween_set16')(ctypes.byref(g), tween, value),
                           tag="tween_set16")
            self.assertEqual(v, value & 0xFFFF)
            rgb = rng.choice([self.TWEEN + 0x100 + 4 * rng.randrange(16), tween + rng.randrange(-6, 0x16), tween + 8, tween + 0xA,
                              tween + 0xC, tween + 0x10, tween + 7, tween + 0x13])
            self.check(ram, 0x8003AA38, (tween, rgb), lambda g: self.c('mmr_color_tween_set')(ctypes.byref(g), tween, rgb),
                       tag="color_tween_set")
        self.assert_all_executed("tween_set16", 0x8003A784)
        self.assert_all_executed("color_tween_set", 0x8003AA38)

    def test_transition_result_and_point_in_triangle(self):
        rng = self.rng
        for _ in range(200):
            ram = self.base.copy()
            ram.wr(0x800681B0, 4, self.rnd32())
            self.check(ram, 0x800341AC, (), lambda g: self.c('mmr_transition_result')(ctypes.byref(g)), tag="transition_result")
        # 0x800341BC / 0x800341C0: the "address of TransitionActive is zero" return of 2, a link-time constant that is never 0
        self.assert_all_executed("transition_result", 0x800341AC, impossible=(0x800341BC, 0x800341C0))
        tri_at, pt_at = 0x80149000, 0x80149100
        results = set()
        for _ in range(6000):
            ram = self.base.copy()
            self.fill(ram, tri_at, 0x40)
            self.fill(ram, pt_at, 0x10)
            big = rng.random() < 0.1
            rc = (lambda: self.rnd32()) if big else (lambda: rng.randrange(-1000, 1000) & 0xFFFFFFFF)
            verts = [(rc(), rc()) for _ in range(3)]
            for k, (x, y) in enumerate(verts):
                ram.wr(tri_at + 12 * k, 4, x)
                ram.wr(tri_at + 12 * k + 4, 4, y)
            on_edge = None
            if rng.random() < 0.25 and not big:                    # a point exactly on one edge (lattice edge: exact products)
                e, k = rng.randrange(3), rng.randrange(2, 7)
                m = rng.randrange(1, k)
                dx, dy = rng.randrange(-60, 60), rng.randrange(-60, 60)
                ax, ay = s32(verts[e][0]), s32(verts[e][1])
                verts[(e + 1) % 3] = ((ax + k * dx) & 0xFFFFFFFF, (ay + k * dy) & 0xFFFFFFFF)
                for k2, (x, y) in enumerate(verts):
                    ram.wr(tri_at + 12 * k2, 4, x)
                    ram.wr(tri_at + 12 * k2 + 4, 4, y)
                on_edge = (ax + m * dx, ay + m * dy)
            if on_edge is not None:
                px, py = on_edge
            elif rng.random() < 0.5 and not big:
                w = [rng.randrange(1, 10) for _ in range(3)]
                sx = [s32(x) for x, _ in verts]
                sy = [s32(y) for _, y in verts]
                px = sum(a * b for a, b in zip(w, sx)) // sum(w)
                py = sum(a * b for a, b in zip(w, sy)) // sum(w)
                if rng.random() < 0.2:
                    px, py = sx[rng.randrange(3)], sy[rng.randrange(3)]          # on a vertex: the edges give "equal"
            else:
                px, py = rc(), rc()
            ram.wr(pt_at, 4, px & 0xFFFFFFFF)
            ram.wr(pt_at + 4, 4, py & 0xFFFFFFFF)
            v = self.check(ram, 0x80033C5C, (pt_at, tri_at),
                           lambda g: self.c('mmr_point_in_triangle_2d')(ctypes.byref(g), pt_at, tri_at), tag="point_in_triangle_2d")
            results.add(v)
            if on_edge is not None:
                self.assertEqual(v, 0, "a point on an edge is outside")
        self.assertEqual(results, {0, 1})
        # the first, second and third edge failing and the success each have their own instruction count
        self.assertGreaterEqual(len(set(self.icounts["point_in_triangle_2d"])), 4)
        self.assert_all_executed("point_in_triangle_2d", 0x80033C5C)

    def test_pad_buttons_all_ports(self):
        rng = self.rng
        seen = set()
        for _ in range(4000):
            ram = self.base.copy()
            self.pad_world(ram)
            if rng.random() < 0.1:
                for k in range(8):
                    ram.wr(0x80076568 + 2 * k, 2, 0)                         # no new press anywhere
            pad = rng.choice([9, 9, 9, 0, 1, 2, 3, 4, 5, 6, 7, 8, 10, 15, 100, 255, 0x8000, 0xFFFFFFFF, 0x10009])
            edge = rng.choice([0, 0, 1, 0xFF, 0x100, 0x80000000, 0xFFFFFFFF, rng.getrandbits(32)])
            v = self.check(ram, 0x8002D0DC, (pad, edge), lambda g: self.c('mmr_pad_buttons_all_ports')(ctypes.byref(g), pad, edge),
                           tag="pad_buttons_all_ports")
            seen.add((pad == 9, edge != 0, v != 0))
        for all_ports in (True, False):
            for edge in (True, False):
                self.assertIn((all_ports, edge, True), seen)
        self.assertIn((True, True, False), seen)
        self.assert_all_executed("pad_buttons_all_ports", 0x8002D0DC)

    def test_sound_voice_set_param(self):
        rng = self.rng
        seen = set()
        for _ in range(4000):
            ram = self.base.copy()
            for v in range(26):
                rec = 0x80078EF8 + 28 * v
                self.fill(ram, rec, 28)
                ram.wr(rec + 0x17, 1, rng.choice([0, 0x10, 0xEF, 0xFF, rng.getrandbits(8)]))
                ram.wr(rec + 0x18, 4, rng.choice([0, 1, 2, 5, 5, rng.getrandbits(32)]))
            voice = rng.choice(list(range(24)) + [24, 25, 100, 0xFFFFFFFF, 0x80000000, rng.getrandbits(32)])
            owner = rng.choice([0, 0, 1, 2, 5, 5, rng.getrandbits(32)])
            value = self.rnd32()
            v = self.check(ram, 0x8004667C, (owner, voice, value),
                           lambda g: self.c('mmr_sound_voice_set_param')(ctypes.byref(g), owner, voice, value),
                           tag="sound_voice_set_param")
            seen.add("stored" if v == voice else "refused")
        self.assertEqual(seen, {"stored", "refused"})
        self.assert_all_executed("sound_voice_set_param", 0x8004667C)

    def vibration_world(self, ram):
        """Port table, motor records, stopwatch 1 and the word at address 8 that VibrationStart reads (set around the
        stopwatch value so both sides of both comparisons are reached)."""
        rng = self.rng
        for k in range(8):
            ram.wr(0x80076488 + k, 1, rng.choice([0, 1, 2, 3, 0, 1, rng.getrandbits(8)]))
        for k in range(4):
            ram.wr(0x80078DE8 + 16 * k, 2, rng.choice([0, 0, 1, 0x8000, rng.getrandbits(16)]))
            for off in range(4, 16, 4):
                ram.wr(0x80078DE8 + 16 * k + off, 4, rng.getrandbits(32))
        ram.wr(0x80069574, 4, rng.choice([0, 2, 0xF, 0xFFFFFFFF, rng.getrandbits(32)]))
        for k in range(4):
            ram.wr(0x80069554 + 4 * k, 4, rng.getrandbits(32) if rng.random() < 0.3 else rng.randrange(0, 100000))
            ram.wr(0x80069564 + 4 * k, 4, rng.randrange(0, 100000))
        ram.wr(0x80069584, 4, rng.randrange(0, 200000))
        now = ram.rd(0x80069554 + 4, 4)
        if ram.rd(0x80069574, 4) >> 1 & 1:
            now = (now + ram.rd(0x80069584, 4) - ram.rd(0x80069564 + 4, 4)) & 0xFFFFFFFF
        ram.wr(8, 4, (now + rng.choice([-1000, -1, 0, 1, 5, 50, 100, 1000, 5000, rng.getrandbits(32), 0x7FFFFFFF])) & 0xFFFFFFFF)

    def test_vibration_set_and_start(self):
        rng = self.rng
        seen = set()
        for _ in range(2000):
            ram = self.base.copy()
            motors, port = self.rnd32(), rng.choice([0, 1, 2, 3, 0x10002, 0xFFFF, 0x8000, 0x7FFF, self.rnd32()])
            v = self.check(ram, 0x80044840, (motors, port), lambda g: self.c('mmr_vibration_set')(ctypes.byref(g), motors, port),
                           tag="vibration_set")
            self.assertEqual(v, motors >> 8)
        self.assert_all_executed("vibration_set", 0x80044840)
        for _ in range(8000):
            ram = self.base.copy()
            self.vibration_world(ram)
            motors = self.rnd32()
            player = rng.choice([0, 1, 2, 3, 0, 1, 2, 3, 0x10001, 0xFFFF0002, 0xFFFF, 0x8000, 4, 7, rng.getrandbits(32)])
            ms = rng.choice([0, 1, 5, 50, 100, 1000, 0xFFFF, 0xFFFFFFFF, 0x7FFF, 0x8000, 0x18000, rng.getrandbits(32)])
            p16 = player & 0xFFFF
            p16 = p16 - 0x10000 if p16 & 0x8000 else p16
            running = ram.rd(0x80078DE8 + 16 * ram.rd(0x80076488 + p16, 1), 2) != 0
            args = (motors, player, ms)
            v = self.check(ram, 0x80044864, args, lambda g: self.c('mmr_vibration_start')(ctypes.byref(g), *args),
                           tag="vibration_start")
            seen.add((running, v != 0))
        self.assertTrue({(True, True), (True, False), (False, True)} <= seen)
        self.assert_all_executed("vibration_start", 0x80044864)

    def rumble_world(self, ram):
        """A racer with the fields the rumble gates read, the player record of its slot, the enable byte and the line table."""
        rng = self.rng
        racer = rng.choice(RACERS)
        ram.wr(racer + 0x31C, 4, rng.choice([0, 0, 0, 1, 0x400, 0x401, 0x10, rng.getrandbits(32), rng.getrandbits(32) & ~0x401]))
        slot = rng.choice([0, 1, 2, 3, 5, 31, 32, 33])
        ram.wr(racer + 0x336, 2, slot)
        ram.wr(racer + 0x334, 2, rng.choice([0, 1, 0x100, 0x0201, 0x7FFF, 0xFFFF, rng.getrandbits(16)]))
        rec = 0x80065A0C + 48 * slot
        ram.wr(rec + 0x3C, 4, rng.choice([0, 0, 0, 1, rng.getrandbits(32)]))
        ram.wr(rec + 0x4A, 1, rng.choice([slot, slot, slot, 0, 1, 31, 32, 0x80, 0xFF, 0xE1, rng.getrandbits(8)]))
        ram.wr(0x80065DAB, 1, rng.choice([0, 0xFF, 0xFF, 0x0F, 1 << (slot & 7), rng.getrandbits(8)]))
        for k in range(20):
            ram.wr(0x800BF050 + 4 * k, 4, rng.getrandbits(32))
        return racer

    def test_racer_rumble(self):
        rng = self.rng
        seen = set()
        for _ in range(8000):
            ram = self.base.copy()
            self.vibration_world(ram)
            racer = self.rumble_world(ram)
            motors, ms = self.rnd32(), rng.choice([0, 5, 100, 0xFFFF, 0x8000, 0xFFFFFFFF, rng.getrandbits(32)])
            v = self.check(ram, 0x8003917C, (racer, motors, ms),
                           lambda g: self.c('mmr_racer_rumble_raw')(ctypes.byref(g), racer, motors, ms), tag="racer_rumble_raw")
            seen.add(("raw", "busy" if ram.rd(racer + 0x31C, 4) & 0x401 else "free", v != 0))
            if rng.random() < 0.06:
                racer = 0
            line = rng.choice([0, 1, 2, 7, 19, 0x40000000, rng.getrandbits(32)])
            wrote = self.check_keep(ram, 0x800B3B70, (racer, line), 'mmr_racer_rumble', "racer_rumble")
            self.assertEqual(wrote, racer != 0)
            seen.add(("rumble", wrote))
        self.assertIn(("raw", "busy", True), seen)
        self.assertIn(("raw", "free", False), seen)
        self.assertIn(("raw", "free", True), seen)
        self.assertIn(("rumble", False), seen)
        self.assert_all_executed("racer_rumble_raw", 0x8003917C)
        self.assert_all_executed("racer_rumble", 0x800B3B70)

    def test_motion_blur_set(self):
        rng = self.rng
        seen = set()
        for _ in range(1500):
            ram = self.base.copy()
            ram.wr(0x800BDD58, 4, rng.choice([0, 0, 1, 2, rng.getrandbits(32)]))
            arg = rng.choice([0, 1, 0x100, 0xFF, 0xFFFFFF00, 0xFFFFFFFF, rng.getrandbits(32)])
            v = self.check(ram, 0x8009A9EC, (arg,), lambda g: self.c('mmr_motion_blur_set')(ctypes.byref(g), arg),
                           tag="motion_blur_set")
            seen.add(((arg & 0xFF) != 0, v))
        self.assertEqual(seen, {(True, 1), (False, 0x800C0000)})
        self.assert_all_executed("motion_blur_set", 0x8009A9EC)


@unittest.skipUnless(CC, "no C compiler")
@unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
class DecompBatch9(_OriginalVsC, unittest.TestCase):
    """Batch 9: animation, state machine init, split pad buttons, fixed-point math, camera presets, vibration power budget, text
    lookup, menu item setup, two empty racer hooks, the motion blur packets, ghost arming. Same comparison as batch 8 (v0 and every
    byte of RAM against the original instructions, callees included) and the same coverage check. A function that declines is
    checked on both sides: the C wrote nothing, and the original really reaches the thing the C refuses (a `break` in ClockNow, a
    divide by zero; the `addi` / `sub` overflows of FixTan and ArcSin are exceptions on the real CPU, which the interpreter does not
    model, so those are checked against the arithmetic). The functions that may leave v0 alone start from a v0 marker."""

    c = DecompBatch5.c
    pad_world = DecompBatch7.pad_world
    check_int = DecompBatch7.check_int
    breaks = DecompBatch7.breaks
    check_keep = DecompBatch8.check_keep
    fill = DecompBatch8.fill
    KEEP = 0xCAFE0001
    AREA = 0x80140000

    def clock_world(self, ram):
        rng = self.rng
        ram.wr(0x80069574, 4, rng.choice([0, 0xF, 0xFFFFFFFF, rng.getrandbits(32), rng.getrandbits(4)]))
        for k in range(4):
            ram.wr(0x80069554 + 4 * k, 4, rng.getrandbits(32))
            ram.wr(0x80069564 + 4 * k, 4, rng.getrandbits(32))
        ram.wr(0x80069584, 4, rng.getrandbits(32))

    # ---- AnimPlay ----

    def anim_world(self, ram):
        """An animator with an animation set (table pointer +0, tracks +4, flags +0x208, count +0x20C), a table of 4-byte entries
        (u16 start, s8 b2, u8 flags) and 12-byte track records; sometimes the set, the table or the tracks overlap the animator."""
        rng = self.rng
        A = self.AREA
        self.fill(ram, A, 0x3000)
        self.clock_world(ram)
        anim = A + 0x100 * rng.randrange(0, 4)
        setp = A + 0x800 + 0x400 * rng.randrange(0, 3)
        table, tracks = A + 0x1800 + 0x80 * rng.randrange(0, 4), A + 0x2000 + 0x100 * rng.randrange(0, 4)
        over = rng.random() < 0.25
        if over:
            setp = rng.choice([anim + 0x38 - 0x208, anim + 0x3C - 0x20C, anim + 4 * rng.randrange(-0x90, 0x30)])
            table = rng.choice([table, anim + 4 * rng.randrange(0, 0x30), anim + 0x38 - 4 * rng.randrange(0, 8)])
            tracks = rng.choice([tracks, anim + 4 * rng.randrange(0, 0x30)])
        ram.wr(setp, 4, table)
        ram.wr(setp + 4, 4, tracks)
        ram.wr(setp + 0x208, 4, rng.choice([2, 3, 2, 3, 3, 0, 1, 0xFFFFFFFD, 0xFFFFFFFF]))
        ram.wr(setp + 0x20C, 4, rng.choice([0, 1, 3, 4, 8, 8, 16, 0xFFFFFFFF]))
        ram.wr(anim + 8, 4, setp)
        if not over or rng.random() < 0.5:
            for e in range(16):
                ram.wr(table + 4 * e, 2, rng.choice([0, 1, 2, 5, 0x7FFF, 0xFFFF, rng.getrandbits(16)]))
                ram.wr(table + 4 * e + 2, 1, rng.choice([0, 0, 1, 0x80, 0xFF, 7, rng.getrandbits(8)]))
                ram.wr(table + 4 * e + 3, 1, rng.choice([0, 1, 2, 3, 0x80, 0x81, 0xFF, rng.getrandbits(8)]))
        for e in range(8):
            ram.wr(tracks + 12 * e + 0xA, 1, rng.choice([0, 1, 0x7F, 0x80, 0xFF, rng.getrandbits(8)]))
        ram.wr(anim + 0x44, 4, rng.choice([0, 1, 2, 3, 5, 0xFFFFFFFF, 20, 7]))
        ram.wr(anim + 0x3C, 4, rng.choice([0, 1, 2, 3, 4, 5, 7, 0xFFFFFFFF]))
        return anim

    def test_anim_play(self):
        rng = self.rng
        seen = set()
        for _ in range(5000):
            ram = self.base.copy()
            anim = self.anim_world(ram)
            cur = ram.rd(anim + 0x3C, 4)
            index = rng.choice([cur, cur, rng.randrange(0, 9), rng.randrange(0, 9), 0xFFFFFFFF, 20, self.rnd32()])
            force = rng.choice([0, 0, 0, 1, 0xFF, 0x100, 0x80000000, self.rnd32()])
            fps = rng.choice([0, 1, 30, 0x7F, 0x80, 0xFF, self.rnd32()])
            v = self.check(ram, 0x80024B78, (anim, index, force, fps),
                           lambda g: self.c('mmr_anim_play')(ctypes.byref(g), anim, index, force, fps), tag="b9_anim_play")
            seen.add((v, cur == index, force & 0xFF != 0))
        self.assertTrue({(0, True, False), (1, True, True), (1, False, False), (1, False, True), (0, False, False)} <= seen)
        self.assert_all_executed("b9_anim_play", 0x80024B78)

    # ---- StateMachineInit ----

    def test_state_machine_init(self):
        rng = self.rng
        seen = set()
        for _ in range(3500):
            ram = self.base.copy()
            self.fill(ram, self.AREA, 0x3000)
            self.clock_world(ram)
            ctx, tab = self.AREA + 0x40 * rng.randrange(0, 4), self.AREA + 0x1000
            ident = rng.choice([0, 1, 2, 3, 3, 1, 4, 7, 15])
            ram.wr(ctx, 4, (rng.getrandbits(4) << 28) | (ident << 24) | rng.getrandbits(24))
            ent = rng.choice([ctx + 0x100, ctx + 0x100, ctx + 0x100, ctx + 4, ctx, ctx - 8, ctx - 12, ctx + 2 * 12 - 3,
                              ctx - 20, ctx + 4 * rng.randrange(-8, 8)])
            ram.wr(ctx + 4, 4, ent)
            ram.wr(ctx + 0xC, 4, tab)
            for st in range(128):
                ram.wr(tab + 16 * st, 2, rng.choice([0xFFFF, 0xFFFF, 0xFFFE, 0xFFF0, 0x7FFF, 0x8000, 0, 1, 100, 5000, rng.getrandbits(16)]))
            slots = rng.choice([0, 0, 0xFFFFFFFF, 1, 2, 3, 5, 8, 12, 20, 0x80000000, 4, rng.getrandbits(32) | 0x80000000])
            state, group = rng.choice([0, 1, 2, 63, 127, 128, 0xFFFFFFFF, rng.getrandbits(32)]), rng.choice([0, 1, 5, 63, 64, 0xFFFFFFFF, rng.getrandbits(32)])
            args = (ctx, slots, state, group)
            sl = slots - (1 << 32) if slots & 0x80000000 else slots
            overlap = ((ctx + 3 - ent) & 0xFFFFFFFF) < 12 * (slots if sl > 0 else 0)
            got = ctypes.c_uint32(0)
            probe = ram.copy()
            took = self.c('mmr_state_machine_init')(ctypes.byref(probe.guest()), *args, ctypes.byref(got))
            expect_decline = sl > 0 and (ident >= 4 or overlap)
            self.assertEqual(not took, expect_decline, "decline for %s" % [hex(a) for a in args])
            if not took:
                self.assertEqual(probe.m == ram.m, True, "declined but wrote")
                if ident >= 4 and not overlap:
                    self.breaks(ram, 0x8005313C, args)
                seen.add("declined-overlap" if overlap else "declined-break")
                continue

            def call(g):
                self.assertEqual(self.c('mmr_state_machine_init')(ctypes.byref(g), *args, ctypes.byref(got)), 1)
                return got.value
            self.check(ram, 0x8005313C, args, call, tag="b9_state_machine_init")
            seen.add("nonpositive" if sl <= 0 else "loop")
        self.assertEqual(seen, {"nonpositive", "loop", "declined-overlap", "declined-break"})
        self.assert_all_executed("b9_state_machine_init", 0x8005313C)

    # ---- PlayerButtonsMapped ----

    def test_player_buttons_mapped(self):
        rng = self.rng
        seen = set()
        for _ in range(4000):
            ram = self.base.copy()
            self.pad_world(ram)
            for slot in (-1, 0, 1, 2, 3):
                rec = 0x80065A0C + 48 * slot
                ram.wr(rec + 0x4A, 1, rng.choice([0, 1, 2, 3, 4, 7, 9, 9, 0xFF, 0x80, 0x81, rng.getrandbits(8)]))
                ram.wr(rec + 0x3C, 4, rng.choice([0, 1, 1, 2, 2, 3, 0x10001, 0xFFFFFFFF, rng.getrandbits(32)]))
            masks = [rng.choice([1 << rng.randrange(16), 0xFFFF, 0, rng.getrandbits(16), 0x0F00, 0xF000, 0x10]) for _ in range(6)]
            for k in range(6):
                ram.wr(0x80065804 + 2 * k, 2, masks[k])
                ram.wr(0x80065810 + 2 * k, 2, rng.choice(masks + [rng.getrandbits(16)]))
                ram.wr(0x800657F8 + 2 * k, 2, rng.getrandbits(16))
            slot = rng.choice([0, 1, 2, 3, 0, 1, 0x10001, 0xFFFF, 0x1FFFF, 0xFFFFFFFF])
            edge = rng.choice([0, 1, 0xFF, 0x100, 0x1FF, rng.getrandbits(32)])
            rec = 0x80065A0C + 48 * (((slot & 0xFFFF) ^ 0x8000) - 0x8000)
            v = self.check(ram, 0x8002E0A4, (slot, edge), lambda g: self.c('mmr_player_buttons_mapped')(ctypes.byref(g), slot, edge),
                           tag="b9_player_buttons_mapped")
            seen.add((ram.rd(rec + 0x3C, 4) if ram.rd(rec + 0x3C, 4) in (1, 2) else "other", v != 0))
        self.assertTrue({(1, True), (1, False), (2, True), (2, False), ("other", True), ("other", False)} <= seen)
        self.assert_all_executed("b9_player_buttons_mapped", 0x8002E0A4)

    # ---- FixTan, ArcSin, FixReciprocal ----

    def test_fix_tan(self):
        rng = self.rng
        angles = [a | (rng.getrandbits(20) << 12 if rng.random() < 0.5 else 0) for a in range(4096)]
        angles += [0x400, 0xC00, 0x1400, 0xFFFFFC00, 0xFFFFF400, 0x80000400, 0x7FFFF000, 0x7FFFFBFF, 0xFFFFFFFF, 0x80000000]
        angles += [rng.getrandbits(32) for _ in range(3000)]
        zero_cos = 0
        for a in angles:
            ram = self.base.copy()
            v = self.check_int(ram, 0x80019E18, (a,), 'mmr_fix_tan', "b9_fix_tan")
            self.assertIsNotNone(v, hex(a))
            zero_cos += v == 0x7FFFFFFF
        self.assertGreater(zero_cos, 2)
        for a in (0x7FFFFC00, 0x7FFFFC01, 0x7FFFFFFF, 0x7FFFFE00):            # the original's addi overflows: declined
            out = ctypes.c_uint32(0)
            ram = self.base.copy()
            self.assertEqual(self.c('mmr_fix_tan')(ctypes.byref(ram.guest()), a, ctypes.byref(out)), 0)
            self.assertEqual(ram.m == self.base.m, True)
        self.assert_all_executed("b9_fix_tan", 0x80019E18)

    def test_arc_sin(self):
        rng = self.rng
        values = list(range(-4200, 4200)) + [0x7FFFFFFF, 0x7FFFF000, 0x80000001, 0xFFFFF000, 0x1000, 0x1001, 0xFFFFF000, 4096, -4096, -4097]
        values += [rng.getrandbits(32) for _ in range(2000)]
        for s in values:
            ram = self.base.copy()
            v = self.check_int(ram, 0x80019D94, (s & 0xFFFFFFFF,), 'mmr_arc_sin', "b9_arc_sin")
            self.assertIsNotNone(v, hex(s))
            if -4096 <= s <= 4096 and s < 0:
                self.assertLess(v, 0x1000 + 1)
        ram = self.base.copy()                                                  # the original's `sub t0,zero,t0` overflows: declined
        out = ctypes.c_uint32(0)
        self.assertEqual(self.c('mmr_arc_sin')(ctypes.byref(ram.guest()), 0x80000000, ctypes.byref(out)), 0)
        self.assertEqual(ram.m == self.base.m, True)
        self.assert_all_executed("b9_arc_sin", 0x80019D94)

    def test_fix_reciprocal(self):
        rng = self.rng
        values = [1, 0xFFFFFFFF, 2, 0x7FFFFFFF, 0x80000000, 0x80000001, 0x1000, 0xFFFFF000, 0x1000000, 0x1000001, 0xFF000000, 3, 0xFFFFFFFD]
        values += [rng.getrandbits(32) for _ in range(3000)] + [rng.getrandbits(14) for _ in range(500)] + [(-rng.getrandbits(14)) & 0xFFFFFFFF for _ in range(500)]
        for x in values:
            ram = self.base.copy()
            out = ctypes.c_uint32(0)

            def call(g):
                self.assertEqual(self.c('mmr_fix_reciprocal')(x, ctypes.byref(out)), 1)
                return out.value
            self.check(ram, 0x80019D0C, (x,), call, tag="b9_fix_reciprocal")
        ram = self.base.copy()                                                  # zero: declined, and the original divides by zero
        self.assertEqual(self.c('mmr_fix_reciprocal')(0, ctypes.byref(ctypes.c_uint32(0))), 0)
        self.breaks(ram, 0x80019D0C, (0,))
        self.assert_all_executed("b9_fix_reciprocal", 0x80019D0C)

    # ---- camera presets ----

    def camera_world(self, ram):
        rng = self.rng
        self.fill(ram, 0x8006FF80, 0x600)                                       # preset word, blend words, preset records
        ram.wr(0x8006FFAC, 4, rng.choice([0, 1, 5, 6, 9, 6, rng.randrange(0, 12), rng.getrandbits(8), rng.getrandbits(32)]))
        ram.wr(0x80065A10, 4, (rng.getrandbits(26) << 6) | (rng.randrange(0, 8) << 6) | rng.getrandbits(6))
        self.fill(ram, self.AREA, 0x200)

    def test_camera_presets(self):
        rng = self.rng
        seen = set()
        for _ in range(3000):
            ram = self.base.copy()
            self.camera_world(ram)
            preset = rng.choice([0, 1, 2, 6, 6, 6, 9, rng.randrange(0, 12), rng.getrandbits(32)])
            blend = rng.choice([0, 0, 1, 100, 300, 0xFFFFFFFF, rng.getrandbits(32)])
            rec = (0x800700B0 + preset * 36) & 0xFFFFFFFF
            pos = rng.choice([self.AREA + 4 * rng.randrange(0, 20), rec + 4 * rng.randrange(-3, 4), rec + 4 * rng.randrange(-3, 4),
                              0x80070000 + 4 * rng.randrange(-3, 0x20), 0x8006FFAC - 4 * rng.randrange(0, 3)])
            for k in range(3):
                if rng.random() < 0.5:
                    ram.wr(pos + 4 * k, 4, ram.rd(rec + 4 * k, 4))                    # this axis does not change
            v = self.check(ram, 0x8002315C, (preset, blend, pos),
                           lambda g: self.c('mmr_camera_preset_set_target_pos')(ctypes.byref(g), preset, blend, pos),
                           tag="b9_camera_set_target_pos")
            seen.add(v == 0x80070000)
            mode = (ram.rd(0x80065A10, 4) >> 6) & 7
            seen.add(("z300", preset == 6 and blend == 0 and mode >= 2))
            self.check(ram, 0x8002333C, (), lambda g: self.c('mmr_camera_preset_get')(ctypes.byref(g)), tag="b9_camera_preset_get")
            cur = ram.rd(0x8006FFAC, 4)
            crec = (0x800700B0 + cur * 36) & 0xFFFFFFFF
            out = rng.choice([self.AREA + 0x100 + 4 * rng.randrange(0, 20), crec + 4 * rng.randrange(-3, 4), crec - 4 * rng.randrange(0, 4),
                              0x8006FFAC - 4 * rng.randrange(0, 3)])
            v = self.check(ram, 0x8002345C, (out,), lambda g: self.c('mmr_camera_preset_target_get')(ctypes.byref(g), out),
                           tag="b9_camera_target_get")
            self.assertEqual(v, crec)
            out = rng.choice([self.AREA + 0x100 + rng.randrange(0, 80), crec + 32 + rng.randrange(-5, 6), crec + rng.randrange(-5, 40),
                              0x8006FFAC - rng.randrange(0, 12)])
            v = self.check(ram, 0x80023498, (out,), lambda g: self.c('mmr_camera_preset_screen_offset_get')(ctypes.byref(g), out),
                           tag="b9_camera_screen_offset_get")
            self.assertEqual(v, crec)
        self.assertEqual(seen, {True, False, ("z300", True), ("z300", False)})
        for tag, entry in (("b9_camera_set_target_pos", 0x8002315C), ("b9_camera_preset_get", 0x8002333C),
                           ("b9_camera_target_get", 0x8002345C), ("b9_camera_screen_offset_get", 0x80023498)):
            self.assert_all_executed(tag, entry)

    # ---- VibrationPowerBudget ----

    def test_vibration_power_budget(self):
        rng = self.rng
        seen = set()
        for _ in range(4000):
            ram = self.base.copy()
            for k in range(-1, 5):
                rec = 0x80078DE8 + 16 * k
                ram.wr(rec, 1, rng.choice([0, 0, 1, 29, 30, 31, 60, 255, rng.getrandbits(8)]))
                ram.wr(rec + 1, 1, rng.choice([0, 1, 29, 30, 31, 32, 255, rng.getrandbits(8)]))
                ram.wr(rec + 4, 2, rng.choice([0, 1, 2, 3, 0xFFFF, rng.getrandbits(16)]))
            ram.wr(0x80078DC4, 2, rng.choice([0, 10, 20, 30, 39, 40, 41, 50, 51, 60, 61, 70, 0xFFFF, rng.getrandbits(16)]))
            port = rng.choice([0, 1, 2, 3, 0xFFFF, 0x10001, 0x8000, 4, rng.getrandbits(32)])
            v = self.check(ram, 0x80043DCC, (port,), lambda g: self.c('mmr_vibration_power_budget')(ctypes.byref(g), port),
                           tag="b9_vibration_power_budget")
            seen.add(v)
        self.assertEqual(seen, {0, 0xFFFFFFFF})
        self.assert_all_executed("b9_vibration_power_budget", 0x80043DCC)

    # ---- TextGet ----

    def test_text_get(self):
        rng = self.rng
        seen = set()
        for _ in range(5000):
            ram = self.base.copy()
            self.fill(ram, self.AREA, 0x1000)
            count = rng.choice([0, 1, 5, 20, 100, 0xFFFF, rng.getrandbits(16)])
            ram.wr(0x800698D6, 2, count)
            ram.wr(0x800698D4, 1, rng.choice([0, 1, 2, 3, 4, 255, rng.getrandbits(8)]))
            ram.wr(0x800698D0, 4, rng.choice([self.AREA, self.AREA + 0x100, rng.getrandbits(32)]))
            tid = rng.choice([0, 1, 2, count - 1, count, count + 1, 0xFFFFFFFF, 0xFFFFFFFE, 0x80000000, 0x7FFFFFFF, rng.getrandbits(32),
                              rng.randrange(0, 30)]) & 0xFFFFFFFF
            v = self.check(ram, 0x80052974, (tid,), lambda g: self.c('mmr_text_get')(ctypes.byref(g), tid), tag="b9_text_get")
            seen.add(v == 0x80064570)
        self.assertEqual(seen, {True, False})
        self.assert_all_executed("b9_text_get", 0x80052974)

    # ---- MenuItemSetup ----

    def test_menu_item_setup(self):
        rng = self.rng
        seen = set()
        for _ in range(4000):
            ram = self.base.copy()
            self.fill(ram, self.AREA, 0x1000)
            screen = self.AREA + 4 * rng.randrange(0, 0x40)
            n = rng.choice([0, 1, 2, 3, 7, 63, rng.randrange(0, 64)])
            ram.wr(screen + 8, 4, (rng.getrandbits(6) << 26) | (n << 20) | rng.getrandbits(20))
            draw, confirm, ident = self.rnd32(), self.rnd32(), rng.choice([0, 1, 5, 0xFF, 0x100, self.rnd32()])
            v = self.check(ram, 0x80062390, (screen, draw, confirm, ident),
                           lambda g: self.c('mmr_menu_item_setup')(ctypes.byref(g), screen, draw, confirm, ident), tag="b9_menu_item_setup")
            seen.add(v if v in (0, 0xFFFFFFFF) else "other")
        self.assertEqual(seen, {0, 0xFFFFFFFF})
        self.assert_all_executed("b9_menu_item_setup", 0x80062390)

    # ---- the empty hooks ----

    def test_racer_empty_hooks(self):
        for entry in (0x80093C2C, 0x80093C80):
            for _ in range(3):
                ram = self.base.copy()
                self.fill(ram, self.AREA, 0x100)
                self.assertFalse(self.check_keep(ram, entry, (), 'mmr_racer_empty_hook', "b9_hook_%X" % entry))
            self.assert_all_executed("b9_hook_%X" % entry, entry)

    # ---- MotionBlurDraw ----

    def blur_world(self, ram):
        """The blur state word, the display environment record, the draw context (buffer record with its ordering table head,
        pool limit, width, height) and the packet pool at 0x80068AFC; the pool sometimes ends early, the buffer sometimes sits inside it."""
        rng = self.rng
        A = self.AREA
        self.fill(ram, A, 0x2000)
        self.fill(ram, 0x80068AF0, 0x20)
        ram.wr(0x800BDD58, 4, rng.choice([0, 1, 1, 1, 2, 2, 2, 3, 0xFFFFFFFF, 0x80000001, rng.getrandbits(32)]))
        env, buf, pool = A + 0x100, A + 0x200, A + 0x800
        ram.wr(0x800BDDB4, 4, env)
        ctx = 0x8007924C
        ram.wr(ctx + 4, 4, buf if rng.random() < 0.9 else pool + 0x10 * rng.randrange(0, 20))
        ram.wr(0x80068AFC, 4, pool)
        ram.wr(0x80068B00, 4, rng.getrandbits(32))
        ram.wr(ctx + 8, 4, pool + rng.choice([0, 39, 40, 41, 28, 27, 100, 28 * 3, 28 * 5 + 1, 28 * 9, 0x1000, 0x1000]) if rng.random() < 0.7 else rng.getrandbits(32))
        ram.wr(ctx + 0xC, 2, rng.choice([0, 0xFFFB, 100, 128, 129, 256, 320, 384, 640, 0x8000, rng.randrange(1, 700)]))
        ram.wr(ctx + 0xE, 2, rng.choice([0, 0xFFFF, 100, 128, 129, 240, 256, 480, 0x8000, rng.randrange(1, 500)]))
        for off in (0x5C, 0x5E, 0x60, 0x62):
            ram.wr(buf + off, 2, rng.choice([0, 1, 100, 320, 0x3FF, 0x400, 0x7FFF, 0x8000, 0xFFFF, 0xFF00, rng.getrandbits(16)]))
        ram.wr(buf + 0xA4, 4, rng.choice([0, rng.getrandbits(32), 0x80123456]))
        for off, vals in ((0x18, [0, 1, 0xE0, 0xFF]), (0x19, [0, 2, 0xE0, 0xFF])):
            ram.wr(env + off, 1, rng.choice(vals))

    def test_motion_blur_draw(self):
        rng = self.rng
        seen = set()
        for _ in range(1500):
            ram = self.base.copy()
            self.blur_world(ram)
            state = ram.rd(0x800BDD58, 4)
            w, h = ram.rd(0x8007924C + 0xC, 2), ram.rd(0x8007924C + 0xE, 2)
            v = self.check(ram, 0x80099614, (), lambda g: self.c('mmr_motion_blur_draw')(ctypes.byref(g)), tag="b9_motion_blur_draw")
            seen.add((state if state in (1, 2) else "idle", v))
            if state == 2 and 0 < (h ^ 0x8000) - 0x8000:
                seen.add(("grid", (w ^ 0x8000) - 0x8000 > 0))
        self.assertIn(("idle", 0x80080000), seen)
        self.assertIn((1, 2), seen)
        self.assertIn((2, 0), seen)
        self.assertIn(("grid", True), seen)
        self.assertIn(("grid", False), seen)
        self.assert_all_executed("b9_motion_blur_draw", 0x80099614)

    # ---- GhostArm ----

    def test_ghost_arm(self):
        rng = self.rng
        seen = set()
        for _ in range(3000):
            ram = self.base.copy()
            self.fill(ram, self.AREA, 0x1000)
            racer = rng.choice(RACERS)
            self.fill(ram, racer, 0x400)
            bufa, bufb = self.AREA + 0x100, self.AREA + 0x200
            if rng.random() < 0.3:                                              # buffer A inside the racer record: the +0x17C read follows the store
                bufa = racer + rng.choice([0x17C - 4, 0x17C - 8, 0x17C - 3, 0x334 - 4, 0x334 - 7, 0x100, 0x17C, 0x17C - 1, 0x17C - 2, 0x334, 0x334 - 1])
            if rng.random() < 0.1:
                bufb = bufa + rng.choice([-8, -4, 0, 2, 4, 6])
            ram.wr(0x800BF9B0, 4, bufa)
            ram.wr(0x800BF9B4, 4, bufb)
            ram.wr(bufb + 7, 1, rng.choice([0, 1, 2, 3, 4, 0x12, 0x13, 0xF2, 0xFF, rng.getrandbits(8)]))
            ram.wr(bufb + 2, 2, rng.choice([0, 0, 1, 0xFFFF, rng.getrandbits(16)]))
            ram.wr(bufb + 4, 4, rng.choice([0, 0xFFFFFFFF, rng.getrandbits(32), 0x10000]))
            r = rng.choice([racer, racer, 0])
            ghost = rng.choice([0, 1, 0x80140000, rng.getrandbits(32)])
            wrote = self.check_keep(ram, 0x800B7660, (r, ghost), 'mmr_ghost_arm', "b9_ghost_arm")
            self.assertEqual(wrote, r != 0 or ghost != 0)
            kind = ram.rd(bufb + 7, 1) & 15
            seen.add((r != 0, ghost != 0, kind in (2, 3) if ghost else None))
        self.assertTrue({(False, False, None), (True, False, None), (False, True, True), (False, True, False), (True, True, True), (True, True, False)} <= seen)
        self.assert_all_executed("b9_ghost_arm", 0x800B7660)


@unittest.skipUnless(CC, "no C compiler")
@unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
class DecompBatch10(_OriginalVsC, unittest.TestCase):
    """Batch 10: the square root and what is built on it (vector lengths, distances), atan2, the shape pushes, racer heading /
    grip / AI steering. Same comparison as batch 9 (v0 and every byte of RAM against the original instructions, callees
    included, plus the GTE leading-zero registers 30 / 31 that the original Sqrt sets: the interpreter models mtc2 / mfc2 of
    them with a LZCR rule written independently of the C) and the same coverage check. A function that declines is checked
    on both sides: the C wrote nothing (memory, GTE registers), and the original really reaches what the C refuses: FixMul
    with a first argument of 6021 (a copy of the original with a spying FixMul, as in batch 7), or a break / divide by zero /
    an instruction the interpreter lacks (the GTE matrix transform of ShapePushOut kind 2): the interpreter then raises."""

    c = DecompBatch5.c
    fill = DecompBatch8.fill
    clock_world = DecompBatch9.clock_world
    spy_on_fixmul = DecompBatch7.spy_on_fixmul
    FIXMUL_SPY = DecompBatch7.FIXMUL_SPY
    SPY_FLAG = DecompBatch7.SPY_FLAG
    AREA = 0x80140000
    RACER10 = [0x80130000 + 0x400 * i for i in range(8)]
    LIMIT = 120000

    def check_int10(self, ram, entry, args, name, tag):
        """C function `name(g, *args, &out)` -> 1 (out = v0) or 0 (declined). Returns v0, or None when declined."""
        probe = ram.copy()
        out = ctypes.c_uint32(0xDEAD)
        took = self.c(name)(ctypes.byref(probe.guest()), *args, ctypes.byref(out))
        spied = ram.copy()
        self.spy_on_fixmul(spied)
        gave_up = False
        try:
            run_mips(spied, entry, args, limit=self.LIMIT)
        except AssertionError:
            gave_up = True
        hit6021 = spied.rd(self.SPY_FLAG, 4) != 0
        if not took:
            self.assertEqual(probe.m == ram.m, True, "declined but wrote")
            self.assertEqual(probe.gte, ram.gte, "declined but set the GTE registers")
            self.assertTrue(hit6021 or gave_up, "declined where the original runs through: %s" % [hex(a) for a in args])
            return None
        self.assertFalse(hit6021, "must decline when the original passes 6021 to FixMul: %s" % [hex(a) for a in args])
        self.assertFalse(gave_up, "took a case the original cannot run: %s" % [hex(a) for a in args])
        got = ctypes.c_uint32(0)

        def call(g):
            self.assertEqual(self.c(name)(ctypes.byref(g), *args, ctypes.byref(got)), 1)
            return got.value
        return self.check(ram, entry, args, call, tag=tag)

    def near(self, rng, scale=3000):
        return rng.choice([0, 0, 1, -1, 5, -5, rng.randrange(-scale, scale), rng.randrange(-scale, scale),
                           rng.randrange(-300, 300), 2048, -2048, 2049, -2049, 6021, -6021,
                           rng.randrange(-500000, 500000), 409600, -409600, 409601, -409601, 1 << 20, -(1 << 24),
                           self.rnd32()]) & 0xFFFFFFFF

    # ---- the GTE rule, Sqrt, VecLength, VecLengthXY ----

    def test_gte_lzcr_rule(self):
        f = self.c('mmr_gte_lzcr')
        f.argtypes = [ctypes.c_uint32]
        f.restype = ctypes.c_uint32
        values = [0, 1, 2, 3, 0xFFFFFFFF, 0xFFFFFFFE, 0x80000000, 0x7FFFFFFF, 0x40000000, 0xC0000000, 0xFFFF0000, 0x0000FFFF]
        values += [1 << k for k in range(32)] + [(~(1 << k)) & 0xFFFFFFFF for k in range(32)]
        values += [self.rng.getrandbits(32) for _ in range(2000)]
        for v in values:
            self.assertEqual(f(v), gte_lzcr(v), hex(v))
        self.assertEqual((gte_lzcr(0), gte_lzcr(0xFFFFFFFF), gte_lzcr(1), gte_lzcr(0x80000000)), (32, 32, 31, 1))

    def sqrt_inputs(self, n):
        rng = self.rng
        vals = [0, 1, 2, 3, 4, 5, 255, 256, 0xFFFFFFFF, 0xFFFFFFFE, 0xFFFFFF00, 0x80000000, 0x7FFFFFFF, 0x7FFFFFFE, 0x40000000]
        for k in range(32):
            for d in (-1, 0, 1):
                vals += [((1 << k) + d) & 0xFFFFFFFF, (-(1 << k) + d) & 0xFFFFFFFF]
        while len(vals) < n:
            bits = rng.randrange(1, 33)
            v = rng.getrandbits(bits)
            vals.append(v if rng.random() < 0.7 else (-v) & 0xFFFFFFFF)
        return vals

    def test_sqrt(self):
        for a in self.sqrt_inputs(6000):
            ram = self.base.copy()
            self.check(ram, 0x80019D20, (a,), lambda g: self.c('mmr_sqrt')(ctypes.byref(g), a), tag="b10_sqrt")
        self.assert_all_executed("b10_sqrt", 0x80019D20)
        # the registers really are written (not just equal because both stay at the marker): LZCS = the argument
        ram = self.base.copy()
        run_mips(ram, 0x80019D20, (0x12345,))
        self.assertEqual(ram.gte, [0x12345, gte_lzcr(0x12345)])
        ram = self.base.copy()
        run_mips(ram, 0x80019D20, (0,))
        self.assertEqual(ram.gte, [0, 32])

    def vec_world(self, ram, n=3):
        rng = self.rng
        addrs = [self.AREA + 4 * rng.randrange(0, 40) for _ in range(n)]
        for a in addrs:
            for k in range(3):
                ram.wr(a + 4 * k, 4, self.near(rng, rng.choice([100, 3000, 70000])))
        return addrs

    def test_vec_length_and_xy(self):
        for _ in range(4000):
            ram = self.base.copy()
            v = self.vec_world(ram, 1)[0]
            self.check(ram, 0x8001A78C, (v,), lambda g: self.c('mmr_vec_length')(ctypes.byref(g), v), tag="b10_vec_length")
            self.check(ram, 0x8001A44C, (v,), lambda g: self.c('mmr_vec_length_xy')(ctypes.byref(g), v), tag="b10_vec_length_xy")
        self.assert_all_executed("b10_vec_length", 0x8001A78C)
        self.assert_all_executed("b10_vec_length_xy", 0x8001A44C)

    # ---- Atan2 ----

    def test_atan2(self):
        rng = self.rng
        seen = set()
        pairs = []
        for x in (0, 1, -1, 5, -5, 1023, 1024, 2047, 2048, 0x1FFFFF, 0x200000, 0x7FFFFFFF, 0x80000000, 0x80000001, 0xFFFFFFFF, 0x7FE00000, 0x1000):
            for y in (0, 1, -1, 7, -7, 2048, 0x200000, 0x7FFFFFFF, 0x80000000, 0x80000001, 0xFFFFFFFF, 0x1000, 0x400):
                pairs.append((x & 0xFFFFFFFF, y & 0xFFFFFFFF))
        for _ in range(5000):
            sx = rng.choice([100, 3000, 0x200000, 0x7FFFFFFF])
            sy = rng.choice([100, 3000, 0x200000, 0x7FFFFFFF])
            x, y = rng.randrange(-sx, sx + 1) & 0xFFFFFFFF, rng.randrange(-sy, sy + 1) & 0xFFFFFFFF
            if rng.random() < 0.15:
                y = x if rng.random() < 0.5 else (-x) & 0xFFFFFFFF
            pairs.append((x, y))
        for x, y in pairs:
            ram = self.base.copy()
            v = self.check_int10(ram, 0x80049EC8, (x, y), 'mmr_atan2', "b10_atan2")
            seen.add("declined" if v is None else "ok")
        self.assertEqual(seen, {"declined", "ok"})
        # the angle convention: 0 for (0, +y), 1024 for (+x, 0), 2048 for (0, -y)
        ram = self.base.copy()
        self.assertEqual([run_mips(ram.copy(), 0x80049EC8, a) for a in ((0, 100), (100, 0), (0, -100))], [0, 1024, 2048])
        # the `div` overflow checks (divisor -1 with the dividend INT_MIN) cannot be reached: after the sign folding the divisor is
        # never -1 (only INT_MIN stays negative, and its shifted form is -2^21); the `break`s themselves are excluded already
        self.assert_all_executed("b10_atan2", 0x80049EC8,
                                 impossible=(0x80049F30, 0x80049F34, 0x80049F68, 0x80049F6C, 0x80049FB8, 0x80049FBC, 0x80049FF0, 0x80049FF4))

    # ---- NodeTrackDistance, the distances, ModelCameraDistance ----

    def test_node_track_distance(self):
        rng = self.rng
        seen = set()
        for _ in range(4000):
            ram = self.base.copy()
            self.fill(ram, self.AREA, 0x100)
            node, pos = self.AREA + 0x10, self.AREA + 0x40
            lap = rng.choice([0, 1, 1000, 100000, 0x7FFFFFFF, rng.getrandbits(32), rng.randrange(1000, 400000)])
            ram.wr(0x80065358, 4, lap)
            px, py, pz = (self.near(rng, 800) for _ in range(3))
            for k, v in enumerate((px, py, pz)):
                ram.wr(pos + 4 * k, 4, v)
            for k in range(3):
                ram.wr(node + 2 * k, 2, rng.choice([ram.rd(pos + 4 * k, 4) + rng.randrange(-300, 300), rng.getrandbits(16)]))
            ram.wr(node + 12, 4, rng.choice([rng.randrange(-5000, 2 * max(lap, 1) & 0x7FFFFFFF), rng.getrandbits(32), lap, 0]))
            n = rng.choice([node, node, node, 0])
            v = self.check(ram, 0x8002958C, (n, pos), lambda g: self.c('mmr_node_track_distance')(ctypes.byref(g), n, pos),
                           tag="b10_node_track_distance")
            seen.add(n != 0)
        self.assertEqual(seen, {True, False})
        self.assert_all_executed("b10_node_track_distance", 0x8002958C)

    def racer_world(self, ram, alias=0.12):
        """The racer table 0x800682C8 (up to 8 racers of 0x400 bytes, some entries null / repeated / the racer itself / pointing so that
        the distance words stored at +0x338 + 4 j land on another racer's position), the racer count in 0x80065A10, small positions."""
        rng = self.rng
        n = rng.choice([0, 1, 2, 3, 4, 5, 8, 8, 6])
        flags = (ram.rd(0x80065A10, 4) & ~(0xF << 9)) | (n << 9)
        ram.wr(0x80065A10, 4, flags)
        for r in self.RACER10:
            self.fill(ram, r, 0x400)
            for off in (0x190, 0x194, 0x198):
                ram.wr(r + off, 4, rng.choice([self.near(rng, 2000), self.near(rng, 40), rng.randrange(0, 5000)]))
        for i in range(10):
            e = rng.choice(self.RACER10 + [0, 0] + [self.RACER10[0], self.RACER10[1]])
            if rng.random() < alias and i < 10:
                e = rng.choice(self.RACER10) + 0x338 - 0x190 + 4 * rng.randrange(0, 4)
            ram.wr(0x800682C8 + 4 * i, 4, e)
        if rng.random() < 0.1:                                       # the racer count word inside a racer record
            ram.wr(self.RACER10[2] + 0x338 + 4 * rng.randrange(0, 3), 4, rng.getrandbits(32))

    def test_racer_distances(self):
        rng = self.rng
        seen = set()
        for _ in range(2500):
            ram = self.base.copy()
            self.racer_world(ram)
            racer = rng.choice(self.RACER10 + [self.RACER10[0], self.RACER10[1]])
            v = self.check(ram, 0x80038B38, (racer,), lambda g: self.c('mmr_racer_distances_update')(ctypes.byref(g), racer),
                           tag="b10_racer_distances_update")
            seen.add(("update", v == 0x7FFFFFFF))
            v = self.check(ram, 0x800363EC, (), lambda g: self.c('mmr_racer_distances_all')(ctypes.byref(g)), tag="b10_racer_distances_all")
            self.assertEqual(v, 0)
        self.assertEqual({("update", True), ("update", False)}, seen)
        self.assert_all_executed("b10_racer_distances_update", 0x80038B38)
        self.assert_all_executed("b10_racer_distances_all", 0x800363EC)

    def test_model_camera_distance(self):
        rng = self.rng
        for _ in range(3000):
            ram = self.base.copy()
            v = self.vec_world(ram, 1)[0]
            for k in range(3):
                ram.wr(0x800702D4 + 4 * k, 4, self.near(rng, 3000))
            self.check(ram, 0x800233CC, (v,), lambda g: self.c('mmr_model_camera_distance')(ctypes.byref(g), v), tag="b10_model_camera_distance")
        self.assert_all_executed("b10_model_camera_distance", 0x800233CC)

    # ---- FloorDirection ----

    def test_floor_direction(self):
        rng = self.rng
        seen = set()
        for _ in range(6000):
            ram = self.base.copy()
            self.fill(ram, self.AREA, 0x2000)
            cell, blocks = self.AREA + 0x20, self.AREA + 0x400
            ram.wr(0x800652B0, 4, rng.choice([blocks, blocks, blocks, 0]))
            ram.wr(0x800652B4, 2, rng.choice([0, 1, 3, 8, 0xFFFF, rng.getrandbits(16)]))
            for k in range(0x90):                                       # rows (8 x 16 bytes) at 0x800652B8
                ram.wr(0x800652B8 + k, 1, rng.getrandbits(8))
            ram.wr(cell, 1, rng.getrandbits(8))
            ram.wr(cell + 1, 1, rng.choice([0, 5, 15, 16, 17, 20, 255, rng.getrandbits(8)]))
            c_ = rng.choice([cell, cell, cell, 0])
            sub, d = self.rnd32(), self.rnd32()
            v = self.check_int10(ram, 0x80029258, (c_, sub, d), 'mmr_floor_direction', "b10_floor_direction")
            seen.add("declined" if v is None else ("nocell" if c_ == 0 else "ok"))
        self.assertEqual(seen, {"declined", "nocell", "ok"})
        self.assert_all_executed("b10_floor_direction", 0x80029258)

    # ---- the shape pushes ----

    SHAPE = 0x80142000
    KINDS = (0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 0xFF)

    def shape_world(self, ram, kind=None):
        """A shape record, the sphere position, and a divisor; the numbers are arranged so that most calls are inside the radius,
        and a few are set up to put 6021 into one of the FixMul first arguments."""
        rng = self.rng
        A = self.AREA
        self.fill(ram, A, 0x1000)
        shape, pos = self.SHAPE + 0x40 * rng.randrange(0, 4), A + 0x100
        if kind is None:
            kind = rng.choice(self.KINDS[:12] * 3 + self.KINDS)
        flags = rng.getrandbits(32) & 0xFFFFFF00
        if rng.random() < 0.5:
            flags = (flags & ~0x1800) | rng.choice([0, 0x800, 0x1000, 0x1800])
        ram.wr(shape, 4, flags | kind)
        center = [rng.randrange(-2000, 2000) & 0xFFFFFFFF for _ in range(3)]
        for k in range(3):
            ram.wr(shape + 4 + 4 * k, 4, center[k])
            ram.wr(shape + 16 + 4 * k, 4, rng.choice([rng.randrange(-4096, 4096) & 0xFFFFFFFF, self.rnd32(), 0, 4096]))
        inner = rng.choice([rng.randrange(1, 1200), rng.randrange(1, 1200), 0, 0x7FFF, 0x8000, 6021, 100, rng.getrandbits(16)])
        outer = rng.choice([inner + rng.randrange(1, 1500), inner + rng.randrange(1, 1500), inner, inner - 3, 6021, rng.getrandbits(16), (inner + 6021) & 0xFFFF])
        ram.wr(shape + 0x24, 2, inner)
        ram.wr(shape + 0x26, 2, outer & 0xFFFF)
        ram.wr(shape + 0x28, 2, rng.choice([0, -50 & 0xFFFF, -300 & 0xFFFF, 100, 0xFFFF, rng.getrandbits(16)]))
        a = rng.choice([4096, 2048, 100, 0, -4096 & 0xFFFFFFFF, rng.randrange(0, 20000), self.rnd32(), 6021, -6021 & 0xFFFFFFFF])
        ram.wr(shape + 28, 4, a)
        ram.wr(shape + 32, 4, rng.choice([4096, 100, self.rnd32(), (a + 6021) & 0xFFFFFFFF, rng.randrange(0, 20000)]))
        ram.wr(shape + 0x2C, 4, rng.choice([0, 0, A + 0x200, A + 0x240]))
        div = rng.choice([4096, 4096, 1, 3000, 8192, rng.randrange(1, 10000), 0, 6021, self.rnd32(), -5 & 0xFFFFFFFF])
        reach = rng.choice([200, 600, 1500, 5000])
        p = []
        for k in range(3):
            off = rng.randrange(-reach, reach + 1)
            if rng.random() < 0.04:
                off = 6021 if rng.random() < 0.5 else -6021
            if rng.random() < 0.04:
                off = rng.choice([0, 1, -1, 203, -203, 204, -204, 202, -202, rng.randrange(-60, 60)])
            if rng.random() < 0.04:
                off = rng.choice([450000, -450000, 409601, -409601, 2049, 3000, -3000, 0x400000])
            p.append((center[k] + off) & 0xFFFFFFFF)
            ram.wr(pos + 4 * k, 4, p[k])
        if rng.random() < 0.15:                                        # aim a first FixMul argument at 6021 in kinds 5, 11
            ram.wr(shape + 0x26, 2, (rng.randrange(1, 800) + 6021) & 0xFFFF if rng.random() < 0.5 else outer & 0xFFFF)
        return shape, pos, div

    def test_shape_push_out(self):
        rng = self.rng
        seen = set()
        out = self.AREA + 0x300
        for k in range(14000):
            ram = self.base.copy()
            kind = rng.choice([None, None, 0, 5, 6, 7, 8, 9, 10, 11, 2])
            shape, pos, div = self.shape_world(ram, kind)
            o = rng.choice([out, out, shape + 16, pos, out + 2, shape + 0x20])           # out may overlap the shape or the position
            kd = ram.rd(shape, 1)
            v = self.check_int10(ram, 0x80032A10, (shape, pos, div, o), 'mmr_shape_push_out', "b10_shape_push_out")
            seen.add((kd if kd < 12 else "bad", "declined" if v is None else v))
        for kd in range(12):
            if kd not in (1, 3, 4):
                self.assertIn((kd, 1), seen, "kind %d never pushed" % kd)
            self.assertIn((kd, 0) if kd not in (2,) else (kd, 1), seen)
        self.assertIn(("bad", "declined"), seen)
        self.assertTrue(any(s[1] == "declined" and s[0] != "bad" for s in seen))
        targets = [self.base.rd(0x80063CAC + 4 * i, 4) for i in range(12)]
        entries = set()
        for t in set(targets):
            entries |= reachable(self.base, t)
        missing = ((reachable(self.base, 0x80032A10) | entries) - self.covered.get("b10_shape_push_out", set())
                   )
        self.assertEqual(sorted("%08X" % a for a in missing), [], "instructions never executed for ShapePushOut")

    def test_shape_push_out_unknown_target(self):
        """A jump-table word the original's code does not list is declined without a write (the table is read from guest memory)."""
        rng = self.rng
        for kind in (0, 5, 7, 11):
            ram = self.base.copy()
            shape, pos, div = self.shape_world(ram, kind)
            ram.wr(0x80063CAC + 4 * kind, 4, 0x80032A70)
            probe = ram.copy()
            out = ctypes.c_uint32(0)
            self.assertEqual(self.c('mmr_shape_push_out')(ctypes.byref(probe.guest()), shape, pos, div, self.AREA + 0x300,
                                                        ctypes.byref(out)), 0)
            self.assertEqual((probe.m == ram.m, probe.gte == ram.gte), (True, True))

    def test_shape_push_add_and_zone(self):
        rng = self.rng
        seen = set()
        for k in range(5000):
            ram = self.base.copy()
            shape, pos, div = self.shape_world(ram, rng.choice([None, 0, 5, 6, 7, 8, 9, 10, 11]))
            acc = rng.choice([self.AREA + 0x300, self.AREA + 0x300, shape + 4, pos, shape + 16, pos - 4])
            self.fill(ram, self.AREA + 0x2F0, 0x30)
            v = self.check_int10(ram, 0x800332AC, (shape, pos, acc, div), 'mmr_shape_push_add', "b10_shape_push_add")
            seen.add(("add", "declined" if v is None else (v != 0)))
        self.assertTrue({("add", "declined"), ("add", True), ("add", False)} <= seen)
        self.assert_all_executed("b10_shape_push_add", 0x800332AC)

        racer = self.RACER10[0]
        for k in range(7000):
            ram = self.base.copy()
            shape, pos, div = self.shape_world(ram, rng.choice([None, 0, 5, 6, 7, 8, 9, 10, 11]))
            self.fill(ram, racer, 0x400)
            ram.wr(racer + 0x138, 4, div)
            for off, vv in ((0x190, ram.rd(pos, 4)), (0x194, ram.rd(pos + 4, 4)), (0x198, ram.rd(pos + 8, 4))):
                ram.wr(racer + off, 4, vv)
            for off in (0x108, 0x10C, 0x110):
                ram.wr(racer + off, 4, rng.choice([rng.randrange(-100000, 100000) & 0xFFFFFFFF, 31, -31 & 0xFFFFFFFF, 0, self.rnd32(), 32, -32 & 0xFFFFFFFF]))
            ram.wr(racer + 0x336, 2, rng.choice([0, 1, 5, 15, 16, 31, 32, rng.getrandbits(16)]))
            ram.wr(racer + 0x31C, 4, (rng.getrandbits(32) & ~(1 << 22 | 1 << 20)) | (rng.getrandbits(1) << 22) | (rng.getrandbits(1) << 20))
            ram.wr(shape + 2, 2, rng.choice([0, 0xFFFF, rng.getrandbits(16), 1 << (racer and rng.randrange(16)) & 0xFFFF]))
            if rng.random() < 0.7:
                ram.wr(shape + 2, 2, 0)
            v = self.check_int10(ram, 0x80033390, (shape, racer), 'mmr_zone_push_apply', "b10_zone_push_apply")
            seen.add(("zone", "declined" if v is None else (v if v in (0, 1) else "stored")))
        self.assertTrue({("zone", "declined"), ("zone", 0), ("zone", 1), ("zone", "stored")} <= seen)
        self.assert_all_executed("b10_zone_push_apply", 0x80033390)

    def test_racer_object_pushes(self):
        rng = self.rng
        seen = set()
        racer = self.RACER10[1]
        for k in range(4000):
            ram = self.base.copy()
            self.fill(ram, self.AREA, 0x2000)
            self.fill(ram, racer, 0x400)
            n = rng.choice([0, 1, 1, 2, 3, 5])
            objs = [self.AREA + 0x1000 + 0x100 * i for i in range(max(n, 1))]
            ram.wr(0x80064F5C, 4, objs[0] if n else 0)
            ram.wr(racer + 0x138, 4, rng.choice([4096, 3000, 1, rng.randrange(1, 9000), 0, 6021]))
            for off in (0x108, 0x10C, 0x110):
                ram.wr(racer + off, 4, rng.choice([rng.randrange(-100000, 100000) & 0xFFFFFFFF, 31, 0, self.rnd32(), -31 & 0xFFFFFFFF]))
            for off in (0x190, 0x194, 0x198):
                ram.wr(racer + off, 4, rng.randrange(-1500, 1500) & 0xFFFFFFFF)
            for i, o in enumerate(objs[:n]):
                ram.wr(o, 4, objs[i + 1] if i + 1 < n else 0)
                ram.wr(o + 8, 4, rng.choice([22, 22, 22, 21, 23, 0, rng.getrandbits(32)]))
                s = o + 0x4C
                kind = rng.choice([0, 5, 6, 7, 8, 9, 10, 11, 1, 2])
                ram.wr(s, 4, kind | (rng.getrandbits(8) << 8))
                for k2 in range(3):
                    ram.wr(s + 4 + 4 * k2, 4, rng.randrange(-1500, 1500) & 0xFFFFFFFF)
                ram.wr(s + 0x24, 2, rng.choice([rng.randrange(1, 1500), 6021, 0]))
                ram.wr(s + 0x26, 2, rng.randrange(1, 3000))
                ram.wr(s + 0x28, 2, rng.choice([0xFFFF, -300 & 0xFFFF, 0]))
                ram.wr(s + 28, 4, rng.choice([4096, 100, -4096 & 0xFFFFFFFF, rng.randrange(0, 20000), 6021]))
                ram.wr(s + 32, 4, rng.choice([4096, 100, rng.randrange(0, 20000)]))
                if rng.random() < 0.9:
                    ram.wr(s + 0x2C, 4, 0)
            v = self.check_int10(ram, 0x800B89D0, (racer,), 'mmr_racer_object_pushes', "b10_racer_object_pushes")
            seen.add("declined" if v is None else ("empty" if n == 0 else ("22" if v == 22 else ("zero" if v == 0 else "stored"))))
        self.assertTrue({"declined", "empty", "22", "stored"} <= seen, seen)
        self.assert_all_executed("b10_racer_object_pushes", 0x800B89D0)

    # ---- RacerHeadingVector, RacerSurfaceGrip, AiSteerToTarget ----

    def test_racer_heading_vector(self):
        rng = self.rng
        seen = set()
        racer = self.RACER10[2]
        model = self.AREA + 0x800
        for k in range(6000):
            ram = self.base.copy()
            self.fill(ram, racer, 0x400)
            self.fill(ram, self.AREA, 0x1000)
            ram.wr(racer + 0x2E4, 4, model)
            ram.wr(racer + 0x31C, 4, (rng.getrandbits(32) & ~8) | (rng.getrandbits(1) << 3))
            up = [rng.choice([0, 0, 4096, -4096, rng.randrange(-5000, 5000), 1, -1, self.rnd32()]) & 0xFFFFFFFF for _ in range(3)]
            if rng.random() < 0.1:
                up = [0, 0, 0]
            for kk in range(3):
                ram.wr(racer + 0x200 + 4 * kk, 4, up[kk])
                ram.wr(model + 0x12 + 2 * kk, 2, up[kk] & 0xFFFF if rng.random() < 0.8 else rng.getrandbits(16))
            ram.wr(racer + 0x13E, 2, rng.choice([0, 1024, 2048, 3072, 4095, 4096, 0xFFFF, rng.getrandbits(16)]))
            ram.wr(racer + 0x120, 4, rng.choice([0, 100, -100 & 0xFFFFFFFF, 4096, 3, -3 & 0xFFFFFFFF, rng.randrange(-20000, 20000) & 0xFFFFFFFF, self.rnd32()]))
            ram.wr(racer + 0x17C, 4, rng.choice([8, 8, 0, 1, 7, 9, 0xFFFFFFF8]))
            v = self.check_int10(ram, 0x8008DEF0, (racer,), 'mmr_racer_heading_vector', "b10_racer_heading_vector")
            seen.add("declined" if v is None else ram.rd(racer + 0x17C, 4) == 8)
        self.assertEqual(seen, {"declined", True, False})
        self.assert_all_executed("b10_racer_heading_vector", 0x8008DEF0)

    def surface_world(self, ram, racer):
        rng = self.rng
        self.fill(ram, self.AREA, 0x1000)
        self.fill(ram, racer, 0x500)
        self.clock_world(ram)
        table = self.AREA + 0x400
        for i in range(8):
            rec = table + 16 * i
            for off in (6, 7, 15):
                ram.wr(rec + off, 1, rng.choice([0, 1, 100, 128, 254, 255, 255, rng.getrandbits(8)]))
        ram.wr(0x800655A0, 4, rng.choice([table, table, table, table, 0]))
        ram.wr(racer + 0x375, 1, rng.choice([0, 1, 2, 3, 7, 8, 200]))
        ram.wr(racer + 0x377, 1, rng.choice([0, 1, 2, 3, 7, 9, 200]))
        for off in (0x12C, 0x148, 0x11C):
            ram.wr(racer + off, 4, rng.choice([4096, 6021, rng.randrange(0, 9000), self.rnd32(), 100]) if rng.random() < 0.9 else 6021)
        flags = ram.rd(racer + 0x31C, 4)
        ram.wr(racer + 0x31C, 4, (flags & ~8) | (rng.getrandbits(1) << 3))
        w320 = (ram.rd(racer + 0x320, 4) & ~0x200) | (rng.getrandbits(1) << 9)
        ram.wr(racer + 0x320, 4, w320)
        now = self.clock_now(ram, 1)
        ram.wr(racer + 0x400, 4, (now + rng.choice([-1000, -1, 0, 1, 2999, 3000, 3001, 100000, -100000, rng.getrandbits(32)])) & 0xFFFFFFFF)
        if rng.random() < 0.15:                                    # the material table overlaps the racer: the stores change the later reads
            idx = ram.rd(racer + 0x375, 1)
            ram.wr(0x800655A0, 4, racer + rng.choice([0x108, 0x10C, 0x110, 0x120, 0x124, 0x138, 0x140, 0x31C - 7, 0x320 - 6, 0x377 - 6, 0x400 - 15, 0x400 - 7, 0x114]) - 16 * idx)

    def clock_now(self, ram, ident):
        probe = ram.copy()
        return run_mips(probe, 0x8004A5A0, (ident,))

    def test_racer_surface_grip(self):
        rng = self.rng
        seen = set()
        racer = self.RACER10[3]
        for k in range(9000):
            ram = self.base.copy()
            self.surface_world(ram, racer)
            v = self.check_int10(ram, 0x800932D4, (racer,), 'mmr_racer_surface_grip', "b10_racer_surface_grip")
            seen.add("declined" if v is None else {0: "none", 0xFFFFFDFF: "kept"}.get(v, "forgot"))
        self.assertEqual(seen, {"declined", "none", "kept", "forgot"})
        # the "+127 when negative" roundings of two shifted values that are never negative (a byte << 12, (256 - byte) << 12)
        self.assert_all_executed("b10_racer_surface_grip", 0x800932D4, impossible=(0x80093370, 0x80093374, 0x800933C4))

    def test_ai_steer_to_target(self):
        rng = self.rng
        seen = set()
        racer = self.RACER10[4]
        model = self.AREA + 0x800
        for k in range(9000):
            ram = self.base.copy()
            self.fill(ram, racer, 0x500)
            self.fill(ram, self.AREA, 0x1000)
            self.clock_world(ram)
            ram.wr(racer + 0x2E4, 4, model)
            mx, my = rng.randrange(-3000, 3000), rng.randrange(-3000, 3000)
            ram.wr(model + 0x18, 2, mx & 0xFFFF)
            ram.wr(model + 0x1A, 2, my & 0xFFFF)
            dx, dy = (self.near(rng, 3000) for _ in range(2))
            if rng.random() < 0.8:
                dx, dy = rng.randrange(-4000, 4000), rng.randrange(-4000, 4000)
            if rng.random() < 0.05:
                dx = 6021 if rng.random() < 0.5 else dy
            if rng.random() < 0.05:
                dy = 6021
            ram.wr(racer + 0xE0, 4, (mx + dx) & 0xFFFFFFFF)
            ram.wr(racer + 0xE4, 4, (my + dy) & 0xFFFFFFFF)
            if rng.random() < 0.04:
                ram.wr(racer + 0xE0, 4, rng.choice([0x80000000, 0x7FFFFFFF, 0xFFFFFFFF, 0]))
            ram.wr(racer + 0x320, 4, (ram.rd(racer + 0x320, 4) & ~1) | rng.getrandbits(1))
            now = self.clock_now(ram, 1)
            ram.wr(racer + 0x37C, 4, (now - rng.choice([0, 500, 1000, 1001, 2000, 100000, -5, 999])) & 0xFFFFFFFF)
            ram.wr(racer + 0x380, 2, rng.getrandbits(16))
            ram.wr(racer + 0xEC, 2, rng.getrandbits(16) if rng.random() < 0.5 else rng.randrange(0, 4096))
            ram.wr(racer + 0x13E, 2, rng.getrandbits(16) if rng.random() < 0.4 else rng.randrange(0, 4096))
            v = self.check_int10(ram, 0x8008E050, (racer,), 'mmr_ai_steer_to_target', "b10_ai_steer_to_target")
            seen.add("declined" if v is None else (ram.rd(racer + 0x320, 4) & 1, (now - ram.rd(racer + 0x37C, 4)) & 0xFFFFFFFF > 1000 and
                                                (now - ram.rd(racer + 0x37C, 4)) & 0x80000000 == 0))
        self.assertTrue({"declined", (0, False), (1, False), (1, True)} <= seen, seen)
        self.assert_all_executed("b10_ai_steer_to_target", 0x8008E050)
        entries = set()
        for i in range(8):
            entries |= reachable(self.base, self.base.rd(0x800851E8 + 4 * i, 4))
        missing = entries - self.covered.get("b10_ai_steer_to_target", set())
        self.assertEqual(sorted("%08X" % a for a in missing), [], "wobble cases never executed")

    def test_ai_steer_unknown_wobble_target(self):
        rng = self.rng
        racer, model = self.RACER10[4], self.AREA + 0x800
        for idx in range(8):
            ram = self.base.copy()
            self.clock_world(ram)
            ram.wr(racer + 0x2E4, 4, model)
            ram.wr(racer + 0x320, 4, 1)
            ram.wr(racer + 0xE0, 4, 100)
            ram.wr(racer + 0xE4, 4, 200)
            now = self.clock_now(ram, 1)
            ram.wr(racer + 0x37C, 4, (now - 5000) & 0xFFFFFFFF)
            ram.wr(0x800851E8 + 4 * (now & 7), 4, 0x8008E108)
            probe = ram.copy()
            out = ctypes.c_uint32(0)
            self.assertEqual(self.c('mmr_ai_steer_to_target')(ctypes.byref(probe.guest()), racer, ctypes.byref(out)), 0)
            self.assertEqual((probe.m == ram.m, probe.gte == ram.gte), (True, True))
            break

    def test_zz_credits(self):
        """Mean instruction count of each original over the cases above (the `credit` of the table): printed, and sane."""
        for tag, counts in sorted(self.icounts.items()):
            if tag.startswith("b10_"):
                mean = sum(counts) / len(counts)
                self.assertGreater(mean, 3)
                print("CREDIT %s %d (%d cases)" % (tag, round(mean), len(counts)))


REAL_GTE_STUBS = r'''
/* What gte.cpp links against besides libc: the PGXP engine is off (pgxp_active() == 0), nothing else is reached by MVMVA. */
#include <stdint.h>
uint32_t g_debug_last_store_pc;
uint64_t s_frame_count;
int pgxp_active(void) { return 0; }
void pgxp_gte_mvmva(const void* op) { (void)op; }
void pgxp_gte_op_end(uint32_t f) { (void)f; }
void pgxp_gte_reg_written(uint32_t r, uint32_t v) { (void)r; (void)v; }
void pgxp_invalidate_all(void) {}
void pgxp_set_enabled(int e) { (void)e; }
void pgxp_suppress_begin(void) {}
void pgxp_suppress_end(void) {}
void pgxp_checkpoint_begin(void) {}
void pgxp_checkpoint_rollback(void) {}
void gpu_pgxp_rederive_enable(void) {}
int gpu_render_projective_enabled(void) { return 0; }
void gpu_ws_note_gte_sxy(void) {}
int gpu_ws_precise_nclip_enabled(void) { return 0; }
int gpu_ws_present_native_43(void) { return 0; }
int pgxp_culling(void) { return 0; }
int pgxp_get_gte_projection(void) { return 0; }
int pgxp_get_gte_sxy_checked(void) { return 0; }
void pgxp_gte_mark_unclamped(void) {}
int pgxp_gte_nclip_precise(void) { return 0; }
void pgxp_gte_push_sxy(void) {}
void pgxp_gte_set_projection(void) {}
int pgxp_load_precise_word(void) { return 0; }
void pgxp_note_nclip(void) {}
int pgxp_position_fallback(void) { return 0; }
int pgxp_ppp_accept(void) { return 0; }
int pgxp_preserve_projection(void) { return 0; }
int pgxp_project_precise(void) { return 0; }
int pgxp_projection_tracking(void) { return 0; }
void pgxp_store_gte_reg(void) {}
void psx_mod_counter_add(void) {}
uint32_t psx_nd_sibling_ot_hint(void) { return 0; }
uint32_t psx_nd_wood_batch_ot(void) { return 0; }
int psx_netplay_active(void) { return 0; }
int psx_overlay_shadow_diff_active(void) { return 0; }
void psx_ws_note_gte_project(int n) { (void)n; }
'''

REAL_GTE_HARNESS = r'''
// The real GTE code of the runtime behind the calls the recompiled code makes for ctc2 / mtc2 / mfc2 / cop2.
#include "cpu_state.h"
static CPUState g_cpu;
extern "C" {
void h_set(const uint32_t* d, const uint32_t* c, uint32_t ra) {
    for (int i = 0; i < 32; ++i) { g_cpu.gte_data[i] = d[i]; g_cpu.gte_ctrl[i] = c[i]; }
    g_cpu.gpr[31] = ra;
}
void h_get(uint32_t* d, uint32_t* c) {
    for (int i = 0; i < 32; ++i) { d[i] = g_cpu.gte_data[i]; c[i] = g_cpu.gte_ctrl[i]; }
}
void h_ctc2_direct(uint32_t reg, uint32_t v) { g_cpu.gte_ctrl[reg] = v; }
void h_ctc2_helper(uint32_t reg, uint32_t v) { gte_write_ctrl(&g_cpu, (uint8_t)reg, v); }
void h_mtc2(uint32_t reg, uint32_t v) { gte_write_data(&g_cpu, (uint8_t)reg, v); }
void h_mtc2_direct(uint32_t reg, uint32_t v) { g_cpu.gte_data[reg] = v; }
uint32_t h_mfc2_direct(uint32_t reg) { return g_cpu.gte_data[reg]; }
uint32_t h_mfc2_helper(uint32_t reg) { return gte_read_data(&g_cpu, (uint8_t)reg); }
void h_cop2(uint32_t cmd) { gte_execute(&g_cpu, cmd); }
}
'''


def build_real_gte(tmp):
    """gte.cpp of the runtime (the real MVMVA, gte_write_data / gte_write_ctrl / gte_execute) as a shared library, with the
    PGXP engine stubbed out as off. None when there is no C++ compiler or the build fails."""
    cxx = shutil.which("c++") or shutil.which("g++") or shutil.which("clang++")
    src = os.path.join(REPO, "psxrecomp", "runtime", "src", "gte.cpp")
    if not cxx or not os.path.exists(src):
        return None
    inc = os.path.join(REPO, "psxrecomp", "runtime", "include")
    try:
        with open(os.path.join(tmp, "stubs.c"), "w") as fh:
            fh.write(REAL_GTE_STUBS)
        with open(os.path.join(tmp, "harness.cpp"), "w") as fh:
            fh.write(REAL_GTE_HARNESS)
        objs = []
        for name, args in (("gte.o", [cxx, "-std=c++17", "-O1", "-I" + inc, "-c", src]),
                           ("harness.o", [cxx, "-std=c++17", "-O1", "-I" + inc, "-c", os.path.join(tmp, "harness.cpp")]),
                           ("stubs.o", [CC, "-c", os.path.join(tmp, "stubs.c")])):
            subprocess.check_call(args + ["-o", os.path.join(tmp, name)], stderr=subprocess.DEVNULL)
            objs.append(os.path.join(tmp, name))
        lib = os.path.join(tmp, "real_gte.so")
        subprocess.check_call([cxx, "-shared", "-o", lib] + objs, stderr=subprocess.DEVNULL)
        return ctypes.CDLL(lib)
    except (subprocess.CalledProcessError, OSError):
        return None


def run_real_gte(lib, gte, ops):
    """Run `ops` ((kind, reg, value) tuples) on the real runtime from the state of `gte`: returns (data words, control words, mfc2 values)."""
    u32 = ctypes.c_uint32
    arr = u32 * 32
    d, c = arr(*gte.d), arr(*gte.c)
    lib.h_mfc2_direct.restype = u32
    lib.h_mfc2_helper.restype = u32
    lib.h_set(d, c, 0x80012344)
    out = []
    for op in ops:
        k = op[0]
        if k == 'ctc2d': lib.h_ctc2_direct(op[1], op[2])
        elif k == 'ctc2h': lib.h_ctc2_helper(op[1], op[2])
        elif k == 'mtc2': lib.h_mtc2(op[1], op[2])
        elif k == 'mtc2d': lib.h_mtc2_direct(op[1], op[2])
        elif k == 'cop2': lib.h_cop2(op[1])
        elif k in ('mfc2d', 'swc2'): out.append(lib.h_mfc2_direct(op[1]))
        elif k == 'mfc2h': out.append(lib.h_mfc2_helper(op[1]))
    lib.h_get(d, c)
    return list(d), list(c), out


def model_run(gte, ops):
    """The same ops on the model: ctc2 / mtc2 / mfc2 as the recompiled code issues them, cop2 as gte_execute."""
    out = []
    for op in ops:
        k = op[0]
        if k in ('ctc2d', 'ctc2h'): gte.ctc2(op[1], op[2])
        elif k in ('mtc2', 'mtc2d'): gte.mtc2(op[1], op[2])
        elif k == 'cop2': gte.cop2(op[2] if len(op) > 2 else op[1])
        elif k in ('mfc2d', 'mfc2h'): out.append(gte.mfc2(op[1]))
        elif k == 'swc2': out.append(gte.swc2(op[1]))
    return gte.d, gte.c, out


@unittest.skipUnless(CC, "no C compiler")
@unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
class DecompBatch11(_OriginalVsC, unittest.TestCase):
    """Batch 11: MatrixApply (the GTE) and what is built on it, the rotation matrices, the sound pan, the camera blend slots, the
    attack areas, two tweens and the sprite quad. Same comparison as batch 10 (v0 and every byte of RAM against the original
    instructions, callees included, plus now all 64 GTE words: the interpreter models the GTE with `Gte`, written from the
    runtime source and the spec, and checked here against the formula and against the real gte.cpp) and the same coverage check.
    A function that declines is checked on both sides: the C wrote nothing (memory, GTE words), and the original really reaches
    what the C refuses (FixMul with a first argument of 6021, a break / divide by zero, an add / addi that overflows), or the
    PGXP engine is on (the C then never issues a GTE instruction). The tests that follow the first one fill every GTE word with
    noise before the call: what the function does not touch must stay, what it touches must end as in the original."""

    c = DecompBatch5.c
    fill = DecompBatch8.fill
    clock_world = DecompBatch9.clock_world
    spy_on_fixmul = DecompBatch7.spy_on_fixmul
    FIXMUL_SPY = DecompBatch7.FIXMUL_SPY
    SPY_FLAG = DecompBatch7.SPY_FLAG
    AREA = 0x80140000
    ARGS = 0x801F0010                                  # the caller's stack arguments: sp + 16 of the interpreter's stack
    RACER11 = [0x80130000 + 0x400 * i for i in range(8)]
    LIMIT = 120000
    H16 = (0, 1, -1, 2, 0x7FFF, -0x8000, -0x7FFF, 4096, -4096, 2048, 6021, 0x4000, -0x4000, 100, -100)

    def noise(self, ram):
        """Every GTE word random (some of them edge values): the derived words are inconsistent on purpose."""
        rng = self.rng
        for i in range(32):
            for words in (ram.gx.d, ram.gx.c):
                words[i] = rng.choice([rng.getrandbits(32), rng.getrandbits(32), rng.getrandbits(32), 0, 0xFFFFFFFF, 0x8000,
                                       0xFFFF8000, rng.getrandbits(16), rng.getrandbits(16) << 16])

    def r16(self):
        return self.rng.choice(self.H16 + (self.rng.getrandbits(16), self.rng.getrandbits(16), self.rng.randrange(-300, 300))) & 0xFFFF

    def v32(self):
        rng = self.rng
        return rng.choice([0, 1, -1, 4096, -4096, 0x7FFF, 0x8000, -0x8000, 0x7FFFFFFF, 0x80000000, 0x3FFFFFFF, -0x40000000,
                           0x40000000, 0x1000000, rng.getrandbits(32), rng.getrandbits(32), rng.getrandbits(20),
                           -rng.getrandbits(20), rng.randrange(-5000, 5000), rng.getrandbits(31)]) & 0xFFFFFFFF

    def check11(self, ram, entry, args, name, tag, cargs=None, stack=(), pgxp_ok=False):
        """C function `name(g, *cargs, &out)` -> 1 (out = v0) or 0 (declined). Returns v0, or None when declined. `stack`: the
        words of the caller's stack arguments (placed at sp + 16 for the original; `cargs` carries them for the C)."""
        cargs = args if cargs is None else cargs
        for i, w in enumerate(stack):
            ram.wr(self.ARGS + 4 * i, 4, w)
        probe = ram.copy()
        out = ctypes.c_uint32(0xDEAD)
        took = self.c(name)(ctypes.byref(probe.guest()), *cargs, ctypes.byref(out))
        self.last_probe = probe
        spied = ram.copy()
        self.spy_on_fixmul(spied)
        gave_up = None
        try:
            run_mips(spied, entry, args, limit=self.LIMIT, trap=True)
        except AssertionError as e:
            gave_up = str(e)
        hit6021 = spied.rd(self.SPY_FLAG, 4) != 0
        if not took:
            self.assertEqual(probe.m == ram.m, True, "declined but wrote %s" % [hex(a) for a in args])
            self.assertEqual((probe.gx.d, probe.gx.c), (ram.gx.d, ram.gx.c), "declined but changed the GTE")
            self.assertTrue(hit6021 or gave_up is not None or (pgxp_ok and (ram.pgxp or ram.ws)),
                            "declined where the original runs through: %s" % [hex(a) for a in args])
            return None
        self.assertFalse(ram.pgxp, "took a GTE path while PGXP is on")
        self.assertFalse(hit6021, "must decline when the original passes 6021 to FixMul: %s" % [hex(a) for a in args])
        self.assertIsNone(gave_up, "took a case the original cannot run (%s): %s" % (gave_up, [hex(a) for a in args]))
        got = ctypes.c_uint32(0)

        def call(g):
            self.assertEqual(self.c(name)(ctypes.byref(g), *cargs, ctypes.byref(got)), 1)
            return got.value
        return self.check(ram, entry, args, call, tag=tag)

    # ---- the GTE model: the formula of the spec, and the real runtime ----

    def test_gte_model_formula(self):
        """MVMVA of the model against the closed form of the spec where no partial sum leaves 44 bits: MAC = (T * 4096 + M * V)
        >> sf as a 32-bit word, IR = MAC clamped to -32768..32767 (0..32767 with lm), FLAG bit (24 - row) for an IR that was
        clamped and bit 31 as its summary; then the edges by hand."""
        rng = self.rng
        seen = set()
        for k in range(8000):
            g = Gte()
            mx, vv, tv = rng.choice([0, 1, 2]), rng.choice([0, 1, 2, 3]), rng.choice([0, 1, 3])
            sf, lm = rng.getrandbits(1), rng.getrandbits(1)
            base = (0, 8, 16)[mx]
            m = [[_h16(self.r16()) for _ in range(3)] for _ in range(3)]
            flat = [x for row in m for x in row] + [0]
            for kk in range(4):
                g.c[base + kk] = (flat[2 * kk] & 0xFFFF) | ((flat[2 * kk + 1] & 0xFFFF) << 16)
            g.c[base + 4] = m[2][2] & 0xFFFFFFFF
            v = [_h16(self.r16()) for _ in range(3)]
            if vv < 3:
                g.d[2 * vv] = (v[0] & 0xFFFF) | ((v[1] & 0xFFFF) << 16)
                g.d[2 * vv + 1] = v[2] & 0xFFFFFFFF
            else:
                for i in range(3):
                    g.d[9 + i] = v[i] & 0xFFFFFFFF
            tr = [rng.choice([0, 1, -1, 5000, -5000, 1 << 20, -(1 << 20), rng.randrange(-(1 << 24), 1 << 24)]) for _ in range(3)]
            reg = {0: 5, 1: 13}.get(tv)
            if reg:
                for i in range(3):
                    g.c[reg + i] = tr[i] & 0xFFFFFFFF
            t = [x * 4096 for x in tr] if reg else [0, 0, 0]
            g.cop2(0x12 | (sf << 19) | (lm << 10) | (mx << 17) | (vv << 15) | (tv << 13))
            flag = 0
            for r in range(3):
                total = t[r] + m[r][0] * v[0] + m[r][1] * v[1] + m[r][2] * v[2]
                self.assertTrue(-(1 << 43) <= total < (1 << 43))
                mac = _w32(total >> (12 * sf))
                ir = max(0 if lm else -0x8000, min(0x7FFF, mac))
                self.assertEqual(_w32(g.d[25 + r]), mac)
                self.assertEqual(_h16(g.d[9 + r]), ir)
                if ir != mac:
                    flag |= 1 << (24 - r)
                seen.add(("clamped", ir != mac))
            flag |= 0x80000000 if flag & 0x7F87E000 else 0
            self.assertEqual(g.c[31], flag)
        self.assertTrue({("clamped", True), ("clamped", False)} <= seen)
        # edges by hand: a 44-bit overflow, each way, and the 32-bit wrap of MAC before IR is clamped
        def run(matrix, vector, tr, cmd):
            g = Gte()
            h = [x & 0xFFFF for row in matrix for x in row] + [0]
            for kk in range(4):
                g.c[8 + kk] = h[2 * kk] | (h[2 * kk + 1] << 16)
            g.c[12] = h[8]
            for i in range(3):
                g.d[9 + i] = vector[i] & 0xFFFFFFFF
                g.c[13 + i] = tr[i] & 0xFFFFFFFF
            g.cop2(cmd)
            return [_w32(x) for x in g.d[25:28]], [_h16(x) for x in g.d[9:12]], g.c[31]
        def mk(sf, cv, lm=0):
            return 0x12 | (sf << 19) | (lm << 10) | (1 << 17) | (3 << 15) | (cv << 13)      # light matrix, IR vector
        top = [[0x7FFF] * 3, [0] * 3, [0] * 3]
        # BK0 = 0x7FFFFFFF: * 4096 = 2^43 - 4096; the first product pushes it over the top (bit 30), the wrapped sum is
        # -2^43 + 3 * 0x7FFF^2 - 4096 + 4096...: MAC1 = its low 32 bits, then IR1 is clamped (bit 24), the error bit 31
        mac, ir, flag = run(top, [0x7FFF] * 3, [0x7FFFFFFF, 0, 0], mk(0, 1))
        self.assertEqual(flag, 0x80000000 | (1 << 30) | (1 << 24))
        self.assertEqual((mac[0], ir[0], mac[1:], ir[1:]), (_w32(0x7FFFFFFF * 4096 + 3 * 0x7FFF * 0x7FFF - (1 << 44)), -0x8000, [0, 0], [0, 0]))
        # under the bottom: BK0 = -2^31, V = -32768: bit 27; the wrapped sum is positive, IR1 clamps to 32767 (bit 24)
        mac, ir, flag = run(top, [-0x8000] * 3, [-0x80000000, 0, 0], mk(0, 1))
        self.assertEqual(flag, 0x80000000 | (1 << 27) | (1 << 24))
        self.assertEqual((ir[0], mac[0]), (0x7FFF, _w32(-0x80000000 * 4096 - 3 * 0x7FFF * 0x8000 + (1 << 44))))
        # sf = 0 wraps MAC to 32 bits, then IR clamps the wrapped value: 3 * 0x7FFF^2 = 3221028867 -> -1073938429 -> -32768
        mac, ir, flag = run(top, [0x7FFF] * 3, [0, 0, 0], mk(0, 3))
        self.assertEqual((mac[0], ir[0], flag), (3 * 0x7FFF * 0x7FFF - (1 << 32), -0x8000, 0x80000000 | (1 << 24)))
        # sf = 1: the same sum >> 12 fits and is clamped to 32767
        mac, ir, flag = run(top, [0x7FFF] * 3, [0, 0, 0], mk(1, 3))
        self.assertEqual((mac[0], ir[0], flag), ((3 * 0x7FFF * 0x7FFF) >> 12, 0x7FFF, 0x80000000 | (1 << 24)))
        # lm = 0 keeps a negative MAC, lm = 1 clamps it to 0 and flags it
        neg = [[-1, 0, 0], [0] * 3, [0] * 3]
        mac, ir, flag = run(neg, [0x7FFF] * 3, [0, 0, 0], mk(0, 3))
        self.assertEqual((mac[0], ir[0], flag), (-0x7FFF, -0x7FFF, 0))
        mac, ir, flag = run(neg, [0x7FFF] * 3, [0, 0, 0], mk(0, 3, lm=1))
        self.assertEqual((mac[0], ir[0], flag), (-0x7FFF, 0, 0x80000000 | (1 << 24)))

    def test_gte_model_runtime(self):
        """The model against the REAL gte.cpp (compiled with the PGXP engine stubbed out as off): the sequence MatrixApply issues
        on random states and the single MVMVA commands, all 64 words and the mfc2 values."""
        lib = self.real_gte
        if lib is None:
            self.skipTest("no C++ compiler, or gte.cpp did not build")
        rng = self.rng
        bad = []
        for n in range(6000):
            g = Gte()
            self.noise_gte(g)
            if n % 3 != 2:
                ops = [('ctc2d', 8, self.v32()), ('ctc2d', 9, self.v32()), ('ctc2d', 10, self.v32()), ('ctc2d', 11, self.v32()),
                       ('ctc2h', 12, self.v32()), ('ctc2d', 13, 0), ('ctc2d', 14, 0), ('ctc2d', 15, 0),
                       ('mtc2', 9, self.v32()), ('mtc2', 10, self.v32()), ('mtc2', 11, self.v32()), ('cop2', 0x043E012),
                       ('mfc2d', 25), ('mfc2d', 26), ('mfc2d', 27),
                       ('mtc2', 9, self.v32() & 0x7FFF), ('mtc2', 10, self.v32() & 0x7FFF), ('mtc2', 11, self.v32() & 0x7FFF),
                       ('cop2', 0x04BA012), ('mfc2d', 25), ('mfc2d', 26), ('mfc2d', 27)]
                if n % 3 == 1:
                    ops += [('mtc2', 30, self.v32()), ('mfc2h', 31)]
            else:
                cmd = 0x12 | (rng.getrandbits(1) << 19) | (rng.getrandbits(1) << 10) | (rng.choice([0, 1, 2]) << 17) \
                    | (rng.getrandbits(2) << 15) | (rng.choice([0, 1, 3]) << 13)
                ops = [('mtc2', 9 + rng.randrange(3), self.v32()), ('cop2', cmd), ('mfc2d', 26)]
            want = run_real_gte(lib, g, ops)
            have = model_run(g.copy(), ops)
            if (want[0], want[1], want[2]) != (have[0], have[1], have[2]):
                bad.append(n)
        self.assertEqual(bad[:5], [])

    def noise_gte(self, g):
        rng = self.rng
        for i in range(32):
            for words in (g.d, g.c):
                words[i] = rng.choice([rng.getrandbits(32), rng.getrandbits(32), 0, 0xFFFFFFFF, 0x8000, 0xFFFF8000,
                                       rng.getrandbits(16), rng.getrandbits(16) << 16, 0x7FFFFFFF, 0x80000000])
        for i in (0, 2, 4):                                            # packed s16 pairs: both halves random
            g.d[i] = rng.getrandbits(32)
        for i in (8, 9, 10, 11, 12, 16):
            g.c[i] = rng.getrandbits(32)

    @classmethod
    def setUpClass(cls):
        super().setUpClass()
        cls.gtmp = tempfile.mkdtemp()
        cls.real_gte = build_real_gte(cls.gtmp)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.gtmp, ignore_errors=True)
        super().tearDownClass()

    # ---- MatrixApply ----

    def matrix_world(self, ram, m, v, nonzero=False):
        for i in range(9):
            ram.wr(m + 2 * i, 2, self.r16())
        for i in range(3):
            ram.wr(v + 4 * i, 4, self.v32())

    def test_matrix_apply(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(5000):
            ram = self.base.copy()
            self.noise(ram)
            self.fill(ram, A, 0x400)
            m = A + 0x100 + 4 * rng.randrange(0, 6)
            v = A + 0x200 + 4 * rng.randrange(0, 6)
            self.matrix_world(ram, m, v)
            out = rng.choice([A + 0x300, A + 0x300, v, v + 4, v - 4, m + 4, m + 12, A + 0x304])   # out may overlap what it reads
            got = self.check11(ram, 0x8001A7C0, (out, v, m), 'mmr_matrix_apply', "b11_matrix_apply")
            self.assertEqual(got, out)
            seen.add(out == v)
        self.assertTrue({True, False} <= seen)
        self.assert_all_executed("b11_matrix_apply", 0x8001A7C0)

    def test_matrix_apply_formula(self):
        """Independent of the original: out[i] = (M * v)[i] >> 12 (floor, in 32 bits) wherever the high part of v fits the 16-bit
        IR and the first command does not wrap its 32-bit MAC; v = INT_MIN is the case the split cuts down to 0."""
        rng = self.rng
        A = self.AREA
        checked = 0
        for k in range(6000):
            ram = self.base.copy()
            self.noise(ram)
            m, v, out = A + 0x100, A + 0x200, A + 0x300
            self.matrix_world(ram, m, v)
            mat = [_h16(ram.rd(m + 2 * i, 2)) for i in range(9)]
            vec = [_w32(ram.rd(v + 4 * i, 4)) for i in range(3)]
            hi = [abs(x) >> 15 for x in vec]
            if any(h > 0x7FFF for h in hi) or any(abs(sum(mat[3 * r + c] * hi[c] * (1 if vec[c] >= 0 else -1) for c in range(3))) >= (1 << 31) for r in range(3)):
                continue
            g = ram.guest()
            o = ctypes.c_uint32(0)
            self.assertEqual(self.c('mmr_matrix_apply')(ctypes.byref(g), out, v, m, ctypes.byref(o)), 1)
            for r in range(3):
                want = (sum(mat[3 * r + c] * vec[c] for c in range(3)) >> 12) & 0xFFFFFFFF
                self.assertEqual(ram.rd(out + 4 * r, 4), want, (mat, vec, r))
            checked += 1
        self.assertGreater(checked, 1000)
        # the case the formula does not cover: |v| >= 2^30 loses its high part to the 16-bit IR (INT_MIN: +65536 -> 0)
        ram = self.base.copy()
        m, v, out = A + 0x100, A + 0x200, A + 0x300
        for i in range(9):
            ram.wr(m + 2 * i, 2, 4096 if i in (0, 4, 8) else 0)
        for i, x in enumerate((0x80000000, 0x40000000, 5)):
            ram.wr(v + 4 * i, 4, x)
        g = ram.guest()
        o = ctypes.c_uint32(0)
        self.c('mmr_matrix_apply')(ctypes.byref(g), out, v, m, ctypes.byref(o))
        self.assertEqual([ram.rd(out + 4 * i, 4) for i in range(3)], [0, 0xC0000000, 5])

    # ---- RacerSidePoints, RacerStickHeadingBuild ----

    def test_racer_side_points(self):
        rng = self.rng
        racer = self.RACER11[0]
        seen = set()
        for k in range(4000):
            ram = self.base.copy()
            self.noise(ram)
            self.fill(ram, racer, 0x400)
            ram.wr(racer + 0x13E, 2, rng.choice([0, 1, 512, 1023, 1024, 1025, 2048, 3071, 3072, 4095, 4096, 0x7FFF, 0x8000, 0xFFFF,
                                                  rng.getrandbits(16), rng.getrandbits(16), rng.randrange(0, 4096)]))
            for off in (0x184, 0x188, 0x18C):
                ram.wr(racer + off, 4, rng.choice([0, 1, 31, 32, -1, -31, -32, -33, rng.randrange(-100000, 100000), self.v32()]) & 0xFFFFFFFF)
            for off in (0x3D8, 0x3DC, 0x3E0, 0x3E4, 0x3E8, 0x3EC):      # overwritten first
                ram.wr(racer + off, 4, rng.getrandbits(32))
            got = self.check11(ram, 0x8009234C, (racer,), 'mmr_racer_side_points', "b11_side_points")
            seen.add(got is not None)
        self.assertEqual(seen, {True})
        self.assert_all_executed("b11_side_points", 0x8009234C)

    def stick_world(self, ram, racer):
        rng = self.rng
        self.fill(ram, racer, 0x400)
        pad = rng.choice([0, 1, 2, 3, 7, 0xFFFF, rng.getrandbits(16)]) if rng.random() < 0.3 else rng.randrange(0, 8)
        ram.wr(racer + 0x336, 2, pad)
        for action in (5, 6):
            off = (action + 21 * pad) & 0xFFFFFFFF
            ram.wr(0x800763C8 + off, 1, rng.choice([0, 0, 1, 0x7F, 0x80, 0xFF, 0xC0, 0x40, rng.getrandbits(8), rng.getrandbits(8)]))
            ram.wr(0x80076308 + off, 1, rng.getrandbits(8))
        cam = 0x800702C0
        for off in (0, 2, 6, 8):
            ram.wr(cam + off, 2, rng.choice([0, 1, 4096, 0xF000, 0x7FFF, 0x8000, 2048, 0xFFFF, rng.getrandbits(16), rng.randrange(-4096, 4096) & 0xFFFF]))
        if rng.random() < 0.1:
            ram.wr(cam, 4, 0)
        if rng.random() < 0.1:
            ram.wr(cam + 6, 4, 0)
        if rng.random() < 0.15:     # a stick of +-32 (length 0 by VecLength) and camera pairs the VecDiv scales up (90, 90 -> rows of 4096, 4096)
            for off in (0, 2, 6, 8):
                ram.wr(cam + off, 2, rng.choice([90, 90, 0xFFA6, 100, 127, 64, 91, 0xFF9C]))
            for action in (5, 6):
                ram.wr(0x800763C8 + ((action + 21 * pad) & 0xFFFFFFFF), 1, rng.choice([1, 0xFF, 1, 0xFF, 0, 2]))
        ram.wr(0x80065A0C + 48 * pad + 0x3C, 4, rng.choice([2, 2, 0, 1, 3, rng.getrandbits(32)]))
        ram.wr(racer + 0x13E, 2, rng.getrandbits(16))

    def test_racer_stick_heading_build(self):
        rng = self.rng
        racer = self.RACER11[1]
        seen = set()
        undone = 0
        for k in range(9000):
            ram = self.base.copy()
            self.noise(ram)
            self.stick_world(ram, racer)
            got = self.check11(ram, 0x800366BC, (racer,), 'mmr_racer_stick_heading_build', "b11_stick_heading")
            undone += got is None and self.last_probe.hook_calls > 0
            seen.add("declined" if got is None else ("neg" if got >= 0x80000000 and got & 0xFFFF == 0 else ("2" if got == 2 else "heading")))
        self.assertTrue({"declined", "2", "heading"} <= seen, seen)
        self.assertGreater(undone, 50, "no decline after the GTE instructions: gte_undo was not exercised")
        self.assert_all_executed("b11_stick_heading", 0x800366BC)

    # ---- MatrixInverse, RotMatrixYXZ, NodeSetPose, NodeSetPoseBytes ----

    def inverse_world(self, ram, m, out):
        rng = self.rng
        kind = rng.choice(["rot", "rot", "random", "random", "singular", "zero", "identity", "6021"])
        if kind == "zero":
            halves = [0] * 9
        elif kind == "identity":
            halves = [4096, 0, 0, 0, 4096, 0, 0, 0, 4096]
        elif kind == "singular":
            row = [self.r16() for _ in range(3)]
            halves = row + row + [x // 2 & 0xFFFF for x in row]
            if rng.random() < 0.5:
                halves = [0] * 3 + [self.r16() for _ in range(6)]
        elif kind == "rot":
            halves = [rng.randrange(-4096, 4097) & 0xFFFF for _ in range(9)]
        elif kind == "6021":
            halves = [rng.randrange(-4096, 4097) & 0xFFFF for _ in range(9)]
            halves[rng.randrange(9)] = 6021
        else:
            halves = [self.r16() for _ in range(9)]
        for i, h in enumerate(halves):
            ram.wr(m + 2 * i, 2, h)
        for off in (20, 24, 28):
            ram.wr(m + off, 4, self.v32())
        return kind

    def test_matrix_inverse(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(9000):
            ram = self.base.copy()
            self.noise(ram)
            self.fill(ram, A, 0x400)
            m = A + 0x100 + 4 * rng.randrange(0, 3)
            out = rng.choice([A + 0x200, A + 0x200, A + 0x204, m, m + 4, m + 12, A + 0x100 + 0x20])
            kind = self.inverse_world(ram, m, out)
            got = self.check11(ram, 0x800491B8, (out, m), 'mmr_matrix_inverse', "b11_matrix_inverse")
            seen.add((kind, got is None, got == out))
        for kind in ("rot", "random", "singular", "zero", "identity"):
            self.assertTrue(any(s[0] == kind and not s[1] for s in seen), kind)
        self.assertTrue(any(s[1] for s in seen))
        self.assertTrue(any(s[2] for s in seen), "no zero determinant")
        self.assert_all_executed("b11_matrix_inverse", 0x800491B8)

    def test_rot_matrix_and_node_pose(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(5000):
            ram = self.base.copy()
            out = A + 0x200 + 2 * rng.randrange(0, 4)
            args = (out, self.v32() & 0xFFFF if rng.random() < 0.5 else rng.getrandbits(32), rng.choice([0, 1024, 2048, 4095, 4096, 0x7FFF, 0x8000, 0xFFFF, rng.getrandbits(32)]),
                    rng.choice([0, 3072, 0xFFFF, 0x10000, rng.getrandbits(32), rng.randrange(0, 4096)]))
            self.fill(ram, A, 0x100)
            got = self.check11(ram, 0x80048FAC, args, 'mmr_rot_matrix_yxz', "b11_rot_matrix")
            seen.add(got is None)
        self.assertEqual(seen, {False})
        self.assert_all_executed("b11_rot_matrix", 0x80048FAC)
        for entry, name, tag in ((0x80026D94, 'mmr_node_set_pose', "b11_node_set_pose"), (0x80026D24, 'mmr_node_set_pose_bytes', "b11_node_set_pose_bytes")):
            for k in range(4000):
                ram = self.base.copy()
                self.fill(ram, A, 0x400)
                key = A + 0x100 + 2 * rng.randrange(0, 4)
                mat = rng.choice([A + 0x200, A + 0x200, A + 0x204, key - 20, key - 4, key - 24, key + 4, key - 2, key - 8, key - 28])
                mat &= ~3
                got = self.check11(ram, entry, (key, mat), name, tag)
                self.assertIsNotNone(got)
            self.assert_all_executed(tag, entry)

    # ---- SoundDistancePan, CameraBlendSlotStep ----

    def pan_world(self, ram, vec):
        rng = self.rng
        scale = rng.choice([100, 1500, 2100, 3000, 5000, 8000, 8200, 9000, 30000, 0x4000])
        comp = []
        for k in range(3):
            x = rng.randrange(-scale, scale)
            if rng.random() < 0.05:
                x = rng.choice([0, 1, -1, 6021, -6021, 2048, -2048])
            if rng.random() < 0.02:
                x = self.v32()
            comp.append(x & 0xFFFFFFFF)
            ram.wr(vec + 4 * k, 4, comp[k])
        if rng.random() < 0.05:                                       # vec[0] = 0: atan2 from the z axis
            ram.wr(vec, 4, 0)
        ram.wr(0x80078EF2, 1, rng.choice([0, 1, 1, 1, 2, 0xFF]))
        return comp

    def test_sound_distance_pan(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(12000):
            ram = self.base.copy()
            self.noise(ram)
            self.fill(ram, A, 0x40)
            vec, left, right = A + 0x100, A + 0x200, A + 0x202
            if rng.random() < 0.1:
                right = left
            self.pan_world(ram, vec)
            volume = rng.choice([0, 1, -1, 16383, 0x4000, 0x7FFF, 0x8000, 0xFFFF, rng.getrandbits(16), rng.getrandbits(32), rng.randrange(0, 20000)]) & 0xFFFFFFFF
            got = self.check11(ram, 0x8004521C, (volume, vec, left, right), 'mmr_sound_distance_pan', "b11_sound_pan")
            sz = ram.rd(0x80078EF2, 1)
            seen.add("declined" if got is None else ("far" if got == 0 and ram.rd(left, 2) == 0 and ram.rd(right, 2) == 0 else ("mono" if sz == 0 else "stereo")))
        self.assertTrue({"declined", "far", "mono", "stereo"} <= seen, seen)
        self.assert_all_executed("b11_sound_pan", 0x8004521C)

    def blend_world(self, ram, slot):
        rng = self.rng
        now = rng.choice([0, 100, 5000, 100000, 0x7FFFFF00, -100 & 0xFFFFFFFF, rng.getrandbits(31), rng.randrange(0, 20000)])
        ram.wr(0x80070098, 4, rng.choice([16, 17, 33, 50, 0, 1000, rng.randrange(0, 200), rng.getrandbits(32)]))
        ram.wr(0x8006FFB1, 1, rng.choice([0, 0, 0, 0, 1, 255]))
        vals = {}
        vals[0] = rng.choice([0, 100, -100, 4096, -4096, 6021, rng.randrange(-30000, 30000), self.v32()]) & 0xFFFFFFFF
        vals[4] = rng.choice([0, 100, -100, 4096, -4096, 6021, 12345, rng.randrange(-30000, 30000), self.v32()]) & 0xFFFFFFFF
        vals[8] = rng.choice([0, 16000, rng.randrange(-100000, 100000), self.v32()]) & 0xFFFFFFFF
        vals[12] = rng.choice([vals[8] + 0x1000, vals[8] + 17, vals[8] - 5000, vals[8], vals[8] + 1 - 0x80000000 * 0, rng.randrange(-100000, 100000), self.v32(), (vals[8] + 0x40000000)]) & 0xFFFFFFFF
        vals[16] = rng.getrandbits(32)
        vals[20] = (now + rng.choice([-5000, -100, -1, 0, 1, 100, 5000, 0x40000000])) & 0xFFFFFFFF
        vals[24] = rng.choice([0, 0, (now + rng.choice([-5, 1, 2, 100, 5000, 50000])) & 0xFFFFFFFF, (now + 3000) & 0xFFFFFFFF, rng.getrandbits(32)])
        if rng.random() < 0.2:
            vals[20] = vals[24]
        for off, x in vals.items():
            ram.wr(slot + off, 4, x)
        return now

    def test_camera_blend_slot_step(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(14000):
            ram = self.base.copy()
            self.noise(ram)
            slot = A + 0x100
            now = self.blend_world(ram, slot)
            got = self.check11(ram, 0x80021C30, (slot, now), 'mmr_camera_blend_slot_step', "b11_camera_blend")
            seen.add("declined" if got is None else ("snap" if ram.rd(slot + 24, 4) == 0 and ram.rd(slot + 8, 4) == ram.rd(slot + 12, 4) and got & 15 == 0 else "step"))
        self.assertTrue({"declined", "snap", "step"} <= seen, seen)
        self.assert_all_executed("b11_camera_blend", 0x80021C30)

    # ---- AttackAreaHasTargets, AttackVariantHasTargets ----

    def attack_world(self, ram, racer, others):
        rng = self.rng
        self.fill(ram, racer, 0x400)
        n = len(others)
        ram.wr(0x80065A10, 4, (ram.rd(0x80065A10, 4) & ~(0xF << 9)) | (rng.choice([n, n, n, 0, 15, 1, rng.randrange(0, 16)]) << 9))
        table = [racer] + others
        rng.shuffle(table)
        for i in range(16):
            ram.wr(0x800682C8 + 4 * i, 4, table[i] if i < len(table) else rng.choice([0, racer, rng.getrandbits(32) | 0x80000000 & 0x801FFFFF]))
        ram.wr(racer + 0x198, 4, rng.randrange(-5000, 5000) & 0xFFFFFFFF)
        for off in (0x190, 0x194):
            ram.wr(racer + off, 4, rng.randrange(-5000, 5000) & 0xFFFFFFFF)
        ram.wr(racer + 0x13E, 2, rng.choice([0, 1024, 2048, 3072, 4095, 0xFFFF, rng.getrandbits(16)]))
        ram.wr(racer + 0x2A0, 4, rng.choice([0, 0x08000000, 0xFFFFFFFF, rng.getrandbits(32)]))
        for i in range(16):
            ram.wr(racer + 0x338 + 4 * i, 4, rng.choice([0, 100, 5000, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, rng.randrange(0, 10000)]))
        for o in others:
            self.fill(ram, o, 0x400)
            ram.wr(o + 0x31C, 4, rng.getrandbits(32) | (1 << 20 if rng.random() < 0.85 else 0) & ~0)
            if rng.random() < 0.1:
                ram.wr(o + 0x31C, 4, ram.rd(o + 0x31C, 4) & ~(1 << 20))
            ram.wr(o + 0x198, 4, (_w32(ram.rd(racer + 0x198, 4)) + rng.choice([0, 50, -50, 200, -200, 1000, -1000, rng.randrange(-300, 300)])) & 0xFFFFFFFF)
            for off in (0x190, 0x194):
                ram.wr(o + off, 4, (_w32(ram.rd(racer + off, 4)) + rng.choice([0, 100, -100, 3000, -3000, rng.randrange(-4000, 4000), 0x80000000])) & 0xFFFFFFFF)

    def test_attack_area_has_targets(self):
        rng = self.rng
        racer = self.RACER11[2]
        others = [self.RACER11[3], self.RACER11[4], self.RACER11[5]]
        seen = set()
        for k in range(12000):
            ram = self.base.copy()
            self.attack_world(ram, racer, others[:rng.choice([0, 1, 2, 3, 3])])
            args = (racer, rng.choice([0, 100, 5000, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, rng.randrange(0, 20000), 100000, 0xFFFFE000]),
                    rng.choice([0, 100, 500, 2000, 0x7FFFFFFF, 0x80000000, rng.getrandbits(32), rng.randrange(0, 3000)]),
                    rng.choice([0, 100, 500, 1024, 2048, 4096, 0x7FFF, 0x8000, 0xFFFF, rng.getrandbits(16), rng.getrandbits(32), 0xFFFFF800]))
            mode = rng.choice([1, 2, 3, 0, 4, 5, rng.getrandbits(32), 0x100000001 & 0xFFFFFFFF, 0xFFFFFFFF])
            got = self.check11(ram, 0x800B4C54, args, 'mmr_attack_area_has_targets', "b11_attack_area", cargs=args + (mode,),
                               stack=(mode,))
            seen.add(("declined",) if got is None else (got, mode if mode < 4 else "other"))
        self.assertTrue({("declined",), (0, 1), (1, 1), (0, 2), (1, 2), (0, 3), (1, 3), (0, "other")} <= seen, seen)
        self.assert_all_executed("b11_attack_area", 0x800B4C54)

    def test_attack_variant_has_targets(self):
        rng = self.rng
        racer = self.RACER11[2]
        others = [self.RACER11[3], self.RACER11[4]]
        seen = set()
        for k in range(8000):
            ram = self.base.copy()
            self.attack_world(ram, racer, others[:rng.choice([0, 1, 2, 2])])
            ram.wr(racer + 0x334, 1, rng.choice([0, 1, 2, 7, 255, rng.getrandbits(8)]))
            level, variant = rng.choice([1, 2, 3, 0, 256, 257, rng.getrandbits(32)]), rng.choice([0, 1, 2, 3, 255, 256, rng.getrandbits(32)])
            rec = 0x800BF170 + 176 * ram.rd(racer + 0x334, 1) + 88 * (variant & 0xFF) + 20 * ((level - 1) & 0xFF)
            ram.wr(rec + 16, 4, rng.choice([0, 0, 1, 0x10, 0x1F, rng.getrandbits(32)]))
            ram.wr(rec, 4, rng.choice([0x18, 0x10, 0x08, 0, 0x1F, 0x07, rng.getrandbits(32)]))
            for off, choices in ((4, [0, 100, 5000, 0x7FFF, 0x8000, 0xFFFF, rng.randrange(0, 20000)]), (6, [0, 500, 2000, 0x8000, rng.getrandbits(16)]),
                                 (8, [0, 1024, 2048, 4096, 0x7FFF, 0xF800, rng.getrandbits(16)])):
                ram.wr(rec + off, 2, rng.choice(choices))
            got = self.check11(ram, 0x800B4B1C, (racer, level, variant), 'mmr_attack_variant_has_targets', "b11_attack_variant")
            seen.add("declined" if got is None else (got if got in (0xFFFFFFFF,) else "variant"))
        self.assertTrue({"declined", 0xFFFFFFFF, "variant"} <= seen, seen)
        self.assert_all_executed("b11_attack_variant", 0x800B4B1C)

    # ---- TweenStart16, ColorTweenStart ----

    def test_tween_start16(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(5000):
            ram = self.base.copy()
            self.clock_world(ram)
            self.fill(ram, A, 0x100)
            t = A + 0x40 + 4 * rng.randrange(0, 3)
            a1, a2 = rng.choice([0, 1, 0xFFFF, 0x12345, rng.getrandbits(32)]), rng.choice([0, 5, 0xFFFF, 0x8000, rng.getrandbits(32)])
            a3 = rng.choice([0, 30, rng.getrandbits(32)])
            words = [rng.choice([0, 1, 2, 3, 4, 5, 6, 7, 0x10, 0x15, 0xFF, 0x100, 0x102, 0x105, rng.getrandbits(32)]) for _ in range(3)]
            if rng.random() < 0.5:
                words[0] = rng.randrange(0, 8)
            args = (t, a1, a2, a3)
            cargs = (t, a1, a2, a3) + tuple(w & 0xFF for w in words)
            self.check11_u32(ram, 0x8003A7C0, args, 'mmr_tween_start16', "b11_tween_start16", cargs, words)
            seen.add(words[0] & 0xFF if (words[0] & 0xFF) < 8 else "other")
        self.assertEqual(seen >= {0, 1, 2, 3, 4, 5, 6, 7, "other"}, True, seen)
        self.assert_all_executed("b11_tween_start16", 0x8003A7C0)

    def test_color_tween_start(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(5000):
            ram = self.base.copy()
            self.clock_world(ram)
            self.fill(ram, A, 0x100)
            t = A + 0x40 + 4 * rng.randrange(0, 3)
            ptr1, ptr2 = A + 0x80 + rng.randrange(0, 8), rng.choice([A + 0x90 + rng.randrange(0, 8), A + 0x41, t + 10, t + 11, t + 12, t + 14, t - 1])
            if rng.random() < 0.2:
                ptr1 = rng.choice([t + 4, t + 8, t + 9, t + 10, t + 12, t + 13, t - 2])
            a3 = rng.choice([0, 30, rng.getrandbits(32)])
            words = [rng.choice([0, 1, 2, 3, 4, 5, 6, 7, 0x10, 0x15, 0xFF, 0x100, 0x102, 0x105, rng.getrandbits(32)]) for _ in range(3)]
            if rng.random() < 0.5:
                words[0] = rng.randrange(0, 8)
            args = (t, ptr1, ptr2, a3)
            cargs = (t, ptr1, ptr2, a3) + tuple(w & 0xFF for w in words)
            self.check11_u32(ram, 0x8003AA98, args, 'mmr_color_tween_start', "b11_color_tween_start", cargs, words)
            seen.add(words[0] & 0xFF if (words[0] & 0xFF) < 8 else "other")
        self.assertEqual(seen >= {0, 1, 2, 3, 4, 5, 6, 7, "other"}, True, seen)
        self.assert_all_executed("b11_color_tween_start", 0x8003AA98)

    def check11_u32(self, ram, entry, args, name, tag, cargs, stack):
        """A C function that cannot decline and returns v0 (`name(g, *cargs)`), the stack words at sp + 16."""
        for i, w in enumerate(stack):
            ram.wr(self.ARGS + 4 * i, 4, w)
        return self.check(ram, entry, args, lambda g: self.c(name)(ctypes.byref(g), *cargs), tag=tag)

    # ---- SpriteQuadBuild ----

    def quad_world(self, ram, desc, sub, pts, col, ot):
        rng = self.rng
        self.fill(ram, desc, 0x40)
        ram.wr(desc + 20, 4, rng.getrandbits(32))
        ram.wr(desc + 24, 4, rng.getrandbits(32) if rng.random() < 0.5 else rng.choice([0x20100302, 0x00FF00FF, 0x0F0F0F0F, 0xFF00FF00, 0x01010101]))
        if sub:
            ram.wr(sub, 4, rng.choice([rng.getrandbits(32), 0x00040003, 0x0000FFFF, 0xFFFFFFFF, 0x7F80]))
            ram.wr(sub + 4, 4, rng.choice([rng.getrandbits(32), 0x00100010, 0x00010001, 0x0, 0xFF00FF, 0x01010101]))
        for k in range(4):
            ram.wr(pts + 4 * k, 4, rng.getrandbits(32))
        mode = rng.choice([0, 1, 64, 100, 127, 128, 128, 128, 129, 130, 200, 255, rng.randrange(1, 256), rng.randrange(1, 256)])
        ram.wr(col, 4, (mode << 24) | rng.getrandbits(24) if rng.random() < 0.9 else rng.getrandbits(32))
        base = rng.choice([0x80100000, 0x80100100, 0x80120000, 0x7FFFFF00, 0x7FFFFFF0, 0xFFFFF000, 0x80000000, rng.getrandbits(32)])
        ram.wr(0x80079250, 4, base)
        ram.wr(0x80068AFC, 4, rng.choice([0x80150000, 0x80150100, 0x80160000, 0x7FFFFFD8, 0x7FFFFFD7, 0x7FFFFF98, 0x7FFFFF9F, rng.getrandbits(32), 0x80170000]))
        ram.wr(0x80068B00, 4, rng.choice([0, 5, 1000, 0x7FFFFFFD, 0x7FFFFFFE, 0x7FFFFFFF, 0xFFFFFFFF, rng.getrandbits(32)]))
        return rng.choice([0, 1, 2, 10, 100, 0x3FF, 0x400, 0x20000000, 0x1FFFFFFF, 0x3FFFFFFF, 0x40000000, 0xFFFFFFFF, 0x80000000, rng.getrandbits(32), rng.randrange(0, 2048)])

    def test_sprite_quad_build(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(12000):
            ram = self.base.copy()
            desc, pts, col = A + 0x100, A + 0x200, A + 0x300
            sub = rng.choice([0, 0, A + 0x400])
            ot = self.quad_world(ram, desc, sub, pts, col, 0)
            if rng.random() < 0.7:                                    # a usable slot: small table, in range
                ot = rng.choice([0, 1, 5, 100, 0x3FF])
                ram.wr(0x80079250, 4, rng.choice([0x80100000, 0x80120000, 0x80130000]))
            if rng.random() < 0.7:
                ram.wr(0x80068AFC, 4, rng.choice([0x80150000, 0x80150100, 0x80160000, 0x80170000]))
            if rng.random() < 0.5:
                ram.wr(0x80068B00, 4, rng.choice([0, 5, 1000]))
            args = (desc, sub, pts, col)
            got = self.check11(ram, 0x80048D48, args, 'mmr_sprite_quad_build', "b11_sprite_quad", cargs=args + (ot,), stack=(ot,))
            mode = ram.rd(col + 3, 1)
            seen.add("declined" if got is None else ("none" if mode == 0 else ("blended" if mode < 128 else ("opaque" if mode == 128 else "more"))) + ("sub" if sub else ""))
        for kind in ("declined", "none", "blended", "opaque", "more", "blendedsub", "opaquesub", "moresub"):
            self.assertIn(kind, seen)
        self.assert_all_executed("b11_sprite_quad", 0x80048D48)

    # ---- ShapePushOut kind 2 with a matrix (batch 10 declined it), RacerObjectPushes with a late decline, PGXP on ----

    SHAPE = DecompBatch10.SHAPE
    KINDS = DecompBatch10.KINDS
    shape_world = DecompBatch10.shape_world
    rnd32 = _OriginalVsC.rnd32

    def matrix_shape(self, ram):
        """A kind 2 shape with the matrix flag and a matrix pointer at word +0x2C."""
        rng = self.rng
        shape, pos, div = self.shape_world(ram, 2)
        mp = self.AREA + 0x600 + 4 * rng.randrange(0, 4)
        ram.wr(shape, 4, (ram.rd(shape, 4) & ~0x1800) | 0x1800 | 2)
        ram.wr(shape + 0x2C, 4, mp)
        for i in range(9):
            ram.wr(mp + 2 * i, 2, self.r16())
        for i in range(3):
            ram.wr(shape + 16 + 4 * i, 4, self.v32())
        ram.wr(self.AREA + 0x700, 4, rng.getrandbits(32))
        return shape, pos, div

    def test_shape_push_out_matrix(self):
        rng = self.rng
        seen = set()
        out = self.AREA + 0x300
        for k in range(5000):
            ram = self.base.copy()
            self.noise(ram)
            shape, pos, div = self.matrix_shape(ram)
            if rng.random() < 0.1:
                div = 0
            o = rng.choice([out, out, shape + 16, pos, out + 2])
            got = self.check11(ram, 0x80032A10, (shape, pos, div, o), 'mmr_shape_push_out', "b11_shape_matrix")
            seen.add("declined" if got is None else got)
        self.assertEqual(seen, {"declined", 1})
        run = self.covered.get("b11_shape_matrix", set())
        self.assertTrue(set(range(0x80032A8C, 0x80032AF4, 4)) <= run, "the kind-2 matrix transform ran in no case")

    def test_racer_object_pushes_matrix(self):
        """Objects pushing through a kind 2 matrix (GTE), the last one declining (FixMul(6021) or a zero divisor): everything the
        earlier objects wrote (memory, the GTE words) is undone."""
        rng = self.rng
        racer = self.RACER11[6]
        seen = set()
        undone = 0
        for k in range(3000):
            ram = self.base.copy()
            self.noise(ram)
            self.fill(ram, self.AREA, 0x2000)
            self.fill(ram, racer, 0x400)
            n = rng.choice([1, 2, 3, 4])
            objs = [self.AREA + 0x1000 + 0x100 * i for i in range(n)]
            ram.wr(0x80064F5C, 4, objs[0])
            ram.wr(racer + 0x138, 4, rng.choice([4096, 3000, 1, rng.randrange(1, 9000), 0 if rng.random() < 0.1 else 4096]))
            for off in (0x108, 0x10C, 0x110):
                ram.wr(racer + off, 4, rng.randrange(-100000, 100000) & 0xFFFFFFFF)
            for off in (0x190, 0x194, 0x198):
                ram.wr(racer + off, 4, rng.randrange(-1500, 1500) & 0xFFFFFFFF)
            for i, o in enumerate(objs):
                ram.wr(o, 4, objs[i + 1] if i + 1 < n else 0)
                ram.wr(o + 8, 4, 22)
                s = o + 0x4C
                last = i == n - 1
                kind = 2 if not last or rng.random() < 0.3 else rng.choice([0, 5, 7, 11, 12])
                ram.wr(s, 4, kind | 0x1800)
                mp = self.AREA + 0x600 + 0x40 * i
                ram.wr(s + 0x2C, 4, mp)
                for j in range(9):
                    ram.wr(mp + 2 * j, 2, self.r16())
                for j in range(3):
                    ram.wr(s + 16 + 4 * j, 4, self.v32())
                    ram.wr(s + 4 + 4 * j, 4, rng.randrange(-1500, 1500) & 0xFFFFFFFF)
                ram.wr(s + 0x24, 2, rng.choice([100, 1500, 6021]))
                ram.wr(s + 0x26, 2, rng.randrange(1, 3000))
                ram.wr(s + 28, 4, 6021 if last and rng.random() < 0.5 else rng.choice([4096, 100]))
                ram.wr(s + 32, 4, rng.choice([4096, 100]))
            got = self.check11(ram, 0x800B89D0, (racer,), 'mmr_racer_object_pushes', "b11_object_pushes_gte")
            seen.add("declined" if got is None else "ok")
            undone += got is None and self.last_probe.hook_calls > 0
        self.assertEqual(seen, {"declined", "ok"})
        self.assertGreater(undone, 20, "no decline after the GTE instructions: gte_undo was not exercised")

    def test_pgxp_on_declines_every_gte_path(self):
        """With the PGXP engine on (the gte_ok hook says no) no function issues a GTE instruction: it declines before it
        touches anything, except on the paths that never reach one (MatrixInverse of a singular matrix, ShapePushOut without a
        matrix), where it behaves as the original."""
        rng = self.rng
        A = self.AREA
        declined = {}
        for k in range(1200):
            which = rng.choice(["apply", "side", "stick", "inverse", "shape"])
            ram = self.base.copy()
            self.noise(ram)
            self.fill(ram, A, 0x800)
            ram.pgxp = True
            if which == "apply":
                m, v, o = A + 0x100, A + 0x200, A + 0x300
                self.matrix_world(ram, m, v)
                entry, args, name = 0x8001A7C0, (o, v, m), 'mmr_matrix_apply'
            elif which == "side":
                entry, args, name = 0x8009234C, (self.RACER11[0],), 'mmr_racer_side_points'
            elif which == "stick":
                self.stick_world(ram, self.RACER11[1])
                entry, args, name = 0x800366BC, (self.RACER11[1],), 'mmr_racer_stick_heading_build'
            elif which == "inverse":
                m, o = A + 0x100, A + 0x200
                self.inverse_world(ram, m, o)
                entry, args, name = 0x800491B8, (o, m), 'mmr_matrix_inverse'
            else:
                shape, pos, div = self.matrix_shape(ram) if rng.random() < 0.7 else self.shape_world(ram, None)
                entry, args, name = 0x80032A10, (shape, pos, div, A + 0x300), 'mmr_shape_push_out'
            probe = ram.copy()
            out = ctypes.c_uint32(0xDEAD)
            took = self.c(name)(ctypes.byref(probe.guest()), *args, ctypes.byref(out))
            if took:                                                   # a path without a GTE command (Sqrt's mtc2 $30 only, as the original)
                ref = ram.copy()
                want = run_mips(ref, entry, args, limit=self.LIMIT)
                lo, hi = self.STACK
                ref.m[lo:hi] = probe.m[lo:hi]
                self.assertEqual(probe.m == ref.m, True)
                self.assertEqual((probe.gx.d, probe.gx.c), (ref.gx.d, ref.gx.c))
                self.assertEqual(out.value, want)
                self.assertEqual(probe.hook_calls, 0, "issued a GTE instruction through the MatrixApply hooks with PGXP on")
            else:
                self.assertEqual(probe.m == ram.m, True)
                self.assertEqual((probe.gx.d, probe.gx.c), (ram.gx.d, ram.gx.c), "touched the GTE with PGXP on")
            declined[which] = declined.get(which, 0) + (0 if took else 1)
        self.assertTrue(all(declined.get(w, 0) > 0 for w in ("apply", "side", "stick", "inverse", "shape")), declined)

    def test_zz_credits(self):
        """Mean instruction count of each original over the cases above (the `credit` of the table): printed, and sane."""
        for tag, counts in sorted(self.icounts.items()):
            if tag.startswith("b11_"):
                mean = sum(counts) / len(counts)
                self.assertGreater(mean, 3)
                print("CREDIT %s %d (%d cases)" % (tag, round(mean), len(counts)))


@unittest.skipUnless(CC, "no C compiler")
@unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
class DecompBatch12(_OriginalVsC, unittest.TestCase):
    """Batch 12: the GTE matrix product and setters, tweens, animation tracks, model show / hide, a path walker, effect anchors,
    a floor cell lookup, the HUD fade. The same comparison as batch 11 (v0, every byte of RAM and all 64 GTE words against the
    original instructions, callees included) and the same coverage check. The functions that may leave v0 alone are started
    from a v0 marker; a function that declines is checked on both sides (the C wrote nothing and left the GTE as it was; the
    original really reaches what the C refuses, or the PGXP engine is on)."""

    c = DecompBatch5.c
    fill = DecompBatch8.fill
    clock_world = DecompBatch9.clock_world
    noise = DecompBatch11.noise
    r16 = DecompBatch11.r16
    v32 = DecompBatch11.v32
    check11 = DecompBatch11.check11
    check11_u32 = DecompBatch11.check11_u32
    spy_on_fixmul = DecompBatch7.spy_on_fixmul
    FIXMUL_SPY = DecompBatch7.FIXMUL_SPY
    SPY_FLAG = DecompBatch7.SPY_FLAG
    anim_world = DecompBatch9.anim_world
    inst_world = DecompBatch8.inst_world
    node_ptr = DecompBatch8.node_ptr
    inst_ptr = DecompBatch8.inst_ptr
    racer_world = DecompBatch8.racer_world
    PROTECTED = DecompBatch8.PROTECTED
    INST, NODES, TWEEN = DecompBatch8.INST, DecompBatch8.NODES, DecompBatch8.TWEEN
    AREA = 0x80140000
    ARGS = 0x801F0010
    LIMIT = 120000
    H16 = DecompBatch11.H16
    KEEP = 0xCAFE0001


    @classmethod
    def setUpClass(cls):
        super().setUpClass()
        cls.gtmp = tempfile.mkdtemp()
        cls.real_gte = build_real_gte(cls.gtmp)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.gtmp, ignore_errors=True)
        super().tearDownClass()

    # ---- helpers ----

    def check_nov0(self, ram, entry, args, name, tag):
        """C function `name(g, *args)` -> 1 / 0 (declined) that never writes v0: the original run from the KEEP marker must end with
        it. Returns True when the C took the call."""
        probe = ram.copy()
        took = self.c(name)(ctypes.byref(probe.guest()), *args)
        if not took:
            self.assertTrue(ram.pgxp, "declined without PGXP: %s" % [hex(a) for a in args])
            self.assertEqual(probe.m == ram.m, True, "declined but wrote")
            self.assertEqual((probe.gx.d, probe.gx.c), (ram.gx.d, ram.gx.c), "declined but changed the GTE")
            self.assertEqual(probe.hook_calls, 0)
            return False
        self.assertFalse(ram.pgxp, "took a GTE path while PGXP is on")
        self.check(ram, entry, args, lambda g: (self.c(name)(ctypes.byref(g), *args), self.KEEP)[1], tag=tag, v0init=self.KEEP)
        return True

    def check_keep(self, ram, entry, args, name, tag):
        """C function `name(g, *args, &v0)` -> 1 (v0 set) or 0 (the original leaves v0 alone). True when the C wrote v0."""
        got = ctypes.c_uint32(0)
        wrote = []

        def call(g):
            r = self.c(name)(ctypes.byref(g), *args, ctypes.byref(got))
            wrote.append(r)
            return got.value if r else self.KEEP
        self.check(ram, entry, args, call, tag=tag, v0init=self.KEEP)
        return bool(wrote[0])

    def mat_world(self, ram, m, small=False):
        """A guest matrix at m: nine halves (+18 padding) and the translation words +20..+28."""
        rng = self.rng
        if small:
            vals = [rng.choice([0, 0, 4096, -4096, 2048, 1, -1, 0x7FFF, rng.randrange(-300, 300)]) for _ in range(9)]
        else:
            vals = [_h16(self.r16()) for _ in range(9)]
        for i, v in enumerate(vals):
            ram.wr(m + 2 * i, 2, v & 0xFFFF)
        ram.wr(m + 18, 2, rng.getrandbits(16))
        for i in range(3):
            ram.wr(m + 20 + 4 * i, 4, rng.choice([0, 1, 4096, -4096, 0x7FFFFFFF, 0x80000000, rng.randrange(-5000, 5000), self.v32()]) & 0xFFFFFFFF)

    def out_choice(self, a, b, fresh):
        """The destination of a matrix product: usually fresh, else overlapping what the original reads (4 aligned)."""
        rng = self.rng
        return rng.choice([fresh, fresh, fresh, a, a + 4, a - 4, a + 8, a + 12, a + 16, a + 20, a - 20, a - 8, b, b + 4, b - 4, b + 20,
                           a + 24, a - 12, b + 16, a + 4 * rng.randrange(-8, 10)])

    # ---- GteSetMatrix, GteSetProjection ----

    def test_gte_set_matrix_and_projection(self):
        rng = self.rng
        A = self.AREA
        for k in range(4000):
            ram = self.base.copy()
            self.noise(ram)
            self.fill(ram, A, 0x100)
            m = A + 0x40 + 4 * rng.randrange(0, 6)
            self.mat_world(ram, m, small=rng.random() < 0.3)
            ram.pgxp = rng.random() < 0.05
            self.assertEqual(self.check_nov0(ram, 0x8001A8E0, (m,), 'mmr_gte_set_matrix', "b12_gte_set_matrix"), not ram.pgxp)
            x, y, h = self.v32(), self.v32(), self.v32()
            self.assertEqual(self.check_nov0(ram, 0x8001AC00, (x, y, h), 'mmr_gte_set_projection', "b12_gte_set_projection"),
                             not ram.pgxp)
        self.assert_all_executed("b12_gte_set_matrix", 0x8001A8E0)
        self.assert_all_executed("b12_gte_set_projection", 0x8001AC00)

    def test_gte_set_projection_values(self):
        """Independent of the interpreter: H is the sign-extended low half, OFX / OFY are x << 16 / y << 16 (plain stores), the
        halves land in the text image."""
        ram = self.base.copy()
        g = ram.guest()
        self.assertEqual(self.c('mmr_gte_set_projection')(ctypes.byref(g), 0x12345, 0xFFFF8001, 0x18000), 1)
        self.assertEqual(ram.gx.c[26], 0xFFFF8000)
        self.assertEqual(ram.gx.c[24], 0x23450000)
        self.assertEqual(ram.gx.c[25], 0x80010000)
        self.assertEqual((ram.rd(0x8001ABCC, 2), ram.rd(0x8001ABCE, 2)), (0x2345, 0x8001))

    # ---- MatrixMul, MatrixScaleByVec ----

    def test_matrix_mul(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(7000):
            ram = self.base.copy()
            self.noise(ram)
            self.fill(ram, A, 0x400)
            a = A + 0x100 + 4 * rng.randrange(0, 6)
            b = A + 0x200 + 4 * rng.randrange(0, 6)
            small = rng.random() < 0.4
            self.mat_world(ram, a, small)
            self.mat_world(ram, b, small and rng.random() < 0.7)
            out = self.out_choice(a, b, A + 0x300 + 4 * rng.randrange(0, 4))
            ram.pgxp = rng.random() < 0.04
            got = self.check11(ram, 0x8001AA6C, (out, a, b), 'mmr_matrix_mul', "b12_matrix_mul", pgxp_ok=True)
            seen.add(got is not None)
            if got is not None:
                self.assertEqual(got, out + 20)
        self.assertEqual(seen, {True, False})
        self.assert_all_executed("b12_matrix_mul", 0x8001AA6C)

    def test_matrix_mul_formula(self):
        """MatrixMul against the closed form (independent of the GTE model): rotation = B x A with each entry (sum >> 12) cut to 16
        bits, translation = (B x t + 4096 * tb) >> 12 split as MatrixApply does, for matrices whose sums stay in range."""
        rng = self.rng
        A = self.AREA
        checked = 0
        for k in range(3000):
            ram = self.base.copy()
            a, b, out = A + 0x100, A + 0x200, A + 0x300
            ma = [rng.randrange(-4096, 4097) for _ in range(9)]
            mb = [rng.randrange(-4096, 4097) for _ in range(9)]
            ta = [rng.randrange(-3000, 3000) * 16 for _ in range(3)]
            tb = [rng.randrange(-100000, 100000) for _ in range(3)]
            for i in range(9):
                ram.wr(a + 2 * i, 2, ma[i] & 0xFFFF)
                ram.wr(b + 2 * i, 2, mb[i] & 0xFFFF)
            for i in range(3):
                ram.wr(a + 20 + 4 * i, 4, ta[i] & 0xFFFFFFFF)
                ram.wr(b + 20 + 4 * i, 4, tb[i] & 0xFFFFFFFF)
            g = ram.guest()
            v0 = ctypes.c_uint32(0)
            self.assertEqual(self.c('mmr_matrix_mul')(ctypes.byref(g), out, a, b, ctypes.byref(v0)), 1)
            ok = True
            for r in range(3):
                for c in range(3):
                    s = sum(mb[3 * r + i] * ma[3 * i + c] for i in range(3)) >> 12
                    if not -0x8000 <= s < 0x8000:
                        ok = False
                    self.assertEqual(_h16(ram.rd(out + 2 * (3 * r + c), 2)), _h16(s), (ma, mb, r, c))
                t = (sum(mb[3 * r + i] * ta[i] for i in range(3)) >> 12) + tb[r]
                self.assertEqual(ram.rd(out + 20 + 4 * r, 4), t & 0xFFFFFFFF, (ma, mb, ta, tb, r))
            checked += ok
            self.assertEqual(v0.value, out + 20)
        self.assertGreater(checked, 1000)

    def test_matrix_scale_by_vec(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(5000):
            ram = self.base.copy()
            self.noise(ram)
            self.fill(ram, A, 0x400)
            m = A + 0x100 + 4 * rng.randrange(0, 6)
            vec = rng.choice([A + 0x200 + 4 * rng.randrange(0, 6), m + 4 * rng.randrange(-3, 8)])
            self.mat_world(ram, m, rng.random() < 0.4)
            for i in range(3):
                ram.wr(vec + 4 * i, 4, rng.choice([0, 4096, 2048, 0x10000, 0x18000, 0xFFFF8000, rng.getrandbits(32), self.v32()]))
            out = self.out_choice(m, vec, A + 0x300 + 4 * rng.randrange(0, 4))
            if rng.random() < 0.3:
                out = rng.choice([vec, vec + 4, vec - 4, vec + 8, vec - 8, vec + 12])
            ram.pgxp = rng.random() < 0.04
            got = self.check11(ram, 0x8001A9A0, (out, m, vec), 'mmr_matrix_scale_by_vec', "b12_matrix_scale_by_vec", pgxp_ok=True)
            seen.add(got is not None)
        self.assertEqual(seen, {True, False})
        self.assert_all_executed("b12_matrix_scale_by_vec", 0x8001A9A0)

    def test_gte_functions_decline_under_pgxp(self):
        """With the PGXP engine on every function that issues a GTE instruction declines and touches nothing; a null block of
        FloorCellInBlock needs none and still runs."""
        rng = self.rng
        A = self.AREA
        for k in range(400):
            ram = self.base.copy()
            self.noise(ram)
            self.fill(ram, A, 0x400)
            ram.pgxp = True
            for name, args in (('mmr_gte_set_matrix', (A + 0x40,)), ('mmr_gte_set_projection', (1, 2, 3))):
                probe = ram.copy()
                self.assertEqual(self.c(name)(ctypes.byref(probe.guest()), *args), 0)
                self.assertEqual((probe.m == ram.m, probe.gx.d, probe.gx.c, probe.hook_calls), (True, ram.gx.d, ram.gx.c, 0))
            out = ctypes.c_uint32(0)
            for name, args in (('mmr_matrix_mul', (A + 0x300, A + 0x100, A + 0x200)),
                               ('mmr_matrix_scale_by_vec', (A + 0x300, A + 0x100, A + 0x200)),
                               ('mmr_floor_cell_in_block', (A + 0x100, A + 0x200, A + 0x240))):
                probe = ram.copy()
                self.assertEqual(self.c(name)(ctypes.byref(probe.guest()), *args, ctypes.byref(out)), 0)
                self.assertEqual((probe.m == ram.m, probe.gx.d, probe.gx.c, probe.hook_calls), (True, ram.gx.d, ram.gx.c, 0))
            probe = ram.copy()
            self.assertEqual(self.c('mmr_floor_cell_in_block')(ctypes.byref(probe.guest()), 0, A + 0x200, A + 0x240, ctypes.byref(out)), 1)
            self.assertEqual((out.value, probe.hook_calls), (0, 0))

    # ---- tweens ----

    def tween_words(self):
        rng = self.rng
        words = [rng.choice([0, 1, 2, 3, 4, 5, 6, 7, 0x10, 0x15, 0xFF, 0x100, 0x102, 0x105, rng.getrandbits(32)]) for _ in range(3)]
        if rng.random() < 0.5:
            words[0] = rng.randrange(0, 8)
        return words

    def test_tween32_set(self):
        rng = self.rng
        A = self.AREA
        for k in range(3000):
            ram = self.base.copy()
            self.fill(ram, A, 0x100)
            t = A + 0x40 + 4 * rng.randrange(0, 4)
            value = self.v32()
            v = self.check(ram, 0x8003AB60, (t, value), lambda g: self.c('mmr_tween32_set')(ctypes.byref(g), t, value),
                           tag="b12_tween32_set")
            self.assertEqual(v & 0xFF, 0)
        self.assert_all_executed("b12_tween32_set", 0x8003AB60)

    def test_tween32_start(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(5000):
            ram = self.base.copy()
            self.clock_world(ram)
            self.fill(ram, A, 0x100)
            t = A + 0x40 + 4 * rng.randrange(0, 3)
            a1, a2, a3 = self.v32(), self.v32(), rng.choice([0, 30, rng.getrandbits(32)])
            words = self.tween_words()
            args = (t, a1, a2, a3)
            cargs = args + tuple(w & 0xFF for w in words)
            self.check11_u32(ram, 0x8003AB98, args, 'mmr_tween32_start', "b12_tween32_start", cargs, words)
            seen.add(words[0] & 0xFF if (words[0] & 0xFF) < 8 else "other")
        self.assertEqual(seen >= {0, 1, 2, 3, 4, 5, 6, 7, "other"}, True, seen)
        self.assert_all_executed("b12_tween32_start", 0x8003AB98)

    def test_vec16_tween_start(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(6000):
            ram = self.base.copy()
            self.clock_world(ram)
            self.fill(ram, A, 0x100)
            t = A + 0x40 + 4 * rng.randrange(0, 3)
            frm = rng.choice([A + 0x80 + 2 * rng.randrange(0, 8), A + 0x80 + 2 * rng.randrange(0, 8), t + 2 * rng.randrange(-4, 16)])
            to = rng.choice([A + 0x90 + 2 * rng.randrange(0, 8), A + 0x90 + 2 * rng.randrange(0, 8), t + 2 * rng.randrange(-4, 16),
                             frm + 2 * rng.randrange(-3, 4)])
            a3 = rng.choice([0, 30, rng.getrandbits(32)])
            words = self.tween_words()
            args = (t, frm, to, a3)
            cargs = args + tuple(w & 0xFF for w in words)
            self.check11_u32(ram, 0x8003A92C, args, 'mmr_vec16_tween_start', "b12_vec16_tween_start", cargs, words)
            seen.add(words[0] & 0xFF if (words[0] & 0xFF) < 8 else "other")
        self.assertEqual(seen >= {0, 1, 2, 3, 4, 5, 6, 7, "other"}, True, seen)
        self.assert_all_executed("b12_vec16_tween_start", 0x8003A92C)

    # ---- instance scale, animation ----

    def test_instance_set_scale(self):
        rng = self.rng
        for k in range(3000):
            ram = self.base.copy()
            self.inst_world(ram)
            inst = self.inst_ptr()
            if rng.random() < 0.3:                          # the node pointer lands so that its flag half is one of the scale words
                ram.wr(inst + 4, 4, inst + 0x2C - 0x52 + rng.choice([0, 2, 4, 6, 8, 10, 1, 3]))
            x, y, z = self.v32(), self.v32(), self.v32()
            v = self.check(ram, 0x80026910, (inst, x, y, z), lambda g: self.c('mmr_instance_set_scale')(ctypes.byref(g), inst, x, y, z),
                           tag="b12_instance_set_scale")
            self.assertEqual(v, inst)
        self.assert_all_executed("b12_instance_set_scale", 0x80026910)

    def test_anim_set_fps(self):
        rng = self.rng
        A = self.AREA
        for k in range(2000):
            ram = self.base.copy()
            self.fill(ram, A, 0x100)
            inst = A + 0x40 + 4 * rng.randrange(0, 4)
            fps = rng.choice([0, 1, 30, 0x7F, 0x80, 0xFF, 0x1234, self.v32()])
            v = self.check(ram, 0x80025288, (inst, fps), lambda g: self.c('mmr_anim_set_fps')(ctypes.byref(g), inst, fps),
                           tag="b12_anim_set_fps")
            self.assertEqual((v >> 18) & 0x7F, fps & 0x7F)
        self.assert_all_executed("b12_anim_set_fps", 0x80025288)

    def track_world(self, ram):
        """An animator (anim_world) whose track numbers, counts and next-animation words are small, so that every path is met."""
        rng = self.rng
        anim = self.anim_world(ram)
        small = lambda: rng.choice([0, 1, 2, 3, 4, 5, 6, 7, 0xFFFF, 0x8000, rng.getrandbits(16), rng.randrange(0, 4)])
        ram.wr(anim + 0x48, 2, rng.choice([0, 0, 1, 2, 3, 4, small()]))
        ram.wr(anim + 0x4A, 2, small())
        ram.wr(anim + 0x4C, 2, small())
        ram.wr(anim + 0x50, 2, rng.choice([0, 1, 2, 3, 4, 5, 6, 8, 0xFFFF, small()]))
        ram.wr(anim + 0x40, 4, rng.choice([0, 1, 2, 3, 4, 5, 6, 7, 15, 0xFFFFFFFF, rng.randrange(0, 16)]))
        ram.wr(anim + 0x44, 4, rng.choice([0, 1, 2, 3, 4, 5, 6, 7, 15, 0xFFFFFFFF, rng.randrange(0, 16)]))
        return anim

    def test_anim_set_track(self):
        rng = self.rng
        seen = set()
        for k in range(6000):
            ram = self.base.copy()
            anim = self.track_world(ram)
            count = ram.rd(anim + 0x50, 2)
            track = rng.choice([0, 1, 2, 3, 4, 5, 6, 7, count, max(count - 1, 0), count + 1, 0xFFFF, 0x10000, 0x10001, self.v32(),
                                rng.randrange(0, 8)])
            force = rng.choice([0, 0, 1, 0xFF, 0x100, 0x80000000, self.v32()])
            v = self.check(ram, 0x800250EC, (anim, track, force),
                           lambda g: self.c('mmr_anim_set_track')(ctypes.byref(g), anim, track, force), tag="b12_anim_set_track")
            seen.add((v, (ram.rd(ram.rd(anim + 8, 4) + 0x208, 4) & 2) != 0, force & 0xFF != 0))
        self.assertTrue({(0, False, False), (0, True, False), (1, True, False), (1, True, True)} <= seen, seen)
        self.assert_all_executed("b12_anim_set_track", 0x800250EC)

    def test_anim_track_next(self):
        rng = self.rng
        seen = set()
        for k in range(8000):
            ram = self.base.copy()
            anim = self.track_world(ram)
            before = ram.copy()
            v = self.check(ram, 0x80024D38, (anim,), lambda g: self.c('mmr_anim_track_next')(ctypes.byref(g), anim), tag="b12_anim_track_next")
            seen.add((v, (before.rd(anim + 0x4A, 2) + 1) & 0xFFFF < before.rd(anim + 0x50, 2)))
        self.assertTrue({(0, False), (1, True), (1, False)} <= seen, seen)
        self.assert_all_executed("b12_anim_track_next", 0x80024D38)

    # ---- camera preset screen offset ----

    def test_camera_preset_set_screen_offset(self):
        rng = self.rng
        seen = set()
        for k in range(5000):
            ram = self.base.copy()
            self.fill(ram, 0x8006FF00, 0x300)
            preset = rng.choice([0, 1, 2, 3, 4, 5, 0xFFFFFFFF, rng.randrange(0, 6)])
            rec = (0x800700B0 + 36 * preset) & 0xFFFFFFFF
            xy = rng.choice([0x80140000 + 4 * rng.randrange(0, 8), rec + 0x20, rec + 0x1E, rec + 0x1F & ~1, rec + 0x22, rec + 0x24,
                             0x8006FFC8 - 2, 0x8006FFE4 - 2, 0x8006FFC8, 0x8006FFE4])
            ram.wr(0x80140000, 4, self.v32())
            if rng.random() < 0.5:                          # equal first / second halves
                ram.wr(rec + 0x20, 2, ram.rd(xy, 2))
            if rng.random() < 0.5:
                ram.wr(rec + 0x22, 2, ram.rd(xy + 2, 2))
            blend = rng.choice([0, 1, 30, self.v32()])
            v = self.check(ram, 0x800230F4, (preset, blend, xy),
                           lambda g: self.c('mmr_camera_preset_set_screen_offset')(ctypes.byref(g), preset, blend, xy),
                           tag="b12_camera_preset_set_screen_offset")
            seen.add((ram.rd(rec + 0x22, 2) == ram.rd(xy + 2, 2) and v < 0x8000, v >> 15 != 0 and v < 0xFFFF8000))
        self.assert_all_executed("b12_camera_preset_set_screen_offset", 0x800230F4)

    # ---- RacerSetShading, RacerShowModel, RacerHideModel ----

    SH = 0x80150000

    def shading_world(self, ram, length, step=0x80, cycle=None):
        """A racer whose model chain [[[racer+0x2E4]+4]+8] heads a list of `length` nodes linked by +0xC."""
        rng = self.rng
        racer = self.RACER11[0]
        self.fill(ram, racer, 0x400)
        inst, mdl, head = self.SH + 0x100, self.SH + 0x200, self.SH + 0x1000
        ram.wr(racer + 0x2E4, 4, inst)
        ram.wr(inst + 4, 4, mdl)
        ram.wr(mdl + 8, 4, head if length else 0)
        nodes = [head + step * i for i in range(length)]
        for i, n in enumerate(nodes):
            ram.wr(n + 0xC, 4, nodes[i + 1] if i + 1 < length else (cycle if cycle is not None else 0))
            ram.wr(n + 0x6D, 1, rng.getrandbits(8) | 1)        # a non-zero byte to overwrite (and to restore on a decline)
        return racer, nodes

    RACER11 = [0x80130000 + 0x400 * i for i in range(8)]

    def test_racer_set_shading(self):
        rng = self.rng
        seen = set()
        for k in range(2500):
            ram = self.base.copy()
            length = rng.choice([0, 1, 2, 3, 5, 8, 20])
            racer, nodes = self.shading_world(ram, length)
            if rng.random() < 0.4 and length >= 2:         # node 0's shade byte lands on node 1's link word: the store changes the walk
                n0 = nodes[0]
                ram.wr(nodes[0] + 0xC, 4, 0)
                n1 = n0 + 0x6D - 0xC - rng.randrange(0, 4)
                ram.wr(n0 + 0xC, 4, n1)
                ram.wr(n1 + 0xC, 4, rng.choice([nodes[2] if length > 2 else 0, 0, n1 + 0x40]))
                seen.add("overlap")
            if rng.random() < 0.1:
                ram.wr(racer + 0x2E4, 4, rng.choice([0, self.SH + 0x100 + 4]))
            shade = rng.choice([0, 1, 0x7F, 0x80, 0xFF, 0x100, 0x1234, self.v32()])
            probe = ram.copy()
            took = self.c('mmr_racer_set_shading')(ctypes.byref(probe.guest()), racer, shade)
            if not took:                                   # a shade byte that turned a link into a cycle: the original never returns
                self.assertEqual(probe.m == ram.m, True, "declined but left a store behind")
                with self.assertRaises(AssertionError):
                    run_mips(ram.copy(), 0x80039568, (racer, shade), limit=60000)
                seen.add("endless")
                continue
            self.check(ram, 0x80039568, (racer, shade), lambda g: (self.c('mmr_racer_set_shading')(ctypes.byref(g), racer, shade), 0)[1],
                       tag="b12_racer_set_shading", v0init=self.KEEP)
            seen.add(length)
        self.assertTrue({0, 1, 2, 20, "overlap"} <= seen)
        self.assert_all_executed("b12_racer_set_shading", 0x80039568)

    def test_racer_set_shading_endless_list(self):
        """A list that never ends: the original loops forever, the C declines with every store undone. 1024 nodes are done,
        1025 are declined (undone as well)."""
        rng = self.rng
        for cyc_kind in ("self", "back", "late"):
            ram = self.base.copy()
            racer, nodes = self.shading_world(ram, 7, cycle=None)
            last = nodes[-1]
            ram.wr(last + 0xC, 4, {"self": last, "back": nodes[2], "late": nodes[0]}[cyc_kind])
            probe = ram.copy()
            self.assertEqual(self.c('mmr_racer_set_shading')(ctypes.byref(probe.guest()), racer, 0x55), 0)
            self.assertEqual(probe.m == ram.m, True, "declined but left a store behind")
            with self.assertRaises(AssertionError):
                run_mips(ram.copy(), 0x80039568, (racer, 0x55), limit=40000)
        for length, expect in ((1024, 1), (1025, 0), (1030, 0)):
            ram = self.base.copy()
            racer, nodes = self.shading_world(ram, length, step=0x80)
            probe = ram.copy()
            self.assertEqual(self.c('mmr_racer_set_shading')(ctypes.byref(probe.guest()), racer, 0x77), expect)
            if expect:
                self.check(ram, 0x80039568, (racer, 0x77), lambda g: (self.c('mmr_racer_set_shading')(ctypes.byref(g), racer, 0x77), 0)[1],
                           tag="b12_racer_set_shading_long", v0init=self.KEEP)
                self.assertEqual(sum(1 for n in nodes if probe.rd(n + 0x6D, 1) == 0x77), 1024)
            else:
                self.assertEqual(probe.m == ram.m, True, "declined but left a store behind")

    def test_racer_show_hide_model(self):
        rng = self.rng
        seen = set()
        for k in range(3500):
            ram = self.base.copy()
            racer = self.racer_world(ram)
            if rng.random() < 0.1:
                racer = 0
            for name, entry in (('mmr_racer_show_model', 0x80038D50), ('mmr_racer_hide_model', 0x80038D80)):
                wrote = self.check_keep(ram, entry, (racer,), name, "b12_" + name[4:])
                self.assertEqual(wrote, racer != 0)
                seen.add((name, wrote))
        self.assertEqual(len(seen), 4)
        self.assert_all_executed("b12_racer_show_model", 0x80038D50)
        self.assert_all_executed("b12_racer_hide_model", 0x80038D80)

    # ---- PathAdvance ----

    def path_world(self, ram):
        """A path walker state (+0 position, +4 direction, +8 previous position, +12 path data) and path data (s16 count, 36- and
        68-byte keys with u16 tags at +0x24 / +0x44); sometimes the data overlaps the state. Returns (state, delta, mode, stride)."""
        rng = self.rng
        A = self.AREA + 0x1000
        self.fill(ram, A, 0x1000)
        state = A + 0x10 * rng.randrange(0, 8)
        path = A + 0x400 + 4 * rng.randrange(0, 4)
        count = rng.choice([0, 1, 2, 3, 4, 5, 8, 12, 16, 0xFFFF, 0xFFFE, 0xFFFD, rng.randrange(2, 10)])
        ram.wr(path, 2, count)
        for k in range(26):
            ram.wr(path + 0x24 + 36 * k, 2, rng.choice([0, 0, 1, 2, 3, 0x7FFF, 0x8000, rng.getrandbits(16)]))
            ram.wr(path + 0x44 + 68 * k, 2, rng.choice([0, 0, 4, 5, 6, 0x7FFF, 0x8000, rng.getrandbits(16)]))
        overlap = rng.random() < 0.1
        if overlap:
            path = state + 4 * rng.randrange(-4, 3)
            count = rng.choice([0, 1, 2, 3, 5, 0xFFFF])
        cnt = count - 0x10000 if count & 0x8000 else count
        span = max(cnt - 1, 1) * 4096
        pos = rng.choice([0, span, span - 1, span + 1, -1, rng.randrange(-2 * 4096, span + 2 * 4096), rng.randrange(0, span),
                          rng.randrange(0, span), 4095, 4096])
        prev = rng.choice([pos, 0, rng.randrange(-2 * 4096, span + 2 * 4096), rng.randrange(0, span), pos - 4096, pos + 4096])
        delta = rng.choice([0, 1, 4095, 4096, rng.randrange(-3 * 4096, 3 * 4096), rng.randrange(0, 4096), rng.randrange(0, 5 * 4096),
                            -rng.randrange(0, 5 * 4096), span, span * 2, 3 * span])
        direction = rng.choice([1, 1, 1, -1, -1, 0, 2, 0xFFFFFFFF, self.v32()])
        ram.wr(state, 4, pos & 0xFFFFFFFF)
        ram.wr(state + 4, 4, direction & 0xFFFFFFFF)
        ram.wr(state + 8, 4, prev & 0xFFFFFFFF)
        ram.wr(state + 12, 4, path)
        if overlap:                                    # the count half lands on a state word (written last: it stays small)
            ram.wr(path, 2, count)
        mode = rng.choice([0, 0, 1, 1, 2, 3, 2, 3, 4, 5, 0xFFFFFFFF, 0x80000000, 7])
        stride = rng.choice([0, 0, 1, 1, 2, 3, 0xFFFFFFFF, 5, self.v32()])
        self.long_walk = rng.random() < 0.02             # a walk of thousands of keys: counted apart (not representative of a call)
        if self.long_walk:
            mode, delta = rng.choice([4, 0xFFFFFFFF, 6]), 4000 * 4096
        return state, delta & 0xFFFFFFFF, mode, stride

    def test_path_advance(self):
        rng = self.rng
        seen = set()
        for k in range(9000):
            ram = self.base.copy()
            state, delta, mode, stride = self.path_world(ram)
            args = (state, delta, mode, stride)
            probe = ram.copy()
            v = self.check(ram, 0x800280CC, args, lambda g: self.c('mmr_path_advance')(ctypes.byref(g), *args),
                           tag="b12_path_advance_long" if self.long_walk else "b12_path_advance")
            seen.add((mode if mode < 5 else "other", bool(v & 0x8000), stride if stride < 2 else "other"))
        self.assertTrue({(m, e) for m in (0, 1, 2, 3) for e in (True, False)} <= {(a, b) for a, b, _ in seen}, seen)
        self.assert_all_executed("b12_path_advance", 0x800280CC)

    def test_path_advance_by_hand(self):
        """Hand-computed cases (independent of the original): a forward step inside, a clamp, a wrap, a bounce with its direction
        flip, the tags collected on the way and the 0x8000 end mark."""
        A = self.AREA
        ram = self.base.copy()
        state, path = A + 0x10, A + 0x400
        ram.wr(path, 2, 4)                                       # four keys: the last index is 3
        for k in range(6):
            ram.wr(path + 0x24 + 36 * k, 2, 0)
        ram.wr(path + 0x24 + 36 * 2, 2, 0x11)                    # key 2 (index 1 + 1 = 2 crossed going from 1.5 to 2.5)
        ram.wr(path + 0x24 + 36 * 3, 2, 0x22)
        ram.wr(state, 4, 1 * 4096 + 2048)
        ram.wr(state + 4, 4, 1)
        ram.wr(state + 8, 4, 1 * 4096 + 2048)
        ram.wr(state + 12, 4, path)
        g = ram.guest()
        v = self.c('mmr_path_advance')(ctypes.byref(g), state, 4096, 0, 0)
        self.assertEqual((ram.rd(state, 4), ram.rd(state + 8, 4), v), (2 * 4096 + 2048, 2 * 4096 + 2048, 0x11))
        # past the end (index 3 or more): clamp to count * 4096 - 4097, mark 0x8000
        v = self.c('mmr_path_advance')(ctypes.byref(g), state, 4096, 0, 0)
        self.assertEqual((ram.rd(state, 4), v), (4 * 4096 - 4097, 0x8000))       # index 2 again: no key crossed
        ram.wr(state + 8, 4, 0)                                  # but from index 0 the keys 1 and 2 are crossed: the last tag is kept
        ram.wr(state, 4, 1 * 4096)
        v = self.c('mmr_path_advance')(ctypes.byref(g), state, 4096 * 5, 0, 0)
        self.assertEqual((ram.rd(state, 4), v), (4 * 4096 - 4097, 0x8000 | 0x11))
        # wrap: 3 * 4096 + 5 more than the end wraps back by 3 * 4096
        ram.wr(state, 4, 2 * 4096)
        ram.wr(state + 8, 4, 2 * 4096)
        v = self.c('mmr_path_advance')(ctypes.byref(g), state, 2 * 4096 + 7, 1, 0)
        self.assertEqual((ram.rd(state, 4), v & 0x8000), (4 * 4096 + 7 - 3 * 4096, 0x8000))
        # bounce: 2 * t0 - position - 1 with t0 = 3 * 4096, the direction flips
        ram.wr(state, 4, 2 * 4096)
        ram.wr(state + 4, 4, 1)
        self.c('mmr_path_advance')(ctypes.byref(g), state, 2 * 4096 + 100, 2, 3)
        self.assertEqual((ram.rd(state, 4), ram.rd(state + 4, 4)), (2 * 3 * 4096 - (4 * 4096 + 100) - 1, 0xFFFFFFFF))
        # backwards past 0: clamp to 0
        ram.wr(state, 4, 1000)
        ram.wr(state + 4, 4, 0xFFFFFFFF)
        v = self.c('mmr_path_advance')(ctypes.byref(g), state, 2000, 0, 0)
        self.assertEqual((ram.rd(state, 4), v & 0x8000), (0, 0x8000))

    # ---- EffectFollowOwner ----

    PART_MODEL, PART_LIST, PART_NODES, PART_ROOT = 0x80160000, 0x80161000, 0x80162000, 0x80163000

    def effect_world(self, ram):
        """An effect body and its owner racer: the anchor kind (+0xFA bits 4-6), the owner's positions, the model flag (+0x31C bit 2)
        and a part list / node chain as in RacerPartNode's test. Returns (body, owner)."""
        rng = self.rng
        racer = self.RACER11[1]
        self.fill(ram, racer, 0x400)
        body = rng.choice([0x80170000, 0x80170000 + 4 * rng.randrange(0, 30), racer + 0x190 - 0x3C, racer + 0x184 - 0x3C + 4 * rng.randrange(0, 6)])
        self.fill(ram, 0x80170000, 0x200)
        ram.wr(body + 0xFA, 2, (rng.randrange(0, 8) << 4) | (rng.getrandbits(9) << 7) | rng.getrandbits(4) if rng.random() < 0.7
               else rng.getrandbits(16))
        for off in range(0x184, 0x1A8, 4):
            ram.wr(racer + off, 4, rng.choice([0, 1, 31, 32, -1, -31, -32, -33, rng.randrange(-100000, 100000), self.v32()]) & 0xFFFFFFFF)
        ram.wr(racer + 0x31C, 4, (ram.rd(racer + 0x31C, 4) & ~4) | (4 if rng.random() < 0.6 else 0))
        model, plist, nodes, root = self.PART_MODEL, self.PART_LIST, self.PART_NODES, self.PART_ROOT
        count = rng.choice([0, 1, 2, 3, 5, 7])
        ram.wr(racer + 0x2E4, 4, model)
        ram.wr(model + 0x38, 4, (count << 26) | rng.getrandbits(26))
        ram.wr(model + 12, 4, plist)
        ram.wr(model + 4, 4, root)
        ram.wr(plist + 4, 4, plist + 0x40)
        for i in range(count):
            for b in range(8):
                ram.wr(plist + 0x40 + 8 * i + b, 1, rng.getrandbits(8))
            ram.wr(plist + 0x40 + 8 * i + 6, 1, rng.choice([1, 2, 1, 2, 3, 0, 4]))
        ram.wr(root + 8, 4, nodes)
        for i in range(10):
            for off in range(0, 0x60, 4):
                ram.wr(nodes + 0x80 * i + off, 4, rng.getrandbits(32))
            ram.wr(nodes + 0x80 * i + 12, 4, nodes + 0x80 * (i + 1) if rng.random() > 0.05 else 0)
        return body, racer

    def test_effect_follow_owner(self):
        rng = self.rng
        seen = set()
        for k in range(8000):
            ram = self.base.copy()
            body, owner = self.effect_world(ram)
            if rng.random() < 0.08:
                owner = 0
            args = (body, owner)
            probe = ram.copy()
            out = ctypes.c_uint32(0)
            r = self.c('mmr_effect_follow_owner')(ctypes.byref(probe.guest()), body, owner, ctypes.byref(out))
            if r == 0:
                self.assertEqual(probe.m == ram.m, True, "declined but wrote")
                # the reason: a part kind with the model flag set whose part has no node: the original copies stack words
                kind = ram.rd(body + 0xFA, 2) & 0x70
                self.assertIn(kind, (0x40, 0x50))
                self.assertTrue(ram.rd(owner + 0x31C, 4) & 4)
                self.assertEqual(self.c('mmr_racer_part_node')(ctypes.byref(ram.guest()), owner, 1 if kind == 0x40 else 2), 0)
                marks = (0x11111111, 0x22222222, 0x33333333)
                orig = ram.copy()
                for i, w in enumerate(marks):                       # the frame of the original: sp 0x801F0000 - 40, locals at +16
                    orig.wr(0x801F0000 - 40 + 16 + 4 * i, 4, w)
                run_mips(orig, 0x8002FF54, args, limit=self.LIMIT)
                self.assertEqual([orig.rd(body + 0x3C + 4 * i, 4) for i in range(3)], list(marks))
                seen.add("declined")
                continue
            self.check_tri(ram, 0x8002FF54, args, r, out.value)
            seen.add((r, ram.rd(body + 0xFA, 2) & 0x70))
        for kind in range(0, 0x80, 0x10):
            self.assertIn((1, kind), seen)
        self.assertTrue(any(isinstance(s, tuple) and s[0] == 2 for s in seen), seen)
        self.assertIn("declined", seen)
        self.assert_all_executed("b12_effect_follow_owner", 0x8002FF54)

    def check_tri(self, ram, entry, args, r, value):
        """EffectFollowOwner took the call (r = 1: v0 = value, r = 2: v0 untouched): compare with the original from the KEEP marker."""
        def call(g):
            o = ctypes.c_uint32(0)
            rr = self.c('mmr_effect_follow_owner')(ctypes.byref(g), *args, ctypes.byref(o))
            self.assertEqual(rr, r)
            return o.value if rr == 1 else self.KEEP
        return self.check(ram, entry, args, call, tag="b12_effect_follow_owner", v0init=self.KEEP)

    # ---- FloorCellInBlock ----

    def block_world(self, ram):
        """A floor block (matrix +0x3C, origin words +0x50.., cell size +0xB0 / +0xB2, grid +0xB4 / +0xB6, base +0xB8, offset halves
        +0xBC..) and a point. Returns (block, point, sub)."""
        rng = self.rng
        A = self.AREA
        self.fill(ram, A, 0x400)
        block = A + 0x100 + 4 * rng.randrange(0, 4)
        point = rng.choice([A + 0x300 + 4 * rng.randrange(0, 4), block + 4 * rng.randrange(0, 0x30)])
        cw = rng.choice([1, 2, 4, 16, 64, 256, 1000, 0xFFFF, 0, rng.getrandbits(16), 8, 8, 100])
        ch = rng.choice([1, 2, 4, 16, 64, 256, 1000, 0xFFFF, 0, rng.getrandbits(16), 8, 8, 100])
        if rng.random() < 0.9:
            cw, ch = max(cw, 1), max(ch, 1)
        cols, rows = rng.choice([0, 1, 2, 4, 8, 16, 100, rng.getrandbits(16), 3, 5, 7]), rng.choice([0, 1, 2, 4, 8, 16, 100, rng.getrandbits(16), 3, 5, 7])
        ident = rng.random() < 0.65
        for i in range(9):
            ram.wr(block + 0x3C + 2 * i, 2, (4096 if i in (0, 4, 8) else 0) if ident else self.r16())
        for off, v in ((0x50, 0), (0x54, 0), (0x58, 0)):
            ram.wr(block + off, 4, rng.choice([0, 0, 5, -5, 100, -100, self.v32()]) & 0xFFFFFFFF)
        for off in (0xBC, 0xBE, 0xC0):
            ram.wr(block + off, 2, rng.choice([0, 0, 7, 0xFFF9, 0x8000, 0x7FFF, rng.getrandbits(16)]))
        ram.wr(block + 0xB0, 2, cw)
        ram.wr(block + 0xB2, 2, ch)
        ram.wr(block + 0xB4, 2, cols)
        ram.wr(block + 0xB6, 2, rows)
        ram.wr(block + 0xB8, 4, rng.choice([0x80180000, 0x80180000 + 0x100 * rng.randrange(0, 8), self.v32()]))
        px = rng.choice([rng.randrange(-cw, cw * (cols + 1) + 1) if ident else self.v32(), rng.randrange(0, max(cw * cols, 1)),
                         self.v32(), 0, -1])
        py = rng.choice([rng.randrange(-ch, ch * (rows + 1) + 1) if ident else self.v32(), rng.randrange(0, max(ch * rows, 1)),
                         self.v32(), 0, -1])
        for i, v in enumerate((px, py, self.v32())):
            ram.wr(point + 4 * i, 4, v & 0xFFFFFFFF)
        sub = rng.choice([0, 0, A + 0x3C0, A + 0x3C1, block + 0xB4, block + 0xB5, block + 0xB6, block + 0xB7, block + 0xB8, block + 0xB9,
                          block + 0xB0, block + 0xB2, block + 0xBB, block + 0x3C])
        return block, point, sub

    def test_floor_cell_in_block(self):
        rng = self.rng
        seen = set()
        for k in range(9000):
            ram = self.base.copy()
            self.noise(ram)
            block, point, sub = self.block_world(ram)
            if rng.random() < 0.06:
                block = 0
            else:
                ram.pgxp = rng.random() < 0.03
            got = self.check11(ram, 0x800276AC, (block, point, sub), 'mmr_floor_cell_in_block', "b12_floor_cell_in_block", pgxp_ok=True)
            seen.add("declined" if got is None else ("null" if got == 0 else "cell"))
            if got is not None and block and ram.rd(block + 0xB0, 2) != 0:
                seen.add(("sub", sub != 0))
        self.assertTrue({"declined", "null", "cell", ("sub", True), ("sub", False)} <= seen, seen)
        # 0x80027834 / 0x80027838: the sub-cell byte "0 when an index is 8 or more": (8 * remainder / size) is below 8 always
        # the `-1` overflow test of each of the four divisions (divisors are halves, zero extended: never -1): 0x80027754 / 58,
        # 0x80027788 / 8C, 0x800277CC / D0, 0x80027810 / 14 (bne against INT_MIN and its delay slot)
        self.assert_all_executed("b12_floor_cell_in_block", 0x800276AC,
                                 impossible=(0x80027834, 0x80027838, 0x80027754, 0x80027758, 0x80027788, 0x8002778C, 0x800277CC,
                                             0x800277D0, 0x80027810, 0x80027814))

    def test_floor_cell_in_block_by_hand(self):
        """A block with the identity matrix, cells of 100 x 50, 4 columns and 3 rows, base 0x80180000: the point (250, 120, 0)
        is in cell (2, 2); its sub-cell is (8 * 50 / 100, 8 * 20 / 50) = (4, 3), byte 3 * 8 + 4 = 28; the cell pointer is
        base + 8 * (2 * 4 + 2)."""
        A = self.AREA
        ram = self.base.copy()
        block, point, sub = A + 0x100, A + 0x300, A + 0x3C0
        for i in range(9):
            ram.wr(block + 0x3C + 2 * i, 2, 4096 if i in (0, 4, 8) else 0)
        for off in (0x50, 0x54, 0x58):
            ram.wr(block + off, 4, 0)
        for off in (0xBC, 0xBE, 0xC0):
            ram.wr(block + off, 2, 0)
        for off, v in ((0xB0, 100), (0xB2, 50), (0xB4, 4), (0xB6, 3)):
            ram.wr(block + off, 2, v)
        ram.wr(block + 0xB8, 4, 0x80180000)
        for i, v in enumerate((250, 120, 0)):
            ram.wr(point + 4 * i, 4, v)
        out = ctypes.c_uint32(0)
        self.assertEqual(self.c('mmr_floor_cell_in_block')(ctypes.byref(ram.guest()), block, point, sub, ctypes.byref(out)), 1)
        self.assertEqual((out.value, ram.rd(sub, 1)), (0x80180000 + 8 * 10, 28))
        ram.wr(point, 4, 450)                                       # column 4: outside
        self.c('mmr_floor_cell_in_block')(ctypes.byref(ram.guest()), block, point, 0, ctypes.byref(out))
        self.assertEqual(out.value, 0)
        ram.wr(point, 4, 0xFFFFFFFF)                                # x < 0
        self.c('mmr_floor_cell_in_block')(ctypes.byref(ram.guest()), block, point, 0, ctypes.byref(out))
        self.assertEqual(out.value, 0)

    # ---- HudFadeSet, RacerTargetableUpdate ----

    def test_hud_fade_set(self):
        rng = self.rng
        seen = set()
        for k in range(3000):
            ram = self.base.copy()
            self.clock_world(ram)
            self.fill(ram, 0x800C1140, 0x40)
            mode = rng.choice([0, 1, 2, 3, 0, 1, 2, 3, 4, 5, 0xFFFFFFFF, 0x80000000, 0x100, rng.getrandbits(32)])
            got = self.check11(ram, 0x8009ADA4, (mode,), 'mmr_hud_fade_set', "b12_hud_fade_set")
            seen.add(mode if got is not None else "declined")
        self.assertEqual(seen, {0, 1, 2, 3, "declined"})
        # 0x8009ADCC / D0: the jump to the `break` of a mode above 3 (the cases that reach it decline)
        self.assert_all_executed("b12_hud_fade_set", 0x8009ADA4, impossible=(0x8009ADCC, 0x8009ADD0))

    def test_racer_targetable_update(self):
        rng = self.rng
        seen = set()
        for k in range(6000):
            ram = self.base.copy()
            self.clock_world(ram)
            racer = self.RACER11[2]
            self.fill(ram, racer, 0x400)
            now = run_mips(ram.copy(), 0x8004A5A0, (1,))
            lim = rng.choice([now, now + 1, now - 1, now + 1000, now - 1000, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, 0, self.v32()]) & 0xFFFFFFFF
            ram.wr(racer + 0x28C, 4, lim)
            ram.wr(racer + 0x31C, 4, rng.choice([0, 0xFFFFFFFF, 0x100000, 0x20000, 0x120000, rng.getrandbits(32), rng.getrandbits(32)]))
            ram.wr(racer + 0x2A0, 4, rng.choice([0, 0xFFFFFFFF, 0x100000, rng.getrandbits(32), rng.getrandbits(32)]))
            v = self.check(ram, 0x8009AF30, (racer,), lambda g: self.c('mmr_racer_targetable_update')(ctypes.byref(g), racer),
                           tag="b12_racer_targetable_update")
            seen.add((s32(now) < s32(lim), v in (1, 0x100000)))
        self.assertEqual(seen, {(True, True), (True, False), (False, True), (False, False)})
        self.assert_all_executed("b12_racer_targetable_update", 0x8009AF30)

    # ---- the GTE model: what batch 12 added (ctc2 $0..$7 / $24..$26, mtc2 $0 / $1, MVMVA on V0) ----

    def test_gte_model_runtime_batch12(self):
        """The model against the REAL gte.cpp for the instructions batch 12 issues: ctc2 of $0..$7 and $24..$26 (plain stores, and
        the helper for $4 / $26), mtc2 of $0 (plain) and $1 (the helper), the MatrixMul sequence, and single MVMVA commands on V0
        with the rotation / light / light colour matrices, with and without a translation."""
        lib = self.real_gte
        if lib is None:
            self.skipTest("no C++ compiler, or gte.cpp did not build")
        rng = self.rng
        bad = []
        for n in range(6000):
            g = Gte()
            self.noise_gte(g)
            kind = n % 4
            if kind == 0:                                   # the setters
                ops = []
                for reg in rng.sample((0, 1, 2, 3, 4, 5, 6, 7, 24, 25, 26), rng.randrange(1, 12)):
                    ops.append(('ctc2h' if reg in (4, 26) else 'ctc2d', reg, self.v32()))
            elif kind == 1:                                 # MatrixMul's sequence
                ops = [('ctc2d', 8, self.v32()), ('ctc2d', 9, self.v32()), ('ctc2d', 10, self.v32()), ('ctc2d', 11, self.v32()),
                       ('ctc2h', 12, self.v32()), ('ctc2d', 13, self.v32()), ('ctc2d', 14, self.v32()), ('ctc2d', 15, self.v32())]
                for r in range(3):
                    ops += [('mtc2d', 0, self.v32()), ('mtc2', 1, self.v32() & 0xFFFF), ('cop2', 0x04A6012)]
                    if r:
                        ops += [('mfc2d', 25), ('mfc2d', 26), ('mfc2d', 27)]
                ops += [('mfc2d', 25), ('mfc2d', 26), ('mfc2d', 27)]
            elif kind == 2:                                 # one command on V0 .. V2 / IR with any matrix / translation
                cmd = 0x12 | (rng.getrandbits(1) << 19) | (rng.getrandbits(1) << 10) | (rng.choice([0, 1, 2]) << 17) \
                    | (rng.choice([0, 0, 1, 2, 3]) << 15) | (rng.choice([0, 1, 3]) << 13)
                ops = [('mtc2d', 0, self.v32()), ('mtc2', 1, self.v32()), ('cop2', cmd), ('mfc2d', 25), ('mfc2d', 26), ('mfc2d', 27)]
            else:                                           # the tail: BK = a translation, the IR vector
                ops = [('ctc2d', 13, self.v32()), ('ctc2d', 14, self.v32()), ('ctc2d', 15, self.v32()),
                       ('mtc2', 9, self.v32()), ('mtc2', 10, self.v32()), ('mtc2', 11, self.v32()), ('cop2', 0x043E012),
                       ('mfc2d', 25), ('mfc2d', 26), ('mfc2d', 27), ('mtc2', 9, self.v32() & 0x7FFF), ('mtc2', 10, self.v32() & 0x7FFF),
                       ('mtc2', 11, self.v32() & 0x7FFF), ('cop2', 0x04BA012), ('mfc2d', 25), ('mfc2d', 26), ('mfc2d', 27)]
            want = run_real_gte(lib, g, ops)
            have = model_run(g.copy(), ops)
            if (want[0], want[1], want[2]) != (have[0], have[1], have[2]):
                bad.append(n)
        self.assertEqual(bad[:5], [])

    noise_gte = DecompBatch11.noise_gte

    def test_gte_model_v0_formula(self):
        """MVMVA 0x04A6012 (sf 1, light matrix, V0, no translation, lm 0) of the model against the closed form with the saturation
        and overflow edges; mtc2 $0 / $1 give V0 = (x, y) and a sign-extended z."""
        def run(matrix, v):
            g = Gte()
            h = [x & 0xFFFF for row in matrix for x in row]
            for kk in range(4):
                g.ctc2(8 + kk, h[2 * kk] | (h[2 * kk + 1] << 16))
            g.ctc2(12, h[8])
            g.mtc2(0, (v[0] & 0xFFFF) | ((v[1] & 0xFFFF) << 16))
            g.mtc2(1, v[2] & 0xFFFF)
            g.cop2(0x04A6012)
            return [_w32(x) for x in g.d[25:28]], [_h16(x) for x in g.d[9:12]], g.c[31], g
        # inside: 4096 * x >> 12 = x
        mac, ir, flag, g = run([[4096, 0, 0], [0, 4096, 0], [0, 0, 4096]], (-32768, 0x7FFF, -32768))
        self.assertEqual((mac, ir, flag), ([-32768, 0x7FFF, -32768], [-32768, 0x7FFF, -32768], 0))
        self.assertEqual((_h16(g.d[0]), _h16(g.d[0] >> 16), _h16(g.d[1])), (-32768, 0x7FFF, -32768))
        # above: 3 * 0x7FFF^2 >> 12 = 786 366 clamps to 0x7FFF (bit 24, summary bit 31); rows 2 and 3 are 0
        mac, ir, flag, _ = run([[0x7FFF] * 3, [0] * 3, [0] * 3], (0x7FFF, 0x7FFF, 0x7FFF))
        self.assertEqual((mac[0], ir[0], flag), ((3 * 0x7FFF * 0x7FFF) >> 12, 0x7FFF, 0x80000000 | (1 << 24)))
        # below: -3 * 0x8000 * 0x7FFF >> 12 (floor) clamps to -0x8000 (the same bit 24 for a negative clamp, lm 0)
        mac, ir, flag, _ = run([[-0x8000] * 3, [0] * 3, [0] * 3], (0x7FFF, 0x7FFF, 0x7FFF))
        self.assertEqual((mac[0], ir[0], flag), ((-3 * 0x8000 * 0x7FFF) >> 12, -0x8000, 0x80000000 | (1 << 24)))
        # exact edge: the largest sum that still fits IR (0x7FFF << 12 + 4095) and one more
        mac, ir, flag, _ = run([[4096, 0, 0], [0, 0, 0], [0, 0, 0]], (0x7FFF, 0, 0))
        self.assertEqual((mac[0], ir[0], flag), (0x7FFF, 0x7FFF, 0))
        mac, ir, flag, _ = run([[4097, 0, 0], [0, 0, 0], [0, 0, 0]], (0x7FFF, 0, 0))
        self.assertEqual((mac[0], ir[0], flag), ((4097 * 0x7FFF) >> 12, 0x7FFF, 0x80000000 | (1 << 24)))
        mac, ir, flag, _ = run([[4096, 0, 0], [0, 0, 0], [0, 0, 0]], (-0x8000, 0, 0))
        self.assertEqual((mac[0], ir[0], flag), (-0x8000, -0x8000, 0))
        mac, ir, flag, _ = run([[4097, 0, 0], [0, 0, 0], [0, 0, 0]], (-0x8000, 0, 0))
        self.assertEqual((mac[0], ir[0], flag), ((-4097 * 0x8000) >> 12, -0x8000, 0x80000000 | (1 << 24)))
        # a 44-bit overflow with V0 and the translation TR (ctc2 $5..$7, tv 0): TR1 = 0x7FFFFFFF (* 4096 = 2^43 - 4096) plus
        # 0x7FFF * 0x7FFF pushes the sum over 2^43 (bit 30), the wrapped sum is negative, MAC1 = its low 32 bits, IR1 clamps
        g = Gte()
        for kk, w in enumerate((0x7FFF, 0, 0, 0)):
            g.ctc2(8 + kk, w)
        g.ctc2(12, 0)
        g.ctc2(5, 0x7FFFFFFF)
        g.mtc2(0, 0x7FFF)
        g.mtc2(1, 0)
        g.cop2(0x12 | (1 << 17) | (0 << 15) | (0 << 13))                 # sf 0, light matrix, V0, TR
        total = 0x7FFFFFFF * 4096 + 0x7FFF * 0x7FFF
        wrapped = (total + (1 << 43)) % (1 << 44) - (1 << 43)
        self.assertEqual((_w32(g.d[25]), _h16(g.d[9]), g.c[31]), (_w32(wrapped), -0x8000 if _w32(wrapped) < 0 else 0x7FFF,
                                                                0x80000000 | (1 << 30) | (1 << 24)))
        # the same under TR = -2^31 and V0 = -0x8000: below -2^43 (bit 27)
        g = Gte()
        g.ctc2(8, 0x7FFF)
        g.ctc2(5, 0x80000000)
        g.mtc2(0, 0x8000)
        g.cop2(0x12 | (1 << 17))
        total = -0x80000000 * 4096 - 0x7FFF * 0x8000
        wrapped = (total + (1 << 43)) % (1 << 44) - (1 << 43)
        self.assertEqual((_w32(g.d[25]), g.c[31] & 0x88000000), (_w32(wrapped), 0x88000000))
        # rows are independent: the second row saturates, the first and third do not (bit 23 and 31 only)
        mac, ir, flag, _ = run([[1, 0, 0], [0x7FFF, 0x7FFF, 0], [0, 0, 1]], (100, 0x7FFF, 7))
        self.assertEqual((mac, ir, flag), ([0, (0x7FFF * 100 + 0x7FFF * 0x7FFF) >> 12, 0], [0, 0x7FFF, 0], 0x80000000 | (1 << 23)))

    def test_gte_ctc2_mtc2_values(self):
        """ctc2 / mtc2 as the recompiler emits them, written from its register classification: the helper words sign-extend a
        half (and normalise the aliased words first), the others store as they are."""
        g = Gte()
        g.d[9] = 0x12348000                      # an aliased word that the helper normalises (IR1 keeps its low half, sign-extended)
        g.ctc2(26, 0x18000)
        self.assertEqual((g.c[26], g.d[9]), (0xFFFF8000, 0xFFFF8000))
        g = Gte()
        g.ctc2(24, 0x12345678)
        g.ctc2(25, 0x9ABCDEF0)
        g.ctc2(5, 0xFFFFFFFF)
        self.assertEqual((g.c[24], g.c[25], g.c[5]), (0x12345678, 0x9ABCDEF0, 0xFFFFFFFF))
        g = Gte()
        g.d[9] = 0x12348000
        g.mtc2(0, 0x89ABCDEF)                    # plain: the other aliased words are not normalised
        self.assertEqual((g.d[0], g.d[9]), (0x89ABCDEF, 0x12348000))
        g.mtc2(1, 0x00018000)                    # helper: VZ0 sign-extended, and the normalisation of IR1 happens
        self.assertEqual((g.d[1], g.d[9]), (0xFFFF8000, 0xFFFF8000))

    def test_gte_hook_classification(self):
        """The plugin's masks (which registers go through the runtime's helper) equal the recompiler's own classification."""
        import re
        hdr = os.path.join(REPO, "psxrecomp", "recompiler", "include", "gte_register_classification.h")
        if not os.path.exists(hdr):
            self.skipTest("no recompiler header")
        with open(hdr) as fh:
            masks = dict(re.findall(r"helper_mask\((\w+)\)\s*==\s*0x([0-9A-Fa-f]+)u", fh.read()))
        with open(os.path.join(REPO, "mods", "plugins", "mmr_decomp.c")) as fh:
            src = fh.read()
        for define, key in (("MMR_GTE_CTRL_HELPERS", "ctrl_write_needs_helper"), ("MMR_GTE_DATA_HELPERS", "data_write_needs_helper"),
                            ("MMR_GTE_DATA_READ_HELPERS", "data_read_needs_helper")):
            m = re.search(r"#define %s 0x([0-9A-Fa-f]+)u" % define, src)
            self.assertIsNotNone(m, define)
            self.assertEqual(int(m.group(1), 16), int(masks[key], 16), define)
        # the model's own sets are the same registers
        self.assertEqual(sum(1 << r for r in Gte.CTRL_S16 + (31,)), int(masks["ctrl_write_needs_helper"], 16))

    def test_zz_credits(self):
        """Mean instruction count of each original over the cases above (the `credit` of the table): printed, and sane."""
        for tag, counts in sorted(self.icounts.items()):
            if tag.startswith("b12_"):
                mean = sum(counts) / len(counts)
                self.assertGreater(mean, 3)
                print("CREDIT %s %d (%d cases)" % (tag, round(mean), len(counts)))


@unittest.skipUnless(CC, "no C compiler")
@unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
class DecompBatch13(_OriginalVsC, unittest.TestCase):
    """Batch 13: the 3D sprite macros (Begin / Point / Triangle / TriangleAdd / End, which keep their state in the dead stack words
    below the caller's sp), the sprite packet, the camera matrix, the floor search, the sway, clocks and small setters / getters.
    The same comparison as batch 12 (v0, every byte of RAM and all 64 GTE words against the original instructions, callees
    included) and the same coverage check, but through `chk`, which also gives each original its own sp and registers (the
    macros' output IS the stack below sp, so the stack is compared too; only the dead register-save frame of the original is
    left out). A function that declines is checked on both sides: the C wrote nothing and left the GTE as it was, and the
    original really cannot run through (a break, an add / addi / sub overflow, FixMul with 6021, a loop that never ends) or the
    PGXP engine is on. The interpreter now runs lwc2 / swc2 and the GTE model gained RTPS, AVSZ3, mtc2 / mfc2 of the SZ words
    and the OTZ word (checked against the real gte.cpp below)."""

    c = DecompBatch5.c
    fill = DecompBatch8.fill
    noise = DecompBatch11.noise
    r16 = DecompBatch11.r16
    v32 = DecompBatch11.v32
    noise_gte = DecompBatch11.noise_gte
    spy_on_fixmul = DecompBatch7.spy_on_fixmul
    FIXMUL_SPY = DecompBatch7.FIXMUL_SPY
    SPY_FLAG = DecompBatch7.SPY_FLAG
    AREA = 0x80140000
    LIMIT = 120000
    KEEP = 0xCAFE0001
    SP = 0x801F0000
    H16 = DecompBatch11.H16
    RAM_END = Ram.SIZE
    outcomes = {}                                       # tag -> [calls the C declined, calls it took]

    @classmethod
    def setUpClass(cls):
        super().setUpClass()
        cls.gtmp = tempfile.mkdtemp()
        cls.real_gte = build_real_gte(cls.gtmp)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.gtmp, ignore_errors=True)
        super().tearDownClass()

    @staticmethod
    def unsafe(a, span=4):
        """True where a store of `span` bytes at the guest address would land in the EXE / overlay code (the original would then
        run altered code, which is not the C's business)."""
        a &= 0x1FFFFF
        return a + span > 0x8000 and a < 0xD0000

    # ---- the comparison ----

    def chk(self, ram, entry, args, name, tag, mode="out", cargs=None, sp=None, regs=None, ignore=(), stack=(), spy=False,
            pgxp_ok=True, frame_ok=False, out_init=0xDEAD):
        """Original (interpreter, sp / registers given) against the C function `name`.
        mode "out":  name(g, *cargs, &v0) -> 0 declined / 1 v0 set / 2 v0 left as the caller had it
        mode "nov0": name(g, *cargs) -> 0 declined / 1 done, v0 left alone
        mode "keep": name(g, *cargs, &v0) -> 1 v0 set / 0 v0 left alone (cannot decline)
        mode "u32":  name(g, *cargs) -> v0 (cannot decline)
        mode "void": name(g, *cargs), v0 left alone (cannot decline)
        `ignore`: (lo, hi) guest ranges the original uses as its own dead frame. `cargs` default: args. `frame_ok`: the case may
        make the original read back its own register saves, which the C declines. Returns the original's v0, or None when the C
        declined (after checking the decline)."""
        cargs = tuple(args) if cargs is None else tuple(cargs)
        sp = self.SP if sp is None else sp
        for i, w in enumerate(stack):
            ram.wr(sp + 16 + 4 * i, 4, w)
        fn = self.c(name)
        out = ctypes.c_uint32(out_init)

        def invoke(g):
            a = list(cargs)
            if mode in ("out", "keep"):
                a.append(ctypes.byref(out))
            return fn(ctypes.byref(g), *a)
        probe = ram.copy()
        r = invoke(probe.guest())
        taken = self.outcomes.setdefault(tag, [0, 0])
        taken[0 if (mode in ("out", "nov0") and r == 0) else 1] += 1       # [declined, taken]
        spied = ram.copy()
        if spy:
            self.spy_on_fixmul(spied)
        gave_up = None
        try:
            run_mips(spied, entry, args, limit=self.LIMIT, trap=True, sp=sp, regs=regs, v0=self.KEEP)
        except AssertionError as e:
            gave_up = str(e)
        hit6021 = spy and spied.rd(self.SPY_FLAG, 4) != 0
        if mode in ("out", "nov0") and r == 0:
            self.assertEqual(probe.m == ram.m, True, "declined but wrote %s" % [hex(a) for a in args])
            self.assertEqual((probe.gx.d, probe.gx.c), (ram.gx.d, ram.gx.c), "declined but changed the GTE %s" % [hex(a) for a in args])
            if frame_ok and not (hit6021 or gave_up is not None or (pgxp_ok and ram.pgxp)):
                # the original runs through: it must then depend on the register values it saves and reads back, which the
                # C does not have: the same call with other caller registers (s0..s7, gp, fp) must give another result
                def outcome(rr):
                    cp = ram.copy()
                    try:
                        v = run_mips(cp, entry, args, limit=self.LIMIT, trap=True, sp=sp, regs=rr, v0=self.KEEP)
                    except AssertionError as e:                    # with these registers the original traps: that is a difference too
                        return str(e)
                    for lo, hi in ignore:
                        lo, hi = lo & 0x1FFFFF, hi & 0x1FFFFF
                        cp.m[lo:hi] = bytes(hi - lo)
                    return (v, bytes(cp.m), tuple(cp.gx.d), tuple(cp.gx.c))
                base_out = outcome(regs)
                differs = False
                for _ in range(8):
                    alt = dict(regs or {})
                    for k in (16, 17, 18, 19, 20, 21, 22, 23, 28, 30):
                        alt[k] = self.rng.getrandbits(32)
                    if outcome(alt) != base_out:
                        differs = True
                        break
                if frame_ok != 2:                              # 2: stores of the call may have covered the saves before they are read
                    self.assertTrue(differs, "declined, but the original does not read its saved registers: %s" % [hex(a) for a in args])
                return None
            self.assertTrue(hit6021 or gave_up is not None or (pgxp_ok and (ram.pgxp or ram.ws)),
                            "declined where the original runs through: %s" % [hex(a) for a in args])
            return None
        self.assertFalse(ram.pgxp and probe.hook_calls, "took a GTE path while PGXP is on")
        self.assertFalse(hit6021, "must decline when the original passes 6021 to FixMul: %s" % [hex(a) for a in args])
        self.assertIsNone(gave_up, "took a case the original cannot run (%s): %s" % (gave_up, [hex(a) for a in args]))
        ref = ram.copy()
        counter = []
        want = run_mips(ref, entry, args, counter=counter, trace=self.covered.setdefault(tag, set()), v0=self.KEEP,
                        limit=self.LIMIT, sp=sp, regs=regs, trap=True)
        self.icounts.setdefault(tag, []).append(counter[0])
        if mode == "u32":
            have = r
        elif mode in ("out", "keep"):
            have = out.value if r == 1 else self.KEEP
        else:
            have = self.KEEP
        for lo, hi in ignore:
            lo, hi = lo & 0x1FFFFF, hi & 0x1FFFFF
            spans = [(lo, hi)] if lo <= hi else [(lo, self.RAM_END), (0, hi)]               # a range that wraps round the top of RAM
            for a, b in spans:
                ref.m[a:b] = probe.m[a:b]
        self.assertEqual(have, want, "v0 for %s" % [hex(a) for a in args])
        diff = [i for i in range(0, Ram.SIZE, 4) if probe.m[i:i + 4] != ref.m[i:i + 4]][:6] if probe.m != ref.m else []
        self.assertEqual(probe.m == ref.m, True, "memory differs for %s at %s" % ([hex(a) for a in args], ["%08X: want %08X have %08X" % (0x80000000 + i, int.from_bytes(ref.m[i:i + 4], "little"), int.from_bytes(probe.m[i:i + 4], "little")) for i in diff]))
        self.assertEqual((probe.gx.d, probe.gx.c), (ref.gx.d, ref.gx.c), "GTE words differ for %s" % [hex(a) for a in args])
        return want

    def ptr(self, lo=0x80140000, span=0x2000):
        return lo + 4 * self.rng.randrange(0, span // 4)

    def rnd(self):
        rng = self.rng
        return rng.choice([0, 1, 0xFFFFFFFF, 0x7FFFFFFF, 0x80000000, 0x1000, rng.getrandbits(32), rng.getrandbits(16),
                           rng.getrandbits(8), -rng.getrandbits(12) & 0xFFFFFFFF, rng.getrandbits(32)])

    # ---- the small ones ----

    def test_setters(self):
        """RaceViewRacerSet, CameraZoneSetCurrent, TweenStop, NodeSetPosition, PathStateInit, InstanceSizeGet."""
        rng = self.rng
        A = self.AREA
        for k in range(3000):
            ram = self.base.copy()
            self.noise(ram)
            self.fill(ram, A, 0x400)
            a = self.rnd()
            self.chk(ram, 0x80038D44, (a,), "mmr_race_view_racer_set", "b13_race_view_racer_set", mode="u32")
            self.chk(ram, 0x80023668, (a,), "mmr_camera_zone_set_current", "b13_camera_zone_set_current", mode="u32")
            t = A + 4 * rng.randrange(0, 100)
            self.chk(ram, 0x8003A890, (t,), "mmr_tween_stop", "b13_tween_stop", mode="void")
            node = A + 4 * rng.randrange(0, 60)
            ram.wr(node + 0x52, 2, rng.choice([0, 1, 0xFFFF, rng.getrandbits(16)]))
            args = (node, self.rnd(), self.rnd(), self.rnd())
            if rng.random() < 0.3:                        # position words overlapping the flag half
                node = A + 0x80
                args = (node, 0, 0, 0)
            self.chk(ram, 0x80026BDC, args, "mmr_node_set_position", "b13_node_set_position", mode="u32")
            st = A + 4 * rng.randrange(0, 100)
            self.chk(ram, 0x800283D8, (self.rnd(), st, self.rnd()), "mmr_path_state_init", "b13_path_state_init", mode="u32")
            inst = A + 4 * rng.randrange(0, 40)
            base = A + 0x200 + 4 * rng.randrange(0, 40)
            ram.wr(inst + 0x14, 4, rng.choice([0, 1, 2, 5, 0xFF, rng.getrandbits(4), rng.getrandbits(32), 0xFFFFFFFF, 0x80000000]))
            ram.wr(inst + 0xC, 4, base)
            idx = ram.rd(inst + 0x14, 4)
            ram.wr(base + ((2 * idx) & 0xFFFFFFFF) + 0x214, 2, rng.choice([0, 1, 0xFFFF, rng.getrandbits(16)]))
            self.chk(ram, 0x800269F4, (inst,), "mmr_instance_size_get", "b13_instance_size_get", mode="u32")
            if rng.random() < 0.2:                       # the pointer word and the index word overlap
                ram.wr(inst + 0xC, 4, inst + 0x14 - 0x214 - 2 * ram.rd(inst + 0x14, 4))
                self.chk(ram, 0x800269F4, (inst,), "mmr_instance_size_get", "b13_instance_size_get", mode="u32")
        for tag, entry in (("b13_race_view_racer_set", 0x80038D44), ("b13_camera_zone_set_current", 0x80023668),
                           ("b13_tween_stop", 0x8003A890), ("b13_node_set_position", 0x80026BDC),
                           ("b13_path_state_init", 0x800283D8), ("b13_instance_size_get", 0x800269F4)):
            self.assert_all_executed(tag, entry)

    def test_camera_zone_and_clocks(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(4000):
            ram = self.base.copy()
            self.noise(ram)
            ram.wr(0x80065348, 4, rng.choice([0, A, A + 8, rng.getrandbits(32), A + 0x100]))
            cnt = rng.choice([0, 1, 2, 5, 7, 0xFFFFFFFF, 0x7FFFFFFF, 0x80000000, rng.getrandbits(32), rng.getrandbits(3)])
            ram.wr(0x8006534C, 4, cnt)
            i = rng.choice([0, 1, 2, 4, 6, 7, 8, 0xFFFFFFFF, 0x80000000, 0x7FFFFFFF, cnt, (cnt - 1) & 0xFFFFFFFF, (cnt + 1) & 0xFFFFFFFF, rng.getrandbits(32)])
            r = self.chk(ram, 0x80029428, (i,), "mmr_camera_zone_get", "b13_camera_zone_get")
            seen.add(r is None)
            ram = self.base.copy()
            self.noise(ram)
            self.clock_world(ram)
            c = rng.choice([0, 1, 2, 3, 4, 5, 0xFFFFFFFF, 0x80000000, rng.getrandbits(32), 1, 2, 3])
            self.chk(ram, 0x8004A630, (c,), "mmr_clock_is_running", "b13_clock_is_running")
            wrote = self.chk(ram, 0x8004A424, (c,), "mmr_clock_stop", "b13_clock_stop", mode="keep")
        self.assertEqual(seen, {True, False})
        self.assert_all_executed("b13_camera_zone_get", 0x80029428)
        self.assert_all_executed("b13_clock_is_running", 0x8004A630)
        self.assert_all_executed("b13_clock_stop", 0x8004A424)

    clock_world = DecompBatch9.clock_world

    def test_gamebin_small(self):
        """GAME.BIN: ScreenCoverSet, OsdSpriteEntry, SpriteRectCopy (the C is also run on the bytes of the overlay itself)."""
        rng = self.rng
        A = self.AREA
        for k in range(4000):
            ram = self.base.copy()
            self.noise(ram)
            self.fill(ram, A, 0x200)
            on = rng.choice([0, 0, A + 4 * rng.randrange(0, 20), A + rng.randrange(0, 60), 0x800BDD7C + rng.randrange(0, 12),
                             0x800BDD80, 0x800BDD81, 0x800BDD82, 0x800BDD84 + rng.randrange(-3, 4)])
            ram.wr(0x800BDD80, 1, rng.getrandbits(8))
            ram.wr(0x800BDD81, 1, rng.getrandbits(8))
            self.chk(ram, 0x8009A9A4, (on,), "mmr_screen_cover_set", "b13_screen_cover_set", mode="u32")
            ram.wr(0x800BDE60, 4, rng.choice([0, A, rng.getrandbits(32), 0x80100000]))
            self.chk(ram, 0x8009AFE4, (self.rnd(), self.rnd()), "mmr_osd_sprite_entry", "b13_osd_sprite_entry", mode="u32")
            self.chk(ram, 0x8009AFE4, (rng.randrange(0, 5), rng.randrange(-3, 8) & 0xFFFFFFFF), "mmr_osd_sprite_entry", "b13_osd_sprite_entry", mode="u32")
            dst = A + rng.randrange(0, 0x60)
            src = dst + rng.choice([0, 1, 2, 3, 4, 5, 6, 7, 8, -1, -2, -3, -4, -5, -6, -7, 20, 22, 24, 25, 26, 27, -20, -22, -24, 0x40, 0x80])
            if rng.random() < 0.4:
                for j in range(8):
                    ram.wr(src + j, 1, rng.choice([0, 1, 0xFF, 0x80, rng.getrandbits(8)]))
            self.chk(ram, 0x800B932C, (dst, src), "mmr_sprite_rect_copy", "b13_sprite_rect_copy", mode="u32")
        for tag, entry in (("b13_screen_cover_set", 0x8009A9A4), ("b13_osd_sprite_entry", 0x8009AFE4),
                           ("b13_sprite_rect_copy", 0x800B932C)):
            self.assert_all_executed(tag, entry)

    # ---- CameraMatrixSet ----

    def test_camera_matrix_set(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(3000):
            ram = self.base.copy()
            self.noise(ram)
            self.fill(ram, A, 0x400)
            ram.pgxp = rng.random() < 0.05
            m = A + 0x100 + 4 * rng.randrange(0, 8)
            for i in range(9):
                ram.wr(m + 2 * i, 2, self.r16())
            for i in range(3):
                ram.wr(m + 20 + 4 * i, 4, self.v32())
            for i in range(3):                                          # the scale vector (low halves)
                ram.wr(0x80064C5C + 4 * i, 4, rng.choice([0x1000, 0x2000, 0x0800, 0xFFFFF000, self.v32(), rng.getrandbits(16)]))
            for i in range(9):                                          # the default matrix
                ram.wr(0x800702A0 + 2 * i, 2, self.r16())
            ram.wr(0x800702A0 + 20, 4, self.v32())
            arg = rng.choice([m, m, m, 0, 0])
            sp = rng.choice([self.SP, 0x801F0000 - 0x100, 0x80150000, 0x80150000 + 4 * rng.randrange(0, 64)])
            frame = (sp - 0x100, sp)                                   # its frame and the dead words of the callees' frames
            r = self.chk(ram, 0x80023628, (arg,), "mmr_camera_matrix_set", "b13_camera_matrix_set", cargs=(sp, arg), sp=sp, ignore=(frame,))
            seen.add((r is None, arg == 0))
            if r is not None:
                self.assertEqual(r, (sp - 20) & 0xFFFFFFFF)
        self.assertTrue({(True, False), (False, False), (False, True)} <= seen)
        self.assert_all_executed("b13_camera_matrix_set", 0x80023628)

    # ---- FloorFind ----

    def floor_world(self, ram, nblocks, cyclic=False, zero_cell=False):
        """A list of floor blocks (each 0x100 bytes) at AREA + 0x1000 * i, the head at 0x80065050. Matrices are identity-like so the
        point lands inside or around the cell grid; the numbers are chosen so that every branch of the search is taken sometimes."""
        rng = self.rng
        A = self.AREA + 0x4000
        blocks = [A + 0x200 * i for i in range(nblocks)]
        for i, b in enumerate(blocks):
            self.fill(ram, b, 0x100)
            ram.wr(b, 4, blocks[i + 1] if i + 1 < nblocks else (blocks[0] if cyclic else 0))
            ident = [4096, 0, 0, 0, 4096, 0, 0, 0, 4096]
            if rng.random() < 0.3:
                ident = [_h16(self.r16()) for _ in range(9)]
            for j, v in enumerate(ident):
                ram.wr(b + 0x3C + 2 * j, 2, v & 0xFFFF)
            for off in (0x50, 0x54, 0x58):
                ram.wr(b + off, 4, rng.choice([0, 100, 0xFFFFFF00, rng.randrange(-300, 300) & 0xFFFFFFFF, rng.getrandbits(32)]))
            ram.wr(b + 0xB0, 2, rng.choice([1, 8, 16, 32, 64, 0xFFFF, rng.getrandbits(16), 0 if zero_cell else 16]))
            ram.wr(b + 0xB2, 2, rng.choice([1, 8, 16, 32, 64, 0xFFFF, rng.getrandbits(16), 0 if zero_cell else 16]))
            ram.wr(b + 0xB4, 2, rng.choice([4, 8, 16, 100, rng.getrandbits(16)]))
            ram.wr(b + 0xB6, 2, rng.choice([4, 8, 16, 100, rng.getrandbits(16)]))
            ram.wr(b + 0xB8, 4, self.AREA + 0x10000)
            for off in (0xBC, 0xBE, 0xC0):
                ram.wr(b + off, 2, rng.choice([0, 0xFFFF, 5, 0xFF00, rng.getrandbits(16)]))
            ram.wr(b + 0xC2, 2, rng.choice([0, 1, 1, 1, 0xFFFF, rng.getrandbits(16)]))
        ram.wr(0x80065050, 4, blocks[0] if nblocks else 0)
        return blocks

    def test_floor_find(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(4000):
            ram = self.base.copy()
            self.noise(ram)
            ram.pgxp = rng.random() < 0.04
            nb = rng.choice([0, 1, 2, 3, 3, 4, 5, 6])
            kind = rng.random()
            blocks = self.floor_world(ram, nb, zero_cell=kind < 0.08)
            point = A + 0x40 * rng.randrange(0, 8)
            for j in range(3):
                ram.wr(point + 4 * j, 4, rng.choice([0, 10, 0xFFFFFFF0, rng.randrange(-200, 200) & 0xFFFFFFFF, self.v32()]))
            out = rng.choice([0, 0, A + 0x1000 + 4 * rng.randrange(0, 4), A + 0x1000])
            bo = rng.choice([0, A + 0x1100, A + 0x1100, point, point + 4, A + 0x1000 + 8])
            if blocks and rng.random() < 0.1:                       # the out vector or the block pointer inside a block
                out = blocks[0] + 4 * rng.randrange(0x14, 0x30)
            if blocks and rng.random() < 0.1:
                bo = blocks[-1] + 4 * rng.randrange(0, 0x30)
            if rng.random() < 0.15:
                out = point + 4 * rng.randrange(-3, 4)
            sub = rng.choice([0, A + 0x1200, A + 0x1201, blocks[0] + 5 if blocks else 0, point + 2])
            ram.wr(A + 0x1000 + 8, 4, rng.choice([0xFD8F0000, 0, 0xFFFFFF00, 0x7FFFFFFF, 0x80000000]))
            sp = rng.choice([self.SP, self.SP, 0x80150000, 0x50])        # sp = 0x50: sp - 80 is 0, the original's fallback s1 = sp + 32
            r = self.chk(ram, 0x800278AC, (point, out, bo, sub), "mmr_floor_find", "b13_floor_find", cargs=(sp, point, out, bo, sub), sp=sp,
                         ignore=((sp - 0x200, sp),), spy=False)
            seen.add((nb > 0, r is None, r != 0 if r is not None else None))
        self.assertTrue({(False, False, False), (True, True, None), (True, False, True), (True, False, False)} <= seen, seen)
        self.assert_all_executed("b13_floor_find", 0x800278AC)

    def test_floor_find_cyclic_and_long(self):
        """A list that never ends: the original never returns (the interpreter gives up), the C declines and leaves everything as it
        was; a list of more than 400 blocks is declined the same way (the original runs it)."""
        rng = self.rng
        ram = self.base.copy()
        self.noise(ram)
        blocks = self.floor_world(ram, 3, cyclic=True)
        for b in blocks:
            ram.wr(b + 0xC2, 2, 0)
        probe = ram.copy()
        out = ctypes.c_uint32(0)
        self.assertEqual(self.c("mmr_floor_find")(ctypes.byref(probe.guest()), self.SP, self.AREA, 0, 0, 0, ctypes.byref(out)), 0)
        self.assertTrue(probe.m == ram.m and probe.gx.d == ram.gx.d and probe.gx.c == ram.gx.c)
        with self.assertRaises(AssertionError):
            run_mips(ram.copy(), 0x800278AC, (self.AREA, 0, 0, 0), limit=self.LIMIT)
        # 401 blocks without a matrix: the original returns, the C declines at the cap
        ram = self.base.copy()
        self.noise(ram)
        n = 401
        for i in range(n):
            b = 0x80100000 + 0x20 * i
            ram.wr(b, 4, b + 0x20 if i + 1 < n else 0)
            ram.wr(b + 0xC2, 2, 0)
        ram.wr(0x80065050, 4, 0x80100000)
        probe = ram.copy()
        self.assertEqual(self.c("mmr_floor_find")(ctypes.byref(probe.guest()), self.SP, self.AREA, 0, 0, 0, ctypes.byref(out)), 0)
        self.assertTrue(probe.m == ram.m)
        want = run_mips(ram.copy(), 0x800278AC, (self.AREA, 0, 0, 0), limit=400000)
        self.assertEqual(want, 0)
        # 400 blocks is still done in C
        ram.wr(0x80100000 + 0x20 * 399, 4, 0)
        probe = ram.copy()
        self.assertEqual(self.c("mmr_floor_find")(ctypes.byref(probe.guest()), self.SP, self.AREA, 0, 0, 0, ctypes.byref(out)), 1)
        self.assertEqual(out.value, 0)

    # ---- SwayApply ----

    def sway_world(self, ram, state, out):
        rng = self.rng
        for off, vals in ((0x00, [0, 1, 1, rng.getrandbits(32)]), (0x04, [rng.getrandbits(32), rng.randrange(0, 100000)]),
                          (0x08, [rng.randrange(-4000, 4000) & 0xFFFFFFFF, rng.getrandbits(32), 0x1000]),
                          (0x0C, [rng.randrange(-200, 200) & 0xFFFFFFFF, rng.getrandbits(32)]),
                          (0x10, [1, 4, 16, 100, 0x1000, 0xFFFFFFFF, rng.randrange(1, 5000), rng.getrandbits(32), 0 if rng.random() < 0.03 else 7]),
                          (0x14, [rng.getrandbits(32), rng.randrange(0, 100000)]),
                          (0x18, [rng.randrange(-4000, 4000) & 0xFFFFFFFF, 0x1000, rng.getrandbits(32)]),
                          (0x1C, [rng.randrange(-200, 200) & 0xFFFFFFFF, rng.getrandbits(32)]),
                          (0x20, [1, 4, 16, 100, 0x1000, 0xFFFFFFFF, rng.randrange(1, 5000), rng.getrandbits(32), 0 if rng.random() < 0.03 else 9]),
                          (0x24, [rng.randrange(-4000, 4000) & 0xFFFFFFFF, 0x1000, rng.getrandbits(32), 6021, 0x1000])):
            ram.wr(0x80064F80 + off, 4, rng.choice(vals))
        ram.wr(0x80064F80, 4, rng.choice([0, 0, 1, rng.getrandbits(32)]))
        for j in range(3):
            ram.wr(state + 4 * j, 4, rng.choice([rng.randrange(-100000, 100000) & 0xFFFFFFFF, rng.getrandbits(32), 0, 0x80000000, 0xFFFFFFFF,
                                                 rng.randrange(0, 50)]))

    def test_sway_apply(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(6000):
            ram = self.base.copy()
            self.noise(ram)
            state = A + 4 * rng.randrange(0, 20)
            out = rng.choice([0, 0, A + 0x100 + 2 * rng.randrange(0, 8)])
            self.sway_world(ram, state, out)
            if rng.random() < 0.06:                      # the table itself holds 6021 where the sine is read
                for j in range(0, 0x1000, 1):
                    if rng.random() < 0.002:
                        ram.wr(0x80017CC0 + 2 * j, 2, 6021)
            if rng.random() < 0.05:                      # aliasing: the state, the output and the globals overlap
                state = rng.choice([0x80064F80, 0x80064F84, 0x80064F7C - 8, 0x80064F8C, 0x80064F90 - 8, 0x80064FA0 - 8, 0x80064F94 - 4])
                ram.wr(state + 4 * rng.randrange(0, 3), 4, rng.getrandbits(32))
                out = rng.choice([0, 0x80064F88, 0x80064F8C + 2, 0x80064F90, state, state + 2, state + 6, 0x80064F94])
            sp = rng.choice([self.SP, 0x80150000])
            r = self.chk(ram, 0x80023990, (state, out), "mmr_sway_apply", "b13_sway_apply", sp=sp, ignore=((sp - 56, sp),), spy=True)
            seen.add((out != 0, r is None))
        self.assertEqual(seen, {(True, False), (False, False), (True, True), (False, True)})
        self.assert_all_executed("b13_sway_apply", 0x80023990)

    # ---- SpritePacketBuild ----

    def packet_world(self, ram, desc, sub, pts, col, ot_arg_sp):
        rng = self.rng
        self.fill(ram, desc, 0x40)
        ram.wr(desc + 20, 4, rng.getrandbits(32))
        ram.wr(desc + 24, 4, rng.getrandbits(32) if rng.random() < 0.5 else rng.choice([0x20100302, 0x00FF00FF, 0x0F0F0F0F, 0xFF00FF00]))
        if sub:
            ram.wr(sub, 4, rng.choice([rng.getrandbits(32), 0x00040003, 0x0000FFFF, 0xFFFFFFFF, 0x7F80]))
            ram.wr(sub + 4, 4, rng.choice([rng.getrandbits(32), 0x00100010, 0x00010001, 0x0, 0xFF00FF, 0x01010101]))
        for k in range(2):
            ram.wr(pts + 4 * k, 4, rng.getrandbits(32))
        mode = rng.choice([0, 1, 64, 100, 127, 128, 128, 128, 129, 130, 200, 255, rng.randrange(1, 256), rng.randrange(1, 256)])
        ram.wr(col, 4, (mode << 24) | rng.getrandbits(24) if rng.random() < 0.9 else rng.getrandbits(32))
        ram.wr(0x80079250, 4, rng.choice([0x80100000, 0x80100100, 0x80120000, 0x7FFFFF00, 0x7FFFFFF0, 0xFFFFF000, 0x80000000, rng.getrandbits(32)]))
        ram.wr(0x80068AFC, 4, rng.choice([0x80150000, 0x80150100, 0x80160000, 0x7FFFFFE4, 0x7FFFFFE3, 0x7FFFFFC8, 0x7FFFFFC7, 0x7FFFFFA9,
                                          rng.getrandbits(32), 0x80170000]))
        ram.wr(0x80068B00, 4, rng.choice([0, 5, 0x7FFFFFFF, 0x7FFFFFFE, 0x7FFFFFFD, rng.getrandbits(32), 100]))

    def test_sprite_packet_build(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(8000):
            ram = self.base.copy()
            self.noise(ram)
            desc, sub, pts, col = A, (A + 0x80 if rng.random() < 0.5 else 0), A + 0x100, A + 0x180
            self.packet_world(ram, desc, sub, pts, col, 0)
            ot = rng.choice([0, 1, 5, 100, 0x3FF, rng.getrandbits(8), rng.getrandbits(32), 0x1FFFFFFF, 0x20000000, 0xFFFFFFFF])
            if rng.random() < 0.1:                      # the packet area, the OT head and the inputs overlap
                ram.wr(0x80068AFC, 4, rng.choice([desc - 8, desc + 0x10, pts - 4, col - 12, A + 0x80]))
                ram.wr(0x80079250, 4, rng.choice([desc - 164, desc + 12, pts - 164 - 0x20]))
            slot = (ram.rd(0x80079250, 4) + ((ot << 2) & 0xFFFFFFFF) + 164) & 0xFFFFFFFF
            if self.unsafe(slot) or self.unsafe(ram.rd(0x80068AFC, 4), 120):
                ot = 1
                ram.wr(0x80079250, 4, 0x80120000)
                ram.wr(0x80068AFC, 4, 0x80150000)
            r = self.chk(ram, 0x80048B58, (desc, sub, pts, col), "mmr_sprite_packet_build", "b13_sprite_packet_build", stack=(ot,),
                         cargs=(desc, sub, pts, col, ot))
            seen.add(r is None)
        self.assertEqual(seen, {True, False})
        self.assert_all_executed("b13_sprite_packet_build", 0x80048B58)

    # ---- the 3D sprite macros ----

    S3D = {"begin": (0x8002121C, "mmr_sprite3d_begin", "nov0"), "point": (0x800212C8, "mmr_sprite3d_point", "out"),
           "tri": (0x80021370, "mmr_sprite3d_triangle", "nov0"), "add": (0x800213A8, "mmr_sprite3d_triangle_add", "out"),
           "end": (0x80021464, "mmr_sprite3d_end", "out")}

    def proj_state(self, ram, sp=None):
        """A GTE state that projects: mostly the identity rotation, H, offsets and the depth factors of a screen, with edge values."""
        rng = self.rng
        c = ram.gx.c
        c[0] = rng.choice([0x1000, 0x1000, 0x1000, rng.getrandbits(32)])
        c[1] = rng.choice([0, 0, rng.getrandbits(32), 0x10000000])
        c[2] = rng.choice([0x1000, 0x1000, rng.getrandbits(32)])
        c[3] = rng.choice([0, 0, rng.getrandbits(32)])
        c[4] = rng.choice([0x1000, 0x1000, rng.getrandbits(32), 0x1800])
        for r in (5, 6, 7):
            c[r] = rng.choice([0, 0, 0, 100, 0xFFFFFF00, rng.randrange(-3000, 3000) & 0xFFFFFFFF, self.v32()])
        c[24] = rng.choice([(rng.randrange(-300, 300) << 16) & 0xFFFFFFFF, rng.getrandbits(32), 0x00800000])
        c[25] = rng.choice([(rng.randrange(-300, 300) << 16) & 0xFFFFFFFF, rng.getrandbits(32), 0x00780000])
        c[26] = rng.choice([0x100, 0x200, 0x400, 0x800, 0xFFFF, rng.getrandbits(16), 0x1FF, 0x8000])
        c[27] = rng.choice([0, 0xFFFFFF00, 0x100, rng.getrandbits(16)])
        c[28] = rng.choice([0, 0x1000000, self.v32()])
        c[29] = rng.choice([0x155, 0x400, 0x200, 0x7FFF, 0xFFFF8000, 0, rng.getrandbits(16)])
        for i, w in enumerate((0x80064C54, 0x80064C56, 0x80064C58)):
            ram.wr(w, 2, rng.choice([[0x100, 0x80, 0x200, 0x500, 0, rng.getrandbits(16)], [0xFFFF, 0xFFF, 0x7FF, 0x3FF, 0x7FFF],
                                     [0, 0x20, 0x100, 0x400, rng.getrandbits(16)]][i]))

    def begin_args(self, ram, sp):
        rng = self.rng
        A = self.AREA
        vec = A + 4 * rng.randrange(0, 20)
        z = rng.choice([rng.randrange(0, 0x4000), rng.randrange(0, 0xFFFF), 0, 1, 0x7FFF, 0x8000, 0xFFFF, rng.getrandbits(32),
                        rng.randrange(0, 0x3000)])
        ram.wr(vec, 4, rng.choice([rng.getrandbits(32), rng.randrange(-300, 300) & 0xFFFF, 0]))
        ram.wr(vec + 4, 4, rng.choice([rng.getrandbits(32), rng.randrange(-300, 300) & 0xFFFF, 0]))
        ram.wr(vec + 8, 4, z)
        base = rng.choice([0, 1, 0x7FFFFFFF, 0x80000000, rng.getrandbits(32), rng.randrange(0, 0x800), 0xFFFFFFFF])
        tex = rng.choice([0, 0, A + 0x100 + 4 * rng.randrange(0, 20)])
        if tex:
            ram.wr(tex + 20, 4, rng.choice([0, 0x7FFFFFFF, 0x7FFFFFC0, rng.getrandbits(32), 0x1000, 0x80000000, 0xFFFFFFFF]))
            ram.wr(tex + 24, 4, rng.getrandbits(32))
        idx = rng.choice([0, 1, 2, 3, 7, 0xFFFFFFFF, 0x3FFFFFF, 0x4000000, 0x7FFFFFF, rng.getrandbits(32)])
        return (vec, base, tex, idx)

    def stack_noise(self, ram, sp):
        self.fill(ram, sp - 0x500, 0x500)

    SPS = [0x801F0000, 0x801F0000, 0x801F0000, 0x80150000, 0x80150000 + 8, 0x80064C90, 0x80064C94, 0x80064CB0, 0x80000010, 0x80000037,
           0x80000038, 0x7FFFFFC8, 0x801FF000]

    def test_sprite3d_begin(self):
        rng = self.rng
        seen = set()
        for k in range(8000):
            ram = self.base.copy()
            self.noise(ram)
            self.proj_state(ram)
            ram.pgxp = rng.random() < 0.04
            sp = rng.choice(self.SPS) if rng.random() < 0.3 else self.SP
            self.stack_noise(ram, sp)
            args = self.begin_args(ram, sp)
            r = self.chk(ram, 0x8002121C, args, "mmr_sprite3d_begin", "b13_sprite3d_begin", mode="nov0", cargs=(sp,) + args, sp=sp)
            seen.add(r is None)
        self.assertEqual(seen, {True, False})
        self.assert_all_executed("b13_sprite3d_begin", 0x8002121C)

    def test_sprite3d_point(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(8000):
            ram = self.base.copy()
            self.noise(ram)
            self.proj_state(ram)
            ram.pgxp = rng.random() < 0.04
            sp = rng.choice(self.SPS) if rng.random() < 0.3 else self.SP
            self.stack_noise(ram, sp)
            cnt = rng.choice([0, 1, 2, 3, 10, 100, 254, 255, rng.getrandbits(8)])
            ram.wr(sp - 14, 1, cnt)
            ram.wr(sp - 13, 1, 0 if rng.random() < 0.95 else rng.randrange(1, 256))
            ram.wr(sp - 16, 2, rng.choice([0x100, 0x200, 0x7FFF, 0x8000, rng.getrandbits(16), 0x0FF]))
            ram.wr(sp - 12, 4, rng.choice([0, 0x100, 0x7FFFFFFF, 0x7FFFFFF0, 0x80000000, 0xFFFFFFFF, rng.getrandbits(32), 0x7FFFFFE0]))
            vec = A + 4 * rng.randrange(0, 20)
            ram.wr(vec, 4, rng.choice([rng.getrandbits(32), rng.randrange(-300, 300) & 0xFFFF, 0]))
            ram.wr(vec + 4, 4, rng.choice([rng.getrandbits(32), rng.randrange(-300, 300) & 0xFFFF, 0]))
            ram.wr(vec + 8, 4, rng.choice([rng.getrandbits(32), rng.randrange(0, 0x4000), 0xFFFF]))
            col = A + 0x200 + 4 * rng.randrange(0, 20)
            ram.wr(col, 4, rng.getrandbits(32))
            if rng.random() < 0.15:                              # the colour word or the vector overlap the record being written
                rec = sp - 56 - 8 * (cnt + 1)
                col = rec + rng.choice([0, 4, -4, 8])
                if rng.random() < 0.5:
                    vec = rec + rng.choice([0, 4, -4, -8, 8, -12])
                ram.wr(col, 4, rng.getrandbits(32))
            self.stack_noise_below(ram, sp, cnt)
            args = (vec, col)
            r = self.chk(ram, 0x800212C8, args, "mmr_sprite3d_point", "b13_sprite3d_point", cargs=(sp,) + args, sp=sp)
            seen.add(r is None)
        self.assertEqual(seen, {True, False})
        self.assert_all_executed("b13_sprite3d_point", 0x800212C8)

    def stack_noise_below(self, ram, sp, cnt):
        pass

    def test_sprite3d_triangles(self):
        rng = self.rng
        seen = set()
        for k in range(10000):
            ram = self.base.copy()
            self.noise(ram)
            sp = rng.choice(self.SPS) if rng.random() < 0.4 else self.SP
            self.stack_noise(ram, sp)
            ram.wr(sp - 13, 1, rng.choice([0, 1, 254, 255, rng.getrandbits(8)]))
            ram.wr(sp - 2, 2, rng.choice([0, 4, 8, 0xFFFC, 0xFFFF, 0xFFF8, 100, rng.getrandbits(16)]))
            args = (self.rnd(), self.rnd(), self.rnd())
            if rng.random() < 0.5:
                args = (rng.getrandbits(32), rng.getrandbits(32), rng.getrandbits(32))
            r = self.chk(ram, 0x80021370, args, "mmr_sprite3d_triangle", "b13_sprite3d_triangle", mode="nov0", cargs=(sp,) + args, sp=sp)
            seen.add(("tri", r is None))
            r = self.chk(ram, 0x800213A8, args, "mmr_sprite3d_triangle_add", "b13_sprite3d_triangle_add", cargs=(sp,) + args, sp=sp)
            seen.add(("add", r is None))
        self.assertEqual(seen, {("tri", True), ("tri", False), ("add", True), ("add", False)})
        self.assert_all_executed("b13_sprite3d_triangle", 0x80021370)
        self.assert_all_executed("b13_sprite3d_triangle_add", 0x800213A8)

    END_SPS = [0x801F0000] * 6 + [0x80150000, 0x801FF000, 0x80100800]

    def end_world(self, ram, sp, consistent=True):
        """A batch for Sprite3DEnd: n records (4-byte triangles, 8-byte additive ones) below the point records, which lie below
        sp - 56 (8 bytes each), the table words and a primitive area; returns the argument `type`."""
        rng = self.rng
        n = rng.choice([0, 1, 1, 2, 3, 4, 6, 9, 16, rng.randrange(0, 40)])
        base = sp - 56
        np_ = rng.choice([4, 8, 20, 30])
        kinds = [rng.random() < 0.4 for _ in range(n)]                     # True = additive (bit 31 set, 8 bytes)
        total = sum(8 if a else 4 for a in kinds)
        self.fill(ram, base - 8 * 70 - 8 * 40, 8 * 70 + 8 * 40 + 56 + 0x40)
        pos = base - 8 * np_
        for a in kinds:                                                      # records below the points, in creation order
            pos -= 8 if a else 4
            if a:
                ram.wr(pos, 4, 0x80000000 | rng.getrandbits(31))
                ram.wr(pos + 4, 4, rng.getrandbits(32))
            else:
                ia = [rng.randrange(0, np_) for _ in range(3)]
                ram.wr(pos, 4, ia[0] | (ia[1] << 8) | (ia[2] << 16) | (rng.getrandbits(7) << 24 if rng.random() < 0.3 else 0))
        nb = n if consistent else rng.choice([n, rng.getrandbits(8), 0, 255])
        ram.wr(sp - 13, 1, nb)
        # the record bytes: consistent, or any value; one that lets the walk (up to 8 bytes per record) reach the frame the original
        # saves its registers in makes the original read them back as records, which the C declines
        ram.wr(sp - 2, 2, 8 * np_ + total if consistent else rng.choice([rng.randrange(8 * max(nb, 1) + 64, 0x4000), 0, 4, 8, 36, 40,
                                                                          rng.randrange(0, 0x100), rng.randrange(0, 8 * max(nb, 1) + 64)]))
        ram.wr(sp - 14, 1, np_ if consistent else rng.getrandbits(8))
        ram.wr(sp - 16, 2, rng.choice([0, 0x100, 0x10, 0x7FFF, 0xFF00, rng.getrandbits(16), 0x200]))
        ram.wr(sp - 8, 4, rng.choice([rng.getrandbits(32), 0x00040003, 0x7FFF8000, 0x7FFF7FFF, 0x80008000, 0xFFFFFFFF]))
        ram.wr(sp - 4, 2, rng.choice([rng.getrandbits(16), 0x0200, 0x7FFF, 0x8000, 0xFFFF]))
        ptr = rng.choice([0x80170000, 0x80170004, 0x80170100, base - 8 * 30 + 4 * rng.randrange(0, 20) if sp > 0x80180000 else 0x80170800,
                          0x7FFFFFC0, 0x7FFFFFD8, 0x80000010, 0x80120000 + 4 * rng.randrange(0, 0x8000), 0x80170000 + 4 * rng.randrange(0, 64)])
        size = 40 * max(n, 1)
        ram.wr(0x80068AFC, 4, ptr)
        ram.wr(0x80068B00, 4, rng.choice([0, 7, 0x7FFFFFFF, 0x7FFFFFFE, rng.getrandbits(32), 100]))
        tbase = rng.choice([0x80140000, 0x80150400, 0x80158000, ptr + 1280, ptr + 4 * rng.randrange(0, 400), 0x7FFFFFF0, 0x7FFFF000,
                            0x80300000, 0x80120000 + 4 * rng.randrange(0, 0x8000)])
        ram.wr(0x8007924C, 4, tbase)
        room = rng.choice([ptr + size + rng.choice([-50, -1, 0, 1, 39, 40, 4000, 0x10000]), 0x7FFFFFFF, 0x80000000, 0, 1, 0xFFFFFFFF,
                           rng.getrandbits(32), ptr + 40 * 300])
        ram.wr(0x8007924C + 8, 4, room & 0xFFFFFFFF)
        return rng.choice([128, 128, 129, 130, 200, 255, 127, 1, 0, 0x7FFFFFFF, 0x80000000, 0x80000050, 129, 160, rng.getrandbits(32)])

    def test_sprite3d_end(self):
        rng = self.rng
        seen = set()
        outcomes = set()
        for k in range(12000):
            ram = self.base.copy()
            self.noise(ram)
            self.proj_state(ram)
            ram.pgxp = rng.random() < 0.03
            sp = rng.choice(self.END_SPS)
            typ = self.end_world(ram, sp, consistent=rng.random() < 0.75)
            t9 = rng.getrandbits(32)
            ram.wr(0x80068B00, 4, ram.rd(0x80068B00, 4))
            regs = {25: t9}
            nb, at = ram.rd(sp - 13, 1), ram.rd(sp - 2, 2)
            r = self.chk(ram, 0x80021464, (typ,), "mmr_sprite3d_end", "b13_sprite3d_end", cargs=(sp, typ, t9), sp=sp, regs=regs,
                         ignore=((sp - 56, sp - 16),),
                         frame_ok=2 if abs(((ram.rd(0x80068AFC, 4) - sp + 0x80000000) & 0xFFFFFFFF) - 0x80000000) < 0x4000 else 1)
            outcomes.add(None if r is None else ram.rd(sp - 13, 1) == 0)
            seen.add(r is None)
        self.assertEqual(seen, {True, False})
        self.assert_all_executed("b13_sprite3d_end", 0x80021464)

    # ---- the whole macro sequence: the original, and the C with the original as the fallback of every declined step ----

    def run_step(self, ram, step, sp, use_c, regs):
        """One call of a macro on `ram` in place. use_c: the C, falling back to the original when it declines (as the plugin does)."""
        name, args = step
        entry, cname, mode = self.S3D[name]
        if use_c:
            out = ctypes.c_uint32(0)
            cargs = [sp] + list(args)
            if name == "end":
                cargs = [sp, args[0], regs[25]]
            a = [ctypes.byref(ram.guest())] + cargs
            if mode == "out":
                a.append(ctypes.byref(out))
            if self.c(cname)(*a):
                return
        run_mips(ram, entry, args, limit=self.LIMIT, trap=True, sp=sp, regs=regs)

    def test_sprite3d_sequences(self):
        """Begin, points, triangles (4- and 8-byte), End run as a game would: all through the original, and through the C with the
        original as the fallback of a declined step; memory (the stack below sp included), v0 and the GTE must agree."""
        rng = self.rng
        A = self.AREA
        took = 0
        for k in range(1500):
            ram = self.base.copy()
            self.noise(ram)
            self.proj_state(ram)
            ram.pgxp = rng.random() < 0.05
            sp = rng.choice([self.SP, self.SP, 0x80150000, 0x801FF000])
            self.stack_noise(ram, sp)
            self.fill(ram, A, 0x600)
            ram.wr(0x80068AFC, 4, 0x80170000 + 4 * rng.randrange(0, 64))
            ram.wr(0x80068B00, 4, rng.randrange(0, 100))
            ram.wr(0x8007924C, 4, 0x80140000 + 0x1000 * rng.randrange(0, 4))
            ram.wr(0x8007924C + 8, 4, 0x80190000)
            steps = []
            args = self.begin_args(ram, sp)
            steps.append(("begin", (args[0], args[1] & 0xFF, 0, 0)))
            n = rng.randrange(0, 12)
            for j in range(n):
                vec = A + 0x100 + 12 * j
                ram.wr(vec, 4, rng.randrange(-300, 300) & 0xFFFF | (rng.randrange(-300, 300) << 16) & 0xFFFFFFFF)
                ram.wr(vec + 4, 4, 0)
                ram.wr(vec + 8, 4, rng.randrange(0, 0x1000))
                steps.append(("point", (vec, A + 0x400 + 4 * j)))
            for j in range(rng.randrange(1, 8)):         # at least one triangle: a batch of none makes End read its own register save area
                if rng.random() < 0.5:
                    steps.append(("tri", (rng.randrange(0, 8) | rng.randrange(0, 8) << 8 | rng.randrange(0, 8) << 16, 0, 0)))
                    steps[-1] = ("tri", (rng.randrange(0, 8), rng.randrange(0, 8), rng.randrange(0, 8)))
                else:
                    steps.append(("add", (rng.getrandbits(32), rng.getrandbits(32), rng.getrandbits(32))))
            steps.append(("end", (rng.choice([128, 129, 130, 130]),)))
            regs = {25: rng.getrandbits(32)}
            ref = ram.copy()
            try:
                for st in steps:
                    self.run_step(ref, st, sp, False, regs)
            except AssertionError:
                continue                                                         # a sequence the original itself cannot run
            got = ram.copy()
            for st in steps:
                self.run_step(got, st, sp, True, regs)
            lo, hi = sp - 56, sp - 16
            ref.m[lo & 0x1FFFFF:hi & 0x1FFFFF] = got.m[lo & 0x1FFFFF:hi & 0x1FFFFF]
            diff = [i for i in range(0, Ram.SIZE, 4) if got.m[i:i + 4] != ref.m[i:i + 4]][:8] if got.m != ref.m else []
            self.assertEqual(got.m == ref.m, True, "sequence %d (sp %08X, steps %s): memory differs at %s" % (k, sp, steps, ["%08X: want %08X have %08X" % (0x80000000 + i, int.from_bytes(ref.m[i:i + 4], "little"), int.from_bytes(got.m[i:i + 4], "little")) for i in diff]))
            self.assertEqual((got.gx.d, got.gx.c), (ref.gx.d, ref.gx.c), "sequence %d: GTE words differ" % k)
            took += 1
        self.assertGreater(took, 800)

    # ---- the GTE model: RTPS, AVSZ3, SZ words, OTZ ----

    def test_gte_model_runtime_batch13(self):
        """The model against the REAL gte.cpp for the instructions batch 13 issues: lwc2 (plain store of $0, the helper for $1), RTPS
        with sf 1 / lm 0 (and the other sf / lm), mfc2 of SZ2 / SZ3 / OTZ, swc2 of SXY2, mtc2 of SZ1..SZ3, AVSZ3. All 64 words and the
        values read, on states with edge values and on states that project; the flag bits seen are tracked: every flag RTPS and AVSZ3
        can raise is raised by some case."""
        lib = self.real_gte
        if lib is None:
            self.skipTest("no C++ compiler, or gte.cpp did not build")
        rng = self.rng
        bad = []
        flags = 0
        avflags = 0
        for n in range(24000):
            g = Gte()
            self.noise_gte(g)
            kind = n % 4
            if kind in (1, 3):                                   # a state that projects
                g.c[0] = rng.choice([0x1000, rng.getrandbits(32) & 0x0FFF0FFF, rng.getrandbits(32)])
                g.c[1] = rng.choice([0, rng.getrandbits(32) & 0x0FFF0FFF, rng.getrandbits(32)])
                g.c[2] = rng.choice([0x1000, rng.getrandbits(32) & 0x0FFF0FFF])
                g.c[3] = rng.choice([0, rng.getrandbits(32) & 0x0FFF0FFF])
                g.c[4] = rng.choice([0x1000, rng.getrandbits(16)])
                for r in (5, 6, 7):
                    g.c[r] = rng.choice([0, rng.randrange(0, 0x2000), self.v32()])
                g.c[24] = rng.choice([(rng.randrange(-300, 300) << 16) & 0xFFFFFFFF, self.v32()])
                g.c[25] = rng.choice([(rng.randrange(-300, 300) << 16) & 0xFFFFFFFF, self.v32()])
                g.c[26] = rng.choice([100, 0x200, 0x400, 0xFFFF, rng.getrandbits(16), 0x8000, 0x7FFF])
                g.c[27] = rng.choice([0, 0x100, 0xFFFF, rng.getrandbits(16), 0xFFFFFF00])
                g.c[28] = rng.choice([0, 0x1000000, self.v32()])
            if kind in (0, 1):
                cmd = rng.choice([0x0180001, 0x0180001, 0x0180001, 0x0100001, 0x0180401, 0x0100401])
                ops = [('mtc2d', 0, self.v32()), ('mtc2', 1, self.v32() if kind == 0 else self.v32() & 0x7FFF if rng.random() < .5 else self.v32()),
                       ('cop2', cmd), ('mfc2h', 19), ('mfc2h', 18), ('swc2', 14), ('mfc2h', 7)]
            else:
                ops = [('mtc2', 17, self.v32()), ('mtc2', 18, self.v32()), ('mtc2', 19, self.v32()), ('cop2', 0x158002D), ('mfc2h', 7)]
            want = run_real_gte(lib, g, ops)
            have = model_run(g.copy(), ops)
            if (want[0], want[1], want[2]) != (have[0], have[1], have[2]):
                bad.append(n)
            elif kind in (0, 1):
                flags |= want[1][31]
            else:
                avflags |= want[1][31]
        self.assertEqual(bad[:5], [])
        for bit in (12, 13, 14, 15, 16, 17, 18, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31):
            self.assertTrue(flags >> bit & 1, "no case raised RTPS flag bit %d" % bit)
        for bit in (15, 16, 18, 31):
            self.assertTrue(avflags >> bit & 1, "no case raised AVSZ3 flag bit %d" % bit)

    def test_gte_model_divide_all(self):
        """The reciprocal of the model (the spec's table and two Newton steps) against the real runtime for EVERY SZ3 (1..0xFFFF)
        and several H: MAC0 = DQA * (H / SZ3 as RTPS computes it) with DQA = 1, DQB = 0, V = (0, 0, SZ3) and the identity matrix."""
        lib = self.real_gte
        if lib is None:
            self.skipTest("no C++ compiler, or gte.cpp did not build")
        rng = self.rng
        for h in (0x1, 0x100, 0x2AA, 0x400, 0x8000, 0xFFFF, rng.randrange(1, 0x10000)):
            for z in range(0, 0x10000):
                g = Gte()
                g.c[4] = 0x1000
                g.c[26] = h
                g.c[27] = 1
                ops = [('mtc2d', 0, 0), ('mtc2', 1, z), ('cop2', 0x0180001)]
                want = run_real_gte(lib, g, ops)
                have = model_run(g.copy(), ops)
                if want[0] != have[0] or want[1] != have[1]:
                    self.fail("divide differs for H=%X SZ3=%X: real MAC0 %08X flag %08X, model %08X %08X" % (h, z, want[0][24], want[1][31], have[0][24], have[1][31]))
            # and the closed form of the quotient for a few SZ3: within 1 of the exact (H * 0x20000 / SZ3 + 1) / 2 when it does not overflow
        g = Gte()
        for h, z in ((0x400, 0x800), (0x400, 0x1000), (0x2000, 0x100), (0x7FFF, 0x4000)):
            q, fl = g.divide(h, z, 0)
            exact = min(0x1FFFF, (h * 0x20000 // z + 1) // 2)
            if h < 2 * z:
                self.assertLessEqual(abs(q - exact), 1, (h, z))
                self.assertEqual(fl, 0)

    def test_gte_model_rtps_formula(self):
        """RTPS and AVSZ3 of the model against closed forms with their edges (written without the model's own code)."""
        def project(rt, tr, v, h, ofx, ofy, dqa, dqb, sf=1, lm=0):
            g = Gte()
            hh = [x & 0xFFFF for row in rt for x in row]
            for kk in range(4):
                g.ctc2(kk, hh[2 * kk] | (hh[2 * kk + 1] << 16))
            g.ctc2(4, hh[8])
            for i in range(3):
                g.ctc2(5 + i, tr[i] & 0xFFFFFFFF)
            g.ctc2(24, ofx & 0xFFFFFFFF)
            g.ctc2(25, ofy & 0xFFFFFFFF)
            g.ctc2(26, h)
            g.ctc2(27, dqa & 0xFFFF)
            g.ctc2(28, dqb & 0xFFFFFFFF)
            g.mtc2(0, (v[0] & 0xFFFF) | ((v[1] & 0xFFFF) << 16))
            g.mtc2(1, v[2] & 0xFFFF)
            g.cop2(0x0000001 | (sf << 19) | (lm << 10))
            return g
        ident = [[4096, 0, 0], [0, 4096, 0], [0, 0, 4096]]
        # the screen point of a vertex at depth z = 0x400 with H = 0x400: q = H / z = 1.0 -> 0x10000, SX = (OFX + x * q) >> 16 = x
        g = project(ident, [0, 0, 0], (100, -50, 0x400), 0x400, 0, 0, 0, 0x1000)
        self.assertEqual((_h16(g.d[14]), _h16(g.d[14] >> 16)), (100, -50))
        self.assertEqual(g.d[19], 0x400)                                   # SZ3 = MAC3 >> 12 = z
        self.assertEqual(g.d[24], 0x1000)                                  # MAC0 = DQA * q + DQB
        self.assertEqual(g.c[31], 0)
        # a vertex behind the camera (z = 0): SZ3 = 0, the divide overflows (flag bit 17), q = 0x1FFFF, the point saturates
        g = project(ident, [0, 0, 0], (1000, -1000, 0), 0x400, 0, 0, 1, 0)
        self.assertEqual(g.d[19], 0)
        self.assertEqual(g.c[31] & 0xFFFFF000, 0x80000000 | (1 << 17) | (1 << 14) | (1 << 13))
        self.assertEqual((_h16(g.d[14]), _h16(g.d[14] >> 16)), (0x3FF, -0x400))
        self.assertEqual(g.d[24], 0x1FFFF)
        # SZ3 above 0xFFFF clamps (flag 18) and negative clamps to 0
        g = project(ident, [0, 0, 0x10000], (0, 0, 0), 0x400, 0, 0, 0, 0)
        self.assertEqual(g.d[19], 0xFFFF)
        self.assertTrue(g.c[31] >> 18 & 1)
        g = project(ident, [0, 0, -0x1000], (0, 0, 0x100), 0x400, 0, 0, 0, 0)
        self.assertEqual(g.d[19], 0)
        self.assertTrue(g.c[31] >> 18 & 1)
        # the FIFOs shift: three projections leave SZ1..SZ3 and SXY0..2 of the three vertices
        g = Gte()
        g.ctc2(0, 0x1000)
        g.ctc2(2, 0x1000)
        g.ctc2(4, 0x1000)
        g.ctc2(26, 0x400)
        zs = []
        for z in (0x500, 0x600, 0x700):
            g.mtc2(0, 0)
            g.mtc2(1, z)
            g.cop2(0x0180001)
            zs.append(z)
        self.assertEqual(g.d[17:20], zs)
        self.assertEqual(g.d[16], 0)
        # sf = 0: MAC = RT * V + TR * 4096 without the shift, SZ3 still MAC3 >> 12
        g = project(ident, [0, 0, 0], (3, 4, 0x10), 0x400, 0, 0, 0, 0, sf=0)
        self.assertEqual([_w32(x) for x in g.d[25:28]], [3 * 4096, 4 * 4096, 0x10 * 4096])
        self.assertEqual(g.d[19], 0x10)
        self.assertEqual([_h16(x) for x in g.d[9:12]], [3 * 4096, 4 * 4096, 0x7FFF])
        self.assertEqual(g.c[31] >> 22 & 1, 0)                             # IR3's flag comes from MAC3 >> 12 = 16: in range
        # IR3 with lm = 1: a negative MAC3 clamps to 0, the flag 22 is still the lm = 0 one (MAC3 >> 12 in range: no flag)
        g = project(ident, [0, 0, 0], (0, 0, -5), 0x400, 0, 0, 0, 0, lm=1)
        self.assertEqual((_h16(g.d[11]), g.c[31] >> 22 & 1), (0, 0))
        # AVSZ3: OTZ = ZSF3 * (SZ1 + SZ2 + SZ3) >> 12
        g = Gte()
        g.ctc2(29, 0x155)
        g.mtc2(17, 0x100)
        g.mtc2(18, 0x200)
        g.mtc2(19, 0x300)
        g.cop2(0x158002D)
        self.assertEqual((g.d[7], _w32(g.d[24]), g.c[31]), ((0x155 * 0x600) >> 12, 0x155 * 0x600, 0))
        g.ctc2(29, 0x7FFF)
        g.mtc2(17, 0xFFFF)
        g.mtc2(18, 0xFFFF)
        g.mtc2(19, 0xFFFF)
        g.cop2(0x158002D)
        self.assertEqual((g.d[7], g.c[31]), (0xFFFF, 0x80000000 | (1 << 16) | (1 << 18)))
        g.ctc2(29, 0x8000)                                                 # negative factor: OTZ clamps to 0, MAC0 negative
        g.cop2(0x158002D)
        self.assertEqual((g.d[7], g.c[31] >> 18 & 1), (0, 1))
        # mtc2 / mfc2 of the SZ words keep the low half, unsigned
        g = Gte()
        g.mtc2(19, 0x12348000)
        self.assertEqual((g.d[19], g.mfc2(19), g.mfc2(18)), (0x8000, 0x8000, 0))

    def test_floor_find_break_decline(self):
        """The original's break inside FloorCellInBlock (a zero cell width) can only happen when FloorFind's own store of the
        candidate point lands on the block's cell width half: out = block + 0xB0, x = 0. The C then declines with the stores
        it made (out, the block pointer, the temporaries) undone and the GTE restored; the original really breaks."""
        A = self.AREA
        for variant in range(6):
            ram = self.base.copy()
            self.noise(ram)
            block = A + 0x4000
            self.fill(ram, block, 0x100)
            ram.wr(block, 4, 0)
            for j, v in enumerate([4096, 0, 0, 0, 4096, 0, 0, 0, 4096]):
                ram.wr(block + 0x3C + 2 * j, 2, v)
            for off in (0x50, 0x54, 0x58, 0xBC, 0xBE, 0xC0):
                ram.wr(block + off, 4 if off < 0x5C else 2, 0)
            ram.wr(block + 0xB0, 2, 16)
            ram.wr(block + 0xB2, 2, 16)
            ram.wr(block + 0xB4, 2, 8)
            ram.wr(block + 0xB6, 2, 8)
            ram.wr(block + 0xB8, 4, A + 0x10000)
            ram.wr(block + 0xC2, 2, 1)
            ram.wr(0x80065050, 4, block)
            point = A + 0x40
            for j, v in enumerate((0, 5, 0xFFFFFFFB)):                 # x = 0, y = 5, z = -5
                ram.wr(point + 4 * j, 4, v)
            sub = A + 0x1200 if variant % 2 else 0
            bo = A + 0x1100
            ram.pgxp = variant >= 4                                    # and the same list while PGXP is on: declined at once
            r = self.chk(ram, 0x800278AC, (point, block + 0xB0, bo, sub), "mmr_floor_find", "b13_floor_find",
                         cargs=(self.SP, point, block + 0xB0, bo, sub), ignore=((self.SP - 0x200, self.SP),))
            self.assertIsNone(r)
        # the same world with the store elsewhere: the C and the original both find the block
        ram.pgxp = False
        r = self.chk(ram, 0x800278AC, (point, A + 0x1000, bo, sub), "mmr_floor_find", "b13_floor_find",
                     cargs=(self.SP, point, A + 0x1000, bo, sub), ignore=((self.SP - 0x200, self.SP),))
        self.assertIsNotNone(r)

    def test_sway_apply_gravity_args(self):
        """Each of the four FixMul calls of SwayApply can receive 6021 as its first argument (the gravity mod would then see the call):
        the sine value of the first two, the first product of the third, the second product of the fourth. The C declines each and
        the original really passes 6021 (the spy FixMul flags it)."""
        A = self.AREA
        sw = 0x80064F80
        for which in range(4):
            ram = self.base.copy()
            self.noise(ram)
            state = A
            for j in range(3):
                ram.wr(state + 4 * j, 4, 0)
            ram.wr(sw + 0x00, 4, 1)                                    # the once-per-frame step was done
            ram.wr(sw + 0x04, 4, 0x400)                                # phases: sin(0x400) = 4096
            ram.wr(sw + 0x14, 4, 0x500)
            ram.wr(sw + 0x10, 4, 1)
            ram.wr(sw + 0x20, 4, 1)
            ram.wr(sw + 0x08, 4, 0x1000)                               # amplitudes
            ram.wr(sw + 0x18, 4, 0x1000)
            ram.wr(sw + 0x24, 4, 0x1000)
            ram.wr(0x80017CC0 + 2 * 0x400, 2, 4096)
            ram.wr(0x80017CC0 + 2 * 0x500, 2, 4096)
            if which == 0:
                ram.wr(0x80017CC0 + 2 * 0x400, 2, 6021)                # FixMul #1: the sine value
            elif which == 1:
                ram.wr(0x80017CC0 + 2 * 0x500, 2, 6021)                # FixMul #2
            elif which == 2:
                ram.wr(sw + 0x08, 4, 6021)                             # #1 gives 6021: it is the first argument of #3
            else:
                ram.wr(sw + 0x18, 4, 6021)                             # #2 gives 6021: #3 gives 6021, the first argument of #4
            for out in (0, A + 0x100):
                r = self.chk(ram, 0x80023990, (state, out), "mmr_sway_apply", "b13_sway_apply", spy=True, ignore=((self.SP - 56, self.SP),))
                self.assertIsNone(r, which)
        # without the 6021 the same world is handled
        ram.wr(sw + 0x18, 4, 0x1000)
        ram.wr(0x80017CC0 + 2 * 0x400, 2, 4096)
        ram.wr(sw + 0x08, 4, 0x1000)
        r = self.chk(ram, 0x80023990, (state, A + 0x100), "mmr_sway_apply", "b13_sway_apply", spy=True, ignore=((self.SP - 56, self.SP),))
        self.assertIsNotNone(r)

    def test_zz_credits(self):
        """Mean instruction count of each original over the cases above (the `credit` of the table): printed, and sane."""
        for tag, counts in sorted(self.icounts.items()):
            if tag.startswith("b13_"):
                mean = sum(counts) / len(counts)
                self.assertGreater(mean, 1)
                print("CREDIT %s %d (%d cases)" % (tag, round(mean), len(counts)))
        for tag, (declined, taken) in sorted(self.outcomes.items()):
            print("OUTCOME %s declined %d taken %d" % (tag, declined, taken))


@unittest.skipUnless(CC, "no C compiler")
@unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
class DecompBatch14(_OriginalVsC, unittest.TestCase):
    """Batch 14: small getters and setters, the object and message lists, the sphere visibility test (MVMVA), the node setters built
    on the matrix layer, the screen position of a racer (RTPS), the 2D sprite, a key blend, a path curve and two GAME.BIN helpers.
    The same comparison and coverage check as batch 13 (`chk`: v0, every byte of RAM and all 64 GTE words against the original
    instructions, callees included, with the dead frame of the original left out), the same checks of the declines (the original
    traps, breaks, never returns or the PGXP engine is on) and the same GTE model, which gained the commands this batch uses."""

    c = DecompBatch5.c
    fill = DecompBatch8.fill
    noise = DecompBatch11.noise
    r16 = DecompBatch11.r16
    v32 = DecompBatch11.v32
    noise_gte = DecompBatch11.noise_gte
    spy_on_fixmul = DecompBatch7.spy_on_fixmul
    FIXMUL_SPY = DecompBatch7.FIXMUL_SPY
    SPY_FLAG = DecompBatch7.SPY_FLAG
    chk = DecompBatch13.chk
    unsafe = staticmethod(DecompBatch13.unsafe)
    ptr = DecompBatch13.ptr
    rnd = DecompBatch13.rnd
    proj_state = DecompBatch13.proj_state
    packet_world = DecompBatch13.packet_world
    clock_world = DecompBatch9.clock_world
    AREA = 0x80140000
    LIMIT = 120000
    KEEP = 0xCAFE0001
    SP = 0x801F0000
    H16 = DecompBatch11.H16
    RAM_END = Ram.SIZE
    outcomes = {}                                       # tag -> [calls the C declined, calls it took]

    @classmethod
    def setUpClass(cls):
        super().setUpClass()
        cls.gtmp = tempfile.mkdtemp()
        cls.real_gte = build_real_gte(cls.gtmp)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.gtmp, ignore_errors=True)
        super().tearDownClass()

    def world(self, n=0x400):
        ram = self.base.copy()
        self.noise(ram)
        self.fill(ram, self.AREA, n)
        return ram

    # ---- the small ones ----

    def test_small_getters_and_setters(self):
        """CameraZAxisGet, GteSetBackColor, ClockStart, Vec16TweenSet, ObjectBlockSizeGet, ModelPartsSize, MessageListen, InstanceMove."""
        rng = self.rng
        A = self.AREA
        for k in range(4000):
            ram = self.world()
            for i in range(9):
                ram.wr(0x800702C0 + 2 * i, 2, self.r16())
            out = rng.choice([A + 4 * rng.randrange(0, 40), 0x800702C0 + 4 * rng.randrange(-4, 6), 0x800702C4 + rng.randrange(-8, 12)])
            self.chk(ram, 0x80023430, (out,), "mmr_camera_z_axis_get", "b14_camera_z_axis_get", mode="u32")
            ram.pgxp = rng.random() < 0.06
            rgb = rng.choice([A + rng.randrange(0, 0x100), A + rng.randrange(0, 0x100), 0x80019E54 + rng.randrange(-4, 8), 0x80019E50 + rng.randrange(-3, 3)])
            self.chk(ram, 0x8001A338, (rgb,), "mmr_gte_set_back_color", "b14_gte_set_back_color", mode="nov0")
            ram.pgxp = False
            self.clock_world(ram)
            c = rng.choice([0, 1, 2, 3, 0, 1, 2, 3, 4, 5, 0xFFFFFFFF, 0x80000000, 0x7FFFFFFF, rng.getrandbits(32), 31, 32, 33])
            self.chk(ram, 0x8004A3D4, (c,), "mmr_clock_start", "b14_clock_start", mode="u32")
            t = A + 4 * rng.randrange(0, 40)
            p = rng.choice([A + 0x200 + 2 * rng.randrange(0, 16), t + rng.randrange(-0x24, 0x30), t + 8 + 2 * rng.randrange(-6, 12),
                            t + 24 + rng.randrange(-5, 6), t + 26 + rng.randrange(-4, 4)])
            self.chk(ram, 0x8003A89C, (t, p), "mmr_vec16_tween_set", "b14_vec16_tween_set", mode="u32")
            p = A + 2 * rng.randrange(0, 60)
            self.chk(ram, 0x80025D8C, (p, self.rnd()), "mmr_model_parts_size", "b14_model_parts_size", mode="u32")
            ch = rng.choice([0, 1, 2, 3, 7, 0x1FFFFFFF, 0x20000000, 0xFFFFFFFF, rng.getrandbits(32), rng.getrandbits(3)])
            node = rng.choice([A + 0x300 + 4 * rng.randrange(0, 30), 0x80064FB0 + 8 * rng.randrange(0, 4) + rng.choice([-4, 0, 4, 8, 12])])
            self.chk(ram, 0x800253A4, (ch, self.rnd(), node), "mmr_message_listen", "b14_message_listen", mode="u32")
            inst = A + 4 * rng.randrange(0, 40)
            ram.wr(inst + 4, 4, rng.choice([A + 0x200 + 4 * rng.randrange(0, 20), inst + 0x18 - 0x52 + rng.choice([0, 2, 4]), inst + 4 - 0x52, inst + 0x1C - 0x52]))
            self.chk(ram, 0x80026868, (inst, self.rnd(), self.rnd(), self.rnd()), "mmr_instance_move", "b14_instance_move", mode="u32")
            ob = A + 4 * rng.randrange(0, 40)
            ram.wr(ob + 0x14, 4, rng.choice([0, 1, 2, rng.getrandbits(4), rng.getrandbits(32)]))
            ram.wr(ob + 0xC, 4, A + 0x200 + 4 * rng.randrange(0, 40))
            self.chk(ram, 0x80024238, (ob, self.rnd()), "mmr_object_block_size_get", "b14_object_block_size_get", mode="u32",
                     ignore=((self.SP - 0x40, self.SP),))
        for tag, entry in (("b14_camera_z_axis_get", 0x80023430), ("b14_gte_set_back_color", 0x8001A338), ("b14_clock_start", 0x8004A3D4),
                           ("b14_vec16_tween_set", 0x8003A89C), ("b14_model_parts_size", 0x80025D8C), ("b14_message_listen", 0x800253A4),
                           ("b14_instance_move", 0x80026868), ("b14_object_block_size_get", 0x80024238)):
            self.assert_all_executed(tag, entry)
        self.assertEqual(self.outcomes["b14_gte_set_back_color"][0] > 0, True)

    def test_int_sqrt_lzcr(self):
        """IntSqrtLzcr is a second copy of Sqrt: the same C, run against the second copy's instructions (v0 and all 64 GTE words)."""
        rng = self.rng
        for k in range(6000):
            ram = self.world(0x40)
            a = rng.choice([0, 1, 2, 3, 4, 0xFFFFFFFF, 0x7FFFFFFF, 0x80000000, 0x1000, 0x40, 0x3F, 0x100, 0x4000, 0x10000, 0x1000000,
                            rng.getrandbits(32), rng.getrandbits(32), rng.getrandbits(16), rng.getrandbits(24), rng.getrandbits(8), 1 << rng.randrange(0, 32),
                            (1 << rng.randrange(0, 32)) - 1])
            self.chk(ram, 0x800209B4, (a,), "mmr_sqrt", "b14_int_sqrt_lzcr", mode="u32")
        self.assert_all_executed("b14_int_sqrt_lzcr", 0x800209B4)

    # ---- the lists ----

    def test_object_find_and_message_post(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(4000):
            ram = self.world(0x800)
            n = rng.choice([0, 0, 1, 2, 3, 5, 8])
            nodes = [A + 0x20 * i + rng.choice([0, 0, 0, 4, 8]) for i in range(n)]
            for i, nd in enumerate(nodes):
                ram.wr(nd, 4, nodes[i + 1] if i + 1 < n else 0)
                ram.wr(nd + 8, 4, rng.choice([1, 2, 3, 0xFFFFFFFF, rng.getrandbits(32)]))
                ram.wr(nd + 12, 4, rng.choice([5, 6, 0, rng.getrandbits(32)]))
            ram.wr(0x80064F5C, 4, nodes[0] if n else rng.choice([0, 0, A + 0x400]))
            kind, ident = rng.choice([1, 2, 3, 0xFFFFFFFF, rng.getrandbits(32)]), rng.choice([5, 6, 0, rng.getrandbits(32)])
            if nodes and rng.random() < 0.5:
                kind, ident = ram.rd(nodes[-1] + 8, 4), ram.rd(nodes[-1] + 12, 4)
            r = self.chk(ram, 0x800242D8, (kind, ident), "mmr_object_find_by_kind", "b14_object_find")
            seen.add(("find", r is None, r == 0 if r is not None else None))
            # MessagePost: channel table bytes, listener lists (the link is word +0, the id half +8, the message goes to +4)
            ram = self.world(0x800)
            msg = rng.choice([rng.getrandbits(32), rng.getrandbits(16), 0xFFFF0000 | rng.getrandbits(16), rng.getrandbits(32), 0x00010002])
            ch = rng.choice([0, 1, 2, 3, 0xFF, 0x80, 0x7F, rng.getrandbits(8)])
            ram.wr(0x80074FEC + (msg & 0xFFFF), 1, ch)
            n = rng.choice([0, 1, 2, 3, 5])
            nodes = [A + 0x10 * i for i in range(n)]
            ids = [rng.choice([0xFFFF, msg >> 16, msg >> 16, 0, 1, 2, rng.getrandbits(16)]) for _ in nodes]
            for i, nd in enumerate(nodes):
                ram.wr(nd, 4, nodes[i + 1] if i + 1 < n else 0)
                ram.wr(nd + 8, 2, ids[i])
            if n and rng.random() < 0.15:                                 # a node whose stored word overlaps the link of the next one
                ram.wr(nodes[0], 4, nodes[-1] - 4 if n > 1 else 0)
            head = (0x80064FB0 + ((ch & 0xFF) << 3 if ch < 0x80 else (((ch | 0xFFFFFF00) << 3) & 0xFFFFFFFF)) + 4) & 0xFFFFFFFF
            ram.wr(head, 4, nodes[0] if n else 0)
            r = self.chk(ram, 0x80025328, (msg,), "mmr_message_post", "b14_message_post")
            seen.add(("post", r is None, r))
        self.assertTrue({("find", False, True), ("find", False, False), ("post", False, 0), ("post", False, 1)} <= seen, seen)
        self.assert_all_executed("b14_object_find", 0x800242D8)
        self.assert_all_executed("b14_message_post", 0x80025328)

    def test_list_cycles(self):
        """A list that never ends: the original never returns (the interpreter gives up), the C declines and leaves everything as it was."""
        rng = self.rng
        A = self.AREA
        for k in range(30):
            ram = self.world(0x400)
            a, b = A, A + 0x20
            ram.wr(a, 4, b)
            ram.wr(b, 4, rng.choice([a, b]))
            for nd in (a, b):
                ram.wr(nd + 8, 4, 1)
                ram.wr(nd + 12, 4, 2)
            ram.wr(0x80064F5C, 4, a)
            self.assertIsNone(self.chk(ram, 0x800242D8, (7, 9), "mmr_object_find_by_kind", "b14_object_find_cycle"))
            ram.wr(0x80074FEC + 0x1234, 1, 1)
            ram.wr(0x80064FB0 + 8 + 4, 4, a)
            ram.wr(a + 8, 2, 0xFFFF)
            ram.wr(b + 8, 2, 7)
            self.assertIsNone(self.chk(ram, 0x80025328, (0x00071234,), "mmr_message_post", "b14_message_post_cycle"))
        self.assertEqual(self.outcomes["b14_object_find_cycle"], [30, 0])
        self.assertEqual(self.outcomes["b14_message_post_cycle"], [30, 0])

    # ---- ModelSlotDescBuild, NodePartBind ----

    def test_model_slot_desc_build(self):
        rng = self.rng
        A = self.AREA
        for k in range(5000):
            ram = self.world(0x400)
            slot = rng.choice([0, 1, 2, 3, 0, 1, 2, 3, 5, 7, rng.getrandbits(32), 0xFFFFFFFF, 0x100000, 0x3FFFF, 0x1000000 // 616 + 1])
            rec = (slot * 616 + 0x800702E4) & 0xFFFFFFFF
            src = A + 0x200 + rng.randrange(0, 0x40)
            if not self.unsafe(rec, 8):
                ram.wr(rec, 4, src)
                ram.wr(rec + 4, 4, rng.getrandbits(32))
            ram.wr(0x80065048, 4, rng.getrandbits(32))
            desc = rng.choice([A + 4 * rng.randrange(0, 20), A + rng.randrange(0, 80), (rec - rng.randrange(0, 0x40)) & ~0 & 0xFFFFFFFF, src - rng.randrange(0, 40),
                               (src + 24 - rng.randrange(0, 40)) & 0xFFFFFFFF, rec + 0x20 - 4 * rng.randrange(0, 12), 0x80065048 - 4 * rng.randrange(0, 12)])
            if self.unsafe(desc, 0x40) or self.unsafe(rec, 8) and slot > 6:
                desc = A + 0x80
            self.chk(ram, 0x80024140, (desc, slot), "mmr_model_slot_desc_build", "b14_model_slot_desc_build", mode="u32",
                     ignore=((self.SP - 0x40, self.SP),))
        self.assert_all_executed("b14_model_slot_desc_build", 0x80024140)

    def bind_world(self, ram, racer):
        rng = self.rng
        A = self.AREA
        mid = rng.choice([0, 1, 2, 3, 3, 0xFF, 0x7F])
        ram.wr(racer + 0x334, 1, mid)
        rec = (mid * 616 + 0x80076664) & 0xFFFFFFFF
        counts, ents = A + 0x400 + 0x40 * rng.randrange(0, 4), A + 0x800
        ram.wr(rec, 4, counts)
        ram.wr(rec + 4, 4, ents)
        for i in range(-8, 24):
            # counts: small, or too long for either side to finish (the C gives up after 8192 turns, the interpreter after about 9000)
            ram.wr(counts + 12 + 2 * i, 2, rng.choice([0, 1, 2, 3, 0xFFFF, 0x8000, 5, rng.getrandbits(16) | 0x4000]) if rng.random() < 0.5 else rng.randrange(0, 4))
        for e in range(64):
            ram.wr(ents + 16 * e + 4, 4, A + 0x1000 + 0x10 * rng.randrange(0, 8))
        for j in range(8):
            ram.wr(A + 0x1000 + 0x10 * j + 6, 1, rng.choice([0, 1, 2, 3, 0x80, 0xFF, rng.getrandbits(8)]))
        ch = rng.choice([0, 1, 2, 3, 3, 0x1FFFF, 0xFFFF, rng.getrandbits(16)])
        if self.unsafe((ch * 48 + 0x80065A0C + 0x34) & 0xFFFFFFFF, 2):              # the record would land in code
            ch = 3
        ram.wr(racer + 0x336, 2, ch)
        ram.wr((ch * 48 + 0x80065A0C + 0x34) & 0xFFFFFFFF, 2, rng.choice([0, 0x3F, 0x40, 0xFFFF, rng.getrandbits(16)]))
        return rec

    def test_node_part_bind(self):
        # the search runs on in whatever memory follows the entry array and may hit a match after thousands of turns: the C gives up
        # after 8192 turns, the interpreter (12 instructions a turn) after about as many instructions
        self.LIMIT = 98500
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(8000):
            ram = self.world(0x2000)
            racer = A + 0x2000 + 4 * rng.randrange(0, 30)
            self.bind_world(ram, racer)
            node = rng.choice([A + 0x3000 + 4 * rng.randrange(0, 30), A + 0x3000 + 4 * rng.randrange(0, 30), racer + 0x334 - 0x6C + rng.choice([0, 4, -4, 8])])
            part = rng.choice([0, 1, 2, 3, 0xFF, 0x100, 0x80, rng.getrandbits(32), 0xFFFFFFFF, rng.getrandbits(8)])
            kk = rng.choice([0, 1, 2, 3, 4, 5, 6, 0xFFFFFFFF, 0xFFFFFFFE, 0x80000000, 7, 0x7FFFFFFF if rng.random() < 0.05 else 3, rng.randrange(-3, 10) & 0xFFFFFFFF])
            if rng.random() < 0.3:
                ram.wr(A + 0x1000 + 0x10 * rng.randrange(0, 8) + 6, 1, part & 0xFF)
            r = self.chk(ram, 0x80039404, (node, racer, part, kk), "mmr_node_part_bind", "b14_node_part_bind")
            seen.add((r is None, r))
        self.assertTrue({(True, None), (False, 0), (False, 1)} <= seen, seen)
        self.assert_all_executed("b14_node_part_bind", 0x80039404)

    # ---- the GAME.BIN pair ----

    def test_ghost_init(self):
        rng = self.rng
        A = self.AREA
        for k in range(6000):
            ram = self.world(0x400)
            ram.wr(0x80079278, 1, rng.choice([0, 0x10, 0xF0, 0xFF, 0x50, rng.getrandbits(8)]))
            a = rng.choice([A + 4 * rng.randrange(0, 30), A + 4 * rng.randrange(0, 30), 0x800BF9B0 - 4 * rng.randrange(0, 4), 0x80065A2C - 4 * rng.randrange(0, 3),
                            0x800BF9B8 - 4 * rng.randrange(0, 4)])
            b = rng.choice([A + 0x100 + 4 * rng.randrange(0, 30), a, a + 4, a - 4, a + 2, a - 2, a + 8, 0x800BF9B4 - 4 * rng.randrange(-1, 3)])
            if self.unsafe(a, 8) or self.unsafe(b, 8):
                continue
            ram.wr(b + 2, 2, rng.choice([0, 1, 0xFFFF, 100, 0x7FFF, 0x8000, rng.getrandbits(16)]))
            n = rng.choice([0, 7, 8, 9, 100, 0xFFFF, 0x10000, 0x10007, 0x10008, 0xFFFFFFF8, 0xFFFFFFFF, rng.getrandbits(32), rng.getrandbits(8)])
            self.chk(ram, 0x800B7EB0, (a, b, n), "mmr_ghost_init", "b14_ghost_init", mode="u32")
        self.assert_all_executed("b14_ghost_init", 0x800B7EB0)

    def test_racer_charge_level_cap(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(8000):
            ram = self.world(0x400)
            racer = A + 4 * rng.randrange(0, 30)
            ch = rng.choice([0, 1, 2, 3, 3, rng.getrandbits(16), 0xFFFF])
            if self.unsafe((ch * 48 + 0x80065A0C + 0x50) & 0xFFFFFFFF, 1):            # the record would land in code
                ch = 2
            ram.wr(racer + 0x336, 2, ch)
            tab = (ch * 48 + 0x80065A0C + 0x50) & 0xFFFFFFFF
            ram.wr(tab, 1, rng.choice([0, 1, 2, 3, 4, 5, 6, 0xFF, rng.getrandbits(8)]))
            if rng.random() < 0.25:                                        # the racer word overlaps the record
                racer = (tab - 0x2A0 + rng.choice([0, 1, 2, 3, -1, -2, -3, 4, -4])) & 0xFFFFFFFF
                if self.unsafe(racer + 0x2A0, 4) and racer < 0x80100000:
                    racer = A
                ram.wr(racer + 0x336, 2, ch)
            ram.wr(racer + 0x2A0, 4, rng.choice([0x00000000, 0x00000700, 0x00000007, 0x00000507, rng.getrandbits(32), 0xFFFFFFFF, 0x300, 0x400, 0x500, 0x200]))
            if rng.random() < 0.08:                                         # a jump-table entry the original has no case for
                ram.wr(rng.choice([0x80085710, 0x80085728]) + 4 * rng.randrange(0, 5), 4, rng.choice([0, 0x800B3D9C, 0x800B3D9C, 0]))   # 0: the original runs off into zeros; 0x800B3D9C: its plain return
            alt = rng.choice([0, 1, 0xFFFFFFFF, 0x80000000, rng.getrandbits(32), 0, 1])
            r = self.chk(ram, 0x800B3C60, (racer, alt), "mmr_racer_charge_level_cap", "b14_racer_charge_level_cap")
            seen.add((r is None, r if r is None or r in (0x80080000, 0xFFFFF8FF) else 1))
        self.assertTrue({(True, None), (False, 0x80080000), (False, 0xFFFFF8FF), (False, 1)} <= seen, seen)
        self.assert_all_executed("b14_racer_charge_level_cap", 0x800B3C60)

    # ---- the key blend and the path curve ----

    def key_stream(self, ram, p, n, indices=True):
        """n records of a ModelKeyBlend stream at p (three (a, b) pairs and the list of offsets, up to 0x7FFF, an optional second
        0x7FFF), then the end word 0x80008000. The offsets point back into the stream, forward, or at the output area."""
        rng = self.rng
        a = p
        for _ in range(n):
            for _ in range(3):
                ram.wr(a, 2, self.r16())
                ram.wr(a + 2, 2, self.r16())
                a += 4
            base = a
            cnt = rng.choice([0, 0, 1, 2, 3, 5])
            for _ in range(cnt):
                off = rng.choice([0x100 + 2 * rng.randrange(0, 50), -2 * rng.randrange(0, 20), 2 * rng.randrange(-3, 12), 0x7FFE, -0x8000,
                                  rng.getrandbits(16)])
                ram.wr(a, 2, off & 0xFFFF)
                a += 2
            ram.wr(a, 2, 0x7FFF)
            a += 2
            if rng.random() < 0.4:
                ram.wr(a, 2, 0x7FFF)
                a += 2
        ram.wr(a, 4, 0x80008000)
        return a

    def test_model_key_blend(self):
        # a stream in random memory may run on for thousands of entries before a 0x7FFF ends it: the C gives up after 1000 entries
        # (3000 stores), the interpreter (17 instructions per entry) after this many instructions, so both give up on the same streams
        self.LIMIT = 17500
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(2000):
            ram = self.world(0x800)
            p = A + 2 * rng.randrange(0, 8) * 2
            t = rng.choice([0, 0x1000, 0x800, 0xFFFFF000, 0x7FFFFFFF, 0x80000000, rng.getrandbits(32), rng.getrandbits(12), rng.randrange(0, 0x1000), 1])
            self.key_stream(ram, p, rng.choice([0, 1, 2, 3, 6]))
            if rng.random() < 0.3:                                      # stores into the stream itself (offsets back into the data read later)
                for j in range(40):
                    if rng.random() < 0.2:
                        ram.wr(p + 2 * j, 2, rng.choice([0x7FFF, 0, 0xFFFE, 6, 8, 12]))
            r = self.chk(ram, 0x800246D0, (p, t), "mmr_model_key_blend", "b14_model_key_blend")
            seen.add(r is None)
        self.assertEqual(seen, {True, False})
        self.assert_all_executed("b14_model_key_blend", 0x800246D0)

    def test_model_key_blend_no_end(self):
        """A stream with no end word: zeros, or a list that never stops. The original never returns, the C declines, nothing stays written."""
        self.LIMIT = 17500
        rng = self.rng
        A = self.AREA
        for k in range(6):
            ram = self.world(0x200)
            p = A + 0x40
            for i in range(0x100):
                ram.wr(p + 2 * i, 2, rng.choice([0, 0, 5, 0x100, 2]) if k % 2 == 0 else 0)
            self.assertIsNone(self.chk(ram, 0x800246D0, (p, rng.choice([0x1000, 0x400])), "mmr_model_key_blend", "b14_model_key_blend_endless"))
        self.assertEqual(self.outcomes["b14_model_key_blend_endless"], [6, 0])

    def test_path_eval(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(8000):
            ram = self.world(0x800)
            seg = A + 0x400 + 2 * rng.randrange(0, 8)
            st = A + 4 * rng.randrange(0, 20)
            idx = rng.choice([0, 1, 2, 3, 5, 0xFFFFF, rng.getrandbits(20), 0x7FFFF, 0x80000, 0xFFFF])
            frac = rng.choice([0, 0xFFF, 0x400, 0x800, 0x3FF, rng.getrandbits(12), 4, 0xFFC])
            ram.wr(st, 4, (idx << 12 | frac) & 0xFFFFFFFF)
            ram.wr(st + 12, 4, rng.choice([seg - 36 * idx - 4, seg - 36 * idx - 4, seg - 36 * idx - 4, rng.getrandbits(32), 0x7FFFFFFF, 0x7FFFFFF0, 0x80000000, 0xFFFFFFFF]) & 0xFFFFFFFF)
            for j in range(0, 40):
                ram.wr(seg + 2 * j, 2, rng.choice([0, 1, 0xFFFF, 0x7FFF, 0x8000, rng.getrandbits(16), 0x1000, rng.randrange(0, 200)]))
            o1 = rng.choice([A + 0x600 + 4 * rng.randrange(0, 8), seg + 4 * rng.randrange(-8, 8), st + 4 * rng.randrange(-3, 5), 0x7FFFFFFC, 0x7FFFFFF8, 0xFFFFFFF8])
            o2 = rng.choice([A + 0x700 + 4 * rng.randrange(0, 8), o1 + 4 * rng.randrange(-3, 4), seg + 4 * rng.randrange(-8, 8), 0x7FFFFFFC, 0x7FFFFFF0])
            if any(self.unsafe(o, 12) for o in (o1, o2) if o < 0x80100000 and o >= 0x80000000):
                o1, o2 = A + 0x600, A + 0x700
            r = self.chk(ram, 0x8001AC78, (st, o1, o2, 0x1234), "mmr_path_eval", "b14_path_eval", cargs=(st, o1, o2))
            seen.add(r is None)
        self.assertEqual(seen, {True, False})
        self.assert_all_executed("b14_path_eval", 0x8001AC78)

    # ---- the sphere visibility test (MVMVA) ----

    def frustum(self, ram, mode):
        """The record at 0x80076140: 0 = a roomy realistic frustum, 1 = realistic with random limits, 2 = random words (traps)."""
        rng = self.rng
        f = 0x80076140
        if mode == 0:
            zmax, zmin = rng.choice([4000, 2000, 0x7FFF, 100]), rng.choice([0, 50, -100, 0x10, -0x8000])
            ram.wr(f, 4, ((zmax & 0xFFFF) << 16) | (zmin & 0xFFFF))
            ram.wr(f + 12, 4, rng.choice([2000, 1000, 100, 0x1000, 0]))
            ram.wr(f + 24, 4, rng.choice([1500, 800, 100, 0x1000, 0]))
            ram.wr(f + 4, 4, ((rng.randrange(0, 0x1000) & 0xFFFF) << 16) | (rng.randrange(-0x1000, 0x1000) & 0xFFFF))
            ram.wr(f + 16, 4, ((rng.randrange(0, 0x1000) & 0xFFFF) << 16) | (rng.randrange(-0x1000, 0x1000) & 0xFFFF))
            ram.wr(f + 8, 4, rng.choice([0x1000, 0x800, 0x2000, 0, 0x1800, rng.randrange(0, 0x3000)]))
            ram.wr(f + 20, 4, rng.choice([0x1000, 0x800, 0x2000, 0, 0x1800, rng.randrange(0, 0x3000)]))
        elif mode == 1:
            for off in (0, 4, 16):
                ram.wr(f + off, 4, rng.getrandbits(32))
            for off in (8, 12, 20, 24):
                ram.wr(f + off, 4, rng.choice([rng.randrange(-2000, 5000) & 0xFFFFFFFF, rng.getrandbits(16), 0x1000, 0]))
        else:
            for off in (0, 4, 8, 12, 16, 20, 24):
                ram.wr(f + off, 4, self.v32())

    def sphere_world(self, ram):
        rng = self.rng
        self.proj_state(ram)
        c = ram.gx.c
        mode = rng.random()
        if mode < 0.7:                                                   # the camera rotation: identity or a turn, translation small
            c[0], c[1], c[2], c[3], c[4] = rng.choice([(0x1000, 0, 0x1000, 0, 0x1000), (0x0000F000 | 0x1000, 0x10000000, 0x0800, 0, 0x1000),
                                                      (0x1000, 0, 0x1000, 0, 0x1000)])
            for r in (5, 6, 7):
                c[r] = rng.choice([0, 0, 0, 100, 0xFFFFFF00, rng.randrange(-3000, 3000) & 0xFFFFFFFF])
        frus = rng.choice([0, 0, 0, 1, 2])
        self.frustum(ram, frus)
        return frus

    def sphere_args(self, ram):
        rng = self.rng
        pt = [rng.choice([0, 0, 10, -10 & 0xFFFF, rng.randrange(-3000, 3000) & 0xFFFF, rng.getrandbits(16), rng.getrandbits(32), 0x7FFF, 0x8000]) for _ in range(3)]
        rad = rng.choice([rng.randrange(1, 400), rng.randrange(1, 400), 1, 50, 204, 819, 0, 0xFFFFFFFF, 0x80000000, 0x7FFFFFFF, rng.getrandbits(32),
                          rng.randrange(-5, 1) & 0xFFFFFFFF, 0x7FFF0000, 0x40000000])
        return pt[0], pt[1], pt[2], rad

    SPHERE_SPS = [0x801F0000, 0x801F0000, 0x801F0000, 0x80150000, 0x80000014, 0x80000013, 0x80000008, 0x80000000, 0x80000040]

    def test_sphere_visible(self):
        rng = self.rng
        seen = set()
        for k in range(12000):
            ram = self.world(0x40)
            ram.pgxp = rng.random() < 0.04
            self.sphere_world(ram)
            a0, a1, a2, a3 = self.sphere_args(ram)
            sp = rng.choice(self.SPHERE_SPS)
            for entry, name, tag in ((0x80020FAC, "mmr_sphere_visible", "b14_sphere_visible"), (0x80020FC4, "mmr_sphere_visible_world", "b14_sphere_visible_world")):
                if entry == 0x80020FC4:
                    for i in range(9):                                    # the world matrix CameraMatrixSet(0x80070260) loads
                        ram.wr(0x80070260 + 2 * i, 2, rng.choice([0x1000, 0, self.r16()]) if rng.random() < 0.6 else rng.choice([0x1000, 0, 0x1000]))
                    for i in range(3):
                        ram.wr(0x80070260 + 20 + 4 * i, 4, rng.choice([0, 0, 100, self.v32()]))
                    for i in range(3):
                        ram.wr(0x80064C5C + 4 * i, 4, rng.choice([0x1000, 0x1000, 0x800, self.v32()]))
                r = self.chk(ram, entry, (a0, a1, a2, a3), name, tag, cargs=(sp, a0, a1, a2, a3), sp=sp, ignore=((sp - 0x100, sp),))
                seen.add((tag, r is None, r))
        for tag in ("b14_sphere_visible", "b14_sphere_visible_world"):
            self.assertTrue({(tag, True, None), (tag, False, 0), (tag, False, 1)} <= seen, (tag, sorted(x for x in seen if x[0] == tag)))
        self.assert_all_executed("b14_sphere_visible", 0x80020FAC)
        self.assert_all_executed("b14_sphere_visible_world", 0x80020FC4)

    # ---- NodeSetRotation, NodeSetScale ----

    def test_node_set_rotation(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(5000):
            ram = self.world(0x400)
            node = A + 4 * rng.randrange(0, 40)
            ram.wr(node + 0x52, 2, rng.choice([0, 1, 0xFFFF, rng.getrandbits(16)]))
            if rng.random() < 0.1:
                node = A + 0x300
                ram.wr(node + 0x52, 2, 0xFFFF)
            spy = rng.random() < 0.15
            if spy:                                                      # the sine table holds 6021: the gravity mod's FixMul argument
                for j in range(0, 0x1000, 1):
                    ram.wr(0x80017CC0 + 2 * j, 2, 6021)
            a = [self.rnd() for _ in range(3)]
            r = self.rot_call(ram, node, a)
            seen.add(r is None)
        self.assertEqual(seen, {True, False})
        self.assert_all_executed("b14_node_set_rotation", 0x80026BFC)

    def rot_call(self, ram, node, a):
        return self.chk(ram, 0x80026BFC, (node, *a), "mmr_node_set_rotation", "b14_node_set_rotation", spy=True, ignore=((self.SP - 0x100, self.SP),))

    def test_node_set_scale(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(6000):
            ram = self.world(0x400)
            ram.pgxp = rng.random() < 0.05
            for i in range(9):
                ram.wr(A + 0x200 + 4 * 0 + 2 * i, 2, self.r16())
            node = A + 4 * rng.randrange(0, 40)
            sp = rng.choice([self.SP, self.SP, 0x80150000, A + 0x400 + 8 * rng.randrange(0, 20)])
            ram.wr(node + 0x52, 2, rng.choice([0, 1, 0xFFFF, rng.getrandbits(16)]))
            for j in range(0, 14, 2):
                if rng.random() < 0.5:
                    ram.wr(node + 16 + j, 2, rng.choice([0x1000, 0, self.r16()]))
            for j in range(3):
                ram.wr(node + 36 + 4 * j, 4, self.v32())
            args = (node, *[rng.choice([0x1000, 0x800, 0x2000, 0, 0xFFFFF000, self.rnd()]) for _ in range(3)])
            r = self.chk(ram, 0x80026C7C, args, "mmr_node_set_scale", "b14_node_set_scale", cargs=(sp, *args), sp=sp,
                         ignore=((sp - 0x100, sp - 24), (sp - 12, sp)))
            seen.add(r is None)
        self.assertEqual(seen, {True, False})
        self.assert_all_executed("b14_node_set_scale", 0x80026C7C)

    # ---- RacerScreenPositionUpdate (RTPS), SpriteDraw2D ----

    def test_racer_screen_position_update(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(8000):
            ram = self.world(0x500)
            ram.pgxp = rng.random() < 0.04
            self.proj_state(ram)
            ident = rng.random() < 0.75
            for i in range(9):
                ram.wr(0x800702A0 + 2 * i, 2, ((0x1000 if i in (0, 4, 8) else 0) if ident else self.r16()) & 0xFFFF)
            for i in range(3):
                ram.wr(0x800702A0 + 20 + 4 * i, 4, rng.choice([0, 0, 50, -50 & 0xFFFFFFFF, self.v32()]))
                ram.wr(0x80064C5C + 4 * i, 4, rng.choice([0x1000, 0x1000, 0x1000, 0x800, self.v32()]))
            racer = A + 4 * rng.randrange(0, 40)
            for off in (0x190, 0x194, 0x198):
                ram.wr(racer + off, 2, rng.choice([0, 10, -10 & 0xFFFF, rng.randrange(-300, 300) & 0xFFFF, rng.randrange(0, 0x800), 0x7FFF, 0x8000, self.r16()]))
            zp = rng.choice([0, 0, A + 0x600 + 2 * rng.randrange(0, 8)])
            if zp:
                ram.wr(zp, 2, rng.choice([100, 0x200, 0x400, 0x800, 0, 0xFFFF, rng.randrange(0, 0x1000)]))
            ram.wr(racer + 0x31C, 4, rng.choice([0, 4, 0xFFFFFFFF, rng.getrandbits(32), 0xFFFFFFFB]))
            ram.wr(0x80079258, 2, rng.choice([320, 640, 100, 0, 0xFFFF, 0x7FFF, 0x8000, 0x400, 1, rng.getrandbits(16)]))
            ram.wr(0x8007925A, 2, rng.choice([240, 480, 100, 0, 0xFFFF, 0x7FFF, 0x8000, 0x400, 1, rng.getrandbits(16)]))
            sp = rng.choice([self.SP, self.SP, 0x80150000 + 8 * rng.randrange(0, 40)])
            r = self.chk(ram, 0x80038C64, (racer, zp), "mmr_racer_screen_position_update", "b14_racer_screen_position", cargs=(sp, racer, zp), sp=sp,
                         ignore=((sp - 0x100, sp),))
            seen.add((r is None, r if r in (0, 1) else (-1 if r is None else 2)))
        self.assertTrue({(True, -1), (False, 0), (False, 1), (False, 2)} <= seen, seen)
        self.assert_all_executed("b14_racer_screen_position", 0x80038C64)

    def test_sprite_draw_2d(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(8000):
            ram = self.world(0x300)
            desc, col = A, A + 0x180
            self.packet_world(ram, desc, 0, A + 0x100, col, 0)
            ot = rng.choice([0, 1, 5, 100, 0x3FF, rng.getrandbits(8), rng.getrandbits(32), 0x1FFFFFFF, 0x20000000, 0xFFFFFFFF])
            sp = rng.choice([self.SP, self.SP, 0x801C0000 + 8 * rng.randrange(0, 40), A + 0x400 + 8 * rng.randrange(0, 20)])
            if rng.random() < 0.1:                                      # the packet area, the OT head and the inputs overlap
                ram.wr(0x80068AFC, 4, rng.choice([desc - 8, desc + 0x10, A + 0x80, col - 12]))
                ram.wr(0x80079250, 4, rng.choice([desc - 164, desc + 12, col - 164 - 0x20]))
            slot = (ram.rd(0x80079250, 4) + ((ot << 2) & 0xFFFFFFFF) + 164) & 0xFFFFFFFF
            if self.unsafe(slot) or self.unsafe(ram.rd(0x80068AFC, 4), 120) or sp - 0x120 <= slot < sp + 0x20:
                ot = 1
                ram.wr(0x80079250, 4, 0x80120000)
                ram.wr(0x80068AFC, 4, 0x80150000)
            x, y = self.rnd(), self.rnd()
            r = self.chk(ram, 0x80051ED0, (desc, x, y, col), "mmr_sprite_draw_2d", "b14_sprite_draw_2d", stack=(ot,), cargs=(sp, desc, x, y, col), sp=sp,
                         ignore=((sp - 0x100, sp - 16), (sp - 12, sp)))
            seen.add(r is None)
        self.assertEqual(seen, {True, False})
        self.assert_all_executed("b14_sprite_draw_2d", 0x80051ED0)

    # ---- BspSegmentCross (GPL) ----

    def test_bsp_segment_cross(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(10000):
            ram = self.world(0x200)
            ram.pgxp = rng.random() < 0.04
            scale = rng.choice([100, 2000, 5000, 0x2000, 0x8000, 0x10000, 0x40000, 0x7FFFFFFF])
            vs = []
            for i in range(4):
                v = A + 0x20 * i
                for j in range(3):
                    x = rng.randrange(-scale, scale) if rng.random() < 0.9 else self.v32()
                    if rng.random() < 0.1:
                        x = rng.choice([0, 1, -1, 0x7FFFFFFF, 0x80000000, 0x40000000, 6021])
                    ram.wr(v + 4 * j, 4, x & 0xFFFFFFFF)
                vs.append(v)
            if rng.random() < 0.15:                                    # parallel segments: cross == 0
                for j in range(2):
                    ram.wr(vs[3] + 4 * j, 4, (ram.rd(vs[2] + 4 * j, 4) + (ram.rd(vs[1] + 4 * j, 4) - ram.rd(vs[0] + 4 * j, 4))) & 0xFFFFFFFF)
            if rng.random() < 0.3:                                     # the inputs overlap each other and the output
                vs = [vs[0], vs[0] + 4 * rng.randrange(-3, 4), vs[2], vs[2] + 4 * rng.randrange(-3, 4)]
                vs = [v if not self.unsafe(v, 12) else A for v in vs]
            r = self.chk(ram, 0x8001AE7C, tuple(vs), "mmr_bsp_segment_cross", "b14_bsp_segment_cross")
            seen.add(r is None)
        self.assertEqual(seen, {True, False})
        self.assert_all_executed("b14_bsp_segment_cross", 0x8001AE7C, impossible=())

    def test_bsp_segment_cross_boundaries(self):
        """The two range tests of the numerator (+-0x80000: shifted left below, the cross product shifted right outside) at their exact edges."""
        A = self.AREA
        seen = set()
        for T in (0x80000, 0x7FFFF, 0x80001, -0x80000, -0x80001, -0x7FFFF, 0, 1, -1, 0x100000, -0x100000):
            for cross_big in (True, False):
                ram = self.world(0x200)
                out, p1, a, b = A, A + 0x20, A + 0x40, A + 0x60
                vals = {out: (0, 0, 5), p1: (1, 0x2000 if cross_big else 1, 7), a: (0, T, 9), b: (0x1FFF, T, 0x100)}
                for v, xyz in vals.items():
                    for j in range(3):
                        ram.wr(v + 4 * j, 4, xyz[j] & 0xFFFFFFFF)
                r = self.chk(ram, 0x8001AE7C, (out, p1, a, b), "mmr_bsp_segment_cross", "b14_bsp_segment_cross_edge")
                seen.add(r is None)
        self.assertEqual(seen, {False})

    def test_gte_model_runtime_batch14(self):
        """The model against the REAL gte.cpp for the instructions batch 14 issues that batch 13 did not: mtc2 of IR0 (the helper) and of
        MAC1..3 (a plain store), GPL (sf 0 / 1, lm 0 / 1), swc2 of MAC1..3. All 64 words and the values read; every flag bit GPL can raise
        is raised by some case. (gte.cpp's GPL has no 44-bit MAC overflow flags, unlike the spec: the model follows the runtime.)"""
        lib = self.real_gte
        if lib is None:
            self.skipTest("no C++ compiler, or gte.cpp did not build")
        rng = self.rng
        bad = []
        flags = 0
        for n in range(30000):
            g = Gte()
            self.noise_gte(g)
            wide = n % 3 == 0
            ops = [('mtc2', 9, self.v32() if wide else rng.randrange(-0x9000, 0x9000)), ('mtc2', 10, self.v32() if wide else rng.randrange(-0x9000, 0x9000)),
                   ('mtc2', 11, self.v32() if wide else rng.randrange(-0x9000, 0x9000)), ('mtc2', 8, self.v32() if wide else rng.randrange(-0x1100, 0x1100)),
                   ('mtc2d', 25, self.v32() if wide else rng.randrange(-0x20000, 0x20000)), ('mtc2d', 26, self.v32() if wide else rng.randrange(-0x20000, 0x20000)),
                   ('mtc2d', 27, self.v32() if wide else rng.randrange(-0x20000, 0x20000)),
                   ('cop2', rng.choice([0x1A8003E, 0x1A8003E, 0x1A0003E, 0x1A8043E, 0x1A0043E])),
                   ('swc2', 25), ('swc2', 26), ('swc2', 27)]
            want = run_real_gte(lib, g, ops)
            have = model_run(g.copy(), ops)
            if (want[0], want[1], want[2]) != (have[0], have[1], have[2]):
                bad.append(n)
            else:
                flags |= want[1][31]
        self.assertEqual(bad[:5], [])
        for bit in (19, 20, 21, 22, 23, 24, 31):
            self.assertTrue(flags >> bit & 1, "no case raised GPL flag bit %d" % bit)

    def test_gte_model_gpl_formula(self):
        """GPL of the model against closed forms with their edges (written without the model's own code)."""
        def run(mac, ir, ir0, cmd=0x1A8003E, rgbc=0x7A000000):
            g = Gte()
            g.d[6] = rgbc
            g.mtc2(8, ir0)
            for k in range(3):
                g.mtc2(9 + k, ir[k])
                g.mtc2(25 + k, mac[k])
            g.cop2(cmd)
            return g
        g = run((100, -50, 0), (0x1000, 0x1000, 0x1000), 0x800)
        self.assertEqual([_w32(g.d[25 + k]) for k in range(3)], [100 + 2048, -50 + 2048, 2048])          # MAC + IR0 * IR >> 12
        self.assertEqual([_h16(g.d[9 + k]) for k in range(3)], [2148, 1998, 2048])
        self.assertEqual(g.c[31], 0)
        self.assertEqual(g.d[22], (0x7A << 24) | (128 << 16) | (124 << 8) | 134)                         # MAC >> 4: 134, 124, 128
        g = run((0x7FFF, -0x8000, 0), (0x1000, 0x1000, 0x1000), 0x1000)                                 # MAC = 0x8FFF, -0x7000, 0x1000
        self.assertEqual([_w32(g.d[25 + k]) for k in range(3)], [0x8FFF, -0x7000, 0x1000])
        self.assertEqual([_h16(g.d[9 + k]) for k in range(3)], [0x7FFF, -0x7000, 0x1000])                # only IR1 saturates
        self.assertEqual(g.c[31], (1 << 31) | (1 << 24) | (1 << 21) | (1 << 20) | (1 << 19))            # and the three colours (R and B above 255, G below 0)
        self.assertEqual(g.d[22] & 0xFFFFFF, 0x00FF00FF)
        g = run((-1, -1, -1), (0, 0, 0), 0, cmd=0x1A8043E)                                               # lm: negative results clamp to 0 and flag
        self.assertEqual([_h16(g.d[9 + k]) for k in range(3)], [0, 0, 0])
        self.assertEqual(g.c[31] >> 22 & 7, 7)
        g = run((5, 6, 7), (1, 2, 3), 2, cmd=0x1A0003E)                                                  # sf 0: no shifts
        self.assertEqual([_w32(g.d[25 + k]) for k in range(3)], [5 + 2, 6 + 4, 7 + 6])

    def test_zz_credits(self):
        """Mean instruction count of each original over the cases above (the `credit` of the table): printed, and sane."""
        for tag, counts in sorted(self.icounts.items()):
            if tag.startswith("b14_"):
                mean = sum(counts) / len(counts)
                self.assertGreater(mean, 1)
                print("CREDIT %s %d (%d cases)" % (tag, round(mean), len(counts)))
        for tag, (declined, taken) in sorted(self.outcomes.items()):
            if tag.startswith("b14_"):
                print("OUTCOME %s declined %d taken %d" % (tag, declined, taken))


@unittest.skipUnless(CC, "no C compiler")
@unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
class DecompBatch15(_OriginalVsC, unittest.TestCase):
    """Batch 15: object flags, small setters / getters, the pad maps, the progress flags, a path yaw, the HUD panels built on the 2D
    sprite, the 3D sprite (RTPT) and the projection setup. The same comparison and coverage check as batches 13 and 14 (`chk`: v0, every
    byte of RAM and all 64 GTE words against the original instructions, callees included, with the dead frame of the original left
    out), the same checks of the declines (the original traps, breaks, never returns or the PGXP engine is on) and the same GTE model,
    which gained RTPT this batch."""

    c = DecompBatch5.c
    fill = DecompBatch8.fill
    noise = DecompBatch11.noise
    r16 = DecompBatch11.r16
    v32 = DecompBatch11.v32
    noise_gte = DecompBatch11.noise_gte
    spy_on_fixmul = DecompBatch7.spy_on_fixmul
    FIXMUL_SPY = DecompBatch7.FIXMUL_SPY
    SPY_FLAG = DecompBatch7.SPY_FLAG
    chk = DecompBatch13.chk
    unsafe = staticmethod(DecompBatch13.unsafe)
    ptr = DecompBatch13.ptr
    rnd = DecompBatch13.rnd
    proj_state = DecompBatch13.proj_state
    packet_world = DecompBatch13.packet_world
    clock_world = DecompBatch9.clock_world
    AREA = 0x80140000
    LIMIT = 120000
    KEEP = 0xCAFE0001
    SP = 0x801F0000
    H16 = DecompBatch11.H16
    RAM_END = Ram.SIZE
    outcomes = {}                                       # tag -> [calls the C declined, calls it took]

    @classmethod
    def setUpClass(cls):
        super().setUpClass()
        cls.gtmp = tempfile.mkdtemp()
        cls.real_gte = build_real_gte(cls.gtmp)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.gtmp, ignore_errors=True)
        super().tearDownClass()

    def world(self, n=0x400):
        ram = self.base.copy()
        self.noise(ram)
        self.fill(ram, self.AREA, n)
        return ram

    # ---- the small ones ----

    def test_object_flags_and_setters(self):
        """ObjectEnd, ObjectStart, ClutRectGet, ColourScale7, HitAreaEnd, AiHopJumpSpeed, CharEntry28Ptr, CharEntryTableAt."""
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(4000):
            ram = self.world()
            obj = rng.choice([0, A + 4 * rng.randrange(0, 40), A + 4 * rng.randrange(0, 40)])
            if obj:
                ram.wr(obj + 4, 4, rng.choice([0, 0xFFFFFFFF, 0x02000000, 0x08000000, 0x01000000, rng.getrandbits(32)]))
            self.chk(ram, 0x80052598, (obj,), "mmr_object_end", "b15_object_end", mode="u32")
            r = self.chk(ram, 0x800525F8, (obj,), "mmr_object_start", "b15_object_start", mode="keep")
            seen.add(("start", obj == 0, r == self.KEEP))
            rect = rng.choice([0, A + 8 * rng.randrange(0, 30), A + 8 * rng.randrange(0, 30), A + 0x40 + 2 * rng.randrange(0, 8)])
            clut = rng.choice([0, 0x80, 0x100, 0x180, rng.getrandbits(32), rng.getrandbits(8) << 7, 1 << 7, 2 << 7, 3 << 7, rng.getrandbits(32)])
            pos = self.rnd()
            r = self.chk(ram, 0x80048AE8, (rect, clut, pos), "mmr_clut_rect_get", "b15_clut_rect_get")
            seen.add(("clut", r is None, (clut >> 7) & 3, rect == 0))
            p = A + 0x100 + rng.randrange(0, 12)
            q = rng.choice([A + 0x200 + rng.randrange(0, 12), p + rng.randrange(-4, 6), p - 3 + rng.randrange(0, 8)])
            s = rng.choice([0, 1, 127, 128, 129, 255, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, 0x1000, -rng.getrandbits(8) & 0xFFFFFFFF, rng.getrandbits(32), rng.getrandbits(9)])
            self.chk(ram, 0x800489E8, (p, q, s), "mmr_colour_scale7", "b15_colour_scale7", mode="u32")
            area = A + 4 * rng.randrange(0, 40)
            self.chk(ram, 0x80033294, (area,), "mmr_hit_area_end", "b15_hit_area_end", mode="u32")
            self.chk(ram, 0x80033C54, (), "mmr_ai_hop_jump_speed", "b15_ai_hop_jump_speed", mode="u32", cargs=())
            ram.wr(0x8006828C, 4, rng.choice([0, A + 0x300, rng.getrandbits(32), 0, A + 0x300 + 4 * rng.randrange(0, 20)]))
            out = rng.choice([A + 4 * rng.randrange(0, 40), 0x8006828C - 4 * rng.randrange(-1, 3)])
            if not self.unsafe(out, 4):
                self.chk(ram, 0x80039A28, (out, self.rnd()), "mmr_char_entry28_ptr", "b15_char_entry28_ptr", mode="u32")
            racer = A + 0x400 + 4 * rng.randrange(0, 20)
            mid = rng.choice([0, 1, 2, 3, 7, 0xFF, rng.getrandbits(8)])
            ram.wr(racer + 0x334, 1, mid)
            rec = (mid * 616 + 0x80076664) & 0xFFFFFFFF
            if not self.unsafe(rec + 0x234, 4):
                ram.wr(rec + 0x234, 4, rng.choice([0, A + 0x500, rng.getrandbits(32)]))
            self.chk(ram, 0x80039510, (racer, self.rnd()), "mmr_char_entry_table_at", "b15_char_entry_table_at", mode="u32")
        self.assertTrue({("start", True, True), ("start", False, False)} <= {x for x in seen if x[0] == "start"}, seen)
        self.assertEqual({x[2] for x in seen if x[0] == "clut"} >= {0, 1, 2, 3}, True)
        for tag, entry in (("b15_object_end", 0x80052598), ("b15_object_start", 0x800525F8), ("b15_clut_rect_get", 0x80048AE8),
                           ("b15_colour_scale7", 0x800489E8), ("b15_hit_area_end", 0x80033294), ("b15_ai_hop_jump_speed", 0x80033C54),
                           ("b15_char_entry28_ptr", 0x80039A28), ("b15_char_entry_table_at", 0x80039510)):
            # ClutRectGet: the jump to the original's break for a colour mode of 2 or 3 is declined, so the C never runs it (the original does)
            self.assert_all_executed(tag, entry, impossible=(0x80048B2C, 0x80048B30) if tag == "b15_clut_rect_get" else ())
        self.assertGreater(self.outcomes["b15_clut_rect_get"][0], 0)
        self.assertGreater(self.outcomes["b15_clut_rect_get"][1], 0)

    def test_prim_template_copy(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(8000):
            ram = self.world(0x800)
            src = A + 4 * rng.randrange(0, 60)
            dst = rng.choice([A + 0x400 + 4 * rng.randrange(0, 60), src + 4 * rng.randrange(-8, 9), src + rng.randrange(-5, 6), A + 0x40 + 2 * rng.randrange(0, 40)])
            nbytes = rng.choice([0, 1, 3, 4, 8, 32, 36, 40, 64, 100, rng.randrange(0, 200), rng.randrange(0, 200), 0xFFFFFFFC, 0x80000000, 0x100000, 0x3FFFF])
            mode = rng.choice([0, 1, 2, 3, 0xFFFFFFFF, rng.getrandbits(32), 1, 2, 1, 2])
            if nbytes > 400 and rng.random() < 0.9:
                nbytes = rng.randrange(0, 200)
            r = self.chk(ram, 0x80048940, (src, dst, nbytes, mode), "mmr_prim_template_copy", "b15_prim_template_copy")
            seen.add((r is None, mode if mode in (1, 2) else 0 if r is not None else -1))
        self.assertTrue({(True, -1), (False, 0), (False, 1), (False, 2)} <= seen, seen)
        self.assert_all_executed("b15_prim_template_copy", 0x80048940)

    def test_ui_colour_get(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(3000):
            ram = self.world(0x100)
            i = rng.choice([0, 1, 2, 3, 4, 5, 6, 7, 0xFFFFFFFF, 0x80000000, rng.getrandbits(32), rng.randrange(0, 8), rng.randrange(0, 6)])
            if rng.random() < 0.15 and i < 6:                 # a table entry the original has no case for: the original runs off into illegal words
                for j in range(8):
                    ram.wr(A + 4 * j, 4, 0xFFFFFFFF)
                ram.wr(0x80063674 + 4 * i, 4, rng.choice([A, A + 8, A + 12]))
            elif rng.random() < 0.15 and i < 6:               # a known target in another slot
                ram.wr(0x80063674 + 4 * i, 4, rng.choice([0x8002CC94, 0x8002CCA0, 0x8002CCAC, 0x8002CCB8, 0x8002CCC4, 0x8002CCD0]))
            r = self.chk(ram, 0x8002CC6C, (i,), "mmr_ui_colour_get", "b15_ui_colour_get")
            seen.add(r)
        self.assertTrue({None, 0x80068B2C, 0x800657DC, 0x800657E0, 0x800657D8, 0x80068B28, 0x80068B10} <= seen, seen)
        self.assert_all_executed("b15_ui_colour_get", 0x8002CC6C)

    def test_pad_tables(self):
        """PadMapsReset, PadMapAdd, PadMultitapPresent, PadMultitapFlagSet, PadPortSlotByte."""
        rng = self.rng
        for k in range(5000):
            ram = self.world(0x100)
            for a in range(0x800764DC, 0x80076548, 4):
                ram.wr(a, 4, rng.getrandbits(32))
            self.chk(ram, 0x8002E598, (self.rnd(),), "mmr_pad_maps_reset", "b15_pad_maps_reset", mode="u32")
            cnt = rng.choice([0, 1, 2, 8, 9, 0x54, 0x55, 0x53, 0xFF, 0xFFFF, 0x100, rng.getrandbits(16), rng.randrange(0, 12)])
            ram.wr(0x800764DC, 2, cnt)
            port = rng.choice([0, 1, 2, 8, 9, 0xFFFF, 0x10000, 0xFFFFFFFF, rng.getrandbits(32), rng.getrandbits(8), 0x54, rng.randrange(0, 12)])
            self.chk(ram, 0x8002E5F8, (self.rnd(), port), "mmr_pad_map_add", "b15_pad_map_add", mode="u32")
            for off in (0, 1, 34, 35, 2, 33):
                ram.wr(0x80076498 + off, 1, rng.choice([0, 0, 0x80, 1, 0xFF, rng.getrandbits(8)]))
            self.chk(ram, 0x8002E658, (rng.choice([0, 1, 2, 0xFFFFFFFF, 0x100, rng.getrandbits(32)]),), "mmr_pad_multitap_present", "b15_pad_multitap_present", mode="u32")
            self.chk(ram, 0x8002E87C, (rng.choice([0, 1, 7, 8, 31, 32, 33, 0xFFFF, 0x10001, 0xFFFFFFFF, 0x8001, rng.getrandbits(32), rng.getrandbits(3)]),
                                       rng.choice([0, 1, 0x100, 0xFF, 0x1FF, 0x80, rng.getrandbits(32), 0, 1])),
                     "mmr_pad_multitap_flag_set", "b15_pad_multitap_flag_set", mode="u32")
            self.chk(ram, 0x8002E920, (rng.choice([0, 1, 2, 7, 8, 40, 0xFFFFFFFF, 0x7FFFFFFF, 0x80000000, 0xFF, rng.getrandbits(32), rng.randrange(0, 12)]),),
                     "mmr_pad_port_slot_byte", "b15_pad_port_slot_byte", mode="u32")
        for tag, entry in (("b15_pad_maps_reset", 0x8002E598), ("b15_pad_map_add", 0x8002E5F8), ("b15_pad_multitap_present", 0x8002E658),
                           ("b15_pad_multitap_flag_set", 0x8002E87C), ("b15_pad_port_slot_byte", 0x8002E920)):
            self.assert_all_executed(tag, entry)

    def test_background_set(self):
        rng = self.rng
        for k in range(3000):
            ram = self.world(0x100)
            for a in range(0x80079278, 0x80079284, 4):
                ram.wr(a, 4, rng.getrandbits(32))
            self.chk(ram, 0x80048864, (rng.choice([0, 1, 2, 0x101, 0xFF01, 0xFFFFFFFF, rng.getrandbits(32), 3]), self.rnd(), self.rnd(), self.rnd()),
                     "mmr_background_set", "b15_background_set", mode="u32")
        self.assert_all_executed("b15_background_set", 0x80048864)

    def test_progress(self):
        rng = self.rng
        for k in range(8000):
            ram = self.world(0x100)
            for a in range(0x80065A0C, 0x80065A0C + 0x2800, 4):
                if rng.random() < 0.3:
                    ram.wr(a, 4, rng.getrandbits(32))
            circ = rng.choice([0, 1, 15, 16, 17, 31, 32, 33, 47, 48, 0xFFFF, 0xFFFFFFFF, 0x8000, 0x7FFF, rng.getrandbits(32), rng.randrange(-40, 70) & 0xFFFFFFFF])
            prof = rng.choice([0, 1, 2, 3, 4, 0xFFFF, 0xFFFFFFFF, rng.getrandbits(32), rng.randrange(-3, 6) & 0xFFFFFFFF])
            player = rng.choice([0, 1, 2, 3, 7, 0xFFFF, rng.getrandbits(32), rng.randrange(-3, 9) & 0xFFFFFFFF])
            mode = rng.choice([0, 1, 2, 3, 4, 0xFFFF, rng.getrandbits(32), rng.randrange(-3, 6) & 0xFFFFFFFF])
            for pl in range(-3, 9):
                if rng.random() < 0.5:
                    ram.wr((0x80065A0C + pl * 48 + 0x24) & 0xFFFFFFFF, 4, rng.choice([0, 1, 5, 11, 12, 0xFFFFFFFF, rng.getrandbits(32), rng.getrandbits(4)]))
            self.chk(ram, 0x8004296C, (circ, prof, player, mode), "mmr_progress_get", "b15_progress_get", mode="u32")
            self.chk(ram, 0x80042B0C, (circ, prof, mode), "mmr_progress_any_character", "b15_progress_any_character", mode="u32")
        self.assert_all_executed("b15_progress_get", 0x8004296C)
        self.assert_all_executed("b15_progress_any_character", 0x80042B0C)

    def test_marker_and_module_type(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(6000):
            ram = self.world(0x800)
            tab = rng.choice([0, A + 0x200 + 4 * rng.randrange(0, 4), A + 0x200, A + 0x200, 0x80065570 - 12 * rng.randrange(0, 4)])
            if self.unsafe(tab, 0x400) and tab != 0:
                tab = A + 0x200
            ram.wr(0x80065570, 4, tab)
            n = rng.choice([0, 1, 2, 3, 4, 8, 20, 0xFF, 0xFE, rng.getrandbits(8), rng.randrange(0, 10)])
            ram.wr(0x80065574, 1, n)
            keys = sorted(rng.getrandbits(rng.choice([8, 16, 24])) for _ in range(256))
            for i in range(256):
                ram.wr(A + 0x200 + 20 * i + 12, 4, (rng.getrandbits(8) << 24) | (keys[i] if rng.random() < 0.9 else rng.getrandbits(24)))
            d = rng.choice([0, 1, 0xFFFFFF, 0x1000000, 0xFFFFFFFF, rng.getrandbits(32), rng.getrandbits(24), rng.getrandbits(16), keys[rng.randrange(0, 256)]])
            r = self.chk(ram, 0x8002A4B0, (d,), "mmr_marker_for_distance", "b15_marker_for_distance", mode="u32", ignore=((self.SP - 0x40, self.SP),))
            seen.add((r == 0, tab != 0 and r == tab))
        self.assertTrue({(True, False), (False, True), (False, False)} <= seen, seen)
        # the original's error call after 10 000 turns of the marker loop cannot be reached (at most 253 turns of a byte count)
        self.assert_all_executed("b15_marker_for_distance", 0x8002A4B0, impossible=range(0x8002A4D0, 0x8002A4F0, 4))

    def test_object_type_of_module(self):
        # the loop is 8 instructions a turn: the C looks at 4000 bytes at most, so the interpreter gives up after the same turns
        self.LIMIT = 8 * 4000 + 8
        rng = self.rng
        seen = set()
        for k in range(6000):
            ram = self.world(0x100)
            for i in range(-8, 70):
                ram.wr(0x800655A8 + i, 1, rng.choice([0, 1, 2, 3, 0xFF, 0x80, rng.getrandbits(8)]))
            kind = rng.choice([0, 1, 2, 3, 0xFFFFFFFF, 0x80, 0xFFFFFF80, 0xFF, rng.getrandbits(32), rng.randrange(-2, 5) & 0xFFFFFFFF])
            frm = rng.choice([0, 1, 5, 66, 67, 68, 69, 0xFFFFFFFF, 0xFFFFFFF0, 0xFFFFF800, 0x7FFFFFFF, 0x80000000, 0xFFFF0000, 0xFFFFF060,
                              0xFFFFF05C, 0xFFFFF058, rng.randrange(-5, 75) & 0xFFFFFFFF, rng.randrange(-4200, 70) & 0xFFFFFFFF])
            r = self.chk(ram, 0x8002A864, (kind, frm), "mmr_object_type_of_module", "b15_object_type_of_module")
            seen.add((r is None, r == 68))
        # the exact edge of the walk limit: a match on the 4000th byte is found by both, on the 4001st the C declines and the original gives up
        for m, want_decline in ((3998, False), (3999, False), (4000, True), (4001, True)):
            ram = self.world(0x100)
            frm = (-3990) & 0xFFFFFFFF
            for i in range(-3990, 68):
                ram.wr(0x800655A8 + i, 1, 0xAA)
            ram.wr(0x800655A8 - 3990 + m, 1, 0x55)
            r = self.chk(ram, 0x8002A864, (0x55, frm), "mmr_object_type_of_module", "b15_object_type_of_module")
            self.assertEqual(r is None, want_decline, m)
        self.assertTrue({(True, False), (False, True), (False, False)} <= seen, seen)
        self.assert_all_executed("b15_object_type_of_module", 0x8002A864)

    def test_message_channels_init(self):
        rng = self.rng
        seen = set()
        for k in range(1500):
            ram = self.world(0x100)
            for c in range(16):
                ram.wr(0x80064FB0 + 8 * c, 4, rng.getrandbits(32))
                ram.wr(0x80064FB4 + 8 * c, 4, rng.getrandbits(32))
            big = rng.random() < 0.04
            counts = sorted(rng.randrange(0, 12) for _ in range(15)) if rng.random() < 0.7 else [rng.choice([0, 1, 5, 0xFFFFFFFF, 0x80000000, rng.randrange(0, 40)]) for _ in range(15)]
            if big:
                counts[rng.randrange(0, 15)] = rng.choice([0x7FFFFFFF, 0x100000, 0x40000])
            for c in range(15):
                ram.wr(0x80064FB8 + 8 * c, 4, counts[c])
            r = self.chk(ram, 0x800252AC, (), "mmr_message_channels_init", "b15_message_channels_init", cargs=())
            seen.add(r is None)
        self.assertEqual(seen, {True, False})
        self.assert_all_executed("b15_message_channels_init", 0x800252AC)

    def test_elimination_counter_reset(self):
        rng = self.rng
        for k in range(300):
            ram = self.world(0x100)
            ram.wr(0x800BDF34, 1, rng.getrandbits(8))
            ram.wr(0x800BDF30, 4, rng.getrandbits(32))
            self.chk(ram, 0x800A2D7C, (), "mmr_elimination_counter_reset", "b15_elimination_counter_reset", mode="u32", cargs=())
        self.assert_all_executed("b15_elimination_counter_reset", 0x800A2D7C)

    # ---- the path yaw and the key blend entry ----

    key_stream = DecompBatch14.key_stream

    def test_path_yaw_get(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(8000):
            ram = self.world(0x800)
            seg = A + 0x400 + 2 * rng.randrange(0, 8)
            st = A + 4 * rng.randrange(0, 20)
            idx = rng.choice([0, 1, 2, 3, 5, 0xFFFFF, rng.getrandbits(20), 0x7FFFF, 0x80000, 0xFFFF, 0xFFFFF, 0x80001])
            frac = rng.choice([0, 0xFFF, 0x400, 0x800, 0x3FF, rng.getrandbits(12), 4, 0xFFC])
            ram.wr(st, 4, (idx << 12 | frac) & 0xFFFFFFFF)
            ram.wr(st + 12, 4, rng.choice([seg - 36 * idx - 4, seg - 36 * idx - 4, seg - 36 * idx - 4, seg - 36 * ((idx ^ 0xFFF00000) if idx & 0x80000 else idx) - 4,
                                           rng.getrandbits(32), 0x7FFFFFFF, 0x7FFFFFF0, 0x80000000, 0xFFFFFFFF]) & 0xFFFFFFFF)
            for j in range(0, 40):
                ram.wr(seg + 2 * j, 2, rng.choice([0, 1, 0xFFFF, 0x7FFF, 0x8000, rng.getrandbits(16), 0x1000, rng.randrange(0, 200), rng.randrange(-300, 300) & 0xFFFF]))
            sp = rng.choice([self.SP, self.SP, 0x801C0000 + 8 * rng.randrange(0, 40)])
            tmp = sp - 48 + 16
            o1 = rng.choice([A + 0x600 + 4 * rng.randrange(0, 8), seg + 4 * rng.randrange(-8, 8), st + 4 * rng.randrange(-3, 5), 0x7FFFFFFC, 0xFFFFFFF8,
                             tmp + 4 * rng.randrange(-4, 2)])
            ang = rng.choice([0, 0, A + 0x700 + 2 * rng.randrange(0, 8), A + 0x700 + 2 * rng.randrange(0, 8), o1 + 2 * rng.randrange(-4, 8), st + 2 * rng.randrange(-4, 8),
                              tmp + 2 * rng.randrange(-3, 5), tmp + 4 + 2 * rng.randrange(-2, 3), seg + 2 * rng.randrange(-8, 8)])
            if any(self.unsafe(o, 12) for o in (o1, ang) if 0x80000000 <= o < 0x80100000):
                o1, ang = A + 0x600, A + 0x700
            if ang and ang < sp and ang + 6 > sp - 48 and ang + 6 > sp - 16:           # the stores would reach the saved s0 / s1 / ra of the original's frame
                ang = 0
            r = self.chk(ram, 0x8002848C, (st, o1, ang), "mmr_path_yaw_get", "b15_path_yaw_get", cargs=(sp, st, o1, ang), sp=sp,
                         ignore=((sp - 0x100, sp - 32), (sp - 20, sp)))
            seen.add((r is None, ang == 0))
        self.assertTrue({(True, True), (True, False), (False, True), (False, False)} <= seen, seen)
        # the Atan2 divide-by-zero break cannot be reached: PathEval's derivative words are below 2^18 in size
        self.assert_all_executed("b15_path_yaw_get", 0x8002848C)

    def test_model_key_blend_at(self):
        self.LIMIT = 17500
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(2000):
            ram = self.world(0x800)
            p = A + 4 * rng.randrange(0, 8)
            off = rng.choice([0x40, 0x44, 0x60, 0x100, 4 * rng.randrange(0x10, 0x80), 0xFFFFFFC0, 0, 4])
            body = (p + off) & 0xFFFFFFFF
            if body < 0x80100000 or body > 0x80180000:
                off, body = 0x40, p + 0x40
            t = rng.choice([0, 0x1000, 0x800, 0xFFFFF000, 0x7FFFFFFF, 0x80000000, rng.getrandbits(32), rng.getrandbits(12), 1])
            self.key_stream(ram, body, rng.choice([0, 1, 2, 3, 6]))
            ram.wr(p + 44, 4, off)
            if rng.random() < 0.05:
                ram.wr(p + 44, 4, rng.getrandbits(32))
            r = self.chk(ram, 0x80024654, (p, t), "mmr_model_key_blend_at", "b15_model_key_blend_at", ignore=((self.SP - 0x40, self.SP),))
            seen.add(r is None)
        self.assertEqual(seen, {True, False})
        self.assert_all_executed("b15_model_key_blend_at", 0x80024654)

    # ---- the HUD functions built on the 2D sprite ----

    COLOUR_WORDS = (0x800BDD88, 0x800BDD8C, 0x800BDD7C, 0x80068B04, 0x800BDDBC, 0x800BDDB8)

    def hud_world(self, ram, sp, calls):
        """Sheet descriptors (28 bytes, any content) at A + 0x1000, the sheet pointer word, six colour words with every mode byte and
        the packet area (ordering table head, write pointer, count) sometimes close to the point where an add of the original would
        trap, so that later calls of a sequence decline after the earlier ones built their packets."""
        rng = self.rng
        A = self.AREA
        self.fill(ram, A + 0x1000, 0x2200)
        ram.wr(0x800BDE60, 4, A + 0x1000)
        self.packet_world(ram, A + 0x40, 0, A + 0x100, A + 0x180, 0)
        for a in self.COLOUR_WORDS:
            mode = rng.choice([0, 1, 64, 100, 127, 128, 128, 128, 128, 129, 130, 200, 255, rng.randrange(1, 256)])
            ram.wr(a, 4, (mode << 24) | rng.getrandbits(24))
        ot, ptr = ram.rd(0x80079250, 4), ram.rd(0x80068AFC, 4)
        if rng.random() < 0.15:                           # a write pointer that runs into the add overflow after a few packets
            ptr = rng.choice([0x7FFFFFC8 - 28 * rng.randrange(0, 4), 0x7FFFFFE4 - 28 * rng.randrange(0, 6) - rng.randrange(0, 2), 0x7FFFFF60 - 14 * rng.randrange(0, 20)]) & 0xFFFFFFFF
            ram.wr(0x80068AFC, 4, ptr)
        elif rng.random() < 0.2:
            ptr = 0x80150000
            ram.wr(0x80068AFC, 4, ptr)
        if self.unsafe(ot + 164, 4) or sp - 0x200 <= (ot + 164) & 0xFFFFFFFF < sp + 0x40:
            ram.wr(0x80079250, 4, 0x80120000)
        if self.unsafe(ptr, 800) or sp - 0x200 <= ptr < sp + 0x40:
            ram.wr(0x80068AFC, 4, 0x80150000)
        if ram.rd(0x80068B00, 4) in range(0x7FFFFFF0, 0x80000000) and rng.random() < 0.7:
            ram.wr(0x80068B00, 4, rng.choice([0, 3, 0x7FFFFFFD]))

    def test_hud_sprite_shadow(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(6000):
            ram = self.world(0x300)
            sp = rng.choice([self.SP, self.SP, 0x801C0000 + 8 * rng.randrange(0, 40)])
            self.hud_world(ram, sp, 2)
            desc = A + 0x1000 + 28 * rng.randrange(0, 30)
            ram.wr(desc + 10, 2, rng.choice([0, 1, 0xFFFF, 0x7FFF, 0x8000, rng.getrandbits(16), 12]))
            x, y = rng.choice([self.rnd(), rng.randrange(-300, 600) & 0xFFFFFFFF]), rng.choice([self.rnd(), rng.randrange(-300, 600) & 0xFFFFFFFF])
            hsp = sp - 40
            r = self.chk(ram, 0x8009AAA8, (x, y, desc), "mmr_hud_sprite_shadow", "b15_hud_sprite_shadow", cargs=(sp, x, y, desc), sp=sp,
                         ignore=((hsp - 0x100, hsp - 16), (hsp - 12, sp)))
            seen.add(r is None)
        self.assertEqual(seen, {True, False})
        self.assert_all_executed("b15_hud_sprite_shadow", 0x8009AAA8)

    def racer_world(self, ram, racer):
        rng = self.rng
        self.fill(ram, racer, 0x400)
        ram.wr(racer + 0x2A0, 4, rng.choice([0, 0xFFFFFFFF, rng.getrandbits(32), rng.getrandbits(32), 1 << 19, 1 << 21, (1 << 21) | (1 << 19), (3 << 21) | 0x0F, (1 << 21) | 0x800,
                                             (1 << 21) | 0x1800, (2 << 21) | (rng.getrandbits(3) << 8) | rng.getrandbits(4), rng.getrandbits(32)]))
        ram.wr(racer + 0x334, 1, rng.choice([0, 1, 5, 11, 12, 0xFF, 0x80, rng.getrandbits(8), rng.randrange(0, 12)]))
        ram.wr(racer + 0x336, 2, rng.choice([0, 1, 2, 3, 7, 0xFFFF, rng.getrandbits(16), rng.randrange(0, 12)]))
        for i in range(0, 12):
            ram.wr(0x80065A0C + 48 * i + 0x50, 1, rng.choice([0, 1, 2, 3, 4, 5, 6, 0xFF, rng.getrandbits(8)]))
        for a in range(0x800BDDC0, 0x800BDDD8):
            ram.wr(a, 1, rng.choice([0, 1, 0x7F, 0x80, 0xFF, rng.getrandbits(8), rng.randrange(0, 40)]))
        ram.wr(0x80065A10, 4, rng.choice([0, 0x40, 0x200, 0x400, 0x600, 0xE00, 0x1A00, rng.getrandbits(32), rng.getrandbits(32), 0x1E00]))

    def test_hud_racer_panel(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(10000):
            ram = self.world(0x300)
            sp = rng.choice([self.SP, self.SP, 0x801C0000 + 8 * rng.randrange(0, 40)])
            racer = A + 0x800 + 4 * rng.randrange(0, 20)
            self.racer_world(ram, racer)
            self.hud_world(ram, sp, 9)
            x, y = rng.choice([self.rnd(), rng.randrange(-300, 600) & 0xFFFFFFFF]), rng.choice([self.rnd(), rng.randrange(-300, 600) & 0xFFFFFFFF])
            flag = rng.choice([0, 1, 0x100, 0xFF, 0x1FF, rng.getrandbits(32), 0, 1])
            hsp = sp - 88
            r = self.chk(ram, 0x80098E64, (racer, x, y, flag), "mmr_hud_racer_panel", "b15_hud_racer_panel", cargs=(sp, racer, x, y, flag), sp=sp,
                         ignore=((hsp - 0x100, hsp - 16), (hsp - 12, sp)))
            w = ram.rd(racer + 0x2A0, 4)
            seen.add((r is None, (w >> 21) & 7 != 0, (w >> 19) & 1, (w >> 11) & 3 == 0, flag & 0xFF != 0))
        self.assertTrue(any(s[0] for s in seen) and any(not s[0] for s in seen))
        self.assertGreater(len([s for s in seen if not s[0]]), 8, seen)
        self.assert_all_executed("b15_hud_racer_panel", 0x80098E64)

    def test_hud_score_icons(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(6000):
            ram = self.world(0x300)
            sp = rng.choice([self.SP, self.SP, 0x801C0000 + 8 * rng.randrange(0, 40)])
            self.hud_world(ram, sp, 31)
            self.clock_world(ram)
            pos = rng.choice([A + 0x400 + 4 * rng.randrange(0, 20), A + 0x400 + 4 * rng.randrange(0, 20), A + 0x400, 0x80065A14 - 2 * rng.randrange(0, 3)])
            for off in (0, 2):
                ram.wr(pos + off, 2, rng.choice([0, 1, 0xFFFF, 0x7FFF, 0x8000, rng.getrandbits(16), rng.randrange(0, 300), 320]))
            rect = rng.choice([0x800BDD5C, 0x800BDD5C, A + 0x500 + 4 * rng.randrange(0, 8), A + 0x1000 + 28 * rng.randrange(0, 20), pos + 4 * rng.randrange(-2, 3)])
            if rect != 0x800BDD5C:
                ram.wr(rect + 4, 2, rng.choice([0, 1, 8, 10, 0xFFFF, 0x7FFF, rng.getrandbits(16), rng.randrange(0, 40)]))
                if rng.random() < 0.5:
                    ram.wr(rect, 4, rng.choice([0, rng.getrandbits(32), 0x00040003]))
            else:
                ram.wr(rect + 4, 2, rng.choice([0, 8, 10, 12, rng.getrandbits(16)]))
            count = rng.choice([0, 1, 2, 3, 4, 5, 8, 10, 31, rng.randrange(0, 12), rng.randrange(0, 32)])
            ram.wr(0x80065A14, 4, (ram.rd(0x80065A14, 4) & 0xC1FFFFFF) | (count << 25))
            frm, to = rng.choice([0, 1, 2, 3, 5, 31, 0xFFFFFFFF, 0x80000000, rng.getrandbits(32), rng.randrange(-2, 12) & 0xFFFFFFFF]), rng.choice([0, 1, 2, 3, 5, 31, 0xFFFFFFFF, 0x7FFFFFFF, rng.randrange(-2, 12) & 0xFFFFFFFF])
            sprite = A + 0x1000 + 28 * rng.randrange(0, 40)
            ia = rng.choice([0, A + 0x1000 + 28 * rng.randrange(0, 40), A + 0x1000 + 28 * rng.randrange(0, 40)])
            ib = rng.choice([0, A + 0x1000 + 28 * rng.randrange(0, 40), A + 0x1000 + 28 * rng.randrange(0, 40)])
            hsp = sp - 64
            try:
                r = self.chk(ram, 0x80098878, (pos, sprite, ia, ib), "mmr_hud_score_icons", "b15_hud_score_icons", cargs=(sp, pos, sprite, ia, ib, rect, frm, to), sp=sp,
                             stack=(rect, frm, to), ignore=((hsp - 0x100, hsp - 16), (hsp - 12, sp)))
            except AssertionError as e:
                raise AssertionError("%s [sp %08X rect %08X from %08X to %08X count %d ot %08X ptr %08X cnt %08X]" % (e, sp, rect, frm, to, count, ram.rd(0x80079250, 4), ram.rd(0x80068AFC, 4), ram.rd(0x80068B00, 4)))
            seen.add((r is None, r if r in (0, 1) else -1, count > 0))
        self.assertTrue({(True, -1, True), (False, 0, False), (False, 0, True), (False, 1, True)} <= seen, seen)
        self.assert_all_executed("b15_hud_score_icons", 0x80098878)

    # ---- SpriteDraw3D ----

    quad_world = DecompBatch11.quad_world

    def sd3_world(self, ram, sp, flags):
        """GTE state that projects, the camera matrix 0x800702A0, the scale words 0x80064C5C, the quad build world (descriptor at A + 0x100,
        colour at A + 0x300), a sprite record at A + 0x600 with the given flags half, an optional matrix at A + 0x500."""
        rng = self.rng
        A = self.AREA
        self.proj_state(ram)
        ident = rng.random() < 0.7
        for i in range(9):
            ram.wr(0x800702A0 + 2 * i, 2, ((0x1000 if i in (0, 4, 8) else 0) if ident else self.r16()) & 0xFFFF)
        for i in range(3):
            ram.wr(0x800702A0 + 20 + 4 * i, 4, rng.choice([0, 0, 50, -50 & 0xFFFFFFFF, self.v32()]))
            ram.wr(0x80064C5C + 4 * i, 4, rng.choice([0x1000, 0x1000, 0x1000, 0x800, self.v32()]))
        self.fill(ram, A + 0x500, 0x80)
        for i in range(9):
            ram.wr(A + 0x500 + 2 * i, 2, ((0x1000 if i in (0, 4, 8) else 0) if rng.random() < 0.6 else self.r16()) & 0xFFFF)
        self.quad_world(ram, A + 0x100, 0, A + 0x200, A + 0x300, 0)
        if rng.random() < 0.8:                                           # a usable slot and write pointer
            ram.wr(0x80079250, 4, rng.choice([0x80100000, 0x80120000, 0x80130000]))
        if rng.random() < 0.75:
            ram.wr(0x80068AFC, 4, rng.choice([0x80150000, 0x80150100, 0x80160000, 0x80170000]))
        if rng.random() < 0.5:
            ram.wr(0x80068B00, 4, rng.choice([0, 5, 1000]))
        ptr = ram.rd(0x80068AFC, 4)
        room = rng.choice([ptr + 40 + 1, ptr + 40 + 0x400, ptr + 40 + 0x10000, ptr + 40 + 0x100000, ptr + 40, ptr + 39, ptr, ptr - 5000, rng.getrandbits(32),
                           0x80000000, 0x80000010, 0x7FFFFFFF, ptr + 40 + 2, ptr + 40 + 0x400, ptr + 40 + 0x400]) & 0xFFFFFFFF
        ram.wr(0x80079254, 4, room)
        d = A + 0x600
        self.fill(ram, d, 0x40)
        ram.wr(d, 4, A + 0x100)
        for off in (4, 8, 12):
            ram.wr(d + off, 4, rng.choice([0, 1, 100, -100 & 0xFFFFFFFF, rng.randrange(-300, 300) & 0xFFFFFFFF, rng.getrandbits(16), 0x7FFF, 0x8000, 0xFFFF,
                                           rng.randrange(-3000, 3000) & 0xFFFFFFFF, self.v32(), rng.getrandbits(20)]))
        for off in (16, 18, 20):
            ram.wr(d + off, 2, rng.choice([0, 0x400, 0x800, 0xC00, 0xFFF, 0x1000, 0xFFFF, self.r16(), self.r16(), rng.getrandbits(16)]))
        ram.wr(d + 22, 2, flags)
        ram.wr(d + 24, 4, rng.choice([0, 1, 0x40, 0x100, 0x400, 0x1000, rng.randrange(0, 0x800), -0x40 & 0xFFFFFFFF, 0x7FFF, 0x8000, 0xFFFF, rng.getrandbits(32),
                                      0x7FFFFFFF, 0x80000000, rng.randrange(0, 0x4000)]))
        return d

    def test_sprite_draw3d(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(9000):
            ram = self.world(0x300)
            sp = rng.choice([self.SP, self.SP, 0x801C0000 + 8 * rng.randrange(0, 40)])
            low = rng.choice([0, 0, 1, 0xFF, rng.getrandbits(8), 0x80, 1])
            high = rng.choice([0, 0, 0x100, 0xFF00, rng.getrandbits(8) << 8, 0x100])
            d = self.sd3_world(ram, sp, low | high)
            ram.pgxp = rng.random() < 0.04
            colour = rng.choice([A + 0x300, A + 0x300, A + 0x300, sp - 20, sp - 16, sp - 12, sp - 8, sp - 24])         # not sp - 28: the saved ra of CameraMatrixSet there
            layer = rng.choice([0, 1, 2, 5, 0x10, 0xFF, rng.getrandbits(8), 0x3FFFFFFF, 0x40000000, 0x7FFFFFFF, 0xFFFFFFFF, 0x80000000, rng.getrandbits(32), 0xFFFFFFF0])
            matrix = rng.choice([0, 0, A + 0x500, A + 0x500])
            if ram.rd(d + 24, 4) == 0 and rng.random() < 0.8:
                ram.wr(d + 24, 4, 0x200)
            try:
                r = self.chk(ram, 0x8001B2B4, (d, colour, layer, matrix), "mmr_sprite_draw3d", "b15_sprite_draw3d", cargs=(sp, d, colour, layer, matrix), sp=sp, spy=True,
                             ignore=((sp - 0x100, sp - 40), (sp - 28, sp - 24), (sp - 4, sp)))
            except AssertionError as e:
                raise AssertionError("%s [flags %04X sp %08X desc %s]" % (e, ram.rd(d + 22, 2), sp, [hex(ram.rd(d + o, 4)) for o in (0, 4, 8, 12, 16, 20, 24)]))
            seen.add((low != 0, high != 0, matrix != 0, r is None, r == self.KEEP))
        paths = {(s[0], s[1]) for s in seen if not s[3]}
        self.assertEqual(paths, {(True, False), (True, True), (False, True), (False, False)}, seen)
        self.assertTrue(any(s[4] for s in seen), "the no-room path was not taken")
        self.assertTrue(any(s[3] for s in seen), "no case declined")
        self.assertTrue(any(s[0] and not s[1] and s[2] and not s[3] for s in seen))
        self.assertTrue(any(not s[0] and not s[1] and s[2] and not s[3] for s in seen))
        self.assert_all_executed("b15_sprite_draw3d", 0x8001B2B4)

    # ---- the GTE model: RTPT and the register transfers SpriteDraw3D uses ----

    def test_gte_model_runtime_batch15(self):
        """The model against the REAL gte.cpp for what batch 15 issues that earlier batches did not: mtc2 of VXY1 / VZ1 / VXY2 / VZ2 (plain
        stores and the helper), RTPT (sf 1 / 0, lm 0 / 1) followed by swc2 of SXY0..2, mfc2 of SZ1..3, a second RTPS (V0 reloaded) and mfc2
        of MAC0 / SZ2, ctc2 of DQA (helper) and DQB (plain). All 64 words and the values read, on states with edge values and on states
        that project; every flag bit RTPT can raise is raised by some case."""
        lib = self.real_gte
        if lib is None:
            self.skipTest("no C++ compiler, or gte.cpp did not build")
        rng = self.rng
        bad = []
        flags = 0
        for n in range(30000):
            g = Gte()
            self.noise_gte(g)
            if n % 3 != 0:                                       # a state that projects
                g.c[0] = rng.choice([0x1000, rng.getrandbits(32) & 0x0FFF0FFF, rng.getrandbits(32)])
                g.c[1] = rng.choice([0, rng.getrandbits(32) & 0x0FFF0FFF, rng.getrandbits(32)])
                g.c[2] = rng.choice([0x1000, rng.getrandbits(32) & 0x0FFF0FFF])
                g.c[3] = rng.choice([0, rng.getrandbits(32) & 0x0FFF0FFF])
                g.c[4] = rng.choice([0x1000, rng.getrandbits(16)])
                for r in (5, 6, 7):
                    g.c[r] = rng.choice([0, rng.randrange(0, 0x2000), self.v32()])
                g.c[24] = rng.choice([(rng.randrange(-300, 300) << 16) & 0xFFFFFFFF, self.v32()])
                g.c[25] = rng.choice([(rng.randrange(-300, 300) << 16) & 0xFFFFFFFF, self.v32()])
                g.c[26] = rng.choice([100, 0x200, 0x400, 0xFFFF, rng.getrandbits(16), 0x8000, 0x7FFF])
            wide = n % 5 == 0
            ops = [('ctc2h', 27, rng.choice([0, 0x100, 0xFFFF, rng.getrandbits(32), 0x1000])), ('ctc2d', 28, rng.choice([0, 0x1000000, self.v32()]))]
            for reg in (0, 2, 4):
                ops.append(('mtc2d', reg, self.v32() if wide else (rng.randrange(-0x3000, 0x3000) & 0xFFFF) | ((rng.randrange(-0x3000, 0x3000) & 0xFFFF) << 16)))
            for reg in (1, 3, 5):
                ops.append(('mtc2', reg, self.v32() if wide else rng.choice([rng.randrange(0, 0x3000), rng.randrange(0, 0x1000), rng.getrandbits(16), self.v32()])))
            cmd = rng.choice([0x0280030, 0x0280030, 0x0280030, 0x0200030, 0x0280430, 0x0200430])
            ops += [('cop2', cmd), ('mtc2d', 0, self.v32()), ('mtc2', 1, rng.randrange(0, 0x3000)), ('swc2', 12), ('swc2', 13), ('swc2', 14),
                    ('mfc2h', 17), ('mfc2h', 18), ('mfc2h', 19), ('cop2', 0x0180001), ('mfc2h', 18), ('swc2', 14), ('mfc2d', 24), ('mfc2d', 27), ('mfc2d', 25)]
            want = run_real_gte(lib, g, ops)
            have = model_run(g.copy(), ops)
            if (want[0], want[1], want[2]) != (have[0], have[1], have[2]):
                bad.append(n)
            else:
                flags |= want[1][31]
        self.assertEqual(bad[:5], [])
        for bit in (12, 13, 14, 15, 16, 17, 18, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31):
            self.assertTrue(flags >> bit & 1, "no case raised RTPT / RTPS flag bit %d" % bit)

    def test_gte_model_rtpt_formula(self):
        """RTPT of the model against closed forms: with the identity rotation, no translation, H = z for every vertex the divide is exactly
        1.0 (0x10000), so the screen point is (x, y) + the offset, SZ is z, and the FIFOs hold the three vertices in order; MAC0 / IR0 come from
        the third vertex only; the flags of the three vertices accumulate."""
        g = Gte()
        for kk, w in ((0, 0x1000), (2, 0x1000), (4, 0x1000)):
            g.ctc2(kk, w)
        g.ctc2(26, 0x400)                                                  # H
        g.ctc2(27, 2)                                                      # DQA
        g.ctc2(28, 0x1000)                                                 # DQB
        g.ctc2(24, 0)
        g.ctc2(25, 0)
        verts = [(10, -20, 0x400), (-300, 7, 0x400), (123, 456, 0x400)]
        for i, (x, y, z) in enumerate(verts):
            g.mtc2(2 * i, (x & 0xFFFF) | ((y & 0xFFFF) << 16))
            g.mtc2(2 * i + 1, z)
        g.cop2(0x0280030)
        self.assertEqual([_h16(g.d[12 + i]) for i in range(3)], [10, -300, 123])             # SXY0..2 x
        self.assertEqual([_h16(g.d[12 + i] >> 16) for i in range(3)], [-20, 7, 456])         # y
        self.assertEqual([g.d[17], g.d[18], g.d[19]], [0x400] * 3)                          # SZ1..3
        self.assertEqual(g.d[24], 2 * 0x10000 + 0x1000)                                      # MAC0 = DQA * q + DQB of the third vertex
        self.assertEqual(g.d[8], 0x21)                                                       # IR0 = MAC0 >> 12
        self.assertEqual([_h16(g.d[25 + k]) for k in range(3)], [123, 456, 0x400])           # MAC1..3 of the last vertex
        self.assertEqual(g.c[31], 0)
        # a vertex with z = 0 in the middle: its divide overflows (flag 17), SZ2 = 0, its point saturates; the flags stay for the whole command
        g2 = g.copy()
        g2.mtc2(3, 0)
        g2.mtc2(2, (5000 & 0xFFFF) | ((0xF000) << 16))
        g2.cop2(0x0280030)
        self.assertEqual(g2.d[18], 0)
        self.assertTrue(g2.c[31] >> 17 & 1)
        self.assertEqual((_h16(g2.d[13]), _h16(g2.d[13] >> 16)), (0x3FF, -0x400))
        self.assertTrue(g2.c[31] >> 31 & 1)
        # RTPT = RTPS on V0, V1, V2 in turn (the FIFOs and the flags), except that MAC0 / IR0 are set by the last one only
        a = g.copy()
        b = g.copy()
        b.d[24], b.d[8] = 0x1234, 0x77
        for vi in range(3):
            one = b.copy()
            one.d[0], one.d[1] = b.d[2 * vi], b.d[2 * vi + 1]
            one.cop2(0x0280001)
            b.d[12:15] = one.d[12:15]
            b.d[16:20] = one.d[16:20]
            b.c[31] = b.c[31] | one.c[31]
        a.d[24], a.d[8] = 0x1234, 0x77
        a.cop2(0x0280030)
        self.assertEqual(a.d[12:15] + a.d[16:20], b.d[12:15] + b.d[16:20])


    # ---- ProjectionSetup ----

    def test_projection_setup(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(6000):
            ram = self.world(0x200)
            self.proj_state(ram)
            ram.pgxp = rng.random() < 0.04
            size = A + 4 * rng.randrange(0, 30)
            ram.wr(size, 2, rng.choice([320, 640, 512, 256, 0, 1, 2, 3, 0xFFFF, 0x8000, 0x7FFF, 12042, 12043, 12041, rng.getrandbits(16), rng.randrange(0, 700), rng.randrange(0, 700), -rng.randrange(0, 700) & 0xFFFF]))
            ram.wr(size + 2, 2, rng.choice([240, 480, 256, 0, 1, 2, 3, 0xFFFF, 0x8000, 12042, 12043, rng.getrandbits(16), rng.randrange(0, 500), rng.randrange(0, 500)]))
            h = rng.choice([0x200, 0x400, 0x100, 0x1000, 0x800, 0, 1, 0xFFFFFFFF, 6021, 0x7FFFFFFF, 0x80000000, rng.getrandbits(16), rng.getrandbits(32), 0x200, 0x400, 0x400])
            for i in range(3):
                ram.wr(0x80064C5C + 4 * i, 4, rng.choice([0x1000, 0x1000, 0x1000, 0x1800, 0x800, 0x2000, 0, 1, 0xFFFFFFFF, 6021, rng.getrandbits(32), rng.randrange(1, 0x4000)]))
            ram.wr(0x80065098, 4, rng.choice([0x1000, 0x800, 0x1800, 0xA00, 0, 1, 6021, 0xFFFFFFFF, 0x80000000, rng.getrandbits(32), rng.getrandbits(16), rng.randrange(0, 0x2000)]))
            for i in range(8):
                ram.wr(0x800650A0 + i, 1, rng.choice([0xFF, 1, 0xFF, 1, 0x80, 0x7F, 0, rng.getrandbits(8)]))
            ram.wr(0x80065A10, 4, rng.choice([0, 0x40, 0x80, 0x100, 0x1C0, rng.getrandbits(32)]))
            sp = rng.choice([self.SP, self.SP, 0x801C0000 + 8 * rng.randrange(0, 40)])
            if rng.random() < 0.1:                                      # the size pointer on the record that is rewritten
                size = rng.choice([0x80076140, 0x80076164, 0x80076166 - 2, 0x8007617C, 0x80076184, 0x80065098])
                ram.wr(size, 4, rng.getrandbits(32))
            r = self.chk(ram, 0x80028790, (size, h), "mmr_projection_setup", "b15_projection_setup", cargs=(size, h), sp=sp, spy=True,
                         ignore=((sp - 0x100, sp),))
            seen.add((r is None, ram.pgxp))
        self.assertTrue({(True, False), (True, True), (False, False)} <= seen, seen)
        self.assert_all_executed("b15_projection_setup", 0x80028790)

    def test_zz_credits(self):
        """Mean instruction count of each original over the cases above (the `credit` of the table): printed, and sane."""
        for tag, counts in sorted(self.icounts.items()):
            if tag.startswith("b15_"):
                mean = sum(counts) / len(counts)
                self.assertGreater(mean, 0)
                print("CREDIT %s %d (%d cases)" % (tag, round(mean), len(counts)))
        for tag, (declined, taken) in sorted(self.outcomes.items()):
            if tag.startswith("b15_"):
                print("OUTCOME %s declined %d taken %d" % (tag, declined, taken))




BATCH16_INT = ('mmr_path_eval_dual', 'mmr_path_eval_pair', 'mmr_path_seek_tag', 'mmr_path_seek_tag_from_start', 'mmr_gte_set_light_matrix',
               'mmr_gte_set_color_matrix', 'mmr_gte_lights_default', 'mmr_gte_restore_back_color', 'mmr_back_color_set_indexed',
               'mmr_light_matrix_mul', 'mmr_light_matrix_mul_keep', 'mmr_light_rows_set', 'mmr_instance_attach_matrix',
               'mmr_instance_matrix_build', 'mmr_rect_fill', 'mmr_hud_score_panel', 'mmr_hud_score_row', 'mmr_hud_panel_background',
               'mmr_bsp_plane_height_at_point', 'mmr_bsp_hits_plane_offsets', 'mmr_model_prims_prepare')
BATCH16_U32 = ('mmr_instance_clear_spin', 'mmr_racer_spin_clear', 'mmr_instance_set_spin', 'mmr_racer_spin_set', 'mmr_anim_track_is_hold',
               'mmr_anim_release_hold', 'mmr_camera_shake', 'mmr_race_camera_shake', 'mmr_rect_frame_draw')

# the size of the records of each primitive block type (jump table 0x80063440; the types 8..15 are the original's `break`), read from the code
k_stride = {0: 32, 1: 40, 2: 44, 3: 52, 4: 40, 5: 52, 6: 52, 7: 64, 16: 32, 17: 40, 18: 44, 19: 52, 20: 56, 21: 76, 22: 68, 23: 88}


@unittest.skipUnless(CC, "no C compiler")
@unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
class DecompBatch16(_OriginalVsC, unittest.TestCase):
    """Batch 16: functions that call another function of the earlier batches, the callee first: the instance and racer spin, the animation
    hold, the camera shake, the path pair / dual / tag search, the GTE light and colour matrix setters, the light matrix product (MVMVA
    with the light matrix, SQR), the instance matrix build, the rectangle fill and frame, the VS score panels, the BSP plane offsets and the
    model primitive preparation. The same comparison and coverage check as batches 13 to 15 (`chk`: v0, every byte of RAM and all 64 GTE
    words against the original instructions, callees included, with the dead frame of the original left out), the same checks of the
    declines (the original traps, breaks, never returns or the PGXP engine is on) and the same GTE model, which gained SQR, ctc2 of the
    colour matrix registers 16..19 and mfc2 of IR1..3 this batch (checked against the real gte.cpp)."""

    c = DecompBatch5.c
    fill = DecompBatch8.fill
    noise = DecompBatch11.noise
    r16 = DecompBatch11.r16
    v32 = DecompBatch11.v32
    noise_gte = DecompBatch11.noise_gte
    spy_on_fixmul = DecompBatch7.spy_on_fixmul
    FIXMUL_SPY = DecompBatch7.FIXMUL_SPY
    SPY_FLAG = DecompBatch7.SPY_FLAG
    chk = DecompBatch13.chk
    unsafe = staticmethod(DecompBatch13.unsafe)
    ptr = DecompBatch13.ptr
    rnd = DecompBatch13.rnd
    proj_state = DecompBatch13.proj_state
    packet_world = DecompBatch13.packet_world
    clock_world = DecompBatch9.clock_world
    hud_world = DecompBatch15.hud_world
    racer_world = DecompBatch15.racer_world
    COLOUR_WORDS = DecompBatch15.COLOUR_WORDS
    AREA = 0x80140000
    LIMIT = 120000
    KEEP = 0xCAFE0001
    SP = 0x801F0000
    H16 = DecompBatch11.H16
    RAM_END = Ram.SIZE
    outcomes = {}                                       # tag -> [calls the C declined, calls it took]

    @classmethod
    def setUpClass(cls):
        super().setUpClass()
        for name in BATCH16_INT:
            getattr(cls.core, name).restype = ctypes.c_int
        for name in BATCH16_U32:
            getattr(cls.core, name).restype = ctypes.c_uint32
        cls.gtmp = tempfile.mkdtemp()
        cls.real_gte = build_real_gte(cls.gtmp)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.gtmp, ignore_errors=True)
        super().tearDownClass()

    def world(self, n=0x400):
        ram = self.base.copy()
        self.noise(ram)
        self.fill(ram, self.AREA, n)
        return ram

    def sp_choice(self):
        return self.rng.choice([self.SP, self.SP, 0x801C0000 + 8 * self.rng.randrange(0, 40)])

    # ---- the spin ----

    def test_spin(self):
        """InstanceClearSpin, RacerSpinClear, InstanceSetSpin, RacerSpinSet: racer records and instances that overlap (the pointer word
        +0x2E4 inside the instance fields the call rewrites, the flag half next to a rate)."""
        rng = self.rng
        A = self.AREA
        for k in range(5000):
            ram = self.world(0x500)
            sp = self.sp_choice()
            racer = A + 0x100 + 4 * rng.randrange(0, 40)
            inst = rng.choice([A + 0x400 + 4 * rng.randrange(0, 60), A + 0x400 + 2 * rng.randrange(0, 60), racer + 0x2E4 - 32 - 2 * rng.randrange(-6, 12),
                               racer + 0x2E4 - 56 - 2 * rng.randrange(-3, 3), racer - 8 * rng.randrange(0, 6)])
            ram.wr(racer + 0x2E4, 4, inst)
            ram.wr(inst + 56, 2, rng.choice([0, 0xFFFF, 0x100, 0xFEFF, rng.getrandbits(16)]))
            kw = dict(sp=sp, ignore=((sp - 0x40, sp),))
            self.chk(ram, 0x80026964, (inst,), "mmr_instance_clear_spin", "b16_instance_clear_spin", mode="u32", **kw)
            self.chk(ram, 0x80039108, (racer,), "mmr_racer_spin_clear", "b16_racer_spin_clear", mode="u32", **kw)
            a = (self.rnd(), self.rnd(), self.rnd())
            self.chk(ram, 0x80026938, (inst,) + a, "mmr_instance_set_spin", "b16_instance_set_spin", mode="u32", **kw)
            self.chk(ram, 0x80039138, (racer,) + a, "mmr_racer_spin_set", "b16_racer_spin_set", mode="u32", **kw)
        for tag, entry in (("b16_instance_clear_spin", 0x80026964), ("b16_racer_spin_clear", 0x80039108), ("b16_instance_set_spin", 0x80026938),
                           ("b16_racer_spin_set", 0x80039138)):
            self.assert_all_executed(tag, entry)

    # ---- the animation hold ----

    def test_anim_hold(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(6000):
            ram = self.world(0x800)
            sp = self.sp_choice()
            inst = A + 0x100 + 4 * rng.randrange(0, 30)
            rec = rng.choice([A + 0x400 + 4 * rng.randrange(0, 30), inst + 4 * rng.randrange(-3, 6), inst])
            ram.wr(inst + 8, 4, rec)
            ram.wr(rec + 0x208, 4, rng.choice([0, 1, 2, 3, 0xFFFFFFFF, 0xFFFFFFFD, rng.getrandbits(32), 2, 2]))
            tbl = rng.choice([A + 0x1000, A + 0x1000, A + 0xC00 + 4 * rng.randrange(0, 20), rec + 4 * rng.randrange(-8, 8), inst + 4 * rng.randrange(-4, 8)])
            ram.wr(rec + 4, 4, tbl)
            ram.wr(inst + 0x48, 2, rng.choice([0, 1, 2, 5, 0xFFFF, rng.getrandbits(16), rng.randrange(0, 12)]))
            ram.wr(inst + 0x4A, 2, rng.choice([0, 1, 2, 5, 0xFFFF, rng.getrandbits(16), rng.randrange(0, 12)]))
            idx = (ram.rd(inst + 0x48, 2) + ram.rd(inst + 0x4A, 2))
            if idx < 0x400 and rng.random() < 0.9:
                for j in range(0, 14):
                    ram.wr(tbl + 12 * idx + 8, 2, rng.choice([0x10, 0, 0x1F, 0xFFEF, 0xFFFF, rng.getrandbits(16)]))
            if rng.random() < 0.3:
                ram.wr(inst + 0x38, 4, rng.choice([0, 0xFFFFFFFF, 0x02000000, rng.getrandbits(32)]))
            kw = dict(sp=sp, ignore=((sp - 0x40, sp),))
            r = self.chk(ram, 0x8002521C, (inst,), "mmr_anim_track_is_hold", "b16_anim_track_is_hold", mode="u32", **kw)
            self.chk(ram, 0x800251D8, (inst,), "mmr_anim_release_hold", "b16_anim_release_hold", mode="u32", **kw)
            seen.add((r, ram.rd(ram.rd(inst + 8, 4) + 0x208, 4) & 2 != 0))
        self.assertEqual(seen, {(0, False), (0, True), (1, True)})
        self.assert_all_executed("b16_anim_track_is_hold", 0x8002521C)
        self.assert_all_executed("b16_anim_release_hold", 0x800251D8)

    # ---- the camera shake ----

    def test_camera_shake(self):
        rng = self.rng
        for k in range(4000):
            ram = self.world(0x100)
            sp = self.sp_choice()
            for n in range(24):
                ram.wr(0x800BF0DC + 4 * n, 4, rng.getrandbits(32))
            kw = dict(sp=sp, ignore=((sp - 0x40, sp),))
            self.chk(ram, 0x80023674, (self.rnd(), self.rnd(), self.rnd()), "mmr_camera_shake", "b16_camera_shake", mode="u32", **kw)
            n = rng.choice([0, 1, 2, 5, 11, 23, rng.randrange(0, 24), rng.randrange(0, 24), 0xFFFFFFFF, 0x40000000, 0x3FFFFFF0, 0x80000000, rng.getrandbits(32), rng.getrandbits(8)])
            self.chk(ram, 0x800B3C20, (n,), "mmr_race_camera_shake", "b16_race_camera_shake", mode="u32", **kw)
        self.assert_all_executed("b16_camera_shake", 0x80023674)
        self.assert_all_executed("b16_race_camera_shake", 0x800B3C20)

    # ---- the paths ----

    def path_world(self, ram, stride, a3, big=False):
        """A path state at A + 4 k, its key table so that the key of the state's segment starts at `seg`; returns (state, seg)."""
        rng = self.rng
        A = self.AREA
        seg = A + 0x400 + 2 * rng.randrange(0, 8)
        st = A + 4 * rng.randrange(0, 20)
        idx = rng.choice([0, 1, 2, 3, 5, 0xFFFFF, rng.getrandbits(20), 0x7FFFF, 0x80000, 0xFFFF, 0x80001])
        frac = rng.choice([0, 0xFFF, 0x400, 0x800, 0x3FF, rng.getrandbits(12), 4, 0xFFC])
        ram.wr(st, 4, (idx << 12 | frac) & 0xFFFFFFFF)
        ram.wr(st + 12, 4, rng.choice([seg - stride * idx - 4 - a3, seg - stride * idx - 4 - a3, seg - stride * idx - 4 - a3, rng.getrandbits(32), 0x7FFFFFFF, 0x7FFFFFF0,
                                       0x80000000, 0xFFFFFFFF, seg - stride * ((idx ^ 0xFFF00000) if idx & 0x80000 else idx) - 4 - a3]) & 0xFFFFFFFF)
        for j in range(0, 80):
            ram.wr(seg + 2 * j, 2, rng.choice([0, 1, 0xFFFF, 0x7FFF, 0x8000, rng.getrandbits(16), 0x1000, rng.randrange(0, 200), rng.randrange(-300, 300) & 0xFFFF]))
        return st, seg

    def test_path_eval_dual(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(8000):
            ram = self.world(0x800)
            a3 = rng.choice([0, 32, 32, 0, 2, 4, 8, 36, 0x44, 0xFFFFFFE0, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, rng.getrandbits(32), rng.randrange(0, 40) & ~1])
            st, seg = self.path_world(ram, 68, a3 if a3 < 0x100 else 0)
            o1 = rng.choice([A + 0x600 + 4 * rng.randrange(0, 8), seg + 4 * rng.randrange(-8, 8), st + 4 * rng.randrange(-3, 5), 0x7FFFFFFC, 0x7FFFFFF8, 0xFFFFFFF8])
            o2 = rng.choice([A + 0x700 + 4 * rng.randrange(0, 8), o1 + 4 * rng.randrange(-3, 4), seg + 4 * rng.randrange(-8, 8), 0x7FFFFFFC, 0x7FFFFFF0])
            if any(self.unsafe(o, 12) for o in (o1, o2) if o < 0x80100000 and o >= 0x80000000):
                o1, o2 = A + 0x600, A + 0x700
            r = self.chk(ram, 0x8001AC6C, (st, o1, o2, a3), "mmr_path_eval_dual", "b16_path_eval_dual")
            seen.add((r is None, a3 == 0, a3 == 32))
        self.assertTrue({(True, False, False), (False, True, False), (False, False, True)} <= seen, seen)
        self.assert_all_executed("b16_path_eval_dual", 0x8001AC6C)
        # the code behind PathEvalDual is the one of PathEval (0x8001AC80 on): the instructions 0x8001AC80 on were all executed through the entry of the dual
        self.assert_all_executed("b16_path_eval_dual", 0x8001AC80)

    def test_path_eval_pair(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(8000):
            ram = self.world(0x800)
            sp = self.sp_choice()
            st, seg = self.path_world(ram, 68, 0)
            tmp = sp - 32
            o1 = rng.choice([A + 0x600 + 4 * rng.randrange(0, 8), seg + 4 * rng.randrange(-8, 8), st + 4 * rng.randrange(-3, 5), 0x7FFFFFFC, 0xFFFFFFF8, tmp + 4 * rng.randrange(-4, 2), sp - 48 - 12 + 4 * rng.randrange(0, 3)])
            o2 = rng.choice([A + 0x700 + 4 * rng.randrange(0, 8), o1 + 4 * rng.randrange(-3, 4), seg + 4 * rng.randrange(-8, 8), 0x7FFFFFFC, tmp + 4 * rng.randrange(-4, 2), st + 4 * rng.randrange(-3, 5)])
            if any(self.unsafe(o, 12) for o in (o1, o2) if 0x80000000 <= o < 0x80100000):
                o1, o2 = A + 0x600, A + 0x700
            # a store of 12 bytes must not reach the saved s0 / s1 / ra of the original's frame (sp - 16 .. sp - 4), nor words just below
            bad = [o for o in (o1, o2) if o < sp and o + 12 > sp - 16]
            if bad:
                o1 = A + 0x600
                o2 = A + 0x700 if o2 in bad else o2
            r = self.chk(ram, 0x800285B4, (st, o1, o2), "mmr_path_eval_pair", "b16_path_eval_pair", cargs=(sp, st, o1, o2), sp=sp,
                         ignore=((sp - 0x100, sp - 32), (sp - 20, sp)))
            seen.add(r is None)
        self.assertEqual(seen, {True, False})
        self.assert_all_executed("b16_path_eval_pair", 0x800285B4)

    def seek_world(self, ram, nkeys=None):
        rng = self.rng
        A = self.AREA
        st = A + 4 * rng.randrange(0, 20)
        tbl = A + 0x400 + 2 * rng.randrange(0, 8)
        count = rng.choice([0, 1, 2, 3, 5, 10, 0x7FFF, 0x8000, 0xFFFF, rng.getrandbits(16), rng.randrange(0, 20), rng.randrange(0, 20)]) if nkeys is None else nkeys
        ram.wr(tbl, 2, count)
        idx = rng.choice([0, 0, 1, 2, 3, rng.randrange(-3, 12), 0xFFFFF, 0x80000, 0x7FFFF, rng.getrandbits(20), -rng.getrandbits(8)]) & 0xFFFFF
        ram.wr(st, 4, ((idx << 12) | rng.getrandbits(12)) & 0xFFFFFFFF)
        ram.wr(st + 12, 4, tbl)
        for i in range(0, 24):
            ram.wr(tbl + 36 * i + 36 + 2 * rng.randrange(0, 1), 2, rng.choice([1, 2, 3, 0, 0xFFFF, rng.getrandbits(16)]))
        return st, tbl

    def test_path_seek_tag(self):
        self.LIMIT = 36020                                       # 12 instructions a turn: 3000 turns end at 36011..36013 instructions, the 3001st would need 36023
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(8000):
            ram = self.world(0x800)
            st, tbl = self.seek_world(ram)
            if rng.random() < 0.15:                               # the state words overlap the key table
                st = tbl + 4 * rng.randrange(-4, 12)
                ram.wr(st + 12, 4, tbl)
                ram.wr(st, 4, rng.choice([0, 0x1000, 0x2000, rng.getrandbits(32)]))
            tag = rng.choice([1, 2, 3, 0, 0xFFFF, 0x10000, 0xFFFFFFFF, 0x10001, rng.getrandbits(32), rng.randrange(0, 5)])
            r = self.chk(ram, 0x80028414, (st, tag), "mmr_path_seek_tag", "b16_path_seek_tag")
            seen.add((r is None, r))
            r = self.chk(ram, 0x800283F4, (st, tag), "mmr_path_seek_tag_from_start", "b16_path_seek_tag_from_start", ignore=((self.SP - 0x40, self.SP),))
            seen.add(("start", r is None, r))
        self.assertTrue({(False, 0), (False, 1), (True, None)} <= seen, seen)
        # the limit of the scan: a tag found on the 3000th key is handled, on the 3001st the C declines (and the original goes on)
        for turn, declined in ((2999, False), (3000, False), (3001, True), (3002, True)):
            ram = self.world(0x100)
            st = A + 0x40
            tbl = A + 0x100
            ram.wr(tbl, 2, 0x7FFF)
            ram.wr(st, 4, 0)
            ram.wr(st + 12, 4, tbl)
            for i in range(0, 3010):
                ram.wr(tbl + 36 * i + 36, 2, 9)
            ram.wr(tbl + 36 * (turn - 1) + 36, 2, 7)
            for fn, entry in (("mmr_path_seek_tag", 0x80028414), ("mmr_path_seek_tag_from_start", 0x800283F4)):
                r = self.chk(ram, entry, (st, 7), fn, "b16x_" + fn[4:], ignore=((self.SP - 0x40, self.SP),))
                self.assertEqual(r is None, declined, (turn, fn))
        # the end of the table exactly at the limit is not a decline
        ram = self.world(0x100)
        st, tbl = A + 0x40, A + 0x100
        ram.wr(tbl, 2, 3000)
        ram.wr(st, 4, 0)
        ram.wr(st + 12, 4, tbl)
        for i in range(0, 3010):
            ram.wr(tbl + 36 * i + 36, 2, 9)
        self.assertEqual(self.chk(ram, 0x80028414, (st, 7), "mmr_path_seek_tag", "b16x_path_seek_tag"), 0)
        self.assert_all_executed("b16_path_seek_tag", 0x80028414)
        self.assert_all_executed("b16_path_seek_tag_from_start", 0x800283F4)

    # ---- the GTE model: what batch 16 adds (SQR, ctc2 16..19, mfc2 of IR1..3) ----

    def test_gte_model_runtime_batch16(self):
        """The model against the REAL gte.cpp for what batch 16 issues that earlier batches did not: ctc2 of the colour matrix (16..19 plain, 20
        the helper), SQR (sf 0 / 1, lm 0 / 1) after mtc2 of IR1..3 and mfc2 of IR1..3 through the helper, then the light-matrix MVMVA of
        LightMatrixMul (mtc2 of V0 / V1 and the command). All 64 words and the values read, on states with edge values; every flag bit SQR
        can raise (22, 23, 24 and 31) is raised by some case."""
        lib = self.real_gte
        if lib is None:
            self.skipTest("no C++ compiler, or gte.cpp did not build")
        rng = self.rng
        bad = []
        flags = 0
        for n in range(30000):
            g = Gte()
            self.noise_gte(g)
            ops = [('ctc2d', 16, self.v32()), ('ctc2d', 17, self.v32()), ('ctc2d', 18, self.v32()), ('ctc2d', 19, self.v32()),
                   ('ctc2h', 20, self.v32())]
            small = n % 3 == 0
            for k in range(3):
                ops.append(('mtc2', 9 + k, rng.choice([rng.randrange(-60, 60), rng.randrange(-3000, 3000), rng.getrandbits(32), self.v32(), 0x7FFF, 0x8000,
                                                       0xFFFF8000, 2896, 2897, 2895, -2896 & 0xFFFFFFFF]) if not small else rng.randrange(-70, 70)))
            cmd = rng.choice([0x0A80428, 0x0A00428, 0x0A80028, 0x0A00028])
            ops += [('cop2', cmd), ('mfc2h', 9), ('mfc2h', 10), ('mfc2h', 11), ('mfc2d', 25), ('mfc2d', 26), ('mfc2d', 27)]
            for reg in (8, 9, 10, 11):
                ops.append(('ctc2d', reg, self.v32()))
            ops.append(('ctc2h', 12, self.v32()))
            ops += [('mtc2d', 0, self.v32()), ('mtc2', 1, self.v32()), ('cop2', 0x4A6012), ('mfc2h', 9), ('mfc2h', 10), ('mfc2h', 11),
                    ('mfc2d', 25), ('mfc2d', 26), ('mfc2d', 27)]
            want = run_real_gte(lib, g, ops)
            have = model_run(g.copy(), ops)
            if (want[0], want[1], want[2]) != (have[0], have[1], have[2]):
                bad.append(n)
            else:
                flags |= want[1][31]
        self.assertEqual(bad[:5], [])
        for bit in (22, 23, 24, 31):
            self.assertTrue(flags >> bit & 1, "no case raised flag bit %d" % bit)

    def test_gte_model_sqr_formula(self):
        """SQR of the model against its closed form: MAC = IR * IR >> (12 sf), IR = the MAC clamped to 0x7FFF (the squares are not negative, so lm
        changes nothing), the flag bit 24 / 23 / 22 for IR1 / 2 / 3 when it clamped, bit 31 with them; mtc2 of IR keeps the low half sign-extended."""
        for sf in (0, 1):
            for lm in (0, 1):
                cmd = 0x0A00028 | (sf << 19) | (lm << 10)
                g = Gte()
                vals = (0x1234, -0x8000, 181)
                for k, v in enumerate(vals):
                    g.mtc2(9 + k, v & 0xFFFF)
                g.cop2(cmd)
                for k, v in enumerate(vals):
                    mac = (v * v) >> (12 * sf)
                    self.assertEqual(g.d[25 + k], mac & 0xFFFFFFFF)
                    self.assertEqual(g.d[9 + k], min(mac, 0x7FFF) & 0xFFFFFFFF)
                want = 0
                for k, v in enumerate(vals):
                    if (v * v) >> (12 * sf) > 0x7FFF:
                        want |= 1 << (24 - k)
                self.assertEqual(g.c[31], want | (0x80000000 if want & 0x7F87E000 else 0))
        g = Gte()
        g.mtc2(9, 0xFFFF)                                                   # -1
        g.cop2(0x0A80428)
        self.assertEqual((g.d[25], g.d[9], g.c[31]), (0, 0, 0))             # 1 >> 12 = 0
        self.assertEqual(g.mfc2(9), 0)
        g.mtc2(9, 0x8000)
        self.assertEqual(g.mfc2(9), 0xFFFF8000)

    # ---- the GTE setters ----

    def matrix_words(self, ram, m):
        rng = self.rng
        for k in range(5):
            ram.wr(m + 4 * k, 4, rng.choice([self.v32(), rng.getrandbits(32), 0x10000000 | 0x1000, 0x1000, 0, 0xFFFF8000, 0x7FFF7FFF]))

    def test_gte_setters(self):
        """GteSetLightMatrix, GteSetColorMatrix, GteLightsDefault, GteRestoreBackColor, BackColorSetIndexed: ctc2 only (v0 left alone, but
        BackColorSetIndexed leaves 3 i); every GTE word is compared, and the PGXP engine being on makes the C decline."""
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(5000):
            ram = self.world(0x400)
            ram.pgxp = rng.random() < 0.05
            sp = self.sp_choice()
            m = A + 4 * rng.randrange(0, 60)
            self.matrix_words(ram, m)
            for off in (0, 2, 4):
                ram.wr(0x80019E54 + off, 2, rng.choice([0, 0xFFFF, 0x8000, 0x7FFF, rng.getrandbits(16), 0x1000]))
            kw = dict(sp=sp, ignore=((sp - 0x40, sp),))
            r1 = self.chk(ram, 0x8001A3D0, (m,), "mmr_gte_set_light_matrix", "b16_gte_set_light_matrix", mode="nov0", **kw)
            r2 = self.chk(ram, 0x8001A3FC, (m,), "mmr_gte_set_color_matrix", "b16_gte_set_color_matrix", mode="nov0", **kw)
            r3 = self.chk(ram, 0x8001A3A8, (), "mmr_gte_lights_default", "b16_gte_lights_default", mode="nov0", cargs=(), **kw)
            r4 = self.chk(ram, 0x8001A428, (), "mmr_gte_restore_back_color", "b16_gte_restore_back_color", mode="nov0", cargs=(), **kw)
            i = rng.choice([0, 1, 2, 3, 7, 15, 0xFF, 0x1000, rng.randrange(0, 40), rng.getrandbits(8), 0x20000, 0x3FFFFFFF, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, rng.getrandbits(32)])
            for j in range(0, 40):
                ram.wr(0x8006535E + 3 * j, 1, rng.getrandbits(8))
            if self.unsafe((0x8006535E + 3 * i) & 0xFFFFFFFF, 6):
                i = 5
            r5 = self.chk(ram, 0x800298E0, (i,), "mmr_back_color_set_indexed", "b16_back_color_set_indexed", **kw)
            seen.add((r1 is None, ram.pgxp))
            self.assertEqual((r1 is None, r2 is None, r3 is None, r4 is None, r5 is None), (ram.pgxp,) * 5)
        self.assertEqual(seen, {(True, True), (False, False)})
        for tag, entry in (("b16_gte_set_light_matrix", 0x8001A3D0), ("b16_gte_set_color_matrix", 0x8001A3FC), ("b16_gte_lights_default", 0x8001A3A8),
                           ("b16_gte_restore_back_color", 0x8001A428), ("b16_back_color_set_indexed", 0x800298E0)):
            self.assert_all_executed(tag, entry)

    # ---- the light matrix product ----

    def light_world(self, ram):
        """Two matrices (a at A + 0x100, b at A + 0x200) the product of which stays in 16 bits (rotations) or overflows (random words)."""
        rng = self.rng
        A = self.AREA
        mode = rng.random()
        for base in (A + 0x100, A + 0x200):
            if mode < 0.4:                                   # rotation-like: entries up to 4096
                hs = [rng.randrange(-4096, 4097) for _ in range(9)]
            elif mode < 0.55:
                hs = [rng.choice([0, 0x1000, -0x1000, 0x7FFF, -0x8000, 0x4000, rng.randrange(-0x8000, 0x8000)]) for _ in range(9)]
            elif mode < 0.65:
                hs = [0x1000 if i in (0, 4, 8) else 0 for i in range(9)]
            else:
                hs = [rng.getrandbits(16) for _ in range(9)]
            for i, h in enumerate(hs):
                ram.wr(base + 2 * i + (2 if i >= 8 else 0) * 0, 2, h & 0xFFFF)
            ram.wr(base + 18, 2, rng.getrandbits(16))
        for off in (0, 2, 4):
            ram.wr(0x80019E54 + off, 2, rng.choice([0, 0xFFFF, 0x8000, 0x7FFF, rng.getrandbits(16), 0x1000]))

    def test_light_matrix_mul(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(8000):
            ram = self.world(0x400)
            self.light_world(ram)
            ram.pgxp = rng.random() < 0.04
            sp = self.sp_choice()
            a = A + 0x100 + rng.choice([0, 0, 0, 0, 2 * rng.randrange(-4, 5)]) if rng.random() < 0.9 else A + 0x200
            b = A + 0x200 + rng.choice([0, 0, 0, 0, 2 * rng.randrange(-4, 5)]) if rng.random() < 0.9 else A + 0x100
            out = rng.choice([A + 0x300, A + 0x300, a + 2 * rng.randrange(-8, 10), b + 2 * rng.randrange(-8, 10), A + 0x300 + 2 * rng.randrange(-4, 5)])
            kw = dict(sp=sp, ignore=((sp - 0x40, sp),))
            r = self.chk(ram, 0x80020798, (out, a, b), "mmr_light_matrix_mul", "b16_light_matrix_mul", **kw)
            seen.add((r is None, ram.pgxp))
            r = self.chk(ram, 0x80020888, (a, b), "mmr_light_matrix_mul_keep", "b16_light_matrix_mul_keep", **kw)
            seen.add(("keep", r is None, ram.pgxp))
        self.assertEqual(seen, {(True, True), (False, False), ("keep", True, True), ("keep", False, False)})
        self.assert_all_executed("b16_light_matrix_mul", 0x80020798)
        self.assert_all_executed("b16_light_matrix_mul_keep", 0x80020888)

    def rows_world(self, ram):
        """A node rotation (rows of three halves) at A + 0x100, the light matrix 0x80068B9C and the colour matrix 0x80068B7C."""
        rng = self.rng
        A = self.AREA
        hs = []
        for row in range(3):
            kind = rng.random()
            if kind < 0.2:                                   # an exactly unit row: the sum of the squares is 4096 (masked)
                r = [0, 0, 0]
                r[rng.randrange(0, 3)] = rng.choice([0x1000, -0x1000])
            elif kind < 0.3:
                r = [0xB50, -0xB50, 0] if rng.random() < 0.5 else [0x93B, 0x93B, 0x93B]
            elif kind < 0.4:
                r = [0, 0, 0]
            elif kind < 0.5:
                r = [rng.choice([0, 1, -1, 0x7FFF, -0x8000]) for _ in range(3)]
            elif kind < 0.9:
                r = [int(rng.randrange(-1000, 1000) * rng.choice([1, 2, 4])) for _ in range(3)]
            else:
                r = [rng.randrange(-0x8000, 0x8000) for _ in range(3)]
            hs += r
        for i, h in enumerate(hs):
            ram.wr(A + 0x100 + 2 * i, 2, h & 0xFFFF)
        ram.wr(A + 0x112, 2, rng.getrandbits(16))
        self.fill(ram, 0x80068B7C, 0x30)
        self.fill(ram, 0x80068B9C, 0x14)
        for off in (0, 2, 4):
            ram.wr(0x80019E54 + off, 2, rng.choice([0, 0xFFFF, 0x8000, 0x7FFF, rng.getrandbits(16), 0x1000]))

    def test_light_rows_set(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(9000):
            ram = self.world(0x400)
            self.rows_world(ram)
            ram.pgxp = rng.random() < 0.04
            sp = self.sp_choice()
            out = rng.choice([0, 0, A + 0x300, A + 0x300 + 2 * rng.randrange(-4, 5), A + 0x100 + 2 * rng.randrange(-8, 10), 0x80068B9C + 2 * rng.randrange(-4, 5)])
            if self.unsafe(out, 20) and out:
                out = A + 0x300
            m = A + 0x100
            r = self.chk(ram, 0x8002054C, (out, m), "mmr_light_rows_set", "b16_light_rows_set", cargs=(sp, out, m), sp=sp,
                         ignore=((sp - 0x200, sp - 40), (sp - 22, sp)))
            seen.add((r is None, ram.pgxp, out == 0))
        self.assertTrue({(True, True, True), (True, False, True), (False, False, True), (False, False, False), (True, False, False)} <= seen, seen)
        self.assert_all_executed("b16_light_rows_set", 0x8002054C)

    # ---- the instance matrix ----

    ANG = (0, 0x100, 0x200, 0x400, 0x800, 0xC00, 0x1000, 0xFFF, 0x3FF, 0x7FFF, 0x8000, 0xFFFF, 0xFC00, 0x1234)

    def instance_world(self, ram, inst, node, parent, pnode, flags):
        """An instance record at `inst` (node pointer +4, angles +0x10.., position +0x18.., spin +0x20.., rates +0x26.., flags +0x38, scale words
        +0x2C.., parent +0x7C) with its node record at `node` (matrix +0x10.., translation words +0x24.., flag half +0x52)."""
        rng = self.rng
        ram.wr(inst + 4, 4, node)
        for off in (0x10, 0x12, 0x14, 0x16, 0x18, 0x1A, 0x1C, 0x20, 0x22, 0x24, 0x26, 0x28, 0x2A):
            ram.wr(inst + off, 2, rng.choice([rng.choice(self.ANG), rng.getrandbits(16), rng.randrange(0, 0x1000), rng.randrange(-100, 100) & 0xFFFF]))
        if rng.random() < 0.12:                                         # a zero up vector: the heading path divides by a zero length
            for off in (0x12, 0x14, 0x16):
                ram.wr(inst + off, 2, 0)
        elif rng.random() < 0.2:
            for off in (0x12, 0x14, 0x16):
                ram.wr(inst + off, 2, rng.choice([0, 0x1000, 0xF000, 0x800]))
        ram.wr(inst + 0x38, 2, flags)
        for k in range(3):
            ram.wr(inst + 0x2C + 4 * k, 4, rng.choice([0x1000, 0x800, 0x2000, 0, rng.getrandbits(16), self.v32(), 0xFFFF1000]))
        ram.wr(inst + 0x7C, 4, parent)
        ram.wr(node + 0x52, 2, rng.choice([0, 1, 0xFFFF, rng.getrandbits(16)]))
        if parent:
            ram.wr(parent + 4, 4, pnode)
            for k in range(0, 0x30, 2):
                ram.wr(pnode + 0x10 + k, 2, rng.choice([0, 0x1000, 0xF000, rng.getrandbits(16), rng.randrange(-4096, 4097) & 0xFFFF]))
        if rng.random() < 0.15:                                         # a sine of 6021 where RotMatrixYXZ looks: FixMul sees it (a decline)
            off = rng.choice((0x10, 0x12, 0x14, 0x20, 0x22, 0x24))
            ang = (-_h16(ram.rd(inst + off, 2))) & 0xFFF
            ram.wr(0x80017CC0 + 2 * ((ang + rng.choice((0, 1024))) & 0xFFF), 2, rng.choice((6021, -6021 & 0xFFFF)))

    def test_instance_attach_matrix(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(6000):
            ram = self.world(0x1800)
            sp = self.sp_choice()
            ram.pgxp = rng.random() < 0.04
            inst = A + 0x400 + 4 * rng.randrange(0, 12)
            node = rng.choice([A + 0x800, A + 0x800, A + 0x800 + 4 * rng.randrange(0, 6), inst + 4 * rng.randrange(-12, 20), inst + 4 * rng.randrange(-12, 20)])
            parent = rng.choice([A + 0xC00, A + 0xC00 + 4 * rng.randrange(0, 6), inst + 4 * rng.randrange(-4, 8)])
            pnode = rng.choice([A + 0x1000, A + 0x1000, node + 4 * rng.randrange(-8, 8), A + 0x1000 + 4 * rng.randrange(0, 6)])
            self.instance_world(ram, inst, node, parent, pnode, rng.choice([0, 0, 1, 0x100, rng.getrandbits(16)]))
            r = self.chk(ram, 0x800240A0, (inst, parent), "mmr_instance_attach_matrix", "b16_instance_attach_matrix", sp=sp, spy=True,
                         ignore=((sp - 0x400, sp),))
            seen.add((r is None, ram.pgxp))
        self.assertTrue({(True, True), (True, False), (False, False)} <= seen, seen)
        self.assert_all_executed("b16_instance_attach_matrix", 0x800240A0)

    def test_instance_matrix_build(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(9000):
            ram = self.world(0x1800)
            sp = self.sp_choice()
            hsp = sp - 128
            ram.pgxp = rng.random() < 0.03
            inst = A + 0x400 + 4 * rng.randrange(0, 12)
            node = rng.choice([A + 0x800, A + 0x800, A + 0x800, A + 0x800 + 4 * rng.randrange(0, 6), inst + 4 * rng.randrange(-12, 24)])
            parent = rng.choice([0, 0, A + 0xC00, A + 0xC00 + 4 * rng.randrange(0, 6), inst + 4 * rng.randrange(-4, 8)])
            pnode = rng.choice([A + 0x1000, A + 0x1000, node + 4 * rng.randrange(-8, 8)])
            flags = rng.choice([0, 1, 0x100, 0x101, 0x101, 1, rng.getrandbits(16)])
            self.instance_world(ram, inst, node, parent, pnode, flags)
            r = self.chk(ram, 0x80026340, (inst,), "mmr_instance_matrix_build", "b16_instance_matrix_build", cargs=(sp, inst), sp=sp, spy=True,
                         ignore=((sp - 0x400, hsp + 16), (hsp + 84, sp)))
            seen.add((r is None, ram.pgxp, flags & 0x101, parent != 0))
        self.assertTrue({(True, True, 1, False), (False, False, 1, False), (False, False, 0x101, True), (False, False, 0, False), (False, False, 0, True),
                         (True, False, 1, False), (True, False, 0, False)} <= seen, seen)
        self.assert_all_executed("b16_instance_matrix_build", 0x80026340)

    # ---- the rectangle fill and frame ----

    MODES = (0, 1, 2, 64, 100, 127, 128, 128, 128, 129, 130, 131, 132, 133, 200, 255)

    def rect_world(self, ram):
        """The primitive area (write pointer, limit with room for none, one or two 24-byte primitives, count), the ordering table record, three colour
        records (A + 0x300, 0x800657E4, 0x800657E8) with every mode byte, a rectangle at A + 0x400."""
        rng = self.rng
        A = self.AREA
        ptr = rng.choice([A + 0x1000 + 4 * rng.randrange(0, 40), A + 0x1000, 0x7FFFFFE8, 0xFFFFFFE0 - 4 * rng.randrange(0, 4), 0x80150000 + 8 * rng.randrange(0, 20)])
        if self.unsafe(ptr, 100) and 0x80000000 <= ptr < 0x80100000:
            ptr = A + 0x1000
        ram.wr(0x80068AFC, 4, ptr)
        ram.wr(0x80079254, 4, rng.choice([ptr + 24, ptr + 23, ptr + 48, ptr + 47, ptr + 100, ptr, ptr - 1, 0, 0xFFFFFFFF, rng.getrandbits(32), ptr + 49, ptr + 24 * rng.randrange(0, 4)]) & 0xFFFFFFFF)
        ram.wr(0x80068B00, 4, rng.choice([0, 1, 7, 0x7FFFFFFF, 0xFFFFFFFF, rng.getrandbits(32)]))
        ram.wr(0x80079250, 4, rng.choice([0x80120000, 0x80120000, 0x80130000, 0x80120000 + 4 * rng.randrange(0, 64)]))
        for j in range(0, 70):                                          # the slot heads of the ordering table (random words: the low bits matter)
            ram.wr(ram.rd(0x80079250, 4) + 0xA4 + 4 * j, 4, rng.getrandbits(32))
        for a in (A + 0x300, 0x800657E4, 0x800657E8):
            ram.wr(a, 4, (rng.choice(self.MODES) << 24) | rng.getrandbits(24))
        for j in range(0, 4):
            ram.wr(A + 0x400 + 2 * j, 2, rng.choice([0, 1, 0xFFFF, 0x7FFF, 0x8000, rng.getrandbits(16), rng.randrange(0, 320)]))
        return ptr

    def test_rect_fill(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(9000):
            ram = self.world(0x400)
            ptr = self.rect_world(ram)
            sp = self.sp_choice()
            rect = rng.choice([A + 0x400, A + 0x400, A + 0x400, ptr + 4 * rng.randrange(-2, 12), ptr + 2 * rng.randrange(-4, 24), 0x80120000 + 4 * rng.randrange(0, 64) + 0xA4])
            colour = rng.choice([A + 0x300, A + 0x300, 0x800657E4, 0x800657E8, ptr + rng.randrange(-4, 30), rect + rng.randrange(-4, 8)])
            ot = rng.choice([0, 1, 2, 5, 31, 63, rng.randrange(0, 64), rng.randrange(0, 64)])
            if ptr >= 0x80000000 and not self.unsafe(ptr, 100):
                pass
            r = self.chk(ram, 0x8005146C, (rect, colour, ot), "mmr_rect_fill", "b16_rect_fill", mode="keep", sp=sp, ignore=((sp - 0x40, sp),))
            seen.add((ram.rd(colour + 3, 1) if colour < 0x80100000 else -1, r == self.KEEP))
        self.assertTrue({(m, False) for m in (1, 64, 128, 129, 255)} <= seen, seen)
        self.assertIn((0, True), seen)
        self.assert_all_executed("b16_rect_fill", 0x8005146C)

    def test_rect_frame_draw(self):
        rng = self.rng
        A = self.AREA
        for k in range(8000):
            ram = self.world(0x400)
            ptr = self.rect_world(ram)
            sp = self.sp_choice()
            rect = rng.choice([A + 0x400, A + 0x400, ptr + 4 * rng.randrange(-2, 12), A + 0x400 + 2 * rng.randrange(-3, 4)])
            ot = rng.choice([0, 1, 2, 5, 31, 63, rng.randrange(0, 64), rng.randrange(0, 64)])
            self.chk(ram, 0x8002CCDC, (rect, ot), "mmr_rect_frame_draw", "b16_rect_frame_draw", mode="u32", cargs=(sp, rect, ot), sp=sp,
                     ignore=((sp - 0x100, sp - 32), (sp - 24, sp)))
        self.assert_all_executed("b16_rect_frame_draw", 0x8002CCDC)

    # ---- the VS score panels ----

    def score_world(self, ram, sp, count, points):
        """What HudScoreIcons, HudScorePanel, HudScoreRow and HudPanelBackground read: the sheets and the packet area (hud_world), the HUD scale and
        the screen words, the rectangle records 0x800BDD5C.., the panel slots 0x800C1168.., the state words and a clock."""
        rng = self.rng
        A = self.AREA
        self.hud_world(ram, sp, count)
        self.clock_world(ram)
        ram.wr(0x800C1162, 2, rng.choice([0x1000, 0x1000, 0x800, 0x2000, 0, rng.getrandbits(16), 0xF000, 0x7FFF, 0x8000]))
        ram.wr(0x80079258, 2, rng.choice([320, 640, 512, 256, 0, rng.getrandbits(16), 0x7FFF, 0x8000, rng.randrange(0, 700)]))
        ram.wr(0x8007925A, 2, rng.choice([240, 480, 0, rng.getrandbits(16), 0x7FFF, 0x8000, rng.randrange(0, 500)]))
        for a in range(0x800BDD5C, 0x800BDD7C, 4):
            ram.wr(a, 4, rng.choice([0, 0x00080008, rng.getrandbits(32), (rng.randrange(0, 40) << 16) | rng.randrange(0, 40), 0x000C0009]))
        for a in range(0x800C1168, 0x800C11D0, 4):
            ram.wr(a, 4, rng.getrandbits(32))
        ram.wr(0x80065A14, 4, (ram.rd(0x80065A14, 4) & 0xC1FFFFFF) | (points << 25))
        for slot in range(0, 6):
            ram.wr(0x80065A0C + 48 * slot + 44, 4, rng.choice([0, 1, 2, 3, 5, 9, rng.randrange(0, 10)]))   # a panel slot: its rectangle record is stored at 0x800C1168 + 8 slot
            ram.wr(0x80065A0C + 48 * slot + 52, 4, rng.choice([0, 1, 2, rng.getrandbits(32), 0xFFFF0000]))

    def test_hud_score_panel(self):
        rng = self.rng
        seen = set()
        for k in range(7000):
            ram = self.world(0x300)
            sp = self.sp_choice()
            self.score_world(ram, sp, 31, rng.choice([0, 1, 2, 3, 5, 8, 12, 16, 20, 31, rng.randrange(0, 32)]))
            hsp = sp - 56
            y, frm, to = self.rnd(), rng.choice([0, 1, 2, 3, 5, 0xFFFFFFFF, 0x80000000, rng.getrandbits(32), rng.randrange(-2, 12) & 0xFFFFFFFF]), rng.choice([0, 1, 2, 3, 0xFFFFFFFF, 0x7FFFFFFF, rng.randrange(-2, 12) & 0xFFFFFFFF])
            r = self.chk(ram, 0x80098A90, (y, frm, to), "mmr_hud_score_panel", "b16_hud_score_panel", cargs=(sp, y, frm, to), sp=sp,
                         ignore=((hsp - 0x300, hsp + 8), (hsp + 16, hsp + 28), (hsp + 44, sp)))
            seen.add(r is None)
        self.assertEqual(seen, {True, False})
        self.assert_all_executed("b16_hud_score_panel", 0x80098A90)
        # a frame that is not word aligned: the original's first `sw` into it would raise an address error on the hardware (the interpreter does not model
        # that), the C declines it and writes nothing
        for off in (1, 2, 3):
            ram = self.world(0x300)
            self.score_world(ram, self.SP + off, 31, 12)
            before = ram.copy()
            out = ctypes.c_uint32(0)
            self.assertEqual(self.c("mmr_hud_score_panel")(ctypes.byref(ram.guest()), self.SP + off, 1, 2, 3, ctypes.byref(out)), 0)
            self.assertEqual(ram.m == before.m, True)

    def test_hud_score_row(self):
        rng = self.rng
        seen = set()
        for k in range(9000):
            ram = self.world(0x300)
            sp = self.sp_choice()
            points = rng.choice([8, 12, 16, 20, 8, 12, 16, 20, 0, 1, 7, 9, 31, rng.randrange(0, 32)])
            self.score_world(ram, sp, 31, points)
            ram.wr(0x80065A0C + 4, 4, (ram.rd(0x80065A0C + 4, 4) & ~(7 << 6)) | (rng.choice([0, 1, 1, 2, 7]) << 6))
            hsp = sp - 48
            x, y = self.rnd(), self.rnd()
            mirror = rng.choice([0, 1, 0x100, 0xFF, 0x80, rng.getrandbits(32), 0])
            slot = rng.choice([0, 1, 2, 3, 5, 0xFFFF, rng.getrandbits(16), rng.randrange(0, 6)])
            t5, t1, t4 = rng.choice([0, 1, 2, 3, 5, 8, rng.randrange(0, 40), 0xFFFFFFFF, rng.getrandbits(32)]), rng.choice([0, 1, 2, 5, 0xFFFFFFFF, rng.getrandbits(32)]), rng.choice([0, 1, 2, 3, 5, 0xFFFFFFFF, rng.randrange(-3, 12) & 0xFFFFFFFF, rng.getrandbits(32)])
            r = self.chk(ram, 0x80098BC4, (x, y, mirror, slot), "mmr_hud_score_row", "b16_hud_score_row", cargs=(sp, x, y, mirror, slot, t5, t1, t4), sp=sp,
                         stack=(t5, t1, t4), ignore=((hsp - 0x300, hsp + 8), (hsp + 16, hsp + 28), (hsp + 40, sp)))
            seen.add((r is None, points in (8, 12, 16, 20), mirror & 0xFF != 0))
        self.assertTrue({(True, False, True), (True, False, False), (False, True, True), (False, True, False), (True, True, True)} <= seen, seen)
        # the instructions left out are the original's break (a points-to-win value other than 8 / 12 / 16 / 20), which the C declines
        self.assert_all_executed("b16_hud_score_row", 0x80098BC4, impossible=(0x80098C44, 0x80098C48, 0x80098C60, 0x80098C64, 0x80098D40))

    def test_hud_panel_background(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(9000):
            ram = self.world(0x300)
            sp = self.sp_choice()
            points = rng.choice([8, 12, 16, 20, 8, 12, 16, 20, 0, 9, rng.randrange(0, 32)])
            self.score_world(ram, sp, 31, points)
            racer = A + 0x800 + 4 * rng.randrange(0, 20)
            self.fill(ram, racer, 0x400)
            slot = rng.choice([0, 0, 1, 2, 3, 5, 0xFFFF, rng.getrandbits(16), rng.randrange(0, 6)])
            ram.wr(racer + 0x336, 2, slot)
            count = rng.choice([2, 2, 2, 1, 3, 4, 0, 15, rng.randrange(0, 16)])
            ram.wr(0x80065A0C + 4, 4, (ram.rd(0x80065A0C + 4, 4) & ~((0xF << 9) | (7 << 6))) | (count << 9) | (rng.choice([0, 1, 1, 2]) << 6))
            panel = count == 2
            x, y = self.rnd(), self.rnd()
            mirror = rng.choice([0, 1, 0x100, 0xFF, 0x80, rng.getrandbits(32), 0])
            t0 = rng.choice([0, 1, 2, 5, 0xFFFFFFFF, rng.getrandbits(32), rng.randrange(-2, 12) & 0xFFFFFFFF])
            t2 = rng.choice([0, 1, 2, 3, 5, 0xFFFFFFFF, rng.randrange(-3, 12) & 0xFFFFFFFF, rng.getrandbits(32)])
            if panel:
                h = sp - 40 - 56                                      # HudScorePanel's frame
                ign = ((sp - 0x500, h + 8), (h + 16, h + 28), (h + 44, sp))
            else:
                h = sp - 40 - 48                                      # HudScoreRow's frame
                ign = ((sp - 0x500, h + 8), (h + 16, h + 28), (h + 40, sp))
            r = self.chk(ram, 0x8009AB24, (racer, x, y, mirror), "mmr_hud_panel_background", "b16_hud_panel_background", cargs=(sp, racer, x, y, mirror, t0, t2), sp=sp,
                         stack=(t0, t2), ignore=ign)
            seen.add((r is None, panel, slot == 0, points in (8, 12, 16, 20)))
        self.assertTrue({(False, True, True, True), (False, True, False, True), (False, False, True, True), (False, False, False, False) if False else (True, False, True, False)} <= seen, seen)
        self.assert_all_executed("b16_hud_panel_background", 0x8009AB24)

    # ---- the BSP plane offsets ----

    def bsp_world(self, ram, n):
        """A hit list of n 56-byte records at A + 0x400 (polygon index u16 +52, end points words +0..+8 and +12..+20) and the polygon table at
        [0x800C10E0] (six words a polygon); the coordinates mostly small, sometimes edge values that make an add / sub of the original overflow."""
        rng = self.rng
        A = self.AREA
        tbl = A + 0x100 + 4 * rng.randrange(0, 8)
        ram.wr(0x800C10E0, 4, tbl)
        kind = rng.random()
        for w in range(0, 0x100):
            hs = [rng.randrange(-1000, 1000), rng.randrange(-1000, 1000)]
            if kind < 0.15:
                hs = [rng.choice([0, 1, -1, 0x7FFF, -0x8000, rng.getrandbits(16)]) for _ in range(2)]
            elif kind < 0.25:
                hs = [rng.randrange(-300, 300), rng.randrange(-300, 300)]
            ram.wr(tbl + 4 * w, 4, ((hs[1] & 0xFFFF) << 16) | (hs[0] & 0xFFFF))
        if rng.random() < 0.15:                                        # a degenerate polygon: parallel edges, the determinant is 0
            for w in (0, 1, 2, 3, 4, 5):
                ram.wr(tbl + 4 * w, 4, rng.choice([0, 0x00010001, 0x00020002, 0x00040002]))
        hits = A + 0x400
        for i in range(n):
            rec = hits + 56 * i
            for off in (0, 4, 8, 12, 16, 20):
                ram.wr(rec + off, 4, rng.choice([rng.randrange(-2000, 2000), rng.randrange(-2000, 2000), rng.randrange(-30000, 30000), self.v32(),
                                                 rng.getrandbits(16)]) & 0xFFFFFFFF)
            ram.wr(rec + 52, 2, rng.choice([0xFFFF, 0xFFFF, 0, 1, 2, 3, 7, rng.randrange(0, 40), rng.getrandbits(16), 0x3FFF, 0x7FFE]))
        return hits

    def test_bsp_hits_plane_offsets(self):
        rng = self.rng
        seen = set()
        for k in range(7000):
            ram = self.world(0x100)
            n = rng.choice([1, 2, 3, 4, 5, 8, 12, rng.randrange(1, 14)])
            hits = self.bsp_world(ram, n)
            sp = self.sp_choice()
            r = self.chk(ram, 0x8001AFA4, (hits, n), "mmr_bsp_hits_plane_offsets", "b16_bsp_hits_plane_offsets", cargs=(sp, hits, n), sp=sp,
                         ignore=((sp - 0x100, sp),))
            seen.add((r is None, n > 1))
        self.assertTrue({(True, True), (True, False), (False, True), (False, False)} <= seen, seen)
        self.assert_all_executed("b16_bsp_hits_plane_offsets", 0x8001AFA4)
        self.assert_all_executed("b16_bsp_hits_plane_offsets", 0x8001B1B0)
        # the walk limit: a count of 0 makes the original loop 2^32 turns; 64 records are handled, 65 declined (the originals cost 1238 and 1257
        # instructions on records without a plane)
        self.LIMIT = 1245
        for n, declined in ((64, False), (65, True), (0, True), (0xFFFFFFFF, True), (0x80000000, True)):
            ram = self.world(0x100)
            ram.wr(0x800C10E0, 4, self.AREA + 0x100)
            for i in range(min(n, 70)):
                ram.wr(self.AREA + 0x400 + 56 * i + 52, 2, 0xFFFF)
            r = self.chk(ram, 0x8001AFA4, (self.AREA + 0x400, n), "mmr_bsp_hits_plane_offsets", "b16x_bsp_hits_plane_offsets", cargs=(self.SP, self.AREA + 0x400, n),
                         ignore=((self.SP - 0x100, self.SP),))
            self.assertEqual(r is None, declined, n)

    def test_bsp_plane_height_at_point(self):
        """BspPlaneHeightAtPoint 0x8001B1B0 called alone (its private ABI: v0 = the point pointer, t1 t2 t3 s0..s4 and the caller's frame base t8 as
        inputs; the original is run from its entry with those registers): v0, v1, t4, t5, memory (the frame words +40 / +44) and every decline
        (an add / sub of the original that would overflow)."""
        rng = self.rng
        A = self.AREA
        seen = set()
        trace = self.covered.setdefault("b16_bsp_plane_height_at_point", set())
        fn = self.c("mmr_bsp_plane_height_at_point")
        u = ctypes.c_uint32
        for k in range(12000):
            ram = self.world(0x100)
            pt = A + 0x400 + 4 * rng.randrange(0, 20)
            t8 = rng.choice([A + 0x800, A + 0x800 + 4 * rng.randrange(-6, 12), pt + 4 * rng.randrange(-12, 12)])
            small = rng.random() < 0.6
            def reg():
                return rng.choice([rng.randrange(-300, 300), rng.randrange(-30000, 30000), 0, 1, -1, 0x7FFF, -0x8000, rng.getrandbits(32), self.v32()]) if not small else rng.randrange(-300, 300)
            regs = {9: reg() & 0xFFFFFFFF, 10: reg() & 0xFFFFFFFF, 11: reg() & 0xFFFFFFFF, 16: reg() & 0xFFFFFFFF, 17: reg() & 0xFFFFFFFF, 18: reg() & 0xFFFFFFFF,
                    19: reg() & 0xFFFFFFFF, 20: rng.choice([0x1000, 0x2000, 0x10000, 0x100, rng.getrandbits(32), reg() & 0xFFFFFFFF, 0x1000000, 0xFFFFF000]) & 0xFFFFFFFF,
                    24: t8, 2: pt}
            for off in (0, 4):
                ram.wr(pt + off, 4, rng.choice([rng.randrange(-1000, 1000), self.v32(), rng.getrandbits(16)]) & 0xFFFFFFFF)
            for off in (32, 36):
                ram.wr(t8 + off, 4, rng.choice([rng.randrange(-5000, 5000), self.v32(), rng.getrandbits(16)]) & 0xFFFFFFFF)
            sp = self.SP
            ref = ram.copy()
            ro = []
            gave_up = None
            try:
                cnt = []
                want = run_mips(ref, 0x8001B1B0, (), regs=regs, regs_out=ro, trap=True, sp=sp, trace=trace, limit=2000, counter=cnt)
                self.icounts.setdefault("b16_bsp_plane_height_at_point", []).append(cnt[0])
            except AssertionError as e:
                gave_up = str(e)
            got = ram.copy()
            g = got.guest()
            o = [u(0xDEAD) for _ in range(4)]
            r = fn(ctypes.byref(g), pt, regs[9], regs[10], regs[11], regs[16], regs[17], regs[18], regs[19], regs[20], t8, *[ctypes.byref(x) for x in o])
            seen.add((r, gave_up is None))
            if r == 0:
                self.assertEqual(got.m == ram.m, True, "declined but wrote")
                self.assertIsNotNone(gave_up, "declined where the original runs through: %s" % regs)
                continue
            self.assertIsNone(gave_up, "took a case the original cannot run (%s): %s" % (gave_up, regs))
            self.assertEqual([x.value for x in o], [want, ro[3], ro[12], ro[13]], regs)
            self.assertEqual(got.m == ref.m, True, "memory differs: %s" % regs)
        self.assertEqual({r for r, _ in seen}, {0, 1})
        self.assert_all_executed("b16_bsp_plane_height_at_point", 0x8001B1B0, impossible=())

    # ---- the model primitive lists ----

    def prim_list(self, ram, base, nblocks, bad=0.0, big=False):
        """A primitive list at `base`: nblocks blocks of a valid type (some of a type the original breaks on when bad > 0), a few records each with
        random bytes, then the terminator (type or count 0xFFFF). Returns the address after the terminator."""
        rng = self.rng
        valid = [t for t in range(24) if not 8 <= t < 16]
        p = base
        for i in range(nblocks):
            typ = rng.choice(valid) if rng.random() >= bad else rng.choice([8, 9, 15, 24, 25, 0x7FFF, 0x8000, 0xFFFE])
            count = rng.choice([0, 1, 2, 3, 5, rng.randrange(0, 6)])
            ram.wr(p, 2, typ)
            ram.wr(p + 2, 2, count)
            stride = k_stride[typ] if typ in k_stride else 32
            self.fill(ram, p + 4, count * stride)
            p += 4 + count * stride
        if rng.random() < 0.5:
            ram.wr(p, 2, 0xFFFF)
            ram.wr(p + 2, 2, rng.choice([0, 3, 0xFFFF]))
        else:
            ram.wr(p, 2, rng.choice([0, 1, 5]))
            ram.wr(p + 2, 2, 0xFFFF)
        return p + 4

    def test_model_prims_prepare(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(7000):
            ram = self.world(0x100)
            lst = A + 0x100 + 2 * rng.randrange(0, 3)
            bad = rng.choice([0.0, 0.0, 0.0, 0.2])
            end = self.prim_list(ram, lst, rng.choice([0, 1, 2, 3, 4, 6, 10, rng.randrange(0, 8)]), bad)
            if rng.random() < 0.15:                                    # the list overlaps its own earlier blocks' records
                pass
            args = (lst, rng.choice([0, 1, 0x10, 0x40, 0xFFFF, 0x10000, 0xFFFFFFFF, rng.getrandbits(32), rng.getrandbits(8)]),
                    rng.choice([0, 1, 0x10, 0x3C, 0xFFFF, 0xFFFFFFFF, rng.getrandbits(32), rng.getrandbits(8)]),
                    rng.choice([0, 1, 2, 2, 1, 3, 0xFFFFFFFF, rng.getrandbits(32), 0x100000002]))
            sp = self.sp_choice()
            r = self.chk(ram, 0x800253D8, args, "mmr_model_prims_prepare", "b16_model_prims_prepare", sp=sp, ignore=((sp - 0x40, sp),))
            seen.add((r is None, args[3] & 0xFFFFFFFF if args[3] in (1, 2) else 0))
        self.assertTrue({(True, 0), (False, 0), (False, 1), (False, 2)} <= seen, seen)
        # every type is seen in a handled call: one list with a block of each valid type (any record count 0..3), prepared in a single call
        for mode in (0, 1, 2):
            ram = self.world(0x100)
            p = A + 0x100
            for typ in [t for t in range(24) if not 8 <= t < 16]:
                ram.wr(p, 2, typ)
                ram.wr(p + 2, 2, 3)
                self.fill(ram, p + 4, 3 * k_stride[typ])
                p += 4 + 3 * k_stride[typ]
            ram.wr(p, 2, 0xFFFF)
            self.assertEqual(self.chk(ram, 0x800253D8, (A + 0x100, 0x1234, 0x56, mode), "mmr_model_prims_prepare", "b16_model_prims_prepare"), 0xFFFF)
        self.assert_all_executed("b16_model_prims_prepare", 0x800253D8, impossible=(0x80025B2C,))

    def test_model_prims_prepare_limits(self):
        """The walk limits of the C (600 blocks, 8000 records): a list at the limit is handled and one block / record more is declined (the
        original goes on, so the interpreter gives up exactly there), and the instruction counts are 15613 / 15639 and 104040 / 104053."""
        A = self.AREA

        def lst(nblocks, count, typ):
            ram = self.world(0x100)
            p = A
            for i in range(nblocks):
                ram.wr(p, 2, typ)
                ram.wr(p + 2, 2, count)
                p += 4 + count * k_stride[typ]
            ram.wr(p, 2, 0xFFFF)
            return ram
        self.LIMIT = 15620
        for nb, declined in ((599, False), (600, False), (601, True), (700, True)):
            r = self.chk(lst(nb, 0, 0), 0x800253D8, (A, 1, 2, 0), "mmr_model_prims_prepare", "b16x_model_prims_prepare")
            self.assertEqual(r is None, declined, nb)
        self.LIMIT = 104045
        for nr, declined in ((7999, False), (8000, False), (8001, True), (9000, True)):
            r = self.chk(lst(1, nr, 0), 0x800253D8, (A, 1, 2, 0), "mmr_model_prims_prepare", "b16x_model_prims_prepare")
            self.assertEqual(r is None, declined, nr)

    def test_model_prims_prepare_table_and_log(self):
        """A jump-table entry the original has no case for (its code address runs off into illegal words) is declined by the C; and the undo log of
        ModelLoadParts: a list that fits the log (2100 records of the 15-store type, 31 500 stores) is handled, one that does not (2300) is declined with
        nothing written (the original would handle it: the decline is the C's own limit)."""
        rng = self.rng
        A = self.AREA
        for typ in (2, 6, 7, 18, 23, 0, 21):
            for k in range(30):
                ram = self.world(0x100)
                lst = A + 0x100
                self.prim_list(ram, lst, 3, 0.0)
                ram.wr(lst, 2, typ)
                ram.wr(lst + 2, 2, 2)
                for j in range(8):
                    ram.wr(A + 0x2000 + 4 * j, 4, 0xFFFFFFFF)
                ram.wr(0x80063440 + 4 * typ, 4, rng.choice([A + 0x2000, A + 0x2004, 0x80025B2C]))
                self.assertIsNone(self.chk(ram, 0x800253D8, (lst, 1, 2, 0), "mmr_model_prims_prepare", "b16x_model_prims_prepare"))
        self.LIMIT = 250000
        ram = self.world(0x100)
        chunk = A + 0x1000
        self.parts_world(ram, chunk, A + 0x3000, [1, 0, 0], 0, False, False, False, False)
        lst = chunk + ram.rd(chunk + 0x80, 4)
        ram.wr(lst, 2, 23)
        ram.wr(lst + 2, 2, 2100)
        ram.wr(lst + 4 + 88 * 2100, 2, 0xFFFF)
        self.assertIsNotNone(self.chk(ram, 0x80025B4C, (chunk, A + 0x3000, 0, 0), "mmr_model_load_parts", "b16x_model_load_parts", cargs=(self.SP, chunk, A + 0x3000, 0, 0),
                                      stack=(0,), ignore=((self.SP - 0x300, self.SP),)))
        ram.wr(lst + 2, 2, 2300)
        ram.wr(lst + 4 + 88 * 2300, 2, 0xFFFF)
        before = ram.copy()
        out = ctypes.c_uint32(0)
        self.assertEqual(self.c("mmr_model_load_parts")(ctypes.byref(ram.guest()), self.SP, chunk, A + 0x3000, 0, 0, ctypes.byref(out)), 0)
        self.assertEqual(ram.m == before.m, True)

    # ---- the model part loader ----

    def parts_world(self, ram, chunk, dst, counts, extra_n, with_s1, with_s6, bad, share):
        """A model chunk at `chunk`: header (part table offset +0, set counts +12 / +14 / +16, optional table offsets +36 / +48, extra count +40),
        the part table (8-byte entries whose first word is the list offset), the optional tables, and the primitive lists (some shared by two parts,
        some a list the original breaks on when `bad`)."""
        rng = self.rng
        A = self.AREA
        total = sum(counts) + extra_n
        for off in range(0, 0x80, 4):
            ram.wr(chunk + off, 4, 0)
        tbl = 0x80
        ram.wr(chunk, 4, tbl)
        for i, cnt in enumerate(counts):
            ram.wr(chunk + 12 + 2 * i, 2, cnt)
        ram.wr(chunk + 40, 2, extra_n)
        s6_off = 0x100 + 0x40 * 0
        ram.wr(chunk + 36, 4, s6_off if with_s6 else 0)
        s1_off = 0x180
        ram.wr(chunk + 48, 4, s1_off if with_s1 else 0)
        lists = []
        base = 0x400
        for j in range(total):
            if share and lists and rng.random() < 0.3:
                lists.append(rng.choice(lists))
                continue
            off = base
            end = self.prim_list(ram, chunk + off, rng.choice([0, 1, 2, 3]), 0.0)
            if bad and rng.random() < 0.35:
                ram.wr(chunk + off, 2, rng.choice([8, 9, 15, 24, 0x7FFF]))
                ram.wr(chunk + off + 2, 2, rng.choice([0, 1, 2]))
            lists.append(off)
            base += (end - (chunk + off) + 8 + 3) & ~3
        for j in range(total):
            ram.wr(chunk + tbl + 8 * j, 4, lists[j])
            ram.wr(chunk + tbl + 8 * j + 4, 4, rng.getrandbits(32))
        if with_s1:
            # entries: first word = the step to the next entry, kind byte at +10, words at +64 / +68 to relocate
            p = chunk + s1_off
            for j in range(max(total, 1) + 1):
                step = rng.choice([0x60, 0x50, 0x80, 0x60, 0x60])
                self.fill(ram, p, 0x80)
                ram.wr(p, 4, step)
                ram.wr(p + 10, 1, rng.choice([0, 1, 5, 6, 7, 8, 0xFF, rng.getrandbits(8)]))
                ram.wr(p + 64, 4, rng.choice([0, 0x10, 0x20, rng.getrandbits(32), rng.getrandbits(8)]))
                ram.wr(p + 68, 4, rng.choice([0, 0x10, 0x20, rng.getrandbits(32), rng.getrandbits(8)]))
                p += step
        if with_s6:
            self.fill(ram, chunk + s6_off, 0x40)

    def test_model_load_parts(self):
        self.LIMIT = 250000
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(1500):
            ram = self.world(0x100)
            sp = self.sp_choice()
            chunk = A + 0x1000 + 4 * rng.randrange(0, 4)
            dst = rng.choice([A + 0x3000, A + 0x3000, A + 0x3000 + 4 * rng.randrange(0, 8), chunk + 0x80 + 4 * rng.randrange(-4, 30), chunk + 0x400 + 4 * rng.randrange(0, 10)])
            counts = [rng.choice([0, 0, 1, 2, 3, rng.randrange(0, 5)]) for _ in range(3)]
            extra_n = rng.choice([0, 0, 1, 2, rng.randrange(0, 4)])
            self.parts_world(ram, chunk, dst, counts, extra_n, rng.random() < 0.6, rng.random() < 0.6, rng.random() < 0.25, rng.random() < 0.3)
            extra = rng.choice([0, 1, 1, 0xFFFFFFFF, 0x100, rng.getrandbits(32)])
            column = rng.choice([0, 1, 5, 0xF, 0x10, 0x13, 0xFF, 0x3F, 0xFFFFFFFF, rng.getrandbits(32), rng.getrandbits(8)])
            mode = rng.choice([0, 1, 2, 3, 2, 1, 0xFFFFFFFF, rng.getrandbits(32)])
            r = self.chk(ram, 0x80025B4C, (chunk, dst, column, mode), "mmr_model_load_parts", "b16_model_load_parts", cargs=(sp, chunk, dst, column, mode), sp=sp,
                         stack=(extra,), ignore=((sp - 0x300, sp),), spy=False)
            seen.add((r is None, sum(counts) > 0, extra != 0 and extra_n > 0))
        self.assertTrue({(True, True, False), (True, True, True), (False, True, True), (False, True, False), (False, False, False), (False, False, True)} <= seen, seen)
        # a set of 0xFFFF parts: the original goes on for ever, the C runs out of room in its undo log and declines (every store put back)
        for cnt in (0x7FFF, 20000, 12000):
            ram = self.world(0x100)
            chunk = A + 0x1000
            dst = 0x80180000                               # room for 32 768 records of 16 bytes below the end of RAM
            self.parts_world(ram, chunk, dst, [0, 0, 0], 0, False, False, False, False)
            ram.wr(chunk + 12, 2, cnt)
            ram.wr(chunk, 4, 0xFFFF)                       # the part table starts at chunk + 0xFFFF (zeros): every part's list is the chunk itself, an empty list (type 0xFFFF)
            r = self.chk(ram, 0x80025B4C, (chunk, dst, 0, 0), "mmr_model_load_parts", "b16x_model_load_parts", cargs=(self.SP, chunk, dst, 0, 0), stack=(0,),
                         ignore=((self.SP - 0x300, self.SP),))
            self.assertIsNone(r, cnt)
        self.assert_all_executed("b16_model_load_parts", 0x80025B4C)

    def test_gte_hook_classification_batch16(self):
        """The registers batch 16 reaches through the hooks (ctc2 8..20, mtc2 0 / 1 / 9..11 / 25..27, mfc2 9..11 / 25..27 / 31) go through the helper
        exactly where the recompiler's classification says so, and the model treats the same registers as aliased (a helper normalises, a plain store
        does not)."""
        import re
        hdr = os.path.join(REPO, "psxrecomp", "recompiler", "include", "gte_register_classification.h")
        if not os.path.exists(hdr):
            self.skipTest("no recompiler header")
        with open(hdr) as fh:
            masks = {k: int(v, 16) for k, v in re.findall(r"helper_mask\((\w+)\)\s*==\s*0x([0-9A-Fa-f]+)u", fh.read())}
        ctrl, wr, rd = masks["ctrl_write_needs_helper"], masks["data_write_needs_helper"], masks["data_read_needs_helper"]
        for reg in range(8, 21):
            self.assertEqual(bool(ctrl >> reg & 1), reg in (12, 20), "ctc2 $%d" % reg)
        for reg in (0, 25, 26, 27):
            self.assertFalse(wr >> reg & 1, "mtc2 $%d" % reg)
        for reg in (1, 9, 10, 11):
            self.assertTrue(wr >> reg & 1, "mtc2 $%d" % reg)
        for reg in (9, 10, 11, 31):
            self.assertTrue(rd >> reg & 1, "mfc2 $%d" % reg)
        for reg in (25, 26, 27):
            self.assertFalse(rd >> reg & 1, "mfc2 $%d" % reg)
        # the model: a helper write sign-extends and normalises the aliased words, a plain one stores as it is
        for reg in range(16, 21):
            g = Gte()
            g.d[9] = 0x12348000
            g.ctc2(reg, 0x12348000)
            self.assertEqual(g.c[reg], 0xFFFF8000 if reg == 20 else 0x12348000, reg)
            self.assertEqual(g.d[9], 0xFFFF8000 if reg == 20 else 0x12348000, reg)

    def test_zz_credits(self):
        """Mean instruction count of each original over the cases above (the `credit` of the table; the walk-limit edge cases have their own tags
        `b16x_` and are left out): printed, and sane."""
        import json
        credits = {}
        for tag, counts in sorted(self.icounts.items()):
            if tag.startswith("b16_"):
                mean = sum(counts) / len(counts)
                self.assertGreater(mean, 0)
                credits[tag[4:]] = round(mean)
                print("CREDIT %s %d (%d cases)" % (tag, round(mean), len(counts)))
        for tag, (declined, taken) in sorted(self.outcomes.items()):
            if tag.startswith("b16_"):
                print("OUTCOME %s declined %d taken %d" % (tag, declined, taken))
        if os.environ.get("MMR_CREDITS_OUT"):
            with open(os.environ["MMR_CREDITS_OUT"], "w") as fh:
                json.dump(credits, fh)


BATCH17_INT = ('mmr_effect_object_release', 'mmr_point_win_banner_start', 'mmr_character_model_build', 'mmr_backdrop_kind_turn_a',
               'mmr_backdrop_kind_turn_b', 'mmr_block_groups_park', 'mmr_track_load_blocks', 'mmr_polys_transform', 'mmr_circuit_flush')
BATCH17_U32 = ('mmr_hud_panel_rect', 'mmr_hud_panel_colour', 'mmr_ai_hint_kill', 'mmr_model_data_parse', 'mmr_backdrop_sprite_seek')


@unittest.skipUnless(CC, "no C compiler")
@unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
class DecompBatch17(_OriginalVsC, unittest.TestCase):
    """Batch 17: the point-win banner (and the HUD panel rectangle / colour it reads), the effect object release (and the AI hint kill), the model data
    parse and the character model build, the backdrop sprite seek and its two turn functions, the floor block parking and the track block loader, and
    PolysTransform (the polygon transform of the track renderers: eight primitive types, RTPT / NCLIP / AVSZ3 / AVSZ4 / RTPS) with CircuitFlush on
    top. The same comparison and coverage check as batches 13 to 16 (`chk`: v0, every byte of RAM and all 64 GTE words against the original
    instructions, callees included, with the dead frame of the original left out), the same checks of the declines (the original traps, breaks or
    never returns, the PGXP engine is on, or the widescreen cull is engaged: the generated code then reads the SXY words through the runtime's
    sxy_read helper, which the C does not reproduce), and the GTE model, which gained NCLIP and AVSZ4 this batch (checked against the real gte.cpp)."""

    c = DecompBatch5.c
    fill = DecompBatch8.fill
    noise = DecompBatch11.noise
    r16 = DecompBatch11.r16
    v32 = DecompBatch11.v32
    noise_gte = DecompBatch11.noise_gte
    spy_on_fixmul = DecompBatch7.spy_on_fixmul
    FIXMUL_SPY = DecompBatch7.FIXMUL_SPY
    SPY_FLAG = DecompBatch7.SPY_FLAG
    chk = DecompBatch13.chk
    unsafe = staticmethod(DecompBatch13.unsafe)
    ptr = DecompBatch13.ptr
    rnd = DecompBatch13.rnd
    parts_world = DecompBatch16.parts_world
    prim_list = DecompBatch16.prim_list
    AREA = 0x80140000
    LIMIT = 120000
    KEEP = 0xCAFE0001
    SP = 0x801F0000
    H16 = DecompBatch11.H16
    RAM_END = Ram.SIZE
    outcomes = {}                                       # tag -> [calls the C declined, calls it took]

    @classmethod
    def setUpClass(cls):
        super().setUpClass()
        for name in BATCH17_INT:
            getattr(cls.core, name).restype = ctypes.c_int
        for name in BATCH17_U32:
            getattr(cls.core, name).restype = ctypes.c_uint32
        src = os.path.join(REPO, "mods", "plugins", "mmr_decomp_core.c")
        cls.small = {}
        for key, defs in (("steps", ["-DMMR_B17_POLYS_STEPS=1200u", "-DMMR_B17_TRACK_STEPS=300u"]), ("log", ["-DMMR_B13_LOG_MAX=300u"]),
                          ("blocks", ["-DMMR_B17_BLOCKS_MAX=20u"])):
            lib = os.path.join(cls.tmp, "core_%s.so" % key)
            subprocess.check_call([CC, "-std=c99", "-Wall", "-Werror", "-shared", "-fPIC", "-O2"] + defs + ["-o", lib, src])
            so = ctypes.CDLL(lib)
            for name in BATCH17_INT:
                getattr(so, name).restype = ctypes.c_int
            for name in BATCH17_U32:
                getattr(so, name).restype = ctypes.c_uint32
            cls.small[key] = so
        cls.gtmp = tempfile.mkdtemp()
        cls.real_gte = build_real_gte(cls.gtmp)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.gtmp, ignore_errors=True)
        super().tearDownClass()

    def world(self, n=0x400):
        ram = self.base.copy()
        self.noise(ram)
        self.fill(ram, self.AREA, n)
        return ram

    def sp_choice(self):
        return self.rng.choice([self.SP, self.SP, 0x801C0000 + 8 * self.rng.randrange(0, 40)])

    def small(self):
        rng = self.rng
        return rng.choice([0, 1, 2, 3, 4, 5, 8, 100, 0xFFFFFFFF, 0xFFFFFFFE, 0xFFFFFFFC, 0x7FFFFFFF, 0x80000000, rng.getrandbits(32), rng.getrandbits(8),
                           rng.randrange(-40, 40) & 0xFFFFFFFF])

    # ---- the HUD panel rectangle and colour, the AI hint kill, the effect object release ----

    def test_hud_panel(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(5000):
            ram = self.world(0x400)
            sp = self.sp_choice()
            racer = A + 0x100 + 4 * rng.randrange(0, 60)
            mode = rng.choice([1, 1, 0, 2, 3, 7, 5])
            ram.wr(0x80065A10, 4, (rng.getrandbits(32) & ~0x1C0) | (mode << 6))
            idx = rng.choice([0, 1, 2, 3, 4, 5, 7, 11, 0xFFFF, rng.randrange(0, 60), rng.randrange(0, 60), rng.getrandbits(16)])
            ram.wr(racer + 0x336, 2, idx)
            for i in range(0, 14):
                ram.wr(0x80065A0C + 48 * i + 0x2C, 4, rng.choice([0, 1, 2, 3, 7, rng.randrange(0, 40), rng.getrandbits(32)]))
            if rng.random() < 0.3:
                ram.wr(0x80065A0C + 48 * idx + 0x2C, 4, rng.choice([rng.randrange(0, 60), 0xFFFFFFFF, 0x40000000, rng.getrandbits(32)]))
            self.fill(ram, 0x800C1168, 0x200)
            kw = dict(sp=sp, ignore=((sp - 0x40, sp),))
            r = self.chk(ram, 0x8009AE54, (racer,), "mmr_hud_panel_rect", "b17_hud_panel_rect", mode="u32", **kw)
            self.chk(ram, 0x8009AEBC, (racer,), "mmr_hud_panel_colour", "b17_hud_panel_colour", mode="u32", **kw)
            seen.add(mode == 1)
        self.assertEqual(seen, {True, False})
        self.assert_all_executed("b17_hud_panel_rect", 0x8009AE54)
        self.assert_all_executed("b17_hud_panel_colour", 0x8009AEBC)

    def test_effect_object_release(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(6000):
            ram = self.world(0x800)
            sp = self.sp_choice()
            effect = A + 0x100 + 4 * rng.randrange(0, 40)
            hint = rng.choice([0, 0, A + 0x600 + 4 * rng.randrange(0, 40), effect + 0x10 - 0x32 + 2 * rng.randrange(-2, 3), effect + 4 * rng.randrange(-20, 8),
                               effect + 0xC - 0x32 + 2 * rng.randrange(-2, 3)])
            ram.wr(effect + 0x10, 4, hint)
            owner = rng.choice([0, 0, A + 0x900 + 4 * rng.randrange(0, 40), effect + 0x10 - 0x2AC + 4 * rng.randrange(-2, 3), effect + 0xC - 0x2AC + 4 * rng.randrange(-2, 3),
                                effect + 4 * rng.randrange(-8, 8) - 0x2AC])
            ram.wr(effect + 0xC, 4, owner)
            ram.wr(owner + 0x2AC, 4, rng.choice([effect, effect, 0, rng.getrandbits(32), effect + 4]))
            ram.wr(hint + 0x32, 2, rng.choice([0, 1, 0xFFFF, rng.getrandbits(16)]))
            kw = dict(sp=sp, ignore=((sp - 0x40, sp),))
            r = self.chk(ram, 0x800AB944, (effect,), "mmr_effect_object_release", "b17_effect_object_release", mode="keep", **kw)
            seen.add((hint != 0, owner != 0))
            r = self.chk(ram, 0x80033AD8, (hint,), "mmr_ai_hint_kill", "b17_ai_hint_kill", mode="u32", **kw)
        self.assertEqual(seen, {(False, False), (True, False), (False, True), (True, True)})
        self.assert_all_executed("b17_effect_object_release", 0x800AB944)
        self.assert_all_executed("b17_ai_hint_kill", 0x80033AD8)

    # ---- the point-win banner ----

    def test_point_win_banner_start(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(5000):
            ram = self.world(0x400)
            sp = self.sp_choice()
            player = rng.choice([0, 1, 2, 3, 4, 5, 6, 7, rng.randrange(0, 8)])
            racer = A + 0x100 + 4 * rng.randrange(0, 60)
            ram.wr(0x800682C8 + 4 * player, 4, racer)
            mode = rng.choice([1, 1, 0, 2])
            ram.wr(0x80065A10, 4, (rng.getrandbits(32) & ~0x1C0) | (mode << 6))
            idx = rng.choice([0, 1, 2, 3, 4, 5, 7, 11, rng.randrange(0, 60), rng.randrange(0, 60), rng.getrandbits(16)])
            ram.wr(racer + 0x336, 2, idx)
            for i in range(0, 14):
                ram.wr(0x80065A0C + 48 * i + 0x2C, 4, rng.choice([0, 1, 2, 3, 7, rng.randrange(0, 60), rng.randrange(0, 60), rng.getrandbits(32)]))
            self.fill(ram, 0x800C1168, 0x200)
            ram.wr(0x8007924C + 12, 2, rng.choice([0, 1, 0xFFFF, 0xFFFE, 320, 256, 640, 0x8000, 0x7FFF, rng.getrandbits(16), 5, 6]))
            ram.wr(0x8007924C + 14, 2, rng.choice([0, 1, 0xFFFF, 0xFFFE, 240, 224, 480, 0x8000, 0x7FFF, rng.getrandbits(16), 5, 6]))
            ram.wr(0x80064C5C, 4, rng.choice([0, 1, 0x1000, 0xFFFFF000, 0x7FFFFFFF, 0x80000000, rng.getrandbits(32), rng.randrange(-300, 300) & 0xFFFFFFFF]))
            ram.wr(0x80064C60, 4, rng.choice([0, 0, 1, 0x1000, 0xFFFFF000, 0xFFFFFFFF, 0x7FFFFFFF, 0x80000000, rng.getrandbits(32), rng.randrange(-300, 300) & 0xFFFFFFFF]))
            on = rng.random() < 0.5
            ram.wr(0x80065A0C + 0x394, 4, (rng.getrandbits(32) & ~0x100) | (0x100 if on else 0))
            ram.wr(0x80065A0C + 0x398, 4, (rng.getrandbits(32) & ~0x100) | (0x100 if on else 0))
            kw = dict(sp=sp, ignore=((sp - 0x40, sp),))
            r = self.chk(ram, 0x800A0568, (player,), "mmr_point_win_banner_start", "b17_point_win_banner_start", **kw)
            seen.add((r is None, on))
        self.assertTrue({(True, False), (False, False), (False, True)} <= seen, seen)
        self.assert_all_executed("b17_point_win_banner_start", 0x800A0568)

    # ---- the model data parse and the character model build ----

    def test_model_data_parse(self):
        self.LIMIT = 800000                                          # a count word the stores of the call itself rewrite: up to 65535 turns of 9 instructions
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(3000):
            ram = self.world(0x100)
            sp = self.sp_choice()
            data = A + 0x1000 + 4 * rng.randrange(0, 8)
            self.fill(ram, data, 0x1800)
            n = rng.choice([0, 0, 1, 2, 3, 5, 9, 127, 128, 129, 200, 0xFFFF, rng.randrange(0, 20), rng.randrange(0, 20)])
            ram.wr(data + 22, 2, n)
            for off in (12, 14, 16, 20):
                ram.wr(data + off, 2, rng.choice([0, 1, 2, 0xFFFF, rng.getrandbits(16), rng.randrange(0, 40)]))
            ram.wr(data + 4, 4, rng.choice([0x40, 0x80, 0x1000, rng.getrandbits(32), rng.randrange(0, 0x400) * 4]))
            tbl = rng.choice([0x100, 0x100, 0x200, 0x10, 0x18, 0x20, 0x30, rng.randrange(0, 0x300) * 4])
            ram.wr(data + 8, 4, tbl)
            out = rng.choice([A + 0x3000, A + 0x3000 + 4 * rng.randrange(0, 40), A + 0x3000 + 4 * rng.randrange(0, 40), A + 0x3000, data + 4 * rng.randrange(-0x240 // 4, 0x30 // 4),
                              data + 12 - 0x214 + 2 * rng.randrange(-4, 5), data + 22 - 8 - 4 * rng.randrange(0, 12), data + tbl - 0x214 + 4 * rng.randrange(-4, 6)])
            kw = dict(sp=sp, ignore=((sp - 0x40, sp),))
            overlap = out < data + 0x1800 and out + 0x230 > data                # the stores of the call can rewrite the words it reads: long walks, kept out of the credit
            r = self.chk(ram, 0x80024E8C, (data, out), "mmr_model_data_parse", "b17x_model_data_parse" if overlap else "b17_model_data_parse", mode="u32", **kw)
            seen.add((r == 0, n == 0))
        self.assertTrue({(True, True), (True, False), (False, False)} <= seen, seen)
        self.covered["b17_model_data_parse"] = self.covered.get("b17_model_data_parse", set()) | self.covered.get("b17x_model_data_parse", set())
        self.assert_all_executed("b17_model_data_parse", 0x80024E8C)

    def test_character_model_build(self):
        self.LIMIT = 250000
        rng = self.rng
        A = self.AREA
        seen = set()
        bad_targets = (0x8001C054, 0x800A06DC, 0x8001C054)       # addresses of `break` in the EXE / overlay: the original cannot run through
        for k in range(1500):
            ram = self.world(0x100)
            sp = self.sp_choice()
            index = rng.choice([0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, rng.randrange(0, 12), rng.randrange(0, 12), 11, 7])
            s1 = 0x80076664 + 616 * index
            chunk = A + 0x1000 + 4 * rng.randrange(0, 4)
            dst = rng.choice([A + 0x3000, A + 0x3000, A + 0x3000 + 4 * rng.randrange(0, 8), chunk + 0x80 + 4 * rng.randrange(-4, 30), chunk + 0x400 + 4 * rng.randrange(0, 10)])
            counts = [rng.choice([0, 0, 1, 2, 3, rng.randrange(0, 5)]) for _ in range(3)]
            extra_n = rng.choice([0, 0, 1, 2, rng.randrange(0, 4)])
            self.parts_world(ram, chunk, dst, counts, extra_n, rng.random() < 0.6, rng.random() < 0.6, rng.random() < 0.12, rng.random() < 0.3)
            ram.wr(s1, 4, chunk)
            ram.wr(chunk + 0x12, 2, rng.choice([0, 1, 2, 0xF, 0x10, 0xFFFF, rng.getrandbits(16)]))
            ram.wr(chunk + 0x20, 4, rng.choice([0x1000, 0x1800, rng.randrange(0, 0x800) * 4]))
            for off in (20, 22):
                ram.wr(chunk + off, 2, rng.choice([0, 1, 2, 3, 5, 127, 128, rng.randrange(0, 6)]))
            ram.wr(chunk + 4, 4, rng.choice([0x40, 0x100, rng.randrange(0, 0x100) * 4]))
            ram.wr(chunk + 8, 4, rng.choice([0x40, 0x100, rng.randrange(0, 0x100) * 4]))
            ram.wr(s1 + 0x23A, 2, rng.choice([0, 1, 5, 9, 10, 15, 0x10, 0xFFFF, rng.getrandbits(16), rng.randrange(0, 12)]))
            ram.wr(s1 + 0x238, 4, rng.getrandbits(32))
            if rng.random() < 0.12 and index < 12:
                ram.wr(0x80063CF4 + 4 * index, 4, rng.choice(bad_targets + (0x8003430C, 0x80034324, 0x8003433C, 0x80034354, 0x8003436C, 0x80034384, 0x8003439C, 0x800343B4, 0x800343D4)))
            column = rng.choice([0, 1, 5, 0xF, 0x10, 0x13, 0xFF, 0x3F, 0xFFFFFFFF, rng.getrandbits(32), rng.getrandbits(8)])
            r = self.chk(ram, 0x800341D0, (index, column, dst), "mmr_character_model_build", "b17_character_model_build", cargs=(sp, index, column, dst), sp=sp,
                         ignore=((sp - 0x300, sp),))
            seen.add((r is None, index < 12))
        self.assertTrue({(True, True), (False, True), (False, False)} <= seen, seen)
        self.assert_all_executed("b17_character_model_build", 0x800341D0, impossible=())

    # ---- the backdrop sprites ----

    def backdrop_world(self, ram, hot):
        rng = self.rng
        self.fill(ram, 0x80078890, 0x400)
        lim = rng.choice([0, 1, 5, 50, 100, rng.randrange(-60, 200)]) & 0xFFFFFFFF
        step = rng.choice([0, 1, 3, 81, 100, rng.randrange(-20, 100)]) & 0xFFFFFFFF
        ram.wr(0x800788F0, 4, lim)
        ram.wr(0x800788F4, 4, step)
        for i in range(-3, 10):
            p = 0x80078900 + 60 * i
            for off in (0, 4, 8, 12, 16, 20):
                ram.wr(p + off, 4, rng.choice([0, 1, -1, 5, -5, 50, -50, 100, -100, 150, rng.randrange(-300, 300), rng.randrange(-300, 300), rng.getrandbits(32)]) & 0xFFFFFFFF)
            if hot:
                ram.wr(p + 0x2A, 2, rng.choice([0, 1, 2, 3, 4, 0xFFFF, 0xFFFE, 0xFFFD, 0xFFFC, 0xFFFB, 0x7FFF, 0x8000, rng.getrandbits(16), rng.randrange(-8, 8) & 0xFFFF]))
                ram.wr(p + 0x28, 2, rng.choice([0, 1, 2, 3, 150, 0xFFFF, 0x8000, 0x8001, 0x7FFF, rng.getrandbits(16), rng.randrange(0, 5)]))
                ram.wr(p + 0x24, 2, rng.choice([0, 1, 0xFFFE, 0xFFFF, rng.getrandbits(16)]))

    def test_backdrop_sprite_seek(self):
        rng = self.rng
        seen = set()
        for k in range(8000):
            ram = self.world(0x40)
            sp = self.sp_choice()
            self.backdrop_world(ram, False)
            idx = rng.choice([0, 1, 2, 3, 4, 5, 6, 7, 8, -1, -2, -3, rng.randrange(0, 9), rng.randrange(0, 9)]) & 0xFFFF
            idx |= rng.choice([0, 0, 0, 0x10000, 0xABCD0000])
            r = self.chk(ram, 0x8003AF54, (idx,), "mmr_backdrop_sprite_seek", "b17_backdrop_sprite_seek", mode="u32", sp=sp, ignore=((sp - 0x40, sp),))
            seen.add(r)
        self.assertGreater(len(seen), 4)
        self.assert_all_executed("b17_backdrop_sprite_seek", 0x8003AF54)

    def test_backdrop_kind_turn(self):
        rng = self.rng
        seen = set()
        for k in range(5000):
            ram = self.world(0x40)
            sp = self.sp_choice()
            self.backdrop_world(ram, True)
            idx = rng.choice([0, 1, 2, 3, 4, 5, 6, 7, 8, -1, -2, -3, rng.randrange(0, 9), rng.randrange(0, 9)]) & 0xFFFF
            idx |= rng.choice([0, 0, 0, 0x10000, 0xABCD0000])
            if rng.random() < 0.04:                                   # Atan2(INT_MIN, 0): the divide breaks
                p = 0x80078900 + 60 * (idx if idx < 0x8000 else idx - 0x10000)
                ram.wr(p + 8, 4, 0x80000000)
                ram.wr(p + 12, 4, 0)
            kw = dict(sp=sp, ignore=((sp - 0x40, sp),))
            r1 = self.chk(ram, 0x8003B0E8, (idx,), "mmr_backdrop_kind_turn_a", "b17_backdrop_kind_turn_a", **kw)
            r2 = self.chk(ram, 0x8003B2AC, (idx,), "mmr_backdrop_kind_turn_b", "b17_backdrop_kind_turn_b", **kw)
            seen.add((r1 is None, r2 is None))
        self.assertTrue({(True, True), (False, False)} <= seen, seen)
        self.assert_all_executed("b17_backdrop_kind_turn_a", 0x8003B0E8)
        self.assert_all_executed("b17_backdrop_kind_turn_b", 0x8003B2AC)

    # ---- the floor blocks ----

    def blocks_world(self, ram, n, cyc=False, order=None):
        """n floor blocks of 0x100 bytes from AREA + 0x4000 chained through their first word (the list head word 0x80065050), random words +0xC4."""
        rng = self.rng
        A = self.AREA + 0x4000
        addrs = [A + 0x100 * i for i in (order if order is not None else range(n))]
        for i, a in enumerate(addrs):
            self.fill(ram, a, 0x100)
            ram.wr(a, 4, addrs[i + 1] if i + 1 < n else 0)
            ram.wr(a + 0xC4, 4, rng.choice([0, 0, 1, 1, 2, 5, 0xFFFFFFFF, rng.getrandbits(32)]))
        if cyc and n:
            ram.wr(addrs[-1], 4, addrs[rng.randrange(0, n)])
        ram.wr(0x80065050, 4, addrs[0] if n else 0)
        ram.wr(0x80065058, 4, rng.choice([0, rng.getrandbits(32), A - 0x100 * rng.randrange(0, 4)]))
        return addrs

    def test_block_groups_park(self):
        rng = self.rng
        seen = set()
        for k in range(6000):
            ram = self.world(0x40)
            sp = self.sp_choice()
            n = rng.choice([0, 1, 1, 2, 3, 4, 5, 6, rng.randrange(0, 8)])
            order = list(range(n))
            rng.shuffle(order)
            addrs = self.blocks_world(ram, n, order=order)
            if n and rng.random() < 0.15:                             # the park list head is a block of the list itself
                ram.wr(0x80065058, 4, rng.choice(addrs))
            r = self.chk(ram, 0x80027FB4, (), "mmr_block_groups_park", "b17_block_groups_park", cargs=(), sp=sp, ignore=((sp - 0x40, sp),))
            seen.add((r is None, n > 0))
        # a list that never ends: the original loops for ever, the C declines (stores put back)
        for n in (1, 2, 3, 5):
            ram = self.world(0x40)
            self.blocks_world(ram, n, cyc=True)
            for a in range(n):
                ram.wr(self.AREA + 0x4000 + 0x100 * a + 0xC4, 4, 3)
            self.assertIsNone(self.chk(ram, 0x80027FB4, (), "mmr_block_groups_park", "b17x_block_groups_park", cargs=(), ignore=((self.SP - 0x40, self.SP),)))
        self.assertEqual({x[0] for x in seen}, {False})
        self.assert_all_executed("b17_block_groups_park", 0x80027FB4)

    def test_block_groups_park_limit(self):
        """The edge of the walk limit: 400 blocks are handled, 401 are declined (the original is cut at the instruction count of the 400 block list
        plus 5, so it cannot run through the 401st)."""
        worlds = {}
        for n in (400, 401):
            ram = self.world(0x40)
            for a in self.blocks_world(ram, n):
                ram.wr(a + 0xC4, 4, 0)
            worlds[n] = ram
        cnt = []
        run_mips(worlds[400].copy(), 0x80027FB4, (), counter=cnt, limit=400000, v0=self.KEEP)
        old = self.LIMIT
        self.LIMIT = cnt[0] + 5
        try:
            self.assertIsNotNone(self.chk(worlds[400], 0x80027FB4, (), "mmr_block_groups_park", "b17x_block_groups_park", cargs=(), ignore=((self.SP - 0x40, self.SP),)))
            self.assertIsNone(self.chk(worlds[401], 0x80027FB4, (), "mmr_block_groups_park", "b17x_block_groups_park", cargs=(), ignore=((self.SP - 0x40, self.SP),)))
        finally:
            self.LIMIT = old

    def track_world(self, ram, nblocks, hot=True):
        """nblocks floor blocks from AREA + 0x4000 (0x800 apart), links as offsets, each with a cell table at +0x100, a grid tail, and a parts table."""
        rng = self.rng
        B = self.AREA + 0x4000
        addrs = [B + 0x800 * i for i in range(nblocks + 1)]
        self.fill(ram, B, 0x800 * (nblocks + 1))
        for i, a in enumerate(addrs):
            ram.wr(a, 4, 0x800)                                               # link = offset to the next block
            rows = rng.choice([0, 1, 2, 3, 2, 1, 0xFFFFFFFF])
            cols = rng.choice([0, 1, 2, 3, 4, 2, 3, 0xFFFFFFFF])
            gcols = rng.choice([0, 1, 2, 3, 2])
            gdepth = rng.choice([0, 1, 2, 3, 2])
            ram.wr(a + 0x10, 4, rows)
            ram.wr(a + 0x14, 4, cols)
            ram.wr(a + 0xC, 4, gcols)
            ram.wr(a + 8, 4, gdepth)
            ram.wr(a + 0x18, 4, rng.choice([0x100, 0x100, 0x100, 0x120, 0x200, rng.randrange(0, 0x100) * 4]))
            ram.wr(a + 0xB8, 4, rng.choice([0, 0x10, rng.getrandbits(32)]))
            ram.wr(a + 0x9C, 2, rng.choice([0, 1, 0xFFFF, rng.getrandbits(16)]))
            ram.wr(a + 0x9E, 2, rng.choice([0, 0, 1, 2, 3, 4, rng.randrange(0, 4)]))
            ram.wr(a + 0xAC, 4, rng.choice([0, 0x400, 0x400, 0x400, 0x500, rng.randrange(0, 0x100) * 4]))
            tbl = a + ram.rd(a + 0x18, 4)
            ncell = ((ram.rd(a + 0x14, 4) * ram.rd(a + 0x10, 4)) & 0xFFFFFFFF)
            for j in range(min(ncell, 24) if ncell < 0x80000000 else 0):
                ram.wr(tbl + 4 * j, 4, rng.choice([0, 0, 0x40, 0x100, 0x80000000, 0xFFFFFFFF, rng.randrange(0, 64) * 4, rng.getrandbits(32)]))
            for j in range(0, 40):                                             # the grid tail words: bit 31 restarts the run
                ram.wr(tbl + 4 * j, 4, rng.choice([0, 0, 0, 0x80000000, 0x80000001, 0xFFFFFFFF, rng.randrange(0, 64) * 4, rng.getrandbits(32), 1]))
            ptab = a + ram.rd(a + 0xAC, 4)
            for j in range(4):
                ram.wr(ptab + 4 * j, 4, rng.choice([0x40, 0x80, 0x100, 0x44, rng.randrange(0, 0x100) * 4]))
                rec = ptab + ram.rd(ptab + 4 * j, 4)
                ram.wr(rec + 6, 1, rng.choice([0, 1, 5, 6, 7, 8, 0xFF, 2, rng.getrandbits(8)]))
                ram.wr(rec + 0x3C, 4, rng.choice([0, 0x10, rng.getrandbits(32)]))
                ram.wr(rec + 0x40, 4, rng.choice([0, 0x20, rng.getrandbits(32)]))
            ram.wr(a + 0xC4, 4, rng.choice([0, 1, 2, rng.getrandbits(32)]))
        ram.wr(0x80065058, 4, rng.choice([0, rng.getrandbits(32)]))
        return addrs

    def test_character_model_build_log(self):
        """CharacterModelBuild with the undo log built small (300 stores): ModelLoadParts logs 3 + 4 p stores for p parts with empty primitive lists (the
        mode word at the frame, the slot's +4 and the extra flag come first); a jump table target that is not one of the cases (the original breaks there) is
        read after the 13 stores that follow, so with p = 72 (291 logged) the C must decline before it stores more than the log holds: the headroom
        check; with p = 73 and more ModelLoadParts itself runs out of room."""
        self.LIMIT = 250000
        rng = self.rng
        A = self.AREA
        self.core, saved = self.small["log"], self.core
        try:
            for p in list(range(60, 78)) * 2:
                ram = self.world(0x100)
                index = rng.choice([3, 7, 11])
                s1 = 0x80076664 + 616 * index
                chunk = A + 0x1000
                dst = A + 0x6000
                ram.m[(chunk & 0x1FFFFF):(chunk & 0x1FFFFF) + 0x600] = bytes(0x600)
                ram.wr(chunk, 4, 0x80)
                ram.wr(chunk + 12, 2, p)
                ram.wr(chunk + 0x12, 2, rng.choice([0, 1, 5]))
                ram.wr(chunk + 0x20, 4, 0x500)
                for j in range(p):
                    ram.wr(chunk + 0x80 + 8 * j, 4, 0x400 if j < 0x40 else 0x400)
                ram.wr(chunk + 0x400, 4, 0xFFFF)                                 # an empty primitive list
                self.fill(ram, s1 + 0x230, 0x80)                                  # stores that change nothing would not show a missing undo
                ram.wr(s1, 4, chunk)
                ram.wr(s1 + 0x23A, 2, rng.randrange(0, 12))
                ram.wr(0x80063CF4 + 4 * index, 4, 0x8001C054)
                self.assertIsNone(self.chk(ram, 0x800341D0, (index, 0, dst), "mmr_character_model_build", "b17x_character_model_build", cargs=(self.SP, index, 0, dst),
                                           sp=self.SP, ignore=((self.SP - 0x300, self.SP),)))
        finally:
            self.core = saved
            del self.core

    def test_track_load_blocks(self):
        self.LIMIT = 800000
        rng = self.rng
        seen = set()
        skipped = 0
        for k in range(2500):
            ram = self.world(0x40)
            sp = self.sp_choice()
            nb = rng.choice([1, 1, 2, 3, 4])
            addrs = self.track_world(ram, nb)
            count = rng.choice([nb, nb, 1, 2, 0, 0xFFFFFFFF, 0x80000000, nb])
            ram.wr(0x80065050, 4, rng.getrandbits(32))
            cnt = []
            try:
                run_mips(ram.copy(), 0x8002740C, (addrs[0], count), counter=cnt, limit=150000, trap=True, sp=sp)
            except AssertionError:
                cnt = [10 ** 9]
            if cnt[0] > 140000:                                        # a loop the C's 30000-step limit may cut: the limit cases are tested below
                skipped += 1
                continue
            r = self.chk(ram, 0x8002740C, (addrs[0], count), "mmr_track_load_blocks", "b17_track_load_blocks", cargs=(addrs[0], count), sp=sp,
                         ignore=((sp - 0x40, sp),))
            seen.add((r is None, count == 0 or count >= 0x80000000))
        self.assertLess(skipped, 400)
        self.assertTrue({(False, False), (False, True)} <= seen, seen)
        self.assert_all_executed("b17_track_load_blocks", 0x8002740C)

    def test_track_load_blocks_limits(self):
        """More than 30000 cells in one block: the original runs on (cut at the instruction limit), the C declines with every store put back; a block
        list whose second pass would take more than 400 blocks (BlockGroupsPark declines): the stores of the loader are put back too."""
        self.LIMIT = 300000
        rng = self.rng
        A = self.AREA
        ram = self.world(0x40)
        addrs = self.track_world(ram, 1)
        a = addrs[0]
        ram.wr(a + 0x10, 4, 200)
        ram.wr(a + 0x14, 4, 200)                                       # 40000 cells
        ram.wr(a + 0x18, 4, 0x100)
        self.assertIsNone(self.chk(ram, 0x8002740C, (a, 1), "mmr_track_load_blocks", "b17x_track_load_blocks", cargs=(a, 1), ignore=((self.SP - 0x40, self.SP),)))
        # 401 blocks on the park list: the loader handles the first block, then BlockGroupsPark walks the list of 401
        self.LIMIT = 40000
        ram = self.world(0x40)
        addrs = self.blocks_world(ram, 401)
        for x in addrs:
            ram.wr(x + 0xC4, 4, 0)
            for off in (8, 0xC, 0x10, 0x14, 0x9C, 0x9E, 0xAC, 0xB8):
                ram.wr(x + off, 4, 0)
        # the loader makes the link of the first block absolute (+ its address): store the links as offsets
        for i, x in enumerate(addrs):
            ram.wr(x, 4, 0x100 if i + 1 < len(addrs) else 0)
        ram.wr(addrs[0] + 0x18, 4, 0x100)
        cnt = []
        run_mips(ram.copy(), 0x8002740C, (addrs[0], 401), counter=cnt, limit=2000000, v0=self.KEEP)
        self.LIMIT = cnt[0] - 20
        self.assertIsNone(self.chk(ram, 0x8002740C, (addrs[0], 401), "mmr_track_load_blocks", "b17x_track_load_blocks", cargs=(addrs[0], 401),
                                   ignore=((self.SP - 0x40, self.SP),)))
    # ---- PolysTransform / CircuitFlush ----

    POLY_SIZE = {0: 32, 4: 40, 8: 44, 12: 52, 16: 40, 20: 52, 24: 52, 28: 64}       # the byte size of a record of each block type (the loops' strides)
    OT_BASE = 0x80150000
    OUT_BASE = 0x80158000

    def polys_reach(self, ram):
        """Addresses of the instructions of PolysTransform that can run: the walk of `reachable`, with `jr s1` leading to the eight table entries and
        the `break` of the unknown types left out."""
        seen, work = set(), [0x8001B6A0] + [ram.rd(0x8001B620 + 4 * k, 4) for k in range(8)]
        while work:
            a = work.pop()
            while a not in seen:
                x = ram.rd(a, 4)
                op, fn = x >> 26, x & 63
                if op == 0 and fn == 0x0D:
                    break
                seen.add(a)
                imm = x & 0xFFFF
                simm = imm - 0x10000 if imm & 0x8000 else imm
                if op == 0 and fn == 8:
                    seen.add(a + 4)
                    if (x >> 21) & 31 == 31:
                        break
                    break
                if op == 2:
                    seen.add(a + 4)
                    work.append(((a + 4) & 0xF0000000) | ((x & 0x3FFFFFF) << 2))
                    break
                if op in (1, 4, 5, 6, 7):
                    seen.add(a + 4)
                    work.append(a + 4 + 4 * simm)
                    a += 8
                    continue
                a += 4
        return seen

    def gte_projection(self, ram, dense=False):
        """A projection that puts most vertices on the screen: identity rotation (4096) with a few perturbed terms, a translation, the screen offsets, H,
        the depth cue and the average-Z scale factors; every other GTE word stays noise."""
        rng = self.rng
        c = ram.gx.c
        eps = lambda: rng.choice([0, 0, 0, rng.randrange(-200, 200)]) & 0xFFFF
        c[0] = 0x1000 | (eps() << 16)
        c[1] = eps() | (eps() << 16)
        c[2] = 0x1000 | (eps() << 16)
        c[3] = eps() | (eps() << 16)
        c[4] = 0x1000
        c[5] = rng.choice([0, rng.randrange(-500, 500) & 0xFFFFFFFF, rng.getrandbits(32)])
        c[6] = rng.choice([0, rng.randrange(-500, 500) & 0xFFFFFFFF, rng.getrandbits(32)])
        c[7] = rng.choice([rng.randrange(0, 3000), rng.randrange(-100, 600) & 0xFFFFFFFF, rng.randrange(0, 40000), rng.getrandbits(32)])
        c[24] = rng.choice([160 << 16, 0, 160 << 16, rng.getrandbits(32), (rng.randrange(-700, 700) << 16) & 0xFFFFFFFF])
        c[25] = rng.choice([120 << 16, 0, 120 << 16, rng.getrandbits(32), (rng.randrange(-700, 700) << 16) & 0xFFFFFFFF])
        c[26] = rng.choice([200, 400, 1000, 500, rng.randrange(1, 3000), rng.getrandbits(16)])
        c[27] = rng.choice([0, 0xFFFFFF00 & 0xFFFFFFFF, rng.getrandbits(32), -rng.randrange(0, 600) & 0xFFFFFFFF])
        c[28] = rng.choice([0, 0x01400000, rng.getrandbits(32)])
        c[29] = rng.choice([0x155, 0x155, 0x100, 0x200, 0x400, rng.getrandbits(16), 0xFFFF8000 & 0xFFFFFFFF, 0x7FFF])
        c[30] = rng.choice([0x100, 0x100, 0x80, 0x200, rng.getrandbits(16), 0x8000, 0x7FFF])

    def vertex_words(self, kind):
        """Two words of a record: SXY-like (a pair of s16) and a Z word (low half a depth, the high half whatever)."""
        rng = self.rng
        wide = rng.random() < 0.2
        span = 1400 if wide else 260
        x = rng.choice([rng.randrange(-span, span), rng.randrange(-span, span), rng.randrange(-40, 40)]) & 0xFFFF
        y = rng.choice([rng.randrange(-span, span), rng.randrange(-span, span), rng.randrange(-40, 40)]) & 0xFFFF
        z = rng.choice([rng.randrange(150, 3000), rng.randrange(150, 3000), rng.randrange(0, 40), rng.randrange(0, 12000), 0x8000, 0xFFFF, rng.getrandbits(16)])
        return x | (y << 16), z | (rng.getrandbits(16) << 16)

    def polys_lists(self, ram, nlists, types=None, count_max=6, zero_count=0.08, bad_type=None, base=None):
        """The primitive lists: the pointer table 0x800750D4 and `nlists` lists of blocks (type from `types`, a count, that many records of the
        type's size whose words 0..7 are two vertices' worth of (xy, z) pairs and the rest random), each ended by the type 0xFFFF.
        Returns the list of (type, count)."""
        rng = self.rng
        A = self.AREA + 0x2000 if base is None else base
        types = types if types is not None else list(self.POLY_SIZE)
        ram.wr(0x80075070, 4, nlists)
        p = A
        out = []
        for li in range(nlists):
            ram.wr(0x800750D4 + 4 * li, 4, p)
            for b in range(rng.choice([0, 1, 1, 2, 3, 4])):
                typ = rng.choice(types)
                count = rng.randrange(1, count_max + 1)
                if rng.random() < zero_count:
                    count = 0
                ram.wr(p, 4, (count << 16) | typ)
                p += 4
                size = self.POLY_SIZE.get(typ, 32)
                for r in range(max(count, 1)):
                    self.fill(ram, p, size)
                    for v in range(4):
                        xy, z = self.vertex_words(typ)
                        ram.wr(p + 8 * v, 4, xy)
                        ram.wr(p + 8 * v + 4, 4, z)
                    for off in range(32, size, 4):                         # the words of the rest: flag words with bit 25 (the second-sided flag) either way
                        if rng.random() < 0.35:
                            ram.wr(p + off, 4, rng.choice([0, 0x02000000, 0xFF000000, 0x02FFFFFF, rng.getrandbits(32), 0x01000000]) | (0 if rng.random() < 0.5 else 0x02000000))
                    if rng.random() < 0.5:                                  # the bias word +0x14: bits 16.. (the depth shift)
                        ram.wr(p + 0x14, 4, (ram.rd(p + 0x14, 4) & 0xFFFF) | (rng.choice([0, 0x10000, 0x7F0000, 0x1F000000, rng.getrandbits(16) << 16]) & 0xFFFFFFFF))
                    p += size
                    out.append((typ, count))
            ram.wr(p, 4, (rng.choice([0, 0, 1, 3, 0xFFFF]) << 16) | 0xFFFF)
            p += 4
            if rng.random() < 0.3:
                p += 4 * rng.randrange(0, 4)
        return out

    def polys_world(self, ram, nlists=None, count0=None, types=None, **kw):
        rng = self.rng
        self.noise(ram)
        self.gte_projection(ram)
        for off in range(0, 0x2000, 4):
            ram.wr(self.OT_BASE + off, 4, rng.choice([0, 0, rng.getrandbits(32), 0x00FFFFFF, 0xFF000000 | (self.OUT_BASE & 0xFFFFFF)]))
        ram.wr(0x8007924C, 4, self.OT_BASE)
        self.fill(ram, self.OUT_BASE, 0x400)
        ram.wr(0x80068AFC, 4, self.OUT_BASE + 4 * rng.randrange(0, 4))
        ram.wr(0x80068B00, 4, rng.choice([0, 0, 5, 100, 2900, 2990, 2995, 2999, 3000]) if count0 is None else count0)
        self.fill(ram, self.AREA, 0x2000)
        return self.polys_lists(ram, rng.choice([0, 1, 1, 2, 3]) if nlists is None else nlists, types=types, **kw)

    def pchk(self, ram, tag="b17_polys_transform", sp=None):
        """The comparison of PolysTransform against the original: the dead register frame left out, the caller's registers random for the original,
        v0 entering as the marker."""
        sp = self.sp_choice() if sp is None else sp
        return self.chk(ram, 0x8001B6A0, (), "mmr_polys_transform", tag, cargs=(), sp=sp, ignore=((sp - 0x40, sp),), regs=self.polys_regs(), out_init=self.KEEP)

    def polys_regs(self):
        """Random caller registers for the original: nothing it reads before it writes may depend on them."""
        rng = self.rng
        return {r: rng.getrandbits(32) for r in (1, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 28, 30)}

    def test_polys_transform(self):
        """All eight record kinds, culled and visible, with the flags that change the packet; the other GTE words noise; the caller's registers random
        for the original (it must not read any)."""
        self.LIMIT = 300000
        rng = self.rng
        ctr = {}
        for k in range(1800):
            ram = self.base.copy()
            sp = self.sp_choice()
            kinds = self.polys_world(ram)
            kw = dict(sp=sp, ignore=((sp - 0x40, sp),), regs=self.polys_regs(), out_init=self.KEEP)
            r = self.chk(ram, 0x8001B6A0, (), "mmr_polys_transform", "b17_polys_transform", cargs=(), **kw)
            ctr[r is None] = ctr.get(r is None, 0) + 1
            for t, c in set(kinds):
                ctr[t] = ctr.get(t, 0) + 1
        for t in self.POLY_SIZE:
            self.assertGreater(ctr.get(t, 0), 50, t)
        self.assertEqual(ctr.get(True, 0), 0)                          # no decline on these inputs
        reach = self.polys_reach(self.base)
        missing = reach - self.covered.get("b17_polys_transform", set())
        self.assertEqual(sorted("%08X" % a for a in missing), [])

    def test_polys_transform_single_kinds(self):
        """One record kind per list, long runs (the software-pipelined loops: the next record's words are loaded before the loop test and the next block
        header is read through a0) and the walk limit of 3000 records."""
        self.LIMIT = 600000
        rng = self.rng
        for k in range(1200):
            ram = self.base.copy()
            sp = self.sp_choice()
            typ = rng.choice(list(self.POLY_SIZE))
            self.polys_world(ram, nlists=1, types=[typ], count_max=rng.choice([2, 8, 40]))
            kw = dict(sp=sp, ignore=((sp - 0x40, sp),), regs=self.polys_regs(), out_init=self.KEEP)
            self.chk(ram, 0x8001B6A0, (), "mmr_polys_transform", "b17_polys_transform", cargs=(), **kw)
        for count0 in (2999, 2990, 2985, 2970, 0):
            ram = self.base.copy()
            self.polys_world(ram, nlists=2, count0=count0, count_max=12)
            self.pchk(ram, "b17_polys_transform")

    def test_polys_transform_overlap(self):
        """Packets, ordering table slots and primitive lists that overlap: the output pointer inside the list being read, the ordering table inside the
        list, the output pointer one record behind the read pointer; each store of the call is visible to the loads that follow."""
        self.LIMIT = 300000
        rng = self.rng
        for k in range(1500):
            ram = self.base.copy()
            sp = self.sp_choice()
            kinds = self.polys_world(ram, nlists=rng.choice([1, 2]), count_max=5)
            lst = ram.rd(0x800750D4, 4)
            mode = rng.choice(["out_in_list", "out_before_list", "ot_in_list", "ot_in_out", "list_in_ot", "gte_words"])
            if mode == "out_in_list":
                ram.wr(0x80068AFC, 4, lst + 4 * rng.randrange(0, 60))
            elif mode == "out_before_list":
                ram.wr(0x80068AFC, 4, lst - 4 * rng.randrange(1, 30))
            elif mode == "ot_in_list":
                ram.wr(0x8007924C, 4, lst + 4 * rng.randrange(-0x400, 0x20))
            elif mode == "ot_in_out":
                ram.wr(0x8007924C, 4, ram.rd(0x80068AFC, 4) + 4 * rng.randrange(-0x400, 0x40))
            elif mode == "list_in_ot":
                for li in range(ram.rd(0x80075070, 4)):
                    ram.wr(0x800750D4 + 4 * li, 4, self.OT_BASE + 0x100 + 4 * rng.randrange(0, 0x400))
            else:
                ram.wr(0x80075070, 4, rng.choice([1, 2]))
                ram.wr(0x800750D4, 4, 0x80068AFC - 4 * rng.randrange(0, 4))      # the list pointer table over the output pointer words
            ptr = ram.rd(0x80068AFC, 4)
            if self.unsafe(ptr, 0x8000) or self.unsafe(ram.rd(0x8007924C, 4), 0x2000):
                continue
            kw = dict(sp=sp, ignore=((sp - 0x40, sp),), regs=self.polys_regs(), out_init=self.KEEP)
            try:
                self.chk(ram, 0x8001B6A0, (), "mmr_polys_transform", "b17_polys_transform", cargs=(), **kw)
            except AssertionError as e:
                if "took a case the original cannot run" in str(e):         # the overlap made the original run on for ever or trap: not what this test is about
                    continue
                raise

    def test_polys_transform_declines(self):
        """The declines: PGXP on, the widescreen cull engaged (both only when a block is handled: an empty list issues no GTE work), an unknown
        block type (the original breaks), an add that would overflow; each leaves memory and the GTE words as they were."""
        self.LIMIT = 300000
        rng = self.rng
        # PGXP on / widescreen cull: declined with a block, taken without one
        for flag in ("pgxp", "ws"):
            for k in range(300):
                ram = self.base.copy()
                self.polys_world(ram, nlists=rng.choice([0, 1, 1, 2]), count_max=4)
                setattr(ram, flag, True)
                kw = dict(regs=self.polys_regs(), out_init=self.KEEP)
                sp = self.sp_choice()
                kw = dict(sp=sp, ignore=((sp - 0x40, sp),), regs=self.polys_regs(), out_init=self.KEEP)
                r = self.chk(ram, 0x8001B6A0, (), "mmr_polys_transform", "b17_polys_transform", cargs=(), **kw)
                handled = False
                for li in range(ram.rd(0x80075070, 4)):
                    hdr = ram.rd(ram.rd(0x800750D4 + 4 * li, 4), 4)
                    if hdr & 0xFFFF == 0xFFFF:
                        continue
                    handled = ram.rd(0x80068B00, 4) + (hdr >> 16) < 3000       # the first block of the first non-empty list: handled unless the limit of 3000 ends the walk
                    break
                if handled:
                    self.assertIsNone(r, flag)                              # a block is handled: the C declines
                else:
                    self.assertIsNotNone(r, flag)
        # an unknown type, after good blocks and as the first block
        for typ in (32, 36, 40, 44, 48, 52, 56, 60, 64, 68):
            for first in (False, True):
                ram = self.base.copy()
                kinds = self.polys_world(ram, nlists=1, count_max=3, count0=0)
                lst = ram.rd(0x800750D4, 4)
                if first or not kinds:
                    ram.wr(lst, 4, (2 << 16) | typ)
                else:
                    p = lst
                    n = 0
                    while ram.rd(p, 4) & 0xFFFF != 0xFFFF:
                        c = ram.rd(p, 4) >> 16
                        t = ram.rd(p, 4) & 0xFFFF
                        p += 4 + max(c, 1) * self.POLY_SIZE[t]
                    ram.wr(p, 4, (2 << 16) | typ)
                self.assertIsNone(self.pchk(ram, "b17x_polys_transform"))
        # an add that overflows: the count of records so far plus the block count; the list pointer; the ordering table pointer
        for k in range(200):
            ram = self.base.copy()
            self.polys_world(ram, nlists=1, count_max=4, count0=0x7FFFFFFF)
            self.pchk(ram, "b17x_polys_transform")
            ram = self.base.copy()
            self.polys_world(ram, nlists=1, count_max=4, count0=0)
            ram.wr(0x8007924C, 4, rng.choice([0x7FFFF000, 0x7FFFFFF0, 0x7FFFE000]))
            self.pchk(ram, "b17x_polys_transform")
            ram = self.base.copy()
            self.polys_world(ram, nlists=1, count_max=4, count0=0)
            ram.wr(0x80068AFC, 4, rng.choice([0x7FFFFFF0, 0x7FFFFFE0, 0x7FFFFFC0]))
            ram.wr(0x80075070, 4, 1)
            self.pchk(ram, "b17x_polys_transform")
        for ptr in (0x7FFFFFFC, 0x7FFFFFFC):                            # the list pointer + 4 overflows (the add in the jump's delay slot)
            ram = self.base.copy()
            self.polys_world(ram, nlists=1, count_max=3, count0=0)
            ram.wr(0x800750D4, 4, ptr)
            ram.wr(0x801FFFFC, 4, (2 << 16) | 0)
            ram.wr(0x80075070, 4, 1)
            self.pchk(ram, "b17x_polys_transform")

    def test_polys_transform_odd_type(self):
        """A block type that is not a multiple of 4: the original's `lw` of the jump table takes an address error (the interpreter does not model it),
        so only the C side is checked: it declines and leaves memory and the GTE as they were."""
        rng = self.rng
        for typ in (1, 2, 3, 5, 6, 7, 9, 10, 13, 22, 27, 29, 30, 31, 0x7FFF, 0xFFFE, 0xFFFD):
            ram = self.base.copy()
            self.polys_world(ram, nlists=1, count_max=3, count0=0)
            lst = ram.rd(0x800750D4, 4)
            ram.wr(lst, 4, (2 << 16) | typ)
            probe = ram.copy()
            out = ctypes.c_uint32(self.KEEP)
            r = self.c("mmr_polys_transform")(ctypes.byref(probe.guest()), ctypes.byref(out))
            self.assertEqual(r, 0, typ)
            self.assertEqual(probe.m == ram.m, True, typ)
            self.assertEqual((probe.gx.d, probe.gx.c), (ram.gx.d, ram.gx.c), typ)

    def edge_of_limit(self, key, build, entry_args=(), name="mmr_polys_transform", tag="b17x_polys_transform", lo=1, hi=2000, cargs=(), chk_kw=None):
        """The largest size N for which the C (built with the small limit `key`) still takes the call is found by bisection; the original is then given an
        instruction limit between its run for N and its run for N + 1, so the C declines exactly where the original is cut. Returns N."""
        small = self.small[key]
        self.core, saved = small, self.core
        try:
            def taken(n):
                ram = build(n)
                probe = ram.copy()
                out = ctypes.c_uint32(self.KEEP)
                r = getattr(small, name)(ctypes.byref(probe.guest()), *cargs, ctypes.byref(out))
                return r != 0
            self.assertTrue(taken(lo))
            self.assertFalse(taken(hi))
            while hi - lo > 1:
                mid = (lo + hi) // 2
                if taken(mid):
                    lo = mid
                else:
                    hi = mid
            cnt = []
            run_mips(build(lo).copy(), 0x8001B6A0 if name == "mmr_polys_transform" else 0x80028C48, (), counter=cnt, limit=3000000, trap=True, v0=self.KEEP)
            old = self.LIMIT
            self.LIMIT = cnt[0] + 1
            try:
                kw = dict(chk_kw or {})
                self.assertIsNotNone(self.chk(build(lo), 0x8001B6A0, (), name, tag, cargs=cargs, out_init=self.KEEP, **kw))
                self.assertIsNone(self.chk(build(lo + 1), 0x8001B6A0, (), name, tag, cargs=cargs, out_init=self.KEEP, **kw))
            finally:
                self.LIMIT = old
            return lo
        finally:
            self.core = saved
            del self.core

    def test_polys_transform_walk_limits(self):
        """The walk limit (turns of the loops and block headers) and the undo log: the C is built with small limits (1200 turns, 300 stores); the size of a
        list of culled records at which it gives up is found by bisection and the original is cut between that size and the next, so both sides agree
        at the edge: below it the C does the call (memory, GTE and v0 as the original), above it the C leaves everything as it was."""
        rng = self.rng
        def culled(typ, n, zero):
            def build(count):
                ram = self.base.copy()
                self.polys_world(ram, nlists=1, count0=0)
                lst = self.AREA + 0x2000
                ram.wr(0x800750D4, 4, lst)
                ram.wr(0x80075070, 4, 1)
                size = self.POLY_SIZE[typ]
                ram.wr(lst, 4, (count << 16) | typ)
                self.fill(ram, lst + 4, count * size)
                if zero:
                    ram.m[(lst + 4) & 0x1FFFFF:(lst + 4 + count * size) & 0x1FFFFF] = bytes(count * size)
                ram.wr(lst + 4 + count * size, 4, 0xFFFF)
                return ram
            return build
        # turns: records of kind 0 with zero vertices (no packet, no store)
        n = self.edge_of_limit("steps", culled(0, 0, True), hi=2500, chk_kw=dict(sp=self.SP, ignore=((self.SP - 0x40, self.SP),)))
        self.assertEqual(n, 1200 - 3)                                  # one turn per record, one for the list and one for each header read (the block's and its terminator's)
        # the undo log: records of kind 4 whose vertices are all zero: the culled branch still stores one SXY word in its delay slot
        n = self.edge_of_limit("log", culled(4, 0, True), hi=2500, chk_kw=dict(sp=self.SP, ignore=((self.SP - 0x40, self.SP),)))
        self.assertGreater(n, 100)
        # a record kind that passes: packets with many stores (the log runs out sooner)
        def visible(count):
            ram = culled(0, count, False)(count)
            lst = self.AREA + 0x2000
            for r in range(count):
                p = lst + 4 + 32 * r
                ram.wr(p, 4, 0x00000000)
                ram.wr(p + 4, 4, 1000)
                ram.wr(p + 8, 4, 0x00500050)
                ram.wr(p + 12, 4, 1000)
                ram.wr(p + 16, 4, 0x00500000)
                ram.wr(p + 20, 4, 1000)
            c = ram.gx.c
            c[0], c[1], c[2], c[3], c[4] = 0x1000, 0, 0x1000, 0, 0x1000
            c[5] = c[6] = c[7] = 0
            c[24], c[25], c[26], c[27], c[28], c[29] = 160 << 16, 120 << 16, 500, 0, 0, 0x155
            for k in range(0, 0x2000, 4):
                ram.wr(self.OT_BASE + k, 4, 0)
            ram.wr(0x80068AFC, 4, self.OUT_BASE)
            return ram
        n = self.edge_of_limit("log", visible, hi=2500, chk_kw=dict(sp=self.SP, ignore=((self.SP - 0x40, self.SP),)))
        self.assertGreater(n, 20)

    def test_polys_transform_widescreen_reads(self):
        """Why the cull engagement has to decline: the generated code reads the SXY words at the sites of game.toml through the runtime's sxy_read
        helper while the cull is engaged. The helper, written here from its specification (identity at margin 0; an X in [-m, 0) reads as 0, an X in
        [w, w + m) as w - 1, the Y half untouched; w = clip_edge_width = 512), is applied to the original's mfc2 of SXY0..2 at the sites; with the
        margin 0 nothing changes, with a margin the walk differs on some inputs (so a C that ignored the cull would not match the generated code),
        and the sites are exactly the mfc2 of SXY0..2 of the function (every one of them listed in game.toml)."""
        import re
        with open(os.path.join(REPO, "game.toml")) as fh:
            toml = fh.read()
        body = toml[toml.index("sxy_read_sites"):]
        sites = {int(x, 16) for x in re.findall(r'"(0x[0-9A-Fa-f]+)"', body[:body.index("]")])}
        # every mfc2 $12..$14 (SXY0..2) of the function is a listed site, and no other listed site lies inside it
        reach = self.polys_reach(self.base)
        mfc = set()
        for a in reach:
            x = self.base.rd(a, 4)
            if x >> 26 == 0x12 and (x >> 21) & 31 == 0 and 12 <= (x >> 11) & 31 <= 14:
                mfc.add(a)
        inside = {s for s in sites if 0x8001B6A0 <= s < 0x8001C330}
        self.assertEqual(mfc, inside)
        self.assertGreater(len(mfc), 25)

        def helper(margin):
            def hook(pc, rd, v):
                if margin <= 0 or pc not in sites or not 12 <= rd <= 15:
                    return v
                x = _h16(v & 0xFFFF)
                if -margin <= x < 0:
                    x = 0
                elif 512 <= x < 512 + margin:
                    x = 511
                else:
                    return v
                return (v & 0xFFFF0000) | (x & 0xFFFF)
            return hook
        rng = self.rng
        differs = 0
        for k in range(300):
            ram = self.base.copy()
            self.polys_world(ram, nlists=1, count_max=6)
            ram.gx.c[24] = rng.choice([160 << 16, 0, 400 << 16, (-100 & 0xFFFF) << 16])
            a = ram.copy()
            b = ram.copy()
            c0 = ram.copy()
            run_mips(a, 0x8001B6A0, (), limit=300000, trap=True, v0=self.KEEP)
            run_mips(c0, 0x8001B6A0, (), limit=300000, trap=True, v0=self.KEEP, mfc2_hook=helper(0))
            self.assertEqual((a.m, a.gx.d, a.gx.c), (c0.m, c0.gx.d, c0.gx.c))        # margin 0: the identity
            run_mips(b, 0x8001B6A0, (), limit=300000, trap=True, v0=self.KEEP, mfc2_hook=helper(85))
            if b.m != a.m:
                differs += 1
        self.assertGreater(differs, 3)
        # a triangle that faces the screen with all three vertices in the revealed band right of the 4:3 edge (X 550 .. 570): the generated code with
        # the cull engaged does not reject it (the helper reads 511 where the mask test sees bit 9), the original without the helper does
        for k in range(60):
            ram = self.base.copy()
            self.polys_world(ram, nlists=1, count_max=1, count0=0, types=[0])
            lst = ram.rd(0x800750D4, 4)
            ram.wr(lst, 4, (1 << 16) | 0)
            jx, jy = rng.randrange(-3, 4), rng.randrange(-3, 4)
            for v, (x, y) in enumerate(((0, 0), (20, 20), (0, 20))):
                ram.wr(lst + 4 + 8 * v, 4, ((x + jx) & 0xFFFF) | (((y + jy) & 0xFFFF) << 16))
                ram.wr(lst + 4 + 8 * v + 4, 4, 1000)
            ram.wr(lst + 4 + 0x14, 4, 1000)
            ram.wr(lst + 4 + 32, 4, 0xFFFF)
            c = ram.gx.c
            c[0], c[1], c[2], c[3], c[4] = 0x1000, 0, 0x1000, 0, 0x1000
            c[5] = c[6] = c[7] = 0
            c[24], c[25], c[26], c[27], c[28], c[29] = 550 << 16, 120 << 16, 1000, 0, 0, 0x155
            a, b = ram.copy(), ram.copy()
            run_mips(a, 0x8001B6A0, (), limit=300000, trap=True, v0=self.KEEP)
            run_mips(b, 0x8001B6A0, (), limit=300000, trap=True, v0=self.KEEP, mfc2_hook=helper(85))
            self.assertNotEqual(a.m, b.m)

    def test_circuit_flush(self):
        """CameraMatrixSet(0) then PolysTransform: v0 is PolysTransform's, which starts from CameraMatrixSet's; the declines undo the camera matrix."""
        self.LIMIT = 300000
        rng = self.rng
        seen = set()
        for k in range(900):
            ram = self.base.copy()
            sp = self.sp_choice()
            self.polys_world(ram, nlists=rng.choice([0, 1, 1, 2]), count_max=5)
            if rng.random() < 0.5:                                      # the camera matrix and its scale vector
                for off in range(0, 20, 4):
                    ram.wr(0x800702A0 + off, 4, rng.choice([0x1000, 0, rng.getrandbits(32), 0x10000000]))
                for off in range(0, 12, 4):
                    ram.wr(0x80064C5C + off, 4, rng.choice([0x1000, 0x800, 0x2000, rng.getrandbits(16), 0x1000]))
            if rng.random() < 0.15:
                ram.pgxp = True
            elif rng.random() < 0.1:
                ram.ws = True
            elif rng.random() < 0.2 and ram.rd(0x80075070, 4) > 0:             # a block of an unknown type after the good ones: a decline after PolysTransform has started
                p = ram.rd(0x800750D4, 4)
                while ram.rd(p, 4) & 0xFFFF != 0xFFFF:
                    p += 4 + max(ram.rd(p, 4) >> 16, 1) * self.POLY_SIZE[ram.rd(p, 4) & 0xFFFF]
                ram.wr(p, 4, (2 << 16) | rng.choice([32, 36, 60]))
                ram.wr(0x80068B00, 4, 0)
            kw = dict(sp=sp, ignore=((sp - 0x80, sp),), regs=self.polys_regs(), out_init=self.KEEP, spy=True)
            r = self.chk(ram, 0x80028C48, (), "mmr_circuit_flush", "b17_circuit_flush", cargs=(sp,), **kw)
            seen.add((r is None, ram.pgxp, ram.ws))
        self.assertTrue({(False, False, False), (True, True, False), (True, False, True)} <= seen, seen)
        self.assert_all_executed("b17_circuit_flush", 0x80028C48)

    # ---- the GTE model ----

    def test_gte_model_runtime_batch17(self):
        """The model against the REAL gte.cpp for what batch 17 issues that earlier batches did not: NCLIP and AVSZ4 (and AVSZ3 / RTPS / RTPT again in
        the order PolysTransform issues them), mfc2 of MAC0 / OTZ / SXY0..2 and swc2 of SXY0..2. All 64 words and the values read, on states with edge
        values; the flag bits NCLIP and AVSZ4 can raise (15, 16, 18 and 31) are raised by some case."""
        lib = self.real_gte
        if lib is None:
            self.skipTest("no C++ compiler, or gte.cpp did not build")
        rng = self.rng
        bad = []
        flags = 0
        for n in range(30000):
            g = Gte()
            self.noise_gte(g)
            if n % 3 == 0:                                                # small values: no overflow
                for k in range(3):
                    g.d[12 + k] = (rng.randrange(-600, 600) & 0xFFFF) | ((rng.randrange(-600, 600) & 0xFFFF) << 16)
                for k in range(4):
                    g.d[16 + k] = rng.randrange(0, 0x4000)
                g.c[29] = rng.randrange(0, 0x600)
                g.c[30] = rng.randrange(0, 0x300)
            ops = [('cop2', 0x1400006), ('mfc2d', 24), ('swc2', 12), ('swc2', 13), ('swc2', 14), ('mfc2d', 12), ('mfc2d', 13), ('mfc2d', 14)]
            ops += [('cop2', rng.choice([0x158002D, 0x168002E, 0x168002E, 0x158002D])), ('mfc2h', 7), ('mfc2d', 24), ('cop2', 0x1400006), ('mfc2d', 24)]
            ops += [('cop2', 0x168002E), ('mfc2h', 7), ('mfc2d', 24)]
            want = run_real_gte(lib, g, ops)
            have = model_run(g.copy(), ops)
            if (want[0], want[1], want[2]) != (have[0], have[1], have[2]):
                bad.append(n)
            else:
                flags |= want[1][31]
        self.assertEqual(bad[:5], [])
        for bit in (15, 16, 18, 31):
            self.assertTrue(flags >> bit & 1, "no case raised flag bit %d" % bit)

    def test_gte_model_nclip_avsz4_formula(self):
        """NCLIP and AVSZ4 of the model against their closed forms: NCLIP is the signed area of the SXY triangle (twice, the sign of a winding), AVSZ4 is
        ZSF4 * (SZ0 + SZ1 + SZ2 + SZ3) with OTZ its 12-bit shift clamped, FLAG bits 16 / 15 for the MAC0 overflow."""
        g = Gte()
        pts = [(0, 0), (100, 0), (0, 100)]
        for k, (x, y) in enumerate(pts):
            g.d[12 + k] = (x & 0xFFFF) | ((y & 0xFFFF) << 16)
        g.cop2(0x1400006)
        self.assertEqual(g.d[24], 10000)                                # (100, 0) (0, 100): + 100 * 100
        g.d[13], g.d[14] = g.d[14], g.d[13]
        g.cop2(0x1400006)
        self.assertEqual(g.d[24], (-10000) & 0xFFFFFFFF)
        g = Gte()
        g.d[12] = g.d[13] = g.d[14] = 0
        g.cop2(0x1400006)
        self.assertEqual((g.d[24], g.c[31]), (0, 0))
        g = Gte()
        g.d[12] = 0x7FFF | (0x7FFF << 16)
        g.d[13] = 0x8000 | (0x8000 << 16)
        g.d[14] = 0x7FFF | (0x8000 << 16)
        g.cop2(0x1400006)
        sx, sy = (0x7FFF, -0x8000, 0x7FFF), (0x7FFF, -0x8000, -0x8000)
        want = sx[0] * (sy[1] - sy[2]) + sx[1] * (sy[2] - sy[0]) + sx[2] * (sy[0] - sy[1])
        self.assertEqual(g.d[24], want & 0xFFFFFFFF)
        self.assertEqual(g.c[31], (1 << 16 | 1 << 31) if want > 0x7FFFFFFF else (1 << 15 | 1 << 31) if want < -0x80000000 else 0)
        g = Gte()
        g.c[30] = 0x155
        g.d[16], g.d[17], g.d[18], g.d[19] = 1000, 2000, 3000, 4000
        g.cop2(0x168002E)
        self.assertEqual((g.d[24], g.d[7], g.c[31]), (0x155 * 10000, (0x155 * 10000) >> 12, 0))
        g.c[30] = 0x7FFF
        g.d[16], g.d[17], g.d[18], g.d[19] = 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF
        g.cop2(0x168002E)
        self.assertEqual(g.d[24], (0x7FFF * 0x3FFFC) & 0xFFFFFFFF)
        self.assertEqual(g.c[31], 1 << 16 | 1 << 18 | 1 << 31)
        self.assertEqual(g.d[7], 0xFFFF)

    def test_zz_credits(self):
        """Mean instruction count of each original over the cases above (the `credit` of the table; the walk-limit edge cases have their own tags
        `b17x_` and are left out): printed, and sane."""
        import json
        credits = {}
        for tag, counts in sorted(self.icounts.items()):
            if tag.startswith("b17_"):
                mean = sum(counts) / len(counts)
                self.assertGreater(mean, 0)
                credits[tag[4:]] = round(mean)
                print("CREDIT %s %d (%d cases)" % (tag, round(mean), len(counts)))
        for tag, (declined, taken) in sorted(self.outcomes.items()):
            if tag.startswith("b17_"):
                print("OUTCOME %s declined %d taken %d" % (tag, declined, taken))
        if os.environ.get("MMR_CREDITS_OUT"):
            with open(os.environ["MMR_CREDITS_OUT"], "w") as fh:
                json.dump(credits, fh)


BATCH1818A_INT = ('mmr_matrix_mul2', 'mmr_matrix_mul3', 'mmr_matrix_scale_uniform', 'mmr_arc_cos', 'mmr_vec_div_xy', 'mmr_gte_set_rotation',
                  'mmr_gte_set_translation')
BATCH1818A_U32 = ('mmr_fix_sqrt',)


@unittest.skipUnless(CC, "no C compiler")
@unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
class DecompBatch1818a(_OriginalVsC, unittest.TestCase):
    """Batch 18, group 18a: MatrixMul2 / MatrixMul3 (the other two matrix products), MatrixScaleUniform, FixSqrt, ArcCos, VecDivXY and the two
    GTE setters GteSetRotation / GteSetTranslation. The same comparison as batches 13 to 17 (`chk`: v0, every byte of RAM and all 64 GTE words
    against the original instructions, callees included, with the dead stack words of the original left out), the same checks of the declines
    (the original traps or divides by zero, or the PGXP engine is on) and a closed form of the products that does not use the interpreter."""

    c = DecompBatch5.c
    fill = DecompBatch8.fill
    noise = DecompBatch11.noise
    r16 = DecompBatch11.r16
    v32 = DecompBatch11.v32
    chk = DecompBatch13.chk
    rnd = DecompBatch13.rnd
    mat_world = DecompBatch12.mat_world
    out_choice = DecompBatch12.out_choice
    AREA = 0x80140000
    LIMIT = 20000
    KEEP = 0xCAFE0001
    SP = 0x801F0000
    H16 = DecompBatch11.H16
    RAM_END = Ram.SIZE
    outcomes = {}                                       # tag -> [calls the C declined, calls it took]
    FRAME = ((0x801EFFE0, 0x801F0000),)                 # the dead words below sp that MatrixScaleUniform builds its diagonal matrix in

    @classmethod
    def setUpClass(cls):
        super().setUpClass()
        for name in BATCH1818A_INT:
            getattr(cls.core, name).restype = ctypes.c_int
        for name in BATCH1818A_U32:
            getattr(cls.core, name).restype = ctypes.c_uint32

    def world(self, n=0x400):
        ram = self.base.copy()
        self.noise(ram)
        self.fill(ram, self.AREA, n)
        return ram

    def halves(self, ram, m):
        return [_h16(ram.rd(m + 2 * i, 2)) for i in range(9)]

    # ---- MatrixMul2, MatrixMul3 ----

    def test_matrix_mul2(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(5000):
            ram = self.world()
            a = A + 0x100 + 4 * rng.randrange(0, 6)
            b = rng.choice([A + 0x200 + 4 * rng.randrange(0, 6), a + 4 * rng.randrange(-4, 8)])
            small = rng.random() < 0.4
            self.mat_world(ram, a, small)
            if b != a:
                self.mat_world(ram, b, small and rng.random() < 0.7)
            if rng.random() < 0.4:                       # the back colour halves live in the EXE's text image: other values must come through as read
                for i in range(3):
                    ram.wr(0x80019E54 + 2 * i, 2, rng.choice([0, 0x8000, 0xFFFF, 0x7FFF, 0x0800, rng.getrandbits(16)]))
            ram.pgxp = rng.random() < 0.04
            got = self.chk(ram, 0x8001A11C, (a, b), 'mmr_matrix_mul2', "b18a_matrix_mul2")
            seen.add(got is not None)
            if got is not None:
                self.assertEqual(got, _h16(ram.rd(b + 16, 2)) & 0xFFFFFFFF)
        self.assertEqual(seen, {True, False})
        self.assert_all_executed("b18a_matrix_mul2", 0x8001A11C)

    def test_matrix_mul3(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(5000):
            ram = self.world()
            a = A + 0x100 + 4 * rng.randrange(0, 6)
            b = A + 0x200 + 4 * rng.randrange(0, 6)
            small = rng.random() < 0.4
            self.mat_world(ram, a, small)
            self.mat_world(ram, b, small and rng.random() < 0.7)
            out = self.out_choice(a, b, A + 0x300 + 4 * rng.randrange(0, 4))
            if rng.random() < 0.15:
                b = a
            ram.pgxp = rng.random() < 0.04
            got = self.chk(ram, 0x8001A248, (out, a, b), 'mmr_matrix_mul3', "b18a_matrix_mul3")
            seen.add(got is not None)
            if got is not None:
                self.assertEqual(got, 0)
        self.assertEqual(seen, {True, False})
        self.assert_all_executed("b18a_matrix_mul3", 0x8001A248)

    def test_matrix_mul_formula(self):
        """MatrixMul2 / MatrixMul3 against the closed form (independent of the GTE model and the interpreter): the product a x b with
        every entry (sum >> 12), for matrices whose sums stay in range; MatrixMul2 leaves it in ctrl 8..12 and reloads the back colour
        from the three halves at 0x80019E54, MatrixMul3 stores it row-major at out."""
        rng = self.rng
        A = self.AREA
        checked = 0
        bk = [_h16(self.base.rd(0x80019E54 + 2 * i, 2)) for i in range(3)]
        for k in range(1500):
            ram = self.world()
            a, b, out = A + 0x100, A + 0x200, A + 0x300
            ma = [rng.randrange(-4096, 4097) for _ in range(9)]
            mb = [rng.randrange(-4096, 4097) for _ in range(9)]
            for i in range(9):
                ram.wr(a + 2 * i, 2, ma[i] & 0xFFFF)
                ram.wr(b + 2 * i, 2, mb[i] & 0xFFFF)
            want = [sum(ma[3 * r + i] * mb[3 * i + c] for i in range(3)) >> 12 for r in range(3) for c in range(3)]
            self.assertTrue(all(-0x8000 <= v < 0x8000 for v in want))
            r3 = ram.copy()
            v0 = ctypes.c_uint32(7)
            self.assertEqual(self.c('mmr_matrix_mul3')(ctypes.byref(r3.guest()), out, a, b, ctypes.byref(v0)), 1)
            self.assertEqual(self.halves(r3, out), want, (ma, mb))
            self.assertEqual(v0.value, 0)
            r2 = ram.copy()
            self.assertEqual(self.c('mmr_matrix_mul2')(ctypes.byref(r2.guest()), a, b, ctypes.byref(v0)), 1)
            words = r2.gx.c[8:13]
            have = [_h16(words[0]), _h16(words[0] >> 16), _h16(words[1]), _h16(words[1] >> 16), _h16(words[2]), _h16(words[2] >> 16),
                    _h16(words[3]), _h16(words[3] >> 16), _h16(words[4])]
            self.assertEqual(have, want, (ma, mb))
            self.assertEqual([_h16(r2.gx.c[13 + i]) for i in range(3)], bk)
            self.assertEqual(v0.value, mb[8] & 0xFFFFFFFF)
            checked += 1
        self.assertEqual(checked, 1500)

    # ---- MatrixScaleUniform ----

    def test_matrix_scale_uniform(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(5000):
            ram = self.world()
            m = A + 0x100 + 4 * rng.randrange(0, 6)
            self.mat_world(ram, m, rng.random() < 0.4)
            s = rng.choice([0, 4096, 3686, 2048, 0x10000, 0x18000, 0xFFFF8000, 0x8000, 0x7FFF, 0xFFFF, 1, 0xFFFFFFFF, rng.getrandbits(32),
                            rng.getrandbits(16), self.v32()])
            out = self.out_choice(m, m, A + 0x300 + 4 * rng.randrange(0, 4))
            if rng.random() < 0.3:
                out = m
            ram.pgxp = rng.random() < 0.04
            got = self.chk(ram, 0x8001A9E8, (out, m, s), 'mmr_matrix_scale_uniform', "b18a_matrix_scale_uniform", ignore=self.FRAME)
            seen.add(got is not None)
            if got is not None:
                self.assertEqual(got, out + 20)
        self.assertEqual(seen, {True, False})
        self.assert_all_executed("b18a_matrix_scale_uniform", 0x8001A9E8)

    def test_matrix_scale_uniform_formula(self):
        """The in-place scale of TrackselCircuitOutlineDraw (s = 3686 = 0.9): rotation entries x s >> 12 (rounded down), translation
        x s >> 12 (the three words are turned by the same diagonal matrix, split as MatrixApply does)."""
        rng = self.rng
        A = self.AREA
        for k in range(1500):
            ram = self.world()
            m = A + 0x100
            mm = [rng.randrange(-4096, 4097) for _ in range(9)]
            for i in range(9):
                ram.wr(m + 2 * i, 2, mm[i] & 0xFFFF)
            tr = [rng.randrange(-100000, 100000) for _ in range(3)]
            for i in range(3):
                ram.wr(m + 20 + 4 * i, 4, tr[i] & 0xFFFFFFFF)
            s = rng.choice([3686, 4096, 2048, rng.randrange(0, 8192)])
            g = ram.guest()
            v0 = ctypes.c_uint32(0)
            self.assertEqual(self.c('mmr_matrix_scale_uniform')(ctypes.byref(g), m, m, s, ctypes.byref(v0)), 1)
            self.assertEqual(v0.value, m + 20)
            self.assertEqual(self.halves(ram, m), [(s * x) >> 12 for x in mm], (mm, s))
            self.assertEqual([s32(ram.rd(m + 20 + 4 * i, 4)) for i in range(3)], [(s * t) >> 12 for t in tr], (tr, s))

    # ---- FixSqrt ----

    def sqrt_values(self, n):
        rng = self.rng
        v = [0, 1, 2, 3, 0xFFFFFFFF, 0xFFFFFFFE, 0x7FFFFFFF, 0x80000000, 0x80000001, 4096, 65536, 0x1000000, 0xFFFFF000, 0x3FFFFFFF, 0xC0000000]
        for b in range(32):
            for d in (-1, 0, 1):
                v.append(((1 << b) + d) & 0xFFFFFFFF)
                v.append((-(1 << b) + d) & 0xFFFFFFFF)
        v += [rng.getrandbits(rng.randrange(1, 33)) for _ in range(n)]
        v += [(-rng.getrandbits(rng.randrange(1, 32))) & 0xFFFFFFFF for _ in range(n // 2)]
        return v

    def test_fix_sqrt(self):
        for a in self.sqrt_values(3000):
            ram = self.world(0x40)
            self.chk(ram, 0x8001A0A8, (a,), 'mmr_fix_sqrt', "b18a_fix_sqrt", mode="u32")
        self.assert_all_executed("b18a_fix_sqrt", 0x8001A0A8)
        # LZCS = the argument, LZCR = its leading sign-bit count, both really written (not equal because both stay put)
        for a, lz in ((0x12345, gte_lzcr(0x12345)), (0, 32), (0xFFFFFFFF, 32), (0x80000000, 1)):
            ram = self.base.copy()
            run_mips(ram, 0x8001A0A8, (a,))
            self.assertEqual(ram.gte, [a, lz])
            ram = self.base.copy()
            self.c('mmr_fix_sqrt')(ctypes.byref(ram.guest()), a)
            self.assertEqual(ram.gte, [a, lz])

    def test_fix_sqrt_values(self):
        """Independent of the interpreter: 4.12 square root of x * 4096 (the symbol note), and the same function as Sqrt."""
        rng = self.rng
        for a, want in ((4096, 4096), (65536, 16384), (0, 0), (1, 64), (0x1000000, 0x40000)):
            ram = self.base.copy()
            self.assertEqual(self.c('mmr_fix_sqrt')(ctypes.byref(ram.guest()), a), want, a)
        for a in self.sqrt_values(500):
            r1, r2 = self.base.copy(), self.base.copy()
            g1, g2 = r1.guest(), r2.guest()
            self.assertEqual(self.c('mmr_fix_sqrt')(ctypes.byref(g1), a), self.c('mmr_sqrt')(ctypes.byref(g2), a))
            self.assertEqual(r1.gte, r2.gte)
            if a < 0x7FFFFFFF and a > 4:
                v = self.c('mmr_fix_sqrt')(ctypes.byref(r1.guest()), a)
                self.assertLessEqual(abs(v - (a * 4096) ** 0.5 // 1), max(2.0, v * 0.01), a)

    # ---- ArcCos ----

    def test_arc_cos(self):
        rng = self.rng
        values = list(range(-4200, 4200)) + [0x7FFFFFFF, 0x7FFFF000, 0x80000001, 0xFFFFF000, 0x1000, 0x1001, 4096, -4096, -4097, 0x80000000, 0x80000000]
        values += [rng.getrandbits(32) for _ in range(2000)]
        declined = taken = 0
        for s in values:
            ram = self.world(0x40)
            ram.pgxp = rng.random() < 0.05
            v = self.chk(ram, 0x80019E00, (s & 0xFFFFFFFF,), 'mmr_arc_cos', "b18a_arc_cos")
            if v is None:
                declined += 1
            else:
                taken += 1
                self.assertLess(v, 0x1000)
        self.assertGreaterEqual(declined, 2)
        self.assertGreater(taken, 8000)
        self.assert_all_executed("b18a_arc_cos", 0x80019E00)
        for s, want in ((4096, 0), (0, 0xC00), (0xFFFFF000, 0x800), (1, None)):
            ram = self.base.copy()
            out = ctypes.c_uint32(0)
            self.assertEqual(self.c('mmr_arc_cos')(ctypes.byref(ram.guest()), s, ctypes.byref(out)), 1)
            if want is not None:
                self.assertEqual(out.value, want, s)
        ram = self.base.copy()                                            # ArcSin's `sub t0,zero,t0` overflows: declined, nothing written
        out = ctypes.c_uint32(0xDEAD)
        self.assertEqual(self.c('mmr_arc_cos')(ctypes.byref(ram.guest()), 0x80000000, ctypes.byref(out)), 0)
        self.assertEqual((ram.m == self.base.m, out.value), (True, 0xDEAD))

    # ---- VecDivXY ----

    def test_vec_div_xy(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(6000):
            ram = self.world()
            v = A + 0x40 + 4 * rng.randrange(0, 8)
            for i in range(3):
                ram.wr(v + 4 * i, 4, self.rnd())
            out = rng.choice([A + 0x100 + 4 * rng.randrange(0, 4), v, v + 4, v - 4, v + 8])
            d = rng.choice([0, 1, 0xFFFFFFFF, 0x1000, 0xFFFFF000, 0x7FFFFFFF, 0x80000000, 0x1000000, 0x1000001, 2, 3, 0xFFFFFFFE, rng.getrandbits(12),
                            rng.getrandbits(32), rng.getrandbits(20), (-rng.getrandbits(20)) & 0xFFFFFFFF, rng.getrandbits(8) + 1])
            got = self.chk(ram, 0x8001A508, (out, v, d), 'mmr_vec_div_xy', "b18a_vec_div_xy")
            seen.add(got is not None)
            if got is not None:
                q = int(0x1000000 / s32(d)) if s32(d) else 0
                self.assertEqual(got, q & 0xFFFFFFFF)
        self.assertEqual(seen, {True, False})
        self.assert_all_executed("b18a_vec_div_xy", 0x8001A508)

    def test_vec_div_xy_formula(self):
        """out.xy = v.xy * (0x01000000 / d) >> 12 (the quotient truncated towards zero, the 64-bit product shifted), z untouched."""
        rng = self.rng
        A = self.AREA
        for k in range(2000):
            ram = self.world()
            v, out = A + 0x40, A + 0x100
            x, y = rng.randrange(-1 << 31, 1 << 31), rng.randrange(-100000, 100000)
            ram.wr(v, 4, x & 0xFFFFFFFF)
            ram.wr(v + 4, 4, y & 0xFFFFFFFF)
            d = rng.choice([rng.randrange(1, 1 << 20), -rng.randrange(1, 1 << 20), 4096, 1])
            q = int(0x1000000 / d)
            z = ram.rd(out + 8, 4)
            res = ctypes.c_uint32(0)
            self.assertEqual(self.c('mmr_vec_div_xy')(ctypes.byref(ram.guest()), out, v, d & 0xFFFFFFFF, ctypes.byref(res)), 1)
            self.assertEqual(res.value, q & 0xFFFFFFFF)
            self.assertEqual(ram.rd(out, 4), ((x * q) >> 12) & 0xFFFFFFFF)
            self.assertEqual(ram.rd(out + 4, 4), ((y * q) >> 12) & 0xFFFFFFFF)
            self.assertEqual(ram.rd(out + 8, 4), z)

    # ---- GteSetRotation, GteSetTranslation ----

    def test_gte_set_rotation(self):
        rng = self.rng
        A = self.AREA
        for k in range(3000):
            ram = self.world()
            m = A + 0x40 + 4 * rng.randrange(0, 6)
            self.mat_world(ram, m, rng.random() < 0.3)
            ram.pgxp = rng.random() < 0.05
            args = (self.rnd(), self.rnd(), m)
            got = self.chk(ram, 0x8001A924, args, 'mmr_gte_set_rotation', "b18a_gte_set_rotation", mode="nov0", cargs=(m,))
            self.assertEqual(got is None, ram.pgxp)
        self.assert_all_executed("b18a_gte_set_rotation", 0x8001A924)
        ram = self.base.copy()                                            # the words land in ctrl 0..4 (the half at +16 sign-extended)
        for i, h in enumerate((1, 2, 3, 4, 5, 6, 7, 8, 0x8009)):
            ram.wr(self.AREA + 2 * i, 2, h)
        self.assertEqual(self.c('mmr_gte_set_rotation')(ctypes.byref(ram.guest()), self.AREA), 1)
        self.assertEqual(list(ram.gx.c[0:5]), [0x20001, 0x40003, 0x60005, 0x80007, 0xFFFF8009])

    def test_gte_set_translation(self):
        rng = self.rng
        for k in range(3000):
            ram = self.world(0x40)
            ram.pgxp = rng.random() < 0.05
            args = (self.rnd(), self.rnd(), self.rnd())
            got = self.chk(ram, 0x8001A950, args, 'mmr_gte_set_translation', "b18a_gte_set_translation", mode="nov0")
            self.assertEqual(got is None, ram.pgxp)
        self.assert_all_executed("b18a_gte_set_translation", 0x8001A950)
        ram = self.base.copy()
        self.assertEqual(self.c('mmr_gte_set_translation')(ctypes.byref(ram.guest()), 0x11, 0xFFFFFFFF, 0x80000000), 1)
        self.assertEqual(list(ram.gx.c[5:8]), [0x11, 0xFFFFFFFF, 0x80000000])

    def test_gte_functions_decline_under_pgxp(self):
        """With the PGXP engine on every function that issues a GTE instruction declines and touches nothing."""
        rng = self.rng
        A = self.AREA
        for k in range(300):
            ram = self.world()
            ram.pgxp = True
            out = ctypes.c_uint32(0xDEAD)
            for name, args in (('mmr_matrix_mul2', (A + 0x100, A + 0x200, out)), ('mmr_matrix_mul3', (A + 0x300, A + 0x100, A + 0x200, out)),
                               ('mmr_matrix_scale_uniform', (A + 0x300, A + 0x100, 3686, out)),
                               ('mmr_gte_set_rotation', (A + 0x100,)), ('mmr_gte_set_translation', (1, 2, 3))):
                probe = ram.copy()
                self.assertEqual(self.c(name)(ctypes.byref(probe.guest()), *[a if isinstance(a, ctypes.c_uint32) is False else ctypes.byref(a) for a in args]), 0, name)
                self.assertEqual((probe.m == ram.m, probe.gx.d, probe.gx.c, probe.hook_calls), (True, ram.gx.d, ram.gx.c, 0), name)
            self.assertEqual(out.value, 0xDEAD)

    def test_zz_credits(self):
        """Mean instruction count of each original over the cases above (the `credit` of the table): printed, and sane."""
        import json
        credits = {}
        for tag, counts in sorted(self.icounts.items()):
            if tag.startswith("b18a_"):
                mean = sum(counts) / len(counts)
                self.assertGreater(mean, 0)
                credits[tag[5:]] = round(mean)
                print("CREDIT %s %d (%d cases)" % (tag, round(mean), len(counts)))
        for tag, (declined, taken) in sorted(self.outcomes.items()):
            print("OUTCOME %s declined %d taken %d" % (tag, declined, taken))
        if os.environ.get("MMR_CREDITS_OUT"):
            with open(os.environ["MMR_CREDITS_OUT"], "w") as fh:
                json.dump(credits, fh)


BATCH1818B_U32 = ('mmr_state10_exit', 'mmr_state12_exit', 'mmr_state14_exit', 'mmr_state50_exit', 'mmr_state51_exit', 'mmr_state52_exit')

# the six racer state exit handlers of GAME.BIN: (original address, C name, tag, kind)
BATCH1818B_FUNCS = ((0x800B7610, 'mmr_state10_exit', "b18b_state10_exit", 'clear'),
                    (0x800B2444, 'mmr_state12_exit', "b18b_state12_exit", 'anim_mode'),
                    (0x800B2524, 'mmr_state14_exit', "b18b_state14_exit", 'anim_mode'),
                    (0x800A0E1C, 'mmr_state50_exit', "b18b_state50_exit", 'anim'),
                    (0x800A0E88, 'mmr_state51_exit', "b18b_state51_exit", 'anim'),
                    (0x800A0EF4, 'mmr_state52_exit', "b18b_state52_exit", 'anim'))


@unittest.skipUnless(CC, "no C compiler")
@unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
class DecompBatch18b(_OriginalVsC, unittest.TestCase):
    """Batch 18, group 18b: the racer state exit handlers State10Exit, State12Exit, State14Exit, State50Exit, State51Exit and State52Exit of
    GAME.BIN (reached through the racer state table). The same comparison as batches 13 to 18a (`chk`: v0, every byte of RAM and all 64 GTE words
    against the original instructions, callees (AnimPlay, ClockNow, RacerSetMoveMode) included, the dead frame of the original left out) with the
    coverage check. None of the six can decline: the test shows the original never traps, breaks or fails to return on any case, and that the C
    does not either. The racer record is also laid over the animator (its flag words inside the animator's own fields, the animator pointer word
    inside the animator), because the C must keep the original's order of loads and stores."""

    c = DecompBatch5.c
    fill = DecompBatch8.fill
    noise = DecompBatch11.noise
    chk = DecompBatch13.chk
    anim_world = DecompBatch9.anim_world
    clock_world = DecompBatch9.clock_world
    AREA = 0x80140000
    RACER = 0x80150000
    TABLE = 0x800682C8
    LIMIT = 20000
    KEEP = 0xCAFE0001
    SP = 0x801F0000
    RAM_END = Ram.SIZE
    outcomes = {}                                       # tag -> [calls the C declined, calls it took]

    @classmethod
    def setUpClass(cls):
        super().setUpClass()
        for name in BATCH1818B_U32:
            getattr(cls.core, name).restype = ctypes.c_uint32

    def rnd(self):
        return DecompBatch13.rnd(self)

    def flag_word(self):
        """A flag word: random, or with the bits the handlers clear all set / all clear, bit 0 either way."""
        rng = self.rng
        w = rng.choice([rng.getrandbits(32), rng.getrandbits(32), 0xFFFFFFFF, 0, 0x01B80000, 0x01F80001, 0x01F80000, 0x00000001, 0xFFFFFFFE])
        return w

    def world(self, anim_alias=None):
        """A racer in the table slot, an animator (anim_world) it points at; `anim_alias` None picks a layout. Returns (ram, slot, racer, anim)."""
        rng = self.rng
        ram = self.base.copy()
        self.noise(ram)
        anim = self.anim_world(ram)
        self.fill(ram, self.RACER, 0x400)
        slot = rng.choice([0, 1, 2, 3, 4, 7, rng.randrange(0, 16)])
        layout = rng.choice(['sep', 'sep', 'sep', 'flag_in_anim', 'a1_alias', 'inside', 'inside', 'table', 'null']) if anim_alias is None else anim_alias
        racer = self.RACER + 4 * rng.randrange(0, 0x60)
        if layout == 'flag_in_anim':                    # the flag word +0x31C is the animator's flag word +0x38 (AnimPlay rewrites it)
            racer = anim + 0x38 - 0x31C
        elif layout == 'a1_alias':                      # the flag word +0x31C is the default animation word +0x44 (read after the flag store)
            racer = anim + 0x44 - 0x31C
        elif layout == 'inside':                        # the animator is somewhere in the racer record, or its fields next to it
            racer = anim + 4 * rng.randrange(-0x100, 0x12)
        elif layout == 'table':
            racer = self.TABLE - 0x31C + 4 * rng.randrange(0, 8)
        elif layout == 'null':
            racer = 0
        ram.wr(self.TABLE + 4 * slot, 4, racer)
        if layout in ('sep', 'flag_in_anim', 'a1_alias') and rng.random() < 0.3:
            ram.wr(racer + 0x2E4, 4, rng.choice([anim, anim, self.AREA + 0x100 * rng.randrange(0, 4)]))
        else:
            ram.wr(racer + 0x2E4, 4, anim)
        if layout != 'table':
            ram.wr(racer + 0x31C, 4, self.flag_word())
            ram.wr(racer + 0x320, 4, self.flag_word())
        if rng.random() < 0.15:                         # the animator pointer is another animator: the default animation word is a pointer target
            ram.wr(racer + 0x2E4, 4, self.AREA + 0x100 * rng.randrange(0, 4))
        ram.wr(racer + 0x134, 4, rng.getrandbits(32))
        ram.wr(racer + 0x368, 2, rng.getrandbits(16))
        return ram, slot, racer, anim

    def run_exit(self, entry, name, tag, kind, n):
        rng = self.rng
        seen = set()
        for k in range(n):
            ram, slot, racer, anim = self.world()
            ctx = rng.choice([0, self.AREA + 4 * rng.randrange(0, 40), rng.getrandbits(32)])
            sp = rng.choice([self.SP, self.SP, 0x801C0000 + 8 * rng.randrange(0, 40)])
            v = self.chk(ram, entry, (ctx, slot), name, tag, mode="u32", cargs=(slot,), sp=sp, ignore=((sp - 0x100, sp),))
            self.assertIsNotNone(v, "%s cannot decline" % tag)
            seen.add(v if kind != 'clear' else 0)
        self.assert_all_executed(tag, entry)
        return seen

    def test_state10_exit(self):
        self.run_exit(0x800B7610, 'mmr_state10_exit', "b18b_state10_exit", 'clear', 3000)

    def test_state12_exit(self):
        seen = self.run_exit(0x800B2444, 'mmr_state12_exit', "b18b_state12_exit", 'anim_mode', 4000)
        self.assertEqual(seen, {0, 4096})

    def test_state14_exit(self):
        seen = self.run_exit(0x800B2524, 'mmr_state14_exit', "b18b_state14_exit", 'anim_mode', 4000)
        self.assertEqual(seen, {0, 4096})

    def test_state50_52_exit(self):
        for entry, name, tag, kind in BATCH1818B_FUNCS[3:]:
            seen = self.run_exit(entry, name, tag, kind, 3000)
            self.assertEqual(seen, {0, 1})

    def test_no_decline(self):
        """The six C functions never decline: they return the original's v0 on every layout, including the racer slot holding null and a racer
        record laid over the racer table itself (the checks above use the same worlds; here the layouts are forced, 300 cases each)."""
        for layout in ('sep', 'flag_in_anim', 'a1_alias', 'inside', 'table', 'null'):
            for entry, name, tag, kind in BATCH1818B_FUNCS:
                for k in range(300):
                    ram, slot, racer, anim = self.world(layout)
                    sp = self.SP
                    v = self.chk(ram, entry, (self.rnd(), slot), name, tag + "_layout", mode="u32", cargs=(slot,), sp=sp, ignore=((sp - 0x100, sp),))
                    self.assertIsNotNone(v)

    def test_slot_of_the_table(self):
        """The racer is table[slot] with the slot scaled by 4 (sll a1, a1, 2): two slots with two racers keep the exits apart."""
        rng = self.rng
        for entry, name, tag, kind in BATCH1818B_FUNCS:
            for k in range(200):
                ram, slot, racer, anim = self.world('sep')
                other = (slot + 1) & 15
                ram.wr(self.TABLE + 4 * other, 4, self.RACER + 0x200)
                ram.wr(self.RACER + 0x200 + 0x2E4, 4, anim)
                ram.wr(self.RACER + 0x200 + 0x31C, 4, 0xFFFFFFFF)
                self.chk(ram, entry, (0, slot), name, tag + "_slot", mode="u32", cargs=(slot,), sp=self.SP, ignore=((self.SP - 0x100, self.SP),))

    def test_state50_51_52_identical(self):
        """The three AnimPlay exits are the same code: the same world gives the same result and the same memory."""
        rng = self.rng
        for k in range(300):
            ram, slot, racer, anim = self.world()
            outs = []
            for name in ('mmr_state50_exit', 'mmr_state51_exit', 'mmr_state52_exit'):
                r = ram.copy()
                v = self.c(name)(ctypes.byref(r.guest()), slot)
                outs.append((v, bytes(r.m)))
            self.assertEqual(outs[0], outs[1])
            self.assertEqual(outs[0], outs[2])

    def test_original_words_equal(self):
        """The three original exits and the guard words: 0x800A0E1C / E88 / EF4 are the same instructions at different addresses (position independent, the jal
        target is absolute), which is why one C function serves the three rows."""
        gb = game_bin()
        def words(a, n):
            i = (a - 0x80084B40) // 4
            return struct.unpack_from("<%dI" % n, gb, 4 * i)
        w50, w51, w52 = words(0x800A0E1C, 27), words(0x800A0E88, 27), words(0x800A0EF4, 27)
        self.assertEqual(w50, w51)
        self.assertEqual(w50, w52)

    def test_zz_credits(self):
        """Mean instruction count of each original over the cases above (the `credit` of the table): printed, and sane."""
        import json
        credits = {}
        for tag, counts in sorted(self.icounts.items()):
            if tag.startswith("b18b_") and not tag.endswith(("_layout", "_slot")):
                mean = sum(counts) / len(counts)
                self.assertGreater(mean, 0)
                credits[tag[5:]] = round(mean)
                print("CREDIT %s %d (%d cases)" % (tag, round(mean), len(counts)))
        for tag, (declined, taken) in sorted(self.outcomes.items()):
            if tag.startswith("b18b_"):
                self.assertEqual(declined, 0, tag)
                print("OUTCOME %s declined %d taken %d" % (tag, declined, taken))
        if os.environ.get("MMR_CREDITS_OUT"):
            with open(os.environ["MMR_CREDITS_OUT"], "w") as fh:
                json.dump(credits, fh)


BATCH1818C_INT = ('mmr_camera_set_aspect',)
BATCH1818C_U32 = ('mmr_camera_screen_centre_set', 'mmr_camera_preset_move_target', 'mmr_race_framing_bounds', 'mmr_race_framing_screen_bounds')
BATCH1818C_FUNCS = ((0x800234D4, 'mmr_camera_set_aspect', "b18c_camera_set_aspect"),
                    (0x80023598, 'mmr_camera_screen_centre_set', "b18c_camera_screen_centre_set"),
                    (0x80023220, 'mmr_camera_preset_move_target', "b18c_camera_preset_move_target"),
                    (0x80096668, 'mmr_race_framing_bounds', "b18c_race_framing_bounds"),
                    (0x80096858, 'mmr_race_framing_screen_bounds', "b18c_race_framing_screen_bounds"))


@unittest.skipUnless(CC, "no C compiler")
@unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
class DecompBatch18c(_OriginalVsC, unittest.TestCase):
    """Batch 18, group 18c: the camera: CameraSetAspect, CameraScreenCentreSet and CameraPresetMoveTarget (EXE), RaceFramingBounds and
    RaceFramingScreenBounds (GAME.BIN). The same comparison as batches 13 to 18b (`chk`: v0, every byte of RAM and all 64 GTE words against the
    original instructions, callees included (FixDiv, ProjectionSetup, StateFlagsOfSlot, RacerIsRacing), the dead frame of the original left out)
    with the coverage check. Only CameraSetAspect can decline (a zero FixDiv divisor, PGXP on, a FixMul 6021 in ProjectionSetup): the original
    then really cannot run through, and the C leaves memory and the GTE as they were. mmr.widescreen patches no guest code, so the five functions
    compute the same with it on (checked: the widescreen flag changes nothing). The out pointers of the two framing walks are laid over each other
    and over the racer records, because the C must keep the original's order of loads and stores."""

    c = DecompBatch5.c
    fill = DecompBatch8.fill
    noise = DecompBatch11.noise
    v32 = DecompBatch11.v32
    chk = DecompBatch13.chk
    proj_state = DecompBatch13.proj_state
    spy_on_fixmul = DecompBatch7.spy_on_fixmul
    FIXMUL_SPY = DecompBatch7.FIXMUL_SPY
    SPY_FLAG = DecompBatch7.SPY_FLAG
    unsafe = staticmethod(DecompBatch13.unsafe)
    AREA = 0x80140000
    RACER = 0x80130000
    TABLE = 0x800682C8
    STATE_CTX = 0x800BE434
    LIMIT = 120000
    KEEP = 0xCAFE0001
    SP = 0x801F0000
    RAM_END = Ram.SIZE
    outcomes = {}                                       # tag -> [calls the C declined, calls it took]

    @classmethod
    def setUpClass(cls):
        super().setUpClass()
        for name in BATCH1818C_INT:
            getattr(cls.core, name).restype = ctypes.c_int
        for name in BATCH1818C_U32:
            getattr(cls.core, name).restype = ctypes.c_uint32

    def world(self, n=0x400):
        ram = self.base.copy()
        self.noise(ram)
        self.fill(ram, self.AREA, n)
        return ram

    def sp(self):
        return self.rng.choice([self.SP, self.SP, 0x801C0000 + 8 * self.rng.randrange(0, 40)])

    # ---- CameraSetAspect ----

    def aspect_world(self, ws=False):
        rng = self.rng
        ram = self.world(0x200)
        self.proj_state(ram)
        ram.pgxp = rng.random() < 0.04
        ram.ws = ws
        ram.wr(0x80079258, 2, rng.choice([512, 512, 512, 320, 640, 256, 0, 1, 2, 3, 0xFFFF, 0x8000, 0x7FFF, rng.getrandbits(16), rng.randrange(0, 700), -rng.randrange(0, 700) & 0xFFFF]))
        ram.wr(0x8007925A, 2, rng.choice([256, 256, 256, 240, 480, 0, 1, 2, 3, 0xFFFF, 0x8000, rng.getrandbits(16), rng.randrange(0, 500), -rng.randrange(0, 500) & 0xFFFF]))
        ram.wr(0x80076140, 2, rng.choice([0x200, 0x400, 0x100, 0x1000, 0x800, 0, 1, 0xFFFF, 6021, 0x7FFF, 0x8000, rng.getrandbits(16), 0x400, 0x400]))
        ram.wr(0x80064C5C, 4, rng.getrandbits(32))
        ram.wr(0x80064C60, 4, rng.choice([0x1000, 0x1000, 0xFFFFF000, 0, 1, 0xFFFFFFFF, 0x80000000, 0x7FFFFFFF, 6021, rng.getrandbits(32), rng.randrange(1, 0x4000), -rng.randrange(1, 0x4000) & 0xFFFFFFFF]))
        ram.wr(0x80064C64, 4, rng.choice([0x1000, 0x1000, 0x1800, 0x800, 0, 1, 0xFFFFFFFF, 6021, rng.getrandbits(32), rng.randrange(1, 0x4000)]))
        ram.wr(0x80065098, 4, rng.choice([0x1000, 0x800, 0x1800, 0xA00, 0, 1, 6021, 0xFFFFFFFF, 0x80000000, rng.getrandbits(32), rng.getrandbits(16), rng.randrange(0, 0x2000)]))
        for i in range(8):
            ram.wr(0x800650A0 + i, 1, rng.choice([0xFF, 1, 0xFF, 1, 0x80, 0x7F, 0, rng.getrandbits(8)]))
        ram.wr(0x80065A10, 4, rng.choice([0, 0x40, 0x80, 0x100, 0x1C0, rng.getrandbits(32)]))
        ram.wr(0x8006FFB0, 1, rng.getrandbits(8))
        return ram

    def aspect_args(self):
        rng = self.rng
        pick = lambda: rng.choice([0, 1, 2, 0x100, 0xFF, 0x1FF, 0xFFFFFFFF, 0x80, rng.getrandbits(32), rng.getrandbits(8), 0x100 * rng.randrange(1, 100)])
        return pick(), pick()

    def test_camera_set_aspect(self):
        rng = self.rng
        seen = set()
        for k in range(6000):
            ram = self.aspect_world()
            wide, aussie = self.aspect_args()
            sp = self.sp()
            r = self.chk(ram, 0x800234D4, (wide, aussie), 'mmr_camera_set_aspect', "b18c_camera_set_aspect", cargs=(wide, aussie), sp=sp, spy=True,
                         ignore=((sp - 0x100, sp),))
            if r is not None:
                seen.add((wide & 0xFF != 0, aussie & 0xFF != 0, r))
        self.assertTrue({(a, b, 0) for a in (False, True) for b in (False, True)} <= seen, seen)
        self.assert_all_executed("b18c_camera_set_aspect", 0x800234D4)
        taken = self.outcomes["b18c_camera_set_aspect"]
        self.assertGreater(taken[0], 200)                      # declines: PGXP, FixMul 6021, zero divisors
        self.assertGreater(taken[1], 1500)

    def test_camera_set_aspect_scale_vector(self):
        """The result written, from the arithmetic: V0 = FixDiv(w k, h m) and V1 = |V1|, both negated unless aussie, the wide flag byte stored."""
        rng = self.rng
        done = 0
        for k in range(800):
            ram = self.aspect_world()
            ram.pgxp = False
            ram.wr(0x80079258, 2, 512)
            ram.wr(0x8007925A, 2, 256)
            ram.wr(0x80076140, 2, 0x400)
            ram.wr(0x80065098, 4, 0x1000)
            ram.wr(0x80064C60, 4, rng.choice([0x1000, 0xFFFFF000, 0x1800]))
            ram.wr(0x80064C64, 4, 0x1000)
            wide, aussie = rng.choice([0, 1, 0x100, 0xFF]), rng.choice([0, 1, 0x100, 0x80])
            v1 = ram.rd(0x80064C60, 4)
            v1 = abs(v1 - (1 << 32) if v1 & 0x80000000 else v1)
            probe = ram.copy()
            out = ctypes.c_uint32(0xDEAD)
            r = self.c('mmr_camera_set_aspect')(ctypes.byref(probe.guest()), wide, aussie, ctypes.byref(out))
            if r == 0:
                continue
            done += 1
            num, den = (512 * 0x9000, 256 * 0x10000) if wide & 0xFF else (512 * 0x3000, 256 * 0x4000)
            q = (1 << 24) // den * num >> 12                 # FixDiv: a * (0x1000000 / b) >> 12
            q &= 0xFFFFFFFF
            sign = 1 if aussie & 0xFF else -1
            self.assertEqual(probe.rd(0x8006FFB0, 1), wide & 0xFF)
            self.assertEqual(probe.rd(0x80064C5C, 4), (sign * q) & 0xFFFFFFFF if q < (1 << 31) else (sign * (q - (1 << 32))) & 0xFFFFFFFF)
            self.assertEqual(probe.rd(0x80064C60, 4), (sign * v1) & 0xFFFFFFFF)
            self.assertEqual(out.value, 0)
        self.assertGreater(done, 300)

    def test_widescreen_changes_nothing(self):
        """mmr.widescreen patches no guest code: with the cull hook saying yes (ram.ws) the five functions take the same calls and give the same result as without."""
        rng = self.rng
        for k in range(500):
            ram = self.aspect_world(ws=True)
            wide, aussie = self.aspect_args()
            sp = self.sp()
            on, ref = ram.copy(), ram.copy()
            ref.ws = False
            a, b = ctypes.c_uint32(1), ctypes.c_uint32(1)
            ra = self.c('mmr_camera_set_aspect')(ctypes.byref(on.guest()), wide, aussie, ctypes.byref(a))
            rb = self.c('mmr_camera_set_aspect')(ctypes.byref(ref.guest()), wide, aussie, ctypes.byref(b))
            self.assertEqual((ra, a.value, on.m == ref.m, on.gx.d, on.gx.c), (rb, b.value, True, ref.gx.d, ref.gx.c))
            if ra:
                self.chk(ram, 0x800234D4, (wide, aussie), 'mmr_camera_set_aspect', "b18c_camera_set_aspect_ws", cargs=(wide, aussie), sp=sp, spy=True,
                         ignore=((sp - 0x100, sp),))
        for k in range(200):
            ram = self.world()
            ram.ws = True
            x, y = rng.getrandbits(32), rng.getrandbits(32)
            self.chk(ram, 0x80023598, (x, y), 'mmr_camera_screen_centre_set', "b18c_camera_screen_centre_set_ws", mode="u32", cargs=(x, y),
                     sp=self.SP, ignore=((self.SP - 0x100, self.SP),))

    # ---- CameraScreenCentreSet ----

    def test_camera_screen_centre_set(self):
        rng = self.rng
        rv = lambda: rng.choice([0, 1, 0xFFFF, 0x8000, 0x7FFF, 0x10000, 0xFFFF0000, 0x80008000, 0xFFFFFFFF, 256, 128, 0xFF80, rng.getrandbits(16),
                                 rng.getrandbits(32), rng.getrandbits(32), -rng.randrange(1, 400) & 0xFFFFFFFF])
        for k in range(1500):
            ram = self.world(0x40)
            self.fill(ram, 0x80070000, 0x300)
            self.fill(ram, 0x8006FF80, 0x80)
            x, y = rv(), rv()
            sp = self.sp()
            v = self.chk(ram, 0x80023598, (x, y), 'mmr_camera_screen_centre_set', "b18c_camera_screen_centre_set", mode="u32", cargs=(x, y), sp=sp,
                         ignore=((sp - 0x100, sp),))
            self.assertEqual(v, 0x8006FFD4)
        self.assert_all_executed("b18c_camera_screen_centre_set", 0x80023598)

    # ---- CameraPresetMoveTarget ----

    def preset_world(self):
        rng = self.rng
        ram = self.world(0x300)
        self.fill(ram, 0x80070000, 0x300)
        ram.wr(0x80065A10, 4, (rng.getrandbits(32) & ~(7 << 6)) | (rng.randrange(0, 8) << 6))
        return ram

    def test_camera_preset_move_target(self):
        rng = self.rng
        seen = set()
        for k in range(8000):
            ram = self.preset_world()
            preset = rng.choice([6, 6, 6, 0, 1, 2, 5, 7, 11, rng.randrange(0, 12), rng.randrange(-8, 30), rng.randrange(-60, 120), 0xFFFFFFFF, 0xFFFFFFFA])
            blend = rng.choice([0, 0, 300, 1, 1000, rng.getrandbits(32), rng.getrandbits(16)])
            rec = (0x800700B0 + 36 * preset) & 0xFFFFFFFF
            where = rng.choice(['area', 'area', 'area', 'rec', 'blend', 'recnear'])
            if where == 'area':
                delta = self.AREA + 4 * rng.randrange(0, 30)
            elif where == 'rec':
                delta = rec + 4 * rng.randrange(-3, 4)
            elif where == 'recnear':
                delta = rec + 36 * rng.choice([-1, 1, 2]) + 4 * rng.randrange(-2, 3)
            else:
                delta = 0x80070000 + 4 * rng.randrange(0, 20)
            for i in range(3):                                 # zero deltas keep a component unchanged, the others are small or random
                d = rng.choice([0, 0, rng.getrandbits(32), rng.randrange(-5, 5) & 0xFFFFFFFF, 1, 0xFFFFFFFF])
                if where == 'area':
                    ram.wr(delta + 4 * i, 4, d)
                if rng.random() < 0.3:
                    ram.wr(rec + 4 * i, 4, rng.choice([0, 0xFFFFFFFF, 0x7FFFFFFF, rng.getrandbits(32)]))
            sp = self.sp()
            v = self.chk(ram, 0x80023220, (preset, blend, delta), 'mmr_camera_preset_move_target', "b18c_camera_preset_move_target", mode="u32",
                         cargs=(preset, blend, delta), sp=sp, ignore=((sp - 0x100, sp),))
            seen.add(v == 0x80070000)
        self.assertEqual(seen, {True, False})
        self.assert_all_executed("b18c_camera_preset_move_target", 0x80023220)

    def test_preset_6_blend_rule(self):
        """The z blend word of preset 6 is 300 when the argument is 0 and the mode (bits 6-8 of 0x80065A10) is 2 or more; every other case writes the argument."""
        rng = self.rng
        counts = {}
        for k in range(1200):
            ram = self.preset_world()
            mode = rng.randrange(0, 8)
            ram.wr(0x80065A10, 4, (ram.rd(0x80065A10, 4) & ~(7 << 6)) | (mode << 6))
            preset = rng.choice([6, 5, 7, 6])
            blend = rng.choice([0, 0, 7, 300])
            rec = 0x800700B0 + 36 * preset
            ram.wr(rec + 8, 4, 1000)
            ram.wr(0x80070038, 4, 0x55555555)
            delta = self.AREA
            ram.wr(delta + 8, 4, 5)
            probe = ram.copy()
            self.c('mmr_camera_preset_move_target')(ctypes.byref(probe.guest()), preset, blend, delta)
            want = 300 if (preset == 6 and blend == 0 and mode >= 2) else blend
            self.assertEqual(probe.rd(0x80070038, 4), want, (preset, blend, mode))
            self.assertEqual(probe.rd(rec + 8, 4), 1005)
            counts[(preset == 6 and blend == 0, mode >= 2)] = counts.get((preset == 6 and blend == 0, mode >= 2), 0) + 1
            self.chk(ram, 0x80023220, (preset, blend, delta), 'mmr_camera_preset_move_target', "b18c_camera_preset_move_target_6", mode="u32",
                     cargs=(preset, blend, delta), sp=self.SP, ignore=((self.SP - 0x100, self.SP),))
        self.assertEqual(set(counts), {(False, False), (False, True), (True, False), (True, True)})

    def test_camera_preset_move_target_record_over_blend(self):
        """A record laid over the blend slots (preset values that wrap: 36 * preset + 0x800700B0 + 4 j = a blend word): the blend word is stored before
        the target word of its component, so the target word wins, and the later comparisons re-read what was written."""
        rng = self.rng
        inv9 = pow(9, -1, 1 << 30)
        hit = 0
        for slot in range(3):
            for j in range(3):
                for rep in range(40):
                    target = 0x80070000 + 28 * slot
                    want = (target - 4 * j - 0x800700B0) & 0xFFFFFFFF
                    preset = ((((want >> 2) * inv9) & ((1 << 30) - 1)) | (rng.randrange(0, 4) << 30)) & 0xFFFFFFFF
                    self.assertEqual((0x800700B0 + 36 * preset + 4 * j) & 0xFFFFFFFF, target)
                    ram = self.preset_world()
                    blend = rng.choice([0, 1, 300, 0xFFFFFFFF, rng.getrandbits(32), rng.getrandbits(32)])
                    delta = self.AREA
                    for i in range(3):
                        ram.wr(delta + 4 * i, 4, rng.choice([0, 1, 0xFFFFFFFF, rng.getrandbits(32), rng.getrandbits(32)]))
                    for i in range(3):
                        if rng.random() < 0.5:
                            ram.wr((0x800700B0 + 36 * preset + 4 * i) & 0xFFFFFFFF, 4, rng.choice([0, 0xFFFFFFFF, rng.getrandbits(32)]))
                    sp = self.sp()
                    self.chk(ram, 0x80023220, (preset, blend, delta), 'mmr_camera_preset_move_target', "b18c_camera_preset_move_target_over", mode="u32",
                             cargs=(preset, blend, delta), sp=sp, ignore=((sp - 0x100, sp),))
                    hit += 1
        self.assertEqual(hit, 360)

    # ---- RaceFramingBounds, RaceFramingScreenBounds ----

    def race_world(self, count=None):
        """Up to 16 racers (0x400 apart, in the table at 0x800682C8) with world positions +400..408 and screen positions +808 / +810, the racing state
        context at its real address (12-byte entries, 16-byte state records) and the game mode word."""
        rng = self.rng
        ram = self.world(0x400)
        pos = lambda: rng.choice([rng.randrange(-40, 40) & 0xFFFFFFFF, rng.randrange(-40, 40) & 0xFFFFFFFF, 0, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, rng.getrandbits(32),
                                  rng.getrandbits(20), -rng.getrandbits(20) & 0xFFFFFFFF])
        half = lambda: rng.choice([rng.randrange(-30, 30) & 0xFFFF, rng.randrange(-30, 30) & 0xFFFF, 0, 0x7FFF, 0x8000, 0xFFFF, 1, rng.getrandbits(16)])
        for i in range(16):
            r = self.RACER + 0x400 * i
            self.fill(ram, r, 0x400)
            ram.wr(self.TABLE + 4 * i, 4, r)
            ram.wr(r + 0x336, 2, rng.choice([0, 1, 2, 3, rng.randrange(0, 32)]))
            for off in (400, 404, 408):
                ram.wr(r + off, 4, pos())
            ram.wr(r + 808, 2, half())
            ram.wr(r + 810, 2, half())
        entries, records = 0x80121000, 0x80122000
        ram.wr(self.STATE_CTX, 4, rng.getrandbits(32))
        ram.wr(self.STATE_CTX + 4, 4, entries)
        ram.wr(self.STATE_CTX + 12, 4, records)
        for s in range(32):
            st = rng.randrange(128)
            e = (rng.getrandbits(1) << 31) | (rng.choice([0, 1, 3, 7]) << 21) | (rng.randrange(128) << 14) | (st << 7) | rng.getrandbits(7)
            ram.wr(entries + 12 * s, 4, e)
        for i in range(128 * 16):
            ram.wr(records + i, 1, rng.getrandbits(8))
        n = rng.choice([0, 1, 2, 3, 4, 8, 15, rng.randrange(0, 16), rng.randrange(0, 16)]) if count is None else count
        w = rng.getrandbits(32)
        ram.wr(0x80065A10, 4, (w & ~(0xF << 9)) | (n << 9))
        ram.wr(0x80068A9C, 1, rng.choice([0, 1, 5]))
        return ram, n

    def framing_flag(self):
        rng = self.rng
        return rng.choice([1, 1, 0, 0, 0xFFFFFFFF, 2, 0x7FFFFFFF, 0x80000000, rng.getrandbits(32), rng.randrange(-3, 4) & 0xFFFFFFFF])

    def out_ptrs(self, kind=None, unit=4, odd=False):
        """The min and max out pointers: apart, equal, close together or laid over a racer record (any alignment of `unit` bytes; odd: a byte offset)."""
        rng = self.rng
        kind = kind or rng.choice(['sep', 'sep', 'same', 'near', 'near', 'racer', 'racer2'])
        pmin = self.AREA + 0x100 + unit * rng.randrange(0, 8)
        pmax = self.AREA + 0x180 + unit * rng.randrange(0, 8)
        if kind == 'same':
            pmax = pmin
        elif kind == 'near':
            pmax = pmin + unit * rng.randrange(-3, 4)
        elif kind == 'racer':
            r = self.RACER + 0x400 * rng.randrange(0, 16)
            pmin = r + rng.choice([396, 400, 404, 808]) + (unit * rng.randrange(0, 2))
            pmax = pmin + unit * rng.randrange(-2, 3)
        elif kind == 'racer2':
            pmin = self.RACER + 0x400 * rng.randrange(0, 16) + rng.choice([400, 404, 808, 806])
            pmax = self.RACER + 0x400 * rng.randrange(0, 16) + rng.choice([400, 408, 404, 810, 808])
        if odd:
            pmin += rng.choice([1, 3])
            pmax += rng.choice([1, 2, 3])
        return pmin, pmax

    def run_framing(self, entry, name, tag, n, unit):
        rng = self.rng
        seen = set()
        for k in range(n):
            ram, cnt = self.race_world()
            flag = self.framing_flag()
            pmin, pmax = self.out_ptrs(unit=unit)
            sp = self.sp()
            v = self.chk(ram, entry, (pmin, pmax, flag), name, tag, mode="u32", cargs=(pmin, pmax, flag), sp=sp, ignore=((sp - 0x100, sp),))
            seen.add((min(v, 3), (flag & 0xFFFFFFFF) > 0 and flag < 0x80000000, flag == 0))
        self.assert_all_executed(tag, entry)
        return seen

    def test_race_framing_bounds(self):
        seen = self.run_framing(0x80096668, 'mmr_race_framing_bounds', "b18c_race_framing_bounds", 5000, 4)
        self.assertTrue({(0, True, False), (1, True, False), (3, True, False), (3, False, True), (0, False, False)} <= seen, seen)

    def test_race_framing_screen_bounds(self):
        seen = self.run_framing(0x80096858, 'mmr_race_framing_screen_bounds', "b18c_race_framing_screen_bounds", 5000, 2)
        self.assertTrue({(0, True, False), (1, True, False), (3, True, False), (3, False, True), (0, False, False)} <= seen, seen)

    def test_race_framing_screen_bounds_unaligned(self):
        """The first racer's pair is copied with lwl / lwr / swl / swr: any byte alignment of the out pointers works when one racer at most is used
        (the later ones take halfword loads, which an odd address would fault on); two-byte alignments are covered above."""
        rng = self.rng
        for k in range(1500):
            ram, cnt = self.race_world(count=rng.choice([1, 1, 0]))
            flag = self.framing_flag()
            pmin, pmax = self.out_ptrs(unit=1, odd=True) if rng.random() < 0.8 else self.out_ptrs(unit=2)
            sp = self.sp()
            self.chk(ram, 0x80096858, (pmin, pmax, flag), 'mmr_race_framing_screen_bounds', "b18c_race_framing_screen_bounds_odd", mode="u32",
                     cargs=(pmin, pmax, flag), sp=sp, ignore=((sp - 0x100, sp),))

    def test_framing_selection(self):
        """flag > 0: the racers whose state flags have bit 1; flag == 0: the racers still racing (RacerIsRacing); flag < 0: none. The same count both ways."""
        rng = self.rng
        counts = {}
        for k in range(1200):
            ram, cnt = self.race_world(count=rng.randrange(1, 16))
            pmin, pmax = self.out_ptrs('sep')
            flag = rng.choice([1, 0, 0xFFFFFFFF])
            probe = ram.copy()
            got = self.c('mmr_race_framing_bounds')(ctypes.byref(probe.guest()), pmin, pmax, flag)
            got2 = self.c('mmr_race_framing_screen_bounds')(ctypes.byref(ram.guest()), pmin, pmax, flag)
            self.assertEqual(got, got2)
            if flag == 0xFFFFFFFF:
                self.assertEqual(got, 0)
            counts[flag] = max(counts.get(flag, 0), got)
        self.assertGreater(counts[1], 3)
        self.assertGreater(counts[0], 0)

    def test_framing_boxes(self):
        """The result from the arithmetic: with distinct out areas the box is the min / max of the used racers' positions (signed)."""
        rng = self.rng
        for k in range(600):
            ram, cnt = self.race_world(count=rng.randrange(1, 16))
            pmin, pmax = self.out_ptrs('sep')
            flag = 1
            probe = ram.copy()
            used = self.c('mmr_race_framing_bounds')(ctypes.byref(probe.guest()), pmin, pmax, flag)
            sgn = lambda v: v - (1 << 32) if v & 0x80000000 else v
            pts = []
            for i in range(cnt):
                r = self.RACER + 0x400 * i
                e = ram.rd(0x80121000 + 12 * i, 4)                                                  # entry of slot i
                st = (e >> 3) & 0x7F0
                if ram.rd(0x80122000 + st + 3, 1) & 2:
                    pts.append([sgn(ram.rd(r + o, 4)) for o in (400, 404, 408)])
            self.assertEqual(used, len(pts))
            if pts:
                for ax in range(3):
                    self.assertEqual(sgn(probe.rd(pmin + 4 * ax, 4)), min(p[ax] for p in pts))
                    self.assertEqual(sgn(probe.rd(pmax + 4 * ax, 4)), max(p[ax] for p in pts))

    def test_zz_credits(self):
        """Mean instruction count of each original over the cases above (the `credit` of the table): printed, and sane."""
        import json
        credits = {}
        for tag, counts in sorted(self.icounts.items()):
            if tag.startswith("b18c_") and not tag.endswith(("_ws", "_6", "_odd")):
                mean = sum(counts) / len(counts)
                self.assertGreater(mean, 0)
                credits[tag[5:]] = round(mean)
                print("CREDIT %s %d (%d cases)" % (tag, round(mean), len(counts)))
        for tag, (declined, taken) in sorted(self.outcomes.items()):
            if tag.startswith("b18c_") and tag != "b18c_camera_set_aspect":
                if not tag.endswith("_ws"):
                    self.assertEqual(declined, 0, tag)
                print("OUTCOME %s declined %d taken %d" % (tag, declined, taken))
        if os.environ.get("MMR_CREDITS_OUT"):
            with open(os.environ["MMR_CREDITS_OUT"], "w") as fh:
                json.dump(credits, fh)


BATCH19A_U32 = ('mmr_pads_scan', 'mmr_pad_stick_decode', 'mmr_pad_analog_to_actions', 'mmr_pad_maps_for_race', 'mmr_pad_player_of_port')


@unittest.skipUnless(CC, "no C compiler")
@unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
class DecompBatch19a(_OriginalVsC, unittest.TestCase):
    """Batch 19, group 19a: the pad input path of every frame: PadsScan, PadStickDecode, PadAnalogToActions, PadMapsForRace (callees PadMapsReset and
    PadMapAdd run from their original instructions) and PadPlayerOfPort, all EXE. The same comparison as batches 13 to 18 (`chk`: v0 and every byte
    of RAM against the original instructions, the dead frame left out) with the coverage check. None of them declines: the test shows the original
    never traps or fails to return on any case and the C does not either. The pad block (raw buffers, button words, stick table, action table, pad
    maps) is laid out so that the regions overlap on purpose in some cases, because the C must keep the original's order of loads and stores."""

    c = DecompBatch5.c
    fill = DecompBatch8.fill
    noise = DecompBatch11.noise
    chk = DecompBatch13.chk
    AREA = 0x80140000
    RAW = 0x80076498
    MASK = 0x80076540
    HELD = 0x80076548
    NOTHELD = 0x80076568
    STICKS = 0x80076588
    DIRS = 0x800765B8
    ACTIONS = 0x800763C8
    BYTES = 0x80076488
    REC = 0x80065A0C
    RACE = 0x80065A10
    LIMIT = 40000
    KEEP = 0xCAFE0001
    SP = 0x801F0000
    RAM_END = Ram.SIZE
    outcomes = {}

    @classmethod
    def setUpClass(cls):
        super().setUpClass()
        for name in BATCH19A_U32:
            getattr(cls.core, name).restype = ctypes.c_uint32

    def fresh(self):
        ram = self.base.copy()
        self.noise(ram)
        return ram

    def put(self, ram, addr, data):
        ram.load(addr, bytes(data))

    def rnd_bytes(self, n):
        return bytes(self.rng.getrandbits(8) for _ in range(n))

    def stick_byte(self):
        rng = self.rng
        return rng.choice([0, 92, 93, 91, 94, 0xA4, 0xA3, 0xA5, 0x80, 0x7F, 0x81, 0xFF, 1, rng.getrandbits(8), rng.getrandbits(8), 0x9C, 0x5D])

    def raw_byte(self):
        rng = self.rng
        return rng.choice([80, 81, 82, 128, 127, 129, 174, 175, 176, 0, 255, 1, rng.getrandbits(8), rng.getrandbits(8)])

    # ---- PadsScan ----
    def scan_world(self, mode):
        rng = self.rng
        ram = self.fresh()
        self.fill(ram, self.MASK, 0x48)                                   # mask, held, not held words
        if mode == 'run':                                                 # a run of multitap pairs from the start
            n = 2 * rng.choice([1, 2, 3, 4, 8, 17, 30, 44, 60, 88, 90, 93, 100, 130])
            raw = bytearray(self.rnd_bytes(0x200))
            for k in range(0, n, 2):
                raw[k], raw[k + 1] = 0, 0x80
            self.put(ram, self.RAW, raw)
            return ram
        raw = bytearray(self.rnd_bytes(0x100))
        offs = [0, 8, 16, 24, 34, 42, 50, 58] if mode == 'normal' else list(range(0, 0x100, 2))
        for o in offs:
            kind = rng.choice(['pad41', 'pad73', 'pad41', 'pad73', 'tap', 'none', 'junk'])
            if mode == 'multitap' and rng.random() < 0.4:
                kind = 'tap'
            if kind == 'pad41':
                raw[o], raw[o + 1] = 0, 0x41
            elif kind == 'pad73':
                raw[o], raw[o + 1] = 0, 0x73
            elif kind == 'tap':
                raw[o], raw[o + 1] = 0, 0x80
            elif kind == 'none':
                raw[o], raw[o + 1] = rng.choice([0xFF, 0x80, 1, 0x41]), rng.choice([0x41, 0x73, 0x80, 0xFF])   # a bad status hides the id
            else:
                raw[o], raw[o + 1] = rng.choice([0, 0]), rng.choice([0x40, 0x42, 0x72, 0x74, 0x7F, 0x81, 0xFF, 0, 1, 0x20, 0xC1])
        self.put(ram, self.RAW, raw)
        return ram

    def run_scan(self, mode, n, tag):
        for k in range(n):
            ram = self.scan_world(mode)
            v = self.chk(ram, 0x8002DB1C, (), 'mmr_pads_scan', tag, mode="u32", cargs=())
            self.assertIsNotNone(v)

    def test_pads_scan(self):
        self.run_scan('normal', 2500, "b19a_pads_scan")
        self.run_scan('multitap', 1200, "b19a_pads_scan")
        self.run_scan('run', 300, "b19a_pads_scan")
        self.assert_all_executed("b19a_pads_scan", 0x8002DB1C)

    def test_pads_scan_connected_mask(self):
        """The mask word is the OR of 1 << slot over the slots with id 0x41 / 0x73 and status 0; the held word is the complement of the raw buttons and the
        previous one is the complement of the old held word; an unplugged slot is cleared. (Spot values, then the original agrees.)"""
        ram = self.fresh()
        raw = bytearray(0x100)
        for o, idb in ((0, 0x41), (8, 0x73), (16, 0x42), (24, 0x80), (34, 0x41)):
            raw[o], raw[o + 1] = 0, idb
        raw[2], raw[3] = 0x12, 0x34
        self.put(ram, self.RAW, raw)
        ram.wr(self.HELD, 2, 0x00FF)
        ram.wr(self.HELD + 2, 2, 0xAAAA)
        g = ram.copy()
        self.assertEqual(self.c('mmr_pads_scan')(ctypes.byref(g.guest())), 0x80070000)
        self.assertEqual(g.rd(self.HELD, 2), (~0x3412) & 0xFFFF)
        self.assertEqual(g.rd(self.NOTHELD, 2), (~0x00FF) & 0xFFFF)
        self.assertEqual(g.rd(self.HELD + 2, 2), 0xFFFF)
        self.assertEqual(g.rd(self.NOTHELD + 2, 2), 0x5555)
        self.assertEqual(g.rd(self.HELD + 4, 2), 0)
        # slot 1 holds id 0x73 (offset 8), slot 2 id 0x42 (empty), slot 3 a multitap at 24 then the next pair (0, 0): empty; a second port: slot 4
        # (offset 34) holds 0x41
        self.assertEqual(g.rd(self.MASK, 4) & 0xFF, 0b00010011)
        self.chk(ram, 0x8002DB1C, (), 'mmr_pads_scan', "b19a_pads_scan", mode="u32", cargs=())

    # ---- PadStickDecode ----
    def stick_world(self, pad_kind):
        rng = self.rng
        ram = self.fresh()
        if pad_kind == 'small':
            pad = rng.choice([0, 1, 2, 3, 4, 5, 6, 7, 8, 9])
        elif pad_kind == 'alias':
            pad = rng.choice([23, 24, 25, 12, 48, 47])               # the direction half of pad p overlaps stick bytes for p near 24
        else:
            pad = rng.randrange(0, 0x2000)
        p = pad
        s = self.STICKS + 4 * p
        self.put(ram, s - 8, [self.stick_byte() for _ in range(16)])
        ram.wr(self.DIRS + 2 * p, 2, rng.choice([0, 0xFFFF, rng.getrandbits(16), 0x00A0, 0x5000]))
        raw_kind = rng.choice(['area', 'area', 'port', 'sticks', 'dirs'])
        if raw_kind == 'area':
            raw = self.AREA + rng.randrange(0, 0x100)
        elif raw_kind == 'port':
            raw = self.RAW + rng.choice([2, 36, 12, 14]) + 34 * rng.randrange(0, 2)
        elif raw_kind == 'sticks':
            raw = s + rng.randrange(-5, 4)                             # the raw bytes are the stick bytes themselves
        else:
            raw = self.DIRS + 2 * p + rng.randrange(-4, 3)
        if raw_kind in ('area', 'port'):
            self.put(ram, raw, [self.raw_byte() for _ in range(4)])
        pad_arg = pad | (rng.choice([0, 0, 0, 0xFFFF0000, rng.getrandbits(16) << 16]))
        return ram, pad_arg, raw

    def test_pad_stick_decode(self):
        for kind, n in (('small', 2200), ('alias', 900), ('wide', 700)):
            for k in range(n):
                ram, pad, raw = self.stick_world(kind)
                v = self.chk(ram, 0x8002D7F8, (pad, raw), 'mmr_pad_stick_decode', "b19a_pad_stick_decode", mode="u32")
                self.assertIsNotNone(v)
        self.assert_all_executed("b19a_pad_stick_decode", 0x8002D7F8)

    def test_pad_stick_decode_edges(self):
        """Every raw value 0..255 in each of the four positions, and every stick value on each axis: dead zone 81..175, directions at 93 / -92."""
        base = self.fresh()
        for pos in range(4):
            for b in range(256):
                ram = base.copy()
                self.put(ram, self.AREA, [0x80, 0x80, 0x80, 0x80])
                ram.wr(self.AREA + pos, 1, b)
                self.chk(ram, 0x8002D7F8, (3, self.AREA), 'mmr_pad_stick_decode', "b19a_pad_stick_decode", mode="u32")
        for pos in range(4):
            for b in range(256):
                ram = base.copy()
                self.put(ram, self.STICKS + 12, [0, 0, 0, 0])
                ram.wr(self.STICKS + 12 + pos, 1, b)
                self.chk(ram, 0x8002D7F8, (3, self.AREA), 'mmr_pad_stick_decode', "b19a_pad_stick_decode", mode="u32")

    # ---- PadAnalogToActions ----
    def analog_world(self, kind):
        rng = self.rng
        ram = self.fresh()
        slot = rng.choice([0, 1, 2, 3, 4, 5, 6, 7, rng.randrange(0, 12)])
        port = rng.choice([0, 1, 2, 3, 4, 5, 6, 7, 8, rng.getrandbits(8), 0xFF])
        ram.wr(self.BYTES + slot, 1, port)
        s = self.STICKS + 4 * port
        self.put(ram, s, [self.stick_byte() for _ in range(4)])
        ram.wr(self.REC + 48 * slot + 60, 4, rng.choice([0, 0, 1, 2, 3, rng.getrandbits(32), 0x100]))
        base = self.ACTIONS + 21 * slot
        mp = self.AREA + 4 * rng.randrange(0, 0x40)
        targets = [s, s + 1, s + 2, s + 3, mp + 56, mp + 60, mp + 64, mp + 68, self.REC + 48 * slot + 60, self.BYTES + slot, self.DIRS, self.HELD,
                   self.ACTIONS, self.ACTIONS + 20, self.ACTIONS + 21 * 9]
        words = []
        for k in range(4):
            c = rng.random()
            if kind == 'alias' and c < 0.5:
                words.append((rng.choice(targets) - base) & 0xFFFFFFFF)
            elif c < 0.8:
                words.append(rng.randrange(0, 21))
            elif c < 0.9:
                words.append((-rng.randrange(1, 0x200)) & 0xFFFFFFFF)
            else:
                words.append(rng.randrange(0, 0x4000))
        for k in range(4):
            ram.wr(mp + 56 + 4 * k, 4, words[k])
        if kind == 'nomap':
            mp = 0
        slot_arg = slot | rng.choice([0, 0, 0, 0xFFFF0000, rng.getrandbits(16) << 16])
        return ram, slot_arg, mp

    def test_pad_analog_to_actions(self):
        for kind, n in (('plain', 2000), ('alias', 2500), ('nomap', 100)):
            for k in range(n):
                ram, slot, mp = self.analog_world(kind)
                v = self.chk(ram, 0x8002DA00, (slot, mp), 'mmr_pad_analog_to_actions', "b19a_pad_analog_to_actions", mode="u32")
                self.assertIsNotNone(v)
        self.assert_all_executed("b19a_pad_analog_to_actions", 0x8002DA00)

    def test_pad_analog_to_actions_sticks(self):
        """Every byte value in each stick position with the clamp path (record word not 0) and the plain path: only -128 is clamped, bytes 2 and 3 are
        negated, bytes 0 and 1 copied as they are."""
        base = self.fresh()
        mp = self.AREA
        for i, w in enumerate((0, 1, 2, 3)):
            base.wr(mp + 56 + 4 * i, 4, w)
        base.wr(self.BYTES + 2, 1, 5)
        for flag in (0, 1):
            base.wr(self.REC + 48 * 2 + 60, 4, flag)
            for pos in range(4):
                for b in range(256):
                    ram = base.copy()
                    self.put(ram, self.STICKS + 20, [0x11, 0x22, 0x33, 0x44])
                    ram.wr(self.STICKS + 20 + pos, 1, b)
                    self.chk(ram, 0x8002DA00, (2, mp), 'mmr_pad_analog_to_actions', "b19a_pad_analog_to_actions", mode="u32")

    # ---- PadMapsForRace ----
    def race_world(self, count=None):
        rng = self.rng
        ram = self.fresh()
        self.fill(ram, self.BYTES, 0xE0)                                  # the pad map block (counts, port records, words, bytes)
        self.fill(ram, self.REC, 0x400)
        n = rng.randrange(0, 16) if count is None else count
        w = rng.getrandbits(32) & ~(0xF << 13) | (n << 13)
        ram.wr(self.RACE, 4, w)
        for i in range(16):
            ram.wr(self.REC + 48 * i + 60, 4, rng.choice([0, 1, 2, 3, 1, 2, rng.getrandbits(32), 0xFFFFFFFF, 0x10001]))
            ram.wr(self.REC + 48 * i + 74, 1, rng.choice([0, 1, 2, 3, 7, 0x7F, 0x80, 0xFF, rng.getrandbits(8)]))
        return ram

    def test_pad_maps_for_race(self):
        for k in range(1800):
            ram = self.race_world()
            sp = self.SP
            v = self.chk(ram, 0x8003AC74, (), 'mmr_pad_maps_for_race', "b19a_pad_maps_for_race", mode="u32", cargs=(), sp=sp, ignore=((sp - 0x100, sp),))
            self.assertIsNotNone(v)
        self.assert_all_executed("b19a_pad_maps_for_race", 0x8003AC74)

    def test_pad_maps_for_race_each_count(self):
        for n in range(16):
            for k in range(60):
                ram = self.race_world(n)
                sp = self.SP
                self.chk(ram, 0x8003AC74, (), 'mmr_pad_maps_for_race', "b19a_pad_maps_for_race_n", mode="u32", cargs=(), sp=sp, ignore=((sp - 0x100, sp),))

    # ---- PadPlayerOfPort ----
    def test_pad_player_of_port(self):
        rng = self.rng
        for k in range(4000):
            ram = self.fresh()
            n = rng.randrange(0, 16)
            ram.wr(self.RACE, 4, rng.getrandbits(32) & ~(0xF << 9) | (n << 9))
            kinds = rng.choice(['small', 'small', 'dup', 'wide'])
            vals = []
            for i in range(20):
                vals.append(rng.randrange(0, 5) if kinds == 'small' else (rng.choice([0, 1, 2, 3, 0xFF, 0x80]) if kinds == 'dup' else rng.getrandbits(8)))
            self.put(ram, self.BYTES, vals)
            port = rng.choice([rng.randrange(0, 6), vals[rng.randrange(0, 20)], vals[rng.randrange(0, 16)] | (rng.getrandbits(16) << 16), 0xFFFF,
                               0xFFFFFFFF, 0x80, 0xFF80, 0xFFFF0000, rng.getrandbits(32), 0x10002])
            v = self.chk(ram, 0x8002E75C, (port,), 'mmr_pad_player_of_port', "b19a_pad_player_of_port", mode="u32")
            self.assertIsNotNone(v)
        self.assert_all_executed("b19a_pad_player_of_port", 0x8002E75C)

    def test_pad_player_of_port_results(self):
        """First match wins, none gives -1, the count limits the search, index 0 is always looked at."""
        ram = self.fresh()
        self.put(ram, self.BYTES, [5, 3, 3, 7, 9, 9] + [0] * 14)
        for n, port, want in ((6, 3, 1), (6, 9, 4), (6, 4, 0xFFFFFFFF), (2, 7, 0xFFFFFFFF), (0, 5, 0), (0, 3, 0xFFFFFFFF), (4, 7, 3), (6, 0x10003, 1),
                              (6, 0xFFFF, 0xFFFFFFFF)):
            r = ram.copy()
            r.wr(self.RACE, 4, n << 9)
            self.assertEqual(self.c('mmr_pad_player_of_port')(ctypes.byref(r.guest()), port), want, (n, port))
            self.chk(r, 0x8002E75C, (port,), 'mmr_pad_player_of_port', "b19a_pad_player_of_port", mode="u32")

    def test_zz_credits(self):
        """Mean instruction count of each original over the cases above (the `credit` of the table): printed, and sane."""
        import json
        credits = {}
        for tag, counts in sorted(self.icounts.items()):
            if tag.startswith("b19a_") and not tag.endswith("_n"):
                mean = sum(counts) / len(counts)
                self.assertGreater(mean, 0)
                credits[tag[5:]] = round(mean)
                print("CREDIT %s %d (%d cases)" % (tag, round(mean), len(counts)))
        for tag, (declined, taken) in sorted(self.outcomes.items()):
            if tag.startswith("b19a_"):
                self.assertEqual(declined, 0, tag)
                print("OUTCOME %s declined %d taken %d" % (tag, declined, taken))
        if os.environ.get("MMR_CREDITS_OUT"):
            with open(os.environ["MMR_CREDITS_OUT"], "w") as fh:
                json.dump(credits, fh)


BATCH19B_INT = ('mmr_particle_cluster_draw', 'mmr_racer_ring_sprites_draw', 'mmr_dust_effect_draw')
BATCH19B_U32 = ('mmr_hit_area_update',)


@unittest.skipUnless(CC, "no C compiler")
@unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
class DecompBatch19b(_OriginalVsC, unittest.TestCase):
    """Batch 19, group 19b: effect drawing: ParticleClusterDraw, RacerRingSpritesDraw and HitAreaUpdate (EXE), DustEffectDraw (GAME.BIN). The same
    comparison as batches 13 to 18 (`chk`: v0, every byte of RAM and all 64 GTE words against the original instructions, callees SpriteDraw3D,
    RotMatrixYXZ, FeatureOn, StateGet, VecScale, ObjectEnd included, with the dead register saves of the original frame and the callees' dead frames
    left out) and the coverage check. The three drawing functions decline where SpriteDraw3D does (PGXP on, an add / sub overflow of the original) or
    RotMatrixYXZ does (FixMul with 6021): the test shows each decline is a case the original cannot run or the PGXP engine is on. None of them reads a
    widescreen cull site, so with the cull engaged (`ram.ws`) they take the same cases and give the same result."""

    c = DecompBatch5.c
    fill = DecompBatch8.fill
    noise = DecompBatch11.noise
    r16 = DecompBatch11.r16
    v32 = DecompBatch11.v32
    noise_gte = DecompBatch11.noise_gte
    spy_on_fixmul = DecompBatch7.spy_on_fixmul
    FIXMUL_SPY = DecompBatch7.FIXMUL_SPY
    SPY_FLAG = DecompBatch7.SPY_FLAG
    chk = DecompBatch13.chk
    unsafe = staticmethod(DecompBatch13.unsafe)
    proj_state = DecompBatch13.proj_state
    quad_world = DecompBatch11.quad_world
    sd3_world = DecompBatch15.sd3_world
    AREA = 0x80140000
    LIMIT = 200000
    KEEP = 0xCAFE0001
    SP = 0x801F0000
    H16 = DecompBatch11.H16
    RAM_END = Ram.SIZE
    SIN = 0x80017CC0
    POOL = 0x80078574
    CHARS = 0x80076664
    outcomes = {}                                       # tag -> [calls the C declined, calls it took]

    @classmethod
    def setUpClass(cls):
        super().setUpClass()
        for name in BATCH19B_INT:
            getattr(cls.core, name).restype = ctypes.c_int
        for name in BATCH19B_U32:
            getattr(cls.core, name).restype = ctypes.c_uint32
        cls.gtmp = tempfile.mkdtemp()
        cls.real_gte = build_real_gte(cls.gtmp)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.gtmp, ignore_errors=True)
        super().tearDownClass()

    def world(self, n=0x300):
        ram = self.base.copy()
        self.noise(ram)
        self.fill(ram, self.AREA, n)
        return ram

    def sp_choice(self):
        return self.rng.choice([self.SP, self.SP, 0x801C0000 + 8 * self.rng.randrange(0, 40)])

    def mode_byte(self):
        return self.rng.choice([0, 1, 64, 100, 127, 128, 128, 129, 200, 255, self.rng.getrandbits(8)])

    def sin_poison(self, ram):
        """A 6021 (or its negation) in the sine table where RotMatrixYXZ of the given angle reads: the original passes it to FixMul."""
        rng = self.rng
        ang = rng.choice([0, 1, 0x400, 0xFFF, rng.getrandbits(12)])
        for a in (ang, (ang + 1024) & 0xFFF, (-ang) & 0xFFF, (-ang + 1024) & 0xFFF):
            if rng.random() < 0.5:
                ram.wr(self.SIN + 2 * a, 2, rng.choice([6021, 0xE87B]))

    def sprite_env(self, ram, sp):
        """The SpriteDraw3D world (GTE state, tables, ordering table words, a valid sprite record at A + 0x100, a descriptor at A + 0x600 whose fields the
        callers copy); returns the descriptor address."""
        rng = self.rng
        low = rng.choice([0, 0, 1, 0xFF, rng.getrandbits(8), 0x80, 1])
        high = rng.choice([0, 0, 0x100, 0xFF00, rng.getrandbits(8) << 8, 0x100])
        d = self.sd3_world(ram, sp, low | high)
        ram.pgxp = rng.random() < 0.04
        if rng.random() < 0.03:
            self.sin_poison(ram)
        return d

    # ---- ParticleClusterDraw ----

    def particle_world(self, sp):
        rng = self.rng
        A = self.AREA
        ram = self.world(0x300)
        d = self.sprite_env(ram, sp)
        p = A + 0x800 + 4 * rng.randrange(0, 16)
        self.fill(ram, p, 0x120)
        for off in range(0, 28, 4):
            ram.wr(p + 12 + off, 4, ram.rd(d + off, 4))
        for off in (188, 189, 190):
            ram.wr(p + off, 1, rng.getrandbits(8))
        ram.wr(p + 208, 1, self.mode_byte())
        ram.wr(p + 230, 1, rng.choice([0, 1, 2, 5, 0x7F, 0x80, 0xFF, rng.getrandbits(8)]))
        count = rng.choice([0, 0, 1, 2, 3, 4, 5, 6, 6, 7, 15, rng.getrandbits(4)])
        w = (rng.getrandbits(32) & ~0x800F) | count | ((1 << 15) if rng.random() < 0.5 else 0)
        ram.wr(p + 236, 4, w)
        for k in range(16):
            ram.wr(p + 240 + k, 1, rng.choice([0, 1, 2, 3, 4, 5, 6, rng.randrange(0, 20), rng.getrandbits(8) & 15]))
        for k in range(20):
            ram.wr(p + 40 + 4 * k, 4, rng.choice([A + 0x100, A + 0x100, A + 0x100, A + 0x180, A + 0x200, 0, p + 12, rng.getrandbits(32)]))
        for k in range(18):
            ram.wr(p + 256 + 2 * k, 2, rng.choice([rng.randrange(-300, 300) & 0xFFFF, rng.randrange(-30, 30) & 0xFFFF, self.r16(), 0]))
        return ram, p

    def test_particle_cluster_draw(self):
        rng = self.rng
        seen = set()
        for k in range(4000):
            sp = self.sp_choice()
            ram, p = self.particle_world(sp)
            ram.ws = rng.random() < 0.1
            n = ram.rd(p + 236, 4)
            try:
                r = self.chk(ram, 0x8003D4BC, (p,), "mmr_particle_cluster_draw", "b19b_particle_cluster_draw", cargs=(sp, p), sp=sp, spy=True,
                             ignore=((sp - 72 - 0x100, sp - 72), (sp - 16, sp)))
            except AssertionError as e:
                raise AssertionError("%s [sp %08X count word %08X]" % (e, sp, n))
            seen.add((r is None, n & 15 if (n & 15) < 3 else 3, bool(n & 0x8000)))
        for key in ((False, 0, False), (False, 1, True), (False, 1, False), (False, 3, True), (False, 3, False)):
            self.assertIn(key, seen)
        self.assertTrue(any(s[0] for s in seen), "no case declined")
        self.assert_all_executed("b19b_particle_cluster_draw", 0x8003D4BC)

    def test_particle_cluster_draw_late_decline(self):
        """Clusters of 2 to 6 extra sprites: whenever the C declines (the GTE and memory equal to the input, checked here too, not only by `chk`) the
        original cannot run through either."""
        rng = self.rng
        A = self.AREA
        late = 0
        for k in range(3000):
            sp = self.sp_choice()
            ram, p = self.particle_world(sp)
            ram.pgxp = False
            ram.wr(p + 236, 4, (ram.rd(p + 236, 4) & ~0xF) | rng.randrange(2, 7))
            ram.wr(p + 230, 1, rng.choice([0x7F, 0x40, 0x20, 1]))
            probe = ram.copy()
            out = ctypes.c_uint32(0)
            r = self.c("mmr_particle_cluster_draw")(ctypes.byref(probe.guest()), sp, p, ctypes.byref(out))
            if r == 0:
                late += 1
                self.assertEqual(probe.m == ram.m, True)
                self.assertEqual((probe.gx.d, probe.gx.c), (ram.gx.d, ram.gx.c))
            self.chk(ram, 0x8003D4BC, (p,), "mmr_particle_cluster_draw", "b19b_particle_cluster_draw_late", cargs=(sp, p), sp=sp, spy=True,
                     ignore=((sp - 72 - 0x100, sp - 72), (sp - 16, sp)))
        self.assertGreater(late, 0)

    # ---- HitAreaUpdate ----

    def hit_world(self):
        rng = self.rng
        A = self.AREA
        ram = self.world(0x300)
        obj = rng.choice([A + 0x400 + 4 * rng.randrange(0, 20)] * 40 + [0])
        self.fill(ram, A + 0x400, 0x200)
        w = rng.getrandbits(32)
        w = (w & ~0x4C00) | rng.choice([0, 0x400, 0x4000, 0x4400, 0x800, 0x1000, 0x1800]) | (0x4000 if rng.random() < 0.3 else 0)
        ram.wr(obj + 32, 4, w)
        ram.wr(obj + 4, 4, rng.choice([0, 0xFFFFFFFF, 0x01000000, rng.getrandbits(32)]))
        anchor = rng.choice([0, A + 0x600 + 4 * rng.randrange(0, 20), A + 0x600 + 4 * rng.randrange(0, 20), obj + 4 * rng.randrange(-4, 30), obj + 36,
                             obj + 28, obj + 32 + 4 * rng.randrange(0, 4)])
        ram.wr(obj + 76, 4, anchor)
        for i in range(0, 0x40, 4):
            ram.wr(A + 0x600 + i, 4, rng.choice([0, 0xFFFFFFFF, 31, 0xFFFFFFE1, 32, 33, 0x80000000, 0x7FFFFFFF, self.v32(), rng.randrange(-100, 100) & 0xFFFFFFFF,
                                                 rng.getrandbits(32)]))
        run = rng.choice([0, 1, 0xFF, 0x100, 0x1234, rng.getrandbits(32), rng.getrandbits(8)])
        return ram, obj, run, w

    def test_hit_area_update(self):
        seen = set()
        for k in range(8000):
            ram, obj, run, w = self.hit_world()
            sp = self.sp_choice()
            r = self.chk(ram, 0x8003313C, (obj, run), "mmr_hit_area_update", "b19b_hit_area_update", mode="u32", sp=sp, ignore=((sp - 0x80, sp),))
            self.assertIsNotNone(r)
            anchor = ram.rd(obj + 76, 4)
            seen.add((bool(w & 0x400), (w >> 11) & 3, bool(run & 0xFF), bool(w & 0x4000), anchor == 0))
        for mode in (0, 1, 2, 3):
            self.assertIn((False, mode, True, False, False), seen)
        self.assertTrue(any(x[0] for x in seen) and any(not x[2] for x in seen))
        self.assert_all_executed("b19b_hit_area_update", 0x8003313C, impossible=(0x800331D8, 0x800331DC))      # mode & 3 is 0..3: the "not 3" arm cannot run

    def test_hit_area_update_results(self):
        """The three copies and the divide by 32 (rounded towards zero), the end path clears bit 24 and leaves bit 25 set."""
        A = self.AREA
        for mode, vals, want in ((1, (7, 8, 9), (7, 8, 9)), (3, None, None), (2, (64, 0xFFFFFFE1 & 0xFFFFFFFF, 31), (2, 0, 0))):
            ram = self.world(0x300)
            obj = A + 0x400
            ram.wr(obj + 32, 4, mode << 11)
            ram.wr(obj + 76, 4, A + 0x600)
            if mode == 3:
                for i, v in enumerate((5, 6, 7)):
                    ram.wr(A + 0x600 + 20 + 4 * i, 4, v)
                want = (5, 6, 7)
            else:
                for i, v in enumerate(vals):
                    ram.wr(A + 0x600 + 4 * i, 4, v)
            c = ram.copy()
            self.c("mmr_hit_area_update")(ctypes.byref(c.guest()), obj, 1)
            self.assertEqual(tuple(c.rd(obj + 36 + 4 * i, 4) for i in range(3)), want)
            self.chk(ram, 0x8003313C, (obj, 1), "mmr_hit_area_update", "b19b_hit_area_update", mode="u32", ignore=((self.SP - 0x80, self.SP),))
        ram = self.world(0x300)
        obj = A + 0x400
        ram.wr(obj + 32, 4, 0x400)
        ram.wr(obj + 4, 4, 0)
        c = ram.copy()
        self.c("mmr_hit_area_update")(ctypes.byref(c.guest()), obj, 0)
        self.assertEqual(c.rd(obj + 4, 4), 0x02000000)

    # ---- DustEffectDraw ----

    def dust_world(self, sp):
        rng = self.rng
        A = self.AREA
        ram = self.world(0x300)
        self.sprite_env(ram, sp)
        racer = A + 0xC00 + 4 * rng.randrange(0, 16)
        obj = A + 0x1400 + 4 * rng.randrange(0, 16)
        self.fill(ram, racer, 0x400)
        self.fill(ram, obj, 0x200)
        ch = rng.choice([4, 7, 7, 4, 0, 3, 5, 255, rng.getrandbits(8)])
        ram.wr(racer + 820, 1, ch)
        idx = 198 if ch == 4 else (197 if ch == 7 else 7)
        ram.wr(0x800BDE60, 4, (A + 0x100 - 28 * idx) & 0xFFFFFFFF if rng.random() < 0.85 else rng.choice([0, A + 0x200 - 28 * idx, rng.getrandbits(32)]))
        for off in (60, 64, 68):
            ram.wr(obj + off, 4, rng.choice([0, 1, 100, -100 & 0xFFFFFFFF, rng.randrange(-300, 300) & 0xFFFFFFFF, rng.getrandbits(16), self.v32()]))
        for off in (80, 81, 82):
            ram.wr(obj + off, 1, rng.getrandbits(8))
        ram.wr(obj + 100, 1, self.mode_byte())
        ram.wr(obj + 162, 2, rng.choice([0, 1, 0xFFFF, 0xFC00, 0x400, 0xF000, self.r16(), rng.getrandbits(16)]))
        ram.wr(obj + 256, 1, rng.choice([0, 1, 2, 5, 0x7F, 0x80, 0xFF, rng.getrandbits(8)]))
        ram.wr(obj + 268, 4, rng.choice([0, 0x10000, 0x20000, 0x30000, 0x8000, rng.getrandbits(32), 0xFFFCFFFF]))
        on = rng.random() < 0.5
        for off in (0x394, 0x398):
            v = rng.getrandbits(32)
            ram.wr(0x80065A0C + off, 4, (v | 0x400) if on else (v & ~0x400))
        return ram, racer, obj

    def test_dust_effect_draw(self):
        rng = self.rng
        seen = set()
        for k in range(4000):
            sp = self.sp_choice()
            ram, racer, obj = self.dust_world(sp)
            ram.ws = rng.random() < 0.1
            ch = ram.rd(racer + 820, 1)
            on = bool(ram.rd(0x80065A0C + 0x394, 4) & ram.rd(0x80065A0C + 0x398, 4) & 0x400)
            try:
                r = self.chk(ram, 0x800A5BB4, (racer, obj), "mmr_dust_effect_draw", "b19b_dust_effect_draw", cargs=(sp, racer, obj), sp=sp, spy=True,
                             ignore=((sp - 40 - 0x100, sp - 40), (sp - 16, sp)))
            except AssertionError as e:
                raise AssertionError("%s [sp %08X ch %d]" % (e, sp, ch))
            seen.add((r is None, 4 if ch == 4 else (7 if ch == 7 else 0), on, r == self.KEEP))
        for ch in (0, 4, 7):
            for on in (False, True):
                self.assertIn((False, ch, on, False), seen)
        self.assertTrue(any(s[0] for s in seen), "no case declined")
        self.assert_all_executed("b19b_dust_effect_draw", 0x800A5BB4)

    # ---- RacerRingSpritesDraw ----

    def ring_world(self, sp, kind):
        rng = self.rng
        A = self.AREA
        ram = self.world(0x300)
        self.sprite_env(ram, sp)
        racer = A + 0x1000 + 4 * rng.randrange(0, 8)
        self.fill(ram, racer, 0x3D0)
        ram.wr(racer + 820, 1, 5 if kind != 'char' else rng.choice([0, 4, 6, 255, rng.getrandbits(8)]))
        ram.wr(racer + 796, 4, (rng.getrandbits(32) | 4) if kind != 'bit2' else (rng.getrandbits(32) & ~4))
        ram.wr(racer + 804, 4, (rng.getrandbits(32) | 1) if kind != 'bit0' else (rng.getrandbits(32) & ~1))
        ram.wr(racer + 318, 2, rng.choice([0, 1, 0x400, 0xFFF, 0xFFFF, self.r16(), rng.getrandbits(16)]))
        ram.wr(racer + 952, 4, rng.choice([0, 1, 5, 0x10, rng.getrandbits(8), 0x3FFFFFFF, 0x40000000, 0xFFFFFFFF, rng.getrandbits(32)]))
        M, T, RB, H, N0 = A + 0x1400, A + 0x1500, A + 0x1600, A + 0x1700, A + 0x1800
        ram.wr(racer + 740, 4, M)
        self.fill(ram, M, 0x80)
        n = rng.choice([0, 1, 2, 3, 3, 4, 6, 10, 20, 63, rng.randrange(0, 64)])
        ram.wr(M + 56, 4, (n << 26) | rng.getrandbits(26))
        ram.wr(M + 12, 4, T)
        ram.wr(T + 4, 4, RB)
        ram.wr(M + 4, 4, H)
        ram.wr(H + 8, 4, N0)
        hit = rng.randrange(0, max(n, 1)) if n and rng.random() < 0.8 else None
        for i in range(max(n, 1) + 2):
            ram.wr(RB + 8 * i + 6, 1, 1 if i == hit else rng.choice([0, 2, 0xFF, rng.getrandbits(8), rng.getrandbits(8) & 0xFE]))
            if rng.random() < 0.15 and i != hit and i > (hit if hit is not None else -1):
                ram.wr(RB + 8 * i + 6, 1, 1)                       # a second match: the first one wins
        for i in range(n + 2):
            node = N0 + 0x100 * i
            self.fill(ram, node, 0x60)
            ram.wr(node + 12, 4, node + 0x100 if rng.random() < 0.97 else rng.getrandbits(32))
            ram.wr(node + 80, 2, (rng.getrandbits(16) & ~2) | (2 if (kind == 'flag' or rng.random() < 0.1) else 0))
            for off in (50, 56, 62):
                ram.wr(node + off, 2, rng.choice([rng.randrange(-300, 300) & 0xFFFF, 0, 0x7FFF, 0x8000, self.r16()]))
        ram.wr(80, 2, rng.choice([0, 2, rng.getrandbits(16)]))                # the null node (no part matched)
        for off in (68, 72, 76):
            ram.wr(off, 4, rng.getrandbits(32))
        st = rng.choice([4, 4, 0, 5, 0x7F, rng.getrandbits(7)])
        ram.wr(0x80068A74, 4, A + 0x1F00)
        ram.wr(A + 0x1F00, 4, (rng.getrandbits(32) & ~(0x7F << 7)) | (st << 7))
        ram.wr(self.CHARS + 5 * 616 + 564, 4, rng.choice([A + 0x100, A + 0x100, A + 0x100, 0, A + 0x180, rng.getrandbits(32)]))
        for i in range(12):
            b = self.POOL + 20 * i
            for off in (0, 2, 4):
                ram.wr(b + off, 2, rng.choice([rng.randrange(-300, 300) & 0xFFFF, rng.randrange(-30, 30) & 0xFFFF, self.r16(), 0]))
            ram.wr(b + 6, 2, rng.choice([0, 0x400, rng.getrandbits(16)]))
            for off in (8, 9, 10):
                ram.wr(b + off, 1, rng.getrandbits(8))
            ram.wr(b + 11, 1, self.mode_byte())
            ram.wr(b + 12, 4, rng.choice([0, 1, 0x40, 0x100, 0x400, 0x1000, rng.getrandbits(32), rng.randrange(0, 0x800)]))
        return ram, racer

    def test_racer_ring_sprites_draw(self):
        rng = self.rng
        seen = set()
        for k in range(4500):
            sp = self.sp_choice()
            kind = rng.choice(['ok'] * 12 + ['char', 'bit2', 'bit0', 'flag'])
            ram, racer = self.ring_world(sp, kind)
            ram.ws = rng.random() < 0.1
            try:
                r = self.chk(ram, 0x800382F4, (racer,), "mmr_racer_ring_sprites_draw", "b19b_racer_ring_sprites_draw", cargs=(sp, racer), sp=sp, spy=True,
                             ignore=((sp - 128 - 0x100, sp - 128), (sp - 32, sp)))
            except AssertionError as e:
                raise AssertionError("%s [sp %08X kind %s]" % (e, sp, kind))
            seen.add((kind, r is None))
        for kind in ('char', 'bit2', 'bit0', 'flag'):
            self.assertIn((kind, False), seen)
        self.assertIn(('ok', False), seen)
        self.assertTrue(any(s[1] for s in seen), "no case declined")
        self.assert_all_executed("b19b_racer_ring_sprites_draw", 0x800382F4)

    def test_racer_ring_sprites_draw_exits(self):
        """Which exit the original takes (v0 of each: 5, 0, 0, 2, the word at 76, 0) and that the C reaches each of them."""
        rng = self.rng
        A = self.AREA
        want_exit = set()
        for k in range(1500):
            sp = self.sp_choice()
            kind = rng.choice(['ok', 'char', 'bit2', 'bit0', 'flag', 'ok'])
            ram, racer = self.ring_world(sp, kind)
            ram.pgxp = False
            hit = ram.rd(racer + 740, 4)
            out = ctypes.c_uint32(0xDEAD)
            probe = ram.copy()
            r = self.c("mmr_racer_ring_sprites_draw")(ctypes.byref(probe.guest()), sp, racer, ctypes.byref(out))
            if r == 1:
                want_exit.add((kind, out.value if out.value in (5, 2) else ('other' if out.value else 0)))
            self.chk(ram, 0x800382F4, (racer,), "mmr_racer_ring_sprites_draw", "b19b_racer_ring_sprites_draw_exits", cargs=(sp, racer), sp=sp, spy=True,
                     ignore=((sp - 128 - 0x100, sp - 128), (sp - 32, sp)))
        for key in (('char', 5), ('flag', 2), ('bit2', 0), ('bit0', 0), ('ok', 0)):
            self.assertIn(key, want_exit)

    def test_racer_ring_sprites_draw_6021(self):
        """A 6021 reaching FixMul inside RotMatrixYXZ (the angle of +0x13E): the C declines, writes nothing and leaves the GTE as it was."""
        rng = self.rng
        declined = 0
        for k in range(600):
            sp = self.sp_choice()
            ram, racer = self.ring_world(sp, 'flag' if False else 'ok')
            ram.pgxp = False
            ram.wr(ram.rd(racer + 740, 4) + 56, 4, (3 << 26))
            self.sin_poison(ram)
            ram.wr(racer + 318, 2, rng.choice([0, 1, 0x400, 0xFFF]))
            r = self.chk(ram, 0x800382F4, (racer,), "mmr_racer_ring_sprites_draw", "b19b_racer_ring_sprites_draw_6021", cargs=(sp, racer), sp=sp, spy=True,
                         ignore=((sp - 128 - 0x100, sp - 128), (sp - 32, sp)))
            declined += r is None
        self.assertGreater(declined, 20)

    def test_zz_credits(self):
        """Mean instruction count of each original over the cases above (the `credit` of the table): printed, and sane."""
        import json
        credits = {}
        for tag, counts in sorted(self.icounts.items()):
            if tag.startswith("b19b_") and not tag.endswith(("_late", "_exits", "_6021")):
                mean = sum(counts) / len(counts)
                self.assertGreater(mean, 0)
                credits[tag[5:]] = round(mean)
                print("CREDIT %s %d (%d cases)" % (tag, round(mean), len(counts)))
        for tag, (declined, taken) in sorted(self.outcomes.items()):
            if tag.startswith("b19b_"):
                print("OUTCOME %s declined %d taken %d" % (tag, declined, taken))
        if os.environ.get("MMR_CREDITS_OUT"):
            with open(os.environ["MMR_CREDITS_OUT"], "w") as fh:
                json.dump(credits, fh)


BATCH19C_ENTRIES = {0: 0x80031F6C, 1: 0x80031FC4, 2: 0x8003201C, 3: 0x800320B0, 4: 0x80032068, 7: 0x800321F0, 9: 0x800322E8, 10: 0x8003268C,
                    11: 0x800326D0, 12: 0x8003276C}


@unittest.skipUnless(CC, "no C compiler")
@unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
class DecompBatch19c(_OriginalVsC, unittest.TestCase):
    """Batch 19, group 19c: the ten emitter kind presets (EmitterKind0, 1, 2, 3, 4, 7, 9, 10, 11 and 12 Preset, all EXE) against the original
    instructions. They call nothing and cannot decline. Each case compares all 32 registers at the return (the C returns v0, v1 and a1; every
    other register must be as the caller had it) and every byte of RAM, on random record contents (words with all the bit patterns that matter to the
    masks: 0, all ones, the low byte, the halves, the bits the preset sets and clears), records in the KSEG0 / KSEG1 / KUSEG mirrors, and the kinds the
    table does not hold (the C returns 0 and touches nothing)."""

    c = DecompBatch5.c
    fill = DecompBatch8.fill
    AREA = 0x80140000
    WORDS = (0, 0xFFFFFFFF, 0x80000000, 1, 0xF, 0xF0, 0xFF, 0x20, 0x100, 0xFFFF0000, 0x0000FFFF, 0x7FFFFFFF, 0xFFFFFF0F, 0x200000, 0x100000,
             0x8000000, 0x0F0F0F0F, 0xF0F0F0F0, 0x00FF00FF)
    icount = {}

    def fresh(self):
        ram = self.base.copy()
        return ram

    def record(self, ram, rec):
        """Random contents over the 0x60 bytes of the record and 0x20 bytes either side (a neighbour must stay as it was)."""
        rng = self.rng
        for off in range(-0x20, 0x80, 4):
            ram.wr(rec + off, 4, rng.choice(self.WORDS) if rng.random() < 0.6 else rng.getrandbits(32))

    def regs(self):
        rng = self.rng
        return {k: rng.choice((0, 0xFFFFFFFF, rng.getrandbits(32), rng.getrandbits(32))) for k in range(1, 29) if k not in (4,)}

    def one(self, kind, rec, ram=None, regs=None):
        ram = ram or self.fresh()
        self.record(ram, rec)
        regs = self.regs() if regs is None else regs
        entry = BATCH19C_ENTRIES[kind]
        ref = ram.copy()
        out = []
        counter = []
        v0 = run_mips(ref, entry, (rec,), regs=regs, regs_out=out, counter=counter, limit=200, v0=regs.get(2, 0), trace=self.covered.setdefault(kind, set()))
        self.icount.setdefault(kind, []).append(counter[0])
        got = ram.copy()
        r2, r3, r5 = (ctypes.c_uint32(regs.get(2, 0)), ctypes.c_uint32(regs.get(3, 0)), ctypes.c_uint32(regs.get(5, 0)))
        done = self.c("mmr_emitter_preset")(ctypes.byref(got.guest()), kind, rec, ctypes.byref(r2), ctypes.byref(r3), ctypes.byref(r5))
        self.assertEqual(done, 1)
        self.assertEqual(got.m == ref.m, True, "memory differs: kind %d rec %08X" % (kind, rec))
        self.assertEqual((got.gx.d, got.gx.c), (ref.gx.d, ref.gx.c))
        self.assertEqual((r2.value, r3.value, r5.value), (out[2], out[3], out[5]), "v0 v1 a1: kind %d rec %08X" % (kind, rec))
        self.assertEqual(v0, out[2])
        for k in range(1, 32):
            if k not in (2, 3, 5):
                want = {4: rec, 29: 0x801F0000, 31: SENTINEL}.get(k, regs.get(k, 0)) & 0xFFFFFFFF
                self.assertEqual(out[k], want, "register %d changed by the original, kind %d" % (k, kind))
        return ram, got, out

    def test_every_kind_random(self):
        rng = self.rng
        for kind in BATCH19C_ENTRIES:
            for _ in range(250):
                rec = self.AREA + 4 * rng.randrange(0x20, 0x4000)
                self.one(kind, rec)

    def test_mirrors_and_edges(self):
        """The record in the KSEG1 and KUSEG mirrors and near both ends of RAM (aligned: every kind stores a word, an unaligned one traps in the original)."""
        rng = self.rng
        for kind in BATCH19C_ENTRIES:
            for rec in (0xA0140000, 0x00140000, 0x80100100, 0xA01F0000 - 0x100, 0x801FFF00, 0x80000100, 0x80000000 + 0x200, 0x801EFF00):
                self.one(kind, rec + 4 * rng.randrange(0, 8))

    def test_record_overlaps_the_flag_word(self):
        """Every field is a separate address: the neighbours of the record keep their value (checked with the full memory compare above); here the
        half +0x4E is the upper half of the word +0x4C, which the preset reads back after storing it."""
        rng = self.rng
        for kind in BATCH19C_ENTRIES:
            for w in (0, 0xFFFFFFFF, 0x12345678, 0xFFFF0000, 0x0000FFFF):
                ram = self.fresh()
                rec = self.AREA + 0x400
                self.record(ram, rec)
                ram.wr(rec + 76, 4, w)
                ref = ram.copy()
                out = []
                run_mips(ref, BATCH19C_ENTRIES[kind], (rec,), regs=self.regs(), regs_out=out, limit=200)
                got = ram.copy()
                r = [ctypes.c_uint32(0), ctypes.c_uint32(0), ctypes.c_uint32(0)]
                self.c("mmr_emitter_preset")(ctypes.byref(got.guest()), kind, rec, *[ctypes.byref(x) for x in r])
                self.assertEqual(got.rd(rec + 76, 4), ref.rd(rec + 76, 4))
                self.assertEqual(got.m == ref.m, True)

    def test_unknown_kinds_do_nothing(self):
        rng = self.rng
        for kind in (5, 6, 8, 13, 14, 26, 27, 63, 64, 0xFFFFFFFF, 0x80000000):
            ram = self.fresh()
            rec = self.AREA + 0x800
            self.record(ram, rec)
            got = ram.copy()
            r = [ctypes.c_uint32(0x11111111), ctypes.c_uint32(0x22222222), ctypes.c_uint32(0x33333333)]
            done = self.c("mmr_emitter_preset")(ctypes.byref(got.guest()), kind, rec, *[ctypes.byref(x) for x in r])
            self.assertEqual(done, 0)
            self.assertEqual(got.m == ram.m, True)
            self.assertEqual([x.value for x in r], [0x11111111, 0x22222222, 0x33333333])

    def test_a1_left_alone_for_10_and_12(self):
        """The original never writes a1 in kinds 10 and 12 (it is the caller's value on return), and writes it in every other kind."""
        rng = self.rng
        for kind in BATCH19C_ENTRIES:
            ram = self.fresh()
            rec = self.AREA + 0x100
            self.record(ram, rec)
            out = []
            regs = self.regs()
            regs[5] = 0xA1A1A1A1
            run_mips(ram, BATCH19C_ENTRIES[kind], (rec,), regs=regs, regs_out=out, limit=200)
            self.assertEqual(out[5] == 0xA1A1A1A1, kind in (10, 12), kind)

    def test_all_instructions_run(self):
        for kind, entry in BATCH19C_ENTRIES.items():
            if kind not in self.covered:
                self.one(kind, self.AREA + 0x100)
            self.assert_all_executed(kind, entry)

    def test_zz_credits(self):
        """The credit of each row is the original's straight-line length (every case runs it all): the rows of mmr_decomp.c carry exactly that."""
        import re
        with open(os.path.join(REPO, "mods", "plugins", "mmr_decomp.c")) as fh:
            src = fh.read()
        rows = {int(a, 16): int(c) for a, label, c in re.findall(r"\{0x([0-9A-F]{8})u, \"(b19c_\w+)\", ov_\w+, NULL, (\d+)\}", src)}
        self.assertEqual(sorted(rows), sorted(BATCH19C_ENTRIES.values()))
        for kind, entry in BATCH19C_ENTRIES.items():
            counts = self.icount.get(kind)
            if not counts:
                self.one(kind, self.AREA + 0x100)
                counts = self.icount[kind]
            self.assertEqual(set(counts), {rows[entry]}, kind)
            print("CREDIT b19c_emitter_kind%d_preset %d" % (kind, rows[entry]))


BATCH20A_ENTRIES = {8: 0x80032244, 15: 0x80032100, 16: 0x80032174, 18: 0x8003237C, 19: 0x800323CC, 20: 0x80032468, 22: 0x80032508, 24: 0x80032628,
                    26: 0x800327AC}


@unittest.skipUnless(CC, "no C compiler")
@unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
class DecompBatch20a(_OriginalVsC, unittest.TestCase):
    """Batch 20, group 20a: the nine remaining emitter kind presets (EmitterKind8, 15, 16, 18, 19, 20, 22, 24 and 26 Preset, all EXE) against the
    original instructions. Same method as batch 19c: all 32 registers at the return (the C returns v0, v1 and the a1 / a2 the original writes; every other
    register is as the caller had it), every byte of RAM, random record contents, the KSEG0 / KSEG1 / KUSEG mirrors, the kinds the table does not hold.
    Kind 8 has its own function and two paths (count word bits 0xF00 equal to 0x200 or not)."""

    c = DecompBatch5.c
    fill = DecompBatch8.fill
    AREA = DecompBatch19c.AREA
    fresh = DecompBatch19c.fresh
    record = DecompBatch19c.record
    regs = DecompBatch19c.regs
    ENTRIES = BATCH20A_ENTRIES
    WORDS = DecompBatch19c.WORDS + (0x200, 0x300, 0x100, 0xF00, 0x2F0, 0x0200020F, 0x280000, 0x80000, 0x200000, 0xFFD7FFFF, 0xFFEFFFFF)
    icount = {}
    covered = {}

    def run_c(self, kind, got, rec, regs):
        r = [ctypes.c_uint32(regs.get(2, 0)), ctypes.c_uint32(regs.get(3, 0)), ctypes.c_uint32(regs.get(5, 0)), ctypes.c_uint32(regs.get(6, 0))]
        if kind == 8:
            done = self.c("mmr_emitter_kind8_preset")(ctypes.byref(got.guest()), rec, *[ctypes.byref(x) for x in r[:3]])
            return done, [r[0].value, r[1].value, r[2].value, r[3].value]
        done = self.c("mmr_emitter_preset_b")(ctypes.byref(got.guest()), kind, rec, *[ctypes.byref(x) for x in r])
        return done, [r[0].value, r[1].value, r[2].value, r[3].value]

    def one(self, kind, rec, ram=None, regs=None):
        if ram is None:
            ram = self.fresh()
            self.record(ram, rec)
        regs = self.regs() if regs is None else regs
        entry = self.ENTRIES[kind]
        ref = ram.copy()
        out = []
        counter = []
        v0 = run_mips(ref, entry, (rec,), regs=regs, regs_out=out, counter=counter, limit=200, v0=regs.get(2, 0), trace=self.covered.setdefault(kind, set()))
        w = ram.rd(rec + 76, 4)
        path = 0 if kind != 8 else (1 if (w & 0xF00) == 0x200 else 2)
        self.icount.setdefault((kind, path), []).append(counter[0])
        got = ram.copy()
        done, (r2, r3, r5, r6) = self.run_c(kind, got, rec, regs)
        if kind == 8:
            self.assertEqual(done, path)
        else:
            self.assertEqual(done & 1, 1)
        self.assertEqual(got.m == ref.m, True, "memory differs: kind %d rec %08X" % (kind, rec))
        self.assertEqual((got.gx.d, got.gx.c), (ref.gx.d, ref.gx.c))
        # the C writes a1 / a2 only when it says so (bits 2 and 4 of the return value); the others stay as the caller had them
        if kind == 8:
            ga1, ga2 = r5, regs.get(6, 0) & 0xFFFFFFFF
        else:
            ga1 = r5 if done & 2 else regs.get(5, 0) & 0xFFFFFFFF
            ga2 = r6 if done & 4 else regs.get(6, 0) & 0xFFFFFFFF
        self.assertEqual((r2, r3, ga1, ga2), (out[2], out[3], out[5], out[6]), "v0 v1 a1 a2: kind %d rec %08X" % (kind, rec))
        self.assertEqual(v0, out[2])
        for k in range(1, 32):
            if k not in (2, 3, 5, 6):
                want_k = {4: rec, 29: 0x801F0000, 31: SENTINEL}.get(k, regs.get(k, 0)) & 0xFFFFFFFF
                self.assertEqual(out[k], want_k, "register %d changed by the original, kind %d" % (k, kind))
        return ram, got, out

    def test_every_kind_random(self):
        rng = self.rng
        for kind in self.ENTRIES:
            for _ in range(250):
                rec = self.AREA + 4 * rng.randrange(0x20, 0x4000)
                self.one(kind, rec)

    def test_mirrors_and_edges(self):
        rng = self.rng
        for kind in self.ENTRIES:
            for rec in (0xA0140000, 0x00140000, 0x80100100, 0xA01F0000 - 0x100, 0x801FFF00, 0x80000100, 0x80000000 + 0x200, 0x801EFF00):
                self.one(kind, rec + 4 * rng.randrange(0, 8))

    def test_kind8_both_paths_and_the_count_word(self):
        """The branch reads bits 0xF00 of the count word: 0x200 takes path 1 (and only exactly 0x200: 0x100, 0x300, 0xA00, 0x600 do not)."""
        for w in (0x200, 0x2F0, 0xFFFFF2FF & ~0xD00, 0x100, 0x300, 0xA00, 0x600, 0xE00, 0xF00, 0, 0xFFFFFFFF, 0x12345278, 0x1234A278):
            for rec in (self.AREA + 0x40, 0xA0140440):
                ram = self.fresh()
                self.record(ram, rec)
                ram.wr(rec + 76, 4, w)
                self.one(8, rec, ram=ram)
        paths = set(p for (k, p) in self.icount if k == 8)
        self.assertEqual(paths, {1, 2})

    def test_record_overlaps_the_count_word(self):
        """The half +0x4E (kinds 19, 24) is the upper half of the count word +0x4C, stored before the word is read back; the half +0x50 (16, 22) is not."""
        for kind in self.ENTRIES:
            for w in (0, 0xFFFFFFFF, 0x12345678, 0xFFFF0000, 0x0000FFFF, 0x00000200):
                ram = self.fresh()
                rec = self.AREA + 0x400
                self.record(ram, rec)
                ram.wr(rec + 76, 4, w)
                self.one(kind, rec, ram=ram)

    def test_unknown_kinds_do_nothing(self):
        for kind in (0, 1, 5, 6, 7, 9, 10, 12, 13, 14, 17, 21, 23, 25, 27, 63, 64, 0xFFFFFFFF, 0x80000000):
            ram = self.fresh()
            rec = self.AREA + 0x800
            self.record(ram, rec)
            got = ram.copy()
            r = [ctypes.c_uint32(0x11111111), ctypes.c_uint32(0x22222222), ctypes.c_uint32(0x33333333), ctypes.c_uint32(0x44444444)]
            done = self.c("mmr_emitter_preset_b")(ctypes.byref(got.guest()), kind, rec, *[ctypes.byref(x) for x in r])
            self.assertEqual(done, 0)
            self.assertEqual(got.m == ram.m, True)
            self.assertEqual([x.value for x in r], [0x11111111, 0x22222222, 0x33333333, 0x44444444])

    def test_registers_left_alone(self):
        """Which of a1 / a2 the original writes: a1 in 15 16 19 22 24 26, a2 in 15 16 22 26; kind 8 writes a1 and never a2 (the C bit mask says the same)."""
        want_a1 = {8: True, 15: True, 16: True, 18: False, 19: True, 20: False, 22: True, 24: True, 26: True}
        want_a2 = {8: False, 15: True, 16: True, 18: False, 19: False, 20: False, 22: True, 24: False, 26: True}
        for kind in self.ENTRIES:
            ram = self.fresh()
            rec = self.AREA + 0x100
            self.record(ram, rec)
            out = []
            regs = self.regs()
            regs[5] = 0xA1A1A1A1
            regs[6] = 0xA2A2A2A2
            run_mips(ram, self.ENTRIES[kind], (rec,), regs=regs, regs_out=out, limit=200)
            self.assertEqual(out[5] != 0xA1A1A1A1, want_a1[kind], ("a1", kind))
            self.assertEqual(out[6] != 0xA2A2A2A2, want_a2[kind], ("a2", kind))
            if kind != 8:
                ram2 = self.fresh()
                self.record(ram2, rec)
                done, _ = self.run_c(kind, ram2, rec, regs)
                self.assertEqual(bool(done & 2), want_a1[kind])
                self.assertEqual(bool(done & 4), want_a2[kind])

    def test_all_instructions_run(self):
        for kind, entry in self.ENTRIES.items():
            if kind not in self.covered:
                self.one(kind, self.AREA + 0x100)
            if kind == 8:                                                  # both paths of the branch
                for w in (0x200, 0):
                    ram = self.fresh()
                    ram.wr(self.AREA + 0x100 + 76, 4, w)
                    self.one(8, self.AREA + 0x100, ram=ram)
            self.assert_all_executed(kind, entry)

    def test_zz_credits(self):
        """The credit of each row is the original's straight-line length (kind 8: the mean of its two paths, rounded up)."""
        import re
        with open(os.path.join(REPO, "mods", "plugins", "mmr_decomp.c")) as fh:
            src = fh.read()
        rows = {int(a, 16): int(c) for a, label, c in re.findall(r"\{0x([0-9A-F]{8})u, \"(b20a_\w+)\", ov_\w+, NULL, (\d+)\}", src)}
        self.assertEqual(sorted(rows), sorted(self.ENTRIES.values()))
        for kind, entry in self.ENTRIES.items():
            if kind == 8:
                for rec, w in ((self.AREA + 0x100, 0x200), (self.AREA + 0x100, 0)):
                    ram = self.fresh()
                    ram.wr(rec + 76, 4, w)
                    self.one(8, rec, ram=ram)
                lens = {p: set(self.icount[(8, p)]) for p in (1, 2)}
                self.assertEqual([len(v) for v in lens.values()], [1, 1], lens)
                a, b = (list(lens[1])[0], list(lens[2])[0])
                self.assertEqual(rows[entry], (a + b + 1) // 2, (a, b))
                print("CREDIT b20a_emitter_kind8_preset %d (paths %d, %d)" % (rows[entry], a, b))
                continue
            if (kind, 0) not in self.icount:
                self.one(kind, self.AREA + 0x100)
            self.assertEqual(set(self.icount[(kind, 0)]), {rows[entry]}, kind)
            print("CREDIT b20a_emitter_kind%d_preset %d" % (kind, rows[entry]))


BATCH20B_ENTRIES = {"racer_ai_speed_zone": 0x80093688, "racing_node_at": 0x80029504, "ai_level_from_circuit": 0x8002E990, "bsp_node_edge": 0x8001ADE0,
                    "anim_init": 0x80024F80}


@unittest.skipUnless(CC, "no C compiler")
@unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
class DecompBatch20b(_OriginalVsC, unittest.TestCase):
    """Batch 20, group 20b: RacerAiSpeedZone (GAME.BIN), RacingNodeAt, AiLevelFromCircuit, BspNodeEdge and AnimInit (EXE) against the original
    instructions, callees included (StateGet, StatePending, RacerSetMoveMode, FloorFind and its callees run as the original code in the interpreter).
    Every case compares every byte of RAM (the dead frames of the original apart) and the registers the C hands back (v0 / v1 / a0 / a1 where a caller can
    read them); the cases where the C declines are checked against the original (it traps on an `add`, never returns, or is a path the C does not know).
    The jump table of RacerAiSpeedZone is also permuted over its five handlers. BspNodeEdge: the three `add`s are made to overflow one by one."""

    c = DecompBatch5.c
    fill = DecompBatch8.fill
    noise = DecompBatch11.noise
    r16 = DecompBatch11.r16
    v32 = DecompBatch11.v32
    H16 = DecompBatch11.H16
    floor_world = DecompBatch13.floor_world
    chk = DecompBatch13.chk
    AREA = 0x80140000
    LIMIT = 120000
    KEEP = 0xCAFE0001
    SP = 0x801F0000
    RAM_END = Ram.SIZE
    outcomes = {}
    icount = {}
    covered = {}
    STATE = 0x80065A0C
    CTX = 0x800BE434
    TABLE = 0x80085368
    HANDLERS = {0x80093750: 8, 0x8009375C: 3, 0x80093768: 4, 0x80093774: 5, 0x80093780: 1}

    def rregs(self, drop=(4,)):
        """Random values for the registers the caller may have set (not sp, ra, nor the arguments)."""
        rng = self.rng
        return {k: rng.choice((0, 0xFFFFFFFF, rng.getrandbits(32), rng.getrandbits(32))) for k in range(1, 29) if k not in drop}

    def orig(self, ram, tag, entry, args, regs=None, sp=None, trap=True):
        """The original on a copy of `ram`: (memory image, registers, instruction count), or None where it traps / never returns."""
        ref = ram.copy()
        out, cnt = [], []
        try:
            run_mips(ref, entry, args, regs=regs, regs_out=out, counter=cnt, limit=self.LIMIT, trap=trap, sp=self.SP if sp is None else sp,
                     v0=(regs or {}).get(2, 0), trace=self.covered.setdefault(tag, set()))
        except AssertionError:
            return None
        self.icount.setdefault(tag, []).append(cnt[0])
        return ref, out, cnt[0]

    def same_memory(self, ref, got, what, sp=None):
        """The original's own frame (and its callees' below it) is dead; everything else must be identical."""
        sp = self.SP if sp is None else sp
        lo, hi = (sp - 0x400) & 0x1FFFFF, sp & 0x1FFFFF
        ref.m[lo:hi] = got.m[lo:hi]
        diff = [i for i in range(0, Ram.SIZE, 4) if ref.m[i:i + 4] != got.m[i:i + 4]][:4] if ref.m != got.m else []
        self.assertEqual(ref.m == got.m, True, "memory differs %s at %s" % (what, ["%08X: want %08X have %08X" % (
            0x80000000 + i, int.from_bytes(ref.m[i:i + 4], "little"), int.from_bytes(got.m[i:i + 4], "little")) for i in diff]))
        self.assertEqual((got.gx.d, got.gx.c), (ref.gx.d, ref.gx.c), "GTE words differ " + what)

    def others_kept(self, out, regs, changed, sp=None, what=""):
        """Every register the original does not write is as the caller had it (the C has no business with them)."""
        for k in range(1, 32):
            if k in changed:
                continue
            want = {29: self.SP if sp is None else sp, 31: SENTINEL}.get(k, (regs or {}).get(k, 0)) & 0xFFFFFFFF
            self.assertEqual(out[k], want, "register %d changed by the original %s" % (k, what))

    # ---- AnimInit ----

    def anim_case(self, inst, model, flags, tracks, regs=None):
        ram = self.base.copy()
        self.fill(ram, self.AREA, 0x800)
        ram.wr(inst + 56, 4, flags)
        ram.wr(inst + 8, 4, model)
        ram.wr(model + 524, 4, tracks)
        regs = self.rregs() if regs is None else regs
        o = self.orig(ram, "anim_init", BATCH20B_ENTRIES["anim_init"], (inst,), regs=regs)
        self.assertIsNotNone(o)
        ref, out, _ = o
        got = ram.copy()
        v0, v1, a0 = ctypes.c_uint32(0), ctypes.c_uint32(0), ctypes.c_uint32(0)
        self.c("mmr_anim_init")(ctypes.byref(got.guest()), inst, ctypes.byref(v0), ctypes.byref(v1), ctypes.byref(a0))
        self.same_memory(ref, got, "inst %08X model %08X" % (inst, model))
        self.assertEqual((v0.value, v1.value, a0.value), (out[2], out[3], out[4]), "v0 v1 a0 inst %08X model %08X flags %08X tracks %08X" % (inst, model, flags, tracks))
        self.assertEqual(out[5], inst & 0xFFFFFFFF)                                  # a1 = inst: what the plugin adapter sets
        self.others_kept(out, regs, (2, 3, 4, 5), what="AnimInit")
        return ref

    def test_anim_init(self):
        rng = self.rng
        A = self.AREA
        flags_set = (0, 0xFFFFFFFF, 0x2, 0x00040000, 0x02000000, 0xFE03FFFF, 0x01FC0000, 0xFFFF0002, 0x0000FFFD, rng.getrandbits(32), 0x80000000, 0x00640002)
        for k in range(1500):
            inst = A + 4 * rng.randrange(0, 40)
            model = A + 0x200 + 4 * rng.randrange(0, 40)
            tracks = rng.choice((0, 0, 0, 1, 2, 0xFFFFFFFF, rng.getrandbits(32), 0x10000))
            self.anim_case(inst, model, rng.choice(flags_set) if rng.random() < 0.6 else rng.getrandbits(32), tracks)
        tracked = [0, 0]
        for _ in range(200):
            inst = A + 4 * rng.randrange(0, 40)
            model = A + 0x200 + 4 * rng.randrange(0, 40)
            ref = self.anim_case(inst, model, rng.getrandbits(32), rng.choice((0, 5)))
            tracked[ref.rd(model + 524, 4) != 0] += 1
        self.assertTrue(min(tracked) > 20)
        self.assert_all_executed("anim_init", BATCH20B_ENTRIES["anim_init"])

    def test_anim_init_overlaps(self):
        """The model's word +0x20C overlaps the instance (read after the stores): its flag word, the words the function clears, the halves it clears
        later; the model is the instance itself; the instance is in the KSEG1 / KUSEG mirror."""
        rng = self.rng
        A = self.AREA + 0x100
        for off in (56, 60, 64, 68, 72, 74, 78, 80, 82, 8, 0, 4, 52):
            for flags in (0, 0xFFFFFFFF, 0x2, rng.getrandbits(32)):
                self.anim_case(A, A + off - 524, flags, rng.choice((0, 1, rng.getrandbits(32))))
        for flags in (0, 0xFFFFFFFF, 0x2):
            self.anim_case(A, A - 8, flags, 0)
            self.anim_case(A, A, flags, 5)
        for inst in (0xA0140100, 0x00140100, 0x80140100):
            self.anim_case(inst, 0xA0140300 if inst & 0x20000000 else 0x80140300, rng.getrandbits(32), 0)
            self.anim_case(inst, 0x00140300, rng.getrandbits(32), 7)

    # ---- AiLevelFromCircuit ----

    def ai_case(self, word, ram=None, regs=None):
        ram = ram or self.base.copy()
        self.fill(ram, self.STATE + 0x20, 0x400)
        ram.wr(self.STATE + 4, 4, word)
        regs = self.rregs(drop=()) if regs is None else regs
        o = self.orig(ram, "ai_level_from_circuit", BATCH20B_ENTRIES["ai_level_from_circuit"], (), regs=regs)
        self.assertIsNotNone(o)
        ref, out, cnt = o
        got = ram.copy()
        r = [ctypes.c_uint32(0) for _ in range(4)]
        self.c("mmr_ai_level_from_circuit")(ctypes.byref(got.guest()), *[ctypes.byref(x) for x in r])
        self.same_memory(ref, got, "word %08X" % word)
        self.assertEqual([x.value for x in r], [out[2], out[3], out[4], out[5]], "v0 v1 a0 a1 for word %08X" % word)
        self.others_kept(out, regs, (2, 3, 4, 5), what="AiLevelFromCircuit")
        return ref

    def test_ai_level_every_circuit_and_range(self):
        rng = self.rng
        for circuit in range(64):
            for i, n in ((0, 4), (1, 5), (2, 3), (14, 15), (0, 15), (3, 3), (5, 2)):
                w = (rng.getrandbits(32) & ~0x1FFFF & 0xFFFFFFFF) | (i << 13) | (n << 9) | circuit
                ref = self.ai_case(w)
                if i < n:
                    want = 4 if circuit >= 28 and circuit < 32 else 3 if 20 <= circuit < 28 else 2 if 12 <= circuit < 20 else 1 if 4 <= circuit < 12 else 0
                    for p in range(i, n):
                        self.assertEqual(ref.rd(self.STATE + 80 + 48 * p, 1), want, (circuit, p))
        for _ in range(1500):
            self.ai_case(rng.getrandbits(32))
        for w in (0, 0xFFFFFFFF, 0x1E00, 0x0001E000 | 0x3F, 0x0001E000, 0x0001FFFF, 0x0000E000 | 0x1E00 | 0x1F):
            self.ai_case(w)

    def test_ai_level_all_instructions_run(self):
        self.ai_case((0 << 13) | (4 << 9) | 30)
        self.ai_case((5 << 13) | (4 << 9) | 30)
        for c in (3, 11, 19, 27, 31, 32):
            self.ai_case((1 << 13) | (3 << 9) | c)
        self.assert_all_executed("ai_level_from_circuit", BATCH20B_ENTRIES["ai_level_from_circuit"])

    # ---- BspNodeEdge ----

    def bsp_case(self, a, b, base, node, ram=None, regs=None, expect=None):
        ram = ram or self.base.copy()
        regs = self.rregs(drop=(4, 5, 6, 7)) if regs is None else regs
        regs.update({4: a, 5: b, 6: base, 7: node})
        o = self.orig(ram, "bsp_node_edge", BATCH20B_ENTRIES["bsp_node_edge"], (a, b, base, node), regs=regs)
        got = ram.copy()
        r = self.c("mmr_bsp_node_edge")(ctypes.byref(got.guest()), a, b, base, node)
        if o is None:                                    # the original traps on an add: the C declines and writes nothing
            self.assertEqual(r, 0, "must decline: %s" % [hex(x) for x in (a, b, base, node)])
            self.assertEqual(got.m == ram.m, True)
            return None
        ref, out, _ = o
        self.assertEqual(r, 1, "declined where the original runs: %s" % [hex(x) for x in (a, b, base, node)])
        self.same_memory(ref, got, "bsp %s" % [hex(x) for x in (a, b, base, node)])
        self.others_kept(out, regs, tuple(range(2, 4)) + tuple(range(8, 16)), what="BspNodeEdge")       # v0 v1 t0..t7 are scratch
        return ref

    def bsp_world(self, ram, idx=None, hi=None):
        rng = self.rng
        A = self.AREA
        self.fill(ram, A, 0x600)
        idx = rng.randrange(0, 0x80) if idx is None else idx
        hi = rng.getrandbits(16) if hi is None else hi
        node = A + 0x400 + 4 * rng.randrange(0, 8)
        ram.wr(node, 4, (hi << 16) | idx)
        return node, idx

    def test_bsp_node_edge_random(self):
        rng = self.rng
        A = self.AREA
        rows = set()
        for k in range(2500):
            ram = self.base.copy()
            hi = rng.getrandbits(16) if k % 3 else (rng.choice((0, 1, 2, 3, 0x40, 0x41, 0x42, 0x43)) | (rng.getrandbits(16) & 0xFFBC))
            node, idx = self.bsp_world(ram, hi=hi)
            v = A + 0x80 + 4 * rng.randrange(0, 40)
            base = (v - 4 * idx) & 0xFFFFFFFF
            a = A + 0x300 + 4 * rng.randrange(0, 16)
            b = A + 0x340 + 4 * rng.randrange(0, 16)
            if rng.random() < 0.3:                      # the outputs on the vertices, on each other and on the node word
                a = rng.choice((v, v + 4, v - 4, v + 8, b, node, node - 8, v + rng.choice((0, 4, 8, 12, 16))))
            if rng.random() < 0.3:
                b = rng.choice((v, v + 4, v + 8, v + 12, a, a + 4, a - 4, a + 8, node, node - 4, node - 8, node - 12))
            ram.wr(node, 4, ram.rd(node, 4) if rng.random() < 0.9 else rng.getrandbits(32))
            if rng.random() < 0.1:                      # the node word itself is a vertex word
                base = (node - 4 * idx) & 0xFFFFFFFF
            ref = self.bsp_case(a & 0xFFFFFFFF, b & 0xFFFFFFFF, base, node, ram=ram)
            rows.add(((hi & 0x40) >> 4) | (hi & 3))
        self.assertEqual(rows, set(range(8)))
        self.assert_all_executed("bsp_node_edge", BATCH20B_ENTRIES["bsp_node_edge"])

    def test_bsp_node_edge_add_overflows(self):
        """Each of the three `add`s on its own: base + 4 * index, then that plus the first table offset (t4) and plus the second (t5). The table rows
        differ, so a row where only the second sum overflows exists; the original traps in each and the C declines without a write."""
        rng = self.rng
        A = self.AREA
        table = [(self.base.rd(0x8001ADA0 + 8 * r, 4), self.base.rd(0x8001ADA0 + 8 * r + 4, 4)) for r in range(8)]
        self.assertTrue(any(o0 != o1 for o0, o1 in table))
        seen = set()
        for r in range(8):
            hi = ((r & 4) << 4) | (r & 3)
            o0, o1 = table[r]
            for idx in (0, 1, 5, 0xFFFF):
                for delta in range(-12, 13, 4):
                    for _ in range(2):
                        ram = self.base.copy()
                        node, _x = self.bsp_world(ram, idx=idx, hi=hi | (rng.getrandbits(16) & 0xFFBC))
                        # v = base + 4 * idx near INT_MAX: the sums with the offsets overflow or not
                        v = (0x7FFFFFFF - (rng.choice((o0, o1, 0)) & 0x7FFFFFFF) + delta) & 0xFFFFFFFF
                        base = (v - 4 * idx) & 0xFFFFFFFF
                        s0 = (s32(base) + 4 * idx) > 0x7FFFFFFF
                        s1 = not s0 and s32(v) + s32(o0) > 0x7FFFFFFF
                        s2 = not s0 and not s1 and s32(v) + s32(o1) > 0x7FFFFFFF
                        res = self.bsp_case(A + 0x300, A + 0x340, base, node, ram=ram)
                        self.assertEqual(res is None, bool(s0 or s1 or s2), (hex(base), idx, r))
                        if s0 or s1 or s2:
                            seen.add((r, 0 if s0 else 1 if s1 else 2))
        self.assertTrue({0, 1, 2} <= {k for _, k in seen}, seen)

    def test_bsp_node_edge_mirrors_and_sign(self):
        rng = self.rng
        A = self.AREA
        for node, base in ((A + 0x400, A + 0x80), (0xA0140400, 0xA0140080), (0x00140400, 0x00140080)):
            for vals in ((0x80008000, 0x7FFF8000, 0x7FFF7FFF, 0xFFFF0001), (0, 0xFFFFFFFF, 0x12345678, 0x8000FFFF)):
                ram = self.base.copy()
                self.fill(ram, A, 0x600)
                ram.wr(node, 4, 0x00030000 | 0)
                for j, x in enumerate(vals):
                    ram.wr((base & 0x1FFFFF) + 0x80000000 + 4 * j, 4, x)
                    ram.wr((base & 0x1FFFFF) + 0x80000000 + 8 + 4 * j, 4, x ^ 0xFFFF0000)
                    ram.wr((base & 0x1FFFFF) + 0x80000000 + 16 + 4 * j, 4, ~x & 0xFFFFFFFF)
                self.bsp_case(A + 0x300, A + 0x340, base, node, ram=ram)

    # ---- RacingNodeAt ----

    def node_world(self, ram):
        rng = self.rng
        A = self.AREA
        nb = rng.choice([0, 1, 2, 3, 3, 4, 5, 6])
        blocks = self.floor_world(ram, nb, zero_cell=rng.random() < 0.08)
        self.fill(ram, A + 0x10000, 0x600)
        ram.wr(0x80065350, 4, rng.choice((A + 0x8000, A + 0x8000, A + 0x9000, 0, 0xFFFFFFF0, rng.getrandbits(32))))
        point = A + 0x40 * rng.randrange(0, 8)
        for j in range(3):
            ram.wr(point + 4 * j, 4, rng.choice([0, 10, 0xFFFFFFF0, rng.randrange(-200, 200) & 0xFFFFFFFF, self.v32()]))
        return blocks, point

    def node_case(self, ram, out, point, sp, pgxp_ok=True):
        r = self.chk(ram, BATCH20B_ENTRIES["racing_node_at"], (out, point), "mmr_racing_node_at", "racing_node_at", mode="out",
                     cargs=(sp, out, point), sp=sp, ignore=((sp - 0x300, sp),), pgxp_ok=pgxp_ok)
        return r

    def test_racing_node_at_random(self):
        rng = self.rng
        A = self.AREA
        seen = set()
        for k in range(3500):
            ram = self.base.copy()
            self.noise(ram)
            ram.pgxp = rng.random() < 0.04
            blocks, point = self.node_world(ram)
            out = rng.choice([0, 0, A + 0x1000 + 4 * rng.randrange(0, 4), A + 0x1000, A + 0x2000, point, point + 4, 0x80100000])
            sp = rng.choice([self.SP, self.SP, 0x80150000])
            if blocks and rng.random() < 0.4 and not ram.pgxp:
                # the output word on the cell the search finds: the flag byte is read after the word is cleared
                cell = ctypes.c_uint32(0)
                probe = ram.copy()
                if self.c("mmr_floor_find")(ctypes.byref(probe.guest()), sp - 48, point, sp - 32, 0, sp - 16, ctypes.byref(cell)) and cell.value:
                    out = ((cell.value & ~3) + rng.choice((0, 0, -4, 4))) & 0xFFFFFFFF
                    ram.wr(0x80065350, 4, rng.choice((A + 0x8000, (cell.value - 4 * rng.randrange(0, 20)) & 0xFFFFFFFF, out)))
            r = self.node_case(ram, out, point, sp)
            seen.add((len(blocks) > 0, r is None, r not in (None, 0)))
        self.assertTrue({(False, False, False), (True, True, False), (True, False, True), (True, False, False)} <= seen, seen)
        taken = self.outcomes["racing_node_at"]
        self.assertGreater(taken[1], 2000)
        self.assert_all_executed("racing_node_at", BATCH20B_ENTRIES["racing_node_at"])

    def test_racing_node_at_out_word(self):
        """With a cell found: out = 0 is not written; else the word is 1 when bit 1 of the cell's byte 0 is set and 0 otherwise."""
        rng = self.rng
        A = self.AREA
        got_cells = {0: 0, 1: 0}
        # a hand-made cell with each value of the flag bit
        for bit in (0, 2, 3, 0xFF, 0xFD):
            for out in (0, A + 0x1000):
                ram = self.base.copy()
                self.noise(ram)
                blocks, point = self.node_world(ram)
                cell = ctypes.c_uint32(0)
                for _try in range(60):
                    ram = self.base.copy()
                    self.noise(ram)
                    blocks, point = self.node_world(ram)
                    if blocks and self.c("mmr_floor_find")(ctypes.byref(ram.copy().guest()), self.SP - 48, point, self.SP - 32, 0, self.SP - 16, ctypes.byref(cell)) and cell.value:
                        break
                if not cell.value:
                    continue
                ram.wr(cell.value, 1, bit)
                ram.wr(A + 0x1000, 4, 0x55555555)
                self.node_case(ram, out, point, self.SP)
                got_cells[(bit >> 1) & 1] += 1
        self.assertTrue(got_cells[0] > 0 and got_cells[1] > 0, got_cells)

    def test_racing_node_at_declines(self):
        """PGXP on with blocks in the list: declined, nothing changed. A list of more than 400 blocks: declined (the original returns 0). A list that
        never ends: the original never returns."""
        rng = self.rng
        A = self.AREA
        for _ in range(60):
            ram = self.base.copy()
            self.noise(ram)
            ram.pgxp = True
            blocks, point = self.node_world(ram)
            self.node_case(ram, 0, point, self.SP)
        out = ctypes.c_uint32(0)
        ram = self.base.copy()
        n = 401
        for i in range(n):
            b = 0x80100000 + 0x20 * i
            ram.wr(b, 4, b + 0x20 if i + 1 < n else 0)
            ram.wr(b + 0xC2, 2, 0)
        ram.wr(0x80065050, 4, 0x80100000)
        probe = ram.copy()
        self.assertEqual(self.c("mmr_racing_node_at")(ctypes.byref(probe.guest()), self.SP, 0, A, ctypes.byref(out)), 0)
        self.assertTrue(probe.m == ram.m)
        o = self.orig(ram, "racing_node_at_long", BATCH20B_ENTRIES["racing_node_at"], (0, A))
        self.assertEqual(o[1][2], 0)                                     # the original runs it through
        ram.wr(0x80100000 + 0x20 * 399, 4, 0)
        probe = ram.copy()
        self.assertEqual(self.c("mmr_racing_node_at")(ctypes.byref(probe.guest()), self.SP, 0, A, ctypes.byref(out)), 1)
        self.assertEqual(out.value, 0)
        ram = self.base.copy()
        blocks = self.floor_world(ram, 3, cyclic=True)
        for b in blocks:
            ram.wr(b + 0xC2, 2, 0)
        probe = ram.copy()
        self.assertEqual(self.c("mmr_racing_node_at")(ctypes.byref(probe.guest()), self.SP, 0, A, ctypes.byref(out)), 0)
        self.assertTrue(probe.m == ram.m)
        self.assertIsNone(self.orig(ram, "racing_node_at_cyclic", BATCH20B_ENTRIES["racing_node_at"], (0, A)))

    # ---- RacerAiSpeedZone ----

    def zone_world(self, ram, mode=None):
        """A racer (0x400 random bytes) with the fields the function reads shaped so that every path is taken, and the state context 0x800BE434."""
        rng = self.rng
        A = self.AREA
        racer = A + 0x2000
        self.fill(ram, racer - 0x40, 0x480)
        flags = rng.getrandbits(32)
        flags = flags | 1 if rng.random() < 0.85 else flags & ~1
        ram.wr(racer + 0x31C, 4, flags)
        ram.wr(racer + 0x368, 1, 6 if rng.random() < 0.15 else rng.choice((0, 1, 2, 3, 5, 7, 8, rng.getrandbits(8))))
        slot = rng.choice((0, 1, 2, 5, 31, rng.randrange(0, 32)))
        ram.wr(racer + 0x336, 2, slot)
        h = rng.choice((17, 18, 19, 20, 21, 0, 16, 5, 22, 0xFFFF, 100, rng.randrange(0, 26), rng.randrange(14, 24), rng.getrandbits(16)))
        ram.wr(racer + 0x382, 2, h)
        ram.wr(racer + 0x320, 4, rng.getrandbits(32))
        entries = A + 0x5000
        ram.wr(self.CTX + 4, 4, entries)
        for s in range(40):
            st = rng.choice((21, 22, 0, 1, 20, 23, rng.randrange(128)))
            pe = rng.choice((21, 22, 0, 1, 20, 23, rng.randrange(128)))
            prio = rng.choice((0, 0, 1, 3, 7, rng.randrange(8)))
            ram.wr(entries + 12 * s, 4, (rng.getrandbits(1) << 31) | (prio << 21) | (pe << 14) | (st << 7) | rng.getrandbits(7))
        if rng.random() < 0.2:                                           # the table with the handlers permuted
            for i in range(21):
                ram.wr(self.TABLE + 4 * i, 4, rng.choice(list(self.HANDLERS)))
        return racer

    def zone_case(self, ram, racer, regs=None, expect_decline=False):
        regs = self.rregs() if regs is None else regs
        got = ram.copy()
        v0, v1 = ctypes.c_uint32(0), ctypes.c_uint32(0)
        r = self.c("mmr_racer_ai_speed_zone")(ctypes.byref(got.guest()), racer, ctypes.byref(v0), ctypes.byref(v1))
        taken = self.outcomes.setdefault("racer_ai_speed_zone", [0, 0])
        if expect_decline:
            self.assertEqual(r, 0)
            self.assertEqual(got.m == ram.m, True)
            taken[0] += 1
            return None
        self.assertNotEqual(r, 0, "declined: racer %08X" % racer)
        taken[1] += 1
        o = self.orig(ram, "racer_ai_speed_zone", BATCH20B_ENTRIES["racer_ai_speed_zone"], (racer,), regs=regs)
        self.assertIsNotNone(o)
        ref, out, _ = o
        self.same_memory(ref, got, "racer %08X" % racer)
        self.assertEqual(v0.value, out[2], "v0")
        self.assertEqual(v1.value if r & 2 else regs.get(3, 0) & 0xFFFFFFFF, out[3], "v1 (result %d)" % r)
        # the saved registers come back as they were; the temporaries the callees clobber are not the C's business (no reader)
        for k in (16, 17, 18, 19, 20, 21, 22, 23, 28, 29, 30, 31):
            self.assertEqual(out[k], {29: self.SP, 31: SENTINEL}.get(k, regs.get(k, 0)) & 0xFFFFFFFF, "register %d" % k)
        return ref, out

    def test_racer_ai_speed_zone_random(self):
        rng = self.rng
        self.paths = set()
        for k in range(4000):
            ram = self.base.copy()
            racer = self.zone_world(ram)
            res = self.zone_case(ram, racer)
            ref, out = res
            self.paths.add(out[2] if out[2] in (6, 0x800C0000, 4096) else 'other')
        self.assertTrue({6, 0x800C0000, 4096, 'other'} <= self.paths, self.paths)
        for entry in (0x80093750, 0x8009375C, 0x80093768, 0x80093774, 0x80093780):
            self.assertIn(entry, self.covered["racer_ai_speed_zone"], hex(entry))
        self.assert_all_executed("racer_ai_speed_zone", BATCH20B_ENTRIES["racer_ai_speed_zone"])

    def test_racer_ai_speed_zone_every_cell_and_mode(self):
        """Every value of the floor cell half 0..25 (and 0xFFFF) with the state test not firing, bit 10 of the word +0x320 both ways, every mode byte."""
        rng = self.rng
        for h in list(range(0, 26)) + [0x8000, 0xFFFF, 0x10, 0x15, 0x12]:
            for bit10 in (0, 1):
                for mode in (6, 0, 1, 2, 8, 0xFF):
                    ram = self.base.copy()
                    racer = self.zone_world(ram)
                    ram.wr(racer + 0x382, 2, h)
                    ram.wr(racer + 0x368, 1, mode)
                    ram.wr(racer + 0x31C, 4, ram.rd(racer + 0x31C, 4) | 1)
                    w = ram.rd(racer + 0x320, 4)
                    ram.wr(racer + 0x320, 4, (w | 0x400) if bit10 else (w & ~0x400))
                    # no state test fires: the slot's entry is state 0, pending 0 with no priority
                    ram.wr(racer + 0x336, 2, 3)
                    ram.wr(ram.rd(self.CTX + 4, 4) + 36, 4, rng.getrandbits(32) & ~(0x7F << 7) & ~(7 << 21))
                    self.zone_case(ram, racer)

    def test_racer_ai_speed_zone_state_tests_in_order(self):
        """StateGet and StatePending against 21 and 22, in the original's order; v1 is the entry address after a StateGet and the entry word after a
        StatePending; the slot is the half +0x336 (the 12-byte entry index is not range checked)."""
        rng = self.rng
        A = self.AREA
        for st in (21, 22, 3):
            for pe in (21, 22, 3):
                for prio in (0, 1, 7):
                    for slot in (0, 1, 39, 0xFFFF):
                        ram = self.base.copy()
                        racer = self.zone_world(ram)
                        ram.wr(racer + 0x31C, 4, ram.rd(racer + 0x31C, 4) | 1)
                        if ram.rd(racer + 0x368, 1) == 6:
                            ram.wr(racer + 0x368, 1, 1)
                        ram.wr(racer + 0x336, 2, slot)
                        entries = ram.rd(self.CTX + 4, 4)
                        e = (rng.getrandbits(1) << 31) | (prio << 21) | (pe << 14) | (st << 7) | rng.getrandbits(7)
                        ram.wr(entries + 12 * slot, 4, e)
                        self.zone_case(ram, racer)
        for ptr in (0, A + 0x5000, 0xFFFFFFF0, 0x80000000):
            ram = self.base.copy()
            racer = self.zone_world(ram)
            ram.wr(racer + 0x31C, 4, ram.rd(racer + 0x31C, 4) | 1)
            ram.wr(racer + 0x368, 1, 0)
            ram.wr(self.CTX + 4, 4, ptr)
            self.zone_case(ram, racer)

    def test_racer_ai_speed_zone_declines_on_a_foreign_jump_target(self):
        """The jump table word of the cell is not one of the five handlers: the original jumps there (and does something else), the C declines and writes nothing.
        Only an entry the function reaches counts (index < 21); entries elsewhere are not read."""
        rng = self.rng
        for target in (0x80093784, 0x80093788, 0x80093744, 0x800937E8, 0, 0x80093750 + 1, 0xA0093750, 0x80093780 + 0x10000, 0x8009374C):
            for h in (0, 5, 17, 18, 19, 20):
                ram = self.base.copy()
                racer = self.zone_world(ram)
                ram.wr(racer + 0x31C, 4, ram.rd(racer + 0x31C, 4) | 1)
                ram.wr(racer + 0x368, 1, 2)
                ram.wr(racer + 0x336, 2, 3)
                ram.wr(ram.rd(self.CTX + 4, 4) + 36, 4, 0)
                ram.wr(racer + 0x382, 2, h)
                ram.wr(self.TABLE + 4 * h, 4, target)
                self.zone_case(ram, racer, expect_decline=True)
                for other in (21, 22, 0xFFFF):                   # an entry the function does not reach: no effect
                    ram.wr(racer + 0x382, 2, other)
                    self.zone_case(ram, racer)

    def test_racer_ai_speed_zone_register_effects(self):
        """The first exit leaves v0 = 6 (the delay slot of the first branch) and v1 as the caller had it; the mode 6 exit v0 = 0x800C0000, v1 = 6."""
        rng = self.rng
        ram = self.base.copy()
        racer = self.zone_world(ram)
        ram.wr(racer + 0x31C, 4, ram.rd(racer + 0x31C, 4) & ~1)
        ref, out = self.zone_case(ram, racer, regs={3: 0x1234ABCD})
        self.assertEqual((out[2], out[3]), (6, 0x1234ABCD))
        ram = self.base.copy()
        racer = self.zone_world(ram)
        ram.wr(racer + 0x31C, 4, ram.rd(racer + 0x31C, 4) | 1)
        ram.wr(racer + 0x368, 1, 6)
        ref, out = self.zone_case(ram, racer, regs={3: 0x1234ABCD})
        self.assertEqual((out[2], out[3]), (0x800C0000, 6))

    # ---- coverage and credits ----

    def test_zz_credits(self):
        """The credit of each row = the mean instruction count of the original (callees and delay slots included), rounded, over a fixed sample
        (own generator, so that the number does not depend on the other tests)."""
        import re
        with open(os.path.join(REPO, "mods", "plugins", "mmr_decomp.c")) as fh:
            src = fh.read()
        rows = {int(a, 16): int(c) for a, label, c in re.findall(r"\{0x([0-9A-F]{8})u, \"(b20b_\w+)\", ov_\w+, (?:NULL|g_guard_\w+), (\d+)\}", src)}
        self.assertEqual(sorted(rows), sorted(BATCH20B_ENTRIES.values()))
        self.rng = random.Random(20261212)
        for tag in BATCH20B_ENTRIES:
            self.icount.pop(tag, None)
            self.icounts.pop(tag, None)
        A = self.AREA
        for _ in range(800):
            ram = self.base.copy()
            inst = A + 4 * self.rng.randrange(0, 40)
            model = A + 0x200 + 4 * self.rng.randrange(0, 40)
            self.anim_case(inst, model, self.rng.getrandbits(32), self.rng.choice((0, 3)))
            self.ai_case((self.rng.randrange(0, 4) << 13) | (4 << 9) | self.rng.randrange(0, 40))
            ram = self.base.copy()
            node, idx = self.bsp_world(ram)
            self.bsp_case(A + 0x300, A + 0x340, (A + 0x80 - 4 * idx) & 0xFFFFFFFF, node, ram=ram)
            ram = self.base.copy()
            racer = self.zone_world(ram)
            self.zone_case(ram, racer)
            ram = self.base.copy()
            self.noise(ram)
            blocks, point = self.node_world(ram)
            self.node_case(ram, self.rng.choice((0, A + 0x1000)), point, self.SP)
        wrong = {}
        for tag, entry in BATCH20B_ENTRIES.items():
            counts = self.icounts[tag] if tag == "racing_node_at" else self.icount[tag]
            credit = int(sum(counts) / len(counts) + 0.5)
            print("CREDIT b20b_%s %d (mean of %d, min %d, max %d)" % (tag, credit, len(counts), min(counts), max(counts)))
            wrong[tag] = (rows[entry], credit)
        self.assertEqual({k: v for k, v in wrong.items() if v[0] != v[1]}, {})


BATCH20C_ENTRIES = {"powerup0_effect_start": 0x800B00A8, "powerup0_effect_end": 0x800B020C, "shrink_effect_start": 0x800AFB1C,
                    "flatten_effect_update": 0x800ACE2C, "blast_victim_tint_start": 0x800AD294, "effect_grow300": 0x800B01B8}


@unittest.skipUnless(CC, "no C compiler")
@unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
class DecompBatch20c(_OriginalVsC, unittest.TestCase):
    """Batch 20, group 20c: the power-up effect handlers of GAME.BIN (PowerUp0EffectStart, PowerUp0EffectEnd, ShrinkEffectStart, FlattenEffectUpdate,
    BlastVictimTintStart, EffectGrow300) against the original instructions, callees included (RacerPartNode, InstanceHide / SetRotation / SetScale, the tween
    starts, AnimSetFps, RacerSetShading, StateGet and MatrixScaleByVec run as the original code in the interpreter). Every case compares every byte of RAM (the
    dead frames of the original apart), the GTE words, the v0 the original leaves (or that it leaves v0 alone) and the saved registers. The effect record is also
    placed overlapping the racer, its instances and the racer's part nodes, so that every read that follows a store is checked. Declines: FlattenEffectUpdate
    with PGXP on in control state 17, BlastVictimTintStart on a node list of 1025 or more (the cyclic list never ends in the original)."""

    c = DecompBatch5.c
    fill = DecompBatch8.fill
    rregs = DecompBatch20b.rregs
    orig = DecompBatch20b.orig
    same_memory = DecompBatch20b.same_memory
    AREA = 0x80140000
    LIMIT = 120000
    SP = 0x801F0000
    CTX = 0x800BE434
    R = AREA + 0x2000        # the racer
    M1 = AREA + 0x3000       # [R + 0x2E4], the first instance (its model parts)
    I2 = AREA + 0x3400       # [R + 0x2E8], the second instance
    ROOT = AREA + 0x3800     # [M1 + 4], the root node (its matrix at +16, the part list head at +8)
    PLIST = AREA + 0x3C00    # the part table
    E = AREA + 0x6400        # the effect record
    TAB = AREA + 0x7000      # the state entries of the context
    N2 = AREA + 0x7800       # [I2 + 4]
    NX = AREA + 0x7C00       # [R + 0x30C]
    NODES = AREA + 0x8000    # the part nodes (0x100 apart)
    BIG = AREA + 0x30000     # a long node list (0x80 apart)
    outcomes = {}
    icount = {}
    covered = {}

    def world(self, ram, nodes=None, count=None, state17=0.5, loop=0.03):
        rng = self.rng
        A = self.AREA
        self.fill(ram, A + 0x2000, 0xA000)
        for p in (self.M1, self.I2, self.ROOT, self.PLIST, self.N2, self.NX):
            ram.wr(p + 4, 4, ram.rd(p + 4, 4))
        ram.wr(self.R + 0x2E4, 4, self.M1)
        ram.wr(self.R + 0x2E8, 4, self.I2)
        ram.wr(self.R + 0x30C, 4, self.NX)
        ram.wr(self.I2 + 4, 4, self.N2)
        ram.wr(self.M1 + 4, 4, self.ROOT)
        ram.wr(self.M1 + 12, 4, self.PLIST)
        ram.wr(self.PLIST + 4, 4, self.PLIST + 0x40)
        count = rng.choice((0, 1, 2, 4, 8, rng.randrange(0, 20), rng.randrange(0, 64))) if count is None else count
        ram.wr(self.M1 + 0x38, 4, (count << 26) | rng.getrandbits(26))
        for i in range(count):
            ram.wr(self.PLIST + 0x40 + 8 * i + 6, 1, rng.choice((5, 6, 16, 17, 5, 6, 16, 17, rng.randrange(0, 40))))
        nn = max(count, rng.randrange(1, 41)) if nodes is None else nodes
        ram.wr(self.ROOT + 8, 4, self.NODES)
        for i in range(nn):
            nxt = self.NODES + 0x100 * (i + 1) if i + 1 < nn else 0
            if rng.random() < loop:
                nxt = rng.choice((0, self.NODES))
            ram.wr(self.NODES + 0x100 * i + 12, 4, nxt)
        ram.wr(self.CTX + 4, 4, self.TAB)
        for s in range(40):
            st = 17 if rng.random() < state17 else rng.randrange(128)
            ram.wr(self.TAB + 12 * s, 4, (rng.getrandbits(1) << 31) | (rng.randrange(8) << 21) | (rng.randrange(128) << 14) | (st << 7) | rng.getrandbits(7))
        ram.wr(self.R + 0x336, 2, rng.choice((0, 1, 2, 5, 39, rng.randrange(0, 40), rng.randrange(0, 40))))
        for w in (0x104, 0x108):
            ram.wr(self.E + w, 4, self.R if rng.random() < 0.85 else 0)
        for p in (self.M1, self.I2):                                  # flag halves with the interesting bits set both ways
            ram.wr(p + 0x38, 2, rng.choice((0, 0xFFFF, 1, 0x10, 0xFFEE, rng.getrandbits(16))))
        return ram

    def place_effect(self, ram, kind):
        """The effect record at its normal place or overlapping a structure it reads (its word +0x104 / +0x108 then points at the racer again)."""
        rng = self.rng
        if kind == 0:
            return self.E
        base = rng.choice((self.R, self.M1, self.I2, self.NX, self.N2, self.NODES, self.NODES + 0x100, self.ROOT))
        e = base + 4 * rng.randrange(-0x70, 0x70)
        for w in (0x104, 0x108):
            ram.wr(e + w, 4, self.R)
        return e

    def keep_ok(self, out, regs, changed=()):
        for k in (16, 17, 18, 19, 20, 21, 22, 23, 28, 29, 30, 31):
            self.assertEqual(out[k], {29: self.SP, 31: SENTINEL}.get(k, regs.get(k, 0)) & 0xFFFFFFFF, "register %d" % k)

    def one(self, tag, ram, args, call, what="", regs=None):
        """call(guest, v0 pointer) -> the C's return value (1 = v0 set, 2 = v0 untouched). Returns (ref, out, r)."""
        regs = self.rregs(drop=tuple(range(4, 4 + len(args)))) if regs is None else regs
        o = self.orig(ram, tag, BATCH20C_ENTRIES[tag], args, regs=regs)
        self.assertIsNotNone(o, tag + " " + what)
        ref, out, _ = o
        got = ram.copy()
        v0 = ctypes.c_uint32(0xCAFE0001)
        r = call(got.guest(), v0)
        self.assertIn(r, (1, 2), "declined " + what)
        taken = self.outcomes.setdefault(tag, [0, 0])
        taken[r - 1] += 1
        self.same_memory(ref, got, what)
        if r == 1:
            self.assertEqual(v0.value, out[2], "v0 " + what)
        else:
            self.assertEqual(out[2], regs.get(2, 0) & 0xFFFFFFFF, "v0 left alone " + what)
            self.assertEqual(v0.value, 0xCAFE0001)
        self.keep_ok(out, regs)
        return ref, out, r

    # ---- PowerUp0EffectStart / PowerUp0EffectEnd ----

    def start_case(self, ram, racer, e, what=""):
        fn = self.c("mmr_powerup0_effect_start")
        return self.one("powerup0_effect_start", ram, (racer, e),
                        lambda g, v0: fn(ctypes.byref(g), racer, e, ctypes.byref(v0)), what or "racer %08X effect %08X" % (racer, e))

    def end_case(self, ram, a0, e, what=""):
        fn = self.c("mmr_powerup0_effect_end")
        return self.one("powerup0_effect_end", ram, (a0, e),
                        lambda g, v0: fn(ctypes.byref(g), e, ctypes.byref(v0)), what or "effect %08X" % e)

    def test_powerup0_effect_start(self):
        rng = self.rng
        res = set()
        for k in range(1500):
            ram = self.world(self.base.copy())
            e = self.place_effect(ram, 0 if k % 3 else 1)
            racer = rng.choice((self.R, self.R, self.R, 0))
            ref, out, r = self.start_case(ram, racer, e)
            res.add((racer != 0, r))
        self.assertEqual(res, {(True, 1), (False, 2)})
        self.assertTrue(self.outcomes["powerup0_effect_start"][0] > 500)
        self.assert_all_executed("powerup0_effect_start", BATCH20C_ENTRIES["powerup0_effect_start"])

    def test_powerup0_start_parts_found_and_not(self):
        """Each of the four parts hidden or not, in every combination, and the racer pointer stored first (a part node that overlaps the effect record)."""
        rng = self.rng
        hits = set()
        for k in range(600):
            ram = self.world(self.base.copy(), count=rng.randrange(1, 12), nodes=rng.randrange(1, 14))
            ids = [rng.choice((5, 6, 16, 17, 0, 3)) for _ in range(ram.rd(self.M1 + 0x38, 4) >> 26)]
            for i, v in enumerate(ids):
                ram.wr(self.PLIST + 0x40 + 8 * i + 6, 1, v)
            before = {i: ram.rd(self.NODES + 0x100 * i + 0x50, 2) for i in range(14)}
            ref, out, r = self.start_case(ram, self.R, self.E)
            for i in range(14):
                if ref.rd(self.NODES + 0x100 * i + 0x50, 2) != before[i]:
                    hits.add(i)
        self.assertTrue(len(hits) > 5, hits)

    def test_powerup0_effect_end(self):
        rng = self.rng
        res = set()
        for k in range(1500):
            ram = self.world(self.base.copy())
            e = self.place_effect(ram, 0 if k % 3 else 1)
            if rng.random() < 0.2:
                ram.wr(e + 0x104, 4, 0)
            a0 = rng.choice((self.R, 0, rng.getrandbits(32)))
            ref, out, r = self.end_case(ram, a0, e)
            res.add((ram.rd(e + 0x104, 4) != 0, r))
        self.assertEqual(res, {(True, 1), (False, 2)})
        self.assert_all_executed("powerup0_effect_end", BATCH20C_ENTRIES["powerup0_effect_end"])

    def test_powerup0_end_after_start(self):
        """The pair: Start then End on the same racer leaves the racer's parts shown again (the real use)."""
        rng = self.rng
        for k in range(300):
            ram = self.world(self.base.copy(), state17=0.5)
            ref, out, r = self.start_case(ram, self.R, self.E)
            self.end_case(ref.copy(), self.R, self.E)

    # ---- ShrinkEffectStart ----

    def shrink_case(self, ram, racer, e, what=""):
        fn = self.c("mmr_shrink_effect_start")
        return self.one("shrink_effect_start", ram, (racer, e),
                        lambda g, v0: fn(ctypes.byref(g), racer, e, ctypes.byref(v0)), what or "racer %08X effect %08X" % (racer, e))

    def test_shrink_effect_start(self):
        rng = self.rng
        res = set()
        for k in range(800):
            ram = self.base.copy()
            self.fill(ram, self.AREA + 0x2000, 0x5000)
            self.fill(ram, 0x800C1300, 0x60)
            ram.wr(0x800BDDB4, 4, rng.getrandbits(32))
            racer = rng.choice((self.R, self.R, self.R, 0))
            e = self.E
            ref, out, r = self.shrink_case(ram, racer, e)
            res.add((racer != 0, r))
        self.assertEqual(res, {(True, 1), (False, 2)})
        self.assert_all_executed("shrink_effect_start", BATCH20C_ENTRIES["shrink_effect_start"])

    def test_shrink_effect_start_overlaps(self):
        """The racer and effect words land on the shared sprite record 0x800C1318 and its source word 0x800BDDB4: the stores must come in the original's order."""
        rng = self.rng
        targets = [0x800C1318 + d for d in range(-8, 0x24, 2)] + [0x800BDDB4 + d for d in (-4, 0, 2)]
        for t in targets:
            for which in (0, 1):
                ram = self.base.copy()
                self.fill(ram, 0x800C1300, 0x60)
                ram.wr(0x800BDDB4, 4, rng.getrandbits(32))
                if which == 0:
                    racer, e = t - 0x160, self.E
                else:
                    racer, e = self.R, t - 0x10C
                self.shrink_case(ram, racer & 0xFFFFFFFF, e & 0xFFFFFFFF, "target %08X %d" % (t, which))
        for racer in (0x800C1318 - 0x160 - 4, 0xA00C1318 - 0x160, 0x000C1318 - 0x160):
            ram = self.base.copy()
            self.shrink_case(ram, racer, self.E)

    # ---- EffectGrow300 ----

    def grow_case(self, ram, e, what=""):
        fn = self.c("mmr_effect_grow300")
        return self.one("effect_grow300", ram, (e,), lambda g, v0: fn(ctypes.byref(g), e, ctypes.byref(v0)), what or "effect %08X" % e)

    def test_effect_grow300(self):
        rng = self.rng
        for k in range(600):
            ram = self.base.copy()
            self.fill(ram, self.AREA + 0x6000, 0x800)
            e = self.E + 4 * rng.randrange(-0x20, 0x40) if k % 3 else self.E
            self.grow_case(ram, e)
        self.assert_all_executed("effect_grow300", BATCH20C_ENTRIES["effect_grow300"])

    # ---- FlattenEffectUpdate ----

    def flatten_case(self, ram, racer, e, pgxp=False, what=""):
        fn = self.c("mmr_flatten_effect_update")
        ram.pgxp = pgxp
        return self.one("flatten_effect_update", ram, (racer, e),
                        lambda g, v0: fn(ctypes.byref(g), self.SP, racer, e, ctypes.byref(v0)), what or "racer %08X effect %08X" % (racer, e))

    def test_flatten_effect_update(self):
        rng = self.rng
        res = set()
        for k in range(1500):
            ram = self.world(self.base.copy(), state17=rng.choice((0.0, 0.5, 1.0)))
            # the matrix rotation words: small and large halves
            for o in range(0, 36, 4):
                ram.wr(self.ROOT + 16 + o, 4, rng.choice((0, 0x10001000, 0xFFFFFFFF, 0x80008000, rng.getrandbits(32), rng.getrandbits(32))))
            e = self.place_effect(ram, 0 if k % 4 else 1)
            ref, out, r = self.flatten_case(ram, self.R, e)
            res.add(ref.rd(e + 4, 4) == 0)
            self.assertEqual(r, 1)
        self.assertEqual(res, {True, False})
        self.assert_all_executed("flatten_effect_update", BATCH20C_ENTRIES["flatten_effect_update"])

    def test_flatten_states_and_pgxp(self):
        """State 17 exactly (16 and 18 are not it); PGXP on declines in state 17 only, with nothing written; the states other than 17 never touch the GTE."""
        rng = self.rng
        fn = self.c("mmr_flatten_effect_update")
        for st in (17, 16, 18, 0, 127, 49):
            for pgxp in (False, True):
                ram = self.world(self.base.copy(), state17=0.0)
                slot = rng.randrange(0, 40)
                ram.wr(self.R + 0x336, 2, slot)
                ent = ram.rd(self.TAB + 12 * slot, 4) & ~(0x7F << 7) | (st << 7)
                ram.wr(self.TAB + 12 * slot, 4, ent)
                if pgxp and st == 17:
                    got = ram.copy()
                    got.pgxp = True
                    v0 = ctypes.c_uint32(0)
                    self.assertEqual(fn(ctypes.byref(got.guest()), self.SP, self.R, self.E, ctypes.byref(v0)), 0)
                    self.assertEqual(got.m == ram.m, True)
                    self.assertEqual((got.gx.d, got.gx.c), (ram.gx.d, ram.gx.c))
                    continue
                ref, out, r = self.flatten_case(ram, self.R, self.E, pgxp=pgxp)
                if st != 17:
                    self.assertEqual((ref.rd(self.E + 4, 4), out[2]), (0, st))

    def test_flatten_slot_halves(self):
        """The slot is the u16 +0x336 (no sign extension, no range check): 0xFFFF and the sign bit read entries beyond the table."""
        rng = self.rng
        for slot in (0, 1, 39, 40, 0x7FFF, 0x8000, 0xFFFF, 0x1234):
            for k in range(12):
                ram = self.world(self.base.copy(), state17=0.5)
                ram.wr(self.R + 0x336, 2, slot)
                self.flatten_case(ram, self.R, self.E)

    # ---- BlastVictimTintStart ----

    def blast_case(self, ram, e, what="", a0=0):
        fn = self.c("mmr_blast_victim_tint_start")
        return self.one("blast_victim_tint_start", ram, (a0, e),
                        lambda g, v0: fn(ctypes.byref(g), self.SP, e, ctypes.byref(v0)), what or "effect %08X" % e)

    def test_blast_victim_tint_start(self):
        rng = self.rng
        for k in range(1200):
            ram = self.world(self.base.copy(), loop=0.0)
            ram.wr(self.E + 0x108, 4, self.R)
            e = self.place_effect(ram, 0 if k % 3 else 1)
            self.blast_case(ram, e, a0=rng.getrandbits(32))
        self.assert_all_executed("blast_victim_tint_start", BATCH20C_ENTRIES["blast_victim_tint_start"])

    def test_blast_shading_list_lengths(self):
        """The shading list of every length 0..40 and 1022 .. 1024 nodes (done, compared), and 1025 (declined: nothing written, as RacerSetShading)."""
        rng = self.rng
        for n in list(range(0, 41)) + [1022, 1023, 1024]:
            ram = self.world(self.base.copy(), loop=0.0)
            ram.wr(self.ROOT + 8, 4, self.BIG if n else 0)
            for i in range(n):
                ram.wr(self.BIG + 0x80 * i + 12, 4, self.BIG + 0x80 * (i + 1) if i + 1 < n else 0)
            ram.wr(self.E + 0x108, 4, self.R)
            self.blast_case(ram, self.E, "list %d" % n)
        fn = self.c("mmr_blast_victim_tint_start")
        for n in (1025, 1026, 3000):
            ram = self.world(self.base.copy(), loop=0.0)
            ram.wr(self.ROOT + 8, 4, self.BIG)
            for i in range(n):
                ram.wr(self.BIG + 0x80 * i + 12, 4, self.BIG + 0x80 * (i + 1) if i + 1 < n else 0)
            ram.wr(self.E + 0x108, 4, self.R)
            got = ram.copy()
            v0 = ctypes.c_uint32(0)
            self.assertEqual(fn(ctypes.byref(got.guest()), self.SP, self.E, ctypes.byref(v0)), 0)
            self.assertEqual(got.m == ram.m, True, "nothing may be written when it declines (list %d)" % n)

    def test_blast_cyclic_list_declines(self):
        """A cyclic list: the original never returns; the C declines and every store of AnimSetFps and the tween (and the frame bytes) is undone."""
        rng = self.rng
        fn = self.c("mmr_blast_victim_tint_start")
        for ring in (1, 2, 3, 7):
            ram = self.world(self.base.copy(), loop=0.0)
            ram.wr(self.ROOT + 8, 4, self.NODES)
            for i in range(ring):
                ram.wr(self.NODES + 0x100 * i + 12, 4, self.NODES + 0x100 * ((i + 1) % ring))
            ram.wr(self.E + 0x108, 4, self.R)
            self.assertIsNone(self.orig(ram, "blast_cyclic", BATCH20C_ENTRIES["blast_victim_tint_start"], (0, self.E)))
            got = ram.copy()
            v0 = ctypes.c_uint32(0)
            self.assertEqual(fn(ctypes.byref(got.guest()), self.SP, self.E, ctypes.byref(v0)), 0)
            self.assertEqual(got.m == ram.m, True)
            self.assertEqual((got.gx.d, got.gx.c), (ram.gx.d, ram.gx.c))

    def test_blast_register_and_pointer_rereads(self):
        """The owner word +0x108 is read again for the instance, the shading call and the node: it changes under the function when the effect overlaps the
        racer's structures (place_effect); a0 (the racer) is never used."""
        rng = self.rng
        for k in range(600):
            ram = self.world(self.base.copy(), loop=0.0)
            e = self.place_effect(ram, 1)
            self.blast_case(ram, e, a0=rng.choice((0, self.R, rng.getrandbits(32))))

    # ---- table, guards, credits ----

    def test_guards_and_rows(self):
        import re
        with open(os.path.join(REPO, "mods", "plugins", "mmr_decomp.c")) as fh:
            src = fh.read()
        rows = re.findall(r"\{0x([0-9A-F]{8})u, \"(b20c_\w+)\", ov_\w+, (g_guard_\w+), (\d+)\}", src)
        self.assertEqual(sorted(int(a, 16) for a, *_ in rows), sorted(BATCH20C_ENTRIES.values()))
        guards = {m.group(1): tuple(int(x, 16) for x in re.findall(r"0x([0-9A-F]{8})u", m.group(2))) for m in
                  re.finditer(r"g_guard_(b20c_\w+)\[4\] = \{([^}]*)\}", src)}
        for a, label, guard, credit in rows:
            self.assertEqual(guard, "g_guard_" + label)
            words = tuple(self.base.rd(int(a, 16) + 4 * i, 4) for i in range(4))
            self.assertEqual(guards[label], words, label)

    def test_zz_credits(self):
        """The credit of each row = the mean instruction count of the original (callees and delay slots included), rounded, over a fixed sample (own
        generator, so that the number does not depend on the other tests)."""
        import re
        with open(os.path.join(REPO, "mods", "plugins", "mmr_decomp.c")) as fh:
            src = fh.read()
        rows = {int(a, 16): int(c) for a, label, c in re.findall(r"\{0x([0-9A-F]{8})u, \"(b20c_\w+)\", ov_\w+, (?:NULL|g_guard_\w+), (\d+)\}", src)}
        self.assertEqual(sorted(rows), sorted(BATCH20C_ENTRIES.values()))
        self.rng = random.Random(20261212)
        for tag in BATCH20C_ENTRIES:
            self.icount.pop(tag, None)
        for _ in range(500):
            ram = self.world(self.base.copy(), state17=0.5, loop=0.0)
            self.start_case(ram.copy(), self.R, self.E)
            self.end_case(ram.copy(), self.R, self.E)
            self.shrink_case(ram.copy(), self.R, self.E)
            self.grow_case(ram.copy(), self.E)
            self.flatten_case(ram.copy(), self.R, self.E)
            ram.wr(self.E + 0x108, 4, self.R)
            ram.wr(self.ROOT + 8, 4, self.NODES)
            self.blast_case(ram.copy(), self.E)
        wrong = {}
        for tag, entry in BATCH20C_ENTRIES.items():
            counts = self.icount[tag]
            credit = int(sum(counts) / len(counts) + 0.5)
            print("CREDIT b20c_%s %d (mean of %d, min %d, max %d)" % (tag, credit, len(counts), min(counts), max(counts)))
            wrong[tag] = (rows[entry], credit)
        self.assertEqual({k: v for k, v in wrong.items() if v[0] != v[1]}, {})


BATCH21A_ENTRIES = {"obj_kind4_tick": 0x800BC58C, "obj_kind54_tick": 0x800BCA04, "obj_kind62_tick": 0x800BBD08, "obj_kind65_tick": 0x800BD4BC,
                    "obj_kind61_draw": 0x800BC098, "obj_kind66_draw": 0x800BD528}
BATCH21A_INT = ('mmr_obj_kind4_tick', 'mmr_obj_kind62_tick', 'mmr_obj_kind61_draw', 'mmr_obj_kind66_draw')
BATCH21A_U32 = ('mmr_obj_kind54_tick', 'mmr_obj_kind65_tick')


@unittest.skipUnless(CC, "no C compiler")
@unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
class DecompBatch21a(_OriginalVsC, unittest.TestCase):
    """Batch 21, group 21a: the circuit object handlers of GAME.BIN (ObjKind4Tick, ObjKind54Tick, ObjKind62Tick, ObjKind65Tick, ObjKind61Draw, ObjKind66Draw)
    against the original instructions, callees included (SwayApply, InstanceSetPosition / Rotation / Move, CameraPresetTargetGet, ObjectFindByKind,
    TransitionActive, BackgroundSet, RectFill, FixDiv, SphereVisible and SpriteDraw3D run as the original code in the interpreter). The same comparison as batches
    13 to 20 (`chk`: v0, every byte of RAM and all 64 GTE words, the dead register saves of the original frame and its callees' dead frames left out) and the
    coverage check. Declines: ObjKind4Tick where SwayApply does (a zero divisor, INT_MIN / -1, FixMul 6021), ObjKind62Tick on a list that never ends, the two draws
    where SphereVisible / SpriteDraw3D do (PGXP on, an add / sub / addi overflow of the original, FixMul 6021 in a callee): each is shown to be a case the
    original cannot run through (the interpreter traps or gives up) or the PGXP engine is on, and the memory and GTE words are those of the input."""

    c = DecompBatch5.c
    fill = DecompBatch8.fill
    noise = DecompBatch11.noise
    r16 = DecompBatch11.r16
    v32 = DecompBatch11.v32
    noise_gte = DecompBatch11.noise_gte
    spy_on_fixmul = DecompBatch7.spy_on_fixmul
    FIXMUL_SPY = DecompBatch7.FIXMUL_SPY
    SPY_FLAG = DecompBatch7.SPY_FLAG
    chk = DecompBatch13.chk
    unsafe = staticmethod(DecompBatch13.unsafe)
    proj_state = DecompBatch13.proj_state
    sway_world = DecompBatch13.sway_world
    frustum = DecompBatch14.frustum
    sphere_world = DecompBatch14.sphere_world
    quad_world = DecompBatch11.quad_world
    sd3_world = DecompBatch15.sd3_world
    world = DecompBatch19b.world
    sin_poison = DecompBatch19b.sin_poison
    sprite_env = DecompBatch19b.sprite_env
    AREA = 0x80140000
    LIMIT = 200000
    KEEP = 0xCAFE0001
    SP = 0x801F0000
    H16 = DecompBatch11.H16
    RAM_END = Ram.SIZE
    SIN = 0x80017CC0
    DESC = 0x800765D4                                   # the shared sprite descriptor the two draws fill
    SHEET = 0x800BDDB4                                  # the word they copy into its first word
    TRANS = 0x800681B4                                  # the transition phase byte
    BG = 0x8007924C                                     # the record BackgroundSet writes
    outcomes = {}                                       # tag -> [calls the C declined, calls it took]

    @classmethod
    def setUpClass(cls):
        super().setUpClass()
        for name in BATCH21A_INT:
            getattr(cls.core, name).restype = ctypes.c_int
        for name in BATCH21A_U32:
            getattr(cls.core, name).restype = ctypes.c_uint32

    def sp_pick(self):
        rng = self.rng
        return rng.choice([self.SP, self.SP, self.SP, 0x801C0000 + 8 * rng.randrange(0, 40)])

    def new_obj(self, ram, size=0x80):
        """An object record at A + 0x400 + 4 k, random bytes."""
        obj = self.AREA + 0x400 + 4 * self.rng.randrange(0, 8)
        self.fill(ram, obj, size)
        return obj

    def inst_for(self, ram, obj, alias=0.0):
        """The instance of the object: [obj+36] = an instance whose word +4 is a root node; with probability `alias` the instance overlaps the object."""
        rng = self.rng
        A = self.AREA
        inst = A + 0x600 + 4 * rng.randrange(0, 8)
        root = A + 0x800 + 4 * rng.randrange(0, 8)
        if rng.random() < alias:
            inst = obj + 4 * rng.randrange(-0x20, 0x20)
        if rng.random() < alias:
            root = obj + 4 * rng.randrange(-0x20, 0x20)
        self.fill(ram, A + 0x600, 0x40)
        self.fill(ram, A + 0x800, 0x40)
        ram.wr(inst + 4, 4, root)
        ram.wr(obj + 36, 4, inst)
        return inst, root

    def one(self, ram, entry, tag, name, args, mode, cargs, sp, ignore, spy=False):
        try:
            return self.chk(ram, entry, args, name, tag, mode=mode, cargs=cargs, sp=sp, spy=spy, ignore=ignore)
        except AssertionError as e:
            raise AssertionError("%s [sp %08X]" % (e, sp))

    # ---- ObjKind4Tick ----

    def kind4_case(self, alias=0.0, poison=0.05):
        rng = self.rng
        A = self.AREA
        sp = self.sp_pick()
        ram = self.world(0x300)
        obj = self.new_obj(ram)
        self.sway_world(ram, obj + 40, obj + 52)
        if rng.random() < poison:                        # the sine table holds 6021 where SwayApply reads: the gravity mod's FixMul argument
            for j in range(0, 0x1000, 1):
                if rng.random() < 0.003:
                    ram.wr(self.SIN + 2 * j, 2, 6021)
        self.inst_for(ram, obj, alias)
        return ram, obj, sp

    def kind4_run(self, ram, obj, sp, tag="b21a_obj_kind4_tick"):
        return self.one(ram, 0x800BC58C, tag, "mmr_obj_kind4_tick", (obj,), "out", (obj,), sp, ((sp - 0x200, sp),), spy=True)

    def test_obj_kind4_tick(self):
        seen = set()
        for k in range(3000):
            ram, obj, sp = self.kind4_case(alias=0.15 if k % 5 == 0 else 0.0)
            r = self.kind4_run(ram, obj, sp)
            seen.add(r is None)
        self.assertEqual(seen, {True, False})
        self.assert_all_executed("b21a_obj_kind4_tick", 0x800BC58C)

    def test_obj_kind4_tick_decline_restores(self):
        """A zero divisor in SwayApply (the word 0x80064F90 or 0x80064FA0): the C declines after its two stores and puts them back (memory and GTE as the input)."""
        rng = self.rng
        declined = 0
        for k in range(600):
            ram, obj, sp = self.kind4_case()
            ram.wr(0x80064F90 if k % 2 else 0x80064FA0, 4, rng.choice([0, 0xFFFFFFFF]))
            ram.wr(obj + 40 + 4 * (k % 2), 4, rng.choice([0x80000000, 0x80000000, 5]))
            probe = ram.copy()
            out = ctypes.c_uint32(0)
            r = self.c("mmr_obj_kind4_tick")(ctypes.byref(probe.guest()), obj, ctypes.byref(out))
            if r == 0:
                declined += 1
                self.assertEqual(probe.m == ram.m, True)
                self.assertEqual((probe.gx.d, probe.gx.c), (ram.gx.d, ram.gx.c))
            self.kind4_run(ram, obj, sp, "b21a_obj_kind4_tick_decline")
        self.assertGreater(declined, 100)

    def test_obj_kind4_tick_overlaps(self):
        """The instance and its root overlap the object (the instance pointer is read again after InstanceSetPosition), the angle half sits in the out vector."""
        rng = self.rng
        for k in range(1500):
            ram, obj, sp = self.kind4_case(alias=0.9, poison=0.0)
            self.kind4_run(ram, obj, sp, "b21a_obj_kind4_tick_overlap")

    # ---- ObjKind54Tick ----

    def kind54_case(self, alias=False):
        rng = self.rng
        A = self.AREA
        sp = self.sp_pick()
        ram = self.world(0x300)
        obj = self.new_obj(ram)
        self.fill(ram, 0x800700B0, 36 * 10)
        ram.wr(0x8006FFAC, 4, rng.choice([0, 1, 2, 3, rng.randrange(0, 10)]))
        for k in range(10):
            for off in (0, 4, 8):
                ram.wr(0x800700B0 + 36 * k + off, 4, rng.choice([0, 1, 0xFFFFFFFF, 0x7FFFFFFF, 0x80000000, 100, -100 & 0xFFFFFFFF, self.v32(), rng.getrandbits(32)]))
        for off in (80, 84, 88):
            ram.wr(obj + off, 4, rng.choice([0, 1, 0xFFFFFFFF, 0x7FFFFFFF, 0x80000000, 3, -3 & 0xFFFFFFFF, self.v32(), rng.getrandbits(32)]))
        ram.wr(obj + 92, 1, rng.choice([1, 1, 0, 0xFF, 2, 0x81, rng.getrandbits(8)]))
        inst, root = self.inst_for(ram, obj)
        if alias:                                         # the instance position halves land on the words the function reads / writes at +80
            inst = obj + 80 - 0x18 + 2 * rng.randrange(-6, 7)
            ram.wr(inst + 4, 4, rng.choice([root, obj + 4 * rng.randrange(0, 0x30)]))
            ram.wr(obj + 36, 4, inst)
        return ram, obj, sp

    def kind54_run(self, ram, obj, sp, tag="b21a_obj_kind54_tick"):
        return self.one(ram, 0x800BCA04, tag, "mmr_obj_kind54_tick", (obj,), "u32", (sp, obj), sp, ((sp - 0x140, sp - 40), (sp - 8, sp)))

    def test_obj_kind54_tick(self):
        flags = set()
        for k in range(3000):
            ram, obj, sp = self.kind54_case(alias=k % 6 == 0)
            flags.add(ram.rd(obj + 92, 1) == 1)
            self.kind54_run(ram, obj, sp)
        self.assertEqual(flags, {True, False})
        self.assert_all_executed("b21a_obj_kind54_tick", 0x800BCA04)

    def test_obj_kind54_tick_overlaps(self):
        for k in range(2000):
            ram, obj, sp = self.kind54_case(alias=True)
            self.kind54_run(ram, obj, sp, "b21a_obj_kind54_tick_overlap")

    # ---- ObjKind62Tick ----

    def kind62_case(self, cyclic=False):
        rng = self.rng
        A = self.AREA
        sp = self.sp_pick()
        ram = self.world(0x300)
        obj = self.new_obj(ram)
        rec = A + 0xC00 + 4 * rng.randrange(0, 8)
        self.fill(ram, rec, 0x40)
        part = rng.choice([0, 1, 2, 3, 5, 7, -1 & 0xFFFF, -3 & 0xFFFF, 0x7FFF, 0x8000, rng.getrandbits(16), rng.randrange(0, 12)])
        ram.wr(rec, 2, rng.choice([1, 1, 1, 2, 2, 2, 0, 3, 0xFFFF, 0x8001, 0x7FFF, 0x10001 & 0xFFFF, rng.getrandbits(16)]))
        ram.wr(rec + 2, 2, part)
        ram.wr(obj + 76, 4, rec)
        ram.wr(obj + 36, 4, rng.choice([0, 0, 0, 0, 5, 0xFFFFFFFF, rng.getrandbits(32)]))
        ram.wr(obj + 16, 1, rng.getrandbits(8))
        # the object list: a few nodes (kind at +8, id at +12), a type 5 and a type 52 object among them
        n = rng.choice([0, 1, 2, 3, 4, 6])
        nodes = [A + 0x1000 + 0x400 * i for i in range(n)]
        for nd in nodes:
            self.fill(ram, nd, 0x400)
        for i, nd in enumerate(nodes):
            ram.wr(nd, 4, nodes[i + 1] if i + 1 < n else 0)
            ram.wr(nd + 8, 4, rng.choice([5, 52, 5, 52, 1, 2, 0xFFFFFFFF, rng.getrandbits(32)]))
            ram.wr(nd + 12, 4, rng.choice([0, 0, 0, 1, 0xFFFFFFFF, rng.getrandbits(32)]))
        if cyclic and n:
            ram.wr(nodes[-1], 4, nodes[rng.randrange(0, n)])
        ram.wr(0x80064F5C, 4, nodes[0] if n else rng.choice([0, 0, obj]))
        if rng.random() < 0.1:                           # the object is itself in the list
            ram.wr(0x80064F5C, 4, obj)
            ram.wr(obj, 4, nodes[0] if n else 0)
            ram.wr(obj + 8, 4, rng.choice([5, 52]))
            ram.wr(obj + 12, 4, 0)
        return ram, obj, sp

    def kind62_run(self, ram, obj, sp, tag="b21a_obj_kind62_tick"):
        return self.one(ram, 0x800BBD08, tag, "mmr_obj_kind62_tick", (obj,), "out", (obj,), sp, ((sp - 0x100, sp),))

    def test_obj_kind62_tick(self):
        seen = set()
        for k in range(4000):
            ram, obj, sp = self.kind62_case()
            kind = ram.rd(ram.rd(obj + 76, 4), 2)
            r = self.kind62_run(ram, obj, sp)
            seen.add((ram.rd(obj + 36, 4) != 0, kind if kind in (1, 2) else 0, r is None))
        for key in ((True, 0, False), (False, 1, False), (False, 2, False), (False, 0, False)):
            self.assertIn(key, seen)
        self.assert_all_executed("b21a_obj_kind62_tick", 0x800BBD08)

    def test_obj_kind62_tick_cyclic_list(self):
        """A list that never ends: with the word +36 clear and kind 1 or 2 the original never finds its object and never returns (the interpreter gives
        up), the C declines with nothing written; with +36 set or another kind the list is not walked."""
        rng = self.rng
        declined = 0
        for k in range(400):
            ram, obj, sp = self.kind62_case(cyclic=True)
            r = self.kind62_run(ram, obj, sp, "b21a_obj_kind62_tick_cyclic")
            declined += r is None
        self.assertGreater(declined, 20)

    # ---- ObjKind65Tick ----

    def kind65_case(self, target=None):
        rng = self.rng
        sp = self.sp_pick()
        ram = self.world(0x300)
        self.fill(ram, self.BG, 0x2200)
        self.fill(ram, 0x80068100, 0x100)
        obj = self.new_obj(ram) if target is None else target - 80
        ram.wr(self.TRANS, 1, rng.choice([0, 1, 1, 2, 0xFF, 0x80, rng.getrandbits(8)]))
        ram.wr(obj + 80, 1, rng.choice([0, 0, 0, 1, 2, 0x80, 0xFF, rng.getrandbits(8)]))
        return ram, obj, sp

    def kind65_run(self, ram, obj, sp, tag="b21a_obj_kind65_tick"):
        return self.one(ram, 0x800BD4BC, tag, "mmr_obj_kind65_tick", (obj,), "u32", (obj,), sp, ((sp - 0x200, sp),))

    def test_obj_kind65_tick(self):
        seen = set()
        for k in range(2500):
            ram, obj, sp = self.kind65_case()
            before = (ram.rd(self.TRANS, 1) != 0, ram.rd(obj + 80, 1) != 0)
            self.kind65_run(ram, obj, sp)
            seen.add(before)
        self.assertEqual(seen, {(False, False), (False, True), (True, False), (True, True)})
        self.assert_all_executed("b21a_obj_kind65_tick", 0x800BD4BC)

    def test_obj_kind65_tick_overlaps(self):
        """The flag byte +80 on each byte BackgroundSet writes, on the transition byte and beside them (the flag is read before BackgroundSet and stored after)."""
        rng = self.rng
        t = self.BG
        targets = [self.TRANS - 1, self.TRANS, self.TRANS + 1] + [t + d for d in (0x2100, 0x4C, 77, 78, 79, 8449, 8450, 8451, 49, 44, 45, 46, 47, 48, 0x2101, 0x4B, 0x4D)]
        for tg in targets:
            for k in range(8):
                ram, obj, sp = self.kind65_case(target=tg)
                ram.wr(self.TRANS, 1, rng.choice([1, 0xFF, 7]))
                if tg not in (self.TRANS,):
                    ram.wr(tg, 1, rng.choice([0, 0, 0, 1, 0x80]))
                self.kind65_run(ram, obj, sp, "b21a_obj_kind65_tick_overlap")

    # ---- the two draws: the SpriteDraw3D world ----

    def draw_world(self, sp):
        rng = self.rng
        A = self.AREA
        ram = self.world(0x300)
        self.sprite_env(ram, sp)                           # GTE state, tables, a sprite record at A + 0x100, PGXP on in 4 %, a 6021 in the sine table in 3 %
        self.fill(ram, self.DESC, 0x20)                    # the shared descriptor, with stale fields
        ram.wr(self.SHEET, 4, rng.choice([A + 0x100] * 12 + [A + 0x180, A + 0x200, 0, A + 0x600]))
        self.fill(ram, A + 0x1000, 0x10)
        return ram

    def rec_pos(self):
        rng = self.rng
        return [rng.choice([0, 0, 10, -10 & 0xFFFF, rng.randrange(-300, 300) & 0xFFFF, rng.getrandbits(16), 0x7FFF, 0x8000, self.r16()]) for _ in range(3)]

    # ---- ObjKind61Draw ----

    def kind61_case(self):
        rng = self.rng
        A = self.AREA
        sp = self.sp_pick()
        ram = self.draw_world(sp)
        obj = A + 0x400 + 4 * rng.randrange(0, 8)
        rec = A + 0xC00 + 4 * rng.randrange(0, 8)
        self.fill(ram, obj, 0x80)
        self.fill(ram, rec, 0x20)
        for off, v in zip((0, 2, 4), self.rec_pos()):
            ram.wr(rec + off, 2, v)
        ram.wr(obj + 76, 4, rec)
        ram.wr(obj + 80, 2, rng.choice([1, 1, 1, 1, 1, 0, 2, 0xFFFF, 0x8001, rng.getrandbits(16)]))
        ram.wr(obj + 82, 2, rng.choice([0, 0, 1, 2, 5, 8, 9, 10, 30, 100, 0x7FFF, 0x8000, 0xFFFF, 0xFFF8, 0x0100, rng.getrandbits(16)]))
        ram.wr(obj + 84, 2, rng.choice([0, 20, 21, 31, 32, 33, 100, 2048, 0x7FFF, 0x8000, 0xFFFF, 0xFFEB, 6144, 600, 2000, rng.getrandbits(16)]))
        ram.wr(0x80079258, 2, rng.choice([320, 256, 240, 0, 0xFFFF, 1, rng.getrandbits(16)]))
        ram.wr(0x8007925A, 2, rng.choice([240, 256, 200, 0, 0xFFFF, 1, rng.getrandbits(16)]))
        ram.ws = rng.random() < 0.1
        return ram, obj, sp

    def kind61_run(self, ram, obj, sp, tag="b21a_obj_kind61_draw"):
        return self.one(ram, 0x800BC098, tag, "mmr_obj_kind61_draw", (obj,), "out", (sp, obj), sp, ((sp - 56 - 0x100, sp - 56), (sp - 24, sp)), spy=True)

    def test_obj_kind61_draw(self):
        seen = set()
        for k in range(4500):
            ram, obj, sp = self.kind61_case()
            on = sext_half(ram.rd(obj + 80, 2)) == 1
            r = self.kind61_run(ram, obj, sp)
            seen.add((on, r is None))
        self.assertIn((False, False), seen)
        self.assertIn((True, False), seen)
        self.assertTrue(any(s[1] for s in seen), "no case declined")
        self.assert_all_executed("b21a_obj_kind61_draw", 0x800BC098)

    def test_obj_kind61_draw_halo_and_late_decline(self):
        """Cases that reach the halo (+80 = 1, +84 large): every decline (PGXP on, a 6021 in the sine table, an overflow) undoes the rectangle and the +84
        update, checked here on the C alone too, not only by `chk`."""
        rng = self.rng
        late = 0
        halo = 0
        for k in range(3000):
            ram, obj, sp = self.kind61_case()
            ram.wr(obj + 80, 2, 1)
            ram.wr(obj + 84, 2, rng.choice([100, 2048, 600, 0x7FFF, 40]))
            probe = ram.copy()
            out = ctypes.c_uint32(0)
            r = self.c("mmr_obj_kind61_draw")(ctypes.byref(probe.guest()), sp, obj, ctypes.byref(out))
            if r == 0:
                late += 1
                self.assertEqual(probe.m == ram.m, True)
                self.assertEqual((probe.gx.d, probe.gx.c), (ram.gx.d, ram.gx.c))
            else:
                halo += probe.rd(self.DESC + 20, 2) == 512
            self.kind61_run(ram, obj, sp, "b21a_obj_kind61_draw_halo")
        self.assertGreater(late, 20)
        self.assertGreater(halo, 500)

    def test_obj_kind61_draw_overlaps(self):
        """The record pointer is read again for each coordinate and the object may overlap the shared descriptor, the frame, the primitive area."""
        rng = self.rng
        n = 0
        for k in range(1500):
            ram, obj, sp = self.kind61_case()
            ram.wr(obj + 80, 2, 1)
            ram.wr(obj + 84, 2, rng.choice([100, 2048, 600]))
            target = rng.choice([self.DESC + 4 * rng.randrange(-4, 9), self.DESC + 2 * rng.randrange(-6, 18), 0x80079254 + 4 * rng.randrange(-4, 4)])
            obj2 = target - 4 * rng.choice([76, 80, 82, 84]) // 4 - (0 if rng.random() < 0.5 else 2)
            for off in (76, 80, 82, 84):
                ram.wr(obj2 + off, 4, ram.rd(obj + off, 4))
            ram.wr(obj2 + 76, 4, ram.rd(obj + 76, 4))
            self.kind61_run(ram, obj2, sp, "b21a_obj_kind61_draw_overlap")
            n += 1
        self.assertGreater(n, 500)

    # ---- ObjKind66Draw ----

    SPS66 = [0x801F0000] * 6 + [0x801C0000 + 8 * i for i in range(0, 40, 7)] + [0x80000020, 0x80000024, 0x8000002C, 0x80000034, 0x80000038, 0x80000040]

    def kind66_case(self, sp=None):
        rng = self.rng
        A = self.AREA
        sp = rng.choice(self.SPS66) if sp is None else sp
        ram = self.draw_world(sp)
        self.sphere_world(ram)
        obj = A + 0x400 + 4 * rng.randrange(0, 8)
        rec = A + 0xC00 + 4 * rng.randrange(0, 8)
        self.fill(ram, obj, 0x80)
        self.fill(ram, rec, 0x20)
        for off, v in zip((0, 2, 4), self.rec_pos()):
            ram.wr(rec + off, 2, v)
        ram.wr(rec + 6, 2, rng.choice([rng.randrange(1, 400), rng.randrange(1, 400), rng.randrange(1, 400), 1, 50, 204, 819, 0, 0xFFFF, 0x8000, 0x7FFF,
                                       rng.getrandbits(16), rng.randrange(-5, 1) & 0xFFFF]))
        ram.wr(obj + 76, 4, rec)
        ram.pgxp = rng.random() < 0.04
        ram.ws = rng.random() < 0.1
        return ram, obj, sp

    def kind66_run(self, ram, obj, sp, tag="b21a_obj_kind66_draw"):
        return self.one(ram, 0x800BD528, tag, "mmr_obj_kind66_draw", (obj,), "out", (sp, obj), sp, ((sp - 32 - 0x100, sp - 32), (sp - 16, sp)), spy=True)

    def test_obj_kind66_draw(self):
        seen = set()
        for k in range(6000):
            ram, obj, sp = self.kind66_case()
            r = self.kind66_run(ram, obj, sp)
            seen.add(("declined" if r is None else ("hidden" if r == 0 else "drawn")))
        self.assertEqual(seen, {"declined", "hidden", "drawn"})
        self.assert_all_executed("b21a_obj_kind66_draw", 0x800BD528)

    def test_obj_kind66_draw_decline_restores(self):
        """Visible cases only: every decline (PGXP on, a callee's overflow or 6021, the sp edge of SphereVisible) leaves memory and the GTE words as they were
        (the SphereVisible work is undone with SpriteDraw3D's, one shared mark), checked on the C alone."""
        rng = self.rng
        late = 0
        for k in range(3000):
            ram, obj, sp = self.kind66_case()
            probe = ram.copy()
            out = ctypes.c_uint32(0)
            r = self.c("mmr_obj_kind66_draw")(ctypes.byref(probe.guest()), sp, obj, ctypes.byref(out))
            if r == 0:
                late += 1
                self.assertEqual(probe.m == ram.m, True)
                self.assertEqual((probe.gx.d, probe.gx.c), (ram.gx.d, ram.gx.c))
            self.kind66_run(ram, obj, sp, "b21a_obj_kind66_draw_decline")
        self.assertGreater(late, 50)

    def test_obj_kind66_draw_overlaps(self):
        """The record pointer is read again for each of the four stores: the object overlaps the shared descriptor and the frame."""
        rng = self.rng
        n = 0
        for k in range(2500):
            ram, obj, sp = self.kind66_case()
            ram.pgxp = False
            target = rng.choice([self.DESC + 4 * rng.randrange(-4, 9), self.DESC + 2 * rng.randrange(-6, 18)])
            obj2 = target - rng.choice([76, 76, 76]) - 2 * rng.randrange(0, 3)
            ram.wr(obj2 + 76, 4, ram.rd(obj + 76, 4))
            self.kind66_run(ram, obj2, sp, "b21a_obj_kind66_draw_overlap")
            n += 1
        self.assertGreater(n, 500)

    # ---- table, guards, credits ----

    def test_guards_and_rows(self):
        import re
        with open(os.path.join(REPO, "mods", "plugins", "mmr_decomp.c")) as fh:
            src = fh.read()
        rows = re.findall(r"\{0x([0-9A-F]{8})u, \"(b21a_\w+)\", ov_\w+, (g_guard_\w+), (\d+)\}", src)
        self.assertEqual(sorted(int(a, 16) for a, *_ in rows), sorted(BATCH21A_ENTRIES.values()))
        guards = {m.group(1): tuple(int(x, 16) for x in re.findall(r"0x([0-9A-F]{8})u", m.group(2))) for m in
                  re.finditer(r"g_guard_(b21a_\w+)\[4\] = \{([^}]*)\}", src)}
        for a, label, guard, credit in rows:
            self.assertEqual(guard, "g_guard_" + label)
            words = tuple(self.base.rd(int(a, 16) + 4 * i, 4) for i in range(4))
            self.assertEqual(guards[label], words, label)

    def test_zz_credits(self):
        """The credit of each row = the mean instruction count of the original (callees and delay slots included, taken cases only), rounded, over a fixed
        sample (own generator, so that the number does not depend on the other tests)."""
        import re
        with open(os.path.join(REPO, "mods", "plugins", "mmr_decomp.c")) as fh:
            src = fh.read()
        rows = {int(a, 16): int(c) for a, label, c in re.findall(r"\{0x([0-9A-F]{8})u, \"(b21a_\w+)\", ov_\w+, (?:NULL|g_guard_\w+), (\d+)\}", src)}
        self.assertEqual(sorted(rows), sorted(BATCH21A_ENTRIES.values()))
        self.rng = random.Random(20261213)
        tags = {"obj_kind4_tick": "b21a_credit_kind4", "obj_kind54_tick": "b21a_credit_kind54", "obj_kind62_tick": "b21a_credit_kind62",
                "obj_kind65_tick": "b21a_credit_kind65", "obj_kind61_draw": "b21a_credit_kind61", "obj_kind66_draw": "b21a_credit_kind66"}
        for t in tags.values():
            self.icounts.pop(t, None)
        for _ in range(500):
            ram, obj, sp = self.kind4_case(poison=0.0)
            self.kind4_run(ram, obj, sp, tags["obj_kind4_tick"])
            ram, obj, sp = self.kind54_case()
            self.kind54_run(ram, obj, sp, tags["obj_kind54_tick"])
            ram, obj, sp = self.kind62_case()
            self.kind62_run(ram, obj, sp, tags["obj_kind62_tick"])
            ram, obj, sp = self.kind65_case()
            self.kind65_run(ram, obj, sp, tags["obj_kind65_tick"])
            ram, obj, sp = self.kind61_case()
            self.kind61_run(ram, obj, sp, tags["obj_kind61_draw"])
            ram, obj, sp = self.kind66_case()
            self.kind66_run(ram, obj, sp, tags["obj_kind66_draw"])
        wrong = {}
        for tag, t in tags.items():
            counts = self.icounts[t]
            credit = int(sum(counts) / len(counts) + 0.5)
            print("CREDIT b21a_%s %d (mean of %d, min %d, max %d)" % (tag, credit, len(counts), min(counts), max(counts)))
            wrong[tag] = (rows[BATCH21A_ENTRIES[tag]], credit)
        self.assertEqual({k: v for k, v in wrong.items() if v[0] != v[1]}, {})


BATCH21B_ENTRIES = {"attack_indicator_a_start": 0x800ABB94, "attack_indicator_a_update": 0x800ABC98, "attack_indicator_b_start": 0x800ABD74,
                    "attack_indicator_b_update": 0x800ABE00, "stun_area_start": 0x800ACF04, "splash_effect_start": 0x800AD47C}


@unittest.skipUnless(CC, "no C compiler")
@unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
class DecompBatch21b(_OriginalVsC, unittest.TestCase):
    """Batch 21, group 21b: the effect handlers of GAME.BIN AttackIndicatorAStart, AttackIndicatorAUpdate, AttackIndicatorBStart, AttackIndicatorBUpdate,
    StunAreaStart and SplashEffectStart against the original instructions, callees included (TweenSet16, TweenStart16, ColorTweenSet and ColorTweenStart run
    as the original code in the interpreter). Every case compares every byte of RAM (the dead frames of the original apart), the GTE words, the v0 the original
    leaves and the saved registers. The racer is also placed so that its layer byte +952 is a field of the effect record. Decline: AttackIndicatorAStart on a
    zero byte +279 (the original breaks: the interpreter traps), with every store undone. Every test counts its real cases: a filter cannot skip them all."""

    c = DecompBatch5.c
    fill = DecompBatch8.fill
    rregs = DecompBatch20b.rregs
    orig = DecompBatch20b.orig
    same_memory = DecompBatch20b.same_memory
    AREA = 0x80140000
    LIMIT = 120000
    SP = 0x801F0000
    R = AREA + 0x2000        # the racer
    E = AREA + 0x6400        # the effect record
    outcomes = {}
    icount = {}
    covered = {}
    cases = {}

    def world(self, ram, life=None, flag=None, div=None):
        """Random bytes around the racer and the effect; the life, the flag byte +278 and the divisor byte +279 set to interesting values."""
        rng = self.rng
        self.fill(ram, self.AREA + 0x2000, 0x5000)
        e = self.E
        if life is None:
            life = rng.choice((0, 1, 499, 500, 501, 502, 999, 1000, 1001, 1002, 0xFFFFFFFF, 0x80000000, 0x7FFFFFFF, rng.getrandbits(32), rng.randrange(0, 2000),
                               rng.randrange(0, 2000)))
        ram.wr(e + 4, 4, life)
        ram.wr(e + 278, 1, rng.choice((0, 0, 0, 1, 0xFF, 0x80, rng.getrandbits(8))) if flag is None else flag)
        ram.wr(e + 279, 1, rng.choice((0, 1, 0xFF, 0x7F, 0x80, 0x81, 2, 3, 0xFE, rng.getrandbits(8), rng.getrandbits(8))) if div is None else div)
        return ram

    def place(self, ram, kind):
        """kind 0: the normal place; else the effect record is moved so that the racer's byte +952 lies on one of its fields (`which` below), after the
        fill, with the racer byte holding a random value there."""
        rng = self.rng
        if kind == 0:
            return self.E
        off = rng.choice((256, 278, 279, 4, 226, 227, 80, 100, 72, 92, 216, 217, 255, 257, 0x10, 0x20))
        e = self.R + 952 - off
        self.fill(ram, e, 0x120)
        ram.wr(e + 278, 1, rng.choice((0, 0, 1, 0xFF)))
        ram.wr(e + 279, 1, rng.choice((1, 0xFF, 2, 0x7F)))
        ram.wr(e + 4, 4, rng.choice((0, 300, 700, 1000, rng.getrandbits(32))))
        return e

    def keep_ok(self, out, regs):
        for k in (16, 17, 18, 19, 20, 21, 22, 23, 28, 29, 30, 31):
            self.assertEqual(out[k], {29: self.SP, 31: SENTINEL}.get(k, regs.get(k, 0)) & 0xFFFFFFFF, "register %d" % k)

    def one(self, tag, ram, args, call, what=""):
        """call(guest, v0 pointer) -> the C's return value (1 = v0 set, 0 = declined). Returns (ref, out, r); ref is None where the original traps."""
        regs = self.rregs(drop=tuple(range(4, 4 + len(args))))
        o = self.orig(ram, tag, BATCH21B_ENTRIES[tag], args, regs=regs)
        got = ram.copy()
        v0 = ctypes.c_uint32(0xCAFE0001)
        r = call(got.guest(), v0)
        self.cases[tag] = self.cases.get(tag, 0) + 1
        if o is None:
            self.assertEqual(r, 0, "the original traps, the C must decline " + what)
            self.assertEqual(got.m == ram.m, True, "nothing may be written when it declines " + what)
            self.assertEqual((got.gx.d, got.gx.c), (ram.gx.d, ram.gx.c))
            self.assertEqual(v0.value, 0xCAFE0001)
            self.outcomes.setdefault(tag, [0, 0])[0] += 1
            return None, None, 0
        ref, out, _ = o
        self.assertEqual(r, 1, "declined " + what)
        self.outcomes.setdefault(tag, [0, 0])[1] += 1
        self.same_memory(ref, got, what)
        self.assertEqual(v0.value, out[2], "v0 " + what)
        self.keep_ok(out, regs)
        return ref, out, r

    def a_start(self, ram, e, what=""):
        fn = self.c("mmr_attack_indicator_a_start")
        return self.one("attack_indicator_a_start", ram, (0, e), lambda g, v0: fn(ctypes.byref(g), self.SP, e, ctypes.byref(v0)), what or "effect %08X" % e)

    def b_start(self, ram, e, what=""):
        fn = self.c("mmr_attack_indicator_b_start")
        return self.one("attack_indicator_b_start", ram, (0, e), lambda g, v0: fn(ctypes.byref(g), self.SP, e, ctypes.byref(v0)), what or "effect %08X" % e)

    def stun(self, ram, e, what=""):
        fn = self.c("mmr_stun_area_start")
        return self.one("stun_area_start", ram, (0, e), lambda g, v0: fn(ctypes.byref(g), self.SP, e, ctypes.byref(v0)), what or "effect %08X" % e)

    def splash(self, ram, e, what=""):
        fn = self.c("mmr_splash_effect_start")
        return self.one("splash_effect_start", ram, (0, e), lambda g, v0: fn(ctypes.byref(g), self.SP, e, ctypes.byref(v0)), what or "effect %08X" % e)

    def a_update(self, ram, racer, e, what=""):
        fn = self.c("mmr_attack_indicator_a_update")
        return self.one("attack_indicator_a_update", ram, (racer, e), lambda g, v0: fn(ctypes.byref(g), self.SP, racer, e, ctypes.byref(v0)),
                        what or "racer %08X effect %08X" % (racer, e))

    def b_update(self, ram, racer, e, what=""):
        fn = self.c("mmr_attack_indicator_b_update")
        return self.one("attack_indicator_b_update", ram, (racer, e), lambda g, v0: fn(ctypes.byref(g), self.SP, racer, e, ctypes.byref(v0)),
                        what or "racer %08X effect %08X" % (racer, e))

    # ---- AttackIndicatorAStart ----

    def test_attack_indicator_a_start(self):
        rng = self.rng
        taken = declined = 0
        for k in range(1200):
            ram = self.world(self.base.copy())
            ref, out, r = self.a_start(ram, self.E)
            if r:
                taken += 1
            else:
                declined += 1
                self.assertEqual(ram.rd(self.E + 279, 1), 0)
        self.assertGreater(taken, 800)
        self.assertGreater(declined, 20)
        self.assert_all_executed("attack_indicator_a_start", BATCH21B_ENTRIES["attack_indicator_a_start"], impossible=self.A_START_IMPOSSIBLE)

    # the second `break` (INT_MIN / -1: the dividend is 4096) cannot run, nor the instructions after it that only it skips
    A_START_IMPOSSIBLE = (0x800ABC78,)

    def test_a_start_divisors(self):
        """Every value of the signed byte +279: the step 4096 / d (truncated toward zero, negative for the high bytes) goes to the half +252 and v0; 0 declines."""
        rng = self.rng
        seen = set()
        for d in range(256):
            for life in (0, 1500):
                ram = self.world(self.base.copy(), life=life, div=d)
                ref, out, r = self.a_start(ram, self.E, "divisor byte %02X" % d)
                self.assertEqual(r, 0 if d == 0 else 1)
                if r:
                    sd = d - 256 if d >= 128 else d
                    want = int(4096 / sd) & 0xFFFFFFFF
                    self.assertEqual(out[2], want)
                    self.assertEqual(ref.rd(self.E + 252, 2), want & 0xFFFF)
                    seen.add(d)
        self.assertEqual(len(seen), 255)

    def test_a_start_zero_divisor_declines_untouched(self):
        """A zero divisor byte: the original traps (break) after its stores, the C undoes all of its own: memory and GTE words as they were."""
        n = 0
        for k in range(150):
            ram = self.world(self.base.copy(), div=0)
            fn = self.c("mmr_attack_indicator_a_start")
            self.assertIsNone(self.orig(ram, "a_start_zero", BATCH21B_ENTRIES["attack_indicator_a_start"], (0, self.E)))
            got = ram.copy()
            v0 = ctypes.c_uint32(0x1234)
            self.assertEqual(fn(ctypes.byref(got.guest()), self.SP, self.E, ctypes.byref(v0)), 0)
            self.assertEqual(got.m == ram.m, True)
            self.assertEqual((got.gx.d, got.gx.c), (ram.gx.d, ram.gx.c))
            self.assertEqual(v0.value, 0x1234)
            n += 1
        self.assertEqual(n, 150)

    # ---- the two updates ----

    def test_attack_indicator_a_update(self):
        rng = self.rng
        res = set()
        for k in range(1500):
            ram = self.world(self.base.copy())
            e = self.place(ram, 0 if k % 4 else 1)
            ref, out, r = self.a_update(ram, self.R, e)
            res.add((ram.rd(e + 278, 1) != 0, (ram.rd(e + 4, 4) ^ 0x80000000) < (501 ^ 0x80000000)))
        self.assertEqual(res, {(True, True), (True, False), (False, True), (False, False)})
        self.assertGreater(self.cases["attack_indicator_a_update"], 1000)
        self.assert_all_executed("attack_indicator_a_update", BATCH21B_ENTRIES["attack_indicator_a_update"])

    def test_attack_indicator_b_update(self):
        res = set()
        for k in range(1500):
            ram = self.world(self.base.copy())
            e = self.place(ram, 0 if k % 4 else 1)
            ref, out, r = self.b_update(ram, self.R, e)
            res.add((ram.rd(e + 278, 1) != 0, (ram.rd(e + 4, 4) ^ 0x80000000) < (1001 ^ 0x80000000)))
        self.assertEqual(res, {(True, True), (True, False), (False, True), (False, False)})
        self.assertGreater(self.cases["attack_indicator_b_update"], 1000)
        self.assert_all_executed("attack_indicator_b_update", BATCH21B_ENTRIES["attack_indicator_b_update"])

    def test_update_thresholds(self):
        """The life compared as a signed word: A < 501, B < 1001, at the boundary on both sides and with the sign bit set; the flag byte as a signed byte."""
        for life in (0, 1, 499, 500, 501, 502, 1000, 1001, 1002, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, 0xFFFFFE0C):
            for flag in (0, 1, 0x7F, 0x80, 0xFF):
                ram = self.world(self.base.copy(), life=life, flag=flag)
                a = self.a_update(ram.copy(), self.R, self.E, "A life %08X flag %02X" % (life, flag))
                b = self.b_update(ram.copy(), self.R, self.E, "B life %08X flag %02X" % (life, flag))
                if flag == 0:
                    sl = life - (1 << 32) if life >= 1 << 31 else life
                    self.assertEqual(a[0].rd(self.E + 278, 1), 1 if sl < 501 else 0)
                    self.assertEqual(b[0].rd(self.E + 278, 1), 1 if sl < 1001 else 0)
                else:
                    self.assertEqual(a[0].rd(self.E + 278, 1), flag)
        self.assertGreater(self.cases["attack_indicator_a_update"], 60)

    def test_update_flag_increment_wraps(self):
        """The flag byte is 0 on the path that increments it, so it ends at 1; v0 is then 1 (the byte reloaded + 1)."""
        for k in range(100):
            ram = self.world(self.base.copy(), life=self.rng.randrange(0, 500), flag=0)
            ref, out, r = self.a_update(ram, self.R, self.E)
            self.assertEqual((out[2], ref.rd(self.E + 278, 1)), (1, 1))
        self.assertGreater(self.cases["attack_indicator_a_update"], 100)

    # ---- AttackIndicatorBStart ----

    def test_attack_indicator_b_start(self):
        before = self.outcomes.get("attack_indicator_b_start", [0, 0])[1]
        for k in range(1000):
            ram = self.world(self.base.copy())
            self.b_start(ram, self.E)
        self.assertEqual(self.outcomes["attack_indicator_b_start"][1] - before, 1000)
        self.assert_all_executed("attack_indicator_b_start", BATCH21B_ENTRIES["attack_indicator_b_start"])

    # ---- StunAreaStart / SplashEffectStart ----

    def test_stun_area_start(self):
        before = self.outcomes.get("stun_area_start", [0, 0])[1]
        for k in range(1000):
            ram = self.world(self.base.copy())
            self.stun(ram, self.E)
        self.assertEqual(self.outcomes["stun_area_start"][1] - before, 1000)
        self.assert_all_executed("stun_area_start", BATCH21B_ENTRIES["stun_area_start"])

    def test_splash_effect_start(self):
        before = self.outcomes.get("splash_effect_start", [0, 0])[1]
        for k in range(1200):
            ram = self.world(self.base.copy())
            self.splash(ram, self.E)
        self.assertEqual(self.outcomes["splash_effect_start"][1] - before, 1200)
        self.assert_all_executed("splash_effect_start", BATCH21B_ENTRIES["splash_effect_start"])

    def test_start_overlaps(self):
        """The effect record placed so that its own tween blocks overlap the fields they read (the s16 +242 and +226 of the splash, the life +4, the colour
        sources +80 / +100) by moving the record: every byte offset in a window, so that the halves and words straddle the fixed blocks of the record."""
        rng = self.rng
        n = 0
        for k in range(600):
            ram = self.world(self.base.copy())
            e = self.E + rng.randrange(-24, 24)
            self.fill(ram, e, 0x120)
            self.splash(ram.copy(), e)
            self.stun(ram.copy(), e)
            self.b_start(ram.copy(), e)
            ram.wr(e + 279, 1, rng.choice((1, 0xFF, 3, 0x80)))
            self.a_start(ram.copy(), e)
            self.a_update(ram.copy(), self.R, e)
            self.b_update(ram.copy(), self.R, e)
            n += 1
        self.assertEqual(n, 600)

    def test_caller_registers_and_sp(self):
        """sp is the caller's: any stack position gives the same result (the frames are dead); the other argument registers do not matter."""
        rng = self.rng
        n = 0
        for sp in (0x801F0000, 0x801E8000, 0x801F0008, 0x801C0100):
            for k in range(40):
                ram = self.world(self.base.copy())
                regs = self.rregs(drop=(4, 5))
                for tag, fnname in (("stun_area_start", "mmr_stun_area_start"), ("splash_effect_start", "mmr_splash_effect_start"),
                                    ("attack_indicator_b_start", "mmr_attack_indicator_b_start")):
                    o = self.orig(ram, tag, BATCH21B_ENTRIES[tag], (0x1234, self.E), regs=regs, sp=sp)
                    ref, out, _ = o
                    got = ram.copy()
                    v0 = ctypes.c_uint32(0)
                    self.assertEqual(self.c(fnname)(ctypes.byref(got.guest()), sp, self.E, ctypes.byref(v0)), 1)
                    self.same_memory(ref, got, "sp %08X" % sp, sp=sp)
                    self.assertEqual(v0.value, out[2])
                    n += 1
        self.assertEqual(n, 480)

    # ---- table, guards, credits ----

    def test_guards_and_rows(self):
        import re
        with open(os.path.join(REPO, "mods", "plugins", "mmr_decomp.c")) as fh:
            src = fh.read()
        rows = re.findall(r"\{0x([0-9A-F]{8})u, \"(b21b_\w+)\", ov_\w+, (g_guard_\w+), (\d+)\}", src)
        self.assertEqual(sorted(int(a, 16) for a, *_ in rows), sorted(BATCH21B_ENTRIES.values()))
        guards = {m.group(1): tuple(int(x, 16) for x in re.findall(r"0x([0-9A-F]{8})u", m.group(2))) for m in
                  re.finditer(r"g_guard_(b21b_\w+)\[4\] = \{([^}]*)\}", src)}
        self.assertEqual(len(guards), 6)
        for a, label, guard, credit in rows:
            self.assertEqual(guard, "g_guard_" + label)
            words = tuple(self.base.rd(int(a, 16) + 4 * i, 4) for i in range(4))
            self.assertEqual(guards[label], words, label)

    def test_zz_credits(self):
        """The credit of each row = the mean instruction count of the original (callees and delay slots included), rounded, over a fixed sample (own
        generator, so that the number does not depend on the other tests)."""
        import re
        with open(os.path.join(REPO, "mods", "plugins", "mmr_decomp.c")) as fh:
            src = fh.read()
        rows = {int(a, 16): int(c) for a, label, c in re.findall(r"\{0x([0-9A-F]{8})u, \"(b21b_\w+)\", ov_\w+, (?:NULL|g_guard_\w+), (\d+)\}", src)}
        self.assertEqual(sorted(rows), sorted(BATCH21B_ENTRIES.values()))
        self.rng = random.Random(20261213)
        for tag in BATCH21B_ENTRIES:
            self.icount.pop(tag, None)
        for _ in range(500):
            ram = self.world(self.base.copy(), flag=0, div=self.rng.choice((1, 2, 0xFF, 0x7F)))
            self.a_start(ram.copy(), self.E)
            self.b_start(ram.copy(), self.E)
            self.stun(ram.copy(), self.E)
            self.splash(ram.copy(), self.E)
            self.a_update(ram.copy(), self.R, self.E)
            self.b_update(ram.copy(), self.R, self.E)
        wrong = {}
        for tag, entry in BATCH21B_ENTRIES.items():
            counts = self.icount[tag]
            credit = int(sum(counts) / len(counts) + 0.5)
            print("CREDIT b21b_%s %d (mean of %d, min %d, max %d)" % (tag, credit, len(counts), min(counts), max(counts)))
            wrong[tag] = (rows[entry], credit)
        self.assertEqual({k: v for k, v in wrong.items() if v[0] != v[1]}, {})


BATCH21C_ENTRIES = {"fall_effect10_update": 0x800AC4B4, "fall_effect10_draw": 0x800AC608, "fall_effect13_update": 0x800A8764,
                    "fall_burn_effect_start": 0x800AC940, "reentry_aura_effect_start": 0x800AC2B0, "reentry_aura_effect_update": 0x800AC36C}
BATCH21C_NAMES = {"fall_effect10_update": "mmr_fall_effect10_update", "fall_effect10_draw": "mmr_fall_effect10_draw",
                  "fall_effect13_update": "mmr_fall_effect13_update", "fall_burn_effect_start": "mmr_fall_burn_effect_start",
                  "reentry_aura_effect_start": "mmr_reentry_aura_effect_start", "reentry_aura_effect_update": "mmr_reentry_aura_effect_update"}
BATCH21C_FRAME = {"fall_effect10_update": 48, "fall_effect10_draw": 72, "fall_effect13_update": 48, "fall_burn_effect_start": 64,
                  "reentry_aura_effect_start": 56, "reentry_aura_effect_update": 56}


@unittest.skipUnless(CC, "no C compiler")
@unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
class DecompBatch21c(_OriginalVsC, unittest.TestCase):
    """Batch 21, group 21c: the effect handlers of GAME.BIN FallEffect10Update, FallEffect10Draw, FallEffect13Update, FallBurnEffectStart, ReentryAuraEffectStart and
    ReentryAuraEffectUpdate against the original instructions, callees included (StateGet, ClockNow, RacerShowAll / HideAll, the tween and colour tween starts,
    RacerSetShading, RacerPartNode, NodeSetRotation / Scale / Position, TweenStop, MatrixScaleByVec and SpriteDraw3D run as the original code in the interpreter).
    The same comparison as batches 13 to 21a (`chk`: v0, every byte of RAM and all 64 GTE words, the dead register saves and callee frames of the original left
    out) and the coverage check. Declines: FallEffect10Draw where SpriteDraw3D does (PGXP on, an overflow of the original, FixMul 6021), FallEffect13Update with a
    node holder where NodeSetScale (PGXP on) or NodeSetRotation (FixMul 6021) do, FallBurnEffectStart where RacerSetShading does (a node list that never ends): each
    is shown to be a case the original cannot run through (the interpreter traps or gives up), a 6021 argument or the PGXP engine, and the memory and GTE words are
    those of the input. Every test counts its real cases: a filter cannot skip them all."""

    c = DecompBatch5.c
    fill = DecompBatch8.fill
    noise = DecompBatch11.noise
    r16 = DecompBatch11.r16
    v32 = DecompBatch11.v32
    spy_on_fixmul = DecompBatch7.spy_on_fixmul
    FIXMUL_SPY = DecompBatch7.FIXMUL_SPY
    SPY_FLAG = DecompBatch7.SPY_FLAG
    chk = DecompBatch13.chk
    proj_state = DecompBatch13.proj_state
    quad_world = DecompBatch11.quad_world
    sd3_world = DecompBatch15.sd3_world
    w19 = DecompBatch19b.world
    sprite_env = DecompBatch19b.sprite_env
    sin_poison = DecompBatch19b.sin_poison
    w20 = DecompBatch20c.world
    clock_world = DecompBatch9.clock_world
    rregs = DecompBatch20b.rregs
    orig = DecompBatch20b.orig
    AREA = 0x80140000
    LIMIT = 200000
    KEEP = 0xCAFE0001
    SP = 0x801F0000
    H16 = DecompBatch11.H16
    RAM_END = Ram.SIZE
    SIN = 0x80017CC0
    SHEET = 0x800BDDB4
    CTX = 0x800BE434
    R = AREA + 0x2000        # the racer
    M1 = AREA + 0x3000       # [R + 0x2E4], the first instance (its model parts)
    I2 = AREA + 0x3400       # [R + 0x2E8], the second instance
    ROOT = AREA + 0x3800     # [M1 + 4], the root node (its matrix at +16, the part list head at +8)
    PLIST = AREA + 0x3C00    # the part table
    E = AREA + 0x6400        # the effect record
    TAB = AREA + 0x7000      # the state entries of the context
    N2 = AREA + 0x7800       # [I2 + 4]
    NX = AREA + 0x7C00       # [R + 0x30C]
    NODES = AREA + 0x8000    # the part nodes (0x100 apart)
    BIG = AREA + 0x30000     # a long node list (0x80 apart)
    HOLD = AREA + 0xB000     # the word +268 of FallEffect13Update points here: the node is HOLD + 4 (its matrix at +20, position words at +40)
    ED = AREA + 0x800        # the effect of the draw
    QS = AREA + 0x1400       # the sprite sheet of the draw
    outcomes = {}
    icounts = {}
    icount = {}
    covered = {}

    @classmethod
    def setUpClass(cls):
        super().setUpClass()
        cls.gtmp = tempfile.mkdtemp()
        cls.real_gte = build_real_gte(cls.gtmp)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.gtmp, ignore_errors=True)
        super().tearDownClass()

    # ---- common ----

    def sp_pick(self):
        rng = self.rng
        return rng.choice([self.SP] * 6 + [0x801C0000 + 8 * rng.randrange(0, 40)])

    def ign(self, tag, sp):
        """The dead stack words of the original: its register saves, the outgoing argument words and the frames of its callees. What the C must write
        itself (the colour triples at frame + 32 and + 40, the sprite descriptor and colour of the draw) is compared."""
        f = sp - BATCH21C_FRAME[tag]
        if tag == "fall_effect10_draw":
            return ((f - 0x400, f), (sp - 16, sp))
        if tag == "fall_burn_effect_start":
            return ((f - 0x400, f + 32), (f + 44, sp))
        if tag in ("reentry_aura_effect_start", "reentry_aura_effect_update"):
            return ((f - 0x400, f + 32), (f + 36, sp))
        return ((f - 0x400, sp),)

    def go(self, ram, tag, args, cargs, sp, spy=False, what=""):
        """The original against the C: the original's v0, or None where the C declined (checked against the original by `chk`)."""
        try:
            return self.chk(ram, BATCH21C_ENTRIES[tag], args, BATCH21C_NAMES[tag], "b21c_" + tag, mode="out", cargs=cargs, sp=sp, spy=spy,
                            ignore=self.ign(tag, sp))
        except AssertionError as e:
            raise AssertionError("%s [sp %08X %s]" % (e, sp, what))

    def taken(self, tag):
        """[declined, taken] counts of `chk` for the tag."""
        return self.outcomes.get("b21c_" + tag, [0, 0])

    def pins(self, ram):
        """The pointers of the racer world, written again after the effect was moved over them."""
        ram.wr(self.R + 0x2E4, 4, self.M1)
        ram.wr(self.R + 0x2E8, 4, self.I2)
        ram.wr(self.R + 0x30C, 4, self.NX)
        ram.wr(self.I2 + 4, 4, self.N2)
        ram.wr(self.M1 + 4, 4, self.ROOT)
        ram.wr(self.M1 + 12, 4, self.PLIST)
        ram.wr(self.PLIST + 4, 4, self.PLIST + 0x40)
        ram.wr(self.CTX + 4, 4, self.TAB)

    def set_state(self, ram, racer, st):
        """The control state of the racer's slot (bits 7-13 of its state entry)."""
        slot = ram.rd(racer + 0x336, 2)
        if slot < 40:
            a = self.TAB + 12 * slot
            ram.wr(a, 4, (ram.rd(a, 4) & ~(0x7F << 7) & 0xFFFFFFFF) | (st << 7))

    def now1(self, ram):
        """ClockNow(1) of the world."""
        v = ram.rd(0x80069558, 4)
        if ram.rd(0x80069574, 4) & 2:
            v = (v + ram.rd(0x80069584, 4) - ram.rd(0x80069568, 4)) & 0xFFFFFFFF
        return v

    def effect_at(self, ram, kind):
        """kind 0: the normal place; else the effect record is moved over one of the racer's structures (random bytes, the pointers of the racer world put back
        afterwards), so that the reads that follow a store of the function see it."""
        rng = self.rng
        if kind == 0:
            return self.E
        base = rng.choice((self.R, self.M1, self.I2, self.ROOT, self.NX, self.N2))
        e = base + 4 * rng.randrange(-0x70, 0x70)
        self.fill(ram, e, 0x120)
        return e

    def code_clean(self, ram, tag, args, sp):
        """False where the original stores into the code (a wild pointer made by the overlap): the original would then run altered code."""
        ref = ram.copy()
        try:
            run_mips(ref, BATCH21C_ENTRIES[tag], args, limit=self.LIMIT, trap=True, sp=sp, v0=self.KEEP)
        except AssertionError:
            pass                                       # it traps or gives up: only a store into the code matters (it may be what made it trap)
        return ref.m[0x8000:0xD0000] == ram.m[0x8000:0xD0000]

    def sin_poison_at(self, ram, angles):
        """A 6021 (or its negation) in the sine table at one of the entries the given angles read."""
        rng = self.rng
        a = rng.choice(angles) & 0xFFF
        ram.wr(self.SIN + 2 * a, 2, rng.choice([6021, 0xE87B]))

    # ---- FallEffect10Update ----

    D_VALUES = (0, 1, 749, 750, 751, 752, 799, 800, 801, 899, 900, 901, 999, 1000, 1500, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, 0xFFFFFC18, 0x80000001, 10000, 123456)

    def f10u_case(self, kind=0, st=None, d=None, flag=None, w204=None):
        rng = self.rng
        sp = self.sp_pick()
        ram = self.w20(self.base.copy(), state17=0.8, loop=0.0)
        self.noise(ram)
        self.clock_world(ram)
        e = self.effect_at(ram, kind)
        racer = self.R if rng.random() > 0.04 else 0
        if d is None:
            d = rng.choice(self.D_VALUES + (rng.getrandbits(32), rng.randrange(0, 5000), rng.randrange(0, 5000)))
        ram.wr(e + 280, 4, (self.now1(ram) - d) & 0xFFFFFFFF)
        ram.wr(e + 278, 1, rng.choice((0, 0, 0, 1, 1, 2, 0xFF, 0x80, 0x7F, rng.getrandbits(8))) if flag is None else flag)
        ram.wr(e + 204, 4, rng.choice((0, 0, 0, 1, rng.getrandbits(32))) if w204 is None else w204)
        ram.wr(e + 220, 4, rng.choice((0, 0, 1, rng.getrandbits(32))))
        ram.wr(e + 210, 2, rng.choice((0, 1, 0xFFFF, 0x8000, 0x7FFF, 100, rng.getrandbits(16))))
        self.pins(ram)
        if st is None:
            st = 17 if rng.random() < 0.8 else rng.randrange(128)
        self.set_state(ram, self.R, st)
        return ram, racer, e, sp

    def f10u_run(self, ram, racer, e, sp, what=""):
        return self.go(ram, "fall_effect10_update", (racer, e), (racer, e), sp, what=what)

    def test_fall_effect10_update(self):
        rng = self.rng
        seen = set()
        n = skipped = 0
        before = self.taken("fall_effect10_update")[1]
        for k in range(3000):
            ram, racer, e, sp = self.f10u_case(kind=0 if k % 8 else 1)
            if e != self.E and not self.code_clean(ram, "fall_effect10_update", (racer, e), sp):
                skipped += 1
                continue
            flag = ram.rd(e + 278, 1)
            r = self.f10u_run(ram, racer, e, sp)
            self.assertIsNotNone(r)
            seen.add((racer != 0, e == self.E, flag if flag < 3 else 3))
            n += 1
        self.assertGreater(n, 2500)
        self.assertEqual(self.taken("fall_effect10_update")[1] - before, n)
        for key in ((True, True, 0), (True, True, 1), (True, True, 3), (False, True, 0), (True, False, 0)):
            self.assertIn(key, seen)
        self.assert_all_executed("b21c_fall_effect10_update", BATCH21C_ENTRIES["fall_effect10_update"])

    def test_fall_effect10_update_clock_thresholds(self):
        """The elapsed time (free clock - the word +280) at the boundaries: below 751 nothing happens to the racer; from 751 on, odd hundreds hide it and even
        ones show it (bit 5 of the word +0x31C); a negative elapsed time (as a signed word) counts as below."""
        n = 0
        for d in self.D_VALUES:
            for flag in (0, 1, 2):
                for w204 in (0, 5):
                    ram, racer, e, sp = self.f10u_case(st=17, d=d, flag=flag, w204=w204)
                    racer = self.R
                    expect = None if (d >= 0x80000000 or d < 751) else (0 if (d // 100) % 2 else 1)
                    want_before = self.rng.getrandbits(1) if expect is None else 1 - expect      # the visibility bit starts opposite to what it must become
                    w = ram.rd(self.R + 0x31C, 4) & ~0x20 & 0xFFFFFFFF
                    ram.wr(self.R + 0x31C, 4, w | (want_before << 5))
                    before = want_before
                    ram.wr(e + 278, 1, flag)
                    ram.wr(e + 204, 4, w204)
                    r = self.f10u_run(ram, racer, e, sp, "d %08X flag %d" % (d, flag))
                    self.assertIsNotNone(r)
                    probe = ram.copy()
                    out = ctypes.c_uint32(0)
                    self.assertEqual(self.c("mmr_fall_effect10_update")(ctypes.byref(probe.guest()), racer, e, ctypes.byref(out)), 1)
                    after = probe.rd(self.R + 0x31C, 4) >> 5 & 1
                    self.assertEqual(after, before if expect is None else expect, "d %08X" % d)
                    n += 1
        self.assertEqual(n, len(self.D_VALUES) * 6)

    def test_fall_effect10_update_flag_paths(self):
        """State 17 with the flag byte 0, 1 and the other values, the word +204 zero and not: the tween, the flag increment (0 -> 1, 1 -> 2) and the node z drop."""
        n = 0
        seen = set()
        for k in range(600):
            flag = (0, 1, 2, 0xFF, 0x80)[k % 5]
            w204 = (0, 7)[(k // 5) % 2]
            ram, racer, e, sp = self.f10u_case(st=17, flag=flag, w204=w204, d=self.rng.choice((0, 100, 800, 900, 5000)))
            if racer == 0:
                continue
            ram.wr(e + 220, 4, 0x1234)
            z0 = ram.rd(ram.rd(ram.rd(self.R + 740, 4) + 4, 4) + 44, 4)
            self.f10u_run(ram, racer, e, sp, "flag %02X +204 %d" % (flag, w204))
            probe = ram.copy()
            out = ctypes.c_uint32(0)
            self.c("mmr_fall_effect10_update")(ctypes.byref(probe.guest()), racer, e, ctypes.byref(out))
            seen.add((flag if flag < 3 else 3, w204 != 0, probe.rd(e + 278, 1)))
            self.assertEqual(out.value, 0x1234)
            n += 1
        self.assertGreater(n, 500)
        for key in ((0, False, 1), (0, True, 0), (1, False, 2), (1, True, 1), (2, False, 2), (3, False, 0xFF)):
            self.assertIn(key, seen)

    def test_fall_effect10_update_not_in_state_17(self):
        """Any other state: the word +12 = 0 and nothing else of the racer is touched; the end test of the word +220 still runs; a null racer skips it all."""
        n = 0
        for k in range(300):
            st = self.rng.choice((0, 16, 18, 1, 127, self.rng.randrange(128)))
            if st == 17:
                continue
            ram, racer, e, sp = self.f10u_case(st=st)
            self.f10u_run(ram, racer, e, sp, "state %d" % st)
            if racer:
                probe = ram.copy()
                out = ctypes.c_uint32(0)
                self.c("mmr_fall_effect10_update")(ctypes.byref(probe.guest()), racer, e, ctypes.byref(out))
                self.assertEqual(probe.rd(e + 12, 4), 0)
            n += 1
        self.assertGreater(n, 250)

    # ---- FallEffect10Draw ----

    def draw_world(self, sp):
        rng = self.rng
        A = self.AREA
        ram = self.w19(0x300)
        self.sprite_env(ram, sp)                        # GTE state, tables, a sprite record at A + 0x100, PGXP on in 4 %, a 6021 in the sine table in 3 %
        for k in range(0, 0x40, 4):                     # the sheet: the sprite records 3 * 28 and 2 * 28 bytes in, copies of the valid one
            ram.wr(self.QS + 84 + k, 4, ram.rd(A + 0x100 + k, 4))
        for k in range(0, 28, 4):
            ram.wr(self.QS + 56 + k, 4, ram.rd(A + 0x100 + k, 4))
        for off in (56, 84):
            if rng.random() < 0.3:
                ram.wr(self.QS + off + 20, 4, rng.getrandbits(32))
                ram.wr(self.QS + off + 24, 4, rng.getrandbits(32))
        ram.wr(self.SHEET, 4, rng.choice([self.QS] * 12 + [A + 0x100 - 56, A + 0x100 - 84, 0, A + 0x600 - 56]))
        self.fill(ram, self.ED, 0x120)
        e = self.ED
        pos = lambda: rng.choice([0, 0, 10, -10 & 0xFFFFFFFF, rng.randrange(-300, 300) & 0xFFFFFFFF, rng.getrandbits(16), 0x7FFF, 0x8000, self.v32()])
        for off in (60, 64, 68):
            ram.wr(e + off, 4, pos())
        for off in (162, 178):
            ram.wr(e + off, 2, self.r16())
        for off in (226, 242):
            ram.wr(e + off, 2, rng.choice([0, 1, 0x40, 0x100, 0x200, 0x400, 0x1000, 0xFFC0, 0x8000, 0x7FFF, self.r16(), rng.randrange(0, 0x800)]))
        ram.wr(e + 256, 1, rng.choice([0, 0, 0, 1, 2, 5, 0x10, 0xFF, 0xFE, 0x7F, 0x80, rng.getrandbits(8)]))
        ram.ws = rng.random() < 0.1
        return ram, e

    def draw_run(self, ram, e, sp, what=""):
        return self.go(ram, "fall_effect10_draw", (0, e), (sp, e), sp, spy=True, what=what)

    def test_fall_effect10_draw(self):
        rng = self.rng
        seen = set()
        for k in range(3000):
            sp = self.sp_pick()
            ram, e = self.draw_world(sp)
            r = self.draw_run(ram, e, sp)
            seen.add("declined" if r is None else "drawn")
        o = self.taken("fall_effect10_draw")
        self.assertGreater(o[1], 1500)
        self.assertGreater(o[0], 20)
        self.assertEqual(seen, {"declined", "drawn"})
        self.assert_all_executed("b21c_fall_effect10_draw", BATCH21C_ENTRIES["fall_effect10_draw"])

    def test_fall_effect10_draw_decline_restores(self):
        """Every decline (PGXP on, a 6021 in the sine table, an overflow of the original in a callee, the second SpriteDraw3D after the first built its sprite)
        leaves memory and the GTE words as they were, checked on the C alone too, not only by `chk`; the sprites are built where it takes the case."""
        rng = self.rng
        late = built = 0
        for k in range(2500):
            sp = self.sp_pick()
            ram, e = self.draw_world(sp)
            probe = ram.copy()
            out = ctypes.c_uint32(0)
            r = self.c("mmr_fall_effect10_draw")(ctypes.byref(probe.guest()), sp, e, ctypes.byref(out))
            if r == 0:
                late += 1
                self.assertEqual(probe.m == ram.m, True)
                self.assertEqual((probe.gx.d, probe.gx.c), (ram.gx.d, ram.gx.c))
            else:
                built += probe.m != ram.m
            self.draw_run(ram, e, sp)
        self.assertGreater(late, 20)
        self.assertGreater(built, 1000)

    def test_fall_effect10_draw_second_sprite_declines(self):
        """The first sprite is small (s16 +226) and the second huge (s16 +242): the original builds the first (the write pointer 0x80068AFC moves) and then traps on
        an `addi` in the second. The C declines after the first sprite and puts its stores and the GTE words back (checked on the C alone, and by `chk`).
        `late` counts the cases where the original really got that far."""
        rng = self.rng
        late = 0
        for k in range(4000):
            sp = self.sp_pick()
            ram, e = self.draw_world(sp)
            ram.pgxp = False
            ptr = ram.rd(0x80068AFC, 4)
            ram.wr(e + 226, 2, rng.choice([0, 1, 0x40]))
            ram.wr(e + 242, 2, rng.choice([0x7FFF, 0x8000, 0xFFFF, 0x4000, 0x2000, 0x1000, 0xC000]))
            ref = ram.copy()
            trapped = False
            try:
                run_mips(ref, BATCH21C_ENTRIES["fall_effect10_draw"], (0, e), limit=self.LIMIT, trap=True, sp=sp, v0=self.KEEP)
            except AssertionError:
                trapped = True
            probe = ram.copy()
            out = ctypes.c_uint32(0)
            r = self.c("mmr_fall_effect10_draw")(ctypes.byref(probe.guest()), sp, e, ctypes.byref(out))
            if r == 0:
                self.assertEqual(probe.m == ram.m, True)
                self.assertEqual((probe.gx.d, probe.gx.c), (ram.gx.d, ram.gx.c))
                late += trapped and ref.rd(0x80068AFC, 4) != ptr         # the first sprite was built, the second made the original trap
            self.draw_run(ram, e, sp, "sizes %04X %04X" % (ram.rd(e + 226, 2), ram.rd(e + 242, 2)))
        self.assertGreater(late, 15)

    def test_fall_effect10_draw_effect_overlaps_frame(self):
        """The effect record placed over the frame (the colour bytes, the descriptor words): every read of the original that follows one of its stores. Only
        placements whose every field lies in the live part of the frame or above the caller's sp are used (the register saves and the callees' frames are
        dead, and read back by the original)."""
        rng = self.rng
        n = tries = 0
        fields = ((60, 4), (64, 4), (68, 4), (80, 1), (81, 1), (82, 1), (162, 2), (178, 2), (226, 2), (242, 2), (256, 1))
        while n < 600 and tries < 20000:
            tries += 1
            sp = self.SP
            f = sp - 72
            off = rng.choice((80, 81, 82, 60, 64, 68, 162, 178, 226, 242, 256))
            e = f + rng.choice((16, 20, 24, 28, 32, 34, 36, 38, 40, 48, 49, 50, 51)) - off + rng.choice((0, 0, 1, 2, 4))
            if not all((f + 16 <= e + o and e + o + sz <= f + 52) or e + o >= sp for o, sz in fields):
                continue
            ram, e0 = self.draw_world(sp)
            ram.pgxp = False
            for o, sz in fields:
                ram.wr(e + o, 1, rng.getrandbits(8))
            ram.wr(e + 256, 1, rng.choice((0, 1, 0xFF)))
            self.draw_run(ram, e, sp, "overlap %08X" % e)
            n += 1
        self.assertEqual(n, 600)

    # ---- FallEffect13Update ----

    def f13_case(self, kind=0, st=None, flag=None, holder=None, w204=None):
        rng = self.rng
        A = self.AREA
        sp = self.sp_pick()
        ram = self.w20(self.base.copy(), state17=0.85, loop=0.0)
        self.noise(ram)
        self.clock_world(ram)
        self.fill(ram, self.HOLD, 0x100)
        e = self.effect_at(ram, kind)
        for off in (284, 288, 292):
            ram.wr(e + off, 4, rng.choice([0, 1, 0xFFFFFFFF, rng.randrange(-300, 300) & 0xFFFFFFFF, self.v32()]))
        ram.wr(e + 268, 4, (self.HOLD if rng.random() < 0.8 else 0) if holder is None else holder)
        ram.wr(e + 194, 2, rng.choice([0, 1, 0x400, 0xFFF, 0x1000, 0xFFFF, 0x8000, self.r16(), rng.getrandbits(16)]))
        ram.wr(e + 204, 4, rng.choice((0, 0, 0, 5, rng.getrandbits(32))) if w204 is None else w204)
        ram.wr(e + 210, 2, rng.choice((0, 1, 0xFFFF, 0x8000, 100, rng.getrandbits(16))))
        ram.wr(e + 278, 1, rng.choice((0, 0, 0, 1, 1, 1, 2, 0xFF, 0x80, rng.getrandbits(8))) if flag is None else flag)
        for off in (44, 48, 52):
            ram.wr(ram.rd(self.R + 740, 4) + off, 4, rng.choice([0x1000, 0x1000, 0x800, 0, self.v32(), rng.getrandbits(32)]))
        self.pins(ram)
        if st is None:
            st = 17 if rng.random() < 0.85 else rng.randrange(128)
        self.set_state(ram, self.R, st)
        ram.pgxp = rng.random() < 0.06
        if rng.random() < 0.04:
            ang = sext_half(ram.rd(e + 194, 2))
            self.sin_poison_at(ram, [-1024, 0, 1024, -ang, -ang + 1024])
        return ram, self.R, e, sp

    def f13_run(self, ram, racer, e, sp, what=""):
        return self.go(ram, "fall_effect13_update", (racer, e), (sp, racer, e), sp, spy=True, what=what)

    def test_fall_effect13_update(self):
        seen = set()
        n = skipped = 0
        for k in range(3000):
            ram, racer, e, sp = self.f13_case(kind=0 if k % 8 else 1)
            if e != self.E and not self.code_clean(ram, "fall_effect13_update", (racer, e), sp):
                skipped += 1
                continue
            flag = ram.rd(e + 278, 1)
            slot = ram.rd(self.R + 0x336, 2)
            st17 = (ram.rd(self.TAB + 12 * slot, 4) >> 7 & 0x7F) == 17 if slot < 40 else None
            r = self.f13_run(ram, racer, e, sp)
            seen.add((st17, flag if flag < 2 else 2, ram.rd(e + 268, 4) != 0, ram.rd(e + 204, 4) != 0, r is None))
            n += 1
        o = self.taken("fall_effect13_update")
        self.assertGreater(n, 2500)
        self.assertGreater(o[1], 1800)
        self.assertGreater(o[0], 20)
        for key in ((True, 0, True, False, False), (True, 1, True, False, False), (True, 0, False, False, False), (True, 1, False, False, False),
                    (True, 2, True, False, False), (True, 0, True, True, False), (True, 1, True, True, False), (False, 0, True, False, False)):
            self.assertIn(key, seen)
        self.assert_all_executed("b21c_fall_effect13_update", BATCH21C_ENTRIES["fall_effect13_update"])

    def test_fall_effect13_update_pgxp_and_6021_decline(self):
        """With a node holder (flag 0 or 1, state 17) PGXP on declines with nothing written; with no holder, or in another state, the case is taken whatever PGXP
        says (no GTE work); a 6021 in the sine table where NodeSetRotation reads declines too (the original passes it to FixMul)."""
        rng = self.rng
        dec = took_nohold = poisoned = 0
        for k in range(900):
            flag = k % 2
            ram, racer, e, sp = self.f13_case(st=17, flag=flag, holder=self.HOLD if k % 3 else 0)
            ram.pgxp = k % 5 < 3
            if k % 7 == 0:
                ram.pgxp = False
                self.sin_poison_at(ram, [-1024, 0, 1024, -sext_half(ram.rd(e + 194, 2)), -sext_half(ram.rd(e + 194, 2)) + 1024])
            probe = ram.copy()
            out = ctypes.c_uint32(0)
            r = self.c("mmr_fall_effect13_update")(ctypes.byref(probe.guest()), sp, racer, e, ctypes.byref(out))
            if ram.pgxp and ram.rd(e + 268, 4) != 0:
                self.assertEqual(r, 0)
                dec += 1
            if ram.pgxp and ram.rd(e + 268, 4) == 0:
                self.assertEqual(r, 1)
                took_nohold += 1
            if r == 0:
                self.assertEqual(probe.m == ram.m, True)
                self.assertEqual((probe.gx.d, probe.gx.c), (ram.gx.d, ram.gx.c))
                poisoned += not ram.pgxp
            self.f13_run(ram, racer, e, sp)
        self.assertGreater(dec, 100)
        self.assertGreater(took_nohold, 50)
        self.assertGreater(poisoned, 20)

    def test_fall_effect13_update_holder_overlaps(self):
        """The holder pointer word +268 lies inside the node the function writes (its matrix, position words and angle halves): it is read again for the
        scale and the position (the original's reads after the callees' stores)."""
        rng = self.rng
        n = skipped = 0
        for k in range(1200):
            ram, racer, e, sp = self.f13_case(st=17, flag=k % 2, w204=0)
            ram.pgxp = False
            node = self.HOLD + 4
            ram.wr(e + 268, 4, self.HOLD)
            target = node + rng.choice((16, 18, 20, 22, 24, 26, 28, 30, 32, 36, 40, 44, 0x52, 0x54, 0x56, 0x58, 0x5A, 0x5C, 0x5E)) - rng.choice((0, 0, 1, 2, 3))
            e2 = target - 268
            if e2 == e or abs(e2 - e) < 0x120:
                continue
            for o in (194, 204, 210, 268, 278, 284, 288, 292):
                ram.wr(e2 + o, 4 if o in (204, 268, 284, 288, 292) else (2 if o in (194, 210) else 1), ram.rd(e + o, 4 if o in (204, 268, 284, 288, 292) else (2 if o in (194, 210) else 1)))
            ram.wr(e2 + 268, 4, self.HOLD)
            if not self.code_clean(ram, "fall_effect13_update", (racer, e2), sp):
                skipped += 1
                continue
            self.f13_run(ram, racer, e2, sp, "effect %08X" % e2)
            n += 1
        self.assertGreater(n, 300)

    # ---- FallBurnEffectStart ----

    def burn_case(self, kind=0, loop=0.0):
        rng = self.rng
        A = self.AREA
        sp = self.sp_pick()
        ram = self.w20(self.base.copy(), state17=0.5, loop=loop)
        self.noise(ram)
        self.clock_world(ram)
        e = self.effect_at(ram, kind)
        for i in range(80):                              # the pointer +8 of each part node: none, another node, or any place of the area
            ram.wr(self.NODES + 0x100 * i + 8, 4, rng.choice((0, 0, self.NODES + 0x100 * rng.randrange(0, 40), A + 0x2000 + 4 * rng.randrange(0, 0x1000),
                                                               self.NX, self.ROOT)))
        count = ram.rd(self.M1 + 0x38, 4) >> 26
        for i in range(count):                           # the part id 1 is there in about half of the models
            if rng.random() < 0.3:
                ram.wr(self.PLIST + 0x40 + 8 * i + 6, 1, 1)
        for off in (80,):
            ram.wr(self.NX + off, 2, rng.getrandbits(16))
        ram.wr(self.R + 804, 4, rng.choice((0, 0xFFFFFFFF, 1, 3, rng.getrandbits(32))))
        for off in (80, 100):
            ram.wr(e + off, 4, rng.getrandbits(32))
        self.pins(ram)
        return ram, self.R, e, sp

    def burn_run(self, ram, racer, e, sp, what=""):
        return self.go(ram, "fall_burn_effect_start", (racer, e), (sp, racer, e), sp, what=what)

    def test_fall_burn_effect_start(self):
        rng = self.rng
        n = skipped = 0
        seen = set()
        for k in range(2500):
            ram, racer, e, sp = self.burn_case(kind=0 if k % 8 else 1, loop=0.05 if k % 5 == 0 else 0.0)
            if e != self.E and not self.code_clean(ram, "fall_burn_effect_start", (racer, e), sp):
                skipped += 1
                continue
            r = self.burn_run(ram, racer, e, sp)
            seen.add(r is None)
            n += 1
        o = self.taken("fall_burn_effect_start")
        self.assertGreater(n, 2000)
        self.assertGreater(o[1], 1500)
        self.assertGreater(o[0], 20)
        self.assertEqual(seen, {True, False})
        self.assert_all_executed("b21c_fall_burn_effect_start", BATCH21C_ENTRIES["fall_burn_effect_start"])

    def test_fall_burn_part_node_found_and_not(self):
        """RacerPartNode(racer, 1) found with a pointer +8 (the half +80 there gets bit 1), found with a null pointer, not found."""
        rng = self.rng
        seen = set()
        for k in range(600):
            ram, racer, e, sp = self.burn_case()
            count = ram.rd(self.M1 + 0x38, 4) >> 26
            for i in range(count):
                ram.wr(self.PLIST + 0x40 + 8 * i + 6, 1, 1 if k % 3 == 0 else 7)
            if k % 3 == 1 and count:
                ram.wr(self.PLIST + 0x40 + 6, 1, 1)
                ram.wr(self.NODES + 8, 4, 0)
            r = self.burn_run(ram, racer, e, sp)
            probe = ram.copy()
            out = ctypes.c_uint32(0)
            found = self.c("mmr_fall_burn_effect_start")(ctypes.byref(probe.guest()), sp, racer, e, ctypes.byref(out))
            if found:
                seen.add((k % 3, count > 0))
        self.assertIn((0, True), seen)
        self.assertIn((1, True), seen)
        self.assertIn((2, True), seen)

    def test_fall_burn_shading_list_lengths(self):
        """The shading list of every length 0..40 and 1022 .. 1024 nodes (done, compared), and 1025 (declined: nothing written, as RacerSetShading)."""
        rng = self.rng
        done = 0
        for n in list(range(0, 41)) + [1022, 1023, 1024]:
            ram, racer, e, sp = self.burn_case()
            ram.wr(self.ROOT + 8, 4, self.BIG if n else 0)
            for i in range(n):
                ram.wr(self.BIG + 0x80 * i + 12, 4, self.BIG + 0x80 * (i + 1) if i + 1 < n else 0)
            self.assertIsNotNone(self.burn_run(ram, racer, e, sp, "list %d" % n))
            done += 1
        fn = self.c("mmr_fall_burn_effect_start")
        declined = 0
        for n in (1025, 1026, 3000):
            ram, racer, e, sp = self.burn_case()
            ram.wr(self.ROOT + 8, 4, self.BIG)
            for i in range(n):
                ram.wr(self.BIG + 0x80 * i + 12, 4, self.BIG + 0x80 * (i + 1) if i + 1 < n else 0)
            got = ram.copy()
            v0 = ctypes.c_uint32(0)
            self.assertEqual(fn(ctypes.byref(got.guest()), sp, racer, e, ctypes.byref(v0)), 0)
            self.assertEqual(got.m == ram.m, True, "nothing may be written when it declines (list %d)" % n)
            declined += 1
        self.assertEqual((done, declined), (44, 3))

    def test_fall_burn_cyclic_list_declines(self):
        """A cyclic list: the original never returns; the C declines and every store (the half +250, the byte +278, the shading bytes) is undone."""
        rng = self.rng
        fn = self.c("mmr_fall_burn_effect_start")
        n = 0
        for ring in (1, 2, 3, 7):
            ram, racer, e, sp = self.burn_case()
            ram.wr(self.ROOT + 8, 4, self.NODES)
            for i in range(ring):
                ram.wr(self.NODES + 0x100 * i + 12, 4, self.NODES + 0x100 * ((i + 1) % ring))
            self.assertIsNone(self.orig(ram, "burn_cyclic", BATCH21C_ENTRIES["fall_burn_effect_start"], (racer, e), sp=sp))
            got = ram.copy()
            v0 = ctypes.c_uint32(0)
            self.assertEqual(fn(ctypes.byref(got.guest()), sp, racer, e, ctypes.byref(v0)), 0)
            self.assertEqual(got.m == ram.m, True)
            self.assertEqual((got.gx.d, got.gx.c), (ram.gx.d, ram.gx.c))
            n += 1
        self.assertEqual(n, 4)

    # ---- ReentryAuraEffectStart ----

    def aura_start_run(self, ram, e, sp, what=""):
        return self.go(ram, "reentry_aura_effect_start", (0, e), (sp, e), sp, what=what or "effect %08X" % e)

    def test_reentry_aura_effect_start(self):
        rng = self.rng
        before = self.taken("reentry_aura_effect_start")[1]
        n = 0
        for k in range(1500):
            sp = self.sp_pick()
            ram = self.w20(self.base.copy(), loop=0.0)
            self.clock_world(ram)
            e = self.E + (rng.randrange(-24, 24) if k % 4 == 0 else 0)
            if e != self.E:
                self.fill(ram, e, 0x120)
            self.aura_start_run(ram, e, sp)
            n += 1
        self.assertEqual(self.taken("reentry_aura_effect_start")[1] - before, 1500)
        self.assertEqual(n, 1500)
        self.assert_all_executed("b21c_reentry_aura_effect_start", BATCH21C_ENTRIES["reentry_aura_effect_start"])

    # ---- ReentryAuraEffectUpdate ----

    def aura_case(self, kind=0, st=None, flag=None, d79=None, now_minus=None, w76=None):
        rng = self.rng
        sp = self.sp_pick()
        ram = self.w20(self.base.copy(), state17=0.5, loop=0.0)
        self.noise(ram)
        self.clock_world(ram)
        e = self.effect_at(ram, kind)
        ram.wr(e + 278, 1, rng.choice((0, 0, 0, 1, 1, 2, 0xFF, 0x80, rng.getrandbits(8))) if flag is None else flag)
        ram.wr(e + 279, 1, rng.choice((0, 1, 2, 3, 4, 5, 0x7F, 0x80, 0xFF, 0xFE, rng.getrandbits(8))) if d79 is None else d79)
        ram.wr(e + 76, 4, rng.choice((0, 0, 1, rng.getrandbits(32))) if w76 is None else w76)
        now = self.now1(ram)
        diff = rng.choice((0, 1, 0xFFFFFFFF, 0x7FFFFFFF, 0x80000000, 5, 0xFFFFFFFB, rng.getrandbits(32), rng.randrange(0, 100))) if now_minus is None else now_minus
        ram.wr(self.R + 652, 4, (now + diff) & 0xFFFFFFFF)
        ram.wr(self.R + 952, 1, rng.getrandbits(8))
        self.pins(ram)
        if st is None:
            st = rng.choice((0, 5, 6, 7, 8, 9, 10, 11, 12, 13, 17, 127, rng.randrange(128)))
        self.set_state(ram, self.R, st)
        return ram, self.R, e, sp

    def aura_run(self, ram, racer, e, sp, what=""):
        return self.go(ram, "reentry_aura_effect_update", (racer, e), (sp, racer, e), sp, what=what)

    def test_reentry_aura_effect_update(self):
        seen = set()
        n = skipped = 0
        before = self.taken("reentry_aura_effect_update")[1]
        for k in range(3000):
            ram, racer, e, sp = self.aura_case(kind=0 if k % 8 else 1)
            if e != self.E and not self.code_clean(ram, "reentry_aura_effect_update", (racer, e), sp):
                skipped += 1
                continue
            flag = ram.rd(e + 278, 1)
            self.assertIsNotNone(self.aura_run(ram, racer, e, sp))
            seen.add((flag if flag < 2 else 2, ram.rd(e + 76, 4) != 0))
            n += 1
        self.assertGreater(n, 2500)
        self.assertEqual(self.taken("reentry_aura_effect_update")[1] - before, n)
        for key in ((0, False), (1, False), (1, True), (2, False)):
            self.assertIn(key, seen)
        self.assert_all_executed("b21c_reentry_aura_effect_update", BATCH21C_ENTRIES["reentry_aura_effect_update"])

    def test_reentry_aura_states_and_counter(self):
        """The end (the word +4 = 0) exactly outside the control states 7 .. 11; the byte +279 counts down to 1 and restarts at 4 from 0 or a negative byte."""
        n = 0
        for st in (0, 5, 6, 7, 8, 11, 12, 13, 17, 64, 127):
            for d79 in (0, 1, 2, 3, 4, 0x7F, 0x80, 0xFF):
                ram, racer, e, sp = self.aura_case(st=st, d79=d79, flag=2)
                ram.wr(e + 4, 4, 0x1234)
                self.assertIsNotNone(self.aura_run(ram, racer, e, sp, "state %d byte %02X" % (st, d79)))
                probe = ram.copy()
                out = ctypes.c_uint32(0)
                self.assertEqual(self.c("mmr_reentry_aura_effect_update")(ctypes.byref(probe.guest()), sp, racer, e, ctypes.byref(out)), 1)
                self.assertEqual(probe.rd(e + 4, 4), 0x1234 if 7 <= st <= 11 else 0)
                want = 4 if d79 == 0 or d79 >= 0x80 else d79 - 1
                self.assertEqual(probe.rd(e + 279, 1), want)
                self.assertEqual(out.value, 1)
                n += 1
        self.assertEqual(n, 88)

    def test_reentry_aura_clock_compare_is_signed(self):
        """Flag 0: the fade starts when the free clock is not below the signed word +652 of the racer (both sides of the boundary and of the sign bit)."""
        n = 0
        started = waited = 0
        for diff in (0, 1, 0xFFFFFFFF, 0x7FFFFFFF, 0x80000000, 0x80000001, 0xFFFFFFFE, 2, 0xFFFFFF00, 0x100):
            for k in range(6):
                ram, racer, e, sp = self.aura_case(st=8, flag=0, now_minus=diff)
                self.assertIsNotNone(self.aura_run(ram, racer, e, sp, "diff %08X" % diff))
                probe = ram.copy()
                out = ctypes.c_uint32(0)
                self.c("mmr_reentry_aura_effect_update")(ctypes.byref(probe.guest()), sp, racer, e, ctypes.byref(out))
                if probe.rd(e + 278, 1) == 1:
                    started += 1
                    self.assertEqual(out.value, 1)
                    self.assertFalse(ram.rd(self.R + 652, 4) ^ 0x80000000 > self.now1(ram) ^ 0x80000000)
                else:
                    waited += 1
                    self.assertEqual(out.value, 1)
                n += 1
        self.assertGreater(started, 10)
        self.assertGreater(waited, 10)
        self.assertEqual(n, 60)

    def test_reentry_aura_layer_byte_overlaps(self):
        """The racer's layer byte +952 lies on a field of the effect record (the flag, the counter, the life, the colour sources): the copy to +256 comes first."""
        rng = self.rng
        n = 0
        for k in range(600):
            ram, racer, e0, sp = self.aura_case()
            off = rng.choice((256, 278, 279, 4, 76, 80, 100, 72, 92, 255, 257, 0x10, 0x20))
            e = self.R + 952 - off
            self.fill(ram, e, 0x120)
            ram.wr(e + 278, 1, rng.choice((0, 0, 1, 0xFF)))
            ram.wr(e + 279, 1, rng.choice((1, 0xFF, 2, 0x7F)))
            ram.wr(e + 4, 4, rng.choice((0, 300, 700, 1000, rng.getrandbits(32))))
            self.pins(ram)
            if not self.code_clean(ram, "reentry_aura_effect_update", (racer, e), sp):
                continue
            self.aura_run(ram, racer, e, sp, "effect %08X" % e)
            n += 1
        self.assertGreater(n, 300)

    # ---- registers, sp ----

    def test_saved_registers_and_sp(self):
        """The original gives back every register it does not own (s0..s7, gp, fp, ra, sp) and its v0 is what the C returns; sp is the caller's, so any stack
        position gives the same result (the frames are dead). The C takes only v0 from the original: the other registers are scratch for the callers."""
        rng = self.rng
        n = 0
        for k in range(60):
            for tag, mk in (("fall_effect10_update", lambda: self.f10u_case(st=17, d=900, flag=0, w204=0)),
                            ("fall_effect13_update", lambda: self.f13_case(st=17, flag=1, w204=0)),
                            ("fall_burn_effect_start", lambda: self.burn_case()),
                            ("reentry_aura_effect_update", lambda: self.aura_case(st=8, flag=0, now_minus=0xFFFFFFFB))):
                ram, racer, e, sp = mk()
                ram.pgxp = False
                regs = self.rregs(drop=(4, 5))
                o = self.orig(ram, tag, BATCH21C_ENTRIES[tag], (racer, e), regs=regs, sp=sp)
                if o is None:
                    continue
                ref, out, _ = o
                for r in (16, 17, 18, 19, 20, 21, 22, 23, 28, 29, 30, 31):
                    self.assertEqual(out[r], {29: sp, 31: SENTINEL}.get(r, regs.get(r, 0)) & 0xFFFFFFFF, "%s register %d" % (tag, r))
                n += 1
            for tag, mk in (("fall_effect10_draw", None), ("reentry_aura_effect_start", None)):
                sp = self.sp_pick()
                if tag == "fall_effect10_draw":
                    ram, e = self.draw_world(sp)
                    ram.pgxp = False
                else:
                    ram = self.w20(self.base.copy(), loop=0.0)
                    self.clock_world(ram)
                    e = self.E
                regs = self.rregs(drop=(4, 5))
                o = self.orig(ram, tag, BATCH21C_ENTRIES[tag], (0x1234, e), regs=regs, sp=sp)
                if o is None:
                    continue
                ref, out, _ = o
                for r in (16, 17, 18, 19, 20, 21, 22, 23, 28, 29, 30, 31):
                    self.assertEqual(out[r], {29: sp, 31: SENTINEL}.get(r, regs.get(r, 0)) & 0xFFFFFFFF, "%s register %d" % (tag, r))
                n += 1
        self.assertGreater(n, 300)

    # ---- table, guards, credits ----

    def test_guards_and_rows(self):
        import re
        with open(os.path.join(REPO, "mods", "plugins", "mmr_decomp.c")) as fh:
            src = fh.read()
        rows = re.findall(r"\{0x([0-9A-F]{8})u, \"(b21c_\w+)\", ov_\w+, (g_guard_\w+), (\d+)\}", src)
        self.assertEqual(sorted(int(a, 16) for a, *_ in rows), sorted(BATCH21C_ENTRIES.values()))
        guards = {m.group(1): tuple(int(x, 16) for x in re.findall(r"0x([0-9A-F]{8})u", m.group(2))) for m in
                  re.finditer(r"g_guard_(b21c_\w+)\[4\] = \{([^}]*)\}", src)}
        self.assertEqual(len(guards), 6)
        for a, label, guard, credit in rows:
            self.assertEqual(guard, "g_guard_" + label)
            words = tuple(self.base.rd(int(a, 16) + 4 * i, 4) for i in range(4))
            self.assertEqual(guards[label], words, label)

    def test_zz_credits(self):
        """The credit of each row = the mean instruction count of the original (callees and delay slots included, taken cases only), rounded, over a fixed
        sample (own generator, so that the number does not depend on the other tests)."""
        import re
        with open(os.path.join(REPO, "mods", "plugins", "mmr_decomp.c")) as fh:
            src = fh.read()
        rows = {int(a, 16): int(c) for a, label, c in re.findall(r"\{0x([0-9A-F]{8})u, \"(b21c_\w+)\", ov_\w+, (?:NULL|g_guard_\w+), (\d+)\}", src)}
        self.assertEqual(sorted(rows), sorted(BATCH21C_ENTRIES.values()))
        self.rng = random.Random(20261213)
        tags = {t: "b21c_credit_" + t for t in BATCH21C_ENTRIES}
        for t in tags.values():
            self.icounts.pop(t, None)

        def credit_run(tag, ram, args, cargs, sp, spy=False):
            self.chk(ram, BATCH21C_ENTRIES[tag], args, BATCH21C_NAMES[tag], tags[tag], mode="out", cargs=cargs, sp=sp, spy=spy, ignore=self.ign(tag, sp))
        for _ in range(400):
            ram, racer, e, sp = self.f10u_case()
            credit_run("fall_effect10_update", ram, (racer, e), (racer, e), sp)
            sp = self.sp_pick()
            ram, e = self.draw_world(sp)
            ram.pgxp = False
            ram.ws = False
            if self.chk_probe(ram, "fall_effect10_draw", (sp, e)):
                credit_run("fall_effect10_draw", ram, (0, e), (sp, e), sp, spy=True)
            ram, racer, e, sp = self.f13_case()
            ram.pgxp = False
            if self.chk_probe(ram, "fall_effect13_update", (sp, racer, e)):
                credit_run("fall_effect13_update", ram, (racer, e), (sp, racer, e), sp, spy=True)
            ram, racer, e, sp = self.burn_case()
            if self.chk_probe(ram, "fall_burn_effect_start", (sp, racer, e)):
                credit_run("fall_burn_effect_start", ram, (racer, e), (sp, racer, e), sp)
            sp = self.sp_pick()
            ram = self.w20(self.base.copy(), loop=0.0)
            self.clock_world(ram)
            credit_run("reentry_aura_effect_start", ram, (0, self.E), (sp, self.E), sp)
            ram, racer, e, sp = self.aura_case()
            credit_run("reentry_aura_effect_update", ram, (racer, e), (sp, racer, e), sp)
        wrong = {}
        for tag, t in tags.items():
            counts = self.icounts[t]
            credit = int(sum(counts) / len(counts) + 0.5)
            print("CREDIT b21c_%s %d (mean of %d, min %d, max %d)" % (tag, credit, len(counts), min(counts), max(counts)))
            wrong[tag] = (rows[BATCH21C_ENTRIES[tag]], credit)
        self.assertEqual({k: v for k, v in wrong.items() if v[0] != v[1]}, {})

    def chk_probe(self, ram, tag, cargs):
        """True where the C takes the case (so that the credit sample holds taken cases only)."""
        probe = ram.copy()
        out = ctypes.c_uint32(0)
        return self.c(BATCH21C_NAMES[tag])(ctypes.byref(probe.guest()), *cargs, ctypes.byref(out)) != 0


def sext_half(v):
    return v - 0x10000 if v & 0x8000 else v


BATCH22A_FUNCS = ((0x800B3390, 'mmr_state15_exit', "b22a_state15_exit", False),
                  (0x800B2BD8, 'mmr_state16_exit', "b22a_state16_exit", True),
                  (0x800B33E8, 'mmr_state17_exit', "b22a_state17_exit", False),
                  (0x800B25E4, 'mmr_state21_exit', "b22a_state21_exit", False),
                  (0x800B26E4, 'mmr_state25_exit', "b22a_state25_exit", False),
                  (0x800B2768, 'mmr_state26_exit', "b22a_state26_exit", False),
                  (0x800B2A80, 'mmr_state27_exit', "b22a_state27_exit", True),
                  (0x800B29EC, 'mmr_state28_exit', "b22a_state28_exit", False))


@unittest.skipUnless(CC, "no C compiler")
@unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
class DecompBatch22a(_OriginalVsC, unittest.TestCase):
    """Batch 22, group 22a: the racer state exit handlers State15Exit, State16Exit, State17Exit, State21Exit, State25Exit, State26Exit, State27Exit and
    State28Exit of GAME.BIN (reached through the racer state table). The same comparison as batch 18b (`chk`: v0, every byte of RAM and all 64 GTE
    words against the original instructions, callees (AnimPlay, ClockNow, RacerSetMoveMode, RacerStopMotion, RacerSpinClear, StatePending) included,
    the dead frame of the original left out) with the coverage check. None of the eight can decline. The racer record is also laid over the animator
    and over the racer table, and the state entry StatePending reads is laid over the flag word the exit has just stored, because the C must keep
    the original's order of loads and stores. Every test counts the real cases it compared and asserts a minimum."""

    c = DecompBatch5.c
    fill = DecompBatch8.fill
    noise = DecompBatch11.noise
    chk = DecompBatch13.chk
    anim_world = DecompBatch9.anim_world
    clock_world = DecompBatch9.clock_world
    flag_word = DecompBatch18b.flag_word
    AREA = 0x80140000
    RACER = 0x80150000
    LIMIT = 20000
    KEEP = 0xCAFE0001
    RAM_END = Ram.SIZE
    CTX = 0x80160000
    ENTRIES = 0x80160100
    TABLE = 0x800682C8
    SP = 0x801F0000
    outcomes = {}

    @classmethod
    def setUpClass(cls):
        super().setUpClass()
        for entry, name, tag, ctx in BATCH22A_FUNCS:
            getattr(cls.core, name).restype = ctypes.c_uint32

    def rnd(self):
        return DecompBatch13.rnd(self)

    def world(self, layout=None):
        """The 18b world (a racer in a table slot, an animator, layouts sep / flag_in_anim / a1_alias / inside / table / null) with the words of the
        22a exits added: +0x320, +0x324 (random flag words), +0x3B4 (12 half the time), and the state machine context of StatePending (entries
        random, a state of 17 in a third of the slots). Returns (ram, slot, racer, anim, ctx)."""
        rng = self.rng
        ram, slot, racer, anim = DecompBatch18b.world(self, layout)
        if racer >= 0x80000000 and not (self.TABLE - 0x400 < racer < self.TABLE + 0x100):
            ram.wr(racer + 0x324, 4, self.flag_word())
            ram.wr(racer + 0x3B4, 4, rng.choice([12, 12, 12, 0, 1, 11, 13, rng.getrandbits(32)]))
        ctx = self.CTX
        ram.wr(ctx + 4, 4, self.ENTRIES)
        for s in range(16):
            prio = rng.choice([0, 1, 3, 7, rng.randrange(0, 8)])
            state = rng.choice([17, 17, 0, 1, 16, 18, 127, rng.randrange(0, 128)])
            ram.wr(self.ENTRIES + 12 * s, 4, (prio << 21) | (state << 14) | (rng.getrandbits(14)) | (rng.getrandbits(8) << 24 & 0xFF000000))
        r = rng.random()
        if r < 0.12 and racer >= 0x80000000:            # the state entry of the slot is the flag word +0x31C the exit has just stored
            ram.wr(ctx + 4, 4, racer + 0x31C - 12 * slot)
        elif r < 0.2:
            ctx = rng.choice([0, self.AREA + 4 * rng.randrange(0, 40), (rng.getrandbits(21) & 0x1FFFFC) | 0x80000000])
        return ram, slot, racer, anim, ctx

    def run_exit(self, entry, name, tag, uses_ctx, n, layout=None):
        rng = self.rng
        seen = set()
        cases = 0
        for k in range(n):
            ram, slot, racer, anim, ctx = self.world(layout)
            sp = rng.choice([self.SP, self.SP, 0x801C0000 + 8 * rng.randrange(0, 40)])
            cargs = (ctx, slot) if uses_ctx else (slot,)
            v = self.chk(ram, entry, (ctx, slot), name, tag, mode="u32", cargs=cargs, sp=sp, ignore=((sp - 0x100, sp),))
            self.assertIsNotNone(v, "%s cannot decline" % tag)
            seen.add(v)
            cases += 1
        self.assertGreaterEqual(cases, n)
        self.assert_all_executed(tag, entry)
        return seen, cases

    def test_state15_exit(self):
        seen, n = self.run_exit(0x800B3390, 'mmr_state15_exit', "b22a_state15_exit", False, 3000)
        self.assertGreater(len(seen), 200)

    def test_state16_exit(self):
        seen, n = self.run_exit(0x800B2BD8, 'mmr_state16_exit', "b22a_state16_exit", True, 4000)
        self.assertTrue({0, 4096, 17} <= seen, seen)

    def test_state17_exit(self):
        seen, n = self.run_exit(0x800B33E8, 'mmr_state17_exit', "b22a_state17_exit", False, 4000)
        self.assertGreater(len(seen), 200)

    def test_state21_exit(self):
        seen, n = self.run_exit(0x800B25E4, 'mmr_state21_exit', "b22a_state21_exit", False, 3000)
        self.assertGreater(len(seen), 200)

    def test_state25_exit(self):
        seen, n = self.run_exit(0x800B26E4, 'mmr_state25_exit', "b22a_state25_exit", False, 4000)
        self.assertGreaterEqual(len(seen), 2)

    def test_state26_exit(self):
        seen, n = self.run_exit(0x800B2768, 'mmr_state26_exit', "b22a_state26_exit", False, 4000)
        self.assertGreaterEqual(len(seen), 2)

    def test_state27_exit(self):
        seen, n = self.run_exit(0x800B2A80, 'mmr_state27_exit', "b22a_state27_exit", True, 4000)
        self.assertIn(17, seen)
        self.assertGreaterEqual(len(seen), 2)

    def test_state28_exit(self):
        seen, n = self.run_exit(0x800B29EC, 'mmr_state28_exit', "b22a_state28_exit", False, 4000)
        self.assertEqual(seen, {0, 4096})

    def test_no_decline_every_layout(self):
        """The eight C functions return the original's v0 on every layout, including the racer slot holding null and a racer record laid over the racer
        table itself (300 cases per layout and function)."""
        total = 0
        for layout in ('sep', 'flag_in_anim', 'a1_alias', 'inside', 'table', 'null'):
            for entry, name, tag, ctx_arg in BATCH22A_FUNCS:
                for k in range(300):
                    ram, slot, racer, anim, ctx = self.world(layout)
                    cargs = (ctx, slot) if ctx_arg else (slot,)
                    v = self.chk(ram, entry, (ctx, slot), name, tag + "_layout", mode="u32", cargs=cargs, sp=self.SP, ignore=((self.SP - 0x100, self.SP),))
                    self.assertIsNotNone(v)
                    total += 1
        self.assertEqual(total, 6 * 8 * 300)

    def test_slot_of_the_table(self):
        """The racer is table[slot] with the slot scaled by 4: a second racer in the next slot is left alone (200 cases per function)."""
        total = 0
        for entry, name, tag, ctx_arg in BATCH22A_FUNCS:
            for k in range(200):
                ram, slot, racer, anim, ctx = self.world('sep')
                other = (slot + 1) & 15
                ram.wr(self.TABLE + 4 * other, 4, self.RACER + 0x200)
                ram.wr(self.RACER + 0x200 + 0x2E4, 4, anim)
                ram.wr(self.RACER + 0x200 + 0x31C, 4, 0xFFFFFFFF)
                ram.wr(self.RACER + 0x200 + 0x320, 4, 0xFFFFFFFF)
                ram.wr(self.RACER + 0x200 + 0x324, 4, 0xFFFFFFFF)
                cargs = (ctx, slot) if ctx_arg else (slot,)
                self.chk(ram, entry, (ctx, slot), name, tag + "_slot", mode="u32", cargs=cargs, sp=self.SP, ignore=((self.SP - 0x100, self.SP),))
                total += 1
        self.assertEqual(total, 8 * 200)

    def test_pending_stops_at_17(self):
        """State16Exit and State27Exit stop at StatePending = 17 (v0 = 17): no animation restart, no move mode; 300 cases of each with the entry forced
        to 17 (priority 1, state 17) and 300 with a priority of 0 (pending 255, the animation restarts)."""
        total = 0
        for entry, name, tag, ctx_arg in (BATCH22A_FUNCS[1], BATCH22A_FUNCS[6]):
            for forced, want in ((17, 17), (0, 255)):
                for k in range(300):
                    ram, slot, racer, anim, ctx = self.world('sep')
                    ctx = self.CTX
                    ram.wr(ctx + 4, 4, self.ENTRIES)
                    ram.wr(self.ENTRIES + 12 * slot, 4, ((1 << 21) | (17 << 14)) if forced else 0)
                    v = self.chk(ram, entry, (ctx, slot), name, tag + "_pending", mode="u32", cargs=(ctx, slot), sp=self.SP, ignore=((self.SP - 0x100, self.SP),))
                    if forced:
                        self.assertEqual(v, 17)
                    total += 1
        self.assertEqual(total, 1200)

    def test_guards_equal_disc(self):
        """The first four words of each original on the disc are the guard words of the table rows (the OverrideTable test does the same for every row)."""
        import re
        with open(os.path.join(REPO, "mods", "plugins", "mmr_decomp.c")) as fh:
            src = fh.read()
        gb = game_bin()
        n = 0
        for entry, name, tag, ctx_arg in BATCH22A_FUNCS:
            m = re.search(r"g_guard_%s\[4\] = \{([^}]*)\}" % tag, src)
            self.assertIsNotNone(m, tag)
            words = tuple(int(x, 16) for x in re.findall(r"0x([0-9A-F]{8})u", m.group(1)))
            i = (entry - 0x80084B40) // 4
            self.assertEqual(words, struct.unpack_from("<4I", gb, 4 * i), tag)
            n += 1
        self.assertEqual(n, 8)

    def test_zz_credits(self):
        """Mean instruction count of each original over the cases above (the `credit` of the table): printed, and sane."""
        import json
        credits = {}
        for tag, counts in sorted(self.icounts.items()):
            if tag.startswith("b22a_") and not tag.endswith(("_layout", "_slot", "_pending")):
                mean = sum(counts) / len(counts)
                self.assertGreater(mean, 0)
                self.assertGreaterEqual(len(counts), 3000)
                credits[tag[5:]] = round(mean)
                print("CREDIT %s %d (%d cases)" % (tag, round(mean), len(counts)))
        self.assertEqual(len(credits), 8)
        for tag, (declined, taken) in sorted(self.outcomes.items()):
            if tag.startswith("b22a_"):
                self.assertEqual(declined, 0, tag)
                print("OUTCOME %s declined %d taken %d" % (tag, declined, taken))
        if os.environ.get("MMR_CREDITS_OUT"):
            with open(os.environ["MMR_CREDITS_OUT"], "w") as fh:
                json.dump(credits, fh)


BATCH22B_FUNCS = ((0x800B2918, 'mmr_state29_exit', "b22b_state29_exit", False),
                  (0x800B2800, 'mmr_state30_exit', "b22b_state30_exit", False),
                  (0x800B2D10, 'mmr_state31_exit', "b22b_state31_exit", False),
                  (0x800B288C, 'mmr_state32_exit', "b22b_state32_exit", False),
                  (0x800B2CCC, 'mmr_state35_exit', "b22b_state35_exit", False),
                  (0x800B2D9C, 'mmr_state36_exit', "b22b_state36_exit", True),
                  (0x800B2EA4, 'mmr_state37_exit', "b22b_state37_exit", False),
                  (0x800B2F30, 'mmr_state38_exit', "b22b_state38_exit", False))


@unittest.skipUnless(CC, "no C compiler")
@unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
class DecompBatch22b(_OriginalVsC, unittest.TestCase):
    """Batch 22, group 22b: the racer state exit handlers State29Exit, State30Exit, State31Exit, State32Exit, State35Exit, State36Exit, State37Exit and
    State38Exit of GAME.BIN (reached through the racer state table). The same comparison and the same world as group 22a (`chk`: v0, every byte of RAM and
    all 64 GTE words against the original instructions, callees (AnimPlay, RacerSetMoveMode, StatePending) included, the dead frame left out). None of the
    eight can decline. State30Exit, State31Exit, State32Exit and State37Exit share one C body. State36Exit calls StatePending three times and the state
    entry is laid over the flag word it has just stored, so the second and third answers can differ from the first. Every test counts the real cases it
    compared and asserts a minimum."""

    c = DecompBatch5.c
    fill = DecompBatch8.fill
    noise = DecompBatch11.noise
    chk = DecompBatch13.chk
    anim_world = DecompBatch9.anim_world
    clock_world = DecompBatch9.clock_world
    flag_word = DecompBatch18b.flag_word
    AREA = DecompBatch22a.AREA
    RACER = DecompBatch22a.RACER
    LIMIT = DecompBatch22a.LIMIT
    KEEP = DecompBatch22a.KEEP
    RAM_END = Ram.SIZE
    CTX = DecompBatch22a.CTX
    ENTRIES = DecompBatch22a.ENTRIES
    TABLE = DecompBatch22a.TABLE
    SP = DecompBatch22a.SP
    outcomes = {}
    rnd = DecompBatch22a.rnd
    world = DecompBatch22a.world
    run_exit = DecompBatch22a.run_exit

    @classmethod
    def setUpClass(cls):
        super().setUpClass()
        for entry, name, tag, ctx in BATCH22B_FUNCS:
            getattr(cls.core, name).restype = ctypes.c_uint32

    def test_state29_exit(self):
        seen, n = self.run_exit(0x800B2918, 'mmr_state29_exit', "b22b_state29_exit", False, 4000)
        self.assertEqual(seen, {0, 4096})

    def test_state30_exit(self):
        seen, n = self.run_exit(0x800B2800, 'mmr_state30_exit', "b22b_state30_exit", False, 4000)
        self.assertEqual(seen, {0, 4096})

    def test_state31_exit(self):
        seen, n = self.run_exit(0x800B2D10, 'mmr_state31_exit', "b22b_state31_exit", False, 3000)
        self.assertEqual(seen, {0, 4096})

    def test_state32_exit(self):
        seen, n = self.run_exit(0x800B288C, 'mmr_state32_exit', "b22b_state32_exit", False, 3000)
        self.assertEqual(seen, {0, 4096})

    def test_state35_exit(self):
        seen, n = self.run_exit(0x800B2CCC, 'mmr_state35_exit', "b22b_state35_exit", False, 3000)
        self.assertGreater(len(seen), 200)

    def test_state36_exit(self):
        seen, n = self.run_exit(0x800B2D9C, 'mmr_state36_exit', "b22b_state36_exit", True, 6000)
        self.assertTrue({0, 4096, 17, 37} <= seen, seen)

    def test_state37_exit(self):
        seen, n = self.run_exit(0x800B2EA4, 'mmr_state37_exit', "b22b_state37_exit", False, 3000)
        self.assertEqual(seen, {0, 4096})

    def test_state38_exit(self):
        seen, n = self.run_exit(0x800B2F30, 'mmr_state38_exit', "b22b_state38_exit", False, 4000)
        self.assertEqual(seen, {0, 4096})

    def test_no_decline_every_layout(self):
        """The eight C functions return the original's v0 on every layout, including the racer slot holding null and a racer record laid over the racer
        table itself (300 cases per layout and function)."""
        total = 0
        for layout in ('sep', 'flag_in_anim', 'a1_alias', 'inside', 'table', 'null'):
            for entry, name, tag, ctx_arg in BATCH22B_FUNCS:
                for k in range(300):
                    ram, slot, racer, anim, ctx = self.world(layout)
                    cargs = (ctx, slot) if ctx_arg else (slot,)
                    v = self.chk(ram, entry, (ctx, slot), name, tag + "_layout", mode="u32", cargs=cargs, sp=self.SP, ignore=((self.SP - 0x100, self.SP),))
                    self.assertIsNotNone(v)
                    total += 1
        self.assertEqual(total, 6 * 8 * 300)

    def test_slot_of_the_table(self):
        """The racer is table[slot] with the slot scaled by 4: a second racer in the next slot is left alone (200 cases per function)."""
        total = 0
        for entry, name, tag, ctx_arg in BATCH22B_FUNCS:
            for k in range(200):
                ram, slot, racer, anim, ctx = self.world('sep')
                other = (slot + 1) & 15
                ram.wr(self.TABLE + 4 * other, 4, self.RACER + 0x200)
                ram.wr(self.RACER + 0x200 + 0x2E4, 4, anim)
                for off in (0x31C, 0x320, 0x324):
                    ram.wr(self.RACER + 0x200 + off, 4, 0xFFFFFFFF)
                cargs = (ctx, slot) if ctx_arg else (slot,)
                self.chk(ram, entry, (ctx, slot), name, tag + "_slot", mode="u32", cargs=cargs, sp=self.SP, ignore=((self.SP - 0x100, self.SP),))
                total += 1
        self.assertEqual(total, 8 * 200)

    def test_state36_paths(self):
        """State36Exit takes each of its four exits: the first answer 17 or not (the bit 23 store), then 37, then 17, then the animation restart. Entries are
        forced per slot (priority 1 and state 17 / 37, or priority 0 for 255), 300 cases each; the exits seen are 37, 17, 0 and 4096 and the flag word +0x31C
        keeps bit 23 only when the first answer is 17."""
        total = 0
        seen = set()
        for state in (17, 37, 5, 0):
            for k in range(300):
                ram, slot, racer, anim, ctx = self.world('sep')
                ctx = self.CTX
                ram.wr(ctx + 4, 4, self.ENTRIES)
                ram.wr(self.ENTRIES + 12 * slot, 4, ((1 << 21) | (state << 14)) if state else 0)
                v = self.chk(ram, 0x800B2D9C, (ctx, slot), 'mmr_state36_exit', "b22b_state36_exit_paths", mode="u32", cargs=(ctx, slot), sp=self.SP,
                             ignore=((self.SP - 0x100, self.SP),))
                if state in (17, 37):
                    self.assertEqual(v, state)
                seen.add(v)
                total += 1
        self.assertEqual(total, 1200)
        self.assertTrue({17, 37, 0, 4096} <= seen, seen)

    def test_guards_equal_disc(self):
        """The first four words of each original on the disc are the guard words of the table rows (the OverrideTable test does the same for every row)."""
        import re
        with open(os.path.join(REPO, "mods", "plugins", "mmr_decomp.c")) as fh:
            src = fh.read()
        gb = game_bin()
        n = 0
        for entry, name, tag, ctx_arg in BATCH22B_FUNCS:
            m = re.search(r"g_guard_%s\[4\] = \{([^}]*)\}" % tag, src)
            self.assertIsNotNone(m, tag)
            words = tuple(int(x, 16) for x in re.findall(r"0x([0-9A-F]{8})u", m.group(1)))
            i = (entry - 0x80084B40) // 4
            self.assertEqual(words, struct.unpack_from("<4I", gb, 4 * i), tag)
            n += 1
        self.assertEqual(n, 8)

    def test_zz_credits(self):
        """Mean instruction count of each original over the cases above (the `credit` of the table): printed, and sane."""
        import json
        credits = {}
        for tag, counts in sorted(self.icounts.items()):
            if tag.startswith("b22b_") and not tag.endswith(("_layout", "_slot", "_paths")):
                mean = sum(counts) / len(counts)
                self.assertGreater(mean, 0)
                self.assertGreaterEqual(len(counts), 3000)
                credits[tag[5:]] = round(mean)
                print("CREDIT %s %d (%d cases)" % (tag, round(mean), len(counts)))
        self.assertEqual(len(credits), 8)
        for tag, (declined, taken) in sorted(self.outcomes.items()):
            if tag.startswith("b22b_"):
                self.assertEqual(declined, 0, tag)
                print("OUTCOME %s declined %d taken %d" % (tag, declined, taken))
        if os.environ.get("MMR_CREDITS_OUT"):
            with open(os.environ["MMR_CREDITS_OUT"], "w") as fh:
                json.dump(credits, fh)


BATCH22C_FUNCS = ((0x8002D1D8, 'mmr_pad_buttons_to_actions', "b22c_pad_buttons_to_actions"),
                  (0x800241E4, 'mmr_frame_delta_ticks', "b22c_frame_delta_ticks"),
                  (0x80047294, 'mmr_vsync_pad_scan', "b22c_vsync_pad_scan"),
                  (0x8001FF80, 'mmr_set_ot_window', "b22c_set_ot_window"),
                  (0x80028044, 'mmr_circuit_cells_all', "b22c_circuit_cells_all"))


@unittest.skipUnless(CC, "no C compiler")
@unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
class DecompBatch22c(_OriginalVsC, unittest.TestCase):
    """Batch 22, group 22c: five EXE engine functions: PadButtonsToActions (the pad buttons to the action bytes of a player), FrameDeltaTicks, VSyncPadScan
    (PadsScan and two PadButtonsGet, called by jalr from the polling loop at 0x8004D8B8, which reads only its v0), SetOtWindow and CircuitCellsAll. The
    same comparison as batches 13 to 22b (`chk`: v0 and every byte of RAM against the original instructions, callees included, the dead frame left out)
    with the coverage check. PadButtonsToActions and CircuitCellsAll decline a word-unaligned pointer on which the original takes an address error: the
    interpreter does not model that, so the declines are checked on the C side only (nothing written). The control map is also laid over the action
    records it writes, and the cell lists over the table and the count they fill, because the C must keep the original's order of loads and stores. Every
    test counts the real cases it compared and asserts a minimum."""

    c = DecompBatch5.c
    fill = DecompBatch8.fill
    noise = DecompBatch11.noise
    chk = DecompBatch13.chk
    clock_world = DecompBatch9.clock_world
    pad_world = DecompBatch7.pad_world
    scan_world = DecompBatch19a.scan_world
    fresh = DecompBatch19a.fresh
    put = DecompBatch19a.put
    rnd_bytes = DecompBatch19a.rnd_bytes
    raw_byte = DecompBatch19a.raw_byte
    AREA = 0x80140000
    RAW = DecompBatch19a.RAW
    MASK = DecompBatch19a.MASK
    HELD = DecompBatch19a.HELD
    LIMIT = 40000
    KEEP = 0xCAFE0001
    RAM_END = Ram.SIZE
    SP = 0x801F0000
    ACTIONS = 0x800763C8
    ANALOG = 0x800657EC
    PREV = 0x80064DD4
    OT = 0x80064C48
    OT_BASE = 0x8007924C
    COUNT = 0x80075070
    LISTS = 0x800750D4
    MAP = 0x80150000
    BLOCK = 0x80158000
    LIST = 0x80159000
    DEAD = ((SP - 0x200, SP),)
    TH = (-128, -127, -126, -104, -103, -102, -101, -50, -43, -42, -41, -24, -1, 0, 1, 24, 41, 42, 43, 44, 50, 101, 102, 103, 104, 126, 127)
    outcomes = {}
    vals = {}

    @classmethod
    def setUpClass(cls):
        super().setUpClass()
        cls.core.mmr_pad_buttons_to_actions.restype = ctypes.c_int
        cls.core.mmr_circuit_cells_all.restype = ctypes.c_int
        cls.core.mmr_frame_delta_ticks.restype = ctypes.c_uint32
        cls.core.mmr_vsync_pad_scan.restype = ctypes.c_uint32
        cls.core.mmr_set_ot_window.restype = ctypes.c_int

    # ---- PadButtonsToActions ----
    DIRS = ((0, 0x80, True), (4, 0x20, False), (28, 0x4000, True), (16, 0x8000, False))

    def model_dir(self, a, held, negative):
        """The analog push / dead zone of one direction, written from the description (a = the signed byte there)."""
        if negative:
            if held:
                return -128 if a < -103 else a - 24
            return a if a >= 0 else (a + 42 if a < -42 else 0)
        if held:
            return a + 24 if a < 103 else 127
        return a if a <= 0 else (0 if a < 43 else a - 42)

    def actions_world(self, kind):
        """A player (low 16 bits count), a control map of 20 words and the player's action bytes. kind: plain (offsets 0..20), wild (random words kept off
        the code of the function), overlap (the map laid over the records it writes), thresh (the four direction cells hold the edge values)."""
        rng = self.rng
        ram = self.base.copy()
        p = rng.choice([0, 1, 2, 3, 3, 1, 4, 7, 0xFFFF, 0x10001, 0x20003, rng.getrandbits(16), rng.getrandbits(32)])
        rec = self.ACTIONS + 21 * (p & 0xFFFF)
        self.fill(ram, rec - 128, 21 + 256)
        ram.wr(self.ANALOG + (p & 0xFFFF), 1, rng.choice([0, 0, 1, 2, 0xFF, rng.getrandbits(8)]))
        if kind == 'overlap':
            m = ((rec - 4 * rng.randrange(0, 26)) & ~3) + 4 * rng.randrange(-2, 3)
            for i in range(0, 120, 4):
                ram.wr(m - 8 + i, 4, rng.choice([rng.randrange(0, 24)] * 3 + [rng.randrange(0, 80)]))
        else:
            m = self.MAP + 4 * rng.randrange(0, 8)
            if kind == 'wild':
                while True:
                    words = [rng.getrandbits(32) for _ in range(20)]
                    if all(not (0x2D000 <= ((w + rec) & 0x1FFFFF) < 0x2D900) for w in words):
                        break
            elif rng.random() < 0.6:
                words = rng.sample(range(21), 20)
            else:
                words = [rng.choice([0, 1, 20, rng.randrange(0, 24), rng.randrange(0, 64)]) for _ in range(20)]
            for i, w in enumerate(words):
                ram.wr(m + 4 * i, 4, w)
            if kind == 'thresh':
                for off, bit, neg in self.DIRS:
                    ram.wr(rec + words[off // 4], 1, rng.choice(self.TH) & 0xFF)
        buttons = rng.choice([0, 0xFFFFFFFF, rng.getrandbits(32), rng.getrandbits(16), 1 << rng.randrange(0, 16), 0x80, 0x20, 0x4000, 0x8000,
                              rng.getrandbits(16) | 0xF0A0, rng.getrandbits(32), 0xB0])
        return ram, p, m, buttons

    def run_actions(self, kind, n, tag):
        rng = self.rng
        done = 0
        for k in range(n):
            ram, p, m, buttons = self.actions_world(kind)
            if rng.random() < 0.04 and kind != 'overlap':
                m = 0
            v = self.chk(ram, 0x8002D1D8, (p, m, buttons), 'mmr_pad_buttons_to_actions', tag, mode="out", sp=self.SP)
            self.assertIsNotNone(v)
            self.vals.setdefault(tag + "_v0", set()).add(v == self.KEEP)
            done += 1
        return done

    def test_pad_buttons_to_actions(self):
        total = self.run_actions('plain', 3000, "b22c_pad_buttons_to_actions")
        total += self.run_actions('thresh', 3000, "b22c_pad_buttons_to_actions")
        total += self.run_actions('wild', 500, "b22c_pad_buttons_to_actions")
        total += self.run_actions('overlap', 2500, "b22c_pad_buttons_to_actions")
        self.assertEqual(total, 9000)
        self.assertEqual(self.vals["b22c_pad_buttons_to_actions_v0"], {True, False})     # map 0 leaves v0, the others set it
        self.assert_all_executed("b22c_pad_buttons_to_actions", 0x8002D1D8)

    def test_pad_buttons_to_actions_analog_model(self):
        """All 256 byte values in each of the four direction cells, with every combination of the four buttons held, the analog byte on: the cells end as
        the description says (written here, not copied from the C) and the original agrees (4096 cases)."""
        total = 0
        seen = set()
        for a in range(256):
            for combo in range(16):
                ram = self.base.copy()
                p = self.rng.choice([0, 1, 2, 3])
                rec = self.ACTIONS + 21 * p
                self.fill(ram, rec, 21)
                for i in range(20):
                    ram.wr(self.MAP + 4 * i, 4, i + 1)              # cell i = rec + 1 + i: every direction has its own byte (rec + 0 is the tail's)
                ram.wr(self.ANALOG + p, 1, 1)
                held = sum(d[1] for j, d in enumerate(self.DIRS) if combo >> j & 1)
                s8 = a - 256 if a >= 128 else a
                for off, bit, neg in self.DIRS:
                    ram.wr(rec + 1 + off // 4, 1, a)
                v = self.chk(ram, 0x8002D1D8, (p, self.MAP, held), 'mmr_pad_buttons_to_actions', "b22c_pad_buttons_to_actions_model", mode="out", sp=self.SP)
                g = ram.copy()
                out = ctypes.c_uint32(0)
                self.assertEqual(self.c('mmr_pad_buttons_to_actions')(ctypes.byref(g.guest()), p, self.MAP, held, ctypes.byref(out)), 1)
                for j, (off, bit, neg) in enumerate(self.DIRS):
                    want = self.model_dir(s8, bool(combo >> j & 1), neg) & 0xFF
                    self.assertEqual(g.rd(rec + 1 + off // 4, 1), want, "dir %d byte %d combo %d" % (j, s8, combo))
                    seen.add((j, bool(combo >> j & 1), s8 < -103, s8 < -42, s8 < 0, s8 < 43, s8 < 103))
                total += 1
        self.assertEqual(total, 4096)
        self.assertGreater(len(seen), 40)

    def test_pad_buttons_to_actions_fixed_cells(self):
        """The digital part, by hand: the twelve buttons and the cell each one drives (map word k = 20 - k so every cell is distinct), the analog byte off:
        a single held button sets exactly its own cell to 127 and the record byte 0 is 127 at the end."""
        order = ((0x1, 32), (0x8, 36), (0x1000, 24), (0x2000, 20), (0x800, 48), (0x200, 52), (0x400, 40), (0x100, 44), (0x10, 8), (0x40, 12), (0x2, 72),
                 (0x4, 76), (0x80, 0), (0x20, 4), (0x4000, 28), (0x8000, 16))
        total = 0
        for bit, off in order:
            ram = self.base.copy()
            rec = self.ACTIONS + 21 * 2
            self.fill(ram, rec, 21)
            for i in range(20):
                ram.wr(self.MAP + 4 * i, 4, 20 - i)
            ram.wr(self.ANALOG + 2, 1, 0)
            self.chk(ram, 0x8002D1D8, (2, self.MAP, bit), 'mmr_pad_buttons_to_actions', "b22c_pad_buttons_to_actions_fixed", mode="out", sp=self.SP)
            g = ram.copy()
            out = ctypes.c_uint32(0)
            self.assertEqual(self.c('mmr_pad_buttons_to_actions')(ctypes.byref(g.guest()), 2, self.MAP, bit, ctypes.byref(out)), 1)
            self.assertEqual(out.value, rec)
            for b2, o2 in order:
                self.assertEqual(g.rd(rec + 20 - o2 // 4, 1), 127 if b2 == bit else 0, "bit %X cell of %X" % (bit, b2))
            self.assertEqual(g.rd(rec, 1), 127)
            total += 1
        self.assertEqual(total, 16)

    def test_pad_buttons_to_actions_declines(self):
        """A map that is not word aligned: the first lw of the original takes an address error, the C declines before any store (512 cases, also with
        the buttons set and the analog byte on). Map 0 is not a decline: nothing is written and v0 is left alone (code 2)."""
        rng = self.rng
        total = 0
        for k in range(512):
            ram, p, m, buttons = self.actions_world('plain')
            m = (m & ~3) + rng.choice([1, 2, 3])
            g = ram.copy()
            out = ctypes.c_uint32(0xBEEF)
            self.assertEqual(self.c('mmr_pad_buttons_to_actions')(ctypes.byref(g.guest()), p, m, buttons, ctypes.byref(out)), 0)
            self.assertEqual(g.m == ram.m, True)
            self.assertEqual(out.value, 0xBEEF)
            total += 1
        for k in range(100):
            ram, p, m, buttons = self.actions_world('plain')
            g = ram.copy()
            out = ctypes.c_uint32(0xBEEF)
            self.assertEqual(self.c('mmr_pad_buttons_to_actions')(ctypes.byref(g.guest()), p, 0, buttons, ctypes.byref(out)), 2)
            self.assertEqual(g.m == ram.m, True)
            self.assertEqual(out.value, 0xBEEF)
            total += 1
        self.assertEqual(total, 612)

    # ---- FrameDeltaTicks ----
    def frame_world(self):
        rng = self.rng
        ram = self.fresh()
        self.clock_world(ram)
        if rng.random() < 0.7:
            ram.wr(0x80069574, 4, rng.choice([2, 0xF, 0xFFFFFFFF, 3, 6]))      # the clock 1 run bit set
        base1 = ram.rd(0x80069558, 4)
        now = base1
        if ram.rd(0x80069574, 4) & 2:
            now = (base1 + ram.rd(0x80069584, 4) - ram.rd(0x80069568, 4)) & 0xFFFFFFFF
        prev = rng.choice([(now - rng.randrange(0, 3000)) & 0xFFFFFFFF, (now - 1) & 0xFFFFFFFF, now, (now + rng.randrange(1, 100)) & 0xFFFFFFFF,
                           (now - rng.randrange(0, 300)) & 0xFFFFFFFF, rng.getrandbits(32), (now - rng.randrange(0, 0x7FFFF)) & 0xFFFFFFFF])
        ram.wr(self.PREV, 4, prev)
        return ram, now, prev

    def test_frame_delta_ticks(self):
        total = 0
        seen = set()
        neg = zero = 0
        for k in range(4000):
            ram, now, prev = self.frame_world()
            v = self.chk(ram, 0x800241E4, (), 'mmr_frame_delta_ticks', "b22c_frame_delta_ticks", mode="u32", cargs=(), sp=self.SP, ignore=self.DEAD)
            seen.add(v)
            neg += s32(v) < 0
            zero += v == 0
            total += 1
        self.assertEqual(total, 4000)
        self.assertGreater(len(seen), 300)
        self.assertGreater(neg, 100)
        self.assertGreater(zero, 100)
        self.assert_all_executed("b22c_frame_delta_ticks", 0x800241E4)

    def test_frame_delta_ticks_formula(self):
        """For a delta of 0 .. 5000 ticks the answer is delta * 204 >> 12 (0x1000000 / 0x14000 = 204, so a little under delta / 20), and the stored clock is the
        new reading; the original agrees (5001 cases, the clock stopped, so the reading is the base)."""
        total = 0
        for delta in range(0, 5001):
            ram = self.fresh()
            self.clock_world(ram)
            ram.wr(0x80069574, 4, 0)
            now = 100000 + delta
            ram.wr(0x80069558, 4, now)
            ram.wr(self.PREV, 4, 100000)
            self.chk(ram, 0x800241E4, (), 'mmr_frame_delta_ticks', "b22c_frame_delta_ticks_formula", mode="u32", cargs=(), sp=self.SP, ignore=self.DEAD)
            g = ram.copy()
            self.assertEqual(self.c('mmr_frame_delta_ticks')(ctypes.byref(g.guest())), delta * 204 >> 12)
            self.assertEqual(g.rd(self.PREV, 4), now)
            total += 1
        self.assertEqual(total, 5001)

    # ---- VSyncPadScan ----
    def vsync_world(self, mode):
        ram = self.scan_world(mode)
        self.pad_world(ram)
        return ram

    def game_world(self, n):
        """n pads plugged (id 0x41 / 0x73, status 0) in the first slots, the others absent: what the game has."""
        rng = self.rng
        ram = self.fresh()
        self.fill(ram, self.MASK, 0x48)
        self.pad_world(ram)
        raw = bytearray(0x100)
        for o in [0, 8, 16, 24, 34, 42, 50, 58][:n]:
            raw[o], raw[o + 1] = 0, rng.choice([0x41, 0x73])
            raw[o + 2], raw[o + 3] = rng.getrandbits(8), rng.getrandbits(8)
            for b in range(4):
                raw[o + 4 + b] = self.raw_byte()
        self.put(ram, self.RAW, raw)
        return ram

    def run_vsync(self, mode, n):
        for k in range(n):
            ram = self.vsync_world(mode)
            v = self.chk(ram, 0x80047294, (), 'mmr_vsync_pad_scan', "b22c_vsync_pad_scan", mode="u32", cargs=(), sp=self.SP, ignore=self.DEAD)
            self.vals.setdefault("b22c_vsync_v0", set()).add(v)

    def test_vsync_pad_scan(self):
        self.run_vsync('normal', 2000)
        self.run_vsync('multitap', 700)
        self.run_vsync('run', 120)
        for n in (1, 2, 3, 4):
            for k in range(150):
                ram = self.game_world(n)
                v = self.chk(ram, 0x80047294, (), 'mmr_vsync_pad_scan', "b22c_vsync_pad_scan_game", mode="u32", cargs=(), sp=self.SP, ignore=self.DEAD)
                self.vals.setdefault("b22c_vsync_v0", set()).add(v)
        seen = self.vals["b22c_vsync_v0"]
        self.assertGreater(len(seen), 1000)
        self.assertGreater(len([v for v in seen if v >> 16]), 300)                  # edge half non-zero
        self.assertGreater(len([v for v in seen if v & 0xFFFF]), 300)               # held half non-zero
        self.assert_all_executed("b22c_vsync_pad_scan", 0x80047294)

    def test_vsync_pad_scan_is_the_three_calls(self):
        """v0 = PadButtonsGet(0, 0xFFFF) << 16 | PadButtonsGet(0, 0), the two read after PadsScan, from the C of the three (600 worlds)."""
        total = 0
        for k in range(600):
            ram = self.vsync_world('normal')
            g = ram.copy()
            self.c('mmr_pads_scan').restype = ctypes.c_uint32
            self.c('mmr_pad_buttons_get').restype = ctypes.c_uint32
            self.c('mmr_pads_scan')(ctypes.byref(g.guest()))
            held = self.c('mmr_pad_buttons_get')(ctypes.byref(g.guest()), 0, 0)
            edge = self.c('mmr_pad_buttons_get')(ctypes.byref(g.guest()), 0, 0xFFFF)
            h = ram.copy()
            self.assertEqual(self.c('mmr_vsync_pad_scan')(ctypes.byref(h.guest())), ((edge << 16) | (held & 0xFFFF)) & 0xFFFFFFFF)
            self.assertEqual(h.m == g.m, True)
            total += 1
        self.assertEqual(total, 600)

    # ---- SetOtWindow ----
    def test_set_ot_window(self):
        """4000 (start, size) pairs: v0 untouched and every written byte as the original leaves it; the C writes the six words as the description says
        (halves cut to 16 bits, size >> 3 arithmetic). It declines exactly where the original takes an overflow exception: the base plus 4 start leaving
        the signed 32-bit range, or size = 0x80000000 (size - 1); the declines are compared by the harness with the original's trap."""
        rng = self.rng
        total = declined = 0
        seen = set()
        for k in range(4000):
            ram = self.base.copy()
            self.fill(ram, self.OT, 0x20)
            ram.wr(self.OT_BASE, 4, rng.choice([0x80100000, rng.getrandbits(32), 0, 0xFFFFFFFC, 0x80000000, 0x7FFFFFFC, 0x800C0000 + 4 * rng.randrange(0, 1000)]))
            start = rng.choice([0, 1, 2, 7, 8, 255, 256, 1023, 1024, 0xFFFF, 0x10000, 0x10001, 0xFFFFFFFF, 0x80000000, 0x7FFFFFFF, rng.getrandbits(32),
                                rng.getrandbits(12), rng.getrandbits(20), 0x1FFFFFFF, 0x20000000, 0xE0000000])
            size = rng.choice([0, 1, 7, 8, 9, 15, 16, 0x100, 0x400, 0x800, 0x1000, 0x10000, 0x7FFFFFFF, 0x80000000, 0x80000001, 0xFFFFFFFF, 0xFFFFFFF8,
                               rng.getrandbits(32), rng.getrandbits(12), rng.getrandbits(20), -rng.getrandbits(8) & 0xFFFFFFFF])
            base = ram.rd(self.OT_BASE, 4)
            step = (start << 2) & 0xFFFFFFFF
            overflow = not (-(1 << 31) <= s32(base) + s32(step) < (1 << 31)) or size == 0x80000000
            v = self.chk(ram, 0x8001FF80, (start, size), 'mmr_set_ot_window', "b22c_set_ot_window", mode="nov0", cargs=(start, size), sp=self.SP)
            g = ram.copy()
            r = self.c('mmr_set_ot_window')(ctypes.byref(g.guest()), start, size)
            self.assertEqual(r, 0 if overflow else 1, "%X %X base %X" % (start, size, base))
            if overflow:
                self.assertIsNone(v)
                self.assertEqual(g.m == ram.m, True)
                declined += 1
                continue
            self.assertEqual(g.rd(self.OT, 4), (base + step) & 0xFFFFFFFF)
            self.assertEqual(g.rd(self.OT + 0xC, 2), start & 0xFFFF)
            self.assertEqual(g.rd(self.OT + 0xE, 2), (size - 1) & 0xFFFF)
            eighth = (s32(size) >> 3) & 0xFFFFFFFF
            self.assertEqual(g.rd(self.OT + 0x10, 2), eighth & 0xFFFF)
            self.assertEqual(g.rd(self.OT + 4, 4), (eighth << 2) & 0xFFFFFFFF)
            self.assertEqual(g.rd(self.OT + 8, 4), ((size - 1) << 2) & 0xFFFFFFFF)
            seen.add((start & 0xFFFF, size))
            total += 1
        self.assertGreater(total, 3000)
        self.assertGreater(declined, 150)
        self.assertGreater(len(seen), 800)
        self.assert_all_executed("b22c_set_ot_window", 0x8001FF80)

    # ---- CircuitCellsAll ----
    def cells_world(self, kind):
        """A block (h at +16, w at +20, list pointer at +24) and its cell list. kind: plain (small w x h, mixed entries), edge (the count near 1024 or
        negative: the count word itself is at table index -25), huge (w x h large, only pointers after the list), alias_table / alias_count / alias_block
        (the list read from the table, the count word or the block that the walk writes or reads)."""
        rng = self.rng
        ram = self.base.copy()
        blk = self.BLOCK + 4 * rng.randrange(0, 16)
        lst = self.LIST + 4 * rng.randrange(0, 8)
        neg = lambda: 0x80000000 | (rng.getrandbits(21) & ~3) | 0x80000000
        nw = rng.choice([0, 1, 2, 3, 4, 6, 9, 16, 25, 40, 64])
        def entry():
            return rng.choice([neg(), neg(), neg(), 0, 4, 8, 12, 4 * rng.randrange(0, 12), rng.randrange(0, 40), 1, 3, 5, rng.getrandbits(31), 0x7FFFFFFF])
        words = [entry() for _ in range(nw)]
        w = rng.choice([1, 2, 3, 4, 8, nw, max(1, nw // 2), 0, 0xFFFF, 0x10001])
        h = rng.choice([1, 2, 3, 4, 8, max(1, nw // max(w, 1)) if w else 1, 0, 0xFFFFFFFF, 5])
        if kind != 'huge' and (w * h) * 4 > 4 * 400:
            w, h = rng.choice([1, 2, 5]), rng.choice([1, 2, 5, 8])
        if rng.random() < 0.05:                                                      # (w * h) << 2 wraps round to one cell, or to nothing
            w, h = rng.choice([(0x40000001, 1), (0x80000001, 1), (0xFFFFFFFF, 0xFFFFFFFF), (0x10000, 0x10000), (0x40000000, 3)])
        count = rng.choice([0, 0, 0, 1, 7, 100, 1000, 1019, 1020, 1021, 1022, 1023, 1024, 1025, 0xFFFFFFFF, 0xFFFFFFE7, 0xFFFFFFE6, 0xFFFFFFE8, 0xFFFFF830,
                            rng.getrandbits(10), 0x80000000, 0x7FFFFFFF, 0xFFFFFFE0])
        if kind == 'edge':
            count = rng.choice([1018, 1019, 1020, 1021, 1022, 1023, 0xFFFFFFE0 + rng.randrange(0, 12), 0xFFFFFFFF - rng.randrange(0, 40)])
        ram.wr(self.COUNT, 4, count)
        base_data = bytearray()
        for wd in words:
            base_data += struct.pack("<I", wd)
        if kind == 'alias_table':
            lst = self.LISTS + 4 * rng.randrange(-6, 30)
            self.fill(ram, self.LISTS, 128)
        elif kind == 'alias_count':
            lst = self.COUNT - 4 * rng.randrange(0, 10)
        elif kind == 'alias_block':
            lst = blk + 4 * rng.randrange(0, 8)
        if kind in ('alias_table', 'alias_count', 'alias_block'):
            for i, wd in enumerate(words[:24]):
                if kind != 'alias_block' or lst + 4 * i not in (blk + 16, blk + 20, blk + 24):
                    ram.wr(lst + 4 * i, 4, wd)
            if kind == 'alias_count':
                ram.wr(self.COUNT, 4, count)
        else:
            self.put(ram, lst, base_data)
        if kind == 'huge':                                                           # a long walk that only the count can stop: pointers all the way
            self.put(ram, lst, b"".join(struct.pack("<I", neg()) for _ in range(1100)))
            ram.wr(self.COUNT, 4, rng.choice([0, 1, 100, 1000, 1023]))
            w, h = rng.choice([(1, 40000), (5, 5000), (100, 100), (1, 0x1FFFFFFF), (0x1000, 0x1FFFF)])
        ram.wr(blk + 16, 4, h)
        ram.wr(blk + 20, 4, w)
        ram.wr(blk + 24, 4, lst)
        return ram, blk

    def run_cells(self, kind, n, tag):
        done = 0
        for k in range(n):
            ram, blk = self.cells_world(kind)
            v = self.chk(ram, 0x80028044, (blk,), 'mmr_circuit_cells_all', tag, mode="out", sp=self.SP)
            self.assertIsNotNone(v)
            self.vals.setdefault("b22c_cells_v0", set()).add(v)
            done += 1
        return done

    def test_circuit_cells_all(self):
        total = self.run_cells('plain', 3000, "b22c_circuit_cells_all")
        total += self.run_cells('edge', 1500, "b22c_circuit_cells_all")
        total += self.run_cells('alias_table', 900, "b22c_circuit_cells_all")
        total += self.run_cells('alias_count', 700, "b22c_circuit_cells_all")
        total += self.run_cells('alias_block', 500, "b22c_circuit_cells_all")
        total += self.run_cells('huge', 120, "b22c_circuit_cells_all")
        self.assertEqual(total, 6720)
        seen = self.vals["b22c_cells_v0"]
        self.assertIn(0, seen)                                                       # the count stopped a walk
        self.assertGreater(len(seen), 60)
        self.assert_all_executed("b22c_circuit_cells_all", 0x80028044)

    def test_circuit_cells_all_pushes(self):
        """By hand: a block of 2 x 3 cells over the list [P, skip 8 bytes (two words ignored), P2, P3] pushes exactly the three pointers, in order, at the
        table from the current count, v0 = count + 1 of the last push; the original agrees (and so for count 5, 1022)."""
        total = 0
        for count in (0, 5, 1020, 1021, 1022, 0xFFFFFFFF):
            ram = self.base.copy()
            ptr = [0x80123456, 0x80654320, 0x8000F00C]
            lst = [ptr[0], 8, 0x11111111, 0x22222222, ptr[1], ptr[2]]
            ram.wr(self.COUNT, 4, count)
            self.put(ram, self.LIST, b"".join(struct.pack("<I", x) for x in lst))
            ram.wr(self.BLOCK + 16, 4, 2)
            ram.wr(self.BLOCK + 20, 4, 4)
            ram.wr(self.BLOCK + 24, 4, self.LIST)
            self.chk(ram, 0x80028044, (self.BLOCK,), 'mmr_circuit_cells_all', "b22c_circuit_cells_all_hand", mode="out", sp=self.SP)
            g = ram.copy()
            out = ctypes.c_uint32(0)
            self.assertEqual(self.c('mmr_circuit_cells_all')(ctypes.byref(g.guest()), self.BLOCK, ctypes.byref(out)), 1)
            c = count
            pushed = 0
            for q in ptr:
                if s32(c) >= 1024:
                    break
                self.assertEqual(g.rd(self.LISTS + ((4 * c) & 0xFFFFFFFF), 4), q)
                c = (c + 1) & 0xFFFFFFFF
                pushed += 1
            self.assertEqual(g.rd(self.COUNT, 4), c)
            total += 1
        self.assertEqual(total, 6)

    def test_circuit_cells_all_declines(self):
        """A block that is not word aligned, or a list pointer that is not word aligned while the walk reads it: the lw of the original takes an address
        error, the C declines with nothing written (400 + 400 cases). A list pointer that is unaligned but never read (the count at 1024 or more, or
        no cells) is not a decline: the original returns, the C agrees."""
        rng = self.rng
        total = 0
        for k in range(400):
            ram, blk = self.cells_world('plain')
            g = ram.copy()
            out = ctypes.c_uint32(0xBEEF)
            self.assertEqual(self.c('mmr_circuit_cells_all')(ctypes.byref(g.guest()), (blk & ~3) + rng.choice([1, 2, 3]), ctypes.byref(out)), 0)
            self.assertEqual(g.m == ram.m, True)
            self.assertEqual(out.value, 0xBEEF)
            total += 1
        reads = 0
        for k in range(1500):
            ram, blk = self.cells_world('plain')
            lst = ram.rd(blk + 24, 4) + rng.choice([1, 2, 3])
            ram.wr(blk + 24, 4, lst)
            count, left = s32(ram.rd(self.COUNT, 4)), s32((ram.rd(blk + 16, 4) * ram.rd(blk + 20, 4) * 4) & 0xFFFFFFFF)
            g = ram.copy()
            out = ctypes.c_uint32(0xBEEF)
            r = self.c('mmr_circuit_cells_all')(ctypes.byref(g.guest()), blk, ctypes.byref(out))
            if count < 1024 and left > 0:
                self.assertEqual(r, 0)
                self.assertEqual(g.m == ram.m, True)
                reads += 1
            else:
                self.assertEqual(r, 1)
                self.chk(ram, 0x80028044, (blk,), 'mmr_circuit_cells_all', "b22c_circuit_cells_all_unread", mode="out", sp=self.SP)
            total += 1
        self.assertGreater(reads, 400)
        self.assertGreater(total - 400 - reads, 100)

    def test_guards_and_rows(self):
        """The five rows of the table are the EXE addresses, with no guard and a credit above 0 (the OverrideTable test checks the rest)."""
        import re
        with open(os.path.join(REPO, "mods", "plugins", "mmr_decomp.c")) as fh:
            src = fh.read()
        n = 0
        for entry, name, tag in BATCH22C_FUNCS:
            m = re.search(r"\{0x%08Xu, \"%s\", ov_%s, NULL, (\d+)\}" % (entry, tag, tag), src)
            self.assertIsNotNone(m, tag)
            self.assertGreater(int(m.group(1)), 0)
            n += 1
        self.assertEqual(n, 5)

    def test_zz_credits(self):
        """Mean instruction count of each original over the cases above (the `credit` of the table): printed, and sane. VSyncPadScan is taken at the game's
        range (1 to 4 pads plugged), PadButtonsToActions over the cases with a map."""
        import json
        credits = {}
        for tag, counts in sorted(self.icounts.items()):
            if tag.startswith("b22c_") and tag in ("b22c_pad_buttons_to_actions", "b22c_frame_delta_ticks", "b22c_vsync_pad_scan_game", "b22c_set_ot_window",
                                                   "b22c_circuit_cells_all"):
                mean = sum(counts) / len(counts)
                self.assertGreater(mean, 0)
                self.assertGreaterEqual(len(counts), 500)
                credits[tag[5:].replace("_game", "")] = round(mean)
                print("CREDIT %s %d (%d cases)" % (tag, round(mean), len(counts)))
        self.assertEqual(len(credits), 5)
        for tag, (declined, taken) in sorted(self.outcomes.items()):
            if tag.startswith("b22c_"):
                if tag == "b22c_set_ot_window":                          # the overflow declines of the test above (the original traps there)
                    self.assertGreater(declined, 150)
                else:
                    self.assertEqual(declined, 0, tag)
                print("OUTCOME %s declined %d taken %d" % (tag, declined, taken))
        if os.environ.get("MMR_CREDITS_OUT"):
            with open(os.environ["MMR_CREDITS_OUT"], "w") as fh:
                json.dump(credits, fh)


BATCH23A_FUNCS = ((0x800B0F58, 'mmr_state23_exit', "b23a_state23_exit", False),
                  (0x800B2FC0, 'mmr_state39_exit', "b23a_state39_exit", True),
                  (0x800B30C0, 'mmr_state41_exit', "b23a_state41_exit", False),
                  (0x800B3184, 'mmr_state43_exit', "b23a_state43_exit", False),
                  (0x800B3220, 'mmr_state44_exit', "b23a_state44_exit", False),
                  (0x800B3558, 'mmr_state46_exit', "b23a_state46_exit", False),
                  (0x800B35F4, 'mmr_state47_exit', "b23a_state47_exit", False),
                  (0x800B347C, 'mmr_state49_exit', "b23a_state49_exit", False))


@unittest.skipUnless(CC, "no C compiler")
@unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
class DecompBatch23a(_OriginalVsC, unittest.TestCase):
    """Batch 23, group 23a: the last racer state exit handlers State23Exit, State39Exit, State41Exit, State43Exit, State44Exit, State46Exit, State47Exit and
    State49Exit of GAME.BIN (reached through the racer state table). The same comparison and the same world as groups 22a / 22b (`chk`: v0, every byte of
    RAM and all 64 GTE words against the original instructions, callees (AnimPlay, AnimSetTrack, RacerSetMoveMode, StatePending, PadPortSlotByte)
    included, the dead frame left out). None of the eight can decline. State39Exit is State27Exit, State44Exit is State30Exit (another schedule), State47Exit and
    State49Exit are State35Exit, State43Exit and State46Exit are the same code: they share bodies. State23Exit gets its own world on top of the 22a one (the object
    at +0x30C, the halfword slot at +0x336, the StatePending entries of the fixed context 0x800BE434, entries of 50 / 51 / 52 in half the cases, and the
    object / entry laid over the flag words the exit has just stored). Every test counts the real cases it compared and asserts a minimum."""

    c = DecompBatch5.c
    fill = DecompBatch8.fill
    noise = DecompBatch11.noise
    chk = DecompBatch13.chk
    anim_world = DecompBatch9.anim_world
    clock_world = DecompBatch9.clock_world
    flag_word = DecompBatch18b.flag_word
    AREA = DecompBatch22a.AREA
    RACER = DecompBatch22a.RACER
    LIMIT = DecompBatch22a.LIMIT
    KEEP = DecompBatch22a.KEEP
    RAM_END = Ram.SIZE
    CTX = DecompBatch22a.CTX
    ENTRIES = DecompBatch22a.ENTRIES
    TABLE = DecompBatch22a.TABLE
    SP = DecompBatch22a.SP
    OBJ = 0x80170000
    CTX23 = 0x800BE434
    outcomes = {}
    rnd = DecompBatch22a.rnd
    world22 = DecompBatch22a.world

    @classmethod
    def setUpClass(cls):
        super().setUpClass()
        for entry, name, tag, ctx in BATCH23A_FUNCS:
            getattr(cls.core, name).restype = ctypes.c_uint32

    def world(self, layout=None, state=None, alias=True):
        """The 22a world plus the words of State23Exit: the object [racer + 0x30C] (its halfword +80 random; separate, or laid over the flag word +0x31C /
        +0x320 / the slot halfword +0x336 / the animator pointer, so the halfword store lands in what the exit read or reads next), the slot halfword
        +0x336 (0..15 mostly, wide values too), the StatePending context 0x800BE434 whose entries pointer is [0x800BE438] (the entry of the slot is 50 / 51 /
        52 in half the cases, or `state`; the pointer is chosen so that the entry lands in a free area, whatever the slot; with `alias` the entry is laid
        over the flag word +0x31C or the slot word in 18 % of the cases) and the byte 0x800C1338. Returns (ram, slot, racer, anim, ctx)."""
        rng = self.rng
        ram, slot, racer, anim, ctx = self.world22(layout)
        half = rng.choice([0, 1, 2, 3, 5, 7, 15, rng.randrange(0, 16), rng.randrange(0, 0x400), rng.randrange(0, 0x400), 0x8000, 0xFFFF, 0x7FFF])
        sel = state if state is not None else rng.choice([50, 51, 52, 50, 51, 52, 49, 53, 0, 17, rng.randrange(0, 128)])
        entry = ((rng.randrange(1, 8) << 21) if sel else 0) | (sel << 14) | rng.getrandbits(14) | (rng.getrandbits(8) << 24 & 0xFF000000 if rng.random() < 0.5 else 0)
        target = 0x80180000 + 4 * rng.randrange(0, 0x1000)
        ent = (target - 12 * half) & 0xFFFFFFFF
        if alias and rng.random() < 0.12 and racer >= 0x80000000:      # the entry of the slot is the flag word +0x31C the exit has just stored
            ent = (racer + 0x31C - 12 * half) & 0xFFFFFFFF
        elif alias and rng.random() < 0.06 and racer >= 0x80000000:    # ... or the slot halfword's own word
            ent = (racer + 0x334 - 12 * half) & 0xFFFFFFFF
        else:
            ram.wr(target, 4, entry)
        ram.wr(self.CTX23 + 4, 4, ent)
        if not alias or rng.random() < 0.6 or racer < 0x80000000:
            obj = self.OBJ + 0x100 * rng.randrange(0, 8)
        else:
            obj = racer + rng.choice([0x31C, 0x31E, 0x320, 0x322, 0x334, 0x336, 0x2E4, 0x2E6, 0x30C, 0x30E]) - 80
        for k in range(8):
            ram.wr(self.OBJ + 0x100 * k + 80, 2, rng.choice([0, 2, 0xFFFF, 0xFFFD, rng.getrandbits(16)]))
        ram.wr(racer + 0x30C, 4, obj)
        ram.wr(racer + 0x336, 2, half)
        ram.wr(0x800C1338, 1, rng.getrandbits(8))
        return ram, slot, racer, anim, ctx

    def run_exit(self, entry, name, tag, uses_ctx, n, layout=None):
        rng = self.rng
        seen = set()
        cases = 0
        for k in range(n):
            ram, slot, racer, anim, ctx = self.world(layout)
            sp = rng.choice([self.SP, self.SP, 0x801C0000 + 8 * rng.randrange(0, 40)])
            cargs = (ctx, slot) if uses_ctx else (slot,)
            v = self.chk(ram, entry, (ctx, slot), name, tag, mode="u32", cargs=cargs, sp=sp, ignore=((sp - 0x100, sp),))
            self.assertIsNotNone(v, "%s cannot decline" % tag)
            seen.add(v)
            cases += 1
        self.assertGreaterEqual(cases, n)
        self.assert_all_executed(tag, entry)
        return seen, cases

    def test_state23_exit(self):
        seen, n = self.run_exit(0x800B0F58, 'mmr_state23_exit', "b23a_state23_exit", False, 6000)
        self.assertGreaterEqual(n, 6000)
        self.assertTrue({0, 1} <= seen, seen)

    def test_state39_exit(self):
        seen, n = self.run_exit(0x800B2FC0, 'mmr_state39_exit', "b23a_state39_exit", True, 4000)
        self.assertIn(17, seen)
        self.assertGreaterEqual(len(seen), 2)

    def test_state41_exit(self):
        seen, n = self.run_exit(0x800B30C0, 'mmr_state41_exit', "b23a_state41_exit", False, 3000)
        self.assertGreater(len(seen), 200)

    def test_state43_exit(self):
        seen, n = self.run_exit(0x800B3184, 'mmr_state43_exit', "b23a_state43_exit", False, 4000)
        self.assertEqual(seen, {0, 4096})

    def test_state44_exit(self):
        seen, n = self.run_exit(0x800B3220, 'mmr_state44_exit', "b23a_state44_exit", False, 3000)
        self.assertEqual(seen, {0, 4096})

    def test_state46_exit(self):
        seen, n = self.run_exit(0x800B3558, 'mmr_state46_exit', "b23a_state46_exit", False, 3000)
        self.assertEqual(seen, {0, 4096})

    def test_state47_exit(self):
        seen, n = self.run_exit(0x800B35F4, 'mmr_state47_exit', "b23a_state47_exit", False, 3000)
        self.assertGreater(len(seen), 200)

    def test_state49_exit(self):
        seen, n = self.run_exit(0x800B347C, 'mmr_state49_exit', "b23a_state49_exit", False, 3000)
        self.assertGreater(len(seen), 200)

    def test_no_decline_every_layout(self):
        """The eight C functions return the original's v0 on every layout, including the racer slot holding null and a racer record laid over the racer
        table itself (300 cases per layout and function)."""
        total = 0
        for layout in ('sep', 'flag_in_anim', 'a1_alias', 'inside', 'table', 'null'):
            for entry, name, tag, ctx_arg in BATCH23A_FUNCS:
                for k in range(300):
                    ram, slot, racer, anim, ctx = self.world(layout)
                    cargs = (ctx, slot) if ctx_arg else (slot,)
                    v = self.chk(ram, entry, (ctx, slot), name, tag + "_layout", mode="u32", cargs=cargs, sp=self.SP, ignore=((self.SP - 0x100, self.SP),))
                    self.assertIsNotNone(v)
                    total += 1
        self.assertEqual(total, 6 * 8 * 300)

    def test_slot_of_the_table(self):
        """The racer is table[slot] with the slot scaled by 4: a second racer in the next slot is left alone (200 cases per function)."""
        total = 0
        for entry, name, tag, ctx_arg in BATCH23A_FUNCS:
            for k in range(200):
                ram, slot, racer, anim, ctx = self.world('sep')
                other = (slot + 1) & 15
                ram.wr(self.TABLE + 4 * other, 4, self.RACER + 0x200)
                ram.wr(self.RACER + 0x200 + 0x2E4, 4, anim)
                ram.wr(self.RACER + 0x200 + 0x30C, 4, self.OBJ + 0x100)
                for off in (0x31C, 0x320, 0x324):
                    ram.wr(self.RACER + 0x200 + off, 4, 0xFFFFFFFF)
                cargs = (ctx, slot) if ctx_arg else (slot,)
                self.chk(ram, entry, (ctx, slot), name, tag + "_slot", mode="u32", cargs=cargs, sp=self.SP, ignore=((self.SP - 0x100, self.SP),))
                total += 1
        self.assertEqual(total, 8 * 200)

    def test_state23_pending_paths(self):
        """State23Exit takes AnimPlay(12) when StatePending is 50, 51 or 52 and AnimPlay(5) + AnimSetTrack(2) otherwise: 300 cases per pending answer (50, 51,
        52, 49, 53, 0 with priority 0 = 255, 17), the entry in its own area, no aliasing."""
        total = {True: 0, False: 0}
        for state in (50, 51, 52, 49, 53, 0, 17):
            for k in range(300):
                ram, slot, racer, anim, ctx = self.world('sep', state=state, alias=False)
                v = self.chk(ram, 0x800B0F58, (ctx, slot), 'mmr_state23_exit', "b23a_state23_exit_paths", mode="u32", cargs=(slot,), sp=self.SP,
                             ignore=((self.SP - 0x100, self.SP),))
                self.assertIsNotNone(v)
                total[state in (50, 51, 52)] += 1
        self.assertEqual(total, {True: 900, False: 1200})

    def test_state23_halfword_flag(self):
        """Flag 2 of the halfword +80 of the object is cleared and the other fifteen bits are kept (200 cases on a separate object, the C against the
        original through the comparison, and the expected halfword computed here)."""
        n = 0
        for k in range(200):
            ram, slot, racer, anim, ctx = self.world('sep', alias=False)
            obj = ram.rd(racer + 0x30C, 4)
            before = ram.rd(obj + 80, 2)
            r = ram.copy()
            self.c('mmr_state23_exit')(ctypes.byref(r.guest()), slot)
            self.assertEqual(r.rd(obj + 80, 2), before & 0xFFFD)
            self.chk(ram, 0x800B0F58, (ctx, slot), 'mmr_state23_exit', "b23a_state23_exit_flag", mode="u32", cargs=(slot,), sp=self.SP,
                     ignore=((self.SP - 0x100, self.SP),))
            n += 1
        self.assertEqual(n, 200)

    def test_state39_pending_17(self):
        """State39Exit stops at StatePending = 17 (v0 = 17): no move mode, no animation; 300 cases with the entry forced to 17 and 300 with priority 0
        (pending 255, the move mode and the animation run)."""
        total = 0
        for forced, want in ((17, 17), (0, 255)):
            for k in range(300):
                ram, slot, racer, anim, ctx = self.world22('sep')
                ctx = self.CTX
                ram.wr(ctx + 4, 4, self.ENTRIES)
                ram.wr(self.ENTRIES + 12 * slot, 4, ((1 << 21) | (17 << 14)) if forced else 0)
                v = self.chk(ram, 0x800B2FC0, (ctx, slot), 'mmr_state39_exit', "b23a_state39_exit_pending", mode="u32", cargs=(ctx, slot), sp=self.SP,
                             ignore=((self.SP - 0x100, self.SP),))
                if forced:
                    self.assertEqual(v, 17)
                total += 1
        self.assertEqual(total, 600)

    def test_shared_bodies_identical(self):
        """The exits that share a body give the same result and the same memory on the same world: 43 and 46, 47 and 49 and 35 (22b), 44 and 30 (22b), 39 and
        27 (22a) (300 worlds)."""
        total = 0
        for k in range(300):
            ram, slot, racer, anim, ctx = self.world()
            for group in (('mmr_state43_exit', 'mmr_state46_exit'), ('mmr_state47_exit', 'mmr_state49_exit', 'mmr_state35_exit'),
                          ('mmr_state44_exit', 'mmr_state30_exit'), ('mmr_state39_exit', 'mmr_state27_exit')):
                outs = []
                for name in group:
                    r = ram.copy()
                    f = self.c(name)
                    f.restype = ctypes.c_uint32
                    if name in ('mmr_state39_exit', 'mmr_state27_exit'):
                        v = f(ctypes.byref(r.guest()), ctx, slot)
                    else:
                        v = f(ctypes.byref(r.guest()), slot)
                    outs.append((v, bytes(r.m)))
                for o in outs[1:]:
                    self.assertEqual(outs[0], o, group)
                total += 1
        self.assertEqual(total, 4 * 300)

    def test_original_words_equal(self):
        """The originals that share a body: State39 = State27, State43 = State46 and State47 = State49 = State35 are the same words at different addresses
        (position independent; the jal targets are absolute); State44 and State30 are the same code with other registers and another schedule (the same word count
        up to the delay slot of the jr ra; the results are compared by the other tests)."""
        gb = game_bin()
        def words(a):
            i = (a - 0x80084B40) // 4
            n = 0
            while struct.unpack_from("<I", gb, 4 * (i + n))[0] != 0x03E00008:
                n += 1
                self.assertLess(n, 200)
            return struct.unpack_from("<%dI" % (n + 2), gb, 4 * i)
        pairs = ((0x800B2FC0, 0x800B2A80, True), (0x800B3220, 0x800B2800, False), (0x800B3184, 0x800B3558, True), (0x800B35F4, 0x800B347C, True),
                 (0x800B35F4, 0x800B2CCC, True))
        n = 0
        for a, b, exact in pairs:
            wa, wb = words(a), words(b)
            self.assertEqual(len(wa), len(wb), (hex(a), hex(b)))
            self.assertGreaterEqual(len(wa), 5)
            if exact:       # the jal / j targets are absolute, so the words are equal bit for bit
                self.assertEqual(wa, wb, (hex(a), hex(b)))
            # else: the same code in another register allocation and schedule: the same length; the comparison of the results is the proof
            n += 1
        self.assertEqual(n, 5)

    def test_guards_equal_disc(self):
        """The first four words of each original on the disc are the guard words of the table rows (the OverrideTable test does the same for every row)."""
        import re
        with open(os.path.join(REPO, "mods", "plugins", "mmr_decomp.c")) as fh:
            src = fh.read()
        gb = game_bin()
        n = 0
        for entry, name, tag, ctx_arg in BATCH23A_FUNCS:
            m = re.search(r"g_guard_%s\[4\] = \{([^}]*)\}" % tag, src)
            self.assertIsNotNone(m, tag)
            words = tuple(int(x, 16) for x in re.findall(r"0x([0-9A-F]{8})u", m.group(1)))
            i = (entry - 0x80084B40) // 4
            self.assertEqual(words, struct.unpack_from("<4I", gb, 4 * i), tag)
            n += 1
        self.assertEqual(n, 8)

    def test_zz_credits(self):
        """Mean instruction count of each original over the cases above (the `credit` of the table): printed, and sane."""
        import json
        credits = {}
        for tag, counts in sorted(self.icounts.items()):
            if tag.startswith("b23a_") and not tag.endswith(("_layout", "_slot", "_paths", "_flag", "_pending")):
                mean = sum(counts) / len(counts)
                self.assertGreater(mean, 0)
                self.assertGreaterEqual(len(counts), 3000)
                credits[tag[5:]] = round(mean)
                print("CREDIT %s %d (%d cases)" % (tag, round(mean), len(counts)))
        self.assertEqual(len(credits), 8)
        for tag, (declined, taken) in sorted(self.outcomes.items()):
            if tag.startswith("b23a_"):
                self.assertEqual(declined, 0, tag)
                print("OUTCOME %s declined %d taken %d" % (tag, declined, taken))
        if os.environ.get("MMR_CREDITS_OUT"):
            with open(os.environ["MMR_CREDITS_OUT"], "w") as fh:
                json.dump(credits, fh)


BATCH23B_FUNCS = ((0x800B139C, 'mmr_state14_enter', "b23b_state14_enter"),
                  (0x800B21E8, 'mmr_state15_enter', "b23b_state15_enter"),
                  (0x800B1A14, 'mmr_state33_enter', "b23b_state33_enter"),
                  (0x8009B3C4, 'mmr_state2_enter', "b23b_state2_enter"),
                  (0x8009C26C, 'mmr_state1_update', "b23b_state1_update"),
                  (0x800BB0A4, 'mmr_race_obj_type2_draw', "b23b_race_obj_type2_draw"))


@unittest.skipUnless(CC, "no C compiler")
@unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
class DecompBatch23b(_OriginalVsC, unittest.TestCase):
    """Batch 23, group 23b: State14Enter, State15Enter, State33Enter, State2Enter, State1Update and RaceObjType2Draw of GAME.BIN (reached through the racer /
    race state tables and the race object table) against the original instructions, callees included (StateJustEntered, StateFirstOfState, StateElapsed,
    StateMachineRequest, PadButtonsGet, AnimTrackNext, RacerControlStateLow, ScreenCoverSet, CameraMatrixSet and SphereVisible run as the original code in the
    interpreter). The same comparison as the 22a / 23a groups (`chk`: v0, every byte of RAM and all 64 GTE words, the dead frame of the original left out) and
    the coverage check. The enter handlers use the 23a world (a racer in a table slot, the animator, the layouts that lay the record over the animator, the
    table and null), plus the state context words StateJustEntered / StateElapsed read. State33Enter and State2Enter decline where StateElapsed does (a clock id
    of 4 or more: the original reaches the `break` of ClockNow); RaceObjType2Draw where CameraMatrixSet / SphereVisible do (PGXP on, an overflow of the original,
    FixMul 6021): each decline is shown to be a case the original cannot run through, and the memory and GTE words are those of the input. Every test counts
    the real cases it compared and asserts a minimum."""

    c = DecompBatch5.c
    fill = DecompBatch8.fill
    noise = DecompBatch11.noise
    noise_gte = DecompBatch11.noise_gte
    r16 = DecompBatch11.r16
    H16 = DecompBatch11.H16
    v32 = DecompBatch11.v32
    chk = DecompBatch13.chk
    unsafe = staticmethod(DecompBatch13.unsafe)
    proj_state = DecompBatch13.proj_state
    spy_on_fixmul = DecompBatch7.spy_on_fixmul
    FIXMUL_SPY = DecompBatch7.FIXMUL_SPY
    SPY_FLAG = DecompBatch7.SPY_FLAG
    frustum = DecompBatch14.frustum
    sphere_world = DecompBatch14.sphere_world
    anim_world = DecompBatch9.anim_world
    clock_world = DecompBatch9.clock_world
    flag_word = DecompBatch18b.flag_word
    world22 = DecompBatch22a.world
    world23 = DecompBatch23a.world
    rnd = DecompBatch22a.rnd
    AREA = DecompBatch22a.AREA
    RACER = DecompBatch22a.RACER
    KEEP = DecompBatch22a.KEEP
    RAM_END = Ram.SIZE
    CTX = DecompBatch22a.CTX
    ENTRIES = DecompBatch22a.ENTRIES
    TABLE = DecompBatch22a.TABLE
    SP = DecompBatch22a.SP
    OBJ = DecompBatch23a.OBJ
    CTX23 = DecompBatch23a.CTX23
    LIMIT = 60000
    G = 0x80065A0C
    outcomes = {}
    SPS = [0x801F0000] * 6 + [0x801C0000 + 8 * i for i in range(0, 40, 7)] + [0x80000020, 0x80000024, 0x8000002C, 0x80000034, 0x80000038, 0x80000040]

    @classmethod
    def setUpClass(cls):
        super().setUpClass()
        for entry, name, tag in BATCH23B_FUNCS:
            getattr(cls.core, name).restype = ctypes.c_uint32 if name in ('mmr_state14_enter', 'mmr_state15_enter', 'mmr_state1_update') else ctypes.c_int

    # ---- worlds ----

    def ctx_word(self, ram, ctx, slot, clock_ok=0.85, count_max=16):
        """The state context word: clock id (bits 24-27), the slot being run (12-23; the racer's slot half the time) and the slot count (0-11)."""
        rng = self.rng
        run = slot if (rng.random() < 0.5 and slot < 16) else rng.randrange(0, 16)
        clk = rng.choice([0, 1, 2, 3]) if rng.random() < clock_ok else rng.randrange(4, 16)
        count = rng.choice([0, 1, 2, 3, 4, 8, count_max, rng.randrange(0, count_max + 1)])
        ram.wr(ctx, 4, (rng.getrandbits(4) << 28) | (clk << 24) | (run << 12) | count)
        return run, clk, count

    def enter_world(self, layout=None, state33=False, alias=True):
        """The 23a world with the context word set up when the context is the fixed one; for State33Enter also the animation id (27 mostly), the half +74 (1 mostly),
        the hold word +0x378 and the stopwatch words."""
        rng = self.rng
        ram, slot, racer, anim, ctx = self.world23(layout, alias=alias)
        if ctx == self.CTX:
            self.ctx_word(ram, ctx, slot)
        if state33 and racer >= 0x80000000 and racer < 0x80180000:
            a = ram.rd(racer + 0x2E4, 4)
            if a >= 0x80000000:
                ram.wr(a + 60, 4, rng.choice([27] * 6 + [26, 28, 29, 30, 25, 0, 1, rng.randrange(0, 60), rng.getrandbits(32)]))
                ram.wr(a + 74, 2, rng.choice([1, 1, 1, 0, 2, 0xFFFF, rng.getrandbits(16)]))
            ram.wr(racer + 0x378, 4, rng.choice([0, 1, 100, 500, 1000, rng.randrange(0, 3000), 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, rng.getrandbits(32)]))
        if rng.random() < 0.5:
            self.clock_world(ram)
        return ram, slot, racer, anim, ctx

    def pad_setup(self, ram, pressed):
        """The pad words PadButtonsGet reads: nothing pressed outside bits 1-2 (pressed False) or random."""
        rng = self.rng
        for k in range(8):
            ram.wr(0x80076548 + 2 * k, 2, rng.choice([0, 6, 2, 4]) if not pressed else rng.choice([0, 1, 0xFFFF, rng.getrandbits(16), 0x40, 6]))
            ram.wr(0x80076568 + 2 * k, 2, rng.choice([0, 0xFFFF, rng.getrandbits(16)]))
            ram.wr(0x800764E8 + 4 * k + 2, 2, rng.choice([0, 2, 4, 0xFFFF]) if not pressed else rng.choice([1, 1, 0, 2]))
            ram.wr(0x800765B8 + 2 * k, 2, rng.choice([0, 0xFFFF, rng.getrandbits(16), 0x00F0]))
        for b in range(32):
            ram.wr(0x80076588 + b, 1, rng.choice([0, 0x80, 0x7F, 0xFF, rng.getrandbits(8)]))

    def state2_world(self, tt=None, demo=None, pressed=None, count_max=8, clock_ok=0.85):
        """The race word block 0x80065A0C (mode bits 6-8 = 3 time trial, the TT player slot bits 12-15 of +8, the demo bit 22 of +8, the signed pad port byte
        +48 slot + 74), the pad words, and a state context (slot being run, slot count, clock id) whose entries hold states 0-3 so that StateFirstOfState says
        yes about half the time. Returns (ram, ctx)."""
        rng = self.rng
        ram = self.base.copy()
        self.noise(ram)
        self.fill(ram, self.AREA, 0x400)
        self.clock_world(ram)
        ctx = self.CTX
        tt = rng.random() < 0.5 if tt is None else tt
        demo = rng.random() < 0.25 if demo is None else demo
        pressed = rng.random() < 0.5 if pressed is None else pressed
        w4 = ram.rd(self.G + 4, 4) & ~(7 << 6)
        ram.wr(self.G + 4, 4, w4 | ((3 if tt else rng.choice([0, 1, 2, 4, 5, 6, 7])) << 6))
        w8 = ram.rd(self.G + 8, 4) & ~((0xF << 12) | (1 << 22))
        ram.wr(self.G + 8, 4, w8 | (rng.randrange(0, 16) << 12) | ((1 << 22) if demo else 0))
        for i in range(16):
            ports = [0, 1, 2, 3, 4, 5, 6, 7, 9] if pressed is False else [0, 1, 2, 3, 4, 5, 6, 7, 9, 0x80, 0xFF, 0xF8, rng.getrandbits(8)]
            ram.wr(self.G + 48 * i + 74, 1, rng.choice(ports))
        self.pad_setup(ram, pressed)
        self.ctx_word(ram, ctx, rng.randrange(0, 16), clock_ok=clock_ok, count_max=count_max)
        ram.wr(ctx + 4, 4, self.ENTRIES)
        rules = self.ENTRIES + 0x400                       # the rule list StateSlotEvent walks ([ctx + 8]): up to 6 rules, then a word of -1
        ram.wr(ctx + 8, 4, rules)
        nr = rng.randrange(0, 7)
        for r in range(nr):
            ram.wr(rules + 4 * r, 1, rng.choice([0, 5, 5, 0, rng.getrandbits(8)]))
            ram.wr(rules + 4 * r + 1, 1, rng.choice([255, 0, 1, 2, 3, rng.getrandbits(8)]))
            ram.wr(rules + 4 * r + 2, 1, rng.choice([255, 255, 0, rng.getrandbits(8)]))
            ram.wr(rules + 4 * r + 3, 1, rng.getrandbits(8))
            if ram.rd(rules + 4 * r, 4) == 0xFFFFFFFF:
                ram.wr(rules + 4 * r, 1, 5)
        ram.wr(rules + 4 * nr, 4, 0xFFFFFFFF)
        for s in range(16):
            ram.wr(self.ENTRIES + 12 * s, 4, (rng.choice([0, 1, 2, 3, 3, 0]) << 7) | rng.getrandbits(7) | (rng.getrandbits(18) << 14 & 0xFFFFC000))
            ram.wr(self.ENTRIES + 12 * s + 4, 4, rng.choice([0, 100, 1000, rng.getrandbits(32), rng.getrandbits(12)]))
        for k in range(4):                                  # StateElapsed = ClockNow - [entry + 4]: values around the 2000 limit
            if rng.random() < 0.5:
                ram.wr(0x80069554 + 4 * k, 4, rng.choice([0, 1000, 1999, 2000, 2001, 5000, rng.getrandbits(32)]))
        ram.wr(0x80069574, 4, rng.choice([0, 0, 0xF, rng.getrandbits(4)]))
        return ram, ctx

    def draw_world(self, sp):
        """The CameraMatrixSet / SphereVisible world: GTE that projects, the camera matrix 0x800702A0 and the scale words 0x80064C5C, the frustum record, PGXP on
        in 4 % of the cases, ws (widescreen) in 10 %. Returns the RAM."""
        rng = self.rng
        ram = self.base.copy()
        self.noise(ram)
        self.fill(ram, self.AREA, 0x300)
        self.sphere_world(ram)
        ident = rng.random() < 0.75
        for i in range(9):
            ram.wr(0x800702A0 + 2 * i, 2, ((0x1000 if i in (0, 4, 8) else 0) if ident else self.r16()) & 0xFFFF)
        for i in range(3):
            ram.wr(0x800702A0 + 20 + 4 * i, 4, rng.choice([0, 0, 50, -50 & 0xFFFFFFFF, self.v32()]))
            ram.wr(0x80064C5C + 4 * i, 4, rng.choice([0x1000, 0x1000, 0x1000, 0x800, 0x2000, 6021, self.v32()]))
        ram.pgxp = rng.random() < 0.04
        ram.ws = rng.random() < 0.1
        return ram

    def draw_case(self, sp=None):
        rng = self.rng
        sp = rng.choice(self.SPS) if sp is None else sp
        ram = self.draw_world(sp)
        obj = self.AREA + 0x400 + 4 * rng.randrange(0, 8)
        emitter = self.AREA + 0xC00 + 4 * rng.randrange(0, 8)
        self.fill(ram, obj, 0x80)
        pos = lambda: rng.choice([0, 0, 10, -10 & 0xFFFFFFFF, rng.randrange(-1500, 1500) & 0xFFFFFFFF, rng.getrandbits(32), 0x7FFF, 0x8000, 0xFFFF8000, self.v32()])
        for off in (80, 84, 88):
            ram.wr(obj + off, 4, pos())
        ram.wr(emitter, 4, rng.choice([0, 0xFFFFFFFF, 0x10000, 0xFFFEFFFF, rng.getrandbits(32), rng.getrandbits(32)]))
        ram.wr(obj + 76, 4, emitter)
        return ram, obj, sp

    def draw_run(self, ram, obj, sp, tag="b23b_race_obj_type2_draw"):
        return self.chk(ram, 0x800BB0A4, (obj,), "mmr_race_obj_type2_draw", tag, mode="out", cargs=(sp, obj), sp=sp, spy=True,
                        ignore=((sp - 32 - 0x200, sp - 32), (sp - 16, sp)))

    # ---- the enter handlers ----

    def run_enter(self, entry, name, tag, n, layout=None, state33=False, mode="u32"):
        rng = self.rng
        seen = set()
        cases = declined = 0
        for k in range(n):
            ram, slot, racer, anim, ctx = self.enter_world(layout, state33)
            sp = rng.choice([self.SP, self.SP, 0x801C0000 + 8 * rng.randrange(0, 40)])
            v = self.chk(ram, entry, (ctx, slot), name, tag, mode=mode, cargs=(ctx, slot), sp=sp, ignore=((sp - 0x100, sp),))
            seen.add(v)
            cases += 1
            declined += v is None
        self.assertGreaterEqual(cases, n)
        return seen, cases, declined

    def test_state14_enter(self):
        seen, n, d = self.run_enter(0x800B139C, 'mmr_state14_enter', "b23b_state14_enter", 5000)
        self.assertEqual(d, 0)
        self.assertIn(0, seen)
        self.assertGreater(len(seen), 100)
        self.assert_all_executed("b23b_state14_enter", 0x800B139C)

    def test_state15_enter(self):
        seen, n, d = self.run_enter(0x800B21E8, 'mmr_state15_enter', "b23b_state15_enter", 5000)
        self.assertEqual(d, 0)
        self.assertIn(0, seen)
        self.assertGreater(len(seen), 100)
        self.assert_all_executed("b23b_state15_enter", 0x800B21E8)

    def test_state33_enter(self):
        seen, n, d = self.run_enter(0x800B1A14, 'mmr_state33_enter', "b23b_state33_enter", 12000, state33=True, mode="out")
        self.assertIn(None, seen)                                   # StateElapsed declines in some cases
        self.assertIn(0, seen)
        self.assertGreaterEqual(len(seen - {None}), 2)
        self.assertGreater(d, 100)
        self.assertGreater(n - d, 6000)
        self.assert_all_executed("b23b_state33_enter", 0x800B1A14)

    def test_enter_every_layout(self):
        """The three enter handlers return the original's v0 on every layout (the racer record laid over the animator, over the racer table, a null slot): 300 cases
        per layout and function, State33Enter with its animator words."""
        total = 0
        for layout in ('sep', 'flag_in_anim', 'a1_alias', 'inside', 'table', 'null'):
            for entry, name, tag, mode, s33 in ((0x800B139C, 'mmr_state14_enter', "b23b_state14_enter_layout", "u32", False),
                                                (0x800B21E8, 'mmr_state15_enter', "b23b_state15_enter_layout", "u32", False),
                                                (0x800B1A14, 'mmr_state33_enter', "b23b_state33_enter_layout", "out", True)):
                n, d = 0, 0
                for k in range(300):
                    ram, slot, racer, anim, ctx = self.enter_world(layout, s33)
                    v = self.chk(ram, entry, (ctx, slot), name, tag, mode=mode, cargs=(ctx, slot), sp=self.SP, ignore=((self.SP - 0x100, self.SP),))
                    n += 1
                    d += v is None
                self.assertEqual(n, 300)
                if mode == "u32":
                    self.assertEqual(d, 0)
                total += n
        self.assertEqual(total, 6 * 3 * 300)

    def test_slot_of_the_table(self):
        """The racer is table[slot] with the slot scaled by 4: a second racer in the next slot is left alone (200 cases per function)."""
        total = 0
        for entry, name, tag, mode, s33 in ((0x800B139C, 'mmr_state14_enter', "b23b_state14_enter_slot", "u32", False),
                                            (0x800B21E8, 'mmr_state15_enter', "b23b_state15_enter_slot", "u32", False),
                                            (0x800B1A14, 'mmr_state33_enter', "b23b_state33_enter_slot", "out", True)):
            for k in range(200):
                ram, slot, racer, anim, ctx = self.enter_world('sep', s33)
                other = (slot + 1) & 15
                ram.wr(self.TABLE + 4 * other, 4, self.RACER + 0x200)
                ram.wr(self.RACER + 0x200 + 0x2E4, 4, anim)
                for off in (0x31C, 0x320, 0x324):
                    ram.wr(self.RACER + 0x200 + off, 4, 0xFFFFFFFF)
                self.chk(ram, entry, (ctx, slot), name, tag, mode=mode, cargs=(ctx, slot), sp=self.SP, ignore=((self.SP - 0x100, self.SP),))
                total += 1
        self.assertEqual(total, 3 * 200)

    def test_enter_flag_words(self):
        """State14Enter / State15Enter set bits 19, 20, 22 of +0x31C and bit 17 of +0x320 only when StateJustEntered; State33Enter bits 17, 19, 20-24 of +0x31C and
        bit 17 of +0x320 (expected words computed here from the world, on separate records; the C against them)."""
        rng = self.rng
        seen = set()
        n = 0
        for k in range(1500):
            ram, slot, racer, anim, ctx = self.enter_world('sep', True, alias=False)
            jus = ram.copy()
            ctxw = jus.rd(ctx, 4)
            run = (ctxw >> 12) & 0xFFF
            entry = jus.rd(ctx + 4, 4) + 12 * run
            entered = jus.rd(entry, 4) >> 31
            w1, w2 = ram.rd(racer + 0x31C, 4), ram.rd(racer + 0x320, 4)
            for name, m1, m2 in (('mmr_state14_enter', 0x580000, 0x20000), ('mmr_state15_enter', 0x580000, 0x20000)):
                r = ram.copy()
                self.c(name)(ctypes.byref(r.guest()), ctx, slot)
                self.assertEqual((r.rd(racer + 0x31C, 4), r.rd(racer + 0x320, 4)), ((w1 | m1, w2 | m2) if entered else (w1, w2)))
            r = ram.copy()
            out = ctypes.c_uint32(0)
            if self.c('mmr_state33_enter')(ctypes.byref(r.guest()), ctx, slot, ctypes.byref(out)):
                self.assertEqual((r.rd(racer + 0x31C, 4), r.rd(racer + 0x320, 4)), ((w1 | 0x1FA0000, w2 | 0x20000) if entered else (w1, w2)))
                seen.add(entered)
            n += 1
        self.assertEqual(seen, {0, 1})
        self.assertEqual(n, 1500)

    def test_state33_decline_restores(self):
        """A clock id of 4 or more with the animator in animation 27, half +74 = 1: StateElapsed declines after the two flag stores; the C puts them back (memory
        and GTE as the input) and the original is shown to break (the comparison asserts it)."""
        rng = self.rng
        late = 0
        for k in range(1500):
            ram, slot, racer, anim, ctx = self.enter_world('sep', True)
            if ctx != self.CTX:
                continue
            a = ram.rd(racer + 0x2E4, 4)
            ram.wr(a + 60, 4, 27)
            ram.wr(a + 74, 2, 1)
            ram.wr(ctx, 4, (ram.rd(ctx, 4) & ~(0xF << 24)) | (rng.randrange(4, 16) << 24))
            ram.wr(ram.rd(ctx + 4, 4) + 12 * ((ram.rd(ctx, 4) >> 12) & 0xFFF) + 0, 4, 0x80000000 | rng.getrandbits(31))
            probe = ram.copy()
            out = ctypes.c_uint32(0)
            r = self.c("mmr_state33_enter")(ctypes.byref(probe.guest()), ctx, slot, ctypes.byref(out))
            if r == 0:
                late += 1
                self.assertEqual(probe.m == ram.m, True)
                self.assertEqual((probe.gx.d, probe.gx.c), (ram.gx.d, ram.gx.c))
            self.chk(ram, 0x800B1A14, (ctx, slot), "mmr_state33_enter", "b23b_state33_enter_decline", mode="out", cargs=(ctx, slot), sp=self.SP,
                     ignore=((self.SP - 0x100, self.SP),))
        self.assertGreater(late, 300)

    def test_state33_paths(self):
        """The four exits of State33Enter by animation id: 27 (AnimTrackNext when elapsed >= hold, signed), 26 / 28 / 29 stay (v0 0), 25 / 30 and others send event 6
        (RacerControlStateLow); 200 cases each, the clock id valid, hold and elapsed on both sides of each other."""
        rng = self.rng
        total = {'inside': 0, 'outside': 0}
        for idv in (27, 26, 28, 29, 25, 30, 0, 100):
            for k in range(200):
                ram, slot, racer, anim, ctx = self.enter_world('sep', True)
                a = ram.rd(racer + 0x2E4, 4)
                ram.wr(a + 60, 4, idv)
                ram.wr(a + 74, 2, 1)
                if ctx == self.CTX:
                    ram.wr(ctx, 4, (ram.rd(ctx, 4) & ~(0xF << 24)) | (rng.randrange(0, 4) << 24))
                v = self.chk(ram, 0x800B1A14, (ctx, slot), "mmr_state33_enter", "b23b_state33_enter_paths", mode="out", cargs=(ctx, slot), sp=self.SP,
                             ignore=((self.SP - 0x100, self.SP),))
                total['inside' if idv in (26, 27, 28, 29) else 'outside'] += 1
        self.assertEqual(total, {'inside': 800, 'outside': 800})

    def test_state33_hold_equal(self):
        """AnimTrackNext runs when the elapsed time is not below the hold word (signed): the hold word is set to the elapsed time itself, one less and one more
        (300 cases each, the clock id valid, animation 27, half +74 = 1), the elapsed time computed by the C StateElapsed."""
        rng = self.rng
        total = {-1: 0, 0: 0, 1: 0}
        for k in range(900):
            delta = (-1, 0, 1)[k % 3]
            ram, slot, racer, anim, ctx = self.enter_world('sep', True, alias=False)
            if ctx != self.CTX:
                continue
            a = ram.rd(racer + 0x2E4, 4)
            ram.wr(a + 60, 4, 27)
            ram.wr(a + 74, 2, 1)
            ram.wr(ctx, 4, (ram.rd(ctx, 4) & ~(0xF << 24)) | (rng.randrange(0, 4) << 24))
            out = ctypes.c_uint32(0)
            probe = ram.copy()
            self.assertEqual(self.c("mmr_state_elapsed")(ctypes.byref(probe.guest()), ctx, ctypes.byref(out)), 1)
            ram.wr(racer + 0x378, 4, (out.value + delta) & 0xFFFFFFFF)
            self.chk(ram, 0x800B1A14, (ctx, slot), "mmr_state33_enter", "b23b_state33_enter_hold", mode="out", cargs=(ctx, slot), sp=self.SP,
                     ignore=((self.SP - 0x100, self.SP),))
            total[delta] += 1
        self.assertTrue(all(v > 150 for v in total.values()), total)

    # ---- State2Enter ----

    def run_state2(self, n, tag="b23b_state2_enter", **kw):
        seen = set()
        declined = 0
        for k in range(n):
            ram, ctx = self.state2_world(**kw)
            sp = self.rng.choice([self.SP, self.SP, 0x801C0000 + 8 * self.rng.randrange(0, 40)])
            v = self.chk(ram, 0x8009B3C4, (ctx,), 'mmr_state2_enter', tag, mode="out", cargs=(ctx,), sp=sp, ignore=((sp - 0x100, sp),))
            seen.add(v)
            declined += v is None
        return seen, declined

    def test_state2_enter(self):
        seen, d = self.run_state2(12000)
        self.assertTrue({0, 1, 3, None, 0x80060000} <= seen, seen)
        self.assertGreater(d, 50)
        # 0x8009B54C..0x8009B560: the time trial test inside the second loop; the loop is only entered when the mode word is not 3 and nothing the loop calls writes it
        self.assert_all_executed("b23b_state2_enter", 0x8009B3C4, impossible=range(0x8009B54C, 0x8009B564, 4))

    def test_state2_modes(self):
        """Each of the eight combinations of time trial / demo / button, 400 worlds each (State2Enter sends event 5 to every slot, or to the TT player only; waits
        in TT; after 2000 ms sends event 0)."""
        total = 0
        for tt in (True, False):
            for demo in (True, False):
                for pressed in (True, False):
                    seen, d = self.run_state2(400, "b23b_state2_enter_modes", tt=tt, demo=demo, pressed=pressed, clock_ok=1.0)
                    self.assertEqual(d, 0)
                    total += 400
                    if tt and not demo and not pressed:
                        self.assertTrue(seen <= {0, 3, 0x80060000}, seen)
        self.assertEqual(total, 8 * 400)

    def test_state2_negative_port(self):
        """The time trial pad port is a signed byte: 0xFF is port -1 (the halfword at 0x80076546), not 255 (0x80076746). One of the two places holds a button, the other
        nothing (400 cases, both ways), time trial, no demo, first of its state forced by a single slot."""
        rng = self.rng
        n = 0
        for k in range(400):
            ram, ctx = self.state2_world(tt=True, demo=False, pressed=False, clock_ok=1.0)
            idx = (ram.rd(self.G + 8, 4) >> 12) & 0xF
            ram.wr(self.G + 48 * idx + 74, 1, rng.choice([0xFF, 0xFE, 0xFD, 0x80]))
            port = ram.rd(self.G + 48 * idx + 74, 1) - 256
            for a in (0x80076548 + 2 * port, 0x80076548 + 2 * (port + 256)):
                ram.wr(a, 2, 0)
                ram.wr(0x80076568 + (a - 0x80076548), 2, 0xFFFF)
            hit = rng.choice([0x80076548 + 2 * port, 0x80076548 + 2 * (port + 256)])
            ram.wr(hit, 2, 0x0001)
            ram.wr(0x800764E8 + 4 * port + 2, 2, 0)
            ram.wr(0x800764E8 + 4 * (port + 256) + 2, 2, 0)
            ram.wr(ctx, 4, (ram.rd(ctx, 4) & ~0xFFF) | 1)
            ram.wr(ctx, 4, ram.rd(ctx, 4) & ~(0xFFF << 12))
            ram.wr(self.ENTRIES, 4, 0)
            v = self.chk(ram, 0x8009B3C4, (ctx,), 'mmr_state2_enter', "b23b_state2_enter_port", mode="out", cargs=(ctx,), sp=self.SP, ignore=((self.SP - 0x100, self.SP),))
            self.assertIn(v, (0, 3))
            n += 1
        self.assertEqual(n, 400)

    def test_state2_big_counts(self):
        """The slot count is re-read every pass and the slot list is long: counts of 12 to 24 (the loop of the original within the step limit)."""
        total = 0
        for k in range(300):
            ram, ctx = self.state2_world(count_max=24, pressed=True)
            ram.wr(ctx, 4, (ram.rd(ctx, 4) & ~0xFFF) | self.rng.randrange(12, 25))
            v = self.chk(ram, 0x8009B3C4, (ctx,), 'mmr_state2_enter', "b23b_state2_enter_big", mode="out", cargs=(ctx,), sp=self.SP, ignore=((self.SP - 0x100, self.SP),))
            self.assertIn(v, (0, 3, 0x80060000))
            total += 1
        self.assertEqual(total, 300)

    # ---- State1Update ----

    def state1_world(self):
        rng = self.rng
        ram, ctx = self.state2_world(count_max=6)
        ram.wr(0x800C11E0, 1, rng.choice([0, 1, 0x80, 0xFF, rng.getrandbits(8)]))
        for a in (0x800BDD80, 0x800BDD81, 0x800BDD84, 0x800BDD85, 0x800BDD86, 0x800BDD87):
            ram.wr(a, 1, rng.getrandbits(8))
        return ram, ctx

    def run_state1(self, ram, ctx, sp, tag="b23b_state1_update"):
        return self.chk(ram, 0x8009C26C, (ctx,), 'mmr_state1_update', tag, mode="u32", cargs=(sp, ctx), sp=sp,
                        ignore=((sp - 0x100, sp - 32), (sp - 8, sp - 4)))

    def test_state1_update(self):
        rng = self.rng
        seen = set()
        for k in range(5000):
            ram, ctx = self.state1_world()
            sp = rng.choice([self.SP, self.SP, 0x801C0000 + 8 * rng.randrange(0, 40)])
            seen.add(self.run_state1(ram, ctx, sp))
        self.assertEqual(seen, {0, 0x800C0000})
        self.assert_all_executed("b23b_state1_update", 0x8009C26C)

    def test_state1_colour_aliases(self):
        """The colour bytes in the frame overlap the colour source byte 0x800C11E0 (read before the stores), the two flag bytes ScreenCoverSet stores before it reads
        the colour, and the colour word it stores after (400 + cases, the first-of-state answer yes)."""
        rng = self.rng
        n = 0
        targets = [0x800C11E0 - d for d in range(0, 4)] + [0x800BDD80 - d for d in range(0, 4)] + [0x800BDD84 - d for d in range(0, 4)]
        for k in range(1500):
            ram, ctx = self.state1_world()
            f = rng.choice(targets) + (0 if rng.random() < 0.7 else rng.randrange(-4, 5))
            if not (f + 11 < 0x800BDD80 or f + 8 > 0x800BDD87):          # the saved ra of the original would be overwritten: it does not return
                continue
            sp = f + 16
            v = self.run_state1(ram, ctx, sp, "b23b_state1_update_alias")
            n += v is not None and v != 0
        self.assertGreater(n, 250)

    # ---- RaceObjType2Draw ----

    def test_race_obj_type2_draw(self):
        seen = set()
        for k in range(9000):
            ram, obj, sp = self.draw_case()
            r = self.draw_run(ram, obj, sp)
            seen.add("declined" if r is None else ("visible" if (r & 0x10000) else "hidden"))
        self.assertEqual(seen, {"declined", "hidden", "visible"})
        self.assert_all_executed("b23b_race_obj_type2_draw", 0x800BB0A4)

    def test_draw_decline_restores(self):
        """Every decline (PGXP on, an overflow of the original at the sp edge, FixMul 6021 in CameraMatrixSet) leaves memory (the matrix local included) and the GTE words
        as they were, checked on the C alone (then against the original again)."""
        late = 0
        for k in range(3000):
            ram, obj, sp = self.draw_case()
            probe = ram.copy()
            out = ctypes.c_uint32(0)
            r = self.c("mmr_race_obj_type2_draw")(ctypes.byref(probe.guest()), sp, obj, ctypes.byref(out))
            if r == 0:
                late += 1
                self.assertEqual(probe.m == ram.m, True)
                self.assertEqual((probe.gx.d, probe.gx.c), (ram.gx.d, ram.gx.c))
            self.draw_run(ram, obj, sp, "b23b_race_obj_type2_draw_decline")
        self.assertGreater(late, 150)

    def test_draw_overlaps(self):
        """The emitter pointer is read before CameraMatrixSet and the object words after it: the object / emitter laid over the matrix local the call builds
        (sp - 32 - 56 + 16 ...) and the emitter flag word laid over the object's own position words."""
        rng = self.rng
        n = 0
        for k in range(2500):
            ram, obj, sp = self.draw_case(self.SP)
            ram.pgxp = False
            r = rng.random()
            local = sp - 32 - 56 + 16
            if r < 0.4:
                obj2 = local - 80 + 4 * rng.randrange(-3, 6)                 # the position words inside the local matrix words
            elif r < 0.7:
                obj2 = local - 76 + 4 * rng.randrange(-2, 3)                 # the emitter pointer inside them
            else:
                obj2 = obj
            if obj2 != obj:
                for off in (76, 80, 84, 88):
                    ram.wr(obj2 + off, 4, ram.rd(obj + off, 4))
            if rng.random() < 0.3:
                ram.wr(obj2 + 76, 4, obj2 + rng.choice([80, 84, 88, 76]))        # the emitter word is one of the object's words
            self.draw_run(ram, obj2, sp, "b23b_race_obj_type2_draw_overlap")
            n += 1
        self.assertEqual(n, 2500)

    # ---- shared bodies, table, credits ----

    def test_state14_and_15_identical(self):
        """State14Enter and State15Enter are the same code: the same world gives the same result and memory (300 worlds), and the originals are the same words
        at different addresses (position independent: the jal target is absolute)."""
        for k in range(300):
            ram, slot, racer, anim, ctx = self.enter_world()
            outs = []
            for name in ('mmr_state14_enter', 'mmr_state15_enter'):
                r = ram.copy()
                outs.append((self.c(name)(ctypes.byref(r.guest()), ctx, slot), bytes(r.m)))
            self.assertEqual(outs[0], outs[1])
        gb = game_bin()
        def words(a):
            i = (a - 0x80084B40) // 4
            n = 0
            while struct.unpack_from("<I", gb, 4 * (i + n))[0] != 0x03E00008:
                n += 1
                self.assertLess(n, 200)
            return struct.unpack_from("<%dI" % (n + 2), gb, 4 * i)
        wa, wb = words(0x800B139C), words(0x800B21E8)
        self.assertGreaterEqual(len(wa), 20)
        self.assertEqual(wa, wb)                  # branch offsets are relative and the jal target absolute: bit for bit the same

    def test_guards_equal_disc(self):
        """The first four words of each original on the disc are the guard words of the table rows."""
        import re
        with open(os.path.join(REPO, "mods", "plugins", "mmr_decomp.c")) as fh:
            src = fh.read()
        gb = game_bin()
        n = 0
        for entry, name, tag in BATCH23B_FUNCS:
            m = re.search(r"g_guard_%s\[4\] = \{([^}]*)\}" % tag, src)
            self.assertIsNotNone(m, tag)
            words = tuple(int(x, 16) for x in re.findall(r"0x([0-9A-F]{8})u", m.group(1)))
            i = (entry - 0x80084B40) // 4
            self.assertEqual(words, struct.unpack_from("<4I", gb, 4 * i), tag)
            row = re.search(r"\{0x%08Xu, \"%s\", ov_%s, g_guard_%s, (\d+)\}" % (entry, tag, tag, tag), src)
            self.assertIsNotNone(row, tag)
            n += 1
        self.assertEqual(n, 6)

    def test_zz_credits(self):
        """Mean instruction count of each original over the taken cases above (the `credit` of the table): printed, compared with the rows of mmr_decomp.c."""
        import re
        with open(os.path.join(REPO, "mods", "plugins", "mmr_decomp.c")) as fh:
            src = fh.read()
        rows = {tag: int(c) for tag, c in re.findall(r"\{0x[0-9A-F]{8}u, \"(b23b_\w+)\", ov_\w+, g_guard_\w+, (\d+)\}", src)}
        credits = {}
        for entry, name, tag in BATCH23B_FUNCS:
            counts = self.icounts.get(tag)
            self.assertIsNotNone(counts, tag)
            self.assertGreaterEqual(len(counts), 1000, tag)
            mean = sum(counts) / len(counts)
            self.assertGreater(mean, 0)
            credits[tag] = int(mean + 0.5)
            print("CREDIT %s %d (mean of %d, min %d, max %d)" % (tag, credits[tag], len(counts), min(counts), max(counts)))
        for tag, (declined, taken) in sorted(self.outcomes.items()):
            if tag.startswith("b23b_") and tag in credits and tag not in ("b23b_state33_enter", "b23b_state2_enter", "b23b_race_obj_type2_draw"):
                self.assertEqual(declined, 0, tag)
        if os.environ.get("MMR_CREDITS_OUT"):
            import json
            with open(os.environ["MMR_CREDITS_OUT"], "w") as fh:
                json.dump(credits, fh)
        if rows:
            self.assertEqual({k: v for k, v in credits.items() if abs(rows.get(k, -99) - v) > max(2, v // 50)}, {})       # the sample is random: a row within 2 % / 2 of the mean


BATCH23C_PRESETS = {17: 0x80032334, 21: 0x800324BC, 25: 0x80032728}
BATCH23C_HOOK = 0x800325B8
# kind: (entry, C name, frame size of the original, the two dead register saves (s0, ra) as offsets from the frame)
BATCH23C_PARTICLES = {9: (0x80040C28, "mmr_particle_type9_start", 56, (48, 56)),
                      21: (0x800410A4, "mmr_particle_type21_start", 48, (40, 48)),
                      28: (0x80040E18, "mmr_particle_type28_update", 48, (40, 48))}
BATCH23C_TAGS = {17: "b23c_emitter_kind17_preset", 21: "b23c_emitter_kind21_preset", 25: "b23c_emitter_kind25_preset", 6: "b23c_emitter_kind6_hook",
                 "p9": "b23c_particle_type9_start", "p21": "b23c_particle_type21_start", "p28": "b23c_particle_type28_update"}


@unittest.skipUnless(CC, "no C compiler")
@unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
class DecompBatch23c(_OriginalVsC, unittest.TestCase):
    """Batch 23, group 23c: EmitterKind17Preset (a row of the 19c table), EmitterKind21Preset, EmitterKind25Preset, EmitterKind6Hook, ParticleType9Start,
    ParticleType21Start and ParticleType28Update (all EXE) against the original instructions, callees included (TweenStart16, ColorTweenStart, ColorTweenSet,
    Tween32Set and ClockNow run as the original code in the interpreter). The emitter functions are reached through function pointers: each case compares all
    32 registers at the return (the C returns the registers the original leaves, every other register must be as the caller had it) and every byte of RAM.
    The particle handlers are compared on v0, every byte of RAM (their own frame is compared, only the callees' frames below it and the dead saved s0 / ra are left
    out), the GTE words, and the callee-saved registers and sp the original restores. Every test counts the real cases it compared and asserts a minimum."""

    c = DecompBatch5.c
    fill = DecompBatch8.fill
    clock_world = DecompBatch9.clock_world
    AREA = 0x80140000
    WORDS = (0, 0xFFFFFFFF, 0x80000000, 1, 0xF, 0xF0, 0xFF, 0x20, 0x100, 0xFFFF0000, 0x0000FFFF, 0x7FFFFFFF, 0xFFFFFF0F, 0x200000, 0x100000,
             0x8000000, 0x0F0F0F0F, 0xF0F0F0F0, 0x00FF00FF, 0xF00, 0x100, 0x22000, 0xFFFFF0FF)
    KEEP = 0xCAFE0001
    icount = {}
    SPS = [0x801F0000] * 4 + [0x801F0000 - 8 * i for i in (1, 3, 8, 21)] + [0x801C0000 + 8 * i for i in range(0, 40, 7)] + [0x80100200, 0x801E0008]

    @classmethod
    def setUpClass(cls):
        super().setUpClass()
        for kind, (entry, name, fs, dead) in BATCH23C_PARTICLES.items():
            getattr(cls.core, name).restype = ctypes.c_uint32
        cls.core.mmr_emitter_preset.restype = ctypes.c_int
        cls.core.mmr_emitter_preset_b.restype = ctypes.c_int
        cls.core.mmr_emitter_kind6_hook.restype = ctypes.c_int
        cls.core.mmr_emitter_kind21_preset.restype = None
        cls.core.mmr_emitter_kind25_preset.restype = None

    # ---- the emitter presets and the hook ----

    def record(self, ram, rec):
        """Random contents over the 0x60 bytes of the record and 0x20 bytes either side (a neighbour must stay as it was)."""
        rng = self.rng
        for off in range(-0x20, 0x80, 4):
            ram.wr(rec + off, 4, rng.choice(self.WORDS) if rng.random() < 0.6 else rng.getrandbits(32))

    def regs(self):
        rng = self.rng
        return {k: rng.choice((0, 0xFFFFFFFF, rng.getrandbits(32), rng.getrandbits(32))) for k in range(1, 29) if k != 4}

    def cmp_mem(self, got, ref, what, ignore=()):
        for lo, hi in ignore:
            lo, hi = lo & 0x1FFFFF, hi & 0x1FFFFF
            ref.m[lo:hi] = got.m[lo:hi]
        if got.m != ref.m:
            diff = [i for i in range(0, Ram.SIZE, 4) if got.m[i:i + 4] != ref.m[i:i + 4]][:4]
            self.fail("memory differs %s at %s" % (what, ["%08X: want %08X have %08X" % (0x80000000 + i, int.from_bytes(ref.m[i:i + 4], "little"),
                                                                                      int.from_bytes(got.m[i:i + 4], "little")) for i in diff]))
        self.assertEqual((got.gx.d, got.gx.c), (ref.gx.d, ref.gx.c), what)

    def emit(self, kind, rec, ram=None, regs=None):
        """One case of a preset (kind 17, 21 or 25) or of the kind 6 hook (kind 6): the original from the disc against the C. Returns (got, out, result)."""
        ram = ram or self.base.copy()
        if ram is not None and not getattr(ram, "prepared", False):
            self.record(ram, rec)
        regs = self.regs() if regs is None else regs
        entry = BATCH23C_HOOK if kind == 6 else BATCH23C_PRESETS[kind]
        ref = ram.copy()
        out, counter = [], []
        v0 = run_mips(ref, entry, (rec,), regs=regs, regs_out=out, counter=counter, limit=200, v0=regs.get(2, 0),
                      trace=self.covered.setdefault(kind, set()))
        self.icount.setdefault(kind, []).append(counter[0])
        got = ram.copy()
        r = [ctypes.c_uint32(regs.get(k, 0)) for k in (2, 3, 4, 5, 6)]           # v0 v1 a0 a1 a2
        path = None
        g = ctypes.byref(got.guest())
        if kind == 17:
            r[3] = ctypes.c_uint32(regs.get(5, 0))
            done = self.c("mmr_emitter_preset")(g, 17, rec, ctypes.byref(r[0]), ctypes.byref(r[1]), ctypes.byref(r[3]))
            self.assertEqual(done, 1)
            written = {2, 3, 5}
        elif kind == 21:
            self.c("mmr_emitter_kind21_preset")(g, rec, ctypes.byref(r[0]), ctypes.byref(r[1]), ctypes.byref(r[3]))
            written = {2, 3, 5}
        elif kind == 25:
            self.c("mmr_emitter_kind25_preset")(g, rec, ctypes.byref(r[0]), ctypes.byref(r[1]), ctypes.byref(r[3]), ctypes.byref(r[4]))
            written = {2, 3, 5, 6}
        else:
            r[2] = ctypes.c_uint32(rec)
            path = self.c("mmr_emitter_kind6_hook")(g, rec, ctypes.byref(r[0]), ctypes.byref(r[1]), ctypes.byref(r[2]), ctypes.byref(r[3]))
            written = {2, 3, 4, 5}
        self.cmp_mem(got, ref, "kind %d rec %08X" % (kind, rec))
        have = {2: r[0].value, 3: r[1].value, 4: r[2].value, 5: r[3].value, 6: r[4].value}
        for k in written:
            self.assertEqual(have[k], out[k], "register %d: kind %d rec %08X" % (k, kind, rec))
        self.assertEqual(v0, out[2])
        for k in range(1, 32):
            if k not in written:
                want = {4: rec, 29: 0x801F0000, 31: SENTINEL}.get(k, regs.get(k, 0)) & 0xFFFFFFFF
                self.assertEqual(out[k], want, "register %d changed by the original, kind %d" % (k, kind))
        return got, out, path

    def test_presets_random(self):
        rng = self.rng
        n = 0
        for kind in BATCH23C_PRESETS:
            for _ in range(300):
                self.emit(kind, self.AREA + 4 * rng.randrange(0x20, 0x4000))
                n += 1
        self.assertEqual(n, 900)

    def test_presets_count_and_flag_words(self):
        """Every pair of the edge words as the count word +0x4C and the flag word +0: the masks of the three presets (and the upper half of the count word, the
        half +0x4E, which kinds 17 and 21 read back after their half store and kind 25 stores after its word store)."""
        n = 0
        for kind in BATCH23C_PRESETS:
            for cw in self.WORDS:
                for fw in self.WORDS:
                    ram = self.base.copy()
                    rec = self.AREA + 0x400
                    self.record(ram, rec)
                    ram.wr(rec + 76, 4, cw)
                    ram.wr(rec, 4, fw)
                    ram.prepared = True
                    got, out, _ = self.emit(kind, rec, ram=ram)
                    n += 1
                    cnt = got.rd(rec + 76, 4)
                    if kind == 25:           # the half store comes last: the upper half is 40 and the low half has the cleared / set nibbles
                        self.assertEqual(cnt >> 16, 40)
                        self.assertEqual(cnt & 0xFFFF, ((((cw & 0xFFF0) | 1) & 0xFF0F)))
                        self.assertEqual(got.rd(rec, 4), fw & 0xFFEFFFFF)
                    elif kind == 21:
                        self.assertEqual(cnt, ((((((40 << 16) | (cw & 0xFFFF)) & 0xFFFFFFF0) | 1) & 0xFFFFFF0F)))
                        self.assertEqual(got.rd(rec, 4), (fw & 0xFFEFFFFF) | 0x200000)
                    else:
                        self.assertEqual(cnt, ((((((40 << 16) | (cw & 0xFFFF)) & 0xFFFFFFF0) | 3) & 0xFFFFFF0F)))
                        self.assertEqual(got.rd(rec, 4), fw | 0x100000)
        self.assertEqual(n, 3 * len(self.WORDS) ** 2)
        self.assertGreater(n, 1500)

    def test_presets_mirrors_and_edges(self):
        """The record in the KSEG1 and KUSEG mirrors and near both ends of RAM (aligned: every preset stores words, an unaligned one traps in the original)."""
        rng = self.rng
        n = 0
        for kind in list(BATCH23C_PRESETS) + [6]:
            for rec in (0xA0140000, 0x00140000, 0x80100100, 0xA01F0000 - 0x100, 0x801FFF00, 0x80000100, 0x80000000 + 0x200, 0x801EFF00):
                for _ in range(8):
                    self.emit(kind, rec + 4 * rng.randrange(0, 8))
                    n += 1
        self.assertEqual(n, 4 * 8 * 8)

    def test_kind6_hook_paths(self):
        """Every pair of nibbles (bits 8-11 and bits 0-3 of the count word) with random other bits: bits 8-11 reaching 0 sets the one-shot flag (v0 = the flag word),
        else v0 = the new low nibble; v1 = 0x08000000 on both paths."""
        rng = self.rng
        paths = {1: 0, 2: 0}
        for hi in range(16):
            for lo in range(16):
                for rep in range(3):
                    ram = self.base.copy()
                    rec = self.AREA + 0x1000 + 4 * rng.randrange(0, 64)
                    self.record(ram, rec)
                    w = (rng.getrandbits(32) & 0xFFFFF0F0) | (hi << 8) | lo
                    ram.wr(rec + 76, 4, w)
                    if rep == 0:
                        ram.wr(rec, 4, 0)
                    ram.prepared = True
                    got, out, path = self.emit(6, rec, ram=ram)
                    paths[path] += 1
                    want_hi = (hi - 1) & 15
                    self.assertEqual(path, 2 if want_hi == 0 else 1)
                    self.assertEqual(got.rd(rec + 76, 4) & 0xF0F, (want_hi << 8) | ((lo - 1) & 15))
                    if path == 2:
                        self.assertEqual(got.rd(rec, 4) & 0x08000000, 0x08000000)
        self.assertGreaterEqual(paths[1], 600)
        self.assertGreaterEqual(paths[2], 40)
        self.assertEqual(paths[1] + paths[2], 768)

    def test_kind6_random(self):
        rng = self.rng
        n = 0
        paths = {1: 0, 2: 0}
        for _ in range(600):
            ram = self.base.copy()
            rec = self.AREA + 4 * rng.randrange(0x20, 0x4000)
            self.record(ram, rec)
            if rng.random() < 0.4:
                ram.wr(rec + 76, 4, (ram.rd(rec + 76, 4) & 0xFFFFF0FF) | (rng.choice([0, 1, 1, 2]) << 8))
            ram.prepared = True
            _, _, path = self.emit(6, rec, ram=ram)
            paths[path] += 1
            n += 1
        self.assertEqual(n, 600)
        self.assertGreaterEqual(paths[1], 200)
        self.assertGreaterEqual(paths[2], 100)

    def test_tables_do_not_hold_21_25_6(self):
        """Kind 17 is a row of the 19c table (not of the 20a one); kinds 21 and 25 fit neither table (21 clears one flag bit and sets another in one store, 25 stores
        the count word before the half +0x4E): both tables decline them and the hook kind 6 (and 5, 8, 13), writing nothing."""
        n = 0
        for kind in (6, 21, 25, 5, 8, 13):
            for fn, extra in (("mmr_emitter_preset", 0), ("mmr_emitter_preset_b", 1)):
                ram = self.base.copy()
                rec = self.AREA + 0x800
                self.record(ram, rec)
                got = ram.copy()
                r = [ctypes.c_uint32(0x11111111), ctypes.c_uint32(0x22222222), ctypes.c_uint32(0x33333333), ctypes.c_uint32(0x44444444)]
                done = self.c(fn)(ctypes.byref(got.guest()), kind, rec, *[ctypes.byref(x) for x in r[:3 + extra]])
                self.assertEqual(done, 0, (fn, kind))
                self.assertEqual(got.m == ram.m, True)
                self.assertEqual([x.value for x in r], [0x11111111, 0x22222222, 0x33333333, 0x44444444])
                n += 1
        ram = self.base.copy()
        got = ram.copy()
        r = [ctypes.c_uint32(0) for _ in range(4)]
        self.assertEqual(self.c("mmr_emitter_preset_b")(ctypes.byref(got.guest()), 17, self.AREA, *[ctypes.byref(x) for x in r]), 0)    # not in the 20a table
        self.assertEqual(self.c("mmr_emitter_preset")(ctypes.byref(got.guest()), 17, self.AREA, *[ctypes.byref(x) for x in r[:3]]), 1)
        self.assertEqual(n, 12)

    # ---- the particle handlers ----

    def pcase(self, kind, p=None, sp=None, setup=None, ram=None):
        """One case of a particle handler: the original (interpreter, sp given) against the C (g, sp, p) -> v0; sp, s0 and the other callee-saved registers
        must come back as they were."""
        entry, name, fs, dead = BATCH23C_PARTICLES[kind]
        rng = self.rng
        ram = ram or self.base.copy()
        sp = rng.choice(self.SPS) if sp is None else sp
        p = self.AREA + 4 * rng.randrange(0x40, 0x3000) if p is None else p
        for off in range(-0x20, 0x100, 4):
            ram.wr(p + off, 4, rng.choice(self.WORDS) if rng.random() < 0.6 else rng.getrandbits(32))
        for off in range(-0x140, 0x20, 4):
            ram.wr(sp + off, 4, rng.getrandbits(32))                      # the frame and the callees' frames start from noise
        if rng.random() < 0.8:
            self.clock_world(ram)
        if setup:
            setup(ram, p)
        regs = {k: rng.getrandbits(32) for k in range(1, 31) if k not in (4, 29)}
        ref = ram.copy()
        out, counter = [], []
        want = run_mips(ref, entry, (p,), regs=regs, regs_out=out, counter=counter, limit=3000, sp=sp, v0=self.KEEP,
                        trace=self.covered.setdefault("p%d" % kind, set()))
        self.icount.setdefault("p%d" % kind, []).append(counter[0])
        got = ram.copy()
        have = self.c(name)(ctypes.byref(got.guest()), sp, p)
        f = sp - fs
        self.assertEqual(have, want, "v0: kind %d p %08X sp %08X" % (kind, p, sp))
        self.cmp_mem(got, ref, "kind %d p %08X sp %08X" % (kind, p, sp), ignore=((f - 0x100, f), (f + dead[0], f + dead[1])))
        self.assertEqual(out[29], sp)
        self.assertEqual(out[31], SENTINEL)
        for k in (16, 17, 18, 19, 20, 21, 22, 23, 28, 30):
            self.assertEqual(out[k], regs[k], "callee-saved register %d changed, kind %d" % (k, kind))
        return got, want

    def test_particles_random(self):
        n = 0
        for kind in BATCH23C_PARTICLES:
            for _ in range(350):
                self.pcase(kind)
                n += 1
        self.assertEqual(n, 1050)

    def test_particle_frame_and_tweens(self):
        """What the handlers leave in memory (the frame the callees read their arguments from, the tween records): stack words 0 and the colour bytes of the frame
        in the right places, the three tweens, checked against the constants of the disassembly as well as the original."""
        n = 0
        for _ in range(60):
            for kind in (9, 21):
                got, want = self.pcase(kind)
                n += 1
        for kind, sps in ((9, 0x801F0000), (21, 0x801F0000)):
            got, want = self.pcase(kind, sp=sps)
            f = sps - BATCH23C_PARTICLES[kind][2]
            self.assertEqual([got.rd(f + o, 4) for o in (16, 20, 24)], [0, 0, 0])
            if kind == 9:
                self.assertEqual([got.rd(f + o, 1) for o in (32, 33, 34, 40, 41, 42)], [32, 32, 32, 16, 16, 16])
            else:
                self.assertEqual([got.rd(f + o, 1) for o in (32, 33, 34)], [0, 16, 32])
            n += 1
        self.assertEqual(n, 122)

    def test_particle_start_words(self):
        """The words +8 (type 21 ors in 0x22000), +12 (= word +40) and +40 over the edge patterns, the particle's own words overlapping nothing of the tweens."""
        n = 0
        for kind in (9, 21):
            for w8 in self.WORDS:
                for w40 in (0, 1, 0xFFFFFFFF, 0x12345678, 0x80000000):
                    def setup(ram, p, w8=w8, w40=w40):
                        ram.wr(p + 8, 4, w8)
                        ram.wr(p + 40, 4, w40)
                    got, want = self.pcase(kind, setup=setup)
                    n += 1
        self.assertEqual(n, 2 * len(self.WORDS) * 5)
        self.assertGreater(n, 200)

    def test_type28_life_and_half(self):
        """The signed life word +4 on both sides of 201 (below: the tween restarts, ColorTweenStart with the colour (0, 0, 0)), the half +102 near the wrap (v0 keeps the
        carry out of the half: lhu + 122)."""
        n = {"below": 0, "above": 0}
        for life in (0, 1, 199, 200, 201, 202, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, 0xFFFFFF38, 0x12345678):
            for h in (0, 1, 0xFF85, 0xFF86, 0xFFFF, 0x8000, 0x7FFF):
                def setup(ram, p, life=life, h=h):
                    ram.wr(p + 4, 4, life)
                    ram.wr(p + 102, 2, h)
                got, want = self.pcase(28, setup=setup)
                n["below" if (life - (1 << 32 if life & 0x80000000 else 0)) < 201 else "above"] += 1
                self.assertEqual(want, (h + 122))
        self.assertGreaterEqual(n["below"], 40)
        self.assertGreaterEqual(n["above"], 20)
        for _ in range(300):
            self.pcase(28)

    def test_particle_mirrors(self):
        """The particle in the KSEG1 / KUSEG mirrors of RAM."""
        rng = self.rng
        n = 0
        for kind in BATCH23C_PARTICLES:
            for base in (0xA0140000, 0x00140000, 0x80100400, 0xA01E0000):
                for _ in range(10):
                    self.pcase(kind, p=base + 4 * rng.randrange(0, 0x400))
                    n += 1
        self.assertEqual(n, 120)

    def test_particle_clock_stopwatch(self):
        """ClockNow(1) inside the tween starts: stopwatch 1 running (mask bit 1 set) or stopped, the start time and the free counter random: the start word of the
        tweens (+0 of each) must be the same."""
        n = 0
        for kind in BATCH23C_PARTICLES:
            for mask in (0, 2, 0xF, 0xD, 0xFFFFFFFF):
                for _ in range(8):
                    def setup(ram, p, mask=mask):
                        ram.wr(0x80069574, 4, mask)
                    self.pcase(kind, setup=setup)
                    n += 1
        self.assertEqual(n, 120)

    def test_all_instructions_run(self):
        for kind, entry in BATCH23C_PRESETS.items():
            if kind not in self.covered:
                self.emit(kind, self.AREA + 0x100)
            self.assert_all_executed(kind, entry)
        self.assert_all_executed(6, BATCH23C_HOOK) if 6 in self.covered else None
        if 6 not in self.covered:
            for hi in (0, 1, 2):
                ram = self.base.copy()
                self.record(ram, self.AREA + 0x100)
                ram.wr(self.AREA + 0x14C, 4, hi << 8)
                ram.prepared = True
                self.emit(6, self.AREA + 0x100, ram=ram)
            self.assert_all_executed(6, BATCH23C_HOOK)
        for kind, (entry, name, fs, dead) in BATCH23C_PARTICLES.items():
            tag = "p%d" % kind
            if tag not in self.covered:
                for _ in range(40):
                    self.pcase(kind)
            self.assert_all_executed(tag, entry)

    def test_zz_credits(self):
        """The credit of each row: the presets' straight-line length (each case runs it all); the hook two paths (24 and 28 instructions), row = mean rounded up;
        the particle handlers the mean of the sample (callees and delay slots included)."""
        import re
        with open(os.path.join(REPO, "mods", "plugins", "mmr_decomp.c")) as fh:
            src = fh.read()
        rows = {tag: int(c) for tag, c in re.findall(r"\{0x[0-9A-F]{8}u, \"(b23c_\w+)\", ov_\w+, NULL, (\d+)\}", src)}
        self.assertEqual(sorted(rows), sorted(BATCH23C_TAGS.values()))
        for kind in (17, 21, 25):
            counts = self.icount.get(kind) or [self.emit(kind, self.AREA + 0x100) and self.icount[kind][-1]]
            self.assertEqual(set(counts), {rows[BATCH23C_TAGS[kind]]}, kind)
            print("CREDIT %s %d" % (BATCH23C_TAGS[kind], rows[BATCH23C_TAGS[kind]]))
        counts = self.icount.get(6)
        if not counts:
            self.test_kind6_random()
            counts = self.icount[6]
        self.assertEqual(set(counts), {24, 28})
        self.assertEqual(rows[BATCH23C_TAGS[6]], (24 + 28 + 1) // 2)
        for kind in (9, 21, 28):
            counts = self.icount.get("p%d" % kind)
            if not counts or len(counts) < 300:
                for _ in range(300):
                    self.pcase(kind)
                counts = self.icount["p%d" % kind]
            mean = sum(counts) / len(counts)
            tag = BATCH23C_TAGS["p%d" % kind]
            print("CREDIT %s %d (mean of %d, min %d, max %d)" % (tag, int(mean + 0.5), len(counts), min(counts), max(counts)))
            self.assertLessEqual(min(counts), rows[tag])
            self.assertGreaterEqual(max(counts), rows[tag])
            if kind != 28:                                       # type 28 has two paths (life above 200: 17 instructions, below: 94): the row is the sample mean
                self.assertLessEqual(abs(rows[tag] - mean), max(2, mean // 50), tag)
            else:
                self.assertEqual((min(counts), max(counts)), (17, 94))


@unittest.skipUnless(test_disc.TRACK1 and os.path.exists(test_disc.TRACK1), "no disc")
class OverrideTable(unittest.TestCase):
    """The k_overrides table of mmr_decomp.c: unique addresses, none of the other mods' hooks, and every
    GAME.BIN guard equals the first four instruction words of the original on the disc."""

    def test_table(self):
        import re
        with open(os.path.join(REPO, "mods", "plugins", "mmr_decomp.c")) as fh:
            src = fh.read()
        guards = {m.group(1): tuple(int(x, 16) for x in re.findall(r"0x([0-9A-F]{8})u", m.group(2))) for m in
                  re.finditer(r"g_guard_(\w+)\[4\] = \{([^}]*)\}", src)}
        table = src[src.index("k_overrides[] = {"):]
        rows = re.findall(r"\{0x([0-9A-F]{8})u, \"(\w+)\", ov_\w+, (NULL|g_guard_\w+), (\d+)\}", table)
        self.assertGreater(len(rows), 60)
        addrs = [int(a, 16) for a, *_ in rows]
        self.assertEqual(len(addrs), len(set(addrs)))
        self.assertFalse(set(addrs) & {0x80042D5C, 0x80042C24, 0x800430E0, 0x80019CC0, 0x8002334C, 0x80038F3C})
        gb = game_bin()
        for addr, label, guard, credit in rows:
            addr = int(addr, 16)
            self.assertGreater(int(credit), 0, label)
            if addr >= 0x80084B40:
                self.assertNotEqual(guard, "NULL", label)
                i = (addr - 0x80084B40) // 4
                words = struct.unpack_from("<IIII", gb, 4 * i)
                self.assertEqual(guards[guard[len("g_guard_"):]], words, label)
            else:
                self.assertEqual(guard, "NULL", label)
