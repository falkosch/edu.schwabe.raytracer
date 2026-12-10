# Dispersion at refractive surfaces

## Sequencing

- **Type:** extension
- **Level:** 2 (unpolarized spectral)
- **Depends on:** Level 2 unpolarized spectral pipeline (shipped)
- **Blocks:** nothing

## Motivation

A hit's indices of refraction are one `Float4` for all 8 wavelengths (`SurfaceShading::refractionEta`, from
`RefractionIndices::refractionEta` of the material's ior), so `refract` in `Raytracer::trace` gives one direction,
`traceTransmission` traces one ray and `traceRoughTransmission` refracts all lanes through each sampled microfacet
alike; the dielectric Fresnel takes the same indices at every wavelength. Glass refracts but never disperses.

The acceptance criterion from the original unpolarized-spectral implementation — *"A glass prism scene shows visible
color separation (rainbow)"* — is unmet.

## What dispersion can show here

Shadow rays pass transmissive objects along the straight chord (`SceneShader`: no caustics), and the glossy and diffuse
rays don't count an area light's emitter (its light is the shadow rays'). The rainbow a prism casts on a wall is a
caustic: none of the options below brings it. Dispersion shows where camera, mirror and glossy rays pass the glass: a
light, a bright line or the environment seen through a prism, a diamond's fire, colour fringes at the edges of what
lies behind thick glass.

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

### A. Split into single-wavelength rays (deterministic, costly)

At a refraction whose lanes' directions spread by more than a threshold (about a pixel's footprint), trace 8 child
rays, one per lane with its own direction, each carrying its lane only; elsewhere one ray as today (thin panes of
ordinary glass shift the wavelengths by less than a pixel).

- **Pro:** deterministic, no colour noise, Whitted renders and previews disperse correctly.
- **Con:** 8 times the rays on the affected paths. A child carries one lane and refracts with its index alone, so the
  fan-out happens once per path, not at every interface; but each child shades all 8 lanes at its hits and keeps one.
- **Mitigation:** the threshold; the visibility cutoff divided among the children.

### B. Keep one lane per ray (hero-wavelength sampling's own answer)

At a dispersive refraction, keep one lane, weighed 8 times (the other wavelengths' paths have zero density), as
hero-wavelength sampling does at dispersive events (Wilkie et al. 2014). The lane comes from the pixel's sample
sequence, stratified over its sub-samples and the preview's pixel contexts.

- **Pro:** no extra rays; natural for rough glass, whose sampled rays could each take another lane.
- **Con:** colour noise behind all dispersive glass, also where the dispersion itself is too small to see; Whitted
  renders can't use it.

### C. Status quo: no dispersion

Document the limitation and live without prism rainbows.

## Recommended approach

**Option A** for smooth interfaces, with the threshold, so that only visible dispersion costs rays; **B** within rough
transmission's samples, if its rays are many enough to stratify the lanes. Measure both on a prism scene and the
Cornell box's glass teapot before deciding. If the cost is unacceptable even with the threshold, fall back to C.

## Scope (when implemented)

- Dispersion per material: the scene model's dielectric keeps its index (as n_d at 587.6 nm, so that the scene files
  keep their look) and gains an Abbe number or a named glass (BK7, flint F2, dense flint SF11, water, diamond:
  Sellmeier coefficients compiled in; a Cauchy fit from n_d and the Abbe number for the others). No dispersion by
  default: the existing scenes stay as they are. `MaterialModel`, `scene.schema.json`, the explorer's material rows.
- The technical model: the indices per wavelength at the hit (`Float8` at the context's wavelengths), from the
  material's dispersion (`ObjectShader::Material`, not an RGB channel); the dielectric Fresnel per lane.
- `Raytracer::trace` and `traceTransmission`: the lanes' directions, the split or the kept lane; a ray's spectrum with
  one lane (the others zero) accumulates into its parent's transmitted light at its lane.
- The shadow rays through glass stay straight.

## Tests

- BK7's Sellmeier index at 656.3 nm (C line) lower than at 486.1 nm (F line), the Abbe number (n_d - 1) / (n_F - n_C)
  64.17 within 0.5 %.
- A prism seen against a white slit (an emitter strip, or a bright line in the background) spreads it into a band whose
  chromaticities differ measurably from one edge to the other.
- The three check scenes byte-identical without dispersion; the Cornell box with a dispersive teapot within 1.3 times
  the render time.

## Acceptance criteria

- A white line seen through a glass prism splits into a rainbow.
- No regression in scenes without dispersion.

## Out of scope

- Caustics (the prism's rainbow on a wall): shadow rays through refraction, photon mapping or path guiding.
- Wavelength-dependent absorption inside glass (Beer-Lambert already works per wavelength; this item is purely about
  the refraction direction).

## Key files (when implemented)

- `sources/raytracing/include/raytracing/common/RefractionIndices.h` — dispersion formulas and named glasses
- `sources/raytracing/src/raytracing/Raytracer.cpp` — `trace` (`refract`, the Fresnel), `traceTransmission`,
  `traceRoughTransmission`
- `sources/raytracing/include/raytracing/shading/ObjectShader.h`, `SurfaceShading.h` — the indices per wavelength
- `sources/scenemodel/include/scenemodel/MaterialModel.h`, `data/scenes/scene.schema.json`,
  `sources/raytracerui/src/SceneExplorer.cpp`
- `data/scenes/` — a prism scene
