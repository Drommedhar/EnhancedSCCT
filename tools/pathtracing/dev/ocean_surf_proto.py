# An offline copy of the surf's simulation (pt_ocean_surf.hlsl VelocityCS, HeightCS) on a level's coast map, to try a change
# of its bed, its edge or its foam in minutes and look at it from above over time (docs/PathTracing_Ocean_Plan.md, status
# 2026-12-14). The coast map: PathTracingDev.OceanCoastDump = 1 writes plugins\pt_ocean_coast.bin.
#   python ocean_surf_proto.py --coast <pt_ocean_coast.bin> --out <prefix> [--secs 40 --every 8 --slope 0.035 --period 6.5]
# writes <prefix>_NN.png (the height blue, the foam white, land brown, walls grey) and <prefix>_state.npz (the last
# state, for ocean_foam_proto.py). It runs at half the game's resolution (512 cells of 24 units) unless --n 1024.
import sys, numpy as np
from PIL import Image
import argparse
ap = argparse.ArgumentParser()
ap.add_argument('--coast', required=True)
raw = open(ap.parse_known_args()[0].coast, 'rb').read()
chdr = np.frombuffer(raw[:32], dtype=np.float32)
coast = np.frombuffer(raw[32:], dtype=np.float16).reshape(2048, 2048, 4).astype(np.float32)
CX, CY, CT = float(chdr[0]), float(chdr[1]), float(chdr[2])
print('coast header', chdr)

ap.add_argument('--n', type=int, default=512)
ap.add_argument('--origin', type=float, nargs=2, default=[-5280.0, -6816.0])
ap.add_argument('--size', type=float, default=12288.0)
ap.add_argument('--secs', type=float, default=40.0)
ap.add_argument('--every', type=float, default=5.0)
ap.add_argument('--slope', type=float, default=0.035)
ap.add_argument('--deep', type=float, default=300.0)
ap.add_argument('--swell', type=float, default=39.0)
ap.add_argument('--period', type=float, default=6.5)
ap.add_argument('--life', type=float, default=4.5)
ap.add_argument('--drag', type=float, default=0.02)
ap.add_argument('--brk', type=float, default=0.45)
ap.add_argument('--floor', type=float, default=150.0)   # the least depth of the bed off the shore (units)
ap.add_argument('--beach', type=float, default=0.35)    # how fast the bed falls at the shore itself to that depth; 0: the level's own ground where it is shallower
ap.add_argument('--climb', type=float, default=1.0)    # > 0: water keeps its speed up dry ground no steeper than this (rise per run); 0: a dry cell over the water beside it is shut
ap.add_argument('--drink', type=float, default=1.5)    # what the sand takes of the water on it (units a second)
ap.add_argument('--free', type=float, nargs=2, default=[600.0, 1500.0])   # units off the shore: nearer than the first the water is free, past the second held to the swell (0 0: only at the grid's edge)
ap.add_argument('--probe', type=float, nargs=3)        # x y radius (world): reports how high the water runs up the land there
ap.add_argument('--out', default='run')
ap.add_argument('--legacy', type=int, default=0)   # 1: the bed as the game has it now (coast depth)
a = ap.parse_args()
N = a.n; DX = a.size / N; DT = 0.012 * DX / 12.0
G = 490.0; DEEP = a.deep; WALL = 4000.0; DRY = 0.05
RING = 64.0 * 12.0 / DX; RIM = 8.0 * 12.0 / DX

def bil(arr, x, y):
    # arr[y, x] sampled at texel coordinates (0 = the first texel's centre), clamped
    h, w = arr.shape[:2]
    x = np.clip(x, 0, w - 1); y = np.clip(y, 0, h - 1)
    x0 = np.floor(x).astype(np.int32); y0 = np.floor(y).astype(np.int32)
    x1 = np.minimum(x0 + 1, w - 1); y1 = np.minimum(y0 + 1, h - 1)
    fx = (x - x0)[..., None] if arr.ndim == 3 else (x - x0); fy = (y - y0)[..., None] if arr.ndim == 3 else (y - y0)
    return (arr[y0, x0] * (1 - fx) + arr[y0, x1] * fx) * (1 - fy) + (arr[y1, x0] * (1 - fx) + arr[y1, x1] * fx) * fy

def coast_at(px, py):
    u = (px - CX) / CT - 0.5; v = (py - CY) / CT - 0.5
    c = bil(coast, u, v)
    outside = (px < CX) | (py < CY) | (px > CX + CT * 2048) | (py > CY + CT * 2048)
    c[outside] = [1e4, -1.0, 1.0, 1e5]
    return c, outside

ys, xs = np.mgrid[0:N, 0:N]
PX = a.origin[0] + (xs + 0.5) * DX; PY = a.origin[1] + (ys + 0.5) * DX
C, OUT = coast_at(PX, PY)
ti = np.clip(((PX - CX) / CT).astype(np.int32), 0, 2047); tj = np.clip(((PY - CY) / CT).astype(np.int32), 0, 2047)
sealed = (coast[tj, ti, 1] == 0.0) & ~OUT
if a.legacy:
    wd = np.minimum(C[..., 0], DEEP)
else:
    wd = np.minimum(np.maximum(C[..., 3], 0.0) * a.beach if a.beach > 0 else C[..., 0], np.clip(C[..., 3] * a.slope, a.floor, DEEP))
B = np.where(C[..., 1] >= 0, C[..., 1], -wd)
B = np.maximum(B, -DEEP)
B[OUT] = -DEEP
B[sealed] = WALL
B = B.astype(np.float32)
Sd = C[..., 3]                                   # signed distance to the shore, + water
gx = coast_at(PX + CT, PY)[0][..., 3] - Sd; gy = coast_at(PX, PY + CT)[0][..., 3] - Sd
gl = np.maximum(np.hypot(gx, gy), 1e-4); AX = gx / gl; AY = gy / gl
OPEN = np.clip(C[..., 2] * 1.5, 0, 1)

def hash2(ix, iy):
    return np.modf(np.sin(ix * 127.1 + iy * 311.7) * 43758.5453)[0] % 1.0
def noise(px, py):
    ix = np.floor(px); iy = np.floor(py); fx = px - ix; fy = py - iy
    ux = fx * fx * (3 - 2 * fx); uy = fy * fy * (3 - 2 * fy)
    return (hash2(ix, iy) * (1 - ux) + hash2(ix + 1, iy) * ux) * (1 - uy) + (hash2(ix, iy + 1) * (1 - ux) + hash2(ix + 1, iy + 1) * ux) * uy
OFFSET = 2 * np.pi * 0.45 * noise(PX / 1700.0 + 3.1, PY / 1700.0 + 3.1) + 2 * np.pi * 0.08 * noise(PX / 700.0, PY / 700.0)
SETN = 2 * np.pi * noise(PX / 3000.0, PY / 3000.0)
OMEGA = 2 * np.pi / a.period
# The crests' travel time to the shore over the simulation's own bed (falling evenly at slope to DEEP, level past it)
sw = np.maximum(Sd, 0.0); s0 = DEEP / a.slope
TAU = np.where(sw < s0, 2 * np.sqrt(sw / (G * a.slope)), 2 * np.sqrt(s0 / (G * a.slope)) + (sw - s0) / np.sqrt(G * DEEP))

def waves(t):
    sets = 0.65 + 0.35 * np.sin(OMEGA * t / 6.3 + SETN)
    amp = a.swell * 1.28 * sets * OPEN * np.clip((Sd - 120.0) / 400.0, 0, 1) * np.clip(-B / 60.0, 0, 1)
    eta = amp * np.cos(OMEGA * (t + TAU) + OFFSET)
    eta = np.where(B >= 0, 0.0, eta)
    depth = np.maximum(eta - B, 0.0)
    f = -eta * np.sqrt(G / np.maximum(depth, 40.0))
    return depth.astype(np.float32), (AX * f).astype(np.float32), (AY * f).astype(np.float32)

def sh(arr, dx, dy):   # arr at cell + (dx, dy), clamped
    return arr[np.clip(ys + dy, 0, N - 1), np.clip(xs + dx, 0, N - 1)]

Bx = sh(B, 1, 0); By = sh(B, 0, 1)
H, U, V = waves(0.0); F = np.zeros_like(H)
frm = np.minimum(np.minimum(xs, N - 1 - xs), np.minimum(ys, N - 1 - ys)).astype(np.float32)
ringw = np.clip(1.0 - (frm - RIM) / (RING - RIM), 0, 1)
HOLD = np.where(frm <= RIM, 1.0, 1.0 - np.exp(-DT * 6.0 * ringw * ringw)).astype(np.float32); HOLD[frm >= RING] = 0
if a.free[1] > 0:
    far = np.clip((Sd - a.free[0]) / (a.free[1] - a.free[0]), 0, 1) * (B < 0)
    HOLD = np.maximum(HOLD, 1.0 - np.exp(-DT * 6.0 * far * far)).astype(np.float32)
limit = 0.25 * DX / DT
PROBE = (np.hypot(PX - a.probe[0], PY - a.probe[1]) < a.probe[2]) & (B > 0) & (B < WALL - 1) if a.probe else None
run_hi = 0.0; run_cells = []

def snapshot(name, t):
    eta = B + H; wet = H > DRY
    v = np.clip((eta + 60) / 120, 0, 1)
    img = np.stack([v * 0.35, v * 0.5, 0.15 + 0.55 * v], -1)
    img[~wet] = [0.35, 0.27, 0.15]; img[B >= WALL - 1] = [0.2, 0.2, 0.2]
    f = (np.clip(F, 0, 1) * wet)[..., None]
    img = img * (1 - f) + f
    np.savez(a.out + '_state.npz', H=H, B=B, F=F, U=U, V=V)
    Image.fromarray((img[::-1] * 255).astype(np.uint8)).resize((1024, 1024), Image.NEAREST).save(name)
    print('t %.1f  eta wet: min %.0f max %.0f std %.1f   foam>0.1 %.1f%%  >0.5 %.1f%%  |u| max %.0f' % (
        t, eta[wet].min(), eta[wet].max(), eta[wet].std(), 100 * (F[wet] > 0.1).mean(), 100 * (F[wet] > 0.5).mean(), max(np.abs(U).max(), np.abs(V).max())))

t = 0.0; nxt = 0.0; k = 0
while t <= a.secs + 1e-6:
    if t >= nxt - 1e-6:
        snapshot('%s_%02d.png' % (a.out, k), t); k += 1; nxt += a.every
        if PROBE is not None and run_cells:
            rc = np.array(run_cells)
            print('   run-up in the probe: highest %.0f units over the sea level; wet land cells min %d mean %d max %d (a cell: %.0f units)' % (run_hi, rc.min(), rc.mean(), rc.max(), DX))
            run_hi = 0.0; run_cells = []
    # VelocityCS
    Hx = sh(H, 1, 0); Hy = sh(H, 0, 1)
    e0 = B + H; ex = Bx + Hx; ey = By + Hy
    if a.climb > 0:
        okx = ((H > DRY) | (Hx > DRY)) & ~((H <= DRY) & (B - ex > a.climb * DX)) & ~((Hx <= DRY) & (Bx - e0 > a.climb * DX))
    else:
        okx = ((H > DRY) | (Hx > DRY)) & ~((H <= DRY) & (B >= ex)) & ~((Hx <= DRY) & (Bx >= e0))
    across = 0.25 * (V + sh(V, 1, 0) + sh(V, 0, -1) + sh(V, 1, -1))
    bx = xs + 1.0 - DT / DX * U; by = ys + 0.5 - DT / DX * across
    u = bil(U, bx - 1.0, by - 0.5)
    if a.climb > 0:   # a front: the speed of the water behind it (its own face has none yet)
        u = np.where((H > DRY) & (Hx <= DRY), np.maximum(u, np.maximum(sh(U, -1, 0), 0.0)), np.where((H <= DRY) & (Hx > DRY), np.minimum(u, np.minimum(sh(U, 1, 0), 0.0)), u))
    u = u - G * DT * (ex - e0) / DX
    d = np.maximum(np.where(u > 0, H, Hx), 2.0)
    u = u / (1 + DT * a.drag * np.abs(u) / d)
    u = np.where(okx, np.clip(u, -limit, limit), 0.0)
    if a.climb > 0:
        u = np.where(((u > 0) & (H <= DRY)) | ((u < 0) & (Hx <= DRY)), 0.0, u)   # nothing flows out of a dry cell
    if a.climb > 0:
        oky = ((H > DRY) | (Hy > DRY)) & ~((H <= DRY) & (B - ey > a.climb * DX)) & ~((Hy <= DRY) & (By - e0 > a.climb * DX))
    else:
        oky = ((H > DRY) | (Hy > DRY)) & ~((H <= DRY) & (B >= ey)) & ~((Hy <= DRY) & (By >= e0))
    across = 0.25 * (U + sh(U, 0, 1) + sh(U, -1, 0) + sh(U, -1, 1))
    bx = xs + 0.5 - DT / DX * across; by = ys + 1.0 - DT / DX * V
    v = bil(V, bx - 0.5, by - 1.0)
    if a.climb > 0:
        v = np.where((H > DRY) & (Hy <= DRY), np.maximum(v, np.maximum(sh(V, 0, -1), 0.0)), np.where((H <= DRY) & (Hy > DRY), np.minimum(v, np.minimum(sh(V, 0, 1), 0.0)), v))
    v = v - G * DT * (ey - e0) / DX
    d = np.maximum(np.where(v > 0, H, Hy), 2.0)
    v = v / (1 + DT * a.drag * np.abs(v) / d)
    v = np.where(oky, np.clip(v, -limit, limit), 0.0)
    if a.climb > 0:
        v = np.where(((v > 0) & (H <= DRY)) | ((v < 0) & (Hy <= DRY)), 0.0, v)
    U = u.astype(np.float32); V = v.astype(np.float32)
    # HeightCS
    ul = np.where(xs > 0, sh(U, -1, 0), 0.0); vd = np.where(ys > 0, sh(V, 0, -1), 0.0)
    Hl = sh(H, -1, 0); Hd = sh(H, 0, -1); Hr = sh(H, 1, 0); Hu = sh(H, 0, 1)
    outflow = np.where(U > 0, H, Hr) * U - np.where(ul > 0, Hl, H) * ul + np.where(V > 0, H, Hu) * V - np.where(vd > 0, Hd, H) * vd
    depth = np.maximum(H - DT / DX * outflow, 0.0)
    depth = np.where(B > 0, np.maximum(depth - DT * a.drink, 0.0), depth)
    fx = 0.5 * (ul + U); fy = 0.5 * (vd + V)
    foam = bil(F, xs - DT / DX * fx, ys - DT / DX * fy)
    foam = foam * np.exp(-DT / np.where(depth > DRY, a.life, 0.25 * a.life))
    rise = (depth - H) / DT
    # A front breaks where the surface rises faster than a share of the wave speed there
    cwave = np.sqrt(G * np.maximum(depth, 6.0))
    front = np.clip((rise / cwave - a.brk) / 0.3, 0, 1)
    speed = np.hypot(fx, fy)
    thin = np.clip(1 - depth / 14.0, 0, 1) * np.clip((speed - 50) / 120, 0, 1) * (depth > DRY)
    foam = np.clip(foam + DT * (8.0 * front + 2.5 * thin), 0, 1)
    tH, tU, tV = waves(t + DT)
    H = (depth + (tH - depth) * HOLD).astype(np.float32)
    U = (U + (tU - U) * HOLD).astype(np.float32); V = (V + (tV - V) * HOLD).astype(np.float32)
    F = foam.astype(np.float32)
    if PROBE is not None:
        wl = PROBE & (H > DRY)
        run_cells.append(int(wl.sum()))
        if wl.any():
            run_hi = max(run_hi, float(B[wl].max()))
    t += DT
