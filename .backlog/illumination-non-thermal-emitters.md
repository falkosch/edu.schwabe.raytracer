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
the mean over its tent; so are the full renders' noise of lines, the thermal factories' brightness and the lines
between the wavelengths (tents over the strata, the previews' irradiance records per pixel context). What stays open
is below.

## Scope

1. **The denoiser and the pixel contexts' dither.** With tents a line lies in about four of a preview's eight pixel
   contexts (`DONE/illumination-non-thermal-emitters.md`): a lamp of one line lights about half the pixels, one in
   eight up to four times its mean. Undenoised, such a preview is exact within 1 to 2 % (a temporary build that kept
   the pixel contexts without the denoiser, the default clamp off: the Lamps scene's laser niche Y +1 % and xy 0.1737,
   0.7914 against a full render's 0.1731, 0.7924, sodium +2 %). The denoiser (`ATrousDenoiser`: SVGF's luminance
   weights, which don't keep the mean where neighbouring pixels differ this much, and grow stricter pass by pass as
   the variance shrinks) takes 6 to 7 % of their light and shifts their colour (the laser's x +0.0035 and y -0.005,
   mercury's y -0.004 against the undenoised preview), and narrow strips seen at grazing angles keep specks of the
   line's colours at the strata's wavelengths (the laser niche's right wall). Lamps of many lines (mercury, neon, the
   fluorescents) and bands lose about nothing. A wall lit by a line alone in `Raytracer_test` (16 x 16 and 48 x 48
   pixels, a directional and a sphere light, the denoised preview against 3 x 3 sub-samples) loses 0.2 to 0.5 %:
   the Lamps scene's niches (patches, corners, the falloff from the tube) show it, those test scenes don't.

   | Niche, Y      | Full render | Preview | Preview undenoised |
   |---------------|-------------|---------|--------------------|
   | Laser 532     | 0.7572      | 0.7190  | 0.7654             |
   | Sodium        | 0.9249      | 0.8748  | 0.9428             |
   | Mercury       | 0.8747      | 0.8765  | 0.8843             |
   | LED 530       | 0.7619      | 0.7736  | 0.7637             |

   (The clamp off, the niches without the tubes' edge rows.) The 50 nm boxes before had every context see the line,
   at its colour matching functions' value there: less dither, the laser 8 % dark by the boxes themselves.

## Tests

- A denoised preview keeps a line's brightness and colour over the pixel contexts' dither, in a scene where the
  denoiser loses them now (the walls of `Raytracer_test` don't)

## Out of scope

- Light source geometry. The emitter kind is independent of it: every light (point, sphere, box,
  directional, spot, disc, tube, photometric: `DONE/illumination-light-types.md`) takes its
  spectrum from `sampleEmitter`, so the new kinds work with all of them. Neon letters need mesh
  lights (`illumination-emissive-surfaces.md`).
- Time-varying SPDs (flicker, lightning, candle).
- Wavelength-dependent angular emission patterns.

## Key files

- `sources/raytracing/src/raytracing/ATrousDenoiser.cpp` — the luminance weights, the variance estimate
- `sources/raytracing/src/raytracing/Raytracer.cpp` — the pixel contexts (`pixelContext`, `createSpectralContexts`)

## Related backlog items

- `DONE/illumination-light-types.md`: the light types and the spots' gels
- `illumination-emissive-surfaces.md`: mesh lights (neon letters)
- `DONE/illumination-non-thermal-emitters.md`: the done parts
- `DONE/rendering-preview-spectral-bias.md`: the pixel contexts' wavelengths
