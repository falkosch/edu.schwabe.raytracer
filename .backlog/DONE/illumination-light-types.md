# More light types (done parts)

Carved out of `.backlog/illumination-light-types.md`. The spots' extensions (a lens, gels, gobos, barn doors) and the
further light types stay open there.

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

## Motivation (spot lights and the directional lights' anchor)

The scene model has four light types (`scenemodel::LightType`): point, sphere, box and directional. There are no
spot lights: a theatre spot (a position, an aim, a cone with a soft edge) can only be faked with a box light glowing
from one face, which spreads its light over the hemisphere instead of a cone.

Directional lights have no position, only a direction towards the light (`LightModel::direction`), so they don't show
in the image and can't be picked there: the explorer (F5) selects them (decided with object picking,
`DONE/object-picking.md`). With a start position (an anchor in the scene, e.g. where the sun's direction is drawn
from), a directional light would get a box around that anchor and pick like a point light.

## Spot lights: the design (agreed 2026-12-01)

A spot light is a luminaire, not a cone with a falloff curve: an emitter inside a closed black hull whose only opening
is the shutter. The beam, its soft edge and its cut-off follow from the geometry.

### Geometry

- Emitter: a disc (a radius; 0 is a point emitter) or a rectangle (U x V), Lambertian, emitting towards the shutter
  only (its back is the hull).
- Shutter: the opening, a disc (a radius) or a rectangle (U x V), also smaller than the emitter.
- Length: the distance between the emitter's and the shutter's planes. The planes are parallel and coaxial, the
  rectangles share one roll about the axis. At length 0 the shutter only clips the emitter, which lights its
  hemisphere.
- Hull: black inside (it absorbs all light), so the light leaves only through the shutter. No reflector.
- Filter in the shutter: passthrough (only the hull blocks) or honeycomb (anti-glare) with a cut-off angle, modelled
  over the cells on average (no visible grid), square cells along the shutter's axes: the transmission
  T = max(0, 1 - |tan(theta_u)| / tan(theta_c)) * max(0, 1 - |tan(theta_v)| / tan(theta_c)) in the shutter's frame.
- Placement: the position is the shutter's center (Light mode drags it), the aim a look-at point (it stays where it is
  when the light moves, so the spot keeps pointing at its subject), a roll about the axis for the rectangles.
- Brightness: the emitter's power stays fixed. The bare emitter (without hull) lights a white surface facing it on its
  axis at the distance 1 to white in the far field, like a point light of that brightness B: the on-axis intensity
  pi * B, the emitter's radiance pi * B / area, a point emitter's intensity pi * B * cos(theta) (the disc's limit at
  radius 0). Hull and shutter only take light away: closing the shutter dims the spot, resizing the emitter keeps its
  light.

### Soft edges

Exact, from the geometry. In the far field at theta off the axis, the share of the emitter seen through the shutter
falls from all to none between the beam angle, tan(theta_b) = (a - e) / L, and the field angle,
tan(theta_f) = (a + e) / L (e and a the emitter's and the shutter's radius or half width, L the length). A point
emitter has a hard edge; rectangle over rectangle ramps linearly per axis, disc over disc in an S-curve (the overlap of
two circles). With e > a there's no core in full light (a bell-shaped wash). The honeycomb narrows the edge and takes
the glare out of wide angles; a lens's defocus (an extension, below) would be the theatre's way to soften a sharp
shutter edge.

The explorer also edits the beam and field angles and derives the geometry at the current length:
e = L (tan(theta_f) - tan(theta_b)) / 2, a = L (tan(theta_f) + tan(theta_b)) / 2. The physical parameters are what
the model stores and the raytracer renders.

### Shading

- Parallel coaxial planes keep it exact: seen from a shading point, the shutter projects onto the emitter's plane as
  the same shape, scaled and shifted, so the emitter's visible part is a 2D intersection there (rectangle and
  rectangle a rectangle, disc and disc a lens, rectangle and disc a clipped disc). As a convex polygon (discs as
  polygons of the same area, e.g. 32 edges), clipped at the point's horizon, it gives the exact irradiance without
  shadows by Lambert's polygon form factor (its edges 8 at a time in lanes, as `BoxLightFaces`) and the area the
  shadow rays spread over, each ray weighed by its irradiance (ratio estimator, Heitz et al. 2018, as box lights).
  The shadow rays end at the shutter: inside the hull, the visibility is analytic.
- Honeycomb: the transmission varies with the direction, so the samples carry it (in the lit fraction of the ratio
  estimator); its edge is sampled and shows some noise in previews.
- Point emitter: the light passes where the line from the emitter through the shading point crosses the shutter, a
  hard-edged cone of the intensity pi * B * cos(theta) * T. It goes through the point lights' SIMD lanes
  (`PointLightLanes`, a point light's factor exactly 1, so their images and counters stay the same) and into the
  many-light picks.
- Highlights on rough surfaces by light sampling from the same rays, weighed against the glossy rays by multiple
  importance sampling (as sphere and box lights) once the opening is an emitter (`lightPointDensity`).

### Glowing opening and housing

- The shutter's opening is the light's emitter (`setLightEmitter`), its radiance depending on the direction: the
  emitter's where the ray traced back into the hull meets it, black elsewhere, times the honeycomb's transmission.
  New: today's emitters glow the same in every direction.
- The housing is optional per light ("Show housing"): a black object, seen by the camera and in mirrors, casting
  shadows of other lights, picked by its body. Its form is the convex loft from the emitter's to the shutter's
  outline, analytic as a truncated cone (disc and disc) and a truncated pyramid (rectangle and rectangle, a convex
  polyhedron of 6 planes); disc and rectangle has curved patches and becomes a generated mesh. Its front cap is the
  glowing opening. Without the housing, the opening alone: a disc (a new analytic form) or a flat box.

### Scene model and UI

- `LightType::Spot`: emitter and shutter (shape, radius or size), length, filter (passthrough, or honeycomb with its
  cut-off angle), target, roll, show housing. Scene files (`"type": "spot"`, `scene.schema.json`); explorer rows, the
  beam and field angles, and read-only the on-axis brightness at the distance 1 from the shutter. UX data (the target,
  the roll in degrees, beam and field angles) stays in the model; `LightInfo` gets the frame and the sizes.
- Picking by the glowing object (housing or opening; until the opening is an emitter, by a box around the position
  like point lights). The overlay draws the cone's outline at the beam and field angles.
- A test scene of its own for the spots (`data/scenes/spots.json`, a catalog id), not one of the three render checks'
  scenes.

### Phases

Phases 1 and 2 (shading; scene model, files and UI) are done: `DONE/illumination-light-types.md`.

1. The glowing opening (the direction-dependent emitter, multiple importance sampling), the disc form.
2. The housing forms (truncated cone, truncated pyramid, the mesh for disc and rectangle).
3. The anchor for directional lights (below).

## Further improvements: the directional lights' anchor

- An anchor for directional lights (agreed with the spots): a position in the scene model (UX data: not in
  `LightInfo`) that the overlay draws the light's box and direction at, and that picks it like a point light's box.

### Resolution (the phases of the design above: the glowing opening, the housing forms, the anchor)

- The glowing opening: every spot has an emitter object (`SceneCompiler`, after the sphere and box lights' in the
  lights' order), its opening alone (a `Disc`, a new analytic form, or a flat `Box` whose top face lies in the
  shutter's plane) or with "Show housing" (`SpotModel::housing`, `"housing": true`) the black loft from the emitter's
  outline to the shutter's: a `CappedCone` between discs, a `TruncatedPyramid` (a convex polyhedron of 6 planes)
  between rectangles, `Mesh::buildLoftMesh` (the convex hull of a 64-corner disc and the rectangle) between a disc and
  a rectangle, a point emitter's from its center. It glows from its top cap (`TopCapShader`, the emitter's radiance; a
  point emitter's shows nothing), black paint (0.04) elsewhere and on the opening's back. `Raytracer::trace` makes the
  glow depend on the direction (`SpotLightGeometry::openingFactor`: the emitter where the ray traced on into the hull
  meets it, times the honeycomb's transmission back along the ray; black on the hull and from behind), so the camera
  and mirrors see the emitter through the opening. Glossy rays that find the opening weigh it against the shadow rays
  (multiple importance sampling, `SceneShader::spotPointDensity`: the density of the point of the part of the emitter
  the shadow rays spread over, `SpotLightPatch::contains`; `sampleSpotLight` weighs its highlight against the glossy
  rays). A spot lights nothing of its own luminaire: the opening's back, in the shutter's plane, faces the emitter and
  was lit by it (found in the first render of the Spots scene: white dots where the camera saw the openings from
  behind); `sampleLighting` skips the intersection's own spot, in the lanes by its lane.
- The forms: closed-form tests as free functions, in SIMD lanes (the cone's 4 candidates in `Float4`, the
  polyhedron's planes in `Float8`), unit tests (`Disc_test`, `CappedCone_test`, `TruncatedPyramid_test`, the loft in
  `Mesh_test`), costs by the benchmarks: disc 6.9, capped cone 53 (the sphere 17.8; first 82: its normal now comes
  after the test, the side's facing from the quadratic's slope, the rare ray along a generator line on a branch of
  its own), truncated pyramid 19.7 cycles per test.
- The placement: `spotRotation` turns the forms' y axis into the spot's (Euler angles in `ObjectGeometry`'s order,
  checked against the rotation it builds, also with the axis level along x); a change of the spot's placement or
  luminaire replaces the emitter's form in place.
- The UI picks spots by their glowing objects (the pass index map) and draws their boxes from its bounds; the explorer
  has the Housing checkbox. The Spots scene shows three housings (a capped cone, a truncated pyramid, the wash's loft
  from its disc to a square shutter) and a chrome ball in the wash that mirrors its opening.
- The directional lights' anchor: `LightModel::anchor` (optional, UX only, `"anchor"` in the scene files and the
  schema), the explorer's Anchor checkbox and position (new directional lights and lights switched to directional get
  one where they are), a box of 20 pixels at the anchor that the overlay draws and the picker picks (as point lights'),
  hovered or selected the light's direction (an arrow of 80 pixels to the anchor), Light mode's right-drag moves it,
  the Metrics panel shows it.
- Checks (2026-12-02): Cornell box, Lighting and Showcase byte-identical, their counters equal, CPU time the same (24.5,
  8.9 and 23.3 s; before 25.5, 9.2 and 23.7 s).
- Found while testing: an axis-aligned ray lying in a KD-tree's split plane misses a mesh it hits without the tree
  (`.backlog/geometry-kdtree-axis-aligned-rays.md`).
- The spots' geometry from phases 1 and 2 follows the vectorization rules added to `CLAUDE.md` with this work
  (`SpotLightPatch`'s corners, clipping, arcs, triangles and nearest edge point in `Float8` lanes, the transmission and
  the point emitter's cone in the spot's frame, the compilation, the explorer's angles and the overlay's outlines):
  the Spots scene's counters and CPU time the same, 5 pixels one level apart (rounding).

## Commits

- `576edde` fix(raytracing): keep box light faces precise where they are small for their distance
- `94e7fb6` feat: spot lights, an emitter behind a shutter in a black hull
- `daf57e8` feat(raytracing): spot lights glow from their opening; disc, capped cone and truncated pyramid forms
- `af3c000` feat: spot housings and openings in the scene, the directional lights' anchor
- `987ac0a` refactor: vectorize the spot lights' geometry by default
