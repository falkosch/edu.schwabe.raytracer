# Emissive surfaces: textured lights, photometric lights with a size, lights of every form, mesh lights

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


## The common part

They need shadow rays to points of an emitting area, whose radiance depends on the point or the direction in all but
the lights of other forms:

- **Samples that carry a factor.** The spots' samples already do: the gobo's transmission by the point (`goboAlong`, a
  coloured one's colour apart from its peak channel) and the honeycomb's by the direction, times the exact form factor
  (`SceneShader::samplePatchLight`). Textured and photometric lights of simple shapes can take the same way.
- **Points by the emission** where the factor varies much (a small bright spot in a dark image, a mesh's triangles): a
  table of cells (texels or triangles) by their power, as `EnvironmentSampler` has for directions, and the plain Monte
  Carlo estimate with the point's density.
- **Multiple importance sampling** against the glossy rays (`SceneShader::lightPointDensity`), and for emitters close to
  the surface against the diffuse rays too, as the environment light does (`diffuseRaysOf`): samples by area are poor
  where a surface almost touches the light.
- **The emitter object** shows the same radiance by the point and the direction as the shadow rays take, as the spots'
  openings do (`openingView` in `Raytracer::trace`).
- **Whitted renders** (no samples): a representative point with the mean radiance.

## Textured box, disc and tube lights

- `LightModel`: an optional image of `data/textures` with its rotation, whose colours multiply the light's (a
  transmission, as the gobo's) and whose mean keeps the light's brightness (or dims it: see the open questions). Box
  lights: one image per emitting face, or over the faces as `BoxFacesShader` and the box's texture mapping have them.
- Colours go through the context's reflectance spectra, as coloured gobos do (`goboShare`).
- HDR images (`DONE/illumination-environment-light.md`, part 2) make hot spots brighter than 1.
- A honeycomb grid on a softbox (the light narrowed by the direction) would be the same kind of factor.
- Points by the texels' power in a second step, where the noise asks for it.

### Resolution

Decided with the user: a switch per light for the brightness (the image distributes the light, the default, or filters
it); one image per emitting face of a box; the honeycomb on softboxes in scope.

- **The light's surface** (`raytracer::LightSurface`, `LightInfo::surface`): an image per glowing face of a box
  (`LightInfo::faceIndex`), a disc's in its square, a tube's around its side (its caps plain), each with a scale, and a
  honeycomb's slope. Upright as seen from outside: the side faces' u to the right, v up; the top's u along +x and v
  along -z, the bottom's v along +z; a rectangle (a flat box) takes its emitting face's image. The light's rotation
  turns the image: no rotation of its own.
- **The brightness.** `LightTextureMode::Distribute` scales the image by 1 per its mean over the face (a disc's over its
  circle: `LightSurface::meanOf`), so the light keeps its brightness: a screen. `Filter` takes the image as a
  transmission, its values up to 1: a slide, which dims the light. HDR images work in both; hot spots above 1 only
  distribute.
- **The samples carry the factor**, as a spot's carry its gobo: `LightSurface::factorsAt` gives 8 points' peaks and
  colours, in `sampleBoxLight` (the ratio estimator over the faces) and `samplePatchLight` (disc, tube); a coloured
  image's colour goes through the context's reflectance spectra per its peak (`goboShare`). Black texels take no ray.
  Without samples (Whitted) the factor at the nearest point or the outline's centroid. The cutoffs take the surface's
  bound.
- **The honeycomb** (`LightModel::honeycomb`, the cut-off angle in degrees; box faces and discs, not tubes): the same
  factor by the direction against the face's normal, as the spots' (`max(0, 1 - slope |tan|)` along both sides).
- **The glowing object** shows the image and the honeycomb by the point and the direction (`Raytracer::trace`,
  `surfaceEmittance`, a function that isn't inlined, as `openingEmittance`), and `lightPointDensity` gives the glossy
  rays the radiance of the point they hit (`SceneShader::surfaceShare`): both strategies estimate the same light.
- **Previews** take all of such a light's rays (no early stop: the factors differ by the point).
- **Scene model**: `LightTextureModel` (`image`, `faces`, `mode`), `LightModel::texture` and `honeycomb`; `"texture":
  {"faces": {"-y": "name"}, "mode": "filter"}` (box), `"texture": {"image": "name"}` (disc, tube), `"honeycomb":
  degrees`; the schema, the explorer's rows (an image per glowing face, the mode, the honeycomb with its angle),
  `compileLightSurface`.
- **The Light Textures scene** (`light-textures`): a screen with a test card (`data/textures/test_card.ppm`, generated),
  a stained panel (a filter), a globe on a disc, a striped tube, two softboxes, one with a honeycomb of 20 degrees. 0.47
  s as a preview (11.8 s CPU).
- **Tests**: an even image lights as the plain light times it, a half black one as its bright half, a coloured one as
  the light through a gel of its colour (not as an RGB light of that colour: its spectrum is another metamer), a
  gradient's irradiance and highlight (the shadow rays alone, and with the glossy rays' part) against numeric integrals,
  discs and tubes alike, the mapping per face, the honeycomb, the mean, the JSON's round trip and what the schema
  rejects.
- **Not built**: points picked by the texels' brightness (the samples are spread by the form factor alone: a small
  bright part in a dark image is noisy), images on form and mesh lights, a honeycomb on tubes. Open in the item.

## Mesh lights

- Form lights take meshes of up to 576 facets, each weighed at every hit (part 3); this part is about the finer ones.
- The light's shape is a mesh of `data/meshes`, the form light's `FormKind::Mesh` (part 3), with the light's colour and
  brightness, the compiler making its glowing object, as for the other area lights: the power stays on resizing, and
  lamp spectra work (neon: `DONE/illumination-non-thermal-emitters.md`). Objects with an emissive material keep
  glowing only. The alternative, a "lights the scene" switch on such objects, needs no new light type but has no light
  colour or brightness.
- Triangles by their area (and power, with a texture), in world space, since a non-uniform scale changes the areas. A
  closed mesh glows outwards only.
- A large mesh (dragon2: 100400 faces) has most of its triangles turned away from a point: picks by power alone waste
  them. A tree over the triangles with their bounds, power and orientation picks by an estimate of what reaches the
  point (Conty Estevez and Kulla 2018, "Importance Sampling of Many Lights with Adaptive Tree Splitting"). The same tree
  could pick among many separate lights, where `manyLightSamples` weighs every light one by one now (the Procedural
  scene has 343).
- Near triangles by solid angle (Arvo 1995, "Stratified Sampling of Spherical Triangles"), far ones by area.
- The glossy ray that hits the light needs the density of its triangle: from the hit's facet.

### Resolution

Decided with the user: a tree over a mesh light's triangles; many separate lights keep `manyLightSamples` (open in the
item).

- **The tree** (`FacetTreeEmitter`, Conty Estevez and Kulla 2018, without the adaptive splitting): 8 wide over the
  facets, each node with its box, its power (the facets' area, in world space) and the cone of their normals. A form
  light whose mesh has more than 576 facets lights by it (`FormLightGeometry`'s emitter; up to 576 the exact form
  factors of `FacetEmitter` weigh every facet), and so does a CSG form whose surface takes more facets (a plate with 16
  holes, which only glowed).
- **A sample's descent**: the children's weights as the hit sees them (the power times the bounds of the two cosines per
  the squared distance, the box taken as a sphere), computed once per hit and node and kept in the view
  (`SurfaceLightView`), for the lanes a sample needs alone; picked by one variable of its own and stretched again at
  every level; in the leaf a facet by the same weights, a point evenly on it, or on a near one in its solid angle (Arvo
  1995). The density is the whole descent's, which `lightPointDensity` gives the glossy rays from the hit's facet.
- **The third variable** (`shading::sequencePoints1D`, the golden ratio's sequence): with a coordinate of a second 2D
  sequence of another seed, which is the first one shifted, the picks followed the points, and the samples lay along
  lines of the facets.
- **An estimate, not the ratio estimator**: the irradiance without shadows isn't known for 100000 facets; the mean of
  fixed points bounds it for the cutoffs.
- **Measured** (the Mesh Lights scene: a dragon of 100400 facets, a skull of 15372, a ghost of 8256): the direct light
  against a reference by diffuse rays alone per radiance 1.00 (dragon), 1.01 (skull), 0.93 (the ghost's floor: its open
  bottom glows inside in the reference only). A preview 0.73 to 0.78 s for 0.15 s glowing only, its undenoised noise
  between two seeds 13.4 % for 32.5 %; a full render 8.5 s for 2.9 s, 2.41 % for 5.83 %. Lights a quarter the size: 19.5
  % for 144 % (previews), 3.8 % for 27 % (full renders), and glowing only 9 times too dark under the default glossy
  clamp. The descent takes about 250 ns per sample (before the weights were kept per hit and the box was a sphere, three
  times that).
- **Limits**: an open mesh's back faces glow but don't light; a CSG form within 576 facets keeps the coarse facets. The
  tree doesn't split adaptively and isn't used for many separate lights.
- **Tests** (`FacetTreeEmitter_test`, `SceneShader_test`): the samples' mean is the facets' light and each sample's
  density that of its point; a fine cylinder mesh against the cylinder: irradiance, shadow, the highlight by the shadow
  rays alone and by both strategies; the 1D sequence spreads evenly and apart from the 2D one's coordinates.

## A light of several forms: a tube along a path

From the open item's part 3: "Two strokes of a neon letter are two lights. A light of several forms, or a tube along a
path, would make letters and signs from one."

### Resolution

- A light of several forms is a form light of a CSG layer, whose surface's facets light (by the tree where they are
  many).
- **A tube along a path** (`FormKind::TubePath`, `FormModel::path` and `tubeRadius`; `{"type": "tube-path", "points":
  [[x, y, z], ...], "tubeRadius": r}`): from 2 to 65 points, a capsule per segment, round at its ends and bends. It
  compiles to a `CSGLayer` of capsules and counts as a CSG form wherever those are told apart: an object's form, and as
  a form light one light of all its strokes. The explorer edits its points and radius. The Mesh Lights scene's neon
  pulse line is one of seven strokes.

## Photometric openings with a height, and the previews' early stop

From the open item's part 2: openings with a height lit as their flat outline across the axis; a profile that sends most
of its light sideways lost it to the cosine's limit; previews took all of an opening's shadow rays at every hit.

### Resolution

- **The solid** (`PhotometricSolidKind`, `PhotometricOpening::solid`): the file's rectangle with a height is a box with
  luminous sides, its ellipse a cylinder along the axis or, with a negative height, a sphere or a spheroid; one negative
  extent with a negative height a cylinder lying along the other (2002), the forms before 2002 by their own rules.
- **Its radiance by the direction** (`PhotometricSolid`, `PhotometricLightGeometry::solid`): every point of the solid
  that a direction sees sends the profile's intensity there per the area the solid shows there (the flat faces' areas
  times the cosines to them plus the root of a quadratic for the round part), so far away the light is the profile's
  whatever side faces the point. The emittance is the peak intensity per the area along the axis. One radiance per
  direction for the whole solid, not a share of the profile per face: LM-63 doesn't tell the faces apart. No limit at
  grazing directions: a solid always shows an area (a bollard's light comes from its side).
- **It lights as a convex form light** (`LightInfo::form` beside `photometric`: a round box of a hundredth's rounding, a
  capped cone, a sphere, scaled; `samplePatchLight` by its outline, the factor along each sample), its glowing object
  the same form, glowing by the direction.
- **Scene model**: `PhotometricOpeningModel::height` (a rectangle's box, an ellipse's cylinder; 0: flat),
  `PhotometricOpeningKind::Ellipsoid`, a file's solid at the scale (`compileOpeningSolid`, `OpeningSolid`); `"height"`
  in the scene file, the explorer's row.
- **The Luminaires scene** has a bollard (`data/ies/bollard.ies`, generated: a cylinder 0.16 m across and 0.5 m high,
  its light to the sides) and a globe (the pendant's profile from a sphere). Two more convex form lights: its preview
  takes 1.16 s (27 s CPU) for 0.50 s (12 s).
- **The early stop** (`EvenRadianceSpread`): where the first block's 8 points send about the same towards the hit (the
  least within a quarter of the most) and the first rays agree, a photometric opening takes no more rays there; seen
  whole, its light is the 8 points' mean radiance times the form factor. The Luminaires scene (its three flat openings):
  12.97 M shadow rays to 8.97 M, about 5 % less CPU time, the image's mean +0.19 %, the undenoised noise between two
  seeds 4.54 % for 4.50 %. (A spread of an eighth: 11.0 M rays; a sixteenth: 12.8 M.)
- **Tests**: the solids' areas, the files' shapes, small solids of every kind as the point light of their area's
  intensity (on the axis and 45 degrees off it, with and without samples), the shadow, the bound, the compiled form's
  extents, the JSON and the schema.

## Verification of these parts

- The Cornell box, Lighting, the Showcase, Light Shapes, Form Lights, Neon, Spots and Photometric render byte-identical
  to the state before, with the same counters.
- CPU times against the state before in paired runs (one thread each on a P-core of its own, swapped every round;
  medians of 6 rounds, Spots and Spot Optics of 10, Neon of 4): Cornell box 1.008, Lighting 0.990, Showcase 0.997,
  Light Shapes 1.000, Spots 1.000, Spot Optics 1.016 (0.955 to 1.062), Photometric 1.009, Neon 1.004, Form Lights
  0.998 (0.994 to 1.009).
- The Form Lights scene first took 1.013 of the CPU time (16 rounds in three runs, 1.002 to 1.029, every round above
  1), though it renders byte-identical. A sampling profile of both builds (18000 busy samples each) found it:
  `FacetEmitter::viewFrom` at 32.6 % of the samples for 30.3 %. Its loop over the blocks called the block's
  computation as a function of its own, split out for the tree's leaves (`FacetEmitter::lightOf`). As a template
  that hands the light to the loop's body it took 34.5 %; with the loop's own copy of the computation, as before,
  29.8 % for 30.5 %, and the scene 0.998. The computation is there twice now, with the measurement in a comment. Not
  the cause: the pick seed's hash for lights without a tree (skipped since, 1.014 after it), the hit's point
  converted per block (1.013).
- Tests in release and high precision: vectorization 3789, primitives 129, shading 99, raytracing 1202, scenemodel
  264, raytracerui 61.

## Textured lights: points by the texels' power, a rotation, a honeycomb on tubes, images on form lights

- Points by the texels' power: the samples are spread by the form factor alone, so a small bright spot in a dark image
  is noisy. A table of cells (texels) by their power, as `EnvironmentSampler` has for directions, and the plain Monte
  Carlo estimate with the point's density.
- Images on form and mesh lights (triangles by their power with a texture), a rotation of the image apart from the
  light's, a honeycomb on tube lights.
- Multiple importance sampling against the diffuse rays for emitters close to the surface, as the environment light does
  (`diffuseRaysOf`): samples by area are poor where a surface almost touches the light.

### Resolution

- `LightSurface::spreadByImages(light)` builds a table per light whose images have contrast: per part (a box's faces,
  a disc, a tube's side and its two caps) the image's texels pooled to at most `MaxCells` = 256 cells per side, a
  cell's weight the mean of the bilinear image at 4 points per texel (the largest channel, up to `most`, times the
  face's scale) times its area; a disc's cells beyond the circle weigh nothing; plain parts are one cell. Rows and
  columns by their cumulative sums (`intervalOf`, moved out of `EnvironmentSampler.cpp` into
  `raytracing/common/interval_of.h`). `samplePoints` gives points with their normals and densities per area,
  `densitiesAt` the density of any point of the surface.
- `sampleBoxLight` and `samplePatchLight` take half of a hit's points from the table and half as before (the stretched
  first sample variable picks the strategy), and weigh every sample by the mixture's density per solid angle: the
  diffuse light stays the exact form factor times the weighed share that arrives (the ratio estimator, its weights the
  irradiance per density), the highlight the samples' mean. `lightPointDensity` and `shapePointDensity` give the
  glossy rays that density.
- The weights from the texels' centers alone left the fringe that bilinear filtering gives a bright texel without
  weight: 9 % off at 1024 samples; hence the 4 points per texel.
- Only an image of contrast takes the table (`MinContrast` = 4: the mean of the squared values over the glowing area at
  least 4 times the squared mean; honeycombs alone never): with a table for every image the Light Textures scene took
  27 % more CPU time (11.2 to 14.3 s) and its noise between two seeds rose from 5.2 to 5.6 %, as the test card, the
  fish and the map are even enough for the form factor's points. Of `data/textures` no image reached it (the
  checker 2.0, the Earth at night 2.6), so `star_field.ppm` (generated: 14 stars, 63 of 5184 texels lit) was added
  and the scene got a star panel. `SceneShader_test`: a panel with a spot of a 256th of its area lights as its
  integral, 16 rays' deviation between seeds 0.14 of the mean for 1.00 by the form factor alone.
- A rotation of the images (`LightTextureModel::rotation`, degrees; `"rotation"` in a texture; `LightSurface::
  setRotation`): counterclockwise seen from outside about each face's middle, in the face's coordinates (a quarter
  turn fits a rectangle's image to it again), black where a turned image doesn't cover its face, a tube's and a
  form's about the axis (a shift along u). A box face's mean for the distribute mode is that of the turned image on
  the face (`meanOnFace`); the table samples the image through the rotation.
- A honeycomb on tube lights: the side's along its normal there, by the slopes along and around the axis, the caps'
  as a disc's (`LightSurface::placesOf`); model, file, schema and explorer allow it.
- Images on form lights (`"texture": {"image": ...}` on a light of type form): one image by the form's own texture
  coordinates, repeated. `FormLightGeometry::coordinatesAt` finds them by a ray from just before the point where a
  shadow ray ends (a ray test per sample); convex forms take the factor in `samplePatchLight`, tubes, facets and the
  facets' tree in `sampleSurfaceLight`, the glowing object and the glossy rays through `surfaceShare`. An OBJ mesh
  lights with its file's coordinates. Not built: the facets picked by the image's brightness (stays open).
- Multiple importance sampling against the diffuse rays: not built. The Light Textures scene's undenoised preview
  between two seeds: the floor right at the tube that lies on it 3.6 % of noise, the floor's middle 3.5 %, the wall
  5 cm behind the screen under it 3.8 %: the outline's and the form factor's points aren't poor at a touching surface
  (the wall under the star panel 10.2 %, beside it 5.7 %: the image, not the distance).

## Photometric lights with a size: the flat opening's far field, a glow, near fields, solid openings

- A flat opening's radiance limit: the cosine to the axis counts as at least 0.1
  (`PhotometricProfile::MinOpeningCosine`), so beyond 84 degrees from the axis the far field gets less than the file's.
  Of the profiles of `data/ies` the wall washer would lose 0.42 % of its light, the panel and the pendant 0.03 to 0.04
  %, the downlight and the batwing none. (An opening with a height has no such limit.)
- An opening is black from where its profile sends no light (the Luminaires scene's square with the batwing profile from
  beyond 65 degrees, its globe from the side): right for the opening alone, but a luminaire's diffuser and housing still
  show there.
- Every point of the opening sends the same distribution, the far field's. A real luminaire's near field differs (a
  lamp's image in a reflector, louvres): that takes near-field photometry, which LM-63 doesn't hold.
- A solid opening lights by its outline as the convex form lights do, 5000 to 10000 cycles per hit: a box through
  `BoxLightFaces`, a sphere through `SphereLightCap` and a cylinder as a tube would be cheaper.

### Resolution

- The radiance keeps its limit; what it leaves out of the profile's intensity (`PhotometricLightGeometry::
  restFactor`: the share times 1 - |cosine| / 0.1 within that cosine) comes from the opening's middle as a point
  light's (`sampleLighting`, through `addPointLight`, with the light's weight at the hits of diffuse rays): the far
  field is the file's at every angle. Only for profiles that send light within the limit
  (`PhotometricProfile::lightsEdgeOn`, set with the radiance bound, once per file) and hits that close to the
  opening's plane (`PhotometricLightGeometry::mayHaveRest`, a squared cosine), in a function that isn't inlined
  (`addOpeningRest`), which tests the visibility cutoff by the whole peak before the profile's lookup: checked at
  every hit down to that lookup, the Luminaires scene, whose ceiling lies in its openings' planes, took 2 to 3 %
  more CPU time; now 1 % (its panel, pendant and wall washer send a little there; the image is the same).
  `SceneShader_test`: a small opening 87 and 89.5 degrees off its axis lights as its point light.
- A `glow` (`PhotometricOpeningModel::glow`, `"glow"` in an opening, the explorer's Opening glow;
  `PhotometricLightGeometry::glow`, `shownFactor`): the least share of its brightest direction's radiance that the
  opening shows, where the profile sends less. What the camera and reflections see (`Raytracer::trace`'s
  `openingEmittance`); the shadow rays' light stays the profile's. 0 by default: the scenes as before.
- Near-field photometry: not built, and not open here: LM-63 holds one distribution per luminaire. It would take
  another file format and measurement (a ray file), a topic of its own if such data comes up.
- Solid openings by their own outlines: not built. The outline's search (`SpotLightPatch::formOutline`, up to 12
  steps for 32 directions) cut to one step makes the Luminaires scene's preview 27.7 s CPU for 29.4 s: at most 6 % for
  three more code paths; the rest is the shadow rays (27.9 million).

## Mesh lights: open meshes, coarse CSG facets

- An open mesh's back faces glow but don't light. A CSG form whose surface fits 576 facets keeps the coarse ones (3 to
  48 steps around a turn).

### Resolution

- `FacetEmitter::of` takes an open mesh's facets twice, once turned around (`Mesh::isClosed`; twice the facets count
  against `MaxFacets`, beyond it the tree): it lights from both sides, and its area, which the radiance is spread
  over, counts both. `FacetTreeEmitter_test`: a plane mesh lights a point on either side alike.
- The coarse facets stay: they are kept only where their area is within a tenth of that of 96 steps, their rays end
  at the surface itself and their light is scaled to its area (the Forms scene's CSG forms within 2 % of a traced
  reference), and they light by their exact form factors; the tree in their place would be an estimate with more
  noise.

## Lights of every form: caustics

- Caustics of small bright lights (neon in chrome or glass) are specks, as for all lights: only diffuse rays find them.

### Resolution

Not a point of the lights: moved to `.backlog/rendering-emitters-behind-glass.md`, the item of the light that bent or
reflected rays find.

## Verification of the parts above (textured lights' points to caustics)

- The Cornell box, Lighting, the Showcase and Luminaires render byte-identical to the state before, with the same
  counters; the Light Textures scene was byte-identical before its scene file got the turned globe, the tube's
  honeycomb, the star panel and the night globe. MSVC's and clang-cl's renders of the check scenes and Light
  Textures are byte-identical.
- CPU times against the state before in paired runs (one thread each on a P-core of its own, swapped every round;
  medians of 8 rounds, Spots of 20, Luminaires of 12): Cornell box 1.012 (0.967 to 1.034; 1.002 in an earlier run),
  Lighting 1.000, Showcase 0.998, Light Shapes 0.997, Form Lights 1.005, Mesh Lights 1.002, Photometric 0.993,
  Outdoors 1.000, Spots 1.000, Light Textures with its scene file of before 1.005, Luminaires 1.011.
- Luminaires first took 1.028. Found by builds with parts compiled out (with the table's checks and the rest light
  off: 0.999): the rest light's check, see above, and the table's part of `samplePatchLight`, `lightPointDensity`
  and `shapePointDensity`, which is now in functions that aren't inlined (`tablePatchPoints`, `tableDensity`,
  `tableDirectionDensity`). What is left, 1 %, is the rest light's check at the hits near the openings' planes.
- Tests in release, high precision and clang: shading 99, raytracing 1212, scenemodel 264, raytracerui 61
  (vectorization 3789 and primitives 129 in release).

## Facets by an image's brightness, a tree for many lights, the tree's splitting

The last three open points, as they stood:

### Textured lights

- A form or mesh light's facets are picked by their form factors, not by the image's brightness on them (triangles by
  their power with a texture): an image that is dark but for small bright parts is noisy on them, as it was on box,
  disc and tube lights before their table (`LightSurface::spreadByImages`). It takes the image's mean per facet (the
  facets' texture coordinates, or `FormLightGeometry::coordinatesAt` at points of them) as a factor of the facets'
  light in `FacetEmitter::viewFrom` and of the tree's powers.

### Mesh lights

- The tree could pick among many separate lights, where `manyLightSamples` weighs every light one by one now (the
  Procedural scene has 343). Measured there (a preview, 99 s CPU): the pass that weighs the lights for the picks, run
  three times in place of once, takes 119 s, so it is 10 % of the render; the shadow rays of the 16 picks and of the
  primary hits, which take every light, are the rest. A tree would save part of that 10 % for an estimate in place of
  the exact unshadowed light the picks go by now: not built for 343 lights; it pays from thousands on.
- The facets' tree doesn't split adaptively (Conty Estevez and Kulla 2018): a hit's samples spread over the root's
  children by one stratified variable, which gives near nodes their share of the samples already; not measured.

### Resolution

- **Facets by the image's brightness** (`weighFacetsByImage`, `weigh_facets_by_image.h`, called by the scene model
  once per light after `spreadByImages`): the image's mean per facet (64 points of a facet emitter's facets; 8 of a
  tree's, 64 where those differ by more than 5 % of their mean), and where the facets' means have the contrast of
  `LightSurface::MinContrast` = 4, a weight per facet of 1/2 (1 + its mean per all facets' mean): half of the picks
  by the image, half as before, so no lit facet goes without samples. `FacetEmitter::weigh`: the picks go by the
  weighted form factors, the ratio estimator's lit share is taken over the samples' weights and scaled by the
  weighted form factors' sum (`View::weightedSolidAngle`; the plain sum stays for the cutoffs and the path without
  samples). `FacetTreeEmitter::weigh`: the leaves' facet weights and the nodes' areas (plain, along and against the
  axes) times the weights; its estimate needs nothing else, its bound for the cutoffs is doubled. The same light
  (16384 shadow rays, 16 places: the means 0.1775 and 0.1778 for a facet emitter, 0.1781 and 0.1778 for a tree).
  A cylinder mesh whose image is black but for two stripes of an eighth of its turn, 16 shadow rays
  (`SceneShader_test`, `aMeshLightWithBrightStripesPicksItsFacetsByTheImage`): the squared error 0.42 of the form
  factors' with 400 facets, 0.04 with the tree of 800. The weights are per facet: stripes a 64th of the turn wide,
  much thinner than the facets, gained little (the error 0.82 for 0.91) and with 8 points per facet the tree's
  means were off enough to lose (1.13 for 0.61), hence the 64 points where a facet's first 8 differ. No catalog
  scene has such a light: Light Textures' form lights' images are below the contrast and render byte-identical.
- **A tree over many point lights** (`PointLightTree`, in the `SpectralContext`; `SceneShader::sampleLighting`):
  from 256 point lights on (the lanes' plain ones without a spot's cone), 8 wide, each child its lights' box as a
  sphere and their power, a leaf's children the lights themselves. A pick descends by the power times the best
  cosine to the hit's normal per the squared distance (a light's own unshadowed diffuse light), by the picks'
  stratified variable stretched at every level; a light takes its picks per their expected number, and the lights
  the tree doesn't hold are all taken (the loop over the lights runs over those alone). Unbiased
  (`pointLightPicksAmongManyLightsGoThroughTheirTree`, `PointLightTree_test`), no longer exact without shadows.
  Measured with scenes of n^3 point lights in the Lighting scene's room (generated, not in the repository),
  previews, CPU time against the pass over all lights: 64 lights 1.045 and 125 lights 1.02 (paired, 6 rounds: so
  the tree starts at 256), 343 lights 0.85, the Procedural scene 0.87; 2744 lights 80 s for 117 s and 10648 lights
  324 s for 519 s (single runs). The noise between two seeds stays (2744 lights 0.90 % both, Procedural 14.2 % for
  14.0 %, undenoised); the images within 0.3 %. The estimate of 10 % above was too low: the pass was 13 % of
  Procedural and a third of the larger scenes. What remains is the primary hits, which take every light: picks
  there too would be the next step for such scenes, at the price of noise in the image itself (not built).
- **The facet tree's splitting**: built as a cut (`FacetTreeEmitter::View::cutWeights`): the samples start from
  the root's children, and in place of up to `MaxSplits` = 7 of them that are near for their size (the radius at
  least half the distance, the ones that may bring the most first) from their children. The paper gives a split
  node's children samples of their own; with a hit's fixed number of shadow rays the stratified variable spreads
  them over the cut. Near a cylinder's mesh the deviation of a sample per the mean falls from 0.44 to 0.36 and
  from 1.01 to 0.95 (3 splits: 0.35 and 1.25, worse at the second view, so 7); from a distance nothing splits. The
  Mesh Lights scene's noise between two seeds stays (7.25 % to 7.23 %, undenoised), its image within 0.5 %, its
  CPU time 1.000 (paired, 8 rounds). A small gain where a hit lies close to a fine mesh light, none in the catalog
  scenes: the stratified variable did most of it already, as the open point supposed.
- Verification: `cornell-box`, `lighting`, `showcase`, Form Lights, Light Textures, Neon, Forms and Luminaires
  byte-identical with the same counters. Paired CPU times against the state before (8 rounds; Cornell box and
  Lighting 24): Cornell box 0.994, Lighting 1.011 (runs of 1.5 s, their ratios from 0.94 to 1.08), Showcase 0.995,
  Mesh Lights 1.000, Form Lights 1.003, Light Textures 1.002. Tests in release, high precision and clang: shading
  99, raytracing 1217, scenemodel 264, raytracerui 61.

## Commits

- `1be92db` feat: analytic forms, as objects and as lights
- `8e615905` feat: photometric lights with a size: an opening (the IES file's luminous opening at a scale, or a
  rectangle or an ellipse of the scene's) whose every point sends the profile's light; it lights as a disc light does,
  glows by the direction, and lights far away as the point light of its brightness. The profiles `panel.ies` and
  `pendant.ies` and the Luminaires scene
- `fd76e2e0` feat: images and honeycombs on box, disc and tube lights, fine meshes as lights by a light tree, a tube
  along a path, photometric openings with a height
- `def10980` fix: the facet lights' view computes its blocks' light in its own loop again (the Form Lights scene's 1.3 %
  more CPU time)
- `b0476ad4` feat: textured lights sampled by their images' brightness, an image rotation, a honeycomb on tube
  lights, images on form lights; a flat photometric opening's light beyond its radiance limit, an opening's glow;
  open meshes light from both sides
