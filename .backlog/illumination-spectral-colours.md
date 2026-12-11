# Spectra where a colour is picked

## Sequencing

- **Type:** extension
- **Level:** 2 (unpolarized spectral)
- **Depends on:** nothing
- **Blocks:** nothing; `DONE/illumination-metal-ior-data.md` and `DONE/illumination-non-thermal-emitters.md` bring
  measured data of their own kinds and could share the tables' format and loader (the lamps' are compiled in)

## Motivation

The renderer is spectral (8 hero wavelengths per path), but every colour of a scene is authored in three numbers. The
scene model's `Color` is picked in a colour space (sRGB, linear sRGB, XYZ, xyY, HSV, blackbody, D65, A) and compiled
to linear sRGB; the raytracer's material channels and lights carry RGB and upsample it per hit by sigmoid spectra
(`SpectralContext::reflectanceFromRGB`, `fromRGB`, `absorptionLengthsFromRGB`, `meanFreePathsFromRGB`). A spectrum
that three numbers don't describe can't be entered: a measured reflectance (a pigment, a colour checker's patch), a
dye's or water's absorption, a filter's transmittance, a narrow band. Two colours that look the same under D65 and
differ under another light (metamers) are the same colour here.

Where the user picks a colour, a spectral scheme should be one of the choices.

Option 1, a tabulated spectrum as a colour kind, is done (`DONE/illumination-spectral-colours.md`): tables by
wavelength from `data/spectra` (the CIE's test colour samples) or written into the scene, for materials' reflectances,
emittances, lights and gels, their curves edited in the explorer; so are measured absorption colours and scattering
tints, the background's colour, the ambient light, the sky's ground and a spot's reflector, and a light's measured
emission (`data/emissions`). Option 2, parametric spectra, is done too, and option 3, Jakob and Hanika's sigmoid
spectra in place of Smits' basis. The open points below stay.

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

1. Done: a tabulated spectrum as a colour kind (`DONE/illumination-spectral-colours.md`).
2. Done: parametric spectra (`DONE/illumination-spectral-colours.md`).
3. Done: a better upsampling for RGB colours, Jakob and Hanika's sigmoid spectra
   (`DONE/illumination-spectral-colours.md`).

## Open points of option 1

- **Lamps and narrow bands as colours of what isn't a light:** an emissive material's, the ambient light's and the
  background's colour picked as a lamp or a narrow band takes its RGB (measured spectra take theirs since option 1);
  only lights emit a lamp's or a band's spectrum (`LightInfo::banded`).

## Open points of option 3

- **Sample budgets that read a spectrum's largest value:** `spectralMax` over the context's 8 wavelengths decides the
  glossy and diffuse rays, the subsurface samples and the cutoffs of dim rays and lights. A near grey's sigmoid
  spectrum rises at the ends of the visible range, where the colour matching functions don't hold it down, so the
  budgets spend rays on light the eye barely sees: the Showcase traces 3 to 13 % more rays than with Smits' spectra
  and takes 6 % more CPU time, at the same image (`DONE/illumination-spectral-colours.md`, option 3's cost). A budget
  that weighs the wavelengths by what they add to the pixel (the spectrum times the context's luminance weights, or
  its colour's luminance) would spend them where they show; it changes every scene's samples, so it needs the noise
  measured against the time.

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

- `DONE/illumination-metal-ior-data.md`: n and k by wavelength for metals, tables of the same kind
- `DONE/illumination-non-thermal-emitters.md`: emitters' spectra that aren't thermal (the CIE's lamp tables,
  `spectral::CumulativeSpectrum`)
- `illumination-dispersion-refraction.md`: an index of refraction by wavelength
- `DONE/rendering-subsurface-scattering.md`: absorption and scattering as a distance and a colour
