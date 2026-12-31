# Writes the Space Station scene's models (data/meshes/station_*.obj with station.mtl): the corridor's panels and frames,
# its windows, the hatch, the handrails, the cables and tools, and the wing outside with its solar arrays. Needs numpy.
#
#   python tools/make_station_models.py data
#
# Metres, y up. The corridor is an octagon that runs along -z from the origin (leg A) and, after a bellows, on by TURN
# degrees to the right (leg B); make_station_scene.py takes the measures from here.
import math, os, random, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
from station_kit import *
import station_control_room, station_lab, station_storage

TURN = 28                                   # degrees between the legs
A_BAYS = [(-1.7, 0.0), (0.0, 1.9), (1.9, 3.4), (3.4, 4.9)]
B_BAYS = [(0.0, 1.4), (1.4, 2.8), (2.8, 4.2)]
WINDOW = (0.95, 1.2, 1.68, 1.24, 0.34)        # its middle (along leg A, up), its size (along, up), the corners' radius
SIDE_WINDOW = (-0.85, 1.2, 1.36, 1.24, 0.34)  # another in the right wall, beside the camera, away from the sun: the stars and the planet's edge
SKYLIGHTS = {"slope": (0.46, 1.1, 0.16), "roof": (1.0, 1.1, 0.24)}      # those above, for the stars: across the wall, along the leg, the corners' radius
SKYLIGHT_AT, FLARE = 0.95, (0.36, 0.62)      # their middle along leg A; how much wider their black hoods are at the hull, so that one sees out aslant
HATCH_R = 0.57                               # the hatches' openings

# --- the legs' frames: x to the right, y up, z back to the camera (so a place along the leg is -z)
LEG_A = np.eye(4)
_t = math.radians(TURN); _right = np.array([math.cos(_t), 0, math.sin(_t)]); _back = np.array([-math.sin(_t), 0, math.cos(_t)])
_pivot = np.array([W + 0.12, 0, -A_BAYS[-1][1] - 0.05])
LEG_B = matrix(_right, (0, 1, 0), _back, _pivot - (W + 0.12) * _right - 0.05 * _back)

# --- the rooms' frames, their origins on the corridor's walls below the hatches' middles: z back into the corridor
def left_of(leg, u): return leg @ matrix((0, 0, -1), (0, 1, 0), (1, 0, 0), (-W, 0, -u))
def right_of(leg, u): return leg @ matrix((0, 0, 1), (0, 1, 0), (-1, 0, 0), (W, 0, -u))
CONTROL_ROOM, LAB, STORAGE = left_of(LEG_B, 0.7), right_of(LEG_B, 2.1), LEG_B @ moved(0, 0, -B_BAYS[-1][1])
AIRLOCK = LEG_A @ moved(0, 0, -A_BAYS[0][0]) @ turned((0, 1, 0), 180)     # the closed hatch behind the camera
HATCHES = {("B", 0, LEFT): (CONTROL_ROOM, station_control_room), ("B", 1, RIGHT): (LAB, station_lab), ("B", len(B_BAYS), None): (STORAGE, station_storage)}

# --- outside: the sun's direction, the wing with its solar arrays, which face the sun as far as they turn
SUN = (-0.84, -0.39, 0.43)
def direction(azimuth, elevation): a, e = math.radians(azimuth), math.radians(elevation); return np.array([-math.sin(a) * math.cos(e), math.sin(e), -math.cos(a) * math.cos(e)])   # to the left of the view along -z
_root, _tip = 40 * direction(39, 13.5), 58 * direction(58, 11); _x = unit(_tip - _root); _z = unit(SUN); _z = unit(_z - _x * (_x @ _z)); WING = matrix(_x, np.cross(_z, _x), _z, _root)

random.seed(5)
OPENING = (0.0, 0.7, 2.62, 3.36)            # the open panel on leg A's left wall: from its top down, along the leg
LAMPS = []                                  # the lamps' places: (leg, bay, side, from, to)
ROOF = {HIGH_LEFT: "slope", CEILING: "roof", HIGH_RIGHT: "slope"}       # the skylights' sides, all in leg A's second bay
WINDOWS = {("A", 1, LEFT), ("A", 0, RIGHT)} | {("A", 1, strip) for strip in ROOF}
def corridor(m):
    def backing(leg, strip, v0, v1, u0, u1): m.quad([(v0, u0, -0.05), (v1, u0, -0.05), (v1, u1, -0.05), (v0, u1, -0.05)], "dark", on_strip(leg, strip))
    for leg, bays, name in ((LEG_A, A_BAYS, "A"), (LEG_B, B_BAYS, "B")):
        for b, (u0, u1) in enumerate(bays):
            inner0, inner1 = u0 + 0.045, u1 - 0.045; middle = (u0 + u1) / 2
            for strip in range(8):
                l = length_of(strip); window = (name, b, strip) in WINDOWS; opening = name == "A" and b == 2 and strip == LEFT
                if window: continue
                if (name, b, strip) in HATCHES:
                    room, build = HATCHES[name, b, strip]; f = hatch_frame(room); wide = (u1 - u0) / 2; plate = lambda x, y: [(-x, C + y), (x, C + y), (x, H - C - y), (-x, H - C - y)]
                    m.loft([around(plate(wide + 0.02, -0.02), HATCH_HEIGHT, -0.05), circle(HATCH_R - 0.004, -0.05)], "dark", f)
                    m.loft([around(plate(wide - 0.056, GAP), HATCH_HEIGHT, -0.03), around(plate(wide - 0.056, GAP), HATCH_HEIGHT, -0.004), around(plate(wide - 0.06, GAP + 0.004), HATCH_HEIGHT, 0), circle(HATCH_R + 0.1, 0)], "panel", f)
                    hatchway(m, room, HATCH_R, build.DOOR); continue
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
                    LAMPS.append((name, b, "left" if strip == HIGH_LEFT else "right", a[1] + 0.05, z[1] - 0.05))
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
                                         (LEG_B, RIGHT, 0.95, 0.7, 0.12, 0.42, 5), (LEG_B, LEFT, 0.35, 2.0, 0.17, 0.6, 1), (LEG_A, LOW_LEFT, 0.36, 2.65, 0.1, 0.35, 7), (LEG_A, FLOOR, 0.35, 0.95, 0.1, 0.36, 7)):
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

def bolts(m, line, count, z, frame, r):
    """evenly along the closed line"""
    total = 0; at = []; points = line + line[:1]
    lengths = [math.dist(p, q) for p, q in zip(points, points[1:])]; step = sum(lengths) / count
    for p, q, l in zip(points, points[1:], lengths):
        while len(at) < count and total + l >= len(at) * step: t = (len(at) * step - total) / l if l else 0; at.append((p[0] + (q[0] - p[0]) * t, p[1] + (q[1] - p[1]) * t))
        total += l
    for x, y in at: screw(m, x, y, z, frame, r)

def backed(m, opening, wall, frame):
    """black behind the gaps around a window's plate"""
    m.loft([[(x, y, -0.05) for x, y in to_rectangle(opening, wall[0] + 0.07, wall[1] + 0.07)], [(x * 1.02, y * 1.02, -0.05) for x, y in opening]], "dark", frame)

def window_frame(place, side):
    """in the wall, its origin the window's middle: x along the leg, y up, z into the corridor"""
    cu, cy, *_ = place; return matrix((0, 0, side), (0, 1, 0), (-side, 0, 0), (side * W, cy, -cu))
def window(m, place=WINDOW, side=-1, bay=1):
    """in the left (side -1) or the right wall: the plate in it, the deep reveal, the metal ring with its bolts, the seal"""
    cu, cy, wide, high, radius = place; frame = window_frame(place, side); u0, u1 = A_BAYS[bay]
    wall = (u1 - u0 - 0.07, H - 2 * C - 0.012)
    def ring(w, h, r, z): return [(x, y, z) for x, y in rounded_outline(w, h, r)]
    inner = rounded_outline(wide, high, radius); outer = [(x, y, 0) for x, y in to_rectangle(inner, *wall)]
    # the plate, its edge rolled into the reveal
    rings = [[(x, y, -0.05) for x, y, _ in outer], outer, ring(wide + 0.03, high + 0.03, radius + 0.015, 0), ring(wide + 0.009, high + 0.009, radius + 0.004, -0.004), ring(wide, high, radius, -0.015),
             ring(wide - 0.09, high - 0.09, radius - 0.03, -0.27)]
    m.loft(rings, "lacquer", frame @ np.diag([-1, 1, 1, 1.0])); backed(m, inner, wall, frame)
    flip = frame @ np.diag([-1, 1, 1, 1.0]); w, h, r = wide - 0.09, high - 0.09, radius - 0.03
    m.loft([ring(w, h, r, -0.262), ring(w - 0.004, h - 0.004, r, -0.256), ring(w - 0.08, h - 0.08, r - 0.032, -0.256), ring(w - 0.088, h - 0.088, r - 0.036, -0.262), ring(w - 0.088, h - 0.088, r - 0.036, -0.30)], "alu", flip)
    m.loft([ring(w - 0.086, h - 0.086, r - 0.036, -0.28), ring(w - 0.092, h - 0.092, r - 0.038, -0.272), ring(w - 0.11, h - 0.11, r - 0.046, -0.272), ring(w - 0.117, h - 0.117, r - 0.049, -0.28), ring(w - 0.117, h - 0.117, r - 0.049, -0.36)], "rubber", flip)
    # the outer frame, seen through the glass
    m.loft([ring(w - 0.105, h - 0.105, r - 0.045, -0.36), ring(w - 0.105, h - 0.105, r - 0.045, -0.43), ring(w + 0.2, h + 0.2, r + 0.05, -0.43)], "alu", flip)
    m.loft([ring(w - 0.107, h - 0.107, r - 0.046, -0.3), ring(w - 0.107, h - 0.107, r - 0.046, -0.362)], "dark", flip)          # from the frame to the pane: no way around it
    bolts(m, rounded_outline(w - 0.042, h - 0.042, r - 0.018, 24), 44, -0.256, frame, 0.0095)

PANE_AT = -0.052                            # the skylights' panes lie close to the wall: what is outside shows aslant too
def skylight_frame(strip): return on_strip(LEG_A, strip) @ moved(length_of(strip) / 2, SKYLIGHT_AT, 0)      # x across the wall, y along the leg, z into the corridor
def skylight(m, strip):
    """a window above: the plate, the metal ring with its bolts, the seal, and outside the pane a black hood that widens to the hull"""
    wide, long, radius = SKYLIGHTS[ROOF[strip]]; f = skylight_frame(strip); u0, u1 = A_BAYS[1]
    def ring(by, z, more=(0, 0)): return [(x, y, z) for x, y in rounded_outline(wide + 2 * by + more[0], long + 2 * by + more[1], radius + by)]
    opening = rounded_outline(wide, long, radius); wall = (length_of(strip) - 0.012, u1 - u0 - 0.07); outer = to_rectangle(opening, *wall); backed(m, opening, wall, f)
    m.loft([[(x, y, -0.05) for x, y in outer], [(x, y, 0) for x, y in outer], ring(0.03, 0)], "lacquer", f)
    m.loft([ring(0.044, -0.002), ring(0.044, 0.008), ring(0.04, 0.012), ring(0.012, 0.012), ring(0.008, 0.008), ring(0.008, -0.03)], "alu", f)
    m.loft([ring(0.009, -0.012), ring(0.005, -0.006), ring(-0.004, -0.006), ring(-0.008, -0.012), ring(-0.008, PANE_AT - 0.012)], "rubber", f)
    hood = [ring(-0.006, PANE_AT - 0.011), ring(-0.006, PANE_AT - 0.03), ring(-0.006, -THICK - 0.02, FLARE)]; m.loft(hood, "frame", f)
    m.loft([[(x * 1.01, y * 1.01, z) for x, y, z in o] for o in hood][::-1], "dark", f)              # its outer side: seen through no gap
    bolts(m, [(x, y) for x, y, _ in ring(0.026, 0)], 24 if ROOF[strip] == "slope" else 32, 0.012, f, 0.007)

def pane(wide=WINDOW[2] - 0.195, high=WINDOW[3] - 0.195, radius=WINDOW[4] - 0.075):
    m = Model(); o = rounded_outline(wide, high, radius)
    m.loft([[(x, y, z) for x, y in o] for z in (-0.009, 0.009)], "glass", None, caps=True); return m

RAILS = [(LEG_A, LEFT, "u", 1.33, 0.35, 1.55), (LEG_A, LEFT, "v", 2.08, 0.75, 1.32), (LEG_A, LEFT, "v", 3.5, 0.12, 0.66), (LEG_A, LEFT, "v", 4.72, 0.2, 1.2), (LEG_A, RIGHT, "v", 1.62, 0.2, 1.2), (LEG_A, RIGHT, "v", 3.2, 0.2, 1.2),
         (LEG_A, RIGHT, "v", 4.7, 0.2, 1.2), (LEG_B, LEFT, "v", 2.62, 0.25, 1.15), (LEG_B, RIGHT, "v", 1.25, 0.25, 1.15), (LEG_A, RIGHT, "u", 0.07, -1.45, -0.25), (LEG_A, CEILING, "v", 0.17, 0.2, 1.2), (LEG_A, CEILING, "v", 2.65, 0.2, 1.2),
         (LEG_A, CEILING, "v", 4.15, 0.2, 1.2), (LEG_B, CEILING, "v", 0.7, 0.2, 1.2), (LEG_B, CEILING, "v", 2.1, 0.2, 1.2), (LEG_A, FLOOR, "u", 0.16, 1.98, 3.32), (LEG_A, FLOOR, "u", 0.16, 3.48, 4.8)]
def rails(m):
    for leg, strip, way, at, a, b in RAILS:
        f = on_strip(leg, strip); p = (lambda t, z: (at, t, z)) if way == "u" else (lambda t, z: (t, at, z)); z = 0.075
        ends = np.array([p(a, z), p(b, z)]); x = unit(ends[1] - ends[0]); y = np.cross((0, 0, 1), x); g = f @ matrix(x, y, (0, 0, 1), ends[0]); l = b - a
        m.box((0, -0.017, -0.009), (l, 0.017, 0.009), 0.008, "rail", g, 2)
        for t in (0.03, l - 0.03):
            m.box((t - 0.026, -0.024, -0.016), (t + 0.026, 0.024, 0.014), 0.006, "alu", g); m.box((t - 0.012, -0.013, -z), (t + 0.012, 0.013, -0.012), 0.004, "alu", g); m.box((t - 0.03, -0.022, -z - 0.002), (t + 0.03, 0.022, -z + 0.006), 0.003, "alu", g)

def sign(m, f, x, y, w, cell, z=0.0015):
    """a print of the atlas on a wall, w wide"""
    u, v = cell % 4 / 4, 1 - (cell // 4 + 1) / 4; h = w * 72 / 256; m.quad([(x - w / 2, y - h / 2, z), (x + w / 2, y - h / 2, z), (x + w / 2, y + h / 2, z), (x - w / 2, y + h / 2, z)], "labels", f, (u, v, u + 0.25, v + 0.25))
def bulkheads(m):
    """the corridor's ends: the hatch into the storage room, and behind the camera the airlock's, closed"""
    for room in (STORAGE, AIRLOCK): m.loft([around(grown(SECTION, 0.06), HATCH_HEIGHT, 0), circle(HATCH_R + 0.1, 0)], "panel", hatch_frame(room))
    hatchway(m, STORAGE, HATCH_R, station_storage.DOOR)
    f = hatch_frame(AIRLOCK); hatch_ring(m, f, HATCH_R, 0.1); hatch_door(m, f @ moved(0, 0, 0.04), HATCH_R, 0)
    m.loft([circle(HATCH_R - 0.004, -0.04), circle(HATCH_R - 0.004, -0.12), circle(1e-4, -0.12)], "dark", f)
    for x in (-0.86, 0.86): m.rod((x, -0.42, 0.07), (x, 0.42, 0.07), 0.016, "rail", f, 14, 0.006); [m.box((x - 0.02, y - 0.02, -0.004), (x + 0.02, y + 0.02, 0.075), 0.006, "alu", f) for y in (-0.36, 0.36)]
    for room, x, cell in ((STORAGE, 0, 13), (AIRLOCK, 0, 14)): sign(m, hatch_frame(room), x, 0.86, 0.42, cell)
    sign(m, hatch_frame(AIRLOCK), 0, -0.86, 0.6, 9)
    for room, cell in ((CONTROL_ROOM, 12), (LAB, 1)): sign(m, hatch_frame(room), -0.5, 0.615, 0.2, cell)

# --- the pressure hull around all of it, seen from outside only, and its black inside, seen through the gaps only: each surface is there from
# the side it faces
THIN, THICK = 0.12, 0.41                    # the hull's distance from the walls: around the rooms and leg B, around leg A with its window and cavities
def shell(m, frame, section, by, u0, u1, holes=()):
    """a module's sides from u0 to u1 along it; holes: (side, along the module, its half width along it, outline(z) around its middle)"""
    for way, material, off in ((1, "dark", by - 0.02), (-1, "hull", by)):
        s = grown(section, off)
        for strip in range(8):
            f, l = on_strip(frame, strip, s), length_of(strip, s); mine = [h for h in holes if h[0] == strip]; cuts = [u0] + [c for h in mine for c in (h[1] - h[2], h[1] + h[2])] + [u1]
            for a, b in zip(cuts[::2], cuts[1::2]): c = [(0, a, 0), (l, a, 0), (l, b, 0), (0, b, 0)]; m.quad(c[::way], material, f)
            for _, u, half, outline in mine:
                rings = [around([(-l / 2, -half), (l / 2, -half), (l / 2, half), (-l / 2, half)], 0, 0, hole=outline), [(x, y, 0) for x, y in outline]]; m.loft(rings[::way], material, f @ moved(l / 2, u, 0))
def plates(m, frame, section, by, u0, u1, skip=(), across=1):
    """blankets on the hull's sides, in rows along it"""
    s = grown(section, by); rows = max(1, round((u1 - u0) / 1.1)); step = (u1 - u0) / rows
    for strip in range(8):
        if strip in skip: continue
        f, l = on_strip(frame, strip, s), length_of(strip, s); n = 2 if l > 1.5 else 1
        for k in range(rows):
            for i in range(n):
                high = random.choice((0.02, 0.028, 0.036)); m.box((i * l / n + 0.02, u0 + k * step + 0.015, -high), ((i + 1) * l / n - 0.02, u0 + (k + 1) * step - 0.015, 0.02), 0.014, random.choice(("hull", "hull", "blanket")), f, 1)
def band(m, frame, section, inner, outer, u0, u1, material="alu"):
    rings = [[(x, y, -u) for x, y in grown(section, o)] for o, u in ((inner, u0), (outer, u0), (outer, u1), (inner, u1))]; m.loft(rings[::-1], material, frame)
def cap(m, frame, section, by, u, material="hull", hole=None, ahead=True):
    """a module's end wall at u, seen from ahead of it or from behind; hole: an outline around the hatches' height"""
    for off, d, mat, way in ((by, 0, material, 1), (by - 0.02, -0.02, "dark", -1)):
        z = -(u + d) if ahead else -(u - d); outer = grown(section, off); way = way if ahead else -way
        if hole is None: m.add([(x, y, z) for x, y in outer], [list(range(8))[::-way]], mat, frame)
        else: m.loft([around(outer, HATCH_HEIGHT, z, hole=hole), [(x, y, z) for x, y in hole]][::-way], mat, frame @ moved(0, HATCH_HEIGHT, 0))
def hull():
    m = Model(); random.seed(11); opening = [(x, y) for x, y, _ in circle(HATCH_R + 0.03, 0)]; back, front = -A_BAYS[0][0], A_BAYS[-1][1]; end = B_BAYS[-1][1]
    # leg A, its windows' openings and frames, the airlock's docking ring
    turn = lambda o: [(-y, x) for x, y in o]; holes = []; frames = []; outside = grown(SECTION, THICK)
    for strip, (cu, cy, wide, high, radius), half, rows in ((LEFT, WINDOW, 0.96, ((-back, WINDOW[0] - 0.98), (WINDOW[0] + 0.98, 3.45), (3.47, front))), (RIGHT, SIDE_WINDOW, 0.8, ((0, 1.65), (1.67, 3.3), (3.32, front)))):
        w, h, r = wide - 0.09, high - 0.09, radius - 0.03; holes.append((strip, cu, half, turn(rounded_outline(w + 0.1, h + 0.1, r))))
        frames.append((strip, cu, rows, lambda a, w=w, h=h, r=r: turn(rounded_outline(w + a, h + a, r + a / 4)), (0.24, 0.22, -0.09, -0.1)))
    for strip, kind in ROOF.items():
        (w, h, r), (fx, fy) = SKYLIGHTS[kind], FLARE; w += fx; h += fy; holes.append((strip, SKYLIGHT_AT, 0.94, rounded_outline(w + 0.06, h + 0.06, r + 0.03)))
        frames.append((strip, SKYLIGHT_AT, ((-back, SKYLIGHT_AT - 0.96), (SKYLIGHT_AT + 0.96, 3.45), (3.47, front)), lambda a, w=w, h=h, r=r: rounded_outline(w + a, h + a, r + a / 2), (0.15, 0.13, 0.0, -0.012)))
    shell(m, LEG_A, SECTION, THICK, -back - 0.16, front + 0.02, holes); plates(m, LEG_A, SECTION, THICK, -back, front, [hole[0] for hole in holes])
    for strip, cu, rows, outline, (a, b, c, d) in frames:
        f = on_strip(LEG_A, strip, outside); l = length_of(strip, outside); ring = lambda by, z: [(x, y, z) for x, y in outline(by)]
        for u0, u1 in rows: m.box((0.02, u0 + 0.015, -0.03), (l - 0.02, u1 - 0.015, 0.02), 0.014, "hull", f, 1)
        m.loft([ring(a, 0.0), ring(a, -0.035), ring(b, -0.045), ring(c, -0.045), ring(d, -0.035), ring(d, 0.0)][::-1], "alu", f @ moved(l / 2, cu, 0))
    for u in (-back - 0.1, 1.95, front - 0.06): band(m, LEG_A, SECTION, THICK, THICK + 0.05, u - 0.05, u + 0.05)
    cap(m, LEG_A, SECTION, THICK, -back - 0.16, ahead=False); cap(m, LEG_A, SECTION, THICK, front + 0.02, hole=[(x, y - HATCH_HEIGHT) for x, y, _ in around(grown(SECTION, 0.1), 0, 0)])
    d = hatch_frame(AIRLOCK) @ turned((0, 1, 0), 180) @ moved(0, 0, 0.16)
    m.lathe([(1.12, 0), (1.12, 0.1), (1.0, 0.16), (0.98, 0.5), (0.95, 0.52), (0.84, 0.52), (0.82, 0.5), (0.82, 0.12), (1e-4, 0.12)], "alu", d, 48)
    for i in range(3): m.box((-0.13, 0.78, 0.46), (0.13, 0.86, 0.66), 0.02, "hull", d @ turned((0, 0, 1), 120 * i + 60))
    # the sleeve around the bellows
    a = [(LEG_A @ np.array([x, y, -front, 1]))[:3] for x, y in grown(SECTION, 0.13)]; b = [(LEG_B @ np.array([x, y, 0.0, 1]))[:3] for x, y in grown(SECTION, 0.13)]; folds = 5; rings = []
    for k in range(folds * 4 + 1): t = k / (folds * 4); q = [p * (1 - t) + s * t for p, s in zip(a, b)]; c = sum(q) / 8; rings.append([p + unit(p - c) * 0.03 * math.sin(2 * math.pi * folds * t) ** 2 for p in q])
    skin = [[p + unit(p - sum(q) / 8) * 0.012 for p in q] for q in rings]; m.loft(rings, "dark"); m.loft(([rings[0]] + skin + [[p - unit(p - sum(rings[-1]) / 8) * 0.03 for p in rings[-1]]])[::-1], "blanket")
    # leg B with its three hatches, the rooms around it
    shell(m, LEG_B, SECTION, THIN, -0.02, end + WALL - THIN + 0.01, [(LEFT, 0.7, 0.66, opening), (RIGHT, 2.1, 0.66, opening)])
    for strips, a, b in (((HIGH_LEFT, CEILING, HIGH_RIGHT, FLOOR, LOW_LEFT, LOW_RIGHT), 0.05, end - 0.05), ((LEFT,), 2.45, end - 0.05), ((RIGHT,), 0.05, 0.4)): plates(m, LEG_B, SECTION, THIN, a, b, [k for k in range(8) if k not in strips])
    for room, build in HATCHES.values():
        window = getattr(build, "WINDOW", None); far = -ROOM_END + THIN
        shell(m, room, ROOM, THIN, WALL - THIN, far); plates(m, room, ROOM, THIN, 0.3, far - 0.12); cap(m, room, ROOM, THIN, WALL - THIN, hole=opening, ahead=False)
        for u in (0.2, far - 0.06): band(m, room, ROOM, THIN, THIN + 0.045, u - 0.05, u + 0.05)
        if not window: cap(m, room, ROOM, THIN, far); [m.box((-0.9 + 0.62 * i, 0.5, -far - 0.03), (-0.34 + 0.62 * i, 1.9, -far + 0.02), 0.014, "hull", room) for i in range(3)]; continue
        x, y, w, h, r = window; hole = [(x + a, y - HATCH_HEIGHT + b) for a, b in rounded_outline(w + 0.12, h + 0.12, r + 0.04, 15)]; cap(m, room, ROOM, THIN, far, hole=hole)
        ring = lambda a, z: [(x + p, y + q, z) for p, q in rounded_outline(w + a, h + a, r + a / 4, 15)]; z = ROOM_END - 0.27
        m.loft([ring(0.3, -far + 0.01), ring(0.26, z), ring(0.008, z), ring(0.008, z + 0.05)][::-1], "alu", room); m.loft([ring(0.14, -far + 0.03), ring(0.14, z + 0.015), ring(0.0, z + 0.015)], "dark", room)
    # masts and a dish on leg A's back, behind the skylights
    top = LEG_A @ moved(0, H + THICK, 0.6); m.rod((0.3, 0, 0), (0.3, 1.5, 0), 0.03, "truss", top, 10); m.rod((-0.35, 0, 0.5), (-0.35, 0.6, 0.5), 0.045, "truss", top, 10)
    m.lathe([(1e-4, 0), (0.2, 0.025), (0.4, 0.1), (0.52, 0.18), (0.53, 0.17), (0.4, 0.08), (0.2, 0.004), (1e-4, -0.02)][::-1], "hull", top @ moved(-0.35, 0.72, 0.5) @ turned((1, 0, 0.4), -60), 40)
    return m

def truss():
    """from leg B's back to the wing"""
    m = Model(); root = WING[:3, 3]; foot = (LEG_B @ np.array([0, H + THIN + 1.5, -2.4, 1]))[:3]; way = root - foot; length = np.linalg.norm(way); e = unit(way); up = unit(np.cross(np.cross(e, (0, 1, 0)), e)); f = matrix(e, up, np.cross(e, up), foot)
    n = round(length / 2); step = length / n; corners = [(-1, -1), (1, -1), (1, 1), (-1, 1)]
    for a, b in corners: m.rod((0, a, b), (length, a, b), 0.09, "truss", f, 8)
    for k in range(n + 1):
        for (ya, za), (yb, zb) in zip(corners, corners[1:] + corners[:1]):
            m.rod((k * step, ya, za), (k * step, yb, zb), 0.06, "truss", f, 6)
            if k < n: m.rod((k * step, ya, za), ((k + 1) * step, yb, zb), 0.045, "truss", f, 6)
    for a, u in ((-0.6, 1.9), (0.6, 1.9), (-0.6, 3.1), (0.6, 3.1)): m.rod((LEG_B @ np.array([a, H + THIN, -u, 1]))[:3], foot + (0.9 * np.sign(a)) * _right + (-0.6 if u > 2.4 else 0.6) * _back, 0.07, "truss", None, 10)
    m.box((-0.3, -1.15, -1.15), (0.5, 1.15, 1.15), 0.05, "hull", f, 1)
    return m

def interior():
    """in one mesh: rays cross one tree then, not those of several models that lie within each other"""
    m = Model()
    for part in (corridor, window, rails, bulkheads): part(m)
    window(m, SIDE_WINDOW, 1, 0)
    for strip in ROOF: skylight(m, strip)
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

if __name__ == "__main__":
    DATA = sys.argv[1]; materials = dict(MATERIALS)
    for build in (station_control_room, station_lab, station_storage):
        materials.update(getattr(build, "MATERIALS", {})); m = Model(); build.room(m); m.write(DATA, build.__name__, build.__doc__ or "A room of the station")
        if hasattr(build, "images"): build.images(DATA + "/textures")
    open(DATA + "/meshes/station.mtl", "w", newline="\n").write(material_text(materials))
    for make, about in ((interior, "A space station's corridor, bent once, with windows, hatches into its rooms and one panel open"), (pane, "Its window's pane, around the origin"),
                        (cables, "Cables that float out of its open panel"), (wrench, "A wrench, around the origin"), (wing, "The station's truss with solar arrays"), (truss, "The truss from the station to its wing")):
        make().write(DATA, "station_" + make.__name__, about)
    hull().write(DATA, "station_hull", "The station's pressure hull with its blankets", 40)
    pane(SIDE_WINDOW[2] - 0.195, SIDE_WINDOW[3] - 0.195, SIDE_WINDOW[4] - 0.075).write(DATA, "station_side_pane", "The pane of the window in the right wall, around the origin")
    for kind, (w, h, r) in SKYLIGHTS.items(): pane(w - 0.004, h - 0.004, r - 0.002).write(DATA, "station_%s_pane" % kind, "A skylight's pane, around the origin")
    x, y, w, h, r = station_control_room.WINDOW; pane(w + 0.012, h + 0.012, r + 0.006).write(DATA, "station_control_pane", "The control room's window pane, around the origin")
