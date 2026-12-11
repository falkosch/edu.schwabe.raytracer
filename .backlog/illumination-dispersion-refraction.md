# Dispersion at refractive surfaces

## Sequencing

- **Type:** extension
- **Level:** 2 (unpolarized spectral)
- **Depends on:** Level 2 unpolarized spectral pipeline (shipped)
- **Blocks:** nothing

## Motivation

Smooth interfaces disperse (`DONE/illumination-dispersion-refraction.md`: option A, lane groups split where the
wavelengths spread apart by more than a pixel). What follows stays open: rough interfaces.

A hit's indices of refraction are one `Float4` for all 8 wavelengths (`SurfaceShading::refractionEta`, from
`RefractionIndices::refractionEta` of the material's ior), so `refract` in `Raytracer::trace` gives one direction,
`traceTransmission` traces one ray and `traceRoughTransmission` refracts all lanes through each sampled microfacet
alike; the dielectric Fresnel takes the same indices at every wavelength. Glass refracts but never disperses.

The acceptance criterion from the original unpolarized-spectral implementation — *"A glass prism scene shows visible
color separation (rainbow)"* — is unmet.

## Why this isn't trivial

The 8 wavelengths of a context lie 50 nm apart and share one path. Where they refract apart, either the path splits
or all but one wavelength drop. The renderer has changed since this item was written:

- Previews (one sub-sample) take 8 hero strata across neighbouring pixels (`pixelContext`) and are denoised; full
  renders take 3 x 3 sub-samples and up to 3 adaptive rounds, each sub-sample its own hero (9 to 36 contexts per
  pixel). Whitted renders keep one fixed context of 8 wavelengths: no noise to hide anything in.
- The hero wavelength always lies in the first stratum (380 to 430 nm: the strata divide one step, `DELTA_LAMBDA`).
  Keeping "the hero lane" at a dispersive event would keep violet only: a lane kept must be picked per sample.
- Rough glass already traces several refracted rays per hit (`traceRoughTransmission`, VNDF samples).

## Options

### B. Keep one lane per ray (hero-wavelength sampling's own answer)

At a dispersive refraction, keep one lane, weighed 8 times (the other wavelengths' paths have zero density), as
hero-wavelength sampling does at dispersive events (Wilkie et al. 2014). The lane comes from the pixel's sample
sequence, stratified over its sub-samples and the preview's pixel contexts.

- **Pro:** no extra rays; natural for rough glass, whose sampled rays could each take another lane.
- **Con:** colour noise behind all dispersive glass, also where the dispersion itself is too small to see; Whitted
  renders can't use it.

## Recommended approach

**B** within rough transmission's samples, if its rays are many enough to stratify the lanes: or lane groups over the
samples (each microfacet ray refracting a group of neighbouring lanes by their mean index, the groups taking the
samples in turn: no extra rays, each lane estimated by fewer of them), only where the lanes spread apart by more than
a pixel at the smooth normal (as option A's threshold). Measure the colour noise on a rough SF11 prism before deciding.

## Measurements (rough interfaces)

Rough interfaces refract through each microfacet by the d line's index, with the Fresnel per lane at the smooth
surface's level; Whitted renders (no glossy samples) refract them as mirrors and disperse.

- The rough path begins where the refracted lobe is wider than a mirror's, roughness |1 - eta| / 2 > 0.02
  (`refractedLobeRoughness`): glass of n_d 1.5168 from roughness 0.117 entering, 0.077 leaving. Its lobe there blurs
  by about 2.3 degrees.
- Its rays at full visibility (16 glossy samples, fewer as the visibility falls along the path): roughness 0.12: 2
  entering / 2 leaving; 0.2: 3 / 4; 0.3: 4 / 5; 0.5: 6 / 9; 0.75: 9 / 13. Fewer than the 8 lanes up to roughness 0.5
  to 0.75.
- The spread of one interface (405 to 755 nm): N-BK7 0.37 degrees entering at 45 degrees, 0.81 leaving at 30 degrees
  inside; SF11 1.01 and 4.99. The lobe's blur exceeds N-BK7's spread, but not dense flint's at steep exits: a slightly
  rough SF11 prism would show blurred colours that the previews and full renders don't.

## Tests

- A rough SF11 prism (roughness 0.15) against a white slit: the band's chromaticities differ from edge to edge in a
  full render, as for the smooth prism, and its colour noise between two seeds stays within a stated bound.
- The three check scenes byte-identical; rough glass without dispersion unchanged.

## Acceptance criteria

- A slightly rough dense flint prism shows a blurred rainbow in previews and full renders.
- No regression for rough glass without dispersion.

## Out of scope

- Caustics (the prism's rainbow on a wall): shadow rays through refraction, photon mapping or path guiding.
- Wavelength-dependent absorption inside glass (Beer-Lambert already works per wavelength; this item is purely about
  the refraction direction).

## Key files

- `sources/raytracing/src/raytracing/Raytracer.cpp` — `traceRoughTransmission`
- `sources/shading/src/shading/GGXRefractionLobe.cpp` — the samples refracted by an index ratio per lane
