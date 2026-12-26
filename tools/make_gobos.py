# Writes two gobos of the Spot Projections scene (data/gobos): leaves.ppm, a canopy's leaves, dark on light, and
# sunset.ppm, a colour slide. Needs Pillow.
#
#   python tools/make_gobos.py data/gobos
import math, random, sys
from PIL import Image, ImageDraw
SIZE, SAMPLES = 256, 4                      # texels per side, points per texel each way (against jagged edges)
N = SIZE * SAMPLES
def at(x, y): return ((x + 1) / 2 * N, (1 - y) / 2 * N)     # from -1 to 1, x to the right, y up
def save(image, name):
    round_gate = Image.new("L", (N, N), 0)
    ImageDraw.Draw(round_gate).ellipse([at(-0.98, 0.98), at(0.98, -0.98)], fill=255)
    image = Image.composite(image, Image.new("RGB", (N, N)), round_gate).resize((SIZE, SIZE), Image.Resampling.BOX)
    with open(f"{sys.argv[1]}/{name}.ppm", "wb") as f: f.write(b"P6\n%d %d\n255\n" % (SIZE, SIZE) + image.tobytes())

def leaves():
    random.seed(7)
    image = Image.new("RGB", (N, N), (255, 255, 255)); draw = ImageDraw.Draw(image)
    for (x0, y0), angle, length in (((-1.1, -0.75), 28, 2.3), ((1.15, 0.2), 158, 2.2), ((-0.75, 1.15), -62, 2.2), ((0.35, -1.2), 74, 1.5)):
        a = math.radians(angle); ux, uy = math.cos(a), math.sin(a)
        draw.line([at(x0, y0), at(x0 + ux * length, y0 + uy * length)], fill=0, width=N // 90)
        for i in range(int(length / 0.17)):
            along = 0.1 + i * 0.17
            b = a + (1 if i % 2 else -1) * math.radians(random.uniform(38, 62)); vx, vy = math.cos(b), math.sin(b)
            size = random.uniform(0.27, 0.36) * (1.1 - 0.45 * along / length)
            px, py = x0 + ux * along, y0 + uy * along
            side = [(t / 24, 0.27 * size * math.sin(math.pi * (t / 24) ** 0.75)) for t in range(25)]
            outline = side + [(t, -w) for t, w in reversed(side)]
            draw.polygon([at(px + vx * t * size - vy * w, py + vy * t * size + vx * w) for t, w in outline], fill=0)
    save(image, "leaves")

def sunset():
    image = Image.new("RGB", (N, N)); draw = ImageDraw.Draw(image)
    horizon, sun = -0.18, (0.2, 0.06)
    def mix(stops, t):
        for (t0, a), (t1, b) in zip(stops, stops[1:]):
            if t <= t1: return tuple(round(255 * (p + (q - p) * max(0, t - t0) / (t1 - t0))) for p, q in zip(a, b))
        return tuple(round(255 * p) for p in stops[-1][1])
    sky = [(0, (1, 0.66, 0.16)), (0.3, (0.96, 0.34, 0.2)), (0.6, (0.72, 0.16, 0.42)), (1.2, (0.16, 0.12, 0.5))]
    sea = [(0, (0.86, 0.36, 0.26)), (0.25, (0.42, 0.2, 0.42)), (0.8, (0.05, 0.13, 0.4))]
    for row in range(N):
        y = 1 - 2 * (row + 0.5) / N
        draw.line([(0, row), (N, row)], fill=mix(sky, y - horizon) if y > horizon else mix(sea, horizon - y))
    draw.ellipse([at(sun[0] - 0.24, sun[1] + 0.24), at(sun[0] + 0.24, sun[1] - 0.24)], fill=(255, 242, 150))
    def ridge(colour, left, right, height):
        top = [at(left + (right - left) * i / 200, horizon + max(0, height(left + (right - left) * i / 200))) for i in range(201)]
        draw.polygon([at(left, horizon)] + top + [at(right, horizon)], fill=colour)
    ridge((95, 24, 96), -1, 0.12, lambda x: max(0, 0.12 - x) ** 0.5 * (0.34 + 0.09 * math.sin(6 * x + 1) + 0.05 * math.sin(17 * x)))
    ridge((50, 14, 66), 0.44, 1, lambda x: max(0, x - 0.44) ** 0.6 * (0.42 + 0.06 * math.sin(14 * x)))
    for i in range(9):                      # the sun's glitter: bars that grow wider and farther apart towards the front
        t = i / 8; y = horizon - 0.03 - 0.72 * t ** 1.4; half = 0.12 + 0.2 * t; x = sun[0] + 0.03 * (-1) ** i
        draw.ellipse([at(x - half, y + 0.012 + 0.018 * t), at(x + half, y - 0.012 - 0.018 * t)], fill=(255, 205, 105))
    save(image, "sunset")

leaves(); sunset()
