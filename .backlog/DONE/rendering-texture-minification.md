# Texture minification: mipmaps and ray footprints

## Motivation

`HDRImage::sampleBilinear` blends the four texels around a point. That suits magnification, where a texel covers
several pixels. Under minification many texels fall into one pixel (distant planes, small objects, textures scaled
up, curved mirrors), and the four texels a sample picks are an arbitrary part of that footprint: textures alias.
The Forms scene's checker floor and back wall and the Materials scene's checker backdrop sparkle and form moire at
a distance, and the Shading scene's mirror sphere minifies the St. Peter's light probe. Super-sampling only hides it,
at a high cost (`DONE/rendering-test-scene-findings.md`, 5.7: "Distant checker planes and mirror rims sparkle").

Goal: filter each texture lookup over the ray's footprint, so a pixel averages the texels it covers.

## Scope

### 1. Mipmaps

- `HDRImage` builds a mip chain once per image (2x2 box filter or better; odd sizes round down). The borders follow
  the `TextureWrap` of the lookup: `Repeat` wraps, `Clamp` and `ClampV` keep the edges. HDR values are filtered as they
  are (sRGB-linear), the extra memory is a third of the image.
- A trilinear lookup: the level from log2 of the footprint in texels, blending the two nearest levels. Anisotropic
  filtering (several samples along the footprint's major axis, or EWA) as a later step, for the grazing floors.

### 2. A footprint per ray

- Ray differentials (Igehy 1999): each ray carries the derivatives of its origin and direction across the pixel,
  propagated through reflection and refraction. At a hit they project onto the tangent plane and give the derivatives
  of the texture coordinates, which needs dP/du and dP/dv of the forms (sphere, box faces, plane, mesh facets, and
  those of `DONE/geometry-analytic-forms.md`).
- Or ray cones (Akenine-Moeller et al. 2019, "Texture Level of Detail Strategies for Real-Time Ray Tracing"): one
  spread angle per ray, widened by the surface curvature at reflections. Cheaper and isotropic.
- Decide how glossy reflection rays (`traceGlossyReflection`, their lobe width) and super-sampling (the sub-pixel
  spacing) widen the footprint.
- The footprint reaches the shaders through `FacetIntersection` / `SceneIntersection`, scaled by the object's texture
  transform like the texture coordinates themselves.

### 3. Environment maps

- The background lookup's footprint is the ray's spread, mapped through the projection's Jacobian
  (`environment_coordinates.h`). The pole of a latitude-longitude map and the rim of a mirror ball need care.

### 4. Measure

- Forms (checker floor, back wall), Materials (checker backdrop), Shading (mirror sphere, floor): compare against a
  heavily super-sampled reference, in the fast preview and the full render. Record the render time.

### 5. Constraints

- A switch to turn the filtering off (e.g. in `RaytraceBaseParameters`), which renders as today.
- Images stay deterministic.
- Tests: mip levels average their parent texels, the level selection, the footprint of a plane at a known distance
  and angle against its analytic value.

## Key files

- `sources/raytracing/include/raytracing/common/HDRImage.h`, `sources/raytracing/src/raytracing/common/HDRImage.cpp`
- `sources/raytracing/src/raytracing/shading/shaders/HDRImageShader.cpp`, `EnvironmentShader.cpp`,
  `environment_coordinates.cpp`
- `sources/raytracing/include/raytracing/geometry/FacetIntersection.h`, `SceneIntersection.h`
- `sources/raytracing/include/raytracing/shading/Raytrace.h` (per-ray state)
- `sources/raytracing/src/raytracing/RaytracerPackets.cpp`, `scene/Camera.cpp` (primary rays and their pixel spacing),
  `Raytracer.cpp` (secondary rays)

## Resolution

Built as `sources/raytracing/CLAUDE.md` describes it (Rendering pipeline, 11), on in the app, off in the library:

- **Mip levels** (`HDRImage::buildMipLevels`): boxes of 2 x 2 texels, of 3 by their shares where a size is odd, so that
  every level keeps the image's mean. `Resources` builds them for every texture it loads.
- **Lookups** (`HDRImage::sampleFiltered`): anisotropic from the start, up to 16 trilinear lookups along the footprint's
  longer axis. An isotropic one would have blurred the grazing floors that the item is about.
- **A footprint per ray**: ray cones (`RayCone`), not differentials. Mirrors and refractions turn them by the surface's
  mean curvature, a lobe's samples add their share of its solid angle, so glossy and diffuse rays filter as widely as
  they are sparse. The sub-samples' spacing is the primary rays' width.
- **The forms** (`differentialsAt`): each form's gradients of its texture coordinates and its mean curvature in closed
  form, a mesh's per facet, CSG forms' from their operands, brought to the scene's space by `SceneObject` with the
  texture's transform.
- **Environment maps** (`environmentFootprint`): the five projections' derivatives, bounded at the poles and rims. A
  ray that shares the background with an environment light's shadow rays takes it at its point: its weight is for the
  light in its direction alone.
- **The switch**: `RaytraceBaseParameters::textureFiltering`, `--texture-filtering=<0|1>`, a Config checkbox. Off, the
  Cornell box, Lighting, Showcase, Forms, Materials and Shading are byte-identical to the state before.

Not filtered: cutouts, normal maps, procedural noise, a transmittance where a shadow ray passes it, the images on
lights and gobos.

### Measured

Previews (512 x 512) and full renders against a full render of 8 x 8 sub-samples without filtering, firefly clamp,
adaptive rounds and irradiance cache: the root mean square of the differences of the luminance as an sRGB value of 0 to
255 (what is left is the noise of the sampling, the silhouettes and the reference's own):

| Scene     | Preview off | on   | Full render off | on   |
|-----------|-------------|------|-----------------|------|
| Forms     | 11.65       | 6.31 | 1.58            | 1.50 |
| Materials | 11.65       | 8.48 | 3.12            | 3.07 |
| Shading   | 12.89       | 5.52 | 2.00            | 1.57 |

In Shading's preview the floor at the horizon goes from 28.19 to 5.48, the mirror sphere from 12.81 to 8.67. The mean
light stays within 0.2 % of the unfiltered images'.

The render time against the state before, medians of 8 paired rounds (one thread each on a P-core, previews): Cornell
box 1.012, Lighting 0.994 (both without images, byte-identical with the filtering on too), Showcase 1.015, Forms 1.021,
Materials 0.998, Shading 1.034. Shading's part is rays: its floor's black squares reflected nothing and took no diffuse
rays, the grey they blend to at a distance does (4459 irradiance records for 3901, 8.6 % more secondary rays). Full
renders (3 alternating rounds, all threads): CPU time 1.03, 0.99 and 1.01 for Forms, Shading and Materials, within
their noise. The Interior scene's preview (4 rounds): 116.7 s of CPU time for 113.4, its peak 938 MB of private bytes
for 787: the mip levels. Its preview comes no closer to a full render (17.89 for 17.70, the noise of the sky's light
through the glass), its boards look softer at the same distance (6.02 for 6.03), and the marble table's sparkle is gone;
its full render takes as long (58.5 s for 57.7) and differs by 1.45.

What the measurements changed:

- A scene without images took 1.9 % more CPU time for the cones of rays that filtered nothing: such a scene now traces
  without them (`SceneShader::samplesImages`, once per render), and a lobe's share of the solid angle, two roots, is
  worked out where a hit asks for the cone.
- The curvature at the hits of diffuse rays was 3 of the Showcase's 4.3 % (a mesh fetches its facet's corners for it):
  they count as flat.
- One lookup in a round footprint for diffuse rays, instead of up to 16 along the ellipse, gained nothing (within 1 %
  in Forms, Showcase and Shading) and didn't go in.

### Tests

The mip levels against their parents and the image's mean, the level by the footprint's width, long footprints along
and across stripes, a floor's footprint at a distance and angle against its analytic value, the cones at curved mirrors
and lenses against pairs of traced directions, every form's gradients and curvature against the hits of rays beside
each hit (meshes, CSG nodes and layers, transformed objects and textures too), the environment footprints against the
coordinates of the directions around a cone, a checkerboard of many squares per pixel rendered with and without.
`release` and `high-precision` pass; `clang-release` passes the raytracing tests and renders the six scenes
byte-identical to MSVC.

## Commits

- `2f1800d3` feat: textures and environments filtered over what each ray stands for, so that minified ones don't alias:
  mip levels (HDRImage::buildMipLevels, for every texture Resources loads) and up to 16 trilinear lookups along the
  footprint (sampleFiltered). Each ray carries a cone (RayCone) from its sub-sample on: a mirror or a refraction turns
  it by the surface's mean curvature, a sample of a glossy, diffuse or rough refraction lobe adds its share of the
  lobe's solid angle. The forms give the gradients of their texture coordinates and their curvature at a hit
  (Form::differentialsAt, SurfaceDifferentials: in closed form, a mesh's per facet, a CSG form's its operand's), the
  environment's projections their derivatives (environmentFootprint). RaytraceBaseParameters::textureFiltering, off in
  the library, on in the app (--texture-filtering, a Config checkbox): off, the Cornell box, Lighting, Showcase, Forms,
  Materials and Shading are byte-identical. Previews against a render of 8 x 8 sub-samples: Forms 11.7 to 6.3 of 255,
  Materials 11.7 to 8.5, Shading 12.9 to 5.5. Paired runs: 0 to 3.4 % more CPU time in previews (Shading, 9 % more
  rays), full renders the same within their noise; the Interior scene's peak 938 MB of private bytes for 787
