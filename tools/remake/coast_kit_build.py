"""Build the coast kit's glTF files in Blender from coast_kit.py's placement list.

    blender -b --factory-startup --python tools/remake/coast_kit_build.py -- <coast_kit.json> <library_models_dir> <out_dir>

Each asset is imported once, joined, decimated to its level of detail, then copied to every placement and joined into
chunks (by role, level of detail and a 400 m grid) written as .gltf files whose textures share <out_dir>/textures.
Positions in the list are game cm; Blender here holds game (x, y, z) cm as (x, -y, z) * 0.01, the glTF importer's
convention for the loader's Unreal = glTF (x, z, y) * scct_scale.
"""
import json
import math
import sys
from pathlib import Path

import bpy
from mathutils import Matrix

argv = sys.argv[sys.argv.index("--") + 1:]
places_path, lib_dir, out_dir = Path(argv[0]), Path(argv[1]), Path(argv[2])
out_dir.mkdir(parents=True, exist_ok=True)

# Triangles per level of detail
TRIS = {("coastal_cliff_01", "near"): 90000, ("coastal_cliff_01", "far"): 20000,
        ("rock_face_02", "near"): 30000, ("rock_face_02", "small"): 8000,
        ("coast_rocks_05", "small"): 6000, ("boulder_01", "small"): 3000}
CHUNK = 40000.0  # cm
MAX_TRIS = 900000

data = json.loads(places_path.read_text())
pieces = data["pieces"]

bpy.ops.wm.read_factory_settings(use_empty=True)


def import_asset(name):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=str(lib_dir / name / f"{name}_2k.gltf"))
    objs = [o for o in bpy.data.objects if o not in before and o.type == "MESH"]
    for o in bpy.data.objects:
        o.select_set(False)
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    if len(objs) > 1:
        bpy.ops.object.join()
    obj = bpy.context.view_layer.objects.active
    # Apply the import's own transform so the mesh data is in asset-local Blender metres
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    for o in [o for o in bpy.data.objects if o not in before and o is not obj]:
        bpy.data.objects.remove(o)
    return obj


def lod_mesh(src, tris):
    n = sum(len(p.vertices) - 2 for p in src.data.polygons)
    obj = src.copy()
    obj.data = src.data.copy()
    bpy.context.scene.collection.objects.link(obj) if obj.name not in bpy.context.scene.collection.objects else None
    # Collapse can stall on seams; repeat until near the target
    for _ in range(5):
        have = sum(len(p.vertices) - 2 for p in obj.data.polygons)
        if have <= tris * 1.15:
            break
        m = obj.modifiers.new("dec", "DECIMATE")
        m.ratio = tris / have
        m.use_collapse_triangulate = True
        for o in bpy.data.objects:
            o.select_set(False)
        obj.select_set(True)
        bpy.context.view_layer.objects.active = obj
        bpy.ops.object.modifier_apply(modifier="dec")
    print(f"lod {src.name} {n} -> {sum(len(p.vertices) - 2 for p in obj.data.polygons)}")
    bpy.context.scene.collection.objects.unlink(obj)
    return obj.data


# Game cm -> Blender m (y mirrored)
C = Matrix.Diagonal((0.01, -0.01, 0.01, 1.0))
Ci = C.inverted()

lods = {}
for name in sorted({p["asset"] for p in pieces}):
    src = import_asset(name)
    for lod in sorted({p["lod"] for p in pieces if p["asset"] == name}):
        lods[(name, lod)] = lod_mesh(src, TRIS[(name, lod)])
    bpy.data.objects.remove(src)

chunks = {}
for p in pieces:
    x, y, z = p["pos"]
    key = (p["role"], p["lod"], math.floor(x / CHUNK), math.floor(y / CHUNK))
    chunks.setdefault(key, []).append(p)

files, total = [], 0
for key, group in sorted(chunks.items()):
    # Split further when a chunk would pass the per-mesh limit
    parts, cur, cur_tris = [], [], 0
    for p in group:
        t = len(lods[(p["asset"], p["lod"])].polygons)
        if cur and cur_tris + t > MAX_TRIS:
            parts.append(cur)
            cur, cur_tris = [], 0
        cur.append(p)
        cur_tris += t
    parts.append(cur)
    for pi, part in enumerate(parts):
        objs = []
        for p in part:
            mesh = lods[(p["asset"], p["lod"])].copy()
            o = bpy.data.objects.new(p["asset"], mesh)
            bpy.context.scene.collection.objects.link(o)
            M = Matrix.Translation(p["pos"]) @ Matrix.Rotation(math.radians(p["yaw"]), 4, "Z") @ \
                Matrix.Diagonal((*p["scale"], 1.0))
            # The asset's local Blender metres are game cm through Ci; place in game space; back to Blender
            o.matrix_world = C @ M @ Ci
            objs.append(o)
        for o in bpy.data.objects:
            o.select_set(False)
        for o in objs:
            o.select_set(True)
        bpy.context.view_layer.objects.active = objs[0]
        if len(objs) > 1:
            bpy.ops.object.join()
        obj = bpy.context.view_layer.objects.active
        name = f"coast_{key[0]}_{key[1]}_{key[2]}_{key[3]}_{pi}".replace("-", "m")
        obj.name = name
        path = out_dir / f"{name}.gltf"
        bpy.ops.export_scene.gltf(filepath=str(path), export_format="GLTF_SEPARATE", use_selection=True,
                                  export_texture_dir="textures", export_yup=True, export_apply=True)
        doc = json.loads(path.read_text())
        doc.setdefault("asset", {}).setdefault("extras", {}).update({"scct_scale": 100, "remake": "coast"})
        path.write_text(json.dumps(doc))
        tris = len(obj.data.polygons)
        total += tris
        files.append(f"coast/{path.name}")
        print(f"wrote {path.name}: {len(part)} pieces, {tris} triangles")
        bpy.data.objects.remove(obj)

(out_dir / "files.json").write_text(json.dumps({"meshes": files, "triangles": total}, indent=1))
print(f"{len(files)} files, {total} triangles")
