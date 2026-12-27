# Writes the facades of the Procedural scene's city (data/textures): 64 x 64 windows, city_windows.png what glows behind
# them at night, city_facade.png the wall around them (white, for the building's colour) and their dark glass. The left
# half are offices, lit floor by floor in long runs, the right half flats, lit one by one. Needs Pillow.
#
#   python tools/make_city_textures.py data/textures
import random
import sys

from PIL import Image, ImageDraw

WINDOWS = 64  # per side
SIZE = 16  # texels per window
OFFICE_LIGHTS = [(236, 240, 255), (255, 244, 226), (214, 230, 255), (255, 236, 205)]
FLAT_LIGHTS = [(255, 196, 120), (255, 178, 96), (255, 214, 156), (255, 226, 186), (255, 160, 84)]
TELEVISION = (120, 160, 255)


def scaled(color, brightness):
    return tuple(round(channel * brightness) for channel in color)


def draw_offices(numbers, lights, walls, y):
    """A floor is dark, or lit in runs of one colour."""
    column = 0
    busy = numbers.random() < 0.45
    color = numbers.choice(OFFICE_LIGHTS)
    while column < WINDOWS // 2:
        run = numbers.randint(2, 11)
        lit = numbers.random() < (0.6 if busy else 0.06)
        level = numbers.uniform(0.2, 1)
        for window in range(column, min(column + run, WINDOWS // 2)):
            x = window * SIZE
            pane = (x + 1, y + 3, x + SIZE - 2, y + SIZE - 3)
            walls.rectangle(pane, fill=(70, 78, 92))
            if lit:
                lights.rectangle(pane, fill=scaled(color, level * numbers.uniform(0.9, 1)))
        column += run


def draw_flats(numbers, lights, walls, y):
    """Each window by itself, some with half drawn curtains."""
    for window in range(WINDOWS // 2, WINDOWS):
        x = window * SIZE
        left, top, right, bottom = x + 4, y + 3, x + SIZE - 5, y + SIZE - 4
        walls.rectangle((left, top, right, bottom), fill=(64, 68, 78))
        if numbers.random() < 0.36:
            color = TELEVISION if numbers.random() < 0.08 else numbers.choice(FLAT_LIGHTS)
            level = numbers.uniform(0.35, 1)
            lights.rectangle((left, top, right, bottom), fill=scaled(color, level))
            if numbers.random() < 0.4:
                curtain = top + numbers.randint(2, 6)
                lights.rectangle((left, top, right, curtain), fill=scaled(color, level * 0.6))
        bar = (x + SIZE // 2, top, x + SIZE // 2, bottom)
        lights.line(bar, fill=0)
        walls.line(bar, fill=(190, 190, 190))


def main():
    numbers = random.Random(20)
    size = (WINDOWS * SIZE, WINDOWS * SIZE)
    glow = Image.new("RGB", size)
    wall = Image.new("RGB", size, (255, 255, 255))
    lights, walls = ImageDraw.Draw(glow), ImageDraw.Draw(wall)
    for floor in range(WINDOWS):
        draw_offices(numbers, lights, walls, floor * SIZE)
        draw_flats(numbers, lights, walls, floor * SIZE)
    for image, name in ((glow, "city_windows"), (wall, "city_facade")):
        palette = image.quantize(256, dither=Image.Dither.NONE)
        palette.save(f"{sys.argv[1]}/{name}.png", optimize=True)


main()
