"""Writes the Lens scene (data/scenes/lens.json): a gold bunny among fairy lights at night, through a lens.

The scene is in metres. The camera, 0.6 m from the bunny with a 35 mm film's frame behind an f/4 lens of six
blades, is focused on it: the lamps of the string that lie beside it are sharp and show the six rays that the
blades' edges bend their light into, and the lanterns 2 to 9 m behind it blur into hexagons.

    python tools/make_lens_scene.py
"""

import json
import random
from pathlib import Path

SCENES = Path(__file__).resolve().parent.parent / "data" / "scenes"

WARM = {"blackbody": 2700}
COLOURS = [WARM, WARM, WARM, {"srgb": "#ff3a28"}, {"srgb": "#34d058"}, {"srgb": "#3c78ff"}, {"srgb": "#ffb020"}]


def lamp(name, position, radius, colour, brightness):
    return {"name": name, "type": "sphere", "position": [round(v, 4) for v in position], "radius": radius,
            "color": colour, "brightness": round(brightness, 5)}


def scene():
    numbers = random.Random(11)
    lights = []
    # the string's lamps beside the bunny, in focus: 2 mm across
    for index, (x, z) in enumerate([(-0.105, 0.03), (-0.06, 0.075), (0.075, 0.06), (0.12, 0.0), (0.02, 0.1)]):
        lights.append(lamp(f"lamp {index + 1}", (x, 0.002, z), 0.001, WARM, 0.003))
    # and lanterns behind, 5 cm across and far out of focus: the farther, the brighter, so that their discs are alike
    for index in range(22):
        depth = 2.0 + 7.0 * (index + numbers.random()) / 22
        # (within the view: a vertical field of 30 degrees, a little more to the sides)
        half = 0.27 * (depth + 0.6)
        x = numbers.uniform(-1.0, 1.0) * half
        y = 0.02 + numbers.random() ** 1.5 * 1.6 * half
        colour = COLOURS[numbers.randrange(len(COLOURS))]
        lights.append(lamp(f"lantern {index + 1}", (x, y, -depth), 0.025, colour, 0.0015 * (depth + 0.6) ** 2))
    lights.append({"name": "moon", "description": "A dim cool light from above, so that the bunny has a shape",
                   "type": "sphere", "position": [-0.5, 0.9, 0.5], "radius": 0.15, "color": {"blackbody": 7500},
                   "brightness": 0.25})
    objects = [
        {"name": "table", "description": "Dark lacquer that mirrors the lamps",
         "form": "plane", "placement": {"rotation": [-90, 0, 0]},
         "material": {"type": "plastic", "color": {"linear-srgb": [0.03, 0.03, 0.035]}, "specular": 0.05,
                      "roughness": 0}},
        {"name": "bunny", "description": "Gold, in focus",
         "form": {"type": "mesh", "name": "bunny_high", "fit": 0.12},
         "placement": {"rotation": [0, 25, 0], "translation": [0, 0, 0], "anchor": "bottom"},
         "material": {"type": "metal", "color": {"linear-srgb": [1.0, 0.77, 0.34]}, "roughness": 0.25}},
        {"name": "chrome ball", "description": "Shows the lanterns small and sharp: each with its rays",
         "form": "sphere", "placement": {"scale": 0.018, "translation": [0.085, 0, 0.11], "anchor": "bottom"},
         "material": {"type": "metal", "color": {"linear-srgb": [0.95, 0.95, 0.95]}, "roughness": 0}},
    ]
    return {
        "$schema": "scene.schema.json",
        "name": "Lens",
        "description": "A gold bunny among fairy lights at night, through an f/4 lens of six blades focused on it: "
                       "the lamps beside it are sharp and have the six rays that the blades' edges bend their light "
                       "into, the lanterns behind it blur into hexagons. In metres",
        "camera": {"position": [0.02, 0.085, 0.6], "lookAt": [0, 0.055, 0], "fieldOfView": 30,
                   "lens": {"fNumber": 4, "blades": 6}},
        "background": {"color": {"linear-srgb": [0, 0, 0]}},
        "lights": lights,
        "objects": objects,
    }


if __name__ == "__main__":
    (SCENES / "lens.json").write_text(json.dumps(scene(), indent=2) + "\n", encoding="utf-8", newline="\n")
