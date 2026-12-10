# Spectra where a colour is picked

## Sequencing

- **Type:** extension
- **Level:** 2 (unpolarized spectral)
- **Depends on:** nothing
- **Blocks:** nothing; `illumination-metal-ior-data.md` and `DONE/illumination-non-thermal-emitters.md` bring
  measured data of their own kinds and could share the tables' format and loader (the lamps' are compiled in)

## Motivation

The renderer is spectral (8 hero wavelengths per path), but every colour of a scene is authored in three numbers. The
scene model's `Color` is picked in a colour space (sRGB, linear sRGB, XYZ, xyY, HSV, blackbody, D65, A) and compiled
to linear sRGB; the raytracer's material channels and lights carry RGB and upsample it per hit by Smits' basis spectra
(`SpectralContext::reflectanceFromRGB`, `fromRGB`, `absorptionLengthsFromRGB`, `meanFreePathsFromRGB`). A spectrum
that three numbers don't describe can't be entered: a measured reflectance (a pigment, a colour checker's patch), a
dye's or water's absorption, a filter's transmittance, a narrow band. Two colours that look the same under D65 and
differ under another light (metamers) are the same colour here.

Where the user picks a colour, a spectral scheme should be one of the choices.

## What there is to build on

- `scenemodel::Color` with its `ColorSpace` and the scene files' colour syntax (`{"srgb": [...]}`,
  `{"blackbody": 5500}`, ...); the scene explorer's `colorRows`
- Lights already keep a spectrum apart from RGB where they are thermal (`EmitterKind`, `EmitterSPD`), a spot's gel a
  reflectance spectrum
- `SpectralContext`: built once per subsample and frame, it could hold the spectra of the scene's constants at its
  wavelengths, as it holds the lights'
- Absorption as "a colour after a distance" and scattering as "a distance times a tint"
  (`DONE/rendering-subsurface-scattering.md`): with a spectral colour both are spectral without further work

## Options

1. **A tabulated spectrum as a colour kind:** `ColorSpace::Spectrum`, values by wavelength (`{"spectrum": {"380":
   0.05, "400": 0.07, ...}}` or a start, a step and values), linear between them, constant beyond the ends; and named
   files (`{"spectrum": "data/spectra/macbeth-13.csv"}`). The explorer shows the curve and a swatch of its colour
   under D65.
2. **Parametric spectra:** a Gaussian band (centre, width), a sum of them, a cut-on or cut-off edge, for filters and
   narrow emitters without a table.
3. **A better upsampling for RGB colours** (Jakob and Hanika 2019, sigmoid spectra; smooth and bounded for every
   sRGB colour) in place of Smits' seven basis spectra: no new input, but saturated colours get plausible spectra.
   Independent of 1 and 2.

## Design questions

- The channels carry RGB (`MaterialShader` returns a `Float4`, textures are RGB images). A spectral constant needs
  another way to the hit: a shader kind that gives the spectrum at the context's wavelengths (`ConstSpectrumShader`,
  sampled with the `SpectralContext`), or the constants' spectra precomputed in the context per material channel.
  Textures stay RGB; a product of a texture and a spectral constant (the overrides' factors) multiplies the upsampled
  texture by the spectrum
- What a spectrum means per use: a reflectance or transmittance within [0, 1], a light's power per wavelength (its
  brightness stays the light's own parameter: normalize the spectrum to luminance 1), absorption or scattering
  coefficients by wavelength as they are measured (per length, without a reference distance)
- The denoiser's albedo guide, the object index pass and the UI's swatches need the colour of a spectrum (its XYZ
  under D65, to linear sRGB, out-of-gamut values clipped for display only)
- The interpolation between a table's wavelengths and the 8 hero wavelengths a step of 50 nm apart: narrow bands
  alias unless the tables are integrated over the strata of a pixel's subsamples

## Related backlog items

- `illumination-metal-ior-data.md`: n and k by wavelength for metals, tables of the same kind
- `DONE/illumination-non-thermal-emitters.md`: emitters' spectra that aren't thermal (the CIE's lamp tables,
  `spectral::CumulativeSpectrum`)
- `illumination-dispersion-refraction.md`: an index of refraction by wavelength
- `DONE/rendering-subsurface-scattering.md`: absorption and scattering as a distance and a colour
