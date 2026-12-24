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

## Resolution

- **A file is refused**: `parseSpectrum` takes what the values are (`SpectrumQuantity`): a fraction, within 0 and 1
  (`data/spectra`), or a power, 0 or more (`data/emissions`; `loadSpectrumFile` by the directory). A value outside
  is an error as for a file that doesn't read, "line 2: 45.2 is above 1 (a reflectance or transmittance is a
  fraction, not in percent)", "line 1: -0.25 is below 0": the scene file doesn't open, the explorer's combo logs it.
- **Other tables are clamped where they are compiled**: values written into a scene file (the reader refuses those
  below 0; above 1 the schema and the explorer's curve allow them), summed bands and products of tables.
  `reflectanceSpectrum`, once per table and use, keeps them within 0 and 1 with a warning in the log (the least and
  the most value): the materials' reflectances, gels, a spot's reflector, the sky's ground, absorption colours and
  scattering tints all go through it. As light (`lightThrough`, `unitLightThrough`) a value below 0 counts as 0 and
  one above 1 stays, more light. `emissionOf` takes its table as it is: the readers refuse an emission below 0.
- **`SpecularFresnel` clamps F0** as its weight, for scenes built in code; the F82-tint edge takes the clamped one.
- Tests: `SpectrumFileTest::refusesValuesOutsideTheirQuantitysRange` (a file in percent, negative values, an
  emission above 1), `SpectrumCompilationTest::aReflectanceStaysWithinZeroAndOne` (the clamped table, no negative
  light), `SpecularFresnelTest::f0IsClampedToOne`. The uses share `reflectanceSpectrum`; a gel and an absorption
  colour have no test of their own. 1227 raytracing, 266 scenemodel and 63 UI tests pass in the release,
  high-precision and clang-release builds.
- Images and counters byte-identical against the build before: Cornell box, Lighting, Showcase, Materials (the
  measured metals' F0 tables), Lamps (the measured colour patches), previews.
- The time of the F0 clamp, in paired runs (both builds at once, one thread each on a P-core of its own, swapped
  every round, the CPU times' ratios, median and mean): Cornell box 1.016 and 1.012 over 6 rounds, then 1.002 and
  1.007 over 12, its full render 1.007 and 1.004 over 4; Showcase 0.997 and 1.000, Materials 1.000 and 0.998. Within
  the rounds' scatter of 2 to 4 %.

## Commits

- `20a43da4` fix: measured reflectances and transmittances within 0 and 1: a spectrum file with a value above 1 (percent) or below 0 doesn't read, the error naming the line and the value (SpectrumQuantity: data/spectra fractions, data/emissions powers of 0 or more); tables from elsewhere (values written into a scene, summed bands, products) are kept within 0 and 1 where they are compiled as a reflectance, with a warning (reflectanceSpectrum: materials, gels, reflectors, the sky's ground, absorption colours), and count as 0 below it as light; SpecularFresnel clamps F0 as its weight. A reflectance above 1 gave its paths light, which the cutoff never ends. Images and counters byte-identical, the time within the noise of paired runs
