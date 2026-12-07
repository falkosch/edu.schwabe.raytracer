# Subsurface scattering (BSSRDF, BSSTDF)

## Motivation

Light leaves every surface where it arrives: the shading has a BRDF (Lambert's diffuse base coupled to a GGX lobe,
`brdf::applyBRDF`) and a BTDF (mirror and rough refraction, `Raytracer::traceTransmission`,
`traceRoughTransmission`, Walter et al. 2007), and inside a dielectric only Beer-Lambert absorption along the refracted
ray (`beerLambertTransmittance`). Nothing scatters inside an object. Translucent materials (marble, jade, wax, soap,
milk, skin, leaves, paper) render either as opaque plastic or as tinted glass: the Showcase's marble pedestal is a
diffuse texture, its light doesn't soften into the stone, and thin parts don't glow when lit from behind.

The functions to add:

- BSSRDF S(x_i, w_i; x_o, w_o): light entering at x_i leaves at x_o on the same side, after scattering inside
- BSSTDF: the part that leaves on the far side (a back-lit leaf, a lampshade, a thin slab of wax)
- BSSDF: both together

All three options, the BSDF interface for the sampled lobes and the open questions are built or decided
(`DONE/rendering-subsurface-scattering.md`). What is left:

## Open points

- The lights' highlights (`SceneShader::sampleLighting`) still evaluate the GGX terms directly, 8 lights or samples
  at a time: only the lobes that rays are sampled from go through `shading::Lobe`. Bringing the highlights behind
  the interface (and with them one multiple importance sampling for every light) is the rest of the enabler; new
  lobes (sheen, clear coat, anisotropic GGX, Oren-Nayar) need it for their highlights
- The random walk's noise where the light is uneven (a lamp behind a sphere: bright specks in the 512 x 512 preview
  of the Scattering scene, which the denoiser doesn't remove; the profile shows them too where its reach covers a
  far side). Candidates: Dwivedi's guiding towards the surface (Cycles has it), a clamp per walk like `glossyClamp`,
  the denoiser's variance from the walks
- Walks are given up after 256 bounces: no light is lost (the estimator is a ratio), but a nearly white medium
  (albedo above 0.9) leans towards its short walks
- The entry points' indirect light comes from irradiance records only where the camera sees the surface; a far side
  keeps the hit's own
- Scattering groups form among objects' own materials; the materials of CSG operands don't group
- Christensen and Burley's memo couldn't be fetched (Pixar's links redirect, the archive refused): that their
  profile, fitted to Monte Carlo references, includes the single scattering is from memory, not checked against the
  text

## Related backlog items

- `DONE/rendering-physical-material-model.md`: the material types and the coupled diffuse base
- `DONE/rendering-diffuse-interreflection.md`: diffuse rays and the irradiance cache
- `illumination-dispersion-refraction.md`: wavelength-dependent paths and the noise of few samples per pixel
- `illumination-polarized-spectral.md`: Mueller-matrix BRDFs, which a BSDF interface would serve too
