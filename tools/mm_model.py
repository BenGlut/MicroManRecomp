#!/usr/bin/env python3
"""3D models inside the MUNG data blocks: characters (DATA/*.GC) and circuits (TRACK/*.GT).

  chunks  list the chunks of an unpacked data block (type, count, length)
  parts   list a character's parts and their primitives
  anims   list a character's animation tracks (frames per track)
  export  one character as OBJ + MTL + one PNG texture per (tpage, clut) + preview PNG,
          in any pose (--track T --frame F; default: track 0 frame 0, the rest pose)
  strip   a PNG strip of an animation's frames
  track   one circuit: visible OBJ (textures + vertex colours), collision OBJ (one group per
          material), racing line (OBJ polyline + JSON), overhead previews

Input is an entry's data block as written by `mung.py unpack` (NN_data.bin), next to its
mung.json and NN_vram.bin (the textures).

Chunk 2 (model), offsets relative to the chunk payload (chunk start + 12):
  u32 part_table, u32 anim_index, u32 anim_tracks, u16 parts, u16 parts_low ...
  part_table: {u32 offset, u16 0, u16 part_id} per part, two detail levels of 12 parts
              (high then low), sometimes extra parts after them.
  part:  lists of {u16 kind, u16 count, count records}, ended by FFFF FFFF.
         record = 3 x {s16 x, y, z, u16 pad} (the first pad holds uv2), normals
         (3 x 8 bytes when shaded smooth, else 1), colours+GPU code (3 x 4 or 1 x 4),
         then {u8 u0, v0, u16 clut} {u8 u1, v1, u16 tpage}.
         kinds seen: 22 = 68 bytes (code 0x34), 18 and 2 = 44 bytes (0x24 / 0x26),
         6 = 52 bytes (0x34, one normal).
  anim_index: {u16 first_track, s8 tracks, u8 flags} per animation (0,0 = none); flags
         bit 0: not restarted when asked again (AnimPlay 0x80024B78).
  anim_tracks: {u32 offset, u32 0xCDCDCDCD, u16 flags, u8 frames, u8 key format} per track;
         at offset: frames x 12 joints of 6 bytes stored joint by joint (joint 0 for every
         frame, then joint 1...): {u8 rx, ry, rz, s8 x, y, z} (AnimApply 0x800247E0). Positions
         are absolute in model space (y up), angles are 256 per turn. Track 0 is the rest
         pose. Part i of the high-detail set belongs to joint i. Rotation: about Y, then X,
         then Z, by the negated angles (0x80048FAC, see rotate()).

Chunk 0 (circuit geometry, .GT), payload = chunk start + 12: a chain of `count` blocks, each
an object with its own frame (block 0 = the whole circuit, the others = raised pieces: planks,
tables, toys). Read through the game's loader (0x8002740C) and lookups (0x800276AC,
0x800278AC); checked on all 41 circuits. Offsets below are relative to the block start.
  0x00 u32 length (next block = start + length; the loader turns it into a pointer)
  0x04 u32 0
  0x08 u32 gx, gy, gz   coarse grid size, 0x14 u32 gx*gy, 0x18 u32 offset of the grid table
  0x1C PS1 MATRIX rotation (9 s16, s16 pad) + 0x30 3 x s32 position: local -> world
  0x3C MATRIX + 0x50 3 x s32: world -> local (the inverse)
  0x5C 8 corners {s16 x, y, z, pad}: the block's box in world coordinates
  0x9C u16 coarse cell size (2048), 0x9E u16 number of collision volumes
  0xA0-0xAB ?, 0xAC u32 offset of the collision volume table
  0xB0 u16 floor cell size x, y, 0xB4 u16 floor grid nx, ny, 0xB8 u32 offset of the floor grid
  0xBC 3 x s16 floor grid origin offset (local), 0xC2 s16 1 = this block is a floor
  Coarse grid (at 0x18, gx*gy*gz u32, cell = x + y*gx + z*gx*gy over the local box from the
         block's origin): offset (from the table) of that cell's polygon lists, 0 = empty
         (the loader turns empty cells into skip counts at run time). Every polygon belongs to
         exactly one cell, the one holding its centre.
  Polygon lists: {u16 kind, u16 count, records} ended by FFFF FFFF; coordinates are absolute
         world coordinates, z up is negative (the lawn is at about 0, objects above it < 0).
  kind bits: 4 = quad, 8 = textured, 16 = one colour per vertex.
  record = vertices {s16 x, y, z, u16 pad} (pads hold uv2/uv3 or the last colour),
         normal {s16 x, y, z, u16 flags}, colours+GPU code, then for textured kinds
         {u8 u0, v0, u16 clut} {u8 u1, v1, u16 tpage}. Sizes: 8 = 44, 24 = 52, 12 = 52,
         28 = 64, 16 = 40, 20 = 52 bytes.
  Floor grid (at 0xB8, nx*ny cells of 8 bytes, row by row): the game finds the highest floor
         block under a racer, then the cell and one of its 8x8 sub-cells. Per cell:
    byte 0 flags: bits 0-1 race-progress state (0x800296DC returns 2 for bit 0, 1 for bit 1),
         bit 5 = landing here means falling off (set on the lawn under raised track; the
         racer is reset), bits 2-4 = rotation (0-7) applied to the direction pattern
    byte 1 direction: 0-15 = a fixed direction (angle = 2048 - 256 * d, 4096 per turn);
         16 + n = pattern n of chunk 4 (one direction per sub-cell), turned through the
         game's 8 x 16 remap table at 0x800652B8
    byte 2 the racing-line node (chunk 9) this cell is nearest to: race position
    byte 3 pattern of chunk 20: a trigger code (0-63) per sub-cell, handled by a 64-way
         switch in the racer update (0 = nothing)
    byte 4 camera zone: record of chunk 5 used by the race camera while the racer is here
    byte 5 copied to the racer (+0x382) in some states; byte 6 copied to its model (+0x6F),
         0-7 or 255; meanings open
    byte 7 pattern of chunk 21: a material (chunk 14 index) per sub-cell
  Collision volumes (at 0xAC): u16 count at 0x9E, table of u32 offsets (from the table) to
         typed records, type = byte 6 & 0x7F (bit 7 is a flag). Handled per type by
         0x80089100 (GAME.BIN). Type 1 (most), 6, 7: {s16 min x, y, z, u8 type, u8 0}
         {s16 max x, y, z, 0}, MATRIX diag(4096, 4096, -4096) pad 0xCDCD + 3 x s32 0, u32 node
         count of both trees (+0x30), u32 0, u32 0xF000, u32 tree 1 (+0x3C) and tree 2 (+0x40)
         offsets from the record (0 = none). Type 3 is a box with its own frame (+0x10,
         width/depth at +8/+0xA). Other types (2, 4, 5) not decoded.
  Collision trees: 2D BSP seen from above, walked by 0x80086990. Node = 8 bytes {u16 polygon,
         u16 flags, u16 front, u16 back}. polygon = word offset (x 4 bytes) from the block's
         first polygon list (grid table + its smallest cell offset). The splitting line is an
         edge of that polygon: selector = (flags & 3) | (flags & 0x40) >> 4 picks vertex
         pairs from the table at 0x8001ADA0: triangles 0-1, 1-2, 2-0, quads (0x40) 0-1, 1-3,
         3-2, 2-0. A point is in front when cross(B - A, P - A) < 0 in x, y (on the right of
         A->B). flags & 4: front is a leaf, `front` = a polygon or 0xFFFF (none); flags & 8: the
         same for back. Game volumes are convex regions: one node per edge, outside = empty
         leaf, inside = next edge, the last inside leaf = the region's polygon. Tree 1 leaves
         are mostly upward faces and walls (the surface under the racer), tree 2 walls and
         undersides. Checked on all 41 circuits (453,554 nodes). Proven in game: a box built
         with one 4-edge region blocks the racers and can be driven on.
  kinds 0 (32 bytes) and 4 (40 bytes) carry only vertices and a unit normal, and are drawn
         as flat F3/F4 packets (PolysTransform): the colour is r = v0 pad low byte, g = v0 pad
         high byte, b = v1 pad low byte, GPU code = v1 pad high byte (0x20/0x22 triangle,
         0x28/0x2A quad). They are scenery: a tiled ground plane under the circuit and
         object outlines/props. track_polygons exports them as flat colour.
  surface word (u16 at +0x1E of every kind: after a triangle's normal, in the pad of a quad's
         vertex 3): bits 0-5 = trigger code (RacerTriggerUpdate), bits 6-11 = index into the
         circuit's material table (chunk 14), bits 14-15 set. The collision OBJ groups by it.
Chunk 14: materials, 16 bytes {u8 sound[4], u8 base_sound, u8 0xFF, u8 f1, f2, f3,
         u8 special, u8 0xFF 0xFF, u8 r, g, b, u8 particle}. Sound numbers (0xFF = none) index
         the circuit's sound table (chunk -3; below its count on all 41 circuits); the four
         are often 2 variants repeated. f1-f3 are factors around 128 (f1: 90-255, f2: 128-250,
         f3: 128 or 25), most likely grip / bounce / speed, not confirmed in game; special is
         100/150/200 on one material per circuit at most. r, g, b, particle: a dust colour on
         a few materials (50 38 28 02 = brown earth), else 00 00 00 FF.
Chunk -3: the sound table, 8 bytes {u32 offset in the entry's sound block, u16 11025 (Hz),
         u16 0}.
Chunk 5: race camera zones, 8 bytes {s16 a, s16 b, u16 yaw, u16 0}, selected by floor cell
         byte 4 (0x80023668 stores the current one; camera preset 1 at 0x8002255C uses it):
         the camera sits at offset (0, a, b) from its target, i.e. distance sqrt(a^2 + b^2)
         and pitch atan2(a, b) (on all 41 circuits: 2531-11727, 3-80 degrees), looking along
         the world yaw 2048 - yaw (4096 per turn). Entering a new zone blends the camera to it
         (duration 2400). Not a rail: the camera follows the racers, the zones set its angle.
         Proven in game: scaling (a, b) by 1.8 pulls the camera back.
Chunk 9: racing line, one lap checkpoint per 20 bytes {s16 x, y, z, u16, u16 index, s16,
         u32 distance, u16, u16}; the first node's distance is the lap length.
Chunk 6 (probable): pickups, 16 bytes {s16 x, y, z, u16 item, 8 zero bytes}. The four bonus
         circuits hold 30 of item 0x1004 each (the collectibles); race circuits mostly 0x1001,
         a few 0x9001/0x2001/0xA001/0x100C; the five vehicle-only circuits have no chunk 6.
Chunk 11 (probable): track markers, 20 bytes {s16 x, y, z, s16 dx, dy, dz (unit vector,
         4096 = 1, the track direction), u16 distance from the start, u16 768 or 256,
         u16 0-1229, u16 0xCDCD}. 11-36 per circuit, fewer than the racing-line nodes.
Chunk 19 (probable): the intro camera path, {u16 size, u16 0, u16 ?, u16 keys}, then key
         points {s16 x, y, z, 0} with tangents; it starts high above the start line.

Standard library only. Exit codes: 0 ok, 2 bad input.
"""
import argparse
import json
import math
import os
import struct
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mung import data_chunks  # noqa: E402

KINDS = {22: (0x44, 3, 3), 18: (0x2C, 1, 1), 2: (0x2C, 1, 1), 6: (0x34, 1, 3)}  # size, normals, colours
# Every kind the game's mesh drawer accepts (MeshDraw 0x8001EBC4, jump table 0x8001EB44):
# record size in bytes and the GPU primitive it builds. Bit 0 quad, bit 1 textured, bit 2
# gouraud, bit 4 lit by the node's light matrix (decomp/models.md).
MESH_DRAW_KINDS = {0: (32, "F3"), 1: (40, "F4"), 2: (44, "FT3"), 3: (52, "FT4"), 4: (40, "G3"),
                   5: (52, "G4"), 6: (52, "GT3"), 7: (64, "GT4"), 16: (32, "F3"), 17: (40, "F4"),
                   18: (44, "FT3"), 19: (52, "FT4"), 20: (56, "G3"), 21: (52, "G4"),
                   22: (68, "GT3"), 23: (88, "GT4")}


class InputError(Exception):
    pass


def model_chunk(data):
    for t, cnt, off, ln in data_chunks(data):
        if t == 2:
            return off + 12
    raise InputError("no model (chunk 2) in this data block")


def part_table(data, P):
    tab_off, anim_index, anim_tracks = struct.unpack_from("<III", data, P)
    tab, q = [], P + tab_off
    while True:
        o, _, pid = struct.unpack_from("<IHH", data, q)
        if o >= anim_index or (tab and o <= tab[-1][0]):
            break
        tab.append((o, pid))
        q += 8
    ends = [o for o, _ in tab[1:]] + [anim_index]
    return [(o, pid, e) for (o, pid), e in zip(tab, ends)], anim_tracks


def primitives(data, start, end):
    out, q, kinds = [], start, {}
    while q < end:
        kind, n = struct.unpack_from("<HH", data, q)
        q += 4
        if (kind, n) == (0xFFFF, 0xFFFF):
            return out, kinds
        if kind not in KINDS:
            raise InputError("unknown primitive kind %d at 0x%x" % (kind, q - 4))
        size, nn, nc = KINDS[kind]
        kinds[kind] = kinds.get(kind, 0) + n
        for k in range(n):
            r = q + k * size
            v = [struct.unpack_from("<hhh", data, r + 8 * i) for i in range(3)]
            uo = r + 24 + 8 * nn + 4 * nc
            uv = [(data[uo], data[uo + 1]), (data[uo + 4], data[uo + 5]), (data[r + 6], data[r + 7])]
            clut = struct.unpack_from("<H", data, uo + 2)[0]
            tpage = struct.unpack_from("<H", data, uo + 6)[0]
            out.append((v, uv, clut, tpage))
        q += n * size
    raise InputError("part at 0x%x has no end marker" % start)


def anim_tracks(data, P, tracks_off):
    out, q = [], P + tracks_off
    while q + 12 <= len(data):
        o, mark, flags, n = struct.unpack_from("<IIHH", data, q)
        if mark != 0xCDCDCDCD:
            break
        out.append((o, flags, n))
        q += 12
    return out


def animations(data, P):
    """[(first_track, tracks)] from the anim index ({u16 first, s8 tracks, u8 flags} up to the
    track table; flags bit 0 = not restarted when asked again)."""
    _, idx, tracks_off = struct.unpack_from("<III", data, P)
    return [struct.unpack_from("<Hb", data, P + o) for o in range(idx, tracks_off, 4)]


def pose(data, P, track, frame):
    """12 joints {rx, ry, rz, x, y, z} of one frame. Layout from the game's animation player
    (AnimApply 0x800247E0, NodeSetPoseBytes 0x80026D24): keys start at the track offset,
    joint-major, 6 bytes {u8 rx, ry, rz (256 per turn), s8 x, y, z}; the game doubles the
    offsets (here kept as stored: parts fit best that way (?)). Byte 11 of the track record
    = 1 would mean 10-byte keys with s16 offsets; no .GC uses it."""
    o, flags, n = track
    n &= 0xFF                                 # track +0x0A frames, +0x0B key format (0)
    if not 0 <= frame < n:
        raise InputError("frame %d out of range (track has %d)" % (frame, n))
    return [struct.unpack_from("<bbbbbb", data, P + o + (j * n + frame) * 6) for j in range(12)]


def rotate(p, rx, ry, rz):
    """The game's joint rotation (0x80048FAC, called by 0x80026D24): the matrix
    Rz(-rz) * Rx(-rx) * Ry(-ry), i.e. a vertex turns about Y, then X, then Z, by the negated
    angles (256 per turn), read from the code."""
    x, y, z = p
    for axis, r in (("y", ry), ("x", rx), ("z", rz)):
        if not r:
            continue
        c, s = math.cos(-r * math.pi / 128), math.sin(-r * math.pi / 128)
        if axis == "x":
            y, z = y * c - z * s, y * s + z * c
        elif axis == "y":
            x, z = x * c + z * s, -x * s + z * c
        else:
            x, y = x * c - y * s, x * s + y * c
    return x, y, z


def load_model(data, track=0, frame=0):
    P = model_chunk(data)
    tab, tracks_off = part_table(data, P)
    tracks = anim_tracks(data, P, tracks_off)
    if not 0 <= track < len(tracks):
        raise InputError("track %d out of range (model has %d)" % (track, len(tracks)))
    J = pose(data, P, tracks[track], frame)
    tris = []
    for i, (o, pid, e) in enumerate(tab[:12]):
        rx, ry, rz, jx, jy, jz = J[i]
        for v, uv, clut, tp in primitives(data, P + o, P + e)[0]:
            pts = [rotate(p, rx, ry, rz) for p in v]
            tris.append(([(x + jx, y + jy, z + jz) for x, y, z in pts], uv, clut, tp, None))
    return tris


TRACK_KINDS = {8: (44, 3, 1, True), 24: (52, 3, 3, True), 12: (52, 4, 1, True),
               28: (64, 4, 4, True), 16: (40, 3, 3, False), 20: (52, 4, 4, False),
               0: (32, 3, 0, False), 4: (40, 4, 0, False)}       # 0, 4: flat colour in the pads


def _matrix(data, q):
    return struct.unpack_from("<9h", data, q), struct.unpack_from("<3i", data, q + 20)


def track_blocks(data):
    """Chunk 0 as its chain of blocks (see the module notes): one dict per block with its
    frame, grids and the absolute offsets of its tables."""
    geo = [c for c in data_chunks(data) if c[0] == 0]
    if not geo:
        raise InputError("no circuit geometry (chunk 0) in this data block")
    _, count, off, ln = geo[0]
    q, end, out = off + 12, off + ln, []
    for i in range(count):
        length, _, gx, gy, gz, stride, table = struct.unpack_from("<7I", data, q)
        if length == 0 or q + length > end:
            raise InputError("block %d of chunk 0 runs past the chunk" % i)
        rot, pos = _matrix(data, q + 0x1C)
        inv, inv_pos = _matrix(data, q + 0x3C)
        corners = [struct.unpack_from("<3h", data, q + 0x5C + 8 * k) for k in range(8)]
        cell, nvol = struct.unpack_from("<HH", data, q + 0x9C)
        vol_off = struct.unpack_from("<I", data, q + 0xAC)[0]
        fsx, fsy, fnx, fny = struct.unpack_from("<4H", data, q + 0xB0)
        fine_off = struct.unpack_from("<I", data, q + 0xB8)[0]
        foff = struct.unpack_from("<3h", data, q + 0xBC)
        floor = struct.unpack_from("<h", data, q + 0xC2)[0]
        out.append({"index": i, "offset": q, "length": length, "grid": (gx, gy, gz), "cell": cell,
                    "rotation": rot, "position": pos, "inverse": inv, "inverse_position": inv_pos,
                    "corners": corners, "grid_table": q + table if gx * gy * gz else None,
                    "volumes": q + vol_off if nvol else None, "volume_count": nvol,
                    "floor_cell": (fsx, fsy), "floor_dims": (fnx, fny),
                    "floor_table": q + fine_off if fnx * fny else None,
                    "floor_offset": foff, "is_floor": floor != 0})
        q += length
    if q != end:
        raise InputError("chunk 0 blocks end at %d, the chunk at %d" % (q, end))
    return out


def grid_lists(data, block):
    """(cell index, records) of every non-empty coarse cell: cell = x + y*gx + z*gx*gy."""
    gx, gy, gz = block["grid"]
    if not block["grid_table"]:
        return []
    out = []
    for k in range(gx * gy * gz):
        o = struct.unpack_from("<I", data, block["grid_table"] + 4 * k)[0]
        if not o:
            continue
        q, recs = block["grid_table"] + o, []
        while True:
            kind, n = struct.unpack_from("<HH", data, q)
            if (kind, n) == (0xFFFF, 0xFFFF):
                break
            if kind not in TRACK_KINDS:
                raise InputError("unknown polygon kind %d at %d" % (kind, q))
            size = TRACK_KINDS[kind][0]
            recs += [(kind, q + 4 + j * size) for j in range(n)]
            q += 4 + n * size
        out.append((k, recs))
    return out


def track_records(data):
    """Every world polygon (kind, offset), read through the blocks' coarse grids."""
    return [r for b in track_blocks(data) for _, recs in grid_lists(data, b) for r in recs]


FLOOR_FIELDS = ("flags", "direction", "node", "trigger", "zone", "b5", "b6", "material")


def floor_grid(data, block):
    """The block's floor cells, row by row: one dict per cell (see the module notes for
    what each byte selects). Patterns (chunks 4, 20, 21) give one value per 8x8 sub-cell."""
    if not block["floor_table"]:
        return []
    fnx, fny = block["floor_dims"]
    t = block["floor_table"]
    return [dict(zip(FLOOR_FIELDS, data[t + 8 * k:t + 8 * k + 8])) for k in range(fnx * fny)]


def floor_to_world(block, x, y):
    """World position of a point (x, y, 0) of the block's floor grid."""
    ox, oy, oz = block["floor_offset"]
    lx, ly, lz = x - ox, y - oy, -oz
    m, p = block["rotation"], block["position"]
    return tuple(p[i] + (m[3 * i] * lx + m[3 * i + 1] * ly + m[3 * i + 2] * lz) / 4096 for i in range(3))


def collision_volumes(data, block):
    """The block's collision volumes (table at block +0xAC): (record offset, type, trees,
    node count) with trees = [[(index, polygon, flags, front, back), ...]] for types 1, 6, 7
    (tree 1 at record +0x3C, tree 2 at +0x40, nodes reached from the root)."""
    out = []
    if not block["volumes"]:
        return out
    for k in range(block["volume_count"]):
        r = block["volumes"] + struct.unpack_from("<I", data, block["volumes"] + 4 * k)[0]
        kind = data[r + 6] & 0x7F
        trees, total = [], 0
        if kind in (1, 6, 7):
            total, _, _, t1, t2 = struct.unpack_from("<5I", data, r + 0x30)
            for off in (t1, t2):
                if not off:
                    continue
                nodes, seen, stack = [], set(), [0]
                while stack:
                    i = stack.pop()
                    if i in seen:
                        continue
                    if len(seen) > total or r + off + 8 * i + 8 > len(data):
                        raise InputError("collision tree at %d runs past its data" % (r + off))
                    seen.add(i)
                    v, f, front, back = struct.unpack_from("<HHHH", data, r + off + 8 * i)
                    nodes.append((i, v, f, front, back))
                    if not f & 4:
                        stack.append(front)
                    if not f & 8:
                        stack.append(back)
                trees.append(sorted(nodes))
        out.append((r, kind, trees, total))
    return out


def track_problems(data):
    """Check a circuit data block against everything known of chunk 0 and its tables.
    Returns a list of problems (empty = consistent)."""
    out = []
    counts = {t: c for t, c, _, _ in data_chunks(data)}
    try:
        blocks = track_blocks(data)
    except (InputError, struct.error) as e:
        return ["chunk 0: %s" % e]
    seen = set()
    for b in blocks:
        gx, gy, gz = b["grid"]
        m, t = b["inverse"], b["inverse_position"]
        try:
            lists = grid_lists(data, b)
        except (InputError, struct.error) as e:
            out.append("block %d: %s" % (b["index"], e))
            continue
        for k, recs in lists:
            cell = (k % gx, (k // gx) % gy, k // (gx * gy))
            for kind, r in recs:
                if r in seen:
                    out.append("block %d: polygon at %d listed twice" % (b["index"], r))
                seen.add(r)
                v = [struct.unpack_from("<3h", data, r + 8 * i) for i in range(TRACK_KINDS[kind][1])]
                c = [sum(p[j] for p in v) / len(v) for j in range(3)]
                loc = [(m[3 * i] * c[0] + m[3 * i + 1] * c[1] + m[3 * i + 2] * c[2]) / 4096 + t[i] for i in range(3)]
                for j in range(3):
                    if not cell[j] * b["cell"] - 8 <= loc[j] <= (cell[j] + 1) * b["cell"] + 8:
                        out.append("block %d: polygon at %d outside its grid cell %s" % (b["index"], r, cell))
                        break
        recs = {r for _, rr in lists for _, r in rr}
        firsts = [struct.unpack_from("<I", data, b["grid_table"] + 4 * k)[0]
                  for k in range(gx * gy * gz)] if b["grid_table"] else []
        base = b["grid_table"] + min(o for o in firsts if o) if any(firsts) else None
        for k, (rec, kind, trees, total) in enumerate(collision_volumes(data, b)):
            reach = 0
            for tree in trees:
                for i, v, f, front, back in tree:
                    reach += 1
                    if base is None or base + 4 * v not in recs:
                        out.append("block %d volume %d node %d: edge polygon %d is not a polygon" % (b["index"], k, i, v))
                    for bit, x in ((4, front), (8, back)):
                        if f & bit and x != 0xFFFF and (base is None or base + 4 * x not in recs):
                            out.append("block %d volume %d node %d: leaf polygon %d is not a polygon" % (b["index"], k, i, x))
            if trees and reach != total:
                out.append("block %d volume %d: %d nodes reachable, header says %d" % (b["index"], k, reach, total))
        for n, c in enumerate(floor_grid(data, b)):
            d = c["direction"]
            bad = [(d >= 16 and d - 16 >= counts.get(4, 0), "direction pattern"),
                   (c["node"] != 255 and c["node"] >= counts.get(9, 0), "racing-line node"),
                   (c["trigger"] >= counts.get(20, 0), "trigger pattern"),
                   (c["zone"] >= counts.get(5, 0), "camera zone"),
                   (c["material"] >= counts.get(21, 0), "material pattern")]
            for flag, what in bad:
                if flag:
                    out.append("block %d floor cell %d: %s out of range" % (b["index"], n, what))
    return out


def surface(data, kind, r):
    """The surface word, u16 at +0x1E of every kind (after a triangle's normal, the pad of a quad's vertex 3):
    (bits 14-15, bits 6-11). The game reads it there for both (PolyTrigger 0x80093DD0, PolyMaterial 0x80093DDC)."""
    f = struct.unpack_from("<H", data, r + 0x1E)[0]
    return f >> 14, (f >> 6) & 63


def track_collision(data):
    """Every surface with its flag: (points, flag group, visible). Group = bits 14-15 * 64 +
    bits 6-11, so the same surface type always lands in the same group."""
    out = []
    for kind, r in track_records(data):
        hi, mat = surface(data, kind, r)
        nv = TRACK_KINDS[kind][1]
        v = [struct.unpack_from("<hhh", data, r + 8 * i) for i in range(nv)]
        for a, b, c in ((0, 1, 2),) if nv == 3 else ((0, 1, 2), (1, 3, 2)):
            out.append(([v[a], v[b], v[c]], hi * 64 + mat, kind not in (0, 4)))
    return out


def racing_line(data):
    """Chunk 9: lap checkpoints {s16 x, y, z, u16 ?, u16 index, s16 ?, u32 distance, u16 ?, u16 ?}.
    The first node's distance is the lap length, the others the distance from the start."""
    for t, cnt, off, ln in data_chunks(data):
        if t == 9:
            out = []
            for i in range(cnt):
                x, y, z, a, idx, b, dist, w1, w2 = struct.unpack_from("<hhhHHhIHH", data, off + 12 + 20 * i)
                out.append({"index": idx, "x": x, "y": y, "z": z, "distance": dist, "a": a, "b": b,
                            "w1": w1, "w2": w2})
            return out
    return []


def _chunk_rows(data, ctype, size, fmt):
    for t, cnt, off, ln in data_chunks(data):
        if t == ctype:
            return [struct.unpack_from(fmt, data, off + 12 + size * i) for i in range(cnt)]
    return []


def pickups(data):
    """Chunk 6 (probable): {x, y, z, item} per pickup."""
    return [{"x": x, "y": y, "z": z, "item": "0x%04X" % item}
            for x, y, z, item, *_ in _chunk_rows(data, 6, 16, "<hhhHHHHH")]


def materials(data):
    """Chunk 14: the material table that surface flags bits 6-11 point into."""
    out = []
    for row in _chunk_rows(data, 14, 16, "<16B"):
        out.append({"sounds": [s for s in row[0:4] if s != 0xFF], "base_sound": None if row[4] == 0xFF else row[4],
                    "factors": list(row[6:9]), "special": None if row[9] == 0xFF else row[9],
                    "dust_rgb": list(row[12:15]) if row[15] != 0xFF else None})
    return out


def track_markers(data):
    """Chunk 11 (probable): points along the track with its direction and distance."""
    return [{"x": x, "y": y, "z": z, "dir": [dx, dy, dz], "distance": dist, "a": a, "b": b}
            for x, y, z, dx, dy, dz, dist, a, b, _ in _chunk_rows(data, 11, 20, "<hhhhhhHHHH")]


def track_polygons(data):
    """Visible world triangles: (points, uv or None, clut, tpage, rgb or None)."""
    tris = []
    for kind, r in track_records(data):
        size, nv, nc, tex = TRACK_KINDS[kind]
        v = [struct.unpack_from("<hhh", data, r + 8 * i) for i in range(nv)]
        uv = clut = tp = rgb = None
        if tex:
            uo = r + nv * 8 + 8 + 4 * nc
            uv = [(data[uo], data[uo + 1]), (data[uo + 4], data[uo + 5]), (data[r + 6], data[r + 7])]
            if nv == 4:
                uv.append((data[r + 14], data[r + 15]))
            clut = struct.unpack_from("<H", data, uo + 2)[0]
            tp = struct.unpack_from("<H", data, uo + 6)[0]
        elif kind in (0, 4):                 # flat F3/F4: colour in the vertex pads
            rgb = (data[r + 6], data[r + 7], data[r + 14])
        else:
            co = r + nv * 8 + 8
            rgb = tuple(data[co:co + 3])
        for a, b, c in ((0, 1, 2),) if nv == 3 else ((0, 1, 2), (1, 3, 2)):
            tris.append(([v[a], v[b], v[c]], [uv[a], uv[b], uv[c]] if uv else None, clut, tp, rgb))
    return tris


def vram_for(folder, entry):
    with open(os.path.join(folder, "mung.json")) as fh:
        meta = json.load(fh)
    V = bytearray(1024 * 512 * 2)
    ti = 0
    for i, names in enumerate(meta["entries"]):
        blk = b""
        if "vram" in names:
            with open(os.path.join(folder, names["vram"]), "rb") as fh:
                blk = fh.read()
        n = len(blk) // 2048
        if i == entry:
            for k in range(n):
                t = meta["tiles"][ti + k]
                x0, y0 = (t & 0xFF) * 32, (t >> 8) * 32
                for r in range(32):
                    o = ((y0 + r) * 1024 + x0) * 2
                    V[o:o + 64] = blk[k * 2048 + r * 64:k * 2048 + (r + 1) * 64]
        ti += n
    return V


def texel(V, tpage, clut, u, v):
    """RGBA of one texel, or None when transparent (colour 0)."""
    def hw(x, y):
        o = ((y & 511) * 1024 + (x & 1023)) * 2
        return V[o] | (V[o + 1] << 8)
    bx, by, mode = (tpage & 15) * 64, ((tpage >> 4) & 1) * 256, (tpage >> 7) & 3
    cx, cy = (clut & 63) * 16, (clut >> 6) & 511
    if mode == 0:
        c = hw(cx + ((hw(bx + u // 4, by + v) >> ((u & 3) * 4)) & 15), cy)
    elif mode == 1:
        c = hw(cx + ((hw(bx + u // 2, by + v) >> ((u & 1) * 8)) & 255), cy)
    else:
        c = hw(bx + u, by + v)
    if c == 0:
        return None
    return ((c & 31) * 255 // 31, ((c >> 5) & 31) * 255 // 31, ((c >> 10) & 31) * 255 // 31)


def write_png(path, w, h, px, channels):
    raw = b"".join(b"\x00" + bytes(px[y * w * channels:(y + 1) * w * channels]) for y in range(h))

    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)

    ctype = {3: 2, 4: 6}[channels]
    with open(path, "wb") as fh:
        fh.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, ctype, 0, 0, 0))
                 + chunk(b"IDAT", zlib.compress(raw, 6)) + chunk(b"IEND", b""))


def character_view(yaw=0.5, pitch=0.15):
    """y-up model to screen (x right, y down, z depth)."""
    cyw, syw, cp, sp = math.cos(yaw), math.sin(yaw), math.cos(pitch), math.sin(pitch)

    def xf(p):
        x, y, z = p
        y = -y
        x, z = x * cyw + z * syw, -x * syw + z * cyw
        return x, y * cp - z * sp, y * sp + z * cp
    return xf


def overhead_view(p):
    """Circuit seen from above (z up is negative: smaller z is drawn on top)."""
    x, y, z = p
    return x, y, z


def render(tris, V, W=320, H=380, view=None):
    view = view or character_view()
    T = [([view(p) for p in t[0]],) + tuple(t[1:]) for t in tris]
    xs = [p[0] for t in T for p in t[0]]
    ys = [p[1] for t in T for p in t[0]]
    s = 0.92 * min(W / (max(xs) - min(xs) or 1), H / (max(ys) - min(ys) or 1))
    mx, my = (max(xs) + min(xs)) / 2, (max(ys) + min(ys)) / 2
    px = bytearray(b"\x28\x28\x30" * (W * H))
    zb = [1e18] * (W * H)
    for pts, uv, clut, tp, rgb in T:
        (ax, ay, az), (bx, by, bz), (qx, qy, qz) = [((p[0] - mx) * s + W / 2, (p[1] - my) * s + H / 2, p[2])
                                                    for p in pts]
        den = (by - qy) * (ax - qx) + (qx - bx) * (ay - qy)
        if abs(den) < 1e-9:
            continue
        for yy in range(max(0, int(min(ay, by, qy))), min(H - 1, int(max(ay, by, qy)) + 1) + 1):
            for xx in range(max(0, int(min(ax, bx, qx))), min(W - 1, int(max(ax, bx, qx)) + 1) + 1):
                l1 = ((by - qy) * (xx - qx) + (qx - bx) * (yy - qy)) / den
                l2 = ((qy - ay) * (xx - qx) + (ax - qx) * (yy - qy)) / den
                l3 = 1 - l1 - l2
                if l1 < -0.01 or l2 < -0.01 or l3 < -0.01:
                    continue
                z = l1 * az + l2 * bz + l3 * qz
                if z >= zb[yy * W + xx]:
                    continue
                if uv:
                    c = texel(V, tp, clut, int(l1 * uv[0][0] + l2 * uv[1][0] + l3 * uv[2][0]) & 255,
                              int(l1 * uv[0][1] + l2 * uv[1][1] + l3 * uv[2][1]) & 255)
                    if c is None:
                        continue
                else:
                    c = rgb
                zb[yy * W + xx] = z
                px[(yy * W + xx) * 3:(yy * W + xx) * 3 + 3] = bytes(c)
    return px


def entry_paths(path):
    folder = os.path.dirname(os.path.abspath(path))
    try:
        entry = int(os.path.basename(path).split("_")[0])
    except ValueError:
        raise InputError("%s: expected an NN_data.bin from mung.py unpack" % path)
    return folder, entry


def read(path):
    with open(path, "rb") as fh:
        return fh.read()


def write_obj(out, name, tris, V, comment):
    """OBJ + MTL; textured triangles get one PNG per (tpage, clut), untextured ones vertex colours."""
    os.makedirs(out, exist_ok=True)
    mats = {}
    for _, uv, clut, tp, _ in tris:
        if uv:
            mats.setdefault((tp, clut), "tex_%04x_%04x" % (tp, clut))
    for (tp, clut), m in mats.items():
        px = bytearray(256 * 256 * 4)
        for v in range(256):
            for u in range(256):
                c = texel(V, tp, clut, u, v)
                if c:
                    px[(v * 256 + u) * 4:(v * 256 + u) * 4 + 4] = bytes(c) + b"\xff"
        write_png(os.path.join(out, m + ".png"), 256, 256, px, 4)
    with open(os.path.join(out, name + ".mtl"), "w") as fh:
        for m in mats.values():
            fh.write("newmtl %s\nKd 1 1 1\nmap_Kd %s.png\nmap_d %s.png\n\n" % (m, m, m))
        fh.write("newmtl vertex_colour\nKd 1 1 1\n")
    with open(os.path.join(out, name + ".obj"), "w") as fh:
        fh.write("# %s, %d triangles\nmtllib %s.mtl\n" % (comment, len(tris), name))
        vi = 1
        groups = [((tp, clut), m) for (tp, clut), m in mats.items()] + [(None, "vertex_colour")]
        for key, m in groups:
            fh.write("usemtl %s\n" % m)
            for pts, uv, c, t, rgb in tris:
                if (key is None) != (uv is None) or (key is not None and (t, c) != key):
                    continue
                for x, y, z in pts:
                    if rgb:
                        fh.write("v %d %d %d %.3f %.3f %.3f\n" % (x, y, z, rgb[0] / 255.0, rgb[1] / 255.0,
                                                                   rgb[2] / 255.0))
                    else:
                        fh.write("v %d %d %d\n" % (x, y, z))
                if uv:
                    for u, v in uv:
                        fh.write("vt %.5f %.5f\n" % ((u + 0.5) / 256.0, 1 - (v + 0.5) / 256.0))
                    fh.write("f %d/%d %d/%d %d/%d\n" % (vi, vi, vi + 1, vi + 1, vi + 2, vi + 2))
                    vi += 3
                else:
                    fh.write("f %d %d %d\n" % (vi, vi + 1, vi + 2))
                    vi += 3
    return len(mats)


def cmd_chunks(a):
    for t, cnt, off, ln in data_chunks(read(a.file)):
        print("type %3d  count %4d  offset 0x%06x  length 0x%06x" % (t, cnt, off, ln))
    return 0


def cmd_parts(a):
    data = read(a.file)
    P = model_chunk(data)
    tab, tracks_off = part_table(data, P)
    J = pose(data, P, anim_tracks(data, P, tracks_off)[0], 0)
    for i, (o, pid, e) in enumerate(tab):
        prims, kinds = primitives(data, P + o, P + e)
        print("part %2d  id %2d  %4d triangles  kinds %s%s" % (i, pid, len(prims), kinds,
              "  joint %s" % (J[i][3:],) if i < 12 else ""))
    return 0


def cmd_anims(a):
    data = read(a.file)
    P = model_chunk(data)
    _, tracks_off = part_table(data, P)
    tracks = anim_tracks(data, P, tracks_off)
    for i, (first, n) in enumerate(animations(data, P)):
        if n:
            print("animation %2d  tracks %s" % (i, ", ".join("%d (%d frame%s, flags 0x%x)" % (
                t, tracks[t][2], "" if tracks[t][2] == 1 else "s", tracks[t][1])
                for t in range(first, first + n) if t < len(tracks))))
    print("%d tracks" % len(tracks))
    return 0


def cmd_export(a):
    data = read(a.file)
    folder, entry = entry_paths(a.file)
    tris = load_model(data, a.track, a.frame)
    V = vram_for(folder, entry)
    name = a.name or "model_%02d" % entry
    n = write_obj(a.out, name, tris, V, "%s entry %d track %d frame %d" % (os.path.basename(folder), entry,
                                                                           a.track, a.frame))
    if not a.no_preview:
        write_png(os.path.join(a.out, name + "_preview.png"), 320, 380, render(tris, V), 3)
    print("%s -> %s: %d triangles, %d texture(s)" % (a.file, os.path.join(a.out, name + ".obj"), len(tris), n))
    return 0


def cmd_strip(a):
    data = read(a.file)
    folder, entry = entry_paths(a.file)
    P = model_chunk(data)
    _, tracks_off = part_table(data, P)
    tracks = anim_tracks(data, P, tracks_off)
    if not 0 <= a.track < len(tracks):
        raise InputError("track %d out of range (model has %d)" % (a.track, len(tracks)))
    n = tracks[a.track][2]
    frames = list(range(0, n, max(1, -(-n // a.count))))[:a.count]
    V = vram_for(folder, entry)
    W, H = 180, 220
    ims = [render(load_model(data, a.track, f), V, W, H, character_view(a.yaw, 0.1)) for f in frames]
    rows = bytearray()
    for y in range(H):
        for im in ims:
            rows += im[y * W * 3:(y + 1) * W * 3]
    write_png(a.out, W * len(ims), H, rows, 3)
    print("%s track %d: frames %s -> %s" % (a.file, a.track, frames, a.out))
    return 0


def overlay_line(img, W, H, bounds, pts, colour):
    x0, y0, x1, y1 = bounds
    sc = 0.92 * min(W / ((x1 - x0) or 1), H / ((y1 - y0) or 1))
    mx, my = (x0 + x1) / 2, (y0 + y1) / 2
    P = [(int((x - mx) * sc + W / 2), int((y - my) * sc + H / 2)) for x, y in pts]

    def dot(px, py, c, r):
        for yy in range(py - r, py + r + 1):
            for xx in range(px - r, px + r + 1):
                if 0 <= xx < W and 0 <= yy < H:
                    img[(yy * W + xx) * 3:(yy * W + xx) * 3 + 3] = bytes(c)
    for (ax, ay), (bx, by) in zip(P, P[1:] + P[:1]):
        n = max(abs(bx - ax), abs(by - ay), 1)
        for k in range(n + 1):
            dot(ax + (bx - ax) * k // n, ay + (by - ay) * k // n, colour, 1)
    for i, (px, py) in enumerate(P):
        dot(px, py, (255, 255, 255) if i == 0 else colour, 4)


def overlay_points(img, W, H, bounds, pts, colour, r):
    """Square outlines (r > 4) or filled dots at circuit points, same framing as overlay_line."""
    x0, y0, x1, y1 = bounds
    sc = 0.92 * min(W / ((x1 - x0) or 1), H / ((y1 - y0) or 1))
    mx, my = (x0 + x1) / 2, (y0 + y1) / 2
    for x, y in pts:
        px, py = int((x - mx) * sc + W / 2), int((y - my) * sc + H / 2)
        for yy in range(py - r, py + r + 1):
            for xx in range(px - r, px + r + 1):
                if r > 4 and abs(yy - py) < r - 1 and abs(xx - px) < r - 1:
                    continue
                if 0 <= xx < W and 0 <= yy < H:
                    img[(yy * W + xx) * 3:(yy * W + xx) * 3 + 3] = bytes(colour)


MATERIAL_COLOURS = [(230, 70, 70), (70, 200, 90), (80, 130, 240), (240, 200, 40), (200, 90, 220),
                    (40, 210, 210), (250, 140, 40), (160, 240, 120), (240, 120, 170), (120, 90, 200),
                    (200, 200, 120), (90, 160, 160), (255, 255, 255), (150, 110, 60), (110, 220, 255),
                    (220, 60, 140)]


def cmd_track(a):
    data = read(a.file)
    folder, entry = entry_paths(a.file)
    tris = track_polygons(data)
    coll = track_collision(data)
    line = racing_line(data)
    V = vram_for(folder, entry)
    name = a.name or "track_%02d" % entry
    n = write_obj(a.out, name, tris, V, "%s entry %d, z up is negative" % (os.path.basename(folder), entry))
    with open(os.path.join(a.out, name + "_collision.obj"), "w") as fh:
        fh.write("# every surface, one group per surface flag; '_flat' = kinds 0 and 4 (flat colour, no texture)\n")
        vi = 1
        for key in sorted({(m, vis) for _, m, vis in coll}):
            fh.write("g flag_%d_%02d%s\n" % (key[0] // 64, key[0] % 64, "" if key[1] else "_flat"))
            for pts, m, vis in coll:
                if (m, vis) != key:
                    continue
                for x, y, z in pts:
                    fh.write("v %d %d %d\n" % (x, y, z))
                fh.write("f %d %d %d\n" % (vi, vi + 1, vi + 2))
                vi += 3
    if line:
        with open(os.path.join(a.out, name + "_racing_line.json"), "w") as fh:
            json.dump(line, fh, indent=1)
        with open(os.path.join(a.out, name + "_racing_line.obj"), "w") as fh:
            fh.write("# racing line, %d checkpoints, lap length %d\n" % (len(line), line[0]["distance"]))
            for p in line:
                fh.write("v %d %d %d\n" % (p["x"], p["y"], p["z"]))
            fh.write("l %s 1\n" % " ".join(str(i + 1) for i in range(len(line))))
    items, marks = pickups(data), track_markers(data)
    with open(os.path.join(a.out, name + "_objects.json"), "w") as fh:
        json.dump({"pickups": items, "track_markers": marks, "materials": materials(data),
                   "note": "chunks 6, 11 and 14; field meanings probable, not confirmed in game"},
                  fh, indent=1)
    blocks = track_blocks(data)
    floors = []
    for b in blocks:
        if b["is_floor"] and b["floor_table"]:
            floors.append({"block": b["index"], "cell": b["floor_cell"], "dims": b["floor_dims"],
                           "cells": floor_grid(data, b)})
    with open(os.path.join(a.out, name + "_floor.json"), "w") as fh:
        json.dump({"blocks": [{k: v for k, v in b.items() if k not in ("corners",)} for b in blocks],
                   "floors": floors,
                   "note": "chunk 0 blocks and their floor grids; byte meanings in tools/mm_model.py"},
                  fh)
    if not a.no_preview:
        xs = [p[0] for t in tris for p in t[0]]
        ys = [p[1] for t in tris for p in t[0]]
        bounds = (min(xs), min(ys), max(xs), max(ys))
        frame = [([(bounds[0], bounds[1], -32000)] * 3, None, None, None, (0, 0, 0)),
                 ([(bounds[2], bounds[3], -32000)] * 3, None, None, None, (0, 0, 0))]
        top = render(tris, V, 800, 800, overhead_view)
        if line:
            overlay_line(top, 800, 800, bounds, [(p["x"], p["y"]) for p in line], (255, 40, 40))
        overlay_points(top, 800, 800, bounds, [(m["x"], m["y"]) for m in marks], (255, 230, 0), 3)
        overlay_points(top, 800, 800, bounds, [(p["x"], p["y"]) for p in items], (0, 230, 255), 6)
        write_png(os.path.join(a.out, name + "_top.png"), 800, 800, top, 3)
        nodes = max(len(line), 1)
        cells = []
        for b in blocks:
            if not (b["is_floor"] and b["floor_table"]):
                continue
            (sx, sy), (nx, ny) = b["floor_cell"], b["floor_dims"]
            for k, c in enumerate(floor_grid(data, b)):
                x, y = (k % nx) * sx, (k // nx) * sy
                q = [floor_to_world(b, x + dx, y + dy) for dx, dy in ((0, 0), (sx, 0), (0, sy), (sx, sy))]
                if c["flags"] & 0x20:
                    rgb = (90, 20, 20)
                else:
                    h = (c["node"] % nodes) / nodes * 6
                    f = h - int(h)
                    rgb = [(1, f, 0), (1 - f, 1, 0), (0, 1, f), (0, 1 - f, 1), (f, 0, 1), (1, 0, 1 - f)][int(h) % 6]
                    rgb = tuple(int(40 + 200 * v) for v in rgb)
                if all(bounds[0] <= p[0] <= bounds[2] and bounds[1] <= p[1] <= bounds[3] for p in q):
                    cells += [([q[0], q[1], q[2]], None, None, None, rgb),
                              ([q[1], q[3], q[2]], None, None, None, rgb)]
        if cells:
            write_png(os.path.join(a.out, name + "_floor.png"), 800, 800,
                      render(cells + frame, V, 800, 800, overhead_view), 3)
        inside = [(pts, None, None, None, MATERIAL_COLOURS[m % len(MATERIAL_COLOURS)] if m >= 64 else (90, 90, 100))
                  for pts, m, vis in coll
                  if all(bounds[0] <= p[0] <= bounds[2] and bounds[1] <= p[1] <= bounds[3] for p in pts)]
        if inside:
            write_png(os.path.join(a.out, name + "_collision.png"), 800, 800,
                      render(inside + frame, V, 800, 800, overhead_view), 3)
    print("%s -> %s: %d triangles, %d texture(s), %d surface triangles, %d racing-line nodes" % (
        a.file, os.path.join(a.out, name + ".obj"), len(tris), n, len(coll), len(line)))
    return 0


def main(argv=None):
    p = argparse.ArgumentParser(prog="mm_model.py", description=__doc__.split("\n\n")[0])
    sub = p.add_subparsers(dest="cmd")
    for nm, fn, hp in (("chunks", cmd_chunks, "list the chunks of a data block"),
                       ("parts", cmd_parts, "list a character's parts"),
                       ("anims", cmd_anims, "list a character's animations and tracks")):
        s = sub.add_parser(nm, help=hp)
        s.add_argument("file")
        s.set_defaults(fn=fn)
    s = sub.add_parser("export", help="character as OBJ + MTL + textures + preview")
    s.add_argument("file")
    s.add_argument("--out", required=True)
    s.add_argument("--name")
    s.add_argument("--track", type=int, default=0)
    s.add_argument("--frame", type=int, default=0)
    s.add_argument("--no-preview", action="store_true")
    s.set_defaults(fn=cmd_export)
    s = sub.add_parser("strip", help="PNG strip of an animation track")
    s.add_argument("file")
    s.add_argument("--track", type=int, required=True)
    s.add_argument("--out", required=True)
    s.add_argument("--count", type=int, default=6)
    s.add_argument("--yaw", type=float, default=1.2)
    s.set_defaults(fn=cmd_strip)
    s = sub.add_parser("track", help="circuit: OBJ, collision, racing line, previews")
    s.add_argument("file")
    s.add_argument("--out", required=True)
    s.add_argument("--name")
    s.add_argument("--no-preview", action="store_true")
    s.set_defaults(fn=cmd_track)
    a = p.parse_args(argv)
    if not getattr(a, "fn", None):
        p.print_help()
        return 2
    try:
        return a.fn(a)
    except (InputError, OSError, struct.error, ValueError, KeyError, IndexError) as e:
        sys.stderr.write("error: %s\n" % e)
        return 2


if __name__ == "__main__":
    sys.exit(main())
