# Writes the Thin Films scene (data/scenes/thin-films.json): a cloud of soap bubbles that swirls up over five ponds
# with oil on them, on open ground under a clear sky. The bubbles' places, sizes and films come from the seed below;
# their skins drain to their bottoms by data/textures/soap_film.png (make_dispersion_models.py).
#
#   python tools/make_thin_films_scene.py data/scenes/thin-films.json
import json, math, random, sys

random.seed(7)
GROUND = 0.5  # the level ground's height above the landscape's sea
def rounded(values): return [round(v, 4) for v in values]
def lin(r, g, b): return {"linear-srgb": [r, g, b]}
objects = []

# The ponds: hollows in the ground (clearings with an outline of their own), each with a slab of dark water in it that
# reaches under the ground around it, so that the ground's own edge is the shore.
def outline(x, z, rx, rz, seed, corners=14):
    r = random.Random(seed)
    wobble = [r.uniform(0.78, 1.18) for _ in range(corners)]
    turn = r.uniform(0, math.tau)
    return [rounded([x + rx * wobble[i] * math.cos(turn + math.tau * i / corners),
                     z + rz * wobble[i] * math.sin(turn + math.tau * i / corners)]) for i in range(corners)]

# name, x, z, half sizes, the film's index and thickness in nm, its pattern, ripples' wind, what it shows
PONDS = [
    ("thin sheen", -1.6, 3.1, 0.75, 0.45, 1.47, 450, {"size": 0.9, "octaves": 2, "seed": 3}, 0,
     "Oil that has spread thin, up to 450 nm: the first order of colours in wide patches"),
    ("petrol", -1.7, 0.9, 0.7, 0.45, 1.4, 750, {"size": 0.5, "octaves": 3, "seed": 11}, 0,
     "Petrol (1.40) up to 750 nm: swirls of two orders"),
    ("thick oil", 0.6, 2.3, 0.8, 0.48, 1.5, 1200, {"size": 1.3, "octaves": 1, "seed": 5}, 0,
     "Heavy oil (1.50) up to 1200 nm: narrow bands around its thick parts, paler pinks and greens"),
    ("streaks", 2.5, 1.4, 0.7, 0.42, 1.47, 650, {"size": [0.15, 1, 1.6], "octaves": 2, "seed": 8}, 0,
     "Oil that a wind has drawn out into streaks, up to 650 nm"),
    ("rippled", 0.5, 0.0, 0.8, 0.4, 1.47, 600, {"size": 0.7, "octaves": 2, "seed": 21}, 1.2,
     "A film up to 600 nm on water that a breath of wind ripples: the colours go with the angle too"),
]
clearings = [{"shape": "disc", "position": [0, 1], "radius": 7, "blend": 16, "height": GROUND}]
for name, x, z, rx, rz, ior, thickness, noise, wind, description in PONDS:
    clearings.append({"shape": "outline", "points": outline(x, z, rx, rz, len(name) * 13),
                      "blend": 0.3, "height": GROUND - 0.1})
    material = {"type": "dielectric", "roughness": 0, "ior": 1.33,
                "absorption": {"color": lin(0.02, 0.02, 0.02), "distance": 0.004},
                "film": {"ior": ior, "thickness": thickness}, "channels": {"film": {"solidNoise": noise}}}
    if wind: material["channels"]["bump"] = {"waves": {"wind": wind, "direction": 250, "fetch": 2}}
    objects.append({"name": name + " pond", "description": description, "form": "cylinder",
                    "placement": {"scale": rounded([rx * 1.18 + 0.25, 0.1, rz * 1.18 + 0.25]), "translation": rounded([x, GROUND - 0.135, z])},
                    "material": material})

ground = {
    "name": "ground", "description": "Another seed gives other hills; the ponds are clearings of it",
    "form": {"type": "landscape", "seed": 12, "size": [64, 64], "height": 10, "featureSize": 24, "ridges": 0.5,
             "erosion": 1.5, "steepest": 38, "resolution": 640, "clearings": clearings},
    "material": {"type": "matte", "color": lin(0.12, 0.1, 0.07), "bumpHeight": 0.025, "channels": {
        "diffusion": {"layers": [
            {"channel": lin(0.075, 0.06, 0.045)},
            {"channel": lin(0.075, 0.13, 0.035), "slope": [0, 24], "slopeBlend": 10, "cover": 0.8, "patchSize": 1.8,
             "patchSoftness": 0.5, "seed": 3},
            {"channel": lin(0.11, 0.15, 0.05), "slope": [0, 18], "slopeBlend": 8, "cover": 0.35, "patchSize": 0.7,
             "patchSoftness": 0.8, "seed": 9},
            {"channel": lin(0.045, 0.038, 0.03), "height": [None, GROUND - 0.015], "heightBlend": 0.04},
            {"channel": lin(0.028, 0.027, 0.027), "slope": [26, 180], "slopeBlend": 10}]},
        "bump": {"solidNoise": {"size": 0.22, "octaves": 5, "seed": 2}}}}}

# The bubbles' way: from low in front at the left away from the camera, then round to the right (clockwise seen from
# above) and back towards the camera, rising all the way and widening.
def way(t):
    if t < 0.2:
        x, z = -1.9, 2.4 - 3.0 * t / 0.2
    else:
        angle = math.radians(180 - 235 * (t - 0.2) / 0.8)
        x, z = 1.9 * math.cos(angle), -0.6 - 2.8 * math.sin(angle)
    return x, GROUND + 0.3 + 3.5 * t ** 1.1, z

def film(radius):
    kind = random.random()
    ior = random.choice([1.33, 1.33, 1.33, 1.36, 1.4])
    drained = {"texture": "soap_film.png", "linear": True}
    swirls = {"solidNoise": {"size": round(radius * random.uniform(0.5, 1.4), 3), "octaves": random.choice([2, 3, 4]),
                             "detail": 0.4, "seed": random.randrange(1, 10000)}}
    if kind < 0.18:  # just blown: an even skin
        thickness, channel, what = random.uniform(250, 1100), None, "an even skin"
    elif kind < 0.5:  # drained: thin at the top
        thickness, channel, what = random.uniform(350, 1500), drained, "drained to its bottom"
    elif kind < 0.85:  # drained, and the air stirs it
        thickness, channel, what = random.uniform(500, 1800), {"product": [drained, swirls]}, "drained and stirred"
    else:  # stirred alone
        thickness, channel, what = random.uniform(300, 900), swirls, "stirred"
    material = {"type": "dielectric", "roughness": 0, "ior": 1, "film": {"ior": ior, "thickness": round(thickness)}}
    if channel: material["channels"] = {"film": channel}
    return material, f"{what}, up to {round(thickness)} nm of {'soap water' if ior == 1.33 else 'a mixture of ' + str(ior)}"

bubbles = []
attempts = 0
while len(bubbles) < 170 and attempts < 20000:
    attempts += 1
    t = random.random() ** 0.85
    spread = 0.14 + 0.28 * t
    x, y, z = (c + random.gauss(0, spread) * f for c, f in zip(way(t), (1, 0.7, 1)))
    radius = min(0.45, max(0.03, random.lognormvariate(math.log(0.1 + 0.03 * t), 0.7)))
    if y - radius < GROUND + 0.08 or z > 4.6: continue
    if any(math.dist((x, y, z), b[:3]) < radius + b[3] + 0.015 for b in bubbles): continue
    bubbles.append((x, y, z, radius))
bubbles.sort(key=lambda b: b[1])
for index, (x, y, z, radius) in enumerate(bubbles):
    material, description = film(radius)
    objects.append({"name": f"bubble {index + 1}", "description": description[0].upper() + description[1:],
                    "form": "sphere", "placement": {"scale": round(radius, 4), "translation": rounded([x, y, z])},
                    "material": material})

scene = {
    "$schema": "scene.schema.json", "name": "Thin Films",
    "description": "Colours by interference, against the light of a low sun. A cloud of soap bubbles swirls up from the "
                   "left, away from the camera, round to the right and back towards it: spheres of air in films of "
                   "soap water of every size, even, drained to their bottoms (black at the top where the skin is "
                   "thinner than a quarter wave) or stirred, from a few hundred to 1800 nm. Below them five ponds of "
                   "dark water with oil on it: a thin sheen, petrol, heavy oil in narrow bands, streaks, and one "
                   "that a breeze ripples. Bubbles and ponds mirror the sky, the sun and the hills",
    "camera": {"position": [0.2, 3.2, 7.4], "lookAt": [0.2, 1.7, 0], "fieldOfView": 62},
    "background": {"sky": {"latitude": 47, "day": 200, "time": 17.5, "north": 50, "turbidity": 2.5,
                           "ground": lin(0.1, 0.11, 0.06)}},
    "lights": [], "objects": [ground] + objects}
json.dump(scene, open(sys.argv[1], "w", encoding="utf-8", newline="\n"), indent=2)
print(len(bubbles), "bubbles")
