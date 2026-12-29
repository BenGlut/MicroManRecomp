#!/usr/bin/env python3
"""selftest_hdpack.py: run mmr_hdpack.py on made-up game files (no game data) the way the command line and the launcher do, and check the
packs. With --ai it also downloads Real-ESRGAN and runs pass 2; a computer without a usable graphics card must fall back to pass 1."""
import os, random, re, struct, subprocess, sys, tempfile, time, zlib
here = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, here); sys.dont_write_bytecode = True
import mmr_hdpack as tool, mmr_textures as textures
TOOL = os.path.join(here, 'mmr_hdpack.py'); FILES = 40; ALL = FILES + 3     # the made-up files, and three pictures of the track screen

cpp = os.path.join(here, '..', '..', 'mods', 'plugins', 'mmr_hd_textures.cpp')                       # the launcher's copy of the version
if os.path.isfile(cpp):
    v = int(re.search(r'kToolVersion = (\d+)', open(cpp, encoding='utf-8').read()).group(1))
    assert v == tool.VERSION, 'kToolVersion (%d) and VERSION (%d) differ: the launcher would make the pack at every start' % (v, tool.VERSION)

# A graphics card that returns noise or stripes: the picture must be refused, a good one kept.
rnd = random.Random(1); pad = 2 * tool.PAD; sw = sh = 32 + 2 * pad
small = bytes(v for y in range(sh) for x in range(sw) for v in (60 + x * 2, 90 + y, 200 - x))
good = [bytearray(small[(y // 2 * sw + x // 2) * 3 + k] for y in range(sh * 2) for x in range(sw * 2)) for k in range(3)]
def spoil(value, rows):
    bad = [bytearray(p) for p in good]
    for y in range(2 * pad, 2 * pad + rows):
        for x in range(2 * pad, 2 * (sw - pad)):
            for k in range(3): bad[k][y * sw * 2 + x] = value(y)
    return bad
look = lambda planes: tool.damaged(planes, sw * 2, (sw, sh, 3, small))
assert not look(good), 'a good picture is refused'
assert look(spoil(lambda y: rnd.randrange(256), 32)), 'noise is not seen'
assert look(spoil(lambda y: 255 - 85 * (y % 4), 24)), 'stripes are not seen'

# The rounded outline may grow over an empty texel, but not beside a see-through colour (bit 15): the game would draw a solid dark dot there.
def grown(colour, n=12):
    col = [colour if (x - 5.5) ** 2 + (y - 5.5) ** 2 < 20 else 0 for y in range(n) for x in range(n)]; big = tool.outline(col, n, n)
    return sum(v and not col[i // (n * 4) // 4 * n + i % (n * 4) // 4] for i, v in enumerate(big)), sum(big)
assert grown(0x1234)[0], 'the outline of a solid drawing is not rounded'
assert grown(0x9234)[0] == 0 and grown(0x9234)[1], 'the outline of a see-through drawing grows'

# A drawing that was smoothed on black gets black back; one with a plain edge gets the nearest colour.
def disc(edge, n=24, colour=0x7FFF):
    far = lambda x, y: ((x - 11.5) ** 2 + (y - 11.5) ** 2) ** .5
    return [colour if far(x, y) < 8 else edge if far(x, y) < 9 else 0 for y in range(n) for x in range(n)]
assert tool.fill(disc(0x3DEF), 24, 24)[0] == 0x8000, 'the black background is not found'
assert tool.fill(disc(0x7FFF), 24, 24)[0] in (0, 0x7FFF), 'a plain edge must keep the nearest colour'

# A made-up MUNG file: one tile of 32 x 32 halfwords, with a sprite of 64 x 48 texels at 4 bits and its palette on row 63 of the page.
# Small grey print keeps pass 1; a picture that is coloured, tall or without a see-through colour gets pass 2.
word = lambda h=8, pal=(0, 0x7FFF, 0x294A), px=(0, 1, 2): {'w': 16, 'h': h, 'px': list(px), 'pals': [list(pal)]}
assert tool.small_print(word()), 'grey letters are not seen'
assert not tool.small_print(word(pal=(0, 0x7FFF, 0x001F))), 'a coloured picture is taken for print'
assert not tool.small_print(word(h=24)) and not tool.small_print(word(px=(1, 2))) and not tool.small_print(word(pal=(0, 0x294A, 0x1084)))
def mung_file(k):
    tile = bytearray((x * 7 + y * 3 + k * 5 + (x * y * k >> 4)) & 255 for y in range(32) for x in range(64)); other = bytearray(tile[::-1])
    other[31 * 64:31 * 64 + 32] = struct.pack('<16H', 0, *((n * 2114 + k) & 0x7FFF or 1 for n in range(1, 16)))
    sprite = struct.pack('<I8h2H4B', 0, 0, 0, 64, 48, 0, 63, 16, 512, 63 << 6, 0, 0, 0, 63, 47)
    data = struct.pack('<iII', -2, 1, 12 + len(sprite)) + sprite + struct.pack('<i', -1); block = bytes(tile + other)
    return textures.mung.build([1, 0], [[block, b'', data]], [0, 1 << 8]), block[:64 * 48]
# The objects of a circuit: two pictures of a type 32 object, none of the unknown type 13 between them. And a file laid over another one.
objects = struct.pack('<2H2H4B2H4B4x', 32, 24, 24, 0x2760, 128, 0, 64, 64, 24, 0x2720, 128, 64, 64, 64) + struct.pack('<2H8x', 13, 12) + struct.pack('<2H2H4B', 53, 12, 12, 0x2760, 192, 128, 64, 64)
got = textures.entry_uses('X.GT', struct.pack('<iII', 1, 3, 12 + len(objects)) + objects + struct.pack('<i', -1))
want = {textures.Use(0, 512, 256, 128, 0, 191, 63, 0x2760), textures.Use(0, 512, 256, 128, 64, 191, 127, 0x2720), textures.Use(0, 768, 0, 192, 128, 255, 191, 0x2760)}
assert got == want, 'the pictures of the circuit objects are not found: %r' % got
file = textures.mung.parse(mung_file(1)[0], 'T.MNG'); over = textures.entry_vram(file, 0, b'\7' * (1 << 20)); alone = textures.entry_vram(file, 0)
assert textures.words(over, 0, 0, 32, 32) == textures.words(alone, 0, 0, 32, 32) and textures.words(over, 32, 0, 1, 1) == b'\7\7', 'a file laid over another one'

# A made-up track screen: two compressed pictures of 128 x 64 in one flat colour each, and the 16 bit sprite they are drawn with.
def still(level):                                       # level * 4 * 2 (first quantizer) / 8 = level above mid grey (128), then 5 bits
    bits = ''
    for mb in range(32):
        bits += '0010' * 2                                                                           # Cr, Cb: no change, end of block
        for y in range(4): bits += ('1110' + format(level, '05b') if mb + y == 0 else '100') + '10'  # Y: the first block sets the level
    bits += '0' * (-len(bits) % 32); return struct.pack('<4H', 0, 0x3800, 1, 3) + b''.join(struct.pack('<H', int(bits[i:i + 16], 2)) for i in range(0, len(bits), 16))
def stills_file():
    sprite = struct.pack('<I8h2H4B', 0, 512, 0, 128, 64, 0, 0, 0, 2, 0, 0x108, 0, 0, 127, 63); body = b''.join(struct.pack('<I', len(s)) + s for s in (still(20), still(31)))
    data = struct.pack('<iII', -2, 1, 12 + len(sprite)) + sprite + struct.pack('<iII', 2, 1, 12 + len(body)) + body + struct.pack('<iII', 7, 1, 16) + bytes(4) + struct.pack('<i', -1)
    return textures.mung.build([1, 0], [[bytes(range(256)) * 16, b'', data]], [16, 16 | 1 << 8])
def picture(vram): return b''.join(vram[r * 64:r * 64 + 32] for r in range(48))                      # 64 texels = 16 halfwords of every row

def launcher(source, out):
    """as the launcher starts it: stdin stays open until the player cancels (a Windows stall was hidden by a closed one)"""
    return subprocess.Popen([sys.executable, '-I', '-B', TOOL, source, '--out', out, '--jobs', '2', '--launcher'], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
def pictures(out):
    d = os.path.join(out, tool.IMAGES); return {n: open(os.path.join(d, n), 'rb').read() for n in os.listdir(d)}

with tempfile.TemporaryDirectory() as t:
    disc_files = os.path.join(t, 'disc'); os.makedirs(os.path.join(disc_files, 'MANIACS', 'MISC')); want = set()
    for k in range(FILES):
        raw, vram = mung_file(k); want.add(zlib.crc32(picture(vram)))
        open(os.path.join(disc_files, 'MANIACS', 'MISC', 'T%02d.MNG' % k), 'wb').write(raw)
    open(os.path.join(disc_files, 'MANIACS', 'MISC', 'TRACK.MNG'), 'wb').write(stills_file())
    _, _, flat, left = textures.collect(textures.Disc(disc_files)); assert left == {('MNG', 7): 1}, 'a chunk that is not read must be counted: %r' % left
    flat = [a[4] for a in flat]; assert flat == [zlib.crc32(struct.pack('<H', v * 0x421) * 8192) for v in (19, 20)], 'the compressed pictures are wrong'
    out = os.path.join(t, 'pack')
    subprocess.run([sys.executable, TOOL, disc_files, '--out', out, '--jobs', '2'] + sys.argv[1:], check=True)
    made = pictures(out); assert {'%08x-index.png' % c for c in want} | {'%08x-00000000.png' % c for c in flat} <= set(made), 'a picture is missing'
    size = struct.unpack('>II', made['%08x-index.png' % min(want)][16:24]); assert size == (256, 192), 'the pictures are not 4 times larger: %r' % (size,)
    text = open(os.path.join(out, 'areas.txt')).read(); assert text.count('scene ') == FILES + 1 and all('picture 512 0 128 64 %08x\n' % c in text for c in flat) and all('0 0 16 48 %08x' % c in text for c in want), 'areas.txt is not complete'
    assert tool.info(out) == (tool.VERSION, 2 if any(not n.endswith(('index.png', '00000000.png')) for n in made) else 1) and tool.untouched(out)
    status = open(os.path.join(out, 'status.txt')).read().strip(); print(status)
    if '--ai' in sys.argv: assert 'pass 2 (AI)' in status or 'Real-ESRGAN failed' in status, 'Real-ESRGAN was not downloaded'

    p = launcher(disc_files, os.path.join(t, 'pack-2')); t0 = time.time(); last = b''
    timer = __import__('threading').Timer(60, p.kill); timer.start()
    for last in p.stdout: pass
    assert p.wait() == 0 and last.startswith(b'@1.000 '), 'the launcher run did not finish: %r' % last
    timer.cancel(); plain = pictures(os.path.join(t, 'pack-2')); assert all(made[n] == b for n, b in plain.items() if 'index' in n) and len(plain) == ALL, 'launcher and command line differ'
    print('as the launcher: %d pictures in %.1f s' % (len(plain), time.time() - t0))

    third = os.path.join(t, 'pack-3'); p = launcher(disc_files, third)
    for line in p.stdout:
        if b'Pass 1' in line: break
    t0 = time.time(); p.stdin.close(); assert p.wait(20) != 0 and not os.listdir(third), 'a cancel leaves files: %r' % os.listdir(third)
    print('cancel: %.1f s, nothing left' % (time.time() - t0))

    # A pack of an older version is completed: its pictures stay, also a changed one, and the missing ones are added.
    second = os.path.join(t, 'pack-2'); ini = os.path.join(second, 'Hashes.ini'); text = open(ini).read(); open(ini, 'w').write(text.replace('version=%d' % tool.VERSION, 'version=1'))
    images = os.path.join(second, tool.IMAGES); [os.remove(os.path.join(images, '%08x-00000000.png' % c)) for c in flat]; mark = os.path.join(images, '%08x-index.png' % min(want))
    stamp = os.stat(mark).st_mtime; open(mark, 'ab').write(b'kept'); os.utime(mark, (stamp, stamp))
    p = launcher(disc_files, second); text = p.stdout.read(); assert p.wait() == 0 and b'Completing the pack: 2 of %d ' % ALL in text, text[-300:]
    after = pictures(second); assert after.pop(os.path.basename(mark)).endswith(b'kept') and all(plain[n] == b for n, b in after.items()) and len(after) == ALL - 1, 'the pack was not completed'
    assert tool.info(second) == (tool.VERSION, 1); print('an older pack: 2 pictures added, %d kept' % (ALL - 2))

    theirs = os.path.join(t, 'theirs'); os.makedirs(os.path.join(theirs, tool.IMAGES)); mine = os.path.join(theirs, tool.IMAGES, 'mine.png'); open(mine, 'wb').write(b'x')
    r = subprocess.run([sys.executable, TOOL, disc_files, '--out', theirs, '--jobs', '2'], capture_output=True)
    assert r.returncode and os.listdir(os.path.dirname(mine)) == ['mine.png'], 'the pack of the player was touched'
    name = next(iter(plain)); changed = os.path.join(out, tool.IMAGES, name); open(changed, 'ab').write(b'mine'); os.utime(changed, (time.time() + 60,) * 2)
    subprocess.run([sys.executable, TOOL, disc_files, '--out', out, '--jobs', '2'], check=True, stdout=subprocess.DEVNULL)
    kept = [d for d in os.listdir(out) if d.startswith('your-pictures-')]
    assert len(kept) == 1 and open(os.path.join(out, kept[0], name), 'rb').read().endswith(b'mine'), 'the changed picture was not kept aside'
# Two files whose areas overlap: an upload drops the older ones it touches, so what overlaps, also through a third area, is one area.
from mmr_textures import Use, join, regions
mine = {Use(0, 832, 0, 80, 48, 143, 79, 0)}; near = [Use(0, 832, 0, 64, 64, 127, 127, 0), Use(0, 832, 0, 100, 120, 200, 140, 0)]; far = Use(0, 832, 0, 0, 200, 9, 209, 0)
assert join(mine, {*near, far}) == set(near) and len(regions(mine | set(near))) == 1 and not join(mine, {far}), 'overlapping areas are not joined'
print('mmr_hdpack self test: OK')
