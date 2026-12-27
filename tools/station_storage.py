# The Space Station scene's storage room: transport crates of one modular system in racks along the walls, under straps and a
# cargo net, gas bottles, one crate open, one adrift in front of a cold lamp. make_station_models.py builds it with
# station_kit.py. Needs numpy, and Pillow for the prints.
#
# Metres, in the room's frame: x to the right, y up from the floor, z back to the hatch. Along a wall: p along it, y up, d out
# of it into the room (LEFT_WALL, RIGHT_WALL, FAR_WALL); p runs from the hatch on the left and from the far wall on the right.
import math, random
import numpy as np
from station_kit import *

DOOR = 70
BAYS = [(WALL, 1.62), (1.62, 3.1), (3.1, -ROOM_END)]
FRAMES = (WALL + 0.04, 1.62, 3.1, -ROOM_END - 0.04)
HALF = ROOM[2][0]                           # half the room's width
LEFT_WALL = matrix((0, 0, -1), (0, 1, 0), (1, 0, 0), (-HALF, 0, 0))
RIGHT_WALL = matrix((0, 0, 1), (0, 1, 0), (-1, 0, 0), (HALF, 0, ROOM_END))
FAR_WALL = moved(0, 0, ROOM_END)
BACK, DEEP = 0.05, 0.6                      # the crates' backs before the wall, the racks' depth
FRONT = BACK + DEEP
LAMP = (0.0, 2.396, -4.3)                   # the cold lamp's middle, its size across and along the room
LAMP_SIZE = (0.2, 0.34)
BOTTLES = 3.3                               # the first gas bottle, along the left wall
BEACON = (HIGH_RIGHT, 0.32, 2.36)           # the status lamp: its strip, across, along

MATERIALS = {   # colour, roughness (None: matte), metal, images
    "storage_white": ((0.6, 0.61, 0.6), None, 0, ""), "storage_grey": ((0.27, 0.285, 0.3), None, 0, ""), "storage_orange": ((0.5, 0.15, 0.025), None, 0, ""),
    "storage_blue": ((0.026, 0.038, 0.07), None, 0, ""), "storage_fabric": ((0.5, 0.5, 0.47), None, 0, ""), "storage_foam": ((0.085, 0.088, 0.095), None, 0, ""),
    "storage_strap": ((0.55, 0.16, 0.02), None, 0, ""), "storage_webbing": ((0.33, 0.34, 0.35), None, 0, ""), "storage_net": ((0.02, 0.022, 0.026), None, 0, ""),
    "storage_bottle": ((0.5, 0.51, 0.5), 0.3, 0, ""), "storage_lamp": ((0.5, 0.51, 0.5), None, 0, ""), "storage_labels": ((0.8, 0.8, 0.8), None, 0, "map_Kd station_storage_labels.png\n"),
    "storage_screen": ((0, 0, 0), None, 0, "map_Ke station_storage_screen.png\nKe 1 1 1\n"), "storage_led": ((0, 0, 0), None, 0, "Ke 0.2 0.9 1\n")}

# --- small parts
class Chamfered(Model):
    """the same model, its boxes with one flat chamfer along the edges, shaded round: 44 facets, not 108 or 300"""
    def __init__(self, m): self.__dict__ = m.__dict__
    def box(self, lo, hi, r, material, frame=None, detail=1):
        lo, hi = np.minimum(lo, hi).astype(float), np.maximum(lo, hi).astype(float); c, h = (lo + hi) / 2, (hi - lo) / 2; r = min(r, *(h * 0.99)); points, at, faces = [], {}, []
        for x in (-1, 1):                   # a corner has a point on each of its three sides
            for y in (-1, 1):
                for z in (-1, 1):
                    for axis in range(3): s = np.array((x, y, z)); at[x, y, z, axis] = len(points); points.append(c + s * (h - r) + s * r * (np.arange(3) == axis))
                    f = [at[x, y, z, k] for k in range(3)]; faces.append(f if x * y * z > 0 else f[::-1])
        for a in range(3):
            i, j = (a + 1) % 3, (a + 2) % 3
            def corner(sa, si, sj, axis): q = [0, 0, 0]; q[a], q[i], q[j] = sa, si, sj; return at[(*q, axis)]
            for s in (-1, 1): f = [corner(s, *q, a) for q in ((-1, -1), (1, -1), (1, 1), (-1, 1))]; faces.append(f if s > 0 else f[::-1])
            for si in (-1, 1):              # the edges along the axis
                for sj in (-1, 1): f = [corner(-1, si, sj, i), corner(1, si, sj, i), corner(1, si, sj, j), corner(-1, si, sj, j)]; faces.append(f[::-1] if si * sj > 0 else f)
        self.add(points, faces, material, frame)
def block(m, lo, hi, material, frame=None):
    """a plain box of 12 facets, for what is too small for round edges"""
    (a, b, c), (x, y, z) = lo, hi
    m.add([(a, b, c), (x, b, c), (x, y, c), (a, y, c), (a, b, z), (x, b, z), (x, y, z), (a, y, z)], [[3, 2, 1, 0], [4, 5, 6, 7], [0, 1, 5, 4], [1, 2, 6, 5], [2, 3, 7, 6], [3, 0, 4, 7]],
            material, frame)
def smooth_line(points, fine):
    """a curve through the points"""
    p = np.asarray(points, float); p = np.vstack([2 * p[0] - p[1], p, 2 * p[-1] - p[-2]]); line = []
    for i in range(1, len(p) - 2):
        for k in range(fine):
            t = k / fine; a, b, c, d = p[i - 1:i + 3]; line.append(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
    return np.array(line + [p[-2]])
def cord(m, line, r, material, frame=None, steps=5, closed=False):
    """a round cord along a line as it is"""
    q = np.asarray(line, float); n = len(q); x = unit(np.cross(q[1] - q[0], (0.31, 0.9, 0.23))); rings = []
    for i in range(n):
        way = unit(q[(i + 1) % n] - q[i - 1]) if closed else unit(q[min(i + 1, n - 1)] - q[max(i - 1, 0)]); x = unit(x - way * (x @ way)); y = np.cross(way, x)
        rings.append([q[i] + r * (math.cos(2 * math.pi * k / steps) * x + math.sin(2 * math.pi * k / steps) * y) for k in range(steps)])
    m.loft(rings + rings[:1] if closed else rings, material, frame, caps=not closed)
def ribbon(m, line, sides, width, material, frame=None, thick=0.0028):
    """a strap along a line, its width towards the sides"""
    q = np.asarray(line, float); n = len(q); rings = []
    for i in range(n):
        a, b = q[i] - q[max(i - 1, 0)], q[min(i + 1, n - 1)] - q[i]; way = unit((unit(a) if i else 0) + (unit(b) if i < n - 1 else 0))
        x = np.asarray(sides[i], float); x = unit(x - way * (x @ way)); y = np.cross(way, x)
        rings.append([q[i] + sx * width / 2 * x + sy * thick / 2 * y for sx, sy in ((1, 1), (-1, 1), (-1, -1), (1, -1))])
    m.loft(rings, material, frame, caps=True)
def buckle(m, g, material, tail=0.17, bend=0.6):
    """a cam buckle in its strap's frame (x across, y along, z out), the strap's end afloat behind it"""
    m.box((-0.034, -0.032, 0.001), (0.034, 0.032, 0.013), 0.004, "alu", g); m.box((-0.025, -0.026, 0.011), (0.025, 0.016, 0.021), 0.004, "frame", g)
    if tail:
        s = np.linspace(0, 1, 9)
        line = [(0, -0.03 - tail * math.sin(t * bend * 1.6) / (bend * 1.6), 0.008 + tail * (1 - math.cos(t * bend * 1.6)) / (bend * 1.6) + 0.012 * math.sin(5 * t) * t) for t in s]
        ribbon(m, line, [(1, 0, 0.35 * t) for t in s], 0.044, material, g)
def ring(m, g, r=0.024):
    """a tie-down ring on its foot, half raised"""
    m.box((-0.026, -0.017, 0), (0.026, 0.017, 0.009), 0.003, "alu", g)
    cord(m, [(r * math.cos(a), 0.01 + r * (1 + math.sin(a)) * 0.6, 0.012 + r * (1 + math.sin(a)) * 0.75) for a in np.linspace(0, 2 * math.pi, 13)[:-1]], 0.0042, "alu", g, 5, True)
def track(m, f, a, b, at, holes=True):
    """a rail, lying in a strip's frame along the room"""
    m.box((at - 0.02, a, -0.004), (at + 0.02, b, 0.009), 0.003, "pipe", f); n = int((b - a) / 0.12) * holes
    for i in range(n):
        y = a + (b - a) * (i + 0.5) / n; m.add([(at + 0.009 * math.cos(math.pi / 3 * k), y + 0.013 * math.sin(math.pi / 3 * k), 0.0102) for k in range(6)], [list(range(6))], "dark", f)
def handrail(m, f, a, b, z=0.075):
    """a blue rail on two feet, from a to b in a strip's plane"""
    ends = np.array([(*a, z), (*b, z)]); l = np.linalg.norm(ends[1] - ends[0]); x = unit(ends[1] - ends[0]); g = f @ matrix(x, np.cross((0, 0, 1), x), (0, 0, 1), ends[0])
    m.box((0, -0.017, -0.009), (l, 0.017, 0.009), 0.008, "rail", g, 2)
    for t in (0.03, l - 0.03): m.box((t - 0.026, -0.024, -0.016), (t + 0.026, 0.024, 0.014), 0.006, "alu", g); m.box((t - 0.012, -0.013, -z), (t + 0.012, 0.013, -0.012), 0.004, "alu", g)
def print_at(m, g, x, y, w, cell, z=0.001, h=None):
    """a print of the atlas (4 x 4, from the top left), its middle at x, y"""
    h = h or w * 0.75; u, v = (cell % 4) / 4, 1 - (cell // 4 + 1) / 4; e = 0.004
    m.quad([(x - w / 2, y - h / 2, z), (x + w / 2, y - h / 2, z), (x + w / 2, y + h / 2, z), (x - w / 2, y + h / 2, z)], "storage_labels", g, (u + e, v + e, u + 0.25 - e, v + 0.25 - e))

# --- crates: x along the front, y up, z to the front, from the lower left corner at the back; the size includes the play
RECESS = 0.012                              # the sides lie behind the edges and ribs
def crate_side(m, g, w, h, colour, cell=None, rich=True):
    """a side's ribs, its handle and its print, on the plane of its edges"""
    low, high = 0.055, h - 0.1; inner = -RECESS
    for x in ((0.5 * w, w - 0.085) if cell is not None else (0.26 * w, 0.74 * w)): block(m, (x - 0.011, low - 0.01, inner - 0.004), (x + 0.011, high + 0.01, -0.0015), colour, g)
    if not rich: return
    x, y = (0.5 * w + w - 0.085) / 2 if cell is not None else w / 2, high - 0.055; wide = min(0.07, 0.21 * w - 0.02) if cell is not None else min(0.075, 0.2 * w)
    block(m, (x - wide, y - 0.032, inner - 0.002), (x + wide, y + 0.032, inner + 0.0012), "dark", g)
    m.box((x - wide + 0.008, y - 0.002, inner + 0.001), (x + wide - 0.008, y + 0.018, inner + 0.011), 0.004, "frame", g)
    if cell is not None: l = min(0.27, 0.5 * w - 0.095, (high - low - 0.02) / 0.75); print_at(m, g, 0.072 + l / 2 - 0.004, high - 0.008 - l * 0.375, l, cell, inner + 0.001)
def crate(m, f, w, h, d, colour, cell, lid=True, full=False, ends=(True, True), led=False):
    """full: seen from every side"""
    s = 0.004; f = f @ moved(s, s, s); w, h, d = w - 2 * s, h - 2 * s, d - 2 * s; e = RECESS
    m.box((e, 0.01, e), (w - e, h - 0.082, d - e), 0.006, colour, f); m.box((0, 0, 0), (w, 0.05, d), 0.012, colour, f)
    m.box((0, h - 0.1, 0), (w, h - 0.079, d), 0.007, colour, f)
    if lid:
        block(m, (0.012, h - 0.082, 0.012), (w - 0.012, h - 0.07, d - 0.012), "dark", f); m.box((0, h - 0.073, 0), (w, h, d), 0.014, colour, f)
        if full: m.box((0.07, h - 0.01, 0.07), (w - 0.07, h + 0.004, d - 0.07), 0.006, colour, f)
        for x in (0.27 * w, 0.73 * w):
            m.box((x - 0.02, h - 0.108, d - 0.004), (x + 0.02, h - 0.03, d + 0.007), 0.004, "alu", f); block(m, (x - 0.011, h - 0.096, d + 0.006), (x + 0.011, h - 0.052, d + 0.0125), "frame", f)
    k = 0.052; o = 0.003                    # the guards on the corners
    for x in (0, 1):
        for y in (0, 1) if lid else (0,):
            for z in (0, 1) if full else (1,):
                a = np.array([x * (w - k) + o * (2 * x - 1), y * (h - k) + o * (2 * y - 1), z * (d - k) + o * (2 * z - 1)]); m.box(a, a + k, 0.01, "frame", f)
    crate_side(m, f @ moved(0, 0, d), w, h, colour, cell)
    if ends[0] or full: crate_side(m, f @ matrix((0, 0, 1), (0, 1, 0), (-1, 0, 0), (0, 0, 0)), d, h, colour)
    if ends[1] or full: crate_side(m, f @ matrix((0, 0, -1), (0, 1, 0), (1, 0, 0), (w, 0, d)), d, h, colour)
    if full: crate_side(m, f @ matrix((-1, 0, 0), (0, 1, 0), (0, 0, -1), (w, 0, 0)), w, h, colour, 9)
    if led: block(m, (w - 0.075, 0.018, d), (w - 0.03, 0.026, d + 0.0015), "storage_led", f)

def strap(m, wall, boxes, a, b, at, across=False, material="storage_strap", hold=None, width=0.046, tail=0.17, bend=0.6):
    """a strap drawn tight from a to b over the boxes (from, to, how far out): up at p = at, or across at y = at. Ends and boxes
    as (along, d) and (along, along, d). It takes the shortest way around them, so it touches what it holds"""
    r = 0.012; points = [a, b]
    for t0, t1, d in boxes:
        for k in range(5):
            s = math.pi / 2 * k / 4; points += [(t0 + r - (r + 0.003) * math.cos(s), d - r + (r + 0.003) * math.sin(s)), (t1 - r + (r + 0.003) * math.cos(s), d - r + (r + 0.003) * math.sin(s))]
    hull = []
    for q in sorted(points):
        while len(hull) > 1 and (hull[-1][0] - hull[-2][0]) * (q[1] - hull[-2][1]) - (hull[-1][1] - hull[-2][1]) * (q[0] - hull[-2][0]) >= 0: hull.pop()
        hull.append(q)
    place = lambda t, d: np.array((t, at, d) if across else (at, t, d)); line = [place(*q) for q in hull]; side = (0, 1, 0) if across else (1, 0, 0)
    ribbon(m, line, [side] * len(line), width, material, wall)
    for q, n in ((line[0], line[1]), (line[-1], line[-2])):                                                     # a hook at either end
        y = unit(n - q); z = unit(np.cross(side, y)); m.box((-0.028, -0.006, -0.006), (0.028, 0.034, 0.006), 0.004, "alu", wall @ matrix(np.cross(y, z), y, z, q))
    if hold is not None:
        for q, n in zip(hull, hull[1:]):
            if q[0] <= hold <= n[0]:
                y = -unit(place(*n) - place(*q)) if across else unit(place(*n) - place(*q)); z = np.cross(side, y) if not across else np.cross(y, side); z = z if z[2] > 0 else -z
                s = (hold - q[0]) / (n[0] - q[0]); buckle(m, wall @ matrix(np.cross(y, z), y, z, place(hold, q[1] + (n[1] - q[1]) * s)), material, tail, bend)

# --- the room's shell
def plate(m, outline, frame, material="panel", thick=0.03, r=0.006):
    """a panel of any convex outline, its edge rounded"""
    def inset(k):
        n = len(outline); out = []
        for i in range(n):
            a, b, c = (np.array(outline[j % n], float) for j in (i - 1, i, i + 1)); u, v = unit(b - a), unit(c - b); p, q = np.array([-u[1], u[0]]), np.array([-v[1], v[0]]); s = unit(p + q)
            out.append(b + s * k / (s @ p))
        return out
    rings = [[(*p, z) for p in inset(k)] for k, z in ((0, -thick), (0, -r), (0.3 * r, -0.3 * r), (r, 0))]; m.loft(rings, material, frame)
    m.add(rings[-1], [list(range(len(outline)))], material, frame)
def clipped(outline, a, b, c):
    """the part of an outline where a x + b y <= c"""
    out = []; n = len(outline)
    for i in range(n):
        p, q = outline[i], outline[(i + 1) % n]; s, t = a * p[0] + b * p[1] - c, a * q[0] + b * q[1] - c
        if s <= 0: out.append(p)
        if (s < 0 < t) or (t < 0 < s): k = s / (s - t); out.append((p[0] + (q[0] - p[0]) * k, p[1] + (q[1] - p[1]) * k))
    return out
def shell(m):
    I = np.eye(4); end = -ROOM_END; on = lambda strip: on_strip(I, strip, ROOM)
    for strip in range(8): l = length_of(strip, ROOM); m.quad([(-0.03, WALL, -0.05), (l + 0.03, WALL, -0.05), (l + 0.03, end + 0.05, -0.05), (-0.03, end + 0.05, -0.05)], "dark", on(strip))
    grown = section(HALF + 0.06, 2.4 + 0.12, 0.45 + 0.03); m.add([(x, y - 0.06, ROOM_END - 0.05) for x, y in grown], [list(range(8))], "dark")
    for b, (u0, u1) in enumerate(BAYS):
        a, z = u0 + (0.085 if b == 0 else 0.045), u1 - (0.085 if b == 2 else 0.045); middle = (a + z) / 2; put = lambda *q, **k: panel(m, I, *q, section=ROOM, **k)
        for v0, v1, material in ((0, 0.58, "panel"), (0.58, 1.62, "floor"), (1.62, 2.2, "panel")): put(FLOOR, v0, v1, a, z, material, screws=False)
        for strip in (LOW_LEFT, LOW_RIGHT): put(strip, 0, length_of(strip, ROOM), a, z, style="vent" if (b + (strip == LOW_LEFT)) % 2 else "plain", screws=False)
        for strip in (HIGH_LEFT, HIGH_RIGHT): put(strip, 0, length_of(strip, ROOM), a, z, style="vent" if (b + (strip == HIGH_LEFT)) % 2 == 0 else "raised", screws=False)
        for strip in (LEFT, RIGHT):         # behind the crates: plain
            seen = strip == LEFT and b == 0
            for v0, v1 in ((0, 0.75), (0.75, 1.5)): put(strip, v0, v1, a, z, style=("raised" if v0 else "handle") if seen else "plain", screws=seen)
        for v0, v1 in ((0, 0.8), (1.4, 2.2)): put(CEILING, v0, v1, a, z, style="raised" if (b + (v0 > 0)) % 2 else "plain", screws=b == 2)
        # the lamp's tray between them; only the last one's lamp is on
        f = on(CEILING); half, c = (0.46, middle) if b < 2 else (0.19, -LAMP[2]); (x0, x1), (y0, y1) = (0.811, 1.389), (c - half, c + half)
        for lo, hi in (((x0, a + GAP), (x1, y0)), ((x0, y1), (x1, z - GAP)), ((x0, y0 + 0.004), (0.94, y1 - 0.004)), ((1.26, y0 + 0.004), (x1, y1 - 0.004))):
            if hi[1] - lo[1] > 0.03: m.box((*lo, -0.03), (*hi, 0), 0.006, "panel", f)
        m.quad([(0.93, y0 - 0.01, -0.046), (1.27, y0 - 0.01, -0.046), (1.27, y1 + 0.01, -0.046), (0.93, y1 + 0.01, -0.046)], "tray", f)
        if b < 2:
            for x in (1.04, 1.16): m.rod((x, y0 + 0.03, -0.012), (x, y1 - 0.03, -0.012), 0.017, "storage_lamp", f, 10)
            for y in (y0 + 0.05, y1 - 0.05): m.box((0.95, y - 0.018, -0.045), (1.25, y + 0.018, 0.012), 0.006, "frame", f)
    # the frames around the section
    def outline(inset, at):
        out = []
        for i in range(8):
            a, b, c = (np.array(ROOM[j % 8]) for j in (i - 1, i, i + 1)); u, v = unit(b - a), unit(c - b); n1, n2 = np.array([-u[1], u[0]]), np.array([-v[1], v[0]]); s = unit(n1 + n2)
            out.append((*(b + s * inset / (s @ n1)), -at))
        return out
    w, r = 0.04, 0.012
    for u in FRAMES: m.loft([outline(-0.05, u - w), outline(0.028 - r, u - w), outline(0.028, u - w + r), outline(0.028, u + w - r), outline(0.028 - r, u + w), outline(-0.05, u + w)], "frame")
    for strip, at, r in ((HIGH_LEFT, 0.028, 0.012), (HIGH_LEFT, 0.06, 0.007), (HIGH_RIGHT, 0.6, 0.012)): m.rod((at, WALL, 0.02 + r), (at, end, 0.02 + r), r, "pipe", on(strip), 8)
    # the far wall: plates between the corners
    inner = clipped(clipped(clipped(clipped([(-1.49, 0.045), (1.49, 0.045), (1.49, 2.355), (-1.49, 2.355)], -1, -1, 1.05), 1, -1, 1.05), 1, 1, 3.45), -1, 1, 3.45)
    columns, rows = (-1.6, -0.5, 0.5, 1.6), (0, 0.84, 1.62, 2.4)
    for i in range(3):
        for j in range(3):
            q = clipped(clipped(clipped(clipped(inner, -1, 0, -columns[i] - GAP), 1, 0, columns[i + 1] - GAP), 0, -1, -rows[j] - GAP), 0, 1, rows[j + 1] - GAP); plate(m, q, FAR_WALL)
            if j and i == 1: [screw(m, x, y, 0, FAR_WALL) for x in (-0.445, 0.445) for y in (rows[j] + 0.05, min(rows[j + 1], 2.36) - 0.05)]
    for x in (-0.36, 0.36): m.box((x - 0.013, 1.7, -0.01), (x + 0.013, 2.28, 0.016), 0.006, "panel", FAR_WALL)
    print_at(m, FAR_WALL, 0, 1.99, 0.46, 10)
    # rails with rings: on the floor and along the walls' slanted edges
    f = on(FLOOR)
    for x in (0.6, 1.6):
        track(m, f, WALL + 0.12, 3.9, x)
        for u in (0.9, 1.5, 2.1, 2.7, 3.3, 3.8): ring(m, f @ moved(x, u, 0.008) @ turned((0, 0, 1), 0 if u * 10 % 4 > 1 else 180))
    for strip, a in ((LOW_LEFT, 1.7), (LOW_RIGHT, 0.36), (HIGH_LEFT, 1.7), (HIGH_RIGHT, 0.36)): track(m, on(strip), a, 4.5, 0.318, False)
    for u in (1.02, 2.36): handrail(m, on(CEILING), (0.12, u), (0.68, u)); handrail(m, on(CEILING), (1.52, u), (2.08, u))
    handrail(m, on(LEFT), (0.2, 1.545), (1.3, 1.545), 0.045)

# --- the racks and what stands in them
LOW, HIGH = (0.238, 0.243), (2.162, 0.243)  # where straps hook into the slanted edges' rails: y, d
def posts(m, wall, at, top=1.95):
    for p in at:
        m.box((p - 0.017, 0.0, FRONT - 0.045), (p + 0.017, top, FRONT - 0.008), 0.005, "frame", wall); m.box((p - 0.035, 0.0, FRONT - 0.07), (p + 0.035, 0.01, FRONT + 0.02), 0.003, "alu", wall)
        for y in (0.452, top - 0.018): m.box((p - 0.012, y - 0.014, 0.0), (p + 0.012, y + 0.014, FRONT - 0.03), 0.004, "frame", wall)
def shelf(m, wall, p0, p1, y): m.box((p0, y - 0.017, FRONT - 0.05), (p1, y - 0.001, FRONT - 0.006), 0.004, "alu", wall); block(m, (p0, y - 0.017, 0.06), (p1, y - 0.004, 0.09), "dark", wall)
def racks(m):
    R, L = RIGHT_WALL, LEFT_WALL; put = lambda wall, p, y, w, h, d, colour, cell, **k: crate(m, wall @ moved(p, y, BACK + DEEP - d if k.pop("flush", True) else BACK), w, h, d, colour, cell, **k)
    white, grey, orange, blue = ("storage_" + c for c in ("white", "grey", "orange", "blue")); A, B = 0.47, 0.89
    # the right wall, from the far end to the hatch
    posts(m, R, (0.035, 1.5, 2.98)); posts(m, R, (4.26,), 1.51)
    for y in (A, B, 1.51): shelf(m, R, 0.05, 1.485, y)
    for y in (A, B, 1.31): shelf(m, R, 1.515, 2.965, y)
    for y in (A, B, 1.505): shelf(m, R, 2.995, 4.245, y)
    put(R, 0.06, A, 0.8, 0.4, 0.6, white, 3); put(R, 0.86, A, 0.6, 0.4, 0.6, grey, 1)
    put(R, 0.06, B, 0.8, 0.6, 0.6, grey, 5); put(R, 0.86, B, 0.6, 0.6, 0.6, white, 0)
    put(R, 0.06, 1.51, 0.4, 0.4, 0.4, white, 7, flush=False); put(R, 0.46, 1.51, 0.4, 0.4, 0.6, grey, 4, led=True); put(R, 0.86, 1.51, 0.6, 0.4, 0.4, white, 6, flush=False)
    put(R, 1.54, A, 0.6, 0.4, 0.6, white, 8); put(R, 2.14, A, 0.8, 0.4, 0.6, grey, 1)
    put(R, 2.34, B, 0.6, 0.4, 0.6, white, 2); opened(m, R @ moved(1.54, B, 0))
    put(R, 1.54, 1.31, 0.6, 0.6, 0.6, white, 3); put(R, 2.14, 1.31, 0.8, 0.6, 0.6, grey, 0)
    put(R, 3.02, A, 0.6, 0.4, 0.6, orange, 5); put(R, 3.62, A, 0.6, 0.4, 0.6, white, 3)
    put(R, 3.02, B, 0.6, 0.6, 0.6, white, 1); put(R, 3.62, B, 0.6, 0.6, 0.6, grey, 6)
    base = (A - 0.018, A, FRONT - 0.006)
    strap(m, R, [base, (A, 0.87, FRONT), (B, 1.49, FRONT), (1.51, 1.91, 0.45)], LOW, HIGH, 1.16, hold=1.2)
    strap(m, R, [base, (A, 0.87, FRONT), (B, 1.49, FRONT)], LOW, HIGH, 0.26, hold=0.72, material="storage_webbing", bend=0.9)
    strap(m, R, [base, (A, 0.87, FRONT), (B, 1.29, FRONT), (1.31, 1.91, FRONT)], LOW, HIGH, 2.64, hold=1.08, material="storage_webbing", bend=-0.5)
    strap(m, R, [(1.54, 2.14, FRONT), (2.14, 2.94, FRONT)], (1.497, FRONT - 0.03), (2.99, FRONT - 0.03), 1.62, True, hold=1.99)
    strap(m, R, [base, (A, 0.87, FRONT), (B, 1.49, FRONT)], LOW, (1.6, 0.02), 3.32, hold=1.2); strap(m, R, [base, (A, 0.87, FRONT), (B, 1.49, FRONT)], LOW, (1.6, 0.02), 3.92, hold=0.98, bend=1.0)
    # below the rack
    crate(m, R @ moved(1.86, 0.012, 0.52), 0.6, 0.4, 0.4, grey, 4); strap(m, R, [(0.012, 0.412, 0.92)], (0.012, 1.05), (0.462, 0.66), 2.16, hold=0.27, tail=0.12)
    crate(m, R @ moved(0.72, 0.012, 0.52), 0.6, 0.4, 0.4, white, 2); strap(m, R, [(0.012, 0.412, 0.92)], (0.012, 1.05), (0.462, 0.66), 1.02, material="storage_webbing")
    # the left wall's far end, behind the net and the bottles
    posts(m, L, (3.83, 4.49))
    for y in (A, 1.09, 1.51): shelf(m, L, 3.845, 4.475, y)
    put(L, 3.86, A, 0.6, 0.6, 0.6, white, 0); put(L, 3.86, 1.09, 0.6, 0.4, 0.6, blue, 4, led=True); put(L, 3.86, 1.51, 0.6, 0.4, 0.6, white, 7)
    strap(m, L, [base, (A, 1.07, FRONT), (1.09, 1.49, FRONT), (1.51, 1.91, FRONT)], LOW, HIGH, 4.16, hold=0.95)
    # the far wall: two rows on the floor, and the gap that one crate has left
    F = FAR_WALL; top = 0.63
    for x in (-0.86, 0.0, 0.86): block(m, (x - 0.02, 0.001, 0.04), (x + 0.02, 0.028, FRONT + 0.03), "frame", F)
    crate(m, F @ moved(-0.83, 0.03, BACK), 0.8, 0.6, 0.6, grey, 5); crate(m, F @ moved(0.03, 0.03, BACK), 0.8, 0.6, 0.6, white, 1)
    crate(m, F @ moved(-0.83, top + 0.01, BACK), 0.6, 0.4, 0.6, white, 6); crate(m, F @ moved(-0.22, top + 0.01, BACK), 0.4, 0.4, 0.4, grey, 2)
    strap(m, F, [(0.03, top, FRONT), (top + 0.01, 1.04, FRONT)], (0.012, 0.75), (1.3, 0.012), -0.53, hold=0.8)
    strap(m, F, [(0.03, top, FRONT), (top + 0.01, 1.04, 0.45)], (0.012, 0.75), (1.3, 0.012), -0.02, hold=0.4, material="storage_webbing")
    strap(m, F, [(0.03, top, FRONT)], (0.012, 0.75), (0.95, 0.012), 0.66, hold=0.36)
    for x, y in ((-0.53, 1.3), (-0.02, 1.3), (0.66, 0.95)): ring(m, F @ moved(x, y, 0) @ turned((0, 0, 1), 180))
    for x in (-0.53, -0.02, 0.66): ring(m, on_strip(np.eye(4), FLOOR, ROOM) @ moved(x + 1.1, -ROOM_END - 0.76, 0))
    # two crates at the ceiling, before the lamp
    for x, u, w, colour, cell in ((-0.98, 3.24, 0.6, white, 1), (0.42, 3.2, 0.6, grey, 6)):
        g = matrix((1, 0, 0), (0, 0, 1), (0, -1, 0), (x, 2.4, -u - 0.4)); crate(m, g @ moved(0, 0, 0.035), w, 0.4, 0.3, colour, cell, full=True)
        for t in (0.03, w - 0.03): m.box((t - 0.015, -0.05, 0), (t + 0.015, 0.45, 0.034), 0.004, "alu", g)
        strap(m, g, [(0.004, 0.396, 0.335)], (-0.09, 0.02), (0.49, 0.02), 0.5 * w)

def opened(m, f):
    """a crate on its back, open to the room: foam, canisters in it, the lid down on its hinge"""
    w, h, d = 0.8, 0.4, 0.6; colour = "storage_white"; back = BACK
    m.box((0.004, 0.004, back), (w - 0.004, h - 0.004, 0.4), 0.01, colour, f)
    for lo, hi in (((0.004, 0.004), (w - 0.004, 0.034)), ((0.004, h - 0.034), (w - 0.004, h - 0.004)), ((0.004, 0.034), (0.034, h - 0.034)), ((w - 0.034, 0.034), (w - 0.004, h - 0.034))):
        m.box((*lo, 0.39), (*hi, 0.585), 0.005, colour, f)
    m.box((0.034, 0.034, 0.39), (w - 0.034, h - 0.034, 0.53), 0.008, "storage_foam", f)
    r = 0.052; places = [(0.11 + 0.116 * i, y) for y in (0.125, 0.275) for i in range(4)]
    for i, (x, y) in enumerate(places):     # one place is empty
        disc = [(x + (r + 0.009) * math.cos(2 * math.pi * k / 20), y + (r + 0.009) * math.sin(2 * math.pi * k / 20), 0.5312) for k in range(20)]; m.add(disc, [list(range(20))], "dark", f)
        if i == 6: continue
        g = f @ moved(x, y, 0.45) @ turned((1, 0, 0), (-2, 1, 3, 0)[i % 4]); m.lathe([(r, 0), (r, 0.115), (r - 0.004, 0.123), (r - 0.018, 0.129)], "storage_bottle", g, 20)
        m.lathe([(r + 0.0008, 0.096), (r + 0.0008, 0.114)], ("storage_orange", "storage_blue")[i < 4], g, 20)
        m.lathe([(r - 0.018, 0.129), (0.02, 0.131), (0.02, 0.15), (0.017, 0.153), (1e-5, 0.153)], "alu", g, 14)
    m.box((0.575, 0.075, 0.5), (0.735, 0.325, 0.548), 0.008, "storage_grey", f); print_at(m, f, 0.655, 0.235, 0.12, 2, 0.549); m.box((0.615, 0.105, 0.547), (0.695, 0.13, 0.566), 0.005, "frame", f)
    for x in (0, 1):
        for y in (0, 1): a = np.array([x * (w - 0.052) + 0.002 * (1 - 2 * x), y * (h - 0.052) + 0.002 * (1 - 2 * y), 0.536]); m.box(a, a + 0.052, 0.01, "frame", f)
    lid = f @ moved(0, 0.0, 0.592) @ turned((1, 0, 0), 128); m.box((0.004, 0.006, -0.002), (w - 0.004, h - 0.004, 0.062), 0.014, colour, lid)
    m.box((0.045, 0.045, -0.014), (w - 0.045, h - 0.045, 0.002), 0.008, "storage_foam", lid)
    for x in (0.16, 0.64): m.rod((x - 0.05, 0.0, 0.594), (x + 0.05, 0.0, 0.594), 0.009, "alu", f, 10)
    for x in (0.22, 0.58): m.box((x - 0.02, h - 0.03, 0.03), (x + 0.02, h + 0.006, 0.055), 0.004, "alu", lid)
    for x in (0.03, w - 0.03):              # stays between the lid and the crate
        a = np.array((x, 0.21, 0.575)); b = ((np.linalg.inv(f) @ lid) @ np.array((x, 0.24, -0.004, 1)))[:3]; c = (a + b) / 2 + (0, 0.045, 0.02)
        cord(m, smooth_line([a, c, b], 6), 0.004, "storage_webbing", f)

# --- soft bags under a net on the left wall
def bag(m, f, centre, half, material, seed, cell=None):
    """a stuffed bag: a box with full sides, a seam around it, a handle"""
    n = 6; t = (-1, -0.82, -0.55, -0.2, 0.2, 0.55, 0.82, 1); r = random.Random(seed); a, b, c = (r.uniform(0, 6) for _ in range(3)); centre, half = np.array(centre), np.array(half)
    def point(q):
        q = np.array(q, float); l = (np.abs(q) ** n).sum() ** (1 / n); p = q / l
        fold = 0.02 * (math.sin(5 * p[0] + 3 * p[1] + a) * math.sin(4 * p[1] - 5 * p[2] + b) + 0.5 * math.sin(9 * p[0] * p[1] + 7 * p[2] + c)) * min(1, 2.2 * abs(1 - abs(p[2]))  + 0.15)
        return centre + half * p * (1 - 0.5 * abs(fold) - fold * 0.5)
    for axis in range(3):
        for sign in (-1, 1):
            i, j = (axis + 1) % 3, (axis + 2) % 3; k = len(t); points = []
            for u in t:
                for v in t: q = [0, 0, 0]; q[axis] = sign; q[i] = u; q[j] = v; points.append(point(q))
            faces = [[x * k + y, (x + 1) * k + y, (x + 1) * k + y + 1, x * k + y + 1] for x in range(k - 1) for y in range(k - 1)]
            m.add(points, faces if sign > 0 else [q[::-1] for q in faces], material, f)
    seam = []
    for k in range(28):
        s = 2 * math.pi * k / 28; q = np.array([math.cos(s), math.sin(s), 0]); q = q / np.abs(q[:2]).max(); q[2] = 0.45; seam.append(point(q) + 0.002 * np.array([math.cos(s), math.sin(s), 0]))
    cord(m, seam, 0.005, "storage_webbing", f, 4, True)
    if cell is not None: print_at(m, f @ moved(*(centre + half * (-0.1, 0.05, 1))), 0, 0, min(0.2, half[0] * 0.75), cell, 0.0025)
def bag_height(p, y, centre, half):
    q = 1 - np.abs((p - centre[0]) / half[0]) ** 6 - np.abs((y - centre[1]) / half[1]) ** 6; return np.where(q > 0, centre[2] + half[2] * np.clip(q, 0, 1) ** (1 / 6), 0)
def net(m):
    L = LEFT_WALL; white, grey = "storage_white", "storage_grey"; P, Y = (1.67, 3.08), (0.238, 2.162)
    boxes = [(1.85, 0.49, 0.6, 0.4, 0.46, grey, 6), (2.27, 1.42, 0.6, 0.4, 0.4, white, 5)]
    bags = [((2.71, 0.68, 0.245), (0.25, 0.205, 0.2), "storage_fabric", 3), ((2.13, 1.125, 0.27), (0.31, 0.205, 0.225), "storage_fabric", 9),
            ((2.69, 1.14, 0.22), (0.22, 0.2, 0.175), "storage_grey", None), ((2.05, 1.6, 0.21), (0.2, 0.21, 0.165), "storage_fabric", None)]
    for p, y, w, h, d, colour, cell in boxes: crate(m, L @ moved(p, y, BACK), w, h, d, colour, cell)
    for k, (centre, half, material, cell) in enumerate(bags): bag(m, L, centre, half, material, k, cell)
    # a net drawn over them: a skin under tension, held out by what is under it (relaxed on a grid), and a little slack
    step = 0.02; p, y = np.meshgrid(np.arange(P[0], P[1] + 1e-6, step), np.arange(Y[0], Y[1] + 1e-6, step), indexing="ij"); wall = np.maximum(0, np.maximum(0.45 - y, y - 1.95)); under = wall + 0.03
    for q in boxes: under = np.maximum(under, np.where((p > q[0] - 0.012) & (p < q[0] + q[2] + 0.012) & (y > q[1] - 0.012) & (y < q[1] + q[3] + 0.012), BACK + q[4] + 0.004, 0))
    for centre, half, *_ in bags: under = np.maximum(under, np.maximum.reduce([bag_height(p + a, y + b, centre, half) for a in (-0.014, 0, 0.014) for b in (-0.014, 0, 0.014)]))
    under = under + 0.006; skin = under.copy(); edge = wall + 0.012; free = np.zeros_like(p, bool); free[1:-1, 1:-1] = True; skin[~free] = edge[~free]
    for _ in range(3000):
        middle = np.zeros_like(skin); middle[1:-1, 1:-1] = (skin[2:, 1:-1] + skin[:-2, 1:-1] + skin[1:-1, 2:] + skin[1:-1, :-2]) / 4; skin = np.where(free, np.maximum(middle, under), skin)
    slack = np.clip((skin - under) / 0.08, 0, 1); skin = skin + slack * np.where(free, 0.012 + 0.014 * np.sin(7 * p + 1) * np.sin(6 * y + 2), 0)
    def height(a, b):
        i, j = min((a - P[0]) / step, p.shape[0] - 1.001), min((b - Y[0]) / step, p.shape[1] - 1.001); k, l = int(i), int(j); s, t = i - k, j - l
        return (skin[k, l] * (1 - s) + skin[k + 1, l] * s) * (1 - t) + (skin[k, l + 1] * (1 - s) + skin[k + 1, l + 1] * s) * t
    def thinned(line, limit=0.0025):
        if len(line) < 3: return line
        a, b = line[0], line[-1]; w = unit(b - a); off = [np.linalg.norm((q - a) - w * ((q - a) @ w)) for q in line]; k = int(np.argmax(off))
        return [a, b] if off[k] < limit else thinned(line[:k + 1], limit)[:-1] + thinned(line[k:], limit)
    mesh = 0.17; r = 0.0042
    for sign in (1, -1):                    # diagonal cords, both ways
        k = 0
        while True:
            start = P[0] - (Y[1] - Y[0]) + mesh * (k + 0.5); k += 1
            if start > P[1]: break
            line = []
            for s in np.arange(0, Y[1] - Y[0] + 1e-6, 0.018):
                a, b = start + s, (Y[0] + s if sign > 0 else Y[1] - s)
                if P[0] <= a <= P[1]: line.append(np.array([a, b, height(a, b) + 0.004]))
            if len(line) > 3: cord(m, thinned(line), r, "storage_net", L, 5)
    border = [np.array([a, b, height(a, b) + 0.006]) for a, b in [(P[0], b) for b in np.linspace(Y[0], Y[1], 14)] + [(a, Y[1]) for a in np.linspace(P[0], P[1], 6)[1:]] + [(P[1],
            b) for b in np.linspace(Y[1], Y[0], 14)[1:]] + [(a, Y[0]) for a in np.linspace(P[1], P[0], 6)[1:-1]]]
    cord(m, border, 0.009, "storage_strap", L, 6, True)
    for a in np.linspace(P[0] + 0.12, P[1] - 0.12, 5):
        for b in Y: g = L @ moved(a, b, 0.24) @ turned((1, 0, 0), 45 if b > 1 else -45); m.box((-0.012, -0.03, -0.012), (0.012, 0.03, 0.012), 0.004, "alu", g)
    for b in (0.62, 1.2, 1.78):
        for a in P: m.box((a - 0.022, b - 0.014, 0), (a + 0.022, b + 0.014, 0.03), 0.004, "alu", L)

def bottles(m):
    """gas in clamps on the left wall, between the net and the rack"""
    r = 0.084; low, high = 0.5, 1.6; L = LEFT_WALL; out = 0.06 + r
    for k, colour in enumerate(("storage_blue", "storage_orange", "storage_blue")):
        u = BOTTLES + 0.2 * k; g = L @ matrix((1, 0, 0), (0, 0, -1), (0, 1, 0), (u, 0, out))
        m.lathe([(1e-5, low), (r - 0.02, low), (r - 0.005, low + 0.008), (r, low + 0.025), (r, high)], "storage_bottle", g, 24)
        m.lathe([(r, high)] + [(0.02 + (r - 0.02) * math.cos(a), high + 0.085 * math.sin(a)) for a in np.linspace(0, math.pi / 2, 6)[1:]] + [(0.02, high + 0.1)], colour, g, 24)
        m.lathe([(0.026, high + 0.09), (0.026, high + 0.125), (0.016, high + 0.13), (0.016, high + 0.165), (1e-5, high + 0.165)], "alu", g, 12)
        m.lathe([(1e-5, high + 0.158), (0.034, high + 0.16), (0.036, high + 0.168), (0.036, high + 0.18), (0.03, high + 0.184), (1e-5, high + 0.184)], "rubber", g, 12)
        m.rod((0, 0, high + 0.145), (0.0, -0.05, high + 0.145), 0.011, "alu", g, 8)
        for y in (0.78, 1.36):
            m.lathe([(r + 0.0005, y - 0.022), (r + 0.006, y - 0.022), (r + 0.006, y + 0.022), (r + 0.0005, y + 0.022)], "frame", g, 24)
            m.box((-0.02, -r - 0.022, y - 0.018), (0.02, -r - 0.003, y + 0.018), 0.004, "alu", g)
        print_at(m, L @ moved(u, 1.09, out + r), 0, 0, 0.075, 14, 0.0015, 0.1)
    for y in (0.78, 1.36): m.box((BOTTLES - 0.09, y - 0.035, 0.0), (BOTTLES + 0.49, y + 0.035, 0.066), 0.006, "frame", L)
    block(m, (BOTTLES - 0.09, 0.462, 0.0), (BOTTLES + 0.49, 0.494, 0.2), "frame", L)
    cord(m, smooth_line([(BOTTLES + a, y, d) for a, y, d in ((0, 1.745, out + 0.05), (0, 1.74, out + 0.12), (0.07, 1.8, out + 0.13), (0.17, 1.9, 0.12), (0.19, 2.02, 0.12))], 6), 0.007,
            "cable_black", L, 8)

def adrift(m):
    """the crate that has come loose, and its strap, which still hangs on the far row"""
    f = moved(0.1, 1.33, -3.02) @ turned((0, 1, 0), -31) @ turned((0, 0, 1), 19) @ turned((1, 0, 0), 14) @ moved(-0.3, -0.2, -0.2); crate(m, f, 0.6, 0.4, 0.4, "storage_orange", 3, full=True)
    points = [(0.45, 0.012, -3.84), (0.46, 0.3, -3.8), (0.37, 0.62, -3.68), (0.46, 0.92, -3.56), (0.42, 1.22, -3.5), (0.54, 1.5, -3.4), (0.5, 1.76, -3.24)]
    turns = [(1, 0, 0), (1, 0, 0.1), (0.9, 0.1, 0.5), (0.6, 0.1, 0.8), (0.9, 0.2, 0.4), (1, 0.1, -0.2), (0.8, 0.5, -0.3)]
    line, sides = smooth_line(points, 7), smooth_line(turns, 7); ribbon(m, line, sides, 0.046, "storage_webbing"); y = unit(line[-1] - line[-2]); x = np.array(sides[-1]); x = unit(x - y * (x @ y))
    m.box((-0.032, -0.03, -0.008), (0.032, 0.04, 0.008), 0.005, "alu", matrix(x, y, np.cross(x, y), line[-1]))
    ring(m, on_strip(np.eye(4), FLOOR, ROOM) @ moved(1.55, 3.84, 0))

def status(m):
    """the store's display by the hatch, and the housing of the status lamp"""
    f = RIGHT_WALL @ moved(3.62, 1.78, 0); m.box((-0.2, -0.13, 0), (0.2, 0.13, 0.05), 0.01, "frame", f)
    m.quad([(-0.18, -0.11, 0.0515), (0.18, -0.11, 0.0515), (0.18, 0.11, 0.0515), (-0.18, 0.11, 0.0515)], "storage_screen", f)
    strip, v, u = BEACON; g = on_strip(np.eye(4), strip, ROOM) @ moved(v, u, 0.009); m.lathe([(0.042, 0), (0.042, 0.012), (0.036, 0.018), (0.018, 0.018), (0.016, 0.03)], "alu", g, 20)
    for k in range(4):
        a = math.pi / 2 * k + 0.4
        m.tube([(0.034 * math.cos(a), 0.034 * math.sin(a), 0.012), (0.034 * math.cos(a), 0.034 * math.sin(a), 0.055), (0.018 * math.cos(a), 0.018 * math.sin(a), 0.076), (0, 0, 0.081)], 0.0025,
                "alu", g, 5, 3)

def room(m):
    m = Chamfered(m)
    for part in (shell, racks, net, bottles, adrift, status): part(m)

def lights():
    strip, v, u = BEACON
    return [{"name": "storage lamp", "description": "The only ceiling lamp that is on: long shadows towards the hatch", "type": "box", "size": [LAMP_SIZE[0], 0.02, LAMP_SIZE[1]],
            "faces": ["-y"], "color": {"blackbody": 8500}, "brightness": 0.75, "frame": moved(*LAMP)},
            {"name": "storage status lamp", "type": "sphere", "radius": 0.017, "color": {"band": {"peak": 596, "width": 16}}, "brightness": 0.014,
                    "frame": on_strip(np.eye(4), strip, ROOM) @ moved(v, u, 0.05)}]

# --- the prints
def images(folder):
    from PIL import Image, ImageDraw, ImageFont
    font = lambda size: ImageFont.load_default(size); w, h = 256, 192; paper, ink = (206, 208, 206), (22, 24, 28); red, blue, amber = (190, 70, 22), (24, 70, 150), (216, 150, 20)
    image = Image.new("RGB", (4 * w, 4 * h), paper); d = ImageDraw.Draw(image); r = random.Random(3)
    def bars(x, y, l, high):
        end = x + l
        while x < end: k = r.choice((2, 2, 3, 5)); d.rectangle([x, y, min(x + k, end), y + high], fill=ink); x += k + r.choice((2, 3, 4))
    def arrow(x, y, s): d.polygon([(x, y - s), (x + s, y), (x + s * 0.4, y), (x + s * 0.4, y + s), (x - s * 0.4, y + s), (x - s * 0.4, y), (x - s, y)], fill=ink)
    texts = ("FOOD", "FILTERS", "O2", "SPARES", "COLD", "WATER", "TOOLS", "MEDICAL"); codes = ("A-12", "C-04", "G-31", "S-07", "K-02", "W-18", "T-09", "M-01")
    colours = (blue, blue, red, amber, blue, blue, red, red)
    for i, text in enumerate(texts):
        x, y = i % 4 * w, i // 4 * h; d.rectangle([x, y, x + w - 1, y + 14], fill=colours[i]); size = min(74, int(250 * 1.52 / len(text)))
        d.text((x + 14, y + 58), text, fill=ink, font=font(size), anchor="lm", stroke_width=1)
        d.text((x + 14, y + 118), codes[i], fill=ink, font=font(44), anchor="lm"); bars(x + 14, y + 148, 150, 32); arrow(x + 212, y + 150, 28)
        d.line([x + 14, y + 90, x + w - 14, y + 90], fill=ink, width=2)
        d.text((x + w - 14, y + 116), "%d KG" % (20 + 7 * i), fill=ink, font=font(22), anchor="rm")
    x, y = 0, 2 * h; d.rectangle([x, y, x + w - 1, y + h - 1], fill=(200, 96, 30)); d.text((x + w / 2, y + 62), "FRAGILE", fill=ink, font=font(54), anchor="mm")
    d.text((x + w / 2, y + 130), "THIS SIDE OUT", fill=ink, font=font(28), anchor="mm")
    x = w; d.text((x + w / 2, y + 74), "07", fill=ink, font=font(140), anchor="mm", stroke_width=3); bars(x + 40, y + 152, 176, 28)
    x = 2 * w; d.text((x + w / 2, y + 96), "S-3", fill=ink, font=font(120), anchor="mm", stroke_width=3)
    x = 3 * w; d.text((x + w / 2, y + 50), "KEEP", fill=ink, font=font(48), anchor="mm"); d.text((x + w / 2, y + 96), "STRAPPED", fill=ink, font=font(44), anchor="mm")
    d.text((x + w / 2, y + 146), "AT ALL TIMES", fill=red, font=font(30), anchor="mm")
    x, y = 0, 3 * h
    for k in range(-h, w, 48): d.polygon([(x + a, y + b) for a, b in ((k, h), (k + 24, h), (k + 24 + h, 0), (k + h, 0))], fill=amber)
    d.rectangle([w, y, 4 * w - 1, 4 * h - 1], fill=paper); d.text((w + w / 2, y + 60), "MAX 120 KG", fill=ink, font=font(40), anchor="mm")
    d.text((w + w / 2, y + 120), "PER SHELF", fill=ink, font=font(32), anchor="mm")
    x = 2 * w; d.rectangle([x, y, x + w - 1, y + 40], fill=blue); d.text((x + w / 2, y + 96), "N2", fill=ink, font=font(92), anchor="mm")
    d.text((x + w / 2, y + 160), "200 BAR", fill=ink, font=font(40), anchor="mm")
    x = 3 * w; bars(x + 14, y + 20, 228, 150); image.save(folder + "/station_storage_labels.png", optimize=True)
    # the store's display: the racks' plan, one place blinking
    w, h = 576, 352; image = Image.new("RGB", (w, h), (3, 6, 9)); d = ImageDraw.Draw(image); dim, bright, warn = (18, 60, 76), (70, 170, 196), (255, 150, 30)
    d.rectangle([0, 0, w, 40], fill=(8, 24, 32)); d.text((14, 20), "STORE 3  /  INVENTORY", fill=bright, font=font(22), anchor="lm")
    for i in range(9):
        for j in range(4):
            x, y = 20 + i * 38, 66 + j * 44; hit = (i, j) == (5, 1)
            d.rectangle([x, y, x + 32, y + 38], fill=warn if hit else dim if r.random() < 0.8 else None, outline=warn if hit else bright, width=2)
    d.text((392, 74), "S-07", fill=warn, font=font(54)); d.text((392, 146), "NOT", fill=warn, font=font(34)); d.text((392, 184), "SECURED", fill=warn, font=font(34))
    for k in range(3): y = 268 + 24 * k; d.rectangle([20, y, 556, y + 10], outline=dim); d.rectangle([20, y, 20 + (420, 300, 180)[k], y + 10], fill=(bright, bright, warn)[k])
    image.save(folder + "/station_storage_screen.png", optimize=True)
