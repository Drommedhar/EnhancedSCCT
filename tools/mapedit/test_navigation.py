"""Offline checks for SCCTEd command generation. Run with python tools/mapedit/test_navigation.py."""

import tempfile
import unittest
from pathlib import Path

from bundle import actors, object_path
from navigation import gameplay_commands, resolve_patrols, surface


class Navigation(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        meshes = self.root / "meshes"
        meshes.mkdir()
        (meshes / "Test.ase").write_text(
            "*MESH_VERTEX 0 0 0 10\n*MESH_VERTEX 1 -500 0 10\n"
            "*MESH_VERTEX 2 0 500 10\n*MESH_FACE 0: A: 0 B: 1 C: 2\n"
        )
        self.paste = self.root / "paste.t3d"
        self.paste.write_text(
            "Begin Map\nBegin Actor Class=NavMeshActor Name=GP_Nav1\n"
            "    StaticMesh=StaticMesh'MyLevel.EnhancedEdits.Test'\n"
            "    Location=(X=20,Y=90,Z=40)\n    Rotation=(Yaw=16384)\nEnd Actor\n"
            "Begin Actor Class=EPeoplesVoiceSoldier Name=GP_Guard1\n"
            '    Default=(GType=GOAL_Patrol,NameId="GP_Guard1_Patrol")\n'
            "    Location=(X=10,Y=120,Z=140)\nEnd Actor\n"
            "Begin Actor Class=EInfoPoint Name=GP_One\n"
            "    Location=(X=-20,Y=150,Z=140)\nEnd Actor\n"
            "Begin Actor Class=EInfoPoint Name=GP_Two\n"
            "    Location=(X=-20,Y=310,Z=140)\nEnd Actor\nEnd Map\n"
        )
        self.routes = [
            {
                "ID": "GP_Guard1_Patrol",
                "bCircular": True,
                "Info": [
                    {"Point": name, "SleepTime": i, "WaitFocus": "", "Anim": ""}
                    for i, name in enumerate(("GP_One", "GP_Two"))
                ],
            }
        ]

    def test_sloped(self):
        face = ((0, 0, 0), (0, 10, 0), (10, 0, 10))
        self.assertTrue(surface((5, 5, 170), face))
        self.assertFalse(surface((5, 5, 171), face))
        self.assertFalse(surface((6, 6, 10), face))
        self.assertFalse(surface((0, 0, 0), [face[0]] * 3))

    def test_rotated_floor(self):
        resolve_patrols(self.paste, None, self.routes, actors)
        self.assertEqual(self.routes[0]["goalNav"], "GP_Nav1")
        edits = {
            "mode": "new",
            "paste": "paste.t3d",
            "pendingPatrols": self.routes,
            "actors": [
                {"class": "NavMeshActor"},
                {"class": "ECustomObjectiveInteraction"},
            ],
        }
        commands = gameplay_commands(self.root, edits, actors, object_path)
        self.assertEqual(len(commands), 2)
        self.assertEqual(
            (self.root / "bindings.txt").read_text().splitlines(),
            [
                "LevelInfo Patterns Objectives",
                "GP_Nav1 NavMesh Build",
                "GP_Guard1 GoalNav GP_Nav1",
            ],
        )
        self.assertEqual(
            (self.root / "patrol0.txt").read_text().splitlines(),
            ["GP_Guard1_Patrol", "GP_One 0 - -", "GP_Two 1 - -"],
        )

    def test_idle_nav(self):
        self.paste.write_text(
            self.paste.read_text().replace("GOAL_Patrol", "GOAL_Wait")
        )
        edits = {"mode": "new", "paste": "paste.t3d", "actors": []}
        gameplay_commands(self.root, edits, actors, object_path)
        self.assertIn(
            "GP_Guard1 GoalNav GP_Nav1", (self.root / "bindings.txt").read_text()
        )

    def test_unreachable(self):
        self.paste.write_text(self.paste.read_text().replace("Y=310", "Y=910"))
        with self.assertRaisesRegex(ValueError, "GP_Guard1: select one navmesh"):
            resolve_patrols(self.paste, None, self.routes, actors)


if __name__ == "__main__":
    unittest.main()
