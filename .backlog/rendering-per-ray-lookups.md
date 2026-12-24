# Checked casts and searches per ray

## Motivation

The four checked casts and searches per ray that the code review of 2026-12-22 found in `Raytracer.cpp`
(`code-review.md`, S4) are gone, and so is what a hit's lights looked up again per light (F1: `reflects()`, the
multiple scattering's compensation): `DONE/rendering-per-ray-lookups.md`. Open is the same table cell looked up
again per hit in `Raytracer` (F1):

- `Raytracer` looks the cell that `SceneShader::sampleLighting` takes the compensation from up a second, third and
  fourth time: for the diffuse coupling (`directionalAlbedo`), the glossy reflection and the rough transmission
  (`multipleScattering`). `SpecularAlbedo`'s header gives 14 ns for 8 cosines against 32 to 50 one by one: about
  5 ns per lookup, against a hit's shadow and glossy rays. The lights' lookups, once per area light of a hit,
  weren't measurable in previews and were, with `reflects()` per sample, 0.2 to 1.3 % of two full renders
  (`DONE/rendering-per-ray-lookups.md`); these are once per hit.

## Scope

- One lookup for the albedo and the compensation at the view direction (`SpecularAlbedo::schlick` returns both),
  kept with the hit (members of `BRDFParameters`). The three places take the cosine each their own way
  (`abs(smoothedNdotI)`, the lobe's `viewCosine()` with the normal turned to the viewer, `dot3(N, V)`): one value
  for all needs them bit for bit the same, or the images compared within rounding. Only if a profile shows the
  lookups.

## Constraints

- Images byte-identical, counters unchanged (the three check renders, and Light Shapes, Form Lights, Spots), or
  compared within rounding where the cosines differ.

## Key files

- `sources/raytracing/src/raytracing/Raytracer.cpp` (the diffuse coupling, the glossy reflection, the rough
  transmission)
- `sources/raytracing/src/raytracing/shading/SceneShader.cpp` (`sampleLighting`, which has the compensation)
- `sources/raytracing/src/raytracing/shading/brdf/SpecularFresnel.cpp` (`multipleScattering`, `directionalAlbedo`)
