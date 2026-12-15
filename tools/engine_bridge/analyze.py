"""Compare Lighthouse captures to the simulation v1 alignment projection."""

import csv
import itertools
import math
import statistics
import sys
from pathlib import Path

import numpy as np
from generate import figure
from PIL import Image

SIZE = np.array([640, 480])
METERS = 0.019
CORNERS = np.array(list(itertools.product([False, True], repeat=3)))
MODEL = np.asarray(figure())[:, [0, 2, 1]]


def normalize(vector):
    return vector / np.linalg.norm(vector)


def overlay(row, points):
    # Apply the v1 Y/Z swap and the runtime's orthonormalization before projection.
    forward = normalize(row[43:46][[0, 2, 1]])
    up = normalize(row[46:49][[0, 2, 1]])
    right = normalize(np.cross(forward, up))
    basis = np.stack([right, -np.cross(right, forward), forward])
    xyz = (points - row[40:43] * METERS)[:, [0, 2, 1]] @ basis.T
    scale = SIZE[1] / (2 * xyz[:, 2:3] * math.tan(row[49] / 2))
    return SIZE / 2 + xyz[:, :2] * scale


def compare(row, yellow):
    clip = np.append(row[5:8], 1) @ row[8:24].reshape(4, 4) @ row[24:40].reshape(4, 4)
    if clip[3] <= 0 or not row[50]:
        return None
    game = (1 + clip[:2] * [1, -1] / clip[3]) * SIZE / 2
    if np.any(game < 0) or np.any(game >= SIZE):
        return None
    center = row[62:65] * METERS
    mesh = MODEL @ row[53:62].reshape(3, 3) + center
    corners = np.where(CORNERS, mesh.max(axis=0), mesh.min(axis=0))
    pixels = overlay(row, np.vstack([center, corners]))
    rounded = np.floor(pixels + 0.5).astype(int)
    hits = sum(
        0 <= x < SIZE[0] and 0 <= y < SIZE[1] and yellow[y, x] for x, y in rounded[1:]
    )
    return np.linalg.norm(game - pixels[0]), np.linalg.norm(game - rounded[0]), hits


def game_memory(folder):
    start = int((folder / "events.txt").read_text().split()[1])
    memory = np.loadtxt(folder / "memory.csv", delimiter=",")
    sample = memory[(memory[:, 0] >= start + 1000) & (memory[:, 0] < start + 11000)]
    print(folder.name, "game peak WS / private MiB", sample[:, 1:3].max(axis=0) / 2**20)


def analyze(folder):
    events = dict(
        line.split() for line in (folder / "events.txt").read_text().splitlines()
    )
    with (folder / "EngineBridge.csv").open() as source:
        rows = {int(r[1]): np.array(r[:65], dtype=float) for r in csv.reader(source)}
    print(
        "captures",
        len(rows),
        "actor range",
        min(r[3] for r in rows.values()),
        max(r[3] for r in rows.values()),
    )
    window = [r for r in rows.values() if abs(r[0] - int(events["kill"])) <= 500]
    worst = max(r[51] for r in window)
    print("kill +/-500 ms worst interval", worst)
    assert worst < 50 and max(np.diff([r[0] for r in window])) < 50
    image = np.array(Image.open(folder / "EnhancedRuntime.png"))
    yellow = (image[:, :, 0] == 255) & (image[:, :, 1] >= 225) & (image[:, :, 2] < 60)
    presented = []
    for name in ["first.log", "last.log"]:
        lines = (folder / name).read_text().splitlines()
        assert any(line.startswith("state connected") for line in lines)
        assert not any(line.startswith("error") for line in lines)
        frames = [line.split() for line in lines if line.startswith("frame ")]
        print(name, len(frames), frames[0], frames[-1])
        if name == "last.log":
            print(
                "restart to first present (ms)",
                int(frames[0][-1]) - int(events["restart"]),
            )
        presented.extend(frames)
    times = sorted(float(f[3]) for f in presented)
    print(
        "latency median / nearest rank p99 ms",
        statistics.median(times),
        times[math.ceil(0.99 * len(times)) - 1],
    )
    print(
        "runtime peak WS / private MiB",
        [max(int(f[i]) for f in presented) / 2**20 for i in [6, 7]],
    )
    matches = {int(f[2]): compare(rows[int(f[2])], yellow) for f in presented}
    visible = {k: v for k, v in matches.items() if v is not None}
    errors = np.array(list(visible.values()))
    print(
        "in view",
        len(visible),
        "median and max errors px",
        np.median(errors[:, :2], axis=0),
        errors[:, :2].max(axis=0),
    )
    best = max(visible, key=lambda k: visible[k][2])
    print("most yellow bound corners", best, visible[best])
    assert len(visible) > 10 and errors[:, 1].max() < 1
    game_memory(folder)


if __name__ == "__main__":
    analyze(Path(sys.argv[1]))
    disabled = Path(sys.argv[2])
    assert not (disabled / "EngineBridge.csv").exists()
    assert "[EngineBridge] Enabled = 0" in (disabled / "EnhancedSCCT.log").read_text(
        encoding="utf-8", errors="replace"
    )
    game_memory(disabled)
