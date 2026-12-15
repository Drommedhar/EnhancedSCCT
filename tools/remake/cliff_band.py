"""The coast's cliffs and sea stacks as layered sedimentary rock (the tablazo of the Peruvian coast): a band of mesh along
the coastline terrain.py builds, from under the surf to the terrace, its face pushed in and out by the strata (hard beds
standing out, soft ones weathered back), a wave-cut notch at the sea, vertical joints and gullies, its top rolling over
onto the terrace. terrain.py leaves a hole where the band stands (BAND_IN); the band's lip overlaps the terrace beyond.

    python tools/remake/cliff_band.py <cage.npz> <out_dir>

Columns that would come within CLEAR_M of the original level are left out (the level's own cliffs stand there, and the
terrain keeps its cliff next to them). Game units (cm), _M in metres. Writes cliff_*.glb and files.json into out_dir.
"""
import json
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).parent))
import terrain  # noqa: E402
import ue_space  # noqa: E402
from coast_kit import coastline, clear_of_level  # noqa: E402
from dump_to_glb import GlbWriter  # noqa: E402
from terrain import SEA, BAND_IN, NEAR, fbm, ridged, smoothstep, value_noise, height, coast_d  # noqa: E402

FOOT = SEA - 450.0         # the band's foot, under the water
STEP_NEAR, STEP_FAR = 50.0, 200.0   # along the coast
DZ_NEAR, DZ_FAR = 25.0, 100.0       # up the face
CHUNK_LEN = 20000.0        # one glb per 200 m of coast
MATERIAL = "Remake_Cliff"


def in_near(xy, margin=0.0):
    return (xy[:, 0] > NEAR["x0"] - margin) & (xy[:, 0] < NEAR["x1"] + margin) & \
           (xy[:, 1] > NEAR["y0"] - margin) & (xy[:, 1] < NEAR["y1"] + margin)


def bed_bounds(seed):
    """The beds' lower boundaries (cm, in the warped height): thicknesses drawn per bed, mostly thin with now and then a
    thick one (30..400 cm), so the face does not read as evenly ruled lines"""
    rng = np.random.default_rng(9100 + seed)
    t = np.clip(rng.lognormal(np.log(85.0), 0.65, 400), 30.0, 400.0)
    return SEA - 3000.0 + np.r_[0.0, np.cumsum(t)]


def gully_at(s, seed=0):
    """0..1: where a gully cuts back from the top (every twenty metres or so)"""
    g = ridged(s, s * 0 + 3 + seed, 3500, 107 + seed, 2)
    return np.clip((g - 0.5) / 0.5, 0, 1) ** 1.5


def face_offset(s, z, top, seed=0):
    """How far (cm) the face stands back from the cliff line, inland positive, at arc length s and height z."""
    s = np.asarray(s, np.float64)
    z = np.asarray(z, np.float64)
    # Strata (a warped height picks the bed), gently dipping along the coast; each bed's hardness changes slowly along
    # it, so a bed stands out here and is cut back there; thick beds stand out further
    zw = z + s * 0.015 + fbm(s, s * 0 + 17 + seed, 6000, 101 + seed, 3) * 120 + fbm(s, z, 900, 102 + seed, 2) * 25
    bounds = bed_bounds(seed)
    bed = np.clip(np.searchsorted(bounds, zw, side="right") - 1, 0, len(bounds) - 2)
    thick = bounds[bed + 1] - bounds[bed]
    frac = (zw - bounds[bed]) / thick
    hard = value_noise(s, bed * 997.0, 2500, 103 + seed) * 0.7 + value_noise(bed, bed * 0 + seed, 1.0, 104) * 0.3
    prev = value_noise(s, (bed - 1) * 997.0, 2500, 103 + seed) * 0.7 + value_noise(bed - 1, bed * 0 + seed, 1.0, 104) * 0.3
    # Within a bed the face is rounded: weathered back at the bed joints (over a fixed depth, not a share of the bed)
    edge = np.minimum(18.0 / thick, 0.3)
    joint_bed = 1.0 - np.minimum(smoothstep(0.0, edge, frac), smoothstep(1.0, 1.0 - edge, frac))
    hard_here = np.where(frac < edge, prev + (hard - prev) * smoothstep(0.0, edge, frac), hard)
    o = -(hard_here - 0.5) * (50 + 0.45 * thick) + joint_bed * 14
    # Thick massive units (conglomerate) every few metres that stand out as whole steps of the face
    zw2 = zw * 0.31 + fbm(s, s * 0 + 23 + seed, 9000, 111 + seed, 2) * 90
    unit = np.floor(zw2 / 90.0)
    o = o - (value_noise(s, unit * 577.0, 5000, 112 + seed) - 0.5) * 260
    # Headlands and bays of tens of metres, buttresses of a few
    o = o + fbm(s, s * 0 + 29 + seed, 7000, 116 + seed, 3) * 1300 + fbm(s, z * 0.4, 1400, 113 + seed, 3) * 150
    # Batter: the foot stands further out than the top, about 80 degrees
    o = o - (top - z) * 0.14
    # The wave-cut notch, a metre or two deep, deepest just over the sea
    notch = np.exp(-((z - (SEA + 120)) / 140.0) ** 2) * (110 + 90 * fbm(s, s * 0 + 5, 3000, 105 + seed, 2))
    o = o + notch
    # Vertical joints every few metres, cutting through the beds
    joints = ridged(s + fbm(s, z, 1500, 114 + seed, 2) * 150, s * 0 + 9 + seed, 700, 106 + seed, 2) ** 4
    o = o + joints * 220
    # Gullies cut back from the top every twenty metres or so, their debris cones spilling out at the foot
    gully = gully_at(s, seed)
    o = o + gully * 650 * smoothstep(FOOT + 300, top, z)
    o = o - gully * 420 * (1 - smoothstep(FOOT, FOOT + 900, z))
    # Runoff rills under the top edge
    rills = ridged(s, s * 0 + 13 + seed, 160, 115 + seed, 2) ** 3
    o = o + rills * 22 * smoothstep(top - 900, top, z)
    # Rough surface
    o = o + fbm(s, z, 320, 108 + seed, 3) * 28 + fbm(s, z, 90, 109 + seed, 2) * 8
    return np.clip(o - 250, -2500, BAND_IN - 60)


def runs_of(pts, ok, step):
    """Split the coastline into runs of good points (no gaps), each smoothed and resampled every `step` cm."""
    runs, cur = [], []
    for k in range(len(pts)):
        if ok[k] and (not cur or np.linalg.norm(pts[k] - cur[-1]) < 1500):
            cur.append(pts[k])
        else:
            if len(cur) > 4:
                runs.append(np.array(cur))
            cur = [pts[k]] if ok[k] else []
    if len(cur) > 4:
        runs.append(np.array(cur))
    out = []
    for r in runs:
        # Smooth over about 10 m so the band has no kinks, then resample evenly
        w = 5
        pad = np.concatenate([np.repeat(r[:1], w, 0), r, np.repeat(r[-1:], w, 0)])
        ker = np.ones(2 * w + 1) / (2 * w + 1)
        sm = np.stack([np.convolve(pad[:, 0], ker, "valid"), np.convolve(pad[:, 1], ker, "valid")], 1)
        seg = np.r_[0, np.cumsum(np.linalg.norm(np.diff(sm, axis=0), axis=1))]
        ss = np.arange(0, seg[-1], step)
        out.append(np.stack([np.interp(ss, seg, sm[:, 0]), np.interp(ss, seg, sm[:, 1])], 1))
    return out


def inland_normals(line):
    t = np.gradient(line, axis=0)
    t /= np.linalg.norm(t, axis=1, keepdims=True) + 1e-9
    n = np.stack([t[:, 1], -t[:, 0]], 1)
    probe = coast_d(line[:, 0] + n[:, 0] * 800, line[:, 1] + n[:, 1] * 800) - coast_d(line[:, 0], line[:, 1])
    if np.mean(probe) < 0:
        n = -n
    return n


def grid_normals(P):
    """Vertex normals of a rows x cols grid of points (game space)."""
    ds = np.gradient(P, axis=1)
    dz = np.gradient(P, axis=0)
    N = np.cross(ds, dz)
    return N / (np.linalg.norm(N, axis=2, keepdims=True) + 1e-9)


def grid_tris(rows, cols, wrap=False):
    cc = cols if wrap else cols - 1
    r, c = np.meshgrid(np.arange(rows - 1), np.arange(cc), indexing="ij")
    a = r * cols + c
    b = r * cols + (c + 1) % cols
    d = a + cols
    e = b + cols
    return np.concatenate([np.stack([a, b, d], -1).reshape(-1, 3), np.stack([b, e, d], -1).reshape(-1, 3)])


def band_grid(line, n_in, s0, step, dz, seed, cell):
    """Points (rows, cols, 3), uvs and the seaward direction of a band along `line` (cols) from FOOT to the terrace."""
    lip = BAND_IN + 2.2 * cell  # past the terrain's hole, which ends within a cell of BAND_IN
    s = s0 + np.arange(len(line)) * step
    top_xy = line + n_in * (lip + 100)
    top = height(top_xy[:, 0], top_xy[:, 1])
    top = np.maximum(top, SEA + 300)
    # The crest is not a level line: it dips where a gully reaches the top and where a slump has taken a bite out of it
    slump = np.clip(fbm(s, s * 0 + 41, 4200, 131 + seed, 2) * 2.2 - 0.5, 0, 1)
    crest = top - gully_at(s, seed) * 380 - slump * 240 - fbm(s, s * 0 + 43, 900, 132 + seed, 2) * 40
    crest = np.maximum(crest, SEA + 250)
    rows = int(np.ceil((top.max() - FOOT) / dz)) + 1
    v = np.linspace(0, 1, rows)[:, None]
    Z = FOOT + (crest[None, :] - 40 - FOOT) * v
    O = face_offset(np.broadcast_to(s, Z.shape), Z, crest[None, :], seed)
    # The top rolls over onto the terrace: the edge rounded, then rows out to the terrace beyond the hole, rising from
    # the crest (a gully's head, a slump's scar) to the terrace's height, a little uneven
    o_edge = O[-1] + 70 + fbm(s, s * 0 + 1, 400, 110 + seed, 2) * 30
    o_lip = np.full_like(s, lip)
    z_lip = height((line + n_in * lip)[:, 0], (line + n_in * lip)[:, 1]) + 5
    t = np.linspace(0, 1, 6)[1:, None]
    o_roll = o_edge[None] + (o_lip - o_edge)[None] * t
    z_roll = crest[None] + (z_lip - crest)[None] * smoothstep(0.0, 1.0, t)
    z_roll = z_roll + fbm(np.broadcast_to(s, o_roll.shape), o_roll, 350, 133 + seed, 2) * 25 * (4 * t * (1 - t))
    O = np.vstack([O, o_edge[None], o_roll])
    Z = np.vstack([Z, crest[None], z_roll])
    P = np.stack([line[None, :, 0] + n_in[None, :, 0] * O, line[None, :, 1] + n_in[None, :, 1] * O, Z], -1)
    UV = np.stack([np.broadcast_to(s, Z.shape) / 100.0, -Z / 100.0], -1)
    return P, UV


ROCK_H = {"coast_rocks_05": 133.0, "boulder_01": 100.0, "rock_face_02": 247.0}


def foot_talus(rng, cage, line, n_in, s0, P):
    """Fallen blocks at the band's foot, on the shelf in front of it: a few every ten metres, heaps at gully mouths
    (where the foot stands out furthest). Placements in coast_kit_build.py's format."""
    out = []
    foot = P[0, :, :2]
    o_foot = np.einsum("ij,ij->i", foot - line, n_in)
    for c in range(0, len(line), 4):
        heap = o_foot[c] < np.percentile(o_foot, 25)
        for _ in range(rng.poisson(2.2 if heap else 0.5)):
            # (boulder_01 is left out: its scan will not decimate below 26k triangles; rock_face_02 too: a one-sided
            # shell, a paper-thin blade seen edge-on)
            asset = "coast_rocks_05"
            sc = rng.uniform(0.6, 2.4)
            out_m = rng.uniform(0.0, 7.0) + ROCK_H[asset] * sc / 200.0
            xy = line[c] + n_in[c] * (o_foot[c] - out_m * 100) + rng.normal(0, 120, 2)
            if not clear_of_level(cage, xy[None, :]):
                continue
            ground = float(height(np.array([xy[0]]), np.array([xy[1]]))[0])
            z = ground - ROCK_H[asset] * sc * rng.uniform(0.1, 0.35)
            out.append({"asset": asset, "pos": [round(float(xy[0]), 1), round(float(xy[1]), 1), round(z, 1)],
                        "yaw": round(float(rng.uniform(0, 360)), 1),
                        "scale": [round(sc, 3), round(sc * float(rng.uniform(0.85, 1.15)), 3), round(sc, 3)],
                        "lod": "small", "role": "talus"})
    return out


def write_mesh(path, name, P, N, UV, T):
    w = GlbWriter()
    gp, gn = ue_space.ue_to_gltf_points(P), ue_space.ue_to_gltf_dirs(N)
    m = w.material(MATERIAL, [0.52, 0.45, 0.36])
    mi = w.mesh(name, gp, gn, UV, GlbWriter.orient(gp, gn, T.reshape(-1)), m)
    w.write(path, [w.node({"name": name, "mesh": mi})], {"scct_scale": 100, "remake": "cliff"})


def main():
    cage = terrain.Cage(Path(sys.argv[1]))
    out = Path(sys.argv[2])
    out.mkdir(parents=True, exist_ok=True)
    pts, _, ok = coastline(step=200.0)
    files, total = [], 0
    rng = np.random.default_rng(2007_06_23)
    talus = []
    for near in (True, False):
        step, dz = (STEP_NEAR, DZ_NEAR) if near else (STEP_FAR, DZ_FAR)
        sel = in_near(pts, 200) if near else ~in_near(pts, 0)
        for ri, line in enumerate(runs_of(pts, ok & sel, step)):
            n_in = inland_normals(line)
            # Columns clear of the level
            good = np.array([clear_of_level(cage, line[k][None, :] + n_in[k][None, :] * np.array([[-2500], [0], [BAND_IN], [BAND_IN + 2.2 * NEAR['cell']]]))
                             for k in range(len(line))])
            # Cut into pieces of good columns, at most CHUNK_LEN long
            k = 0
            while k < len(line):
                if not good[k]:
                    k += 1
                    continue
                k1 = k
                while k1 < len(line) and good[k1] and (k1 - k) * step < CHUNK_LEN:
                    k1 += 1
                if k1 - k >= 4:
                    seg = slice(k, min(k1 + 1, len(line)))  # one column of overlap with the next piece
                    P, UV = band_grid(line[seg], n_in[seg], k * step, step, dz, 0, NEAR['cell'] if near else terrain.FAR['cell'])
                    N = grid_normals(P)
                    # Orient: the face looks out to sea, the lip up
                    sea = np.concatenate([-n_in[seg], np.zeros((len(line[seg]), 1))], 1)
                    if np.mean(np.einsum("ij,ij->i", N[len(P) // 2], sea)) < 0:
                        N = -N
                    rows, cols = P.shape[:2]
                    T = grid_tris(rows, cols)
                    name = f"cliff_{'near' if near else 'far'}_{ri:02d}_{k:05d}"
                    write_mesh(out / f"{name}.glb", name, P.reshape(-1, 3), N.reshape(-1, 3), UV.reshape(-1, 2), T)
                    files.append(f"cliff/{name}.glb")
                    total += len(T)
                    if near:
                        talus += foot_talus(rng, cage, line[seg], n_in[seg], k * step, P)
                k = k1
    # Sea stacks: the same rock in closed loops, flat-topped (the terrace's remnants), the top a fan to the middle
    for si, (sx, sy, r, top_rel) in enumerate(terrain.STACKS):
        centre = np.array([sx, sy], np.float64)
        if not clear_of_level(cage, centre[None, :] + np.random.default_rng(si).normal(0, r, (8, 2))):
            continue
        step = STEP_NEAR if in_near(centre[None, :])[0] else STEP_FAR
        dz = DZ_NEAR if step == STEP_NEAR else DZ_FAR
        n = max(24, int(2 * np.pi * r / step))
        th = np.linspace(0, 2 * np.pi, n, endpoint=False)
        # Elongated along a random strike, lobed, notched
        ang = np.random.default_rng(si + 50).uniform(0, np.pi)
        elong = np.random.default_rng(si + 60).uniform(1.2, 2.0)
        lobes = 0.4 * fbm(np.cos(th) * 3000 + sx, np.sin(th) * 3000 + sy, 2200, 120 + si, 3) \
            + 0.15 * fbm(np.cos(th) * 3000 + sx, np.sin(th) * 3000 + sy, 600, 123 + si, 2)
        rad = r * (1 + lobes) * np.sqrt(1.0 / (np.cos(th - ang) ** 2 / elong ** 2 + np.sin(th - ang) ** 2)) / np.sqrt(elong)
        d = np.stack([np.cos(th), np.sin(th)], 1)
        s = th * r
        # Taller than the terrace's remnants were (Paracas' stacks stand twenty to thirty metres), the top tilted with
        # the beds' dip and broken: a gully or a fallen block takes a bite out of its rim here and there
        top_rel = top_rel * 1.3
        tilt_dir = np.random.default_rng(si + 70).uniform(0, 2 * np.pi)
        tilt = np.cos(th - tilt_dir) * r * np.random.default_rng(si + 80).uniform(0.06, 0.16)
        top = SEA + top_rel + tilt + fbm(s, s * 0, 2000, 121 + si, 2) * 90 - gully_at(s * 1.7, si + 5) * 260
        rows = int(np.ceil((top.max() - FOOT) / dz)) + 1
        v = np.linspace(0, 1, rows)[:, None]
        Z = FOOT + (top[None, :] - 40 - FOOT) * v
        O = face_offset(np.broadcast_to(s, Z.shape), Z, top[None, :], seed=si + 1) * 0.7
        O = np.minimum(O, rad[None, :] * 0.6)
        # Narrower toward the top: waves undercut the foot less than the weather wears the top
        taper = np.random.default_rng(si + 90).uniform(0.10, 0.28)
        R = (rad[None, :] - O) * (1 - taper * smoothstep(SEA, top.max(), Z))
        # Cap: the rounded edge, then rings in to the middle on the tilted top, a little uneven (soil, broken blocks)
        mid = SEA + top_rel + 25
        ring = []
        for f, lift in ((0.85, 18), (0.6, 28), (0.35, 34), (0.02, 36)):
            zf = top * f + mid * (1 - f) + lift + fbm(s * f + 7, s * 0 + 11 * f, 500, 124 + si, 2) * 30
            ring.append((R[-1] * f - (60 if f == 0.85 else 0), zf))
        R = np.vstack([R] + [r_[None] for r_, _ in ring])
        Zc = np.vstack([Z] + [z_[None] for _, z_ in ring])
        P = np.stack([sx + d[None, :, 0] * R, sy + d[None, :, 1] * R, Zc], -1)
        UV = np.stack([np.broadcast_to(s, Zc.shape) / 100.0, -Zc / 100.0], -1)
        Pw = np.concatenate([P, P[:, :1]], 1)  # wrap for the gradient
        N = grid_normals(Pw)[:, :-1]
        if np.mean(np.einsum("ij,ij->i", N[len(P) // 2][:, :2], d)) < 0:
            N = -N
        T = grid_tris(P.shape[0], P.shape[1], wrap=True)
        name = f"stack_{si:02d}"
        write_mesh(out / f"{name}.glb", name, P.reshape(-1, 3), N.reshape(-1, 3), UV.reshape(-1, 2), T)
        files.append(f"cliff/{name}.glb")
        total += len(T)
    (out / "talus.json").write_text(json.dumps({"pieces": talus}, indent=0))
    (out / "files.json").write_text(json.dumps({"meshes": files, "triangles": total}, indent=1))
    print(f"{len(files)} files, {total} triangles, {len(talus)} talus rocks -> {out}")


if __name__ == "__main__":
    main()
