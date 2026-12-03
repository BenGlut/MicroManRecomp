#!/usr/bin/env python3
"""Render the models of VEHICLES.MNG (chunk type 0, no animation tracks, flat kinds 0/16/1/17).

  python3 tools/reforged/vehicle_view.py UNPACKED_DIR OUT_DIR

UNPACKED_DIR comes from `tools/mung.py unpack VEHICLES.MNG --out DIR`. One PNG per block and
view angle is written to OUT_DIR (keep it outside the repository: the images are game derived).
Existing mm_model behaviour is untouched; this only reuses its readers.
"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import mm_model as M  # noqa: E402

FLAT = {0: 3, 16: 3, 1: 4, 17: 4}          # kind -> vertices (F3 / F4)
SIZE = {k: M.MESH_DRAW_KINDS[k][0] for k in M.MESH_DRAW_KINDS}


def model_chunk0(data):
    for t, cnt, off, ln in M.data_chunks(data):
        if t == 0:
            return off + 12
    raise M.InputError("no chunk 0")


def part_tris(data, start, end):
    """Triangles of one part: (points, uv, clut, tpage, rgb). Handles every kind of MESH_DRAW_KINDS
    whose vertices sit at the start of the record (all of them in these models)."""
    out, q = [], start
    while q < end:
        kind, n = struct.unpack_from("<HH", data, q)
        q += 4
        if (kind, n) == (0xFFFF, 0xFFFF):
            break
        size = SIZE[kind]
        for k in range(n):
            r = q + k * size
            if kind in M.KINDS:
                one = bytearray(struct.pack("<HH", kind, 1)) + data[r:r + size] + b"\xff\xff\xff\xff"
                prims, _ = M.primitives(bytes(one), 0, len(one))
                v, uv, clut, tp = prims[0]
                out.append((list(v), uv, clut, tp, None))
            elif kind in FLAT:
                nv = FLAT[kind]
                v = [struct.unpack_from("<hhh", data, r + 8 * i) for i in range(nv)]
                c = tuple(data[r + 8 * nv:r + 8 * nv + 3])
                out.append((v[:3], None, 0, 0, c))
                if nv == 4:
                    out.append(([v[1], v[2], v[3]], None, 0, 0, c))
            elif kind == 20:                      # lit gouraud triangle: flat colour read at +48 (layout guess)
                v = [struct.unpack_from("<hhh", data, r + 8 * i) for i in range(3)]
                out.append((v, None, 0, 0, tuple(data[r + 48:r + 51])))
            # other kinds: skipped
        q += n * size
    return out


def view(axes, yaw, pitch):
    import math
    cy, sy, cp, sp = math.cos(yaw), math.sin(yaw), math.cos(pitch), math.sin(pitch)

    def f(p):
        x, y, z = (p[axes[0][0]] * axes[0][1], p[axes[1][0]] * axes[1][1], p[axes[2][0]] * axes[2][1])
        y = -y
        x, z = x * cy + z * sy, -x * sy + z * cy
        return x, y * cp - z * sp, y * sp + z * cp
    return f


def main(folder, out):
    os.makedirs(out, exist_ok=True)
    for e in range(7):
        data = M.read(os.path.join(folder, "%02d_data.bin" % e))
        P = model_chunk0(data)
        tab, _ = M.part_table(data, P)
        tris = []
        for o, pid, en in tab:
            tris += part_tris(data, P + o, P + en)
        V = M.vram_for(folder, e)
        # lit and flat parts keep rgb; textured ones use the VRAM
        for name, axes, yaw, pitch in (("a", ((0, 1), (1, 1), (2, 1)), 0.6, 0.4),
                                       ("b", ((0, 1), (2, 1), (1, -1)), 0.6, 0.4),
                                       ("c", ((0, 1), (1, 1), (2, 1)), 2.4, 0.4),
                                       ("d", ((0, 1), (2, 1), (1, -1)), 2.4, 0.4)):
            M.write_png(os.path.join(out, "veh%d_%s.png" % (e, name)), 320, 380,
                        M.render(tris, V, view=view(axes, yaw, pitch)), 3)
        print("block", e, len(tris), "triangles")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
