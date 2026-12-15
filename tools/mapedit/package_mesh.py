"""Read the cooked SCCT static mesh render buffers when OBJ EXPORT refuses strips."""

import io
import logging
import math
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import extract_textures as ue

log = logging.getLogger(__name__)


def count(stream, limit):
    value = ue.read_compact_index(stream)
    if not 0 <= value <= limit:
        raise ValueError(f"invalid stream count {value}")
    return value


def section(stream, indices, vertices):
    _, strip, first, low, high, triangles, primitives, _ = struct.unpack(
        "<II5HI", stream.read(22)
    )
    ue.read_compact_index(stream)  # material reference
    if strip > 1 or high >= vertices or low > high:
        raise ValueError("invalid render section")
    faces = []
    for i in range(primitives):
        start = first + (i if strip else 3 * i)
        a, b, c = indices[start : start + 3]
        if min(a, b, c) < low or max(a, b, c) > high:
            raise ValueError("index outside section")
        if strip and len({a, b, c}) != 3:
            continue
        faces.append((b, a, c) if strip and i % 2 else (a, b, c))
    if len(faces) != triangles:
        raise ValueError(f"section expected {triangles} triangles, found {len(faces)}")
    return faces


def decode(data):
    stream = io.BytesIO(data)
    stream.seek(41)  # UPrimitive bounds
    vertices = [
        struct.unpack("<fffhh12x", stream.read(28)) for _ in range(count(stream, 65536))
    ]
    if not all(math.isfinite(x) for v in vertices for x in v):
        raise ValueError("nonfinite position")
    stream.seek(4, 1)
    size = count(stream, len(data) // 2)
    indices = struct.unpack(f"<{size}H", stream.read(size * 2))
    stream.seek(4, 1)
    edges = count(stream, len(data) // 2)
    stream.seek(edges * 2 + 8, 1)
    color_streams = struct.unpack("<I", stream.read(4))[0]
    if color_streams > 8:
        raise ValueError("invalid color stream count")
    for _ in range(color_streams):
        colors = count(stream, len(vertices))
        stream.seek(colors * 4 + 4, 1)
    faces = [
        (slot, *face)
        for slot in range(count(stream, 1024))
        for face in section(stream, indices, len(vertices))
    ]
    if not faces:
        raise ValueError("empty render buffer")
    return vertices, faces


def ase(name, materials, vertices, faces):
    lines = ["*3DSMAX_ASCIIEXPORT 200", "*MATERIAL_LIST {", "*MATERIAL 0 {"]
    for slot in range(max(face[0] for face in faces) + 1):
        path = materials.get(slot, "Default")
        bitmap = path.replace(".", "\\") + ".tga"
        lines.extend(
            [
                f"*SUBMATERIAL {slot} {{",
                f'*MATERIAL_NAME "{path.split(".")[-1]}"',
                "*MAP_DIFFUSE {",
                f'*BITMAP "{bitmap}"',
                "}",
                "}",
            ]
        )
    lines.extend(
        [
            "}",
            "}",
            "*GEOMOBJECT {",
            f'*NODE_NAME "{name}"',
            "*MESH {",
            f"*MESH_NUMVERTEX {len(vertices)}",
            f"*MESH_NUMFACES {len(faces)}",
            "*MESH_VERTEX_LIST {",
        ]
    )
    lines.extend(
        f"*MESH_VERTEX {i} {-x:.9g} {y:.9g} {z:.9g}"
        for i, (x, y, z, _, _) in enumerate(vertices)
    )
    lines.extend(["}", "*MESH_FACE_LIST {"])
    lines.extend(
        f"*MESH_FACE {i}: A: {a} B: {b} C: {c} *MESH_MTLID {s}"
        for i, (s, a, b, c) in enumerate(faces)
    )
    lines.extend(["}", f"*MESH_NUMTVERTEX {len(vertices)}", "*MESH_TVERTLIST {"])
    lines.extend(
        f"*MESH_TVERT {i} {u / 2048} {1 - v / 2048} 0"
        for i, (_, _, _, u, v) in enumerate(vertices)
    )
    lines.extend(["}", f"*MESH_NUMTVFACES {len(faces)}", "*MESH_TFACELIST {"])
    lines.extend(f"*MESH_TFACE {i} {a} {b} {c}" for i, (_, a, b, c) in enumerate(faces))
    return "\n".join(lines + ["}", "}", "*MATERIAL_REF 0", "}", ""])


def recover(game, level, targets):
    path = game / "System" / "dynamic-pc.umd"
    archive = ue.UmdArchive.open(path) if path.exists() else None
    packages = (
        {Path(p).stem.lower(): p for p in archive.entries if p.lower().endswith(".usx")}
        if archive
        else {}
    )
    packages.update(
        {p.stem.lower(): p for p in (game / "Data" / "StaticMeshes").glob("*.usx")}
    )
    packages["mylevel"] = game / "Data" / "Maps" / level
    groups = {}
    for ref, target in targets.items():
        groups.setdefault(ref.split(".")[0].lower(), {})[ref.lower()] = target
    for key, group in groups.items():
        source = packages.get(key)
        if not source:
            continue
        data = (
            source.read_bytes()
            if isinstance(source, Path)
            else archive.read_entry(source)
        )
        pkg = ue.parse_unreal_package(key, str(source), Path(source).suffix, data)
        if not pkg:
            continue
        for obj in pkg.exports:
            ref = pkg.export_full_name(obj).lower()
            if obj.class_name != "StaticMesh" or ref not in group:
                continue
            try:
                _, offset = ue.parse_object_properties(pkg, obj)
                start = obj.serial_offset
                geometry = decode(data[start + offset : start + obj.serial_size])
                materials = {
                    s: m for s, _, m in ue.parse_static_mesh_materials(pkg, obj)
                }
                group[ref].write_text(
                    ase(obj.name, materials, *geometry), encoding="latin-1"
                )
                log.info("Package preview %s: %d triangles", ref, len(geometry[1]))
            except (ValueError, EOFError, IndexError, struct.error) as error:
                log.warning("Package preview failed for %s: %s", ref, error)
                continue


def available(paths):
    found = {
        m: f"meshes/{p.name}"
        for m, p in paths.items()
        if p.is_file() and p.stat().st_size
    }
    return found, sorted(paths.keys() - found.keys())


def previews(paths, game, level):
    meshes, missing = available(paths)
    if missing and game:
        recover(Path(game), level, {m: paths[m] for m in missing})
        return available(paths)
    return meshes, missing
