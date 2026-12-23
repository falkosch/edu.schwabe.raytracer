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

## Open questions

- Whether the fog's light should come back to surfaces at all (the halo that lights its surroundings): diffuse rays
  would need in-scattering at their hits' distances, at 16 to 256 rays per hit the most expensive place.
- The neon sign is one mesh light of 568 facets: a point of it per distance is noisy near the sign, where its halo is
  brightest. Distances around the nearest tube's axis (equi-angular to a segment) could help.
- A fog's light through glass (shadow rays through the potion) follows `transmitShadowRay` and needs no extra work,
  but the part of the ray inside the glass isn't fog.
- Emissive objects that are no lights (the spider's and the coffin's eyes) get no halo: they have no shadow rays.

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

- `DONE/rendering-subsurface-scattering.md`: a medium inside objects; its random walk (option 2, built) shares the phase
  function, the spectral coefficients and the question of which medium a ray is in
- `DONE/illumination-emissive-surfaces.md`: lights whose radiance varies over their area, the same factor per sampled
  point
- `DONE/rendering-performance.md`: shadow rays are most of the cost
- `DONE/rendering-distribution-noise.md`: the method for measuring noise against a reference
