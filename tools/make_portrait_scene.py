"""Writes the Portrait scene (data/scenes/portrait.json): a dragon's head before a bright living room, through a lens.

The scene is in metres. A portrait lens (a 35 mm film's frame behind about 75 mm at f/2.8, seven blades) stands 0.7 m
from the head of a glazed dragon on a table, and is focused on it: the head and the neck fill the frame, the wings and
the body leave it and blur. The room behind it, 2 to 5 m away, is a blur of many things: a shelf full of books, vases
and figures with a string of small lamps, an armchair, a side table, plants, pictures and a floor lamp.

    python tools/make_portrait_scene.py
"""

import json
import math
import random
from pathlib import Path

SCENES = Path(__file__).resolve().parent.parent / "data" / "scenes"

# the largest extents of the models of Poly Haven (tools/make_interior_models.py), metres
SIZES = {"modern_arm_chair_01": 1.0229, "side_table_01": 0.5507, "ceramic_vase_03": 0.4144, "brass_vase_02": 0.5286,
         "pachira_aquatica_01": 1.902, "potted_plant_02": 0.8412, "fern_02": 0.9897, "throw_pillows_01": 0.9401,
         "ottoman_01": 0.8846}

# the dragon (dragon2.off: its wings along z, its head at the low end of x, looking along -x)
DRAGON_EXTENT = 0.95
DRAGON_HEAD = (0.09 - 0.413, 0.37 - 0.025, 0.0)
DRAGON_SIZE = 0.6
DRAGON_TURN = 41.0
TABLE_TOP = 0.75
HEAD = (-0.03, TABLE_TOP + DRAGON_HEAD[1] * DRAGON_SIZE / DRAGON_EXTENT, 0.0)

BACK = -4.2
LEFT, RIGHT = -3.4, 3.4
CEILING = 2.8

objects = []
lights = []
numbers = random.Random(7)


def lin(r, g, b):
    return {"linear-srgb": [round(r, 4), round(g, 4), round(b, 4)]}


def matte(colour):
    return {"type": "matte", "color": lin(*colour)}


def plastic(colour, roughness=0.25, specular=0.04):
    return {"type": "plastic", "color": lin(*colour), "specular": specular, "roughness": roughness}


def metal(colour, roughness=0.2):
    return {"type": "metal", "color": lin(*colour), "roughness": roughness}


def textured(texture, roughness=0.3, specular=0.04, tint=None):
    diffusion = {"texture": texture} if tint is None else {"product": [{"texture": texture}, lin(*tint)]}
    return {"type": "plastic", "color": lin(0.5, 0.5, 0.5), "specular": specular, "roughness": roughness,
            "channels": {"diffusion": diffusion}}


def box(name, low, high, material, **extra):
    centre = [round((a + b) / 2, 4) for a, b in zip(low, high)]
    half = [round(max((b - a) / 2, 1e-4), 4) for a, b in zip(low, high)]
    thing = {"name": name, "form": "box", "placement": {"scale": half, "translation": centre}, "material": material}
    thing.update(extra)
    objects.append(thing)
    return thing


def model(name, mesh, position, turn=0.0, scale=1.0, **extra):
    thing = {"name": name, "form": {"type": "mesh", "name": mesh + ".obj", "fit": round(SIZES[mesh] * scale, 4)},
             "placement": {"rotation": [0, turn, 0], "translation": [round(v, 4) for v in position],
                           "anchor": "bottom"},
             "material": matte((0.5, 0.5, 0.5))}
    thing.update(extra)
    objects.append(thing)
    return thing


def lathe(name, profile, scale, position, material, **extra):
    thing = {"name": name, "form": {"type": "lathe", "profile": profile},
             "placement": {"scale": scale, "translation": [round(v, 4) for v in position], "anchor": "bottom"},
             "material": material}
    thing.update(extra)
    objects.append(thing)
    return thing


def ball(name, radius, position, material):
    objects.append({"name": name, "form": "sphere",
                    "placement": {"scale": radius, "translation": [round(v, 4) for v in position],
                                  "anchor": "bottom"},
                    "material": material})


VASE = [[0, -1], [0.45, -1], [0.8, -0.45], [0.9, 0.05], [0.55, 0.6], [0.35, 0.8], [0.5, 1], [0.38, 1], [0.25, 0.8],
        [0, 0.78]]
BOTTLE = [[0, -1], [0.7, -1], [0.75, 0.1], [0.3, 0.45], [0.26, 1], [0.16, 1], [0.16, 0.5], [0, 0.45]]
BOWL = [[0, -1], [0.5, -1], [1, 0.9], [0.9, 1], [0.45, -0.7], [0, -0.7]]

BOOKS = [(0.45, 0.03, 0.02), (0.02, 0.09, 0.3), (0.6, 0.4, 0.05), (0.03, 0.2, 0.07), (0.65, 0.62, 0.5), (0.2, 0.02, 0.16),
         (0.7, 0.16, 0.02), (0.03, 0.03, 0.04), (0.05, 0.25, 0.3), (0.4, 0.13, 0.03)]
GLAZES = [(0.75, 0.2, 0.1), (0.1, 0.3, 0.6), (0.85, 0.7, 0.25), (0.8, 0.8, 0.78), (0.15, 0.45, 0.3)]


def room():
    box("floor", (LEFT, -0.2, BACK), (RIGHT, 0, 3.0), textured("wood_floor_dark", 0.15, 0.05, (2.6, 2.4, 2.1)),
        textureTransform={"scale": [3, 3]})
    box("ceiling", (LEFT, CEILING, BACK), (RIGHT, CEILING + 0.2, 3.0), matte((0.8, 0.8, 0.78)))
    box("back wall", (LEFT, 0, BACK - 0.2), (RIGHT, CEILING, BACK), matte((0.5, 0.47, 0.42)))
    box("left wall", (LEFT - 0.2, 0, BACK), (LEFT, CEILING, 3.0), matte((0.72, 0.69, 0.63)))
    box("right wall", (RIGHT, 0, BACK), (RIGHT + 0.2, CEILING, 3.0), matte((0.72, 0.69, 0.63)))
    box("front wall", (LEFT, 0, 3.0), (RIGHT, CEILING, 3.2), matte((0.72, 0.69, 0.63)))
    box("rug", (-1.8, 0, -3.5), (1.9, 0.012, -1.2), textured("rug_grey", 0.8, 0.02, (1.5, 1.2, 1.0)),
        textureTransform={"scale": [2, 2]})
    lights.append({"name": "window", "description": "Daylight from the left: a tall pane that glows into the room",
                   "type": "box", "position": [LEFT + 0.03, 1.55, -1.6], "size": [0.04, 2.0, 3.2], "faces": ["+x"],
                   "color": {"blackbody": 6500}, "brightness": 7})
    lights.append({"name": "ceiling light", "description": "A soft fill from above",
                   "type": "box", "position": [0.3, CEILING - 0.03, -1.2], "size": [1.6, 0.04, 1.6], "faces": ["-y"],
                   "color": {"blackbody": 4000}, "brightness": 1.5})


def shelf():
    """A shelf of five boards before the back wall, full of books, vases, bowls and figures."""
    left, right, depth = -1.55, 1.55, 0.32
    front = BACK + depth
    wood = textured("wood_planks", 0.4, 0.03, (1.7, 1.5, 1.3))
    boards = [0.12, 0.55, 0.98, 1.41, 1.84, 2.27]
    for index, height in enumerate(boards):
        box(f"shelf board {index + 1}", (left, height - 0.03, BACK), (right, height, front), wood)
    for index, x in enumerate((left, -0.52, 0.52, right)):
        box(f"shelf side {index + 1}", (x - 0.015, 0, BACK), (x + 0.015, boards[-1], front), wood)
    bays = [(left + 0.015, -0.535), (-0.505, 0.505), (0.535, right - 0.015)]
    count = 0
    for row, height in enumerate(boards[:-1]):
        for bay, (low, high) in enumerate(bays):
            x = low + 0.02
            # a few bays hold things in place of some of their books
            things = (row + bay) % 2 == 0
            limit = high - (0.42 if things else 0.03)
            while x < limit:
                width = numbers.uniform(0.022, 0.055)
                tall = numbers.uniform(0.2, 0.34)
                deep = numbers.uniform(0.17, 0.26)
                if x + width > limit:
                    break
                count += 1
                box(f"book {count}", (x, height, front - 0.03 - deep), (x + width, height + tall, front - 0.03),
                    plastic(BOOKS[numbers.randrange(len(BOOKS))], 0.45, 0.03))
                x += width + 0.002
            if things:
                at = high - 0.2
                kind = (row * 3 + bay) % 5
                glaze = plastic(GLAZES[(row + 2 * bay) % len(GLAZES)], 0.08, 0.06)
                if kind == 0:
                    lathe(f"vase {row + 1}.{bay + 1}", VASE, [0.075, 0.15, 0.075], (at, height, front - 0.15), glaze)
                elif kind == 1:
                    ball(f"brass ball {row + 1}.{bay + 1}", 0.09, (at, height, front - 0.15),
                         metal((0.9, 0.68, 0.3), 0.12))
                elif kind == 2:
                    lathe(f"bottle {row + 1}.{bay + 1}", BOTTLE, [0.06, 0.17, 0.06], (at - 0.06, height, front - 0.14),
                          {"type": "dielectric", "ior": 1.5, "roughness": 0,
                           "absorption": {"color": lin(0.25, 0.7, 0.4), "distance": 0.05}})
                    lathe(f"bowl {row + 1}.{bay + 1}", BOWL, [0.09, 0.05, 0.09], (at + 0.1, height, front - 0.15), glaze)
                elif kind == 3:
                    model(f"brass vase {row + 1}.{bay + 1}", "brass_vase_02", (at, height, front - 0.15), 30, 0.55)
                else:
                    model(f"ceramic vase {row + 1}.{bay + 1}", "ceramic_vase_03", (at, height, front - 0.15), 0, 0.75)
    # on top: a plant and two more things
    model("shelf plant", "potted_plant_02", (-1.0, boards[-1], front - 0.16), 160, 0.55)
    lathe("top vase", VASE, [0.1, 0.2, 0.1], (0.9, boards[-1], front - 0.16), plastic(GLAZES[0], 0.08, 0.06))
    # a string of small lamps along the boards' front edges, hanging a little between its hooks
    index = 0
    for row, height in enumerate(boards[2:5]):
        for step in range(4):
            index += 1
            x = left + 0.3 + (right - left - 0.6) * (step + (0.5 if row % 2 else 0.0)) / 4
            if x > right - 0.1:
                continue
            sag = 0.02 + 0.025 * math.sin(step * 2.1 + row)
            lights.append({"name": f"string lamp {index}", "type": "sphere",
                           "position": [round(x, 4), round(height - 0.03 - sag, 4), round(front + 0.015, 4)],
                           "radius": 0.012, "color": {"blackbody": 2500}, "brightness": 0.01})


def furniture():
    model("armchair", "modern_arm_chair_01", (-0.95, 0.012, -2.5), 25)
    model("pillow", "throw_pillows_01", (-0.95, 0.42, -2.45), 25, 0.45)
    model("side table", "side_table_01", (0.25, 0.012, -2.75), 90, 1.1)
    model("vase", "ceramic_vase_03", (0.25, 0.012 + 0.5483 * 1.1, -2.75))
    model("ottoman", "ottoman_01", (-0.2, 0.012, -1.75), 12, 0.8)
    lathe("plant pot", [[0, -1], [0.72, -1], [1, 1], [0.86, 1], [0.86, 0.75], [0, 0.75]], [0.24, 0.2, 0.24],
          (1.25, 0, -3.1), plastic((0.75, 0.35, 0.2), 0.3))
    model("plant", "pachira_aquatica_01", (1.25, 0.33, -3.1), 40, 0.9, description="A money tree beside the shelf")
    model("fern", "fern_02", (-1.95, 0, -3.5), 70, 0.8)
    # pictures beside the shelf
    for index, (x, y, w, h, texture) in enumerate([(-2.3, 1.55, 0.7, 0.5, "earth_ice_free"),
                                                   (2.2, 1.7, 0.55, 0.75, "marble"),
                                                   (2.25, 0.85, 0.45, 0.45, "env_spherical_forest")]):
        box(f"picture frame {index + 1}", (x - w / 2 - 0.03, y - h / 2 - 0.03, BACK), (x + w / 2 + 0.03, y + h / 2 + 0.03,
                                                                                    BACK + 0.025),
            plastic((0.03, 0.03, 0.03), 0.3))
        box(f"picture {index + 1}", (x - w / 2, y - h / 2, BACK + 0.025), (x + w / 2, y + h / 2, BACK + 0.03),
            textured(texture, 0.5, 0.02))
    # a floor lamp: a stand and a glowing shade
    box("lamp stand", (1.98, 0, -3.72), (2.02, 1.45, -3.68), plastic((0.03, 0.03, 0.03), 0.3))
    lights.append({"name": "floor lamp", "description": "A warm globe beside the shelf",
                   "type": "sphere", "position": [2.0, 1.6, -3.7], "radius": 0.15, "color": {"blackbody": 2700},
                   "brightness": 1.2})


def subject():
    turn = math.radians(DRAGON_TURN)
    scale = DRAGON_SIZE / DRAGON_EXTENT
    # where the head is once the dragon is turned, and so where the dragon stands for the head to be at HEAD
    offset = (DRAGON_HEAD[0] * scale * math.cos(turn), 0.0, -DRAGON_HEAD[0] * scale * math.sin(turn))
    box("table", (-0.7, TABLE_TOP - 0.04, -0.55), (0.9, TABLE_TOP, 0.6), textured("wood_planks", 0.25, 0.04, (1.4, 1.1, 0.8)))
    objects.append({"name": "dragon", "description": "Glazed, its head in focus; wings and body leave the frame",
                    "form": {"type": "mesh", "name": "dragon2", "fit": DRAGON_SIZE},
                    "placement": {"rotation": [0, DRAGON_TURN, 0],
                                  "translation": [round(HEAD[0] - offset[0], 4), TABLE_TOP,
                                                  round(HEAD[2] - offset[2], 4)],
                                  "anchor": "bottom"},
                    "material": plastic((0.03, 0.22, 0.2), 0.12, 0.06)})
    lights.append({"name": "key light", "description": "A small softbox from the upper right, for the glaze's highlights",
                   "type": "sphere", "position": [0.9, 1.7, 0.9], "radius": 0.2, "color": {"blackbody": 5000},
                   "brightness": 1.2})


def scene():
    room()
    shelf()
    furniture()
    subject()
    return {
        "$schema": "scene.schema.json",
        "name": "Portrait",
        "description": "A glazed dragon's head through a portrait lens at f/2.8, 0.7 m away and in focus; its wings and "
                       "body leave the frame. The bright room behind it, a shelf full of books and vases with a "
                       "string of lamps, an armchair, plants, pictures and a floor lamp, is a blur. In metres",
        "camera": {"position": [round(HEAD[0] - 0.1, 4), round(HEAD[1] + 0.03, 4), 0.69],
                   "lookAt": [round(v, 4) for v in HEAD], "fieldOfView": 24,
                   "lens": {"fNumber": 2.8, "blades": 7}},
        "background": {"color": {"linear-srgb": [0, 0, 0]}},
        "lights": lights,
        "objects": objects,
    }


if __name__ == "__main__":
    (SCENES / "portrait.json").write_text(json.dumps(scene(), indent=2) + "\n", encoding="utf-8", newline="\n")
