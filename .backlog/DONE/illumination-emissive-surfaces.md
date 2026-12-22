# Emissive surfaces: textured lights, photometric lights with a size, lights of every form, mesh lights (done parts)

Carved out of `.backlog/illumination-emissive-surfaces.md`. The textured lights, the lights of finer meshes and the
photometric lights' openings with a height stay open there.

## Lights of every form

A light type `"type": "form"` takes any form of an object but the plane (`FormModel`: the same names, parameters and
schema), a position, a rotation and a scale per axis. Colour and brightness as for the other area lights: a point
light's light spread over the glowing area. The existing types stay beside it, with their own geometry.
`LightInfo::form` (`FormLightGeometry`) holds the form and its matrix; how it lights depends on the form:

- **Convex** (sphere, disc, cylinder, cone, capsule, round cone, round box, rounded cylinder, quartic sphere): the
  outline's exact form factor through `SpotLightPatch`, as disc and tube lights. Instead of projected circles joined to
  a hull, as planned, the outline is the points that lie farthest out in 32 directions as seen from the hit
  (`ConvexEmitter::supportPoints`): one way for all forms, which also holds for points close to the surface and any
  scale.
- **Rings** (torus, capped torus, link): points of the tube's surface on the side facing the hit (`TubeEmitter`), by the
  angle the tube is seen under and the distance to its center line. The planned rays to the convex outline that count
  only where they hit the form waste most of them on a thin ring and have no outline for a point in the ring's hole.
- **Flat-sided** (box, pyramid, wedge, octahedron, prisms, the mesh box frame): each facet's exact form factor
  (`FacetEmitter`, 8 at a time, up to 576), which also does for small meshes of any shape. A finer mesh only glows (part
  4 of the open item).
- **Goursat's surface:** neither convex nor a tube. 288 facets between points of it (576 where it is open,
  `goursatFacets`) stand for it as a `FacetEmitter`, scaled to the surface's area; the shadow rays through their points
  end at the surface itself. Within 3 % of a traced reference mostly, 7 % at worst, 4000 to 9000 cycles per hit. Glowing
  only, without shadow rays, was far too noisy.
- **Areas:** integrated once per light for any scale (0.2 to 1 ms): a convex form's mean outline (Cauchy), the others'
  surface times the share of its light that doesn't meet the form again, Goursat's surface by the share of lines that
  meet it.
- **The same for all:** the highlight from the shadow rays, weighed against the glossy rays; Whitted renders from one
  ray and a representative point; the glowing object made by the compiler from the light's own form.
- **Cost:** 5000 to 10000 cycles per hit for an outline (less than the tube light's), 7000 to 20000 for a ring, about a
  third of an outline's for facets. Too much for the hits of diffuse rays in scenes with many lights, most of them
  hidden: a ray into the light's middle tells first, and hidden ones are sampled only at a quarter of the hits, four
  times as bright (`SceneShader::shapeLightWeight`, with more than 4 lights; also for disc and tube lights). 16 form
  lights: 5.5 -> 2.7 s (20 of them now 3.5 s), 16 tube lights: 9.1 -> 4.1 s, the same mean, 3 to 5 % more noise.
- **The explorer:** the type Form with the object's form rows, scale and rotation; a sphere, box, disc or tube light
  that becomes one keeps its shape.
- **Scenes:** Form Lights (`form-lights`: a cabinet with 20 of them, 3.5 s, 41 s as a full render) and Neon (`neon`: a
  sign over a wet floor, 3 s and 42 s).

Checks: the irradiance, samples and densities of every form against traced references for two placements, the highlight
against the integrated BRDF, a cylinder as the tube light, a box as the box light, a sphere's exact form factor. The
Cornell box, Lighting, Showcase and Light Shapes render as before it (byte-identical).

## Photometric lights with a size

- Read the luminous opening from the IES file: width, length, height and the units (1 feet, 2 metres). The signs tell
  the shape: positive values a rectangle (with a height a box with luminous sides), negative ones diameters of round
  shapes (disc, sphere, cylinders). Check the table in LM-63-2002's Annex D and the older versions' conventions before
  writing the parser.
- `LightModel`: the size from the file, with a scale from metres to scene units, or given in the scene, or none (a
  point, as today: the default, so that the existing scenes stay as they are).
- Each point of the opening sends the profile's distribution: the radiance towards a direction is the intensity there
  per the opening's area projected onto it. The far field is then the file's. At grazing directions the projected area
  goes to 0: limit the radiance.
- A disc or a rectangle lights through `SpotLightPatch`, a box through `BoxLightFaces`, a sphere through
  `SphereLightCap`, a cylinder as a tube does.
- The opening glows by the direction (the emitter object), so the luminaire shows in the image and in mirrors.

Tests:

- A photometric light with a size: far away as the point light, near against a numeric integral over the opening; a
  Lambertian profile on a disc as the disc light.

### Resolution

Done for flat openings: a rectangle or an ellipse across the profile's axis. The shapes with a height light as their
outline across the axis (open, part 2 of the open item).

- **The file's opening** (`PhotometricOpening`, `PhotometricOutline`, `PhotometricProfile::opening`): the width (across
  the plane C = 0), the length (along it) and the height, in metres (feet times 0.3048), read by the file's version.
  Since LM-63-2002 (its table 1 and annex D) a round shape has two negative extents, and a negative height makes one
  negative extent a lying cylinder's; before (LM-63-1995, by Ashdown's "Parsing the IESNA LM-63 photometric data
  file") one negative extent made it round, and a negative height without a width or a length was a lying cylinder.
  Three sets of signs mean other shapes by the version (1995's sphere is 2002's circle standing along the axis, its
  ellipses 2002's lying cylinders), so the file's first line decides.
- **The light** (`LightInfo::photometric` with a `LightInfo::shape`, `ShapeLightKind::Rectangle` or `Ellipse`): the
  radiance towards a direction is the emittance (the brightest direction's intensity per the area of one side) times
  `PhotometricLightGeometry::radianceFactors`: the profile's share times the tilt's factor over the cosine to the
  axis, which counts as at least 0.1 (`PhotometricProfile::MinOpeningCosine`). It lights as a disc light does
  (`SceneShader::samplePatchLight`): the outline's exact form factor times the mean of the samples' factors towards
  the hit, each with its shadow ray, as a spot's samples carry its honeycomb's transmission; the highlight from the
  same rays, weighed against the glossy rays, which take the radiance towards the hit (`shapePointDensity`); Whitted
  renders one ray from the outline's centroid with the factor of that direction. The cutoffs of dim lights take the
  most the factor gets (`PhotometricProfile::openingRadianceBound`: the table's cells at points a quarter of a degree
  apart, half a degree along both angles of types A and B, once per file; up to 2 % under the maximum between the
  points). Where the profile sends light against the axis (`lightsBehind`), the opening glows from both sides.
- **The emitter object** (a `Disc` scaled to the ellipse, a flat `Box` whose top face is the rectangle; both faces
  where it is two-sided) glows by the direction to the eye (`Raytracer::trace`), so it shows in the image and in
  mirrors as bright as it lights, and black from where the profile sends nothing. Light mode picks and outlines the
  light by it; a photometric light without an opening keeps a point light's box.
- **The scene model** (`PhotometricOpeningModel`, `PhotometricOpeningKind`): none (a point: the default, the existing
  scenes are as they were), the file's opening at a scale (the scene's units per metre), or a rectangle or an ellipse
  of a size along the opening's sides u (the plane C = 0) and v. The brightness means the same with and without a
  size: the brightest direction lights as a point light of that brightness far away, whatever the size. In scene
  files `"opening": {"shape": "profile", "scale": 100}` or `{"shape": "rectangle", "size": [1.2, 0.3]}`. The explorer
  has the rows (the kind, the units per metre with a note of what the file gives, the size), typed values kept above
  0. A file without an opening, or one that stands along the axis, stays a point.
- **Profiles and scene:** `data/ies/panel.ies` (LM-63-2002, a panel of 1.2 m by 0.3 m, wide along its length, narrow
  across) and `pendant.ies` (a disc of 0.4 m with direct and indirect light); the Luminaires scene (`luminaires`):
  both and a square of the scene's with the batwing profile over a white sphere, a box, a chrome sphere and a ball of
  rough metal.

What the size does: an opening a hundredth of the distance across lights as the point light within 0.2 % (under a
profile with a cusp at its peak slightly darker: its points see the hit off the peak), close to it softer and dimmer.

Checks: the opening's parsing by both conventions, the radiance bound against the profiles' known maxima, the
irradiance far away against the point light, near against a numeric integral over the opening, behind the opening,
a Lambertian profile's disc against the disc light, the highlight against the integrated BRDF, the glossy rays'
radiance and density, the emitter's glow by the direction; the model's comparison, files, schema, compilation
(frame, radiance, two-sided emitters, bounds, rebuilds), the explorer's rows and picking. All test DLLs pass in
`release` and `high-precision`. The Cornell box, Lighting, Showcase, Photometric, Light Shapes, Form Lights and Spots
render as before it (byte-identical, the same counters).

Measured (release, previews at 512 x 512 unless told otherwise):

- **The light is the point light's.** The Luminaires scene with its openings and as points (without the pendant's
  stem, which shadows the point under it but not the disc around it): the floor's direct light by quarters within
  0.5 %, the ceiling's over the pendant +1.2 %, in full renders with the interreflection 0.5 % and -1.1 %. From 4 to
  256 shadow rays per hit the floor's light changes by 0.1 %: the ratio of the samples' factors has no bias to speak
  of.
- **Cost.** The scene's preview 0.59 s (12.6 s CPU, 13.0 M shadow rays), as points 0.34 s (6.3 s, 3.2 M); full
  renders 4.4 s (102 s CPU) and 2.0 s (46 s). Against plain disc lights of the openings' areas in their places: 12.4 s
  CPU for the discs' 11.0 s, and 11.9 s for the discs with all their rays (`--area-light-first-rays=0`; means of
  three runs): the openings cost what area lights of their size cost, 4 % more for the profile along each sample, and
  what the previews' early stop would save them is a tenth.
- **Noise** between two seeds (the luminance's deviation per its mean, compressed as l / (1 + l)): 3.1 % in previews
  without the denoiser, 1.0 % with it; as points 2.8 % without.
- **The other scenes** (paired runs against the build before, one thread each on a core of its own, swapped per
  round, 10 to 20 rounds, the ratios of their CPU times): Cornell box 0.99, Lighting 1.00, Showcase 0.99, Light Shapes
  1.00, Spots 1.00, Photometric 0.99, Form Lights 0.99 (4 rounds, before the fix below); single rounds scatter by 5 %.
  With the opening's factor inlined into `Raytracer::trace`, which every hit runs, the Lighting scene, none of whose
  hits take it, was at 1.01 to 1.02 in three pairings of 8 rounds, and 0.8 % above the build with the factor out of
  line in 20 (the medians equal): at the edge of what the runs resolve. It is a function of its own that isn't
  inlined (`openingEmittance`).
- **The radiance bound.** A bound from each table cell's largest value over its least cosine was far above the
  maximum on coarse tables (1.875 for a true 1.414 at steps of 45 degrees), which keeps dim lights sampled that the
  cutoff would drop: the points a quarter of a degree apart find it within 2 %.


## Commits

- `1be92db` feat: analytic forms, as objects and as lights
- `8e615905` feat: photometric lights with a size: an opening (the IES file's luminous opening at a scale, or a
  rectangle or an ellipse of the scene's) whose every point sends the profile's light; it lights as a disc light does,
  glows by the direction, and lights far away as the point light of its brightness. The profiles `panel.ies` and
  `pendant.ies` and the Luminaires scene
