# Checked casts and searches per ray

The whole item: its last part, the lookups per hit in `Raytracer`, was measured and closed as not worth it.

## Motivation

`CLAUDE.md`'s performance rules say: nothing per ray, hit or sample that reads as the tidy choice and pays for it,
checked casts and linear searches among them; "each of these cost 1 to 5 % of a scene". The code review of 2026-12-22
(`code-review.md`, S4) found four that are left in `Raytracer.cpp`, each on a path that only some scenes take:

- `Raytracer::trace`: `dynamic_cast<const SceneObject*>(&objectShader)` for the pass index, once per pixel (the
  middle sub-sample's primary ray, `Raytrace::passIndex`). The hit's `SceneIntersection::object` is the object
  already; a few lines above, the same function takes the shader by `static_cast` after an assert.
- `scatteringGroupOf`: `dynamic_cast<const ObjectShader*>` per hit on a surface with subsurface scattering (the
  profile's probe rays and the walks start with it).
- `mediumMaterialOf`: the same cast per group member and per crossing of a probe ray or a walk (`mediumCrossing`,
  `insideAnother`: 10 to 100 probe rays per walk), followed by `ObjectShader::getGroupMaterial`'s search for the
  group among the object's materials.
- `SceneShader::lightIndexOf(*emittedLight)`: a linear search over the lights' addresses per hit on the glowing
  object of a light that isn't RGB or has a measured gel (lamps, bands, sky suns), although the emitter's shader
  could keep its light's index (set once, as `CLAUDE.md` asks: "the hit's own light by its index"). The Procedural
  scene has 343 lights, the Lamps scene's twelve niches are lit by such lights.

### Resolution

- **The pass index** is `ObjectGeometry`'s (`getPassIndex`, `setPassIndex`, moved from `SceneObject`, which inherits
  them): `Raytracer::trace` reads it from the hit's shader without a cast. An object that is no `SceneObject` (the
  tests') writes its 0 now, where it wrote nothing: the map's value for none.
- **The scattering group's members** are `ObjectShader::ScatteringMember`: the object and which of its materials is
  the group's, which `SceneCompiler::updateScatteringGroups` resolves once the objects know their groups
  (`getGroupMaterial`, as the crossings did, so the same material also for an object with two materials in the
  group). `mediumCrossing` and `insideAnother` read it; `mediumMaterialOf` is gone. `scatteringGroupOf` takes the
  hit's shader by `static_cast` after an assert, as `trace` does.
- **The light's index** is `LightInfo::index` (`NoIndex` by default), which `SceneCompiler` sets where it puts a
  light among the scene's (`rebuild`, `updateLight`: the light assigned in place gets it again).
  `SceneShader::lightIndexOf` checks it (in range, and that light at its place) and searches as before where it
  isn't set or stale: lights that tests push into a scene, a light that isn't the scene's. `lightPointSampler`
  (a glossy ray that finds an emitter) gains from it too.
- Tests: `SceneCompiler_test` (the members' materials of a group with a CSG operand's material; the lights' indices,
  a stale one, a foreign light). 1217 raytracing, 264 scenemodel and 61 UI tests pass in the release, high-precision
  and clang-release builds.
- Images and counters byte-identical against the build before: Cornell box, Lighting, Showcase, Scattering, Lamps,
  Form Lights, Neon, Procedural (previews).
- The time: nothing to measure, as `DONE/rendering-runtime-support-costs.md`'s profile said (none of the four was
  in its samples). Paired runs (both builds at once, one thread each on a P-core of its own, swapped every round,
  6 rounds, the CPU times' ratios, median and mean): Scattering 0.989 and 0.993, Lamps 0.997 and 0.998, Cornell box
  0.997 and 0.997, Procedural 1.003 and 1.003; the rounds scatter by 1 to 3 %. No sampling profile was taken for
  it.

## What a hit knows, looked up again per light (`code-review.md`, F1)

- `SceneShader::sampleLighting` computes `fresnel.reflects()` (two horizontal maxima over the wavelengths) and the
  multiple scattering's compensation at the view direction (`fresnel.multipleScattering(NoV, roughness)`: a lookup
  in `SpecularAlbedo`'s tables, a division), and each of the area lights' functions does so again per light of the
  hit (`sampleEnvironmentLight` and the three others that begin with `glossy = fresnel.reflects() && ...`).

### Resolution

- **`reflects()`** is a flag of the lobe, set where it is built (`SpecularFresnel`'s constructor, which every
  factory goes through; `reflecting`): the hit's lights asked, and `diffuseShareOf` for each of their samples.
- **The compensation** is the hit's: `sampleLighting` looks it up once and hands it to `sampleSphereLight`,
  `sampleBoxLight`, `samplePatchLight`, `sampleSurfaceLight` and `sampleEnvironmentLight` (1 for a mirror's
  roughness, as they had it: `areaCompensation`), as `addPointLight` and `addOpeningRest` took it already. Their
  cosine was the same one (`dot` of `Float3` is `dot3` of `Float4`), so the values are bit for bit what they were.
- Images and counters byte-identical against the build before: Cornell box, Lighting, Showcase, Light Shapes, Form
  Lights, Spots (previews). 1226 raytracing tests pass in the release, high-precision and clang-release builds, 99
  shading and 264 scenemodel tests in the release build.
- The time, in paired runs (both builds at once, one thread each on a P-core of its own, swapped every round, the
  CPU times' ratios, median and mean). Previews, 6 to 8 rounds: Light Shapes 1.000 and 0.997, then 1.003 and 1.003,
  Spots 1.000 and 1.006, Form Lights 1.000 and 0.997, Cornell box 0.986 and 0.992, Showcase 0.995 and 0.993,
  Lighting 0.965 and 0.964, then 1.000 and 1.007: nothing beyond the rounds' scatter of 1 to 4 %. Full renders, 4
  rounds: Lighting 0.987 and 0.985 (every round below 1), Light Shapes 0.998 and 0.994. No sampling profile was
  taken for it.

## The lookups per hit in `Raytracer` (closed: not worth it)

- `Raytracer` looks the cell that `SceneShader::sampleLighting` takes the compensation from up a second, third and
  fourth time: for the diffuse coupling (`directionalAlbedo`), the glossy reflection and the rough transmission
  (`multipleScattering`). `SpecularAlbedo`'s header gives 14 ns for 8 cosines against 32 to 50 one by one: about
  5 ns per lookup, against a hit's shadow and glossy rays. The lights' lookups, once per area light of a hit,
  weren't measurable in previews and were, with `reflects()` per sample, 0.2 to 1.3 % of two full renders
  (`DONE/rendering-per-ray-lookups.md`); these are once per hit.

- One lookup for the albedo and the compensation at the view direction (`SpecularAlbedo::schlick` returns both),
  kept with the hit (members of `BRDFParameters`). The three places take the cosine each their own way
  (`abs(smoothedNdotI)`, the lobe's `viewCosine()` with the normal turned to the viewer, `dot3(N, V)`): one value
  for all needs them bit for bit the same, or the images compared within rounding. Only if a profile shows the
  lookups.

### Resolution

Measured, not built: counters at the three lookups in a temporary build (removed again), per render, with the
hits (`applyBRDF`'s set-up) and the render's CPU time:

| Render | Hits | Coupling | Glossy | Rough | CPU time | Lookups at 5 ns |
|---|---|---|---|---|---|---|
| Cornell box, preview | 3.9 M | 0.19 M | 0.51 M | 0 | 9.9 s | 0.04 % |
| Lighting, preview | 1.0 M | 0 | 0 | 0 | 4.3 s | 0 |
| Showcase, preview | 2.7 M | 0.73 M | 1.28 M | 0 | 10.4 s | 0.10 % |
| Materials, preview | 2.5 M | 0.15 M | 0.55 M | 0.03 M | 5.1 s | 0.07 % |
| Shading, preview | 0.8 M | 0.21 M | 0.27 M | 0 | 5.4 s | 0.04 % |
| Light Shapes, preview | 1.1 M | 0 | 0 | 0 | 7.9 s | 0 |
| Cornell box, full render | 47.1 M | 2.5 M | 6.7 M | 0 | 96.5 s | 0.05 % |
| Showcase, full render | 46.8 M | 11.7 M | 24.8 M | 0 | 155.8 s | 0.12 % |

All three lookups together are at most 0.12 % of a render at `SpecularAlbedo`'s 5 ns each (0.5 % if a call cost four
times that), and one shared lookup would save a part of it: far below what paired runs resolve (1 to 4 % of scatter
per round), for a change that touches the cosines of three places and the images' bytes with them. Closed.

## Commits

- `48955895` refactor: no checked casts or searches per ray: the pass index with ObjectGeometry, a scattering group's members with their materials (ObjectShader::ScatteringMember, resolved as the scene model builds the group), a light's index with the light (LightInfo::index, checked by SceneShader::lightIndexOf, which searches where it isn't set); images and counters byte-identical, the time within the noise of paired runs
- `85e7db3a` refactor: a hit's specular terms once for its lights: SpecularFresnel::reflects() a flag set where the lobe is built (the lights and each of their samples asked: two horizontal maxima), the multiple scattering's compensation looked up by sampleLighting and handed to the sphere, box, patch, surface and environment lights' functions (each looked it up again); images and counters byte-identical, previews within the noise of paired runs, full renders 0.2 to 1.3 % less CPU time
