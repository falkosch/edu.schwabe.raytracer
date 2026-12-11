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
between the wavelengths (tents over the strata, the previews' irradiance records per pixel context), and the
denoiser's loss of light on the previews' dither of lines (its first pass compares the pixels without the contexts'
dither). What stays open is below.

## Scope

1. **The denoiser and the pixel contexts' dither.** With tents a line lies in about four of a preview's eight pixel
   contexts (`DONE/illumination-non-thermal-emitters.md`): a lamp of one line lights about half the pixels, one in
   eight up to four times its mean. Undenoised, such a preview is exact within 1 to 2 % (a temporary build that kept
   the pixel contexts without the denoiser, the default clamp off: the Lamps scene's laser niche Y +1 % and xy 0.1737,
   0.7914 against a full render's 0.1731, 0.7924, sodium +2 %). The denoiser (`ATrousDenoiser`) shifts their colour
   (the laser's x +0.0035 and y -0.005 against the undenoised preview), and narrow strips seen at grazing angles keep
   specks of the line's colours at the strata's wavelengths (the laser niche's right wall). The Lamps scene's numbers
   here were measured with its former patches, the ColorChecker's sRGB values; they are the CIE's test colour samples
   now (`DONE/illumination-spectral-colours.md`), so niches measured anew differ by the patches too.

   Since the denoiser keeps the dither's light (`DONE/illumination-non-thermal-emitters.md`), the laser niche is
   0.1769, 0.7872 against the undenoised 0.1737, 0.7914 (0.1772, 0.7866 before), and without luminance weights at all
   0.1869, 0.7755; mercury's and neon's colour are back to the undenoised preview's. A uniformly lit panel keeps its
   colour in the denoiser (`Raytracer_test`'s `aDenoisedPreviewKeepsALinesLight`: the preview 0.1738, 0.7914, 4 x 4
   sub-samples 0.1714, 0.7948, the line 0.1708, 0.7956): the filter's mixing within the niche moves it, not the
   weights of the dither. The specks are where the 7 x 7 pixels of a surface hold one or two of each context; the
   whole image's noise between two seeds rose from 1.011 to 1.043 there.

## Tests

- A denoised preview keeps a line's colour over the pixel contexts' dither in a scene of patches and corners, as the
  laser niche (its brightness: `Raytracer_test`'s `aDenoisedPreviewKeepsALinesLight`)

## Out of scope

- Light source geometry. The emitter kind is independent of it: every light (point, sphere, box,
  directional, spot, disc, tube, photometric: `DONE/illumination-light-types.md`) takes its
  spectrum from `sampleEmitter`, so the new kinds work with all of them. Neon letters need mesh
  lights (`illumination-emissive-surfaces.md`).
- Time-varying SPDs (flicker, lightning, candle).
- Wavelength-dependent angular emission patterns.

## Key files

- `sources/raytracing/src/raytracing/ATrousDenoiser.cpp` — the luminance weights, the variance estimate, the
  contexts' guide (`contextGuide`)
- `sources/raytracing/src/raytracing/Raytracer.cpp` — the pixel contexts (`createSpectralContexts`, `lineContexts`)
- `sources/raytracing/src/raytracing/pixel_context.cpp` — `pixelContext`

## Related backlog items

- `DONE/illumination-light-types.md`: the light types and the spots' gels
- `illumination-emissive-surfaces.md`: mesh lights (neon letters)
- `DONE/illumination-non-thermal-emitters.md`: the done parts
- `DONE/rendering-preview-spectral-bias.md`: the pixel contexts' wavelengths
