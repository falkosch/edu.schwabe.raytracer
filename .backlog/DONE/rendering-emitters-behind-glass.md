# Area lights behind glass are counted twice by diffuse rays

Moved from `.backlog/rendering-emitters-behind-glass.md` in two parts: the emitters behind glass counted once, and the
light that glass focuses and mirrors throw ("The focus: caustics by photons", at the end).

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
- Emissive objects that aren't lights (meshes, emissive textures) keep their light along every ray: only diffuse rays
  and reflections find them.

## Tests

- A box, a sphere and a disc light behind a clear pane light a floor as without the pane: the means of many seeds
  within 1 %, with shadow rays alone, with diffuse rays and with glossy rays on a rough floor.
- The three check scenes: the Showcase's glass and the Cornell box's teapot change where a light is seen through
  them by diffuse rays; compare against renders with `--diffuse-samples=0`.

### Resolution

- `Raytrace::backgroundShare` is `Raytrace::lightShare` now, its `BackgroundShare` a `LightShare`: what a diffuse or
  glossy ray keeps of the light it finds, the background (`backgroundWeight()`, as before) and the area lights'
  emitters. `emitterWeight(light, point)` is 0 for the rays that take nothing of emitters (diffuse rays, a lobe that
  doesn't reflect, a render without shadow rays) and where the point isn't the light's; for a glossy ray the power
  heuristic of its density at the hit it left against the density of the light's shadow rays for that point as the
  hit sees it (`SceneShader::lightPointDensity`; `LightShare::weighEmitters` gives it the hit, its incident ray, the
  lights' cutoff, the number of an area light's shadow rays and the hit's `lightPointSampler`, which it shares with
  the rays that find an emitter straight). The point is the one the ray found, seen straight from the hit: behind a
  pane, which sets a ray back beside itself, that is the shadow rays' point.
- `Raytracer::trace`, at an emitter where it emits: a ray that is `glossy` or carries a share returns the light for
  its hit to weigh (`weighsEmitters`, as before) or takes the share's weight: nothing (black, before the surface is
  shaded) or the emittance times the weight (the lamp's spectrum, a spot's opening and a photometric profile's
  factor in it), and nothing else of the emitter's surface. A ray without either, a mirror's after a diffuse ray
  too, sees the emitter whole as before.
- With `regularizePaths` the refractions stayed `glossy` and took nothing of emitters: right for the diffuse rays,
  the glossy rays lost their share. They take the same weights now, with it or without; the option is about the
  mirrors after a glossy or a diffuse ray.
- A glossy ray's share of an emitter behind glass comes back as part of the reflection, which `glossyClamp` limits
  (an emitter found straight adds to the highlight unclamped): a box light of brightness 40 over a floor of rough
  metal (roughness 0.3), 0.12 % darker behind the pane (3.0298 for 3.0335; 3.03749 and 3.03748 unclamped).
- A lens: what the diffuse and glossy rays find of a light through glass that bends them is dropped or weighed the
  same way, since the shadow rays took that light along the straight line. The measurement is in the part at the end.

The lamp scenes (previews of 512 x 512, the image's mean luminance; the floor of rough metal with the light 5 above
it and 4 back, the pane between them):

| Scene                               | Before  | Now     |
|-------------------------------------|---------|---------|
| grey ground, without the pane       | 0.02110 | 0.02110 |
| grey ground, with the pane          | 0.03038 | 0.02110 |
| rough metal floor, without the pane | 0.03774 | 0.03774 |
| rough metal floor, with the pane    | 0.05321 | 0.03774 |

The check scenes against the state before (`a65d885d`):

- Cornell box: 0.3 % darker, the back wall around the glass teapot up to 4.1 % (blocks of 64 x 64 pixels);
  shadowRays 7959384 to 7957020, objectShadowRays 8333316 to 8331000, nodesVisited 57974980 to 57965524
- Lighting: byte-identical, the same counters
- Showcase: 0.2 % darker, the floor beside the glass sphere up to 5.6 %; secondaryRays 3522187 to 3522183,
  shadowRays 7872792 to 7871457, objectShadowRays 3901800 to 3900933, nodesVisited 75905598 to 75902920

The irradiance records are the same (9145, 4435, 4358). Fewer shadow rays: an emitter found through glass isn't
shaded any more. Of the other scenes with glass, Outdoors, Clear Sky and Shading render byte-identical; the Interior
keeps its mean luminance (0.48061) with 74 shadow rays fewer of 53 M.

CPU time, paired runs (now per before, one thread each on a P-core of its own, swapped every round), all within
their scatter:

- Previews: Cornell box 1.001 (18 rounds), Lighting 1.004, Showcase 1.004, Form Lights 1.003, Halloween 0.990,
  Light Shapes 1.004 (6 rounds each)
- Full renders: the Cornell box 0.998 (2 rounds), the Showcase 1.009 (8 rounds)
- The lamp scenes: the grey ground under the pane 0.978 (8 rounds; its emitter isn't shaded any more), the rough
  metal floor under the pane 1.004 as a preview and 0.989 as a full render (8 rounds each), without the pane 1.010
  and 1.001 (12 rounds each)

Tests: `Raytracer_test`. `aClearPaneKeepsAnAreaLightsEmitterFromTheDiffuseRays`: a wall lit by a box, a sphere and a
disc light, behind a clear pane within 2 % of the open wall by the shadow rays alone, and 64 diffuse rays change
neither (within 1e-4), also with regularized paths; before, the box light's wall went from 0.0844 to 0.1702.
`aClearPaneKeepsAnAreaLightsHighlight`: a rough wall with 16 glossy rays within 3 % of the shadow rays alone, behind
the clear pane within 3 % of the open wall, the same with regularized paths; behind a pane of glass (index 1.5, 0.1
thick) the two strategies within 3 % of each other, at 70 to 97 % of the open wall's light; before, 0.0177 to 0.0351.
Single renders of 4 x 4 and 16 x 16 samples per pixel in place of the means of many seeds; the check scenes against
their renders before in place of renders without diffuse rays. All six test DLLs pass in `release`,
`high-precision` and `clang-release`.

## Related backlog items

- `DONE/illumination-environment-light.md`: the background's share along refractions (part 6)
- `DONE/rendering-diffuse-interreflection.md`: the diffuse rays and what they skip
- `DONE/illumination-emissive-surfaces.md`: the area lights and their emitters

## Key files

- `sources/raytracing/src/raytracing/Raytracer.cpp` (`trace`: the emitters a ray finds, `traceGlossyReflection`)
- `sources/raytracing/include/raytracing/shading/Raytrace.h` (`glossy`, `weighsEmitters`, `lightShare`),
  `LightShare.h`
- `tests/raytracing.native-test/src/raytracing/Raytracer_test.cpp`
  (`aClearPaneKeepsAnAreaLightsEmitterFromTheDiffuseRays`, `aClearPaneKeepsAnAreaLightsHighlight`)

## Commits

- `50429791` fix: area lights behind glass are counted once: a diffuse or glossy ray's share of the light it finds stays
  with the rays that carry it on through transmissive surfaces for the emitters of area lights too, as for the
  background (Raytrace::backgroundShare is Raytrace::lightShare, BackgroundShare a LightShare with backgroundWeight()
  and emitterWeight(): nothing for a diffuse ray, whose hit's shadow rays pass the glass and took the light; for a
  glossy ray the power heuristic of its density against the shadow rays' for the emitter's point as its hit sees it,
  SceneShader::lightPointDensity, with the hit's light point sampler). Raytracer::trace takes the weight at an emitter
  where it emits and returns the emittance times it, without shading the emitter. A wall behind a clear pane was lit
  twice by a box, a sphere or a disc light (a lamp over a grey ground 44 % too bright under a pane, over rough metal 41
  %); the Cornell box is 0.3 % darker (up to 4 % around its glass teapot), the Showcase 0.2 % (up to 6 % beside its
  glass sphere), Lighting, Outdoors, Clear Sky and Shading byte-identical; CPU times within 0.98 to 1.01 in paired runs.
  With regularizePaths the refractions take the same weights (the glossy rays lost their share): the option is about the
  mirrors after a glossy or diffuse ray. What glass that bends the rays focuses of a light is dropped with it (the
  shadow rays stay straight)

## The focus: caustics by photons

### Motivation

A diffuse or glossy ray that finds an area light's emitter through a transmissive surface adds nothing, or its part
weighed against the shadow rays, since the hit's shadow rays pass that surface straight and take the light
(`Raytrace::lightShare`; `DONE/rendering-emitters-behind-glass.md`). Behind a pane that is the light. Behind glass
that bends the rays it isn't: the shadow rays spread the light as without the glass, and the light the glass
focuses, which the bent rays found, is dropped for it.

### Measurement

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

### Scope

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

### Tests

- A lamp behind a ball of glass lights the ground under it within a few percent of the reference above, with a
  shadow around the focus.
- A pane keeps its light (`aClearPaneKeepsAnAreaLightsEmitterFromTheDiffuseRays`,
  `aClearPaneKeepsAnAreaLightsHighlight`).

### Related backlog items

- `DONE/rendering-emitters-behind-glass.md`: the emitters behind glass counted once
- `DONE/illumination-environment-light.md`: the background's share along refractions (part 6)
- `DONE/rendering-diffuse-interreflection.md`: the diffuse rays and what they skip
- `DONE/illumination-emissive-surfaces.md`: the area lights and their emitters

### Key files

- `sources/raytracing/src/raytracing/Raytracer.cpp` (`trace`: the emitters a ray finds, `traceTransmission`,
  `traceRoughTransmission`, `traceDispersedTransmission`)
- `sources/raytracing/include/raytracing/shading/Raytrace.h` (`glossy`, `weighsEmitters`, `lightShare`),
  `LightShare.h`
- `sources/raytracing/src/raytracing/shading/SceneShader.cpp` (`transmitShadowRay`: the shadow rays through
  transmissive objects)
- `tests/raytracing.native-test/src/raytracing/Raytracer_test.cpp` (`aClearPaneKeepsAnAreaLightsHighlight`, the
  pattern)

### Resolution

Photons from the lamps through the glass, the item's other way (`shading/caustics/`; `sources/raytracing/CLAUDE.md`,
Caustics, has the method): both sides ask one function, `bendsLight`, whether glass bends the light that crosses it.
Where it does, the shadow rays take nothing and the photons bring what the glass sends on; where it doesn't (a pane)
all stays as it was. The diffuse rays leave to the photons what they find of a lamp through glass or by a mirror, so
that caustics are no longer their specks. `causticPhotons` sets their number: 0 in the library, 131072 in the app's
previews, 4 times as many in its full renders; `--caustic-photons=<n>` and the slider *Caustic Photons*.

Tried and dropped: starts from an additive sequence in five dimensions (a pattern common to all seeds) and discs of a
fixed number of neighbours (with both changed, the noise under the ball went from 12.6 to 6.9 %); discs without a
boundary correction (0.71 of the light on the Cornell box's box); blocks of photons sorted by their lights or split by
their discs' sizes (more or as many blocks per lookup).

| Scene of the measurement above | Mean Y  | Against the reference |
|--------------------------------|---------|-----------------------|
| the reference (this session's) | 0.0197  |                       |
| before                         | 0.01721 | -13 %                 |
| with photons, two seeds        | 0.01949 | -1 %                  |

The item doesn't tell its camera; in this view the light under the ball is a smaller part of the image, so
the means are others.
The irradiance per place under the ball, the reference per the photons' (`Raytracer_test`'s set-up, the lamp's middle
moved by the shift): the focus 0.0794 for 0.0798, its rim 0.0655 for 0.0695 and 0.0210 for 0.0178 (blurred by the
discs), the shadow around it 0.00470 for 0.00467 and 0.00341 for 0.00332, beside the ball 0.00716 for 0.00725.

Costs, paired runs of previews (the CPU time per that before): Cornell box 1.080, Studio 1.078, Forms 1.070, Scattering
1.101, Neon 1.043, Materials 1.358; Light Colors 1.007 and Meshes 0.988 (no glass or mirror that a lamp lights:
byte-identical), Cornell box with 0 photons 1.001 (byte-identical). Single runs of full renders with 8 and with 2 times
the photons: Cornell box 1.17 and 1.11, Studio 1.18 and 1.09, Materials 1.71 and 1.54. The noise between two seeds:
Cornell box 0.92 to 1.55 %, Studio 7.2 to 8.4 %, Materials 2.7 to 2.8 %, the ball's set-up 0.4 to 7.0 % (the focus
itself, which wasn't there); full renders 0.64 to 0.8 %, 2.5 to 2.9 % and 1.6 to 1.7 %.

What stays as it was, by choice: the environment's light, the fog and glowing objects that are no lights send no photons
(the first two pass glass straight, the third is what diffuse rays find); a surface inside solid glass takes the lamps'
light straight; a rough opaque surface's reflection is found by glossy rays alone; infinite planes throw no caustics. An
absorbing glass takes its share of the light that enters it, but not of what is reflected inside it again (the rays do
it that way too, which makes a reference of absorbing glass too bright).

Tests: `Raytracer_test` (`aGlassBallFocusesALampsLight`: the focus within 5 %, the shadow around it and the ground
beside it within 3 % of the reference; `aMirrorThrowsALampsLightOnTheWall`; the two tests of the pane with photons too),
`bends_light_test`, `CausticCaster_test`, `CausticPhotonTree_test`, `trace_caustics_test`, `scrambled_sobol_point_test`.

### Commits

- `204285aa` feat: caustics by photons: the light of the lamps that glass focuses and mirrors throw on diffuse surfaces
