# Emissive surfaces: textured lights, photometric lights with a size, lights of every form, mesh lights

## Motivation

The area lights glow from a shape whose radiance may vary over its area or by the direction: images on box, disc,
tube and form lights (points by an image's brightness, a rotation, honeycombs on tubes), photometric lights with a
size (the flat opening's far field, a glow, openings with a height), lights of every form, fine meshes by a light
tree, open meshes from both sides and tubes along a path are done (`DONE/illumination-emissive-surfaces.md`, which
also has what was measured and not built). The points below are left.

## Open points

### Textured lights

- A form or mesh light's facets are picked by their form factors, not by the image's brightness on them (triangles by
  their power with a texture): an image that is dark but for small bright parts is noisy on them, as it was on box,
  disc and tube lights before their table (`LightSurface::spreadByImages`). It takes the image's mean per facet (the
  facets' texture coordinates, or `FormLightGeometry::coordinatesAt` at points of them) as a factor of the facets'
  light in `FacetEmitter::viewFrom` and of the tree's powers.

### Mesh lights

- The tree could pick among many separate lights, where `manyLightSamples` weighs every light one by one now (the
  Procedural scene has 343). Measured there (a preview, 99 s CPU): the pass that weighs the lights for the picks, run
  three times in place of once, takes 119 s, so it is 10 % of the render; the shadow rays of the 16 picks and of the
  primary hits, which take every light, are the rest. A tree would save part of that 10 % for an estimate in place of
  the exact unshadowed light the picks go by now: not built for 343 lights; it pays from thousands on.
- The facets' tree doesn't split adaptively (Conty Estevez and Kulla 2018): a hit's samples spread over the root's
  children by one stratified variable, which gives near nodes their share of the samples already; not measured.

## Related backlog items

- `DONE/illumination-light-types.md`: the area lights, the spots' gobos and honeycombs, the IES profiles
- `DONE/geometry-analytic-forms.md`: the forms, their parameters, ray tests and costs
- `DONE/illumination-non-thermal-emitters.md`: neon and other lamp spectra
- `illumination-environment-light.md`: HDR images; sampling by brightness
- `rendering-emitters-behind-glass.md`: caustics, also of small bright lights of any form (neon in chrome or glass)
- `DONE/rendering-performance.md` (4): the area lights' shadow rays are the largest share of some renders; the
  previews' early stop (`areaLightFirstRays`) holds where the light's points light alike, not for a radiance that
  varies over the area (as a gobo's)
- `DONE/rendering-subsurface-scattering.md`: a BSDF interface, which would give every light multiple importance sampling

## Key files

- `sources/raytracing/include/raytracing/shading/LightInfo.h`, `ShapeLightGeometry.h`, `PhotometricLightGeometry.h`,
  `PhotometricProfile.h`, `SpotLightPatch.h`, `BoxLightFaces.h`
- `sources/raytracing/src/raytracing/shading/SceneShader.cpp` (`samplePatchLight`, `lightPointDensity`,
  `pointLightIncidence`), `sources/raytracing/src/raytracing/Raytracer.cpp`
- `sources/raytracing/include/raytracing/geometry/forms/` (`RoundCone.h`, `RoundBox.h`, `Torus.h`, ...), `meshes/Mesh.h`
- `sources/scenemodel/include/scenemodel/LightModel.h`, `LightType.h`, `FormModel.h`, `light_compilation.h`,
  `form_compilation.h`, `sources/scenemodel/src/scenemodel/SceneCompiler.cpp`, `data/scenes/scene.schema.json`
- `sources/raytracerui/src/SceneExplorer.cpp`
