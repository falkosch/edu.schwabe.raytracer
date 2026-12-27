# The Space Station scene's control room: two pilot seats before a console that wraps around them, a window above it and the
# station's plan on a large display beside the hatch. make_station_models.py builds it with station_kit.py. Needs numpy, its
# images Pillow.
#
# Metres, y up, one enters along -z. The seats' own frames have their origin on the floor below the hips, z back.
import math, random
import numpy as np
from station_kit import *

DOOR = 110
OUT = (1.66, 0.70, 0.17)                    # the far window's opening at its outer end: width, height, the corners' radius
WINDOW = (0.0, 1.52, *OUT)
BAYS = [(0.24, 1.76), (1.76, 3.1), (3.1, 4.6)]
SEATS = ((-0.52, -2.86, 9), (0.52, -2.86, 0))        # x, z, turned by
DISPLAY = (1.01, 1.2, 1.1, 0.8)             # the wall display's middle (into the room, up), its size
LAMP = (-2.93, 1.24)                        # the tube at the ceiling: z, its length

# --- parts
def inset(corners, d):
    """a convex outline, counterclockwise, moved inwards"""
    p = np.asarray(corners, float); out = []
    for i in range(len(p)):
        a, b = unit(p[i] - p[i - 1]), unit(p[(i + 1) % len(p)] - p[i]); n1, n2 = np.array([-a[1], a[0]]), np.array([-b[1], b[0]]); s = n1 + n2; out.append(p[i] + s * d / np.dot(s, n1))
    return np.array(out)
def slab(m, corners, z, material, frame, bevel=0.005, thick=0.03, steps=2):
    """a plate with rolled edges on a convex outline, its front at z: fewer facets than a box, no back"""
    p = np.asarray(corners, float); p = p if sum(p[i - 1][0] * p[i][1] - p[i][0] * p[i - 1][1] for i in range(len(p))) > 0 else p[::-1]
    rings = [np.c_[p, np.full(len(p), z - thick)]]
    for k in range(steps + 1): a = math.pi / 2 * k / steps; rings.append(np.c_[inset(p, bevel * (1 - math.cos(a))), np.full(len(p), z - bevel + bevel * math.sin(a))])
    m.loft(rings, material, frame); m.add(rings[-1], [list(range(len(p)))], material, frame)
def bolt(m, x, y, z, frame, r=0.0085, steps=6): m.lathe([(r, z - 0.002), (r * 0.85, z + 0.002), (1e-5, z + 0.0008)], "screw", frame @ moved(x, y, 0), steps)
def block(m, lo, hi, material, frame):
    """a box with sharp edges: 12 facets"""
    (a, b, c), (d, e, f) = lo, hi; m.loft([[(a, b, z), (d, b, z), (d, e, z), (a, e, z)] for z in (c, f)], material, frame, caps=True)
def sheet(m, strip, v0, v1, u0, u1, material="panel", style="plain", screws=True):
    """a panel of the walls as the kit's, of fewer facets"""
    f = on_strip(np.eye(4), strip, ROOM); a, b, c, d = v0 + GAP, v1 - GAP, u0 + GAP, u1 - GAP; box = lambda e: [(a + e, c + e), (b - e, c + e), (b - e, d - e), (a + e, d - e)]
    slab(m, box(0), 0, material, f, 0.007); cx, cy = (a + b) / 2, (c + d) / 2
    if screws: [bolt(m, x, y, 0, f) for x in (a + 0.035, b - 0.035) for y in (c + 0.035, d - 0.035)]
    if style == "raised": slab(m, box(0.09), 0.012, material, f, 0.008)
    if style == "vent":
        w, l = min(0.19, (b - a) / 2 - 0.08), min(0.3, (d - c) / 2 - 0.08); slab(m, [(cx - w, cy - l), (cx + w, cy - l), (cx + w, cy + l), (cx - w, cy + l)], 0.003, "dark", f, 0.002, 0.01, 1)
        for k in range(7): block(m, (cx - w + 0.012, -0.004, -0.016), (cx + w - 0.012, 0.004, 0.016), "frame", f @ moved(0, cy - l + 2 * l * (k + 0.5) / 7, 0.008) @ turned((1, 0, 0), 38))
    if style == "handle":
        slab(m, [(cx - 0.075, cy - 0.03), (cx + 0.075, cy - 0.03), (cx + 0.075, cy + 0.03), (cx - 0.075, cy + 0.03)], 0.0015, "dark", f, 0.001, 0.01, 1)
        m.box((cx - 0.06, cy - 0.009, 0.002), (cx + 0.06, cy + 0.009, 0.014), 0.005, "alu", f)
def handrail(m, f, a, b, z=0.075):
    """a blue bar on two feet between two places of a wall's frame"""
    a, b = np.array([*a, z], float), np.array([*b, z], float); l = np.linalg.norm(b - a); x = (b - a) / l; g = f @ matrix(x, np.cross((0, 0, 1), x), (0, 0, 1), a)
    m.box((0, -0.017, -0.009), (l, 0.017, 0.009), 0.0085, "rail", g)
    for t in (0.03, l - 0.03):
        m.box((t - 0.026, -0.024, -0.016), (t + 0.026, 0.024, 0.014), 0.006, "alu", g); block(m, (t - 0.012, -0.013, -z), (t + 0.012, 0.013, -0.012), "alu", g)
        block(m, (t - 0.03, -0.022, -z - 0.002), (t + 0.03, 0.022, -z + 0.006), "alu", g)
def picture(m, x, y, w, h, z, material, cell, grid, frame):
    """a cell (column, row from the top) of an image's grid on a rectangle around (x, y)"""
    (i, j), (n, k) = cell, grid
    m.quad([(x - w / 2, y - h / 2, z), (x + w / 2, y - h / 2, z), (x + w / 2, y + h / 2, z), (x - w / 2, y + h / 2, z)], material, frame, (i / n, 1 - (j + 1) / k, (i + 1) / n, 1 - j / k))
def smooth(points, fine=8):
    """a smooth curve through points of any dimension"""
    p = np.asarray(points, float); p = np.vstack([2 * p[0] - p[1], p, 2 * p[-1] - p[-2]]); out = []
    for i in range(1, len(p) - 2):
        for t in np.arange(fine) / fine: a, b, c, d = p[i - 1:i + 3]; out.append(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
    return np.array(out + [p[-2]])
def strap(m, points, normals, width, thick, material, frame=None, bevel=0.0):
    """a band along the points, flat across the normals; the width may be one per point"""
    p, n = np.asarray(points, float), np.asarray(normals, float); t = np.gradient(p, axis=0); t /= np.linalg.norm(t, axis=1)[:, None]; n = n - t * (n * t).sum(axis=1)[:, None]
    n /= np.linalg.norm(n, axis=1)[:, None]
    b = np.cross(n, t); w, h = np.broadcast_to(np.asarray(width, float) / 2, len(p)), thick / 2; c = bevel
    corners = lambda w: [(w, -h + c), (w, h - c), (w - c, h), (-w + c, h), (-w, h - c), (-w, -h + c), (-w + c, -h), (w - c, -h)] if bevel else [(w, -h), (w, h), (-w, h), (-w, -h)]
    m.loft([[q + b[i] * x + n[i] * y for x, y in corners(w[i])] for i, q in enumerate(p)], material, frame, caps=True)

class Shell:
    """a sculpted shell: a U that runs along a curve in the seat's middle plane. Its table's rows: z, y, half the width, the
    sides' height. A place on it: s along the curve, a across it, both from the front's or the foot's left end (0, -1)"""
    def __init__(self, table, thick=0.016, power=2.7, fine=10):
        self.table, self.thick = smooth(table, fine), thick; q = np.linspace(-math.pi / 2, math.pi / 2, 401); c, s = np.cos(q), np.sin(q)
        x, l = np.sign(s) * np.abs(s) ** (2 / power), 1 - np.abs(c) ** (2 / power); way = np.r_[0, np.cumsum(np.hypot(np.diff(x) * 0.23, np.diff(l) * 0.11))]; self.across = way / way[-1] * 2 - 1, x, l
    def raw(self, s, a, inner):
        k = np.clip(s, 0, 1) * (len(self.table) - 1); col = lambda v: np.interp(k, np.arange(len(self.table)), v); z, y, w, h = (col(self.table[:, i]) for i in range(4))
        tz, ty = np.gradient(self.table[:, 0]), np.gradient(self.table[:, 1]); tz, ty = col(tz), col(ty); l = np.hypot(tz, ty)
        x, up = (np.interp(np.clip(a, -1, 1), self.across[0], v) for v in self.across[1:])
        x, up = (x * (w - self.thick), self.thick + up * (h - self.thick)) if inner else (x * w, up * h)
        return np.stack([x, y + tz / l * up, z - ty / l * up], axis=-1)
    def normal(self, s, a, inner=True):
        s, a = np.broadcast_arrays(np.asarray(s, float), np.asarray(a, float)); e = 2e-3
        n = np.cross(self.raw(s + e, a, inner) - self.raw(s - e, a, inner), self.raw(s, a + e, inner) - self.raw(s, a - e, inner))
        return n / np.linalg.norm(n, axis=-1)[..., None] * (1 if inner else -1)
    def at(self, s, a, e=0.0, inner=True):
        s, a = np.broadcast_arrays(np.asarray(s, float), np.asarray(a, float)); return self.raw(s, a, inner) + self.normal(s, a, inner) * np.asarray(e, float)[..., None]
    def frame(self, s, a, inner=False):
        """on the surface: z off it, y up along the curve"""
        z = self.normal(s, a, inner); y = self.raw(np.array(s + 0.004), np.array(a), inner) - self.raw(np.array(s - 0.004), np.array(a), inner); y = unit(y - z * (y @ z))
        return matrix(np.cross(y, z), y, z, self.raw(np.array(s), np.array(a), inner))
    def build(self, m, material, frame, stations, n=15):
        a = np.linspace(-1, 1, n); rings = []
        for s in stations:
            o, i = self.raw(np.full(n, s), a, False), self.raw(np.full(n, s), a, True); up = lambda k: unit(o[k] - o[k - 1 if k else 1]) * self.thick * 0.5
            rings.append([*o, (o[-1] + i[-1]) / 2 + up(n - 1), *i[::-1], (o[0] + i[0]) / 2 + up(0)])
        m.loft(rings, material, frame); strip = [[k, k + 1, 2 * n - k - 1, 2 * n - k] for k in range(n - 1)]
        m.add(rings[0], [f[::-1] for f in strip], material, frame); m.add(rings[-1], strip, material, frame)
    def pad(self, m, s0, s1, a0, a1, thick, material, frame, r=0.022, crown=0.3, middle=3, inner=True):
        """a cushion on the inside (or an inlay on the outside): a height above it, round at its edges"""
        ends = self.raw(np.linspace(s0, s1, 20), np.full(20, (a0 + a1) / 2), True); long = np.linalg.norm(np.diff(ends, axis=0), axis=1).sum()
        ends = self.raw(np.full(20, (s0 + s1) / 2), np.linspace(a0, a1, 20), True); wide = np.linalg.norm(np.diff(ends, axis=0), axis=1).sum()
        def steps(l, n): e = [min(r, l * 0.45) / l * k for k in (0, 0.12, 0.45, 1)]; return np.array(e + list(np.linspace(e[-1], 1 - e[-1], n + 2)[1:-1]) + [1 - k for k in e[::-1]])
        u, v = steps(long, middle), steps(wide, 2); edge = lambda t, l: np.sqrt(1 - (1 - np.clip(np.minimum(t, 1 - t) * l / min(r, l * 0.45), 0, 1)) ** 2)
        U, V = np.meshgrid(u, v, indexing="ij"); height = thick * np.minimum(edge(U, long), edge(V, wide)) * (1 + crown * (1 - (2 * U - 1) ** 2) * (1 - (2 * V - 1) ** 2)) - 0.003
        p = self.at(s0 + (s1 - s0) * U, a0 + (a1 - a0) * V, height, inner); k = len(v)
        m.add(p.reshape(-1, 3), [[i * k + j, (i + 1) * k + j, (i + 1) * k + j + 1, i * k + j + 1][::1 if inner else -1] for i in range(len(u) - 1) for j in range(k - 1)], material, frame)
    def seam(self, m, s, a, e, material, frame, r=0.0028): m.tube(self.at(np.asarray(s), np.asarray(a), np.full(len(s), e)), r, material, frame, 4, 1)

# --- the seats
SEAT = Shell([(-0.5, 0.505, 0.165, 0.03), (-0.485, 0.53, 0.195, 0.045), (-0.4, 0.548, 0.215, 0.075), (-0.25, 0.525, 0.228, 0.11), (-0.1, 0.495, 0.238, 0.135), (0.02, 0.487, 0.238, 0.15),
       (0.1, 0.525, 0.23, 0.15), (0.142, 0.61, 0.222, 0.135),
              (0.165, 0.73, 0.218, 0.12), (0.192, 0.87, 0.24, 0.12), (0.224, 1.01, 0.27, 0.13), (0.25, 1.105, 0.272, 0.115), (0.266, 1.165, 0.24, 0.075), (0.272, 1.19, 0.19, 0.04)])
HEAD = Shell([(0.279, 1.21, 0.085, 0.03), (0.283, 1.222, 0.12, 0.05), (0.292, 1.25, 0.146, 0.078), (0.303, 1.305, 0.156, 0.092), (0.306, 1.36, 0.154, 0.09), (0.3, 1.402, 0.138, 0.07),
       (0.295, 1.42, 0.112, 0.046), (0.292, 1.427, 0.08, 0.026)], 0.014, 3.0)
def seat(m, place, number, loose):
    x, z, turn = place; f = moved(x, 0, z) @ turned((0, 1, 0), turn); fixed = moved(x, 0, z)
    # the rail on the floor, its carriage, the pedestal
    for side in (-0.13, 0.13):
        block(m, (side - 0.03, 0.0, -0.46), (side + 0.03, 0.012, 0.44), "alu", fixed); m.box((side - 0.014, 0.012, -0.45), (side + 0.014, 0.034, 0.43), 0.003, "alu", fixed)
        for t in (-0.43, 0.41): block(m, (side - 0.034, 0.002, t - 0.022), (side + 0.034, 0.046, t + 0.022), "frame", fixed)
        for t in (-0.36, -0.1, 0.16): bolt(m, 0, 0, 0, fixed @ matrix((1, 0, 0), (0, 0, -1), (0, 1, 0), (side - 0.022 if side < 0 else side + 0.022, 0.012, t)), 0.006)
    m.box((-0.18, 0.03, -0.17), (0.18, 0.062, 0.17), 0.01, "control_shell", fixed, 2); up = fixed @ matrix((1, 0, 0), (0, 0, -1), (0, 1, 0), (0, 0, 0))
    m.lathe([(0.15, 0.06), (0.146, 0.072), (0.105, 0.085), (0.082, 0.12)] + [(0.066 + 0.012 * (k % 2), 0.13 + 0.0155 * k) for k in range(8)] + [(0.07, 0.265), (0.075, 0.3), (0.1, 0.345),
           (0.135, 0.37), (0.14, 0.385), (0.13, 0.392)], "control_dark", up, 16)
    m.lathe([(0.143, 0.386), (0.15, 0.39), (0.15, 0.402), (0.143, 0.406), (1e-5, 0.406)], "alu", up, 20)
    for side in (-1, 1):
        m.box((side * 0.12 - 0.022, 0.4, -0.3), (side * 0.12 + 0.022, 0.5, 0.05), 0.01, "control_dark", f); m.rod((side * 0.142, 0.45, -0.22), (side * 0.15, 0.45, -0.22), 0.016, "alu", f, 10)
    m.rod((0.03, 0.43, -0.44), (0.03, 0.43, -0.29), 0.007, "alu", f, 8); m.box((-0.07, 0.42, -0.468), (0.07, 0.44, -0.448), 0.008, "grip", f)          # pulled to slide it
    # the shells, a spine that holds the head's
    SEAT.build(m, "control_shell", f, np.r_[0, 0.012, 0.03, 0.06, 0.1, 0.16:0.87:14j, 0.9, 0.925, 0.95, 0.97, 0.985, 1]); HEAD.build(m, "control_shell", f, np.r_[0, 0.05, 0.12:0.88:8j, 0.95, 1])
    s = np.linspace(0.46, 0.985, 14); back = np.vstack([SEAT.at(s, 0 * s, 0.004 + 0 * s, False), HEAD.at(np.array([0.08, 0.16, 0.24, 0.3]), np.zeros(4), np.array([0.006, 0.004, 0.0, -0.01]), False)])
    out = np.vstack([SEAT.normal(s, 0 * s, False), HEAD.normal(np.array([0.08, 0.16, 0.24, 0.3]), np.zeros(4), False)])
    strap(m, back, out, np.interp(np.linspace(0, 1, len(back)), [0, 0.3, 0.72, 0.85, 1], [0.13, 0.1, 0.075, 0.06, 0.05]), 0.034, "control_shell", f, 0.008)
    for side in (-1, 1): SEAT.pad(m, 0.52, 0.93, *sorted((side * 0.2, side * 0.74)), 0.007, "control_inlay", f, 0.012, 0, 3, False)          # dark inlays in the back
    for s in (0.5, 0.62, 0.84): [bolt(m, k * (0.045 if s < 0.6 else 0.03), 0, 0.021, f @ SEAT.frame(s, 0), 0.0075) for k in (-1, 1)]
    HEAD.pad(m, 0.3, 0.8, -0.6, 0.6, 0.007, "control_inlay", f, 0.014, 0, 2, False)
    # the padding: across the pan and the back in segments, bolsters along the sides
    for s0, s1 in ((0.035, 0.125), (0.13, 0.225), (0.23, 0.33), (0.335, 0.41)): SEAT.pad(m, s0, s1, -0.52, 0.52, 0.034, "control_fabric", f)
    for s0, s1 in ((0.445, 0.53), (0.535, 0.62), (0.625, 0.71), (0.715, 0.8), (0.805, 0.925)): SEAT.pad(m, s0, s1, -0.5, 0.5, 0.032, "control_fabric", f)
    for side in (-1, 1):
        lo, hi = sorted((side * 0.56, side * 0.985)); SEAT.pad(m, 0.05, 0.4, lo, hi, 0.03, "control_fabric2", f, 0.02, 0.2, 4)
        SEAT.pad(m, 0.45, 0.92, lo, hi, 0.032, "control_fabric2", f, 0.02, 0.2, 5)
        s = np.linspace(0.04, 0.93, 26); SEAT.seam(m, s, np.full(26, side * 0.54), 0.02, "control_seam", f, 0.0032)
        lo, hi = sorted((side * 0.52, side * 0.97)); HEAD.pad(m, 0.14, 0.9, lo, hi, 0.024, "control_fabric2", f, 0.018, 0.2, 3); s = np.linspace(0.1, 0.92, 12)
        HEAD.seam(m, s, np.full(12, side * 0.5), 0.014, "control_seam", f)
    HEAD.pad(m, 0.12, 0.93, -0.48, 0.48, 0.04, "control_fabric", f, 0.026, 0.3, 3)
    for s in (0.1275, 0.2275, 0.3325, 0.5325, 0.6225, 0.7125, 0.8025): a = np.linspace(-0.5, 0.5, 7); SEAT.seam(m, np.full(7, s), a, 0.018, "control_seam", f, 0.0024)
    # the belts: over the shoulders out of slots, over the hips, between the legs, into one round buckle
    for side in (-1, 1):
        for inner in (False, True): g = f @ SEAT.frame(0.885, side * 0.36, inner); block(m, (-0.036, -0.012, -0.004), (0.036, 0.012, 0.0095 if not inner else 0.034), "frame", g)
        s = np.linspace(0.882, 0.66, 9); a = side * np.linspace(0.36, 0.12, 9)
        strap(m, SEAT.at(s, a, np.r_[-0.012, 0.009, np.full(7, 0.0085)], False), SEAT.normal(s, a, False), 0.046, 0.003, "control_belt", f)
    # their reel
    g = f @ SEAT.frame(0.63, 0); m.box((-0.075, -0.035, 0.0), (0.075, 0.04, 0.05), 0.012, "control_dark", g, 2); m.box((-0.05, -0.018, 0.049), (0.05, 0.02, 0.053), 0.002, "alu", g)
    hub = SEAT.frame(0.5, 0.0, True); buckle = f @ hub @ moved(0, 0.0, 0.052)
    m.lathe([(0.03, -0.012), (0.034, -0.008), (0.034, 0.002), (0.03, 0.006), (0.022, 0.006), (0.021, 0.01), (1e-5, 0.011)], "alu", buckle, 20)
    m.lathe([(0.019, 0.0102), (0.019, 0.013), (0.016, 0.015), (1e-5, 0.015)], "cable_red", buckle, 16)
    for side in (-1, 1):
        if loose:          # undone in a hurry: they drift
            root = SEAT.at(np.array(0.885), np.array(side * 0.36), np.array(0.03))
            sway = np.array([[0, 0, 0], [0, 0.03, -0.05], [0.02, 0.045, -0.13], [0.05, -0.03, -0.2], [0.03, -0.12, -0.25], [-0.02, -0.17, -0.33], [0.0, -0.13, -0.42]] if side < 0 else [[0, 0, 0],
                   [0, 0.04, -0.04], [0.01, 0.1, -0.1], [0.04, 0.12, -0.19], [0.06, 0.05, -0.27], [0.04, -0.03, -0.31], [0.05, -0.1, -0.36]])
            p = smooth(root + sway, 5); t = np.gradient(p, axis=0); n = np.cross(t, (1, 0, 0) if side < 0 else unit((1, 0.15, 0.2))); strap(m, p, n, 0.046, 0.003, "control_belt", f)
            e = unit(p[-1] - p[-2]); n = unit(np.cross(e, (1, 0, 0))); g = f @ matrix(np.cross(n, e), n, e, p[-1]); m.box((-0.027, -0.004, -0.02), (0.027, 0.004, 0.012), 0.003, "alu", g)
            m.box((-0.012, -0.0025, 0.01), (0.012, 0.0025, 0.04), 0.002, "alu", g)
        else:
            s = np.linspace(0.885, 0.52, 16); a = side * np.interp(s, [0.52, 0.72, 0.885], [0.1, 0.24, 0.36])
            strap(m, SEAT.at(s, a, np.r_[0.012, 0.03, np.full(13, 0.046), 0.05]), SEAT.normal(s, a), 0.046, 0.003, "control_belt", f)
            m.box((-0.03, -0.018, -0.003), (0.03, 0.018, 0.006), 0.003, "alu", f @ SEAT.frame(0.7, side * 0.225, True) @ moved(0, 0, 0.047))
        a = side * np.linspace(0.97, 0.16, 10); s = np.interp(np.abs(a), [0.16, 0.97], [0.488, 0.44])
        strap(m, SEAT.at(s, a, np.linspace(0.03, 0.05, 10)), SEAT.normal(s, a), 0.046, 0.003, "control_belt", f)
    s = np.linspace(0.29, 0.478, 9); low = SEAT.at(s, 0 * s, np.interp(s, [0.29, 0.3, 0.38, 0.478], [0.02, 0.046, 0.06, 0.05])); strap(m, low, SEAT.normal(s, 0 * s), 0.044, 0.003, "control_belt", f)
    # the armrests with a controller each: a stick at the right, a T for the left hand
    for side in (-1, 1):
        g = f @ moved(side * 0.275, 0.715, 0); m.rod((-side * 0.075, 0.0, 0.1), (side * 0.03, 0.0, 0.1), 0.034, "alu", g, 20, 0.004)
        m.rod((side * 0.03, 0.0, 0.1), (side * 0.034, 0.0, 0.1), 0.02, "control_dark", g, 16)
        p = smooth([(0, 0.0, 0.12), (0, 0.0, 0.0), (0, 0.0, -0.2), (0, 0.004, -0.37)], 3)
        strap(m, p, np.tile((0, 1, 0), (len(p), 1)), np.interp(p[:, 2], [-0.37, -0.25, 0.12], [0.062, 0.066, 0.05]), 0.036, "control_shell", g, 0.01)
        m.box((-0.03, 0.014, -0.2), (0.03, 0.036, 0.09), 0.01, "control_fabric2", g, 2); m.tube([(-0.0305, 0.022, -0.19), (-0.0305, 0.022, 0.08)], 0.002, "control_seam", g, 5, 1)
        m.tube([(0.0305, 0.022, -0.19), (0.0305, 0.022, 0.08)], 0.002, "control_seam", g, 5, 1)
        h = g @ moved(0, 0.022, -0.29) @ matrix((1, 0, 0), (0, 0, -1), (0, 1, 0), (0, 0, 0))
        m.lathe([(0.03, -0.002), (0.029, 0.004), (0.024, 0.008), (0.026, 0.013), (0.018, 0.018), (0.02, 0.023), (0.011, 0.03), (0.009, 0.05)], "rubber", h, 14)
        if side > 0:
            line = [(0.045, 0, 0.011, 0.012), (0.055, 0.001, 0.016, 0.019), (0.075, 0.0, 0.0155, 0.0175), (0.095, -0.003, 0.0165, 0.02), (0.115, -0.007, 0.0155, 0.018), (0.135, -0.013, 0.017, 0.02),
                   (0.15, -0.019, 0.018, 0.022), (0.16, -0.024, 0.014, 0.017), (0.163, -0.026, 0.006, 0.007)]
            m.loft([[(rx * math.cos(q), y_, z_ - rz * math.sin(q)) for q in np.arange(12) * math.pi / 6] for y_, z_, rx, rz in line], "control_dark", g @ moved(0, 0.022, -0.29), caps=True)
            m.box((-0.005, 0.12, -0.042), (0.005, 0.145, -0.022), 0.003, "grip", g @ moved(0, 0.022, -0.29))
            m.rod((0, 0.155, -0.018), (0, 0.168, -0.016), 0.006, "cable_red", g @ moved(0, 0.022, -0.29), 8, 0.002)
        else:
            m.rod((0, 0.04, -0.29), (0, 0.1, -0.295), 0.008, "alu", g, 10); m.box((-0.045, 0.098, -0.311), (0.045, 0.122, -0.281), 0.011, "control_dark", g, 2)
            m.box((-0.006, 0.121, -0.302), (0.006, 0.125, -0.29), 0.002, "control_cyan", g)
    # its number on the head's back with a line of light above it
    g = f @ HEAD.frame(0.53, 0); m.box((-0.032, -0.025, 0), (0.032, 0.025, 0.0065), 0.002, "control_shell", g); picture(m, 0, 0, 0.058, 0.0435, 0.0072, "control_prints", (number, 0), (4, 4), g)
    g = f @ HEAD.frame(0.83, 0); block(m, (-0.05, -0.0016, -0.004), (0.05, 0.0016, 0.0015), "control_cyan", g)

# --- the console: rails, left to right along the front's edge, further and further towards the walls
EDGE = [(-1.0, -3.2), (-1.0, -3.52), (-0.64, -3.86), (0.64, -3.86), (1.0, -3.52), (1.0, -3.2)]
def rail(d, y):
    """the front's edge moved towards the walls by d, at the height y"""
    p = np.array(EDGE); n = [unit((b[1] - a[1], a[0] - b[0])) for a, b in zip(p, p[1:])]; out = []          # to the walls
    for i in range(len(p)): a, b = n[max(i - 1, 0)], n[min(i, len(n) - 1)]; s = a + b; out.append(p[i] + s * d / np.dot(s, a))
    return [(x, y, z) for x, z in out]
def facet(low, high, i):
    """the frame of a segment's slope between two rails, x along it from its middle, y up it, and its corners there"""
    a, b, c, d = (np.array(q, float) for q in (low[i], low[i + 1], high[i + 1], high[i])); x = unit(b - a); n = unit(np.cross(x, d - a)); f = matrix(x, np.cross(n, x), n, (a + b) / 2)
    return f, [tuple((np.linalg.inv(f) @ np.array([*q, 1]))[:2]) for q in (a, b, c, d)]
def key(m, f, x, y, w, l, material="control_key", h=0.007, legend=None):
    rings = [[(x + sx * (w / 2 - e), y + sy * (l / 2 - e), z) for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1))] for e, z in ((0, 0), (0.0022, h))]; m.loft(rings, material, f)
    m.add(rings[-1], [[0, 1, 2, 3]], material, f)
    if legend is not None: picture(m, x, y, w - 0.006, l - 0.006, h + 0.0006, "control_legends", (legend % 8, legend // 8), (8, 8), f)
def toggle(m, f, x, y, up=True):
    m.lathe([(0.0075, 0), (0.0065, 0.005), (1e-5, 0.0055)], "alu", f @ moved(x, y, 0), 6); d = np.array([0, 0.45 if up else -0.45, 1.0]); d = d / np.linalg.norm(d)
    m.rod(np.array([x, y, 0.003]), np.array([x, y, 0.003]) + 0.021 * d, 0.003, "alu", f, 4)
def guarded(m, f, x, y, open_=False):
    """a toggle under a red cover between two cheeks"""
    toggle(m, f, x, y)
    for s in (-1, 1): block(m, (x + s * 0.0135 - 0.0015, y - 0.02, 0), (x + s * 0.0135 + 0.0015, y + 0.024, 0.014), "alu", f)
    g = f @ moved(x, y + 0.022, 0.012) @ turned((1, 0, 0), 100 if open_ else 0); m.box((-0.0115, -0.046, 0.0), (0.0115, 0.004, 0.017), 0.004, "cable_red", g)
def knob(m, f, x, y, r=0.013, turn=0.0):
    m.lathe([(r * 1.25, 0), (r * 1.25, 0.002), (r, 0.003), (r * 0.94, 0.016), (1e-5, 0.017)], "control_key", f @ moved(x, y, 0), 12); a = math.radians(turn)
    g = f @ moved(x, y, 0) @ turned((0, 0, 1), -turn); m.quad([(-0.001, r * 0.2, 0.0174), (0.001, r * 0.2, 0.0174), (0.001, r * 0.78, 0.0174), (-0.001, r * 0.78, 0.0174)], "control_white", g)
def lamp(m, f, x, y, color, r=0.004): m.lathe([(r * 1.6, 0), (r, 0.002)], "alu", f @ moved(x, y, 0), 7); m.lathe([(r, 0.0015), (r * 0.7, 0.0038), (1e-5, 0.0045)], color, f @ moved(x, y, 0), 7)
def monitor(m, f, x, y, w, h, cell=None):
    """a display in its bezel, dark without a cell of the image"""
    slab(m, [(x - w / 2 - 0.014, y - h / 2 - 0.014), (x + w / 2 + 0.014, y - h / 2 - 0.014), (x + w / 2 + 0.014, y + h / 2 + 0.014), (x - w / 2 - 0.014, y + h / 2 + 0.014)], 0.012, "control_dark", f,
           0.004, 0.014)
    for sx in (-1, 1):
        for sy in (-1, 1): bolt(m, x + sx * (w / 2 + 0.007), y + sy * (h / 2 + 0.007), 0.012, f, 0.004)
    if cell: picture(m, x, y, w, h, 0.0128, "control_displays", cell, (4, 2), f)
MAIN = (0.44, 0.176)                        # the middle display
def console(m):
    r = random.Random(12); nose = [(0.13, 0.6), (0.03, 0.622), (0.008, 0.63), (0.0, 0.645), (0.0, 0.69), (0.003, 0.702), (0.013, 0.71)]
    m.loft([rail(*q) for q in nose], "lacquer", closed=False)
    m.loft([rail(0.012, 0.706), rail(0.262, 0.744), rail(0.262, 0.75), rail(0.41, 0.965)], "dark", closed=False)                                                       # behind the plates
    # the glare shield
    m.loft([rail(0.40, 0.962), rail(0.342, 0.978), rail(0.336, 0.983), rail(0.336, 0.995), rail(0.342, 1.002), rail(0.36, 1.007), rail(0.506, 1.0185)], "control_hood", closed=False)
    m.loft([rail(0.358, 0.972), rail(0.35, 0.974)], "control_strip", closed=False)
    a = rail(0.499, 1.018); wall = -4.592; side = 1.545
    for p in ([(-side, a[0][2]), a[0], a[1], (-side, a[1][2])], [(-side, a[1][2]), a[1], a[2], (a[2][0], wall), (-side, wall)], [a[2], a[3], (a[3][0], wall), (a[2][0], wall)],
           [(side, wall), (a[3][0], wall), a[3], a[4], (side, a[4][2])], [a[5], (side, a[5][2]), (side, a[4][2]), a[4]]):
        p = [(q[0], 1.018, q[-1]) for q in p]; m.add(p, [list(range(len(p)))], "control_hood")
    # below: plates down to the floor, a bar for the feet
    m.loft([rail(0.24, 0.03), rail(0.13, 0.601)], "dark", closed=False)
    for i in range(5):
        f, q = facet(rail(0.232, 0.06), rail(0.128, 0.59), i); slab(m, inset(q, 0.006), 0.012, "panel", f, 0.005)
        if i == 2:
            [(slab(m, [(x - 0.17, 0.2), (x + 0.17, 0.2), (x + 0.17, 0.4), (x - 0.17, 0.4)], 0.014, "dark", f, 0.001, 0.01, 1), [block(m, (x - 0.16, -0.004, -0.014), (x + 0.16, 0.004, 0.014),
                   "control_key", f @ moved(0, 0.22 + 0.032 * k, 0.018) @ turned((1, 0, 0), 38)) for k in range(6)]) for x in (-0.36, 0.36)]
            handrail(m, f, (-0.6, 0.12), (0.6, 0.12), 0.09)
    # its ends
    end = [(0.135, 0.03), (0.545, 0.445), (0.545, 1.036), (0.35, 1.03), (0.322, 1.015), (0.322, 0.968), (0.25, 0.766), (0.006, 0.726), (-0.012, 0.708), (-0.012, 0.632), (0.004, 0.616), (0.118, 0.59)]
    order = [[8, 9, 10, 11], [7, 8, 11], [6, 7, 11], [6, 11, 0, 1], [5, 6, 1], [4, 5, 1], [3, 4, 1, 2]]
    for s in (-1, 1):
        p = [(s * (1 + x), y) for x, y in end]; z0, z1 = -3.205, -3.165; n = len(p); front = [(x, y, z1) for x, y in p]; back = [(x, y, z0) for x, y in p]
        m.add(front, [o if s > 0 else o[::-1] for o in order], "panel"); m.loft([back, front] if s > 0 else [back[::-1], front[::-1]], "panel")
        g = moved(s * 1.33, 0.76, z1); [bolt(m, x, y, 0, g) for x, y in ((-0.15 * s, -0.22), (0.18 * s, 0.22), (0.18 * s, -0.22))]
        picture(m, 0.03 * s, 0.05, 0.2, 0.05, 0.0012, "control_prints", (0 if s < 0 else 1, 2), (2, 4), g)
    # the slopes: keys below, displays above
    for i in range(5):
        f, q = facet(rail(0.014, 0.711), rail(0.258, 0.75), i); slab(m, inset(q, 0.004), 0, "control_desk", f, 0.003, 0.006, 1); y = lambda k: 0.036 + 0.029 * k
        blocks = {0: [("keys", 0, 6)], 1: [("switches", 0.02, 5)], 2: [("keys", -0.4, 11), ("center", 0, 0), ("keys", 0.4, 11)], 3: [("switches", -0.02, 5)], 4: [("keys", 0, 6)]}[i]
        for kind, x0, n in blocks:
            if kind == "keys":
                slab(m, [(x0 - n * 0.0145 - 0.006, 0.014), (x0 + n * 0.0145 + 0.006, 0.014), (x0 + n * 0.0145 + 0.006, 0.17), (x0 - n * 0.0145 - 0.006, 0.17)], 0.003, "control_dark", f, 0.002, 0.004,
                       1)
                for row in range(5):
                    for k in range(n):
                        bar = row == 0 and 3 <= k <= 6 and n > 8
                        if bar and k > 3: continue
                        key(m, f @ moved(0, 0, 0.003), x0 + (k - (n - 1) / 2) * 0.029 + (0.0435 if bar else 0), y(row), 0.112 if bar else 0.025, 0.025, "control_key", 0.007,
                               None if bar else r.randrange(24) if r.random() < 0.8 else 24 + r.randrange(16))
                for k in range(3): lamp(m, f, x0 + (k - 1) * 0.022, 0.19, ("control_green", "control_green", "control_amber")[k])
                knob(m, f, x0 - n * 0.0145 + 0.012, 0.202, 0.012, 40); knob(m, f, x0 + n * 0.0145 - 0.012, 0.202, 0.012, -60)
            if kind == "switches":
                for k in range(6):
                    toggle(m, f, x0 + (k - 2.5) * 0.045, 0.045, r.random() < 0.7)
                    picture(m, x0 + (k - 2.5) * 0.045, 0.073, 0.03, 0.016, 0.0012, "control_legends", (r.randrange(8), 3 + r.randrange(2)), (8, 8), f)
                for k in range(3): guarded(m, f, x0 + (k - 1) * 0.052, 0.125, i == 1 and k == 1); picture(m, x0 + (k - 1) * 0.052, 0.166, 0.034, 0.016, 0.0012, "control_legends", (k, 5), (8, 8), f)
                for k in range(2): knob(m, f, x0 + (k * 2 - 1) * 0.12, 0.135, 0.018, 70 * k - 20)
                for k in range(5): lamp(m, f, x0 + (k - 2) * 0.03, 0.2, ("control_green", "control_amber", "control_green", "control_red" if i == 3 else "control_green", "control_cyan")[k])
            if kind == "center":          # the thrusters' levers in their slots, between keys
                slab(m, [(-0.13, 0.014), (0.13, 0.014), (0.13, 0.225), (-0.13, 0.225)], 0.006, "control_dark", f, 0.003, 0.008, 1); g = f @ moved(0, 0, 0.006)
                for k, x in enumerate((-0.045, 0.0, 0.045)):
                    slab(m, [(x - 0.004, 0.035), (x + 0.004, 0.035), (x + 0.004, 0.2), (x - 0.004, 0.2)], 0.0008, "dark", g, 0.0005, 0.002, 1); t = (0.09, 0.09, 0.14)[k]
                    m.rod((x, t, 0), (x, t - 0.01, 0.045), 0.0035, "alu", g, 8)
                    m.box((x - 0.017, t - 0.024, 0.04), (x + 0.017, t + 0.004, 0.058), 0.007, ("control_shell", "control_shell", "cable_red")[k], g, 2)
                for s in (-1, 1): [key(m, g, s * 0.098, 0.04 + 0.032 * k, 0.036, 0.026, "control_key", 0.006, 40 + k + (s > 0) * 4) for k in range(5)]
        f, q = facet(rail(0.264, 0.753), rail(0.402, 0.957), i); slab(m, inset(q, 0.004), 0, "control_desk", f, 0.003, 0.006, 1); h = 0.176; y0 = 0.123
        if i == 2:
            monitor(m, f, 0, y0, *MAIN); monitor(m, f, -0.4, y0, 0.264, h, (0, 0)); monitor(m, f, 0.4, y0, 0.264, h, (1, 0))
            for s in (-1, 1):
                for k in range(5): key(m, f, s * 0.2505, y0 - 0.068 + k * 0.034, 0.013, 0.02, "control_key", 0.006)
                for k in range(5):
                    lamp(m, f, s * 0.553, y0 - 0.068 + k * 0.034, ("control_green", "control_green", "control_amber", "control_green", "control_cyan")[k] if s < 0 else ("control_green", "control_red",
                           "control_green", "control_green", "control_cyan")[k])
        elif i in (1, 3): monitor(m, f, 0, y0, 0.264, h, (2, 0) if i == 1 else (3, 0)); [knob(m, f, s * 0.175, y0 - 0.04 + 0.08 * k, 0.012, 50 * k * s) for s in (-1, 1) for k in range(2)]
        else: monitor(m, f, 0.02 if i == 0 else -0.02, y0, 0.264, h, (0, 1) if i == 0 else (1, 1))

# --- the far wall with its window
def far_wall(m):
    x0, y0, wide, high, radius = WINDOW; f = moved(x0, y0, ROOM_END); ring = lambda grow, z, r=0.0: [(x, y, z) for x, y in rounded_outline(wide + grow, high + grow, radius + r)]
    plate = (2.08, 1.12); outline = to_rectangle(rounded_outline(wide + 0.17, high + 0.17, radius + 0.06), *plate)
    # the plate, rolled into the reveal; the ring with its bolts; the seal; the outer frame up to the pane
    m.loft([[(x, y, -0.05) for x, y in outline], [(x, y, -0.006) for x, y in outline], [(x * 0.996, y * 0.993, 0) for x, y in outline], ring(0.206, 0, 0.075), ring(0.182, -0.004, 0.067),
           ring(0.172, -0.016, 0.062), ring(0.164, -0.05, 0.06), ring(0.13, -0.165, 0.048)], "lacquer", f @ np.diag([-1, 1, 1, 1.0]))
    flip = f @ np.diag([-1, 1, 1, 1.0])
    m.loft([ring(0.132, -0.158, 0.048), ring(0.126, -0.151, 0.046), ring(0.036, -0.151, 0.016), ring(0.028, -0.158, 0.013), ring(0.028, -0.19, 0.013)], "alu", flip)
    m.loft([ring(0.03, -0.176, 0.013), ring(0.024, -0.168, 0.011), ring(0.006, -0.168, 0.003), ring(0.0, -0.176), ring(0.0, -0.26)], "rubber", flip)
    line = rounded_outline(wide + 0.081, high + 0.081, radius + 0.03, 16); points = line + line[:1]; lengths = [math.dist(p, q) for p, q in zip(points, points[1:])]; count = 32
    way = np.r_[0, np.cumsum(lengths)]; at = np.arange(count) * way[-1] / count
    for t in at: bolt(m, *(np.interp(t, way, [p[i] for p in points]) for i in (0, 1)), -0.151, f, 0.0095)
    # closed behind: from the reveal to the walls
    hole = rounded_outline(wide + 0.164, high + 0.164, radius + 0.06); back = f @ moved(0, 0, -0.05); a, b = 1.0, 0.55
    m.loft([[(*p, 0) for p in to_rectangle(hole, 2 * a, 2 * b)], [(*p, 0) for p in hole]], "dark", back)
    out = [(x, y - y0) for x, y in inset(ROOM, -0.055)]; e = 0.004; slope = out[HIGH_RIGHT][0] - (b - out[HIGH_RIGHT][1])
    for p in ([(-slope, b - e), (slope, b - e), out[CEILING], out[HIGH_LEFT]], [out[FLOOR], out[LOW_RIGHT], out[RIGHT], (out[RIGHT][0], -b + e), (-out[RIGHT][0], -b + e), out[LOW_LEFT]],
           [(a - e, -b), (out[RIGHT][0], -b), out[HIGH_RIGHT], (slope, b), (a - e, b)], [(-a + e, b), (-slope, b), out[LEFT], (-out[RIGHT][0], -b), (-a + e, -b)]):
        m.add([(*q, 0) for q in p], [list(range(len(p)))], "dark", back)
    # the panels around the plate
    g = moved(0, 0, ROOM_END); top, low = y0 + plate[1] / 2, y0 - plate[1] / 2; e = 0.009
    for s in (-1, 1):
        slab(m, inset([(s * 1.04, low), (s * 1.545, low), (s * 1.545, 1.95), (s * (1.545 - (top - 1.95)), top), (s * 1.04, top)][::s], e), 0, "panel", g, 0.007)
        [bolt(m, s * x, y, 0, g) for x, y in ((1.085, low + 0.05), (1.085, top - 0.05), (1.5, low + 0.05), (1.5, 1.9))]
        slab(m, inset([(s * 0.42, top), (s * (1.545 - (top - 1.95)), top), (s * 1.1, 2.395), (s * 0.42, 2.395)][::s], e), 0, "panel", g, 0.007)
        [bolt(m, s * x, y, 0, g) for x, y in ((0.465, top + 0.045), (0.465, 2.35), (1.09, 2.35))]
        handrail(m, g, (s * 1.27, 1.28), (s * 1.27, 1.76))
    slab(m, inset([(-0.42, top), (0.42, top), (0.42, 2.395), (-0.42, 2.395)], e), 0, "panel", g, 0.007)
    slab(m, [(-0.3, top + 0.07), (0.3, top + 0.07), (0.3, 2.335), (-0.3, 2.335)], 0.003, "dark", g, 0.002, 0.01, 1)
    for k in range(7): block(m, (-0.004, top + 0.08, -0.016), (0.004, 2.325, 0.016), "frame", g @ moved(-0.255 + 0.085 * k, 0, 0.008) @ turned((0, 1, 0), 38))
    m.quad([(-1.1, 0.0, 0.001), (1.1, 0.0, 0.001), (1.5, 1.0, 0.001), (-1.5, 1.0, 0.001)], "dark", g)

# --- the walls
def walls(m):
    end = -ROOM_END
    for strip in range(8):
        l = length_of(strip, ROOM)
        m.quad([(-0.03, WALL - 0.02, -0.05), (l + 0.03, WALL - 0.02, -0.05), (l + 0.03, end + 0.055, -0.05), (-0.03, end + 0.055, -0.05)], "dark", on_strip(np.eye(4), strip, ROOM))
    inner = [(a + 0.035 + (0.04 if k == 0 else 0), b - 0.035) for k, (a, b) in enumerate(BAYS)]; (a0, b0), (a1, b1), (a2, b2) = inner; w = length_of(FLOOR, ROOM); l = length_of(LEFT, ROOM)
    c = length_of(HIGH_LEFT, ROOM)
    for a, b in inner[:2] + [(a2, 4.1)]:
        for k in range(2): sheet(m, FLOOR, k * w / 2, (k + 1) * w / 2, a, b, "floor")
    for k in range(2):
        v = k * w / 2, (k + 1) * w / 2; sheet(m, CEILING, *v, a0, b0, style=("raised", "vent")[k]); sheet(m, CEILING, *v, a1, 2.72); sheet(m, CEILING, *v, a2, b2, style="plain")
    # around the lamp: a trough across the ceiling between two plates
    f = on_strip(np.eye(4), CEILING, ROOM); z, half = -LAMP[0], LAMP[1] / 2 + 0.05
    for s in (0, 1):
        lo, hi = sorted(((s * w), w / 2 + (s * 2 - 1) * half))
        slab(m, [(lo + GAP, 2.72 + GAP), (hi, 2.72 + GAP), (hi, b1 - GAP), (lo + GAP if s == 0 else hi, b1 - GAP)] if s == 0 else [(lo, 2.72 + GAP), (w - GAP, 2.72 + GAP), (w - GAP, b1 - GAP),
               (lo, b1 - GAP)], 0, "panel", f, 0.006)
    for a, b in ((2.72 + GAP, z - 0.07), (z + 0.07, b1 - GAP)):
        slab(m, [(w / 2 - half + 0.004, a), (w / 2 + half - 0.004, a), (w / 2 + half - 0.004, b), (w / 2 - half + 0.004, b)], 0, "panel", f, 0.006, 0.05)
    m.quad([(w / 2 - half, z - 0.075, -0.046), (w / 2 + half, z - 0.075, -0.046), (w / 2 + half, z + 0.075, -0.046), (w / 2 - half, z + 0.075, -0.046)], "tray", f)
    for x in (w / 2 - LAMP[1] / 2 - 0.012, w / 2 + LAMP[1] / 2 + 0.012): m.box((x - 0.022, z - 0.05, -0.045), (x + 0.022, z + 0.05, 0.03), 0.008, "frame", f)
    # the cut corners: above, trays with their lamps off
    for strip in (HIGH_LEFT, HIGH_RIGHT):
        sheet(m, strip, 0, c, a0, b0, "lacquer", "raised" if strip == HIGH_RIGHT else "vent"); sheet(m, strip, 0, c, a2, 3.86, "lacquer", screws=False); sheet(m, strip, 0, c, 3.86, b2, "lacquer")
        f = on_strip(np.eye(4), strip, ROOM); a, b = 2.05, 2.8
        sheet(m, strip, 0, c, a1, a, "lacquer", screws=False); sheet(m, strip, 0, c, b, b1, "lacquer", screws=False)
        for p, q in ((GAP, 0.17), (c - 0.17, c - GAP)): slab(m, [(p, a + 0.01), (q, a + 0.01), (q, b - 0.01), (p, b - 0.01)], 0, "lacquer", f, 0.006, 0.05)
        m.quad([(0.17, a, -0.046), (c - 0.17, a, -0.046), (c - 0.17, b, -0.046), (0.17, b, -0.046)], "tray", f); m.rod((c / 2, a + 0.05, 0.002), (c / 2, b - 0.05, 0.002), 0.018, "control_tube", f, 14)
        for y in (a + 0.035, b - 0.035): m.box((c / 2 - 0.05, y - 0.025, -0.045), (c / 2 + 0.05, y + 0.025, 0.03), 0.008, "frame", f)
    # below
    for strip in (LOW_LEFT, LOW_RIGHT): sheet(m, strip, 0, c, a0, b0, style="vent" if strip == LOW_LEFT else "plain"); sheet(m, strip, 0, c, a1, b1, style="plain" if strip == LOW_LEFT else "vent")
    # the sides
    sheet(m, LEFT, 0, l / 2, a0, 1.0, style="plain"); sheet(m, LEFT, 0, l / 2, 1.0, b0, style="handle"); sheet(m, LEFT, l / 2, l, a0, 1.0, style="handle")
    sheet(m, LEFT, l / 2, l, 1.0, b0, style="raised")
    sheet(m, LEFT, 0, 0.36, a1, b1); sheet(m, LEFT, 0.36, 0.95, a1, b1); sheet(m, LEFT, 0.95, l, a1, b1, style="handle"); sheet(m, LEFT, 0, 0.9, a2, 3.9, style="plain")
    sheet(m, LEFT, 0, 0.9, 3.9, b2, style="raised")
    x, y, wide, high = DISPLAY; low, top = y - high / 2 - 0.09 - ROOM[2][1], y + high / 2 + 0.09 - ROOM[2][1]
    sheet(m, RIGHT, 0, low, a0, b0); sheet(m, RIGHT, top, l, a0, b0)
    sheet(m, RIGHT, 0, l / 2, a1, b1, style="handle"); sheet(m, RIGHT, l / 2, l, a1, 2.43); sheet(m, RIGHT, l / 2, l, 2.43, b1, style="raised"); sheet(m, RIGHT, 0.6, l, a2, 3.9)
    sheet(m, RIGHT, 0.6, l, 3.9, b2)
    # the frames between the bays, pipes along the walls' edges
    def outline(d, z): return [(x, y, -z) for x, y in inset(ROOM, d)]
    for u in (0.28, 1.76, 3.1, 4.56):
        t, r = 0.04, 0.012
        m.loft([outline(-0.045, u - t), outline(0.028 - r, u - t), outline(0.028, u - t + r), outline(0.028, u + t - r), outline(0.028 - r, u + t), outline(-0.045, u + t)], "frame")
    for strip, v, r in ((LOW_LEFT, 0.03, 0.013), (LOW_RIGHT, c - 0.03, 0.013), (HIGH_LEFT, 0.03, 0.009), (HIGH_LEFT, 0.055, 0.006), (HIGH_RIGHT, c - 0.03, 0.009)):
        m.rod((v, 0.25, 0.018 + r), (v, end - 0.01, 0.018 + r), r, "pipe", on_strip(np.eye(4), strip, ROOM), 8)
    # handrails and prints
    f = on_strip(np.eye(4), RIGHT, ROOM); handrail(m, f, (0.68, 1.95), (0.68, 2.92)); handrail(m, on_strip(np.eye(4), CEILING, ROOM), (0.7, 0.55), (0.7, 1.5))
    handrail(m, on_strip(np.eye(4), CEILING, ROOM), (w - 0.7, 0.55), (w - 0.7, 1.5))
    label(m, np.eye(4), RIGHT, 1.0, 2.1, 0.12, 0.42, 3, section=ROOM); label(m, np.eye(4), LEFT, 1.2, 2.2, 0.12, 0.42, 2, section=ROOM)

# --- things on the walls
def wall_display(m):
    """the large display's case: a frame around it, clamps at its corners, keys below"""
    # x along the room towards the hatch, y up
    x, y, w, h = DISPLAY; f = on_strip(np.eye(4), RIGHT, ROOM) @ matrix((0, -1, 0), (1, 0, 0), (0, 0, 1), (y - ROOM[2][1], x, 0)); a, b = w / 2 + 0.075, h / 2 + 0.075
    slab(m, [(-a, -b), (a, -b), (a, b), (-a, b)], 0.012, "control_dark", f, 0.006, 0.05)
    for lo, hi in (((-a + 0.012, h / 2 + 0.004), (a - 0.012, b - 0.012)), ((-a + 0.012, -b + 0.012), (a - 0.012, -h / 2 - 0.004)), ((-a + 0.012, -h / 2 - 0.004), (-w / 2 - 0.004, h / 2 + 0.004)),
           ((w / 2 + 0.004, -h / 2 - 0.004), (a - 0.012, h / 2 + 0.004))):
        m.box((*lo, 0.0), (*hi, 0.034), 0.006, "control_dark", f)
    for sx in (-1, 1):
        for sy in (-1, 1):
            m.box((sx * (a - 0.09), sy * (b - 0.02), 0.0), (sx * (a + 0.008), sy * (b + 0.008), 0.042), 0.007, "alu", f)
            m.box((sx * (a - 0.02), sy * (b - 0.09), 0.0), (sx * (a + 0.008), sy * (b + 0.008), 0.0415), 0.007, "alu", f); bolt(m, sx * (a - 0.006), sy * (b - 0.006), 0.042, f)
    for k in range(6): key(m, f @ moved(0, 0, 0.034), -0.1 + 0.04 * k, -h / 2 - 0.034, 0.03, 0.022, "control_key", 0.006, 40 + k)
    lamp(m, f @ moved(0, 0, 0.034), 0.45, -h / 2 - 0.034, "control_green"); lamp(m, f @ moved(0, 0, 0.034), 0.475, -h / 2 - 0.034, "control_red")
def locker(m):
    """on the left wall: a small cabinet with two latches"""
    f = on_strip(np.eye(4), LEFT, ROOM) @ matrix((0, 1, 0), (-1, 0, 0), (0, 0, 1), (0.655, 2.42, 0)); w, h, d = 0.36, 0.27, 0.15          # x into the room, y up
    m.box((-w, -h, -0.03), (w, h, d), 0.014, "lacquer", f, 2)
    slab(m, [(-w + 0.012, -h + 0.012), (w - 0.012, -h + 0.012), (w - 0.012, h - 0.012), (-w + 0.012, h - 0.012)], d + 0.002, "dark", f, 0.001, 0.004, 1)
    slab(m, [(-w + 0.018, -h + 0.018), (w - 0.018, -h + 0.018), (w - 0.018, h - 0.018), (-w + 0.018, h - 0.018)], d + 0.016, "lacquer", f, 0.006, 0.016)
    for x in (-0.2, 0.2):
        m.box((x - 0.035, -h + 0.03, d + 0.014), (x + 0.035, -h + 0.085, d + 0.024), 0.004, "control_dark", f)
        m.box((x - 0.022, -h + 0.02, d + 0.02), (x + 0.022, -h + 0.075, d + 0.032), 0.005, "alu", f)
    for x in (-0.26, 0.26): m.rod((x - 0.04, h - 0.012, d + 0.01), (x + 0.04, h - 0.012, d + 0.01), 0.009, "alu", f, 10)
    picture(m, -0.17, 0.11, 0.26, 0.065, d + 0.0172, "control_prints", (0, 3), (2, 4), f)
def headset(m):
    """on its hook in the sun that comes in at the window"""
    f = on_strip(np.eye(4), RIGHT, ROOM) @ matrix((0, -1, 0), (1, 0, 0), (0, 0, 1), (1.42, 4.0, 0))          # x towards the hatch, y up, z off the wall
    m.box((-0.03, -0.045, 0), (0.03, 0.035, 0.008), 0.003, "alu", f); m.tube([(0, 0, 0), (0, -0.002, 0.05), (0, 0.004, 0.085), (0, 0.03, 0.1)], 0.007, "alu", f, 10, 5)
    [bolt(m, 0, y, 0.008, f, 0.006) for y in (-0.03, 0.022)]
    g = f @ moved(0, -0.075, 0.058) @ turned((0, 1, 0), 24); arc = lambda r, a, b, n: [(r * math.sin(math.radians(q)), r * math.cos(math.radians(q)), 0) for q in np.linspace(a, b, n)]
    p = np.array(arc(0.083, -98, 98, 21)); strap(m, p, p, 0.024, 0.005, "control_dark", g, 0.0015); q = np.array(arc(0.078, -50, 50, 13)); strap(m, q, q, 0.03, 0.009, "control_fabric", g, 0.003)
    for s in (-1, 1):
        c = g @ moved(s * 0.079, -0.03, 0) @ turned((0, 1, 0), -s * 90) @ turned((1, 0, 0), 6); scale = c @ np.diag([0.82, 1.0, 1.0, 1.0])
        m.lathe([(1e-5, -0.02), (0.026, -0.02), (0.036, -0.013), (0.038, -0.002), (0.034, 0.004)], "control_shell", scale, 20)
        m.lathe([(0.033, 0.002), (0.04, 0.006), (0.041, 0.014), (0.034, 0.021), (0.022, 0.018), (1e-5, 0.012)], "control_fabric", scale, 20)
        m.box((s * 0.082 - 0.004, -0.03, -0.008), (s * 0.082 + 0.004, 0.006, 0.008), 0.002, "alu", g)
    m.tube([(-0.095, -0.045, 0.0), (-0.098, -0.08, 0.02), (-0.075, -0.115, 0.05), (-0.035, -0.125, 0.07)], 0.0026, "control_dark", g, 6, 5)
    m.box((-0.045, -0.132, 0.062), (-0.017, -0.117, 0.078), 0.006, "rubber", g)
    # its lead, coiled, into a socket
    a, b = np.array([0.1, -0.13, 0.055]), np.array([0.16, -0.4, 0.03]); turns = 13
    coil = [a + (b - a) * t + 0.011 * np.array([math.cos(2 * math.pi * turns * t), 0, math.sin(2 * math.pi * turns * t)]) for t in np.linspace(0, 1, turns * 5 + 1)]
    start = (np.linalg.inv(f) @ g @ np.array([0.09, -0.075, 0, 1]))[:3]
    m.tube([start, (start + a) / 2 + (0.015, -0.01, 0), *coil, b + (0, -0.02, -0.005), b + (0, -0.03, -0.03)], 0.0028, "cable_black", f, 4, 1)
    m.box((0.13, -0.46, 0), (0.19, -0.4, 0.012), 0.004, "control_dark", f); m.rod((0.16, -0.43, 0.01), (0.16, -0.43, 0.03), 0.009, "alu", f, 10)
def overhead(m):
    """switches above the pilots"""
    # seen from below: x to the right, y to the window, z down
    f = moved(0, 2.3, -3.62) @ turned((1, 0, 0), 24) @ matrix((1, 0, 0), (0, 0, 1), (0, -1, 0), (0, 0, 0)); w, h = 0.42, 0.17; r = random.Random(3)
    m.box((-w, -h, -0.06), (w, h, 0.0), 0.012, "control_dark", f, 2)
    slab(m, [(-w + 0.012, -h + 0.012), (w - 0.012, -h + 0.012), (w - 0.012, h - 0.012), (-w + 0.012, h - 0.012)], 0.003, "control_desk", f, 0.002, 0.005, 1)
    for x in (-0.3, 0.3): m.rod((x, 0.02, -0.18), (x, 0.02, -0.05), 0.016, "alu", f, 10)
    for row in range(3):
        for k in range(12):
            x = (k - 5.5) * 0.062; y = -0.1 + 0.095 * row
            if row == 1 and k in (4, 5, 6, 7): guarded(m, f @ moved(0, 0, 0.003), x, y); continue
            if (row + k) % 5 == 4: knob(m, f @ moved(0, 0, 0.003), x, y, 0.013, 40 * k); continue
            toggle(m, f @ moved(0, 0, 0.003), x, y, r.random() < 0.75); picture(m, x, y + 0.028, 0.036, 0.016, 0.0042, "control_legends", (r.randrange(8), r.randrange(3)), (8, 8), f)

def room(m):
    walls(m); far_wall(m); console(m); wall_display(m); locker(m); headset(m); overhead(m)
    for k, place in enumerate(SEATS): seat(m, place, k, k == 0)
def lights():
    x, y, w, h = DISPLAY; f, _ = facet(rail(0.264, 0.753), rail(0.402, 0.957), 2)
    screen = lambda image: {"type": "box", "faces": ["+z"], "texture": {"faces": {"+z": image}}, "color": {"illuminant": "D65"}}
    return [{"name": "station's plan", "description": "The large display beside the hatch: its image spreads the light", **screen("station_control_plan.png"), "size": [w, h, 0.004], "brightness": 0.045,
             "frame": matrix((0, 0, 1), (0, 1, 0), (-1, 0, 0), (ROOM[2][0] - 0.0155, y, -x))},
            {"name": "console's display", **screen("station_control_main.png"), "size": [*MAIN, 0.004], "brightness": 0.0015, "frame": f @ moved(0, 0.123, 0.0115)},
            {"name": "lamp over the seats", "type": "tube", "radius": 0.016, "length": LAMP[1], "color": {"blackbody": 4600}, "brightness": 0.2,
             "frame": matrix((0, -1, 0), (1, 0, 0), (0, 0, 1), (0, ROOM[4][1] - 0.004, LAMP[0]))}]

GLOW = lambda r, g, b: "Ke %g %g %g\n" % (r, g, b)
MATERIALS = {   # colour, roughness (None: matte), metal, images
    "control_shell": ((0.52, 0.53, 0.54), 0.32, 0, ""),
    "control_fabric": ((0.035, 0.038, 0.046), None, 0, ""),
    "control_fabric2": ((0.022, 0.025, 0.032), None, 0, ""),
    "control_inlay": ((0.05, 0.055, 0.066), None, 0, ""),
    "control_seam": ((0.4, 0.41, 0.42), None, 0, ""),
    "control_belt": ((0.08, 0.18, 0.38), None, 0, ""),
    "control_dark": ((0.014, 0.015, 0.017), 0.4, 0, ""),
    "control_desk": ((0.03, 0.032, 0.036), None, 0, ""),
    "control_hood": ((0.018, 0.019, 0.021), None, 0, ""),
    "control_key": ((0.05, 0.053, 0.06), None, 0, ""),
    "control_tube": ((0.55, 0.56, 0.55), 0.15, 0, ""),
    "control_cyan": ((0, 0, 0), None, 0, GLOW(0.25, 1.6, 2.2)),
    "control_white": ((0.5, 0.5, 0.5), None, 0, GLOW(0.5, 0.55, 0.6)),
    "control_green": ((0, 0, 0), None, 0, GLOW(0.1, 1.8, 0.4)),
    "control_amber": ((0, 0, 0), None, 0, GLOW(2.4, 1, 0.08)),
    "control_red": ((0, 0, 0), None, 0, GLOW(3, 0.1, 0.05)),
    "control_strip": ((0, 0, 0), None, 0, GLOW(0.5, 0.9, 1.1)),
    "control_displays": ((0.004, 0.004, 0.005), None, 0, "map_Ke station_control_displays.png\nKe 1 1 1\n"),
    "control_legends": ((0.05, 0.053, 0.06), None, 0, "map_Ke station_control_legends.png\nKe 1 1 1\n"),
    "control_prints": ((0.8, 0.8, 0.8), None, 0, "map_Kd station_control_prints.png\n"),
}

# --- the images
CYAN, PALE, BLUE, DEEP, RED, AMBER, GREEN, BLACK = (86, 206, 240), (196, 240, 252), (26, 104, 168), (8, 34, 54), (255, 56, 34), (255, 178, 60), (90, 230, 150), (2, 5, 10)
LAND = [          # the continents, roughly: longitude, latitude
    [(-166, 66), (-156, 71), (-128, 70), (-108, 68), (-94, 70), (-94, 60), (-82, 55), (-79, 52), (-77, 61), (-65, 60), (-56, 52), (-66, 45), (-70, 42), (-76, 35), (-81, 30),
     (-80, 25), (-84, 30), (-97, 27), (-97, 20), (-88, 21), (-88, 16), (-83, 10), (-78, 8), (-86, 11), (-95, 15), (-105, 20), (-112, 28), (-117, 33), (-124, 40), (-124, 48),
     (-135, 58), (-150, 60), (-162, 56), (-158, 60)],
    [(-55, 60), (-44, 60), (-22, 70), (-20, 80), (-35, 83), (-60, 82), (-70, 77), (-54, 70)],
    [(-78, 8), (-72, 12), (-60, 9), (-50, 1), (-35, -6), (-39, -16), (-48, -26), (-57, -36), (-65, -42), (-68, -53), (-74, -52), (-73, -38), (-70, -20), (-80, -6), (-80, 1)],
    [(-6, 35), (10, 37), (11, 33), (20, 31), (32, 31), (36, 24), (43, 12), (51, 12), (42, -1), (40, -12), (35, -20), (32, -28), (26, -34), (18, -34), (12, -17), (13, -6), (9, 4),
     (-5, 5), (-13, 9), (-17, 15), (-16, 22), (-10, 30)],
    [(-9, 43), (-9, 37), (-2, 37), (3, 42), (9, 44), (16, 38), (18, 40), (13, 45), (19, 42), (23, 37), (27, 41), (36, 37), (35, 31), (43, 13), (52, 16), (59, 22), (51, 25),
     (50, 30), (57, 26), (67, 25), (73, 19), (77, 8), (80, 15), (88, 22), (94, 17), (98, 8), (103, 1), (101, 13), (106, 9), (109, 14), (107, 21), (117, 24), (122, 31), (119, 38),
     (126, 34), (129, 38), (131, 43), (140, 50), (142, 58), (155, 59), (163, 60), (179, 65), (178, 69), (150, 72), (130, 73), (105, 78), (80, 73), (68, 69), (55, 69), (42, 67),
     (30, 71), (15, 69), (5, 62), (8, 58), (12, 56), (18, 59), (22, 65), (24, 60), (20, 55), (10, 54), (3, 51), (-4, 48), (-1, 44)],
    [(114, -22), (122, -18), (130, -12), (137, -12), (140, -17), (142, -11), (146, -19), (153, -27), (150, -37), (143, -39), (137, -34), (129, -32), (116, -35)],
    [(-5, 50), (1, 52), (-3, 58), (-6, 56)],
    [(131, 32), (140, 36), (142, 43), (139, 39)],
    [(95, 5), (105, -5), (103, 0)],
    [(109, 1), (117, 6), (116, -3), (111, -2)],
    [(132, -1), (141, -3), (150, -10), (140, -8)],
    [(44, -24), (49, -13), (50, -17), (47, -25)],
    [(172, -35), (178, -38), (168, -46)],
]
def images(folder):
    from PIL import Image, ImageDraw, ImageFont
    S = 2          # drawn twice as large
    class Sheet:
        def __init__(self, w, h, color=BLACK): self.w, self.h = w, h; self.image = Image.new("RGB", (w * S, h * S), color); self.d = ImageDraw.Draw(self.image)
        def box(self, x0, y0, x1, y1, fill=None, line=None, width=2, r=0): self.d.rounded_rectangle([x0 * S, y0 * S, x1 * S, y1 * S], r * S, fill=fill, outline=line, width=int(width * S))
        def line(self, points, fill, width=2): self.d.line([(x * S, y * S) for x, y in points], fill=fill, width=int(width * S), joint="curve")
        def shape(self, points, fill, line=None, width=2): self.d.polygon([(x * S, y * S) for x, y in points], fill=fill); line and self.line(list(points) + [points[0], points[1]], line, width)
        def text(self, x, y, text, size, fill=CYAN, anchor="lm"): self.d.text((x * S, y * S), text, fill=fill, font=ImageFont.load_default(size * S), anchor=anchor)
        def arc(self, x, y, r, a, b, fill, width=2): self.d.arc([(x - r) * S, (y - r) * S, (x + r) * S, (y + r) * S], a, b, fill=fill, width=int(width * S))
        def disc(self, x, y, r, fill): self.d.ellipse([(x - r) * S, (y - r) * S, (x + r) * S, (y + r) * S], fill=fill)
        def save(self, name): self.image.resize((self.w, self.h), Image.LANCZOS).save(f"{folder}/station_control_{name}.png", optimize=True)
        def gauge(self, x, y, r, value, name, text, color=CYAN, width=10):
            self.arc(x, y, r, 135, 405, DEEP, width); self.arc(x, y, r, 135, 135 + 270 * value, color, width); self.text(x, y - 2, text, r * 0.52, PALE if color != RED else (255, 200, 190), "mm")
            self.text(x, y + r * 0.72, name, r * 0.36, color, "mm")
        def world(self, x, y, w, h, grid=True, fill=(12, 66, 104), line=BLUE):
            at = lambda lon, lat: (x + (lon + 180) / 360 * w, y + (84 - lat) / 144 * h)
            if grid: [self.line([at(a, 84), at(a, -60)], DEEP, 1) for a in range(-180, 181, 30)]; [self.line([at(-180, b), at(180, b)], DEEP, 1) for b in range(-60, 85, 24)]
            for land in LAND: self.shape([at(*p) for p in land], fill, line, 1.5)
            return at
        def track(self, at, turns, colors, width=4):
            """orbits over the map, each a turn of the planet's further; the first through Sicily is 0.917"""
            for k, color in zip(turns, colors):
                run = []
                for q in np.radians(np.linspace(0, 360, 181)):
                    lat = math.degrees(math.asin(0.784 * math.sin(q))); lon = math.degrees(math.atan2(0.621 * math.sin(q), math.cos(q))) - 22.9 * (q / 2 / math.pi + k); lon = (lon + 180) % 360 - 180
                    if run and abs(lon - run[-1][0]) > 90:
                        if len(run) > 1: self.line([at(*p) for p in run], color, width)
                        run = []
                    run.append((lon, lat))
                self.line([at(*p) for p in run], color, width)
    # the station's plan
    s = Sheet(1024, 744); s.box(0, 0, 1024, 58, (18, 88, 128)); s.text(22, 29, "STATION  /  OVERVIEW", 30, PALE); s.text(1002, 29, "04:17:52", 30, PALE, "rm")
    for x in range(20, 700, 34): s.line([(x, 76), (x, 420)], DEEP, 1)
    for y in range(76, 421, 34): s.line([(20, y), (680, y)], DEEP, 1)
    # along leg B, to its right
    turn = math.radians(28); k = 32.0; bend = np.array([330.0, 226.0]); ax, ay = np.array([math.cos(turn), math.sin(turn)]), np.array([-math.sin(turn), math.cos(turn)])
    leg = lambda u, v: tuple(bend + k * (u * ax + v * ay))
    def module(points, name, at, fill, line, text=PALE, size=21): s.shape(points, fill, line, 5); s.text(*at, name, size, text, "mm")
    fill = (12, 72, 112); hull = lambda u0, u1, v0, v1: [leg(u0, v0), leg(u1, v0), leg(u1, v1), leg(u0, v1)]
    a = lambda u, v: (bend[0] + k * u, bend[1] + k * v)
    s.shape([a(-7.4, -1.1), a(-6.7, -1.1), a(-6.7, 1.1), a(-7.4, 1.1)], DEEP, CYAN, 4)          # the airlock
    for x in (-5.6, -4.3): [s.box(*a(x, q), *a(x + 0.75, q + 2.6), DEEP, BLUE, 3) for q in (-3.95, 1.35)]; s.line([a(x + 0.37, -1.35), a(x + 0.37, 1.35)], BLUE, 4)
    module([a(-6.6, -1.05), a(-0.15, -1.05), a(-0.15, 1.05), a(-6.6, 1.05)], "CORRIDOR", a(-3.4, 0), fill, CYAN)
    module(hull(1.35, 3.85, -5.4, -1.2), "CONTROL", leg(2.6, -3.3), (22, 118, 170), PALE, (255, 255, 255), 17); module(hull(2.6, 5.1, 1.2, 4.6), "LAB", leg(3.85, 2.9), fill, CYAN)
    module([a(-0.1, -1.05), a(0.25, -1.0), leg(0.35, -1.05), leg(0.35, 1.05), a(-0.1, 1.05)], "", (0, 0), DEEP, CYAN); module(hull(0.4, 5.3, -1.05, 1.05), "", (0, 0), fill, CYAN)
    module(hull(5.45, 9.0, -1.65, 1.65), "STORAGE", leg(7.2, 0), (196, 26, 14), (255, 110, 84), (255, 236, 230), 22); p = leg(7.6, -3.9); s.text(p[0], p[1] - 14, "SEALED", 24, RED, "mm")
    s.text(p[0], p[1] + 14, "82.1 kPa", 24, RED, "mm")
    # gauges, an alarm
    s.box(700, 76, 1004, 156, (150, 18, 10), (255, 90, 64), 4, 8); s.text(852, 104, "PRESSURE LOW", 28, (255, 236, 230), "mm"); s.text(852, 136, "STORAGE MODULE", 20, (255, 190, 176), "mm")
    for (x, y), v, n, t, c in zip(((776, 232), (928, 232), (776, 362), (928, 362)), (0.72, 0.38, 0.55, 0.21), ("O2", "CO2", "POWER", "PRESSURE"), ("20.9", "0.4", "61", "82"), (CYAN, CYAN, AMBER,
           RED)):
        s.gauge(x, y, 52, v, n, t, c, 11)
    # the orbit
    s.box(20, 440, 700, 728, (3, 14, 24), BLUE, 2); at = s.world(24, 444, 672, 280); s.track(at, (1.917, 0.917), (BLUE, PALE), 5); here = (14.0, 38.0); x, y = at(*here)
    s.disc(x, y, 15, (255, 255, 255)); s.disc(x, y, 9, RED)
    for k, (n, v, t, c) in enumerate((("ALT", 0.78, "350 km", CYAN), ("BATT", 0.44, "44 %", AMBER), ("TEMP", 0.6, "17.4", CYAN), ("H2O", 0.86, "86 %", CYAN), ("LINK", 0.12, "LOST", RED))):
        y = 462 + 58 * k; s.text(720, y - 8, n, 22, c); s.text(1002, y - 8, t, 22, PALE if c != RED else RED, "rm"); s.box(720, y + 10, 1002, y + 24, DEEP)
        s.box(720, y + 10, 720 + 282 * v, y + 24, c)
    s.save("plan")
    # the console's middle: the attitude over the planet, a tape on either side
    s = Sheet(640, 256); s.shape([(0, 168), (640, 112), (640, 256), (0, 256)], (6, 46, 88)); s.line([(0, 168), (640, 112)], PALE, 3)
    for k in range(-3, 4): c = np.array([320 + 5 * k, 140 + 34 * k]); w = 60 if k % 2 == 0 else 32; s.line([c - (w, -w * 0.0875), c + (w, -w * 0.0875)], CYAN if k else PALE, 2)
    s.line([(236, 128), (292, 128), (306, 142)], AMBER, 5); s.line([(404, 128), (348, 128), (334, 142)], AMBER, 5); s.disc(320, 128, 4, AMBER); s.arc(320, 128, 108, 210, 330, CYAN, 3)
    s.shape([(320, 22), (312, 36), (328, 36)], PALE)
    for x, v, n in ((16, "7.69", "km/s"), (534, "350", "km")):
        s.box(x, 14, x + 90, 242, (3, 12, 20), BLUE, 2); [s.line([(x + 66, 28 + 20 * k), (x + 88, 28 + 20 * k)], CYAN, 2) for k in range(11)]; s.box(x - 2, 108, x + 92, 148, (14, 74, 108), PALE, 2)
        s.text(x + 45, 122, v, 24, PALE, "mm"); s.text(x + 45, 140, n, 13, CYAN, "mm")
    s.text(128, 236, "ATT HOLD", 18, GREEN); s.text(512, 236, "RCS A", 18, AMBER, "rm"); s.save("main")
    # the other displays: 4 x 2 cells
    r = random.Random(8); w, h = 256, 170; s = Sheet(1024, 340)
    def cell(i, j, title, alarm=False): x, y = i * w, j * h; s.box(x, y, x + w - 1, y + 22, (120, 16, 10) if alarm else (14, 66, 96)); s.text(x + 8, y + 11, title, 14, PALE); return x, y
    x, y = cell(0, 0, "NAV"); at = s.world(x + 4, y + 28, w - 8, h - 34, True); s.track(at, (1.917, 0.917), (BLUE, PALE), 2); a = at(14, 38); s.disc(*a, 6, RED)
    x, y = cell(1, 0, "ALERTS", True)
    for k, (n, c) in enumerate((("PRESS LOW  STORAGE", RED), ("LINK LOST  KU-BAND", RED), ("POWER BUS B  61 %", AMBER), ("LAMPS  50 %", AMBER), ("CREW  0 / 2", RED), ("HATCH 3  OPEN", AMBER))):
        s.box(x + 8, y + 30 + 23 * k, x + 20, y + 44 + 23 * k, c); s.text(x + 28, y + 37 + 23 * k, n, 15, c)
    x, y = cell(2, 0, "ECLSS")
    for k, (n, v, c) in enumerate((("O2", 0.72, CYAN), ("N2", 0.8, CYAN), ("CO2", 0.3, GREEN), ("H2O", 0.86, CYAN), ("P", 0.4, RED), ("T", 0.58, CYAN))):
        p = x + 16 + 40 * k; s.box(p, y + 34, p + 24, y + 144, DEEP); s.box(p, y + 144 - 110 * v, p + 24, y + 144, c); s.text(p + 12, y + 156, n, 13, CYAN, "mm")
    x, y = cell(3, 0, "POWER")
    for k, (c, base) in enumerate(((CYAN, 60), (AMBER, 90), (GREEN, 120))):
        s.line([(x + 10 + 6 * i, y + base + (18 * math.sin(i * 0.3 + k) if i < 26 or k != 1 else 34) + r.gauss(0, 2)) for i in range(40)], c, 2)
    s.line([(x + 8, y + 30), (x + 8, y + 160), (x + 248, y + 160)], BLUE, 2)
    x, y = cell(0, 1, "RCS"); c = (x + 88, y + 96); [s.arc(*c, q, 0, 360, BLUE, 2) for q in (22, 42, 62)]; s.line([(c[0] - 66, c[1]), (c[0] + 66, c[1])], BLUE, 1)
    s.line([(c[0], c[1] - 66), (c[0], c[1] + 66)], BLUE, 1); s.disc(c[0] + 14, c[1] - 20, 6, AMBER)
    for k in range(8): s.box(x + 172, y + 32 + 16 * k, x + 172 + r.randrange(20, 74), y + 42 + 16 * k, CYAN if k != 3 else RED)
    x, y = cell(1, 1, "COMMS")
    for k in range(3): s.line([(x + 10 + 2 * i, y + 48 + 34 * k + (math.sin(i * 0.7) * r.uniform(0, 13) if k < 2 else 0)) for i in range(118)], (CYAN, CYAN, RED)[k], 1.5)
    s.text(x + 128, y + 146, "NO CARRIER", 20, RED, "mm"); s.save("displays")
    # the keys' legends: 8 x 8 cells
    s = Sheet(512, 256, (0, 0, 0))
    names = "ATT RCS NAV COM PWR ENV SYS AUX F1 F2 F3 F4 F5 F6 F7 F8 7 8 9 4 5 6 1 2 PUMP FAN HTR VLV BUS A B C CAB LAB STO AIR N2 O2 H2O CO2 ARM FIRE DUMP SEP MODE HOLD FREE AUTO ACK CLR ENT ESC UP DN LT RT + - 0 . OK NO SET RUN".split()
    for k, n in enumerate(names[:64]):
        c = PALE if k < 24 else (GREEN, CYAN, AMBER)[k % 3] if k < 40 else (RED if k < 44 else AMBER if k < 48 else CYAN)
        s.text(k % 8 * 64 + 32, k // 8 * 32 + 16, n, 24 if len(n) < 4 else 19, c, "mm")
    s.save("legends")
    # prints: the seats' numbers (4 x 4 cells), plates (2 x 4)
    ground, ink = (205, 208, 207), (28, 30, 33); s = Sheet(512, 384, ground)
    for k in range(2): s.box(k * 128 + 10, 10, k * 128 + 26, 86, (20, 70, 150)); s.text(k * 128 + 74, 48, "12"[k], 84, ink, "mm")
    for (i, j), t, c in (((0, 2), "RIB 03  L", (20, 70, 150)), ((1, 2), "RIB 03  R", (20, 70, 150)), ((0, 3), "MEDICAL", (190, 30, 24)), ((1, 3), "PULL TO RELEASE", (200, 70, 20))):
        x, y = i * 256, j * 96; s.box(x + 8, y + 10, x + 26, y + 86, c); s.text(x + 40, y + 48, t, 40 if len(t) < 10 else 24, ink)
    s.save("prints")
