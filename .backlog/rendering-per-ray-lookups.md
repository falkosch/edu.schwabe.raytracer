# Checked casts and searches per ray

## Motivation

The four checked casts and searches per ray that the code review of 2026-12-22 found in `Raytracer.cpp`
(`code-review.md`, S4) are gone: `DONE/rendering-per-ray-lookups.md`. Open is what a hit knows already, looked up
again per light (`code-review.md`, F1):

- `SceneShader::sampleLighting` computes `fresnel.reflects()` (two horizontal maxima over the wavelengths) and the
  multiple scattering's compensation at the view direction (`fresnel.multipleScattering(NoV, roughness)`: a lookup
  in `SpecularAlbedo`'s tables, a division), and each of the area lights' functions does so again per light of the
  hit (`sampleEnvironmentLight` and the three others that begin with `glossy = fresnel.reflects() && ...`); `Raytracer`
  looks the same table cell up a third and fourth time for the diffuse coupling (`directionalAlbedo`), the glossy
  reflection and the rough transmission. `SpecularAlbedo`'s header gives 14 ns for 8 cosines against 32 to 50 one by
  one: about 5 ns per lookup, against an area light's thousands of cycles.

## Scope

- Measure before and after, as the performance review asks: a sampling profile's share of the lookups, previews
  and full renders; paired runs for differences of a few percent.
- The hit's `reflects` and compensation handed to the lights' functions (they take the `SpecularFresnel` by
  reference; a small struct of the hit's view terms beside it, or members of `BRDFParameters`), and one lookup for
  the albedo and the compensation at the view direction (`SpecularAlbedo::schlick` returns both). `reflects()` as a
  flag set when the lobe is built. Only if the profile shows them: Light Shapes, Form Lights and Spots have the most
  area lights per hit.

## Constraints

- Images byte-identical, counters unchanged (the three check renders, and Light Shapes, Form Lights, Spots).

## Key files

- `sources/raytracing/src/raytracing/Raytracer.cpp` (the diffuse coupling, the glossy reflection, the rough
  transmission)
- `sources/raytracing/src/raytracing/shading/SceneShader.cpp` (`sampleLighting` and the lights' functions)
- `sources/raytracing/src/raytracing/shading/brdf/SpecularFresnel.cpp` (`reflects`, `multipleScattering`,
  `directionalAlbedo`)
