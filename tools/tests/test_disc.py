"""Format tools against the player's own disc (skipped when it is not there).

The data track is found in disc/ (".. (Track 1).bin") or given with MM_TRACK1. Nothing read
from the disc is written anywhere except a temporary folder that is removed.

  python3 -m unittest discover -s tools/tests -v
"""
import glob
import hashlib
import os
import shutil
import struct
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.dirname(HERE))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), "reforged"))
import mung  # noqa: E402
import mm_model  # noqa: E402
import make_mod  # noqa: E402

TRACK1 = os.environ.get("MM_TRACK1") or next(iter(glob.glob(os.path.join(REPO, "disc", "*Track 1*.bin"))), None)
MOVING_FLOOR = {"TRAIN1"}  # raced on a moving train (chunk 12): no fixed floor under the line
_cache = {}


def disc():
    if "disc" not in _cache:
        d = make_mod.Disc(TRACK1)
        _cache["disc"] = d
        _cache["files"] = sorted(d.files())
    return _cache["disc"], _cache["files"]


def read(path):
    d, files = disc()
    for p, lba, size in files:
        if p == path:
            return d.read(lba, size)
    raise KeyError(path)


def circuits():
    return [p for p, _, _ in disc()[1] if p.endswith(".GT")]


@unittest.skipUnless(TRACK1 and os.path.exists(TRACK1), "the game's data track is not here")
class Disc(unittest.TestCase):
    def test_every_mung_file_rebuilds_byte_identical(self):
        n = 0
        for p, _, _ in disc()[1]:
            if not p.endswith((".MNG", ".GC", ".GT", ".TT")):
                continue
            data = read(p)
            if data[:4] != b"MUNG":
                continue
            with self.subTest(p):
                m = mung.parse(data, p)
                self.assertEqual(mung.build(m["version"], m["blocks"], m["tiles"], m["slack"]), data)
                n += 1
        self.assertGreater(n, 90)

    def test_all_circuits_consistent(self):
        names = circuits()
        self.assertEqual(len(names), 41)
        for p in names:
            for e, blk in enumerate(mung.parse(read(p), p)["blocks"]):
                with self.subTest(p, entry=e):
                    data = blk[2]
                    self.assertEqual(mm_model.track_problems(data), [])
                    self.assertGreater(len(mm_model.track_records(data)), 2000)
                    mats = len(mm_model.materials(data))
                    for kind, r in mm_model.track_records(data):
                        self.assertLess(mm_model.surface(data, kind, r)[1], max(mats, 1))

    def test_flat_polygon_kinds_are_exported(self):
        """Kinds 0 and 4 are drawn flat-colour (PolysTransform), so the track export keeps them."""
        p = next(x for x in circuits() if x.endswith("/BATH.GT"))
        data = mung.parse(read(p), p)["blocks"][0][2]
        recs = mm_model.track_records(data)
        n0 = sum(k == 0 for k, _ in recs)
        n4 = sum(k == 4 for k, _ in recs)
        self.assertEqual((n0, n4), (1112, 670))
        tris = mm_model.track_polygons(data)
        flat = [t for t in tris if t[4] is not None]
        self.assertEqual(len(tris), sum(1 if mm_model.TRACK_KINDS[k][1] == 3 else 2 for k, _ in recs))
        self.assertGreaterEqual(len(flat), n0 + 2 * n4)       # every kind 0/4 polygon, as flat colour
        for k, r in recs:
            if k in (0, 4):
                self.assertIn(data[r + 15], (0x28, 0x2A) if k else (0x20, 0x22))

    def test_floor_under_the_racing_line(self):
        found = agree = total = 0
        for p in circuits():
            name = os.path.basename(p)[:-3]
            data = mung.parse(read(p), p)["blocks"][0][2]
            line = mm_model.racing_line(data)
            hits = 0
            for node in line:
                _, cell = make_mod.floor_below(data, node["x"], node["y"], node["z"] - 30)
                if cell is None:
                    continue
                hits += 1
                d = (cell[2] - node["index"]) % len(line)
                agree += cell[2] != 255 and min(d, len(line) - d) <= 2
            if name not in MOVING_FLOOR:
                with self.subTest(name):
                    self.assertGreaterEqual(hits, 0.95 * len(line))
            found += hits
            total += len(line)
        self.assertGreaterEqual(agree, 0.85 * total)      # cell byte 2 = the nearest node

    def test_camera_zones(self):
        import math
        for p in circuits():
            for a, b, yaw, pad in mm_model._chunk_rows(mung.parse(read(p), p)["blocks"][0][2], 5, 8, "<hhHH"):
                with self.subTest(p):
                    self.assertEqual(pad, 0)
                    self.assertTrue(2000 <= math.hypot(a, b) <= 12000)
                    self.assertTrue(0 < math.degrees(math.atan2(a, b)) < 90)

    def test_race_settings_every_circuit(self):
        for p in circuits():
            for entry in mung.parse(read(p), p)["blocks"]:
                rows = [c for c in mung.data_chunks(entry[2]) if c[0] == 18]
                with self.subTest(p):
                    self.assertEqual([(c[1], c[3]) for c in rows], [(44, 12 + 44 * 4)])
                    raw = struct.unpack_from("<44i", entry[2], rows[0][2] + 12)
                    game = [make_mod.tuning_to_game(v, k) for v, k in zip(raw, make_mod.TUNING_TYPES)]
                    self.assertTrue(1000 <= game[1] <= 5000)          # base top speed
                    self.assertEqual(game[4], 91)                     # acceleration / turn rate
                    self.assertTrue(2048 <= game[35] <= 8192)        # AI speed factor
                    for v, k in zip(game, make_mod.TUNING_TYPES):     # writable back exactly
                        self.assertEqual(make_mod.tuning_to_game(make_mod.tuning_to_disc(v, k), k), v)

    def test_power_up_table(self):
        """The 5 power-up records (GAME.BIN 0x800BF0F8, 24 bytes): durations and effect
        functions as read in batch 16."""
        sys.path.insert(0, os.path.join(os.path.dirname(HERE), "re"))
        import funcs
        game = next((b, img) for n, b, img in funcs.segments(TRACK1) if n == "GAME.BIN")
        base, img = game
        durations, effects = [], []
        for t in range(5):
            w0, = struct.unpack_from("<I", img, 0x800BF0F8 - base + 24 * t)
            fn, = struct.unpack_from("<I", img, 0x800BF0F8 - base + 24 * t + 0x14)
            durations.append((w0 >> 5) & 0xFFFF)
            effects.append(fn)
        self.assertEqual(durations, [10000, 10000, 15000, 10000, 5000])
        self.assertEqual(effects, [0x800AF864, 0x800AF90C, 0x800AF988, 0x800AFA14, 0x800AFA9C])

    def test_charge_attacks(self):
        """Charge attack records (GAME.BIN 0x800BF170 + char * 176 + attack * 88 + level * 20):
        every one has a duration and an area; V4's first attack locks 1 / 3 / 3 / 5 targets."""
        sys.path.insert(0, os.path.join(os.path.dirname(HERE), "re"))
        import funcs
        base, img = next((b, i) for n, b, i in funcs.segments(TRACK1) if n == "GAME.BIN")
        for c in range(12):
            for v in range(2):
                for lv in range(4):
                    o = 0x800BF170 - base + c * 176 + v * 88 + lv * 20
                    w0, radius = struct.unpack_from("<Ih", img, o)
                    with self.subTest(character=c, attack=v, level=lv + 1):
                        self.assertGreater((w0 >> 5) & 0xFFFF, 0)
                        self.assertGreater(radius, 0)
        targets = [struct.unpack_from("<I", img, 0x800BF170 - base + lv * 20 + 16)[0] & 15 for lv in range(4)]
        self.assertEqual(targets, [1, 3, 3, 5])

    def test_control_state_table(self):
        """The racers' control states (GAME.BIN 0x800BE098, 57 x {info, enter, update, exit}):
        every pointer is game code or 0, and a few entries read in batch 20."""
        sys.path.insert(0, os.path.join(os.path.dirname(HERE), "re"))
        import funcs
        base, img = next((b, i) for n, b, i in funcs.segments(TRACK1) if n == "GAME.BIN")
        rows = [struct.unpack_from("<4I", img, 0x800BE098 - base + 16 * i) for i in range(57)]
        for i, (info, *fns) in enumerate(rows):
            with self.subTest(state=i):
                self.assertIn(info & 0xFFFF, (0xFFFF, 1000))
                for f in fns:
                    self.assertTrue(f == 0 or 0x80010000 <= f < 0x80049000 or 0x80084B40 <= f < 0x800C1B60)
        self.assertEqual(rows[0][1], 0x800A30E8)                 # RacerPlaceOnTrack
        self.assertEqual((rows[29][1], rows[29][3]), (0x800B17A4, 0x800B2918))

    def test_control_state_rules(self):
        """The event rules of the control state machine (GAME.BIN 0x800BDF78, batch 28):
        {event, from state, from group, to state}; the group is the game mode."""
        sys.path.insert(0, os.path.join(os.path.dirname(HERE), "re"))
        import funcs
        base, img = next((b, i) for n, b, i in funcs.segments(TRACK1) if n == "GAME.BIN")
        self.assertEqual(struct.unpack_from("<I", img, 0x800BE43C - base)[0], 0x800BDF78)
        rules, o = [], 0x800BDF78 - base
        while struct.unpack_from("<I", img, o)[0] != 0xFFFFFFFF:
            rules.append(tuple(img[o:o + 4]))
            o += 4
        self.assertEqual(len(rules), 71)
        self.assertIn((6, 255, 2, 9), rules)       # back to racing, CHALLENGE -> state 9
        self.assertIn((36, 255, 255, 49), rules)   # RacerStun -> stunned
        self.assertIn((13, 255, 255, 14), rules)   # AttackStart -> attack
        self.assertIn((3, 255, 255, 56), rules)    # end of race
        self.assertIn((0, 6, 2, 9), rules)         # countdown over, CHALLENGE

    def test_attack_modules(self):
        """SA_BIN.MNG: one code module per character (batch 29); TWISTER sends event 23
        (state 29), MAW MAW the stun event 36 with the stun effect 63."""
        sys.path.insert(0, os.path.join(os.path.dirname(HERE), "re"))
        import mngcode
        mods = mngcode.modules(TRACK1, "SA")
        self.assertEqual(len(mods), 12)
        self.assertEqual([struct.unpack_from("<I", p, 0)[0] for i, p in mods], list(range(23, 35)))
        twister = set(mngcode.calls(mods[2][1]))
        self.assertIn((0x800A448C, 23), twister)
        maw = set(mngcode.calls(mods[7][1]))
        self.assertIn((0x800A448C, 36), maw)
        self.assertIn((0x800AB908, 63), maw)
        self.assertEqual(len(mngcode.modules(TRACK1, "DOB")), 32)
        # linked at 0x800C9878: TWISTER's effects 37-40 have their callbacks in its module
        self.assertEqual(sorted(mngcode.effects(TRACK1, mods[2][1])), [37, 38, 39, 40])
        self.assertEqual(mngcode.effects(TRACK1, mods[2][1])[37]["start"], 0x800CB2D8)

    def test_attack_functions(self):
        """Each charge attack has an entry function in its character's SA module (pointer after
        the four level records, GAME.BIN 0x800BF170 + c * 176 + attack * 88 + 80); the effects it
        attaches say which effect belongs to which attack (batch 33)."""
        sys.path.insert(0, os.path.join(os.path.dirname(HERE), "re"))
        import mngcode
        mods = dict(mngcode.modules(TRACK1, "SA"))
        got = {}
        for c, v, fn in mngcode.attack_functions(TRACK1):
            self.assertTrue(0x800C9880 <= fn < mngcode.LINK + len(mods[c]))
            got[(c, v)] = sorted(set(mngcode.attached_by(mods[c], fn)))
        want = {(0, 1): [32], (0, 2): [30], (1, 1): [23], (1, 2): [21], (2, 1): [39], (2, 2): [37],
                (3, 1): [24], (3, 2): [25], (4, 1): [46], (4, 2): [48], (5, 1): [59], (5, 2): [58],
                (6, 1): [50], (6, 2): [53], (7, 1): [43], (7, 2): [45], (8, 1): [34], (8, 2): [35],
                (9, 1): [42], (9, 2): [41], (10, 1): [54], (10, 2): [56], (11, 1): [26], (11, 2): [28]}
        self.assertEqual(got, want)

    def test_circuit_objects(self):
        """Chunk 1 of a .GT = circuit objects {u16 type, u16 size}; types with code map to
        DOB_BIN modules through the EXE table 0x800655A8 (batch 32)."""
        sys.path.insert(0, os.path.join(os.path.dirname(HERE), "re"))
        import describe
        g = describe.Game(TRACK1)
        base, img = g.seg["EXE"]
        table = struct.unpack_from("<69b", img, 0x800655A8 - base)
        d = make_mod.Disc(TRACK1)
        lba, size = d.find("/MANIACS/TRACK/GREENHOU.GT")
        data = mung.parse(d.read(lba, size))["blocks"][0][2]
        t, cnt, off, ln = next(c for c in mung.data_chunks(data) if c[0] == 1)
        types, k = [], off + 12
        for _ in range(cnt):
            ty, sz = struct.unpack_from("<HH", data, k)
            types.append(ty)
            k += sz
        self.assertEqual(sorted(set(types)), [11, 13, 37, 50])
        self.assertEqual(sorted({table[x] for x in types if table[x] >= 0}), [26])
        self.assertEqual((table[13], table[55], table[57]), (-1, 19, 19))

    def test_object_modules(self):
        """DOB modules: types per module (EXE table), the five callbacks per type (GAME.BIN
        0x800BF9C8 rows) and the circuits using them (batch 34)."""
        sys.path.insert(0, os.path.join(os.path.dirname(HERE), "re"))
        import mngcode
        types = mngcode.object_types(TRACK1)
        self.assertEqual(sorted(types), list(range(32)))      # every module has a type
        self.assertEqual(types[17], [2, 43])
        self.assertEqual(types[19], [55, 57, 58])
        slots = dict(zip(mngcode.OBJECT_SLOTS, mngcode.object_slots(TRACK1, 2)))
        self.assertEqual((slots["create"], slots["tick"], slots["draw"], slots["destroy"]),
                         (0x800CA1C8, 0x800C9C50, 0x800CA214, 0))
        use = mngcode.circuit_objects(TRACK1)
        self.assertEqual(use["LASER"][2], 19)
        self.assertEqual(use["TRAIN1"][5], 1)
        for ty in (26, 27, 49):                 # modules 2, 9, 23: no circuit uses them
            self.assertFalse(any(ty in c for c in use.values()))
        # type 2's create returns the next record: a0 + size - 4 (0x800CA200: addiu v0,s0,20)
        mods = dict(mngcode.modules(TRACK1, "DOB"))
        k = 0x800CA200 - mngcode.LINK
        self.assertEqual(struct.unpack_from("<I", mods[17], k)[0], 0x26020014)

    def test_ghost_files(self):
        """.TT = two ghost laps: chunk 0 of 24008 bytes = 8-byte header {u16 index, u16 count, u32
        flags} + up to 2400 samples of 80 bits (batch 44, formats/ghost.md); the game's field table
        and sample size are in GAME.BIN."""
        sys.path.insert(0, os.path.join(os.path.dirname(HERE), "re"))
        import content
        import describe
        d = make_mod.Disc(TRACK1)
        names = [c["file"] for c in content.circuits(content.Exe(TRACK1))]
        fields = [(0, 13), (13, 13), (26, 13), (39, 5), (44, 5), (49, 5), (54, 8), (62, 7), (69, 6),
                  (75, 4), (79, 1)]
        entries = 0
        for nm in names:
            try:
                lba, size = d.find("/MANIACS/TRACK/%s.TT" % nm)
            except BaseException:
                self.assertIn(nm, ("BONUS1", "BONUS2", "BONUS3", "BONUS4"))
                continue
            m = mung.parse(d.read(lba, size))
            self.assertEqual(len(m["blocks"]), 2)
            for _, _, data in m["blocks"]:
                t, cnt, off, ln = mung.data_chunks(data)[0]
                self.assertEqual((t, cnt, ln), (0, 1, 24020))
                p = data[off + 12:off + ln]
                n = struct.unpack_from("<H", p, 2)[0]
                self.assertTrue(0 < n <= 2400)
                xs = [(int.from_bytes(p[8 + 10 * i:18 + 10 * i], "little")) & 0x1FFF for i in range(n)]
                step = [min((b - a) % 8192, (a - b) % 8192) for a, b in zip(xs, xs[1:])]
                self.assertGreater(sum(v <= 40 for v in step) / len(step), 0.99)   # x moves smoothly
                entries += 1
        self.assertEqual(entries, 74)
        self.assertEqual(sum(w for _, w in fields), 80)
        # code facts: the sample size 10 (divide by 0xCCCCCCCD) and the first field widths
        g = describe.Game(TRACK1)
        self.assertEqual(g.word("GAME.BIN", 0x800B7F24) & 0xFFFF, 0xCCCC)
        self.assertEqual(g.word("GAME.BIN", 0x800B7F28) & 0xFFFF, 0xCCCD)

    def test_collision_constants(self):
        """Batch 45: the push strengths 700 / 1800, the knock kinds 32-34 / 26-29 and event 17 in
        RacerCollide are immediates of the code (collisions.md)."""
        sys.path.insert(0, os.path.join(os.path.dirname(HERE), "re"))
        import describe
        g = describe.Game(TRACK1)
        w = lambda a: g.word("GAME.BIN", a)
        self.assertEqual(w(0x8008CEF0), 0x240602BC)      # addiu a2,zero,700
        self.assertEqual(w(0x8008CEF4), 0x24060708)      # addiu a2,zero,1800
        self.assertEqual(w(0x8008CF00), 0x28421000)      # slti v0,v0,4096: meter threshold
        self.assertEqual(w(0x8008CFEC), 0x24020020)      # kind 32
        self.assertEqual(w(0x8008D004), 0x24020022)      # kind 34
        self.assertEqual(w(0x8008C0E0), 0x24050011)      # RacerControlStateLow(racer, 17)
        self.assertEqual(w(0x8008C078), 0x24050006)      # ... and 6 on leaving

    def test_describe_tool(self):
        """describe.py reports the facts of functions read by hand (batches 20-22)."""
        sys.path.insert(0, os.path.join(os.path.dirname(HERE), "re"))
        import describe
        g = describe.Game(TRACK1)
        t = describe.text(describe.describe(g, "GAME.BIN", 0x800B17A4))       # State29Enter
        self.assertIn("AnimPlay(a1=24,a2=1,a3=25)", t)
        self.assertIn("flags +0x31C set 0x1800000", t)
        t = describe.text(describe.describe(g, "EXE", 0x8002710C))            # ModelSetShade
        self.assertIn("NodeTreeWalk(a1=&0x80027190)", t)
        t = describe.text(describe.describe(g, "GAME.BIN", 0x800948C4))
        self.assertIn("stores a0+0x37C", t)                                   # through a copy of a0
        self.assertIn("jump table", t)

    def test_circuit_music(self):
        """Every circuit's music (GAME.BIN table) is a channel that holds XA audio in its file:
        the sector subheaders (file 1, channel, submode audio) of MUSIC1/2.XA."""
        sys.path.insert(0, os.path.join(os.path.dirname(HERE), "re"))
        import content
        d = make_mod.Disc(TRACK1)
        audio = {}
        for f in content.MUSIC_FILES:
            lba, size = d.find("/MANIACS/" + f.split("\\")[-1].split(";")[0])
            counts = [0] * 8
            for i in range(size // 2048):
                d.fh.seek((lba + i) * 2352 + 16)
                fn, ch, sm, coding = d.fh.read(4)
                if sm & 0x04 and fn == 1:
                    counts[ch] += 1
            audio[f] = counts
        music = content.circuit_music(TRACK1)
        self.assertEqual(len(music), 41)
        for i, (f, ch) in enumerate(music):
            with self.subTest(circuit=i):
                self.assertGreater(audio[f][ch], 500)

    def test_content_tables(self):
        sys.path.insert(0, os.path.join(os.path.dirname(HERE), "re"))
        import content
        exe = content.Exe(TRACK1)
        disc = make_mod.Disc(TRACK1)
        names = {p for p, lba, size in disc.files()}
        rows = content.circuits(exe)
        self.assertEqual(len(rows), 41)
        for r in rows:
            with self.subTest(r["file"]):
                self.assertTrue("/MANIACS/TRACK/%s.GT" % r["file"] in names, r["file"])
                # ghost laps for the 37 race circuits only, none for the 4 bonus circuits
                self.assertEqual("/MANIACS/TRACK/%s.TT" % r["file"] in names, r["index"] < 37, r["file"])
                self.assertLess(r["set"], 4)
        self.assertEqual(rows[3]["file"], "GREENHOU")
        for path in content.character_sets(exe):
            self.assertTrue(path.split(";")[0].replace("\\", "/") in names, path)
        self.assertEqual(len(content.characters(exe)), 12)

    def test_function_inventory(self):
        sys.path.insert(0, os.path.join(os.path.dirname(HERE), "re"))
        import funcs
        segs = funcs.segments(TRACK1)
        for name, base, img in segs:
            if name == "EXE":
                continue
            for i in range(len(img) // 4):
                x = struct.unpack_from("<I", img, 4 * i)[0]
                if x >> 26 == 3:
                    funcs._EXTRA.add((base & 0xF0000000) | ((x & 0x3FFFFFF) << 2))
        starts = {name: set(funcs.functions(base, img)[0]) for name, base, img in segs}
        game = sum(len([s for s in v if not (k == "EXE" and s >= funcs.LIB_START)]) for k, v in starts.items())
        self.assertTrue(1500 < game < 2500)
        for (seg, pc), f in funcs.load_symbols().items():
            with self.subTest(f["name"]):
                self.assertTrue(pc in starts[seg], "%s 0x%08X is not a function start" % (seg, pc))

    def test_characters_load(self):
        n = 0
        for p, _, _ in disc()[1]:
            if not p.endswith(".GC"):
                continue
            for e, blk in enumerate(mung.parse(read(p), p)["blocks"]):
                if not any(c[0] == 2 for c in mung.data_chunks(blk[2])):
                    continue
                with self.subTest(p, entry=e):
                    self.assertGreater(len(mm_model.load_model(blk[2])), 50)
                    n += 1
        self.assertGreater(n, 10)

    def test_character_parts_match_mesh_draw(self):
        """Every part list of every .GC model walks with the record sizes of the game's mesh
        drawer and ends on its FFFF FFFF marker; the exporter's sizes agree."""
        for k, (size, _, _) in mm_model.KINDS.items():
            self.assertEqual(mm_model.MESH_DRAW_KINDS[k][0], size)
        parts = 0
        for p, _, _ in disc()[1]:
            if not p.endswith(".GC"):
                continue
            for e, blk in enumerate(mung.parse(read(p), p)["blocks"]):
                data = blk[2]
                if not any(c[0] == 2 for c in mung.data_chunks(data)):
                    continue
                P = mm_model.model_chunk(data)
                table, _ = mm_model.part_table(data, P)
                for off, pid, end in table:
                    q = P + off
                    while True:
                        kind, n = struct.unpack_from("<HH", data, q)
                        q += 4
                        if (kind, n) == (0xFFFF, 0xFFFF):
                            break
                        with self.subTest(p, entry=e, part=pid):
                            self.assertIn(kind, mm_model.MESH_DRAW_KINDS)
                        q += n * mm_model.MESH_DRAW_KINDS[kind][0]
                    self.assertLessEqual(q, P + end)
                    parts += 1
        self.assertGreater(parts, 100)

    def test_animation_keys_layout(self):
        """Keys start at the track offset as {u8 rx, ry, rz, s8 x, y, z} (AnimApply): over
        every track of every model the 3 angle bytes move much more per frame than the 3
        offsets, and every animation points inside the track table."""
        steps = [[] for _ in range(6)]
        for p, _, _ in disc()[1]:
            if not p.endswith(".GC"):
                continue
            for blk in mung.parse(read(p), p)["blocks"]:
                data = blk[2]
                if not any(c[0] == 2 for c in mung.data_chunks(data)):
                    continue
                P = mm_model.model_chunk(data)
                _, _, toff = struct.unpack_from("<III", data, P)
                tracks = mm_model.anim_tracks(data, P, toff)
                for first, n in mm_model.animations(data, P):
                    self.assertLessEqual(first + n, len(tracks))
                for o, _, n in tracks:
                    n &= 0xFF
                    for j in range(12):
                        keys = [data[P + o + (j * n + f) * 6:P + o + (j * n + f) * 6 + 6] for f in range(n)]
                        for k in range(6):
                            steps[k] += [min((b[k] - a[k]) % 256, (a[k] - b[k]) % 256)
                                         for a, b in zip(keys, keys[1:])]
        self.assertGreater(len(steps[0]), 10000)
        mean = [sum(s) / len(s) for s in steps]
        self.assertGreater(min(mean[:3]), 3 * max(mean[3:]))


@unittest.skipUnless(TRACK1 and os.path.exists(TRACK1), "the game's data track is not here")
class Mods(unittest.TestCase):
    """Every sandbox edit, end to end: package written, same size, manifest right, re-read."""

    def setUp(self):
        self.tmp = tempfile.mkdtemp()

    def tearDown(self):
        shutil.rmtree(self.tmp)

    def build(self, path, *edit):
        args = ["--track1", TRACK1, "--file", path, "--build", self.tmp] + list(edit)
        self.assertEqual(make_mod.main(args), 0)
        pid = os.listdir(os.path.join(self.tmp, "mods", "installed"))[0]
        pdir = os.path.join(self.tmp, "mods", "installed", pid, "0.1.0")
        main = sorted(os.listdir(os.path.join(pdir, "assets")))[0]   # 00_<lba>.bin: the edited file
        with open(os.path.join(pdir, "assets", main), "rb") as fh:
            new = fh.read()
        with open(os.path.join(pdir, "manifest.toml")) as fh:
            man = fh.read()
        orig = read(path)
        lba = next(l for p, l, _ in disc()[1] if p == path)
        self.assertEqual(len(new), len(orig))
        self.assertNotEqual(new, orig)
        self.assertIn('offset = %d' % (lba * 2048), man)
        self.assertIn('sha256 = "%s"' % hashlib.sha256(new).hexdigest(), man)
        self.assertIn('expected_sha256 = "%s"' % hashlib.sha256(orig).hexdigest(), man)
        shutil.rmtree(os.path.join(self.tmp, "mods"))
        return mung.parse(new, path), mung.parse(orig, path)

    def test_box_add(self):
        new, old = self.build("/MANIACS/TRACK/GREENHOU.GT", "--edit", "box-add", "--at", "16900", "19650",
                              "--size", "500", "600", "200")
        for nb, ob in zip(new["blocks"], old["blocks"]):
            blocks = mm_model.track_blocks(nb[2])
            self.assertEqual(len(blocks), len(mm_model.track_blocks(ob[2])) + 1)
            self.assertEqual(mm_model.track_problems(nb[2]), [])
            ((r, kind, (tree,), total),) = mm_model.collision_volumes(nb[2], blocks[-1])
            self.assertEqual((kind, total, len(tree)), (1, 4, 4))   # one solid region, 4 edges
            self.assertEqual(nb[0], ob[0])                # textures untouched

    def test_block_move(self):
        new, old = self.build("/MANIACS/TRACK/GREENHOU.GT", "--edit", "block-move", "--block", "15",
                              "--dx", "6940", "--dy", "4947", "--dz", "41")
        nb, ob = mm_model.track_blocks(new["blocks"][0][2]), mm_model.track_blocks(old["blocks"][0][2])
        self.assertEqual(nb[15]["position"], tuple(a + b for a, b in zip(ob[15]["position"], (6940, 4947, 41))))
        self.assertEqual([b["position"] for b in nb[:15]], [b["position"] for b in ob[:15]])

    def test_camera_zones(self):
        new, old = self.build("/MANIACS/TRACK/GREENHOU.GT", "--edit", "camera-zones", "--factor", "1.8")
        a = mm_model._chunk_rows(new["blocks"][0][2], 5, 8, "<hhHH")
        b = mm_model._chunk_rows(old["blocks"][0][2], 5, 8, "<hhHH")
        self.assertEqual([r[0] for r in a], [round(r[0] * 1.8) for r in b])

    def test_race_tuning(self):
        new, old = self.build("/MANIACS/TRACK/GREENHOU.GT", "--edit", "race-tuning",
                              "--set", "speed=3360", "--set", "accel=137", "--set", "ai=4096")
        for nb, ob in zip(new["blocks"], old["blocks"]):          # both copies of the data
            n = [c for c in mung.data_chunks(nb[2]) if c[0] == 18][0]
            o = [c for c in mung.data_chunks(ob[2]) if c[0] == 18][0]
            nv = struct.unpack_from("<44i", nb[2], n[2] + 12)
            ov = struct.unpack_from("<44i", ob[2], o[2] + 12)
            game = [make_mod.tuning_to_game(v, k) for v, k in zip(nv, make_mod.TUNING_TYPES)]
            self.assertEqual((game[1], game[4], game[35]), (3360, 137, 4096))
            self.assertEqual([i for i in range(44) if nv[i] != ov[i]], [1, 4, 35])   # nothing else
            self.assertEqual(len(nb[2]), len(ob[2]))

    def test_circuit_recolour(self):
        new, old = self.build("/MANIACS/TRACK/GREENHOU.GT", "--edit", "clut-swap-rb")
        self.assertNotEqual(new["blocks"][0][0], old["blocks"][0][0])

    def test_character_edits(self):
        self.build("/MANIACS/DATA/RUN.GC", "--edit", "clut-swap-rb")
        new, old = self.build("/MANIACS/DATA/RUN.GC", "--edit", "model-scale", "--part", "0", "--factor", "2")
        self.assertEqual(len(new["blocks"]), len(old["blocks"]))

    def test_grow_moves_the_file(self):
        args = ["--track1", TRACK1, "--file", "/MANIACS/TRACK/GREENHOU.GT", "--build", self.tmp,
                "--edit", "box-add", "--at", "16700", "19350", "--size", "220", "220", "150",
                "--count", "20", "--step", "260", "900", "--grow", "--id", "t.grow"]
        self.assertEqual(make_mod.main(args), 0)     # make_mod verifies the patched disc itself
        pdir = os.path.join(self.tmp, "mods", "installed", "t.grow", "0.1.0")
        with open(os.path.join(pdir, "manifest.toml")) as fh:
            man = fh.read()
        self.assertEqual(man.count("[[overlay]]"), man.count("[[patch]]"))   # one entry per moved file
        self.assertGreater(man.count("[[patch]]"), 1)
        big = [f for f in os.listdir(os.path.join(pdir, "assets")) if os.path.getsize(os.path.join(pdir, "assets", f)) > 1_000_000]
        with open(os.path.join(pdir, "assets", big[0]), "rb") as fh:
            m = mung.parse(fh.read())
        self.assertEqual(len(mm_model.track_blocks(m["blocks"][0][2])), 18 + 20)

    def test_big_heap(self):
        d = make_mod.Disc(TRACK1)
        patches = make_mod.big_heap_patches(d)            # every stock word checked against the EXE
        self.assertEqual(len(patches), len(make_mod.BIG_HEAP))
        self.assertNotIn(0x80063324, [p[0] for p in patches])   # overlay table word: never touched
        args = ["--track1", TRACK1, "--file", "/MANIACS/TRACK/GREENHOU.GT", "--build", self.tmp,
                "--edit", "mung-identity", "--big-heap", "--id", "t.heap"]
        self.assertEqual(make_mod.main(args), 0)
        with open(os.path.join(self.tmp, "mods", "installed", "t.heap", "0.1.0", "manifest.toml")) as fh:
            man = fh.read()
        self.assertIn('package = "psx.enhancement.8mb-ram"', man)
        self.assertEqual(man.count('target = "main_exe"'), len(make_mod.BIG_HEAP))
        self.assertIn('expected = "00 ff 1f 80"', man)                  # heap end 0x801FFF00
        self.assertIn('replace = "00 ff 7f 80"', man)                   # -> 0x807FFF00

    def test_scatter_spots(self):
        data = mung.parse(read("/MANIACS/TRACK/GREENHOU.GT"))["blocks"][0][2]
        spots = make_mod.scatter_spots(data, (17500, 19900), 40, (160, 160, 120))
        self.assertEqual(len(set(spots)), 40)

    def test_growth_refused_without_flag(self):
        args = ["--track1", TRACK1, "--file", "/MANIACS/TRACK/GREENHOU.GT", "--build", self.tmp,
                "--edit", "box-add", "--at", "16700", "19350", "--count", "20", "--step", "260", "900"]
        with self.assertRaises(SystemExit):
            make_mod.main(args)

    def test_unchanged_rebuild(self):
        args = ["--track1", TRACK1, "--file", "/MANIACS/DATA/FE.MNG", "--build", self.tmp, "--edit", "mung-identity"]
        self.assertEqual(make_mod.main(args), 0)


if __name__ == "__main__":
    unittest.main()
