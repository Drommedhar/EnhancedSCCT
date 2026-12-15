"""Build the Lighthouse proxy stage using only Python's standard library."""

import json
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parent
COLORS = [(0.04, 0.79, 0.68), (1, 0.26, 0.05), (0.8, 0.6, 0.14), (0.21, 0.33, 0.49)]
TRIANGLES = (
    0,
    2,
    1,
    1,
    2,
    3,
    4,
    5,
    6,
    5,
    7,
    6,
    0,
    4,
    2,
    4,
    6,
    2,
    1,
    3,
    5,
    5,
    3,
    7,
    0,
    1,
    4,
    4,
    1,
    5,
    2,
    6,
    3,
    3,
    6,
    7,
)


def box(center, size):
    corners = [
        [
            x + (0.5 if i & (1 << axis) else -0.5) * size[axis]
            for axis, x in enumerate(center)
        ]
        for i in range(8)
    ]
    return [corners[i] for i in TRIANGLES]


def figure():
    points = box((0, 0.16, 0), (0.29, 0.69, 0.44))
    points += box((0, 0.71, 0), (0.27, 0.34, 0.29))
    points += box((0.16, 0.73, 0), (0.06, 0.08, 0.23))
    for sign in (-1, 1):
        points += box((0, -0.54, sign * 0.13), (0.22, 0.68, 0.18))
        points += box((0, 0.15, sign * 0.31), (0.18, 0.6, 0.14))
    return points


def grid():
    points = []
    for i in range(-12, 13):
        points += box((2 * i, 0, 0), (0.04, 0.015, 48))
        points += box((0, 0, 2 * i), (48, 0.015, 0.04))
    return points


def generate():
    data = bytearray()
    layout = {
        "asset": {"version": "2.0"},
        "scene": 0,
        "scenes": [{"nodes": list(range(4))}],
        "nodes": [],
        "materials": [],
        "meshes": [],
        "accessors": [],
        "bufferViews": [],
    }
    objects = [
        ("Diver", figure(), [104, -13.42, 23]),
        ("Watch", figure(), [104, -13.42, 25]),
        ("Gate", box((0, 0, 0), (0.14, 2, 1)), [104, -13.3, 21]),
        ("Grid", grid(), [104, -14.3, 23]),
    ]
    for i, (name, vertices, origin) in enumerate(objects):
        blob = b"".join(struct.pack("<3f", *point) for point in vertices)
        layout["bufferViews"].append(
            {"buffer": 0, "byteLength": len(blob), "byteOffset": len(data)}
        )
        data.extend(blob)
        layout["accessors"].append(
            {
                "bufferView": i,
                "componentType": 5126,
                "count": len(vertices),
                "type": "VEC3",
                "min": list(map(min, zip(*vertices))),
                "max": list(map(max, zip(*vertices))),
            }
        )
        layout["materials"].append(
            {
                "name": name,
                "pbrMetallicRoughness": {
                    "baseColorFactor": [*COLORS[i], 1],
                    "metallicFactor": 0,
                    "roughnessFactor": 0.65,
                },
            }
        )
        layout["meshes"].append(
            {"primitives": [{"attributes": {"POSITION": i}, "material": i}]}
        )
        layout["nodes"].append({"name": name, "mesh": i, "translation": origin})
    layout["buffers"] = [{"byteLength": len(data)}]
    header = json.dumps(layout, separators=(",", ":")).encode()
    header += b" " * (-len(header) % 4)
    (ROOT / "lighthouse.glb").write_bytes(
        struct.pack("<4sII", b"glTF", 2, 28 + len(header) + len(data))
        + struct.pack("<I4s", len(header), b"JSON")
        + header
        + struct.pack("<I4s", len(data), b"BIN\0")
        + data
    )
    lines = [
        'EE1 "lighthouse.glb" 4',
        "104 -13.3 23 7 0.5 0.25 4 0.9 106 -8 26 35 1 0.95 0.85 1",
    ]
    lines.extend(f"{r} {g} {b} 0.65 0 0 0 0 1 1 0" for r, g, b in COLORS)
    (ROOT / "lighthouse.eescene").write_text(
        "\n".join(lines) + "\n", encoding="ascii", newline="\n"
    )


if __name__ == "__main__":
    generate()
