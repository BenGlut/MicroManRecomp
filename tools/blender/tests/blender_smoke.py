"""Smoke test inside Blender, synthetic data only:
blender -b --factory-startup --python tools/blender/tests/blender_smoke.py
Exit code 0 = passed."""
import json
import shutil
import os
import sys
import tempfile
import traceback

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
sys.path[:0] = [os.path.join(REPO, "tools", "blender"), os.path.join(REPO, "tools"),
                os.path.join(REPO, "tools", "mmtrack", "tests")]

import addon_utils  # noqa: E402
import bpy  # noqa: E402

import synth  # noqa: E402
import test_trackdir  # noqa: E402
from mmtrack import disc, trackdir, gt  # noqa: E402


def check(cond, what):
    print(("ok   " if cond else "FAIL ") + what)
    if not cond:
        raise SystemExit(1)


def run(op):
    """Operator result; ERROR reports raise RuntimeError in background mode."""
    try:
        return op(), ""
    except RuntimeError as e:
        return {"CANCELLED"}, str(e).strip()


def main():
    tmp = tempfile.mkdtemp()
    orig = test_trackdir.original()
    cue = synth.make_disc(tmp, {"MANIACS/TRACK/T.GT": orig})
    folder = os.path.join(tmp, "t")
    trackdir.export(gt.read(orig), "T", disc.image_sha256(cue), folder)
    before = open(os.path.join(folder, "track.json"), encoding="utf-8").read()

    addon_utils.enable("mmtrack_blender", default_set=True)
    p = bpy.context.preferences.addons["mmtrack_blender"].preferences
    p.repo, p.cue, p.out, p.mod_id = REPO, cue, os.path.join(tmp, "mods"), "mmtrack.smoke"

    check(bpy.ops.mmtrack.import_folder(directory=folder) == {"FINISHED"}, "import")
    coll = bpy.data.collections["mmtrack"]
    names = sorted(o.name for o in coll.all_objects)
    check(names == ["mm_floor_s0_o0", "mm_list_000", "mm_list_001", "mm_racing_line"]
          or names == ["mm_list_000", "mm_list_001", "mm_racing_line"], "objects %s" % names)

    check(bpy.ops.mmtrack.export_folder() == {"FINISHED"}, "export unchanged")
    after = open(os.path.join(folder, "track.json"), encoding="utf-8").read()
    check(after == before, "unchanged export gives an identical track.json")

    # new obstacle: a mesh with one face, marked with the operator
    me = bpy.data.meshes.new("Obstacle")
    me.from_pydata([(1.0, -1.0, 0.0), (1.6, -1.0, 0.0), (1.6, -1.4, 0.0), (1.0, -1.4, 0.0)], [], [[0, 1, 2, 3]])
    ob = bpy.data.objects.new("Obstacle", me)
    bpy.context.scene.collection.objects.link(ob)
    for o in bpy.context.selected_objects:
        o.select_set(False)
    ob.select_set(True)
    check(bpy.ops.mmtrack.mark_block() == {"FINISHED"} and ob.get("mm_block") == 1, "mark block")
    ob["mm_height"] = 300
    check(bpy.ops.mmtrack.export_folder() == {"FINISHED"}, "export with block")
    j = json.load(open(os.path.join(folder, "track.json"), encoding="utf-8"))
    check(j["blocks"] == [{"height": 300, "polygon": [[1000, 1000], [1600, 1000], [1600, 1400], [1000, 1400]]}],
          "block in the json: %s" % j["blocks"])
    check(ob.get("mm_visible") == 1, "marked block is visible by default")
    check(bpy.ops.mmtrack.toggle_visible() == {"FINISHED"} and ob.get("mm_visible") == 0, "toggle visible")
    check(ob.display_type == "WIRE", "invisible block drawn as wire")
    check(bpy.ops.mmtrack.export_folder() == {"FINISHED"}, "export invisible block")
    j = json.load(open(os.path.join(folder, "track.json"), encoding="utf-8"))
    check(j["blocks"][0].get("visible") is False, "visible false in the json: %s" % j["blocks"])
    bpy.ops.mmtrack.toggle_visible()
    ob["mm_style"] = "lit"
    check(bpy.ops.mmtrack.set_style(style="AUTO") == {"FINISHED"} and "mm_style" not in ob, "style back to automatic")
    ob["mm_style"] = "lit"
    check(bpy.ops.mmtrack.export_folder() == {"FINISHED"}, "export styled block")
    j = json.load(open(os.path.join(folder, "track.json"), encoding="utf-8"))
    check(j["blocks"] == [{"height": 300, "polygon": [[1000, 1000], [1600, 1000], [1600, 1400], [1000, 1400]],
                           "style": "lit"}], "styled block in the json: %s" % j["blocks"])
    check(bpy.ops.mmtrack.set_color(color=(0.7529, 0.3137, 0.1882)) == {"FINISHED"}
          and ob.get("mm_style") == "color:c05030", "set colour: %s" % ob.get("mm_style"))
    check(ob.data.materials[0].name == "mm_color_c05030", "colour preview material")
    check(bpy.ops.mmtrack.export_folder() == {"FINISHED"}, "export coloured block")
    j = json.load(open(os.path.join(folder, "track.json"), encoding="utf-8"))
    check(j["blocks"][0].get("style") == "color:c05030", "colour in the json: %s" % j["blocks"])
    bpy.data.objects.remove(ob)
    check(bpy.ops.mmtrack.export_folder() == {"FINISHED"}, "export after removing the block")
    check(open(os.path.join(folder, "track.json"), encoding="utf-8").read() == before, "json back to the original")

    me = bpy.data.objects["mm_list_000"].data
    me.vertices[0].co.x -= 0.004                     # 4 game units
    check(bpy.ops.mmtrack.export_folder() == {"FINISHED"}, "export moved vertex")
    j = json.load(open(os.path.join(folder, "track.json"), encoding="utf-8"))
    check(j["lists"][0]["polys"][0]["v"][0] == [96, 100, 0], "moved vertex in the json: %s" % j["lists"][0]["polys"][0]["v"][0])

    # racing line: insert a point after the second, delete the third original one
    cu = bpy.data.objects["mm_racing_line"]
    pts = [tuple(p.co) for p in cu.data.splines[0].points]
    pts.insert(2, (1.0, -0.5, 0.0, 1.0))
    del pts[3]
    set_curve(cu, pts)
    check(bpy.ops.mmtrack.export_folder() == {"FINISHED"}, "export edited racing line")
    j = json.load(open(os.path.join(folder, "track.json"), encoding="utf-8"))
    check([e.get("id") for e in j["racing_line"]] == [0, 1, None, 3], "line ids: %s" % j["racing_line"])
    out = os.path.join(tmp, "x.GT")
    from mmtrack import cli
    check(cli.main(["build", cue, folder, "--out", out]) == 0, "build edited racing line")
    check(len(gt.read(open(out, "rb").read()).racing_line(0)) == 4, "built line has 4 points")

    r, msg = run(bpy.ops.mmtrack.build_mod)          # pack accepts only the PAL disc
    check(r == {"CANCELLED"} and "not the supported disc" in msg, "build mod refuses a foreign disc: %s" % msg)

    # structure change: delete a face -> export refused, json unchanged
    saved = open(os.path.join(folder, "track.json"), encoding="utf-8").read()
    import bmesh
    ob = bpy.data.objects["mm_list_001"]
    bm = bmesh.new()
    bm.from_mesh(ob.data)
    bm.faces.ensure_lookup_table()
    bmesh.ops.delete(bm, geom=[bm.faces[0]], context="FACES")
    bm.to_mesh(ob.data)
    bm.free()
    r, msg = run(bpy.ops.mmtrack.export_folder)
    check(r == {"CANCELLED"} and "faces" in msg, "deleted face refused: %s" % msg.splitlines()[-1:])
    check(open(os.path.join(folder, "track.json"), encoding="utf-8").read() == saved, "nothing written")
    # unreadable track.json -> a report, not a Python traceback
    with open(os.path.join(folder, "track.json"), "w", encoding="utf-8") as fh:
        fh.write("{")
    for op in (bpy.ops.mmtrack.export_folder, bpy.ops.mmtrack.build_mod):
        r, msg = run(op)
        check(r == {"CANCELLED"} and "Traceback" not in msg and "track.json" in msg,
              "broken track.json reported: %s" % msg.splitlines()[-1:])
    route_smoke(tmp)
    start_smoke(tmp)
    decor_smoke(tmp)
    drive_smoke(tmp)
    section_smoke(tmp)
    names_smoke(tmp)
    build_reports_smoke(tmp)
    image_smoke(tmp)
    shutil.rmtree(tmp)
    print("SMOKE OK")


def set_curve(ob, pts):
    """Replace the curve's one spline by these points (what inserting/deleting in edit mode leaves)."""
    cu = ob.data
    cu.splines.clear()
    sp = cu.splines.new("POLY")
    sp.points.add(len(pts) - 1)
    for p, co in zip(sp.points, pts):
        p.co = co
    sp.use_cyclic_u = True


def route_smoke(tmp):
    """The route button on a track with a floor and an obstacle on the line."""
    from mmtrack import line
    plane = synth.plane(0, rect=(0, 0, 10000, 4000))
    geo = synth.section((3, 1, 1), {0: [synth.poly0([(1, 2, 0), (4, 5, 0), (7, 8, 0)])]}, objects=[plane])
    data = synth.make_gt(geo=geo, nodes=[(1000, 1000, 0, 1), (9000, 1000, 0, 2), (9000, 3000, 0, 3),
                                         (1000, 3000, 0, 0)])
    d = os.path.join(tmp, "r")
    os.makedirs(d)
    cue = synth.make_disc(d, {"MANIACS/TRACK/R.GT": data})
    folder = os.path.join(d, "r")
    trackdir.export(gt.read(data), "R", disc.image_sha256(cue), folder)
    bpy.context.preferences.addons["mmtrack_blender"].preferences.cue = cue
    for ob in list(bpy.data.collections["mmtrack"].all_objects):
        bpy.data.objects.remove(ob)
    bpy.data.collections.remove(bpy.data.collections["mmtrack"])
    check(bpy.ops.mmtrack.import_folder(directory=folder) == {"FINISHED"}, "import route track")
    me = bpy.data.meshes.new("Block")
    me.from_pydata([(4.8, -0.8, 0.0), (5.2, -0.8, 0.0), (5.2, -1.2, 0.0), (4.8, -1.2, 0.0)], [], [[0, 1, 2, 3]])
    ob = bpy.data.objects.new("Block", me)
    bpy.data.collections["mmtrack"].objects.link(ob)
    ob["mm_block"] = 1
    check(bpy.ops.mmtrack.route_line() == {"FINISHED"}, "route button")
    j = json.load(open(os.path.join(folder, "track.json"), encoding="utf-8"))
    n = len(bpy.data.objects["mm_racing_line"].data.splines[0].points)
    check(len(j["racing_line"]) > 4 and n == len(j["racing_line"]), "curve rebuilt: %d points" % n)
    check(line.crossings(j["racing_line"], j["blocks"]) == [], "no crossing left")
    check(bpy.ops.mmtrack.export_folder() == {"FINISHED"}, "export after route")
    j2 = json.load(open(os.path.join(folder, "track.json"), encoding="utf-8"))
    check(j2["racing_line"] == j["racing_line"], "export keeps the routed line and its ids")


def start_smoke(tmp):
    """The start arrow: imported with four slot markers, moved and turned, exported."""
    import math
    d = os.path.join(tmp, "s")
    os.makedirs(d)
    data = test_trackdir.started()
    cue = synth.make_disc(d, {"MANIACS/TRACK/S.GT": data})
    folder = os.path.join(d, "s")
    trackdir.export(gt.read(data), "S", disc.image_sha256(cue), folder)
    bpy.context.preferences.addons["mmtrack_blender"].preferences.cue = cue
    for ob in list(bpy.data.collections["mmtrack"].all_objects):
        bpy.data.objects.remove(ob)
    bpy.data.collections.remove(bpy.data.collections["mmtrack"])
    check(bpy.ops.mmtrack.import_folder(directory=folder) == {"FINISHED"}, "import start track")
    ar = bpy.data.objects.get("mm_start")
    check(ar is not None and ar.type == "EMPTY", "start arrow imported")
    kids = sorted(c.name for c in ar.children)
    check(kids == ["mm_start_slot_1", "mm_start_slot_2", "mm_start_slot_3", "mm_start_slot_4",
                  "mm_start_direction"],
          "slot markers %s" % kids)
    before = open(os.path.join(folder, "track.json"), encoding="utf-8").read()
    check(bpy.ops.mmtrack.export_folder() == {"FINISHED"}, "export unchanged start")
    check(open(os.path.join(folder, "track.json"), encoding="utf-8").read() == before, "start json unchanged")
    ar.location.x += 1.0
    ar.rotation_euler.z += math.radians(90)          # Blender +90 = game -90
    check(bpy.ops.mmtrack.export_folder() == {"FINISHED"}, "export moved start")
    j = json.load(open(os.path.join(folder, "track.json"), encoding="utf-8"))
    check(j["start"] == {"x": 10293, "y": 10240, "z": -4194, "angle": 270.0}, "start in the json: %s" % j["start"])
    out = os.path.join(d, "x.GT")
    from mmtrack import cli, start
    check(cli.main(["build", cue, folder, "--out", out]) == 0, "build moved start")
    check(start.read(gt.read(open(out, "rb").read()))["angle"] == 270.0, "built start turned")
    # a block on slot 1 -> the export warns
    x, y = start.slots(j["start"])[0]
    me = bpy.data.meshes.new("Block")
    me.from_pydata([((x - 60) / 1000, -(y - 60) / 1000, 4.194), ((x + 60) / 1000, -(y - 60) / 1000, 4.194),
                    ((x + 60) / 1000, -(y + 60) / 1000, 4.194), ((x - 60) / 1000, -(y + 60) / 1000, 4.194)],
                   [], [[0, 1, 2, 3]])
    ob = bpy.data.objects.new("Block", me)
    bpy.data.collections["mmtrack"].objects.link(ob)
    ob["mm_block"] = 1
    ob["mm_visible"] = 0
    r, msg = run(bpy.ops.mmtrack.export_folder)
    check(r == {"FINISHED"}, "export with a block on the start: %s" % msg)
    from mmtrack_blender import ops
    j = json.load(open(os.path.join(folder, "track.json"), encoding="utf-8"))
    msgs = ops.start_messages(bpy.context, j)
    check(any("slot 1" in m for m in msgs), "export warns about the start slot: %s" % msgs)
    # a stale arrow left in the scene (other track objects are renamed loudly; the arrow
    # would be ignored silently): a re-import must still give an arrow the export reads
    bpy.data.objects.remove(ob)
    coll = bpy.data.collections["mmtrack"]
    stale = {"mm_start"} | {c.name for c in bpy.data.objects["mm_start"].children}
    for o in list(coll.objects):
        if o.name in stale:
            bpy.context.scene.collection.objects.link(o)
        else:
            bpy.data.objects.remove(o)
    bpy.data.collections.remove(coll)
    check(bpy.ops.mmtrack.import_folder(directory=folder) == {"FINISHED"}, "re-import over a stale arrow")
    ar = bpy.data.objects.get("mm_start")
    check(ar is not None and ar.name in bpy.data.collections["mmtrack"].objects, "fresh arrow named mm_start")
    ar.location.x += 1.0
    check(bpy.ops.mmtrack.export_folder() == {"FINISHED"}, "export after re-import")
    j = json.load(open(os.path.join(folder, "track.json"), encoding="utf-8"))
    check(j["start"]["x"] == 11293, "moved arrow exported after re-import: %s" % j["start"])


def decor_smoke(tmp):
    """A free mesh marked as decor: material = texture style, exported, built, re-imported."""
    d = os.path.join(tmp, "d")
    os.makedirs(d)
    data = test_trackdir.original()
    cue = synth.make_disc(d, {"MANIACS/TRACK/D.GT": data})
    folder = os.path.join(d, "d")
    trackdir.export(gt.read(data), "D", disc.image_sha256(cue), folder)
    bpy.context.preferences.addons["mmtrack_blender"].preferences.cue = cue
    for ob in list(bpy.data.collections["mmtrack"].all_objects):
        bpy.data.objects.remove(ob)
    bpy.data.collections.remove(bpy.data.collections["mmtrack"])
    check(bpy.ops.mmtrack.import_folder(directory=folder) == {"FINISHED"}, "import decor track")
    tex = "%04x_%04x" % (test_trackdir.TPAGE, test_trackdir.CLUT)
    me = bpy.data.meshes.new("Arch")
    me.from_pydata([(0.3, -0.3, 0.0), (0.7, -0.3, 0.0), (0.7, -0.7, 0.0), (0.3, -0.7, 0.0),
                    (0.3, -0.3, 0.4), (0.7, -0.3, 0.4)], [], [[0, 3, 2, 1], [0, 1, 5, 4]])
    me.materials.append(bpy.data.materials.get("mm_tex_" + tex) or bpy.data.materials.new("mm_tex_" + tex))
    ob = bpy.data.objects.new("Arch", me)
    bpy.context.scene.collection.objects.link(ob)
    for o in bpy.context.selected_objects:
        o.select_set(False)
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob
    check(bpy.ops.mmtrack.mark_decor() == {"FINISHED"}, "mark decor")
    check(ob.name == "mm_decor_Arch" and ob.get("mm_decor") == 1, "decor named %s" % ob.name)
    r, msg = run(bpy.ops.mmtrack.export_folder)
    check(r == {"FINISHED"}, "export decor: %s" % msg)
    j = json.load(open(os.path.join(folder, "track.json"), encoding="utf-8"))
    faces = j["decor"][0]["faces"] if j["decor"] else []
    check(j["decor"] and j["decor"][0]["name"] == "Arch" and len(faces) == 2
          and all(f.get("style") == tex for f in faces), "decor in the json: %s" % j["decor"])
    check(faces[0]["v"] == [[300, 300, 0], [300, 700, 0], [700, 700, 0], [700, 300, 0]], "corners %s" % faces[0]["v"])
    out = os.path.join(d, "x.GT")
    from mmtrack import cli
    check(cli.main(["build", cue, folder, "--out", out]) == 0, "build with decor")
    before = open(os.path.join(folder, "track.json"), encoding="utf-8").read()
    for o in list(bpy.data.collections["mmtrack"].all_objects):
        bpy.data.objects.remove(o)
    bpy.data.collections.remove(bpy.data.collections["mmtrack"])
    check(bpy.ops.mmtrack.import_folder(directory=folder) == {"FINISHED"}, "re-import with decor")
    ob = bpy.data.objects.get("mm_decor_Arch")
    check(ob is not None and ob.get("mm_decor") == 1 and len(ob.data.polygons) == 2, "decor re-imported")
    check(bpy.ops.mmtrack.export_folder() == {"FINISHED"}, "export re-imported decor")
    check(open(os.path.join(folder, "track.json"), encoding="utf-8").read() == before, "decor json unchanged")
    # a scene imported before part 9 (no marker, no decor objects) keeps the folder's decor
    coll = bpy.data.collections["mmtrack"]
    del coll["mm_decor_ok"]
    bpy.data.objects.remove(bpy.data.objects["mm_decor_Arch"])
    check(bpy.ops.mmtrack.export_folder() == {"FINISHED"}, "export old scene")
    j = json.load(open(os.path.join(folder, "track.json"), encoding="utf-8"))
    check(len(j["decor"]) == 1, "old scene keeps decor: %s" % j["decor"])


def drive_smoke(tmp):
    """A box marked as drivable (ramp style, material 1) and a mirrored one: exported to "drivable",
    built, re-imported."""
    from mmtrack import cli, drive, objects
    from mmtrack_blender import convert
    d = os.path.join(tmp, "dr")
    os.makedirs(d)
    data = test_trackdir.drivable()
    cue = synth.make_disc(d, {"MANIACS/TRACK/D.GT": data})
    folder = os.path.join(d, "d")
    trackdir.export(gt.read(data), "D", disc.image_sha256(cue), folder)
    bpy.context.preferences.addons["mmtrack_blender"].preferences.cue = cue
    _reset_scene()
    check(bpy.ops.mmtrack.import_folder(directory=folder) == {"FINISHED"}, "import drive track")
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=(0.5, -0.5, 0.2))
    ob = bpy.context.active_object
    ob.name = "Box"
    tex = "%04x_%04x" % (test_trackdir.TPAGE, test_trackdir.CLUT)
    ob.data.materials.append(bpy.data.materials["mm_tex_" + tex])
    _whole_uvs(ob)
    check(bpy.ops.mmtrack.mark_drive() == {"FINISHED"}, "mark drive")
    check(ob.name == "mm_drive_Box" and ob.get("mm_drive") == 1 and "mm_decor" not in ob,
          "drive named %s" % ob.name)
    ob.mm_special = "JUMP"
    ob.mm_material = 1
    r, msg = run(bpy.ops.mmtrack.export_folder)
    check(r == {"FINISHED"}, "export drive: %s" % msg)
    path = os.path.join(folder, "track.json")
    j = json.load(open(path, encoding="utf-8"))
    e = (j.get("drivable") or [{}])[0]
    check(len(j.get("drivable", [])) == 1 and e["name"] == "Box" and e["special"] == "jump"
          and e["material"] == 1 and e["visible"] is True and len(e["faces"]) == 6,
          "drivable in the json: %s" % j.get("drivable"))
    check(not j.get("decor"), "a drivable mesh is not decor: %s" % j.get("decor"))
    # mirrored (scale x -1): its top must still be the floor, with every UV on its own corner
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=(1.6, -1.5, 0.2))
    mir = bpy.context.active_object
    mir.name = "Mirror"
    mir.data.materials.append(bpy.data.materials["mm_tex_" + tex])
    _whole_uvs(mir)
    mir.scale.x = -1.0
    bpy.context.view_layer.update()
    check(bpy.ops.mmtrack.mark_drive() == {"FINISHED"}, "mark mirrored drive")
    mir.mm_special = "JUMP3"
    r, msg = run(bpy.ops.mmtrack.export_folder)
    check(r == {"FINISHED"}, "export mirrored drive: %s" % msg)
    j = json.load(open(path, encoding="utf-8"))
    e = next(x for x in j["drivable"] if x["name"] == "Mirror")
    errors = []
    rings = drive.drivable_faces(e, "Drivable Mirror", errors)
    check(errors == [] and [sorted(q) for q in rings]
          == [[(1100, 1000, -700), (1100, 2000, -700), (2100, 1000, -700), (2100, 2000, -700)]],
          "top of the mirrored box is the floor: %s %s" % (rings, errors))
    rect = j["textures"][tex]["rect"]
    got = [{tuple(v): tuple(u) for v, u in zip(f["v"], f.get("uv") or convert._default_uv(rect, len(f["v"])))}
           for f in e["faces"]]
    uvl = mir.data.uv_layers.active
    want = [{tuple(convert.from_blender(mir.matrix_world @ mir.data.vertices[mir.data.loops[k].vertex_index].co, "", [])):
             tuple(convert._uv_from_clamped(uvl.data[k].uv, rect)) for k in poly.loop_indices} for poly in mir.data.polygons]
    check(got == want and all(len(set(x.values())) == 4 for x in want), "UVs stay on their corners: %s" % got)
    out = os.path.join(d, "x.GT")
    check(cli.main(["build", cue, folder, "--out", out]) == 0, "build with drivable")
    for n in range(2):
        t = gt.read(open(out, "rb").read())
        pay = t.chunk(n, 0).payload
        polys = objects._poly_at(gt.Geometry(pay))
        new = [(o.bbox, polys[o.refs[0]].surface_flags) for o in objects.read(pay) if o.type == 1]
        check(new == [((0, 0, -700, 1000, 1000, 0), 0xC000 | 1 << 6 | 45), ((1100, 1000, -700, 2100, 2000, 0), 0xC000 | 47)],
              "both floors built in entry %d: %s" % (n, new))
        check(len(t.geometry(n).polys()) == len(gt.read(data).geometry(n).polys()) + 2 + 2 * 6 * 4,
              "all faces of both boxes drawn")
    before = open(path, encoding="utf-8").read()
    _reset_scene()
    check(bpy.ops.mmtrack.import_folder(directory=folder) == {"FINISHED"}, "re-import with drivable")
    ob = bpy.data.objects.get("mm_drive_Box")
    check(ob is not None and ob.get("mm_drive") == 1 and len(ob.data.polygons) == 6
          and ob.mm_special == "JUMP" and ob.mm_material == 1 and ob.get("mm_visible") == 1,
          "drive re-imported")
    check(bpy.data.objects["mm_drive_mirror"].mm_special == "JUMP3", "third ramp style re-imported")
    items = [(i.identifier, i.name) for i in bpy.types.Object.bl_rna.properties["mm_special"].enum_items]
    check(items == [("NORMAL", "Normal"), ("JUMP", "Small jump"), ("JUMP2", "Medium jump"),
                    ("JUMP3", "Large jump"), ("DEADLY", "Deadly")], "surface menu %s" % items)
    check(bpy.ops.mmtrack.export_folder() == {"FINISHED"}, "export re-imported drive")
    check(open(path, encoding="utf-8").read() == before, "drive json unchanged")
    # values edited by hand that the scene cannot hold: a message, no traceback, no half-loaded track
    _reset_scene()
    for bad in ({"special": "jumpe"}, {"special": 5}, {"material": 1.5}, {"material": -1}, {"material": 2 ** 40},
                {"section": 1.5}, {"section": True}, {"section": "1"}, {"section": -1}, {"section": 2 ** 40}):
        j = json.loads(before)
        j["drivable"][0].update(bad)
        trackdir.write_json(path, j)
        r, msg = run(lambda: bpy.ops.mmtrack.import_folder(directory=folder))
        check(r == {"CANCELLED"} and "mm_drive_Box" in msg and "Traceback" not in msg
              and "mmtrack" not in bpy.data.collections, "import refuses %s: %s" % (bad, msg))
    with open(path, "w", encoding="utf-8") as fh:
        fh.write(before)
    check(bpy.ops.mmtrack.import_folder(directory=folder) == {"FINISHED"}, "import works again")


def _drive_track(tmp, sub, name="D", **fields):
    """(folder, cue) of a drivable track with these track.json fields, exported to tmp/sub; no scene loaded."""
    d = os.path.join(tmp, sub)
    os.makedirs(d)
    data = test_trackdir.drivable()
    cue = synth.make_disc(d, {"MANIACS/TRACK/%s.GT" % name: data})
    folder = os.path.join(d, "d")
    trackdir.export(gt.read(data), name, disc.image_sha256(cue), folder)
    _write(folder, dict(_json(folder), **fields))
    bpy.context.preferences.addons["mmtrack_blender"].preferences.cue = cue
    _reset_scene()
    return folder, cue


def _json(folder):
    return json.load(open(os.path.join(folder, "track.json"), encoding="utf-8"))


def _write(folder, j):
    trackdir.write_json(os.path.join(folder, "track.json"), j)


def _text(folder):
    return open(os.path.join(folder, "track.json"), encoding="utf-8").read()


def _floor(name, x, z=-60, **kw):
    """A complete drivable entry: a level square of 100 units."""
    return dict({"name": name, "visible": False, "special": "normal", "material": 0,
                 "faces": [{"v": [[x, 100, z], [x, 200, z], [x + 100, 200, z], [x + 100, 100, z]]}]}, **kw)


class _Layout:
    """Stands for a panel layout: collects what is drawn."""

    def __init__(self):
        self.seen = []

    def column(self, **kw):
        return self
    row = column

    def prop(self, data, name, **kw):
        self.seen.append(name)

    def operator(self, name, **kw):
        self.seen.append(name)

    def label(self, **kw):
        pass

    operator_menu_enum = prop


def _panel(ob):
    """Properties and operators the panel shows for the object."""
    from types import SimpleNamespace
    from mmtrack_blender import ops
    layout = _Layout()
    ops.MMTRACK_PT_panel.draw(SimpleNamespace(layout=layout), SimpleNamespace(active_object=ob))
    return layout.seen


def section_smoke(tmp):
    """"section" of a drivable entry: kept (also 0), shown in the panel, changed, removed."""
    folder, _ = _drive_track(tmp, "sec", drivable=[_floor("a", 100, section=0), _floor("b", 300)])
    before = _text(folder)
    check(bpy.ops.mmtrack.import_folder(directory=folder) == {"FINISHED"}, "import section")
    a, b = (bpy.data.objects["mm_drive_" + n] for n in "ab")
    check(a.get("mm_section") == 0 and "mm_section" not in b, "section on its object only")
    check(bpy.ops.mmtrack.export_folder() == {"FINISHED"} and _text(folder) == before, "section 0 survives")
    check('["mm_section"]' in _panel(a) and "mmtrack.clear_section" in _panel(a), "panel shows a set section")
    check(not {'["mm_section"]', "mmtrack.clear_section"} & set(_panel(b)), "panel shows no section when not set")
    a["mm_section"] = 3
    check(bpy.ops.mmtrack.export_folder() == {"FINISHED"}
          and [d.get("section") for d in _json(folder)["drivable"]] == [3, None], "section changed")
    for bad in (True, 1.5):
        a["mm_section"] = bad
        r, msg = run(bpy.ops.mmtrack.export_folder)
        check(r == {"CANCELLED"} and "mm_section must be a whole number" in msg, "export refuses section %s: %s" % (bad, msg))
    bpy.context.view_layer.objects.active = a
    check(bpy.ops.mmtrack.clear_section() == {"FINISHED"} and "mm_section" not in a, "section removed")
    check(bpy.ops.mmtrack.export_folder() == {"FINISHED"}
          and not any("section" in d for d in _json(folder)["drivable"]), "no section in the json")


def names_smoke(tmp):
    """Entries of the same name: every one keeps its mesh and its properties; a re-import over the objects of an
    earlier one replaces them."""
    long = "x" * 300
    drives = [_floor(n, 100 + 200 * i, material=i, section=i)
              for i, n in enumerate(("a", "a", "a.001", long, long))]
    decors = [{"name": n, "faces": _floor("", 100 + 200 * i, -900)["faces"]} for i, n in enumerate(("a", "a", "b"))]
    folder, _ = _drive_track(tmp, "nam", drivable=drives, decor=decors)

    def scene():
        """{x of the first corner: (object name, material, section)} of the drivable, {x: name} of the decor objects."""
        obs = [(round(min(v.co.x for v in o.data.vertices) * 1000), o) for o in bpy.data.objects if o.type == "MESH"]
        return ({x: (o.name, o.mm_material, o.get("mm_section")) for x, o in obs if o.get("mm_drive")},
                {x: o.name for x, o in obs if o.get("mm_decor")}, len(bpy.data.objects))
    check(bpy.ops.mmtrack.import_folder(directory=folder) == {"FINISHED"}, "import same names")
    first = scene()
    check([v[1:] for _, v in sorted(first[0].items())] == [(i, i) for i in range(5)], "no floor lost: %s" % first[0])
    check([first[0][x][0] for x in (100, 300, 500)] == ["mm_drive_a", "mm_drive_a.002", "mm_drive_a.001"], "numbered")
    check(first[1] == {100: "mm_decor_a", 300: "mm_decor_a.001", 500: "mm_decor_b"}, "no decor lost: %s" % first[1])
    # the collection deleted alone: its objects stay behind in the scene
    coll = bpy.data.collections["mmtrack"]
    for o in list(coll.objects):
        if o.get("mm_drive") or o.get("mm_decor"):
            bpy.context.scene.collection.objects.link(o)
        else:
            bpy.data.objects.remove(o)
    bpy.data.collections.remove(coll)
    check(bpy.ops.mmtrack.import_folder(directory=folder) == {"FINISHED"} and scene() == first, "re-import replaces")
    check(bpy.ops.mmtrack.export_folder() == {"FINISHED"}, "export same names")
    j = _json(folder)
    check(sorted((d["material"], d["section"], d["faces"][0]["v"][0][0]) for d in j["drivable"])
          == [(i, i, 100 + 200 * i) for i in range(5)] and len({d["name"] for d in j["drivable"]}) == 5
          and [d["name"] for d in j["decor"]] == ["a", "a.001", "b"], "all entries exported under their own names")
    before = _text(folder)
    _reset_scene()
    check(bpy.ops.mmtrack.import_folder(directory=folder) == {"FINISHED"}
          and bpy.ops.mmtrack.export_folder() == {"FINISHED"} and _text(folder) == before, "names stay from then on")
    # built in Blender alone: an object without the prefix beside the one with it
    _write(folder, dict(j, drivable=[_floor("aplateau", 100), _floor("b", 300)], decor=[]))
    _reset_scene()
    check(bpy.ops.mmtrack.import_folder(directory=folder) == {"FINISHED"}, "import aplateau")
    bpy.data.objects["mm_drive_b"].name = "aplateau"
    for _ in range(2):
        check(bpy.ops.mmtrack.export_folder() == {"FINISHED"}, "export aplateau twice")
        got = {d["name"]: d["faces"][0]["v"][0][0] for d in _json(folder)["drivable"]}
        check(got == {"aplateau": 100, "aplateau.001": 300}, "both plateaus exported: %s" % got)
        _reset_scene()
        check(bpy.ops.mmtrack.import_folder(directory=folder) == {"FINISHED"}, "import both plateaus")


def build_reports_smoke(tmp):
    """The build button reports every hint of the build as a warning of its own."""
    from types import SimpleNamespace
    from mmtrack import pack
    from mmtrack_blender import ops
    folder, cue = _drive_track(tmp, "rep", "RATMAZE1", drivable=[_floor("a", 100, -200), _floor("b", 400, -300)])
    check(bpy.ops.mmtrack.import_folder(directory=folder) == {"FINISHED"}, "import for the build")
    got = []
    kept, pack.PAL_DISC_SHA256 = pack.PAL_DISC_SHA256, disc.image_sha256(cue)
    try:
        r = ops.MMTRACK_OT_build.execute(SimpleNamespace(report=lambda kind, m: got.append((kind, m))), bpy.context)
    finally:
        pack.PAL_DISC_SHA256 = kept
    check(r == {"FINISHED"}, "build mod: %s" % got)
    walls = [m for kind, m in got if kind == {"WARNING"} and "acts as a wall" in m]
    check([m.split(":")[0] for m in walls] == ["Drivable a", "Drivable b"], "one warning per hint: %s" % got)
    check(all("\n" not in m for _, m in got), "one line per report")
    infos = [m for kind, m in got if kind == {"INFO"}]
    check(infos and " -> " in infos[0] and not any("Drivable" in m for m in infos), "the package as info: %s" % infos)
    check(got[-1][0] == {"WARNING"}, "a warning comes last, where the status bar shows it")


def _whole_uvs(ob):
    """Every quad of the mesh shows the whole texture, its first corner bottom left."""
    uvl = ob.data.uv_layers.active
    for poly in ob.data.polygons:
        for k, uv in zip(poly.loop_indices, ((0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0))):
            uvl.data[k].uv = uv


def _reset_scene():
    for o in list(bpy.data.collections["mmtrack"].all_objects):
        bpy.data.objects.remove(o)
    bpy.data.collections.remove(bpy.data.collections["mmtrack"])


def image_smoke(tmp):
    """An own image (JPG, 300 x 200) on a decor mesh and as an obstacle style: exported as PNG,
    built, re-imported with its material, offered in the style menu, exported again unchanged."""
    from mmtrack import cli, png
    from mmtrack_blender import ops
    d = os.path.join(tmp, "i")
    os.makedirs(d)
    data = test_trackdir.original()
    cue = synth.make_disc(d, {"MANIACS/TRACK/I.GT": data})
    folder = os.path.join(d, "i")
    trackdir.export(gt.read(data), "I", disc.image_sha256(cue), folder)
    bpy.context.preferences.addons["mmtrack_blender"].preferences.cue = cue
    _reset_scene()
    check(bpy.ops.mmtrack.import_folder(directory=folder) == {"FINISHED"}, "import image track")
    img = bpy.data.images.new("wood", 300, 200)
    img.pixels[:] = [v for i in range(300 * 200) for v in ((0.8, 0.4, 0.1, 1.0) if (i % 300) < 150 else (0.1, 0.2, 0.9, 1.0))]
    jpg = os.path.join(d, "wood.jpg")
    img.filepath_raw = jpg
    img.file_format = "JPEG"
    img.save()
    bpy.data.images.remove(img)
    img = bpy.data.images.load(jpg)
    mat = bpy.data.materials.new("mm_image_holz")
    mat.use_nodes = True
    node = mat.node_tree.nodes.new("ShaderNodeTexImage")
    node.image = img
    me = bpy.data.meshes.new("Brett")
    me.from_pydata([(0.3, -0.3, 0.0), (0.7, -0.3, 0.0), (0.7, -0.7, 0.0), (0.3, -0.7, 0.0)], [], [[0, 3, 2, 1]])
    me.materials.append(mat)
    ob = bpy.data.objects.new("Brett", me)
    bpy.context.scene.collection.objects.link(ob)
    for o in bpy.context.selected_objects:
        o.select_set(False)
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob
    check(bpy.ops.mmtrack.mark_decor() == {"FINISHED"}, "mark image decor")
    check(("image:wood", "image:wood") in [i[:2] for i in ops._style_items(None, bpy.context)], "style menu offers image:wood")
    # an obstacle with the image style alone keeps the image in the json
    bm = bpy.data.meshes.new("Block")
    bm.from_pydata([(0.1, -0.1, 0.0), (0.2, -0.1, 0.0), (0.2, -0.2, 0.0)], [], [[0, 1, 2]])
    blk = bpy.data.objects.new("mm_block_900", bm)
    blk["mm_block"] = 1
    blk["mm_style"] = "image:wood"
    bpy.data.collections["mmtrack"].objects.link(blk)
    r, msg = run(bpy.ops.mmtrack.export_folder)
    check(r == {"FINISHED"}, "export image decor and block: %s" % msg)
    j = json.load(open(os.path.join(folder, "track.json"), encoding="utf-8"))
    check(j.get("images") == {"wood": {"file": "textures/custom/wood.png", "size": [256, 171]}},
          "images in the json: %s" % j.get("images"))
    check(j["blocks"][-1].get("style") == "image:wood", "block style %s" % j["blocks"][-1])
    w, h, _ = png.read(os.path.join(folder, "textures", "custom", "wood.png"))
    check((w, h) == (300, 200), "PNG written at the image size: %dx%d" % (w, h))
    bpy.data.objects.remove(blk)
    r, msg = run(bpy.ops.mmtrack.export_folder)
    check(r == {"FINISHED"}, "export image decor: %s" % msg)
    check(cli.main(["build", cue, folder, "--out", os.path.join(d, "x.GT")]) == 0, "build with an image")
    before = open(os.path.join(folder, "track.json"), encoding="utf-8").read()
    pbefore = open(os.path.join(folder, "textures", "custom", "wood.png"), "rb").read()
    _reset_scene()
    bpy.data.materials.remove(mat)
    bpy.data.images.remove(img)
    check(bpy.ops.mmtrack.import_folder(directory=folder) == {"FINISHED"}, "re-import with an image")
    m2 = bpy.data.materials.get("mm_image_holz")
    check(m2 is not None and ops._material_image(m2) is not None, "image material re-created")
    check(("image:wood", "image:wood") in [i[:2] for i in ops._style_items(None, bpy.context)], "menu after re-import")
    check(bpy.ops.mmtrack.export_folder() == {"FINISHED"}, "export re-imported image")
    check(open(os.path.join(folder, "track.json"), encoding="utf-8").read() == before, "image json unchanged")
    check(open(os.path.join(folder, "textures", "custom", "wood.png"), "rb").read() == pbefore, "PNG unchanged")
    # colour level: material field -> track.json -> back on import (also onto a kept material)
    check(m2.mm_colors == "16", "level default 16")
    m2.mm_colors = "256"
    check(bpy.ops.mmtrack.export_folder() == {"FINISHED"}, "export level 256")
    j = json.load(open(os.path.join(folder, "track.json"), encoding="utf-8"))
    check(j["images"]["wood"].get("colors") == 256 and "dither" not in j["images"]["wood"], "json colors 256: %s" % j["images"])
    check(cli.main(["build", cue, folder, "--out", os.path.join(d, "x256.GT")]) == 0, "build with a 256-colour image")
    _reset_scene()
    bpy.data.materials.remove(m2)
    check(bpy.ops.mmtrack.import_folder(directory=folder) == {"FINISHED"}, "re-import level 256")
    m2 = bpy.data.materials.get("mm_image_holz")
    check(m2 is not None and m2.mm_colors == "256", "level 256 back after import")
    del j["images"]["wood"]["colors"]
    j["images"]["wood"]["dither"] = True
    trackdir.write_json(os.path.join(folder, "track.json"), j)
    _reset_scene()
    check(bpy.ops.mmtrack.import_folder(directory=folder) == {"FINISHED"}, "re-import with kept material")
    check(bpy.data.materials["mm_image_holz"].mm_colors == "16R", "kept material takes the level from track.json")
    # block palettes: 16B -> "block_palettes": true, builds; back on import; kept material takes 16BR
    bpy.data.materials["mm_image_holz"].mm_colors = "16B"
    check(bpy.ops.mmtrack.export_folder() == {"FINISHED"}, "export level 16B")
    j = json.load(open(os.path.join(folder, "track.json"), encoding="utf-8"))
    check(j["images"]["wood"].get("block_palettes") is True and "dither" not in j["images"]["wood"], "json block_palettes: %s" % j["images"])
    check(cli.main(["build", cue, folder, "--out", os.path.join(d, "xblk.GT")]) == 0, "build with a block image")
    _reset_scene()
    bpy.data.materials.remove(bpy.data.materials["mm_image_holz"])
    check(bpy.ops.mmtrack.import_folder(directory=folder) == {"FINISHED"}, "re-import level 16B")
    check(bpy.data.materials["mm_image_holz"].mm_colors == "16B", "level 16B back after import")
    j["images"]["wood"]["dither"] = True
    trackdir.write_json(os.path.join(folder, "track.json"), j)
    _reset_scene()
    check(bpy.ops.mmtrack.import_folder(directory=folder) == {"FINISHED"}, "re-import 16BR with kept material")
    check(bpy.data.materials["mm_image_holz"].mm_colors == "16BR", "kept material takes 16BR")
    bpy.data.materials["mm_image_holz"].mm_colors = "16"
    check(bpy.ops.mmtrack.export_folder() == {"FINISHED"}, "export level 16 again")
    check(open(os.path.join(folder, "track.json"), encoding="utf-8").read() == before, "level 16: json as before")
    # a 16-bit PNG loads as a float (scene-linear) buffer: the export must still write sRGB values
    grey = bpy.data.images.new("grey", 8, 8)
    grey.pixels[:] = [0.5, 0.5, 0.5, 1.0] * 64
    p16 = os.path.join(d, "grau16.png")
    grey.filepath_raw = p16
    grey.file_format = "PNG"
    scene = bpy.context.scene
    scene.render.image_settings.color_depth = "16"
    grey.save_render(p16, scene=scene)
    bpy.data.images.remove(grey)
    g16 = bpy.data.images.load(p16)
    check(g16.is_float, "16-bit PNG loads as float")
    m16 = bpy.data.materials.get("mm_image_holz")
    next(n for n in m16.node_tree.nodes if n.type == "TEX_IMAGE").image = g16
    out16 = os.path.join(d, "g16.png")
    ops.write_image_png(bpy.context, g16, out16)
    _, _, rows = png.read(out16)
    check(abs(rows[0][0][0] - 128) <= 2 and rows[0][0][3] == 255, "16-bit PNG exported as sRGB: %s" % (rows[0][0],))


try:
    main()
except SystemExit:
    raise
except Exception:
    traceback.print_exc()
    sys.exit(1)
sys.exit(0)
