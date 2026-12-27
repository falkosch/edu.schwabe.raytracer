# Writes the Space Station scene's models (data/meshes/station_*.obj with station.mtl): the corridor's panels and frames,
# its window, the hatch, the handrails, the cables and tools, and the wing outside with its solar arrays. Needs numpy.
#
#   python tools/make_station_models.py data
#
# Metres, y up. The corridor is an octagon that runs along -z from the origin (leg A) and, after a bellows, on by TURN
# degrees to the right (leg B); make_station_scene.py takes the measures from here.
import math, random, sys
import numpy as np

W, H, C = 1.2, 2.4, 0.5                     # the section: half its width, its height, its cut corners
TURN = 28                                   # degrees between the legs
A_BAYS = [(-1.7, 0.0), (0.0, 1.9), (1.9, 3.4), (3.4, 4.9)]
B_BAYS = [(0.0, 1.4), (1.4, 2.8), (2.8, 4.2)]
SECTION = [(-W + C, 0), (W - C, 0), (W, C), (W, H - C), (W - C, H), (-W + C, H), (-W, H - C), (-W, C)]
FLOOR, LOW_RIGHT, RIGHT, HIGH_RIGHT, CEILING, HIGH_LEFT, LEFT, LOW_LEFT = range(8)
WINDOW = (0.95, 1.2, 1.68, 1.24, 0.34)        # its middle (along leg A, up), its size (along, up), the corners' radius
HATCH_Y, HATCH_R = 1.17, 0.74

def unit(v): v = np.asarray(v, float); return v / np.linalg.norm(v)
def matrix(x, y, z, o):
    m = np.eye(4); m[:3, 0], m[:3, 1], m[:3, 2], m[:3, 3] = x, y, z, o; return m
def moved(x, y, z): m = np.eye(4); m[:3, 3] = (x, y, z); return m
def turned(axis, degrees):
    x, y, z = unit(axis); a = math.radians(degrees); c, s = math.cos(a), math.sin(a); k = 1 - c
    m = np.eye(4); m[:3, :3] = [[c + x * x * k, x * y * k - z * s, x * z * k + y * s], [y * x * k + z * s, c + y * y * k, y * z * k - x * s],
                                [z * x * k - y * s, z * y * k + x * s, c + z * z * k]]; return m

# --- the legs' frames: x to the right, y up, z back to the camera (so a place along the leg is -z)
LEG_A = np.eye(4)
_t = math.radians(TURN); _right = np.array([math.cos(_t), 0, math.sin(_t)]); _back = np.array([-math.sin(_t), 0, math.cos(_t)])
_pivot = np.array([W + 0.12, 0, -A_BAYS[-1][1] - 0.05])
LEG_B = matrix(_right, (0, 1, 0), _back, _pivot - (W + 0.12) * _right - 0.05 * _back)
def on_strip(leg, strip):
    """the frame of one of the section's sides: x along the side, y along the corridor, z into it"""
    (xa, ya), (xb, yb) = SECTION[strip], SECTION[(strip + 1) % 8]; t = unit((xb - xa, yb - ya, 0))
    return leg @ matrix(t, (0, 0, -1), (-t[1], t[0], 0), (xa, ya, 0))
def length_of(strip):
    (xa, ya), (xb, yb) = SECTION[strip], SECTION[(strip + 1) % 8]; return math.hypot(xb - xa, yb - ya)

class Model:
    """facets with a material each, written with normals smoothed by the areas where they turn by less than 50 degrees"""
    def __init__(self): self.points = []; self.uvs = []; self.faces = []; self.materials = []
    def add(self, points, faces, material, frame=None, uvs=None):
        points = np.asarray(points, float)
        if uvs is None: uvs = np.full((len(points), 2), np.nan)
        flip = False
        if frame is not None: points = points @ frame[:3, :3].T + frame[:3, 3]; flip = np.linalg.det(frame[:3, :3]) < 0
        base = len(self.points); self.points.extend(points); self.uvs.extend(uvs)
        for f in faces:
            f = [base + i for i in (reversed(f) if flip else f)]
            for k in range(1, len(f) - 1): self.faces.append((f[0], f[k], f[k + 1])); self.materials.append(material)
    def box(self, lo, hi, r, material, frame=None, detail=1):
        lo, hi = np.minimum(lo, hi).astype(float), np.maximum(lo, hi).astype(float); c, h = (lo + hi) / 2, (hi - lo) / 2; r = min(r, *(h * 0.999))
        steps = [r * k / detail for k in range(detail + 1)]
        points, faces, seen = [], [], {}
        def point(q):
            q = np.array(q); inner = np.clip(q, -(h - r), h - r); out = q - inner; l = np.linalg.norm(out)
            p = tuple(np.round(c + inner + (out * r / l if l else 0), 6))
            if p not in seen: seen[p] = len(points); points.append(p)
            return seen[p]
        for axis in range(3):
            a, b = (axis + 1) % 3, (axis + 2) % 3
            lines = [[-h[i] + s for s in steps] + [h[i] - s for s in reversed(steps)] for i in (a, b)]
            for sign in (-1, 1):
                grid = []
                for u in lines[0]:
                    row = []
                    for v in lines[1]:
                        q = [0, 0, 0]; q[axis] = sign * h[axis]; q[a] = u; q[b] = v; row.append(point(q))
                    grid.append(row)
                for i in range(len(grid) - 1):
                    for j in range(len(grid[0]) - 1):
                        f = [grid[i][j], grid[i + 1][j], grid[i + 1][j + 1], grid[i][j + 1]]; faces.append(f if sign > 0 else f[::-1])
        self.add(points, faces, material, frame)
    def loft(self, rings, material, frame=None, closed=True, caps=False):
        """facets between outlines of as many points each: seen from inside where they turn counterclockwise and run away from the eye"""
        n = len(rings[0]); points = [p for ring in rings for p in ring]; faces = []
        for k in range(len(rings) - 1):
            for i in range(n if closed else n - 1):
                j = (i + 1) % n; faces.append([k * n + i, k * n + j, (k + 1) * n + j, (k + 1) * n + i])
        self.add(points, faces, material, frame)
        if caps:
            self.add(rings[0], [list(range(n))[::-1]], material, frame); self.add(rings[-1], [list(range(n))], material, frame)
    def lathe(self, profile, material, frame=None, steps=32):
        """(radius, height) from the bottom up around z"""
        rings = [[(r * math.cos(2 * math.pi * i / steps), r * math.sin(2 * math.pi * i / steps), z) for i in range(steps)] for r, z in profile]
        self.loft(rings, material, frame)
    def rod(self, a, b, r, material, frame=None, steps=12, bevel=0.0):
        a, b = np.asarray(a, float), np.asarray(b, float); d = b - a; l = np.linalg.norm(d); z = d / l
        x = unit(np.cross(z, (0, 1, 0) if abs(z[1]) < 0.9 else (1, 0, 0))); m = matrix(x, np.cross(z, x), z, a)
        self.lathe([(1e-5, 0), (r - bevel, 0), (r, bevel), (r, l - bevel), (r - bevel, l), (1e-5, l)] if bevel else [(1e-5, 0), (r, 0), (r, l), (1e-5, l)],
                   material, m if frame is None else frame @ m, steps)
    def tube(self, points, r, material, frame=None, steps=10, fine=6):
        """a tube along a smooth curve through the points"""
        p = np.asarray(points, float); p = np.vstack([2 * p[0] - p[1], p, 2 * p[-1] - p[-2]]); line = []
        for i in range(1, len(p) - 2):
            for k in range(fine):
                t = k / fine; a, b, c, d = p[i - 1], p[i], p[i + 1], p[i + 2]
                line.append(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
        line.append(p[-2]); line = np.array(line); way = unit(line[1] - line[0]); x = unit(np.cross(way, (0.3, 1, 0.2))); rings = []
        for i, q in enumerate(line):
            way = unit(line[min(i + 1, len(line) - 1)] - line[max(i - 1, 0)]); x = unit(x - way * np.dot(x, way)); y = np.cross(way, x)
            rings.append([q + r * (math.cos(2 * math.pi * k / steps) * x + math.sin(2 * math.pi * k / steps) * y) for k in range(steps)])
        self.loft(rings, material, frame, caps=True)
    def quad(self, corners, material, frame=None, uv=(0, 0, 1, 1)):
        self.add(corners, [[0, 1, 2, 3]], material, frame, [(uv[0], uv[1]), (uv[2], uv[1]), (uv[2], uv[3]), (uv[0], uv[3])])
    def write(self, data, name, about):
        p = np.round(np.array(self.points), 5); f = np.array(self.faces); uv = np.array(self.uvs)
        cross = np.cross(p[f[:, 1]] - p[f[:, 0]], p[f[:, 2]] - p[f[:, 0]]); area = np.linalg.norm(cross, axis=1); keep = area > 1e-12
        f, cross, area = f[keep], cross[keep], area[keep]; materials = [m for m, k in zip(self.materials, keep) if k]; flat = cross / area[:, None]
        unique, at = np.unique(p, axis=0, return_inverse=True); at = at.reshape(-1); around = [[] for _ in unique]
        for i, corners in enumerate(f):
            for c in corners: around[at[c]].append(i)
        around = [np.array(sorted(set(a))) for a in around]; limit = math.cos(math.radians(50))
        normals, normal_index, uv_lines, uv_index = [], {}, [], {}
        groups = {}
        for i, corners in enumerate(f):
            text = []
            for c in corners:
                near = around[at[c]]; near = near[flat[near] @ flat[i] > limit]; n = tuple(np.round(unit(cross[near].sum(axis=0)), 3) + 0.0)
                if n not in normal_index: normal_index[n] = len(normals) + 1; normals.append(n)
                if np.isnan(uv[c, 0]): text.append(f"{at[c] + 1}//{normal_index[n]}")
                else:
                    t = tuple(np.round(uv[c], 4))
                    if t not in uv_index: uv_index[t] = len(uv_lines) + 1; uv_lines.append(t)
                    text.append(f"{at[c] + 1}/{uv_index[t]}/{normal_index[n]}")
            groups.setdefault(materials[i], []).append("f " + " ".join(text))
        num = lambda v: f"{v:.5f}".rstrip("0").rstrip(".") if abs(v) >= 5e-6 else "0"
        lines = [f"# {about}. Written by tools/make_station_models.py", "", "mtllib station.mtl", ""]
        lines += ["v " + " ".join(map(num, v)) for v in unique] + ["vt " + " ".join(map(num, t)) for t in uv_lines] + ["vn " + " ".join(map(num, n)) for n in normals]
        for material, faces in groups.items(): lines += ["usemtl " + material] + faces
        open(f"{data}/meshes/{name}.obj", "w", newline="\n").write("\n".join(lines) + "\n")
        print(f"{name:20s} {len(f):7d} facets, {', '.join(groups)}")

def rounded_outline(width, height, radius, steps=8):
    """counterclockwise around the origin"""
    points = []
    for k, (sx, sy) in enumerate(((1, 1), (-1, 1), (-1, -1), (1, -1))):
        for i in range(steps + 1):
            a = math.pi / 2 * (k + i / steps); points.append((sx * (width / 2 - radius) + radius * math.cos(a), sy * (height / 2 - radius) + radius * math.sin(a)))
    return points
def to_rectangle(outline, width, height):
    """the outline's points moved outwards onto a rectangle, its corners among them"""
    out = []
    for x, y in outline:
        s = min(width / 2 / abs(x) if x else 1e9, height / 2 / abs(y) if y else 1e9); out.append([x * s, y * s])
    for sx, sy in ((1, 1), (-1, 1), (-1, -1), (1, -1)):
        i = min(range(len(out)), key=lambda k: math.hypot(out[k][0] - sx * width / 2, out[k][1] - sy * height / 2)); out[i] = [sx * width / 2, sy * height / 2]
    return out

# --- panels
GAP = 0.011
random.seed(5)
def screw(m, x, y, z, frame, r=0.0085):
    m.lathe([(r, z - 0.002), (r, z + 0.0012), (r * 0.82, z + 0.002), (r * 0.3, z + 0.002), (r * 0.28, z + 0.0006), (1e-5, z + 0.0006)], "screw", frame @ moved(x, y, 0), 10)
def panel(m, leg, strip, v0, v1, u0, u1, material="panel", screws=True, style="plain", thick=0.03):
    frame = on_strip(leg, strip); lo, hi = (v0 + GAP, u0 + GAP, -thick), (v1 - GAP, u1 - GAP, 0)
    m.box(lo, hi, 0.007, material, frame, 2)
    w, l = hi[0] - lo[0], hi[1] - lo[1]
    if screws:
        for x in (lo[0] + 0.035, hi[0] - 0.035):
            for y in (lo[1] + 0.035, hi[1] - 0.035): screw(m, x, y, 0, frame)
    cx, cy = (lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2
    if style == "raised":                      # a second plate on it, for the light to catch
        m.box((lo[0] + 0.09, lo[1] + 0.09, -0.01), (hi[0] - 0.09, hi[1] - 0.09, 0.012), 0.008, material, frame, 2)
    if style == "vent":                        # a dark opening with slats across
        n = 7; a, b = (cx - 0.19, cy - 0.3), (cx + 0.19, cy + 0.3)
        a = (max(a[0], lo[0] + 0.08), max(a[1], lo[1] + 0.08)); b = (min(b[0], hi[0] - 0.08), min(b[1], hi[1] - 0.08))
        m.box((a[0], a[1], -0.01), (b[0], b[1], 0.003), 0.002, "dark", frame)
        for k in range(n):
            y = a[1] + (b[1] - a[1]) * (k + 0.5) / n
            m.box((a[0] + 0.012, -0.004, -0.016), (b[0] - 0.012, 0.004, 0.016), 0.003, "frame", frame @ moved(0, y, 0.008) @ turned((1, 0, 0), 38))
    if style == "handle":                      # a flush pull: a dark trough with a bar
        m.box((cx - 0.075, cy - 0.03, -0.01), (cx + 0.075, cy + 0.03, 0.0015), 0.0014, "dark", frame)
        m.box((cx - 0.06, cy - 0.009, 0.002), (cx + 0.06, cy + 0.009, 0.014), 0.005, "alu", frame)
def label(m, leg, strip, v, u, w, l, cell, z=0.0012):
    """a print on a panel: a cell of the atlas (4 x 4, from the top left), upright on the walls"""
    x, y = cell % 4, cell // 4; uv = (x / 4, 1 - (y + 1) / 4, (x + 1) / 4, 1 - y / 4); f = on_strip(leg, strip)
    c = [(v - w / 2, u - l / 2, z), (v + w / 2, u - l / 2, z), (v + w / 2, u + l / 2, z), (v - w / 2, u + l / 2, z)]     # x along the side, y along the corridor
    if strip in (LEFT, HIGH_LEFT): c = [c[2], c[3], c[0], c[1]]; c = [c[3], c[0], c[1], c[2]]; c = [c[1], c[2], c[3], c[0]]
    if strip == LEFT: order = [(v + w / 2, u - l / 2), (v + w / 2, u + l / 2), (v - w / 2, u + l / 2), (v - w / 2, u - l / 2)]
    elif strip == RIGHT: order = [(v - w / 2, u + l / 2), (v - w / 2, u - l / 2), (v + w / 2, u - l / 2), (v + w / 2, u + l / 2)]
    else: order = [(v - w / 2, u - l / 2), (v + w / 2, u - l / 2), (v + w / 2, u + l / 2), (v - w / 2, u + l / 2)]
    corners = [(a, b, z) for a, b in order]; e1, e2 = np.subtract(corners[1], corners[0]), np.subtract(corners[2], corners[1])
    faces = [[0, 1, 2, 3]] if np.cross(e1, e2)[2] > 0 else [[3, 2, 1, 0]]
    m.add(corners, faces, "labels", f, [(uv[0], uv[1]), (uv[2], uv[1]), (uv[2], uv[3]), (uv[0], uv[3])])

OPENING = (0.0, 0.7, 2.62, 3.36)            # the open panel on leg A's left wall: from its top down, along the leg
LAMPS = []                                  # the lamps' places: (leg, side, from, to)
def corridor(m):
    def backing(leg, strip, v0, v1, u0, u1): m.quad([(v0, u0, -0.05), (v1, u0, -0.05), (v1, u1, -0.05), (v0, u1, -0.05)], "dark", on_strip(leg, strip))
    for leg, bays, name in ((LEG_A, A_BAYS, "A"), (LEG_B, B_BAYS, "B")):
        for b, (u0, u1) in enumerate(bays):
            inner0, inner1 = u0 + 0.045, u1 - 0.045; middle = (u0 + u1) / 2
            for strip in range(8):
                l = length_of(strip); window = name == "A" and b == 1 and strip == LEFT; opening = name == "A" and b == 2 and strip == LEFT
                if window: continue
                if opening:
                    v0, v1, o0, o1 = OPENING
                    backing(leg, strip, -0.02, l + 0.02, u0, o0); backing(leg, strip, v1, l + 0.02, o0, u1); backing(leg, strip, -0.02, v1, o1, u1)
                    panel(m, leg, strip, 0, v1, inner0, o0, style="raised"); panel(m, leg, strip, v1, l, inner0, inner1, style="handle"); continue
                backing(leg, strip, -0.03, l + 0.03, u0, u1)
                if strip == FLOOR:
                    for k in range(2): panel(m, leg, strip, k * l / 2, (k + 1) * l / 2, inner0, inner1, "floor")
                elif strip == CEILING:
                    for k in range(2): panel(m, leg, strip, k * l / 2, (k + 1) * l / 2, inner0, inner1, style=("vent" if (b + k) % 3 == 1 else "raised" if (b + k) % 3 == 2 else "plain"))
                elif strip in (HIGH_LEFT, HIGH_RIGHT):
                    lamp = 0.36; panel(m, leg, strip, 0, l, inner0, middle - lamp, "lacquer"); panel(m, leg, strip, 0, l, middle + lamp, inner1, "lacquer")
                    f = on_strip(leg, strip); a, z = (0.17, middle - lamp + 0.01), (l - 0.17, middle + lamp - 0.01)
                    # the lamp's tray: a white trough between two plates
                    m.box((0.011, a[1], -0.03), (a[0], z[1], 0), 0.006, "lacquer", f); m.box((z[0], a[1], -0.03), (l - 0.011, z[1], 0), 0.006, "lacquer", f)
                    m.quad([(a[0], a[1], -0.046), (z[0], a[1], -0.046), (z[0], z[1], -0.046), (a[0], z[1], -0.046)], "tray", f)
                    for y in (a[1] + 0.025, z[1] - 0.025): m.box((l / 2 - 0.05, y - 0.025, -0.045), (l / 2 + 0.05, y + 0.025, 0.03), 0.008, "frame", f)
                    LAMPS.append((name, "left" if strip == HIGH_LEFT else "right", a[1] + 0.05, z[1] - 0.05))
                elif strip in (LEFT, RIGHT):
                    kinds = ("handle", "plain", "raised", "vent"); k = b * 2 + (strip == RIGHT) + (name == "B") * 3
                    half = (u1 - u0) > 1.45
                    for i, (a, z) in enumerate(((inner0, middle), (middle, inner1)) if half else ((inner0, inner1),)):
                        panel(m, leg, strip, 0, l / 2, a, z, style=kinds[(k + i) % 4]); panel(m, leg, strip, l / 2, l, a, z, style=kinds[(k + i * 2 + 1) % 3])
                else: panel(m, leg, strip, 0, l, inner0, inner1, style="vent" if (b + (strip == LOW_RIGHT)) % 2 else "plain")
        # the frames around the section between the bays, and pipes along the walls' lower edges
        for u in [bays[0][0]] + [b[1] for b in bays]:
            def ring(inset, at):
                out = []
                for i in range(8):
                    (xa, ya), (xb, yb), (xc, yc) = SECTION[i - 1], SECTION[i], SECTION[(i + 1) % 8]
                    n1, n2 = unit((-(yb - ya), xb - xa)), unit((-(yc - yb), xc - xb)); s = unit(n1 + n2); k = inset / np.dot(s, n1); out.append((xb + s[0] * k, yb + s[1] * k, -at))
                return out
            w = 0.04; r = 0.012
            m.loft([ring(-0.05, u - w), ring(0.028 - r, u - w), ring(0.028, u - w + r), ring(0.028, u + w - r), ring(0.028 - r, u + w), ring(-0.05, u + w)], "frame", leg)
        for strip, at, r in ((LOW_LEFT, 0.03, 0.013), (LOW_RIGHT, 0.677, 0.013), (HIGH_LEFT, 0.03, 0.009), (HIGH_LEFT, 0.055, 0.006), (HIGH_RIGHT, 0.677, 0.009)):
            f = on_strip(leg, strip); m.rod((at, bays[0][0], 0.018 + r), (at, bays[-1][1], 0.018 + r), r, "pipe", f, 10)
    # behind the camera
    m.add([(x, y, -A_BAYS[0][0]) for x, y in SECTION], [list(range(8))[::-1]], "dark", LEG_A)
    # the open panel's cavity, with boards inside, and its door, turned out on its far edge
    f = on_strip(LEG_A, LEFT); v0, v1, u0, u1 = OPENING; depth = -0.3
    corners = lambda z: [(v0, u0, z), (v1, u0, z), (v1, u1, z), (v0, u1, z)]
    m.quad(corners(depth), "dark", f); a, b = corners(depth), corners(-0.03)
    for i in range(4): j = (i + 1) % 4; m.quad([b[i], b[j], a[j], a[i]], "dark", f)
    for k in range(3):
        v = 0.1 + 0.2 * k; m.box((v, u0 + 0.06, depth + 0.02), (v + 0.13, u1 - 0.06, depth + 0.1), 0.006, ("board", "alu", "frame")[k], f)
        for i in range(5): m.box((v + 0.02, u0 + 0.12 + i * 0.1, depth + 0.1), (v + 0.09, u0 + 0.18 + i * 0.1, depth + 0.125), 0.003, "rubber" if (i + k) % 2 else "alu", f)
    door = f @ moved(0, u1 - 0.012, 0) @ turned((1, 0, 0), -104) @ moved(0, -(u1 - 0.012), 0)
    m.box((v0 + GAP, u0 + GAP, -0.03), (v1 - GAP, u1 - GAP, 0), 0.007, "panel", door, 2)
    m.box((v0 + 0.07, u0 + 0.07, -0.042), (v1 - 0.07, u1 - 0.07, -0.028), 0.005, "alu", door, 1)
    for x in (v0 + 0.035, v1 - 0.035):
        for y in (u0 + 0.045, u1 - 0.045): screw(m, x, y, 0, door)
    for v in (0.12, 0.58): m.rod((v - 0.04, u1 - 0.006, 0.006), (v + 0.04, u1 - 0.006, 0.006), 0.009, "alu", f)
    # prints
    for leg, strip, v, u, w, l, cell in ((LEG_A, LEFT, 0.5, 2.2, 0.13, 0.45, 0), (LEG_A, LEFT, 0.85, 2.28, 0.09, 0.32, 2), (LEG_A, LEFT, 0.2, 3.75, 0.13, 0.45, 1), (LEG_A, RIGHT, 0.95, 2.3, 0.12, 0.42, 3), (LEG_A, RIGHT, 0.95, 3.9, 0.12, 0.42, 6),
                                         (LEG_B, LEFT, 0.35, 0.65, 0.17, 0.6, 5), (LEG_B, LEFT, 0.35, 2.0, 0.17, 0.6, 1), (LEG_A, LOW_LEFT, 0.36, 2.65, 0.1, 0.35, 7), (LEG_A, FLOOR, 0.35, 0.95, 0.1, 0.36, 7)):
        label(m, leg, strip, v, u, w, l, cell)
    # the bellows between the legs: folds of rubber
    a = [np.array((LEG_A @ np.array([x, y, -A_BAYS[-1][1] - 0.04, 1]))[:3]) for x, y in SECTION]
    b = [np.array((LEG_B @ np.array([x, y, 0.04, 1]))[:3]) for x, y in SECTION]
    fine = lambda ring: [ring[i] * (1 - t) + ring[(i + 1) % 8] * t for i in range(8) for t in (0, 0.08, 0.92)]
    a, b = fine(a), fine(b); middle = lambda q: np.array([sum(p[0] for p in q) / len(q), H / 2, sum(p[2] for p in q) / len(q)]); folds = 13; rings = []
    for k in range(folds * 4 + 1):
        t = k / (folds * 4); q = [p * (1 - t) + r * t for p, r in zip(a, b)]; c = middle(q); fold = 0.5 - 0.5 * math.cos(2 * math.pi * folds * t); depth = 0.012 + 0.055 * fold
        rings.append([p + unit((p - c) * (1, 1, 1)) * depth for p in q])
    m.loft(rings, "rubber")

def window(m):
    """seen along +x of its frame's z: the plate in the wall, the deep reveal, the metal ring with its bolts, the seal"""
    cu, cy, wide, high, radius = WINDOW; frame = matrix((0, 0, -1), (0, 1, 0), (1, 0, 0), (-W, cy, -cu)); u0, u1 = A_BAYS[1]     # x along the leg, y up, z into the corridor
    wall = (u1 - u0 - 0.07, H - 2 * C - 0.012)
    def ring(w, h, r, z): return [(x, y, z) for x, y in rounded_outline(w, h, r)]
    inner = rounded_outline(wide, high, radius); outer = [(x, y, 0) for x, y in to_rectangle(inner, *wall)]
    # the plate, its edge rolled into the reveal
    rings = [[(x, y, -0.05) for x, y, _ in outer], outer, ring(wide + 0.03, high + 0.03, radius + 0.015, 0), ring(wide + 0.009, high + 0.009, radius + 0.004, -0.004), ring(wide, high, radius, -0.015),
             ring(wide - 0.09, high - 0.09, radius - 0.03, -0.27)]
    m.loft(rings, "lacquer", frame @ np.diag([-1, 1, 1, 1.0]))
    flip = frame @ np.diag([-1, 1, 1, 1.0]); w, h, r = wide - 0.09, high - 0.09, radius - 0.03
    m.loft([ring(w, h, r, -0.262), ring(w - 0.004, h - 0.004, r, -0.256), ring(w - 0.08, h - 0.08, r - 0.032, -0.256), ring(w - 0.088, h - 0.088, r - 0.036, -0.262), ring(w - 0.088, h - 0.088, r - 0.036, -0.30)], "alu", flip)
    m.loft([ring(w - 0.086, h - 0.086, r - 0.036, -0.28), ring(w - 0.092, h - 0.092, r - 0.038, -0.272), ring(w - 0.11, h - 0.11, r - 0.046, -0.272), ring(w - 0.117, h - 0.117, r - 0.049, -0.28), ring(w - 0.117, h - 0.117, r - 0.049, -0.36)], "rubber", flip)
    # the outer frame, seen through the glass
    m.loft([ring(w - 0.105, h - 0.105, r - 0.045, -0.36), ring(w - 0.105, h - 0.105, r - 0.045, -0.43), ring(w + 0.2, h + 0.2, r + 0.05, -0.43)], "alu", flip)
    line = rounded_outline(w - 0.042, h - 0.042, r - 0.018, 24); total = 0; at = []; count = 44; points = line + line[:1]
    lengths = [math.dist(p, q) for p, q in zip(points, points[1:])]; step = sum(lengths) / count
    for p, q, l in zip(points, points[1:], lengths):
        while len(at) < count and total + l >= len(at) * step: t = (len(at) * step - total) / l if l else 0; at.append((p[0] + (q[0] - p[0]) * t, p[1] + (q[1] - p[1]) * t))
        total += l
    for x, y in at: screw(m, x, y, -0.256, frame, 0.0095)

def pane():
    m = Model(); _, _, wide, high, radius = WINDOW; o = rounded_outline(wide - 0.195, high - 0.195, radius - 0.075)
    m.loft([[(x, y, z) for x, y in o] for z in (-0.009, 0.009)], "glass", None, caps=True); return m

RAILS = [(LEG_A, LEFT, "u", 1.33, 0.35, 1.55), (LEG_A, LEFT, "v", 2.08, 0.75, 1.32), (LEG_A, LEFT, "v", 3.5, 0.12, 0.66), (LEG_A, LEFT, "v", 4.72, 0.2, 1.2), (LEG_A, RIGHT, "v", 1.62, 0.2, 1.2), (LEG_A, RIGHT, "v", 3.2, 0.2, 1.2),
         (LEG_A, RIGHT, "v", 4.7, 0.2, 1.2), (LEG_B, LEFT, "v", 1.25, 0.25, 1.15), (LEG_B, LEFT, "v", 2.62, 0.25, 1.15), (LEG_B, RIGHT, "v", 1.25, 0.25, 1.15), (LEG_A, CEILING, "v", 0.35, 0.2, 1.2), (LEG_A, CEILING, "v", 2.65, 0.2, 1.2),
         (LEG_A, CEILING, "v", 4.15, 0.2, 1.2), (LEG_B, CEILING, "v", 0.7, 0.2, 1.2), (LEG_B, CEILING, "v", 2.1, 0.2, 1.2), (LEG_A, FLOOR, "u", 0.16, 1.98, 3.32), (LEG_A, FLOOR, "u", 0.16, 3.48, 4.8)]
def rails(m):
    for leg, strip, way, at, a, b in RAILS:
        f = on_strip(leg, strip); p = (lambda t, z: (at, t, z)) if way == "u" else (lambda t, z: (t, at, z)); z = 0.075
        ends = np.array([p(a, z), p(b, z)]); x = unit(ends[1] - ends[0]); y = np.cross((0, 0, 1), x); g = f @ matrix(x, y, (0, 0, 1), ends[0]); l = b - a
        m.box((0, -0.017, -0.009), (l, 0.017, 0.009), 0.008, "rail", g, 2)
        for t in (0.03, l - 0.03):
            m.box((t - 0.026, -0.024, -0.016), (t + 0.026, 0.024, 0.014), 0.006, "alu", g); m.box((t - 0.012, -0.013, -z), (t + 0.012, 0.013, -0.012), 0.004, "alu", g); m.box((t - 0.03, -0.022, -z - 0.002), (t + 0.03, 0.022, -z + 0.006), 0.003, "alu", g)

def bulkhead(m):
    """leg B's end: the wall around the hatch, its ring, and the hatch's door, half open into the next module"""
    u = B_BAYS[-1][1]; f = LEG_B @ moved(0, HATCH_Y, -u); n = 64
    circle = lambda r, z: [(r * math.cos(2 * math.pi * i / n), r * math.sin(2 * math.pi * i / n), z) for i in range(n)]
    edge = []
    for i in range(n):
        a = 2 * math.pi * i / n; d = np.array([math.cos(a), math.sin(a)]); best = 1e9
        for k in range(8):
            p, q = np.array(SECTION[k]) - (0, HATCH_Y), np.array(SECTION[(k + 1) % 8]) - (0, HATCH_Y); e = q - p; det = d[0] * -e[1] + e[0] * d[1]
            if abs(det) > 1e-9:
                t = (p[0] * -e[1] + e[0] * p[1]) / det; s = (d[0] * p[1] - d[1] * p[0]) / det
                if t > 0 and -1e-6 <= s <= 1 + 1e-6: best = min(best, t)
        edge.append((d[0] * best, d[1] * best, 0.0))
    R = HATCH_R
    m.loft([edge, circle(R + 0.13, 0)], "panel", f)
    m.loft([circle(R + 0.13, 0), circle(R + 0.125, 0.035), circle(R + 0.115, 0.045), circle(R + 0.03, 0.045), circle(R + 0.02, 0.035), circle(R + 0.02, 0.01)], "alu", f)
    m.loft([circle(R + 0.022, 0.01), circle(R + 0.016, 0.022), circle(R + 0.002, 0.022), circle(R - 0.004, 0.01), circle(R - 0.004, -0.16)], "rubber", f)
    m.loft([circle(R - 0.004, -0.16), circle(R + 0.25, -0.16)], "frame", f)
    for i in range(24): a = 2 * math.pi * (i + 0.5) / 24; screw(m, (R + 0.075) * math.cos(a), (R + 0.075) * math.sin(a), 0.045, f, 0.013)
    # the door on its hinge at the left, turned away
    g = f @ moved(-R + 0.02, 0, -0.17) @ turned((0, 1, 0), 58) @ moved(R - 0.02, 0, 0); r = R - 0.03
    m.lathe([(1e-5, -0.075), (r - 0.05, -0.075), (r, -0.04), (r, -0.01), (r - 0.012, 0), (r - 0.05, 0), (r - 0.06, -0.012), (r - 0.11, -0.012), (0.3, 0.012), (0.17, 0.02), (0.16, 0.032), (0.1, 0.032), (0.09, 0.02), (1e-5, 0.02)], "hatch", g, 48)
    for i in range(8):
        h = g @ turned((0, 0, 1), 45 * i + 22.5); m.box((0.18, -0.014, -0.012), (r - 0.07, 0.014, 0.022), 0.006, "frame", h)
        m.box((r - 0.1, -0.03, -0.01), (r - 0.02, 0.03, 0.03), 0.007, "alu", h)
    ring = [(0.13 * math.cos(2 * math.pi * i / 24), 0.13 * math.sin(2 * math.pi * i / 24), 0.085) for i in range(25)]; m.tube(ring, 0.012, "rail", g, 10, 2)
    for i in range(3): a = 2 * math.pi * i / 3; m.rod((0, 0, 0.085), (0.13 * math.cos(a), 0.13 * math.sin(a), 0.085), 0.008, "alu", g)
    m.rod((0, 0, 0.02), (0, 0, 0.095), 0.022, "alu", g, 16, 0.004)
    for y in (-0.16, 0.16): m.rod((-R + 0.02, y - 0.05, -0.12), (-R + 0.02, y + 0.05, -0.12), 0.024, "alu", f, 14)
    # the next module: a dark drum
    m.loft([circle(1.05, -0.16), circle(1.05, -1.9), circle(1e-4, -1.9)], "dark", f)

def interior():
    """in one mesh: rays cross one tree then, not those of several models that lie within each other"""
    m = Model()
    for part in (corridor, window, rails, bulkhead): part(m)
    return m

def cables():
    """out of the open panel, floating; the beacons' and the screen's leads"""
    m = Model(); f = on_strip(LEG_A, LEFT); r = random.Random(4)
    kinds = [("cable_red", 0.007), ("cable_black", 0.0085), ("cable_yellow", 0.006), ("cable_blue", 0.006), ("cable_black", 0.011), ("cable_white", 0.005), ("cable_red", 0.005)]
    for i, (material, radius) in enumerate(kinds):
        v, u = 0.14 + 0.07 * i, 2.74 + 0.07 * i; way = r.uniform(-0.12, 0.12); far = r.uniform(0.16, 0.36); drop = r.uniform(-0.1, 0.24)
        points = [(v, u, -0.2), (v + 0.02, u - 0.01, -0.08), (v + 0.3 * drop, u + 0.3 * way, 0.45 * far), (v + 0.75 * drop, u + way - 0.05, far), (v + drop + 0.05, u + way - 0.17, far * 0.92), (v + drop + 0.02, u + way - 0.27, far * 0.7)]
        m.tube(points, radius, material, f, 10, 8); a, b = np.array(points[-2]), np.array(points[-1]); d = unit(b - a)
        m.rod(b - 0.004 * d, b + 0.03 * d, radius * 1.5, "alu" if i % 2 else "rubber", f, 12, 0.0015)
    return m

def wrench():
    m = Model(); outline = []
    def arc(cx, cy, r, a, b, k): return [(cx + r * math.cos(math.radians(a + (b - a) * i / k)), cy + r * math.sin(math.radians(a + (b - a) * i / k))) for i in range(k + 1)]
    # an open end at the left, a ring at the right
    jaw = [(-0.128, 0.0085), (-0.1, 0.0085), (-0.093, 0), (-0.1, -0.0085), (-0.128, -0.0085)]
    head = arc(-0.105, 0, 0.0235, 200, 335, 10) + arc(0.1, 0, 0.02, 205, 515, 20) + arc(-0.105, 0, 0.0235, 25, 160, 10)
    outline = head + jaw; n = len(outline)
    # a fan can't fill it: strips between the upper and the lower edge, by columns
    from bisect import bisect
    def triangulate(poly):
        idx = list(range(len(poly))); out = []
        cross = lambda a, b, c: (poly[b][0] - poly[a][0]) * (poly[c][1] - poly[a][1]) - (poly[b][1] - poly[a][1]) * (poly[c][0] - poly[a][0])
        guard = 0
        while len(idx) > 3 and guard < 10000:
            guard += 1
            for k in range(len(idx)):
                a, b, c = idx[k - 1], idx[k], idx[(k + 1) % len(idx)]
                if cross(a, b, c) <= 1e-12: continue
                if any(cross(a, b, p) >= -1e-12 and cross(b, c, p) >= -1e-12 and cross(c, a, p) >= -1e-12 for p in idx if p not in (a, b, c)): continue
                out.append([a, b, c]); del idx[k]; break
        return out + [idx]
    faces = triangulate(outline)
    for z, order in ((0.0035, 1), (-0.0035, -1)): m.add([(x, y, z) for x, y in outline], [f[::order] for f in faces], "steel")
    m.loft([[(x, y, -0.0035) for x, y in outline], [(x, y, 0.0035) for x, y in outline]], "steel")
    m.box((-0.07, -0.0125, -0.0062), (0.066, 0.0125, 0.0062), 0.005, "grip", None, 2)
    m.lathe([(0.0195, 0.0034), (0.0195, 0.0055), (0.012, 0.0055), (0.012, 0.0034)], "steel", moved(0.1, 0, 0), 24)
    return m

def wing():
    """the station's truss and two pairs of solar arrays, metres; along x, the arrays along y"""
    m = Model(); s = 1.0; L = 22.0; bays = 11; step = L / bays
    corners = [(-s, -s), (s, -s), (s, s), (-s, s)]
    for y, z in corners: m.rod((0, y, z), (L, y, z), 0.09, "truss", None, 8)
    for k in range(bays + 1):
        x = k * step
        for (ya, za), (yb, zb) in zip(corners, corners[1:] + corners[:1]):
            m.rod((x, ya, za), (x, yb, zb), 0.06, "truss", None, 6)
            if k < bays: m.rod((x, ya, za), (x + step, yb, zb), 0.045, "truss", None, 6)
    for k in range(3): m.box((2 + 6 * k, -0.75, -0.75), (4.6 + 6 * k, 0.75, 0.75), 0.12, ("foil", "panel", "foil")[k], None, 2)
    for x in (9.0, 19.0):
        for sign in (-1, 1):
            m.rod((x, sign * 1.0, 0), (x, sign * 11.9, 0), 0.13, "truss", None, 8)
            for side in (-1, 1):
                a, b = x + side * 0.35, x + side * 4.2; lo, hi = min(a, b), max(a, b); y0, y1 = sign * 2.2, sign * 11.5; y0, y1 = min(y0, y1), max(y0, y1)
                m.quad([(lo, y0, 0.03), (hi, y0, 0.03), (hi, y1, 0.03), (lo, y1, 0.03)], "cells", None, (0, 0, 2, 5)); m.quad([(lo, y1, -0.03), (hi, y1, -0.03), (hi, y0, -0.03), (lo, y0, -0.03)], "cells_back", None, (0, 0, 2, 5))
                for y in (y0, y1): m.box((lo - 0.05, y - 0.09, -0.09), (hi + 0.05, y + 0.09, 0.09), 0.02, "truss")
                for e in (lo, hi): m.box((e - 0.035, y0, -0.045), (e + 0.035, y1, 0.045), 0.01, "foil")
    # a white radiator, folded
    for k in range(6):
        a = 13.2 + (k % 2) * 0.55; b = 13.2 + ((k + 1) % 2) * 0.55; y0, y1 = -1.4 - 1.7 * k, -1.4 - 1.7 * (k + 1)
        for order in (1, -1): m.quad([(a, y0, -2), (a, y0, 2), (b, y1, 2), (b, y1, -2)][::order], "radiator")
    return m

# What is dark is black: a surface without a diffuse colour takes no irradiance records, and those in gaps and beside
# frames have small radii, which shrink the ones on the panels around them (a tenth of the scene's time)
MATERIALS = {   # colour, roughness (None: matte), metal, images
    "panel": ((0.6, 0.61, 0.615), None, 0, ""), "lacquer": ((0.6, 0.61, 0.615), 0.3, 0, ""), "floor": ((0.36, 0.37, 0.385), 0.14, 0, ""), "dark": ((0, 0, 0), None, 0, ""), "frame": ((0, 0, 0), 0.4, 0, ""),
    "tray": ((0.7, 0.7, 0.7), None, 0, ""), "alu": ((0.7, 0.71, 0.72), 0.28, 1, ""), "screw": ((0.45, 0.45, 0.46), 0.3, 1, ""), "pipe": ((0.3, 0.31, 0.32), None, 0, ""), "steel": ((0.6, 0.59, 0.57), 0.18, 1, ""),
    "rubber": ((0, 0, 0), 0.45, 0, ""), "grip": ((0.62, 0.13, 0.015), 0.4, 0, ""), "rail": ((0.012, 0.07, 0.24), 0.25, 0, ""), "board": ((0.02, 0.11, 0.06), 0.3, 0, ""), "hatch": ((0.5, 0.51, 0.52), 0.35, 0, ""), "glass": ((1, 1, 1), 0, 0, ""),
    "labels": ((0.8, 0.8, 0.8), 0.4, 0, "map_Kd station_labels.png\n"), "cable_red": ((0.42, 0.02, 0.015), 0.35, 0, ""), "cable_black": ((0.012, 0.012, 0.013), 0.35, 0, ""), "cable_yellow": ((0.55, 0.33, 0.02), 0.35, 0, ""),
    "cable_blue": ((0.02, 0.09, 0.4), 0.35, 0, ""), "cable_white": ((0.6, 0.6, 0.58), 0.35, 0, ""), "truss": ((0.55, 0.56, 0.57), 0.4, 0, ""), "foil": ((0.75, 0.48, 0.16), 0.3, 1, ""),
    "cells": ((0.8, 0.8, 0.8), None, 0, "map_Kd station_cells.png\n"), "cells_back": ((0.42, 0.24, 0.09), 0.4, 0, ""), "radiator": ((0.75, 0.75, 0.74), None, 0, "")}
if __name__ == "__main__":
    DATA = sys.argv[1]; text = "# The space station's materials. Written by tools/make_station_models.py\n"
    for name, (kd, roughness, metal, images) in MATERIALS.items():
        text += "\nnewmtl %s\nKd %g %g %g\n" % (name, *kd) + ("Ks 0 0 0\n" if roughness is None else "Ks 0.5 0.5 0.5\nNi 1.5\nPr %g\nPm %g\n" % (roughness, metal)) + images
    open(DATA + "/meshes/station.mtl", "w", newline="\n").write(text)
    for make, about in ((interior, "A space station's corridor, bent once, with a window, a hatch and one panel open"), (pane, "Its window's pane, around the origin"),
                        (cables, "Cables that float out of its open panel"), (wrench, "A wrench, around the origin"), (wing, "The station's truss with solar arrays")):
        make().write(DATA, "station_" + make.__name__, about)
