"""Writes measured spectra that go on beyond the visible, for the camera's sensors.

Reflectances (data/spectra/usgs-*.csv): Kokaly, R.F., Clark, R.N., Swayze, G.A., Livo, K.E., Hoefen, T.M., Pearson,
N.C., Wise, R.A., Benzel, W.M., Lowers, H.A., Driscoll, R.L., Klein, A.J., 2017, USGS Spectral Library Version 7: U.S.
Geological Survey Data Series 1035, https://doi.org/10.3133/ds1035 (public domain). Its ASCII files:
ASCIIdata_splib07a.zip of https://www.sciencebase.gov/catalog/item/586e8c88e4b0f5ce109fccae

Skin (data/spectra/nist-skin*.csv): Cooksey, C.C., Allen, D.W., Tsai, B.K., 2017, Reference Data Set of Human Skin
Reflectance, Journal of Research of NIST 122, 26, https://doi.org/10.6028/jres.122.026, the data
https://doi.org/10.18434/M38597 (a table of the forearms of 100 people from 250 to 2500 nm): the mean of all, and of
the ten people whose skin is the lightest and the darkest to the eye (their mean reflectance from 500 to 620 nm).

Water (data/spectra/water-1m.csv), the light that 1 m of it lets through: Segelstein, D.J., 1981, The complex
refractive index of water (master's thesis, University of Missouri-Kansas City), as the file
database/data/main/H2O/nk/Segelstein.yml of https://refractiveindex.info has it (CC0): exp(-4 pi k / wavelength).

The night's light (data/emissions/moonlight.csv, night-sky.csv):
- The Moon's: the sun's direct light at the ground by ASTM G173-03 (a clear day, the sun 42 degrees high; the spectra
  as NREL publishes them, from SMARTS 2.9.2: a CSV file of the wavelength and the extraterrestrial, global and direct
  irradiance) times the reflectance of the Moon's disc by the ROLO model, version 311g (Kieffer, H.H., Stone, T.C.,
  2005, The Spectral Irradiance of the Moon, Astronomical Journal 129, 2887-2901, table 4 and equation 10), 10 degrees
  from full Moon without libration, its bands' scatter smoothed by a parabola in the logarithm.
- The dark sky's (airglow, zodiacal light and stars): the mean brightness of the zenith at Paranal in the bands U, B, V,
  R and I (Patat, F., 2003, UBVRI night sky brightness during sunspot maximum at ESO-Paranal, Astronomy & Astrophysics
  400, 1183-1198, table 4) and J (16.5 mag per square arcsecond: Cuby, J.G., Lidman, C., Moutou, C., 2000, ISAAC: 18
  months of Paranal science operations, The Messenger 101), by the flux of magnitude 0 (Bessell, M.S., Castelli, F.,
  Plez, B., 1998, Astronomy & Astrophysics 333, 231-250, table A2), linear between the bands: the airglow's lines are
  part of their bands' means.

    python -I tools/make_measured_spectra.py <ASCIIdata_splib07a.zip> <ASTM G173-03 as CSV> <skin as text> <water.yml>

Each reflectance's file holds the reflectance every 5 nm (the mean over 5 nm) from where the instrument measured (the
field spectrometer's from 350 nm, the laboratory's from 300 nm) to 1100 nm, where silicon stops seeing.
"""
import csv
import math
import sys
import zipfile
from pathlib import Path

LAST = 1100
STEP = 5

# our file, its label in the explorer, a part of the library's file name that no other has
SPECTRA = [
    ("usgs-lawn-grass", "Lawn grass", "Lawn_Grass_GDS91_green"),
    ("usgs-dry-grass", "Dry golden grass", "Grass_Golden_Dry_GDS480"),
    ("usgs-maple-leaf", "Maple leaves", "Maple_Leaves_DW92-1"),
    ("usgs-spruce-needles", "Blue spruce needles", "Blue_Spruce_DW92-5"),
    ("usgs-pine-wood", "Pine, a new board", "Wood_Beam_GDS363_Nw_Pine"),
    ("usgs-weathered-cedar", "Cedar shake, weathered", "Cedar_Shake_GDS359_MedWeathr"),
    ("usgs-asphalt", "Asphalt, an old road", "Asphalt_GDS376"),
    ("usgs-concrete", "Concrete, a light grey road", "Concrete_GDS375"),
    ("usgs-red-brick", "Dark red brick", "Brick_GDS350"),
    ("usgs-white-cotton", "White cotton", "Cotton_Fabric_GDS437"),
    ("usgs-black-polyester", "Black polyester fleece", "Polyester_Pile_GDS434"),
    ("usgs-green-nylon", "Green nylon", "Nylon_Fabric_GDS432"),
    ("usgs-blue-nylon", "Blue nylon", "Nylon_Fabric_GDS433"),
    ("usgs-snow", "Melting snow", "Melting_snow_mSnw01a_ASD"),
    ("usgs-red-vinyl", "Red vinyl, a toy", "Plastic_Vinyl_GDS398"),
    ("usgs-blue-tarp", "Blue tarpaulin", "Plastic_Tarp_GDS340"),
    ("usgs-painted-aluminium", "Light grey paint on aluminium", "Painted_Aluminum_GDS333"),
]

# The ROLO model's coefficients: the wavelength, a0 to a3 (phase), d1 to d3 (nonlinear terms)
ROLO = [
    (350.0, -2.35754, -1.74298, 0.44523, -0.23315, 0.33875, 0.01612, -0.00996),
    (355.1, -2.34185, -1.72134, 0.40337, -0.21105, 0.35235, -0.03818, -0.00006),
    (412.3, -2.31964, -1.72184, 0.43600, -0.22675, 0.35558, -0.03247, 0.00080),
    (414.4, -2.35085, -1.72114, 0.37286, -0.19304, 0.37935, -0.09562, -0.00503),
    (465.8, -2.23351, -1.63180, 0.36193, -0.20381, 0.33024, -0.03131, 0.00970),
    (475.0, -2.13864, -1.68573, 0.37632, -0.19877, 0.36590, -0.08945, -0.00484),
    (544.0, -2.12504, -1.66736, 0.41697, -0.22026, 0.36814, -0.09815, 0.00222),
    (549.1, -1.88914, -1.65970, 0.38409, -0.20655, 0.37206, -0.10745, 0.00678),
    (553.8, -1.89410, -1.58096, 0.30477, -0.17908, 0.37141, -0.13514, 0.01428),
    (665.1, -1.92103, -1.58509, 0.28080, -0.16427, 0.39109, -0.17048, -0.00000),
    (693.1, -1.86896, -1.60151, 0.36924, -0.20567, 0.37155, -0.13989, 0.00347),
    (703.6, -1.85258, -1.57522, 0.33712, -0.19415, 0.36888, -0.14828, 0.01248),
    (745.3, -1.80271, -1.47181, 0.14377, -0.11589, 0.39126, -0.16957, 0.01754),
    (763.7, -1.74561, -1.59357, 0.36351, -0.20326, 0.36908, -0.16182, 0.00412),
    (774.8, -1.76779, -1.58482, 0.35009, -0.19569, 0.39200, -0.18837, 0.00958),
    (865.3, -1.73011, -1.60345, 0.37974, -0.20625, 0.39354, -0.19360, 0.03053),
    (872.6, -1.75981, -1.61156, 0.36115, -0.19576, 0.40714, -0.21499, 0.00830),
    (882.0, -1.76245, -1.45395, 0.13780, -0.11254, 0.41900, -0.19963, 0.00978),
    (928.4, -1.66473, -1.49892, 0.07956, -0.07546, 0.47936, -0.29463, 0.00568),
    (939.3, -1.59323, -1.61875, 0.14630, -0.09216, 0.57275, -0.38204, 0.01146),
    (942.1, -1.53594, -1.71358, 0.50599, -0.25178, 0.48160, -0.29486, 0.02940),
    (1059.5, -1.33802, -1.55214, 0.31479, -0.18178, 0.49040, -0.30970, 0.04706),
    (1243.2, -1.34567, -1.46208, 0.15784, -0.11712, 0.53831, -0.38432, 0.04902),
]
ROLO_P = (4.06054, 12.8802, -30.5858, 16.7498)

# The dark sky per band: the effective wavelength (nm), magnitudes per square arcsecond, magnitude 0's flux (1e-11 erg /
# (s cm^2 A))
SKY = [
    (366, 22.28, 417.5), (438, 22.64, 632.0), (545, 21.61, 363.1), (641, 20.87, 217.7), (798, 19.71, 112.6),
    (1220, 16.5, 31.47),
]


def moon_reflectance():
    """The reflectance of the Moon's disc by the wavelength: a function."""
    degrees = 10.0
    g = math.radians(degrees)
    p1, p2, p3, p4 = ROLO_P
    rows = []
    for wavelength, a0, a1, a2, a3, d1, d2, d3 in ROLO:
        logarithm = a0 + a1 * g + a2 * g**2 + a3 * g**3
        logarithm += d1 * math.exp(-degrees / p1) + d2 * math.exp(-degrees / p2) + d3 * math.cos((degrees - p3) / p4)
        rows.append((wavelength / 1000.0, logarithm))
    # least squares: the normal equations of a parabola
    sums = [sum(x**power for x, _ in rows) for power in range(5)]
    system = [[sums[i + j] for j in range(3)] + [sum(y * x**i for x, y in rows)] for i in range(3)]
    for i in range(3):
        for k in range(3):
            if k != i:
                factor = system[k][i] / system[i][i]
                system[k] = [a - factor * b for a, b in zip(system[k], system[i])]
    c = [system[i][3] / system[i][i] for i in range(3)]
    return lambda nm: math.exp(c[0] + c[1] * nm / 1000.0 + c[2] * (nm / 1000.0) ** 2)


def between(points, nm):
    """Linear between the points, held beyond them."""
    if nm <= points[0][0]:
        return points[0][1]
    for (left, a), (right, b) in zip(points, points[1:]):
        if nm <= right:
            return a + (b - a) * (nm - left) / (right - left)
    return points[-1][1]


def write_emission(file, lines, values):
    most = max(value for _, value in values)
    folder = Path(__file__).resolve().parent.parent / "data" / "emissions"
    lines = [f"# {line}" for line in lines] + [f"{nm},{value / most:.4f}" for nm, value in values]
    (folder / f"{file}.csv").write_text("\n".join(lines) + "\n", encoding="ascii", newline="\n")
    print(file, f"{values[0][0]}-{values[-1][0]} nm")


def write_spectrum(file, lines, values):
    folder = Path(__file__).resolve().parent.parent / "data" / "spectra"
    lines = [f"# {line}" for line in lines]
    lines += [f"{nm},{min(max(value, 0.0), 1.0):.4f}" for nm, value in values]
    (folder / f"{file}.csv").write_text("\n".join(lines) + "\n", encoding="ascii", newline="\n")
    print(file, f"{values[0][0]}-{values[-1][0]} nm")


def skin(file):
    rows = list(csv.reader(Path(file).read_text(encoding="latin-1").splitlines()))
    head = next(index for index, row in enumerate(rows) if row and row[0].startswith("Wavelength"))
    columns = [index for index, cell in enumerate(rows[head]) if cell.strip() == "Average"]
    table = [row for row in rows[head + 1 :] if row and row[0].strip()]
    people = [[(float(row[0]), float(row[column])) for row in table] for column in columns]
    if len(people) != 100:
        raise SystemExit(f"{file}: {len(people)} people")

    def lightness(person):
        seen = [value for nm, value in person if 500.0 <= nm <= 620.0]
        return sum(seen) / len(seen)

    people.sort(key=lightness)
    for name, label, whose, group in [
        ("nist-skin", "Skin, the mean of 100 people", "the mean of all", people),
        ("nist-skin-light", "Skin, light", "the mean of the ten lightest between 500 and 620 nm", people[-10:]),
        ("nist-skin-dark", "Skin, dark", "the mean of the ten darkest between 500 and 620 nm", people[:10]),
    ]:
        write_spectrum(name, [
            label,
            "Reflectance by wavelength (nm), measured: the forearms of 100 people, Reference Data Set of Human Skin",
            "Reflectance (Cooksey, Allen and Tsai 2017, Journal of Research of NIST 122, 26, the data",
            f"https://doi.org/10.18434/M38597), {whose},",
            f"every {STEP} nm (tools/make_measured_spectra.py)",
        ], [(nm, sum(between(person, nm) for person in group) / len(group)) for nm in range(300, LAST + 1, STEP)])


def water(file):
    # micrometres, n, k
    points = []
    for line in Path(file).read_text(encoding="utf-8").splitlines():
        cells = line.split()
        try:
            points.append((1000.0 * float(cells[0]), float(cells[2])))
        except (IndexError, ValueError):
            continue
    write_spectrum("water-1m", [
        "Water, through 1 m",
        "Transmittance of 1 m of pure water by wavelength (nm), from its complex refractive index (Segelstein 1981, The",
        "complex refractive index of water, by https://refractiveindex.info, CC0): exp(-4 pi k / wavelength), every",
        f"{STEP} nm (tools/make_measured_spectra.py)",
    ], [(nm, math.exp(-4.0 * math.pi * between(points, nm) / (nm * 1e-9))) for nm in range(300, LAST + 1, STEP)])


def night(sun_file):
    direct = []
    for line in Path(sun_file).read_text(encoding="utf-8-sig").splitlines():
        cells = line.split(",")
        try:
            direct.append((float(cells[0]), float(cells[3])))
        except (IndexError, ValueError):
            continue
    reflectance = moon_reflectance()
    offsets = (-2, -1, 0, 1, 2)
    moon = [
        (nm, sum(between(direct, nm + offset) for offset in offsets) / len(offsets) * reflectance(nm))
        for nm in range(300, LAST + 1, STEP)
    ]
    write_emission("moonlight", [
        "Moonlight",
        "The Moon's light at the ground by wavelength (nm), 10 degrees from full Moon and 42 degrees high, its highest",
        "value 1: the sun's direct light of ASTM G173-03 times the reflectance of the Moon's disc by the ROLO model",
        "(Kieffer and Stone 2005, The Spectral Irradiance of the Moon, Astronomical Journal 129), every 5 nm the mean",
        "over 5 nm (tools/make_measured_spectra.py)",
    ], moon)
    sky = [(nm, flux * 10.0 ** (-0.4 * magnitude)) for nm, magnitude, flux in SKY]
    write_emission("night-sky", [
        "Night sky without the Moon",
        "The dark sky's light (airglow, zodiacal light, stars) by wavelength (nm), its highest value 1: the zenith's",
        "mean brightness at Paranal in the bands U, B, V, R and I (Patat 2003, Astronomy & Astrophysics 400, table 4)",
        "and J (Cuby et al. 2000, The Messenger 101), linear between the bands' middles",
        "(tools/make_measured_spectra.py)",
    ], [(nm, between(sky, nm)) for nm in range(300, LAST + 1, 10)])


def main():
    archive = zipfile.ZipFile(sys.argv[1])
    names = [name for name in archive.namelist() if name.endswith(".txt") and "errorbars" not in name]

    def read(part):
        found = [name for name in names if part in name]
        if len(found) != 1:
            raise SystemExit(f"{part}: {len(found)} files")
        lines = archive.read(found[0]).decode("latin-1").splitlines()
        return found[0].rsplit("/", 1)[-1], [float(line) for line in lines[1:]]

    # micrometres
    wavelengths = {"ASD": read("Wavelengths_ASD")[1], "BECK": read("Wavelengths_BECK")[1]}
    folder = Path(__file__).resolve().parent.parent / "data" / "spectra"
    for file, label, part in SPECTRA:
        source, reflectances = read(part)
        kind = "ASD" if "_ASD" in source else "BECK"
        # deleted channels are large negative numbers
        points = [(1000.0 * w, r) for w, r in zip(wavelengths[kind], reflectances, strict=True) if r > -1.0]
        # the field spectrometer's files repeat their first value below 350 nm
        first = max(350 if kind == "ASD" else 300, STEP * int(-(-points[0][0] // STEP)))

        def at(nm):
            for (left, a), (right, b) in zip(points, points[1:]):
                if left <= nm <= right:
                    return a + (b - a) * (nm - left) / (right - left)
            raise SystemExit(f"{source}: nothing at {nm} nm")

        lines = [
            f"# {label}",
            f"# Reflectance by wavelength (nm), measured: USGS Spectral Library Version 7 (Kokaly et al. 2017, U.S.",
            f"# Geological Survey Data Series 1035, https://doi.org/10.3133/ds1035, public domain), the file",
            f"# {source},",
            f"# every {STEP} nm the mean over {STEP} nm (tools/make_measured_spectra.py)",
        ]
        for nm in range(first, LAST + 1, STEP):
            around = [nm + offset for offset in (-2, -1, 0, 1, 2) if nm + offset >= points[0][0]]
            mean = sum(at(place) for place in around) / len(around)
            lines.append(f"{nm},{min(max(mean, 0.0), 1.0):.4f}")
        (folder / f"{file}.csv").write_text("\n".join(lines) + "\n", encoding="ascii", newline="\n")
        print(file, source, f"{first}-{LAST} nm")
    night(sys.argv[2])
    skin(sys.argv[3])
    water(sys.argv[4])


if __name__ == "__main__":
    main()
