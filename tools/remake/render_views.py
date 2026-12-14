"""Renders review views of a glTF scene with Blender's workbench (headless).

    blender -b --factory-startup --python tools/remake/render_views.py -- <scene.glb[;more.glb;dir/*.glb]> <out_prefix> [views.json]

views.json (optional): [{"name": "top"}, {"name": "cave", "eye": [x, y, z], "target": [x, y, z], "lens": 24}], positions in
the GAME's space (cm); without it a top view and four oblique views of the whole scene are made. Collections named
GEO_sky, GEO_water, GEO_translucent, GEO_standin and GEO_fx are hidden.
"""
import json
import math
import sys

import bpy
from mathutils import Vector

argv = sys.argv[sys.argv.index("--") + 1:]
scene_path, prefix = argv[0], argv[1]
views = json.load(open(argv[2])) if len(argv) > 2 and argv[2].endswith(".json") else None

bpy.ops.wm.read_factory_settings(use_empty=True)
import glob
for part in scene_path.split(";"):
    for f in sorted(glob.glob(part)):
        bpy.ops.import_scene.gltf(filepath=f)
for ob in bpy.data.objects:
    hidden = ("GEO_sky", "GEO_water", "GEO_translucent", "GEO_standin", "GEO_fx")
    if ob.name.startswith(hidden) or (ob.parent and ob.parent.name.startswith(hidden)):
        ob.hide_render = True
    if ob.type == "EMPTY":
        ob.hide_render = True

# --hide <key,key,...>: leave out the dump's instances with these keys (their node names end in #<last 6 of the key>)
if "--hide" in sys.argv:
    for key in sys.argv[sys.argv.index("--hide") + 1].split(","):
        for ob in bpy.data.objects:
            if ob.name.split(".")[0].endswith("#" + key[-6:]):
                ob.hide_render = True
meshes = [o for o in bpy.data.objects if o.type == "MESH" and not o.hide_render]
lo = Vector((1e9, 1e9, 1e9))
hi = Vector((-1e9, -1e9, -1e9))
for o in meshes:
    for c in o.bound_box:
        w = o.matrix_world @ Vector(c)
        lo = Vector(map(min, lo, w))
        hi = Vector(map(max, hi, w))
centre = (lo + hi) / 2
size = hi - lo

# --sea <game z>: an opaque sea plane (the ocean hides what is under it in the game)
if "--sea" in sys.argv:
    z = float(sys.argv[sys.argv.index("--sea") + 1]) * 0.01
    bpy.ops.mesh.primitive_plane_add(size=6000, location=(centre.x, centre.y, z))
    sea = bpy.context.active_object
    mat = bpy.data.materials.new("sea")
    mat.diffuse_color = (0.05, 0.12, 0.16, 1.0)
    sea.data.materials.append(mat)
    sea.color = (0.05, 0.12, 0.16, 1.0)

sc = bpy.context.scene
sc.render.engine = "BLENDER_WORKBENCH"
sc.display.shading.light = "MATCAP"
sc.display.shading.color_type = (sys.argv[sys.argv.index("--color")+1] if "--color" in sys.argv else "RANDOM")
sc.display.shading.show_cavity = True
sc.display.shading.show_shadows = True
sc.render.resolution_x, sc.render.resolution_y = 1600, 1000
cam_data = bpy.data.cameras.new("cam")
cam = bpy.data.objects.new("cam", cam_data)
sc.collection.objects.link(cam)
sc.camera = cam
cam_data.clip_end = 50000


def game_to_blender(p):
    return Vector((p[0] / 100.0, -p[1] / 100.0, p[2] / 100.0))


def look(eye, target):
    d = target - eye
    cam.location = eye
    cam.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()


if views is None:
    views = [{"name": "top"}] + [{"name": f"oblique{k}", "azimuth": k * 90 + 45} for k in range(4)]
for v in views:
    if v["name"] == "top":
        cam_data.type = "ORTHO"
        cam_data.ortho_scale = max(size.x, size.y) * 1.05
        look(Vector((centre.x, centre.y, hi.z + 50)), Vector((centre.x, centre.y, lo.z)))
    elif "azimuth" in v:
        cam_data.type = "PERSP"
        cam_data.lens = 30
        a = math.radians(v["azimuth"])
        r = max(size.x, size.y) * 0.9
        look(centre + Vector((math.cos(a) * r, math.sin(a) * r, r * 0.6)), centre)
    else:
        cam_data.type = "PERSP"
        cam_data.lens = v.get("lens", 24)
        look(game_to_blender(v["eye"]), game_to_blender(v["target"]))
    sc.render.filepath = f"{prefix}_{v['name']}.png"
    bpy.ops.render.render(write_still=True)
print("bounds (blender m):", tuple(lo), tuple(hi))
