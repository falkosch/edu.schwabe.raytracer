# What the parts of the Space Station scene's models share: frames, the modules' section, a mesh with a material per facet and
# its writer, panels and prints, hatches, the materials. make_station_models.py and the rooms (station_lab.py,
# station_storage.py, station_control_room.py) build with it. Needs numpy.
#
# Metres, y up. A module runs along -z of its frame: x to the right, y up from the floor, z back to where one comes from.
import math, random
import numpy as np

def section(width, height, corner):
    """an octagon's corners, counterclockwise from the floor's left end: half its width, its height, its cut corners"""
    w, h, c = width, height, corner; return [(-w + c, 0), (w - c, 0), (w, c), (w, h - c), (w - c, h), (-w + c, h), (-w, h - c), (-w, c)]
W, H, C = 1.2, 2.4, 0.5                     # the corridor's
SECTION = section(W, H, C)
ROOM = section(1.55, 2.4, 0.45)             # the rooms'
def grown(section, by):
    """the outline moved outwards"""
    out = []; n = len(section)
    for i in range(n):
        (xa, ya), (xb, yb), (xc, yc) = section[i - 1], section[i], section[(i + 1) % n]; n1, n2 = unit((yb - ya, xa - xb)), unit((yc - yb, xb - xc)); s = unit(n1 + n2); k = by / np.dot(s, n1); out.append((xb + s[0] * k, yb + s[1] * k))
    return out
FLOOR, LOW_RIGHT, RIGHT, HIGH_RIGHT, CEILING, HIGH_LEFT, LEFT, LOW_LEFT = range(8)

def unit(v): v = np.asarray(v, float); return v / np.linalg.norm(v)
def matrix(x, y, z, o):
    m = np.eye(4); m[:3, 0], m[:3, 1], m[:3, 2], m[:3, 3] = x, y, z, o; return m
def moved(x, y, z): m = np.eye(4); m[:3, 3] = (x, y, z); return m
def turned(axis, degrees):
    x, y, z = unit(axis); a = math.radians(degrees); c, s = math.cos(a), math.sin(a); k = 1 - c
    m = np.eye(4); m[:3, :3] = [[c + x * x * k, x * y * k - z * s, x * z * k + y * s], [y * x * k + z * s, c + y * y * k, y * z * k - x * s],
                                [z * x * k - y * s, z * y * k + x * s, c + z * z * k]]; return m
def on_strip(leg, strip, section=SECTION):
    """the frame of one of the section's sides: x along the side, y along the corridor, z into it"""
    (xa, ya), (xb, yb) = section[strip], section[(strip + 1) % 8]; t = unit((xb - xa, yb - ya, 0))
    return leg @ matrix(t, (0, 0, -1), (-t[1], t[0], 0), (xa, ya, 0))
def length_of(strip, section=SECTION):
    (xa, ya), (xb, yb) = section[strip], section[(strip + 1) % 8]; return math.hypot(xb - xa, yb - ya)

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
    def write(self, data, name, about, smooth=50):
        """normals smoothed where the facets turn by less than smooth degrees"""
        p = np.round(np.array(self.points), 5); f = np.array(self.faces); uv = np.array(self.uvs)
        cross = np.cross(p[f[:, 1]] - p[f[:, 0]], p[f[:, 2]] - p[f[:, 0]]); area = np.linalg.norm(cross, axis=1); keep = area > 1e-12
        f, cross, area = f[keep], cross[keep], area[keep]; materials = [m for m, k in zip(self.materials, keep) if k]; flat = cross / area[:, None]
        unique, at = np.unique(p, axis=0, return_inverse=True); at = at.reshape(-1); around = [[] for _ in unique]
        for i, corners in enumerate(f):
            for c in corners: around[at[c]].append(i)
        around = [np.array(sorted(set(a))) for a in around]; limit = math.cos(math.radians(smooth))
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
def panel(m, leg, strip, v0, v1, u0, u1, material="panel", screws=True, style="plain", thick=0.03, section=SECTION):
    frame = on_strip(leg, strip, section); lo, hi = (v0 + GAP, u0 + GAP, -thick), (v1 - GAP, u1 - GAP, 0)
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
def label(m, leg, strip, v, u, w, l, cell, z=0.0012, section=SECTION):
    """a print on a panel: a cell of the atlas (4 x 4, from the top left), upright on the walls"""
    x, y = cell % 4, cell // 4; uv = (x / 4, 1 - (y + 1) / 4, (x + 1) / 4, 1 - y / 4); f = on_strip(leg, strip, section)
    c = [(v - w / 2, u - l / 2, z), (v + w / 2, u - l / 2, z), (v + w / 2, u + l / 2, z), (v - w / 2, u + l / 2, z)]     # x along the side, y along the corridor
    if strip in (LEFT, HIGH_LEFT): c = [c[2], c[3], c[0], c[1]]; c = [c[3], c[0], c[1], c[2]]; c = [c[1], c[2], c[3], c[0]]
    if strip == LEFT: order = [(v + w / 2, u - l / 2), (v + w / 2, u + l / 2), (v - w / 2, u + l / 2), (v - w / 2, u - l / 2)]
    elif strip == RIGHT: order = [(v - w / 2, u + l / 2), (v - w / 2, u - l / 2), (v + w / 2, u - l / 2), (v + w / 2, u + l / 2)]
    else: order = [(v - w / 2, u - l / 2), (v + w / 2, u - l / 2), (v + w / 2, u + l / 2), (v - w / 2, u + l / 2)]
    corners = [(a, b, z) for a, b in order]; e1, e2 = np.subtract(corners[1], corners[0]), np.subtract(corners[2], corners[1])
    faces = [[0, 1, 2, 3]] if np.cross(e1, e2)[2] > 0 else [[3, 2, 1, 0]]
    m.add(corners, faces, "labels", f, [(uv[0], uv[1]), (uv[2], uv[1]), (uv[2], uv[3]), (uv[0], uv[3])])

# What is dark is black: a surface without a diffuse colour takes no irradiance records, and those in gaps and beside
# frames have small radii, which shrink the ones on the panels around them (a tenth of the scene's time)
MATERIALS = {   # colour, roughness (None: matte), metal, images
    "panel": ((0.6, 0.61, 0.615), None, 0, ""), "lacquer": ((0.6, 0.61, 0.615), 0.3, 0, ""), "floor": ((0.36, 0.37, 0.385), 0.14, 0, ""), "dark": ((0, 0, 0), None, 0, ""), "frame": ((0, 0, 0), 0.4, 0, ""),
    "tray": ((0.7, 0.7, 0.7), None, 0, ""), "alu": ((0.7, 0.71, 0.72), 0.28, 1, ""), "screw": ((0.45, 0.45, 0.46), 0.3, 1, ""), "pipe": ((0.3, 0.31, 0.32), None, 0, ""), "steel": ((0.6, 0.59, 0.57), 0.18, 1, ""),
    "rubber": ((0, 0, 0), 0.45, 0, ""), "grip": ((0.62, 0.13, 0.015), 0.4, 0, ""), "rail": ((0.012, 0.07, 0.24), 0.25, 0, ""), "board": ((0.02, 0.11, 0.06), 0.3, 0, ""), "hatch": ((0.5, 0.51, 0.52), 0.35, 0, ""), "glass": ((1, 1, 1), 0, 0, ""),
    "labels": ((0.8, 0.8, 0.8), 0.4, 0, "map_Kd station_labels.png\n"), "cable_red": ((0.42, 0.02, 0.015), 0.35, 0, ""), "cable_black": ((0.012, 0.012, 0.013), 0.35, 0, ""), "cable_yellow": ((0.55, 0.33, 0.02), 0.35, 0, ""),
    "cable_blue": ((0.02, 0.09, 0.4), 0.35, 0, ""), "cable_white": ((0.6, 0.6, 0.58), 0.35, 0, ""), "truss": ((0.55, 0.56, 0.57), 0.4, 0, ""), "foil": ((0.75, 0.48, 0.16), 0.3, 1, ""),
    "cells": ((0.8, 0.8, 0.8), None, 0, "map_Kd station_cells.png\n"), "cells_back": ((0.42, 0.24, 0.09), 0.4, 0, ""), "radiator": ((0.75, 0.75, 0.74), None, 0, ""), "hull": ((0.62, 0.62, 0.61), None, 0, ""), "blanket": ((0.5, 0.49, 0.46), None, 0, "")}
def material_text(materials):
    text = "# The space station's materials. Written by tools/make_station_models.py\n"
    for name, (kd, roughness, metal, images) in materials.items():
        text += "\nnewmtl %s\nKd %g %g %g\n" % (name, *kd) + ("Ks 0 0 0\n" if roughness is None else "Ks 0.5 0.5 0.5\nNi 1.5\nPr %g\nPm %g\n" % (roughness, metal)) + images
    return text

# --- hatches: round openings in a module's wall into a room. The hatch's frame lies in the wall, its origin the opening's
# middle, z back to the corridor; the room's frame is the same, but on the floor below it (hatch_frame)
HATCH_HEIGHT = 1.2                          # the opening's middle above the floor
WALL = 0.24                                 # from the corridor's wall to the room's
ROOM_END = -4.6                             # the rooms' far wall
def circle(r, z, n=64): return [(r * math.cos(2 * math.pi * i / n), r * math.sin(2 * math.pi * i / n), z) for i in range(n)]
def around(section, height, z, n=64, hole=None):
    """the section's outline by as many points as the circle's (or the hole's), each in the direction of its own from the height above the floor"""
    out = []; n = len(hole) if hole is not None else n
    for i in range(n):
        a = 2 * math.pi * i / n if hole is None else math.atan2(hole[i][1], hole[i][0]); d = np.array([math.cos(a), math.sin(a)]); best = 1e9
        for k in range(len(section)):
            p, q = np.array(section[k]) - (0, height), np.array(section[(k + 1) % len(section)]) - (0, height); e = q - p; det = d[0] * -e[1] + e[0] * d[1]
            if abs(det) > 1e-9:
                t = (p[0] * -e[1] + e[0] * p[1]) / det; s = (d[0] * p[1] - d[1] * p[0]) / det
                if t > 0 and -1e-6 <= s <= 1 + 1e-6: best = min(best, t)
        out.append((d[0] * best, d[1] * best, z))
    for x, y in section: i = min(range(n), key=lambda k: math.hypot(out[k][0] - x, out[k][1] - y + height)); out[i] = (x, y - height, z)
    return out
def hatch_frame(room, height=HATCH_HEIGHT): return room @ moved(0, height, 0)
def hatch_ring(m, f, r, wide, back=False):
    """the metal ring around the opening with its bolts, and the seal in it; back: seen from the room"""
    g = f @ turned((0, 1, 0), 180) if back else f
    m.loft([circle(r + wide, 0), circle(r + wide - 0.005, 0.035), circle(r + wide - 0.015, 0.045), circle(r + 0.03, 0.045), circle(r + 0.02, 0.035), circle(r + 0.02, 0.01)], "alu", g)
    m.loft([circle(r + 0.022, 0.01), circle(r + 0.016, 0.022), circle(r + 0.002, 0.022), circle(r - 0.004, 0.01), circle(r - 0.004, -0.045), circle(r + 0.004, -0.045)], "rubber", g)
    for i in range(24): a = 2 * math.pi * (i + 0.5) / 24; screw(m, (r + wide / 2 + 0.01) * math.cos(a), (r + wide / 2 + 0.01) * math.sin(a), 0.045, g, 0.011)
def hatch_door(m, f, r, degrees, side=-1):
    """the door on its hinge at the left (side -1) or the right, turned away from the corridor"""
    g = f @ moved(side * (r + 0.01), 0, -0.075) @ turned((0, 1, 0), -side * degrees) @ moved(-side * (r + 0.01), 0, 0); r = r - 0.012
    m.lathe([(1e-5, -0.075), (r - 0.05, -0.075), (r, -0.04), (r, -0.01), (r - 0.012, 0), (r - 0.05, 0), (r - 0.06, -0.012), (r - 0.11, -0.012), (0.3, 0.012), (0.17, 0.02), (0.16, 0.032), (0.1, 0.032), (0.09, 0.02), (1e-5, 0.02)], "hatch", g, 48)
    for i in range(8):
        h = g @ turned((0, 0, 1), 45 * i + 22.5); m.box((0.18, -0.014, -0.012), (r - 0.07, 0.014, 0.022), 0.006, "frame", h); m.box((r - 0.1, -0.03, -0.01), (r - 0.02, 0.03, 0.03), 0.007, "alu", h)
    ring = [(0.13 * math.cos(2 * math.pi * i / 24), 0.13 * math.sin(2 * math.pi * i / 24), 0.085) for i in range(25)]
    for turn in (moved(0, 0, 0), moved(0, 0, -0.055) @ turned((0, 1, 0), 180)):                                                   # a handwheel on either side
        w = g @ turn; m.tube(ring, 0.012, "rail", w, 10, 2); m.rod((0, 0, 0.0), (0, 0, 0.095), 0.022, "alu", w, 16, 0.004)
        for i in range(3): a = 2 * math.pi * i / 3; m.rod((0, 0, 0.085), (0.13 * math.cos(a), 0.13 * math.sin(a), 0.085), 0.008, "alu", w)
def hatchway(m, room, r, degrees, wide=0.1, side=-1, section=ROOM):
    """from the corridor's wall into the room: both rings, the way between them, the room's wall around it and the door"""
    f = hatch_frame(room); m.loft([circle(r, -0.03), circle(r, 0.03 - WALL)], "lacquer", f)
    hatch_ring(m, f, r, wide); hatch_ring(m, f @ moved(0, 0, -WALL), r, wide, True)
    m.loft([circle(r + wide, -WALL), around(grown(section, 0.06), HATCH_HEIGHT, -WALL)], "panel", f); hatch_door(m, f @ moved(0, 0, -WALL), r, degrees, side)
