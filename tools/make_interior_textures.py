# Writes the Interior scene's textures as raw PPM files of 1024 x 1024: weathered boards (wood_planks), a dark board
# floor (wood_floor_dark), black marble with white veins (marble_black) and a grey rug (rug_grey). Needs numpy.
#
#   python tools/make_interior_textures.py data/textures
import os
import sys

import numpy as np

out = sys.argv[1]
rng = np.random.default_rng(7)
N = 1024


# Value noise summed over octaves, periodic, on a grid of base * sx by base * sy cells: streaks along an axis by
# different sx and sy
def fbm(n, base, octaves, gain=0.5, sx=1, sy=1):
    total = np.zeros((n, n))
    amp = 1.0
    norm = 0.0
    for o in range(octaves):
        g = base * 2 ** o
        grid = rng.random((max(2, int(g * sy)), max(2, int(g * sx))))
        gy, gx = grid.shape
        y = np.arange(n) * gy / n
        x = np.arange(n) * gx / n
        iy = np.floor(y).astype(int)
        fy = y - iy
        fy = fy * fy * (3 - 2 * fy)
        iy1 = (iy + 1) % gy
        ix = np.floor(x).astype(int)
        fx = x - ix
        fx = fx * fx * (3 - 2 * fx)
        ix1 = (ix + 1) % gx
        a = grid[iy][:, ix] * (1 - fx) + grid[iy][:, ix1] * fx
        b = grid[iy1][:, ix] * (1 - fx) + grid[iy1][:, ix1] * fx
        total += amp * (a * (1 - fy)[:, None] + b * fy[:, None])
        norm += amp
        amp *= gain
    return total / norm


def save(name, rgb):
    img = (np.clip(rgb, 0, 1) * 255 + 0.5).astype(np.uint8)
    with open(os.path.join(out, name + ".ppm"), "wb") as f:
        f.write(b"P6\n%d %d\n255\n" % (img.shape[1], img.shape[0]))
        f.write(img.tobytes())


# Boards along the rows, of varying widths, lengths and tones, with grain, knots and dark joints
def planks(boards, tones, lengths):
    rgb = np.zeros((N, N, 3))
    x = 0
    grain = fbm(N, 4, 6, 0.55, sx=24, sy=1)
    fine = fbm(N, 8, 5, 0.6, sx=64, sy=2)
    knots = fbm(N, 3, 4, 0.5)
    while x < N:
        w = int(rng.integers(N // boards * 0.6, N // boards * 1.5))
        w = min(w, N - x)
        y = -int(rng.integers(0, lengths))
        while y < N:
            length = int(rng.integers(lengths * 0.5, lengths * 1.4))
            y0, y1 = max(y, 0), min(y + length, N)
            tone = tones[int(rng.integers(0, len(tones)))] * (0.8 + 0.4 * rng.random())
            shift = int(rng.integers(0, N))
            g = np.roll(grain, shift, axis=1)[y0:y1, x:x + w]
            f2 = np.roll(fine, shift, axis=0)[y0:y1, x:x + w]
            k = knots[y0:y1, x:x + w]
            v = 0.55 + 0.9 * (g - 0.5) + 0.5 * (f2 - 0.5) - 0.5 * np.clip(k - 0.68, 0, 1) * 4
            block = tone[None, None, :] * v[:, :, None]
            block[:2, :, :] *= 0.35
            block[:, :2, :] *= 0.3
            block[:, -1:, :] *= 0.5
            rgb[y0:y1, x:x + w] = block
            y += length
        x += w
    return rgb


wall_tones = np.array([[0.36, 0.25, 0.17], [0.30, 0.21, 0.15], [0.42, 0.31, 0.22], [0.26, 0.20, 0.16],
                       [0.33, 0.27, 0.22], [0.45, 0.36, 0.28]])
save("wood_planks", planks(11, wall_tones, 330))
floor_tones = np.array([[0.20, 0.14, 0.10], [0.17, 0.12, 0.09], [0.23, 0.17, 0.12], [0.15, 0.11, 0.09]])
save("wood_floor_dark", planks(9, floor_tones, 700))

# black marble: veins where warped sines cross zero, over faint clouds
warp = fbm(N, 2, 5) * 2.2
a = fbm(N, 2, 6, 0.55)
b = fbm(N, 3, 6, 0.55)
v1 = np.abs(np.sin((np.linspace(0, 5, N)[None, :] + np.linspace(0, 3, N)[:, None] + warp * 3 + a * 4) * np.pi))
v2 = np.abs(np.sin((np.linspace(0, 7, N)[:, None] - np.linspace(0, 2, N)[None, :] + b * 6) * np.pi))
vein = np.clip(1 - v1 * 14, 0, 1) ** 1.5 * (0.4 + 0.6 * a) + 0.5 * np.clip(1 - v2 * 22, 0, 1) ** 2 * b
cloud = 0.035 + 0.05 * fbm(N, 4, 5)
m = np.clip(cloud + vein * 0.85, 0, 1)
save("marble_black", np.stack([m, m, m * 1.02], axis=2))

# rug: mottled grey fibres
r = (0.30 + 0.22 * (fbm(N, 6, 5) - 0.5) + 0.10 * (rng.random((N, N)) - 0.5)
     + 0.08 * (fbm(N, 64, 3, sx=1, sy=6) - 0.5))
save("rug_grey", np.stack([r, r * 0.98, r * 0.95], axis=2))
