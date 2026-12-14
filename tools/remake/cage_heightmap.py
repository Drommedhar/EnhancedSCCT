"""Top-down rasters of the original level from the level dump, in the game's space, for laying out the remake.

    python tools/remake/cage_heightmap.py <LevelDump\\<map> dir> <out.npz> [cell_cm=50] [--png out.png]

npz: top (highest surface z per cell, -inf where none), bottom (lowest), up (highest upward-facing surface, the walkable
candidates: normal z > 0.6), ground (the lowest such surface), origin (game x, y of cell [0, 0]'s corner), cell (cm). Opaque level geometry only: sky, water,
fog and glow-only, translucent and stand-in instances are left out. Row index = y, column = x.
"""
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).parent))
from dump_to_glb import load_dump, world_vertices  # noqa: E402

SKIP = {"sky", "skyDome", "fogSource", "glowOnly", "water", "translucent", "standIn"}


def rasterize(folder: Path, cell: float):
    level, geos = load_dump(folder)
    tris, ups = [], []
    for inst in level["instances"]:
        flags = set(inst["flags"])
        if flags & SKIP:
            continue
        v, i = geos[inst["geometry"]]
        if len(i) < 3:
            continue
        p, _ = world_vertices(v, inst["rowMatrix"], "world" in flags)
        t = p[i.reshape(-1, 3)]
        if not np.all(np.isfinite(t)):
            continue
        n = np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0])
        ln = np.linalg.norm(n, axis=1)
        ok = ln > 1e-6
        tris.append(t[ok])
        # Facing up in the game's left-handed space: the dump keeps the game's winding, so take |nz| with the vertex normals'
        # sign instead of trusting the winding
        vn = world_vertices(v, inst["rowMatrix"], "world" in flags)[1][i.reshape(-1, 3)].mean(axis=1)[ok]
        ups.append(vn[:, 2] > 0.6)
    T = np.concatenate(tris)
    U = np.concatenate(ups)
    lo = T.reshape(-1, 3).min(axis=0)
    hi = T.reshape(-1, 3).max(axis=0)
    origin = np.floor(lo[:2] / cell) * cell
    w = int(np.ceil((hi[0] - origin[0]) / cell)) + 1
    h = int(np.ceil((hi[1] - origin[1]) / cell)) + 1
    top = np.full((h, w), -np.inf)
    bottom = np.full((h, w), np.inf)
    up = np.full((h, w), -np.inf)
    ground = np.full((h, w), np.inf)
    # Sample each triangle densely enough for the cell size (barycentric grid), write max/min z per cell
    for tri, isup in zip(T, U):
        e = max(np.linalg.norm(tri[1, :2] - tri[0, :2]), np.linalg.norm(tri[2, :2] - tri[0, :2]),
                np.linalg.norm(tri[2, :2] - tri[1, :2]))
        k = int(min(max(2, np.ceil(e / (cell * 0.5))), 400))
        a, b = np.meshgrid(np.linspace(0, 1, k + 1), np.linspace(0, 1, k + 1))
        m = a + b <= 1
        a, b = a[m], b[m]
        pts = tri[0] + np.outer(a, tri[1] - tri[0]) + np.outer(b, tri[2] - tri[0])
        cx = ((pts[:, 0] - origin[0]) / cell).astype(int)
        cy = ((pts[:, 1] - origin[1]) / cell).astype(int)
        np.maximum.at(top, (cy, cx), pts[:, 2])
        np.minimum.at(bottom, (cy, cx), pts[:, 2])
        if isup:
            np.maximum.at(up, (cy, cx), pts[:, 2])
            np.minimum.at(ground, (cy, cx), pts[:, 2])
    return top, bottom, up, ground, origin, cell


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    folder, out = Path(args[0]), Path(args[1])
    cell = float(args[2]) if len(args) > 2 else 50.0
    top, bottom, up, ground, origin, cell = rasterize(folder, cell)
    np.savez_compressed(out, top=top, bottom=bottom, up=up, ground=ground, origin=origin, cell=cell)
    print(f"{out}: {top.shape[1]} x {top.shape[0]} cells of {cell} cm from {origin}, z {np.nanmin(bottom[np.isfinite(bottom)]):.0f}"
          f"..{np.nanmax(top[np.isfinite(top)]):.0f}")
    if "--png" in sys.argv:
        png = Path(sys.argv[sys.argv.index("--png") + 1])
        from PIL import Image, ImageDraw
        z = np.where(np.isfinite(top), top, np.nan)
        zmin, zmax = -900.0, 1800.0
        g = np.clip((z - zmin) / (zmax - zmin), 0, 1)
        rgb = np.zeros(top.shape + (3,), np.uint8)
        rgb[..., 0] = (g * 255).astype(np.uint8)
        rgb[..., 1] = (g * 200).astype(np.uint8)
        rgb[..., 2] = (80 + g * 100).astype(np.uint8)
        rgb[~np.isfinite(top)] = (10, 20, 40)
        im = Image.fromarray(rgb[::-1])  # north (+y) up
        d = ImageDraw.Draw(im)
        h = top.shape[0]
        for gx in range(int(origin[0] // 2000) * 2000, int(origin[0] + top.shape[1] * cell), 2000):
            x = (gx - origin[0]) / cell
            d.line([(x, 0), (x, h)], fill=(60, 60, 60))
            d.text((x + 2, 2), f"x{gx}", fill=(200, 200, 200))
        for gy in range(int(origin[1] // 2000) * 2000, int(origin[1] + h * cell), 2000):
            y = h - (gy - origin[1]) / cell
            d.line([(0, y), (top.shape[1], y)], fill=(60, 60, 60))
            d.text((2, y + 2), f"y{gy}", fill=(200, 200, 200))
        im.save(png)


if __name__ == "__main__":
    main()
