#!/usr/bin/env python3
"""Reforged sandbox: build a test mod that replaces one game file with an edited copy.

The file is read from the player's own disc image, edited, and written into a local mod
package (<build>/mods/installed/<id>/<version>/) as a disc overlay: the runtime serves the
edited bytes when the game reads that file; the disc image itself is never changed.
Nothing derived from the disc belongs in git: the package lives in the build folder only.

  make_mod.py --track1 "disc/... (Track 1).bin" --file /MANIACS/DATA/FE.MNG --edit vram-swap-rb
  make_mod.py ... --file /MANIACS/DATA/RUN.GC --edit model-scale --part 0 --factor 1.8
  make_mod.py ... --file /MANIACS/TRACK/BARBEQUE.GT --edit vram-swap-rb

Edits (all keep the file size, so the overlay covers the same sectors):
  vram-swap-rb   swap the red and blue channels of every VRAM halfword of every entry
                 (direct-colour images and palettes change colour; indexed images change
                 their indices too, so they look scrambled: a visible test, not a mod)
  clut-swap-rb   swap red and blue only in the 16-colour palettes the character models use
                 (a clean recolour of every character in the file)
  model-scale    scale the vertices of one model part (--part, high detail set) of every
                 character model in the file around the part's centre (--factor)
  block-move     move whole circuit objects (chunk 0 blocks, --block, repeatable) by
                 --dx --dy --dz (z up is negative): their polygons, frame, box and
                 collision-volume boxes move; the grids are local to the block and follow
  camera-zones   race camera of a circuit: chunk 5 records {s16 a, s16 b, u16 yaw, u16 0},
                 one per camera zone painted on the floor grid (cell byte 4); --factor
                 scales (a, b), i.e. the camera distance, --turn adds to the yaw (4096 = turn)
  box-add        add a new object to a circuit: a coloured box (--at X Y, --size W D H,
                 resting on the floor found under it), built as a new chunk 0 block (one
                 grid cell, double-sided coloured quads, a one-cell floor copied from the
                 floor below, a collision volume over its top unless --no-collision).
                 Must fit in the data block's sector padding.
  race-tuning    a circuit's race settings: chunk 18, 44 s32 stored in disc units and
                 converted at load (0x80029910, type table 0x80065414). --set NAME=VALUE
                 (repeatable, game units): speed (base top speed, 2240 on GREENHOU),
                 accel (acceleration and turn rate, 91), ai (AI speed factor, 4096 = 1.0,
                 3112 on GREENHOU), or a field index 0-43. Effects: decomp/racer-physics.md
  mung-identity  unpack + repack only (proves an unchanged rebuild boots)

--grow lets an edited file get bigger: it is written at the end of the data track (over the
last files there and the free tail), those files go into its old slot, and the directory
records (LBA, size) are patched. The game finds files through the ISO directory, so this
works (proven with GREENHOU.GT +16 sectors). The game's heap then has about 100 KB to spare
during a race: keep circuit growth well below that.

Standard library only.
"""
import argparse
import hashlib
import os
import shutil
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import mung  # noqa: E402
import mm_model  # noqa: E402

RAW, USER, OFS = 2352, 2048, 24


class Disc:
    """ISO 9660 reader over a MODE2/2352 data track."""

    def __init__(self, path):
        self.fh = open(path, "rb")

    def __del__(self):
        self.fh.close()

    def sector(self, lba):
        self.fh.seek(lba * RAW + OFS)
        return self.fh.read(USER)

    def read(self, lba, size):
        out = bytearray()
        for i in range((size + USER - 1) // USER):
            out += self.sector(lba + i)
        return bytes(out[:size])

    def entries(self):
        """Every file with its directory record: (path, lba, size, record offset in user data)."""
        pvd = self.sector(16)
        stack = [("", struct.unpack_from("<I", pvd, 158)[0], struct.unpack_from("<I", pvd, 166)[0])]
        while stack:
            path, lba, size = stack.pop()
            data = self.read(lba, size)
            i = 0
            while i < len(data):
                ln = data[i]
                if ln == 0:
                    i = (i // USER + 1) * USER
                    continue
                elba, esize = struct.unpack_from("<I", data, i + 2)[0], struct.unpack_from("<I", data, i + 10)[0]
                flags, nl = data[i + 25], data[i + 32]
                name = data[i + 33:i + 33 + nl].decode("ascii", "replace").split(";")[0]
                at = lba * USER + i
                i += ln
                if name in ("\x00", "\x01"):
                    continue
                if flags & 2:
                    stack.append((path + "/" + name, elba, esize))
                else:
                    yield path + "/" + name, elba, esize, at

    def sectors(self):
        import os as _os
        return _os.path.getsize(self.fh.name) // RAW

    def files(self):
        """Every file on the disc: (path, lba, size)."""
        pvd = self.sector(16)
        stack = [("", struct.unpack_from("<I", pvd, 158)[0], struct.unpack_from("<I", pvd, 166)[0])]
        while stack:
            path, lba, size = stack.pop()
            data = self.read(lba, size)
            i = 0
            while i < len(data):
                ln = data[i]
                if ln == 0:
                    i = (i // USER + 1) * USER
                    continue
                elba, esize = struct.unpack_from("<I", data, i + 2)[0], struct.unpack_from("<I", data, i + 10)[0]
                flags, nl = data[i + 25], data[i + 32]
                name = data[i + 33:i + 33 + nl].decode("ascii", "replace").split(";")[0]
                i += ln
                if name in ("\x00", "\x01"):
                    continue
                if flags & 2:
                    stack.append((path + "/" + name, elba, esize))
                else:
                    yield path + "/" + name, elba, esize

    def find(self, wanted):
        for path, lba, size in self.files():
            if path.upper() == wanted.upper():
                return lba, size
        raise SystemExit("%s not found on the disc" % wanted)


def is_circuit(data):
    """True when the data block holds circuit geometry (a readable chunk 0 block chain)."""
    if not any(c[0] == 0 for c in mung.data_chunks(data)):
        return False
    try:
        return bool(mm_model.track_blocks(data))
    except (mm_model.InputError, struct.error):
        return False


def swap_rb(block):
    out = bytearray(block)
    for i in range(0, len(out) - 1, 2):
        v = out[i] | out[i + 1] << 8
        r, g, b, s = v & 31, (v >> 5) & 31, (v >> 10) & 31, v & 0x8000
        v = s | r << 10 | g << 5 | b
        out[i], out[i + 1] = v & 255, v >> 8
    return bytes(out)


def model_cluts(data):
    """Every CLUT id used by the character models (chunk 2) of one data block."""
    cluts = set()
    if is_circuit(data):                                        # a circuit (.GT): its polygons
        cluts.update(t[2] for t in mm_model.track_polygons(data) if t[2] is not None)
    for t, cnt, off, ln in mung.data_chunks(data):
        if t != 2:
            continue
        P = off + 12
        try:
            parts, _ = mm_model.part_table(data, P)
            for o, pid, e in parts:
                prims, _ = mm_model.primitives(data, P + o, P + e)
                cluts.update(p[2] for p in prims)
        except Exception:  # noqa: BLE001 - not a character model chunk
            continue
    return cluts


def recolour_cluts(vram, tiles, cluts):
    """Swap red and blue in the 16-entry palettes the models use (colour 0 = transparent kept).
    Tile t holds VRAM x = (t & 0xFF) * 32, y = (t >> 8) * 32, 32x32 halfwords row by row."""
    out = bytearray(vram)
    where = {t: i for i, t in enumerate(tiles)}
    done = 0
    for c in cluts:
        x, y = (c & 0x3F) * 16, c >> 6
        t = (y // 32) << 8 | (x // 32)
        if t not in where:
            continue
        base = where[t] * 2048 + ((y % 32) * 32 + x % 32) * 2
        old = bytes(out[base:base + 32])
        new = old[:2] + swap_rb(old[2:])
        out[base:base + 32] = new
        changed[old] = new
        done += 1
    return bytes(out), done


changed = {}  # original palette bytes -> recoloured, to patch the copies kept in data blocks


def patch_palette_copies(data):
    """The game rewrites character palettes at race time (player colours) from copies kept in
    the data block; recolour those copies the same way."""
    out, hits = bytearray(data), 0
    for old, new in changed.items():
        i = out.find(old)
        while i >= 0:
            out[i:i + 32] = new
            hits += 1
            i = out.find(old, i + 32)
    return bytes(out), hits


def scale_part(data, part, factor):
    """Scale one high-detail part of the model chunk (type 2) in a data block, in place."""
    out = bytearray(data)
    hit = 0
    for t, cnt, off, ln in mung.data_chunks(data):
        if t != 2:
            continue
        P = off + 12
        try:
            parts, _ = mm_model.part_table(data, P)
        except Exception:  # noqa: BLE001 - not a character model chunk
            continue
        if part >= len(parts):
            continue
        q, end, verts = P + parts[part][0], P + parts[part][2], []
        while q < end:
            kind, n = struct.unpack_from("<HH", data, q)
            q += 4
            if (kind, n) == (0xFFFF, 0xFFFF) or kind not in mm_model.KINDS:
                break
            size = mm_model.KINDS[kind][0]
            for k in range(n):
                verts += [q + k * size + 8 * i for i in range(3)]
            q += n * size
        if not verts:
            continue
        pts = [struct.unpack_from("<hhh", data, a) for a in verts]
        cx, cy, cz = (sum(p[k] for p in pts) / len(pts) for k in range(3))
        for a, (x, y, z) in zip(verts, pts):
            nx, ny, nz = (max(-32768, min(32767, int(round(c + (v - c) * factor))))
                          for v, c in ((x, cx), (y, cy), (z, cz)))
            struct.pack_into("<hhh", out, a, nx, ny, nz)
        hit += 1
    return bytes(out), hit


def move_blocks(data, wanted, d):
    """Translate chunk 0 blocks of one data block by d = (dx, dy, dz), in place."""
    out = bytearray(data)
    moved = 0

    def shift3(at, fmt="<3h"):
        v = struct.unpack_from(fmt, out, at)
        n = [a + b for a, b in zip(v, d)]
        if fmt == "<3h" and not all(-32768 <= x <= 32767 for x in n):
            raise SystemExit("moved coordinate out of range at %d" % at)
        struct.pack_into(fmt, out, at, *n)

    for b in mm_model.track_blocks(data):
        if b["index"] not in wanted:
            continue
        q = b["offset"]
        for _, recs in mm_model.grid_lists(data, b):
            for kind, r in recs:
                for i in range(mm_model.TRACK_KINDS[kind][1]):
                    shift3(r + 8 * i)
        shift3(q + 0x30, "<3i")                                   # local -> world position
        m, t = b["inverse"], b["inverse_position"]                # world -> local: t -= M.d
        struct.pack_into("<3i", out, q + 0x50, *[t[i] - (m[3 * i] * d[0] + m[3 * i + 1] * d[1] + m[3 * i + 2] * d[2]) // 4096
                                                  for i in range(3)])
        for k in range(8):
            shift3(q + 0x5C + 8 * k)
        if b["volumes"]:
            for k in range(b["volume_count"]):
                r = b["volumes"] + struct.unpack_from("<I", data, b["volumes"] + 4 * k)[0]
                shift3(r)
                shift3(r + 8)
        moved += 1
    return bytes(out), moved


def camera_zones(data, factor, turn):
    out, n = bytearray(data), 0
    for t, cnt, off, ln in mung.data_chunks(data):
        if t != 5:
            continue
        for i in range(cnt):
            q = off + 12 + 8 * i
            a, b, yaw, pad = struct.unpack_from("<hhHH", out, q)
            a, b = (max(-32768, min(32767, int(round(v * factor)))) for v in (a, b))
            struct.pack_into("<hhHH", out, q, a, b, (yaw + turn) & 0xFFFF, pad)
            n += 1
    return bytes(out), n


# chunk 18 (race settings): conversion applied by the game at load, per field (0x80065414)
TUNING_TYPES = [1, 1, 0, 1, 2, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 4, 0, 0, 0, 2, 0,
                2, 0, 3, 0, 3, 3, 0, 0, 3, 0, 3, 0, 0, 0, 0, 0, 0, 0, 4, 4]
TUNING_NAMES = {"speed": 1, "accel": 4, "ai": 35}


def tuning_to_game(v, kind):
    if kind == 1:
        return (v << 5) >> 12
    if kind == 2:
        return int(v / 360)
    if kind == 3:
        return (v * 1000) >> 12
    if kind == 4:
        return v >> 12
    return v


def tuning_to_disc(v, kind):
    disc = {1: v * 128, 2: v * 360, 3: -(-v * 4096 // 1000), 4: v << 12}.get(kind, v)
    assert tuning_to_game(disc, kind) == v, (v, kind)
    return disc


def race_tuning(data, sets):
    """sets: {field index: value in game units}. Returns (data, [(index, old, new)])."""
    out, changes = bytearray(data), []
    for t, cnt, off, ln in mung.data_chunks(data):
        if t != 18 or cnt != 44:
            continue
        for i, v in sorted(sets.items()):
            q = off + 12 + 4 * i
            old = tuning_to_game(struct.unpack_from("<i", out, q)[0], TUNING_TYPES[i])
            struct.pack_into("<i", out, q, tuning_to_disc(v, TUNING_TYPES[i]))
            changes.append((i, old, v))
    return bytes(out), changes


def floor_below(data, x, y, z):
    """The game's floor lookup (0x800278AC): the highest floor block whose local z <= 0 at
    the point, then its cell. Returns (block, cell bytes) or (None, None)."""
    best, cell, bz = None, None, -1 << 30
    for b in mm_model.track_blocks(data):
        if not (b["is_floor"] and b["floor_table"]):
            continue
        m, t, o = b["inverse"], b["inverse_position"], b["floor_offset"]
        lx, ly, lz = ((m[3 * i] * x + m[3 * i + 1] * y + m[3 * i + 2] * z) // 4096 + t[i] + o[i] for i in range(3))
        (sx, sy), (nx, ny) = b["floor_cell"], b["floor_dims"]
        if lx < 0 or ly < 0 or lz > 0 or lx >= sx * nx or ly >= sy * ny or lz <= bz:
            continue
        k = (ly // sy) * nx + lx // sx
        best, bz, cell = b, lz, data[b["floor_table"] + 8 * k:b["floor_table"] + 8 * k + 8]
    return best, cell


def surface_z(data, x, y):
    """Height of the highest visible polygon under (x, y) (z up is negative)."""
    top = None
    for kind, r in mm_model.track_records(data):
        v = [struct.unpack_from("<3h", data, r + 8 * i) for i in range(mm_model.TRACK_KINDS[kind][1])]
        xs, ys = [p[0] for p in v], [p[1] for p in v]
        if min(xs) <= x <= max(xs) and min(ys) <= y <= max(ys) and max(xs) - min(xs) > 0:
            z = sum(p[2] for p in v) / len(v)
            if top is None or z < top:
                top = z
    return int(round(top)) if top is not None else 0


def quad(p0, p1, p2, p3, rgb, normal):
    """A coloured Gouraud quad record (kind 20, 52 bytes): 4 vertices whose pads hold the 4th
    colour, normal, 3 colours (the first with GPU code 0x38)."""
    r, g, b = rgb
    pads = [(r, g), (b, 0), (146, 1), (192, 192)]            # pads 2-3 copied from the game's quads
    out = b"".join(struct.pack("<hhhBB", *p, *pd) for p, pd in zip((p0, p1, p2, p3), pads))
    out += struct.pack("<hhhH", *normal, 0)
    return out + bytes((r, g, b, 0x38, r, g, b, 0, r, g, b, 0))


def edge_volume(bmin, bmax, poly, quad_poly=True):
    """A type 1 collision volume (record + its tree-1 BSP) for one convex region: the region
    of polygon `poly` (word offset from the block's first polygon list, see mm_model notes),
    whose vertices run counter-clockwise seen from above (x right, y up). One node per edge:
    outside (front) = empty leaf, inside (back) = next edge; the last edge's inside leaf is
    the polygon itself, as in the game's own volumes."""
    q = 0x40 if quad_poly else 0
    edges = 4 if quad_poly else 3
    nodes = b""
    for e in range(edges):
        last = e == edges - 1
        flags = q | e | 4 | ((8 | 0x20) if last else 0)
        nodes += struct.pack("<HHHH", poly, flags, 0xFFFF, poly if last else e + 1)
    rec = bytearray(0x44)
    struct.pack_into("<3hBB3hh", rec, 0, *bmin, 1, 0, *bmax, 0)
    struct.pack_into("<9hH3i", rec, 0x10, 4096, 0, 0, 0, 4096, 0, 0, 0, -4096, 0xCDCD, 0, 0, 0)
    struct.pack_into("<5I", rec, 0x30, edges, 0, 0xF000, 0x44, 0)       # as in the game's records
    return bytes(rec) + nodes


def scatter_spots(data, centre, n, size, pitch=None, clear=450):
    """n box corners on a square grid spiralling out from `centre`, each with a floor under its
    middle and at least `clear` units from the racing line."""
    w, d = size[0], size[1]
    pitch = pitch or max(w, d) + 150
    line = [(p["x"], p["y"]) for p in mm_model.racing_line(data)]
    segs = list(zip(line, line[1:] + line[:1]))

    def far(x, y):
        for (ax, ay), (bx, by) in segs:
            vx, vy = bx - ax, by - ay
            t = max(0.0, min(1.0, ((x - ax) * vx + (y - ay) * vy) / float(vx * vx + vy * vy or 1)))
            if (ax + t * vx - x) ** 2 + (ay + t * vy - y) ** 2 < clear * clear:
                return False
        return True
    out, ring = [], 0
    while len(out) < n and ring < 60:
        cells = [(i, j) for i in range(-ring, ring + 1) for j in range(-ring, ring + 1)
                 if max(abs(i), abs(j)) == ring]
        for i, j in cells:
            x, y = centre[0] + i * pitch, centre[1] + j * pitch
            cx, cy = x + w // 2, y + d // 2
            if far(cx, cy) and floor_below(data, cx, cy, surface_z(data, cx, cy) - 1)[1] is not None:
                out.append((x, y))
                if len(out) == n:
                    break
        ring += 1
    if len(out) < n:
        raise SystemExit("only %d free spots found around %s" % (len(out), centre))
    return out


def make_block(origin, lists, extent, floor_cell, floor_size, volume=None):
    """A new chunk 0 block with an identity frame at `origin` (its top: z up is negative),
    one coarse grid cell holding `lists` (bytes of {kind, count, records} lists, without the
    end marker), an 8-corner box spanning `extent` = (w, d, h) from the origin, and a
    one-cell floor grid of `floor_size` = (w, d) carrying the 8 bytes `floor_cell`."""
    x0, y0, zt = origin
    w, d, h = extent
    if max(w, d, h) >= 2048:
        raise SystemExit("one grid cell holds 2047 units at most per side")
    lists = lists + b"\xff\xff\xff\xff"
    head = bytearray(0xCC)
    floor_at = 0xCC + 4 + len(lists)
    vol_at = floor_at + 8
    length = vol_at + (4 + len(volume) if volume else 0)
    struct.pack_into("<7I", head, 0, length, 0, 1, 1, 1, 1, 0xCC)
    ident = (4096, 0, 0, 0, 4096, 0, 0, 0, 4096)
    struct.pack_into("<9hh3i", head, 0x1C, *ident, 151, x0, y0, zt)   # pads as in the game's blocks
    struct.pack_into("<9hh3i", head, 0x3C, *ident, 4128, -x0, -y0, -zt)
    k = 0
    for z in (zt, zt + h):
        for y in (y0, y0 + d):
            for x in (x0, x0 + w):
                struct.pack_into("<3hh", head, 0x5C + 8 * k, x, y, z, 0)
                k += 1
    struct.pack_into("<HH6hI", head, 0x9C, 2048, 1 if volume else 0, 0, 0, -4, 32767, 4096, 0,
                     vol_at if volume else 0)
    struct.pack_into("<4HI3hh", head, 0xB0, floor_size[0], floor_size[1], 1, 1, floor_at, 0, 0, 0, 1)
    blk = bytes(head) + struct.pack("<I", 4) + lists + bytes(floor_cell)
    if volume:
        blk += struct.pack("<I", 4) + volume                  # volume table: one offset
    assert len(blk) == length and length % 4 == 0
    return blk


def box_block(data, x0, y0, w, d, h, top_rgb, side_rgb, solid=True):
    zb = surface_z(data, x0 + w // 2, y0 + d // 2)           # bottom on the surface below
    zt = zb - h                                               # top above it
    x1, y1 = x0 + w, y0 + d
    faces = [  # 4 corners in quad order a b c d (triangles abc, bdc), colour, outward normal
        (((x0, y0, zt), (x1, y0, zt), (x0, y1, zt), (x1, y1, zt)), top_rgb, (0, 0, -4096)),
        (((x0, y0, zt), (x1, y0, zt), (x0, y0, zb), (x1, y0, zb)), side_rgb, (0, -4096, 0)),
        (((x1, y1, zt), (x0, y1, zt), (x1, y1, zb), (x0, y1, zb)), side_rgb, (0, 4096, 0)),
        (((x0, y1, zt), (x0, y0, zt), (x0, y1, zb), (x0, y0, zb)), side_rgb, (-4096, 0, 0)),
        (((x1, y0, zt), (x1, y1, zt), (x1, y0, zb), (x1, y1, zb)), side_rgb, (4096, 0, 0)),
    ]
    recs = b""
    for (a, b_, c, d_), rgb, n in faces:                      # both windings: no culling surprise
        recs += quad(a, b_, c, d_, rgb, n)
        recs += quad(b_, a, d_, c, rgb, tuple(-v for v in n))
    count = len(recs) // 52
    under, cell = floor_below(data, x0 + w // 2, y0 + d // 2, zt - 1)
    if cell is None:
        raise SystemExit("no floor under (%d, %d)" % (x0, y0))
    # the top face (first record, word 1 after the list header) is the volume's region
    vol = edge_volume((x0, y0, zt), (x1, y1, zb), 1) if solid else None
    blk = make_block((x0, y0, zt), struct.pack("<HH", 20, count) + recs, (w, d, h), cell, (w, d), vol)
    return blk, zt, under["index"], count


def add_block(data, blk):
    """Append a block to the chunk 0 chain; chunk count and length grow, later chunks shift."""
    for t, cnt, off, ln in mung.data_chunks(data):
        if t == 0:
            out = bytearray(data[:off + ln]) + blk + data[off + ln:]
            struct.pack_into("<iII", out, off, 0, cnt + 1, ln + len(blk))
            return bytes(out)
    raise SystemExit("no chunk 0 here")


def secs(n):
    return (n + USER - 1) // USER


def plan_growth(disc, path, new_size):
    """A file cannot grow in place (the next file follows it). Plan: put the grown file at the
    end of the data track, over the last files before the free tail (the .TT ghosts), and
    move those files into the grown file's old slot. Returns (writes, patches):
    writes = [(user offset, bytes)], patches = [(user offset, expected, replace)] on the
    directory records (LBA and size, both byte orders)."""
    ents = sorted(disc.entries(), key=lambda e: e[1])
    me = next(e for e in ents if e[0].upper() == path.upper())
    track = disc.sectors()
    old_lba, old_secs, need = me[1], secs(me[2]), secs(new_size)
    run = [e for e in ents if e[1] > old_lba]                 # files after it, by LBA
    moved, new_lba = [], max(l + secs(sz) for _, l, sz, _ in ents)
    while track - new_lba < need:                             # free the end of the track
        if not run:
            raise SystemExit("no room on the disc for %d sectors" % need)
        moved.append(run.pop())
        new_lba = moved[-1][1]
    if sum(secs(e[2]) for e in moved) > old_secs:
        raise SystemExit("the %d files to move do not fit in the old slot of %s" % (len(moved), path))
    writes, patches, at = [], [], old_lba
    for name, lba, size, rec in reversed(moved):              # moved files into the old slot
        writes.append((at * USER, disc.read(lba, size)))
        patches.append(dir_patch(disc, rec, at, size))
        at += secs(size)
    patches.append(dir_patch(disc, me[3], new_lba, new_size))
    return new_lba, writes, patches, [m[0] for m in moved]


def dir_patch(disc, rec, lba, size):
    """Directory record bytes 2-17: extent LBA and data length, little then big endian."""
    sector = disc.sector(rec // USER)
    old = sector[rec % USER + 2:rec % USER + 18]
    new = struct.pack("<I", lba) + struct.pack(">I", lba) + struct.pack("<I", size) + struct.pack(">I", size)
    return rec + 2, old, new


def stock_bytes(disc, offset, n):
    out = bytearray()
    while len(out) < n:
        lba, within = divmod(offset + len(out), USER)
        out += disc.sector(lba)[within:within + n - len(out)]
    return bytes(out)


class PatchedDisc(Disc):
    """The disc as the game will see it with a set of user-data writes applied."""

    def __init__(self, path, writes):
        super().__init__(path)
        self.writes = writes

    def sector(self, lba):
        out = bytearray(super().sector(lba))
        lo_s, hi_s = lba * USER, lba * USER + USER
        for off, data in self.writes:
            a, z = max(off, lo_s), min(off + len(data), hi_s)
            if a < z:
                out[a - lo_s:z - lo_s] = data[a - off:z - off]
        return bytes(out)


def verify_writes(track1, path, new, writes, patches):
    """Every file reads back as before through the patched directory, except `path`, which
    reads back as `new`; no two files overlap; all fit in the data track."""
    stock = Disc(track1)
    pd = PatchedDisc(track1, list(writes) + [(o, n) for o, _, n in patches])
    before = {p: (l, s) for p, l, s in stock.files()}
    after = {p: (l, s) for p, l, s in pd.files()}
    if set(before) != set(after):
        raise SystemExit("verification: the file list changed")
    for p in after:
        got = pd.read(*after[p])
        want = new if p.upper() == path.upper() else stock.read(*before[p])
        if got != want:
            raise SystemExit("verification: %s does not read back as expected" % p)
    ext = sorted((l, l + secs(s), p) for p, (l, s) in after.items())
    if any(x[1] > y[0] for x, y in zip(ext, ext[1:])) or ext[-1][1] > stock.sectors():
        raise SystemExit("verification: files overlap or run past the data track")


# The game's heap (malloc 0x8004AB74, free check 0x8002B480): base 0x800C9878 built from
# lui 0x800D + offset -26504, end = the word at 0x80050ECC (0x801FFF00). (0x80063324 also holds
# 0x800C9878 but belongs to the overlay slot table: changing it crashes the boot; leave it.)
# With the runtime's 8 MB RAM the heap moves to
# 0x80200000 - 0x807FFF00 (6 MB instead of 1.2 MB); the stack stays where it is (the race
# runs on the scratchpad stack; the startup frames sit at 0x801FFFxx).
BIG_HEAP = [  # (address, stock word, new word)
    (0x8002B480, 0x3C02800D, 0x3C028020), (0x8002B488, 0x24429878, 0x24420000),
    (0x8004AB98, 0x3C03800D, 0x3C038020), (0x8004AB9C, 0x24629878, 0x24620000),
    (0x8004ABB4, 0xAC649878, 0xAC640000), (0x8004ABB8, 0x3C09800D, 0x3C098020),
    (0x8004ABBC, 0x25269878, 0x25260000), (0x8004ABDC, 0xAD249878, 0xAD240000),
    (0x80050ECC, 0x801FFF00, 0x807FFF00),
]


def big_heap_patches(disc):
    """main_exe patches for BIG_HEAP, each checked against the player's executable."""
    lba, size = disc.find("/SLES_019.21")
    exe = disc.read(lba, size)
    base = struct.unpack_from("<I", exe, 0x18)[0]
    out = []
    for addr, old, new in BIG_HEAP:
        got = struct.unpack_from("<I", exe, 0x800 + addr - base)[0]
        if got != old:
            raise SystemExit("big heap: 0x%08X holds 0x%08X, expected 0x%08X" % (addr, got, old))
        out.append((addr, struct.pack("<I", old), struct.pack("<I", new)))
    return out


def write_package(a, disc, pid, note, writes, patches, exe_patches=()):
    """A mod package: one overlay per write, one guarded patch per directory change."""
    pdir = os.path.join(a.build, "mods", "installed", pid, "0.1.0")
    if os.path.isdir(pdir):
        shutil.rmtree(pdir)
    os.makedirs(os.path.join(pdir, "assets"))
    h = hashlib.sha256()
    with open(a.track1, "rb") as fh:
        for chunk in iter(lambda: fh.read(1 << 20), b""):
            h.update(chunk)
    text = """format_version = 11
id = "{pid}"
version = "0.1.0"
name = "Reforged test: {file} ({edit})"
author = "local sandbox"
description = "Local test only: {file} edited ({note}). Not for distribution."
license = "LicenseRef-local-test"
resolver = "declarative"

[[target]]
game_id = "SLES-01921"
disc_sha256 = "{disc}"

[[feature]]
id = "test"
name = "{file} ({edit})"
description = "{note}"
group = "Reforged sandbox"
channel = "experimental"
default_enabled = false
""".format(pid=pid, file=a.file, edit=a.edit, note=note, disc=h.hexdigest())
    for k, (offset, data) in enumerate(writes):
        asset = "assets/%02d_%d.bin" % (k, offset // USER)
        with open(os.path.join(pdir, asset), "wb") as fh:
            fh.write(data)
        text += """
[[overlay]]
feature = "test"
target = "disc_user"
offset = {offset}
file = "{asset}"
sha256 = "{sha}"
expected_sha256 = "{orig}"
""".format(offset=offset, asset=asset, sha=hashlib.sha256(data).hexdigest(),
           orig=hashlib.sha256(stock_bytes(disc, offset, len(data))).hexdigest())
    for offset, old, new in patches:
        text += """
[[patch]]
feature = "test"
target = "disc_user"
offset = {offset}
expected = "{old}"
replace = "{new}"
""".format(offset=offset, old=" ".join("%02x" % b for b in old), new=" ".join("%02x" % b for b in new))
    if exe_patches:
        text += """
[[requirement]]
feature = "test"
package = "psx.enhancement.8mb-ram"
requires_feature = "8mb-ram"
"""
    for addr, old, new in exe_patches:
        text += """
[[patch]]
feature = "test"
target = "main_exe"
address = 0x{addr:08X}
expected = "{old}"
replace = "{new}"
""".format(addr=addr, old=" ".join("%02x" % b for b in old), new=" ".join("%02x" % b for b in new))
    with open(os.path.join(pdir, "manifest.toml"), "w") as fh:
        fh.write(text)
    return pdir


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--track1", required=True, help="the disc's data track (.bin, MODE2/2352)")
    ap.add_argument("--file", required=True, help="path on the disc, e.g. /MANIACS/DATA/FE.MNG")
    ap.add_argument("--edit", required=True, choices=["vram-swap-rb", "clut-swap-rb", "model-scale", "block-move", "camera-zones", "box-add", "race-tuning", "mung-identity"])
    ap.add_argument("--at", type=int, nargs=2, metavar=("X", "Y"), help="box-add: corner")
    ap.add_argument("--size", type=int, nargs=3, metavar=("W", "D", "H"), default=(500, 500, 300))
    ap.add_argument("--no-collision", action="store_true", help="box-add: no collision volume")
    ap.add_argument("--count", type=int, default=1, help="box-add: number of boxes")
    ap.add_argument("--step", type=int, nargs=2, default=(0, 0), metavar=("DX", "DY"),
                    help="box-add: offset between boxes (DY alternates sign: a slalom)")
    ap.add_argument("--big-heap", action="store_true",
                    help="require the runtime's 8 MB RAM and move the game's heap there (6 MB)")
    ap.add_argument("--scatter", type=int, default=0,
                    help="box-add: N boxes on a grid around --at, on a floor, away from the racing line")
    ap.add_argument("--grow", action="store_true",
                    help="allow a bigger file: it is moved to the end of the data track")
    ap.add_argument("--turn", type=int, default=0, help="camera-zones: yaw added (4096 = turn)")
    ap.add_argument("--set", action="append", default=[], metavar="NAME=VALUE",
                    help="race-tuning: field (speed, accel, ai or 0-43) = value in game units")
    ap.add_argument("--block", type=int, action="append", default=[], help="block-move: block index")
    ap.add_argument("--dx", type=int, default=0)
    ap.add_argument("--dy", type=int, default=0)
    ap.add_argument("--dz", type=int, default=0)
    ap.add_argument("--part", type=int, default=0)
    ap.add_argument("--factor", type=float, default=1.8)
    ap.add_argument("--build", default="build-release", help="game build folder (mods/installed is written)")
    ap.add_argument("--id", default=None, help="package id (default derived from file and edit)")
    a = ap.parse_args(argv)

    disc = Disc(a.track1)
    lba, size = disc.find(a.file)
    orig = disc.read(lba, size)
    m = mung.parse(orig, a.file)
    blocks = [list(b) for b in m["blocks"]]
    note = ""
    if a.edit == "vram-swap-rb":
        for b in blocks:
            b[0] = swap_rb(b[0])
        note = "red/blue swapped in %d entries" % len(blocks)
    elif a.edit == "clut-swap-rb":
        # tiles are listed for the whole file, entry by entry, in VRAM-block order
        k, total = 0, 0
        for b in blocks:
            n = len(b[0]) // 2048
            b[0], done = recolour_cluts(b[0], m["tiles"][k:k + n], model_cluts(b[2]))
            k += n
            total += done
        if not total:
            raise SystemExit("no model palette found in %s" % a.file)
        copies = 0
        for b in blocks:
            b[2], hits = patch_palette_copies(b[2])
            copies += hits
        note = "red/blue swapped in %d model palettes and %d copies in data" % (total, copies)
    elif a.edit == "model-scale":
        total = 0
        for b in blocks:
            b[2], hit = scale_part(b[2], a.part, a.factor)
            total += hit
        if not total:
            raise SystemExit("no character model part %d found in %s" % (a.part, a.file))
        note = "part %d scaled x%.2f in %d model(s)" % (a.part, a.factor, total)
    elif a.edit == "block-move":
        if not a.block:
            raise SystemExit("block-move needs at least one --block")
        total = 0
        for b in blocks:
            if is_circuit(b[2]):
                b[2], n = move_blocks(b[2], set(a.block), (a.dx, a.dy, a.dz))
                total += n
        if not total:
            raise SystemExit("no block %s in %s" % (a.block, a.file))
        note = "blocks %s moved by (%d, %d, %d) in %d place(s)" % (
            ",".join(map(str, a.block)), a.dx, a.dy, a.dz, total)
    elif a.edit == "camera-zones":
        total = 0
        for b in blocks:
            b[2], n = camera_zones(b[2], a.factor, a.turn)
            total += n
        if not total:
            raise SystemExit("no camera zone (chunk 5) in %s" % a.file)
        note = "%d camera zones: distance x%.2f, yaw %+d" % (total, a.factor, a.turn)
    elif a.edit == "race-tuning":
        sets = {}
        for kv in a.set:
            k, _, v = kv.partition("=")
            i = TUNING_NAMES.get(k, None)
            if i is None:
                if not k.isdigit() or not 0 <= int(k) < 44:
                    raise SystemExit("race-tuning: unknown field %r (speed, accel, ai or 0-43)" % k)
                i = int(k)
            sets[i] = int(v)
        if not sets:
            raise SystemExit("race-tuning needs --set NAME=VALUE")
        changes = []
        for b in blocks:
            b[2], c = race_tuning(b[2], sets)
            changes += c
        if not changes:
            raise SystemExit("no race settings (chunk 18) in %s" % a.file)
        names = {v: k for k, v in TUNING_NAMES.items()}
        note = "race settings in %d place(s): %s" % (len(changes) // len(sets), ", ".join(
            "%s %d -> %d" % (names.get(i, str(i)), old, new) for i, old, new in changes[:len(sets)]))
    elif a.edit == "box-add":
        if not a.at:
            raise SystemExit("box-add needs --at X Y")
        total = added = 0
        for b in blocks:
            if is_circuit(b[2]):
                spots = scatter_spots(b[2], a.at, a.scatter, a.size) if a.scatter else [
                    (a.at[0] + k * a.step[0],
                     a.at[1] + (k * a.step[1] if a.step[0] == 0 else (a.step[1] if k % 2 else 0)))
                    for k in range(a.count)]
                for x, y in spots:
                    blk, zt, under, n = box_block(b[2], x, y, *a.size, top_rgb=(250, 220, 0),
                                                  side_rgb=(230, 40, 200), solid=not a.no_collision)
                    b[2] = add_block(b[2], blk)
                    added += len(blk)
                total += 1
        note = "%d box(es) %dx%dx%d from (%d, %d), %d bytes added per copy, in %d place(s)" % (
            a.scatter or a.count, a.size[0], a.size[1], a.size[2], a.at[0], a.at[1], added // max(total, 1), total)
    for b, ob in zip(blocks, m["blocks"]):                    # never ship an inconsistent circuit
        if is_circuit(ob[2]) and not mm_model.track_problems(ob[2]):
            bad = mm_model.track_problems(b[2])
            if bad:
                raise SystemExit("edited circuit fails the format checks: %s" % "; ".join(bad[:5]))
    new = mung.build(m["version"], [tuple(b) for b in blocks], m["tiles"], m["slack"])
    if a.edit != "mung-identity" and new == orig:
        raise SystemExit("the edit changed nothing")
    writes, patches, where = [(lba * USER, new)], [], ""
    if secs(len(new)) > secs(len(orig)):
        if not a.grow:
            raise SystemExit("rebuilt file needs %d sectors, the original %d: use --grow to move it"
                             % (secs(len(new)), secs(len(orig))))
        new_lba, moved_writes, patches, moved = plan_growth(disc, a.file, len(new))
        writes = [(new_lba * USER, new)] + moved_writes
        where = "; moved to LBA %d (+%d sectors), %d file(s) moved into its old slot (%s)" % (
            new_lba, secs(len(new)) - secs(len(orig)), len(moved), ", ".join(os.path.basename(x) for x in moved))
    elif len(new) != len(orig):
        if not a.grow:
            raise SystemExit("rebuilt file is %d bytes, the original %d: refusing (use --grow)" % (len(new), len(orig)))
        ent = next(e for e in disc.entries() if e[0].upper() == a.file.upper())
        patches = [dir_patch(disc, ent[3], lba, len(new))]            # same place, new length
    verify_writes(a.track1, a.file, new, writes, patches)
    base = os.path.basename(a.file).replace(".", "-").lower()
    pid = a.id or "reforged.test.%s.%s" % (base, a.edit)
    exe = big_heap_patches(disc) if a.big_heap else ()
    if a.big_heap:
        where += "; heap moved to 0x80200000-0x807FFF00 (needs 8 MB RAM)"
    pdir = write_package(a, disc, pid, note + where, writes, patches, exe)
    print("%s: LBA %d, %d bytes; %s%s -> %s" % (a.file, lba, size, note or "unchanged rebuild", where, pdir))
    return 0


if __name__ == "__main__":
    sys.exit(main())
