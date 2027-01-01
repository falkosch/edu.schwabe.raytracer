# Writes the Outdoors scene (data/scenes/outdoors.json): a terrace above the sea with a sundial, under the physical sky.
# Its plants and vases come from make_interior_models.py.
#
#   python tools/make_outdoors_scene.py data/scenes/outdoors.json
import json, math, random, sys
random.seed(3)
LATITUDE = 43
NORTH_TURN = 40                             # where north lies: degrees from -z (the view) towards +x, so the view is to the north-west
objects = []
def rounded(values): return [round(v, 4) for v in values]
def lin(r, g, b): return {"linear-srgb": [r, g, b]}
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
def matte(c): return {"type": "matte", "color": lin(*c)}
def of(substance, material): return {**material, "heat": {"substance": substance}}   # how it keeps the day's heat, for the thermal camera
def plastic(c, roughness, specular=0.04): return {"type": "plastic", "color": lin(*c), "specular": specular, "roughness": roughness}
def metal(name, roughness): return {"type": "metal", "metal": name, "roughness": roughness}
def textured(texture, tint, roughness=0.6):
    return {"type": "plastic", "color": lin(0.5, 0.5, 0.5), "specular": 0.03, "roughness": roughness,
            "channels": {"diffusion": {"product": [{"texture": texture}, lin(*tint)]}}}
stone = of("stone", matte((0.6, 0.55, 0.46)))
glass = {"type": "dielectric", "roughness": 0, "ior": 1.5}

# --- the sea and what lies in it
sea = of("water", plastic((0.006, 0.04, 0.06), 0, 0.02))
sea["channels"] = {"bump": {"waves": {"wind": 7, "direction": 240}}}
add("sea", "plane", sea, (0, -30, 0), rotation=(-90, 0, 0), temperature=21)
for name, (x, z), size, tone in (("near island", (-190, -520), (100, 30, 40), (0.1, 0.13, 0.11)),
                                 ("near island's hill", (-235, -530), (42, 44, 30), (0.1, 0.13, 0.11)),
                                 ("near island's spit", (-90, -510), (70, 11, 25), (0.11, 0.14, 0.12)),
                                 ("far island", (330, -1300), (330, 70, 90), (0.17, 0.23, 0.27)),
                                 ("far island's mountain", (300, -1320), (130, 125, 80), (0.17, 0.23, 0.27)),
                                 ("far island's ridge", (450, -1320), (120, 92, 80), (0.17, 0.23, 0.27)),
                                 ("far island's headland", (640, -1350), (240, 45, 90), (0.18, 0.24, 0.28))):
    add(name, "sphere", of("soil", matte(tone)), (x, -30, z), size)

# --- the terrace: slabs with open joints, a balustrade along its west and its north side
WEST, EAST, NORTH, SOUTH = -3.2, 4.8, -3.2, 4.8
box("terrace", (WEST - 0.3, -30, NORTH - 0.3), (EAST, -0.05, SOUTH), of("concrete", matte((0.22, 0.2, 0.17))))
STEP = 0.8
for i in range(round((EAST - WEST) / STEP)):
    for k in range(round((SOUTH - NORTH) / STEP)):
        shade = random.uniform(0.85, 1.15)
        x, z = WEST + i * STEP, NORTH + k * STEP
        box("slab %d %d" % (i + 1, k + 1), (x + 0.006, -0.05, z + 0.006), (x + STEP - 0.006, random.uniform(-0.003, 0), z + STEP - 0.006),
            of("stone", textured("seamless_floor_concrete", (2.6 * shade, 2.4 * shade, 2.15 * shade))),
            textureTransform={"scale": [0.5, 0.5], "translation": rounded((random.random(), random.random()))})
# base ring, foot, a belly low down, a slim neck, a ring and the head
BALUSTER = [[0.75, -1], [0.75, -0.88], [0.42, -0.84], [0.5, -0.74], [0.8, -0.5], [0.86, -0.32], [0.74, -0.08], [0.46, 0.2],
            [0.34, 0.45], [0.36, 0.62], [0.55, 0.68], [0.55, 0.75], [0.4, 0.78], [0.46, 0.86], [0.75, 0.9], [0.75, 1]]
def balustrade(name, start, end, count):
    (xa, za), (xb, zb) = start, end
    along = xa != xb
    half = (0.0, 0.1) if along else (0.1, 0.0)
    for part, y, height, wide in (("plinth", 0, 0.12, 1.0), ("rail", 0.78, 0.1, 1.15)):
        box(name + " " + part, (min(xa, xb) - half[0] * wide, y, min(za, zb) - half[1] * wide),
            (max(xa, xb) + half[0] * wide, y + height, max(za, zb) + half[1] * wide), stone)
    for i in range(count):
        t = (i + 0.5) / count
        add("%s baluster %d" % (name, i + 1), {"type": "lathe", "profile": BALUSTER}, stone,
            (xa + (xb - xa) * t, 0.45, za + (zb - za) * t), (0.095, 0.33, 0.095))
def pier(name, x, z, ball=None):
    box(name, (x - 0.16, 0, z - 0.16), (x + 0.16, 0.94, z + 0.16), stone)
    box(name + "'s cap", (x - 0.2, 0.94, z - 0.2), (x + 0.2, 1.0, z + 0.2), stone)
    if ball:
        add(name + "'s ring", {"type": "torus", "tubeRadius": 0.25}, stone, (x, 1.015, z), (0.1, 0.1, 0.1))
        add(ball[0], "sphere", ball[1], (x, 1.19, z), 0.17, description=ball[2])
corners = ((WEST, NORTH), (0.8, NORTH), (EAST, NORTH))
pier("north-west pier", WEST, NORTH, ("gold ball", metal("gold", 0.08), "Polished gold: the sky, the sun and the terrace in it"))
pier("north pier", 0.8, NORTH, ("glass ball", glass, "The sea and the sky upside down"))
pier("west pier", WEST, 0.8)
balustrade("north", (WEST + 0.16, NORTH), (0.64, NORTH), 15)
balustrade("north-east", (0.96, NORTH), (EAST, NORTH), 15)
balustrade("west", (WEST, NORTH + 0.16), (WEST, 0.64), 15)
balustrade("south-west", (WEST, 0.96), (WEST, SOUTH), 15)

# --- the sundial: its gnomon points at the celestial pole, its lines are the hours of the mean solar time
sx, sz, sy = 0.42, 0.9, 0.96
RADIUS = 0.46
add("sundial's column", {"type": "lathe", "profile": [[0.95, -1], [0.95, -0.9], [0.72, -0.84], [0.6, -0.7], [0.5, 0.55], [0.52, 0.72], [0.7, 0.8],
                                                     [1, 0.88], [1, 1]]}, stone, (sx, sy / 2 - 0.02, sz), (0.27, sy / 2 - 0.02, 0.27))
bronze = {"type": "metal", "metal": "copper", "roughness": 0.3}
add("sundial's plate", {"type": "rounded-cylinder", "rounding": 0.2}, of("stone", matte((0.66, 0.62, 0.52))), (sx, sy, sz), (RADIUS, 0.022, RADIUS),
    description="Its lines are the hours for its latitude: the shadow of the gnomon's edge tells the sky's time (but for the equation of time)")
top = sy + 0.022
turnNorth = math.radians(NORTH_TURN)
def onPlate(north, east, y=top):            # from the plate's middle
    return (sx + north * math.sin(turnNorth) + east * math.cos(turnNorth), y, sz - north * math.cos(turnNorth) + east * math.sin(turnNorth))
FOOT = -0.15                                # the gnomon's edge meets the plate here, south of its middle, where all hours' lines meet
length = 0.34
height = length * math.tan(math.radians(LATITUDE))
add("gnomon", "wedge", bronze, onPlate(FOOT + length / 2, 0, top + height / 2), (length / 2, height / 2, 0.006), (0, -90 - NORTH_TURN, 0),
    description="Its edge parallel to the planet's axis: %d degrees up, towards the north" % LATITUDE)
ink = of("stone", matte((0.03, 0.025, 0.02)))
for hour in range(5, 20):
    turn = math.radians(15 * (hour - 12))
    angle = math.atan2(math.sin(math.radians(LATITUDE)) * math.sin(turn), math.cos(turn))   # from north towards east
    along = FOOT * math.cos(angle)
    reach = -along + math.sqrt(along * along - FOOT * FOOT + (0.88 * RADIUS) ** 2)          # to a circle around the plate's middle
    start = 0.1 if hour != 12 else length + 0.01
    middle = (start + reach) / 2
    add("%d o'clock" % hour, "box", ink, onPlate(FOOT + middle * math.cos(angle), middle * math.sin(angle)),
        ((reach - start) / 2, 0.001, 0.006 if hour % 3 == 0 else 0.003), (0, 90 - math.degrees(angle) - NORTH_TURN, 0))
add("rim line", {"type": "torus", "tubeRadius": 0.008}, ink, (sx, top, sz), (0.9 * RADIUS, 0.2 * RADIUS, 0.9 * RADIUS))

# --- plants, vases and what stands around
SIZES = {"ceramic_vase_03": 0.4144, "brass_vase_02": 0.5286, "pachira_aquatica_01": 1.902, "potted_plant_02": 0.8412, "side_table_01": 0.5507,
         "modern_arm_chair_01": 1.0229}   # the largest extents, metres
def model(name, mesh, position, turn=0, scale=1.0, **extra):
    return add(name, {"type": "mesh", "name": mesh + ".obj", "fit": round(SIZES[mesh] * scale, 4)}, matte((0.5, 0.5, 0.5)), position,
               rotation=(0, turn, 0), anchor="bottom", **extra)
terracotta = {**matte((0.42, 0.16, 0.08)), "heat": {"substance": "ceramic", "thickness": 15}}
def pot(name, x, z, radius, high):
    add(name, {"type": "lathe", "profile": [[0, -1], [0.66, -1], [0.9, 0.68], [1, 0.68], [1, 1], [0.86, 1], [0.84, 0.7], [0, 0.7]]}, terracotta,
        (x, high / 2, z), (radius, high / 2, radius))
pot("large pot", -1.75, -2.2, 0.36, 0.6)
model("money tree", "pachira_aquatica_01", (-1.75, 0.5, -2.2), 40, 1.0)
model("potted plant", "potted_plant_02", (-0.75, 0, -2.5), 200, 0.95)
# a young tree that a seed grows, its leaves measured ones (data/spectra/leaf-*.csv by make_leaf_spectra.py): what they
# reflect below their surface, what they let through, and a sheen, the surface
pot("tree's pot", 1.95, -1.1, 0.32, 0.52)
add("young tree", {"type": "tree", "seed": 4, "trunkRadius": 0.12, "leaves": {"size": 0.3}},
    {**matte((0.13, 0.095, 0.065)), "bumpHeight": 0.02, "channels": {"bump": {"solidNoise": {"size": [0.05, 0.3, 0.05], "shape": "ridged",
                                                                                            "tubeRadius": 0.12}}},
     "heat": {"substance": "wood"}},
    (1.95, 0.36, -1.1), 0.26, anchor="bottom",
    materials={"leaves": {"type": "translucent", "color": {"spectrum": "leaf-broadleaf-body"},
                          "transmitted": {"spectrum": "leaf-broadleaf-transmittance"}, "sheen": 0.04, "roughness": 0.3,
                          "heat": {"substance": "leaf"}}},
    description="Against the sun its leaves are yellow-green by the light they let through, with the sun dark green with a white sheen")
add("amphora", {"type": "lathe", "smoothing": 60, "profile": [[0, -1], [0.38, -1], [0.44, -0.94], [0.36, -0.88], [0.6, -0.6], [0.9, -0.15], [1, 0.2], [0.93, 0.45], [0.66, 0.66],
                                               [0.42, 0.76], [0.38, 0.88], [0.56, 1], [0.48, 1], [0.32, 0.88], [0.32, 0.7], [0, 0.7]]},
    of("ceramic", plastic((0.05, 0.14, 0.24), 0.12)), (1.9, 0.48, -2.2), (0.3, 0.48, 0.3), description="Glazed: the sky and the sun in its glaze")
model("side table", "side_table_01", (-1.35, 0, 0.1), 15, 1.1)
add("carafe", {"type": "lathe", "profile": [[0, -1], [0.62, -1], [0.98, -0.8], [1, -0.5], [0.5, 0.25], [0.36, 0.55], [0.5, 1], [0.46, 1], [0.31, 0.55],
                                            [0.45, 0.25], [0.94, -0.5], [0.92, -0.76], [0.58, -0.94], [0, -0.94]]}, glass,
    (-1.38, 0.606 + 0.15, 0.06), (0.085, 0.15, 0.085))

scene = {"$schema": "scene.schema.json", "name": "Outdoors",
         "description": "Lit by the sky and its sun alone: a terrace above the sea late on a September afternoon, under a physical sky (Hosek and Wilkie, spectral) whose place, day and time put the sun where it is. Move the time in the background's settings: the shadows wander, the light turns red, and the sundial's gnomon tells the hour on lines that are drawn for this latitude",
         "camera": {"position": [-0.05, 1.95, 3.35], "lookAt": [-0.2, 0.74, -0.9], "fieldOfView": 54},
         "background": {"sky": {"latitude": LATITUDE, "day": 255, "time": 16.6, "north": NORTH_TURN, "turbidity": 3, "brightness": 3, "ground": lin(0.03, 0.08, 0.1)}},
         "heat": {"air": 22, "dailyRange": 8, "wind": 2},
         "lights": [], "objects": objects}
json.dump(scene, open(sys.argv[1], "w", encoding="utf-8", newline="\n"), indent=2)
print(len(objects), "objects")
