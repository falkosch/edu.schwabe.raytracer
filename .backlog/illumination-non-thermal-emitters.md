# Non-thermal emitter SPDs

## Sequencing

- **Type:** extension
- **Level:** 2 (unpolarized spectral)
- **Depends on:** Level 2 unpolarized spectral pipeline (shipped — `LightInfo` already dispatches over `EmitterKind`)
- **Blocks:** nothing

## Motivation

`EmitterKind` currently covers thermal emitters (`Blackbody`, `D65`, `IlluminantA`) plus the
generic `RGB` Smits fallback. Thermal emitters can only produce chromaticities on the
Planckian locus — they cannot represent saturated green, magenta, cyan, or purple light.
Real-world non-thermal sources cover those gaps:

- **Gas discharge** (sodium ~589nm orange, mercury 405/436/546/578nm violet-green mix,
  neon multiple red-orange lines) — line spectra
- **LEDs** — narrow-band gaussian emission around a peak wavelength (e.g. green LED ≈ 530nm);
  white ones a blue peak plus a broad phosphor band, or three narrow bands
- **Lasers** — single-wavelength monochromatic emission
- **Fluorescent** — broad phosphor SPD with characteristic peaks
- **Filtered illuminants** — broad source × absorption spectrum (D65 through a colored gel);
  spot lights have this already (`SpotLightGeometry::gel`), the other lights don't

Today the only ways to get a saturated green or magenta light are `EmitterKind::RGB`, which is
art-directed (a tint without spectral meaning), and a spot's gel. Adding physical non-thermal SPDs unlocks
spectrally-correct rendering of LEDs, sodium-vapor street lights, neon signs, laser pointers,
and stage lighting.

## Scope

Add new `EmitterKind` values and the corresponding SPD evaluators in
`sources/raytracing/include/raytracing/shading/spectral/`:

1. **`NarrowBand`** — gaussian SPD `exp(-((λ - peakλ)/σ)²)` parametrized by peak wavelength
   and bandwidth σ. Covers LEDs and (with very small σ) lasers. Single dispatch case.

2. **`LineSpectrum`** — sum of up to N delta-like gaussians at fixed wavelengths with
   per-line intensity weights. Covers sodium (one strong line), mercury (3-4 lines), neon
   (many lines, may need to cap N or split into multiple light entries). Data tables for
   common gas discharges (Hg, Na, Ne) compiled in.

3. **`Fluorescent`** — tabulated SPD for common phosphor mixes (CIE F2 cool-white,
   F7 daylight, F11 narrow-band tri-phosphor). Same lookup pattern as `D65`/`IlluminantA`.
   White LEDs the same way: the CIE's LED illuminants (CIE 015:2018, LED-B1 to B5 and the others).

4. **Filtered emission** — extend `LightInfo` so any spectral emitter can carry an optional
   RGB tint that is Smits-upsampled and multiplied in. Cheaper than a new `EmitterKind`;
   composes orthogonally. Example: filtered D65 = D65 × Smits(RGB tint). Shipped for spot lights
   (`SpotLightGeometry::gel`, `SpectralContext` multiplies the light's spectrum by the gel's
   reflectance spectrum): what is left is to move the gel to `LightInfo`, for every light.

5. **Lines between the wavelengths.** A sub-sample's context has 8 wavelengths 50 nm apart
   (`spectral::DELTA_LAMBDA`). Over a preview's 8 pixel contexts or a full render's 9 sub-samples
   they lie about 6 nm apart, in an undenoised image with one sub-sample 50 nm. A line of 1 nm falls
   between them in most pixels: noise, or no light at all. Three places to settle:
   - the light's spectrum: widen each line to the spacing of the samples (the mean of the SPD over
     the stratum, which keeps the line's energy and moves its colour little), or pick the hero
     wavelengths by the lights' spectra
   - the irradiance records: a hit of another context takes them by linear interpolation between
     their wavelengths (`spectral::shiftWavelengths`), which smears a line over 50 nm. Records store
     the irradiance spectrum, so a scene with line spectra needs records of its own context only, or
     another representation
   - the brightness: the factories normalize by 8 wavelengths 50 nm apart (`photopicLuminance` in
     `LightInfo.cpp`), where a line may weigh 0: integrate in fine steps, as
     `scenemodel::color_conversion` does

6. **The glowing objects' spectrum.** An area light's emitter object shows `emitterRadiance`, the
   light's colour in linear sRGB, upsampled as any RGB light: a metamer of a blackbody, hardly
   noticeable, but the wrong spectrum for lines (in a coloured mirror or through coloured glass)
   and clipped where the lamp's colour lies outside sRGB (sodium, lasers). It should take the
   light's own spectrum from the `SpectralContext`.

7. **Scene model, files and explorer** — a `ColorSpace` per kind (as `Blackbody`, `D65` and
   `IlluminantA` are: spectral, of luminance 1, so that a light takes the spectrum and everything
   else its colour), their values (peak and bandwidth, the lamp by name), `scene.schema.json`, the
   colour editor's list and swatch, the conversions between the spaces. A test scene of lamps
   (or more pools in the Lighting scene) over colour patches: the same patches under different
   lamps of one colour show the metamerism, which RGB lights can't.

`LightInfo` factory functions:

```cpp
static LightInfo led(Float peakWavelengthNm, Float bandwidthNm, Float brightness);
static LightInfo laser(Float wavelengthNm, Float brightness);
static LightInfo sodiumVapor(Float brightness);
static LightInfo mercuryVapor(Float brightness);
static LightInfo neonTube(Float brightness);
static LightInfo fluorescent(FluorescentKind kind, Float brightness);
```

All photopic-luminance-normalized like the existing factories: `brightness=X` produces
spectrum Y = X regardless of color.

## Tests

- LED at 530nm + bandwidth 20nm → spectrumToXYZ → xyzToDisplayRGB ≈ saturated green
- Sodium at 589nm with σ → 0 → near-monochromatic orange (matches the sodium-lamp
  acceptance criterion from the original unpolarized-spectral implementation)
- Mercury 4-line → green-tinged cool white, characteristic mercury chromaticity
- Photopic normalization: two emitters at different peak wavelengths but same `brightness`
  produce the same XYZ Y component
- A line spectrum's colour and brightness in the mean over the pixel contexts, also where the
  irradiance records light the surface, against the integral in fine steps
- A glowing object shows its light's spectrum, not its RGB colour

## Out of scope

- Light source geometry. The emitter kind is independent of it: every light (point, sphere, box,
  directional, spot, disc, tube, photometric: `DONE/illumination-light-types.md`) takes its
  spectrum from `sampleEmitter`, so the new kinds work with all of them. Neon letters need mesh
  lights (`illumination-emissive-surfaces.md`).
- Time-varying SPDs (flicker, lightning, candle).
- Wavelength-dependent angular emission patterns.

## Key files

- `sources/raytracing/include/raytracing/shading/spectral/line_spectrum.h` (new)
- `sources/raytracing/include/raytracing/shading/spectral/narrow_band.h` (new)
- `sources/raytracing/include/raytracing/shading/spectral/fluorescent.h` (new)
- `sources/raytracing/include/raytracing/shading/LightInfo.h` — new `EmitterKind` values,
  optional tint field, new factory functions
- `sources/raytracing/src/raytracing/shading/LightInfo.cpp` — factory implementations
- `sources/raytracing/src/raytracing/shading/EmitterSPD.cpp` — `sampleEmitter` dispatch
  extended with new cases
- `sources/raytracing/src/raytracing/shading/SpectralContext.cpp` — the lights' spectra per
  context, the gel
- `sources/scenemodel/include/scenemodel/ColorSpace.h`, `color_conversion.h`,
  `sources/scenemodel/src/scenemodel/light_compilation.cpp`, `scene_json.cpp`,
  `sources/raytracerui/src/SceneExplorer.cpp`, `data/scenes/scene.schema.json`
- `tests/raytracing.native-test/src/raytracing/shading/spectral/` — corresponding tests

## Related backlog items

- `DONE/illumination-light-types.md`: the light types and the spots' gels
- `illumination-emissive-surfaces.md`: mesh lights (neon letters)
- `DONE/rendering-preview-spectral-bias.md`: the pixel contexts' wavelengths
