"""Synthetic tests of mission and repeated stock trace comparison."""

import tempfile
import unittest
from pathlib import Path

from compare_ai import common_distance, separation
from mission_trace import check_objectives, load, report, stop_deltas


def log(name, remake, tag="Stefano"):
    redirect = (
        "MapRemake: original -> C:\\Maps\\Remake\\01_Lighthouse.scl" if remake else ""
    )
    return f"""MapRemake: installed (enabled={int(remake)}, folder=Remake)
{redirect}
TraceAI: {tag} actor={name} at 10 0 0
TraceStop: moved in ghost mode to 5 0 0
TraceSam: Sam at 5 0 0
TraceAI: pawn 1 follows a path (2 steps) at 10 0 0 actor={name}
TraceAI: pawn 1 follows a path (1 steps) at 520 0 0 actor={name}
TraceAI: {tag} actor={name} at 520 0 0
TraceStop: moved in ghost mode to 99 0 0
TraceSam: Sam at 99 0 0
TraceAI: pawn 1 follows a path (1 steps) at 600 0 0 actor={name}
TraceAI: {tag} actor={name} at 600 0 0
"""


class MissionTrace(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.path = Path(folder.name) / "trace.log"

    def test_compare(self):
        self.path.write_text(log("Pawn0", False))
        stock = load(self.path, False)
        self.path.write_text(log("Pawn2", True))
        edited = load(self.path, True)
        report([stock, stock, edited])
        self.assertEqual(len(edited[2]), 2)
        with self.assertRaisesRegex(ValueError, "map redirect"):
            load(self.path, False)
        edited[0].pop()
        with self.assertRaisesRegex(ValueError, "itineraries"):
            report([stock, stock, edited])

    def test_unequal_coverage(self):
        short = [(1, (0, 0, 0)), (1, (7, 0, 0))]
        long = [(1, (0, 0, 0)), (1, (10, 0, 0))]
        self.assertEqual(separation(short, long), 3)
        self.assertEqual(common_distance(long, short), (7, 0))
        self.assertEqual(common_distance(short, long), (7, 0))
        self.assertEqual(common_distance(short, short), (7, 0))

    def test_positions_without_steering(self):
        lines = log("Pawn0", False).splitlines()
        self.path.write_text(
            "\n".join(line for line in lines if "follows a path" not in line)
        )
        self.assertEqual(load(self.path, False)[2], [])
        self.assertEqual(
            load(self.path, False, positions_only=True)[2], [(0, (520.0, 0.0, 0.0))]
        )

    def test_extraction(self):
        def write(order):
            self.path.write_text(
                "".join(
                    f"TraceObjectives: RemoveObjectiveFromMission id 'OBJ_01_P_{n}0' status={status}\n"
                    for n, status in order
                )
            )

        outcomes = [(2, 2), (1, 1), (3, 1), (4, 1)]
        write(outcomes)
        check_objectives(self.path)
        for incomplete in (
            outcomes[:-1],
            list(reversed(outcomes)),
            [(2, 1), *outcomes[1:]],
            [],
        ):
            write(incomplete)
            with self.assertRaisesRegex(ValueError, "Lighthouse outcomes"):
                check_objectives(self.path)

    def test_missing_player(self):
        self.path.write_text(log("Pawn0", False).replace("TraceSam: Sam at 99 0 0", ""))
        with self.assertRaisesRegex(ValueError, "missing player"):
            load(self.path, False)

    def test_last_sample_per_visit(self):
        a = [(1, "A", (1, 0, 0)), (1, "A", (3, 0, 0))]
        b = [(1, "A", (4, 0, 0)), (2, "A", (8, 0, 0))]
        self.assertEqual(stop_deltas("A", [a, b, a]), "1 | 1.0 | 0.0")
        with self.assertRaisesRegex(ValueError, "no common visits"):
            stop_deltas("A", [a, b[1:], a])


if __name__ == "__main__":
    unittest.main()
