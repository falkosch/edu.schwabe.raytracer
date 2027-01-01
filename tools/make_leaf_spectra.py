"""Writes what single leaves reflect and let through (data/spectra/leaf-*-reflectance.csv, leaf-*-transmittance.csv,
leaf-*-body.csv).

A leaf's two sides differ by the wavelength: it reflects and transmits little where chlorophyll absorbs, about as much
of either in the green, and nearly all the light, half to each side, in the near infrared. The spectra come from the
PROSPECT-D model (Feret, J.-B., Gitelson, A.A., Noble, S.D., Jacquemoud, S., 2017, PROSPECT-D: Towards modeling leaf
optical properties through a complete lifecycle, Remote Sensing of Environment 193, 204-215,
https://doi.org/10.1016/j.rse.2017.03.004; the plate model of Jacquemoud, S., Baret, F., 1990, PROSPECT: A model of
leaf optical properties spectra, Remote Sensing of Environment 34, 75-91): a leaf as N plates of the refraction index
n, whose pigments, water and dry matter absorb by their specific absorption coefficients.

The coefficients aren't in this repository: the file data-raw/dataSpec_PRO.txt of the R package prospect, tag v1.7.0,
https://github.com/jbferet/prospect/tree/v1.7.0 (MIT License, Copyright (c) 2020-present Jean-Baptiste Feret; the
brown pigments' coefficients by Frederic Baret, EMMAH, INRA Avignon). The model below is written from the papers.

    python -I tools/make_leaf_spectra.py <dataSpec_PRO.txt>

Each file holds the value every 5 nm (the mean over 5 nm) from 400 nm, where the coefficients begin, to 1100 nm, where
silicon stops seeing. The leaves' contents are assumptions within what the papers measured (the ANGERS leaves: N 1.1 to
2.3, chlorophyll 1 to 107 ug/cm2); PROSPECT's plates are flat, so a needle's values are a plausible shape only.

The body files are the reflectance without what the leaf's first surface mirrors (the model's 1 - t40, about 0.04 at
every wavelength): the colour of a material whose sheen is that surface. Under a sheen the whole reflectance would count
it twice, and the leaf would pale.
"""
import math
import sys
from pathlib import Path

LAST = 1100
STEP = 5

# our file, its label, then: plates N, chlorophyll a+b, carotenoids, anthocyanins (ug/cm2), brown pigments (arbitrary
# units), water (cm), dry matter (g/cm2)
LEAVES = [
    ("leaf-broadleaf", "Broadleaf, fresh", (1.5, 45, 9, 0, 0, 0.012, 0.006)),
    ("leaf-light", "Broadleaf, young and light", (1.4, 22, 6, 0, 0, 0.010, 0.004)),
    ("leaf-needle", "Conifer needle", (2.5, 60, 12, 0, 0, 0.030, 0.025)),
    ("leaf-grass", "Grass blade", (1.6, 55, 11, 0, 0, 0.010, 0.005)),
    ("leaf-dry", "Dry brown leaf", (2.2, 1, 3, 0, 2.0, 0.001, 0.008)),
]


def interface_transmittance(degrees, n):
    """What of the light within a cone of the half angle passes a surface of the index n (Stern 1964, Allen 1973)."""
    sine2 = math.sin(math.radians(degrees)) ** 2
    n2 = n * n
    plus, minus = n2 + 1, n2 - 1
    a = (n + 1) ** 2 / 2
    k = -(minus ** 2) / 4
    b2 = sine2 - plus / 2
    b = math.sqrt(max(b2 * b2 + k, 0)) - b2
    ts = (k * k / (6 * b ** 3) + k / b - b / 2) - (k * k / (6 * a ** 3) + k / a - a / 2)
    tp = (-2 * n2 * (b - a) / plus ** 2
          - 2 * n2 * plus * math.log(b / a) / minus ** 2
          + n2 * (1 / b - 1 / a) / 2
          + 16 * n2 * n2 * (n2 * n2 + 1) * math.log((2 * plus * b - minus ** 2) / (2 * plus * a - minus ** 2)) / (plus ** 3 * minus ** 2)
          + 16 * n2 ** 3 * (1 / (2 * plus * b - minus ** 2) - 1 / (2 * plus * a - minus ** 2)) / plus ** 3)
    return (ts + tp) / (2 * sine2)


def exponential_integral(x):
    """E1(x) for x > 0: the series below 1, a continued fraction above."""
    if x < 1:
        total, term = -0.5772156649015329 - math.log(x), 1.0
        for i in range(1, 60):
            term *= -x / i
            total -= term / i
        return total
    fraction = 0.0
    for i in range(80, 0, -1):
        fraction = i / (1 + i / (x + fraction))
    return math.exp(-x) / (x + fraction)


def leaf(n, absorption, plates):
    """The reflectance and transmittance of N plates of the index n, each absorbing k = absorption."""
    k = max(absorption, 1e-9)
    tau = (1 - k) * math.exp(-k) + k * k * exponential_integral(k)
    # the first surface takes light within 40 degrees, the others diffuse light
    t40, tall = interface_transmittance(40, n), interface_transmittance(90, n)
    t21 = tall / (n * n)
    r21 = 1 - t21
    x = t40 / tall
    y = x * (tall - 1) + 1 - t40
    denominator = 1 - r21 * r21 * tau * tau
    ra = (1 - t40) + t40 * t21 * r21 * tau * tau / denominator
    ta = t40 * t21 * tau / denominator
    r90, t90 = (ra - y) / x, ta / x
    # Stokes' system for the plates below the first
    delta = math.sqrt(max((t90 * t90 - r90 * r90 - 1) ** 2 - 4 * r90 * r90, 0))
    beta = (1 + r90 * r90 - t90 * t90 - delta) / (2 * r90)
    va = (1 + r90 * r90 - t90 * t90 + delta) / (2 * r90)
    vb = math.sqrt(max(beta * (va - r90) / (va * (beta - r90)), 0))
    vbn = vb ** (plates - 1)
    s3 = va * vbn - 1 / (va * vbn) - r90 * (vbn - 1 / vbn)
    return ra + ta * t90 * (vbn - 1 / vbn) / s3, ta * (va - 1 / va) / s3, 1 - t40


def read_coefficients(path):
    rows = {}
    for line in Path(path).read_text().splitlines()[1:]:
        values = [float(v) for v in line.split()]
        if len(values) >= 8:
            rows[round(values[0])] = values[1:8]
    return rows


def spectra(rows, contents):
    plates, amounts = contents[0], contents[1:]
    reflected, transmitted, body = {}, {}, {}
    for wavelength, (n, *specific) in rows.items():
        absorption = sum(amount * each for amount, each in zip(amounts, specific)) / plates
        reflected[wavelength], transmitted[wavelength], surface = leaf(n, absorption, plates)
        body[wavelength] = reflected[wavelength] - surface
    return reflected, transmitted, body


def write(name, label, what, contents, values):
    first = min(values)
    lines = ["# %s, %s" % (label, what),
             "# %s by wavelength (nm) of a single leaf, computed: the PROSPECT-D model (Feret et al. 2017," % what.capitalize(),
             "# https://doi.org/10.1016/j.rse.2017.03.004) with the coefficients of the R package prospect v1.7.0",
             "# (https://github.com/jbferet/prospect, MIT License, Copyright (c) 2020-present Jean-Baptiste Feret),",
             "# N = %g, chlorophyll %g, carotenoids %g, anthocyanins %g ug/cm2, brown pigments %g, water %g cm," % contents[:6],
             "# dry matter %g g/cm2; every %d nm the mean over %d nm (tools/make_leaf_spectra.py)" % (contents[6], STEP, STEP)]
    for center in range(first, LAST + 1, STEP):
        window = [values[w] for w in range(center - STEP // 2, center + STEP // 2 + 1) if w in values]
        lines.append("%d,%.4f" % (center, sum(window) / len(window)))
    path = Path(__file__).resolve().parent.parent / "data" / "spectra" / ("%s.csv" % name)
    path.write_text("\n".join(lines) + "\n", newline="\n")


def main():
    rows = read_coefficients(sys.argv[1])
    for name, label, contents in LEAVES:
        reflected, transmitted, body = spectra(rows, contents)
        assert all(0 <= body[w] <= reflected[w] and 0 <= transmitted[w] for w in rows)
        assert all(reflected[w] + transmitted[w] < 1 for w in rows)
        write(name + "-body", label, "reflectance below the surface", contents, body)
        write(name + "-reflectance", label, "reflectance", contents, reflected)
        write(name + "-transmittance", label, "transmittance", contents, transmitted)
        print(name, *("%d: %.3f / %.3f" % (w, reflected[w], transmitted[w]) for w in (450, 550, 680, 800, 1000)))


if __name__ == "__main__":
    main()
