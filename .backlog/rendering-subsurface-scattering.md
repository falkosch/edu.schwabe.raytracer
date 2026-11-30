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

## What there is to build on

- Hero-wavelength spectra (8 lanes): scattering and absorption per wavelength come for free, upsampled from RGB like
  the absorption lengths (`SpectralContext::absorptionLengthsFromRGB`); the red's longer mean free path, the classic
  look of skin and wax, needs no extra work
- The dielectric material (`MaterialType::Dielectric`: index of refraction, absorption length) and one spectral
  Fresnel reflectance per hit (`brdf::SpecularFresnel`), for the transmittance at the entry and exit points
- Diffuse rays and the irradiance cache (`traceDiffuseReflection`, `IrradianceCache`, Ward et al. 1988): the light
  arriving at the points a profile samples, and records that could serve them
- Area lights with shadow rays, deterministic sampling by hashes of pixel and sub-sample (`Raytrace::seed`), the
  denoiser's albedo guide (`PixelFeatures`)
- Self-occlusion by origin IDs (`RayCast`) and `SceneObject::findNearestIntersection`, which can intersect one object
  without the scene's KD-tree (probe rays against the hit object only)

## Options

1. **Diffusion profile (BSSRDF only):** at a hit, sample entry points around it by a radial profile R_d(r), gather
   the irradiance there, weigh by the profile and the Fresnel transmittance at both ends.
    - Profiles: Christensen and Burley 2015 ("normalized diffusion", two exponentials fitted to Monte Carlo
      references, parameters by albedo and mean free path, analytic CDF; Blender's and RenderMan's), Jensen et al.
      2001 (classical dipole, plus a single-scattering term), d'Eon 2012 (better dipole), d'Eon and Irving 2011
      (quantized diffusion), Habel et al. 2013 (photon beam diffusion).
    - Sampling: King et al. 2013 (probe rays from a disk sampled by the profile, projected along the normal and two
      tangents, the three axes combined by multiple importance sampling).
    - Fits the renderer: a lobe like the diffuse one, only spread over the surface; few samples per hit, low noise.
    - Assumes a flat, semi-infinite slab: wrong on thin parts and edges, no light through the far side.
2. **Volumetric random walk (BSSRDF and BSSTDF):** inside a closed object, trace a random walk with scattering and
   absorption coefficients and a phase function (Henyey-Greenstein), leaving through the boundary by its Fresnel
   transmittance (Blender's and Arnold's "random walk", Wrenninge et al. 2017 for Manuka).
    - Right on any closed geometry, thin parts glow, the far side gets its light.
    - Needs a medium inside objects (inside/outside tracking, as `leavingMaterial` does for refraction; watertight
      meshes), many bounces per path: noisy at this renderer's few samples per pixel (the same problem as
      `illumination-dispersion-refraction.md`), the denoiser has to carry it.
3. **Thin translucency (BSSTDF only, cheap):** a diffuse transmission lobe for thin surfaces (Lambert on the back
   side: lights and diffuse rays from the other hemisphere), for leaves, paper and lampshades. No scattering
   distance, so not for thick objects.

Proposal: 1 with Christensen and Burley's profile and King's probe rays first, 3 as a small separate step, 2 once the
renderer traces more than one bounce (or for thin objects, if 1 disappoints there).

## Scope (option 1)

- Material: a subsurface material type (`scenemodel::MaterialType`), its colour as picked (the albedo after
  scattering) and a scattering distance in scene units (mean free path, one per RGB channel or a radius times a
  colour); the GGX lobe stays on top, the subsurface part takes the diffuse base's place (it gets what the lobe
  leaves, as with Kelemen and Szirmay-Kalos 2001 now). Scene files (`scene.schema.json`), explorer, compiler, a
  material channel for the distance (`ObjectShader` has 7), textures and noise for both
- Shading: a hit on a subsurface material samples up to `subsurfaceSamples` entry points (a new cap, 0 for off:
  Lambert with the subsurface albedo), each probe ray against the hit object only; at each entry point the diffuse
  irradiance of the lights (`SceneShader::sampleLighting`, its diffuse part) and of diffuse rays or the irradiance
  cache; the profile per wavelength
- Command line `--subsurface-samples=<n>`, the UI's Config panel, the Materials scene (a row: marble, jade, wax,
  skin, milk), the Showcase's marble pedestal
- Tests: the profile integrates to its albedo, the sampled pdf matches the profile, a flat slab under uniform light
  reflects its albedo, a scattering distance of 0 gives Lambert's result, a probe ray doesn't leave the object

## Enabler to decide on: a BSDF interface

The lobes are composed in fixed code: the diffuse base and the GGX highlights in `SceneShader::sampleLighting` and
`brdf::applyBRDF`, glossy reflections and refraction in `Raytracer::trace*`, multiple importance sampling only for
the highlights of box lights on rough surfaces. Subsurface scattering adds a lobe that is evaluated at other points
than the hit. An interface per lobe (evaluate, sample, pdf; OSL's closures are such a list of lobes) would let it plug
in, give every area light multiple importance sampling and serve later lobes (sheen, clear coat, anisotropic GGX,
Oren-Nayar) and the Mueller-matrix BRDFs of `illumination-polarized-spectral.md`. Option 1 works without it; decide
when starting whether to refactor first.

## Open questions

- Probe rays against the hit object only, or against all objects of the same material (a set of jade pieces
  touching)
- The irradiance at the entry points: lights only (cheap) or also one bounce of diffuse rays, which multiplies their
  cost; records of the irradiance cache at the entry points, or the nearest ones
- Subsurface scattering in a dielectric with a smooth surface (milk glass): the refracted light versus the profile's
  Fresnel transmittance
- The single-scattering term (Jensen et al. 2001), which the diffusion profiles leave out

## Related backlog items

- `DONE/rendering-physical-material-model.md`: the material types and the coupled diffuse base
- `DONE/rendering-diffuse-interreflection.md`: diffuse rays and the irradiance cache
- `illumination-dispersion-refraction.md`: wavelength-dependent paths and the noise of few samples per pixel
- `illumination-polarized-spectral.md`: Mueller-matrix BRDFs, which a BSDF interface would serve too
