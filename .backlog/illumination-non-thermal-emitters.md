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

The lamps, narrow bands and lines, the gel on every light, the glowing objects' spectrum, the scene model and the
Lamps scene are done (`DONE/illumination-non-thermal-emitters.md`): spectra kept as their integral, each wavelength
the mean over its sub-sample's band; so are the full renders' noise of lines (a line in three sub-samples) and the
thermal factories' brightness. What stays open is below.

## Scope

1. **Lines between the wavelengths.** A sub-sample's context has 8 wavelengths 50 nm apart
   (`spectral::DELTA_LAMBDA`). Over a preview's 8 pixel contexts or a full render's 9 sub-samples
   they lie about 6 nm apart, in an undenoised image with one sub-sample 50 nm. A line of 1 nm falls
   between them in most pixels: noise, or no light at all. Left to settle (the light's spectrum and the lamps'
   brightness are done):
   - the irradiance records: a hit of another context takes them by linear interpolation between
     their wavelengths (`spectral::shiftWavelengths`), which smears a line over 50 nm. Records store
     the irradiance spectrum, so a scene with line spectra needs records of its own context only, or
     another representation

     Full renders interpolate their own contexts' records (exact); previews take the other pixel contexts' records,
     shifted. Measured in the Lamps preview (`data/scenes/lamps.json`), records on against off, each niche's mean from
     a PFM:

     | Niche     | Records on (x, y) | Records off (x, y) |
     |-----------|-------------------|--------------------|
     | LED 530   | 0.2015, 0.7226    | 0.1936, 0.7399     |
     | Laser 532 | 0.1939, 0.7401    | 0.1875, 0.7562     |
     | Sodium    | 0.5508, 0.4476    | 0.5545, 0.4440     |

     The other niches agree within 0.003, luminance within 2 %.
   - the previews' lines: each wavelength stands for its sub-sample's band (`SpectralContext::bandwidth`), 50 nm in a
     preview, so a line lights every pixel, but at the colour matching functions of the wavelength, not of the line:
     the sodium D lines' x -0.017, a 532 nm laser 9 % darker (y 0.758 against 0.797). The pixel contexts' strata
     (6.25 nm) were exact on average but lit one pixel in 8, dots the denoiser kept. Full renders take 16.7 nm, a
     line in three of nine sub-samples (see their first round below).
     The bands nearest the range's ends reach them, 25 to 75 nm wide by the pixel's hero wavelength, and a line in one
     weighs 50 nm per that width: 1.10 on average at 380 and 780 nm.
   - the full renders' first round: its strata are the same in every pixel, so a full render sees a line at the
     wavelengths of the strata near it, not at its own. Over 9 sub-samples against the integral: a 532 nm laser's x
     +0.008 and y -0.007, the sodium D lines' x -0.006 and y +0.006 (each sub-sample's own stratum as its band: +0.006
     and -0.005); in the Lamps scene's full render, with the adaptive rounds' shifted strata, x +0.006 and -0.004.
     Strata shifted per pixel (as the previews' pixel contexts) would average it over neighbouring pixels, but take
     the records of other contexts, shifted (the first point).

   Sampling the strata by the lights' spectra (half even, half the lights' light, each lane weighed by its part of
   the band) is ruled out: one context's view of white light swung with its parts' widths (y 0.28 to 0.49), which
   stayed in the pixels whose sub-samples see different things, at edges (`DONE/illumination-non-thermal-emitters.md`).

## Tests

- A line spectrum's colour and brightness in the mean over the pixel contexts, also where the
  irradiance records light the surface, against the integral in fine steps (done for full renders:
  `Raytracer_test`'s `irradianceRecordsKeepALinesColour`; previews' pixel contexts open)

## Out of scope

- Light source geometry. The emitter kind is independent of it: every light (point, sphere, box,
  directional, spot, disc, tube, photometric: `DONE/illumination-light-types.md`) takes its
  spectrum from `sampleEmitter`, so the new kinds work with all of them. Neon letters need mesh
  lights (`illumination-emissive-surfaces.md`).
- Time-varying SPDs (flicker, lightning, candle).
- Wavelength-dependent angular emission patterns.

## Key files

- `sources/raytracing/src/raytracing/Raytracer.cpp` — the contexts' bandwidth (`createSpectralContexts`)
- `sources/raytracing/src/raytracing/IrradianceCache.cpp`, `spectral::shiftWavelengths` — the records of other
  contexts

## Related backlog items

- `DONE/illumination-light-types.md`: the light types and the spots' gels
- `illumination-emissive-surfaces.md`: mesh lights (neon letters)
- `DONE/illumination-non-thermal-emitters.md`: the done parts
- `DONE/rendering-preview-spectral-bias.md`: the pixel contexts' wavelengths
