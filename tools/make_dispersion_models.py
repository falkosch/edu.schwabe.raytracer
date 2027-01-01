# Writes what the Dispersion and Thin Films scenes need: the thickness of the films as images (data/textures:
# soap_film.png, a bubble's skin that drains from its top, and oil_film.png, a patch of oil that thins out to its edge)
# and the cut stones as flat facets (data/meshes: diamond.obj, a round brilliant, and crystal.obj, a six-sided column
# with a point). No libraries.
#
#   python tools/make_dispersion_models.py data
import math, random, struct, sys, zlib

def noise(seed, period):
    """smooth value noise in two dimensions, the first periodic"""
    r = random.Random(seed); table = {}
    def at(i, j):
        key = (i % period, j)
        if key not in table: table[key] = r.random() * 2 - 1
        return table[key]
    # filled in one order, whatever is asked first
    for j in range(-2, period + 3):
        for i in range(period): at(i, j)
    def value(x, y):
        x *= period; y *= period; i, j = math.floor(x), math.floor(y); u, v = x - i, y - j
        u, v = u * u * (3 - 2 * u), v * v * (3 - 2 * v)
        return (at(i, j) * (1 - u) + at(i + 1, j) * u) * (1 - v) + (at(i, j + 1) * (1 - u) + at(i + 1, j + 1) * u) * v
    return value

def fractal(seed, period, octaves):
    layers = [noise(seed + k, period << k) for k in range(octaves)]
    return lambda x, y: sum(layer(x, y) / (1 << k) for k, layer in enumerate(layers))

def png(path, width, height, value):
    """a grey image of the values from 0 to 1, u to the right and v up from 0 to 1"""
    rows = b"".join(
        b"\0" + bytes(round(255 * min(1, max(0, value((x + 0.5) / width, 1 - (y + 0.5) / height)))) for x in range(width))
        for y in range(height))
    chunk = lambda name, data: struct.pack(">I", len(data)) + name + data + struct.pack(">I", zlib.crc32(name + data))
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 0, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))

def soap_film():
    """thin at the top, thick at the bottom, its bands drawn into swirls that go around the bubble"""
    bend, swirl = fractal(3, 3, 3), fractal(11, 4, 4)
    def value(u, v):
        x = u + 0.10 * bend(u, v)
        lift = 0.13 * swirl(x, v + 0.12 * bend(u, v + 0.4)) * math.sin(math.pi * v) ** 0.5
        depth = min(1, max(0, 1 - v + lift))
        return 0.09 + 0.91 * depth ** 1.15
    return value

def oil_film():
    """a patch with a ragged edge, thickest a little off its middle, drawn into streaks"""
    edge, streak = fractal(21, 3, 4), fractal(33, 3, 4)
    def value(u, v):
        x, y = 2 * u - 1, 2 * v - 1
        x, y = x + 0.22 * streak(u, v), y + 0.22 * streak(u + 0.37, v + 0.11)
        r = math.hypot(x / 0.92, y / 0.82) + 0.16 * edge(u, v)
        return max(0, 1 - r * r) ** 0.8 * (1 + 0.16 * edge(v, u))
    return value

def polyhedron(planes, size=4.0):
    """the faces (counterclockwise seen from outside) of the part of space behind all planes (normal, distance)"""
    s = size
    faces = [[(x, -s, -s), (x, s, -s), (x, s, s), (x, -s, s)][::1 if x > 0 else -1] for x in (-s, s)]
    faces += [[(z, x, y) for x, y, z in face] for face in faces[:2]] + [[(y, z, x) for x, y, z in face] for face in faces[:2]]
    for (nx, ny, nz), d in planes:
        side = lambda p: p[0] * nx + p[1] * ny + p[2] * nz - d
        cut, kept = [], []
        for face in faces:
            out = []
            for a, b in zip(face, face[1:] + face[:1]):
                sa, sb = side(a), side(b)
                if sa <= 1e-9: out.append(a)
                if (sa < -1e-9 and sb > 1e-9) or (sa > 1e-9 and sb < -1e-9):
                    p = tuple(i + (j - i) * sa / (sa - sb) for i, j in zip(a, b)); out.append(p)
            out = [p for p, q in zip(out, out[1:] + out[:1]) if math.dist(p, q) > 1e-7]
            if len(out) > 2:
                kept.append(out); cut += [p for p in out if abs(side(p)) < 1e-7]
        # the new face: the cut's points around its middle
        points = []
        for p in cut:
            if all(math.dist(p, q) > 1e-6 for q in points): points.append(p)
        faces = kept
        if len(points) > 2 and not any(all(abs(side(p)) < 1e-7 for p in face) for face in kept):
            m = [sum(c) / len(points) for c in zip(*points)]; n = (nx, ny, nz)
            u = [a - b for a, b in zip(points[0], m)]; l = math.hypot(*u); u = [c / l for c in u]
            w = [n[1] * u[2] - n[2] * u[1], n[2] * u[0] - n[0] * u[2], n[0] * u[1] - n[1] * u[0]]
            angle = lambda p: math.atan2(sum((a - b) * c for a, b, c in zip(p, m, w)), sum((a - b) * c for a, b, c in zip(p, m, u)))
            faces.append(sorted(points, key=angle))
    return faces

def obj(path, comment, faces):
    # no smoothing group: every facet keeps its flat normal
    points, index = [], {}
    lines = []
    for face in faces:
        ids = []
        for p in face:
            key = tuple(round(c, 5) + 0.0 for c in p)
            if key not in index: index[key] = len(points) + 1; points.append(key)
            ids.append(index[key])
        lines.append("f " + " ".join(map(str, ids)))
    with open(path, "w", newline="\n") as f:
        f.write(f"# {comment}\n" + "".join("v %g %g %g\n" % p for p in points) + "\n".join(lines) + "\n")
    print(path, len(points), "vertices", len(faces), "faces")

def tilted(angle, turn, through):
    """a plane whose normal leans by the angle from the axis (y) towards the turn, through a point (radius, height)"""
    a, t = math.radians(angle), math.radians(turn); r, y = through
    return (math.sin(a) * math.sin(t), math.cos(a), math.sin(a) * math.cos(t)), r * math.sin(abs(a)) + y * math.cos(a)

def diamond():
    """a round brilliant of radius 1: table, 8 stars, 8 bezels, 16 upper and 16 lower halves, 8 pavilion mains, a girdle"""
    crown, pavilion, table = 34.5, 40.8, 0.56
    girdle = 0.02
    top = girdle + (1 - table) * math.tan(math.radians(crown))
    planes = [((0, 1, 0), top)]
    planes += [((math.sin(math.radians(k * 11.25)), 0, math.cos(math.radians(k * 11.25))), 1) for k in range(32)]
    for k in range(8):
        planes += [tilted(crown, 45 * k, (1, girdle)), tilted(180 - pavilion, 45 * k, (1, -girdle))]
        # the stars meet the table's edges, between two bezels
        planes.append(tilted(20.5, 45 * k + 22.5, (table * math.cos(math.radians(22.5)), top)))
        for side in (-11.25, 11.25):
            planes += [tilted(crown + 6.2, 45 * k + side, (1, girdle)), tilted(180 - pavilion - 1.6, 45 * k + side, (1, -girdle))]
    return polyhedron(planes)

def crystal():
    """a six-sided column of radius 0.32 and height 2 with a point, a little uneven as grown"""
    r = random.Random(5); planes = [((0, -1, 0), 1)]
    for k in range(6):
        t = math.radians(60 * k); planes.append(((math.sin(t), 0, math.cos(t)), 0.28 * r.uniform(0.9, 1.1)))
        planes.append(tilted(52 + r.uniform(-3, 3), 60 * k, (0, 1 - r.uniform(0, 0.12))))
    return polyhedron(planes)

if __name__ == "__main__":
    data = sys.argv[1]
    png(data + "/textures/soap_film.png", 512, 256, soap_film())
    png(data + "/textures/oil_film.png", 384, 384, oil_film())
    obj(data + "/meshes/diamond.obj", "A round brilliant of radius 1, by tools/make_dispersion_models.py", diamond())
    obj(data + "/meshes/crystal.obj", "A six-sided column with a point, by tools/make_dispersion_models.py", crystal())
