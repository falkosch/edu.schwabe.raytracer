# More light types (done parts)

Carved out of `.backlog/illumination-light-types.md`. The spots' glowing opening and housing, the anchor for
directional lights and the further light types stay open there, with the spots' design they build on.

## Spot lights: phases 1 and 2

1. Shading: the spot in `LightInfo`, the visible region (polygons, form factor, samples), the honeycomb, the point
   emitter in the lanes; tests against numeric integration (irradiance, beam and field angles, transmission). Glossy
   rays and mirrors don't see spots yet.
2. Scene model, scene files, compiler, explorer, picking by a box, the overlay's cone, the spot scene.

### Resolution

- Raytracing: `LightInfo::spot` (`SpotLightGeometry`: the frame, the emitter's and the shutter's shapes and half sizes,
  the length, the honeycomb's slope). `SpotLightPatch` is the part of the emitter a point sees through the shutter:
  the shutter projected onto the emitter's plane (scaled by (h + length) / h, shifted by -length / h times the point's
  offset from the axis) intersected with the emitter in 2D (rectangles exactly, discs as polygons of 32 edges and their
  area, two discs' lens built from its arcs), clipped at the horizon. Its exact form factor lights the point, so the
  beam's soft edge needs no samples and shows no noise, also in Whitted renders. `SceneShader::sampleSpotLight` takes
  the lit fraction and the highlight from up to `sphereLightSamples` shadow rays over the part (ratio estimator, with
  the honeycomb's transmission along each), ending at the shutter. A point emitter lights a hard-edged cone
  (`pointEmitterFactor`) in the point lights' lanes (`PointLightLanes`) and their many-light picks; blocks without
  spots skip it, so point lights stay bit for bit.
- Scene model: `LightType::Spot` with a target, a roll and a `SpotModel` (`SpotOutlineModel` emitter and shutter,
  length, `SpotFilter`), `compileSpot`, `spotAxisBrightness`; `"type": "spot"` in the scene files and the schema.
- UI: the explorer's spot rows (beam and field angles that set the sizes at the length, the on-axis brightness),
  picking by a box around the shutter like point lights, the overlay's outline of the beam at the target's distance;
  the Spots scene (`data/scenes/spots.json`, id `spots`).
- Precision, found by the user in the explorer: an emitter a ten-thousandth of its distance across lit up to ten times
  too bright, in rounding noise (the on-axis brightness read 10.38 instead of 1.196). Lambert's formula took the
  products of the corners relative to the point, nearly parallel vectors whose rounding outweighed the terms. The
  patch now sums its edges around its centroid in the emitter's plane, and a part less than a hundredth of its
  distance across lights by its far field (its area at its centroid, an error below 1e-4). `BoxLightFaces` had the
  same weakness and got the same fix (its faces in their own coordinates).
- Checks (2026-12-01): the spots left the Cornell box, Lighting and Showcase byte-identical, counters equal; the box
  lights' fix changes them by at most one level in 10 to 34 pixels and a few shadow rays, CPU time the same (medians of
  5 alternating runs: 25.03 to 25.02 s, 9.05 to 9.42 s, 23.53 to 23.16 s).

## Commits

- `576edde` fix(raytracing): keep box light faces precise where they are small for their distance
- `94e7fb6` feat: spot lights, an emitter behind a shutter in a black hull
