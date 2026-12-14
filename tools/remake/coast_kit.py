"""Where the scanned rock pieces go along the coast: cliff faces on the coastline terrain.py builds, talus at their foot,
and sea stacks offshore. Writes a placement list that coast_kit_build.py (Blender) turns into glTF files.

    python tools/remake/coast_kit.py <cage.npz> <out.json> [roles]

roles: comma list of cliff, talus, stack (default talus: cliff_band.py builds the cliffs and stacks; the scans make
the fallen blocks).

The terrain alone makes the cliff as a heightfield, which reads as a curtain; modern coasts are kitbashed from scanned
cliff and rock pieces along the cliff line, the terrain carrying only the plateau and the sea floor. Every piece keeps
clear of the original level: one whose footprint comes within CLEAR_M of the level's geometry is left out (the level's
own cliffs stay where it has them). Lengths in game units (cm) unless named _M. Rotations are yaw degrees about +Z.
"""
import json
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).parent))
import terrain  # noqa: E402
from terrain import SEA, coast_d, height  # noqa: E402

CLEAR_M = 4.0
# The assets (CC0, Poly Haven) and their bounds in game cm, local to the asset (x along, y across, z up)
CLIFF = "coastal_cliff_01"      # 92 m ridge, rock on both long faces, grass on top
CLIFF_LEN, CLIFF_DEPTH, CLIFF_Z0, CLIFF_Z1 = 9190.0, 1096.0, -65.0, 970.0
ROCKS = ["coast_rocks_05", "boulder_01", "rock_face_02"]
ROCK_H = {"coast_rocks_05": 133.0, "boulder_01": 100.0, "rock_face_02": 247.0}
LEVEL_CENTRE = np.array([2500.0, -1500.0])
NEAR_R, FAR_R = 25000.0, 160000.0   # pieces out to here; past NEAR_R they are coarser


def coastline(step=400.0):
    """The built coastline (coast_d = 0) as polylines in game cm, from the COAST polygon pushed along its normal."""
    poly = np.array(terrain.COAST, dtype=np.float64)
    pts = []
    for k in range(len(poly) - 1):
        a, b = poly[k], poly[k + 1]
        n = max(1, int(np.ceil(np.linalg.norm(b - a) / step)))
        for t in np.arange(n) / n:
            pts.append(a + (b - a) * t)
    pts = np.array(pts)
    # Keep the part within reach of the view
    keep = np.linalg.norm(pts - LEVEL_CENTRE, axis=1) < FAR_R
    pts = pts[keep]
    tang = np.gradient(pts, axis=0)
    tang /= np.linalg.norm(tang, axis=1, keepdims=True)
    normal = np.stack([tang[:, 1], -tang[:, 0]], 1)  # to the right of the walk: the land is inside, find its side
    probe = pts + normal * 500
    side = np.sign(coast_d(probe[:, 0], probe[:, 1]) - coast_d(pts[:, 0], pts[:, 1]))
    normal *= side[:, None]  # now points inland
    # Bisect along the normal for d = 0, within +-50 m
    lo, hi = np.full(len(pts), -5000.0), np.full(len(pts), 5000.0)
    for _ in range(30):
        mid = (lo + hi) / 2
        q = pts + normal * mid[:, None]
        inside = coast_d(q[:, 0], q[:, 1]) > 0
        hi = np.where(inside, mid, hi)
        lo = np.where(inside, lo, mid)
    found = pts + normal * ((lo + hi) / 2)[:, None]
    ok = np.abs(coast_d(found[:, 0], found[:, 1])) < 100
    return found, normal, ok


def clear_of_level(cage, xy):
    cov, dist, _ = cage.sample(xy[:, 0], xy[:, 1])
    return not np.any(cov | (dist < CLEAR_M))


def footprint(pos, yaw, sx, sy):
    c, s = np.cos(np.radians(yaw)), np.sin(np.radians(yaw))
    u = np.linspace(-0.5, 0.5, 9)
    v = np.linspace(-0.5, 0.5, 3)
    U, V = np.meshgrid(u * CLIFF_LEN * sx, v * CLIFF_DEPTH * sy)
    x = pos[0] + U.ravel() * c - V.ravel() * s
    y = pos[1] + U.ravel() * s + V.ravel() * c
    return np.stack([x, y], 1)


def main():
    cage = terrain.Cage(Path(sys.argv[1]))
    out = Path(sys.argv[2])
    roles = set((sys.argv[3] if len(sys.argv) > 3 else "talus").split(","))
    rng = np.random.default_rng(2007_06_23)
    pts, inland, ok = coastline()
    seg = np.r_[0, np.cumsum(np.linalg.norm(np.diff(pts, axis=0), axis=1))]
    pieces, skipped = [], 0

    def add(asset, pos, yaw, scale, lod, role):
        pieces.append({"asset": asset, "pos": [round(float(p), 1) for p in pos], "yaw": round(float(yaw), 2),
                       "scale": [round(float(s), 3) for s in scale], "lod": lod, "role": role})

    # Cliff faces: one piece every `spacing` along the line, along the line's chord over the piece's length, seaward
    s_at = 0.0
    while s_at < seg[-1]:
        k = int(np.searchsorted(seg, s_at))
        k = min(k, len(pts) - 1)
        far = np.linalg.norm(pts[k] - LEVEL_CENTRE) > NEAR_R
        n_in = inland[k]
        # The top of the cliff here: the terrace 20 m inland. One piece spans the whole height, from under the surf to a
        # little over the terrace edge (its grassy top meets the terrace), so it is scaled to the cliff it stands for.
        top_xy = pts[k] + n_in * 2000
        top = max(float(height(np.array([top_xy[0]]), np.array([top_xy[1]]))[0]), SEA + 800)
        base = SEA - 400
        scale = float(np.clip((top + 30 - base) / (CLIFF_Z1 - CLIFF_Z0), 1.3, 2.6))
        length = CLIFF_LEN * scale
        spacing = length * (0.5 if far else 0.42)
        ka = int(np.searchsorted(seg, s_at - length * 0.3))
        kb = min(int(np.searchsorted(seg, s_at + length * 0.3)), len(pts) - 1)
        s_at += spacing * rng.uniform(0.85, 1.1)
        if not ok[k] or kb <= ka:
            continue
        chord = pts[kb] - pts[ka]
        yaw = np.degrees(np.arctan2(chord[1], chord[0])) + rng.uniform(-6, 6)
        # Which face looks out to sea: either, the scan has rock on both
        yaw_piece = yaw + (180.0 if rng.random() < 0.5 else 0.0)
        xy = pts[k] + n_in * 300 * scale
        sx, sy, sz = scale * rng.uniform(0.92, 1.08), scale * rng.uniform(0.95, 1.2), scale * rng.uniform(0.97, 1.03)
        z = top + 30 - CLIFF_Z1 * sz + rng.uniform(-60, 20)
        if "cliff" in roles and not clear_of_level(cage, footprint(xy, yaw_piece, sx, sy)):
            skipped += 1
        elif "cliff" in roles:
            add(CLIFF, (xy[0], xy[1], z), yaw_piece, (sx, sy, sz), "far" if far else "near", "cliff")
        # Talus at the foot: fallen blocks on the shelf in front of the face, on the ground where they land
        if not far and "talus" in roles:
            t = np.radians(yaw)
            for _ in range(rng.integers(6, 15)):
                along = rng.uniform(-0.5, 0.5) * spacing
                out_m = rng.uniform(4.5, 15)  # in front of cliff_band.py's foot
                xy = pts[k] + np.array([np.cos(t), np.sin(t)]) * along - n_in * out_m * 100
                asset = ROCKS[rng.choice(3, p=[0.5, 0.3, 0.2])]
                s = rng.uniform(0.7, 2.6) * (1.6 if asset == "boulder_01" else 1.0)
                if not clear_of_level(cage, xy[None, :] + rng.normal(0, 150 * s, (6, 2))):
                    skipped += 1
                    continue
                ground = float(height(np.array([xy[0]]), np.array([xy[1]]))[0])
                z = ground - ROCK_H[asset] * s * rng.uniform(0.1, 0.35)
                add(asset, (xy[0], xy[1], z), rng.uniform(0, 360), (s, s * rng.uniform(0.85, 1.15), s), "small", "talus")

    # Sea stacks: a core block of the rock-face scan scaled to the stack, two to four lesser blocks leaning on it and
    # boulders round the foot, all standing on terrain.py's wave-cut bases
    for sx_, sy_, r, top in (terrain.STACKS if "stack" in roles else []):
        def ground_at(xy):
            return float(height(np.array([xy[0]]), np.array([xy[1]]))[0])
        core = np.array([sx_, sy_], dtype=np.float64)
        if not clear_of_level(cage, core[None, :] + rng.normal(0, r, (8, 2))):
            skipped += 1
            continue
        z0 = ground_at(core) - 100
        s = (SEA + top - z0) / ROCK_H["rock_face_02"]
        add("rock_face_02", (core[0], core[1], z0), rng.uniform(0, 360), (s * rng.uniform(0.9, 1.1), s, s), "near", "stack")
        for j in range(int(rng.integers(2, 5))):
            a = rng.uniform(0, 2 * np.pi)
            xy = core + np.array([np.cos(a), np.sin(a)]) * r * rng.uniform(0.4, 0.9)
            zj = ground_at(xy) - 100
            sj = s * rng.uniform(0.35, 0.75)
            add("rock_face_02", (xy[0], xy[1], zj), rng.uniform(0, 360), (sj, sj * rng.uniform(0.8, 1.2), sj), "near", "stack")
        for j in range(int(rng.integers(3, 7))):
            a = rng.uniform(0, 2 * np.pi)
            xy = core + np.array([np.cos(a), np.sin(a)]) * r * rng.uniform(0.9, 1.5)
            sj = rng.uniform(1.5, 4.0)
            zj = ground_at(xy) - 30
            add("coast_rocks_05", (xy[0], xy[1], zj), rng.uniform(0, 360), (sj, sj, sj * rng.uniform(0.8, 1.6)), "small", "stack")

    counts = {}
    for p in pieces:
        counts[f"{p['role']}:{p['asset']}:{p['lod']}"] = counts.get(f"{p['role']}:{p['asset']}:{p['lod']}", 0) + 1
    out.write_text(json.dumps({"pieces": pieces, "counts": counts, "skipped": skipped}, indent=0))
    print(json.dumps(counts, indent=1), "skipped", skipped, "->", out)


if __name__ == "__main__":
    main()
