"""mmr_textures.py - every texture area that Micro Maniacs (PS1, PAL) draws, read from the disc. Python 3, standard library only.

The game loads its textures as tiles of 32 x 32 halfwords, and a texture often lies across several of them. The areas come from
what draws them: the sprites, ground sheets, models and circuits of each file (docs/agent/formats/). Contains no game data."""
import collections, os, re, struct, sys, zlib
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import mung, mm_model as mm, mmr_stills
Use = collections.namedtuple('Use', 'mode px py u0 v0 u1 v1 clut')   # u1, v1 inclusive
# textured mesh kinds: vertices, normals, colours
MESH = {2: (3, 1, 1), 18: (3, 1, 1), 3: (4, 1, 1), 19: (4, 1, 1), 6: (3, 1, 3), 22: (3, 3, 3), 7: (4, 1, 4), 23: (4, 4, 4)}

# The round shadow of the menu files (sprite record: 32 x 21 texels) is drawn 21 wide and 32 high, over the edge of its neighbours, and stays
# in video memory for the races. This is what the program reads.
LOOSE = Use(0, 960, 256, 0, 80, 20, 111, 257 * 64 + 960 // 16)
# An effect of the second vehicle: its sprite is 16 x 16 texels, but the game draws 64 x 32 from the same corner, over what lies beside it.
EFFECT = Use(0, 832, 0, 80, 48, 143, 79, 2 * 64 + 832 // 16)
# The objects of a circuit (chunk 1 of a .GT file) that carry pictures of their own: where their records {page, palette, u, v, width, height} are.
OBJECT_PICTURES = {3: range(36, 172, 8), 6: range(12, 76, 8), 14: (4,), 17: (4,), 32: (4, 12), 36: (4, 12), 44: (8,), 48: (12, 20), 53: (4,),
                   56: (4, 12), 57: (*range(4, 60, 8), 72), 58: (16, 24, 32, 44, 52), 60: (28,), 64: (4,), 67: (12, 20)}

class DiscError(Exception): pass

# --- files of the disc -------------------------------------------------------------------------------------------------------
class Disc:
    """the files of a CUE / BIN (2352 bytes a sector) or ISO (2048) image, or of a folder that holds them"""
    def __init__(self, path):
        self.files = {}; self.folder = path if os.path.isdir(path) else None
        if self.folder:
            for d, _, names in os.walk(path):
                for n in names: self.files[os.path.relpath(os.path.join(d, n), path).replace(os.sep, '/')] = None
            return
        if path.lower().endswith('.cue'):
            with open(path, encoding='utf-8', errors='replace') as f: m = re.search(r'FILE\s+"([^"]+)"', f.read())
            if not m: raise DiscError('no FILE line in ' + path)
            path = os.path.join(os.path.dirname(os.path.abspath(path)), m.group(1))
        self.path = path
        with open(path, 'rb') as f:
            head = f.read(12); self.size, self.skip = (2352, 24) if head == b'\0' + b'\xff' * 10 + b'\0' else (2048, 0)
            root = self.read(f, 16, 2048)
            if root[1:6] != b'CD001': raise DiscError(os.path.basename(path) + ' is not a CUE / BIN disc image')
            self.scan(f, *struct.unpack_from('<I4xI', root, 156 + 2), '', 0)
    def read(self, f, lba, size):
        out = []
        for k in range((size + 2047) // 2048): f.seek((lba + k) * self.size + self.skip); out.append(f.read(2048))
        return b''.join(out)[:size]
    def scan(self, f, lba, size, path, depth):
        buf = self.read(f, lba, size); p = 0
        while p < len(buf) and depth < 8:
            n = buf[p]
            if not n: p = (p // 2048 + 1) * 2048; continue
            at, length = struct.unpack_from('<I4xI', buf, p + 2); name = buf[p + 33:p + 33 + buf[p + 32]]
            if name not in (b'\0', b'\1'):
                name = path + name.decode('latin1').split(';')[0]
                if buf[p + 25] & 2: self.scan(f, at, length, name + '/', depth + 1)
                else: self.files[name] = (at, length)
            p += n
    def load(self, name):
        if self.folder:
            with open(os.path.join(self.folder, name), 'rb') as f: return f.read()
        with open(self.path, 'rb') as f: return self.read(f, *self.files[name])

# --- what a file draws -------------------------------------------------------------------------------------------------------
def use(uv, clut, tp):
    us = [u for u, v in uv]; vs = [v for u, v in uv]
    return Use((tp >> 7) & 3, (tp & 15) * 64, ((tp >> 4) & 1) * 256, min(us), min(vs), max(us), max(vs), clut)

def mesh_uses(d, q, end):
    while q + 4 <= end:
        kind, n = struct.unpack_from('<HH', d, q); q += 4; size = mm.MESH_DRAW_KINDS.get(kind, (0,))[0]
        if (kind, n) == (0xFFFF, 0xFFFF) or not size: return
        if kind in MESH:
            nv, nn, nc = MESH[kind]
            for r in range(q, q + n * size, size):
                uo = r + 8 * nv + 8 * nn + 4 * nc; uv = [(d[uo], d[uo + 1]), (d[uo + 4], d[uo + 5]), (d[r + 6], d[r + 7])]
                if nv == 4: uv.append((d[r + 14], d[r + 15]))
                yield use(uv, *struct.unpack_from('<H2xH', d, uo + 2))
        q += n * size

def model_uses(d, p):
    tab, index = struct.unpack_from('<II', d, p); n = sum(struct.unpack_from('<3H', d, p + 12)) + struct.unpack_from('<H', d, p + 0x28)[0]
    for i in range(n): yield from mesh_uses(d, p + struct.unpack_from('<I', d, p + tab + 8 * i)[0], p + index)

def sheet_uses(d, p, count):
    for _ in range(count):
        length, nx, ny = struct.unpack_from('<I100xI12xI', d, p)
        for q in range(p + 128, p + 128 + 12 * nx * ny, 12):
            u, v, clut, w, h, tp = struct.unpack_from('<BBHBBH', d, q + 4)
            if d[q + 3] & 4: yield use([(u, v), (min(255, u + w), min(255, v + h))], clut, tp & 0x1FF)
        p += length

def sprite_uses(d, p, count):
    for r in range(p, p + 28 * count, 28):
        clut, tp, u0, v0, u1, v1 = struct.unpack_from('<HH4B', d, r + 20)
        if u1 >= u0 and v1 >= v0: yield use([(u0, v0), (u1, v1)], clut, tp)

def object_uses(d, p, count):
    for _ in range(count):
        kind, size = struct.unpack_from('<HH', d, p)
        for q in OBJECT_PICTURES.get(kind, ()):
            tp, clut, u, v, w, h = struct.unpack_from('<HH4B', d, p + q)
            if w and h: yield use([(u, v), (min(255, u + w - 1), min(255, v + h - 1))], clut, tp)
        p += size

def box(u): return u.px + u.u0 // per_word(u.mode), u.py + u.v0, u.px + u.u1 // per_word(u.mode) + 1, u.py + u.v1 + 1

def join(uses, others):
    """the uses of another file that share an area with these. An upload drops every older one that it touches, so two areas that overlap
    can only stay together as one area, sent after both files (a picture of the list)."""
    got = set(); old = None
    while old != got:
        old = set(got); rects = regions(uses | got)
        got = {o for o in others if any(a[0] < b[2] and b[0] < a[2] and a[1] < b[3] and b[1] < a[3] for a in (box(o),) for b in rects)}
    return got

def entry_uses(name, d, stills=None, left=None):
    """what one block of a file draws. stills: collects (sprite record, colours) of the compressed pictures. left: counts the chunks
    that were not read, by file type and chunk type"""
    out = set(); slot = None
    for t, c, o, n in mung.data_chunks(d) if d else []:
        p = o + 12; skipped = False
        try:
            if t == -2:
                found = set(sprite_uses(d, p, c)); out.update(found); slot = next((u for u in found if u.mode == 2 and (u.u1, u.v1) == (127, 63)), None)
            elif t == 2 and name.endswith('.GC'):                # the 8 player colours lie under the palette that the model names
                for u in model_uses(d, p): out.update(u._replace(clut=u.clut + 64 * k) for k in range(9))
            elif t == 0 and name.endswith('.GT'): out.update(use(uv, clut, tp) for _, uv, clut, tp, _ in mm.track_polygons(d) if uv)
            elif t == 1 and name.endswith('.GT'): out.update(object_uses(d, p, c))
            elif t == 0 and name.endswith('VEHICLES.MNG'): out.update(model_uses(d, p))
            elif t == 10: out.update(sheet_uses(d, p, c))
            elif t == 12:
                for _ in range(c): out.update(model_uses(d, p + 4)); p += struct.unpack_from('<I', d, p)[0] + 4
            elif slot and mmr_stills.is_stills(d, p, o + n):
                if stills is not None: stills.extend((slot, s) for s in mmr_stills.stills(d, p, o + n))
            else: skipped = True
        except (struct.error, IndexError, ValueError, mm.InputError): skipped = True     # a layout we do not know draws nothing here
        if skipped and left is not None: left[name.rsplit('.', 1)[-1], t] += 1
    return out

# --- areas and pictures ------------------------------------------------------------------------------------------------------
def per_word(mode): return 4 >> mode if mode < 2 else 1

def entry_vram(m, i, under=None):
    """the 1024 x 512 halfwords of video memory with the tiles of entry i in place, over those of another file when it is given"""
    vram = bytearray(under or 1 << 20); block = m['blocks'][i][0]; at = sum(e[0] // 2048 for e in m['entries'][:i])
    for k in range(len(block) // 2048):
        x, y = m['tiles'][at + k] & 255, m['tiles'][at + k] >> 8
        for r in range(32): o = ((y * 32 + r) * 1024 + x * 32) * 2; vram[o:o + 64] = block[k * 2048 + r * 64:k * 2048 + r * 64 + 64]
    return vram

def words(vram, x, y, w, h): return b''.join(bytes(vram[((y + r) * 1024 + x) * 2:((y + r) * 1024 + x + w) * 2]) for r in range(h))

def regions(uses):
    """rectangles (x0, y0, x1, y1 in halfwords and rows) that never overlap: every use lies inside exactly one"""
    rects = sorted({box(u) for u in uses}); again = True
    while again:
        again = False; out = []
        for r in sorted(rects):
            for k, q in enumerate(out):
                if r[0] < q[2] and q[0] < r[2] and r[1] < q[3] and q[1] < r[3]:
                    out[k] = (min(q[0], r[0]), min(q[1], r[1]), max(q[2], r[2]), max(q[3], r[3])); again = True; break
            else: out.append(r)
        rects = out
    return rects

def texels(b, mode):
    if mode == 0: return bytes(n for v in b for n in (v & 15, v >> 4))
    return b if mode == 1 else struct.unpack('<%dH' % (len(b) // 2), b)

def collect(disc, tick=lambda name: None):
    """(jobs, scenes, pictures, left). A job is one area: crc, w, h, px, pals (the palette that covers most of it first). scenes: areas ->
    (name, moves). pictures: areas that come and go by themselves. left: the chunks without a texture, counted by (file type, chunk type)"""
    jobs, scenes, pictures, left = {}, {}, {}, collections.Counter()
    world = next((n for n in disc.files if n.endswith('/WORLD.MNG')), None)       # always loaded with the vehicles, whose drawings reach into it
    if world: m = mung.parse(disc.load(world), 'WORLD.MNG'); shared = entry_uses(world, m['blocks'][0][2], []); world = entry_vram(m, 0)
    for name in sorted(disc.files):
        if not name.endswith(('.GC', '.GT', '.MNG')) or '/BIN/' in name: continue
        short = name.split('/')[-1]; tick(short); vehicles = short == 'VEHICLES.MNG'
        try: m = mung.parse(disc.load(name), short)
        except (mung.InputError, struct.error): continue
        for i, block in enumerate(m['blocks']):
            stills = []; uses = entry_uses(name, block[2], stills, left)
            if not uses: continue
            if any((u.px, u.py, u.v0, u.clut) == (LOOSE.px, LOOSE.py, LOOSE.v0, LOOSE.clut) for u in uses): uses.add(LOOSE)
            if vehicles and i == 1: uses.add(EFFECT)
            joined = join(uses, shared) if vehicles and world else set(); uses |= joined
            vram = entry_vram(m, i, world if vehicles else None)
            for u, px in stills:
                b = struct.pack('<%dH' % len(px), *px); w = u.u1 + 1; h = len(px) // w; crc = zlib.crc32(b); pictures[u.px, u.py + u.v0, w, h, crc] = 1
                jobs.setdefault(crc, dict(crc=crc, mode=2, w=w, h=h, px=tuple(px), n=collections.Counter()))
            rects = regions(uses); data = {r: words(vram, r[0], r[1], r[2] - r[0], r[3] - r[1]) for r in rects}
            scenes.setdefault(tuple((r[0], r[1], r[2] - r[0], r[3] - r[1], zlib.crc32(data[r])) for r in sorted(rects)), ('%s.%d' % (short, i), int(short.endswith('.GC'))))
            for u in sorted(uses):
                x, y = u.px + u.u0 // per_word(u.mode), u.py + u.v0; r = next(r for r in rects if r[0] <= x < r[2] and r[1] <= y < r[3])
                crc = zlib.crc32(data[r]); j = jobs.get(crc)
                if u is LOOSE or u in joined: pictures[r[0], r[1], r[2] - r[0], r[3] - r[1], crc] = 1
                if not j: px = texels(data[r], u.mode); h = r[3] - r[1]; j = jobs[crc] = dict(crc=crc, mode=u.mode, w=len(px) // h, h=h, px=px, n=collections.Counter())
                if u.mode > 1 or j['mode'] != u.mode: continue
                cx, cy = (u.clut & 63) * 16, u.clut >> 6; p = words(vram, cx, cy, min(16 if u.mode == 0 else 256, 1024 - cx), 1)
                if len(p) >= 32: j['n'][struct.unpack('<%dH' % (len(p) // 2), p)] += (u.u1 - u.u0 + 1) * (u.v1 - u.v0 + 1)
    first = next((n for n in disc.files if n.endswith('/CODIES.TIM')), None)    # the first screen is no texture: the game sends it straight to
    if first:                                                                   # the display in one upload, and the engine replaces it there
        b = disc.load(first)
        if len(b) == 20 + 512 * 256 * 2 and struct.unpack_from('<II', b) == (0x10, 2):
            crc = zlib.crc32(b[20:])
            jobs.setdefault(crc, dict(crc=crc, mode=2, w=512, h=256, px=struct.unpack('<%dH' % (512 * 256), b[20:]), n=collections.Counter(), no_ai=True))
    for j in jobs.values(): j['pals'] = [p for p, _ in j.pop('n').most_common()]
    return sorted(jobs.values(), key=lambda j: -len(j['px'])), scenes, list(pictures), left

def write_areas(path, scenes, pictures=()):
    """the list that mods/plugins/mmr_hd_areas.c reads"""
    with open(path, 'w', newline='\n') as f:
        for areas, (name, moves) in scenes.items():
            f.write('scene %s %d\n' % (name[:23], moves)); f.writelines('%d %d %d %d %08x\n' % a for a in areas)
        f.writelines('picture %d %d %d %d %08x\n' % a for a in pictures)
