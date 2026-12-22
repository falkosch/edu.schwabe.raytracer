# Checked casts and searches per ray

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

And what a hit knows already, looked up again per light (`code-review.md`, F1):

- `SceneShader::sampleLighting` computes `fresnel.reflects()` (two horizontal maxima over the wavelengths) and the
  multiple scattering's compensation at the view direction (`fresnel.multipleScattering(NoV, roughness)`: a lookup
  in `SpecularAlbedo`'s tables, a division), and each of the area lights' functions does so again per light of the
  hit (`sampleEnvironmentLight` and the three others that begin with `glossy = fresnel.reflects() && ...`); `Raytracer`
  looks the same table cell up a third and fourth time for the diffuse coupling (`directionalAlbedo`), the glossy
  reflection and the rough transmission. `SpecularAlbedo`'s header gives 14 ns for 8 cosines against 32 to 50 one by
  one: about 5 ns per lookup, against an area light's thousands of cycles.

## Scope

- Measure before and after, as the performance review asks: a sampling profile's share of `__RTDynamicCast` and of
  the search in the Scattering scene (profile and random walk), Lamps, Neon and Form Lights (glowing objects of
  banded lights), previews and full renders; paired runs for differences of a few percent.
- The pass index from `SceneIntersection::object` (an `ObjectGeometry` that knows its pass index, or the
  `SceneObject` through a `static_cast` with the assert the function has).
- The scattering group's members as what the crossings need (`const SceneObject*` with the material's index
  resolved when the group is set, `ObjectShader::setScatteringGroup`), so that neither a cast nor a search runs per
  crossing.
- The emitter's light index kept with the emitter (`SceneShader::setLightEmitter` knows it), read from the hit's
  shader; mind lights removed and added (`SceneCompiler` rebuilds the lights' order).
- The hit's `reflects` and compensation handed to the lights' functions (they take the `SpecularFresnel` by
  reference; a small struct of the hit's view terms beside it, or members of `BRDFParameters`), and one lookup for
  the albedo and the compensation at the view direction (`SpecularAlbedo::schlick` returns both). `reflects()` as a
  flag set when the lobe is built. Only if the profile shows them: Light Shapes, Form Lights and Spots have the most
  area lights per hit.

## Constraints

- Images byte-identical, counters unchanged (the three check renders, and Scattering, Lamps, Form Lights).
- Debug builds keep an assert where a `static_cast` replaces a `dynamic_cast`.

## Key files

- `sources/raytracing/src/raytracing/Raytracer.cpp` (`trace`, `scatteringGroupOf`, `mediumMaterialOf`,
  `mediumCrossing`, `insideAnother`)
- `sources/raytracing/src/raytracing/shading/SceneShader.cpp` (`lightIndexOf`, `setLightEmitter`, `sampleLighting`
  and the lights' functions), `ObjectShader.cpp` (`getGroupMaterial`, `setScatteringGroup`)
- `sources/raytracing/src/raytracing/shading/brdf/SpecularFresnel.cpp` (`reflects`, `multipleScattering`,
  `directionalAlbedo`)
- `sources/raytracing/include/raytracing/geometry/ObjectGeometry.h`, `scene/SceneObject.h`
