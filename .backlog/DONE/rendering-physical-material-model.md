# Physically based material and light model

## Motivation

The user's standard since 2026-11-24: lighting must be physically based. Approximations are fine where they follow
what is considered near-physical behaviour; invented lighting behaviour isn't. MIS, rough transmission and adaptive
sampling were built to that standard (`DONE/rendering-distribution-noise.md`, section 6). Reviewing them turned up
gaps in the older material and light model. They predate that work and change Whitted renders, so they stayed out of
its scope and are collected here.

The user agreed on 2026-11-24 that this item's fixes may change Whitted renders
(`--glossy-samples=0 --sphere-light-samples=0`): where the model is wrong, the Whitted image is wrong too.

## 1. Lambert's 1/pi

- `brdf::applyBRDF` multiplies the diffuse albedo by the irradiance (`lighting.diffuse`: the light's emittance times
  the cosine and the falloff, a box light's radiance times `BoxLightFaces::projectedSolidAngle`). The Lambert BRDF
  is albedo / pi, so diffuse surfaces come out pi times too bright relative to the highlights (`F D G / (4 NoV NoL)`
  times the irradiance, correct), the reflections and the emitters' own radiance. A white wall facing a box light
  that fills its hemisphere (projected solid angle pi) shows pi times the light's radiance: more light than arrives.
- Fix: divide the diffuse term by pi (`applyBRDF`, also the ambient part once it is defined as a radiance), then
  re-tune the scenes' lights (see Scenes). `DONE/rendering-diffuse-interreflection.md` raised the same units
  question for its diffuse rays.

### Resolution

- `brdf::applyBRDF` reflects diffusion / pi of the direct irradiance. The ambient light is a radiance from all
  directions (irradiance pi times its value), so its part stays the diffusion times the ambient light.
- The box lights' cutoffs (`sampleBoxLight`, `lightPointDensity`) compare the reflected light, the irradiance / pi,
  so that they sample and skip the lights as before.
- `raytracerui`: every scene's lights and their emitters are times pi (`* Pi<Float>()`, or `lightScale` where a scene
  scales all its lights), the ambient lights not. Diffuse surfaces look as before; highlights, visible emitters and
  their reflections get their physical ratio, about 3 times brighter. The Cornell box's light: luminance 3 pi.
- Renders against `1e7933f` (all test scenes, Whitted and default, preview and full): the Dragon and Meshes scenes
  (diffuse only) identical but for rounding (at most 1 to 3 levels in Whitted); mean brightness +0.2 % (Meshes) to
  +7.5 % (Test Scene 1), Test Scene 2 +14 % (its plane's highlight of F0 0.5, a material of point 1 there) and the
  procedural scene +23 % (its spheres' highlights). The Cornell box's preview ray counters stay those of the
  regression block. The noise numbers of `DONE/rendering-distribution-noise.md` predate the brighter highlights.
- Tests: `ApplyBRDFTest::diffuseLightIsScaledByDiffusionOverPi`, `whiteSurfaceReflectsTheRadianceAroundIt` (radiance
  from the whole hemisphere, direct or ambient, reflects as itself), and
  `SceneShaderTest::whiteSurfaceUnderALightFillingItsHemisphereShowsTheLightsRadiance` (a box light of 2000 x 2000:
  irradiance pi, reflected radiance 1).

## 2. One specular BRDF for highlights and reflections

- Highlights (`SceneShader::sampleLighting`'s point light highlight, `sampleSphereLight`, `sampleBoxLight`,
  `weighedEmitterHighlight` in `Raytracer.cpp`) take Schlick's Fresnel of the specular channel (F0) times GGX.
  Reflections take `reflectanceCoefficient`: the larger of the indices' Fresnel and Schlick's of the specular channel
  for opaque surfaces, the indices' Fresnel alone for transmissive ones; `applyBRDF` multiplies it by the reflectance
  channel on top.
- So one surface reflects a light and any other object by two different laws:
    - Metals (`SceneMaterial::metal`: reflectance = specular = colour) reflect colour times F(colour), about colour
      squared (gold (1, 0.78, 0.34) reflects (1, 0.61, 0.12) at normal incidence), but their highlights show the
      colour.
    - The Cornell box's glass teapot (reflectance 0.1, specular 0.5, glass's indices) reflects 0.1 times glass's
      Fresnel (0.04 at normal incidence) but has highlights of F0 0.5.
    - The Cornell box's mirror sphere (reflectance = specular = 0.9) reflects 0.81.
  Defect 1 of the MIS work (a glossy ray's emitter part with specular 0) was a symptom.
- Physics: one microfacet BRDF; a light and a lit object in the same direction reflect alike.
- Fix: one Fresnel for the whole specular lobe, from the specular channel (opaque surfaces) or from the indices
  (dielectric interfaces). Decide what happens to the reflectance channel: drop it, or keep it as a weight on the
  whole lobe (at most 1, like OpenPBR's `specular_weight`), so highlights and reflections stay one BRDF. All scenes
  feed it constants (`ConstMaterialShader`).

### Resolution

- `brdf::SpecularFresnel`, built per hit in `Raytracer::trace`, is the one Fresnel reflectance of the specular lobe:
  Schlick's of the specular channel on an opaque surface, the indices' Fresnel at a transmissive one, times the
  reflectance channel as the lobe's weight, clamped to [0, 1] (OpenPBR's `specular_weight`; the channel stays). The
  point, sphere and box light highlights, the glossy rays' emitter highlights, the mirror reflection and each glossy
  ray (its microfacet's Fresnel) take it. A dielectric interface transmits 1 - weight * F; at a total internal
  reflection nothing, so a weight below 1 loses the rest there. The reflected and transmitted light carry their
  Fresnel weights, `applyBRDF` adds them.
- `raytracerui`: `SceneMaterial::metal` is weight 1, F0 the colour; the hand-written "reflectance = specular = x"
  materials (the Cornell box's rough mirror, the Procedural scene, Test Scene 2's plane) likewise; the Cornell box's
  teapot and Test Scene 1's glass sphere are glass of weight 1.
- Tests: `SpecularFresnelTest`; `RaytracerTest::lightsHighlightIsTheGlossyReflectionOfAnEmitterOfItsRadianceAndShape`
  (a box light's highlight against the glossy reflection of an emissive square, opaque and glass).

## 3. Exact dielectric Fresnel

- `brdf::fresnelReflectance` (both overloads), the shadow rays' `fresnelTransmission` (`SceneShader.cpp`) and
  `SceneMaterial::dielectric`'s F0 use Schlick's approximation. Its (1 - cos)^5 term doesn't vanish for R0 = 0: at
  an interface of equal indices it rises to 1 at grazing angles, where the exact Fresnel equations give about 0.
  Test Scene 1's air sphere (eta 1.0003, reflectance 0.1) reflects at its rim and transmits less there; an opaque
  surface with vacuum-to-vacuum indices, a reflectance and specular 0 would reflect at grazing angles.
- Fix: the exact unpolarized Fresnel equations for dielectrics, Rs = ((n1 cos_i - n2 cos_t) / (n1 cos_i + n2 cos_t))^2,
  Rp = ((n1 cos_t - n2 cos_i) / (n1 cos_t + n2 cos_i))^2, F = (Rs + Rp) / 2. `refractEta` already yields cos_t, and
  total internal reflection stays 1. Schlick stays for conductors until `DONE/illumination-metal-ior-data.md`. Rs and Rp
  are also what `illumination-polarized-spectral-enabler.md` (polarized Fresnel) and
  `illumination-dispersion-refraction.md` (per-wavelength indices) build on.

### Resolution

- `brdf::fresnelReflectance` (all overloads, also a new one of the cosine alone) takes the exact equations for
  unpolarized light; the shadow rays' transmission too, at the straight ray's angle on the outer side for both
  interfaces (reciprocity). Schlick stays for the specular channel of opaque surfaces (conductors); an F0 of 0 is no
  lobe there, so that Schlick's term doesn't reflect at grazing angles either.
- Tests: `FresnelReflectanceTest::itIsTheMeanOfTheSAndPPolarizedReflectances` (double-precision reference, glass,
  diamond and caesium from both sides), `equalIndicesReflectNothingAtAnyAngle`,
  `itIsTheSquaredIndexRatioAtNormalIncidence`, `itReflectsAllBeyondTheCriticalAngle`,
  `enteringLessDenseReflectsAsTheOppositeWayAtTheTransmittedAngle`.

## 4. Energy of the layers

- `applyBRDF` adds the diffuse term, the highlights and the reflection weighted by Fresnel without the diffuse
  giving way. A plastic (`SceneMaterial::plastic`: a diffuse colour, specular 0.04) reflects nearly all light
  specularly at grazing angles and still its full diffuse albedo: more than 1. A transmissive material with
  diffusion (the Cornell box's teapot, 0.02) adds it on top of reflection and transmission.
- Physics: light reflected by the dielectric coating doesn't reach the diffuse base, and light that leaves the base
  passes the coating again. Diffuse, specular and transmitted shares sum to at most 1.
- Fix: the diffuse base scaled by the light the specular lobe leaves, from its directional albedo at both
  directions (Kelemen and Szirmay-Kalos 2001; Kulla and Conty 2017, "Revisiting Physically Based Shading at
  Imageworks"); for a mirror coating 1 - F at both angles. Transmission and diffusion share what the coating
  transmits.

### Resolution

- `brdf::SpecularAlbedo`: tables of the GGX lobe's directional albedo E(mu, alpha) and its cosine-weighted mean,
  for Schlick's Fresnel (E_1, E_5) and for dielectric interfaces from either side (E_R, E_T), 32 x 32 (x 16 index
  ratios), computed once in parallel by VNDF samples before the first frame (about 25 ms per process).
- The diffuse base gets each light's light times 1 - E(mu_i) (per shadow ray for sphere and box lights), the ambient
  light and the diffuse rays' irradiance times 1 - E_avg, and reflects (1 - E(mu_o)) / (1 - E_avg) of it
  (`BRDFParameters::diffuseCoupling`). The indirect light takes the mean, not each ray's direction: the irradiance
  records are material-independent.
- A transmissive surface's diffusion and its transmission share what the lobe transmits (1 - diffusion passes), for
  camera and shadow rays alike; shadow rays take the lobe's weight as camera rays do
  (`ObjectShader::sampleReflectance`).
- Tests: `SpecularAlbedoTest` (mirror albedo is the Fresnel, rough albedo against a quadrature of the BRDF),
  `RaytracerTest::coatedWhiteSurfaceReflectsAtMostTheLightAroundIt` (white furnace at 0, 60 and 80 degrees),
  `transmissionSharesWhatTheLobeLeavesWithTheDiffusion`,
  `SceneShaderTest::diffuseBaseGetsWhatTheSpecularLobeLeavesAtTheLightsDirection`,
  `diffusingGlassLetsWhatItsDiffusionLeavesPass`.

## 5. Multiple scattering in microfacets

- GGX with Smith masking scatters once: light that a microfacet reflects onto another is lost. The loss grows with
  roughness (white furnace test, Kulla and Conty 2017). Rough metals and the frosted glass of the Dragon scene come
  out darker than they should. This was listed as a remaining approximation of the rough transmission work.
- Fix: an energy compensation lobe (Kulla and Conty 2017; Turquin 2019) from a table of the directional albedo
  E(mu, alpha) (and eta for dielectrics), computed at startup or embedded. Highlights, glossy reflections and rough
  transmission alike.

### Resolution

- Turquin 2019: highlights, glossy reflections, the glossy rays' emitter highlights and rough transmission take a
  factor at the view direction, 1 + F0 (1 - E_1) / E_1 on an opaque surface, 1 / (E_R + E_T) for both lobes of a
  dielectric interface (`SpecularFresnel::multipleScattering`); the diffuse coupling takes the compensated albedos.
  Glossy rays and rough transmission weigh their VNDF samples by the exact G2 / G1(V) (height-correlated, as the
  highlights and the tables), not G1 of their direction.
- Tests: `SpecularAlbedoTest::compensatedWhiteLobesReflectAllTheLight`,
  `RaytracerTest::roughWhiteConductorReflectsAllTheLightAroundIt` (0.88 without the compensation),
  `roughGlassPassesAndReflectsAllTheLightAroundIt` (0.47 without); the highlight integral tests include the factor.

## 6. Light falloff

- Point lights fall off as 1 / (c + l d + q d^2) (`SceneShader::attenuateDiffuseIntensity`,
  `LightInfo::attenuationFactors`, OpenGL's model). The Forms, Materials and Meshes scenes use (1, 0, 0), no falloff;
  `TestLightScene` uses (1, 0, 1), 1 / (1 + d^2). Sphere lights use (0, 0, 1).
- Physics: a point light's irradiance falls as 1 / d^2. A light that doesn't fall off is a distant light: a
  direction and an irradiance (soft shadows from its angular diameter, like the sun).
- Fix: inverse square for point and sphere lights; a directional light kind for distant lights. Decide whether
  `attenuationFactors` goes. The scenes' key and fill lights get re-tuned (see Scenes).

### Resolution

- `LightInfo::attenuationFactors` is gone: point and sphere lights fall off as the inverse square. Directional lights
  (`LightInfo::direction`, `angularRadius`): their emittance is the irradiance on a surface facing them; soft shadows
  from up to `sphereLightSamples` rays into the cone (`SceneShader::computeLitConeFraction`), the highlight widened
  by the cone (Karis 2013, without the normalization: no emitter).
- `raytracerui`: Forms and Meshes key and fill are directional lights; Materials' point lights (its wall behind the
  camera would block distant ones) with the intensities that light the chart's center as before; the test scenes'
  colored lights 8/9 of their intensities, their camera light a point light of 4.5 times (the same at the origin);
  the Lighting scene's RGB lights 0.6, the Procedural scene's lights 4 times.
- Tests: `SceneShaderTest::pointLightIrradianceFallsAsTheInverseSquareOfTheDistance`,
  `directionalLightIrradianceIsItsEmittanceTimesTheCosine`, `directionalLightCastsSoftShadowsOfItsAngularSize`.

## 7. Sphere lights at the horizon

- A sphere light's diffuse light is the shadow rays' lit fraction times the Lambert cosine at the sphere's center
  times the falloff (`SceneShader::sampleSphereLight`, `computeLitSphereFraction`). That is exact for a sphere fully
  above the horizon. Where the horizon cuts it, the cosine at the center underestimates, and a center below the
  horizon gives no light at all (`isNegative(dotv(L, surfaceNormal))` returns) although part of the sphere is above.
  Measured (from `DONE/rendering-cornell-box-area-light.md`): radius 0.5 at a horizontal distance of 1, center height
  above the horizon: 0.3 gives 0.95 of the exact irradiance, 0.1 gives 0.59, 0 gives 0 (exact 0.091), -0.2 gives 0
  (exact 0.028); radius 0.5 at (0.6, 0.2) gives 0.79. `SceneShaderTest::sphereLightIrradianceIsExactAboveTheHorizon`
  covers the exact part. A horizon-clipped irradiance would also let sphere lights drop `attenuationFactors` (5).
- Fix: the form factor of a sphere cut by the horizon (Snyder 1996, "Area light sources for real-time graphics";
  Lagarde and de Rousiers 2014, "Moving Frostbite to PBR"); its cap sampling (`SphereLightCap`) then has to cover
  the part above the horizon. Also consider weighing each shadow ray by its own cosine per density (as the
  highlight does) instead of the lit fraction times the unshadowed irradiance, which treats all visible points of a
  partly shadowed light alike.

### Resolution

- `SceneShader::pointLightIncidence` takes a sphere light's exact form factor where the horizon cuts it (Lagarde and
  de Rousiers 2014's formula); it lights while any part is above the horizon. The shadow rays weigh each ray by its
  cosine per density (ratio estimator, as box lights), points below the horizon not at all; without samples the one
  ray goes to the middle of the part above the horizon. `lightPointDensity` samples the same cases.
- Tests: `SceneShaderTest::sphereLightIrradianceIsExactWhereTheHorizonCutsIt` (the measured placements above against
  numeric integration, with shadow rays and with one), `lightPointDensityOfASphereLightIsItsCapsDensity`.

## 8. Box light emitters

- `addBoxLight` (`raytracerui`, `SceneObjects.cpp`) gives the emitter box `SceneMaterial::emissive(radiance)` on all
  six faces, while `LightInfo::emittingFaces` lets only some faces emit (the Cornell box's ceiling panel downwards,
  the Showcase's softbox to the front). A direct view or a mirror shows the other faces glowing (the softbox's back
  in the Showcase's chrome sphere, the ceiling light's 1 cm sides in the Cornell box's mirrors). A glossy ray that
  hits one of them returns black (`Raytracer::trace`'s emitter branch), not the face's material.
- Fix: an emitter emits only where its light does: the emittance per face (a shader masking the box's faces, or the
  emitter taking its emittance from its `LightInfo`), the other faces with a plain material.

### Resolution

- `BoxFacesShader` (one value on a box's faces of a mask, `LightInfo::faceBit`'s bits, another elsewhere):
  `addBoxLight`'s emitter emits from the light's emitting faces only, its other faces are a light grey matte housing.
  An emitter is its light only where it emits (`ObjectShader::emitsAt`): glossy and diffuse rays shade it elsewhere.
- Tests: `BoxFacesShaderTest`, `RaytracerTest::glossyRaysSeeTheMaterialOfAnEmittersFacesThatDontEmit`.

## 9. Dragging a light

- The Light interaction mode (key 3; `WindowsRaytracerUI.cpp`, `DragTypes::Light`) moves the last `LightInfo` only:
  the Cornell box's box light, the Lighting scene's orange sphere light. Its emitter stays and glows where the light
  was; since the MIS work, `SceneShader::lightPointDensity` ignores an emitter off its light.
- Fix: move the light's emitter with it (the scene object whose `ObjectShader::getEmittedLight()` is the light),
  through `Raytracer::enqueueWork`.

### Resolution

- `Scene::translateLight` moves a light with its emitters (the scene objects whose `ObjectShader::getEmittedLight()`
  is the light) and rebuilds the scene graph when an emitter moved: an emitter dragged out of the culling tree's
  bounds would vanish otherwise. A directional light doesn't move.
- Light mode enqueues that through `Raytracer::enqueueWork`, no longer changing the light on the UI thread during a
  render. Enqueued work replaces work still pending, so each drag step carries the drags' whole offset and the worker
  moves the light by the part it hasn't applied yet: no step gets lost.
- Renders of all scenes (default and Whitted) are byte-identical: nothing drags a light there.
- Tests: `SceneTest` (the light and its emitter move, the tree follows, the other light, its emitter and the objects
  stay, a directional light doesn't move); without the rebuild the emitter isn't found at its new place.

## 10. Upsampled reflectances above 1

- `SpectralContext::fromRGB` (Smits' basis, `spectral::rgbToSpectrum`) upsamples white (1, 1, 1) to 1.06 at every
  wavelength (1.060 to 1.063 at the 16 hero wavelengths of a 4 x 4 pixel; `SmitsTest` allows 1 +- 0.1). As a light's
  emittance that's a scale; as a diffusion, reflectance or specular colour it reflects 106 % of the light. A white
  surface gains 6 % at every bounce: the Cornell box's walls (diffusion 1) light the room by more than they get, and
  `RaytracerTest::hitsOfDiffuseRaysKeepTheAmbientLight` allows for it. Found with
  `DONE/rendering-diffuse-interreflection.md`.
- Physics: a reflectance lies within [0, 1] at every wavelength.
- Fix: upsample reflectances so that white is 1 and no wavelength exceeds it (pbrt-v3 scales its Smits reflectance
  spectra by 0.94 and clamps them), lights as now; check both against the display white.

### Resolution

- `spectral::rgbToReflectance` (`SpectralContext::reflectanceFromRGB`): Smits' spectrum times the reciprocal of its
  white's largest sample (0.941), clamped to [0, 1]. White is 0.997 to 1 at every wavelength; no RGB value up to 1
  exceeds 1, since the other basis spectra peak lower than white. The diffusion, reflectance and specular channels
  take it (`ObjectShader::shade`, the shadow rays' `interfaceTransmission`); emittances, backgrounds and absorption
  lengths upsample as before.
- Every scene renders 2 to 4 % darker (mean display value, default and Whitted alike); the Cornell box's counters
  changed with the dimmer rays (root `CLAUDE.md`).
- The display white: a white surface under D65 displays as equal sRGB channels at the illuminant's luminance
  (`SmitsTest::whiteReflectanceUnderD65LooksWhite`). An RGB light of (1, 1, 1) doesn't: Smits' white is flat
  (illuminant E), sRGB-linear (1.28, 1.01, 0.97): section 12.
- Tests: `SmitsTest::reflectancesStayWithinZeroAndOne`, `whiteReflectanceIsAboutOne`,
  `SpectralContextTest::reflectanceFromRGBMatchesSpectralRgbToReflectance`. The tests that allowed for white's 1.06
  expect the physical values (`hitsOfDiffuseRaysKeepTheAmbientLight`,
  `transmissionSharesWhatTheLobeLeavesWithTheDiffusion`, `diffusingGlassLetsWhatItsDiffusionLeavesPass`); the furnace
  tests take white instead of 0.94.

## 11. The firefly clamp

- `raytracerui` limits each glossy ray's radiance to 4 (`GLOSSY_CLAMP`, `spectral::limitPeak` in
  `traceGlossyReflection`; the library's default 0 is off). That removes energy, a bias that more samples don't
  remove (darker glossy reflections of bright objects); the noise measurements' references use `--glossy-clamp=0`.
  Rough transmission doesn't clamp.
- Since `DONE/rendering-diffuse-interreflection.md` it limits each diffuse ray too, where walls next to a light are
  brighter than 4. Measured 2026-11-24 in the Cornell box (full renders without adaptive sampling, against unclamped
  references): ceiling -2.8 % clamped against -1.1 % unclamped, rough mirror -2.6 against -0.8 %; the clamp halves
  their noise (ceiling 4.01 against 9.01).
- Fix: measure the fireflies without the clamp now that MIS covers the area lights (and the multiple scattering is
  compensated); default off, or documented as the one biased option.

### Resolution

The clamp stays at 4, documented as a biased estimator with its measured darkening (the user's choice, 2026-11-25;
`main.cpp`, `RaytraceBaseParameters::glossyClamp`, `sources/raytracerui/CLAUDE.md`). Renders unchanged.

Measured 2026-11-25 at `89cca2d` (after dragging a light, before the upsampled reflectances) with the method of
`DONE/rendering-distribution-noise.md` (section 1; 4 seeds, the defaults: adaptive sampling at 2/255, irradiance
caching, denoised previews), against references with `--full-render --super-sampling=7 --glossy-clamp=0
--adaptive-rounds=0 --irradiance-caching=0` (2 seeds; their own noise per seed in the last column). Noise / shift
against the references, full renders:

| Crop                 | Clamp 4       | Clamp 16      | No clamp       | Reference |
|----------------------|---------------|---------------|----------------|-----------|
| Cornell rough mirror | 1.93 / -2.5 % | 3.93 / -1.1 % | 3.94 / -1.1 %  | 2.77      |
| Cornell teapot       | 1.80 / -1.9 % | 3.52 / -0.5 % | 3.53 / -0.5 %  | 2.66      |
| Cornell ceiling      | 1.29 / -3.2 % | 3.10 / -2.6 % | 3.10 / -2.6 %  | 3.69      |
| Cornell back wall    | 0.38 / -0.9 % | 0.76 / -0.8 % | 0.76 / -0.8 %  | 1.74      |
| Cornell box side     | 1.25 / -0.2 % | 1.82 / -0.0 % | 1.82 / -0.0 %  | 1.30      |
| Showcase bunny       | 1.72 / -1.0 % | 2.48 / -0.5 % | 3.00 / -0.3 %  | 2.19      |
| Showcase dragon      | 4.27 / -7.6 % | 8.97 / -3.8 % | 11.74 / -1.6 % | 9.67      |
| Showcase floor       | 3.23 / -3.9 % | 6.32 / -2.3 % | 8.41 / -1.1 %  | 6.20      |
| Materials metals     | 1.93 / -0.5 % | 2.44 / -0.3 % | 3.07 / -0.3 %  | 2.58      |

Previews (denoised): Cornell rough mirror 1.96 / -3.1 % clamped against 3.64 / -2.7 % unclamped, teapot 3.93 / -2.3
against 6.13 / -1.4, ceiling 1.28 / -2.8 against 2.17 / -2.6, Showcase dragon 6.73 / -8.7 against 11.46 / -6.0,
floor 1.93 / -4.6 against 5.35 / -3.2, metals 3.99 / -2.0 against 4.37 / -1.9. Render times don't change (full
renders: Cornell box 8.4 / 8.0 / 8.0 s, Showcase 14.7 / 15.1 / 15.5 s).

- Without the clamp the renders show speckles: caustic paths (a diffuse or glossy ray to a mirror or glass, on to a
  light's emitter) on the Cornell box's ceiling and rough sphere, glitter around the Showcase's glass dragon. MIS
  doesn't cover them (it weighs the highlights of area lights); the references show the same glitter, finer.
- Clamp 16 equals no clamp in the Cornell box (no ray exceeds it) and halves the Showcase's darkening.
- What the clamp leaves of the shift (-2.6 % on the ceiling, -1.1 % on the mirror) comes from the irradiance cache
  and the display transform (`DONE/rendering-distribution-noise.md`): the references have neither cache nor noise.

## 12. The white of RGB lights

- Found with the upsampled reflectances (`DONE/rendering-physical-material-model.md`, section 10): RGB emittances and
  backgrounds (`SpectralContext::fromRGB`, `EmitterSPD`'s `EmitterKind::RGB`, `RGBBackgroundShader`,
  `EnvironmentShader`) take Smits' reflectance basis, whose white is flat: illuminant E, not D65, the white of sRGB.
  An RGB (1, 1, 1) light or background pixel displays as sRGB-linear (1.28, 1.01, 0.97) (`xyzToDisplayRGB` has no
  chromatic adaptation): warm. A white surface under D65 (`LightInfo::d65`) displays white
  (`SmitsTest::whiteReflectanceUnderD65LooksWhite`). Most scene lights are RGB (`addSphereLight`, `addBoxLight`,
  the Lighting scene's coloured lights), as are the environment textures.
- Physics: an sRGB colour's white is D65; an RGB light of (1, 1, 1) should display as that white.
- Fix: upsample RGB lights and backgrounds by an illuminant basis (pbrt-v3's `RGBIllum2Spect` tables, Smits'
  spectra under D65), so that their white is D65 at the brightness of today's; then re-check the scenes' light
  colours (tuned by eye under the warm white).

### Resolution

- `spectral::rgbToIlluminant` (the user's go, 2026-11-25): Smits' spectrum times D65 (`SmitsBasis::illuminant`),
  scaled so that white has luminance 1: an RGB light is what an sRGB surface of its colour reflects under D65, white
  displays as sRGB (1, 1, 1), values above 1 scale it unclamped. `SpectralContext::fromRGB` and `spectral::fromRGB`
  take it (RGB emittances, `EmitterSPD`'s RGB lights, backgrounds, environment textures, the ambient light); absorption
  lengths keep Smits' spectra (`absorptionLengthsFromRGB`). Simpler than pbrt-v3's illuminant tables, with the same
  white.
- Brightness: luminance 1 for white instead of the 1.06 of Smits' white, so that `LightInfo`'s calibration holds
  exactly (`d65(X)` has the luminance of RGB (X, X, X)); the user kept it, without scaling the scenes' lights back
  up (2026-11-25). Scenes with RGB lights render up to 5 % darker (mean display
  value: Cornell box 68.5 -> 65.0, Showcase 77.5 -> 75.5, Lighting 90.6 -> 88.3, Procedural 45.7 -> 43.7) and lose
  their warm cast; the Meshes scene (D65 lights only) is byte-identical.
- Tests: `SmitsTest::rgbLightOfWhiteDisplaysAsSRGBWhite`, `rgbLightDisplaysAsItsColour` (the Cornell box's warm white
  within 3 %), `LightInfoTest::rgbWhiteLightIsD65`.

## 13. Scenes

- After the specular lobe and the falloff (done) the scenes' lights and hand-written materials need re-tuning: the
  Cornell box (its glass teapot as `SceneMaterial::dielectric`, its mirror sphere, the box light's radiance at
  exposure 0), Test Scenes 1 and 2, the Dragon scene, and the test scenes' key and fill lights. Keep each scene's look
  where it was physical.
    - Done with the points (see the done file): the reflectance channel as the lobe's weight in every scene (metals,
      the rough mirror, the Procedural scene, Test Scene 2's plane), the teapot and Test Scene 1's glass sphere as
      glass of weight 1, every light re-tuned for the inverse-square falloff; the teapot as
      `SceneMaterial::dielectric` (`2eee33e`, without its diffusion of 0.02).
    - Open: the box light's radiance at exposure 0; a look review of Test Scenes 1 and 2 (their water sphere and
      diamond lost the highlights of F0 0.9 and 0.95) and of the Dragon and test scenes' backdrops (darker by the
      falloff of the camera light, now a point light at the camera). All scenes render 2 to 4 % darker since the
      upsampled reflectances (`08959a6`), those with RGB lights up to 5 % more since their white became D65 of
      luminance 1 instead of Smits' warm 1.06 (`b634e2a`); the light colours were tuned by eye under that warm white.
- The Cornell box regression block in the root `CLAUDE.md` follows each point (last: `b634e2a`).

### Resolution

- The look review: the user found every scene fine as it renders after `b634e2a` (2026-11-25), the Cornell box's box
  light at exposure 0, Test Scenes 1 and 2 and the darker backdrops included. The scenes' lights stay as they are,
  also at the luminance 1 of RGB white (section 12).

## 14. A directional light at the horizon of an infinite plane

- Found with the falloff: a directional light exactly at the horizon of an infinite plane is blocked by it: the
  plane's rotation rounds (cos 90 degrees is -4.4e-8), so the parallel shadow ray meets it 2e7 away, within the
  infinite reach of a directional light's shadow rays. The test scenes' camera light became a point light instead;
  a fix would clamp such hits (`Plane`, `SplittingPlane`) or end the rays at the scene's extent.

### Resolution

- The test scenes' camera light was a directional light along the view, at the horizon of Test Scene 1's floor (a
  plane rotated by -90 degrees). The root cause is the rotation: `vectorization::rotate` took cos and sin of the
  angle in radians, and cos(90 degrees) rounds to -4.4e-8. It takes whole quarter turns off in degrees now, so
  multiples of 90 degrees rotate exactly and the floor's normal doesn't tilt; parallel shadow rays never meet a plane
  (an infinite distance is out of reach). Clamping hits or ending the rays at the scene's extent wasn't needed.
- Test Scene 2 got a directional light at its checker plane's horizon (the user's suggestion), lighting the sphere
  from the side (`4bd2089`). Its plane isn't rotated, so the light reached the sphere before the fix too.
- Renders: the Cornell box and Test Scene 2 byte-identical; the scenes with rotated objects differ in scattered edge
  pixels (up to 4447 in the Procedural scene), their means unchanged.
- Tests: `m_f32_4x4_FunctionsTest::rotateByQuarterTurnsIsExact`, `rotateBetweenQuarterTurnsKeepsTheAngle`,
  `RaytracerTest::aFloorDoesNotShadowADirectionalLightAtItsHorizon` (0 before the fix).

## Approximations that stay

Near-physical and documented, not part of this item:

- Whitted-style transport: shadow rays pass straight through transmissive objects (Fresnel and Beer-Lambert, no
  caustics), point lights are delta lights.
- One bounce of diffuse interreflection, the ambient light stands in for the further bounces
  (`DONE/rendering-diffuse-interreflection.md`).
- The diffuse base's coupling to the specular lobe takes the indirect light (ambient light, diffuse rays, irradiance
  records) as coming from all directions alike (1 - E_avg), not by each ray's direction; a lobe weight below 1 loses
  the rest at a total internal reflection; Turquin's compensation (not Kulla and Conty's reciprocal lobe).
- Schlick for conductors until `DONE/illumination-metal-ior-data.md`.
- The near-mirror limits (`MirrorRoughness`), the smooth surface's total reflection for rough glass
  (`DONE/rendering-distribution-noise.md`).
- Irradiance caching's interpolation and the denoising of previews, `raytracerui`'s defaults: estimators whose error
  the measurements bound, not a lighting model (`DONE/rendering-distribution-noise.md`, section 8). Many-light
  sampling is unbiased. The firefly clamp (`GLOSSY_CLAMP` 4) as well: it darkens caustics and glossy reflections of
  lights by up to 6 percentage points more than unclamped (section 11).

## Constraints

- Whitted renders may change where a fix changes the model (see Motivation). Images stay deterministic.
- One commit per point, each with renders of all test scenes before and after (Whitted and default), and the
  change explained.
- New code follows `DONE/simd-scalar-hot-paths.md`: vector operations, no scalar fallbacks.

## Related backlog items

- `DONE/rendering-cornell-box-area-light.md`: the sphere lights at the horizon, the box light emitters and dragging a
  light (all done) came from its open points
- `DONE/illumination-metal-ior-data.md`: conductor Fresnel from n and k; builds on the one specular BRDF (done: the
  specular channel gives metals F0, Schlick)
- `DONE/rendering-diffuse-interreflection.md`: diffuse rays instead of the ambient light, in the units of section 1;
  the upsampled reflectances (section 10) came from it
- `illumination-dispersion-refraction.md`, `illumination-polarized-spectral-enabler.md`: build on the exact Fresnel
  equations (done: `brdf::fresnelReflectance`'s Rs and Rp)
- `DONE/rendering-distribution-noise.md`, section 6: where these gaps were found

## Key files

- `sources/raytracing/src/raytracing/shading/brdf/apply_brdf.cpp`, `fresnel_reflectance.cpp`, `ggx.cpp`
- `sources/raytracing/src/raytracing/shading/SceneShader.cpp`, `SphereLightCap.cpp`, `BoxLightFaces.cpp`
- `sources/raytracing/src/raytracing/Raytracer.cpp` (`trace`, `traceGlossyReflection`, `weighedEmitterHighlight`)
- `sources/raytracerui/src/tests/SceneMaterial.cpp`, `SceneObjects.cpp`, the scenes
- `sources/raytracerui/src/main.cpp`
- `sources/vectorization/src/vectorization/m_f32_4x4/functions.cpp` (`rotate`)

## Commits

- `982437d` fix(raytracing): divide the diffuse reflection by pi (Lambert)
- `7fbbdb8` fix(raytracing): one Fresnel reflectance for the whole specular lobe
- `1d52c65` fix(raytracing): the exact Fresnel equations at dielectric interfaces
- `3adc2f1` fix(raytracing): couple the diffuse base to the specular lobe above it
- `c50bdac` fix(raytracing): compensate the multiple scattering between microfacets
- `25d529b` fix(raytracing): inverse-square falloff and directional lights
- `dd40dd8` fix(raytracing): light by a sphere's exact form factor where the horizon cuts it
- `6907afe` fix(raytracing): a box light's emitter emits from the light's faces only
- `89cca2d` fix(raytracerui): Light mode moves an area light with its emitter
- `08959a6` fix(raytracing): upsample reflectances within [0, 1], white at 1
- `d04d62a` docs(raytracerui): document the firefly clamp's measured bias
- `2eee33e` refactor(raytracerui): the Cornell box's teapot as SceneMaterial::dielectric
- `b634e2a` fix(raytracing): upsample RGB lights as sRGB colours under D65
- `4bd2089` feat(raytracerui): a directional light at Test Scene 2's plane horizon
- `50521b5` fix(vectorization): rotate by multiples of 90 degrees exactly
