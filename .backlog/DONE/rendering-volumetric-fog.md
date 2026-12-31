# Volumetric fog: visible light beams, halos around lights, ground mist

## Motivation

The space between the objects is empty: light only shows where it meets a surface. The Halloween scene
(`data/scenes/halloween.json`) asks for the opposite: narrow spots whose beams are visible, a projected moon with a
bat's shadow as a shaft in the air, a halo around the neon sign, the candles and the lantern, mist over the floor and
steam over the cauldron. Distance would show too: the back wall paler than the foreground.

The shading has no participating medium. What comes nearest: Beer-Lambert absorption inside a dielectric
(`beerLambertTransmittance`), which darkens but doesn't scatter, and partly transparent surfaces (the scene's ghost:
a matte material with a `transmittance` channel). Beams faked with those (a glowing cone, sheets of noise) have hard
outlines, no shadows in them, and cost a level of trace depth each.

Goal: a light fog, scattering once, whose beams have the spots' real shape (soft edges, gobos, barn doors, objects'
shadows), at a preview cost in the range of the other effects, and no change at all in scenes without it.

## What to compute

Along a ray from its origin to its hit at the distance d, with the extinction coefficient sigma_t = sigma_s + sigma_a
and the transmittance T(t) = exp(-sigma_t t):

    L = T(d) L_surface
      + integral from 0 to d of  T(t) sigma_s  (sum over the lights of  p(angle) E(t) V(t) T(to the light))  dt

E is the light's fluence at the point (no cosine, as there is no surface), V its visibility by a shadow ray, p the
phase function (Henyey-Greenstein: one parameter g, forward scattering for mist). Light that scatters more than once is
left out: in a light fog (an optical depth well below 1 across the scene) it is little. The ambient light, the stand-in
for what isn't traced, can stand in here too: sigma_s / sigma_t (1 - T(d)) times its radiance.

## The idea

### 1. One homogeneous medium in a box

- **Model:** a `FogModel` of the scene, off by default: the distance over which the light falls to 1/e (as the
  absorption lengths are given, a number a user can tune by eye), a colour (the single-scattering albedo, per
  wavelength by the context's reflectance spectra), g, and a region (a box; the whole Cornell box for the scene). The
  region bounds the rays that leave the scene, whose distance is infinite.
- **Where:** `Raytracer::trace(const Raytrace&, RaytracerCache&)` knows the ray, its hit distance and what the hit
  returns: both exits (background and surface) go through one function that attenuates and adds the scattered light.
  Mirror images, glass and glossy reflections get their fog by the recursion, with fewer samples by the ray's
  visibility index, as the area lights' shadow rays (`SceneShader::areaLightSamples`).
- **Inside objects there is no fog:** a refracted ray in glass skips it (`leavingMaterial`).
- **The surfaces' light:** shadow rays lose T along their way (`computeLitAreaFraction` and the area lights' lit
  fractions), which matters for the look: otherwise surfaces are as bright as in clear air and the fog only adds.

### 2. Sampling: only where the light is

The scene's spots are narrow: samples spread over the whole ray would mostly miss the beams, and be noisy where they
hit. Two steps make them good:

- **Clip the ray to the light.** A spot lights only inside the cone of its field angle (a frustum for rectangular
  shutters): its intersection with the ray is an interval, or nothing, for a few operations. Most pixels skip most
  spots. Lights without a cone take the whole ray within the region.
- **Equi-angular distances within the interval** (Kulla and Fajardo 2012): a density proportional to the inverse square
  of the distance to the light, which cancels the falloff that makes halos and beams noisy near the light. Stratified,
  shifted per pixel and sub-sample by the hashes of `Raytrace::seed`, so that a render stays deterministic. Area lights
  take the angles around a sampled point of the light.

At each distance one shadow ray to the light. What a spot sends to the point exists already: the share of the emitter
seen through the shutter, the honeycomb, the gobo (`SpotLightGeometry::goboAlong`, `pointEmitterFactor`), the lens. The
lights' shading functions take a surface, though (`SceneIntersection`, its normal's cosine, its horizon), and their
exact form factors are irradiances. For a point in the air, the fluence of a light's sampled points is enough: the
radiance times the cosine at the light per squared distance and density, plain Monte Carlo over its points. Each light
kind's geometry needs that one function (a point on the light, its radiance towards a point, the density).

Distances, phase function, transmittance and cone shares in lanes (`Float8`: 8 distances of one light), the shadow rays
one by one, as the point lights (`PointLightLanes`).

### 3. Few samples and the denoiser

- 1 to 4 distances per light and pixel in the preview, interleaved: neighbouring pixels take different strata (Toth and
  Umenhoffer 2009), so that 4 x 4 pixels together see 16 or more.
- The à-trous denoiser is guided by the surface's normal, depth and albedo, which know nothing of the fog before it: a
  beam over a textured wall would keep its noise at every edge of the texture, and its own edge could blur over a plain
  wall. So the scattered light goes into an image of its own, filtered by the depth alone (it is smooth but for shadow
  shafts), and is added to the denoised surfaces, which were attenuated before.
- `fogSamples` (a cap like `glossySamples`; `--fog-samples=<n>`, a slider in the Config panel). 0, as in Whitted
  renders: the attenuation and the closed-form light of the lights without shadows (Sun et al. 2005 for point lights;
  for a spot within its interval), no shafts.
- Diffuse rays and irradiance records: the attenuation only, at first. The fog's own light on surfaces (the beam that
  brightens the wall beside it) is a second bounce.
- Adaptive sampling sees the fog's noise in the pixels' spread and needs nothing.

### 4. Fog that isn't even

- **Height:** a density that falls exponentially with the height has a closed-form optical depth along any ray (Wenzel
  2006): ground mist without marching. First, as it costs nearly nothing.
- **Noise:** wisps by the Perlin or Simplex noise the materials have (`NoiseGeneratorMap`), a factor on the density at
  the sampled distances. The transmittance then has no closed form: a few steps along the ray, or ratio tracking
  (Novák et al. 2014) for an unbiased one.
- **Volumes:** fog in a form (an ellipsoid of steam over the cauldron, a box), by the entry and exit distances the
  forms compute already.

## Cost (an estimate, not measured)

The Halloween preview (512 x 512) traces 39 million shadow rays for its 15 lights in about 8 s. All lights at 4
distances per pixel would add 262144 x 15 x 4 = 16 million, about 40 %; clipped to the cones, the 7 spots cost a
fraction of their share. If the flames and the neon sign (a mesh light) turn out to dominate: pick the lights by their
unshadowed light along the ray, as the hits of diffuse rays pick point lights (`manyLightSamples`), or a switch per
light (`"fog": false`), as film renderers have.

## Steps

1. The homogeneous medium: attenuation along camera and shadow rays, point and spot lights with a point emitter,
   `fogSamples`, scene file, schema, explorer, command line. Check: a ray through a medium without shadows agrees with
   the closed form; albedo 0 gives pure Beer-Lambert; without a fog every scene renders byte-identical.
2. Spots with an area emitter, lens, gobo and barn doors; sphere, box, disc, tube and form lights.
3. The separate image and its filter; interleaved samples.
4. Height falloff, then noise and volumes.
5. The Halloween scene: a thin fog over all of it, denser near the floor; the lights' brightness tuned again (the fog
   takes light from the surfaces and adds it to the air), its ambient brightness at Ward's fixed point.

Step 1 alone shows whether the look is worth the rest: the scene's key, rim and moon spots carry it.

## Sources to read before designing

Cited from memory for this item, not checked yet:

- Kulla and Fajardo 2012, *Importance Sampling Techniques for Path Tracing in Participating Media* (equi-angular
  sampling, lights of an area)
- Sun, Ramamoorthi, Narasimhan and Nayar 2005, *A Practical Analytic Single Scattering Model for Real Time Rendering*;
  Pegoraro and Parker 2009, *An Analytical Solution to Single Scattering in Homogeneous Participating Media*
- Toth and Umenhoffer 2009, *Real-time Volumetric Lighting in Participating Media* (interleaved samples)
- Wenzel 2006, *Real-time Atmospheric Effects in Games* (height fog)
- Novák, Selle and Jarosz 2014, *Residual Ratio Tracking for Estimating Attenuation in Participating Media*
- Novák, Georgiev, Hanika and Jarosz 2018, *Monte Carlo Methods for Volumetric Light Transport Simulation* (survey)

## Related backlog items

- `rendering-subsurface-scattering.md`: a medium inside objects; its random walk (option 2, built) shares the phase
  function, the spectral coefficients and the question of which medium a ray is in
- `illumination-emissive-surfaces.md`: lights whose radiance varies over their area, the same factor per sampled
  point
- `rendering-performance.md`: shadow rays are most of the cost
- `rendering-distribution-noise.md`: the method for measuring noise against a reference

## Resolution

Done 2026-12-25, all five steps: up to 8 `FogVolume`s (`SceneShader::setFog`), everywhere, in a box or in an ellipsoid,
with a falloff by the height, soft edges and wisps, in scene files (`"fog"`), the explorer and the command line
(`--fog-samples`, 8). Step 12 of the rendering pipeline in `sources/raytracing/CLAUDE.md` describes it.

### What differs from the plan

- **The samples are shared by the lights.** Instead of 1 to 4 distances per light, a ray takes 8 samples for all of
  them, each a point of the ray and a light picked together by about what they bring unshadowed (`FogRow`: 8
  equi-angular strata per light, within the part of the ray the light reaches). The plan's estimate was 40 % more shadow
  rays; Halloween takes 6 %.
- **The light's point** is one of 8 by what they bring (resampled importance sampling, Talbot et al. 2005), so that only
  the shadow is noisy, not the light's shape, gobo or image (`LightFluence`).
- **No Sun et al. 2005 for renders without samples:** each light at the middles of its 8 strata, for every light type
  alike.
- **No ratio tracking** for uneven fog: 8 places of the ray, one per stratum of the closed form's optical depth. In a
  fog of the depth 0.05 ratio tracking takes all or twice the light from every twentieth ray.
- **The wisps have a noise of their own** (`WispNoise`, a table), not the materials' generators: with those, point by
  point, a preview of Halloween in a mist took 200 s of CPU time, with the table 118 (103 without fog).
- **Interleaved samples** by Roberts' R2 sequence over the pixels, not in blocks of 4 x 4.

Of the sources, Kulla and Fajardo, Sun et al., Wenzel and Novak et al. 2014 were read; Toth and Umenhoffer 2009 couldn't
be (the publisher refuses automated access).

### The fog image's filter

Halloween in a mist with wisps, a preview against 256 unfiltered samples per ray (root mean square of the 8-bit values'
differences):

| Samples | Unfiltered | 1 pass | 2 passes | 3 passes |
|---------|------------|--------|----------|----------|
| 4       |            |        | 1.69     | 1.99     |
| 8       | 4.48       | 1.87   | 1.63     | 1.95     |
| 16      |            |        | 1.48     |          |

Three passes blur the beams' edges. A weight by the brightness kept them (1.6 to 1.9), but also single bright samples as
specks. 8 samples take 1 to 2 % more CPU time than 4.

### Halloween

A haze in the whole box (1/e over 16), ground mist with wisps (falloff height 0.1) and an ellipsoid of steam over the
cauldron. All lights 1.2 times as bright; ambient light 0.0296 by Ward's fixed point (means 0.0580 and 0.0579).

### Cost

CPU time, new per old. Paired runs on one thread each, pinned to P-cores, mean and standard error; the full render one
run each on all cores:

| Scene                                       | Ratio           | Rounds |
|---------------------------------------------|-----------------|--------|
| Halloween with its fog per without, preview | 1.138 +- 0.004  | 6      |
| Halloween, full render                      | 1.175           | 1      |
| Cornell box (no fog)                        | 1.006 +- 0.006  | 7      |
| Showcase (no fog)                           | 1.006 +- 0.011  | 6      |
| Lighting (no fog)                           | 1.008 +- 0.004  | 14     |
| Light Shapes (no fog)                       | 1.003 +- 0.011  | 9      |

A sampling profile of the Halloween preview (before blocked shadow rays skipped the fog) has 15 % of the samples in the
fog: 8 % the shadow rays' transmittance (5 % in soft edges and wisps), 7 % the scattering. 34.3 million shadow rays for
32.3.

At first scenes without fog lost more: Lighting 2.5 and 2.9 % (10 and 16 rounds; the same executable against itself 0.2
%). `Fog::transmittance` was inlined into every loop of shadow rays; it and `Raytracer::passThroughFog` are now
`ARCH_NOINLINE`, and blocked shadow rays skip the fog.

### Tests

The transmittance against the closed form and numeric integrals, black fog as pure Beer-Lambert, overlapping volumes,
the parts of a ray each light reaches, each light type's fluence against the light the scene shader gives a surface, the
scattered light with and without shadows, the wisps' mean and range, the fog image's filter at depth edges, frames with
and without the denoiser; the model, scene files, schema, compiler and the explorer's rows. `release`, `high-precision`
and `clang-release` pass (raytracing 1346, scenemodel 285, raytracerui 66, shading 99, primitives 132, vectorization
3789 tests), and MSVC and clang-cl render Halloween byte-identical. The other two builds found what `release` didn't: a
table of `AlignedAllocator<Float>` read as `Float8` (it aligns to a `Float`; clang crashed) and a shift count that is
ambiguous for 64-bit lanes. The Cornell box, Lighting, Showcase and Halloween without its fog are byte-identical to the
state before.

## Fogs in the shape of a form

Asked for after the first version: the inverse of the scene as a shape, and a CSG-shaped volume.

- **The inverse of the scene is what `everywhere` already was**: a ray collects fog up to the first surface, and one
  inside an object none. Shadow rays were the exception, which counted their way inside glass as fog; now they lose the
  fog's part of the way in the air alone (`transmitShadowRay`). Halloween changes by that at its glass.
- **`FogShape::Form`** takes any solid: CSG nodes and layers, closed meshes, the analytic forms, a plane's half-space.
  The parts of a ray inside it are the spans that CSG uses (`Form::findSpans`), so a fog may have holes and gaps. Up to
  32 parts per ray; a hard edge, no softness. In scene files `"shape": "form"` with `"form"` and `"scale"`, in the
  explorer the shape *Form* with the form's rows.
- **A dense fog in a haze** was speckled, whatever its shape: a light's 8 strata lay over the whole ray, the dense part
  in one or two of them. A part at least twice as dense as the ray's mean now has 8 of its own (`FogWay::parts`), and
  its end is the depth that the fog image's filter goes by. The Fog Shapes scene's shapes, a preview against 256
  unfiltered samples (root mean square of the 8-bit values' differences): 7.2 with the strata alone, 4.7 with the
  filter's depth too. Halloween 5.6 with both.

The scene Fog Shapes (`data/scenes/fog-shapes.json`) shows a CSG form, a ring, a CSG layer and a mesh as fogs in a haze:
13.7 s of CPU time for a preview, 8.5 without the fogs (three runs each).

CPU time, new per old (paired runs on one thread each; Fog Shapes against the forms without strata of their own):

| Scene       | Ratio           | Rounds |
|-------------|-----------------|--------|
| Fog Shapes  | 1.006 +- 0.006  | 6      |
| Halloween   | 1.005 +- 0.004  | 4      |
| Cornell box | 0.997 +- 0.006  | 8      |
| Showcase    | 1.002 +- 0.004  | 8      |
| Lighting    | 0.981 +- 0.007  | 12     |

The Cornell box, Lighting and Showcase are byte-identical to the state before. Tests: sphere, box and cube mesh as forms
against the ellipsoid and the box, a box without a ball plus the ball against the box (transmittance, density, scattered
light), a half-space, up to 50 parts along a ray, a shadow ray through glass, the parts' rows against a numeric
integral, the spread of a small dense fog's samples, the scene files, schema, compiler and explorer. `release`,
`clang-release` and `high-precision` pass (raytracing 1357, scenemodel 287, raytracerui 66, shading 99, primitives 132,
vectorization 3789).

## Where fogs meet, and the fog while a preview is traced

Two complaints after that: noise where fogs or the parts of a form meet, which a single shape doesn't have, and
previews of Fog Shapes whose fog is dark and colourless while they are traced.

- **The noise's cause:** the strata were cut evenly over the whole ray (or the dense part of it), so a stratum lay half
  in a fog and half in a gap or in another fog, weighed by its middle. Samples on the other side of the jump were up to
  20 times too bright (the weights' floor of 5 %), in full renders too. Now the ray's fog is cut into segments at every
  bound of a volume and of a form's part (`FogWay::segments`, in place of `parts`), and each has strata of its own (16
  per light with several segments, 8 with one). In a segment whose fog takes more than the light's falloff varies, the
  strata are even in the transmittance instead of the angle.
- **The filter** went by the depth and stopped at the shapes' outlines, where the noise stayed. It now filters the
  light per the light each pixel is expected to have (`FogScattering::expected`), which has the outlines and no noise.
  What that took: an expected light alike in all spectral contexts (`FogContext`'s reference: else the pixels' dither
  over the wavelengths, or a lamp's lines, would show in it), soft edges at 8 fixed places of a ray instead of shifted
  ones, wisps left out of it, a beam's soft edge in it (`FogLight::sharesAt`: the hard edge of the beam's bounds showed
  as a dark line through a soft ellipsoid), and no taps whose expected light is three times the pixel's or a third (the
  shadows in a dense fog darkened the haze around it).
- **The preview's tiles** had the fog's shade without its light, which came with the filter after the denoiser. The
  pixels now hold it from the start, and the denoiser gets the image without it.
- **Found on the way:** a ray into the open sky through ground mist lost all the light of the sun and the sky that the
  mist scatters: the strata of a distant light lay evenly over a way without an end. A black band stood at the horizon
  of an outdoor scene in a mist. A fog that thins out with the height now ends for the samples where all but a
  thousandth of its depth lies before.

Previews against 256 to 512 unfiltered samples (root mean square of the 8-bit values' differences, the part of the image
with the fogs): Fog Shapes 4.4 to 1.2; two fogs that overlap, a union and a hollow box 4.2 to 1.1, in a haze 3.3 to 1.1;
a full render of these 2.5 to 1.8. The specks that a preview without the denoiser still shows at Fog Shapes' floor and
wall are the diffuse rays' and show without fog too.

CPU time, new per old (paired runs on one thread each): Fog Shapes 1.027 +- 0.010 (6 rounds), Halloween 1.004 +- 0.001
(3), Showcase, which has no fog, 0.999 +- 0.002 (6).
The Cornell box, Lighting and Showcase are byte-identical. Tests: the segments' bounds and losses, no stratum over a
jump, the strata's sums where fogs overlap, the brightest of many pixels' samples there, a beam's edge, the expected
light over 16 contexts with a sodium lamp, the filter's outlines, a ray into the sky, a stopped render's tiles.
`release`, `clang-release` and `high-precision` pass (raytracing 1366, scenemodel 287, raytracerui 66); MSVC and clang-cl
render Fog Shapes byte-identical.

## What the fog left out

The eight points that stayed open after the parts above:

- Whether the fog's light should come back to surfaces at all (the halo that lights its surroundings): diffuse rays
  would need in-scattering at their hits' distances, at 16 to 256 rays per hit the most expensive place. Now they take
  the ambient light's part alone.
- Emissive objects that are no lights (Halloween's spider's and coffin's eyes) get no halo: they have no shadow rays.
- The neon sign is one mesh light of 568 facets: a point of it is one of 8 candidates by what they bring, but its place
  on the ray goes by the sign's middle (`FogLight::center`). Not measured by itself; equi-angular distances to the
  nearest tube's axis could help where its halo is brightest.
- The environment's light in a fog ignores the portals: a room lit by the sky through a window would have a noisy
  shaft.
- A fog in the shape of a form has a hard edge: a soft one needs the distance to the form's surface, which the forms
  don't tell. A ray takes at most 32 parts of it, what lies beyond them is left out.
- The picks along a ray know nothing of the fog between a point and the light: a dense fog's side away from the light
  is noisier than its lit side (the samples near the lit side bring hundreds of times the others' light). The fog's
  transmittance towards the lights at the strata's middles would tell, at the price of 8 to 16 more of them per light
  and ray, which forms make expensive.
- The transmittance of uneven fog by 8 places per ray is a little biased.
- Fogs can't be selected or dragged in the window, only edited in the explorer.

### Resolution

All done 2026-12-26.

- **Fogs selected and dragged in the window.** Object mode picks a fog by the handle at its middle, before anything in
  the image, or by its bounds where the image shows no object; it outlines them, moves the selected one by the
  right-drag and scales it by the left-drag. Fogs that are everywhere have no place: the explorer alone selects them.
- **Portals.** The environment's directions in a fog go through the portals by the share of all directions they fill at
  each point (`EnvironmentPortals::seenShares`), and the sun's strata are cut at the shafts that come in through them
  (`PortalShafts`). A room in a haze behind a window (undenoised, root mean square of the 8-bit values' differences to a
  render of many samples): 50.5 to 6.3, a room with sun 49.0 to 6.0, for 11 % more shadow rays.
- **A form's soft edge**, by a table of 48^3 depths from the ends of the form's spans (`FormDepth`, at most 20 ms per
  form). Fog Shapes with soft edges takes 16.2 s of CPU time for 15.7. Beyond 32 parts along a ray the rest counts as
  one with the last: nothing is left out.
- **Halos of glowing objects** that are no lights: form lights for the fog alone (`objectGlows`). Halloween has 15 such
  objects; 1.1 +- 0.8 % more CPU time, 2.9 % before those too dim to show were skipped.
- **The fog's light on surfaces.** The question was whether it is worth its cost: it is visible, the mean of the 8-bit
  values goes from 53.2 to 55.0 in Halloween, 76.8 to 81.1 in Fog Shapes and 50.4 to 53.9 in a dense fog. With every
  diffuse ray and all lights it took 37 % (Halloween) and 68 % (Fog Shapes) more CPU time. Each diffuse ray now takes
  one sample of two lights, the more rarely the thinner its fog: about 6 and 14 %. The noise of denoised previews
  between two seeds rises from 2.28 to 2.41 and from 0.78 to 0.99.
- **The fog on the way from the light** counts for a stratum where the fog is dense enough to shade itself: a dense
  fog's noise 2.32 to 0.63, Fog Shapes' 1.48 to 1.24. Fog Shapes takes 12 % more CPU time for it, Halloween, whose fogs
  are thin, none.
- **The neon sign's places on the ray** go by up to 8 centers of its light (`LightParts`) instead of its middle: the
  noise by the sign 3.14 to 1.49, beside it 1.92 to 1.12, three long tubes 3.81 to 2.85.
- **The bias of uneven fog's transmittance:** too bright by 0.8, 3.4 and 14 % at the depths 1, 2 and 4 (30 wisps along
  the ray; 1.3, 5.2 and 22 % with 100). Half the variance of the depth comes off now: at most 0.6 % at the depths 1 and
  2 (4 wasn't measured again).

**A mistake found on the way:** eight places of `FogLight.cpp` took `OneHalf<Float>()`, which is 1.5, for a half. It
gave the lights' powers and centers wrong, which only place the samples: more noise, no wrong light. A test now holds
each light's estimate against its real light (`LightFluence_test`: over all directions from far away and close to it,
and along its axis, a spot's within a factor of three, the others' far away within a tenth); 1.5 for any one of the
eight halves fails it. It found three more: a mirrored hull between rectangles counted as if its whole opening glowed (5
times its light along the axis, 28 times over all directions; now 0.4 and 2.3 times), its traced bounces nearly half as
much again though all of a short one's come as mirror images (now a quarter), and a honeycomb didn't narrow its spot's
cone (4.1 times, now 2.4). The bounces of a hull between discs are still counted evenly in front of it: right along the
axis (1.2 times), 8 times too much over all directions. No scene of the catalog has such a spot in a fog: Fog Shapes and
Halloween stay byte-identical.

CPU time of all of it, new per old (paired runs on one thread each):

| Scene       | Ratio           | Rounds |
|-------------|-----------------|--------|
| Halloween   | 1.077 +- 0.007  | 4      |
| Fog Shapes  | 1.229 +- 0.006  | 6      |
| Cornell box | 1.003 +- 0.004  | 12     |
| Showcase    | 0.998 +- 0.005  | 12     |
| Lighting    | 1.005 +- 0.006  | 12     |

The Cornell box, Lighting and Showcase are byte-identical. Tests: picking, dragging and the explorer's rows for fogs;
the portals' share of all directions against their solid angle, the shafts, the same light with and without a portal;
forms' depths, soft edges, rays through many parts; the halo of a glowing ball against a sphere light's, the glows'
upkeep; the diffuse rays' mean over eleven lights against all samples; the parts of a light; the wisps' transmittance
against its mean. `release`, `clang-release` and `high-precision` pass (raytracing 1385, scenemodel 289, raytracerui 70,
shading 99, primitives 132, vectorization 3790); MSVC and clang-cl render Fog Shapes and Halloween byte-identical.

## The lowest setting was the slowest one (2026-12-30)

`fogSamples` 0 took every light at 8 or 16 points of each ray in fog, whether it showed or not, and in fogs of many
lights skipped the choice of those that count: moving the slider to 0 made the Procedural scene's preview five times
slower, and the camera's way into a fog showed as a jump of the render time (the Space Station's smoke at the control
room's hatch, the Interior's haze behind the glass), at the same number of rays.

### Resolution

First each light that shows took 4 exact points in place of 8 or 16, and the faint ones only what their rows say, a
guess or an estimate. That made 0 as fast as 1 in the Space Station, but not in the scenes where many lights show: a
light's exact point costs about what a sample's shadow ray does, and 0 took several where 1 takes one.

Now 0 does less than 1 by construction: no shadow rays and no exact points but the distant lights', an estimate of 8
lights at a time (`FogLightLanes::estimates`) for those that shine in all directions, the rows' own light for beams and
one-sided lights, and what gobos, images, honeycombs and mirrored hulls let through as a mean per light and frame
(`UnsampledFogLight`). What it gives up: these patterns in the beams, and the exact brightness beside a lamp.

### Checks

CPU time of a preview on six E-cores, all other samples at 0; 0 per 1: both at the same moment, the cores swapped, the
median of one to six rounds; the mean and largest difference of the 8-bit values between 0 samples before and after:

| View                        | 0 before | 0 after | 0 per 1 sample | Mean difference | Largest |
|-----------------------------|----------|---------|----------------|-----------------|---------|
| Procedural                  | 180 s    | 26 s    | 0.75           | 0.8             | 5       |
| Interior, outside the glass | 29 s     | 8.5 s   | 0.88           | 0.5             | 18      |
| Space Station, the start    | 39 s     | 9.3 s   | 0.94           | 0.2             | 13      |
| Space Station, the corridor | 45 s     | 11 s    | 0.94           | 0.3             | 3       |
| Space Station, in the smoke | 44 s     | 12 s    | 0.96           | 0.5             | 4       |
| Space Station, at the hatch | 38 s     | 8.7 s   | 0.92           | 0.1             | 1       |
| Halloween                   | 103 s    | 11 s    | 0.85           | 1.0             | 46      |
| Fog Shapes                  | 15 s     | 6.1 s   | 0.91           | 1.7             | 27      |
| Spot Reflectors             |          | 24 s    | 0.92           | 1.3             | 191     |
| Spot Optics                 |          | 2.3 s   | 0.91           | 0.6             | 135     |

(The largest differences are at the spots' openings and the edges of their beams.) With reflections 0 per 1 is 0.94 in
the Space Station, 0.84 in Halloween and 0.94 in Fog Shapes. With 1 and 8 samples Halloween, Fog Shapes, Spot
Reflectors and the Space Station render as before, byte for byte.

The Config panel's other sliders had the same defect where 0 stands for all: *Many-Light Picks* and *Area Light First
Rays* had their slowest setting at the left end. All is at the right end now, and *Adaptive Threshold* goes from the
largest to the smallest.

## Commits

- `9825d4b6` feat: fog: haze, ground mist with wisps, steam and smoke that scatter the lights' light once, so that
  beams, halos and shadow shafts show (the parts before *What the fog left out*)
- `8eb58e09` feat: fog: its light falls on the surfaces around it, glowing objects have halos, rooms with portals are lit
  through them, forms may have soft edges, and Object mode selects and drags fogs in the window (*What the fog left
  out*)
- `879a5260` perf: fog without samples is an estimate, the fastest setting
- `4fc4bfec` fix: the Config panel's sliders have the fastest render at the left
