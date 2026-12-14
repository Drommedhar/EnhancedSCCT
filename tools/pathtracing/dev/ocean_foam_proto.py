# The foam's pattern as pt_ocean_surf.hlsl PatternCS makes it, and a look from above at simulated foam through it as
# pt_water.hlsli OceanFoamCover draws it.
#   python ocean_foam_proto.py <warp 0.16> <centre x> <centre y (cells)> <size (units)> <units a pixel> <state.npz>
# writes pattern.png (r the threshold, g the patches, b the body) and foamview.png
import numpy as np, sys
from PIL import Image
P = 512
def hashp(cx, cy, n, seed):
    cx = cx % n; cy = cy % n
    a = np.sin(cx * 127.1 + cy * 311.7 + seed) * 43758.5453; b = np.sin(cx * 269.5 + cy * 183.3 + seed) * 43758.5453
    return a - np.floor(a), b - np.floor(b)
def worley(px, py, n, seed):
    bx = np.floor(px); by = np.floor(py)
    f1 = np.full(px.shape, 8.0); f2 = np.full(px.shape, 8.0)
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            hx, hy = hashp(bx + dx, by + dy, n, seed)
            d = np.hypot(bx + dx + 0.15 + 0.7 * hx - px, by + dy + 0.15 + 0.7 * hy - py)
            m = d < f1
            f2 = np.where(m, f1, np.minimum(f2, d)); f1 = np.where(m, d, f1)
    return f1, f2
def vnoise(px, py, n, seed):   # tiling value noise, n cells
    ix = np.floor(px); iy = np.floor(py); fx = px - ix; fy = py - iy
    ux = fx * fx * (3 - 2 * fx); uy = fy * fy * (3 - 2 * fy)
    h = lambda x, y: hashp(x, y, n, seed)[0]
    return (h(ix, iy) * (1 - ux) + h(ix + 1, iy) * ux) * (1 - uy) + (h(ix, iy + 1) * (1 - ux) + h(ix + 1, iy + 1) * ux) * uy
ys, xs = np.mgrid[0:P, 0:P]
u = (xs + 0.5) / P; v = (ys + 0.5) / P
# The warp: the lines between the cells bend
wx = (vnoise(u * 4, v * 4, 4, 11.0) - 0.5) + 0.5 * (vnoise(u * 9, v * 9, 9, 13.0) - 0.5)
wy = (vnoise(u * 4, v * 4, 4, 17.0) - 0.5) + 0.5 * (vnoise(u * 9, v * 9, 9, 19.0) - 0.5)
W = float(sys.argv[1]) if len(sys.argv) > 1 else 0.09
def lace(n, seed, width):
    f1, f2 = worley((u + W * wx) * n, (v + W * wy) * n, n, seed)
    return 1.0 - np.clip((f2 - f1) / width, 0, 1) ** 0.7, f1
l1, c1 = lace(4, 1.0, 0.44)
l2, c2 = lace(9, 5.0, 0.50)
l3, c3 = lace(19, 9.0, 0.58)
l4, c4 = lace(41, 2.0, 0.70)
# The threshold: the amount of foam a point needs to be white. The lines between the big cells go last, the small cells' insides first
keep = np.maximum(np.maximum(l1, 0.80 * l2), np.maximum(0.60 * l3, 0.42 * l4))
T = 1.0 - keep
blotch = 0.6 * vnoise(u * 3, v * 3, 3, 23.0) + 0.3 * vnoise(u * 7, v * 7, 7, 29.0) + 0.1 * vnoise(u * 15, v * 15, 15, 31.0)
body = np.clip(0.75 + 0.25 * (1.2 - 2.0 * c3), 0.6, 1.0)
pat = np.stack([T, blotch, body], -1).astype(np.float32)
np.save('pattern.npy', pat)
Image.fromarray((np.clip(pat, 0, 1) * 255).astype(np.uint8)).save('pattern.png')

def tex(ch, x, y, size):
    px = (x / size) % 1.0 * P - 0.5; py = (y / size) % 1.0 * P - 0.5
    x0 = np.floor(px).astype(int); y0 = np.floor(py).astype(int); fx = px - x0; fy = py - y0
    g = lambda a, b: pat[b % P, a % P, ch]
    return (g(x0, y0) * (1 - fx) + g(x0 + 1, y0) * fx) * (1 - fy) + (g(x0, y0 + 1) * (1 - fx) + g(x0 + 1, y0 + 1) * fx) * fy

def cover(amount, x, y):
    # as OceanFoamCover will do
    patch = tex(1, x, y, 2300.0)
    am = np.clip(amount * (0.55 + 0.9 * patch) * (0.75 + 0.5 * tex(1, y + 13.0, x + 57.0, 410.0)), 0, 1)
    t = np.minimum(tex(0, x, y, 640.0), tex(0, y + 91.0, x + 37.0, 173.0) + 0.12)
    c = np.clip((am - 0.82 * t) / 0.18, 0, 1)
    return c * (0.8 + 0.2 * tex(2, x, y, 640.0))

if __name__ == '__main__':
    st = np.load(sys.argv[6]); F = st['F']; H = st['H']; B = st['B']
    N = F.shape[0]; DX = 12288.0 / N
    # a crop of the world: centre (cells), size units, units a pixel
    cx, cy, size, upp = [float(q) for q in sys.argv[2:6]] 
    n = int(size / upp)
    yy, xx = np.mgrid[0:n, 0:n]
    X = cx * DX + (xx - n / 2) * upp; Y = cy * DX + (yy - n / 2) * upp
    def samp(A):
        px = X / DX - 0.5; py = Y / DX - 0.5
        x0 = np.clip(np.floor(px).astype(int), 0, N - 2); y0 = np.clip(np.floor(py).astype(int), 0, N - 2)
        fx = np.clip(px - x0, 0, 1); fy = np.clip(py - y0, 0, 1)
        return (A[y0, x0] * (1 - fx) + A[y0, x0 + 1] * fx) * (1 - fy) + (A[y0 + 1, x0] * (1 - fx) + A[y0 + 1, x0 + 1] * fx) * fy
    am = samp(F); wet = samp((H > 0.05).astype(np.float32)) > 0.5
    c = cover(am, X, Y)
    water = np.array([0.05, 0.09, 0.12])
    img = water[None, None, :] * (1 - c[..., None]) + 0.85 * c[..., None]
    img[~wet] = [0.35, 0.3, 0.22]
    Image.fromarray((np.clip(img[::-1], 0, 1) * 255).astype(np.uint8)).save('foamview.png')
