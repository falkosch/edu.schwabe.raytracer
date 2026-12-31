# Writes the Space Station scene (data/scenes/space-station.json): a corridor above the night side of the Earth, the sun
# through its window, the stars in its skylights, half of its lamps off, red beacons at its far end, and behind three hatches a control room, a
# laboratory and a storage room. Its models come from make_station_models.py (which also tells the measures), its images
# from make_station_textures.py and the rooms (station_control_room.py, station_lab.py, station_storage.py: each tells its
# lights and the objects that aren't in its mesh too). Needs numpy, and Pillow for the rooms.
#
#   python tools/make_station_scene.py data/scenes/space-station.json
import json, math, os, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
import make_station_models as station
objects = []; lights = []
def rounded(values): return [round(float(v), 4) + 0.0 for v in values]
def lin(r, g, b): return {"linear-srgb": [r, g, b]}
def matte(c): return {"type": "matte", "color": lin(*c)}
def plastic(c, roughness, specular=0.04): return {"type": "plastic", "color": lin(*c), "specular": specular, "roughness": roughness}
def metal(name, roughness): return {"type": "metal", "metal": name, "roughness": roughness}
def add(name, form, material, position=(0, 0, 0), scale=None, rotation=None, **extra):
    placement = {}
    if scale is not None: placement["scale"] = rounded(scale) if isinstance(scale, (list, tuple)) else scale
    if rotation: placement["rotation"] = rounded(rotation)
    placement["translation"] = rounded(position); o = {"name": name}
    if "description" in extra: o["description"] = extra.pop("description")
    o.update({"form": form, "placement": placement, "material": material, **extra}); objects.append(o); return o
def euler(m):
    """the rotation's degrees about x, y and z, in this order"""
    r = m[:3, :3]; y = math.asin(max(-1, min(1, -r[2, 0])))
    if abs(r[2, 0]) > 1 - 1e-9: return [math.degrees(math.atan2(-r[1, 2], r[1, 1])), math.degrees(y), 0.0]     # x turned onto z: only one of the other two counts
    return [math.degrees(a) for a in (math.atan2(r[2, 1], r[2, 2]), y, math.atan2(r[1, 0], r[0, 0]))]
def at(frame, *p): return (frame @ np.array([*p, 1.0]))[:3]
def model(name, file, material=None, frame=np.eye(4), **extra):
    """a model where the frame puts it: the raytracer centers a mesh and scales it, so it is placed by its middle and its size"""
    path = os.path.join(os.path.dirname(os.path.abspath(sys.argv[1])), "..", "meshes", "station_%s.obj" % file)
    points = np.array([line.split()[1:4] for line in open(path) if line.startswith("v ")], float); lo, hi = points.min(axis=0), points.max(axis=0)
    turn = euler(frame) if not np.allclose(frame[:3, :3], np.eye(3)) else None
    return add(name, {"type": "mesh", "name": "station_%s.obj" % file, "fit": round(float((hi - lo).max()), 5)}, material or matte((0.5, 0.5, 0.5)), at(frame, *((lo + hi) / 2)), None, turn, **extra)
ALUMINIUM = {"alu": metal("aluminium", 0.26), "screw": metal("iron", 0.3)}
INSULATED = {"value": 20, "conductance": 0.3}      # to a thermal camera: the blankets behind the walls, or the cold of space comes through
glass = {"type": "dielectric", "roughness": 0, "ior": 1.52, "film": {"ior": 1.38, "thickness": 105}}

# --- the station
model("station", "interior", materials=ALUMINIUM, temperature=INSULATED, description="White panels on dark frames, a rubber bellows where the corridor bends, windows, three open hatches and a closed one")
cu, cy, *_ = station.WINDOW
EYE = np.array([0.74, 1.12, 1.0])
sun = station.SUN
model("window pane", "pane", glass, station.moved(-station.W - 0.318, cy, -cu) @ station.turned((0, 1, 0), 90), materials={"glass": glass}, description="Coated glass: a thin film, whose interference colours its reflections")
model("side window's pane", "side_pane", glass, station.window_frame(station.SIDE_WINDOW, 1) @ station.moved(0, 0, -0.318), materials={"glass": glass}, description="Away from the sun: the stars")
for strip, kind in station.ROOF.items():
    title = {station.HIGH_LEFT: "left skylight's pane", station.CEILING: "skylight's pane", station.HIGH_RIGHT: "right skylight's pane"}[strip]
    model(title, kind + "_pane", glass, station.skylight_frame(strip) @ station.moved(0, 0, station.PANE_AT), materials={"glass": glass})
x, y, *_ = station.station_control_room.WINDOW
model("control room's window pane", "control_pane", glass, station.CONTROL_ROOM @ station.moved(x, y, station.ROOM_END - 0.235), materials={"glass": glass})
model("cables", "cables", materials=ALUMINIUM)
place = np.array([0.02, 1.5, -1.45]); z = station.unit(station.unit(sun) + station.unit(EYE - place)); x = station.unit(np.cross((0.45, 1, 0), z))          # its flat side mirrors the sun to the camera
model("wrench", "wrench", None, station.matrix(x, np.cross(z, x), z, place), materials={"steel": metal("iron", 0.3)}, description="Adrift in the sunlight")
water = {"type": "dielectric", "roughness": 0, "glass": "water"}
for k, (x, y, z, r) in enumerate(((0.16, 1.33, -1.1, 0.034), (0.1, 1.26, -1.2, 0.014), (0.21, 1.42, -1.12, 0.01), (0.04, 1.31, -1.3, 0.007), (0.26, 1.29, -1.18, 0.006))):
    add("water drop %d" % (k + 1), "sphere", water, (x, y, z), (r, r * (0.9 if k == 0 else 1), r), (0, 0, 25), **({"description": "It disperses the sunlight as rain does"} if k == 0 else {}))

# --- the rooms: each a mesh, its lights and objects in the room's frame
for title, room, build in (("control room", station.CONTROL_ROOM, station.station_control_room), ("laboratory", station.LAB, station.station_lab), ("storage room", station.STORAGE, station.station_storage)):
    model(title, build.__name__[len("station_"):], None, room, materials={**ALUMINIUM, **getattr(build, "MEASURED", {})}, temperature=INSULATED, description=build.__doc__ or title)
    for thing in (build.things() if hasattr(build, "things") else []):
        thing = dict(thing); f = room @ thing.pop("frame"); add(thing.pop("name"), thing.pop("form"), thing.pop("material"), f[:3, 3], thing.pop("scale", None), euler(f), **thing)
    for light in (build.lights() if hasattr(build, "lights") else []):
        light = dict(light); f = room @ light.pop("frame"); lights.append({**light, "position": rounded(f[:3, 3]), **({} if light["type"] == "sphere" else {"rotation": rounded(euler(f))})})

# --- outside: the hull, the planet with its air, the station's wing
RADIUS, ORBIT = 1000.0, 1350.0
direction = station.direction
model("hull", "hull", materials=ALUMINIUM, description="The pressure hull with its blankets, the airlock's docking ring, a dish")
edge = direction(45, 1.5); level = station.unit(np.cross(edge, (0, 1, 0))); TILT = math.radians(23)                      # the planet's edge in the middle of the window, rising to the right
away = math.cos(TILT) * np.cross(level, edge) - math.sin(TILT) * level; dip = math.asin(RADIUS / ORBIT)
planet = rounded(ORBIT * (math.cos(dip) * edge - math.sin(dip) * away))
# Sicily lies in the window's lower part, the north towards the planet's edge
LATITUDE, LONGITUDE, HEADING = math.radians(38), math.radians(14), math.radians(-20)
down = station.unit(planet); far = station.unit(edge - down * (edge @ down)); w = -math.cos(math.radians(24)) * down + math.sin(math.radians(24)) * far
ahead = station.unit(far - w * (far @ w)); north = math.cos(HEADING) * ahead + math.sin(HEADING) * np.cross(w, ahead); east = np.cross(north, w)
pole = math.cos(LATITUDE) * north + math.sin(LATITUDE) * w; equator = math.cos(LATITUDE) * w - math.sin(LATITUDE) * north
zero = math.cos(LONGITUDE) * equator - math.sin(LONGITUDE) * east; planetTurn = euler(station.matrix(np.cross(pole, zero), pole, zero, (0, 0, 0)))
add("planet", "sphere", {"type": "matte", "color": lin(0.5, 0.5, 0.5), "channels": {"diffusion": {"texture": "planet_day.jpg"}, "emittance": {"product": [{"texture": "planet_night.jpg"}, lin(4, 4, 4)]}}},
    planet, RADIUS, planetTurn, description="The Earth: NASA's Blue Marble and Black Marble, its cities' lights on the night side")
model("wing", "wing", None, station.WING, materials={"foil": metal("gold", 0.35)}, description="The truss and the solar arrays")
model("truss", "truss", description="From the station to its wing")
lights.append({"name": "sun", "description": "Through the window: hard patches on the panels", "type": "directional", "direction": list(sun), "angularRadius": 0.27, "color": {"blackbody": 5900}, "brightness": 4.5, "anchor": [-3.2, 2.5, -0.7]})

# --- the lamps along the ceiling's edges: half of them are off
ON = {("A", 0, "right"): 0.7, ("A", 2, "left"): 1.1, ("B", 0, "left"): 0.5}
station.corridor(station.Model())
for leg, bay, side, a, b in station.LAMPS:
    frame = station.LEG_A if leg == "A" else station.LEG_B
    f = station.on_strip(frame, station.HIGH_LEFT if side == "left" else station.HIGH_RIGHT); place = at(f, station.length_of(station.HIGH_LEFT) / 2, (a + b) / 2, 0.002)
    turn = euler(f); name = "lamp %s%d %s" % (leg, bay + 1, side)
    if ON.get((leg, bay, side)):
        lights.append({"name": name, "type": "tube", "position": rounded(place), "rotation": rounded(turn), "radius": 0.018, "length": round(b - a, 3), "color": {"lamp": "LED-B5"}, "brightness": 0.16 * ON[leg, bay, side]})
    else: add(name + ", off", "cylinder", plastic((0.55, 0.56, 0.55), 0.15), place, (0.018, (b - a) / 2, 0.018), turn)

# --- the far end: red beacons
end = station.LEG_B @ station.moved(0, 0, -station.B_BAYS[-1][1])
lights.append({"name": "beacon", "description": "A lamp in a mirrored hull, sweeping the corridor's end", "type": "spot", "position": rounded(at(end, 0.82, 2.02, 0.12)), "target": rounded(at(end, -0.5, 0.2, 2.2)),
               "emitter": {"shape": "disc", "radius": 0.02}, "shutter": {"shape": "disc", "radius": 0.06}, "length": 0.09, "housing": True, "reflector": lin(0.9, 0.9, 0.9), "color": {"band": {"peak": 626, "width": 18}}, "brightness": 0.6})
lights.append({"name": "alarm lamp", "type": "sphere", "position": rounded(at(end, -0.62, 2.16, 0.07)), "radius": 0.035, "color": {"band": {"peak": 626, "width": 18}}, "brightness": 0.16})

# --- the screen on its arm
screen = station.matrix(station.unit((0.93, 0, 0.36)), (0, 1, 0), station.unit((-0.36, 0, 0.93)), (0.88, 1.2, -2.35)) @ station.turned((1, 0, 0), -8)
box = lambda name, lo, hi, material: add(name, {"type": "round-box", "size": [round(b - a, 4) for a, b in zip(lo, hi)], "rounding": 0.006}, material, at(screen, *[(a + b) / 2 for a, b in zip(lo, hi)]), None, euler(screen))
box("screen's case", (-0.215, -0.14, -0.022), (0.215, 0.14, -0.0025), plastic((0.02, 0.02, 0.022), 0.3))
lights.append({"name": "screen", "description": "The state of the station: the image spreads the light", "type": "box", "position": rounded(at(screen, 0, 0, 0)), "size": [0.4, 0.25, 0.004], "rotation": rounded(euler(screen)), "faces": ["+z"], "texture": {"faces": {"+z": "station_screen.png"}}, "color": {"illuminant": "D65"}, "brightness": 0.004})
arm = {"type": "tube-path", "points": [rounded(p) for p in ((1.2, 1.02, -2.62), (1.08, 1.02, -2.6), (1.02, 1.12, -2.48), at(screen, 0, -0.03, -0.02))], "tubeRadius": 0.014}
add("screen's arm", arm, metal("aluminium", 0.3))

scene = {"$schema": "scene.schema.json", "name": "Space Station",
         "description": "A station above the Earth's night side: the low sun through the window, the galaxy in three skylights and a window on the other side, half of the lamps off, a panel open and its cables adrift, red beacons at the end, and nobody there. Behind three open hatches a control room, a laboratory and a storage room, all of it in a closed hull with a docking ring and a truss to its solar arrays. The window's coated glass, measured metals, screens as lights, glasses with coloured liquids, mirrored hulls, a haze that shows the beams, and the planet's air as a shell of blue fog",
         "camera": {"position": rounded(EYE), "lookAt": [-0.86, 1.14, -2.4], "fieldOfView": 72},
         # space: generated stars, which take no shadow rays; the place and the time lay their band, the galaxy, along all of
         # leg A's windows: from the large one over the skylights, where its middle is, to the one in the right wall
         "background": {"sky": {"air": False, "latitude": -25, "time": 4.5, "north": 90, "sun": {"brightness": 0}, "stars": {"seed": 4, "brightness": 3e6}}},
         "heat": {"pressure": 101.325},
         "fog": [{"name": "haze", "distance": 70, "anisotropy": 0.4, "shape": "box", "position": [0, 1.2, -1.7], "size": [2.4, 2.4, 6.6]},
                 {"name": "smoke", "distance": 30, "anisotropy": 0.3, "shape": "box", "position": rounded(at(station.LEG_B, 0, 1.2, -2.05)), "rotation": rounded(euler(station.LEG_B)), "size": [2.4, 2.4, 4.3]},
                 {"name": "the planet's air", "distance": 500, "color": lin(0.25, 0.5, 1.0), "shape": "ellipsoid", "position": planet, "size": 2 * RADIUS * 1.022, "softness": 0.02}],
         "lights": lights, "objects": objects}
if __name__ == "__main__":
    json.dump(scene, open(sys.argv[1], "w", encoding="utf-8", newline="\n"), indent=2); print(len(objects), "objects", len(lights), "lights")
