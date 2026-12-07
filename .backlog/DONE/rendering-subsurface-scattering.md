# Subsurface scattering (BSSRDF, BSSTDF) (done parts)

Carved out of `.backlog/rendering-subsurface-scattering.md`. Open there: the random walk (option 2), thin translucency
(option 3), the BSDF interface and the open questions (objects of the same material, indirect light at the entry
points, milk glass, single scattering).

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

### Resolution

Option 1, without the BSDF interface first: the lobe is one more `Raytracer::trace*` step.

- Profile: `brdf::BurleyProfile` (Christensen and Burley 2015, checked against their talk and Cycles' `bssrdf.h`):
  R(r) = (e^(-r / d) + e^(-r / (3 d))) / (8 pi d r) per wavelength, d the mean free path per
  s(A) = 1.9 - A + 3.5 (A - 0.8)^2 (their fit for diffuse transmission), cut at 16 widths. It is normalized to 1, not
  to the albedo: the albedo is the diffusion channel, taken at the hit.
- Material: `scenemodel::MaterialType::Subsurface` (plastic's channels plus `scattering`, the mean free paths per
  linear sRGB channel in scene units), `MaterialChannel::Subsurface` with the overrides of every channel (constant,
  texture, noise), an eighth `ObjectShader` channel that may be missing, `SurfaceShading::subsurface`; scene files,
  schema, explorer ("Scattering lengths"), compiler.
- Shading: `Raytracer::traceSubsurface`, up to `subsurfaceSamples` entry points (0 in the library, 16 in the app,
  `--subsurface-samples=<n>`, the Config panel's "Subsurface Points"), in fours, fewer the less the diffusion adds to
  the pixel. Probe rays (King et al. 2013) against the hit's object only, along the normal (half) and two tangents (a
  quarter each), one of a ray's crossings picked evenly, the axes weighed by the balance heuristic. An entry point takes
  the lights' diffuse light (`SceneShader::sampleLighting`, seen along its normal); the indirect light stays the
  hit's own (the open question's cheap answer). Lambert's diffusion at the hits of diffuse rays, where the surface adds
  less than one sample would, seen from inside and with 0 samples.
- Two things the plain estimator got wrong, found in the Materials scene:
    - Picking each sample's radius by one wavelength's profile left blotches of colour after denoising (wax, skin).
      The radii are the quantiles of the mean of the wavelengths' profiles now (`BurleyProfile::sampleRadii`, Newton's
      steps within a bracket), each axis with a sample sequence of its own.
    - A profile's integral is 1 over a plane, but spheres as large as the profile lost light and flat surfaces kept
      the noise of 8 radii per hit (a slab of mean free paths 0.04, 0.02, 0.01 at 16 samples and 4 x 4 sub-samples:
      +3 % red, -5 % blue; no bias, 0.1 % at 16 x 16). The hit's light is the weighed sum over the weights' sum now (a
      ratio estimator): what enters the surface that is there, exact under even light.
- Scenes: the Materials scene's row (marble, jade, wax, skin, milk), the Showcase's pedestal (scattering 0.03, 0.022,
  0.016).
- Tests: `BurleyProfile_test` (the scale, the integral of 1, the cut, the radii's cdf for one width and for the mean
  profile, the density), `Raytracer_test`
  (`aFlatSlabUnderUniformLightReflectsItsAlbedoWithSubsurfaceScattering`,
  `meanFreePathsPerChannelKeepTheAlbedoOfAFlatSlab`, `aSmallObjectKeepsItsLightWithSubsurfaceScattering`,
  `noSubsurfaceSamplesGiveLambertsResult`, `subsurfaceProbeRaysStayInTheirObject`), the scene model's
  (`MaterialModel_test`, `scene_json_test`, `SceneCompiler_test`).
- Checks (release, 512 x 512 preview): the Cornell box and Lighting render byte-identical with the same counters. The
  Showcase with and without the samples: 12358448 shadow rays against 12254195, 85.1 M node visits against 84.8 M,
  13.7 to 14.7 s CPU against 14.2 to 14.4, 0.59 to 0.64 s against 0.58 to 0.63 (within the runs' spread), 23 to 25
  cores busy both; the pedestal's veins and the edge between its faces soften. Materials: 2095364 shadow rays against
  1976739, 5.3 s CPU against 5.0. Its spheres keep a faint mottling in the denoised preview that Lambert's don't have.
- `high-precision` found that the radii's Newton steps bisected away from a radius they had reached (a step that stays
  at the bracket's end counts as inside now); release and high-precision pass, clang-release builds.

## Key files

- `sources/raytracing/src/raytracing/shading/brdf/BurleyProfile.cpp`
- `sources/raytracing/src/raytracing/Raytracer.cpp` (`traceSubsurface`)
- `sources/scenemodel/src/scenemodel/MaterialModel.cpp`, `SceneCompiler.cpp`, `scene_json.cpp`
- `data/scenes/materials.json`, `data/scenes/showcase.json`

## Commits

- `33136f27` feat: subsurface scattering by a reflectance profile
