"""The level dump (PathTracingDev.LevelDump) as a glTF scene: the remake's layout cage.

    python tools/remake/dump_to_glb.py <LevelDump\\<map> dir> <out.glb>

Every traced instance is baked into world space as its own mesh (named after its mesh or material), with its flags,
material, zone and key in the node's extras. The level's actors that matter for the layout (player start, navigation
and info points, lights, interactions, volumes) are empty nodes with their class and properties in their extras.
Space: tools/remake/ue_space.py.
"""
import json
import struct
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).parent))
import ue_space  # noqa: E402

ACTOR_CLASSES_PREFIX = ("E", "X", "Blocking", "NavMesh", "Light", "Brush", "Emitter", "Mover", "Zone")
SKIP_ACTOR_CLASSES = {"StaticMeshActor", "CollisionMeshActor"}  # their meshes are in the geometry


def load_dump(folder: Path):
    level = json.loads((folder / "level.json").read_text(encoding="utf-8"))
    blob = (folder / "geometry.bin").read_bytes()
    geos = []
    for g in level["geometries"]:
        nv, ni, off = g["vertices"], g["indices"], g["offset"]
        v = np.frombuffer(blob, dtype=np.float32, count=nv * 8, offset=off).reshape(nv, 8)
        i = np.frombuffer(blob, dtype=np.uint32, count=ni, offset=off + nv * 32)
        geos.append((v, i))
    return level, geos


def world_vertices(v, row_matrix, in_world):
    m = np.asarray(row_matrix, dtype=np.float64).reshape(4, 4)
    p = v[:, 0:3].astype(np.float64)
    n = v[:, 3:6].astype(np.float64)
    if not in_world:
        p = np.hstack([p, np.ones((len(p), 1))]) @ m
        p = p[:, :3]
        lin = m[:3, :3]
        n = n @ np.linalg.inv(lin).T
    ln = np.linalg.norm(n, axis=1, keepdims=True)
    n = np.where(ln > 1e-8, n / np.maximum(ln, 1e-8), np.array([0.0, 0.0, 1.0]))
    return p, n


class GlbWriter:
    def __init__(self):
        self.bin = bytearray()
        self.views, self.accessors, self.meshes, self.nodes, self.materials = [], [], [], [], []
        self.material_index = {}

    def _view(self, data: bytes, target=None):
        while len(self.bin) % 4:
            self.bin += b"\0"
        view = {"buffer": 0, "byteOffset": len(self.bin), "byteLength": len(data)}
        if target:
            view["target"] = target
        self.bin += data
        self.views.append(view)
        return len(self.views) - 1

    def _accessor(self, arr, component, kind, target, minmax=False):
        a = {"bufferView": self._view(arr.tobytes(), target), "componentType": component, "count": int(arr.shape[0]),
             "type": kind}
        if minmax:
            a["min"] = arr.min(axis=0).tolist()
            a["max"] = arr.max(axis=0).tolist()
        self.accessors.append(a)
        return len(self.accessors) - 1

    def material(self, name, colour):
        if name not in self.material_index:
            self.material_index[name] = len(self.materials)
            self.materials.append({"name": name, "pbrMetallicRoughness": {"baseColorFactor": colour + [1.0],
                                   "metallicFactor": 0.0, "roughnessFactor": 0.9}, "doubleSided": True})
        return self.material_index[name]

    @staticmethod
    def orient(pos, nrm, idx):
        """Triangles (n, 3) wound counter-clockwise about their vertices' normals, as glTF expects (front = CCW)."""
        t = idx.reshape(-1, 3)
        a, b, c = pos[t[:, 0]], pos[t[:, 1]], pos[t[:, 2]]
        face = np.cross(b - a, c - a)
        flip = np.einsum("ij,ij->i", face, nrm[t[:, 0]] + nrm[t[:, 1]] + nrm[t[:, 2]]) < 0
        t = t.copy()
        t[flip] = t[flip][:, ::-1]
        return t.reshape(-1)

    def mesh(self, name, pos, nrm, uv, idx, material):
        prim = {"attributes": {
            "POSITION": self._accessor(pos.astype(np.float32), 5126, "VEC3", 34962, minmax=True),
            "NORMAL": self._accessor(nrm.astype(np.float32), 5126, "VEC3", 34962),
            "TEXCOORD_0": self._accessor(uv.astype(np.float32), 5126, "VEC2", 34962)},
            "indices": self._accessor(idx.astype(np.uint32), 5125, "SCALAR", 34963), "material": material}
        self.meshes.append({"name": name, "primitives": [prim]})
        return len(self.meshes) - 1

    def node(self, node):
        self.nodes.append(node)
        return len(self.nodes) - 1

    def write(self, path: Path, roots, extras):
        doc = {"asset": {"version": "2.0", "generator": "EnhancedSCCT dump_to_glb", "extras": extras},
               "scene": 0, "scenes": [{"nodes": roots}], "nodes": self.nodes, "meshes": self.meshes,
               "materials": self.materials, "accessors": self.accessors, "bufferViews": self.views,
               "buffers": [{"byteLength": len(self.bin)}]}
        js = json.dumps(doc, separators=(",", ":")).encode("utf-8")
        js += b" " * ((4 - len(js) % 4) % 4)
        while len(self.bin) % 4:
            self.bin += b"\0"
        with open(path, "wb") as f:
            f.write(struct.pack("<III", 0x46546C67, 2, 12 + 8 + len(js) + 8 + len(self.bin)))
            f.write(struct.pack("<II", len(js), 0x4E4F534A) + js)
            f.write(struct.pack("<II", len(self.bin), 0x004E4942) + bytes(self.bin))


def colour_for(name):
    h = abs(hash(name)) % 360
    import colorsys
    return list(colorsys.hsv_to_rgb(h / 360.0, 0.25, 0.7))


def main(folder: Path, out: Path):
    level, geos = load_dump(folder)
    w = GlbWriter()
    groups = {}
    for inst in level["instances"]:
        flags = set(inst["flags"])
        v, i = geos[inst["geometry"]]
        if len(i) < 3:
            continue
        p, n = world_vertices(v, inst["rowMatrix"], "world" in flags)
        if not np.all(np.isfinite(p)):
            continue
        tri = i.reshape(-1, 3)
        if ue_space.flips_handedness():
            tri = tri[:, ::-1]
        mat = w.material(inst["material"] or "?", colour_for(inst["material"] or "?"))
        mesh_name = inst["mesh"].split(".")[-1] if inst["mesh"] else ("BSP_" if "world" in flags else "") + inst["material"]
        mi = w.mesh(mesh_name, ue_space.ue_to_gltf_points(p), ue_space.ue_to_gltf_dirs(n), v[:, 6:8], tri.reshape(-1), mat)
        kind = "sky" if ("sky" in flags or "skyDome" in flags) else "water" if "water" in flags else \
            "fx" if ("fogSource" in flags or "glowOnly" in flags) else \
            "translucent" if "translucent" in flags else "standin" if "standIn" in flags else \
            "bsp" if "world" in flags else "mesh"
        node = w.node({"name": f"{mesh_name}#{inst['key'][-6:]}", "mesh": mi, "extras": {
            "key": inst["key"], "material": inst["material"], "mesh": inst["mesh"], "zone": inst["zone"],
            "flags": inst["flags"], "anchor": inst["anchor"]}})
        groups.setdefault(kind, []).append(node)
    roots = [w.node({"name": f"GEO_{k}", "children": v}) for k, v in sorted(groups.items())]

    actors_path = folder / "actors.json"
    if actors_path.exists():
        actors = json.loads(actors_path.read_text(encoding="utf-8"))["actors"]
        by_class = {}
        for a in actors:
            cls = a["class"]
            if cls in SKIP_ACTOR_CLASSES or not cls.startswith(ACTOR_CLASSES_PREFIX):
                continue
            loc = a["props"].get("Location")
            if not isinstance(loc, dict):
                continue
            q = ue_space.ue_to_gltf_points([loc["f"][:3]])[0]
            keep = {k: a["props"][k] for k in ("Tag", "Event", "CollisionRadius", "CollisionHeight", "StaticMesh",
                                               "bHidden", "Rotation", "DrawScale3D") if k in a["props"]}
            node = w.node({"name": a["name"], "translation": q.tolist(), "extras": {"class": cls, **keep}})
            by_class.setdefault(cls, []).append(node)
        actor_roots = [w.node({"name": f"CLS_{c}", "children": v}) for c, v in sorted(by_class.items())]
        roots.append(w.node({"name": "ACTORS", "children": actor_roots}))
    w.write(out, roots, {"map": level["map"], "space": "tools/remake/ue_space.py"})
    print(f"{out}: {len(w.meshes)} meshes, groups {{{', '.join(f'{k}: {len(v)}' for k, v in sorted(groups.items()))}}}")


if __name__ == "__main__":
    main(Path(sys.argv[1]), Path(sys.argv[2]))
