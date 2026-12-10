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
  and k) at the context's wavelengths at the hit. That is the question of `illumination-spectral-colours.md` (a
  spectral constant at the hit): answer both the same way.
- The swatch, the denoiser's albedo guide and the object index pass need an RGB colour of it: its F0 spectrum under D65.

## Tests

- `metalIOR` gives the tables' values at their wavelengths within 1 %, linear between them.
- `metalIOR(Cu, wavelengthsAt(580))` has lower n than at 450 (copper's characteristic dip in the green-yellow region).
- The normal-incidence reflectance of gold integrates to a yellow chromaticity (Y > 0.5, x > 0.4, y > 0.4 in xyY).
- The chosen Fresnel against the exact equations over the angles, and its compensation in a white furnace (as
  `RaytracerTest::roughWhiteConductorReflectsAllTheLightAroundIt`).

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
