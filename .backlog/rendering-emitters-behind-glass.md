# Area lights behind glass are counted twice by diffuse rays

## Motivation

A diffuse or glossy ray that finds an area light's emitter adds nothing where the hit takes that light by shadow rays
(`Raytrace::glossy`: the emitter's light is the shadow rays', or weighed against them, `weighsEmitters`). A refraction
drops that: the ray a transmissive surface sends on isn't `glossy`, so an emitter it finds shows its full light. The
hit's shadow rays pass the same surface straight and take the same light: both count.

The background had the same fault (the sky through a window lit a room 17 % too bright), fixed by
`Raytrace::backgroundShare` (`DONE/illumination-environment-light.md`, part 6): the diffuse or glossy ray's share of
the background stays with the rays that carry it on through transmissive surfaces. Emitters don't have that yet.

## Measurement

A box light (2 x 2, facing down, brightness 0.5) 5 above a grey ground with a chalk sphere, black background, no
ambient light, with and without a clear pane (a box 100 x 0.01 x 100 of a dielectric with the index 1, so that it
reflects and bends nothing) between them; previews of 512 x 512, the image's mean luminance:

| Scene            | Mean Y  |
|------------------|---------|
| without the pane | 0.02110 |
| with the pane    | 0.03038 |

44 % too bright: the diffuse rays' share of the light on top of the shadow rays'.

## Scope

- The rays that carry a diffuse or glossy ray on through transmissive surfaces (its refractions, not its reflections)
  keep what the ray knows of the emitters: an emitter they find adds nothing where the hit's shadow rays took its
  light (the diffuse rays), or its part weighed against them (the glossy rays, `weighsEmitters`: the density of the
  light's point as the hit sees it, `lightPointDensity`, holds only along the straight ray; a refraction that bends
  the ray finds a point the shadow rays didn't weigh).
- Shadow rays stay straight (no caustics): what a bent refraction finds of a light is light the shadow rays don't
  take. Counting it would need the hit to know that its shadow ray to that point is blocked or bent away; dropping
  it loses the light a lens focuses. Decide by a measurement: a lamp behind a thick lens against a path-traced
  reference.
- Emissive objects that aren't lights (meshes, emissive textures) keep their light along every ray: only diffuse rays
  and reflections find them.

## Tests

- A box, a sphere and a disc light behind a clear pane light a floor as without the pane: the means of many seeds
  within 1 %, with shadow rays alone, with diffuse rays and with glossy rays on a rough floor.
- The three check scenes: the Showcase's glass and the Cornell box's teapot change where a light is seen through
  them by diffuse rays; compare against renders with `--diffuse-samples=0`.

## Related backlog items

- `DONE/illumination-environment-light.md`: the background's share along refractions (part 6)
- `DONE/rendering-diffuse-interreflection.md`: the diffuse rays and what they skip
- `illumination-emissive-surfaces.md`: the area lights and their emitters

## Key files

- `sources/raytracing/src/raytracing/Raytracer.cpp` (`trace`: the emitters a ray finds, `traceTransmission`,
  `traceRoughTransmission`, `traceDispersedTransmission`)
- `sources/raytracing/include/raytracing/shading/Raytrace.h` (`glossy`, `weighsEmitters`, `backgroundShare`),
  `BackgroundShare.h`
- `tests/raytracing.native-test/src/raytracing/Raytracer_test.cpp` (`aClearPaneKeepsAnEnvironmentsLight`, the pattern)
