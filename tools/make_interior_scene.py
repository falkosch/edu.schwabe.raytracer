# Writes the Interior scene (data/scenes/interior.json): a dark living room with a glass front to a conifer forest.
# Its textures come from make_interior_textures.py, its furniture and its firs from make_interior_models.py.
#
#   python tools/make_interior_scene.py data/scenes/interior.json
import json, math, random, sys
random.seed(11)
objects = []; lights = []
def lin(r, g, b): return {"linear-srgb": [r, g, b]}
def box(name, lo, hi, material, **extra):
    c = [(a + b) / 2 for a, b in zip(lo, hi)]; s = [max((b - a) / 2, 1e-4) for a, b in zip(lo, hi)]
    o = {"name": name, "form": extra.pop("form", "box"), "placement": {"scale": s, "translation": c}, "material": material}
    if "rotation" in extra: o["placement"]["rotation"] = extra.pop("rotation")
    o.update(extra); objects.append(o); return o
def matte(c): return {"type": "matte", "color": lin(*c)}
def plastic(c, roughness=0.2, specular=0.04): return {"type": "plastic", "color": lin(*c), "specular": specular, "roughness": roughness}
def textured(texture, roughness=0.3, specular=0.04, tint=None):
    d = {"texture": texture} if tint is None else {"product": [{"texture": texture}, lin(*tint)]}
    return {"type": "plastic", "color": lin(0.5, 0.5, 0.5), "specular": specular, "roughness": roughness, "channels": {"diffusion": d}}
black = plastic((0.012, 0.012, 0.014), 0.06, 0.05)
blackMatte = plastic((0.015, 0.015, 0.016), 0.35)
glass = {"type": "dielectric", "roughness": 0, "ior": 1.5}

W, H, ZB, ZF = 4.0, 3.4, -3.0, 5.2          # half width, ceiling, back wall, front wall

# --- shell
box("floor", (-W, -0.2, ZB - 0.4), (W, 0, ZF), textured("wood_floor_dark", 0.1, 0.05, (1.6, 1.55, 1.5)), textureTransform={"scale": [3, 3]})
box("ceiling", (-W - 0.4, H, ZB - 0.4), (W, H + 0.3, ZF), textured("seamless_floor_concrete", 0.5, 0.03, (0.13, 0.13, 0.135)),
    textureTransform={"scale": [3, 3]})
box("right wall", (W, 0, ZB - 0.4), (W + 0.3, H, ZF), matte((0.1, 0.09, 0.085)))
box("front wall", (-W, 0, ZF), (W, H, ZF + 0.3), matte((0.1, 0.09, 0.085)))
box("ceiling slot", (-0.75, H - 0.004, 0.2), (-0.55, H, 2.8), blackMatte)

# --- the back wall: glass at the left, the hanging wood volume, a glass slit, the tiled wood wall
box("plank volume", (-2.2, 1.12, ZB), (0.9, H, -2.05), textured("wood_planks", 0.45, 0.03, (2.4, 2.3, 2.2)),
    description="Weathered boards hanging from the ceiling over the fire", textureTransform={"scale": [1.8, 1]})
box("tiled wall", (1.3, 0, ZB), (W, H, -2.75), textured("wood_planks", 0.45, 0.03, (2.2, 2.1, 2.0)), textureTransform={"scale": [1, 1], "translation": [0.37, 0.2]})
tiles = [(1.55, 2.55, 0.55, 0.06), (2.2, 2.75, 0.42, 0.03), (2.75, 2.5, 0.7, 0.08), (3.5, 2.9, 0.4, 0.04), (1.6, 1.95, 0.4, 0.04),
         (2.15, 2.15, 0.45, 0.07), (3.45, 2.2, 0.5, 0.05), (1.5, 3.05, 0.3, 0.03), (2.1, 3.15, 0.25, 0.05), (2.6, 3.2, 0.3, 0.03),
         (3.1, 3.2, 0.28, 0.06), (3.0, 1.95, 0.3, 0.03), (3.6, 1.7, 0.3, 0.04)]
for i, (x, y, s, d) in enumerate(tiles):
    dark = i % 3 != 1
    box("wall tile %d" % (i + 1), (x - s / 2, y - s / 2, -2.75), (x + s / 2, y + s / 2, -2.75 + d),
        plastic((0.02, 0.02, 0.022), 0.08, 0.06) if dark else textured("wood_planks", 0.4, 0.03, (1.5, 1.4, 1.3)))
# glazing: the left wall, the back wall's left part, the slit and behind the fire
box("glass left", (-W - 0.02, 0, ZB), (-W, H, ZF), glass)
box("glass back", (-W, 0, ZB - 0.02), (1.3, H, ZB), glass)
# the sky's light comes in through the glass alone: a portal in each pane's outer face, facing the room
portals = [{"name": "left glass", "position": [-W - 0.02, H / 2, (ZB + ZF) / 2], "rotation": [0, 90, 0],
            "size": [ZF - ZB, H]},
           {"name": "back glass", "position": [(1.3 - W) / 2, H / 2, ZB - 0.02], "size": [1.3 + W, H]}]
for x, z in ((-W, ZB), (-W, 1.2)):
    box("mullion", (x - 0.03, 0, z - 0.03), (x + 0.03, H, z + 0.03), blackMatte)

# --- the hearth: a long black bench, the fire in the slot under the planks
box("bench", (-2.5, 0.3, ZB + 0.02), (W, 0.62, -1.95), black)
box("bench plinth", (-2.3, 0, ZB + 0.02), (W, 0.3, -2.3), textured("wood_planks", 0.45, 0.03, (1.0, 0.95, 0.9)))
for x in (-0.85, 0.2):
    box("slot post", (x - 0.02, 0.62, -2.5), (x + 0.02, 1.12, -2.46), blackMatte)
flame = [[0, -1], [0.32, -0.8], [0.42, -0.5], [0.3, -0.05], [0.14, 0.45], [0, 1]]
x = -1.75
while x < 0.55:
    h = random.uniform(0.07, 0.2); r = h * random.uniform(0.55, 0.8)
    objects.append({"name": "flame", "form": {"type": "lathe", "profile": flame, "smoothing": 60},
                    "placement": {"scale": [r, h, r * 0.6], "rotation": [0, 0, random.uniform(-8, 8)],
                                  "translation": [x, 0.625 + h, -2.5 + random.uniform(-0.03, 0.03)]},
                    "material": {"type": "emissive", "color": {"blackbody": random.uniform(1700, 2100)}, "brightness": random.uniform(25, 45)}})
    x += r * random.uniform(0.9, 1.5)
lights.append({"name": "fire", "description": "The flames' light: a tube along the burner", "type": "tube", "position": [-0.6, 0.67, -2.5],
               "rotation": [0, 0, 90], "radius": 0.025, "length": 2.2, "color": {"blackbody": 1900}, "brightness": 7})
box("burner", (-1.85, 0.62, -2.62), (0.65, 0.635, -2.38), blackMatte)

# --- the television and what stands on the bench
box("television", (1.35, 0.78, -2.42), (3.25, 1.88, -2.38), plastic((0.008, 0.008, 0.01), 0.03, 0.06))
box("television foot", (2.0, 0.62, -2.5), (2.6, 0.64, -2.3), plastic((0.5, 0.5, 0.52), 0.2, 0.5))
box("television neck", (2.27, 0.64, -2.42), (2.33, 0.8, -2.4), plastic((0.5, 0.5, 0.52), 0.2, 0.5))
bottle = [[0, -1], [0.3, -1], [0.32, 0.1], [0.12, 0.45], [0.1, 1], [0, 1]]
for x, h, c in ((1.0, 0.2, (0.75, 0.45, 0.12)), (1.15, 0.15, (0.3, 0.5, 0.25))):
    objects.append({"name": "bottle", "form": {"type": "lathe", "profile": bottle, "smoothing": 40},
                    "placement": {"scale": h, "translation": [x, 0.62 + h, -2.25]},
                    "material": {"type": "dielectric", "roughness": 0, "ior": 1.5, "absorption": {"color": lin(*c), "distance": 0.08}}})

# --- rug, coffee table
box("rug", (-2.7, 0, -0.4), (2.9, 0.012, 4.4), {"type": "matte", "color": lin(0.5, 0.5, 0.5), "channels": {"diffusion": {"product": [{"texture": "rug_grey"}, lin(0.75, 0.78, 0.82)]}}},
    textureTransform={"scale": [2, 2]})
marble = textured("marble_black", 0.03, 0.05)
tx, tz = -0.55, 1.55
box("coffee table top", (tx - 0.95, 0.36, tz - 0.6), (tx + 0.95, 0.43, tz + 0.6), marble, description="Polished black marble: the fire in it")
box("coffee table block", (tx - 0.75, 0.012, tz - 0.4), (tx - 0.15, 0.36, tz + 0.4), marble, textureTransform={"translation": [0.3, 0.1]})
box("coffee table block", (tx + 0.25, 0.012, tz - 0.3), (tx + 0.75, 0.36, tz + 0.3), marble, textureTransform={"translation": [0.6, 0.4]})
box("book", (tx - 0.75, 0.43, tz - 0.05), (tx - 0.4, 0.46, tz + 0.2), matte((0.5, 0.47, 0.42)), rotation=[0, 8, 0])
box("book", (tx - 0.72, 0.46, tz - 0.03), (tx - 0.42, 0.485, tz + 0.18), matte((0.08, 0.08, 0.09)), rotation=[0, -6, 0])
objects.append({"name": "tray", "form": {"type": "rounded-cylinder"}, "placement": {"scale": [0.22, 0.012, 0.22], "translation": [tx + 0.1, 0.442, tz - 0.15]},
                "material": plastic((0.02, 0.02, 0.02), 0.15, 0.05)})
objects.append({"name": "bowl", "form": "lathe", "placement": {"scale": [0.09, 0.05, 0.09], "translation": [tx + 0.05, 0.455, tz - 0.12], "anchor": "bottom"},
                "material": {"type": "metal", "metal": "copper", "roughness": 0.2}})
objects.append({"name": "candle glass", "form": "cylinder", "placement": {"scale": [0.035, 0.09, 0.035], "translation": [tx + 0.3, 0.52, tz - 0.25]},
                "material": {"type": "dielectric", "roughness": 0, "ior": 1.5, "absorption": {"color": lin(0.8, 0.5, 0.2), "distance": 0.05}}})

# --- furniture: models of Poly Haven (CC0; make_interior_models.py), in their files' materials
SIZES = {"sofa_02": 1.8072, "modern_arm_chair_01": 1.0229, "ottoman_01": 0.8846, "throw_pillows_01": 0.9401, "side_table_01": 0.5507,
         "ceramic_vase_03": 0.4144, "brass_vase_02": 0.5286, "pachira_aquatica_01": 1.902, "fir_sapling": 1.3007,
         "potted_plant_02": 0.8412, "fern_02": 0.9897, "shrub_02": 2.2851, "pine_sapling_small": 1.299}   # the largest extents, metres
def model(name, mesh, position, turn=0, scale=1.0, **extra):
    # stands on the position, turned around the vertical (0: its front to +z), at the scale of its real size
    o = {"name": name, "form": {"type": "mesh", "name": mesh + ".obj", "fit": round(SIZES[mesh] * scale, 4)},
         "placement": {"rotation": [0, turn, 0], "translation": list(position), "anchor": "bottom"}, "material": matte((0.5, 0.5, 0.5))}
    o.update(extra); objects.append(o); return o
model("left sofa", "sofa_02", (-2.85, 0.012, 1.4), 90, 1.28, description="Tufted leather, its back to the glass")
model("right sofa", "sofa_02", (2.2, 0.012, 3.2), -90, 1.28)
model("armchair", "modern_arm_chair_01", (-1.95, 0.012, 3.25), 168)
model("armchair", "modern_arm_chair_01", (-0.75, 0.012, 3.2), 192)
model("ottoman", "ottoman_01", (1.05, 0.012, 1.35), 12)
model("pillows", "throw_pillows_01", (-2.95, 0.58, 0.85), 90, 0.9)
model("pillows", "throw_pillows_01", (2.3, 0.58, 3.75), -90, 0.9)
model("side table", "side_table_01", (1.1, 0.012, 3.5), 90, 1.1)
model("vase", "ceramic_vase_03", (1.1, 0.012 + 0.5483 * 1.1, 3.45))
model("brass vase", "brass_vase_02", (0.78, 0.62, -2.28), 0, 0.9, description="Beside the fire, in its light")
objects.append({"name": "plant pot", "form": {"type": "lathe", "profile": [[0, -1], [0.72, -1], [1, 1], [0.86, 1], [0.86, 0.75], [0, 0.75]]},
                "placement": {"scale": [0.24, 0.2, 0.24], "translation": [3.3, 0.2, -1.35]}, "material": plastic((0.03, 0.03, 0.032), 0.3)})
model("plant", "pachira_aquatica_01", (3.3, 0.33, -1.35), 40, 0.95, description="A money tree, in the wall wash's light")
model("potted plant", "potted_plant_02", (-1.5, 0.62, -2.3), 200, 0.6, description="Its leaves are cards, cut out by their opacity image; on the bench, before the glass")

# --- floor lamp: a tripod and a black shade lined with brass
lx, lz, ly = -3.35, -1.2, 1.55
for k in range(3):
    a = math.radians(90 + 120 * k); fx, fz = lx + 0.33 * math.cos(a), lz + 0.33 * math.sin(a)
    tilt = math.degrees(math.atan2(0.33, ly - 0.1))
    objects.append({"name": "lamp leg", "form": "cylinder",
                    "placement": {"scale": [0.012, (ly - 0.1) / 2 / math.cos(math.radians(tilt)), 0.012],
                                  "rotation": [-tilt * math.sin(a), 0, tilt * math.cos(a)],
                                  "translation": [(fx + lx) / 2, (ly - 0.1) / 2 + 0.05, (fz + lz) / 2]}, "material": blackMatte})
objects.append({"name": "lamp stem", "form": "cylinder", "placement": {"scale": [0.012, 0.2, 0.012], "translation": [lx, ly + 0.1, lz]}, "material": blackMatte})
lights.append({"name": "floor lamp", "description": "A black shade lined with brass, aimed at the sofa", "type": "spot",
               "position": [lx + 0.16, ly + 0.2, lz + 0.14], "target": [-2.6, 0.3, 0.6], "emitter": {"shape": "disc", "radius": 0.03},
               "shutter": {"shape": "disc", "radius": 0.13}, "length": 0.2, "housing": True, "reflector": lin(0.9, 0.6, 0.25),
               "color": {"blackbody": 2700}, "brightness": 6})

# --- downlights in the ceiling slot
for i in range(5):
    z = 0.5 + i * 0.5
    lights.append({"name": "downlight %d" % (i + 1), "type": "photometric", "position": [-0.65, H - 0.006, z], "target": [-0.65, 0, z],
                   "profile": "downlight", "opening": {"shape": "ellipse", "size": 0.07}, "color": {"blackbody": 3500}, "brightness": 3.5})

lights.append({"name": "wall wash", "description": "A strip along the top of the tiled wall, grazing it: the tiles' shadows", "type": "tube",
               "position": [2.65, H - 0.05, -2.62], "rotation": [0, 0, 90], "radius": 0.008, "length": 2.6, "color": {"blackbody": 3000}, "brightness": 1.6})

# --- outside: ground and conifers
objects.append({"name": "ground", "form": "plane", "placement": {"rotation": [-90, 0, 0], "translation": [0, -0.6, 0]}, "material": matte((0.2, 0.25, 0.16))})
def conifer(x, z, height, bare=None):
    # a fir (a sapling's model, slender as a grown tree's crown) on a bare trunk
    bare = bare or (random.uniform(0.02, 0.1) if random.random() < 0.7 else random.uniform(0.2, 0.4))
    crown = height * (1 - bare); base = height * bare
    slender = random.uniform(0.45, 0.62) * (1.4 if height < 7 else 1)
    # haze: the farther, the paler (no fog in the renderer); near trees keep their file's materials
    d = math.hypot(x + 2, z + 1); haze = min(0.75, max(0, (d - 10) / 40))
    g = random.uniform(0.7, 1.2); green = (0.025 * g, 0.06 * g, 0.032 * g); bark = (0.045, 0.032, 0.025); pale = (0.3, 0.38, 0.37)
    mix = lambda c: tuple(round(u + (v - u) * haze, 4) for u, v in zip(c, pale))
    fir = {"name": "conifer", "form": {"type": "mesh", "name": "fir_sapling.obj", "fit": round(crown, 2)},
           "placement": {"scale": [round(slender, 3), 1, round(slender, 3)], "rotation": [0, random.randint(0, 359), 0],
                         "translation": [round(x, 2), round(-0.6 + base, 2), round(z, 2)], "anchor": "bottom"},
           "material": matte(mix(green))}
    if haze > 0.2: fir["materials"] = {"fir_sapling_twigs": matte(mix(green)), "fir_sapling_branches": matte(mix(bark))}
    objects.append(fir)
    th = base + crown * 0.5
    objects.append({"name": "trunk", "form": "cylinder",
                    "placement": {"scale": [height * 0.008, th / 2, height * 0.008],
                    "translation": [round(x, 2), -0.6 + th / 2, round(z, 2)]}, "material": matte(mix(bark))})
placed = []
def scatter(count, xr, zr):
    n = 0
    while n < count:
        x = random.uniform(*xr); z = random.uniform(*zr)
        if x > -W - 3.5 and z > ZB - 3.5: continue
        if any((x - u) ** 2 + (z - v) ** 2 < 2.5 for u, v in placed): continue
        placed.append((x, z)); conifer(x, z, random.uniform(8, 17)); n += 1
scatter(110, (-45, -7.5), (-30, 9)); scatter(110, (-20, 8), (-45, -6.5))
for _ in range(40):
    x, z = random.choice(placed); conifer(x + random.uniform(-2, 2), z + random.uniform(-2, 2), random.uniform(2.5, 6), 0.08)
# the undergrowth before the glass, in the files' materials (a random sequence of its own: the forest stays as it is)
under = random.Random(5); grown = []
def undergrowth(name, mesh, count, apart, scales, far):
    # up to far metres from the glass, not in a trunk nor in one another
    n = 0
    while n < count:
        out = 0.7 + (far - 0.7) * under.random() ** 1.5
        x, z = (-W - out, under.uniform(-7, 4.5)) if under.random() < 0.6 else (under.uniform(-8, 1.3), ZB - 0.4 - out)
        if any((x - u) ** 2 + (z - v) ** 2 < 0.3 for u, v in placed): continue
        if any((x - u) ** 2 + (z - v) ** 2 < max(apart, a) ** 2 for u, v, a in grown): continue
        grown.append((x, z, apart)); n += 1
        model(name, mesh, (round(x, 2), -0.62, round(z, 2)), under.randint(0, 359), round(under.uniform(*scales), 2))
undergrowth("shrub", "shrub_02", 12, 1.3, (0.5, 0.85), 7)
undergrowth("young pine", "pine_sapling_small", 14, 0.8, (0.8, 1.7), 8)
undergrowth("fern", "fern_02", 45, 0.55, (0.8, 1.5), 6)

scene = {"$schema": "scene.schema.json", "name": "Interior",
         "description": "A dark living room in the woods: a glass front to a conifer forest with ferns and shrubs under a hazy sky, weathered boards over an open fire, a long black bench, polished black marble, grey sofas on a rug. Lit by the sky through the glass (most of the environment's directions end at the walls and the ceiling), the fire, a floor lamp and five downlights in a ceiling slot",
         "camera": {"position": [0.55, 1.55, 5.1], "lookAt": [-0.4, 1.05, -2.5], "fieldOfView": 68},
         "background": {"sky": {"latitude": 50, "day": 200, "time": 12.5, "turbidity": 8, "brightness": 22, "ground": lin(0.2, 0.25, 0.16)},
                        "portals": portals},
         "lights": lights, "objects": objects}
json.dump(scene, open(sys.argv[1], "w", encoding="utf-8", newline="\n"), indent=2)
print(len(objects), "objects", len(lights), "lights")
