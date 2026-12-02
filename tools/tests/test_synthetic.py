"""Format tools on data built in memory: no game file needed.

  python3 -m unittest discover -s tools/tests -v
"""
import os
import struct
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), "reforged"))
import mung  # noqa: E402
import mm_model  # noqa: E402
import make_mod  # noqa: E402

GROUND_CELL = bytes((0, 16, 0, 0, 0, 0, 255, 0))


def chunk(ctype, count, payload):
    return struct.pack("<iII", ctype, count, 12 + len(payload)) + payload


def circuit(extra_blocks=()):
    """A one-block circuit: a 1500 x 1500 ground quad at z = 0 with a one-cell floor, and the
    tables the floor cell points into (one pattern each, two camera zones, two nodes)."""
    ground = make_mod.quad((0, 0, 0), (1500, 0, 0), (0, 1500, 0), (1500, 1500, 0),
                           (90, 120, 60), (0, 0, -4096))
    blk = make_mod.make_block((0, 0, 0), struct.pack("<HH", 20, 1) + ground, (1500, 1500, 10),
                              GROUND_CELL, (1500, 1500))
    blocks = (blk,) + tuple(extra_blocks)
    geo = chunk(0, len(blocks), b"".join(blocks))
    return (geo + chunk(4, 1, bytes(64)) + chunk(20, 1, bytes(64)) + chunk(21, 1, bytes(64))
            + chunk(5, 2, struct.pack("<hhHH", 1638, 3276, 0, 0) + struct.pack("<hhHH", 30000, 400, 4000, 0))
            + chunk(9, 2, bytes(40)) + chunk(14, 1, bytes(16)) + struct.pack("<i", -1) + bytes(12))


def vertices(data, r, kind):
    return [struct.unpack_from("<3h", data, r + 8 * i) for i in range(mm_model.TRACK_KINDS[kind][1])]


class CircuitReader(unittest.TestCase):
    def setUp(self):
        self.data = circuit()

    def test_blocks_and_grid(self):
        (b,) = mm_model.track_blocks(self.data)
        self.assertEqual(b["grid"], (1, 1, 1))
        self.assertEqual(b["position"], (0, 0, 0))
        self.assertEqual(b["floor_dims"], (1, 1))
        self.assertTrue(b["is_floor"])
        ((cell, recs),) = mm_model.grid_lists(self.data, b)
        self.assertEqual(cell, 0)
        self.assertEqual(len(recs), 1)
        self.assertEqual(vertices(self.data, recs[0][1], recs[0][0])[3], (1500, 1500, 0))
        self.assertEqual(mm_model.track_problems(self.data), [])

    def test_floor_fields(self):
        (b,) = mm_model.track_blocks(self.data)
        (c,) = mm_model.floor_grid(self.data, b)
        self.assertEqual((c["direction"], c["node"], c["b6"]), (16, 0, 255))
        self.assertEqual(mm_model.floor_to_world(b, 1500, 1500), (1500, 1500, 0))

    def test_floor_lookup(self):
        b, cell = make_mod.floor_below(self.data, 700, 700, -1)
        self.assertEqual(cell, GROUND_CELL)
        self.assertEqual(make_mod.floor_below(self.data, 700, 700, 5), (None, None))    # below it
        self.assertEqual(make_mod.floor_below(self.data, 1600, 700, -1), (None, None))  # beside it
        self.assertEqual(make_mod.surface_z(self.data, 700, 700), 0)

    def test_problems_are_found(self):
        bad = bytearray(self.data)
        b = mm_model.track_blocks(self.data)[0]
        bad[b["floor_table"] + 4] = 9                     # camera zone 9 of 2
        self.assertTrue(any("camera zone" in p for p in mm_model.track_problems(bytes(bad))))
        bad = bytearray(self.data)
        r = mm_model.grid_lists(self.data, b)[0][1][0][1]
        for i in range(4):
            struct.pack_into("<h", bad, r + 8 * i, 9000)  # polygon pushed out of its cell
        self.assertTrue(any("outside" in p for p in mm_model.track_problems(bytes(bad))))


class Edits(unittest.TestCase):
    def setUp(self):
        self.data = circuit()

    def test_box_add(self):
        blk, zt, under, n = make_mod.box_block(self.data, 500, 500, 300, 300, 200, (1, 2, 3), (4, 5, 6))
        out = make_mod.add_block(self.data, blk)
        bl = mm_model.track_blocks(out)
        self.assertEqual((len(bl), zt, under, n), (2, -200, 0, 10))
        ((r, kind, (tree,), total),) = mm_model.collision_volumes(out, bl[1])
        self.assertEqual((kind, total), (1, 4))
        self.assertEqual([f & 0x4F for _, _, f, _, _ in tree], [0x44, 0x45, 0x46, 0x4F])  # quad edges 0-3
        self.assertEqual([(fr, bk) for _, _, _, fr, bk in tree], [(0xFFFF, 1), (0xFFFF, 2), (0xFFFF, 3), (0xFFFF, 1)])
        self.assertEqual(bl[1]["position"], (500, 500, -200))
        self.assertEqual(mm_model.floor_grid(out, bl[1])[0], mm_model.floor_grid(out, bl[0])[0])
        self.assertEqual(mm_model.track_problems(out), [])
        before = [(t, c, self.data[o + 12:o + ln]) for t, c, o, ln in mung.data_chunks(self.data)][1:]
        after = [(t, c, out[o + 12:o + ln]) for t, c, o, ln in mung.data_chunks(out)][1:]
        self.assertEqual(before, after)                   # the other chunks are untouched
        b, cell = make_mod.floor_below(out, 650, 650, -300)
        self.assertEqual(b["index"], 1)                   # above the box: the box is the floor

    def test_box_without_collision(self):
        blk, *_ = make_mod.box_block(self.data, 500, 500, 300, 300, 200, (1, 2, 3), (4, 5, 6), solid=False)
        out = make_mod.add_block(self.data, blk)
        self.assertEqual(mm_model.collision_volumes(out, mm_model.track_blocks(out)[1]), [])

    def test_bad_tree_is_found(self):
        blk, *_ = make_mod.box_block(self.data, 500, 500, 300, 300, 200, (1, 2, 3), (4, 5, 6))
        out = bytearray(make_mod.add_block(self.data, blk))
        b = mm_model.track_blocks(bytes(out))[1]
        r = mm_model.collision_volumes(bytes(out), b)[0][0]
        struct.pack_into("<H", out, r + 0x44, 3)          # node 0's edge polygon: not a record
        self.assertTrue(any("edge polygon" in p for p in mm_model.track_problems(bytes(out))))

    def test_make_block_limits(self):
        with self.assertRaises(SystemExit):
            make_mod.make_block((0, 0, 0), b"", (2048, 10, 10), GROUND_CELL, (10, 10))

    def test_move(self):
        blk, *_ = make_mod.box_block(self.data, 500, 500, 300, 300, 200, (1, 2, 3), (4, 5, 6))
        data = make_mod.add_block(self.data, blk)
        out, n = make_mod.move_blocks(data, {1}, (100, -50, -30))
        self.assertEqual(n, 1)
        b0, b1 = mm_model.track_blocks(out)
        self.assertEqual(b1["position"], (600, 450, -230))
        m, t, p = b1["inverse"], b1["inverse_position"], b1["position"]
        self.assertEqual([(m[3 * i] * p[0] + m[3 * i + 1] * p[1] + m[3 * i + 2] * p[2]) // 4096 + t[i]
                          for i in range(3)], [0, 0, 0])  # the inverse frame still maps it home
        self.assertEqual(b1["corners"][0], (600, 450, -230))
        self.assertEqual(b0, mm_model.track_blocks(data)[0])
        self.assertEqual(mm_model.track_problems(out), [])

    def test_camera_zones(self):
        out, n = make_mod.camera_zones(self.data, 2.0, 4096 + 512)
        self.assertEqual(n, 2)
        rows = mm_model._chunk_rows(out, 5, 8, "<hhHH")
        self.assertEqual(rows[0], (3276, 6552, 4608, 0))
        self.assertEqual(rows[1][:3], (32767, 800, 8608))  # clamped to s16, yaw keeps 16 bits

    def test_colour_swap(self):
        block = bytes(range(64))
        self.assertEqual(make_mod.swap_rb(make_mod.swap_rb(block)), block)
        self.assertEqual(make_mod.swap_rb(struct.pack("<H", 0x001F)), struct.pack("<H", 0x7C00))


class Container(unittest.TestCase):
    def test_roundtrip(self):
        data = circuit()
        entries = [(bytes(2048), bytes(range(16)) * 2, data), (bytes(4096), b"", data[:100])]
        built = mung.build([0, 4], entries, [0x0102, 0x0203, 0x0304], {})
        m = mung.parse(built)
        self.assertEqual([tuple(b) for b in m["blocks"]], entries)
        self.assertEqual(m["tiles"], [0x0102, 0x0203, 0x0304])
        self.assertEqual(mung.build(m["version"], m["blocks"], m["tiles"], m["slack"]), built)
        self.assertEqual(len(built) % 2048, 0)

    def test_slack_kept(self):
        built = bytearray(mung.build([0, 4], [(b"", b"", b"abc")], [], {}))
        built[2048 + 10] = 7                              # non-zero padding after the data
        m = mung.parse(bytes(built))
        self.assertIn("00_data", m["slack"])
        self.assertEqual(mung.build(m["version"], m["blocks"], m["tiles"], m["slack"]), bytes(built))


class FieldTrace(unittest.TestCase):
    def test_summary(self):
        import contextlib, io, json, tempfile
        sys.path.insert(0, os.path.join(os.path.dirname(HERE), "re"))
        import fields
        base = 0x8015D9F0
        writes = [[base + 0x120, 4, 1300 + k, 0x8008FC5C, 0x800903A4, k, 0x8008EC98] for k in range(5)]
        writes.append([base + 0x13E, 2, 0xFFFF, 0x80049000, 0x80049010, 0, 0x8008E1A0])   # SDK copy
        writes.append([base + 0xDC4, 4, 1, 0x8008FC5C, 0x800903A4, 0, 0])                   # next racer
        samples = [{"t": 0, "racers": [bytes(0xDC4).hex()]}]
        with tempfile.NamedTemporaryFile("w", suffix=".json", delete=False) as fh:
            json.dump({"racers": [base, 0, 0, 0, 0, 0, 0, 0], "slot": 0, "size": 0xDC4,
                       "samples": samples, "writes": writes}, fh)
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            fields.main(["summary", fh.name, "--no-disc"])
        os.unlink(fh.name)
        lines = out.getvalue().splitlines()
        self.assertEqual(len(lines), 2)                       # the next racer's write is ignored
        self.assertTrue(lines[0].startswith("+120 w4  n=5"))
        self.assertIn("min 1300", lines[0])
        self.assertIn("max 1304", lines[0])
        self.assertTrue(lines[1].startswith("+13E w2"))
        self.assertIn("min -1", lines[1])                     # stored as a signed half
        self.assertIn("8008E1A0", lines[1])                   # credited to the caller of the copy


class SaveProfile(unittest.TestCase):
    """A memory card built in memory: directory frame 1 holds the save, block 1 its data."""

    def setUp(self):
        sys.path.insert(0, os.path.join(os.path.dirname(HERE), "re"))
        import save
        self.save = save
        card = bytearray(128 * 1024)
        struct.pack_into("<IIH", card, 0x80, 0x51, 8192, 0xFFFF)
        card[0x80 + 10:0x80 + 30] = save.FILE_NAME
        self.card = save.with_profile(bytes(card), bytes(1080))

    def test_checksum_text(self):
        self.assertEqual(self.save.checksum_text(bytes([0x12, 0x02])), b"10")
        self.assertEqual(self.save.checksum_text(bytes([0xC0])), b"ffffffc0")   # signed, as the game

    def test_unlock_rules_and_roundtrip(self):
        save = self.save
        data, stored = save.profile(self.card)
        self.assertEqual(stored, save.checksum_text(data))
        self.assertFalse(any(save.unlocks(data).values()))
        data = bytearray(data)
        for c in range(4, 8):                                  # group 4-7 in mode 2
            save.set_flag(data, 2, 5, c, 1)
        save.set_flag(data, 2, 5, 40, 2)
        self.assertEqual(save.flag(data, 2, 5, 40), 2)
        o = 0x14 + 2 * 144 + 5 * 12 + 8                        # circuit 40 = word 2, bits 16-17
        self.assertEqual(bytes(data[o:o + 4]), struct.pack("<I", 2 << 16))
        u = save.unlocks(bytes(data))
        self.assertTrue(u["character 8"])
        self.assertFalse(u["character 9"] or u["circuit 33"] or u["feature 8"])
        for c in range(0, 4):                                  # group 0-3 by another character
            save.set_flag(data, 0, 11, c, 1)
        self.assertTrue(save.unlocks(bytes(data))["circuit 33"])
        for c in range(1, 5):                                  # mode 1 does not count
            save.set_flag(data, 1, 0, 8 + c, 1)
        self.assertFalse(save.unlocks(bytes(data))["circuit 34"])
        card2 = save.with_profile(self.card, bytes(data))
        data2, stored2 = save.profile(card2)
        self.assertEqual(data2, bytes(data))
        self.assertEqual(stored2, save.checksum_text(data2))
        self.assertEqual(card2[:8192], self.card[:8192])       # directory untouched



class JointRotation(unittest.TestCase):
    def test_game_matrix(self):
        """mm_model.rotate is the matrix 0x80048FAC builds: Rz(-z) * Rx(-x) * Ry(-y)."""
        import math
        for rx, ry, rz in ((10, 40, -70), (100, -3, 55), (0, 64, 0)):
            x, y, z = (a * math.pi / 128 for a in (rx, ry, rz))
            sx, cx, sy, cy, sz, cz = math.sin(x), math.cos(x), math.sin(y), math.cos(y), math.sin(z), math.cos(z)
            m = [[cz * cy + sz * sy * sx, sz * cx, -cz * sy + sz * cy * sx],
                 [-sz * cy + cz * sy * sx, cz * cx, sz * sy + cz * cy * sx],
                 [cx * sy, -sx, cx * cy]]
            p = (100, -50, 30)
            want = [sum(m[i][k] * p[k] for k in range(3)) for i in range(3)]
            for a, b in zip(mm_model.rotate(p, rx, ry, rz), want):
                self.assertAlmostEqual(a, b, places=6)

if __name__ == "__main__":
    unittest.main()
