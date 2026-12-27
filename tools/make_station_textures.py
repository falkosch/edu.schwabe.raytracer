# Writes the Space Station scene's images (data/textures): the planet by day with clouds and by night with its cities' lights
# (planet_day.jpg, planet_night.jpg), the stars (star_map.png), the solar cells, the prints on the panels and the screen
# (station_cells.png, station_labels.png, station_screen.png). Needs numpy and Pillow.
#
#   python tools/make_station_textures.py <download directory> data
#
# The planet is the Earth: NASA's Blue Marble: Next Generation (July 2004, with topography and bathymetry; R. Stoeckli, NASA
# Earth Observatory) and Black Marble 2016 (NASA Earth Observatory), which NASA lets anybody use with that credit. The
# download directory, an empty one of its own, keeps the files; those that are there are not fetched again. The clouds are
# noise.
import math, os, sys, urllib.request
from concurrent.futures import ThreadPoolExecutor
import numpy as np
from PIL import Image, ImageDraw, ImageFont
DOWNLOADS, DATA = sys.argv[1], sys.argv[2]
BASE = "https://assets.science.nasa.gov/content/dam/science/esd/eo/images/"
FILES = {"day07.jpg": BASE + "bmng/bmng-topography-bathymetry/july/world.topo.bathy.200407.3x5400x2700.jpg",
         "night_gray.jpg": BASE + "imagerecords/144000/144897/BlackMarble_2016_01deg_gray.jpg"}
def source(name):
    path = os.path.join(DOWNLOADS, name)
    if not os.path.exists(path):
        os.makedirs(DOWNLOADS, exist_ok=True)
        with urllib.request.urlopen(urllib.request.Request(FILES[name], headers={"User-Agent": "asset-fetch/1.0"}), timeout=120) as reply: open(path, "wb").write(reply.read())
    return Image.open(path)
def linear(c): return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)
def encoded(c): c = np.clip(c, 0, 1); return np.where(c <= 0.0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - 0.055)

# --- noise on the sphere: a periodic table of random values, smoothly interpolated, sampled at points of space
table = np.random.default_rng(12).random((64, 64, 64), dtype=np.float32)
def noise(x, y, z):
    i, j, k = (np.floor(v).astype(np.int32) for v in (x, y, z)); u, v, w = x - i, y - j, z - k; u, v, w = (t * t * (3 - 2 * t) for t in (u, v, w)); out = 0
    for a in (0, 1):
        for b in (0, 1):
            for c in (0, 1): out = out + table[(i + a) & 63, (j + b) & 63, (k + c) & 63] * (u if a else 1 - u) * (v if b else 1 - v) * (w if c else 1 - w)
    return out * 2 - 1
def fractal(p, frequency, octaves, gain=0.52):
    total, weight = 0, 1.0
    for k in range(octaves): f = frequency * 2.03 ** k; total = total + weight * noise(*(c * f + 7.3 * k for c in p)); weight *= gain
    return total

WIDTH, HEIGHT = 4096, 2048
def weather(rows):
    """how much cloud lies over the image's rows"""
    longitude = (np.arange(WIDTH, dtype=np.float32) + 0.5) / WIDTH * 2 * math.pi; latitude = math.pi / 2 - (np.asarray(rows, np.float32) + 0.5) / HEIGHT * math.pi
    lon, lat = np.meshgrid(longitude, latitude); p = [np.cos(lat) * np.cos(lon), np.sin(lat), np.cos(lat) * np.sin(lon)]
    # streaks along the latitudes, drawn into whirls by two layers of slow noise
    bend = [fractal([c + o for c in p], 2.2, 3) for o in (0, 11, 23)]; q = [p[0] + 0.22 * bend[0], p[1] * 1.7 + 0.16 * bend[1], p[2] + 0.22 * bend[2]]
    bend = [fractal([c + o for c in q], 7, 3) for o in (3, 17, 29)]; q = [a + 0.05 * b for a, b in zip(q, bend)]
    cover = fractal(q, 3.1, 8, 0.58) + 0.22 * np.cos(6 * lat) ** 2 - 0.06; return np.clip((cover - 0.02) / 0.62, 0, 1) ** 1.25
def planet():
    with ThreadPoolExecutor(8) as threads: cloud = np.vstack(list(threads.map(weather, np.array_split(np.arange(HEIGHT), 64))))
    day = linear(np.asarray(source("day07.jpg").convert("RGB").resize((WIDTH, HEIGHT), Image.Resampling.LANCZOS), np.float32) / 255)
    day = day * 1.25 + np.array([0.004, 0.009, 0.018], np.float32)
    day = day * (1 - 0.94 * cloud[..., None]) + 0.82 * cloud[..., None]
    Image.fromarray(np.round(encoded(day) * 255).astype(np.uint8)).save(DATA + "/textures/planet_day.jpg", quality=88)
    night = np.asarray(source("night_gray.jpg").convert("L").resize((WIDTH, HEIGHT), Image.Resampling.LANCZOS), np.float32) / 255
    night = np.clip((night - 0.27) / 0.73, 0, 1) ** 1.5 * (1 - 0.75 * cloud)                    # the lights without the moonlit land
    Image.fromarray(np.round(encoded(night[..., None] * np.array([1.0, 0.62, 0.27], np.float32)) * 255).astype(np.uint8)).save(DATA + "/textures/planet_night.jpg", quality=88)

def stars():
    r = np.random.default_rng(4); w, h = 4096, 2048; image = np.zeros((h, w, 3), np.float32); n = 5200
    y = np.arcsin(r.uniform(-1, 1, n)); x = r.uniform(0, w, n).astype(int); y = ((0.5 - y / math.pi) * h).astype(int).clip(0, h - 1)
    bright = 0.02 + 0.98 * r.random(n) ** 14; warm = r.random(n)[:, None]
    image[y, x] = bright[:, None] * (np.array([1.0, 0.8, 0.6]) * warm + np.array([0.7, 0.84, 1.0]) * (1 - warm))
    Image.fromarray(np.round(encoded(image) * 255).astype(np.uint8)).save(DATA + "/textures/star_map.png", optimize=True)

def cells():
    """a string of cells with cut corners: blue silicon in a silver grid"""
    n = 256; image = Image.new("RGB", (n, n), (150, 120, 74)); d = ImageDraw.Draw(image); k = 4; s = n // k; r = np.random.default_rng(2)
    for i in range(k):
        for j in range(k):
            t = int(r.integers(-6, 7)); a, b = i * s + 3, j * s + 3; e = s - 6; c = 9
            d.polygon([(a + c, b), (a + e - c, b), (a + e, b + c), (a + e, b + e - c), (a + e - c, b + e), (a + c, b + e), (a, b + e - c), (a, b + c)], fill=(14 + t, 24 + t, 66 + 2 * t))
            for q in (e // 3, 2 * e // 3): d.line([(a + q, b), (a + q, b + e)], fill=(105, 112, 132))
    image.save(DATA + "/textures/station_cells.png", optimize=True)

def font(size): return ImageFont.load_default(size)
def labels():
    """4 x 4 prints of 3.5 : 1 each, dark on the panels' white"""
    cw, ch = 256, 72; image = Image.new("RGB", (4 * cw, 4 * ch), (206, 207, 207)); d = ImageDraw.Draw(image); ink = (28, 30, 34)
    texts = ["A-07", "LAB  >", "PWR 28V", "CO2  /  O2", "< NODE 2", "B-01", "FIRE PORT", "NO STEP"]
    for i in range(16):
        x, y = i % 4 * cw, i // 4 * ch
        if i < 8:
            d.rectangle([x + 6, y + 6, x + 20, y + ch - 7], fill=(196, 72, 24) if i in (2, 6) else (24, 70, 150)); d.text((x + 32, y + ch / 2), texts[i], fill=ink, font=font(40 if len(texts[i]) < 8 else 32), anchor="lm")
        else:
            for k in range(-4, 14): d.polygon([(x + k * 24, y + ch), (x + k * 24 + 12, y + ch), (x + k * 24 + 12 + ch, y), (x + k * 24 + ch, y)], fill=(214, 150, 20) if i % 2 else (190, 30, 24))
            for part in ((x - 400, y, x - 1, y + ch), (x + cw, y, x + cw + 400, y + ch)): pass
    image.save(DATA + "/textures/station_labels.png", optimize=True)

def screen():
    """the station's state: its plan with a module in alarm, curves, a warning"""
    w, h = 640, 400; image = Image.new("RGB", (w, h), (3, 7, 12)); d = ImageDraw.Draw(image); cyan, dim, red = (96, 200, 230), (24, 66, 84), (255, 58, 36)
    d.rectangle([0, 0, w, 40], fill=(10, 30, 42)); d.text((14, 20), "ENVIRONMENT  /  NODE 2", fill=cyan, font=font(20), anchor="lm"); d.text((w - 14, 20), "04:17:52", fill=cyan, font=font(20), anchor="rm")
    for x in range(20, w - 230, 26): d.line([(x, 60), (x, 236)], fill=(8, 24, 32))
    for y in range(60, 240, 22): d.line([(20, y), (w - 240, y)], fill=(8, 24, 32))
    modules = [((40, 120, 130, 170), 0), ((136, 128, 176, 162), 0), ((182, 118, 282, 172), 0), ((288, 128, 324, 162), 0), ((330, 112, 384, 178), 1), ((206, 70, 256, 112), 0), ((206, 178, 256, 226), 0)]
    for box, alarm in modules: d.rounded_rectangle(box, 10, outline=red if alarm else cyan, width=3, fill=(70, 10, 6) if alarm else (8, 30, 40))
    for x in (60, 96): d.rectangle([x, 66, x + 16, 116], outline=dim, width=2); d.rectangle([x, 174, x + 16, 224], outline=dim, width=2)
    d.rounded_rectangle([w - 218, 60, w - 16, 236], 8, fill=(92, 10, 6), outline=red, width=3); d.text((w - 117, 98), "WARNING", fill=(255, 214, 200), font=font(32), anchor="mm")
    d.text((w - 117, 144), "PRESSURE", fill=(255, 170, 150), font=font(24), anchor="mm"); d.text((w - 117, 192), "83.1 kPa", fill=(255, 214, 200), font=font(34), anchor="mm")
    r = np.random.default_rng(9)
    for k, (color, base, end) in enumerate(((cyan, 285, 285), ((240, 190, 70), 320, 318), (red, 300, 376))):
        points = [(20 + i * 5, base + (end - base) * max(0, (i - 60) / 60) ** 2 + 5 * math.sin(i * 0.35 + 2 * k) + r.normal(0, 1.2)) for i in range(121)]; d.line(points, fill=color, width=3)
    d.line([(20, 256), (20, 386), (w - 16, 386)], fill=dim, width=2); image.save(DATA + "/textures/station_screen.png", optimize=True)
planet(); stars(); cells(); labels(); screen()
