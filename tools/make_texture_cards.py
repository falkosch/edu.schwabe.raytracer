# Writes the models of the Textures and Scattering scenes that only an OBJ file can describe: a leaf as a card, cut out by
# its opacity image (data/meshes/leaf_card.obj) and uncut (leaf_card_uncut.obj), both with the potted plant's images
# (Poly Haven, CC0), and a slab with a normal map (relief_slab.obj, data/textures/relief_nor.png). Needs Pillow.
#
#   python tools/make_texture_cards.py data
import math, sys
from PIL import Image, ImageDraw, ImageFilter
DATA = sys.argv[1]
def write(name, text): open(f"{DATA}/meshes/{name}", "w", newline="\n").write(text)

# --- the leaf: the potted plant's largest, upright, its base at the bottom's middle, 1 high, curling back a little
U0, U1, V0, V1 = 0.022, 0.449, 0.38, 0.997                      # where its image lies, v up
def right(t): return 1 if t < 0.3 else 0.92                     # the image's next leaf begins beside its upper part
ROWS, COLUMNS = 16, 10
def leaf(name, material):
    width = (U1 - U0) / (V1 - V0)
    lines = ["# " + ("The leaf card" if material == "leaf" else "The same card without its cutout") + ". Written by tools/make_texture_cards.py", "", "mtllib leaf_card.mtl", ""]
    points = [(c / COLUMNS * right(r / ROWS), r / ROWS) for r in range(ROWS + 1) for c in range(COLUMNS + 1)]
    for s, t in points:
        x = (s - 0.5) * width
        z = -0.28 * (t - 0.35) ** 2 + 0.55 * x * x - 0.05 * math.exp(-(x / 0.03) ** 2)
        lines.append(f"v {x:.5f} {t:.5f} {z:.5f}")
    lines += [f"vt {U0 + s * (U1 - U0):.5f} {V0 + t * (V1 - V0):.5f}" for s, t in points]
    lines += [f"usemtl {material}", "s 1"]
    for r in range(ROWS):
        for c in range(COLUMNS):
            a = r * (COLUMNS + 1) + c + 1; quad = (a, a + 1, a + COLUMNS + 2, a + COLUMNS + 1)
            lines.append("f " + " ".join(f"{i}/{i}" for i in quad))
    write(name, "\n".join(lines) + "\n")
leaf("leaf_card.obj", "leaf"); leaf("leaf_card_uncut.obj", "leaf_uncut")
SURFACE = "Kd 0.8 0.8 0.8\nKs 0.5 0.5 0.5\nNi 1.5\nPr 0.394\nPm 0\nmap_Kd potted_plant_02_leaves_diff_1k.jpg\n"
write("leaf_card.mtl", "# The images of potted_plant_02 of Poly Haven (polyhaven.com/a/potted_plant_02), CC0. Written by tools/make_texture_cards.py\n\n"
      "newmtl leaf\n" + SURFACE + "map_d potted_plant_02_leaves_alpha_1k.png\nnorm potted_plant_02_leaves_nor_gl_1k.jpg\n\nnewmtl leaf_uncut\n" + SURFACE + "norm potted_plant_02_leaves_nor_gl_1k.jpg\n")

# --- the slab: from -1 to 1 in x and y, 0.1 thick, its front with the relief's normal map
corners = [(-1, -1), (1, -1), (1, 1), (-1, 1)]
lines = ["# A slab whose front has a normal map. Written by tools/make_texture_cards.py", "", "mtllib relief_slab.mtl", ""]
lines += [f"v {x} {y} {z}" for z in (0.05, -0.05) for x, y in corners] + ["vt 0 0", "vt 1 0", "vt 1 1", "vt 0 1"]
lines += ["usemtl relief", "f 1/1 2/2 3/3 4/4", "usemtl plain", "f 6 5 8 7", "f 2 6 7 3", "f 5 1 4 8", "f 4 3 7 8", "f 5 6 2 1"]
write("relief_slab.obj", "\n".join(lines) + "\n")
CLAY = "Kd 0.56 0.27 0.15\nKs 0.5 0.5 0.5\nNi 1.5\nPr 0.35\nPm 0\n"
write("relief_slab.mtl", "# Written by tools/make_texture_cards.py\n\nnewmtl relief\n" + CLAY + "norm relief_nor.png\n\nnewmtl plain\n" + CLAY)

# --- the relief: a rosette in a frame, as heights, then their slopes as normals (x right, y up, z out)
SIZE, SAMPLES = 512, 2; N = SIZE * SAMPLES
height = Image.new("L", (N, N), 60); draw = ImageDraw.Draw(height)
def at(x, y): return ((x + 1) / 2 * N, (1 - y) / 2 * N)
def circle(r, value, x=0, y=0): draw.ellipse([at(x - r, y + r), at(x + r, y - r)], fill=value)
draw.rectangle([at(-0.94, 0.94), at(0.94, -0.94)], fill=190); draw.rectangle([at(-0.84, 0.84), at(0.84, -0.84)], fill=60)
circle(0.78, 190); circle(0.71, 60)
for ring, count, inner, outer, wide, value in ((0, 12, 0.3, 0.68, 0.085, 130), (1, 8, 0.12, 0.5, 0.1, 210)):
    for i in range(count):
        a = 2 * math.pi * (i + 0.5 * ring) / count; ux, uy = math.cos(a), math.sin(a); outline = []
        for t in [k / 24 for k in range(25)]: outline.append((inner + (outer - inner) * t, wide * math.sin(math.pi * t ** 1.3)))
        outline += [(r, -w) for r, w in reversed(outline)]
        draw.polygon([at(r * ux - w * uy, r * uy + w * ux) for r, w in outline], fill=value)
circle(0.15, 235); circle(0.08, 120)
for sx in (-1, 1):
    for sy in (-1, 1): circle(0.09, 200, sx * 0.7, sy * 0.7)
height = height.filter(ImageFilter.GaussianBlur(N / 130)).resize((SIZE, SIZE), Image.Resampling.BOX)
h = height.load(); normals = Image.new("RGB", (SIZE, SIZE)); n = normals.load(); STRENGTH = 0.045
for y in range(SIZE):
    for x in range(SIZE):
        dx = (h[min(x + 1, SIZE - 1), y] - h[max(x - 1, 0), y]) * STRENGTH
        dy = (h[x, max(y - 1, 0)] - h[x, min(y + 1, SIZE - 1)]) * STRENGTH
        l = math.sqrt(dx * dx + dy * dy + 1); n[x, y] = tuple(round((c / l * 0.5 + 0.5) * 255) for c in (-dx, -dy, 1))
normals.save(f"{DATA}/textures/relief_nor.png", optimize=True)
