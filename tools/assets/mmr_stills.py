"""mmr_stills.py - the 41 circuit pictures of the track screen (128 x 64, compressed), decoded bit for bit as the PlayStation's picture decoder does.

They lie in one chunk of TRACKSEL.MNG and TOURNSEL.MNG (docs/agent/decomp/tracksel.md): a length word, then a bit stream of version 3 (Cr, Cb
and four Y blocks a macroblock, strips of 16 pixels from left to right). Contains no game data: the tables are those of MPEG-1 and of the decoder."""
import struct
ZIGZAG = [0,8,1,2,9,16,24,17,10,3,4,11,18,25,32,40,33,26,19,12,5,6,13,20,27,34,41,48,56,49,42,35,28,21,14,7,15,22,29,36,43,50,57,58,51,44,37,30,23,31,38,45,52,59,60,53,46,39,47,54,61,62,55,63]
QUANT = bytes.fromhex('0210101310131616161616161a181a1b1b1b1a1a1a1a1b1b1b1d1d1d2222221d1d1d1b1b1d1d2020222225262523232223262628282830302e2e38383a454553')
ROW = (0x5A82,)*8, (0x7D8A,0x6A6D,0x471C,0x18F8,-0x18F9,-0x471D,-0x6A6E,-0x7D8B), (0x7641,0x30FB,-0x30FC,-0x7642,-0x7642,-0x30FC,0x30FB,0x7641), (0x6A6D,-0x18F9,-0x7D8B,-0x471D,0x471C,0x7D8A,0x18F8,-0x6A6E), (0x5A82,-0x5A83,-0x5A83,0x5A82,0x5A82,-0x5A83,-0x5A83,0x5A82), (0x471C,-0x7D8B,0x18F8,0x6A6D,-0x6A6E,-0x18F9,0x7D8A,-0x471D), (0x30FB,-0x7642,0x7641,-0x30FC,-0x30FC,0x7641,-0x7642,0x30FB), (0x18F8,-0x471D,0x6A6D,-0x7D8B,0x7D8A,-0x6A6E,0x471C,-0x18F9)
SC = [[ROW[u][x] >> 3 for u in range(8)] for x in range(8)]
AC = {}                                                      # (length, code) -> (run, level), sign bit apart: table B-14 of MPEG-1
for s in ('11 0 1|011 1 1|0100 0 2|0101 2 1|00101 0 3|00111 3 1|00110 4 1|000110 1 2|000111 5 1|000101 6 1|000100 7 1|0000110 0 4|0000100 2 2|0000111 8 1|0000101 9 1|00100110 0 5|00100001 0 6|00100101 1 3|00100100 3 2|'
          '00100111 10 1|00100011 11 1|00100010 12 1|00100000 13 1|0000001010 0 7|0000001100 1 4|0000001011 2 3|0000001111 4 2|0000001001 5 2|0000001110 14 1|0000001101 15 1|0000001000 16 1|'
          '000000011101 0 8|000000011000 0 9|000000010011 0 10|000000010000 0 11|000000011011 1 5|000000010100 2 4|000000011100 3 3|000000010010 4 3|000000011110 6 2|000000010101 7 2|000000010001 8 2|000000011111 17 1|'
          '000000011010 18 1|000000011001 19 1|000000010111 20 1|000000010110 21 1|0000000011010 0 12|0000000011001 0 13|0000000011000 0 14|0000000010111 0 15|0000000010110 1 6|0000000010101 1 7|0000000010100 2 5|'
          '0000000010011 3 4|0000000010010 5 3|0000000010001 9 2|0000000010000 10 2|0000000011111 22 1|0000000011110 23 1|0000000011101 24 1|0000000011100 25 1|0000000011011 26 1|00000000011111 0 16|00000000011110 0 17|'
          '00000000011101 0 18|00000000011100 0 19|00000000011011 0 20|00000000011010 0 21|00000000011001 0 22|00000000011000 0 23|00000000010111 0 24|00000000010110 0 25|00000000010101 0 26|00000000010100 0 27|'
          '00000000010011 0 28|00000000010010 0 29|00000000010001 0 30|00000000010000 0 31|000000000011000 0 32|000000000010111 0 33|000000000010110 0 34|000000000010101 0 35|000000000010100 0 36|000000000010011 0 37|'
          '000000000010010 0 38|000000000010001 0 39|000000000010000 0 40|000000000011111 1 8|000000000011110 1 9|000000000011101 1 10|000000000011100 1 11|000000000011011 1 12|000000000011010 1 13|000000000011001 1 14|'
          '0000000000010011 1 15|0000000000010010 1 16|0000000000010001 1 17|0000000000010000 1 18|0000000000010100 6 3|0000000000011010 11 2|0000000000011001 12 2|0000000000011000 13 2|0000000000010111 14 2|'
          '0000000000010110 15 2|0000000000010101 16 2|0000000000011111 27 1|0000000000011110 28 1|0000000000011101 29 1|0000000000011100 30 1|0000000000011011 31 1').split('|'):
    c, r, l = s.split(); AC[c] = int(r), int(l)
DCY = {'100': 0, '00': 1, '01': 2, '101': 3, '110': 4, '1110': 5, '11110': 6, '111110': 7, '1111110': 8}
DCC = {'00': 0, '01': 1, '10': 2, '110': 3, '1110': 4, '11110': 5, '111110': 6, '1111110': 7, '11111110': 8}

def clip9(v):
    v = ((v + 256) & 511) - 256
    return -128 if v < -128 else 127 if v > 127 else v

def picture(data, width, height):
    """the width x height colours (15 bits) of one picture, row by row"""
    _, magic, q, version = struct.unpack_from('<4H', data)
    if magic != 0x3800 or version not in (2, 3): raise ValueError('not a still picture of the game')
    words = struct.unpack_from('<%dH' % ((len(data) - 8) // 2), data, 8); bits = ''.join(format(w, '016b') for w in words); p = 0
    def code(table):
        nonlocal p
        for n in range(2, 17):
            if bits[p:p + n] in table: v = table[bits[p:p + n]]; p += n; return v
        raise ValueError('unknown code at bit %d' % p)
    clamp = lambda v: max(-0x4000, min(0x3FFF, v)); last = [0, 0, 0]
    def block(kind):                                         # 0 Cr, 1 Cb, 2 Y
        nonlocal p
        b = [0] * 64
        if version == 3:
            n = code(DCY if kind == 2 else DCC); d = 0
            if n: d = int(bits[p:p + n], 2); d = d if bits[p] == '1' else d - (1 << n) + 1; p += n
            last[kind] += d * 4; dc = last[kind]
        else: dc = int(bits[p:p + 10], 2); p += 10; dc -= (dc & 512) << 1
        dc = ((dc + 512) & 1023) - 512; b[0] = clamp((dc * QUANT[0] << 4) + (8 if dc < 0 else -8 if dc else 0)); k = 0
        while True:
            if bits[p:p + 2] == '10': p += 2; break
            if bits[p:p + 6] == '000001': run = int(bits[p + 6:p + 12], 2); v = int(bits[p + 12:p + 22], 2); v -= (v & 512) << 1; p += 22
            else:
                run, v = code(AC); v = -v if bits[p] == '1' else v; p += 1
            k += run + 1
            if k > 63: raise ValueError('block too long')
            b[ZIGZAG[k]] = clamp(((v * q * QUANT[k] >> 3) << 4) + (8 if v < 0 else -8 if v else 0))
        t = [0] * 64
        for c in range(8):
            s = b[c * 8:c * 8 + 8]
            if any(s):
                for x in range(8): t[x * 8 + c] = sum(a * m for a, m in zip(s, SC[x])) + 0x4000 >> 15
        return [clip9(sum(a * m for a, m in zip(t[c * 8:c * 8 + 8], SC[x])) + 0x4000 >> 15) for c in range(8) for x in range(8)]
    out = [0] * (width * height)
    for mx in range(0, width, 16):                           # strips of 16, from the top down
        for my in range(0, height, 16):
            cr, cb = block(0), block(1); ys = [block(2) for _ in range(4)]
            for y in range(16):
                for x in range(16):
                    l = ys[(y >> 3) * 2 + (x >> 3)][(y & 7) * 8 + (x & 7)]; r, b = cr[(y >> 1) * 8 + (x >> 1)], cb[(y >> 1) * 8 + (x >> 1)]
                    c = clip9(l + (359 * r + 128 >> 8)), clip9(l + ((-88 * b & ~31) + (-183 * r & ~7) + 128 >> 8)), clip9(l + (454 * b + 128 >> 8))
                    c = [min(31, (v ^ 128 if v >= 0 else v + 128) + 4 >> 3) for v in c]; out[(my + y) * width + mx + x] = c[0] | c[1] << 5 | c[2] << 10
    return out

def is_stills(d, p, end):
    """true when the chunk body at p is a list of such pictures"""
    return p + 12 <= end and struct.unpack_from('<H', d, p + 6)[0] == 0x3800 and struct.unpack_from('<H', d, p + 10)[0] == 3

def stills(d, p, end, width=128, height=64):
    while p + 4 <= end:
        n = struct.unpack_from('<I', d, p)[0]; yield picture(d[p + 4:p + 4 + n], width, height); p += 4 + n
