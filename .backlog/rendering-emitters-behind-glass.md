# Area lights behind glass are counted twice by diffuse rays

## Motivation

A diffuse or glossy ray that finds an area light's emitter through a transmissive surface adds nothing, or its part
weighed against the shadow rays, since the hit's shadow rays pass that surface straight and take the light
(`Raytrace::lightShare`; `DONE/rendering-emitters-behind-glass.md`). Behind a pane that is the light. Behind glass
that bends the rays it isn't: the shadow rays spread the light as without the glass, and the light the glass
focuses, which the bent rays found, is dropped for it.

## Measurement

A box light (2 x 2, facing down, brightness 0.5) 5 above a grey ground, black background, no ambient light, and a
ball of clear glass (radius 1, index 1.5) 3.2 above the ground under the light; previews of 512 x 512, the image's
mean luminance (the ground under the ball). The reference is an emissive panel in the light's place that the
ground's diffuse rays find, through the ball too (64 per hit, 4 x 4 samples per pixel, no irradiance records, no
light), scaled by the two set-ups' ratio without the ball (0.02263 per 0.01443, the light's radiance per the
panel's, pi / 2):

| Scene                                                   | Mean Y  | Against the reference |
|---------------------------------------------------------|---------|-----------------------|
| the light without the ball                              | 0.02263 |                       |
| the reference with the ball, scaled                     | 0.03236 |                       |
| the shadow rays alone, straight through the ball        | 0.02033 | -37 %                 |
| now: the shadow rays, the diffuse rays' emitter dropped | 0.02034 | -37 %                 |
| before: both                                            | 0.04698 | +45 %                 |

The ball brings 43 % more light into the view than there is without it; the straight shadow rays 10 % less (what
its faces reflect). Both together, as it was, count the ball's light twice: once spread, once focused.

## Scope

- Shadow rays stay straight (no caustics): what a bent refraction finds of a light is light the shadow rays don't
  take. Counting it would need the hit to know that its shadow ray to that point is blocked or bent away; dropping
  it loses the light a lens focuses. Decided by the measurement above for now: dropped, so that the light counts
  once and a pane, the common case, is right.
- The focus itself needs both sides: shadow rays that take no light along a straight line which the glass bends
  away (a pane's faces are parallel, so its line holds; a ball's or a lens's doesn't), and the bent rays' emitters
  counted whole there. The diffuse rays find a small light through a lens rarely (noise, the firefly clamp, the
  irradiance records' blotches): light traced from the lamp through the glass (photons) is the other way.
- The same holds without a lens for small bright lights of any form (neon in chrome or glass; from
  `DONE/illumination-emissive-surfaces.md`): their caustics are specks, as only diffuse rays find them.

## Tests

- A lamp behind a ball of glass lights the ground under it within a few percent of the reference above, with a
  shadow around the focus.
- A pane keeps its light (`aClearPaneKeepsAnAreaLightsEmitterFromTheDiffuseRays`,
  `aClearPaneKeepsAnAreaLightsHighlight`).

## Related backlog items

- `DONE/rendering-emitters-behind-glass.md`: the emitters behind glass counted once
- `DONE/illumination-environment-light.md`: the background's share along refractions (part 6)
- `DONE/rendering-diffuse-interreflection.md`: the diffuse rays and what they skip
- `DONE/illumination-emissive-surfaces.md`: the area lights and their emitters

## Key files

- `sources/raytracing/src/raytracing/Raytracer.cpp` (`trace`: the emitters a ray finds, `traceTransmission`,
  `traceRoughTransmission`, `traceDispersedTransmission`)
- `sources/raytracing/include/raytracing/shading/Raytrace.h` (`glossy`, `weighsEmitters`, `lightShare`),
  `LightShare.h`
- `sources/raytracing/src/raytracing/shading/SceneShader.cpp` (`transmitShadowRay`: the shadow rays through
  transmissive objects)
- `tests/raytracing.native-test/src/raytracing/Raytracer_test.cpp` (`aClearPaneKeepsAnAreaLightsHighlight`, the
  pattern)
