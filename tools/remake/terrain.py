"""The coast around the Lighthouse level: the headland's marine terrace (tablazo), its wave-cut cliffs and rock shelf, the
mainland's raised terraces and dry ravines (quebradas), offshore sea stacks and the far hills, as glTF tiles in world space.

    python tools/remake/terrain.py <cage.npz> <out_dir> [--preview]

The original level is left as it stands: where it has geometry the terrain has none (those triangles are dropped), and
within CONFORM_M of it the terrain bends to the ground of its nearest edge, a little under it, so the two meet and nothing
new stands in the walkable space. All lengths in the game's units (cm) unless named _M (metres). Space: ue_space.py.
"""
import json
import sys
from pathlib import Path

import numpy as np
from scipy import ndimage

sys.path.insert(0, str(Path(__file__).parent))
import ue_space  # noqa: E402
from dump_to_glb import GlbWriter  # noqa: E402

SEA = -805.3          # the level's ocean (EnhancedSCCT_PathTracing.ini OceanLevel)
PLATEAU = 1000.0      # the terrace top beside the fort
CONFORM_M = 14.0      # metres over which the terrain meets the level's edges
UNDER = 40.0          # how far under an edge's ground it meets it
BAND_IN = 1200.0      # cliff_band.py's cliffs stand here: from the coastline this far inland the terrain has a hole
BAND_CLEAR_M = 15.0   # ...but not this near the level, where the band leaves the level's own cliffs alone
BAND_CENTRE, BAND_R = (2500.0, -1500.0), 155000.0   # and only as far out as the band goes (coast_kit.FAR_R, less a bit)

# Land: inside this polygon (game x, y). The coast faces west and north: the fort's headland points north-west into the
# sea, the cove lies on its north side behind a low spur, the mainland runs south and east.
COAST = [(-2600, -60000), (-2200, -20000), (-900, -9000), (200, -5600), (700, -3000), (1500, -800), (2600, 300),
         (6000, 500), (8300, 400), (9400, 700), (9600, 3000), (9300, 4700), (11500, 6200), (16000, 8200),
         (26000, 10500), (60000, 16000), (200000, 30000), (200000, -200000), (-2600, -200000)]
# Sea stacks and islets (x, y, radius, height above the sea)
STACKS = [(-7800, 5200, 900, 1600), (-10500, -2500, 1400, 900), (-6200, -8800, 700, 2100), (1800, 10500, 1100, 700),
          (-4600, 8600, 500, 1200), (-13500, 3800, 2200, 600)]

NEAR = dict(x0=-12000.0, x1=18000.0, y0=-16000.0, y1=12000.0, cell=50.0, tile=5000.0)
FAR = dict(x0=-200000.0, x1=200000.0, y0=-200000.0, y1=120000.0, cell=1000.0, tile=100000.0)


# ---- noise
def _hash(ix, iy, seed):
    h = (ix * 374761393 + iy * 668265263 + seed * 982451653) & 0xFFFFFFFF
    h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
    return (h ^ (h >> 16)) / 4294967295.0


def value_noise(x, y, scale, seed):
    fx, fy = x / scale, y / scale
    ix, iy = np.floor(fx).astype(np.int64), np.floor(fy).astype(np.int64)
    tx, ty = fx - ix, fy - iy
    tx, ty = tx * tx * (3 - 2 * tx), ty * ty * (3 - 2 * ty)
    a, b = _hash(ix, iy, seed), _hash(ix + 1, iy, seed)
    c, d = _hash(ix, iy + 1, seed), _hash(ix + 1, iy + 1, seed)
    return (a + (b - a) * tx) + ((c + (d - c) * tx) - (a + (b - a) * tx)) * ty


def fbm(x, y, scale, seed, octaves=5):
    s, amp, norm = 0.0, 1.0, 0.0
    for o in range(octaves):
        s = s + amp * (value_noise(x, y, scale / (2 ** o), seed + o) * 2 - 1)
        norm += amp
        amp *= 0.5
    return s / norm


def ridged(x, y, scale, seed, octaves=4):
    s, amp, norm = 0.0, 1.0, 0.0
    for o in range(octaves):
        n = 1 - np.abs(value_noise(x, y, scale / (2 ** o), seed + o) * 2 - 1)
        s = s + amp * n * n
        norm += amp
        amp *= 0.5
    return s / norm


def smoothstep(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


# ---- the coast
def signed_coast_distance(x, y):
    """Distance in cm to the COAST polygon's edge, positive inside (land)."""
    poly = np.array(COAST, dtype=np.float64)
    px, py = x.ravel(), y.ravel()
    best = np.full(px.shape, np.inf)
    inside = np.zeros(px.shape, bool)
    for k in range(len(poly)):
        ax, ay = poly[k]
        bx, by = poly[(k + 1) % len(poly)]
        ex, ey = bx - ax, by - ay
        t = np.clip(((px - ax) * ex + (py - ay) * ey) / (ex * ex + ey * ey), 0, 1)
        dx, dy = px - (ax + t * ex), py - (ay + t * ey)
        best = np.minimum(best, np.hypot(dx, dy))
        cond = ((ay > py) != (by > py)) & (px < (bx - ax) * (py - ay) / (by - ay + 1e-12) + ax)
        inside ^= cond
    return np.where(inside, best, -best).reshape(x.shape)


def coast_d(x, y):
    """Signed distance (cm) to the coastline as built, positive on land: the polygon's, made to wander in headlands and
    coves of tens of metres and the cliff line's notches of a few."""
    return signed_coast_distance(x, y) + fbm(x, y, 9000, 11) * 1400 + fbm(x, y, 1800, 12) * 350


def height(x, y):
    """The coast's height (cm) without the level: sea floor, shelf, cliff, terrace, terraces inland, stacks."""
    d = coast_d(x, y)
    inland = np.maximum(d, 0) / 100.0  # metres
    # Terrace top: rising inland with two raised-terrace risers, gentle swells, dry ravines cut into the edge
    terrace = PLATEAU + inland * 1.2 + 600 * smoothstep(170, 195, inland) + 900 * smoothstep(420, 455, inland) \
        + 1400 * smoothstep(900, 980, inland) + fbm(x, y, 6000, 21) * 90 + fbm(x, y, 900, 22) * 18
    ravine = ridged(x * 0.6 + fbm(x, y, 5000, 31) * 3000, y, 7000, 32)
    ravine_depth = np.clip((ravine - 0.72) / 0.28, 0, 1) ** 1.5 * np.clip(1.0 - inland / 300.0, 0.15, 1.0)
    terrace = terrace - ravine_depth * (terrace - SEA - 150) * 0.85
    # Far hills, past a kilometre inland
    terrace = terrace + smoothstep(800, 2500, inland) * (ridged(x, y, 90000, 41) * 18000 + fbm(x, y, 30000, 42) * 4000)
    # The cliff: from the shelf to the terrace over a few metres, in strata (ledges every 60..90 cm, some undercut by
    # the terrace's own noise), the wave-cut shelf at its foot washed by the sea
    t = smoothstep(0.0, 3.2, inland + fbm(x, y, 700, 51) * 0.8)
    strata = np.floor((terrace - SEA) * t / 75.0) * 75.0
    cliff = SEA + 0.5 * ((terrace - SEA) * t + strata) * 1.0
    shelf = SEA - 25 + fbm(x, y, 400, 61) * 18
    sea_floor = SEA - 120 - np.clip(-d / 100.0 - 10, 0, None) * 35 + fbm(x, y, 3000, 62) * 60
    sea_floor = np.maximum(sea_floor, SEA - 4500)
    h = np.where(d > 0, np.maximum(cliff, shelf), np.where(d > -1200, shelf * (1 + d / 1200) + sea_floor * (-d / 1200), sea_floor))
    h = np.where((d > 0) & (inland > 3.2), terrace, h)
    # Sea stacks: only their wave-cut bases, under the water; coast_kit.py builds the stacks from rock scans on them
    for sx, sy, r, top in STACKS:
        rr = np.hypot(x - sx, y - sy) + fbm(x, y, 600, int(sx) & 255) * r * 0.35
        k = smoothstep(r * 1.6, r * 0.9, rr)
        stack = SEA - 220 + fbm(x, y, 500, 71) * 60
        h = np.maximum(h, h * (1 - k) + stack * k)
    return h


# ---- the level's edges
class Cage:
    def __init__(self, path: Path):
        d = np.load(path)
        self.origin, self.cell = d["origin"], float(d["cell"])
        top, ground = d["top"], d["ground"]
        covered = np.isfinite(top)
        # Leave out tiny islands of geometry (editor props, cameras out at sea)
        lab, n = ndimage.label(covered)
        sizes = ndimage.sum(covered, lab, range(1, n + 1))
        keep = np.isin(lab, 1 + np.nonzero(sizes >= 40)[0])
        self.covered = keep
        g = np.where(np.isfinite(ground), ground, top)
        g = np.where(keep, g, np.nan)
        dist, idx = ndimage.distance_transform_edt(~keep, return_indices=True)
        self.dist_m = dist * self.cell / 100.0
        self.edge_ground = g[idx[0], idx[1]]

    def sample(self, x, y):
        cx = np.clip(((x - self.origin[0]) / self.cell).astype(int), 0, self.covered.shape[1] - 1)
        cy = np.clip(((y - self.origin[1]) / self.cell).astype(int), 0, self.covered.shape[0] - 1)
        inside = (x >= self.origin[0]) & (y >= self.origin[1]) & \
                 (x < self.origin[0] + self.covered.shape[1] * self.cell) & (y < self.origin[1] + self.covered.shape[0] * self.cell)
        cov = inside & self.covered[cy, cx]
        dist = np.where(inside, self.dist_m[cy, cx], 1e9)
        edge = self.edge_ground[cy, cx]
        return cov, dist, edge


def grid(region, cage=None):
    xs = np.arange(region["x0"], region["x1"] + 1, region["cell"])
    ys = np.arange(region["y0"], region["y1"] + 1, region["cell"])
    X, Y = np.meshgrid(xs, ys)
    H = height(X, Y)
    drop = np.zeros(X.shape, bool)
    if cage is not None:
        cov, dist, edge = cage.sample(X, Y)
        w = smoothstep(0.0, CONFORM_M, dist)
        target = np.minimum(edge - UNDER, H)  # never above the edge's ground near it
        H = np.where(np.isfinite(edge), target * (1 - w) + H * w, H)
        drop = cov
    # The cliff band's place (cliff_band.py), where the band stands
    d = coast_d(X, Y)
    band = (d > 0) & (d < BAND_IN) & (np.hypot(X - BAND_CENTRE[0], Y - BAND_CENTRE[1]) < BAND_R)
    if cage is not None:
        band &= cage.sample(X, Y)[1] > BAND_CLEAR_M
    drop = drop | band
    return X, Y, H, drop


def tile_mesh(X, Y, H, drop, j0, j1, i0, i1, hole=None):
    """Vertices and triangles of grid rows j0..j1, columns i0..i1 (inclusive), triangles with a dropped corner left out."""
    xs, ys, hs = X[j0:j1 + 1, i0:i1 + 1], Y[j0:j1 + 1, i0:i1 + 1], H[j0:j1 + 1, i0:i1 + 1]
    dr = drop[j0:j1 + 1, i0:i1 + 1]
    if hole is not None:
        dr = dr | hole(xs, ys)
    rows, cols = xs.shape
    P = np.stack([xs.ravel(), ys.ravel(), hs.ravel()], 1)
    # Normals from the height gradient (game space)
    gy, gx = np.gradient(hs, ys[:, 0], xs[0, :]) if rows > 1 and cols > 1 else (np.zeros_like(hs), np.zeros_like(hs))
    N = np.stack([-gx.ravel(), -gy.ravel(), np.ones(rows * cols)], 1)
    N /= np.linalg.norm(N, axis=1, keepdims=True)
    r, c = np.meshgrid(np.arange(rows - 1), np.arange(cols - 1), indexing="ij")
    a = (r * cols + c).ravel()
    b, cc, d = a + 1, a + cols, a + cols + 1
    tris = np.concatenate([np.stack([a, cc, b], 1), np.stack([b, cc, d], 1)])
    dflat = dr.ravel()
    keep = ~(dflat[tris[:, 0]] | dflat[tris[:, 1]] | dflat[tris[:, 2]])
    tris = tris[keep]
    if len(tris) == 0:
        return None
    used = np.unique(tris)
    remap = np.full(len(P), -1)
    remap[used] = np.arange(len(used))
    return P[used], N[used], remap[tris]


STEEP_NZ = 0.6   # faces steeper than about 53 degrees are rock (the cliff's material), not sand and soil
STEEP_MATERIAL = "Remake_Cliff"


def write_tile(path: Path, name, P, N, T, material, colour_tex=None):
    w = GlbWriter()
    T = np.asarray(T).reshape(-1, 3)
    a, b, c = P[T[:, 0]], P[T[:, 1]], P[T[:, 2]]
    fn = np.cross(b - a, c - a)
    steep = np.abs(fn[:, 2]) < STEEP_NZ * (np.linalg.norm(fn, axis=1) + 1e-9)
    roots = []
    for part, sel, mat in (("", ~steep, material), ("_rock", steep, STEEP_MATERIAL)):
        if not sel.any():
            continue
        used, Ts = np.unique(T[sel], return_inverse=True)
        Ts = Ts.reshape(-1, 3)
        Pp, Np = P[used], N[used]
        # Planar uvs in metres (the materials scale them; triplanar ones use the position)
        uv = np.stack([Pp[:, 0], Pp[:, 1]], 1) / 100.0
        m = w.material(mat, [0.55, 0.47, 0.38] if mat == material else [0.52, 0.45, 0.36])
        gp, gn = ue_space.ue_to_gltf_points(Pp), ue_space.ue_to_gltf_dirs(Np)
        mi = w.mesh(name + part, gp, gn, uv, GlbWriter.orient(gp, gn, Ts.reshape(-1)), m)
        roots.append(w.node({"name": name + part, "mesh": mi}))
    w.write(path, roots, {"scct_scale": 100, "remake": "terrain"})


def main():
    cage_path, out = Path(sys.argv[1]), Path(sys.argv[2])
    out.mkdir(parents=True, exist_ok=True)
    cage = Cage(cage_path)
    files, stats = [], {"triangles": 0}
    for label, region in (("near", NEAR), ("far", FAR)):
        X, Y, H, drop = grid(region, cage if label == "near" else None)
        n = int(round(region["tile"] / region["cell"]))
        hole = None
        if label == "far":
            def hole(xs, ys):  # the near region's inside, less one far cell of overlap
                return (xs > NEAR["x0"] + FAR["cell"]) & (xs < NEAR["x1"] - FAR["cell"]) & \
                       (ys > NEAR["y0"] + FAR["cell"]) & (ys < NEAR["y1"] - FAR["cell"])
        for j0 in range(0, X.shape[0] - 1, n):
            for i0 in range(0, X.shape[1] - 1, n):
                m = tile_mesh(X, Y, H, drop, j0, min(j0 + n, X.shape[0] - 1), i0, min(i0 + n, X.shape[1] - 1), hole)
                if m is None:
                    continue
                P, N, T = m
                # Deep sea floor out of sight under the ocean: left to the ocean's own seabed
                if np.all(P[:, 2] < SEA - 2500):
                    continue
                name = f"terrain_{label}_{j0 // n:02d}_{i0 // n:02d}"
                write_tile(out / f"{name}.glb", name, P, N, T, "Remake_Coast")
                files.append(f"terrain/{name}.glb")
                stats["triangles"] += len(T)
    (out / "files.json").write_text(json.dumps({"meshes": files, "stats": stats}, indent=1))
    print(f"{len(files)} tiles, {stats['triangles']} triangles -> {out}")


if __name__ == "__main__":
    main()
