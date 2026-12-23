# Emissive surfaces: textured lights, photometric lights with a size, lights of every form, mesh lights

## Motivation

The area lights glow from a shape whose radiance may vary over its area or by the direction: images on box, disc and
tube lights, photometric lights with a size, lights of every form, fine meshes by a light tree and tubes along a path
are done (`DONE/illumination-emissive-surfaces.md`). The points below are left.

## Open points

### Textured lights

- Points by the texels' power: the samples are spread by the form factor alone, so a small bright spot in a dark image
  is noisy. A table of cells (texels) by their power, as `EnvironmentSampler` has for directions, and the plain Monte
  Carlo estimate with the point's density.
- Images on form and mesh lights (triangles by their power with a texture), a rotation of the image apart from the
  light's, a honeycomb on tube lights.
- Multiple importance sampling against the diffuse rays for emitters close to the surface, as the environment light does
  (`diffuseRaysOf`): samples by area are poor where a surface almost touches the light.

### Photometric lights with a size

- A flat opening's radiance limit: the cosine to the axis counts as at least 0.1
  (`PhotometricProfile::MinOpeningCosine`), so beyond 84 degrees from the axis the far field gets less than the file's.
  Of the profiles of `data/ies` the wall washer would lose 0.42 % of its light, the panel and the pendant 0.03 to 0.04
  %, the downlight and the batwing none. (An opening with a height has no such limit.)
- An opening is black from where its profile sends no light (the Luminaires scene's square with the batwing profile from
  beyond 65 degrees, its globe from the side): right for the opening alone, but a luminaire's diffuser and housing still
  show there.
- Every point of the opening sends the same distribution, the far field's. A real luminaire's near field differs (a
  lamp's image in a reflector, louvres): that takes near-field photometry, which LM-63 doesn't hold.
- A solid opening lights by its outline as the convex form lights do, 5000 to 10000 cycles per hit: a box through
  `BoxLightFaces`, a sphere through `SphereLightCap` and a cylinder as a tube would be cheaper.

### Lights of every form

- Caustics of small bright lights (neon in chrome or glass) are specks, as for all lights: only diffuse rays find them.

### Lights of every form: 1 to 1.5 % more CPU time in the Form Lights scene

The Form Lights scene renders byte-identical with the light tree, the textured lights and the photometric solids in,
but takes 1.013 of the CPU time before in paired runs (16 rounds: 1.002 to 1.029); Neon (convex forms and rings)
1.004, Light Shapes 1.000. So the flat-sided and faceted lights (`FacetEmitter` through `SurfaceLightView`,
`sampleSurfaceLight`) are the suspects. Ruled out: the pick seed's hash and the per-block conversion of the hit's
point in `FacetEmitter::viewFrom`. Not profiled yet: `SurfaceLightView`'s variant with the tree's view, the third
sample variable's arguments in `SurfaceLightView::sample`.

### Mesh lights

- The tree could pick among many separate lights, where `manyLightSamples` weighs every light one by one now (the
  Procedural scene has 343); and split adaptively (Conty Estevez and Kulla 2018), which it doesn't.
- An open mesh's back faces glow but don't light. A CSG form whose surface fits 576 facets keeps the coarse ones (3 to
  48 steps around a turn).

## Related backlog items

- `DONE/illumination-light-types.md`: the area lights, the spots' gobos and honeycombs, the IES profiles
- `DONE/geometry-analytic-forms.md`: the forms, their parameters, ray tests and costs
- `DONE/illumination-non-thermal-emitters.md`: neon and other lamp spectra
- `illumination-environment-light.md`: HDR images; sampling by brightness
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
