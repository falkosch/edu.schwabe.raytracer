# The light's further bounces

## Motivation

A diffuse ray's hit is lit by the lamps and the sky, and there the light ends. What it would send on to the next wall is
black, since no scene has an ambient light any more. By our own measurements without the ambient light, which stood for
the rest, the Cornell Box is 14 % darker, Halloween 11 % and the dark spot scenes up to 20 %
(`sources/raytracerui/CLAUDE.md`). How dark they are against the truth has never been measured.

It shows most in the corners of closed rooms, in light walls and in the near infrared, where leaves reflect and pass on
most of the light.

The same work may make renders **faster**: the hits of diffuse rays ask for 1 to 7 shadow rays each (Interior 7.4,
Halloween 4.1, Space Station 2.8), and a photon map could answer most of that at once.

## What is there

- `traceHeatBounce`: a thermal camera's diffuse hit sends one ray on, as often as its albedo says (Russian roulette).
  For heat one more bounce costs 22 to 37 % CPU time and 10 to 16 % more noise in a preview; all bounces 25 to 110 %.
- The caustics' photons: a tree with lookups at any point (`CausticMap::lightAt`), a coarse version for diffuse rays'
  hits. The photons only fly to glass and mirrors today, and only from lamps.
- The irradiance records' levels: a coarser level is complete when the next one starts.

## Step 1: how much light is missing?

- Let light use `traceHeatBounce` behind a switch, with many rays and no limit of bounces: the reference.
  (Or the path tracer of `rendering-tracing-modes.md`, if it is there first.)
- For the six scenes of `rendering-path-guiding.md` and Infrared Garden: the light per fifth of brightness with 1, 2, 3
  and all bounces. Pictures side by side.
- **Stop** if two bounces are within 2 % of one in every scene, seen by the median pixel. (Not expected.)

## Step 2: the candidates

**A. One ray on, by roulette.** What the thermal camera does. The smallest change, no bias, works for every light
source, the sky and glowing objects too. It costs a ray and its shadow rays, so more than heat's 22 to 37 %.

**B. A global photon map, read by the diffuse rays' hits** (Jensen's course, p. 156-161). Photons from the lamps bounce
through the scene and are stored at each diffuse surface. A hit reads the light around it in place of tracing on.

- All further bounces for one lookup. The course's picture has 200000 photons for this map and calls it coarse, as the
  rays blur it. Ours reads 131072 photons for the caustics.
- **It can also replace the hits' own shadow rays** where a pixel doesn't look closely. This is the only candidate that
  may save time. A lookup must then cost less than the 3 to 7 shadow rays it replaces.
- Photons from the sky, the sun through windows and glowing objects are missing. In the Interior and the Space Station
  most light comes that way. The portals know where to send the sky's.
- Light leaks through thin walls and dark corners, where photons lie on the other side. The probe rays that measure a
  photon's disc today help, at a price.

**C. Diffuse rays read the coarser records.** A ray's hit takes the irradiance of a record nearby, if there is one that
covers it. Nearly free, and each level adds a bounce. But records lie only where the camera looks, and what the hit
doesn't find stays black, so the light would change with the view. Only as a helper beside A: read where a record
covers the hit, else send the ray on.

**Limit for near hits.** Where points of light stand in for surfaces (B with few photons, or reused hits), Kollig and
Keller (2004) bound the geometry term at b and let the point's own ray add what the bound took, by max(G - b, 0) / G. No
bright spots in corners, no light lost, and those rays may be short.

## Step 3: decide

- A first: it is the reference anyway. Then B's saving on paper: the lookup's cycles against the
  shadow rays' in Halloween and the Interior.
- B only if it saves at least 15 % of the CPU time there, all its photons included.
- A control *Light Bounces* beside the thermal camera's *Heat Bounces*: far left is one bounce, the fastest.

## Done when

- The light per fifth of brightness is within 2 % of the reference with all bounces, in all scenes above.
- The price in CPU time per scene stands here. With A at most 40 % for a preview, or the user decides.
- The scenes' lights are looked at once with the user: brighter rooms may want dimmer lamps.
- Check renders, performance review, guidance and the README's screenshots, nearly all of which change.

## Risks

- **All scenes get brighter.** They were tuned with one bounce. Do this before the next round of screenshots, not after.
- **Three items touch the same rays**: this, `rendering-path-guiding.md` and `rendering-irradiance-caching.md`. Guiding
  gains more with further bounces, so its step 1 is best measured with them.

## Sources

- Jensen et al. 2003, "Monte Carlo Ray Tracing", SIGGRAPH course 44, p. 115-119 (roulette), 153-161 (irradiance caching,
  photon mapping) (`.documents/global-illumination/jensen-2003-monte-carlo-ray-tracing-course.pdf`)
- Kollig and Keller 2006, "Illumination in the Presence of Weak Singularities", in the MCQMC 2004 proceedings, p. 245
  (`.documents/sampling/niederreiter-2006-mcqmc-2004-proceedings.pdf`)
- Lafortune and Willems 1993, "Bi-directional Path Tracing"
  (`.documents/global-illumination/lafortune-1993-bidirectional-path-tracing.pdf`), and Cline, Talbot and Egbert 2005,
  "Energy Redistribution Path Tracing", https://doi.org/10.1145/1073204.1073330
  (`.documents/global-illumination/cline-2005-energy-redistribution-path-tracing.pdf`): read and left out. Both need
  whole paths, and the photons already bring what they are best at

## Related backlog items

- `rendering-tracing-modes.md`: takes the code apart that this item changes, and gives the reference
- `DONE/scene-catalog-review.md`: no ambient light, further bounces left to an item of their own (this one)
- `DONE/illumination-false-colour-sensors.md`: heat's further bounces
- `DONE/rendering-emitters-behind-glass.md`: the photons
- `rendering-irradiance-caching.md`, `rendering-path-guiding.md`: the first bounce

## Key files

- `sources/raytracing/src/raytracing/Raytracer.cpp`: `traceHeatBounce` and its call, `traceDiffuseReflection`
- `sources/raytracing/src/raytracing/shading/caustics/`: `CausticPhotonTracer`, `CausticPhotonTree`, `CausticPairs`
