# Measured reflectances and transmittances within 0 and 1

## Motivation

A measured spectrum (`data/spectra/<name>.csv`, `scenemodel::parseSpectrum`) is taken as it is: the reader refuses
what is no finite number, but not a value below 0 or above 1, and `reflectanceSpectrum` (`spectrum_compilation.cpp`)
hands the table to `CumulativeSpectrum::measured` unchanged. As a material's channel alone it is the channel
(`ObjectShader::channelReflectance`: `spectralContext.colorSpectrum(index)`), without the clamp that RGB colours get
(`reflectanceFromRGB`). Found by the code review of 2026-12-22 (`code-review.md`, F2), by reading, not run:

- `brdf::SpecularFresnel` clamps its weight (the reflectance channel) to `[0, 1]` but takes F0 (the specular channel)
  as it is: a table above 1 (a file in percent, 0 to 100, as many measurements come) reflects more light than
  arrives. `sources/raytracing/CLAUDE.md` names what follows: "nothing may give a path more light than it brings (a
  reflectance above 1: then paths aren't cut either)"; the visibility cutoff doesn't end such paths, so they run to
  the trace depth with up to `glossySamples` rays per level, as the negative refraction index of the dispersion item
  did (a render that never finished).
- The same table as a diffusion, a translucency, a gel's transmittance or an absorption colour (the light left
  after a distance: above 1 its absorption lengths are negative, and light grows along the way).
- The measured metals' tables (`metalReflectances`, exact Fresnel equations) and the CIE test colours in the
  repository lie within 0 and 1: nothing renders wrong today.

## Scope

- Decide what a table outside the range is: refused when the file is read for a reflectance or transmittance (an
  error as for a file that doesn't read, naming the line and the value, and saying that percent isn't taken), or
  clamped with a note. Refusing tells the user what is wrong; a clamped percent table is white everywhere.
  Emissions (`data/emissions`) have no upper bound, only none below 0.
- Bound it where the table is compiled (`reflectanceSpectrum`, `lightThrough`: once per material), not per hit.
- Whether `SpecularFresnel` clamps F0 as it clamps its weight, for scenes built in code (`addColorSpectrum` by
  hand): two instructions per hit, to be shown byte-identical and free by the three check renders.
- Tests: a file in percent, a negative value, each use (reflectance, gel, absorption colour, emission).

## Key files

- `sources/scenemodel/src/scenemodel/spectrum_file.cpp`, `spectrum_compilation.cpp`, `SceneCompiler.cpp`
  (`colorSpectrumIndex`, `SpectrumUse`)
- `sources/raytracing/src/raytracing/shading/ObjectShader.cpp` (`channelReflectance`, `channelAbsorption`)
- `sources/raytracing/src/raytracing/shading/brdf/SpecularFresnel.cpp` (the constructor)
- `sources/raytracerui/src/SceneExplorer.cpp` (where a spectrum's file is picked)
