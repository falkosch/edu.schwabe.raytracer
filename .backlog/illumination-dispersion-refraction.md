# Dispersion at refractive surfaces

## Sequencing

- **Type:** extension
- **Level:** 2 (unpolarized spectral)
- **Depends on:** Level 2 unpolarized spectral pipeline (shipped)
- **Blocks:** nothing

## Motivation

Smooth and rough interfaces disperse (`DONE/illumination-dispersion-refraction.md`: option A for smooth ones, lane
groups split where the wavelengths spread apart by more than a pixel; spectral multiple importance sampling for rough
ones, each sample refracted by one lane's index and every lane weighed by its own density). What follows stays open:
what the checks of the rough interfaces found.

## Open points

### 1. The denoiser dims rough glass in previews

Previews of a white slit seen through rough glass (the rough SF11 prism of the done item, roughness 0.15, four
seeds) lose 77 % of its light to the denoiser, with dispersion and without alike (Y 0.0584 undenoised, 0.0131
denoised; without dispersion 0.0587 and 0.0136), their colour kept. The smooth Dispersion scene keeps its light
(0.1368 and 0.1343). At roughness 0.06 (the entry rough, the exit a mirror whose groups option A splits) the denoised
preview is also purple: x 0.297, y 0.248 and Y 0.052, undenoised 0.327, 0.335 and 0.126, the full render 0.326,
0.345 and 0.125. Few of a preview's rays through rough glass find a small source; the denoiser's outlier limit (a
pixel brighter than its surface's mean around it by more than 2.5 deviations, `ATrousDenoiser`) takes them as rare
bright paths, and with option A's groups behind a rough face the pixels of the green groups, the brightest, the
most. A blurred rainbow of a slightly rough dense flint prism shows in previews, but dim and, behind a mirror exit,
purple.

### 2. The reflection's Fresnel near the lanes' critical angles

A rough dispersive interface's reflection and highlights take the d line's Fresnel per microfacet (`angularTerms`,
`reflectanceOf`: `traceGlossyReflection`, `SceneShader::sampleLighting`), and the smooth normal's total reflection
test turns the interface into a mirror only where all of a ray's lanes reflect totally (`Raytracer::trace`). A lane
past its critical angle at a microfacet transmits nothing there but reflects the d line's reflectance, less than all.
Behind the rough SF11 prism (the exit at 30 degrees inside, violet's critical angle 33) the band is 0.005 bluer in x
and y and 2 % brighter than with a lane per ray, whose violet rays met the smooth test alone and reflected as
mirrors; on N-BK7, whose critical angle lies far away, both agree within 0.0024 and 0.4 %. Per lane: the
reflectance of each wavelength's microfacet in the glossy rays and highlights (`reflectanceAt` of the samples'
cosines), the total reflection per lane at the smooth normal.

## Acceptance criteria

- A slightly rough dense flint prism shows a blurred rainbow in previews and full renders.
- No regression for rough glass without dispersion.

## Out of scope

- Caustics (the prism's rainbow on a wall): shadow rays through refraction, photon mapping or path guiding.
- Wavelength-dependent absorption inside glass (Beer-Lambert already works per wavelength; this item is purely about
  the refraction direction).

## Key files

- `sources/raytracing/src/raytracing/ATrousDenoiser.cpp` — the outlier limit of one sub-sample's pixels
- `sources/raytracing/src/raytracing/Raytracer.cpp` — `trace` (the lanes' total reflection),
  `traceGlossyReflection`, `traceRoughTransmission`
- `sources/raytracing/src/raytracing/shading/SceneShader.cpp` — the highlights' Fresnel terms
- `sources/raytracing/src/raytracing/shading/brdf/SpecularFresnel.cpp` — `angularTerms`, `reflectanceAt`
