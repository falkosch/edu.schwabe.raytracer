# More light types

## Motivation

The scene model has four light types (`scenemodel::LightType`): point, sphere, box and directional. There are no
spot lights: a theatre spot (a position, an aim, a cone with a soft edge) can only be faked with a box light glowing
from one face, which spreads its light over the hemisphere instead of a cone.

The spots' shading, scene model, scene files and UI are done (phases 1 and 2 of the design below,
`DONE/illumination-light-types.md`); their glowing opening and housing, the anchor for directional lights and the
further light types stay open here.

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

### Extensions, not planned yet

- A thin lens in the shutter plane (profile spots: focal length and focus, sharp projected shutter edges, defocus as
  the soft edge); it breaks the overlap shortcut, so those spots sample. A lens needs only new optional keys in the
  scene files.
- Colour gels (a spectral filter in the shutter), gobos (a transmission texture in the shutter plane), barn doors (a
  second rectangular opening beyond the shutter), a reflective hull, shutters not parallel to the emitter.

## Further improvements

- An anchor for directional lights (agreed with the spots): a position in the scene model (UX data: not in
  `LightInfo`) that the overlay draws the light's box and direction at, and that picks it like a point light's box.
- Further candidates to weigh: disc and tube lights (area lights of other shapes), IES profiles for spots, an
  environment image as a light (importance-sampled sky instead of only the background).

## Related backlog items

- `DONE/object-picking.md`: picking lights by their glowing objects and point lights by their boxes
- `geometry-analytic-forms.md`: the housing's truncated cone is a capped cone, the opening a disc
- `illumination-non-thermal-emitters.md`: emitter spectra beyond blackbody and the CIE illuminants
