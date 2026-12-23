# More light types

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
  (fixed since: `DONE/geometry-kdtree-axis-aligned-rays.md`).
- The spots' geometry from phases 1 and 2 follows the vectorization rules added to `CLAUDE.md` with this work
  (`SpotLightPatch`'s corners, clipping, arcs, triangles and nearest edge point in `Float8` lanes, the transmission and
  the point emitter's cone in the spot's frame, the compilation, the explorer's angles and the overlay's outlines):
  the Spots scene's counters and CPU time the same, 5 pixels one level apart (rounding).

## Spot lights: extensions, not planned yet

- A thin lens in the shutter plane (profile spots: focal length and focus, sharp projected shutter edges, defocus as
  the soft edge); it breaks the overlap shortcut, so those spots sample. A lens needs only new optional keys in the
  scene files.
- Colour gels (a spectral filter in the shutter), gobos (a transmission texture in the shutter plane), barn doors (a
  second rectangular opening beyond the shutter), a reflective hull, shutters not parallel to the emitter.

## Further improvements

- Further candidates to weigh: disc and tube lights (area lights of other shapes), IES profiles for spots, an
  environment image as a light (importance-sampled sky instead of only the background).

## The design (agreed 2026-12-02)

Decided with the user: all of the above, in six phases, each committed and pushed when done; the reflective hull as a
hybrid (exact mirror images where the walls are flat, back-traced samples where they curve); gobos in either plane; the
environment image always lights as a light.

### The spot's visible part in the shutter's plane

Today's `SpotLightPatch` intersects the emitter with the shutter projected onto the emitter's plane. The extensions all
fit one generalization: the part of the *opening* (the shutter's plane, the aperture) through which the point sees the
emitter, as convex polygons there, each with the light's radiance times a factor. The shadow rays end at the polygons'
points (the shutter), the irradiance is the polygons' projected solid angle (Lambert's formula, as today), the samples
spread over their area (ratio estimator), the glossy rays' density is per area of the opening.

- No lens, parallel planes: the emitter seen from the point projects onto the shutter's plane scaled by
  h / (h + length) about the point's foot: a disc stays a disc, the exact lens of two discs and the clipped disc stay.
- Lens: a thin converging lens of focal length f fills the shutter (the shutter is its aperture). The point's image
  through it lies at 1 / d = 1 / f - 1 / h; the emitter seen through the lens is the emitter projected from that image
  instead of from the point (again a scaling, by 1 - length / f + length / h relative to the emitter; 0 where the point
  is in focus: it sees one point of the emitter through the whole lens). The emitter's outline (the gate) projects
  sharp at the focus distance D (1 / f = 1 / length + 1 / D), the shutter's size sets the defocus: in the far field
  the beam's edge runs from tan = e / length - a / D to e / length + a / D. The overlap shortcut stays: no sampling
  is needed for the soft edge. A point emitter behind a lens lights through its image (a parallel beam at f = length).
  The lens sits in an untilted shutter only.
- Barn doors: a rectangular opening (a size along the tangents) a distance in front of the shutter, the flaps from the
  shutter's bounding rectangle to it. Seen from the point, the opening projects onto the shutter's plane as a scaled,
  shifted rectangle: one more clip. Points between the flaps (closer than the opening) see the shutter unclipped,
  points beside them nothing. The housing shows the flaps.
- Tilted shutter: the shutter's plane turned about its u and v sides (degrees), its own frame (the honeycomb's cells
  along it). The emitter projects onto it from the point as a general convex polygon (projective, discs as their
  polygons), clipped against the shutter by its edges. The housing becomes the loft mesh (its sides aren't planar).
  The tilt is clamped so that the shutter stays in front of the emitter.

### Filters

- Gel: a colour as picked (its values a transmission in [0, 1]) in the shutter: the light's spectrum times its
  reflectance spectrum (as materials upsample it), the glowing opening's radiance times the colour. It takes light away
  like the hull (the on-axis brightness shows it).
- Gobo: a transmission texture (the luminance of an image in `data/gobos`, spanning the outline's bounding square,
  rotated by an angle) either in the gate (over the emitter: the lens projects it sharp, without lens it shapes the
  emitter) or in the shutter's plane (a point emitter casts it as a sharp shadow). The samples carry it, as the
  honeycomb's transmission (sharp and noise-free where the point is in focus or the emitter is a point); the glowing
  opening and the glossy rays' radiance take it where their ray meets the gate or the shutter.

### Reflective hull (hybrid)

The hull's inside a mirror of a reflectance (a colour as picked, per bounce; none is today's black hull).

- Flat walls (rectangle and rectangle, untilted, no lens): the paths through k walls are mirror images. The emitter
  mirrored across the walls of a sequence, and the walls themselves, project from the point onto the shutter's plane;
  their intersection with the shutter is the part of the opening through which the point sees the emitter after those
  bounces (exact, noise-free, the radiance times the reflectance to the k). Sequences up to `MaxHullBounces`, pruned
  where a prefix sees nothing.
- Curved walls (a disc's cone, the loft, a tilted shutter, a lens): the direct part stays exact; the reflected light
  comes from as many samples again, spread over the opening and traced back through the hull (the cone analytically,
  the loft by its planes) up to a bounce limit, only those that reach the emitter after a bounce cast a shadow ray.
- The glowing opening and the glossy rays trace back through the hull the same way (mirrors see the reflections).
- Implementation: `SpotHull` (raytracing, in `SpotLightGeometry::hull`, built by `compileSpot` where the model has a
  reflector; `hullReflectance` the colour): the walls in the spot's frame as a cone (two discs, untilted) or as the
  planes of the outlines' loft (each edge of one outline with the other's support point; discs as 64 corners), and
  8 rays at a time traced through mirror bounces to the emitter's plane (`trace`). The images live in
  `SpotLightPatch` as more polygons (each with its bounce count; `MaxHullBounces` 3, at most `MaxImages` of them), the
  shader weighs them by the reflectance's spectrum to the bounces. The sampled reflections: as many rays again,
  uniform over the opening, traced back, only those that meet the emitter after a bounce cast a shadow ray; without
  samples (Whitted) a curved reflector adds nothing. `openingFactor` reports the bounces (the glow and
  `spotPointDensity` take the reflectance to them); the density of a reflected direction is the opening's area's
  (sampled) or the polygons' (images).

### Disc and tube lights

- Disc light: a disc of a radius, placed by position and rotation (its normal the rotated +y), glowing from its front
  or both sides. Shown by a `Disc`. Tube light: a glowing cylinder (caps included) of a radius and length along the
  rotated +y, shown by a `CappedCone` of equal radii. Their brightness as box lights: a point light's light spread
  over the glowing area.
- Shading through the same polygons: the disc's polygon in its plane clipped at the horizon; the tube's silhouette (the
  convex hull of its caps' polygons seen from the point) projected onto the plane through its axis facing the point
  (a uniformly glowing convex body lights as its silhouette). Shadow rays end at the disc, at the tube's surface.

### Photometric (IES) lights

A light type of its own (the profile replaces the spot's geometry): a point at its position aimed at its target,
rolled, its intensity by the direction from an IES LM-63 file (`data/ies`, type C photometry, the symmetric variants
expanded, bilinear in the angles). Brightness: its brightest direction lights as a point light of the brightness. It
goes through the point lights' lanes (a factor per lane, as a spot's point emitter); picked by a box, the overlay
draws its aim.

### Environment light

Environment backgrounds light as a light: a distribution over the image's pixels by luminance times their solid angle
(each projection's Jacobian), shadow rays to its directions (up to `sphereLightSamples`, fewer the less the hit adds),
weighed against the diffuse and glossy rays that see the background by the power heuristic (those rays weigh it back).
Scenes without an environment stay as they are.

### Phases

1. Spot optics: the polygons in the shutter's plane, lens, barn doors, tilted shutter (raytracing, model, files,
   explorer, overlay, a scene of their own). Done: `2b88933`.
2. Gel and gobo. Done: `5ea93d4`.
3. Reflective hull. Done: `120852a` (costs per spot, CPU of the Spot Reflectors scene's spots alone: black cone 2.1 s,
   mirrored cone 3.8 s, pyramid by images 8.4 s, loft 8.8 s).
4. Disc and tube lights. Done: `8246ef9`.
5. Photometric lights. Done: `49c7976`.
6. Environment light.

### Resolution (the six phases)

- Spot optics: `SpotLightPatch` builds the visible part in the shutter's plane (the emitter seen from the point, or
  through the lens from the point's image, intersected with the shutter there, around the center of the smaller of
  the emitter's image and the shutter so that tiny parts stay precise). Contrary to the extensions' note above, a lens
  keeps the overlap shortcut: the emitter seen through it is a scaling again, so its soft edge needs no samples.
  `SpotLightGeometry` got `lensPower` (the model's `focus`: 1 / f = 1 / length + 1 / focus), barn doors (an opening a
  distance in front of the shutter, clipped as seen from the point; points between the flaps see the shutter
  unclipped) and a tilt (`shutterTilt`, the shutter's own frame, the emitter projected onto it from the point and
  clipped by its edges; `compileSpot` turns it less where the shutter would reach behind the emitter; not with a lens).
  A point emitter behind them lights one by one (`pointEmitterIncidence`, through a lens from the lens's point it
  passes: a parallel beam where the emitter lies in the focus). The glowing opening takes the ray's origin (barn doors)
  and only its plane glows; housings with a tilted top or barn doors' flaps are loft meshes (`topPlacement`, `slabs`),
  a tilted cap glows by its normal (`TopCapShader`). The explorer edits focus, barn doors and tilt (its beam and field
  angles with a lens for the far field, without regard to tilt and barn doors); the overlay draws the tilted shutter,
  the barn doors' opening and the lens's field.
- Gel and gobo: a gel (a colour) filters the light's spectrum by its reflectance spectrum (`SpectralContext`) and
  colours the opening; a gobo (an image of `data/gobos`, `Resources::getGobo`, three generated) in the gate or the
  shutter's plane, rotated, its luminance a transmission the samples carry (`goboAlong`, 8 rays at a time), sharp and
  noise-free in focus or behind a point emitter. The explorer's on-axis readout leaves the gobo out.
- Reflective hull: `SpotHull` (a cone between discs, else the planes of the outlines' loft) traces 8 rays at a time
  through mirror bounces. Rectangles behind an untilted shutter without a lens light by exact mirror images (the patch's
  `images`, searched bounce by bounce up to 3, at most 40: depth first starved the other walls); curved walls by as many
  samples again over the opening, traced up to 8 bounces (none without samples, in Whitted renders). The glow and the
  glossy rays trace the same bounces. Costs (CPU of the Spot Reflectors scene's spots alone): black cone 2.1 s, mirrored
  cone 3.8 s, pyramid by images 8.4 s (30.8 s before the images' storage stayed below the heap's 16 KB buckets), loft
  8.8 s.
- Disc and tube lights: `ShapeLightGeometry`, lit through the patch's polygons (a disc's polygon; a tube's silhouette,
  the convex hull of its caps seen from the point, on the plane through its axis; the cap facing a point beyond it),
  shadow rays ending at the tube (`tubeEntries`, beside it where they graze its outline), `shapePointDensity`; a `Disc`
  and a `CappedCone` glow. Scene types `disc` and `tube`, the Light Shapes scene.
- Photometric lights: `PhotometricProfile` reads IES LM-63 files of type C (symmetry from the horizontal angles,
  bilinear, per the peak; three generated in `data/ies`, a test's wall washer first had nadir values that differed by
  the plane and showed a V), `PhotometricLightGeometry` aims it; one by one through `pointLightIncidence`. Scene type
  `photometric`, the Photometric scene.
- Environment light: `EnvironmentSampler` (a grid of cells over azimuth and height, whatever the projection),
  `sampleEnvironmentLight`, the power heuristic against the diffuse rays (`diffuseRaysOf`, also in the irradiance
  records) and the glossy rays with the strategies' counts the most samples.
- Checks (2026-12-02): the Cornell box, Lighting and Showcase byte-identical with equal counters after every phase;
  the Spots scene 3 to 8 pixels one level apart after phases 1 and 3 (rounding), its counters equal; the Shading scene
  the same image, 8.5 to 10.6 s CPU. Tests: 872 (738 raytracing, 103 scenemodel, 31 UI), among them numeric references
  for the lens, tilt and barn doors (over the opening), the mirror images and the traced cone (back-traced in double),
  the disc's and the tube's outlines (over their surfaces) and the environment light's irradiance and weights.

### Resolution (the limitations the phases left)

- Lens in a tilted shutter: the patch takes the emitter's polygon projected from the point's image and clips it by the
  shutter's edges, or projects the shutter onto the emitter where the point lies about in focus; `compileSpot` keeps
  the tilt with a lens (`lensPower` along the axis). The image's sharp plane turns with it (Scheimpflug): the Spot
  Projections scene has the same projector with a parallel and with a tilted lens.
- Coloured gobos: `SpotGobo` (an image and whether it has colours), a transmission per channel. The peak channel weighs
  the samples, the colour apart from it goes through the context's reflectance spectra as the gel does.
- Mirrored hulls: the mirror images still hold up to 3 bounces, without the cap of 40; the bounces beyond them, and all
  of a curved hull's, are traced up to 16 (`SpotHullWays`, was 8 and none for flat walls). An étendue test checks that a
  perfect mirror lets all the light out. Whitted renders take 64 fixed points of the opening instead of nothing.
- The explorer: the beam and field angles are editable with a lens and tell the directions per side with a tilt and barn
  doors (`spotAngles`); the on-axis readout includes the gobo and the mirrored hull's bounces.
- IES files: types A and B (`PhotometryType`), type C's horizontal angles from 90 to 270, tilt data included or in a
  file of its own. The tilt factor goes by the luminaire's angle from straight down, whatever the lamp's geometry. A
  generated `data/ies/floodlight.ies` (type B, tilt data) lights the Photometric scene's floor.
- Environment light: the grid has as many columns as a full turn takes texels (256 to 2048, was 256), built in parallel.
  Images finer than that take more directions per cell, so no texel is left out.
- Checks (2026-12-02, against `6204208`): the Cornell box, Lighting, Showcase, Spots and Light Shapes identical with
  equal counters; Spot Optics at most one level apart; Shading 0.04 levels apart on average (another sample pattern),
  11.3 to 11.8 s CPU; Spot Reflectors 14 levels brighter on average (a narrow cone's light needs about 12 bounces to
  leave), 16.8 to 22.7 s CPU, its Whitted render 0.15 to 1.2 s. Tests: 893 (751 raytracing, 110 scenemodel, 32 UI).

## Related backlog items

- `DONE/object-picking.md`: picking lights by their glowing objects and point lights by their boxes
- `DONE/geometry-analytic-forms.md`: the spots' opening and housing are its disc and capped cone
- `DONE/illumination-non-thermal-emitters.md`: emitter spectra beyond blackbody and the CIE illuminants
- `illumination-environment-light.md`: a sun in an image, portals; its done parts (`DONE/`): the environment's
  rotation and brightness, HDR images, a physical sky
- `DONE/illumination-emissive-surfaces.md`: textured lights, mesh lights, lights of every form, photometric lights
  with a size; open in `illumination-emissive-surfaces.md`: points by an image's brightness, the tree for many lights

## Commits

- `576edde` fix(raytracing): keep box light faces precise where they are small for their distance
- `94e7fb6` feat: spot lights, an emitter behind a shutter in a black hull
- `daf57e8` feat(raytracing): spot lights glow from their opening; disc, capped cone and truncated pyramid forms
- `af3c000` feat: spot housings and openings in the scene, the directional lights' anchor
- `987ac0a` refactor: vectorize the spot lights' geometry by default
- `2b88933` feat: spot lenses, barn doors and tilted shutters
- `5ea93d4` feat: spot gels and gobos
- `120852a` feat: mirrored spot hulls
- `8246ef9` feat: disc and tube lights
- `49c7976` feat: photometric lights from IES profiles
- `2151c91` feat: environment backgrounds light as a light
- `45c355d` feat: lift the light types' limitations
