"""Synthetic SCCT render buffers. No install or extracted data required."""

from pathlib import Path
import struct
import tempfile
import unittest

import bundle
import package_mesh


def sample(indices, triangles, strip=1, colors=False):
    points = [(0, 0), (1, 0), (1, 1), (0, 1)]
    vertices = b"".join(
        struct.pack("<fffhh12x", x, y, 0, x * 2048, y * 2048) for x, y in points
    )
    index_data = struct.pack(f"<B{len(indices)}H", len(indices), *indices)
    section = struct.pack(
        "<II5HIB",
        0,
        strip,
        0,
        0,
        3,
        triangles,
        len(indices) - 2 if strip else triangles,
        0,
        0,
    )
    stream = struct.pack("<IB", 1, 4) + bytes(20) if colors else bytes(4)
    return (
        bytes(41)
        + b"\4"
        + vertices
        + bytes(4)
        + index_data
        + bytes(13)
        + stream
        + b"\1"
        + section
    )


class RenderBuffers(unittest.TestCase):
    def test_null_reference_is_not_a_mesh(self):
        with tempfile.TemporaryDirectory() as folder:
            level = Path(folder) / "level.t3d"
            level.write_text(
                "Begin Actor Class=Mover Name=Empty\nStaticMesh=None\nEnd Actor\n"
                "Begin Actor Class=Mover Name=Full\nStaticMesh=StaticMesh'Pkg.Door'\nEnd Actor\n"
            )
            self.assertEqual(len(bundle.actors(level)), 2)
            self.assertEqual(bundle.mesh_refs(level), ["Pkg.Door"])

    def test_strip(self):
        vertices, faces = package_mesh.decode(sample([0, 1, 2, 3], 2))
        self.assertEqual(faces, [(0, 0, 1, 2), (0, 2, 1, 3)])
        text = package_mesh.ase(
            "Square", {0: "Package.Group.Material"}, vertices, faces
        )
        self.assertIn("*MESH_VERTEX 1 -1 0 0", text)
        self.assertIn("*MESH_TVERT 2 1.0 0.0 0", text)
        self.assertIn(r"Package\Group\Material.tga", text)

    def test_list(self):
        _, faces = package_mesh.decode(sample([0, 1, 2, 2, 3, 0], 2, 0))
        self.assertEqual(faces[-1], (0, 2, 3, 0))

    def test_strip_connector(self):
        _, faces = package_mesh.decode(sample([0, 1, 2, 2, 3, 0], 2))
        self.assertEqual(len(faces), 2)

    def test_vertex_colors(self):
        plain = package_mesh.decode(sample([0, 1, 2, 3], 2))
        colored = package_mesh.decode(sample([0, 1, 2, 3], 2, colors=True))
        self.assertEqual(plain, colored)

    def test_bad_sections(self):
        for data in (sample([0, 1, 2], 2), sample([0, 1, 4], 1)):
            with self.assertRaises(ValueError):
                package_mesh.decode(data)


if __name__ == "__main__":
    unittest.main()
