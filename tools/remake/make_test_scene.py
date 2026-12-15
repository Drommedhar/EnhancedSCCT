"""Build and install the two-mesh 01_Lighthouse remake smoke scene."""

from __future__ import annotations

import argparse
import json
import math
import struct
from pathlib import Path

import numpy as np
from PIL import Image, ImageOps


ROOT = Path(__file__).resolve().parents[2]
ASSETS = ROOT.parent / "content" / "library" / "rock_coastal_dark"
DEFAULT_OUTPUT = Path(r"D:\SteamLibrary\steamapps\common\Splintercell Chaos Theory\System\plugins\EnhancedSCCT\Remake\01_Lighthouse_test")
HIDE_ROCK_KEY = "6CB354E5E21CB00D"


class Glb:
    def __init__(self) -> None:
        self.binary = bytearray()
        self.views: list[dict] = []
        self.accessors: list[dict] = []
        self.meshes: list[dict] = []
        self.nodes: list[dict] = []
        self.materials: list[dict] = []
        self.images: list[dict] = []
        self.textures: list[dict] = []
        self.samplers: list[dict] = []

    def view(self, data: bytes, target: int | None = None) -> int:
        while len(self.binary) % 4:
            self.binary.append(0)
        entry = {"buffer": 0, "byteOffset": len(self.binary), "byteLength": len(data)}
        if target is not None:
            entry["target"] = target
        self.binary.extend(data)
        self.views.append(entry)
        return len(self.views) - 1

    def accessor(self, values: np.ndarray, kind: str, target: int, component: int = 5126, bounds: bool = False) -> int:
        array = np.ascontiguousarray(values)
        view = self.view(array.tobytes(), target)
        entry = {"bufferView": view, "componentType": component, "count": int(array.shape[0]), "type": kind}
        if bounds:
            entry["min"] = array.min(axis=0).tolist()
            entry["max"] = array.max(axis=0).tolist()
        self.accessors.append(entry)
        return len(self.accessors) - 1

    def png_texture(self, image: Image.Image, colour: bool) -> int:
        from io import BytesIO

        image = image.convert("RGBA" if colour else "RGB")
        stream = BytesIO()
        image.save(stream, format="PNG", optimize=True)
        view = self.view(stream.getvalue())
        self.images.append({"bufferView": view, "mimeType": "image/png"})
        self.textures.append({"sampler": 0, "source": len(self.images) - 1})
        if not self.samplers:
            self.samplers.append({"magFilter": 9729, "minFilter": 9987, "wrapS": 10497, "wrapT": 10497})
        return len(self.textures) - 1

    def mesh(self, name: str, positions: np.ndarray, normals: np.ndarray, uv: np.ndarray,
             indices: np.ndarray, material: int, extras: dict | None = None) -> None:
        attrs = {
            "POSITION": self.accessor(positions.astype(np.float32), "VEC3", 34962, bounds=True),
            "NORMAL": self.accessor(normals.astype(np.float32), "VEC3", 34962),
            "TEXCOORD_0": self.accessor(uv.astype(np.float32), "VEC2", 34962),
        }
        index_accessor = self.accessor(indices.astype(np.uint32), "SCALAR", 34963, component=5125)
        self.meshes.append({"name": name, "primitives": [{"attributes": attrs, "indices": index_accessor, "material": material}]})
        node = {"name": name, "mesh": len(self.meshes) - 1}
        if extras:
            node["extras"] = extras
        self.nodes.append(node)

    def write(self, path: Path) -> None:
        doc = {
            "asset": {"version": "2.0", "generator": "EnhancedSCCT remake test", "extras": {"scct_scale": 100}},
            "scene": 0, "scenes": [{"nodes": list(range(len(self.nodes)))}], "nodes": self.nodes,
            "meshes": self.meshes, "materials": self.materials, "accessors": self.accessors,
            "bufferViews": self.views, "buffers": [{"byteLength": len(self.binary)}],
        }
        if self.images:
            doc.update(images=self.images, textures=self.textures, samplers=self.samplers)
        json_chunk = json.dumps(doc, separators=(",", ":")).encode("utf-8")
        json_chunk += b" " * ((-len(json_chunk)) % 4)
        self.binary.extend(b"\0" * ((-len(self.binary)) % 4))
        total = 12 + 8 + len(json_chunk) + 8 + len(self.binary)
        path.parent.mkdir(parents=True, exist_ok=True)
        with path.open("wb") as output:
            output.write(struct.pack("<4sII", b"glTF", 2, total))
            output.write(struct.pack("<I4s", len(json_chunk), b"JSON"))
            output.write(json_chunk)
            output.write(struct.pack("<I4s", len(self.binary), b"BIN\0"))
            output.write(self.binary)


def load_textures() -> tuple[Image.Image, Image.Image, Image.Image, Image.Image]:
    def read(name: str) -> Image.Image:
        image = Image.open(ASSETS / name).convert("RGB")
        image.thumbnail((1024, 1024), Image.Resampling.LANCZOS)
        return image

    diffuse = read("seaside_rock_diff_4k.png")
    directx_normal = read("seaside_rock_nor_dx_4k.png")
    normal = ImageOps.invert(directx_normal)
    # ImageOps.invert flips all channels; restore red and blue, leaving the green inversion glTF requires.
    dx = np.asarray(directx_normal).copy()
    gl = np.asarray(normal).copy()
    gl[..., 0] = dx[..., 0]
    gl[..., 2] = dx[..., 2]
    normal = Image.fromarray(gl, "RGB")
    rough = read("seaside_rock_rough_4k.png")
    gray = np.asarray(rough)[..., 0]
    packed = np.stack((np.zeros_like(gray), gray, np.zeros_like(gray)), axis=-1)
    return diffuse, normal, Image.fromarray(packed, "RGB"), read("seaside_rock_disp_4k.png")


def grid_mesh(height_image: Image.Image, columns: int = 317, rows: int = 317) -> tuple[np.ndarray, ...]:
    heights = np.asarray(height_image.convert("L").resize((columns, rows), Image.Resampling.BILINEAR), dtype=np.float32) / 255.0
    u = np.linspace(0.0, 1.0, columns, dtype=np.float32)
    v = np.linspace(0.0, 1.0, rows, dtype=np.float32)
    uu, vv = np.meshgrid(u, v)
    # This slab sits west of the lighthouse rock, well out over the water and away from the route.
    game_x = -4650.0 + uu * 1900.0
    game_y = 3136.0 + vv * 1500.0
    game_z = -805.3 + (heights - 0.5) * 55.0 + 5.0 * np.sin(uu * math.tau * 3.0) * np.sin(vv * math.tau * 2.0)
    positions = np.stack((game_x / 100.0, game_z / 100.0, game_y / 100.0), axis=-1).reshape(-1, 3)
    uv = np.stack((uu, vv), axis=-1).reshape(-1, 2)
    triangles = []
    for y in range(rows - 1):
        base = y * columns
        for x in range(columns - 1):
            a = base + x
            b = a + 1
            c = a + columns
            d = c + 1
            # dump_to_glb uses this order before the handedness swap in the runtime loader.
            triangles.extend((a, c, d, a, d, b))
    indices = np.asarray(triangles, dtype=np.uint32)
    faces = indices.reshape(-1, 3)
    points = positions[faces]
    face_normals = np.cross(points[:, 1] - points[:, 0], points[:, 2] - points[:, 0])
    normals = np.zeros_like(positions)
    np.add.at(normals, faces[:, 0], face_normals)
    np.add.at(normals, faces[:, 1], face_normals)
    np.add.at(normals, faces[:, 2], face_normals)
    normals /= np.maximum(np.linalg.norm(normals, axis=1, keepdims=True), 1e-8)
    return positions, normals, uv, indices


def pillar_mesh(segments: int = 48) -> tuple[np.ndarray, ...]:
    # A rough, tapering column on the rock's seaward edge, based at sea level.
    center_x, center_y, base_z = -1475.0, 3136.0, -805.3
    ring_heights = (0.0, 320.0, 640.0)
    ring_radii = (78.0, 64.0, 43.0)
    positions, normals, uv, indices = [], [], [], []
    for ring, (height, radius) in enumerate(zip(ring_heights, ring_radii)):
        for segment in range(segments):
            angle = math.tau * segment / segments
            rough = 1.0 + 0.035 * math.sin(segment * 3.7 + ring)
            x = center_x + math.cos(angle) * radius * rough
            y = center_y + math.sin(angle) * radius * rough
            z = base_z + height + 10.0 * math.sin(segment * 1.8 + ring)
            positions.append((x / 100.0, z / 100.0, y / 100.0))
            nx, ny = math.cos(angle), math.sin(angle)
            normals.append((nx * 0.707, 0.707, ny * 0.707))
            uv.append((segment / segments * 4.0, ring / (len(ring_heights) - 1) * 4.0))
    for ring in range(len(ring_heights) - 1):
        for segment in range(segments):
            a = ring * segments + segment
            b = ring * segments + (segment + 1) % segments
            c = a + segments
            d = b + segments
            indices.extend((a, c, d, a, d, b))
    positions = np.asarray(positions, dtype=np.float32)
    normals = np.asarray(normals, dtype=np.float32)
    uv = np.asarray(uv, dtype=np.float32)
    indices = np.asarray(indices, dtype=np.uint32)
    return positions, normals, uv, indices


def make_scene(output: Path) -> None:
    diffuse, normal, packed_orm, displacement = load_textures()
    slab = Glb()
    diffuse_index = slab.png_texture(diffuse, True)
    normal_index = slab.png_texture(normal, False)
    orm_index = slab.png_texture(packed_orm, False)
    slab.materials.append({
        "name": "Remake_SeasideRock",
        "doubleSided": True,
        "pbrMetallicRoughness": {
            "baseColorTexture": {"index": diffuse_index},
            "metallicRoughnessTexture": {"index": orm_index},
            "metallicFactor": 0.0,
            "roughnessFactor": 1.0,
        },
        "normalTexture": {"index": normal_index, "scale": 1.0},
    })
    slab.mesh("Remake_SeaSlab", *grid_mesh(displacement), 0, {"twoSided": True})
    slab.write(output / "terrain" / "sea_slab.glb")

    pillar = Glb()
    pillar_diffuse_index = pillar.png_texture(diffuse, True)
    pillar_normal_index = pillar.png_texture(normal, False)
    pillar_orm_index = pillar.png_texture(packed_orm, False)
    pillar.materials.append({
        "name": "Remake_PillarStone",
        "doubleSided": False,
        "pbrMetallicRoughness": {
            "baseColorTexture": {"index": pillar_diffuse_index},
            "metallicRoughnessTexture": {"index": pillar_orm_index},
            "baseColorFactor": [0.24, 0.19, 0.14, 1.0],
            "metallicFactor": 0.0,
            "roughnessFactor": 0.88,
        },
        "normalTexture": {"index": pillar_normal_index, "scale": 1.0},
    })
    pillar.mesh("Remake_SeawardPillar", *pillar_mesh(), 0)
    pillar.write(output / "rock" / "seaward_pillar.glb")
    (output / "scene.json").write_text(json.dumps({
        "meshes": ["terrain/sea_slab.glb", "rock/seaward_pillar.glb"],
        "hide": [f"key:{HIDE_ROCK_KEY}"],
    }, indent=2) + "\n", encoding="utf-8")
    print(f"Installed remake test scene at {output}")
    print("Slab triangles: 199,712; pillar triangles: 192; hidden instance key:", HIDE_ROCK_KEY)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=DEFAULT_OUTPUT)
    args = parser.parse_args()
    make_scene(args.output)


if __name__ == "__main__":
    main()
