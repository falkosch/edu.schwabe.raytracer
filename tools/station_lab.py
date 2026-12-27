# The Space Station scene's small laboratory: a workbench along the right wall with a glove box that lights the room, a
# microscope, a flask and vials in clips, equipment racks with an incubator on the left, a sample freezer, gas canisters
# and a tank in the far wall. make_station_models.py builds it with station_kit.py. Needs numpy, the images Pillow too.
#
# Metres, in the room's frame: x to the right when entering, y up from the floor, z back to the corridor.
import math, os
import numpy as np
from station_kit import *

DOOR = 80                                   # degrees
HOME = np.eye(4)
FAR = 4.3                                   # the far wall's face, its niches reach on to the room's end
BAYS = [(WALL, 1.66), (1.66, 3.04), (3.04, FAR)]
RACK_X, RACK_NEAR, RACK_TOP = -1.17, 1.72, 1.93        # the racks' front, their side towards the hatch (along the room), their top
BENCH_X, BENCH_Y, BENCH_NEAR, CABINET_X = 0.8, 0.94, 0.72, 0.95   # the workbench's front edge and top, its near end, the cabinets' front below it
BOX_NEAR, BOX_FAR = 2.42, 3.72              # the glove box along the room
BOX_SILL, BOX_HEAD = np.array([0.74, 1.06]), np.array([1.02, 1.66])                     # its pane's lower and upper edge: (x, y)
BOX_BACK, BOX_TOP = 1.5, 1.76
PORT_R, PORT_AT, PORT_Y = 0.094, 0.27, -0.04           # the glove ports: radius, to both sides of the pane's middle, below it
FREEZER, FREEZER_R = (-0.15, 1.2), 0.42
TANK, TANK_R = np.array([0.73, 1.34, -4.41]), 0.2
FLASK, FLASK_SIZE = np.array([0.95, 1.215, -2.1]), 0.095
VIALS, VIAL_STEP, VIAL_R, VIAL_H = np.array([1.13, 0, -2.2]), 0.052, 0.0165, 0.105       # the rack's first vial, the next one's distance along x
VIAL_ROWS = (0.985, 1.155)                  # the vials' bottoms
INCUBATOR, INCUBATOR_R = (2.062, 1.29), 0.215          # along the room, up

LEFTWARDS = matrix((0, 0, -1), (0, 1, 0), (1, 0, 0), (RACK_X, 0, 0))                      # the racks' fronts: x along the room from the hatch, y up, z into the room
RIGHTWARDS = matrix((0, 0, 1), (0, 1, 0), (-1, 0, 0), (CABINET_X, 0, 0))                  # the cabinets' fronts: x back to the hatch
_up = unit((*(BOX_HEAD - BOX_SILL), 0)); PANE_LONG, PANE_HIGH = BOX_FAR - BOX_NEAR - 0.05, float(np.linalg.norm(BOX_HEAD - BOX_SILL))
PANE = matrix((0, 0, 1), _up, np.cross((0, 0, 1), _up), (*(BOX_SILL + BOX_HEAD) / 2, -(BOX_NEAR + BOX_FAR) / 2))    # its pane's middle: x back to the hatch, y up the slope, z out to the hands
LAMP = matrix(np.cross((0.62, 0.78, 0), (0, 0, 1)) / math.hypot(0.62, 0.78), unit((0.62, 0.78, 0)), (0, 0, 1), (1.37, 1.655, -(BOX_NEAR + BOX_FAR) / 2))

def upright(x, y, z): return matrix((1, 0, 0), (0, 0, -1), (0, 1, 0), (x, y, z))        # for what is turned around the vertical

# --- parts
def block(m, lo, hi, r, material, frame=None):
    """a box with cut edges (44 facets, a quarter of the kit's box), without for r = 0"""
    lo, hi = np.minimum(lo, hi).astype(float), np.maximum(lo, hi).astype(float); c, h = (lo + hi) / 2, (hi - lo) / 2; r = min(r, *(h * 0.98)); points, at, faces = [], {}, []
    for s in np.ndindex(2, 2, 2):
        sign = np.array(s) * 2 - 1
        for a in range(3): q = sign * (h - r); q[a] = sign[a] * h[a]; at[s, a] = len(points); points.append(c + q)
    def add(*corners):
        n = np.cross(points[corners[1]] - points[corners[0]], points[corners[2]] - points[corners[0]]); faces.append(corners if n @ (points[corners[0]] + points[corners[2]] - 2 * c) > 0 else corners[::-1])
    for a in range(3):
        b, d = (a + 1) % 3, (a + 2) % 3
        for i in (0, 1):
            corner = lambda j, k: tuple({a: i, b: j, d: k}[q] for q in range(3)); add(*(at[corner(j, k), a] for j, k in ((0, 0), (1, 0), (1, 1), (0, 1))))
            if r > 0:                                                                       # the edges along d between the faces of a and b
                for j in (0, 1): add(at[corner(j, 0), a], at[corner(j, 1), a], at[corner(j, 1), b], at[corner(j, 0), b])
    if r > 0:
        for s in np.ndindex(2, 2, 2): add(at[s, 0], at[s, 1], at[s, 2])
    m.add(points, faces, material, frame)
def lathe(m, profile, material, frame=None, steps=32):
    """the kit's lathe, but an end on the axis is one flat facet, not a fan of slivers"""
    a, b = (1 if profile[0][0] < 1e-4 else 0), len(profile) - (1 if profile[-1][0] < 1e-4 else 0); rings = [circle(r, z, steps) for r, z in profile[a:b]]; m.loft(rings, material, frame)
    if a: m.add(rings[0], [list(range(steps))[::-1]], material, frame)
    if b < len(profile): m.add(rings[-1], [list(range(steps))], material, frame)
def rod(m, a, b, r, material, frame=None, steps=12, bevel=0.0):
    a, b = np.asarray(a, float), np.asarray(b, float); l = np.linalg.norm(b - a); z = (b - a) / l; x = unit(np.cross(z, (0, 1, 0) if abs(z[1]) < 0.9 else (1, 0, 0))); g = matrix(x, np.cross(z, x), z, a)
    lathe(m, [(0, 0), (r - bevel, 0), (r, bevel), (r, l - bevel), (r - bevel, l), (0, l)] if bevel else [(0, 0), (r, 0), (r, l), (0, l)], material, g if frame is None else frame @ g, steps)
def inset(polygon, d):
    out = []
    for i in range(len(polygon)):
        a, b, c = (np.array(polygon[(i + k) % len(polygon)], float) for k in (-1, 0, 1)); e, g = unit(b - a), unit(c - b)
        n1, n2 = np.array([-e[1], e[0]]), np.array([-g[1], g[0]]); s = unit(n1 + n2); out.append(tuple(b + s * d / np.dot(s, n1)))
    return out
def rounded(polygon, r, steps=5):
    """a polygon's corners as arcs"""
    inner, out = inset(polygon, r), []
    for i, c in enumerate(inner):
        a, b, d = (np.array(polygon[(i + k) % len(polygon)], float) for k in (-1, 0, 1)); e, g = unit(b - a), unit(d - b)
        s, t = math.atan2(-e[0], e[1]), math.atan2(-g[0], g[1]); t += 2 * math.pi if t < s else 0
        out += [(c[0] + r * math.cos(s + (t - s) * k / steps), c[1] + r * math.sin(s + (t - s) * k / steps)) for k in range(steps + 1)]
    return out
def around_hole(polygon, hole, center):
    """for each point of the hole's outline the one of the polygon in its direction, the polygon's corners among them"""
    c = np.array(center, float); out = []
    for p in hole:
        d = np.array(p) - c; best = 1e9
        for i in range(len(polygon)):
            a, b = np.array(polygon[i]) - c, np.array(polygon[(i + 1) % len(polygon)]) - c; e = b - a; k = d[0] * e[1] - d[1] * e[0]
            if abs(k) > 1e-12:
                t = (a[0] * e[1] - a[1] * e[0]) / k; s = (a[0] * d[1] - a[1] * d[0]) / k
                if t > 0 and -1e-6 <= s <= 1 + 1e-6: best = min(best, t)
        out.append(tuple(c + d * best))
    for q in polygon: out[min(range(len(out)), key=lambda k: math.dist(out[k], q))] = tuple(q)
    return out
def at_depth(outline, z): return [(x, y, z) for x, y in outline]
def slab(m, frame, polygon, material, thick=0.03, bevel=0.005):
    m.loft([at_depth(polygon, -thick), at_depth(polygon, -bevel), at_depth(inset(polygon, bevel), 0)], material, frame, caps=True)
def rectangle(x0, x1, y0, y1, gap=0.0): return [(x0 + gap, y0 + gap), (x1 - gap, y0 + gap), (x1 - gap, y1 - gap), (x0 + gap, y1 - gap)]
def bolt(m, frame, x, y, r=0.007, z=0.0): lathe(m, [(r, z - 0.001), (r * 0.8, z + 0.003), (1e-5, z + 0.003)], "screw", frame @ moved(x, y, 0), 6)
def plate(m, frame, x0, x1, y0, y1, material="panel", bolts=True, thick=0.03, gap=GAP / 2):
    block(m, (x0 + gap, y0 + gap, -thick), (x1 - gap, y1 - gap, 0), 0.006, material, frame)
    if bolts:
        for x in (x0 + 0.028, x1 - 0.028):
            for y in (y0 + 0.028, y1 - 0.028): bolt(m, frame, x, y)
def printed(m, frame, x, y, w, cell, z=0.0012):
    """one of the atlas' prints (4 x 8, each 4 : 1), its middle at x, y"""
    a, b, h = cell % 4 / 4, 1 - (cell // 4 + 1) / 8, w / 4
    m.quad([(x - w / 2, y - h / 2, z), (x + w / 2, y - h / 2, z), (x + w / 2, y + h / 2, z), (x - w / 2, y + h / 2, z)], "lab_prints", frame, (a + 0.002, b + 0.004, a + 0.248, b + 0.121))
def display(m, frame, x, y, w, h, pixels, z=0.004, bezel=0.012):
    """a part of the glowing atlas (1024 x 512 pixels) in a dark bezel"""
    x0, y0, x1, y1 = pixels; block(m, (x - w / 2 - bezel, y - h / 2 - bezel, -0.005), (x + w / 2 + bezel, y + h / 2 + bezel, z - 0.001), 0.003, "frame", frame)
    m.quad([(x - w / 2, y - h / 2, z), (x + w / 2, y - h / 2, z), (x + w / 2, y + h / 2, z), (x - w / 2, y + h / 2, z)], "lab_glow", frame, (x0 / 1024, 1 - y1 / 512, x1 / 1024, 1 - y0 / 512))
def led(m, frame, x, y, colour, r=0.0045): lathe(m, [(r, -0.001), (r * 0.8, 0.004), (0, 0.004)], "lab_led_" + colour, frame @ moved(x, y, 0), 6)
def pull(m, frame, x, y, w=0.11):
    """a drawer's handle: a dark trough and a bar"""
    block(m, (x - w / 2, y - 0.017, -0.01), (x + w / 2, y + 0.017, 0.0012), 0, "dark", frame); block(m, (x - w / 2 + 0.008, y - 0.006, 0.002), (x + w / 2 - 0.008, y + 0.006, 0.013), 0, "alu", frame)
def drawer(m, frame, x0, x1, y0, y1, cell=None, bolts=False):
    plate(m, frame, x0, x1, y0, y1, bolts=bolts); w = x1 - x0; pull(m, frame, x1 - min(0.1, w * 0.32), (y0 + y1) / 2, min(0.11, w * 0.42))
    if cell is not None: printed(m, frame, x0 + 0.022 + min(0.16, w * 0.32) / 2, (y0 + y1) / 2, min(0.16, w * 0.32), cell)
def locker(m, frame, x0, x1, y0, y1, cell=None):
    """a door with a raised middle, two latches and its hinges"""
    plate(m, frame, x0, x1, y0, y1); block(m, (x0 + 0.06, y0 + 0.055, -0.01), (x1 - 0.06, y1 - 0.055, 0.01), 0.007, "panel", frame)
    for y in (y0 + (y1 - y0) * 0.3, y0 + (y1 - y0) * 0.7):
        block(m, (x1 - 0.047, y - 0.02, -0.005), (x1 - 0.017, y + 0.02, 0.012), 0, "frame", frame); block(m, (x1 - 0.043, y - 0.006, 0.01), (x1 - 0.005, y + 0.006, 0.019), 0, "alu", frame)
        rod(m, (x0 + 0.004, y - 0.03, 0.002), (x0 + 0.004, y + 0.03, 0.002), 0.007, "alu", frame, 8)
    if cell is not None: printed(m, frame, (x0 + x1) / 2, y1 - 0.09, 0.16, cell, 0.0112)
def grille(m, frame, x0, x1, y0, y1, n, deep):
    """a dark opening with slats across"""
    block(m, (x0, y0, -0.01), (x1, y1, 0.002), 0, "dark", frame)
    for k in range(n): block(m, (x0 + 0.01, -0.003, -deep), (x1 - 0.01, 0.003, deep), 0, "frame", frame @ moved(0, y0 + (y1 - y0) * (k + 0.5) / n, deep * 0.55) @ turned((1, 0, 0), 38))
def vent(m, frame, x0, x1, y0, y1, n=8): plate(m, frame, x0, x1, y0, y1); grille(m, frame, x0 + 0.07, x1 - 0.07, y0 + 0.05, y1 - 0.05, n, 0.013)
def handrail(m, frame, a, b, z=0.075):
    """the station's blue rail from a to b (in the frame's plane) on two feet"""
    ends = np.array([(*a, z), (*b, z)], float); l = np.linalg.norm(ends[1] - ends[0]); x = (ends[1] - ends[0]) / l; g = frame @ matrix(x, np.cross((0, 0, 1), x), (0, 0, 1), ends[0])
    block(m, (0, -0.017, -0.009), (l, 0.017, 0.009), 0.008, "rail", g)
    for t in (0.03, l - 0.03):
        block(m, (t - 0.026, -0.024, -0.016), (t + 0.026, 0.024, 0.014), 0.006, "alu", g); block(m, (t - 0.012, -0.013, -z), (t + 0.012, 0.013, -0.012), 0.004, "alu", g)
        block(m, (t - 0.03, -0.022, -z - 0.002), (t + 0.03, 0.022, -z + 0.006), 0.003, "alu", g)
def limb(m, points, radii, material, frame=None, flat=1.0, wide=(0, 0, 1), steps=12, fine=4, inside=False, caps=True):
    """a round thing of changing radius along a smooth curve, flatter across 'wide' by the factor; inside: seen from within"""
    p = np.asarray(points, float); r = np.asarray(radii, float); p = np.vstack([2 * p[0] - p[1], p, 2 * p[-1] - p[-2]]); r = np.concatenate([[r[0]], r, [r[-1]]]); line, size = [], []
    for i in range(1, len(p) - 2):
        for k in range(fine):
            t = k / fine
            spline = lambda q: 0.5 * (2 * q[i] + (q[i + 1] - q[i - 1]) * t + (2 * q[i - 1] - 5 * q[i] + 4 * q[i + 1] - q[i + 2]) * t * t + (3 * q[i] - q[i - 1] - 3 * q[i + 1] + q[i + 2]) * t ** 3)
            line.append(spline(p)); size.append(max(1e-4, spline(r)))
    line.append(p[-2]); size.append(max(1e-4, r[-2])); rings = []
    for i, q in enumerate(line):
        way = unit(line[min(i + 1, len(line) - 1)] - line[max(i - 1, 0)]); x = unit(np.asarray(wide, float) - way * np.dot(wide, way)); y = np.cross(way, x)
        rings.append([q + size[i] * (math.cos(2 * math.pi * k / steps) * x + flat * math.sin(2 * math.pi * k / steps) * y) for k in range(steps)])
    m.loft([ring[::-1] for ring in rings] if inside else rings, material, frame, caps=caps and not inside)
    if inside: m.add(rings[-1], [list(range(steps))[::-1]], material, frame)

# --- the shell: the corridor's panels, frames, lamps' trays and pipes
def shell(m):
    for strip in range(8):
        l = length_of(strip, ROOM); f = on_strip(HOME, strip, ROOM)
        m.quad([(-0.03, WALL - 0.05, -0.05), (l + 0.03, WALL - 0.05, -0.05), (l + 0.03, -ROOM_END + 0.06, -0.05), (-0.03, -ROOM_END + 0.06, -0.05)], "dark", f)
    m.add(at_depth(inset(ROOM, -0.055), ROOM_END - 0.05), [list(range(8))], "dark")
    for b, (u0, u1) in enumerate(BAYS):
        a, z = u0 + 0.045, u1 - (0.045 if b < 2 else 0.01); middle = (u0 + u1) / 2
        def side(strip, v0, v1, material="panel", style="plain", bolts=True, u=(a, z)):
            f = on_strip(HOME, strip, ROOM); plate(m, f, v0, v1, *u, material, bolts, gap=GAP); x, y = (v0 + v1) / 2, (u[0] + u[1]) / 2
            if style == "raised": block(m, (v0 + 0.1, u[0] + 0.1, -0.01), (v1 - 0.1, u[1] - 0.1, 0.012), 0.008, material, f)
            if style == "vent": grille(m, f, max(x - 0.19, v0 + 0.09), min(x + 0.19, v1 - 0.09), y - 0.3, y + 0.3, 7, 0.016)
            if style == "handle": pull(m, f @ turned((0, 0, 1), 90), y, -x, 0.15)
        l = length_of(FLOOR, ROOM)
        for k in range(2): side(FLOOR, k * l / 2, (k + 1) * l / 2, "floor"); side(CEILING, k * l / 2, (k + 1) * l / 2, style=("raised", "vent", "plain")[(b + 2 * k) % 3])
        l = length_of(LOW_LEFT, ROOM); side(LOW_LEFT, 0, l, style="vent" if b == 0 else "plain", bolts=b == 0); side(LOW_RIGHT, 0, l, style="vent" if b == 0 else "plain", bolts=b == 0)
        side(RIGHT, 0, 0.54, bolts=b == 0); side(RIGHT, 0.54, 1.5, style=("raised", "plain", "plain")[b])
        if b == 0: side(LEFT, 0, 0.75, style="plain"); side(LEFT, 0.75, 1.5, style="handle")
        for strip in (HIGH_LEFT, HIGH_RIGHT):                                               # a lamp's tray between two plates
            lamp = 0.36; f = on_strip(HOME, strip, ROOM); p, q = (0.17, middle - lamp + 0.01), (l - 0.17, middle + lamp - 0.01)
            for u in ((a, middle - lamp), (middle + lamp, z)): side(strip, 0, l, "lacquer", u=u)
            block(m, (0.011, p[1], -0.03), (p[0], q[1], 0), 0.006, "lacquer", f); block(m, (q[0], p[1], -0.03), (l - 0.011, q[1], 0), 0.006, "lacquer", f)
            m.quad([(p[0], p[1], -0.046), (q[0], p[1], -0.046), (q[0], q[1], -0.046), (p[0], q[1], -0.046)], "tray", f)
            for y in (p[1] + 0.025, q[1] - 0.025): block(m, (l / 2 - 0.05, y - 0.025, -0.045), (l / 2 + 0.05, y + 0.025, 0.03), 0.008, "frame", f)
            if (b, strip) != (2, HIGH_LEFT): rod(m, (l / 2, p[1] + 0.05, 0.002), (l / 2, q[1] - 0.05, 0.002), 0.018, "lab_tube_off", f, 10)
    r = 0.012                                                                               # the frames between the bays, the first and the last half in the wall
    for u, w0, w1 in ((WALL, 0.0, 0.04), (BAYS[0][1], 0.04, 0.04), (BAYS[1][1], 0.04, 0.04)):
        ring = lambda d, at: at_depth(inset(ROOM, d), -at)
        m.loft([ring(-0.05, u - w0), ring(0.028 - r, u - w0), ring(0.028, u - w0 + r), ring(0.028, u + w1 - r), ring(0.028 - r, u + w1), ring(-0.05, u + w1)], "frame")
    for strip, at, r in ((LOW_LEFT, 0.03, 0.013), (LOW_RIGHT, l - 0.03, 0.013), (HIGH_LEFT, 0.03, 0.011), (HIGH_RIGHT, l - 0.03, 0.011)):
        rod(m, (at, WALL + 0.01, 0.018 + r), (at, FAR, 0.018 + r), r, "pipe", on_strip(HOME, strip, ROOM), 10)
    handrail(m, on_strip(HOME, CEILING, ROOM), (1.66, 0.95), (1.66, 2.3)); handrail(m, on_strip(HOME, RIGHT, ROOM), (0.6, 0.5), (1.38, 0.5))
    label(m, HOME, LEFT, 0.3, 0.55, 0.12, 0.42, 6, section=ROOM)

# --- the racks on the left: an incubator with a round porthole, a display, drawers and lockers
def niche(m, frame, x0, x1, y0, y1, depth, material="tray"):
    """a recess with a metal lip"""
    a, b = [[(x, y, z) for x, y in rectangle(x0, x1, y0, y1)] for z in (0, -depth)]; n = 0.018
    for i in range(4): j = (i + 1) % 4; m.quad([a[i], a[j], b[j], b[i]], material, frame)
    m.quad(b, material, frame); m.loft([at_depth(rectangle(x0, x1, y0, y1, g), z) for g, z in ((0.001, -0.02), (0.001, 0.006), (n - 0.004, 0.01), (n, 0.006), (n, -0.02))], "alu", frame)
def patch_panel(m, f, x0, x1, y0, y1):
    """a dark module with sockets, a few plugs and their cables"""
    plate(m, f, x0, x1, y0, y1, "lab_module"); at = lambda i, j: (x0 + 0.1 + i * 0.06, (y0 + y1) / 2 + (0.03, -0.03)[j]); ring = [(0.013, -0.001), (0.013, 0.005), (0.009, 0.005), (0.009, -0.001)]
    for i in range(8):
        for j in range(2): lathe(m, ring, "alu", f @ moved(*at(i, j), 0), 8)
    for (p, q), colour, sag in ((((0, 0), (3, 1)), "cable_yellow", 0.05), (((2, 0), (5, 0)), "cable_blue", 0.07), (((4, 1), (7, 0)), "cable_red", 0.08), (((1, 1), (6, 1)), "cable_white", 0.1)):
        a, b = np.array([*at(*p), 0]), np.array([*at(*q), 0]); out = np.array([0, 0, 1])
        for c in (a, b): rod(m, c, c + out * 0.028, 0.008, "frame", f, 8, 0.002)
        m.tube([a + out * 0.026, a + out * 0.05 + (0.004, -0.006, 0), (a + b) / 2 + out * 0.06 - (0, sag, 0), b + out * 0.05 + (-0.004, -0.006, 0), b + out * 0.026], 0.0042, colour, f, 7, 4)
def shelf(m, f, x0, x1, y0, y1):
    """an open compartment: bottles behind two elastic cords"""
    plate(m, f, x0, x1, y0, y0 + 0.05, bolts=False); plate(m, f, x0, x1, y1 - 0.05, y1, bolts=False); plate(m, f, x0, x0 + 0.05, y0 + 0.05, y1 - 0.05, bolts=False)
    plate(m, f, x1 - 0.05, x1, y0 + 0.05, y1 - 0.05, bolts=False)
    a, b, c, d = x0 + 0.05, x1 - 0.05, y0 + 0.05, y1 - 0.05; niche(m, f, a, b, c, d, 0.3)
    for i, (r, h, body, cap) in enumerate(((0.05, 0.27, "lab_dish", "lab_blue"), (0.05, 0.27, "lab_amber", "frame"), (0.04, 0.2, "lab_dish", "grip"), (0.05, 0.3, "lab_amber", "frame"),
            (0.04, 0.22, "lab_dish", "lab_blue"))):
        g = f @ upright(a + 0.065 + i * 0.097, c + 0.001, -0.075 - 0.02 * (i % 2)); lathe(m, [(r, 0), (r, h * 0.7), (r * 0.8, h * 0.8), (r * 0.42, h * 0.86), (r * 0.42, h * 0.9)], body, g, 16)
        lathe(m, [(r * 0.42, h * 0.88), (r * 0.5, h * 0.88), (r * 0.5, h), (1e-5, h)], cap, g, 12)
        if body == "lab_amber": lathe(m, [(r, h * 0.2), (r + 0.001, h * 0.2), (r + 0.001, h * 0.55), (r, h * 0.55)], "lab_dish", g, 16)
    for y in (0.11, 0.17): m.tube([(a, c + y, -0.012), ((a + b) / 2, c + y - 0.004, -0.006), (b, c + y, -0.012)], 0.004, "rubber", f, 7, 3)
def racks(m):
    f = LEFTWARDS; outline = [(-1.545, 0.46), (RACK_X - 0.008, 0.095), (RACK_X - 0.008, RACK_TOP), (-1.545, RACK_TOP)]
    slab(m, moved(0, 0, -RACK_NEAR), outline, "panel"); block(m, (-1.54, RACK_TOP - 0.02, -FAR), (RACK_X - 0.01, RACK_TOP + 0.006, -RACK_NEAR + 0.004), 0.005, "panel")
    for y in (0.6, 1.25, 1.8): bolt(m, moved(0, 0, -RACK_NEAR), -1.215, y); bolt(m, moved(0, 0, -RACK_NEAR), -1.5, y)
    block(m, (-1.45, 0.75, -RACK_NEAR), (-1.27, 1.15, -RACK_NEAR + 0.006), 0.004, "panel"); printed(m, moved(0, 0, -RACK_NEAR), -1.36, 1.42, 0.17, 0)
    a, b, c, d, e, g = 1.755, 2.37, 2.985, 3.035, 3.65, FAR - 0.02
    for u0, u1, y0, y1 in ((RACK_NEAR, b, 0.09, 0.98), (RACK_NEAR, b, 1.6, 1.92), (b, e, 0.09, 1.92), (e, FAR, 0.09, 0.98), (e, FAR, 1.5, 1.92)):
        m.quad([(x, y, -0.024) for x, y in rectangle(u0, u1, y0, y1)], "dark", f)
    # the incubator: a plate with a round opening, a warm light behind the dishes on their shelves
    y0, y1 = 0.98, 1.60; u, v = INCUBATOR; r = INCUBATOR_R; hole = [(x, y) for x, y, _ in circle(r, 0, 32)]; k = f @ moved(u, v, 0)
    frame = rectangle(a - u, b - u, y0 - v, y1 - v, GAP / 2); edge = lambda i: around_hole(inset(frame, i), hole, (0, 0))
    m.loft([at_depth(edge(0), -0.03), at_depth(edge(0), -0.005), at_depth(edge(0.005), 0), circle(r + 0.03, 0, 32)], "panel", k)
    m.loft([circle(r + 0.034, 0, 32), circle(r + 0.03, 0.018, 32), circle(r + 0.022, 0.026, 32), circle(r + 0.004, 0.026, 32), circle(r - 0.004, 0.018, 32), circle(r - 0.004, -0.01, 32)], "alu", k)
    m.loft([circle(r - 0.004, -0.01, 32), circle(r - 0.004, -0.24, 32)], "lab_oven", k); m.add(circle(r - 0.004, -0.24, 32), [list(range(32))], "lab_oven", k)
    for i in range(12): q = math.pi * (i + 0.5) / 6; bolt(m, k, (r + 0.014) * math.cos(q), (r + 0.014) * math.sin(q), 0.006, 0.026)
    m.loft([circle(r - 0.045, -0.016, 32), circle(r - 0.005, -0.028, 32)], "lab_warm", k)                      # its lamp, a ring behind the rim, seen from inside only
    for y in (-0.105, 0.01, 0.125):
        w = math.sqrt((r - 0.006) ** 2 - y * y); block(m, (-w, y - 0.004, -0.22), (w, y, -0.03), 0.0015, "alu", k)
        for i, x in enumerate((-0.105, 0.0, 0.105)):
            if abs(x) + 0.045 < w and (y, i) != (0.01, 2):
                for j in range(2 if (i + int(y * 100)) % 2 else 3): lathe(m, [(0.044, 0), (0.044, 0.0145), (1e-5, 0.0145)], "lab_dish", k @ upright(x, y + 0.001 + j * 0.0165, -0.085), 14)
    block(m, (r + 0.02, -0.035, 0.0), (r + 0.075, 0.035, 0.022), 0.006, "frame", k); block(m, (r - 0.02, -0.012, 0.022), (r + 0.065, 0.012, 0.036), 0.005, "alu", k)
    vent(m, f, a, b, 1.6, 1.9); printed(m, f, a + 0.1, 1.02, 0.13, 1); display(m, f, b - 0.085, 1.555, 0.085, 0.032, (520, 330, 690, 394), bezel=0.005)
    for i, colour in enumerate(("green", "green", "amber")): led(m, f, b - 0.035 - i * 0.018, 1.02, colour)
    drawer(m, f, a, b, 0.80, 0.98, 4); drawer(m, f, a, b, 0.62, 0.80, 5); locker(m, f, a, b, 0.10, 0.62, 12)
    # the state of the experiments: a curve, keys, lights
    plate(m, f, b, c, 1.44, 1.9); display(m, f, b + 0.235, 1.69, 0.36, 0.225, (0, 0, 512, 320))
    for i in range(3):
        for j in range(2): x, y = c - 0.13 + j * 0.055, 1.77 - i * 0.05; block(m, (x - 0.02, y - 0.016, -0.004), (x + 0.02, y + 0.016, 0.006), 0.004, "frame", f)
    for i, colour in enumerate(("green", "green", "blue", "amber")): led(m, f, c - 0.15 + i * 0.03, 1.6, colour, 0.0055)
    lathe(m, [(0.026, 0), (0.026, 0.006), (0.02, 0.012), (0.018, 0.03), (0.015, 0.033), (1e-5, 0.033)], "frame", f @ moved(c - 0.1, 1.515, 0), 20); printed(m, f, b + 0.13, 1.5, 0.14, 2)
    patch_panel(m, f, b, c, 1.26, 1.44); drawer(m, f, b, c, 1.08, 1.26, 7); locker(m, f, b, c, 0.62, 1.08, 3); drawer(m, f, b, c, 0.36, 0.62, 13); plate(m, f, b, c, 0.10, 0.36)
    # small drawers of samples, an open rack's switches
    for i in range(3):
        for j in range(5): w = (e - d) / 3; drawer(m, f, d + i * w, d + (i + 1) * w, 0.98 + j * 0.15, 1.13 + j * 0.15, 16 + (i * 5 + j) % 8)
    plate(m, f, d, e, 1.73, 1.9)
    for i in range(9): led(m, f, d + 0.33 + i * 0.026, 1.815, "amber" if i == 6 else "green" if i % 4 else "blue")
    printed(m, f, d + 0.15, 1.815, 0.16, 8); locker(m, f, d, e, 0.54, 0.98, 9); locker(m, f, d, e, 0.10, 0.54)
    vent(m, f, e, g, 1.5, 1.9, 10); shelf(m, f, e, g, 0.98, 1.5); drawer(m, f, e, g, 0.8, 0.98, 14); drawer(m, f, e, g, 0.62, 0.8, 15); plate(m, f, e, g, 0.10, 0.62)
    handrail(m, f, ((c + d) / 2, 0.55), ((c + d) / 2, 1.7)); block(m, (c, 0.1, -0.03), (d, 1.9, -0.008), 0.003, "frame", f)

# --- the far wall: a sample freezer behind a round door, canisters and a tank in niches
def canister(m, x, y, z, r, h, material, band):
    """upright, with a coloured band, its valve and the strap that holds it"""
    g = upright(x, y, z); lathe(m, [(1e-5, 0), (r - 0.012, 0), (r, 0.012), (r, h - 0.05), (r * 0.94, h - 0.028), (r * 0.72, h - 0.01), (r * 0.3, h), (r * 0.3, h + 0.02), (1e-5, h + 0.02)], material, g, 18)
    lathe(m, [(r, h * 0.62), (r + 0.0015, h * 0.62), (r + 0.0015, h * 0.72), (r, h * 0.72)], band, g, 18); rod(m, (0, 0, h + 0.015), (0, 0, h + 0.05), 0.012, "alu", g, 10)
    rod(m, (-0.03, 0, h + 0.045), (0.03, 0, h + 0.045), 0.009, "frame", g, 10)
    lathe(m, [(r, h * 0.3), (r + 0.003, h * 0.3 + 0.001), (r + 0.003, h * 0.3 + 0.034), (r, h * 0.3 + 0.035)], "rubber", g, 18)
    block(m, (-0.022, -r - 0.012, h * 0.3 - 0.004), (0.022, -r + 0.002, h * 0.3 + 0.039), 0.004, "alu", g)
def far_wall(m):
    x, y = FREEZER; f = moved(0, 0, -FAR); s = 0.51; x0, x1, y0, y1 = x - s, x + s, y - s, y + s; right = 1.1; g = GAP / 2
    for polygon in ([(-1.55, y1), (x0, y1), (x0, 2.4), (-1.1, 2.4), (-1.55, 1.95)], rectangle(x0, x1, y1, 2.4), [(x1, y1), (1.55, y1), (1.55, 1.95), (1.1, 2.4), (x1, 2.4)],
                    [(-1.1, 0), (x0, 0), (x0, y0), (-1.55, y0), (-1.55, 0.45)], [(x1, 0), (1.1, 0), (1.55, 0.45), (1.55, 0.95), (x1, 0.95)], rectangle(right, 1.55, 0.95, y1)):
        slab(m, f, inset(polygon, g), "panel")
    vent(m, f, x0, x1, 0, y0, 9)
    for q in ((x0 + 0.05, 1.78), (x1 - 0.05, 1.78), (x0 + 0.05, 2.33), (x1 - 0.05, 2.33), (x0 - 0.05, 1.78), (x1 + 0.05, 1.78), (x1 + 0.05, 2.33), (x0 - 0.05, 2.33)): bolt(m, f, *q, 0.008)
    block(m, (x0 + 0.12, y1 + 0.13, -0.01), (x1 - 0.12, 2.27, 0.012), 0.008, "panel", f)
    # the freezer: a plate, a ring with clamps, a thick domed door with a frosted window
    k = f @ moved(x, y, 0); r = FREEZER_R; hole = [(p, q) for p, q, _ in circle(r, 0, 40)]; frame = rectangle(-s, s, -s, s, g); edge = lambda i: around_hole(inset(frame, i), hole, (0, 0))
    c = lambda r, z: circle(r, z, 40)
    m.loft([at_depth(edge(0), -0.03), at_depth(edge(0), -0.005), at_depth(edge(0.005), 0), c(r + 0.02, 0)], "panel", k)
    m.loft([c(r + 0.025, 0), c(r + 0.022, 0.03), c(r + 0.012, 0.04), c(r - 0.012, 0.04), c(r - 0.02, 0.03), c(r - 0.02, -0.02)], "alu", k)
    m.loft([c(r - 0.018, -0.01), c(r - 0.022, 0.026), c(r - 0.034, 0.026), c(r - 0.036, -0.01)], "rubber", k)
    m.loft([c(r - 0.034, -0.01), c(r - 0.034, 0.04), c(r - 0.046, 0.055), c(r - 0.12, 0.075), c(r - 0.17, 0.082)], "hatch", k)
    m.loft([c(r - 0.168, 0.08), c(r - 0.17, 0.1), c(r - 0.178, 0.106), c(r - 0.198, 0.106), c(r - 0.206, 0.098), c(r - 0.206, 0.06)], "alu", k)
    w = r - 0.206; ring = c(w, 0.068); m.add(ring, [list(range(40))], "lab_frost", k, [(0.5 + 0.5 * p / w, 0.5 + 0.5 * q / w) for p, q, _ in ring])
    for i in range(24): a = math.pi * (i + 0.5) / 12; bolt(m, k, (r + 0.002) * math.cos(a), (r + 0.002) * math.sin(a), 0.008, 0.04)
    for i in range(12): a = math.pi * (i + 0.5) / 6; bolt(m, k, (r - 0.188) * math.cos(a), (r - 0.188) * math.sin(a), 0.006, 0.106)
    for a in (30, 90, 150, 210, 270, 330):
        h = k @ turned((0, 0, 1), a); block(m, (r - 0.075, -0.026, 0.03), (r + 0.03, 0.026, 0.066), 0.008, "frame", h); rod(m, (r + 0.002, 0, 0.06), (r + 0.002, 0, 0.085), 0.016, "alu", h, 12, 0.003)
    block(m, (-r + 0.06, -0.12, 0.115), (-r + 0.088, 0.12, 0.135), 0.008, "rail", k)
    for q in (-0.1, 0.1): block(m, (-r + 0.062, q - 0.012, 0.05), (-r + 0.086, q + 0.012, 0.12), 0.004, "alu", k)
    printed(m, f, x0 + 0.12, y1 - 0.055, 0.15, 11); display(m, f, x1 - 0.1, y1 - 0.055, 0.11, 0.041, (520, 400, 690, 464), bezel=0.006); led(m, f, x1 - 0.185, y1 - 0.055, "blue", 0.0055)
    # canisters on two shelves, the glove box's tank of nitrogen
    a, b, middle = -1.165, x0, 1.18; niche(m, f, a, b, y0, y1, -ROOM_END - FAR); block(m, (a, middle - 0.012, ROOM_END), (b, middle + 0.012, -FAR + 0.008), 0.004, "alu")
    for i, (row, material, band) in enumerate(((0, "lacquer", "lab_blue"), (0, "lab_can", "grip"), (1, "lab_can", "lab_blue"), (1, "lacquer", "lab_blue"))):
        canister(m, a + 0.135 + 0.235 * (i % 2), (y0 + 0.002, middle + 0.013)[row], -4.43, 0.1, 0.41, material, band)
    niche(m, f, x1, right, 0.95, y1, -ROOM_END - FAR); g = upright(*TANK); r = TANK_R; n = 8
    lathe(m, [(max(1e-5, r * math.cos(t)), r * math.sin(t)) for t in (-math.pi / 2 + math.pi * i / (2 * n) for i in range(2 * n + 1))], "lab_tank", g, 28)
    lathe(m, [(r * 0.99, -0.012), (r + 0.006, -0.009), (r + 0.006, 0.009), (r * 0.99, 0.012)], "alu", g, 40); rod(m, (0, 0, r - 0.006), (0, 0, r + 0.03), 0.032, "alu", g, 20, 0.004)
    rod(m, (0, 0, r + 0.02), (0, 0, r + 0.07), 0.014, "alu", g, 12)
    for side in (-1, 1): block(m, (side * (r - 0.004), -0.02, -0.02), (side * 0.352, 0.02, 0.02), 0.004, "frame", g)
    rod(m, (-0.05, 0, r + 0.062), (0.05, 0, r + 0.062), 0.011, "grip", g, 12, 0.003)
    for h in (0.12, -0.12):
        lathe(m, [(math.sqrt(r * r - (h - 0.014) ** 2), h - 0.014), (math.sqrt(r * r - (h - 0.014) ** 2) + 0.003, h - 0.014), (math.sqrt(r * r - (h + 0.014) ** 2) + 0.003, h + 0.014),
            (math.sqrt(r * r - (h + 0.014) ** 2), h + 0.014)], "rubber", g, 28)

# --- the workbench
def bench(m):
    x, y, end = BENCH_X, BENCH_Y, -FAR; f = RIGHTWARDS
    block(m, (x, y - 0.04, end), (1.545, y, -BENCH_NEAR), 0.007, "lab_top")
    # a track for clamps
    block(m, (x - 0.016, y - 0.038, end), (x - 0.001, y - 0.026, -BENCH_NEAR - 0.01), 0.003, "alu"); block(m, (x - 0.016, y - 0.014, end), (x - 0.001, y - 0.002, -BENCH_NEAR - 0.01), 0.003, "alu")
    block(m, (x - 0.006, y - 0.03, end), (x + 0.01, y - 0.01, -BENCH_NEAR - 0.012), 0.002, "dark")
    outline = [(CABINET_X + 0.02, 0.11), (1.21, 0.11), (1.545, 0.445), (1.545, y - 0.03), (CABINET_X + 0.02, y - 0.03)]
    m.loft([at_depth(outline, z) for z in (end, -BENCH_NEAR - 0.05)], "dark"); outline[0], outline[-1] = (CABINET_X, 0.11), (CABINET_X, y - 0.042)
    slab(m, moved(0, 0, -BENCH_NEAR - 0.02), outline, "panel")
    for q in ((1.0, 0.86), (1.0, 0.16), (1.5, 0.86)): bolt(m, moved(0, 0, -BENCH_NEAR - 0.02), *q)
    printed(m, moved(0, 0, -BENCH_NEAR - 0.02), 1.17, 0.78, 0.2, 24)
    n = 6; w = (FAR - BENCH_NEAR - 0.06) / n
    for i in range(n):
        b = -BENCH_NEAR - 0.055 - i * w; a = b - w
        if i % 2: locker(m, f, a, b, 0.12, 0.72, (25, 26, 27)[i // 2]); drawer(m, f, a, b, 0.72, 0.89, (28, 12, 8)[i // 2])
        else:
            for k in range(3): drawer(m, f, a, b, (0.12, 0.42, 0.72)[k], (0.42, 0.72, 0.89)[k], ((13, 7, 5), (15, 14, 6), (9, 4, 29))[i // 2][k])
    # the foot rail: a tube on three feet, two loops of webbing for the feet
    rod(m, (0.63, 0.11, -0.95), (0.63, 0.11, -3.6), 0.016, "alu", None, 14)
    for z in (-0.99, -2.27, -3.56): block(m, (0.615, 0.0, z - 0.012), (0.645, 0.105, z + 0.012), 0.004, "alu"); block(m, (0.58, -0.001, z - 0.035), (0.68, 0.009, z + 0.035), 0.003, "alu")
    for z in (-1.45, -1.72, -2.85, -3.15):
        g = matrix((0, 1, 0), (1, 0, 0), (0, 0, -1), (0.63, 0.11, z)); lathe(m, [(0.017, -0.024), (0.02, -0.023), (0.02, 0.023), (0.017, 0.024)], "lab_blue", g, 12)
        limb(m, [(0.625, 0.128, z), (0.585, 0.15, z), (0.53, 0.135, z), (0.495, 0.08, z), (0.49, 0.012, z)], [0.022] * 5, "lab_blue", None, 0.12, (0, 0, 1), 6, 3)
        block(m, (0.465, 0, z - 0.03), (0.515, 0.008, z + 0.03), 0.003, "alu")

# --- the glove box
def box_outline(gap=0.0): return inset([(BOX_SILL[0], BENCH_Y + 0.003), (BOX_BACK, BENCH_Y + 0.003), (BOX_BACK, BOX_TOP), (BOX_HEAD[0] + 0.045, BOX_TOP), tuple(BOX_HEAD), tuple(BOX_SILL)], gap)
def side_window():
    """the pane in the side towards the hatch: (x, y)"""
    n = np.array([-_up[1], _up[0]]); a = BOX_SILL - n * 0.055; along = lambda y: a[0] + (y - a[1]) * _up[0] / _up[1]; low, high = 1.105, 1.69
    return [(along(low), low), (1.44, low), (1.44, high), (along(high), high)]
def glove(m, side):
    """from its port to the fingertips, half curled; the sleeve is open to the outside"""
    port = (PANE @ np.array([side * PORT_AT, PORT_Y, 0, 1]))[:3]; inward = -PANE[:3, 2]; z = port[2]; middle = -(BOX_NEAR + BOX_FAR) / 2; lean = (middle - z) * 0.5
    wrist = np.array([1.11, 1.235, z + lean])
    path = [port + inward * 0.004, port + inward * 0.05, port + inward * 0.11 + (0, -0.005, 0.05 * lean), port + inward * 0.17 + (0, 0.006, 0.4 * lean), wrist - (0.03, 0, 0.1 * lean), wrist]
    radii = [PORT_R - 0.004, PORT_R - 0.004, 0.085, 0.071, 0.045, 0.04]; fine, size = [], []
    for i in range(5):                                                                      # folds along the sleeve
        for k in range(7):
            t = k / 7; fine.append(np.array(path[i]) * (1 - t) + np.array(path[i + 1]) * t)
            size.append(radii[i] * (1 - t) + radii[i + 1] * t + (0.0042 * math.sin(math.pi / 2 * (7 * i + k)) if 5 < 7 * i + k < 31 else 0))
    fine.append(np.array(path[-1])); size.append(radii[-1])
    limb(m, fine, size, "lab_glove", None, 1.0, (0, 0, 1), 20, 1, caps=False)
    limb(m, fine[:27], [s + (0.003 if i < 2 else -0.003) for i, s in enumerate(size[:27])], "lab_sleeve", None, 1.0, (0, 0, 1), 20, 1, True)
    x = unit((1, 0.12, lean * 2.2)); out = unit(np.cross(x, (0, 1, 0))) * side; up = np.cross(out, x) * side; hand = lambda a, b, c: wrist + x * a + out * b + up * c
    limb(m, [hand(-0.012, 0, 0), hand(0.02, 0, 0.002), hand(0.055, 0, 0.004), hand(0.09, 0, 0.002), hand(0.108, 0, -0.002)], [0.037, 0.04, 0.047, 0.046, 0.034], "lab_glove", None, 0.5, out, 14, 2)
    for b, l in ((0.034, 0.066), (0.012, 0.078), (-0.011, 0.074), (-0.033, 0.062)):          # from the little finger to the forefinger
        limb(m, [hand(0.088, b, 0), hand(0.088 + 0.4 * l, b * 1.12, 0.004), hand(0.088 + 0.8 * l, b * 1.18, -0.012), hand(0.088 + 1.02 * l, b * 1.2, -0.036),
            hand(0.088 + 1.06 * l, b * 1.2, -0.049)], [0.0135, 0.0125, 0.0118, 0.0105, 0.003], "lab_glove", None, 1.0, out, 8, 2)
    limb(m, [hand(0.02, -0.03, -0.004), hand(0.05, -0.058, -0.012), hand(0.083, -0.07, -0.02), hand(0.108, -0.066, -0.028), hand(0.115, -0.063, -0.031)], [0.017, 0.0155, 0.0135, 0.0115, 0.003],
        "lab_glove", None, 1.0, up, 8, 2)
def glove_box(m):
    near, far = -BOX_NEAR, -BOX_FAR; sill, head = BOX_SILL, BOX_HEAD; y0 = BENCH_Y + 0.003; t = 0.03; inside = "lab_inside"
    # the base with its controls, the back, the top
    block(m, (sill[0], y0, far + t), (BOX_BACK, sill[1], near - t), 0.004, "panel")
    m.quad([(sill[0] + 0.02, sill[1] + 0.001, near - t), (BOX_BACK, sill[1] + 0.001, near - t), (BOX_BACK, sill[1] + 0.001, far + t), (sill[0] + 0.02, sill[1] + 0.001, far + t)], inside)
    block(m, (BOX_BACK - 0.03, sill[1], far + t), (BOX_BACK, BOX_TOP - 0.002, near - t), 0.004, inside); block(m, (head[0] + 0.04, BOX_TOP - 0.03, far + t), (BOX_BACK, BOX_TOP, near - t), 0.004, "panel")
    m.loft([[(head[0] + a, head[1] + b, z) for a, b in ((0.0, 0.0), (0.03, 0.0), (0.075, 0.06), (0.075, 0.1), (0.045, 0.1))] for z in (far + t, near - t)], "panel")
    # both ends: towards the hatch with a window, at the far end with the lock for the samples
    outline, window = box_outline(), side_window(); hole = rounded(window, 0.035); center = np.mean(window, axis=0)
    ring = lambda d, z: at_depth(around_hole(inset(outline, d), hole, center), z); rim = lambda d, z: at_depth(rounded(inset(window, d), 0.035 - d), z)
    m.loft([ring(0, near - t), ring(0, near - 0.005), ring(0.005, near), rim(0, near)], "panel"); m.loft([rim(0, near - t), ring(0, near - t)], inside); m.loft([rim(0, near), rim(0, near - t)], "frame")
    m.loft([rim(-0.014, near), rim(-0.012, near + 0.006), rim(0.0, near + 0.006), rim(0.004, near), rim(0.004, near - 0.009)], "alu")
    slab(m, moved(0, 0, far + t), outline, inside, 0.015); slab(m, matrix((-1, 0, 0), (0, 1, 0), (0, 0, -1), (0, 0, far)), [(-x, y) for x, y in outline][::-1], "panel", 0.015)
    g = matrix((-1, 0, 0), (0, 1, 0), (0, 0, -1), (1.21, 1.33, far))
    lathe(m, [(0.16, 0), (0.16, 0.02), (0.14, 0.025), (0.14, 0.2), (0.165, 0.205), (0.165, 0.235), (0.155, 0.245), (0.05, 0.255), (1e-5, 0.255)], "lacquer", g, 32)
    lathe(m, [(0.143, 0.09), (0.146, 0.09), (0.146, 0.13), (0.143, 0.13)], "lab_blue", g, 32)
    for a in range(0, 360, 90): block(m, (0.13, -0.018, 0.195), (0.178, 0.018, 0.25), 0.006, "alu", g @ turned((0, 0, 1), a + 45))
    # the pane's frame with its bolts, the ports' rings, the gloves
    f = PANE; a, b = PANE_LONG / 2, PANE_HIGH / 2; w = 0.03
    for lo, hi in (((-a, -b - 0.004, -0.004), (a, -b + w, 0.016)), ((-a, b - w, -0.004), (a, b + 0.004, 0.016)), ((-a - 0.02, -b - 0.004, -0.004), (-a + w, b + 0.004, 0.017)),
            ((a - w, -b - 0.004, -0.004), (a + 0.02, b + 0.004, 0.017))):
        block(m, lo, hi, 0.004, "alu", f)
    for i in range(9):
        for y in (-b + 0.013, b - 0.013): bolt(m, f, -a + 0.05 + i * (2 * a - 0.1) / 8, y, 0.0065, 0.016)
    for side in (-1, 1):
        for i in range(4): bolt(m, f, side * (a - 0.004), -b + 0.1 + i * (2 * b - 0.2) / 3, 0.0065, 0.017)
        p = f @ moved(side * PORT_AT, PORT_Y, 0); r = PORT_R; c = lambda d, z: circle(r + d, z, 32)
        m.loft([c(0.036, 0.004), c(0.036, 0.016), c(0.03, 0.022), c(0.008, 0.022), c(0.002, 0.016), c(0.002, -0.03)], "panel", p)
        m.loft([c(0.012, 0.02), c(0.008, 0.032), c(-0.001, 0.032), c(-0.005, 0.024), c(-0.005, -0.02)], "rubber", p)
        m.loft([c(0.002, -0.03), c(0.03, -0.03), c(0.036, -0.024), c(0.036, -0.0045)], "panel", p)
        for i in range(8): q = math.pi * (i + 0.5) / 4; bolt(m, p, (r + 0.02) * math.cos(q), (r + 0.02) * math.sin(q), 0.006, 0.022)
        glove(m, side)
    # the lamp's trough
    block(m, (-0.045, 0.008, -0.6), (0.045, 0.024, 0.6), 0.004, "alu", LAMP)
    for x in (-0.043, 0.036): block(m, (x, -0.012, -0.6), (x + 0.007, 0.012, 0.6), 0.002, "alu", LAMP)
    # on the sill: a readout, lights, a gauge, its name
    k = matrix((0, 0, 1), (0, 1, 0), (-1, 0, 0), (sill[0], 1.0, 0)); display(m, k, near - 0.33, 0.002, 0.2, 0.06, (512, 0, 1024, 154), bezel=0.008); printed(m, k, near - 0.13, 0.0, 0.17, 30)
    for i, colour in enumerate(("green", "green", "blue", "amber")): led(m, k, near - 0.5 - i * 0.03, 0.0, colour, 0.0055)
    for i in range(3): x = near - 0.7 - i * 0.075; lathe(m, [(0.02, 0), (0.02, 0.005), (0.015, 0.009), (0.013, 0.024), (1e-5, 0.026)], "frame", k @ moved(x, 0, 0), 16)
    lathe(m, [(0.036, 0), (0.036, 0.012), (0.032, 0.015), (0.03, 0.01), (1e-5, 0.01)], "alu", k @ moved(near - 1.0, 0.002, 0), 24)
    # inside: a rack of tubes, a tray with its clips, a tool on a magnet
    y = sill[1]; z = (near + far) / 2
    block(m, (1.31, y, z + 0.25), (1.43, y + 0.05, z + 0.52), 0.004, "alu")
    for i in range(6):
        for j in range(2):
            q = (1.345 + j * 0.05, z + 0.285 + i * 0.04); rod(m, (q[0], y + 0.045, q[1]), (q[0], y + 0.085, q[1]), 0.0115, "lab_dish", None, 10)
            rod(m, (q[0], y + 0.082, q[1]), (q[0], y + 0.1, q[1]), 0.013, ("lab_blue", "grip", "lab_blue", "lab_green", "frame", "lab_blue")[(i + j * 2) % 6], None, 10, 0.002)
    block(m, (1.0, y, z - 0.15), (1.26, y + 0.008, z + 0.15), 0.003, "steel"); block(m, (1.32, y, z - 0.5), (1.44, y + 0.16, z - 0.22), 0.008, "lacquer")
    display(m, matrix((0, 0, 1), (0, 1, 0), (-1, 0, 0), (1.32, 0, 0)), z - 0.36, y + 0.1, 0.12, 0.045, (520, 330, 690, 394), bezel=0.005)
    for s in (-1, 1): block(m, (1.155 - 0.012, y + 0.006, z + s * 0.062 - 0.008), (1.155 + 0.012, y + 0.036, z + s * 0.062 + 0.008), 0.003, "frame")
    # a hose from the tank over the bench, a cable up to the wall
    q = TANK + (0, TANK_R + 0.06, 0)
    m.tube([q, q + (0.0, 0.05, 0.05), q + (0.07, 0.11, 0.24), (1.08, 1.9, -3.95), (1.27, 1.93, -3.6), (1.3, 1.84, -3.5), (1.3, 1.755, -3.49)], 0.016, "rubber", None, 9, 5)
    rod(m, (1.3, 1.755, -3.49), (1.3, 1.795, -3.49), 0.028, "alu", None, 16, 0.004)
    m.tube([(1.4, 1.75, -2.6), (1.4, 1.82, -2.58), (1.45, 1.86, -2.46), (1.52, 1.78, -2.36), (1.54, 1.72, -2.34)], 0.007, "cable_yellow", None, 7, 4)
    block(m, (1.515, 1.64, -2.39), (1.552, 1.74, -2.29), 0.006, "frame"); block(m, (1.36, 1.755, -2.64), (1.44, 1.785, -2.56), 0.005, "frame")

# --- on the bench: a microscope, a flask on a stand, vials in a rack, pipettes, a monitor
def microscope(m):
    s = 1.2; f = matrix((0, 0, 1), (0, 1, 0), (-1, 0, 0), (1.06, BENCH_Y, -1.6)) @ np.diag([s, s, s, 1.0])      # x back to the hatch, z to the one who looks into it
    block(m, (-0.072, 0.0, -0.12), (0.072, 0.032, 0.11), 0.01, "lacquer", f); block(m, (-0.03, 0.02, -0.115), (0.03, 0.29, -0.06), 0.012, "lacquer", f)
    block(m, (-0.03, 0.25, -0.115), (0.03, 0.305, 0.065), 0.014, "lacquer", f)
    block(m, (-0.068, 0.135, -0.055), (0.068, 0.147, 0.09), 0.003, "frame", f); block(m, (-0.02, 0.1, -0.065), (0.02, 0.136, 0.02), 0.005, "frame", f)
    rod(m, (0, 0.085, 0.03), (0, 0.136, 0.03), 0.02, "frame", f, 16)
    block(m, (-0.038, 0.1475, 0.017), (0.038, 0.149, 0.043), 0.0006, "lab_dish", f); lathe(m, [(0.021, 0), (0.021, 0.006), (0.017, 0.009), (1e-5, 0.009)], "lab_white", f @ upright(0, 0.031, 0.03), 16)
    rod(m, (0, 0.224, 0.03), (0, 0.252, 0.03), 0.034, "alu", f, 16, 0.004); rod(m, (0, 0.226, 0.03), (0, 0.17, 0.03), 0.0105, "steel", f, 12, 0.002)
    for a in (-0.02, 0.02): rod(m, (a, 0.226, 0.015), (a * 2.0, 0.188, -0.006), 0.009, "steel", f, 12, 0.002)
    for side in (-1, 1):
        rod(m, (side * 0.028, 0.085, -0.088), (side * 0.06, 0.085, -0.088), 0.023, "frame", f, 14, 0.003)
        rod(m, (side * 0.058, 0.085, -0.088), (side * 0.076, 0.085, -0.088), 0.013, "alu", f, 14, 0.002)
    h = f @ moved(0, 0.3, 0.03) @ turned((1, 0, 0), 52)                                       # the eyepieces' block, tilted up to the eyes
    block(m, (-0.042, -0.024, -0.02), (0.042, 0.026, 0.05), 0.01, "lacquer", h)
    for side in (-1, 1): rod(m, (side * 0.026, 0, 0.045), (side * 0.026, 0, 0.1), 0.0135, "frame", h, 12); rod(m, (side * 0.026, 0, 0.095), (side * 0.026, 0, 0.115), 0.0175, "rubber", h, 12, 0.004)
    rod(m, (0, 0.3, -0.06), (0, 0.37, -0.06), 0.024, "frame", f, 14, 0.004)
    m.tube([(1.13, 1.38, -1.6), (1.14, 1.45, -1.61), (1.24, 1.46, -1.66), (1.33, 1.3, -1.66), (1.44, 1.2, -1.62), (1.53, 1.22, -1.58)], 0.0055, "cable_black", None, 6, 5)
    block(m, (1.515, 1.16, -1.62), (1.553, 1.27, -1.5), 0.006, "frame"); led(m, matrix((0, 0, 1), (0, 1, 0), (-1, 0, 0), (1.515, 0, 0)), -1.52, 1.25, "green")
    # the clamp at the bench's edge that holds it
    y = BENCH_Y; block(m, (0.77, y + 0.036, -1.625), (0.95, y + 0.048, -1.575), 0.004, "frame"); block(m, (0.765, y - 0.085, -1.625), (0.778, y + 0.048, -1.575), 0.004, "frame")
    block(m, (0.765, y - 0.085, -1.625), (0.86, y - 0.073, -1.575), 0.004, "frame")
    rod(m, (0.83, y - 0.125, -1.6), (0.83, y - 0.041, -1.6), 0.008, "steel", None, 10); rod(m, (0.83, y - 0.145, -1.6), (0.83, y - 0.12, -1.6), 0.021, "grip", None, 12, 0.004)
def on_the_bench(m):
    y = BENCH_Y; microscope(m)
    # the stand: a rod on a plate, an arm, the ring around the flask's neck
    p, s = FLASK, FLASK_SIZE; post = np.array([p[0] + 0.1, 0, p[2] - 0.05]); block(m, (post[0] - 0.09, y, post[2] - 0.06), (post[0] + 0.07, y + 0.014, post[2] + 0.09), 0.005, "frame")
    rod(m, (post[0], y + 0.01, post[2]), (post[0], 1.42, post[2]), 0.008, "steel", None, 12)
    neck = p + (0, 0.45 * s, 0); lathe(m, [(0.0225, -0.01), (0.028, -0.01), (0.029, -0.008), (0.029, 0.008), (0.028, 0.01), (0.0225, 0.01), (0.0215, 0.0), (0.0225, -0.01)], "frame", upright(*neck), 24)
    way = unit(post + (0, neck[1], 0) - neck); rod(m, neck + way * 0.027, post + (0, neck[1], 0) + way * 0.03, 0.006, "alu")
    block(m, (post[0] - 0.02, neck[1] - 0.02, post[2] - 0.02), (post[0] + 0.02, neck[1] + 0.02, post[2] + 0.02), 0.005, "frame")
    rod(m, post + (0.015, neck[1], 0), post + (0.055, neck[1], 0), 0.01, "grip", None, 10, 0.002)
    lathe(m, [(1e-5, 0), (0.012, 0), (0.0165, 0.03), (0.022, 0.032), (0.023, 0.052), (0.02, 0.056), (1e-5, 0.056)], "lab_blue", upright(p[0], p[1] + 0.68 * s, p[2]), 20)
    # the vials' rack: two shelves with a rail of clips each
    a, b, z = VIALS[0] - 0.035, VIALS[0] + 5 * VIAL_STEP + 0.035, VIALS[2]
    for x in (a - 0.004, b - 0.004): block(m, (x, y, z - 0.03), (x + 0.008, VIAL_ROWS[1] + 0.09, z + 0.03), 0.003, "alu")
    for row in VIAL_ROWS:
        block(m, (a, row - 0.014, z - 0.028), (b, row - 0.002, z + 0.028), 0.003, "alu"); block(m, (a, row + 0.05, z - 0.03), (b, row + 0.062, z - 0.0195), 0.003, "frame")
        for i in range(6):
            x = VIALS[0] + i * VIAL_STEP; lathe(m, [(VIAL_R + 0.0035, 0.05), (VIAL_R + 0.0035, 0.061), (VIAL_R + 0.001, 0.061)], "frame", upright(x, row, z), 12)
            lathe(m, [(1e-5, 0), (VIAL_R + 0.0015, 0), (VIAL_R + 0.0015, 0.018), (VIAL_R - 0.001, 0.021), (1e-5, 0.021)], ("lab_blue", "lab_white_cap", "grip")[(i + (row > 1.1)) % 3],
                upright(x, row + VIAL_H + 0.0005, z), 16)
    # pipettes on a holder at the wall
    f = matrix((0, 0, 1), (0, 1, 0), (-1, 0, 0), (1.55, 0, 0)); block(m, (-1.3, 1.53, 0.0), (-0.88, 1.565, 0.05), 0.006, "alu", f)
    for i in range(5):
        x = -1.26 + i * 0.085; g = f @ matrix((1, 0, 0), (0, 0, -1), (0, 1, 0), (x, 1.24, 0.072)); band = ("lab_blue", "grip", "lab_green", "lab_blue", "cable_yellow")[i]
        if i == 3: continue                                                                 # one is missing
        lathe(m, [(1e-5, 0), (0.0025, 0), (0.006, 0.07), (0.0095, 0.075), (0.0095, 0.16), (0.017, 0.19), (0.019, 0.27), (0.017, 0.35), (0.013, 0.36), (1e-5, 0.36)], "lacquer", g, 14)
        lathe(m, [(0.018, 0.2), (0.0195, 0.202), (0.0205, 0.222), (0.0185, 0.224)], band, g, 14); rod(m, (0, 0, 0.355), (0, 0, 0.385), 0.009, band, g, 12, 0.003)
    # the microscope's picture
    g = matrix((0, 0, 1), (0, 1, 0), (-1, 0, 0), (1.44, 1.6, -1.88)) @ turned((0, 1, 0), 14) @ turned((1, 0, 0), 6); block(m, (-0.2, -0.135, -0.022), (0.2, 0.135, -0.001), 0.008, "frame", g)
    display(m, g, 0, 0.004, 0.36, 0.225, (0, 320, 307, 512), 0.0015, 0.0)
    rod(m, (0, 0, -0.02), (0, 0, -0.09), 0.02, "alu", g, 12); led(m, g @ moved(0, 0, -0.001), 0.17, -0.124, "green", 0.003)
    # a folded notebook of checklists under a strap, near the hatch
    block(m, (1.0, y + 0.001, -1.12), (1.2, y + 0.022, -0.86), 0.004, "lab_blue"); block(m, (1.004, y + 0.021, -1.115), (1.196, y + 0.026, -0.862), 0.002, "lab_dish")
    block(m, (0.985, y + 0.0005, -1.005), (1.215, y + 0.029, -0.975), 0.002, "rubber"); block(m, (1.07, y + 0.027, -1.01), (1.11, y + 0.034, -0.97), 0.003, "alu")
    for x in (0.98, 1.22): block(m, (x - 0.012, y, -1.012), (x + 0.012, y + 0.01, -0.968), 0.003, "alu")

def room(m): shell(m); racks(m); far_wall(m); bench(m); glove_box(m); on_the_bench(m)

MATERIALS = {
    "lab_prints": ((0.8, 0.8, 0.8), None, 0, "map_Kd station_lab_prints.png\n"), "lab_glow": ((0, 0, 0), None, 0, "map_Ke station_lab_glow.png\nKe 1 1 1\n"),
    "lab_frost": ((0, 0, 0), None, 0, "map_Ke station_lab_frost.png\nKe 1 1 1\n"),
    "lab_led_green": ((0, 0, 0), None, 0, "Ke 0.15 1.6 0.45\n"), "lab_led_amber": ((0, 0, 0), None, 0, "Ke 2 0.75 0.06\n"), "lab_led_blue": ((0, 0, 0), None, 0, "Ke 0.2 0.8 2.4\n"),
    "lab_white": ((0, 0, 0), None, 0, "Ke 1.6 1.7 1.8\n"), "lab_warm": ((0, 0, 0), None, 0, "Ke 6 2.3 0.5\n"),
    "lab_top": ((0.035, 0.04, 0.045), 0.22, 0, ""), "lab_inside": ((0.24, 0.25, 0.26), None, 0, ""), "lab_oven": ((0.42, 0.4, 0.38), None, 0, ""), "lab_dish": ((0.7, 0.7, 0.68), None, 0, ""),
    "lab_glove": ((0.018, 0.019, 0.022), 0.42, 0, ""), "lab_sleeve": ((0.2, 0.2, 0.21), None, 0, ""), "lab_tube_off": ((0.55, 0.56, 0.55), 0.15, 0, ""),
    "lab_module": ((0.045, 0.047, 0.052), None, 0, ""), "lab_amber": ((0.16, 0.055, 0.012), 0.2, 0, ""), "lab_blue": ((0.02, 0.1, 0.33), 0.35, 0, ""), "lab_green": ((0.03, 0.26, 0.1), 0.35, 0, ""),
    "lab_white_cap": ((0.65, 0.65, 0.64), 0.35, 0, ""), "lab_can": ((0.34, 0.36, 0.38), 0.3, 0, ""), "lab_tank": ((0.7, 0.7, 0.71), 0.2, 1, "")}
# not only metals: dull rubber gloves, the light in the glove box shining through their sleeves
MEASURED = {"lab_sleeve": {"type": "translucent", "color": {"linear-srgb": [0.042, 0.04, 0.038]}, "translucency": 0.6},
    "lab_glove": {"type": "plastic", "color": {"linear-srgb": [0.007, 0.0075, 0.009]}, "specular": 0.018, "roughness": 0.45},
    "steel": {"type": "metal", "metal": "iron", "roughness": 0.2}, "lab_tank": {"type": "metal", "metal": "aluminium", "roughness": 0.2}}

def lights():
    f = on_strip(HOME, HIGH_LEFT, ROOM); middle = (BAYS[2][0] + BAYS[2][1]) / 2
    return [{"name": "glove box", "description": "The strip in the glove box: it lights the laboratory", "type": "box", "size": [0.05, 0.01, 1.14], "faces": ["-y"], "color": {"blackbody": 7800},
        "brightness": 1.25, "frame": LAMP},
        {"name": "laboratory lamp", "description": "The only one that is on", "type": "tube", "radius": 0.018, "length": 0.6, "color": {"lamp": "LED-B5"}, "brightness": 0.07,
        "frame": f @ moved(length_of(HIGH_LEFT, ROOM) / 2, middle, 0.002)}]

def things():
    # the frames' x axes lie across the room: along it, the Euler angles they are turned into would lock
    lin = lambda *c: {"linear-srgb": list(c)}
    def clear(ior=1.5, color=None, distance=0.02): return {"type": "dielectric", "roughness": 0, "ior": ior, **({"absorption": {"color": lin(*color), "distance": distance}} if color else {})}
    def layer(name, material, positives, cutouts, frame, about=""):
        return {"name": name, **({"description": about} if about else {}), "form": {"type": "csg-layer", "positives": positives, **({"cutouts": cutouts} if cutouts else {})}, "material": material,
            "frame": frame}
    glass = clear(); out = []
    port = lambda side: {"form": "cylinder", "placement": {"scale": [PORT_R + 0.006, 0.02, PORT_R + 0.006], "rotation": [90, 0, 0], "translation": [PORT_Y, side * PORT_AT, 0]}}
    out.append(layer("glove box's pane", glass, [{"form": "box", "placement": {"scale": [PANE_HIGH / 2 - 0.004, PANE_LONG / 2 - 0.004, 0.003]}}], [port(-1), port(1)], PANE @ turned((0, 0, 1), 90),
        "With the openings of the glove ports"))
    w = side_window(); lo, hi = np.array([w[0][0] - 0.01, w[0][1] - 0.012]), np.array([w[1][0] + 0.012, w[2][1] + 0.012]); c = (lo + hi) / 2; h = (hi - lo) / 2; a = np.array(w[0]) - c
    n = np.array([-_up[1], _up[0]]); q = a + n * (0.012 + 0.4) + _up[:2] * 0.3
    out.append(layer("glove box's side window", glass, [{"form": "box", "placement": {"scale": [round(float(h[0]), 5), round(float(h[1]), 5), 0.003]}}],
        [{"form": "box", "placement": {"scale": [0.4, 0.8, 0.02], "rotation": [0, 0, -math.degrees(math.atan2(_up[0], _up[1]))], "translation": [round(float(q[0]), 5), round(float(q[1]), 5), 0]}}],
        moved(*c, -BOX_NEAR - 0.015)))
    out.append({"name": "incubator's porthole", "form": "cylinder", "scale": [INCUBATOR_R - 0.005, 0.004, INCUBATOR_R - 0.005], "material": glass,
        "frame": LEFTWARDS @ moved(*INCUBATOR, 0.008) @ matrix((0, 1, 0), (0, 0, 1), (1, 0, 0), (0, 0, 0))})
    out.append({"name": "freezer's window", "form": "cylinder", "scale": [FREEZER_R - 0.207, 0.005, FREEZER_R - 0.207], "material": glass, "frame": moved(*FREEZER, -FAR + 0.085) @ turned((1, 0, 0), 90)})
    # a conical flask: its glass, and the liquid that fills it but for the bubble that floats in it
    shell = [[0, -1], [0.6, -1], [0.67, -0.97], [0.69, -0.9], [0.67, -0.82], [0.24, 0.22], [0.215, 0.32], [0.215, 0.82], [0.26, 0.86], [0.26, 0.9], [0.18, 0.9], [0.175, 0.32], [0.195, 0.22],
        [0.63, -0.83], [0.645, -0.9], [0.59, -0.94], [0, -0.94]]
    bubble = [[round(0.3 * math.cos(t), 4), round(-0.42 + 0.3 * math.sin(t), 4)] for t in (math.pi / 2 - math.pi * k / 16 for k in range(17))]; bubble[0][0] = bubble[-1][0] = 0
    liquid = [[0, -0.935], [0.588, -0.935], [0.64, -0.9], [0.625, -0.83], [0.19, 0.22], [0.17, 0.32], [0.17, 0.62], [0, 0.62]] + bubble
    out.append({"name": "flask", "form": {"type": "lathe", "profile": shell}, "scale": FLASK_SIZE, "material": glass, "frame": moved(*FLASK)})
    out.append({"name": "flask's liquid", "description": "Weightless: the air is a bubble in its middle", "form": {"type": "lathe", "profile": liquid}, "scale": FLASK_SIZE,
        "material": clear(1.34, (0.9, 0.36, 0.03), 0.05), "frame": moved(*FLASK)})
    colours = [(0.95, 0.45, 0.05), (0.08, 0.55, 0.85), (0.9, 0.9, 0.85), (0.1, 0.7, 0.25), (0.85, 0.1, 0.25), (0.95, 0.45, 0.05), (0.1, 0.7, 0.25), (0.95, 0.45, 0.05), (0.08, 0.55, 0.85),
        (0.08, 0.55, 0.85), (0.9, 0.9, 0.85), (0.85, 0.1, 0.25)]
    vials = [{"form": "rounded-cylinder", "placement": {"scale": [VIAL_R, VIAL_H / 2, VIAL_R], "translation": [round(k % 6 * VIAL_STEP, 4), round(VIAL_ROWS[k // 6] + VIAL_H / 2, 4), 0]},
        "material": clear(1.42, c, 0.025)} for k, c in enumerate(colours)]
    out.append(layer("vials", glass, vials, None, moved(VIALS[0], 0, VIALS[2]), "Samples in coloured solutions"))
    z = -(BOX_NEAR + BOX_FAR) / 2
    out.append({"name": "petri dish", "form": {"type": "rounded-cylinder", "rounding": 0.15}, "scale": [0.05, 0.009, 0.05], "material": clear(1.45, (0.95, 0.55, 0.45), 0.02),
        "frame": moved(1.155, BOX_SILL[1] + 0.02, z)})
    drops = [((0, 0, 0), 0.03), ((0.02, 0.055, 0.045), 0.009), ((-0.03, 0.045, -0.05), 0.006), ((0.01, -0.03, 0.06), 0.005)]
    out.append(layer("sample", clear(1.36, (0.12, 0.8, 0.4), 0.03), [{"form": "sphere", "placement": {"scale": r, "translation": list(p)}} for p, r in drops], None, moved(1.225, 1.3, z),
        "A drop that floats between the gloves"))
    return out

# --- the prints, what the displays show, the freezer's window
def images(folder):
    from PIL import Image, ImageDraw, ImageFilter, ImageFont
    font = lambda size: ImageFont.load_default(size)
    def save(image, name): image.save(os.path.join(folder, "station_lab_%s.png" % name), optimize=True)
    w, h = 256, 64; image = Image.new("RGB", (4 * w, 8 * h), (206, 207, 207)); d = ImageDraw.Draw(image); ink = (28, 30, 34)
    texts = ["RACK L1", "INCUBATOR", "CONTROL", "CULTURES", "PETRI 90", "TIPS 200", "MEDIA", "FILTERS", "SAMPLES", "SPARES", "FANS", "-80 °C", "WASTE", "SWABS", "TUBES", "CABLES",
             "S-01", "S-02", "S-03", "S-04", "S-05", "S-06", "S-07", "S-08", "BENCH R1", "REAGENTS", "GLOVES", "TOOLS", "SLIDES", "VIALS", "GLOVE BOX", "N2"]
    for i, text in enumerate(texts):
        x, y = i % 4 * w, i // 4 * h; d.rectangle([x + 5, y + 6, x + 17, y + h - 7], fill=(196, 72, 24) if text in ("WASTE", "-80 °C", "REAGENTS") else (24, 70, 150))
        d.text((x + 28, y + h / 2), text, fill=ink, font=font(38 if len(text) < 8 else 32), anchor="lm")
    save(image, "prints")
    r = np.random.default_rng(21); image = Image.new("RGB", (1024, 512), (0, 0, 0)); d = ImageDraw.Draw(image); cyan, dim, amber = (90, 196, 226), (20, 60, 78), (240, 170, 60)
    # a culture's growth: a curve with its limits
    d.rectangle([0, 0, 511, 319], fill=(3, 8, 13)); d.rectangle([0, 0, 511, 38], fill=(9, 30, 42)); d.text((12, 19), "CULTURE 7  /  GROWTH", fill=cyan, font=font(21), anchor="lm")
    d.text((500, 19), "DAY 41", fill=cyan, font=font(21), anchor="rm")
    for x in range(20, 380, 30): d.line([(x, 54), (x, 296)], fill=(8, 25, 34))
    for y in range(56, 300, 24): d.line([(20, y), (370, y)], fill=(8, 25, 34))
    d.line([(20, 54), (20, 298), (372, 298)], fill=dim, width=3); d.line([(20, 96), (370, 96)], fill=(150, 40, 26), width=2)
    curve = [(22 + i * 3.4, 286 - 206 / (1 + math.exp(-(i - 62) / 9)) + r.normal(0, 2)) for i in range(103)]; d.line(curve, fill=amber, width=4)
    d.line([(22 + i * 3.4, 270 - 60 / (1 + math.exp(-(i - 50) / 14)) + r.normal(0, 1.5)) for i in range(103)], fill=cyan, width=3)
    for k, (text, value, colour) in enumerate((("TEMP", "37.0", cyan), ("CO2 %", "5.1", cyan), ("OD", "2.84", amber))):
        d.rounded_rectangle([388, 54 + k * 84, 500, 128 + k * 84], 6, outline=dim, width=2); d.text((396, 70 + k * 84), text, fill=(60, 130, 150), font=font(17), anchor="lm")
        d.text((492, 104 + k * 84), value, fill=colour, font=font(34), anchor="rm")
    # the glove box's readout, small ones
    d.rectangle([512, 0, 1023, 153], fill=(3, 8, 13))
    for k, (text, value) in enumerate((("O2 ppm", "0.4"), ("H2O ppm", "0.7"), ("mbar", "-2.1"))):
        x = 528 + k * 168; d.text((x, 34), text, fill=(60, 130, 150), font=font(28), anchor="lm"); d.text((x, 100), value, fill=cyan, font=font(68), anchor="lm")
    for y, text, colour in ((330, "37.0 °C", amber), (400, "-80.2 °C", (120, 200, 255))):
        d.rectangle([520, y, 689, y + 63], fill=(3, 7, 10)); d.text((605, y + 32), text, fill=colour, font=font(38), anchor="mm")
    # what the microscope sees: cells with their nuclei
    n = 2; cells = Image.new("RGB", (307 * n, 192 * n), (2, 8, 12)); c = ImageDraw.Draw(cells); places = []
    for _ in range(900):
        q = (r.uniform(0, 307 * n), r.uniform(0, 192 * n)); s = r.uniform(17, 31) * n / 2
        if all(math.dist(q, p) > 0.93 * (s + t) for p, t in places): places.append((q, s))
    for (x, y), s in places:
        turn = r.uniform(0, 6.3)
        ring = [(x + s * (1 + 0.12 * math.sin(3 * t + turn)) * math.cos(t), y + s * (0.9 + 0.1 * math.sin(2 * t + turn)) * math.sin(t)) for t in np.linspace(0, 2 * math.pi, 28, endpoint=False)]
        g = r.uniform(0.6, 1.1)
        c.polygon(ring, fill=(int(8 * g), int(66 * g), int(58 * g)), outline=(int(40 * g), int(190 * g), int(140 * g))); k = s * r.uniform(0.32, 0.45); x += r.uniform(-0.2, 0.2) * s
        y += r.uniform(-0.2, 0.2) * s; c.ellipse([x - k, y - k, x + k, y + k], fill=(int(70 * g), int(90 * g), int(225 * g)))
    cells = cells.filter(ImageFilter.GaussianBlur(1.3)).resize((307, 192), Image.Resampling.LANCZOS); image.paste(cells, (0, 320)); d.line([(228, 498), (288, 498)], fill=(220, 230, 230), width=3)
    d.text((258, 484), "20 µm", fill=(220, 230, 230), font=font(15), anchor="mm")
    save(image, "glow")
    # frost on the freezer's window: the tubes behind it as shadows, needles of ice from the rim
    s = 512; y, x = np.mgrid[0:s, 0:s] / (s / 2) - 1; radius = np.hypot(x, y); back = Image.new("L", (s, s), 120); c = ImageDraw.Draw(back)
    for i in range(6):
        c.rounded_rectangle([42 + i * 74, 120, 96 + i * 74, 262], 12, fill=36); c.rounded_rectangle([42 + i * 74, 300, 96 + i * 74, 460], 12, fill=30)
        c.rectangle([42 + i * 74, 120, 96 + i * 74, 140], fill=170 if i % 2 else 90)
    c.rectangle([0, 262, s, 276], fill=200); back = np.asarray(back.filter(ImageFilter.GaussianBlur(11)), float) / 255
    ice = Image.new("L", (s, s), 0); c = ImageDraw.Draw(ice)
    for _ in range(620):
        a = r.uniform(0, 2 * math.pi); p = np.array([math.cos(a), math.sin(a)]) * r.uniform(0.8, 1.02); a += math.pi + r.normal(0, 0.55); l = r.uniform(0.08, 0.42)
        q = p + l * np.array([math.cos(a), math.sin(a)]); g = int(r.uniform(60, 200)); to = lambda v: tuple((v + 1) * s / 2)
        c.line([to(p), to(q)], fill=g, width=int(r.integers(1, 4)))
        for t in np.arange(0.2, 0.95, 0.13):
            for side in (-1, 1): e = p + (q - p) * t; b = a + side * 1.05; c.line([to(e), to(e + (1 - t) * 0.3 * l * np.array([math.cos(b), math.sin(b)]))], fill=int(g * 0.8), width=1)
    ice = np.asarray(ice.filter(ImageFilter.GaussianBlur(0.8)), float) / 255
    grain = np.asarray(Image.fromarray((r.random((s // 4, s // 4)) * 255).astype(np.uint8)).resize((s, s), Image.Resampling.BICUBIC), float) / 255
    rim = np.clip((radius - 0.45) / 0.5, 0, 1) ** 1.5; v = back * (1 - 0.6 * rim) * (0.85 + 0.3 * grain) + (0.12 + 0.75 * rim) * ice * 0.6 + 0.16 * rim; v = v * np.clip(1.25 - 0.55 * radius ** 2, 0, 1)
    save(Image.fromarray((np.clip(v[..., None] * np.array([0.62, 0.86, 1.0]), 0, 1) * 235).astype(np.uint8)), "frost")
