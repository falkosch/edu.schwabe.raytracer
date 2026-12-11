# Spectral pipeline documentation polish

## Sequencing

- **Type:** documentation
- **Level:** 2 (unpolarized spectral)
- **Depends on:** none (purely additive doc/comment edits)
- **Blocks:** nothing

## Motivation

Two acceptance items from the original unpolarized-spectral implementation are documentation notes that never got
written:

1. **`superSamplingFactor` variance hint.** Superseded: the note was to tell users to raise the super-sampling by one
   step over "the equivalent RGB scene", and there is no RGB pipeline any more. How the hero wavelengths are stratified
   (over one wavelength step, across the sub-samples, and across neighbouring pixels in previews, `pixelContext`) and
   why is documented in `sources/raytracing/CLAUDE.md` (pipeline step 3) and `DONE/rendering-preview-spectral-bias.md`;
   the noise measurements are in `DONE/rendering-distribution-noise.md` (section 8, "Hero wavelengths"). Nothing left
   to write.

2. **Environment image upsampling note.** `EnvironmentShader::rgb()` samples RGB from an image, and
   `EnvironmentShader::sample()` Smits-upsamples it to a Spectrum (`SpectralContext::fromRGB`, as an illuminant). For
   authored materials this is the canonical path, but for captured environments the underlying *true* spectrum of the
   lighting is unknown — the upsampling fabricates a plausible spectrum that matches the integrated tristimulus. Worth
   a one-line code comment noting the approximation so readers don't assume spectral fidelity for environment
   illumination.

## Scope

### Environment image upsampling note

Add a brief comment (1–3 lines) in `sources/raytracing/src/raytracing/shading/shaders/EnvironmentShader.cpp` or the
matching header explaining that the returned RGB radiance is Smits-upsampled at the shading boundary, that this is an
approximation of the captured environment's true spectrum, and that the integrated tristimulus matches by
construction. A physical sky (`DONE/illumination-environment-light.md`, part 3) is spectral by itself and doesn't need
it.

## Out of scope

- API or behavior changes — purely doc edits.
- Per-wavelength environment images (would require multi-channel HDR formats; see
  `DONE/illumination-spectral-output-formats.md` for the related output-side concern).

## Resolution

- Note 1 needed nothing (above).
- Note 2: a comment in `EnvironmentShader::sample` (`EnvironmentShader.cpp`): the image keeps RGB only, its radiance is
  upsampled as the lights' is (`fromRGB`, Smits' basis under D65), a plausible spectrum of about the image's colour,
  not the spectrum of the light it captured; spectral effects under it are the upsampling's. Not "matches the
  integrated tristimulus by construction": Smits' spectra match RGB only about.

## Key files

- `sources/raytracing/src/raytracing/shading/shaders/EnvironmentShader.cpp` — environment upsampling comment

## Commits

- `ea3a517` docs: an environment image's spectrum is its RGB upsampled, not the light it captured
