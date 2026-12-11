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

## Options 2 and 3 (moved from the open item)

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


### Resolution

- Random walk (`Raytracer::traceSubsurfaceWalk`, `SubsurfaceMethod::RandomWalk` per material): from the hit into the
  object by Lambert's lobe, distances and turns by `shading::RandomWalkMedium` and `HenyeyGreensteinLobe` (Cycles'
  `subsurface_random_walk.h`: van de Hulst's inversion of the albedo, the similarity relation after 9 bounces, the 8
  hero wavelengths sharing a walk by single-sample multiple importance sampling, at most 256 bounces; no Dwivedi
  guiding), each step with hashed random numbers of its own (successive points of one sequence were correlated: a
  half space of albedo 0.25 reflected 0.325). Where a walk leaves, its light enters, lit as the profile's entry
  points. A ratio estimator like the profile: an evenly lit object reflects its albedo without noise.
- The sphere's ray test returned the entry behind a ray that starts inside it (no hit); the walks scattered on
  outside the sphere, which showed as white specks. `nearestIntersection(rayCast, BoundingSphere)` gives the exit now
  (`BoundingSphere_test::aRayFromInsideLeavesTheSphere`; two tests of `Sphere_test` had pinned the old result).
- Thin translucency (`Raytracer::traceTranslucency`, the ninth channel `translucency`): the far side (the
  surface's own back, or where a ray along the normal leaves a thin solid) with its lights and, where the hit
  gathers, diffuse rays into the far hemisphere (`gatherIrradiance`); `applyBRDF` mixes by the channel.
- Scene model: `MaterialType::Translucent` (`translucency`), Subsurface's `method` (`profile`, `randomWalk`) and
  `anisotropy`, Dielectric's `cloudiness`, the `translucency` channel override; scene files, schema and the scene
  explorer's rows. New scene `scattering` (`data/scenes/scattering.json`).

## Enabler: a BSDF interface (moved from the open item)

The lobes are composed in fixed code: the diffuse base and the GGX highlights in `SceneShader::sampleLighting` and
`brdf::applyBRDF`, glossy reflections and refraction in `Raytracer::trace*`, multiple importance sampling only for
the highlights of box lights on rough surfaces. Subsurface scattering adds a lobe that is evaluated at other points
than the hit. An interface per lobe (evaluate, sample, pdf; OSL's closures are such a list of lobes) would let it plug
in, give every area light multiple importance sampling and serve later lobes (sheen, clear coat, anisotropic GGX,
Oren-Nayar) and the Mueller-matrix BRDFs of `illumination-polarized-spectral.md`. Option 1 works without it; decide
when starting whether to refactor first.


### Resolution

Built for the lobes that rays are sampled from: `shading::Lobe` (evaluate, density, sample; 8 lanes, without what
depends on the wavelength) with `LambertLobe`, `GGXReflectionLobe`, `GGXRefractionLobe` and `HenyeyGreensteinLobe`;
`traceGlossyReflection`, `traceDiffuseReflection`, `traceRoughTransmission`, `gatherIrradiance` and the walks sample
through it. The Cornell box, Lighting, the Showcase and Materials rendered byte-identical after that step. The
lights' highlights stay as they were (open in the item).

## Open questions (moved from the open item)

- Probe rays against the hit object only, or against all objects of the same material (a set of jade pieces
  touching)
- The irradiance at the entry points: lights only (cheap) or also one bounce of diffuse rays, which multiplies their
  cost; records of the irradiance cache at the entry points, or the nearest ones
- Subsurface scattering in a dielectric with a smooth surface (milk glass): the refracted light versus the profile's
  Fresnel transmittance
- The single-scattering term (Jensen et al. 2001), which the diffusion profiles leave out


### Resolution

- Objects of one material: a scattering group (`ObjectShader::setScatteringGroup`), which `SceneCompiler` builds
  from objects with equal scattering materials whose boxes touch (`updateScatteringGroups`); probe rays and walks
  cross all of them, a crossing inside another member is no surface (`insideAnother`).
- Irradiance at the entry points: the lights, plus the irradiance records' indirect light where records cover the
  point (`BRDFParameters::entryIndirect`, `entryCoverage`); no diffuse rays of their own.
- Milk glass: no medium along the refracted ray. A transmissive surface's diffusion takes its share of what the
  specular lobe lets pass, the subsurface channel spreads it, the refraction gets the rest (Dielectric `cloudiness`
  with `scattering`).
- Single scattering: no separate term. The random walk has every order of scattering.

## Checks of options 2 and 3 (2026-12-07)

- Tests: shading 79 (the lobes through the interface: samples against `evaluate` and `density`, the densities'
  integral; `RandomWalkMedium_test`: a thick flat medium reflects its albedo within 1 % up to 0.85, 0.88 at 0.9),
  primitives 128, raytracing 960 (`aFlatSlabReflectsItsAlbedoWithARandomWalk`,
  `aRandomWalkLetsLightThroughAThinPlate`, `aThinTranslucentSurfaceSendsItsShareThrough`,
  `aSurfaceWithoutThicknessIsTranslucentToo`, `objectsOfAScatteringGroupShareTheirLight`), scenemodel 169,
  raytracerui 40; in release, high-precision and clang-release.
- Renders (release, 512 x 512 preview): the Cornell box and Lighting byte-identical with the same counters, records
  and times (0.61 and 0.34 s, 24 cores busy). The Showcase and Materials differ only by the entry points' record
  light (the pedestal, the subsurface spheres), with the same counters and times (0.62 to 0.65 s, 14.7 s CPU; 0.27
  s). Scattering: 0.35 s, 8.9 s CPU, 27.6 cores busy, 8.6 M shadow rays. clang-cl renders the Showcase and Scattering
  byte-identical to MSVC.

## A distance and a colour (2026-12-07)

Absorption and scattering were three lengths per RGB channel in the scene model, the raytracer's parameters. Now:

- Absorption is the colour that white light has after a distance (`MaterialModel::absorptionColor`,
  `absorptionDistance`; white is clear), scattering a distance times a tint (`scatteringDistance`,
  `scatteringTint`); scene files `"absorption": {"color": ..., "distance": ...}` and `"scattering"` alike. The old
  number or `[r, g, b]` of lengths is still read (distance: the largest length; colour: `exp(-distance / length)`,
  tint: `length / distance`).
- `SpectralContext::absorptionLengthsFromRGB` upsamples that colour (per white's spectrum, within [0, 1]) and not the
  lengths, which don't mix across wavelengths as light does; the reference distance comes in the sample's w
  (`SceneCompiler::compileMaterial`) or is the largest length. White is clear and grey lengths stay what they are at
  every wavelength (Smits' white had made a length of 10 one of 10.6). Mean free paths keep Smits' spectra
  (`meanFreePathsFromRGB`).
- The explorer's ranges span every valid value (specular 0 to 1, anisotropy -1 to 1, any positive index of
  refraction; the phase function and the walk's medium are defined at g = 1 and -1), and rows without an effect are
  hidden (roughness without a specular lobe, anisotropy with the profile, the absorption distance of a clear glass,
  the tint without a scattering distance).
- Checks: the counters of the Cornell box, Lighting and the Showcase are unchanged, Lighting byte-identical; the
  Cornell box's and the Showcase's glass differ by the new spectra, not visibly; 0.61 to 0.64, 0.32 to 0.36 and 0.61
  to 0.76 s. Tests: shading 81, raytracing 964, scenemodel 177, raytracerui 40 in the three presets.
- Spectra as a colour scheme wherever a colour is picked: `DONE/illumination-spectral-colours.md`.

## The open points (2026-12-07)

The item's open points as they were, and what became of them:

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

### Resolution

- Highlights: `Lobe` got `value()` (the lobe without the cosine, for light from a source of a size: Karis'
  widening), `spreadNormalization()` and `fresnelCosines()`. Every light's highlight in `sampleLighting` (point
  lights' lanes, sphere, box, directional, spot, disc, tube, form and environment lights, their weights against the
  glossy rays) goes through them; an overload takes the lobe, the other builds the hit's GGX reflection. No GGX call
  is left in `SceneShader.cpp`; the wavelengths' part stays with `SpecularFresnel`. The Cornell box, Lighting, the
  Showcase, Scattering and Materials rendered byte-identical with the same counters and times.
- Noise: `shading::DwivediGuide` and `shading::RandomWalk`. Walks are guided back to the surface, and where a probe
  ray along the normal finds the far side within 7 diffusion lengths, every second one to that side; near and far
  walks weigh each other by the balance heuristic over the whole walks. Checked unbiased (slabs reflect and transmit
  as with unguided walks; 4 M walks agreed to 4 digits). The Scattering scene's back-lit walk sphere, undenoised,
  deviation per the mean of a pixel: 1.07 unguided, 1.03 near walks only (and 30 % darker pixels' median: they miss
  the far side), 0.90 with a quarter far walks, 0.82 with half, 0.87 with all. The lamp behind the row (brightness
  20) is the cause: without it the spheres' noise is a fifth. That leaves specks in a preview, so the denoiser
  limits them: with one subsample, a pixel brighter than its surface's mean around it by more than 2.5 deviations is
  limited to that, unless a pixel next to it is as bright (3 deviations leave specks, 2 take a third of a line one
  pixel wide). Denoised noise (rms against a 5 x 5 median, display levels per 1): the walk sphere 0.0245 to 0.015,
  the profile's 0.027 to 0.019, the jade pieces 0.014 to 0.010, the means unchanged. An absolute clamp per walk was
  rejected: it would dim thin back-lit objects (the wax slab). Then, for images that aren't denoised: a thin object
  takes half as many walks again, two of three to the far side (half of the far walks leave through the near side
  all the same), and every crossing of a profile's probe ray is an entry point instead of one picked evenly. The
  preview's raw deviation: the walk sphere 0.82 to 0.70, the profile's 1.15 to 0.99; denoised 0.014 to 0.012 and
  0.019 to 0.016. A full render of the Scattering scene (rms against a 5 x 5 median): the profile sphere 0.032 to
  0.022, the walk sphere 0.026 to 0.021, the jade pieces 0.023 to 0.019, for 146 to 161 s CPU. Guiding that knows
  the near boundary (Meng et al. 2016) was left: uncertain on curved objects.
- 256 bounces: Russian roulette instead of a limit (`RandomWalkMedium::RouletteBounces`: after 1024 bounces and
  after four times as many each time, half of the walks go on, twice as heavy). Of the walks in a thick white medium
  one in sqrt(n) is left after n bounces, so every round costs what the walks up to the first cost. A thick flat
  medium reflects its albedo up to white: 0.9 0.901, 0.95 0.951, 0.98 0.981, 0.99 0.991, 1 0.996 (given up at 256
  bounces: 0.882, 0.908, ..., 0.917; at 1024: 0.897, 0.939, 0.954, 0.956). It showed a bug that the limit had
  hidden: where two pieces of a group share a face, a walk crossed the one's face and the other's in turn without
  moving, until it was given up (a few hundred walks of the Scattering scene's jade pieces, 60 s of CPU with the
  roulette); a walk now goes on from just behind such a surface, and one that leaves the medium's bounds ends. No
  walk of the Scattering scene takes more than 256 bounces.
- Indirect light: an entry point that the records don't cover (fully) traces one diffuse ray of its own
  (`Raytracer::gatherEntryIrradiance`), also without records; the hit then traces none. The Scattering scene's
  objects got brighter where their far sides see the lit floor (the walk sphere's mean green 0.513 to 0.549).
- Groups: `ObjectShader` keeps a group per material (its own and its CSG operands'),
  `SceneCompiler::updateScatteringGroups` forms them among all scattering materials of touching objects, the hit
  takes its material's. Within a CSG form the medium is the part of the hit's material (`Form::findMaterialSpans`
  for nodes and layers, `ObjectGeometry::findMaterialCrossing`): probe rays and walks end where the part of another
  material begins, without light from there (`aCSGOperandOfAnotherMaterialKeepsItsLight`, both methods). The
  material of a subtracted operand is its cut's surface only: a hit there takes the whole form.
- Checks (512 x 512 previews, against the state before): the Cornell box 0.61 to 0.63 s, about 15 s CPU, counters
  unchanged, 245 pixels differ by more than 3 levels (the denoiser's limit: specks in its corners); Lighting 0.32 to
  0.36 s, counters unchanged, 5 pixels; the Showcase 0.61 to 0.70 s, 15.3 to 16.2 s CPU, secondary rays 3493395 to
  3568350 (the marble's entry rays and crossings), specks gone around the glass; Scattering 0.39 to 0.48 s, 8.6 to
  10.9 s CPU, secondary rays 3098082 to 3498306; 23 to 28 cores busy as before. Tests: shading 93, raytracing 971,
  primitives 128, scenemodel 178, raytracerui 40.

## The denoiser's limit and highlights (2026-12-07)

- The preview denoiser's limit on single bright pixels (`ATrousDenoiser::estimateVariance`, which the walks' specks
  made necessary) also dims a highlight one pixel small in previews (the Materials scene's spheres); full renders
  aren't denoised

### Resolution

Accepted as a trade-off of previews. Considered: a guide that marks the pixels lit by sampled paths (only those
limited), the limit on subsurface surfaces only (the specks around the Showcase's glass and in the Cornell box's
corners would come back), no limit (the walks' specks back).

## Commits

- `33136f27` feat: subsurface scattering by a reflectance profile
- `166d76ac` fix: a ray that starts inside a sphere leaves it
- `df65c93e` feat: subsurface scattering by a random walk, thin translucency, a lobe interface
- `1dc76d80` feat: guided random walks, lights' highlights by the lobe interface, scattering groups per CSG material
