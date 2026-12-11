# Real metal IOR n(λ)/k(λ) tables

## Sequencing

- **Type:** extension
- **Level:** 2 (unpolarized spectral)
- **Depends on:** Level 2 unpolarized spectral pipeline (shipped); the one specular BRDF, conductors by Schlick's F0
  (`DONE/rendering-physical-material-model.md`)
- **Blocks:** nothing

## Motivation

Metals are authored by a colour: the scene model's `MaterialType::Metal` takes it as the specular channel's F0
(`MaterialModel.cpp`, the explorer's "Reflectance (F0)"), upsampled per wavelength as a reflectance
(`reflectanceFromRGB`), and `SpecularFresnel` takes Schlick's reflectance of that F0, its multiple scattering
compensated by the `SpecularAlbedo` tables of Schlick's lobe (E_1, E_5). Gold and copper look warm because their
colour is picked so, not from measured data: a measured metal can't be chosen, and what Schlick's curve lacks is
missing (a metal's dip below Schlick's curve at 60 to 85 degrees and its colour shift towards grazing angles).

`spectral::metalIOR` (`metal_ior.cpp`) and `ComplexIOR` exist for that, but return wavelength-independent placeholders
(`getPlaceholderConstants`: Cu 0.27 / 3.60, Au 0.18 / 3, ...), and nothing calls them outside `metal_ior_test.cpp`.

The acceptance criterion from the original unpolarized-spectral implementation, *"Gold (Au) and copper (Cu) metals look
distinctly yellow and reddish-pink without any manual color tweaking — purely from the IOR tables"*, is unmet.

## Scope

### 1. Tables

Real wavelength-dependent n(λ)/k(λ) for the `Metal` enum (Cu, Au, Al, Fe, Ag), tabulated at 5 nm over 380–780 nm and
looked up by linear interpolation, as `cmf.cpp` and `illuminants.cpp` do (`floatArray`, `table_lookup.h`). Compiled
in, no runtime data files. `metalIOR` looks its wavelengths up (it ignores them now), `getPlaceholderConstants` goes.

**Data source:** Mitsuba's [`mitsuba-data/ior/`](https://github.com/mitsuba-renderer/mitsuba-data) (check its licence
and each file's source before taking them): files like `Au.eta.spd`, `Au.k.spd` with wavelength-value pairs from
published measurements:

- Cu/Au/Ag: Johnson & Christy 1972
- Al: Rakic 1998
- Fe: Johnson & Christy 1974 or similar

Measurements spaced in photon energy need resampling to the 5 nm grid.

### 2. The Fresnel reflectance of a conductor

To be decided, by the difference each makes in a render:

- **F0 from n and k, Schlick's curve:** F0 = ((n - 1)^2 + k^2) / ((n + 1)^2 + k^2) at each of the context's
  wavelengths, in place of the upsampled colour. The albedo tables and the compensation stay as they are; the dip
  near grazing angles stays missing. The least work.
- **Schlick's curve with an edge term (F82-tint):** F0 and the reflectance at about 82 degrees from the exact
  equations, per wavelength; the term mu (1 - mu)^6 that fits the second, whose lobe albedo is one more column of
  `SpecularAlbedo` (Kutz et al. 2021, "Novel aspects of the Adobe Standard Material"; OpenPBR's metals).
- **The exact equations** for the complex index n + ik (Rs and Rp, as `shading/fresnel_reflectance.h` has them for
  real indices): exact at every angle, but the compensation needs the albedo of that curve, which Schlick's tables
  don't give (a table over n and k, or the albedo of the fitted F0 as an approximation).

### 3. Scene model and explorer

- `MaterialType::Metal` takes either a colour (F0, as today, so that the scene files keep their meaning) or a measured
  metal by name (`"metal": "gold"`): `MaterialModel`, `scene.schema.json`, `scene_json.cpp`, the explorer's material
  rows (a list beside the colour).
- The material channels carry RGB (`MaterialShader` returns a `Float4`): a measured metal needs its spectrum (F0, or n
  and k) at the context's wavelengths at the hit. That is the question of `DONE/illumination-spectral-colours.md` (a
  spectral constant at the hit): answer both the same way.
- The swatch, the denoiser's albedo guide and the object index pass need an RGB colour of it: its F0 spectrum under D65.

## Tests

- `metalIOR` gives the tables' values at their wavelengths within 1 %, linear between them.
- `metalIOR(Cu, wavelengthsAt(580))` has lower n than at 450 (copper's characteristic dip in the green-yellow region).
- The normal-incidence reflectance of gold integrates to a yellow chromaticity (Y > 0.5, x > 0.4, y > 0.4 in xyY).
- The chosen Fresnel against the exact equations over the angles, and its compensation in a white furnace (as
  `RaytracerTest::roughWhiteConductorReflectsAllTheLightAroundIt`).

## Resolution

### 1. Tables

- **Source.** Mitsuba's `mitsuba-data` has no licence (no licence file in the repository), and its `ior` files are
  luxpop.com's data, without one either. refractiveindex.info's database is in the public domain (CC0 1.0) and names
  each measurement: copper, gold and silver by Johnson and Christy 1972, iron by Johnson and Christy 1974, aluminium by
  Rakic 1995 (the item's "Rakic 1998" is the Lorentz-Drude model fitted to such measurements, not a measurement).
  McPeak et al. 2015 (newer films, all but iron) would be the alternative.
- **Tables.** The measurements lie every 16 to 52 nm (aluminium's 30 to 56), spaced in photon energy; `metal_ior.cpp`
  has them resampled to every 5 nm from 380 to 780 nm, linear between the measurements (`floatArray`, n then k per
  metal). `metalIOR` looks 8 wavelengths up at once (`tableCoordinates`, `lookupTable`: linear between the steps,
  held beyond the ends); `getPlaceholderConstants` is gone. `metalReflectances(metal, cosine)` gives the exact
  reflectance at every step (`shading::conductorReflectance`, new: Born and Wolf's real form of the equations for n +
  ik, as pbrt's `FrConductor`, 8 wavelengths in lanes).

### 2. The Fresnel reflectance of a conductor: F82-tint

Decided by the error of each against the exact equations, at every 5 nm and every degree, over the tables (the mean
albedo is the hemispherical mean of the reflectance):

| Metal | Schlick's curve, worst  | F82-tint, worst | Mean albedo: exact, Schlick, F82 | Y at 75 degrees: alike |
|-------|-------------------------|-----------------|----------------------------------|------------------------|
| Cu    | +0.050 (520 nm, 81 deg) | -0.012          | 0.7515, 0.7573, 0.7528           | 0.719, 0.752, 0.725    |
| Au    | -0.029 (495 nm, 70 deg) | -0.022          | 0.7597, 0.7601, 0.7585           | 0.814, 0.820, 0.816    |
| Ag    | -0.007                  | +0.002          | 0.9893, 0.9902, 0.9897           | 0.983, 0.988, 0.984    |
| Al    | +0.187 (780 nm, 85 deg) | +0.048          | 0.9021, 0.9179, 0.9033           | 0.869, 0.934, 0.861    |
| Fe    | +0.183 (780 nm, 83 deg) | +0.019          | 0.5196, 0.5447, 0.5217           | 0.504, 0.624, 0.495    |

Schlick's curve of the measured F0 is good enough for copper, gold and silver, but misses aluminium's and iron's dip
(iron 24 % too bright at 75 degrees). The exact equations would need the albedo of their curve for the compensation,
a table over n and k. F82-tint is within 0.05 of them everywhere and its means within 0.002, for one more column of
`SpecularAlbedo` and a second spectrum per metal:

- `SpecularFresnel::opaque(weight, f0, f82)`: Schlick's curve less b mu (1 - mu)^6, b = (Schlick(F0, 1/7) - F82) / (1/7
  (6/7)^6), so that it meets the metal's exact reflectance at the cosine 1/7 (`EdgeCosine`, about 82 degrees).
  `angularTerms` gives both terms of 8 cosines (`AngularTerms`: Schlick's and the edge's), `reflectanceOf` the
  reflectance per wavelength from them; the highlights, glossy and mirror reflections take it alike. Lobes without an
  edge branch around it: the images without measured metals stay byte-identical.
- `SpecularAlbedo`: E_6, the albedo of mu_h (1 - mu_h)^6, in the Schlick table's fourth column (`schlickEdge` for 8
  cosines), and the mean of E_6 (1 - E_1) / E_1 (`averageEdge`): the compensated directional albedo is (F0 E_1 + (1 -
  F0) E_5 - b E_6) (1 + F0 (1 - E_1) / E_1), the average alike. F0 and F82 enter linearly, so the tents' means of their
  spectra are the means of the reflectance.

### 3. Scene model and explorer

- `MaterialModel::metal` (an optional `spectral::Metal`): a measured metal's specular channel is its F0 as a measured
  spectrum (`Color::ofSpectrum(metalReflectance(metal))`, `metal_spectra.h`: the exact reflectance every 5 nm, built
  once per metal). So the spectral constant at the hit is the colour spectra of `DONE/illumination-spectral-colours.md`
  (option 1), and the swatch, the denoiser's albedo and the pass index take its colour under D65 as every measured
  colour. The compiler adds the reflectance at the edge as another colour spectrum (`metalEdgeReflectance`,
  `ObjectShader::Material::edgeSpectrum`, `SurfaceShading::specularEdge` and `edged`), held and freed with the
  channels' (`holdSpectra`); an overridden specular channel takes Schlick's curve of the override (`measuredMetal`).
- Scene files: `"metal": "copper"` (`"gold"`, `"aluminium"`, `"iron"`, `"silver"`), in `scene.schema.json` too. The
  explorer's metal has a "Metal" row ("By its colour", Aluminium, Copper, Gold, Iron, Silver), the colour row hidden
  while a metal is picked. The Materials scene has a row of the five at roughness 0.15.

### Tests

- `conductor_reflectance_test`: reference values of the exact equations, k = 0 as the dielectric's.
- `metal_ior_test`: measurements between the tables' steps within 0.012 (the 5 nm steps cut the kinks of the
  measurements' linear interpolation; a relative 1 % isn't reachable for silver's n of 0.05), linear between the steps
  and held beyond; copper's n at 580 nm below 0.75 of that at 450; F0 and the grazing reflectance by the equations;
  gold's F0 under D65 at xyY 0.382, 0.389, 0.768, copper's reddish, silver's white; the edged lobe within 0.05 of the
  exact equations at every step and angle where Schlick's curve alone is off by more than 0.15, meeting them at the
  edge; its mean albedo the mean of its directional albedo, below Schlick's lobe's.
- `SpecularAlbedo_test` (E_6 at a mirror, `schlickEdge`, `averageEdge`), `SpecularFresnel_test` (an edged lobe's
  angular terms), `Raytracer_test`'s `roughMeasuredMetalReflectsItsAlbedoOfTheLightAroundIt`: a furnace, flat F0 0.9
  and F82 0.75 in a white sky, the render within 0.3 % of the edged lobe's directional albedo at roughness 0.3 and
  0.7 and 0, 60 and 80 degrees, where Schlick's lobe is 3 to 8 % brighter.
- scenemodel (the key read and written, an unknown metal rejected, the F0 channel, the compiler's spectra shared and
  freed) and the explorer (the picker).
- The gold criterion of x and y above 0.4 doesn't hold for the measurements: Johnson and Christy's gold under D65 is
  at xy 0.382, 0.389 (linear sRGB 1.04, 0.73, 0.37, about what renderers take as gold's F0). The test takes those
  values and asks for yellow as the distance from D65's white point (more than 0.05 in x and in y).

### Cost

The check renders are byte-identical, their counters the same. Paired CPU times of previews (pinned, one thread
each, 8 rounds): Cornell box 1.021 +- 0.023, Showcase 1.003 +- 0.021 against the state before, within the noise; the
Materials scene with the five measured metals 1.008 +- 0.014 against the same metals as their F0 in RGB. Full renders,
alternating, medians of 5: Showcase 0.987 (CPU 1.003), Cornell box 0.997 (CPU 1.019). Sampled profiles of full
renders: `SpecularFresnel` 4.6 % of Showcase's busy samples (4.5 before), 1.5 % of the Cornell box's (2.9), 6.1 % of
the Materials scene's (5.2; 6.4 with the measured metals): the same within the samples' noise. Lobes without an edge
pay a branch on it, and `angularTerms` two products per 8 cosines.

## Out of scope

- Adding new metals beyond the existing enum (Cu, Au, Al, Fe, Ag). Easy follow-up if needed.
- The polarized conductor Fresnel (`illumination-polarized-spectral-enabler.md`).

## Key files

- `sources/raytracing/src/raytracing/shading/spectral/metal_ior.cpp`, `metal_ior.h`, `complex_ior.h`, `metal.h`
- `sources/raytracing/include/raytracing/shading/brdf/SpecularFresnel.h`, `sources/shading/include/shading/`
  `fresnel_reflectance.h`, `SpecularAlbedo.h`
- `sources/scenemodel/include/scenemodel/MaterialModel.h`, `sources/scenemodel/src/scenemodel/MaterialModel.cpp`,
  `scene_json.cpp`, `data/scenes/scene.schema.json`, `sources/raytracerui/src/SceneExplorer.cpp`
- `tests/raytracing.native-test/src/raytracing/shading/spectral/metal_ior_test.cpp`

## Commits

- `0bbc5346` feat: measured metals: n and k tables of copper, gold, aluminium, iron and silver, their Fresnel reflectance by F82-tint (the exact equations' F0 and edge spectra, E_6 in the albedo tables), picked by name in scene files and the explorer
