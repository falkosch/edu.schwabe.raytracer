# Lamps behind rough glass: noise where they are small, nothing where they are points

## Motivation

A lamp behind frosted glass should show as a soft glow. Here it shows as white dots, and a point light not at all
(`rendering-lights-behind-rough-glass/lamps.jpg`; the scene is `lamp.json` beside it: a pane of roughness 0.3 between
the camera and a lamp of brightness 2, a wall behind it):

| Lamp                       | What the preview shows                        | noise in the middle, grey levels |
|----------------------------|-----------------------------------------------|----------------------------------|
| sphere light, radius 0.3   | the glow, frayed into dots at its rim         | 32.1                             |
| sphere light, radius 0.03  | single white dots                             | 15.3                             |
| point light                | the lit wall alone, **no glow at all**        | 6.5                              |

(Previews of 512 x 512 without the denoiser, two seeds, 2026-12-31. The corners, where only the wall shows, have 8 to 9.
Without the glossy clamp the first two are the same: the clamp doesn't take the light.)

So a point light's result is wrong, not just noisy. And the other two are noisy although the preview traces 112
secondary rays per pixel.

## Why

- `traceRoughTransmission` sends rays by the surface's microfacets alone. A small lamp is hit by chance, a point never.
- `sampleLighting` returns at once when a surface is seen from inside its object, because a shadow ray from there would
  start in the glass. So no light is ever sampled for the side where the light comes in.

Veach and Guibas (1995) show this very case: with a small light, sampling the surface's lobe alone is the bad strategy,
and sampling the light repairs it. Highlights on the near side have both already.

## Steps

### 1. How often does it matter?

- List the scenes with rough glass in front of a lamp or its light: Materials, Light Shapes, Space Station, Interior.
- Render `lamp.json` with 4096 rays per pixel as the reference for the two sphere lights.

### 2. The light at the way out

The camera's ray enters the pane at A, crosses it and leaves at B. Light is sampled at B: the lamp's point, a shadow ray
from there, and the refraction lobe's value and density for that direction (`GGXRefractionLobe` has both).

- **Area lights:** weighed against the refracted rays by the power heuristic, as the highlights are. A refracted ray
  that finds a lamp then counts with its own weight instead of whole.
- **Point, spot and directional lights:** sampled only this way. Nothing else can find them.
- **The sky** as a light: later, if at all. It is large, the refracted rays find it.
- The compensation for light scattered between the microfacets and the absorption inside go in as for the rays.

### 3. What it costs

- Both sides of a pane are rough. A sample at B is only worth its shadow rays where B's lobe is wide enough to see the
  lamp: test the lobe's value first, trace after.
- Not after a diffuse bounce. There the shadow rays go through glass straight, and the caustics' photons bring the rest:
  counting the same light twice is the main danger here (`DONE/rendering-emitters-behind-glass.md` had it three times).
- Fewer refracted rays where the lamps' part is taken by shadow rays.

### 4. Tests

- A pane with a sphere light: shadow and refracted rays together match the reference of refracted rays alone within 3 %,
  for roughness 0.1, 0.3 and 0.6, with and without dispersion.
- A sphere light that shrinks towards radius 0 at the same power gives the point light's picture.
- A lamp behind a pane doesn't light the ground more than before.

## Done when

- The point light shows its glow, equal to that of a very small sphere light.
- The noise in the middle falls below the corners' for the small lamp at no more CPU time than today.
- The three check scenes, Materials and the Space Station are compared with the state before, the performance review is
  done, and screenshots with rough glass in front of lamps are new.

## Sources

- Veach and Guibas 1995, "Optimally Combining Sampling Techniques for Monte Carlo Rendering",
  https://doi.org/10.1145/218380.218498 (`.documents/sampling/veach-1995-multiple-importance-sampling.pdf`)
- Walter, Marschner, Li and Torrance 2007, "Microfacet Models for Refraction through Rough Surfaces": the lobe that is
  built in already

## Related backlog items

- `DONE/rendering-emitters-behind-glass.md`: who counts a lamp seen through glass, and the double counts
- `rendering-sample-patterns.md`: which shadow rays aren't worth tracing

## Key files

- `sources/raytracing/src/raytracing/Raytracer.cpp`: `traceRoughTransmission`
- `sources/raytracing/src/raytracing/shading/SceneShader.cpp`: `sampleLighting`, its early return inside objects
- `sources/shading/include/shading/`: `GGXRefractionLobe`, `power_heuristic.h`
