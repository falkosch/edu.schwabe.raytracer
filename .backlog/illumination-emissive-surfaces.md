# Emissive surfaces: textured lights, photometric lights with a size, lights of every form, mesh lights

## Motivation

The area lights (sphere, box, disc, tube, spot openings) glow evenly from an analytic shape: their light is the exact
form factor of that shape times the lit fraction of the shadow rays. Four kinds of light don't fit:

- **Textured lights:** a screen, a light box, a softbox with a hot spot. Box, disc and tube lights have one radiance all
  over.
- **Photometric lights with a size** (done, part 2): an IES profile gives the intensity by the direction, but the
  light was a point: hard shadows, no luminaire to see, and too bright close to it. The IES file holds the size of the
  luminous opening; `PhotometricProfile::parse` read past it.
- **Lights of the other forms** (done, part 3): ring lamps (torus), fluorescent tubes and bulbs (capsule, round cone),
  panels and softboxes with round edges (round box), lampshades (cone). The objects have these forms
  (`DONE/geometry-analytic-forms.md`), the lights had only sphere, box, disc and cylinder (the tube).
- **Mesh lights:** neon letters, filaments, lampshades, any other shape.

The emittance of an ordinary object makes it glow where it is seen, whatever its form, but no shadow rays go to it: it
lights other surfaces only through diffuse rays and reflections (documented, not solved:
`DONE/rendering-test-scene-findings.md`). Small bright ones are noisy, and too dark where the irradiance records limit
each ray to 16 times their mean.

Measured with emissive panels (`DONE/illumination-spectral-colours.md`, Previews: the Lamps scene's twelve tube lights
as emissive boxes of brightness 20, without the firefly clamp): against a reference of 7 x 7 samples without records,
the previews' niche walls were 16 to 41 % dark in RGB, 0 to 43 % in the lamps' spectra (a laser's niche, whose records
keep their contexts apart, 32 rays each), full renders 2 to 9 %.

Goal: lights whose radiance varies over their area or by the direction, and lights of any shape, with the same soft
shadows, highlights and noise-free previews as the others.

## The common part

They need shadow rays to points of an emitting area, whose radiance depends on the point or the direction in all but
the lights of other forms:

- **Samples that carry a factor.** The spots' samples already do: the gobo's transmission by the point (`goboAlong`, a
  coloured one's colour apart from its peak channel) and the honeycomb's by the direction, times the exact form factor
  (`SceneShader::samplePatchLight`). Textured and photometric lights of simple shapes can take the same way.
- **Points by the emission** where the factor varies much (a small bright spot in a dark image, a mesh's triangles): a
  table of cells (texels or triangles) by their power, as `EnvironmentSampler` has for directions, and the plain Monte
  Carlo estimate with the point's density.
- **Multiple importance sampling** against the glossy rays (`SceneShader::lightPointDensity`), and for emitters close to
  the surface against the diffuse rays too, as the environment light does (`diffuseRaysOf`): samples by area are poor
  where a surface almost touches the light.
- **The emitter object** shows the same radiance by the point and the direction as the shadow rays take, as the spots'
  openings do (`openingView` in `Raytracer::trace`).
- **Whitted renders** (no samples): a representative point with the mean radiance.

## Scope

In this order: the first reuses what the spots, disc and tube lights have, the fourth needs new sampling. The second
and the third are done.

### 1. Textured box, disc and tube lights

- `LightModel`: an optional image of `data/textures` with its rotation, whose colours multiply the light's (a
  transmission, as the gobo's) and whose mean keeps the light's brightness (or dims it: see the open questions). Box
  lights: one image per emitting face, or over the faces as `BoxFacesShader` and the box's texture mapping have them.
- Colours go through the context's reflectance spectra, as coloured gobos do (`goboShare`).
- HDR images (`DONE/illumination-environment-light.md`, part 2) make hot spots brighter than 1.
- A honeycomb grid on a softbox (the light narrowed by the direction) would be the same kind of factor.
- Points by the texels' power in a second step, where the noise asks for it.

### 2. Photometric lights with a size

Done for flat openings (`DONE/illumination-emissive-surfaces.md`). Left open:

- Openings with a height light as their flat outline across the axis: a rectangle's luminous sides (a box through
  `BoxLightFaces`), a sphere or a spheroid (`SphereLightCap`), a standing or lying cylinder (as a tube does) would
  each need the radiance by the direction at their own faces, and what share of the profile's light each face sends.
  A circle that stands along the axis (nothing across it) is a point.
- The radiance's limit: the cosine to the axis counts as at least 0.1 (`PhotometricProfile::MinOpeningCosine`), so
  beyond 84 degrees from the axis the far field gets less than the file's. Of the profiles of `data/ies` the wall
  washer would lose 0.42 % of its light, the panel and the pendant 0.03 to 0.04 %, the downlight and the batwing
  none. A profile that sends most of its light sideways (a bollard, a wall pack) loses more: its light comes from
  luminous sides, the point above.
- An opening is black from where its profile sends no light (the Luminaires scene's square with the batwing profile
  from beyond 65 degrees): right for the opening alone, but a luminaire's diffuser and housing still show there.
- Every point of the opening sends the same distribution, the far field's. A real luminaire's near field differs (a
  lamp's image in a reflector, louvres): that takes near-field photometry, which LM-63 doesn't hold.
- Previews take all of such a light's shadow rays at every hit (no early stop where the first agree,
  `areaLightFirstRays`: the samples' factors differ). It could stop where the factor's spread over the opening as the
  hit sees it is small: plain disc lights in the Luminaires scene's places save 8 % of the preview's CPU time by it.

### 3. Lights of every form

Done (`DONE/illumination-emissive-surfaces.md`). Left open:

- Caustics of small bright lights (neon in chrome or glass) are specks, as for all lights: only diffuse rays find them.
- Two strokes of a neon letter are two lights. A light of several forms, or a tube along a path, would make letters and
  signs from one.

### 4. Mesh lights

- Form lights take meshes of up to 576 facets, each weighed at every hit (part 3); this part is about the finer ones.
- The light's shape is a mesh of `data/meshes`, the form light's `FormKind::Mesh` (part 3), with the light's colour and
  brightness, the compiler making its glowing object, as for the other area lights: the power stays on resizing, and
  lamp spectra work (neon: `DONE/illumination-non-thermal-emitters.md`). Objects with an emissive material keep
  glowing only. The alternative, a "lights the scene" switch on such objects, needs no new light type but has no light
  colour or brightness.
- Triangles by their area (and power, with a texture), in world space, since a non-uniform scale changes the areas. A
  closed mesh glows outwards only.
- A large mesh (dragon2: 100400 faces) has most of its triangles turned away from a point: picks by power alone waste
  them. A tree over the triangles with their bounds, power and orientation picks by an estimate of what reaches the
  point (Conty Estevez and Kulla 2018, "Importance Sampling of Many Lights with Adaptive Tree Splitting"). The same tree
  could pick among many separate lights, where `manyLightSamples` weighs every light one by one now (the Procedural
  scene has 343).
- Near triangles by solid angle (Arvo 1995, "Stratified Sampling of Spherical Triangles"), far ones by area.
- The glossy ray that hits the light needs the density of its triangle: from the hit's facet.

## Tests

- A textured light with a constant image lights as the plain light; with a half black image as a light of half its size;
  irradiance and highlight against a numeric integral for a gradient.
- A box as a mesh light as the box light, a fine sphere mesh as the sphere light: irradiance, highlight, shadows.
- Both strategies of the multiple importance sampling give the same mean (as the area lights' tests).
- Renders: the three check scenes unchanged; a new test scene with a screen (the photometric panel is the Luminaires
  scene's); the time and noise of the mesh light against its glowing object lit by diffuse rays alone.

## Open questions

- A textured light's brightness: does the image only distribute the light (its mean normalized), or take light away as a
  gobo does? A screen wants the first, a slide the second.
- Whether the light tree is worth its complexity before there are scenes with many emitters.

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
