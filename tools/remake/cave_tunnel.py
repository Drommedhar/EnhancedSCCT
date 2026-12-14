"""The Lighthouse cave's way to the sea: a wave-cut tunnel from the chasm under the fort (cave zone 27, whose water is
the ocean at sea level) west to the foot of the fort's sea cliff, where the original level already ran its sea plane.

    python tools/remake/cave_tunnel.py <level_dump_dir> <out_dir>

Writes the tunnel (tunnel.glb, material Remake_Cave), a copy of every original piece the tunnel passes through with
the tunnel's hole cut out of it (cut_<key>.glb, with the piece's own material so its binding still applies), and
scene_part.json: those files and the hide rules for the originals. Pieces are cut where they lie inside the tunnel;
near the mouths they are subdivided first so the hole's edge follows the tunnel. The tube ends a little behind each
wall, flared wider than the hole, so the hole is lined all round. Nothing walkable is near: the route runs under the
fort's floor (lowest +4 m) with its roof about 5 m over the water (-805) and its floor under it.
Game units (cm); space as in ue_space.py.
"""
import json
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).parent))
import ue_space  # noqa: E402
from dump_to_glb import GlbWriter, load_dump, world_vertices  # noqa: E402
from terrain import SEA, fbm, value_noise  # noqa: E402

# The centreline, from inside the chasm (west end) to the open sea west of the fort's cliff
PATH = np.array([[3650.0, -1840.0], [3000.0, -1900.0], [2200.0, -1980.0], [1300.0, -2030.0], [500.0, -2080.0],
                 [-450.0, -2140.0]])
Z_AXIS = SEA + 90.0          # the axis: the tunnel is taller over the water than under it
HALF_W, HALF_H = 260.0, 420.0
STEP = 25.0                  # along the tunnel
RING = 72                    # around it
HOLE = 0.86                  # the hole's size against the tube's
STAND_IN_DUPLICATES = ["3390D1892EADCE84"]
SKIP_FLAGS = {"water", "translucent", "fogSource", "glowOnly", "sky", "skyDome", "decal", "mirror", "standIn"}


def piece_rule(inst, triangles):
    """A hide rule that finds the piece again in another session: instance keys hash buffer ids and change, so the
    piece is named by its material, the anchor of its draw and its triangle count (piece:<material>@x,y,z#n); a
    static mesh by its path and place."""
    a = inst["anchor"]
    if inst["mesh"]:
        return f"mesh:{inst['mesh']}@{a[0]:.0f},{a[1]:.0f},{a[2]:.0f}"
    return f"piece:{inst['material']}@{a[0]:.0f},{a[1]:.0f},{a[2]:.0f}#{triangles}"


def centreline():
    seg = np.r_[0, np.cumsum(np.linalg.norm(np.diff(PATH, axis=0), axis=1))]
    s = np.arange(0, seg[-1], STEP)
    xy = np.stack([np.interp(s, seg, PATH[:, 0]), np.interp(s, seg, PATH[:, 1])], 1)
    # Smooth the corners
    k = 9
    pad = np.concatenate([np.repeat(xy[:1], k, 0), xy, np.repeat(xy[-1:], k, 0)])
    ker = np.ones(2 * k + 1) / (2 * k + 1)
    xy = np.stack([np.convolve(pad[:, 0], ker, "valid"), np.convolve(pad[:, 1], ker, "valid")], 1)
    z = Z_AXIS + fbm(s, s * 0 + 3, 1500, 201, 2) * 60
    P = np.concatenate([xy, z[:, None]], 1)
    t = np.gradient(P, axis=0)
    t /= np.linalg.norm(t, axis=1, keepdims=True)
    side = np.cross(np.array([0.0, 0.0, 1.0]), t)
    side /= np.linalg.norm(side, axis=1, keepdims=True)
    up = np.cross(t, side)
    return s, P, t, side, up


def radii(s, th):
    """Half-width and half-height scale of the section at arc length s, angle th (0 = side, pi/2 = up)."""
    a = HALF_W * (1 + 0.28 * fbm(s, np.cos(th) * 700 + 50, 900, 202, 3) + 0.08 * fbm(s, th * 300, 150, 203, 2))
    b = HALF_H * (1 + 0.22 * fbm(s, np.sin(th) * 700 + 90, 1100, 204, 3))
    return a, b


def local(points, P, t, side, up):
    """Nearest station of each point and its (axial, side, up) coordinates there."""
    d = np.linalg.norm(points[:, None, :2] - P[None, :, :2], axis=2)
    k = np.argmin(d, axis=1)
    q = points - P[k]
    return k, np.einsum("ij,ij->i", q, t[k]), np.einsum("ij,ij->i", q, side[k]), np.einsum("ij,ij->i", q, up[k])


def inside(points, s, P, t, side, up, scale, k_range=None):
    k, ax, u, v = local(points, P, t, side, up)
    th = np.arctan2(v / HALF_H, u / HALF_W)
    a, b = radii(s[k], th)
    ok = (u / (a * scale)) ** 2 + (v / (b * scale)) ** 2 < 1.0
    ok &= np.abs(ax) <= STEP * 0.75
    if k_range is not None:
        ok &= (k >= k_range[0]) & (k <= k_range[1])
    return ok


def subdivide(V, N, UV, T, near, max_edge):
    """Split the triangles marked `near` four ways until their edges are under max_edge."""
    keep_T = T[~near]
    work = T[near]
    V, N, UV = list(V), list(N), list(UV)
    for _ in range(8):
        if len(work) == 0:
            break
        Va = np.asarray(V)
        e = np.max(np.stack([np.linalg.norm(Va[work[:, i]] - Va[work[:, (i + 1) % 3]], axis=1) for i in range(3)], 1), 1)
        big = e > max_edge
        if not big.any():
            break
        done, split = work[~big], work[big]
        keep_T = np.concatenate([keep_T, done])
        cache = {}

        def mid(i, j):
            key = (min(i, j), max(i, j))
            if key not in cache:
                cache[key] = len(V)
                V.append((np.asarray(V[i]) + np.asarray(V[j])) / 2)
                n = np.asarray(N[i]) + np.asarray(N[j])
                N.append(n / (np.linalg.norm(n) + 1e-9))
                UV.append((np.asarray(UV[i]) + np.asarray(UV[j])) / 2)
            return cache[key]
        new = []
        for a, b, c in split:
            ab, bc, ca = mid(a, b), mid(b, c), mid(c, a)
            new += [(a, ab, ca), (ab, b, bc), (ca, bc, c), (ab, bc, ca)]
        work = np.array(new, dtype=np.int64)
    T = np.concatenate([keep_T, work]) if len(work) else keep_T
    return np.asarray(V), np.asarray(N), np.asarray(UV), T


def ray_hits(orig, d, V, T):
    """Distances along d from orig to each triangle (inf where missed), Moller-Trumbore."""
    a, b, c = V[T[:, 0]], V[T[:, 1]], V[T[:, 2]]
    e1, e2 = b - a, c - a
    p = np.cross(d, e2)
    det = np.einsum("ij,ij->i", e1, p)
    ok = np.abs(det) > 1e-9
    inv = np.where(ok, 1.0 / np.where(ok, det, 1), 0)
    tv = orig - a
    u = np.einsum("ij,ij->i", tv, p) * inv
    q = np.cross(tv, e1)
    v = (q @ d) * inv
    t = np.einsum("ij,ij->i", e2, q) * inv
    hit = ok & (u >= 0) & (v >= 0) & (u + v <= 1) & (t > 0)
    return np.where(hit, t, np.inf)


def main():
    dump, out = Path(sys.argv[1]), Path(sys.argv[2])
    out.mkdir(parents=True, exist_ok=True)
    level, geos = load_dump(dump)
    s, P, t, side, up = centreline()
    lo = P.min(0) - [HALF_W * 2, HALF_W * 2, HALF_H * 2]
    hi = P.max(0) + [HALF_W * 2, HALF_W * 2, HALF_H * 2]
    # The pieces near the route
    pieces = []
    for inst in level["instances"]:
        if SKIP_FLAGS & set(inst["flags"]):
            continue
        v, idx = geos[inst["geometry"]]
        p, n = world_vertices(v, inst["rowMatrix"], "world" in inst["flags"])
        T = idx.reshape(-1, 3).astype(np.int64)
        c = p[T].mean(1)
        near = np.all((c >= lo) & (c <= hi), 1)
        if near.any():
            pieces.append((inst, p, n, v[:, 6:8].astype(np.float64), T))
    # Where the route meets walls: from the chasm end forwards, from the sea end backwards
    allV = np.concatenate([pc[1] for pc in pieces])
    offs = np.cumsum([0] + [len(pc[1]) for pc in pieces])
    allT = np.concatenate([pc[4] + offs[i] for i, pc in enumerate(pieces)])
    hits = []
    for k in range(len(s) - 1):
        d = P[k + 1] - P[k]
        L = np.linalg.norm(d)
        h = ray_hits(P[k], d / L, allV, allT)
        hits.append(np.any(h <= L))
    hits = np.array(hits)
    if not hits.any():
        sys.exit("the route meets no wall: check PATH")
    k_in = int(np.argmax(hits))                 # first wall from the chasm
    k_out = int(len(hits) - 1 - np.argmax(hits[::-1]))  # last wall before the sea
    print(f"walls at stations {k_in} (s={s[k_in] / 100:.1f} m) and {k_out} (s={s[k_out] / 100:.1f} m) of {len(s)}")
    # The tube: from just behind the chasm wall to just behind the sea wall, flared at both ends
    k0, k1 = min(k_in + 1, len(s) - 1), k_out  # just behind each wall
    ks = np.arange(k0, k1 + 1)
    th = np.linspace(0, 2 * np.pi, RING, endpoint=False)
    S, TH = np.meshgrid(s[ks], th, indexing="ij")
    a, b = radii(S, TH)
    end = np.minimum(S - s[k0], s[k1] - S)
    # The mouths narrow to just past the hole, so the tube lines the hole's edge from behind
    flare = 1 - (1 - (HOLE + 0.06)) * np.clip(1 - end / 200.0, 0, 1) ** 2
    # Beds in the walls, a notch at the water line
    zrel = (np.sin(TH) * b)
    bed = np.floor((zrel + P[ks][:, None, 2]) / 80.0)
    hard = value_noise(S, bed * 991.0, 1200, 205)
    rr = flare * (1 + (hard - 0.5) * 0.12) - 0.1 * np.exp(-((zrel + P[ks][:, None, 2] - SEA - 40) / 80.0) ** 2)
    pts = P[ks][:, None, :] + side[ks][:, None, :] * (np.cos(TH) * a * rr)[..., None] \
        + up[ks][:, None, :] * (np.sin(TH) * b * rr)[..., None]
    ds = np.gradient(pts, axis=0)
    dth = np.roll(pts, -1, axis=1) - np.roll(pts, 1, axis=1)
    N = np.cross(ds, dth)
    N /= np.linalg.norm(N, axis=2, keepdims=True) + 1e-9
    to_axis = P[ks][:, None, :] - pts
    flip = np.einsum("ijk,ijk->ij", N, to_axis) < 0
    N[flip] *= -1  # the tube is seen from inside
    rows, cols = pts.shape[:2]
    r, c = np.meshgrid(np.arange(rows - 1), np.arange(cols), indexing="ij")
    A = r * cols + c
    B = r * cols + (c + 1) % cols
    tris = np.concatenate([np.stack([A, B, A + cols], -1).reshape(-1, 3), np.stack([B, B + cols, A + cols], -1).reshape(-1, 3)])
    uv = np.stack([S / 100.0, TH * 3.0], -1).reshape(-1, 2)
    w = GlbWriter()
    gp, gn = ue_space.ue_to_gltf_points(pts.reshape(-1, 3)), ue_space.ue_to_gltf_dirs(N.reshape(-1, 3))
    m = w.material("Remake_Cave", [0.45, 0.4, 0.33])
    mi = w.mesh("tunnel", gp, gn, uv, GlbWriter.orient(gp, gn, tris.reshape(-1)), m)
    w.write(out / "tunnel.glb", [w.node({"name": "tunnel", "mesh": mi})], {"scct_scale": 100, "remake": "cave"})
    files, hide = ["cave/tunnel.glb"], []
    print(f"tunnel: {len(tris)} triangles, {(s[k1] - s[k0]) / 100:.1f} m")
    # The pieces the tunnel passes through, cut
    for inst, p, n, uvs, T in pieces:
        c = p[T].mean(1)
        cut = inside(c, s, P, t, side, up, HOLE, (k0 - 4, k1 + 4))
        # Also any vertex well inside (big triangles whose centroid is outside)
        vin = inside(p, s, P, t, side, up, HOLE * 0.9, (k0 - 4, k1 + 4))
        touched = cut | vin[T].any(1)
        if "world" not in inst["flags"] and inst["mesh"]:
            print(f"  static mesh in the way: {inst['mesh']} @ {inst['anchor']} ({int(touched.sum())} triangles) - cut")
        # Subdivide what is near the hole, then drop what is inside it
        # Near the hole: any of a spread of points over the triangle (long slivers cross it with their corners out)
        bary = np.array([[a, b, 1 - a - b] for a in np.linspace(0, 1, 7) for b in np.linspace(0, 1, 7) if a + b <= 1])
        spread = np.einsum("kj,tjc->tkc", bary, p[T]).reshape(-1, 3)
        near = inside(spread, s, P, t, side, up, HOLE * 1.4, (k0 - 4, k1 + 4)).reshape(len(T), -1).any(1) | touched
        touched = touched | inside(spread, s, P, t, side, up, HOLE, (k0 - 4, k1 + 4)).reshape(len(T), -1).any(1)
        if not touched.any():
            continue
        V2, N2, UV2, T2 = subdivide(p, n, uvs, T, near, 15.0)
        # A triangle goes when any corner is in the hole: no slivers reaching into it
        vin2 = inside(V2, s, P, t, side, up, HOLE, (k0 - 4, k1 + 4))
        keep = ~vin2[T2].any(1)
        T2 = T2[keep]
        name = f"cut_{inst['key']}"
        w = GlbWriter()
        gp, gn = ue_space.ue_to_gltf_points(V2), ue_space.ue_to_gltf_dirs(N2)
        m = w.material(inst["material"], [0.5, 0.45, 0.4])
        mi = w.mesh(name, gp, gn, UV2, GlbWriter.orient(gp, gn, T2.reshape(-1)), m)
        node = {"name": name, "mesh": mi}
        if "twoSided" in inst["flags"]:
            node["extras"] = {"twoSided": True}
        w.write(out / f"{name}.glb", [w.node(node)], {"scct_scale": 100, "remake": "cave"})
        files.append(f"cave/{name}.glb")
        hide.append(piece_rule(inst, len(T)))
        print(f"  {name} ({inst['material']}, zone {inst['zone']}): {len(T)} -> {len(T2)} triangles, "
              f"{int((~keep).sum())} cut out")
    # A rule can name more than one piece (same material, anchor and size): the others go back as they were
    written = {f.split("cut_")[-1].split(".")[0] for f in files}
    for inst in level["instances"]:
        v, idx = geos[inst["geometry"]]
        if inst["key"] in written or piece_rule(inst, len(idx) // 3) not in hide:
            continue
        p, n = world_vertices(v, inst["rowMatrix"], "world" in inst["flags"])
        T = idx.reshape(-1, 3).astype(np.int64)
        name = f"cut_{inst['key']}"
        w = GlbWriter()
        gp, gn = ue_space.ue_to_gltf_points(p), ue_space.ue_to_gltf_dirs(n)
        m = w.material(inst["material"], [0.5, 0.45, 0.4])
        mi = w.mesh(name, gp, gn, v[:, 6:8], GlbWriter.orient(gp, gn, T.reshape(-1)), m)
        w.write(out / f"{name}.glb", [w.node({"name": name, "mesh": mi})], {"scct_scale": 100, "remake": "cave"})
        files.append(f"cave/{name}.glb")
        print(f"  {name}: put back whole (its rule also names a cut piece)")
    # The zone-24 stand-in of the sea cliff is the same surface as the zone-6 piece cut above: hidden, not replaced
    for inst in level["instances"]:
        if inst["key"] in STAND_IN_DUPLICATES:
            hide.append(piece_rule(inst, len(geos[inst["geometry"]][1]) // 3))
    (out / "scene_part.json").write_text(json.dumps({"meshes": files, "hide": hide}, indent=1))
    print(f"{len(files)} files, {len(hide)} hidden -> {out}")


if __name__ == "__main__":
    main()
