# Writes the scenes of the camera's sensors: a yard at night for an image intensifier (data/scenes/night-yard.json), a
# garden for colour infrared (data/scenes/infrared-garden.json) and a kitchen for a thermal camera
# (data/scenes/thermal-kitchen.json). Their plants come from make_interior_models.py, their measured materials and lights
# from make_measured_spectra.py; the tufts of grass (data/meshes/grass_patch.obj) and the images of what is warm in the
# kitchen (data/textures/floor_heating.png, handprint.png) are written here. Needs Pillow.
#
#   python tools/make_sensor_scenes.py data/scenes data/meshes data/textures
import json, math, random, sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter
SCENES, MESHES, TEXTURES = (Path(argument) for argument in sys.argv[1:4])
objects = []
def rounded(values): return [round(v, 4) for v in values]
def lin(r, g, b): return {"linear-srgb": [r, g, b]}
def measured(name): return {"spectrum": name}
def add(name, form, material, position, scale=1, rotation=None, **extra):
    placement = {"scale": rounded(scale) if isinstance(scale, (list, tuple)) else round(scale, 4)}
    if rotation: placement["rotation"] = rounded(rotation)
    placement["translation"] = rounded(position)
    if "anchor" in extra: placement["anchor"] = extra.pop("anchor")
    o = {"name": name}
    if "description" in extra: o["description"] = extra.pop("description")
    o.update({"form": form, "placement": placement, "material": material, **extra})
    objects.append(o); return o
def box(name, lo, hi, material, form="box", **extra):
    return add(name, form, material, [(a + b) / 2 for a, b in zip(lo, hi)], [(b - a) / 2 for a, b in zip(lo, hi)], **extra)
# what a measured surface is made of: how it keeps the day's heat, for the thermal camera
SUBSTANCES = {"usgs-lawn-grass": "soil", "usgs-dry-grass": "soil", "usgs-weathered-cedar": "wood", "usgs-red-brick": "brick",
              "usgs-concrete": "concrete", "usgs-black-polyester": "textile", "usgs-blue-nylon": "textile", "usgs-white-cotton": "textile"}
def made(substance, **heat): return {"heat": {"substance": substance, **heat}}
def matte(color, **extra):
    of = SUBSTANCES.get(color.get("spectrum"))
    return {"type": "matte", "color": color, **(made(of) if of else {}), **extra}
def plastic(color, roughness, specular=0.04, **extra):
    return {"type": "plastic", "color": color, "specular": specular, "roughness": roughness, **extra}
# a colour told apart by the sensor alone: what it is beyond the visible
def beyond(infrared, ultraviolet=0.05): return {"beyondVisible": {"nearInfrared": infrared, "ultraviolet": ultraviolet}}
# a measured surface with a texture to the eye (as bright as the measurement on average), the measurement alone to the sensors
def uneven(spectrum, texture, tint):
    return matte(lin(*tint), channels={"diffusion": {"product": [{"texture": texture}, lin(*tint)]}},
                 beyondVisible={"spectrum": spectrum}, **made(SUBSTANCES[spectrum]))

# --- plants: their file's images to the eye, a measured leaf to the sensors
SIZES = {"pachira_aquatica_01": 1.902, "potted_plant_02": 0.8412, "fern_02": 0.9897, "shrub_02": 2.2851, "fir_sapling": 1.3007,
         "pine_sapling_small": 1.299}   # the largest extents, metres
WOOD = ("bark", "branches")
def plant_materials(mesh, spectrum):
    materials, name = {}, None
    for line in (MESHES / (mesh + ".mtl")).read_text().splitlines():
        words = line.split()
        if not words: continue
        if words[0] == "newmtl":
            name = words[1]
            if name.endswith("_pot"): name = None; continue
            materials[name] = {"type": "plastic", "color": lin(0.5, 0.5, 0.5), "specular": 0.03, "roughness": 0.5, "channels": {},
                               "beyondVisible": {"spectrum": "usgs-weathered-cedar" if name.endswith(WOOD) else spectrum},
                               **made("wood" if name.endswith(WOOD) else "leaf")}
        elif name and words[0] == "Pr": materials[name]["roughness"] = round(float(words[1]) ** 2, 4)
        elif name and words[0] == "map_Kd": materials[name]["channels"]["diffusion"] = {"texture": words[-1]}
    return materials
def plant(name, mesh, position, turn=0, scale=1.0, spectrum="usgs-maple-leaf", **extra):
    return add(name, {"type": "mesh", "name": mesh + ".obj", "fit": round(SIZES[mesh] * scale, 4)}, matte(measured(spectrum)), position,
               rotation=(0, turn, 0), anchor="bottom", materials=plant_materials(mesh, spectrum), **extra)
# --- grass: a tile of half a metre of bent blades, each from both sides, whose turned copies cover the lawn
def write_grass(blades=700):   # returns its largest extent
    random.seed(17)
    points = []
    lines, count = ["# Half a metre by half a metre of grass (tools/make_sensor_scenes.py)", "o grass"], 0
    for _ in range(blades):
        x, z = random.uniform(-0.25, 0.25), random.uniform(-0.25, 0.25)
        turn, lean = random.uniform(0, 2 * math.pi), random.uniform(0.1, 0.75)
        height, width = random.uniform(0.045, 0.1), random.uniform(0.0025, 0.0045)
        side, ahead = (math.cos(turn), -math.sin(turn)), (math.sin(turn), math.cos(turn))
        # two steps up, each leaning more, the last a point
        for up, bend, half in ((0, 0, width), (0.6, 0.3, 0.8 * width), (1, 1, 0)):
            y, out = up * height * (1 - 0.3 * lean * bend), bend * lean * height
            for sign in ((-1, 1) if half else (0,)):
                corner = (x + sign * half * side[0] + out * ahead[0], y, z + sign * half * side[1] + out * ahead[1])
                points.append(corner); lines.append("v %.4f %.4f %.4f" % corner)
        a, b, c, d, e = (count + i for i in range(1, 6)); count += 5
        lines += ["f %d %d %d" % f for f in ((a, b, d), (a, d, c), (c, d, e), (b, a, d), (d, a, c), (d, c, e))]
    (MESHES / "grass_patch.obj").write_text("\n".join(lines) + "\n", newline="\n")
    return max(max(axis) - min(axis) for axis in zip(*points))
def lawn(x0, x1, z0, z1, keep=lambda x, z: True):
    for i in range(round(2 * (x1 - x0))):
        for k in range(round(2 * (z1 - z0))):
            x, z = x0 + i / 2 + 0.25, z0 + k / 2 + 0.25
            if not keep(x, z): continue
            random.uniform(0.85, 1.15)   # (the tufts had tones of their own: the draw keeps the others' numbers)
            # a blade's two sides from one source: what a single leaf of grass reflects and what it lets through, to the
            # eye and to the sensors alike (data/spectra/leaf-grass-*.csv, PROSPECT-D by make_leaf_spectra.py)
            add("grass %d %d" % (i, k), {"type": "mesh", "name": "grass_patch.obj", "fit": GRASS},
                {"type": "translucent", "color": measured("leaf-grass-reflectance"), "transmitted": measured("leaf-grass-transmittance"), **made("leaf")},
                (x, 0, z), rotation=(0, random.randrange(4) * 90, 0), anchor="bottom")
def fence(name, x0, x1, z, height, material):
    count = round((x1 - x0) / 0.16)
    for i in range(count):
        x = x0 + (i + 0.5) * (x1 - x0) / count
        box("%s board %d" % (name, i + 1), (x - 0.072, 0.05, z - 0.012), (x + 0.072, height + random.uniform(-0.02, 0.02), z + 0.012), material)
    for y in (0.4, height - 0.3): box("%s rail" % name, (x0, y, z - 0.06), (x1, y + 0.08, z - 0.012), material)
GRASS = round(write_grass(), 4)
def warm(celsius):   # the temperatures of what stands around so far, by the first name that fits: what a thermal camera sees
    for o in objects:
        for name, degrees in celsius:
            if name in o["name"]:   # (None: what the light and the air make of it)
                if degrees is not None: o.setdefault("temperature", degrees)
                break
def inside(celsius, conductance): return {"value": celsius, "conductance": conductance}   # of what lies behind the surface (W / (m^2 K))
def write(file, scene):
    scene["objects"] = objects[:]; objects.clear()
    (SCENES / file).write_text(json.dumps({"$schema": "scene.schema.json", **scene}, indent=2) + "\n", newline="\n")

# ====================================================================================================== the yard at night
random.seed(5)
cedar = matte(measured("usgs-weathered-cedar"))
brick = matte(measured("usgs-red-brick"))
mortar = matte(measured("usgs-concrete"))
add("lawn", "plane", uneven("usgs-lawn-grass", "rug_grey", (0.12, 0.2, 0.05)), (0, 0, 0), rotation=(-90, 0, 0),
    description="Dark green to the eye, the brightest of all to the intensifier: grass reflects 70 % of the near infrared")
for i in range(7):
    box("path slab %d" % (i + 1), (-1.9 + random.uniform(-0.02, 0.02), 0, 3.0 - 1.02 * i), (-0.95, 0.04, 3.98 - 1.02 * i), matte(measured("usgs-concrete")), form="round-box")
lawn(-0.95, 6.05, -4.6, 4.4)
lawn(-2.9, -1.9, -4.6, 4.4)
fence("fence", -2.6, 5.6, -4.6, 1.9, cedar)
# the house on the left: courses of brick, a door, a window with a lamp behind its curtain
WALL = -2.6
box("mortar", (WALL - 0.3, 0, -4.6), (WALL - 0.012, 3.6, 4.5), mortar)
for row in range(24):
    y = 0.15 * row
    k = 0
    while True:
        z0 = -4.6 + 0.5 * k - (0.25 if row % 2 else 0); k += 1
        z1 = z0 + 0.485
        if z0 > 2.4: break
        # leave out the door and the window
        parts = [(max(z0, -4.6), z1)]
        for low, high, bottom, top in ((-1.35, -0.1, 0, 2.2), (-3.5, -2.3, 1.05, 2.05)):
            if bottom <= y < top: parts = [p for a, b in parts for p in ((a, min(b, low)), (max(a, high), b)) if p[1] - p[0] > 0.02]
        for part, (a, b) in enumerate(parts):
            box("brick %d %d%s" % (row + 1, k, " b" if part else ""), (WALL - 0.1, y + 0.008, a), (WALL, y + 0.142, b), brick)
box("door", (WALL - 0.013, 0, -1.35), (WALL - 0.002, 2.2, -0.1), plastic(lin(0.02, 0.05, 0.03), 0.3, **beyond(0.35)))
add("door handle", "sphere", {"type": "metal", "metal": "iron", "roughness": 0.2}, (WALL + 0.02, 1.05, -0.3), 0.035)
box("window frame", (WALL - 0.07, 1.08, -3.45), (WALL + 0.02, 1.16, -2.35), plastic(lin(0.7, 0.7, 0.68), 0.3, **beyond(0.7)))
box("window frame top", (WALL - 0.07, 1.98, -3.45), (WALL + 0.02, 2.06, -2.35), plastic(lin(0.7, 0.7, 0.68), 0.3, **beyond(0.7)))
box("curtain", (WALL - 0.013, 1.16, -3.45), (WALL - 0.003, 1.98, -2.35), {"type": "emissive", "color": {"blackbody": 2600}, "brightness": 0.35},
    description="A lamp at 2600 K behind it: most of a bulb's light is near infrared")
# who hides there, and what stands around
fleece = matte(measured("usgs-black-polyester"))
def limb(name, a, b, radius, material=fleece, **extra):          # a capsule between two points
    along = [q - p for p, q in zip(a, b)]
    length = math.sqrt(sum(c * c for c in along))
    # turned about x, then y, then z: the y axis leans along x last
    tilt = math.degrees(math.asin(along[2] / length)); lean = math.degrees(math.atan2(-along[0], along[1]))
    half = length / 2 + radius
    return add(name, {"type": "capsule", "radius": round(radius / half, 4)}, material, [(p + q) / 2 for p, q in zip(a, b)], half,
               rotation=(tilt, 0, lean), **extra)
X, Z = 2.3, -3.75
limb("figure's back", (X, 0.45, Z - 0.05), (X, 0.82, Z + 0.12), 0.17,
     description="Someone in black fleece crouches in the fence's shadow: nothing to the eye, but the dye lets the near infrared through and polyester reflects 74 % of it")
for side in (-1, 1):
    limb("figure's thigh", (X + 0.1 * side, 0.4, Z - 0.02), (X + 0.17 * side, 0.55, Z + 0.4), 0.085)
    limb("figure's shin", (X + 0.17 * side, 0.53, Z + 0.4), (X + 0.15 * side, 0.1, Z + 0.18), 0.065)
    limb("figure's shoe", (X + 0.15 * side, 0.06, Z + 0.16), (X + 0.16 * side, 0.05, Z + 0.36), 0.05, plastic(lin(0.02, 0.02, 0.02), 0.4, **beyond(0.08)))
    limb("figure's upper arm", (X + 0.2 * side, 0.86, Z + 0.12), (X + 0.25 * side, 0.62, Z + 0.32), 0.06)
    limb("figure's forearm", (X + 0.25 * side, 0.62, Z + 0.32), (X + 0.06 * side, 0.6, Z + 0.52), 0.05)
add("figure's head", {"type": "mesh", "name": "mannequin", "fit": 0.31}, matte(measured("nist-skin")), (X, 0.95, Z + 0.17),
    rotation=(-90, -62, 0), anchor="bottom")
add("bin", {"type": "cylinder"}, plastic(lin(0.012, 0.012, 0.012), 0.35, **beyond(0.04)), (4.15, 0.55, -3.5), (0.34, 0.55, 0.34),
    description="Black by soot: black to the eye and to the intensifier")
add("bin's lid", "sphere", plastic(lin(0.012, 0.012, 0.012), 0.35, **beyond(0.04)), (4.15, 1.1, -3.5), (0.36, 0.1, 0.36))
plant("fir", "fir_sapling", (3.5, 0, -1.9), 40, 2.0, "usgs-spruce-needles")
plant("shrub", "shrub_02", (0.55, 0, -3.8), 20, 0.62)
plant("fern", "fern_02", (-0.25, 0, -3.6), 0, 0.8)
plant("fern by the path", "fern_02", (-0.45, 0, 0.6), 130, 0.7)
add("ball", "sphere", plastic(measured("usgs-red-vinyl"), 0.25), (0.75, 0.16, 0.7), 0.16,
    description="A red ball: as bright as a white one in the near infrared")
add("ball at the slab", "sphere", plastic(lin(0.02, 0.05, 0.4), 0.25, **beyond(0.6)), (1.35, 0.13, 0.25), 0.13)
# (for a thermal camera: the house and the figure lose their warmth through walls and clothes, the ground its own through the slabs; all else
# is what the air and the clear sky make of it)
warm([("figure's head", inside(35, 25)), ("figure's shoe", inside(30, 3)), ("figure's", inside(34, 3)), ("path slab", inside(10, 5)), ("brick", inside(20, 1)),
      ("mortar", inside(20, 1.2)), ("door", inside(20, 2.5)), ("window", inside(20, 5)), ("curtain", 18)])
write("night-yard.json", {
    "name": "Night Yard",
    "description": "A yard by night through an image intensifier (the camera's sensor: change it to the observer to see it by eye). A thin moon is the only light there is to the eye, but for a lamp behind a curtain and a street lamp far away, around which the tube shows a halo; so little light comes in single photons, and the dark parts flicker. Above the door an illuminator of 850 nm floods the yard with near infrared, which only the sensors see. Grass, leaves and the black fleece of the figure in the fence's shadow are bright there, the bin, black by soot, stays black",
    "camera": {"position": [0.9, 1.7, 5.2], "lookAt": [0.75, 0.95, -1.5], "fieldOfView": 50, "sensor": "intensifier-3", "device": {}},
    "background": {"color": {"emission": "night-sky"}, "brightness": 0.01, "environmentLight": True},
    "heat": {"air": 8, "sky": -35, "wind": 1, "whiteIlluminance": 0.05},
    "lights": [
        {"name": "moon", "type": "directional", "description": "The Moon's light: the sun's, reddened by its dust. As dim as the exposure of a long photograph makes it",
         "direction": [-0.35, -0.6, 0.72], "angularRadius": 0.26, "color": {"emission": "moonlight"}, "brightness": 0.25},
        {"name": "street lamp", "type": "sphere", "description": "Behind the houses, bright and small: the tube's halo around it is as wide as around a near one",
         "position": [2.2, 3.3, -14], "radius": 0.07, "color": {"lamp": "HP1"}, "brightness": 1, "temperature": 80},
        {"name": "illuminator", "type": "spot", "description": "An infrared illuminator (LEDs of 850 nm): dark to the eye",
         "position": [WALL + 0.22, 2.75, -0.7], "target": [1.9, 0.3, -2.6], "emitter": {"radius": 0.03}, "shutter": {"radius": 0.06}, "length": 0.05, "housing": True,
         "color": {"band": {"peak": 850, "width": 40}}, "brightness": 45, "temperature": 38}],
})

# ==================================================================================================== the infrared garden
random.seed(9)
add("lawn", "plane", uneven("usgs-lawn-grass", "rug_grey", (0.12, 0.2, 0.05)), (0, 0, 0), rotation=(-90, 0, 0),
    description="Living grass is red here: it reflects 70 % of the near infrared, which the image shows as red")
lawn(-5, 5, -3.7, 1.3, lambda x, z: math.hypot((x - 0.35) / 1.6, (z + 1.3) / 1.3) > 1 and math.hypot((x - 2.15) / 1.05, (z - 0.4) / 0.8) > 1)
add("dry patch", {"type": "cylinder"}, uneven("usgs-dry-grass", "rug_grey", (0.9, 0.7, 0.42)), (2.15, 0.003, 0.4), (0.85, 0.003, 0.6),
    description="Dry grass has lost its red edge: pale, as straw")
for i in range(6):
    for k in range(3):
        box("slab %d %d" % (i + 1, k + 1), (-3.2 + 0.82 * i, 0, 1.4 + 0.82 * k), (-2.4 + 0.82 * i, 0.04 + random.uniform(-0.003, 0.003), 2.2 + 0.82 * k),
            matte(measured("usgs-concrete")), form="round-box")
# a brick wall behind, a pond before it
for row in range(14):
    for k in range(20):
        x0 = -4.6 + 0.46 * k + (0.23 if row % 2 else 0)
        box("brick %d %d" % (row + 1, k + 1), (x0, 0.12 * row + 0.005, -4.1), (x0 + 0.45, 0.12 * row + 0.115, -3.9), matte(measured("usgs-red-brick")))
box("wall's core", (-4.55, 0, -4.07), (4.6, 1.67, -3.93), matte(measured("usgs-concrete")))
add("pond's rim", {"type": "torus", "tubeRadius": 0.09}, matte(measured("usgs-concrete")), (0.35, 0.03, -1.3), (1.25, 1.25, 0.95))
add("pond", {"type": "cylinder"}, {"type": "dielectric", "glass": "water", "roughness": 0.01, "absorption": {"color": measured("water-1m"), "distance": 0.056}}, (0.35, 0.03, -1.3), (1.18, 0.028, 0.88),
    description="Water takes the near infrared, this one as much as a metre of it: dark")
# (a millimetre below the water: in one plane, the rays would find one or the other by their rounding)
add("pond's bed", {"type": "cylinder"}, matte(lin(0.12, 0.13, 0.1), **beyond(0.15)), (0.35, 0.0005, -1.3), (1.18, 0.0005, 0.88))
# leaves, living and not
for i in range(9):
    plant("fir %d behind the wall" % (i + 1), "fir_sapling", (-7 + 1.75 * i + random.uniform(-0.3, 0.3), 0, -7.5 + random.uniform(-1, 1)), random.randrange(360), random.uniform(3, 4.2), "usgs-spruce-needles")
plant("money tree", "pachira_aquatica_01", (-2.2, 0, -2.9), 40, 1.15)
plant("shrub", "shrub_02", (2.65, 0, -3.1), 20, 0.72)
plant("fern left of the pond", "fern_02", (-1.05, 0, -2.0), 0, 0.75)
plant("fern right of the pond", "fern_02", (1.85, 0, -1.9), 130, 0.8)
plant("pine", "pine_sapling_small", (-3.4, 0, -2.4), 70, 1.35, "usgs-spruce-needles")
plant("potted plant", "potted_plant_02", (-1.75, 0.04, 1.75), 200, 0.9)
add("artificial ivy", {"type": "mesh", "name": "fern_02.obj", "fit": 0.8}, matte(lin(0.05, 0.12, 0.03)), (0.75, 0, -2.75), rotation=(0, 60, 0), anchor="bottom",
    materials={"fern_02": {"type": "plastic", "color": lin(0.5, 0.5, 0.5), "roughness": 0.4, "channels": {"diffusion": {"texture": "fern_02_diff_1k.jpg"}}, **beyond(0.12)}},
    description="A fern of plastic, green to the eye as the others: without the leaves' red edge it shows blue")
# what people brought
green = plastic(lin(0.03, 0.14, 0.03), 0.3, **beyond(0.1))
add("watering can", {"type": "cylinder"}, green, (1.45, 0.15, 1.1), (0.13, 0.15, 0.13), description="Green paint: blue in colour infrared")
add("watering can's spout", {"type": "capsule"}, green, (1.67, 0.2, 1.1), (0.022, 0.19, 0.022), rotation=(0, 0, -42))
add("watering can's handle", {"type": "torus", "tubeRadius": 0.1}, green, (1.32, 0.19, 1.1), (0.1, 0.1, 0.1))
add("ball", "sphere", plastic(measured("usgs-red-vinyl"), 0.2), (-0.55, 0.19, 1.95), 0.15, description="Red to the eye, and as bright beyond: yellow here")
cushion = {"type": "round-box", "size": [0.55, 0.14, 0.5], "rounding": 0.06}
add("blue cushion", cushion, matte(measured("usgs-blue-nylon")), (-2.75, 0.11, 2.45), rotation=(0, 15, 0),
    description="Blue nylon: its dye lets the near infrared through")
add("white cushion", cushion, matte(measured("usgs-white-cotton")), (-2.7, 0.25, 2.42), rotation=(0, -10, 0))
# (for a thermal camera: the sun warms all of it; living leaves cool themselves by what they evaporate, stone and brick follow it late,
# plastic, cloth and dry grass at once)
LEAVES = inside(20, 25)
warm([("artificial ivy", None), ("dry patch", None), ("lawn", inside(19, 20)), ("grass", inside(19, 20)), ("pond's rim", None),
      ("pond", inside(19, 100)), ("fir", LEAVES), ("money tree", LEAVES), ("shrub", LEAVES),
      ("fern", LEAVES), ("pine", LEAVES), ("potted plant", LEAVES)])
write("infrared-garden.json", {
    "name": "Infrared Garden",
    "description": "A garden in colour infrared (the camera's sensor: change it to the observer to see it by eye): the near infrared shows as red, red as green, green as blue, as satellites and infrared film have it. What lives is red, the plastic fern and the green watering can are blue, the pond dark, dry grass pale. The sky's and the sun's light goes on beyond the visible as through the Earth's air",
    "camera": {"position": [0.1, 2.0, 5.4], "lookAt": [-0.1, 0.55, -0.9], "fieldOfView": 48, "sensor": "color-infrared", "automaticGain": True},
    "background": {"sky": {"latitude": 48, "day": 172, "time": 15.5, "north": 20, "turbidity": 3, "brightness": 1, "ground": measured("usgs-lawn-grass")}},
    "heat": {"air": 24, "dailyRange": 11, "wind": 1.5},
})

# ==================================================================================================== the thermal kitchen
# What a thermal camera sees is the temperature times the emissivity, and in what doesn't emit the heat of the rest
random.seed(3)
def floor_heating(size=512, loops=8):   # the pipes' way under the tiles, blurred by the screed; 1 over a pipe
    image = Image.new("L", (size, size), 0)
    draw, step, edge = ImageDraw.Draw(image), size / loops, size / (2 * loops)
    points = []
    for i in range(loops):
        ends = (edge, size - edge) if i % 2 == 0 else (size - edge, edge)
        points += [(e, edge + i * step) for e in ends]
    draw.line(points, fill=255, width=round(0.3 * step), joint="curve")
    image = image.filter(ImageFilter.GaussianBlur(0.2 * step))
    image.save(TEXTURES / "floor_heating.png")
def handprint(size=256):   # a palm and five fingers, warmest in their middle
    image = Image.new("L", (4 * size, 4 * size), 0)
    draw, unit = ImageDraw.Draw(image), 4 * size / 100
    def finger(x0, y0, x1, y1, width):
        draw.line([(x0 * unit, y0 * unit), (x1 * unit, y1 * unit)], fill=235, width=round(width * unit))
        for x, y in ((x0, y0), (x1, y1)): draw.ellipse([(x - width / 2) * unit, (y - width / 2) * unit, (x + width / 2) * unit, (y + width / 2) * unit], fill=235)
    draw.rounded_rectangle([33 * unit, 50 * unit, 67 * unit, 86 * unit], 13 * unit, fill=200)
    for f in ((37, 54, 31, 22, 7), (46, 52, 44, 13, 7.5), (55, 52, 57, 15, 7.5), (63, 55, 69, 25, 6.5), (36, 75, 17, 54, 8)): finger(*f)
    image.filter(ImageFilter.GaussianBlur(1.6 * unit)).resize((size, size), Image.LANCZOS).save(TEXTURES / "handprint.png")
floor_heating(); handprint()
def spread(value, span, **pattern): return {"value": value, "pattern": pattern, "span": span}
wall_paint, tile = matte(lin(0.62, 0.6, 0.55)), plastic(lin(0.3, 0.26, 0.22), 0.25)
oak = plastic(lin(0.42, 0.27, 0.15), 0.45, **made("wood"), channels={"diffusion": {"product": [{"texture": "wood_planks"}, lin(1.2, 1.0, 0.8)]}})
box("floor", (-2.6, -0.1, -2.2), (2.6, 0, 3.4), tile, temperature=spread(22, 9, texture="floor_heating.png", linear=True), textureTransform={"scale": [2, 2]},
    description="The pipes of the heating lie under the tiles: only a thermal camera finds them")
box("back wall", (-2.6, 0, -2.3), (2.6, 2.7, -2.2), wall_paint, temperature=spread(19.6, 1.2, noise="perlin", octaves=2))
box("left wall", (-2.7, 0, -2.3), (-2.6, 2.7, 3.4), wall_paint, temperature=17, description="An outer wall: colder")
box("right wall", (2.6, 0, -2.3), (2.7, 2.7, 3.4), wall_paint)
box("front wall", (-2.7, 0, 3.4), (2.7, 2.7, 3.5), wall_paint)
box("ceiling", (-2.6, 2.7, -2.3), (2.6, 2.8, 3.4), matte(lin(0.75, 0.75, 0.73)), temperature=21.5)
box("handprint", (-0.42, 1.38, -2.2), (-0.2, 1.6, -2.199), wall_paint, temperature=spread(20.2, 9, texture="handprint.png", linear=True),
    description="Someone leaned on the wall a moment ago")
box("steel panel", (0.05, 0.95, -2.19), (1.75, 2.25, -2.18), {"type": "metal", "metal": "iron", "roughness": 0.02},
    description="Polished steel hardly emits: it shows the heat of what stands before it, the cook's back")
# the counter and what stands on it
TOP = 0.86
box("counter", (-1.75, 0.06, -0.95), (1.75, TOP - 0.04, -0.28), matte(lin(0.16, 0.22, 0.24), **made("wood")))
box("counter's top", (-1.8, TOP - 0.04, -1.0), (1.8, TOP, -0.22), oak)
def pane(name, x, material, **extra):   # in a frame, with a rabbit behind it
    wood = plastic(lin(0.25, 0.16, 0.09), 0.5, **made("wood"))
    for side in (-1, 1): box(name + "'s post", (x + 0.17 * side - 0.012, TOP, -0.392), (x + 0.17 * side + 0.012, TOP + 0.4, -0.368), wood)
    for y in (TOP, TOP + 0.376): box(name + "'s rail", (x - 0.158, y, -0.392), (x + 0.158, y + 0.024, -0.368), wood)
    box(name, (x - 0.16, TOP + 0.02, -0.382), (x + 0.16, TOP + 0.38, -0.378), material, **extra)
    add("rabbit behind the " + name, {"type": "mesh", "name": "bunny_high", "fit": 0.3}, matte(lin(0.45, 0.33, 0.22)), (x, TOP, -0.65), rotation=(0, 12, 0), anchor="bottom",
        temperature=spread(26, 9, noise="simplex", octaves=2))
pane("glass pane", -1.42, {"type": "dielectric", "glass": "bk7", "roughness": 0}, description="Clear to the eye, a wall to a thermal camera: glass takes the heat of 10 um")
pane("black film", -0.98, {"type": "plastic", "color": lin(0.008, 0.008, 0.008), "roughness": 0.12, "heat": {"refractionIndex": 1}},
     description="Black polyethylene: a wall to the eye, clear to a thermal camera")
def cube(name, x, turn, faces, degrees=60, half=0.085):   # Leslie's: hot water in it, each side another surface
    y, z = TOP + half + 0.004, -0.55
    add(name, "box", plastic(lin(0.05, 0.05, 0.05), 0.5), (x, y, z), half, rotation=(0, turn, 0), temperature=degrees,
        description="Leslie's cube, hot water inside: all its sides have the same temperature, but the metal ones emit little of it")
    for side, (label, material) in zip((0, 90), faces):
        angle = math.radians(turn + side)
        out = half + 0.001
        add("%s, %s" % (name, label), "box", material, (x + out * math.sin(angle), y, z + out * math.cos(angle)), (half, half, 0.001), rotation=(0, turn + side, 0), temperature=degrees)
cube("first cube", -0.46, -45, [("polished", {"type": "metal", "metal": "aluminium", "roughness": 0.02}), ("black paint", matte(lin(0.02, 0.02, 0.02)))])
cube("second cube", -0.1, -45, [("rough metal", {"type": "metal", "metal": "aluminium", "roughness": 0.5, "heat": {"emissivity": 0.2}}), ("white paint", matte(lin(0.85, 0.85, 0.85)))])
china = plastic(lin(0.75, 0.74, 0.7), 0.12, **made("ceramic"))
add("teapot", {"type": "mesh", "name": "teapot", "fit": 0.3}, china, (0.98, TOP, -0.6), rotation=(0, -20, 0), anchor="bottom", temperature=62)
CUP = 1.32
add("cup", {"type": "lathe", "profile": [[0, 0], [0.024, 0], [0.026, 0.006], [0.038, 0.03], [0.042, 0.085], [0.039, 0.085], [0.035, 0.032], [0, 0.012]]}, china, (CUP, TOP, -0.45),
    temperature=52)
add("tea", {"type": "disc"}, {"type": "plastic", "color": lin(0.12, 0.03, 0.005), "roughness": 0.01, "heat": {"emissivity": 0.97}}, (CUP, TOP + 0.072, -0.45), 0.0405, temperature=71)
add("glass of ice water", {"type": "cylinder"}, {"type": "dielectric", "glass": "water", "roughness": 0}, (1.6, TOP + 0.066, -0.5), (0.034, 0.065, 0.034), temperature=4)
# the cook
shirt = matte(lin(0.12, 0.2, 0.42), **made("textile"))
skin = {"type": "subsurface", "color": measured("nist-skin"), "specular": 0.028, "roughness": 0.45, "scattering": {"color": lin(1, 0.4, 0.25), "distance": 0.004}}
X, Z = 0.62, -1.4
for side in (-1, 1):
    limb("cook's side", (X + 0.085 * side, 0.85, Z), (X + 0.095 * side, 1.31, Z), 0.115, shirt, temperature=28)
    limb("cook's sleeve", (X + 0.2 * side, 1.36, Z), (X + 0.27 * side, 1.12, Z + 0.06), 0.055, shirt, temperature=28.5)
    limb("cook's forearm", (X + 0.27 * side, 1.1, Z + 0.06), (X + 0.22 * side, 0.92, Z + 0.32), 0.038, skin, temperature=32)
    limb("cook's hand", (X + 0.22 * side, 0.905, Z + 0.34), (X + 0.2 * side, 0.89, Z + 0.45), 0.034, skin, temperature=30)
limb("cook's shoulders", (X - 0.15, 1.37, Z), (X + 0.15, 1.37, Z), 0.07, shirt, temperature=29)
add("cook's head", {"type": "mesh", "name": "mannequin", "fit": 0.33}, skin, (X, 1.41, Z + 0.02), rotation=(-90, 10, 0), anchor="bottom",
    temperature=spread(32.5, 3, noise="simplex", octaves=1))
write("thermal-kitchen.json", {
    "name": "Thermal Kitchen",
    "description": "A kitchen through a thermal camera (the camera's sensor: change it to the observer to see it by eye). It sees the heat that all things emit, not the lamps' light: the pipes under the floor, a handprint on the wall, the tea in the cup. Polished metal hardly emits and mirrors the heat around it, so two sides of the hot cubes look cold and the steel panel shows the cook. The rabbit behind the glass is hidden, that behind the black film isn't: to the eye it is the other way round",
    "camera": {"position": [-0.1, 1.75, 3.1], "lookAt": [-0.05, 0.95, -0.6], "fieldOfView": 50, "sensor": "thermal", "temperatureRange": [16, 40], "device": {}},
    "background": {"color": {"srgb": "#000000"}},
    "heat": {"air": 20.5, "whiteIlluminance": 150},
    "lights": [
        {"name": "ceiling panel", "type": "box", "position": [-0.5, 2.66, 0.3], "size": [1.4, 0.04, 0.5], "faces": ["-y"], "color": {"lamp": "LED-B3"}, "brightness": 4.5},
        {"name": "pendant", "type": "sphere", "description": "A halogen bulb: to a thermal camera its hot glass, not the filament behind it", "position": [1.25, 1.95, -0.55], "radius": 0.045,
         "color": {"blackbody": 2900}, "brightness": 1.1}],
})
