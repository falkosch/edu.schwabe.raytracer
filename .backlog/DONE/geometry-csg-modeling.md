# CSG and other modeling operations

## Scope

### 1. Spans along the ray

- CSG by ray classification (Roth 1982): each operand returns the parts of the ray inside its solid as spans (entry
  and exit with their intersection data); union, intersection and difference merge the span lists; the result's
  first boundary in (0, `maxDistance`] is the hit.
- A query on forms next to `findNearestIntersection`, e.g. `findSpans(rayCast, spansOut)`. Convex forms give at most
  one span (sphere, box, cylinder, cone, capsule); a plane gives a half-space (a span to infinity on one side); a
  torus up to two; a mesh any number.
- Rays that start inside an operand (secondary rays from a surface, refracted rays inside glass): the span begins
  before the origin. The operand's test classifies the origin (a sphere's t0 < 0 < t1), not a parity count.
- Fixed-capacity span buffers on the stack and a bounded tree depth: no allocation per ray, no standard library in
  the hot path, exceptions are disabled.
- Bounding volumes per node for the scene's KD-tree and for skipping operands: union of the children's boxes for a
  union, their intersection for an intersection, the left box for a difference.

### 2. The CSG node

- A `Form` with an operation and two operands, each operand a form with its own transform. Transforms live in
  `ObjectGeometry` today, which `SceneObject` inherits through `ObjectShader` along with the shading: operands need
  placement without a shader, so the transform part has to stand alone.
- Normals: a difference flips the subtracted operand's normals (its inside becomes the result's outside). Texture
  coordinates come from the operand that is hit.
- Culling applies to the combined surface after the flip, so refracted rays inside a transmissive CSG object see its
  back faces only, and Beer-Lambert absorption measures the distance inside the combined solid.
- Self-occlusion: `transformRayCastToObjectSpace` moves a secondary ray's origin off its object's surface once per
  object, using `originIntersection->msVertex` in the object's model space; operands with their own transforms need
  it in their space, and the origin surface is one operand's.
- `getIndividualIntersectionCosts()`: the operands' costs plus the merge, for the SAH; measure a node in
  `intersection_benchmarks.cpp`.

### 3. The other operations

- Union: two scene objects already form a union. As a CSG node it matters inside an intersection or difference, and
  for transmissive objects whose inner surfaces must vanish.

### 4. Order and checks

- Unit tests: span merging per operation on hand-written spans (empty, touching, nested, origin inside), and per form
  that the first span's entry equals `findNearestIntersection`.
- Forms scene: a glass lens (sphere intersection sphere), a death star (sphere minus sphere), a box minus a cylinder,
  a sphere cut by a plane, each with its normal-coloured twin. The three default renders stay byte-identical as long
  as no other scene uses CSG.

### Resolution

- Spans: `Form::findSpans(rayCast, spansOut)` lists the spans of the ray's line inside a solid (`Form::isSolid`) in
  a `SpanList` (16 `Span`s of two `SpanBound`s on the stack: distance, surface, the operands' path bits, flipped;
  `knownUntil` where a full list stopped, past which the node asks again). The sphere, the box and the plane (the
  half-space behind it) come first; all analytic forms but the disc have them: the convex ones by `addConvexSpan`
  (from the spans their nearest tests already computed, split out of them), the torus, the capped torus, the link and
  Goursat's surface by `addTubeSpans` (their crossings in `Float8` lanes, sorted, a repeated crossing taken once). The
  origin is classified by the form's own test: a span that began before the ray starts at negative infinity, the
  ray's own crossing left out by self-occlusion. primitives' `crossings(ray, sphere)` and `crossings(ray, box)` give
  the sphere's and the box's.
- The node: `CSGNode` (`geometry/forms/csg/`) of a `CSGOperation` and two `CSGOperand`s (a solid, owned or
  borrowed, and a `TransformInfo`; `transformMatrix` stands alone in `geometry/transform_matrix.h`, `ObjectGeometry`
  calls it). `mergeSpans` merges the operands' lists by the operation, a subtracted operand's bounds flipped; the hit
  is the first bound the culling sees, so a ray inside a transmissive CSG object sees its back faces only. The hit
  record is the leaf form's (`node`, texture coordinates) with its normals brought into the node's space. An operand
  outside the ray's reach by its bounds is skipped; bounds per operation as above. Self-occlusion works by the leaf
  form (`originIds.y` is `FacetIntersection::node`), so no origin moves.
- Costs: `getIndividualIntersectionCosts()` is the operands' plus `CSGNode::MergeCosts`, measured with
  `intersection_benchmarks.cpp`'s death star (219 cycles per ray with its hit record, a sphere 90: the merge about 40; a
  placed operand adds at most 10). Splitting the span tests out of the forms' nearest tests left them as fast: the
  flat-sided forms call theirs with the rest of the test as a lambda, as a returned set of lanes made the truncated
  pyramid twice as slow.
- Scene model: `FormKind::CSG` with an operation and two `FormOperandModel`s (a solid form and its placement, nested up
  to `CSGNode::MaxDepth` = 16), in scene files (`{"type": "csg", "operation": ..., "operands": [...]}`, the schema),
  `compileForm`, the explorer (operation, the operands' forms and placements); not as form lights. The bottom anchor
  takes a CSG form's bounds, which may lie off its origin (`bottomLift`).
- Tests: `SpanList_test`, `merge_spans_test` (empty, overlapping, nested, separate, touching, origin inside, known as
  far as both), `CSGNode_test` (lens, death star, box minus cylinder, sphere cut by a plane, box minus torus, nested
  nodes, a placed node as an operand, each against its signed distance; normals, culling, a hollow sphere seen through,
  bounds, a list that overflows), and `form_ray_checks` compares every solid's first seen span bound with its nearest
  hit. The scene model and the explorer have theirs.
- Forms scene: under the bench a glass lens, a death star, a box with a hole and a cut sphere with their normal-coloured
  twins. Cornell box, Lighting and Showcase render byte-identical to HEAD with the same counters.

## Meshes as operands

### 1. Spans along the ray

- Meshes as operands need closed, consistently oriented meshes (entries on front faces, exits on back faces) and all
  hits along the ray, not only the nearest: the mesh traversal collects them through the KD-tree, sorted by t.

### Resolution

- `Mesh::isClosed()` (`isClosedSurface`, `facets.cpp`): each directed edge between two vertex positions has its
  reverse as often, so that facets with points of their own join too. Closed meshes are solids (`isSolid`).
  Of `data/meshes`, 38 of 49 are closed (bunny_low, dragon2, teapot, ...; not auto_high, bunny_high, chair, cowboyhat,
  dragon1, the jack-o'-lantern's two, pistol, spaceshuttle, tank, temple).
- `Mesh::findSpans`: all crossings of the line within the mesh's box, through every leaf along it (the wide nodes,
  as the any-hit traversal), the facet blocks without reach or culling, up to `Mesh::MaxCrossings` = 64 nearest first
  (beyond them `knownUntil`, a CSG node looks again). An entry where the facet faces the ray. The facet block test's
  barycentric coordinates are off by their rounding, eps times the lengths of the origin and the way to the point
  times the plane's norm: lanes inside by more count, those within it decide by the watertight test (Woop et al.
  2013), so that a ray through an edge crosses once. A fixed slack in the coordinates had let dragon2's rays from 8
  times its size pass between facets (7 of 70000 started inside), and collapsing same-way crossings close together
  had merged its double entries where it passes through itself. Crossings at one distance count by their net way (a
  graze none). The ray starts inside by the winding number (exits ahead minus entries, unclamped: a fold that turns
  the surface inside out is no inside, self-intersections count as one solid).
- `spanIntersection` gives the facet's hit record at a bound. A ray that starts on a facet leaves it and the
  crossings at its start out.
- Borrowed operands: CSG nodes and layers borrow meshes from the resources (`CSGOperand` and `CSGLayerOperand` take a
  `const Form*`), shared by objects and operands. A hit on a borrowed operand names the CSG form as its node (the next
  ray's origin id), and a ray that starts on the CSG form hands each borrowed operand `originIds.y` = its form, which
  the mesh takes as a start somewhere on it (its crossing nearest to the start within 1e-4 of the box's extent).
- Scene model: mesh operands in CSG nodes and layers (`compileForm` with a `MeshLookup`, the fit scaling by
  `fittedScale`; a mesh that isn't closed doesn't compile), the reader and the schema take them, the explorer offers
  them (the bunny, 2 across, to start with). Forms scene: a bunny with a tunnel (bunny_low without a cylinder) and its
  normal-coloured twin.
- Costs (`mesh_benchmarks.cpp`, spans of the closed meshes): teapot 385 / 618 core cycles per ray (coherent /
  incoherent; nearest 173 / 462), dragon2 584 / 648 (nearest 242 / 455). The spans' first bound differs from the
  nearest hit for 1 of 262144 teapot rays and 46 of dragon2's: grazes, its folds, cracks of the nearest test.
- Tests: `Mesh_test` (closedness, the cube's spans against the box's, an edge counted once, rays from a facet, rays
  through edges from 10^4 times the cube's size, a mesh through itself, a cube turned inside out, more crossings than
  fit), `CSGNode_test` (a box without a cube mesh against its signed distance, borrowed cubes), `CSGLayer_test`
  (a plate without mesh cutouts against boxes), the scene model's and the explorer's. Cornell box, Lighting and
  Showcase render byte-identical to HEAD with the same counters; the high-precision build passes.

## The node's cost estimate

### 2. The CSG node

- `CSGNode::getIndividualIntersectionCosts()` sums all its operands' costs, as if every ray tested them all; the nodes
  skip the operands whose bounds the ray misses. A balanced tree of 10^4 unions of spheres estimates 576000 cycles
  where its rays take 2500 to 4000 (`csg_benchmarks.cpp`, `DONE/geometry-csg-many-operands.md`), so that the scene's
  SAH keeps it from sharing a leaf with anything. Weigh each operand by the share of the node's rays that reach its
  bounds (their surface areas, as a tree's SAH cost does).

### Resolution

`CSGNode::getIndividualIntersectionCosts()` weighs each operand's costs by the surface area of its bounds within the
node's per the node's (1 where either is infinite, 0 for a subtracted operand beyond the node's bounds), plus
`MergeCosts`. `csg_benchmarks.cpp`: balanced trees of CSG nodes now estimate 200 to 11000 cycles where their rays take
770 to 48000 (spheres on a plate: 10001 operands 1321 estimated, 5242 taken; a box minus 10649 overlapping spheres
10885, 47516). Test: `CSGNode_test::weighsItsOperandsCostsByTheRaysThatReachThem`.

## The lathe and the other operations

### 2. The other operations

- Exact by other means:
    - an onion shell of a sphere is a sphere minus a smaller one (CSG);
    - a rounded box and an elongated sphere (capsule) are forms (`DONE/geometry-analytic-forms.md`);
    - revolution of a polyline profile (a lathe) is a stack of capped cones, cylinders and disks; extrusion of a
      polygon is a prism (a mesh). A lathe form for vases and glasses fits once capped cones exist.
    - limited repetition and symmetry are instances: several scene objects share one form (meshes are shared already,
      `SceneObject::setForm(const Form *borrowed)`).
- Distance-function only: smooth union, subtraction and intersection, rounding of arbitrary shapes, displacement,
  twist, bend, infinite repetition, change of metric. They have no closed-form ray intersection in general. Option:
  a ray-marched form (sphere tracing a distance function inside its bounding box, normals by central differences),
  slow and needing an epsilon where the analytic forms are exact. A decision of its own, after the Boolean operations.

### 3. Order and checks

- Order: Boolean operations on sphere, box and plane (half-space); then the forms of
  `DONE/geometry-analytic-forms.md` as operands; then meshes; then the lathe.

### Resolution

- `Lathe` (`geometry/forms/Lathe.h`): a polyline profile of up to 64 points (radius, height) turned around the y axis,
  closed level to the axis where its ends aren't on it, even-odd where it crosses itself, each segment a cone's side,
  a cylinder's or a ring, exact as the capped cone. Not a stack of capped cones (a CSG union would count each joint's
  disc twice and show the inner walls of a vase only by differences): the solid is cut into bands at the points'
  heights and where the profile crosses itself, each band into pieces between two segments (the inner one may be the
  axis); a ray's line is inside a piece between the band's planes, inside the outer cone and outside the inner one, 8
  pieces at a time in `Float8` lanes. The spans merge, touching ones too within 32 eps: neighbouring bands share
  their planes' and segments' crossings, so that rays through a point's ring don't slip between them. Its spans give
  its nearest hit (a ray from its own surface starts at its nearest bound within 1e-4 of its extent). Normals smoothed
  across points where the profile turns by less than its smoothing angle (along the axis where it meets the axis), v
  along the profile by its length. Costs (`intersection_benchmarks.cpp`, with the hit record): 150 to 185 cycles for
  one block of pieces, 255 to 295 for four, a sphere 85 to 88; `getIndividualIntersectionCosts` 60 + 37 per block.
- A form light too: `latheFacets` turns each segment in 3 to 24 steps (as many as fit 576 facets) for the
  `FacetEmitter`, its light scaled by the area of 96 steps per theirs, the rays ending at the surface.
- Scene model: `FormKind::Lathe` with `profile` and `smoothing` (degrees), a vase by default; scene files
  (`{"type": "lathe", "profile": [[r, y], ...], "smoothing": ...}`, the schema), the explorer (the profile's points
  dragged, added halfway along the last segment and removed, the smoothing), `bottomLift` by its bounds. The Forms scene
  has a vase and its normal-coloured twin in front on the floor.
- Tests: `Lathe_test` (a hollow vase, a barrel closed by caps and a profile that crosses itself against their signed
  distances; bounds, rays through the mouth and the walls, texture coordinates, smoothed normals, rays from its
  surface, profiles without area), `FormLightGeometry_test` (a vase and a barrel lit by their surfaces, a lathe
  cylinder's area), the scene model's and the explorer's. Cornell box, Lighting and Showcase render byte-identical to
  HEAD with the same counters.
- Decision: no ray-marched form. Every form and CSG is exact today: hits without an epsilon, spans for CSG,
  self-occlusion by the forms' ids. A marched form would need an epsilon for its hits and its own surface, spans by
  marching on through the inside, normals by differences and an emitter of its own, at tens to hundreds of distance
  evaluations per ray near its silhouettes. What it would add is covered otherwise: smooth blends, displacement and
  rounding of any shape by meshes (modeled in Blender, as Halloween's), twist and bend by `Mesh::deform`, onion shells
  and repetition by CSG nodes and layers, revolution by the lathe. Worth revisiting only for a scene that needs smooth
  blends of analytic forms that a mesh can't stand in for.

## Per-operand materials

### 1. The CSG node

- One material per CSG object to start with. Per-operand materials (the death star's cut face in the subtracted
  sphere's material) later: `FacetIntersection::node` already names the hit form.

### Resolution

- The hit's form doesn't tell its operand (a borrowed mesh's hit names the CSG form, a layer's copies each have a form
  of their own), so the operand names its material: `CSGOperand` and `CSGLayerOperand` have a material index
  (`setMaterial`, from 1; 0 names none), `spanIntersection` gives the hit record the innermost operand's that names one
  (`FacetIntersection::material`), and `SceneObject` sets 0 before its form looks, so a record reused for another
  object keeps nothing. No bytes more per layer operand or hit record (both in their padding).
- `ObjectShader` keeps its seven channels as an `ObjectShader::Material` and the materials its operands name
  (`setOperandMaterials`); every channel samples the hit's material (the object's own for 0 and beyond the list), so the
  shading, the shadows through transmissive operands and the denoiser's albedo follow without a change at their call
  sites. The texture transform stays the object's.
- Scene model: `FormOperandModel::material` (optional; without one, the operand has the material around it: the outer
  operand's or the object's). `compileForm` numbers the materials in the order of `operandMaterials` (an operand before
  its form's operands, a node's first before its second, a layer's positives before its cutouts, its copies alike);
  `SceneCompiler` compiles them with the object's (`setMaterial`) and changes them in place: `sameShape` leaves what
  the materials are out of the structure check, but not which operands have one, which changes the numbers and
  rebuilds. Scene files: `"material"` in an operand, as an object's; the schema; the explorer: *Own material* per
  operand, starting from the material around it, with the material's rows.
- The Forms scene's death star has its crater in red plastic.
- Tests: `CSGNode_test` and `CSGLayer_test` (the hit's material by its operand, the innermost one, none),
  `SceneObject_test` (the channels by the hit's material, a record reused for another object),
  `form_compilation_test` (the numbering, a layer's copies), `FormModel_test` (`sameShape`), `SceneCompiler_test`
  (compiled, changed in place, rebuilt without), the readers', the writers' and the schema's round trips, the
  explorer's. Cornell box, Lighting and Showcase render byte-identical to HEAD with the same counters, in the same
  time.

## CSG form lights

### 2. CSG form lights

- A CSG form as a form light's shape. Today the reader and the explorer leave it out (as the plane), and
  `FormLightGeometry` has no emitter for it; a CSG object with an emittance glows where it is seen and lights others
  only through their diffuse rays and reflections.
- None of the emitters fits as it is: `ConvexEmitter` searches the outline of its own forms (the hull of balls around
  circles and a box's corners), which a lens or a cut sphere isn't, though convex; `TubeEmitter` is for tubes.
- Goursat's way fits: a `FacetEmitter` of facets that stand for the surface (up to `MaxFacets` = 576), their exact
  form factors picking the shadow rays, the rays going through them to the surface itself
  (`SurfaceLightView::onSurface`), the light scaled by the surface's area per theirs (`areaScale`). Goursat's surface
  is mostly within 3 % of the exact light, 7 % at worst, at 4000 to 9000 cycles per hit.
- The missing part is facets of the CSG surface:
    - Tessellate each operand's own surface and clip it to the combination: keep the facets on the combined surface
      by an inside test against the other operand (from its spans, `Form::findSpans`), split the ones that cross its
      boundary, turn a subtracted operand's around. Keeps the creases (the lens's rim, the death star's cut). Needs
      facets per form: the box, the truncated pyramid and the slab solids have exact faces, Goursat's surface its
      grid; the sphere, the cones, the round forms and the tori have none yet, the bulk of the work.
    - Or marching cubes on the inside test: generic and much less code, but at 576 facets it rounds the creases off,
      so that the facets lie farthest from the surface where CSG shapes are most distinctive.
    - Preferred: the operands' tessellations. Facets per form would also serve elsewhere (exporting a scene's forms as
      meshes).
- What carries over: a non-convex combination (the death star's cavity, the box's hole) shines at itself, and the
  shadow rays handle that as for the rings; the brightness spread over the glowing area (the facets' area times
  `areaScale`), the glossy rays weighed against the shadow rays (`shapePointDensity`) and the cheaper sampling with
  many lights (`shapeLightWeight`) work per facet as they are.
- Checks: per CSG form of the Forms scene, the light against a reference (many shadow rays to the true surface, or the
  emittance through diffuse rays), as for Goursat's surface; its cost per hit; a CSG form light in the Form Lights
  scene.

### 3. Found while doing the Boolean operations

- CSG forms aren't form lights (`FormLightGeometry` has no emitter for them; the reader and the explorer leave them
  out, as the plane): section 2.
- The Forms scene's ambient light (0.049, Ward's fixed point, `sources/raytracerui/CLAUDE.md`) was measured before its
  CSG objects, its bunny with a tunnel and its vases.
- Lathes are form lights (`FacetEmitter`), but the Form Lights scene, "a light of every form but the plane", has no
  niche with one.

### Resolution

- Facets per form: `formFacets(form, detail)` (`geometry/forms/form_facets.h`) gives the facets that stand for any
  finite solid, counterclockwise seen from outside, `detail` steps around a full turn: profiles turned around the axis
  (sphere, cylinder and cone, round cone, rounded cylinder, torus), tubes along their center lines (capped torus with
  its round ends, link), a cube's grid moved onto the surface (round box, quartic sphere), the flat-sided forms' own
  faces (which `FacetEmitter` had for itself), a mesh's facets, Goursat's and the lathe's own. Rims and flat faces keep
  their place.
- The CSG surface: `csgFacets` (`geometry/forms/csg/csg_facets.h`) keeps the parts of each operand's facets on the
  node's or the layer's surface, by an inside test of points against the other operands (the spans of a line through the
  point; a layer's operands by their boxes first, up to 64 of them), a subtracted operand's turned around, a plane's a
  square across the node. A facet near another operand is tried at its corners and on a grid of points, two steps apart
  and not farther than 0.4 of that operand's smallest extent (a hole between the points was missed otherwise). Where
  they differ, bisection narrows where its edges cross the other surface, and the facet is cut along the line between
  the crossings if the surface's crossing is straight there (probed along the line, within 0.05 steps), else halved at
  its longest edge and tried again. Flat cuts take few facets (a cylinder's long side facets through a box: 272 facets
  at 24 steps; dividing every facet in four down to a step's size took 1776), curved creases as many as their curvature
  needs.
- The light: `FacetEmitter::of` takes a finite CSG node's or layer's facets at the most steps that fit 576 (48 down to
  4), scales their light by the area of 96 steps per theirs (`areaScale`) and lets the rays end at the surface (`depth`,
  twice what the spans along the facets' normals tell). Flat operands leave flat facets: no depth, no scale, the exact
  form factors of a flat-sided form (a notched box: 24 facets). Where the areas differ by more than 10 %, the facets are
  too coarse for the form and it is no light: a plate with 2 x 2 holes fits (within 1 %), one with 3 x 3 holes, the
  default layer's 4 x 4 and the Forms scene's box without 27 spheres don't (they were 8 to 39 % off).
- Checks (a throwaway test: the samples' visible light against rays traced through the cone around the form, five views,
  16 samples per hit timed): glass lens within 0.4 %, death star 1.9 %, box with a hole 0.1 %, cut sphere 1.3 %, a plate
  with a ball on it and a dent 0.5 %, a notched box 0.1 %; 14000 to 20000 cycles per hit (372 to 556 facets; Goursat's
  surface 22000 to 47000 in the same harness, its 2.8 % as before; the notched box 1000), built in 3 to 10 ms (layers 35
  to 100 ms). The bunny with a tunnel is no light (its mesh's facets alone are too many).
- Scene model: a form light's form may be a CSG form or layer (the reader, the schema and the explorer left them out);
  `compileLight`, `emittedLuminance` and `emitterRadiance` take the meshes its operands name (`MeshLookup`,
  `SceneCompiler::meshLookup`); a change of a light's CSG form rebuilds the scene (whether it has a glowing object
  depends on all of it); one that can't be a light emits nothing, with a warning. Operands' materials are left out of a
  light's form (no rows in the explorer, where a light's CSG layer starts with 2 x 2 holes).
- The Form Lights scene has a sixth row: a lathe (the vase), the death star, a box with a hole and a perforated plate (a
  CSG layer); its camera 6.5 away. Its ambient light at Ward's fixed point is 0.069 now (the means within 0.1 %), the
  Forms scene's 0.048 with its CSG objects, bunny and vases (within 0.05 %; 0.049 was 0.4 % off).
- Tests: `form_facets_test` (every form's facets on its surface, facing out, enclosing its volume as lines through it
  measure it), `csg_facets_test` (area and volume of two spheres' union, intersection and difference, a box with a hole,
  half a sphere, a nested and mirrored node, a layer; none for infinite forms and too many operands),
  `FormLightGeometry_test` (CSG lights against the reference, flat operands, no light without an end),
  `light_compilation_test`, `SceneCompiler_test`, the reader's, the schema's and the explorer's. Cornell box, Lighting
  and Showcase render byte-identical to HEAD.

## CSG form lights that only glow, one geometry per change

### 2. Found while doing the Boolean operations

- A CSG form light whose surface doesn't fit a light's 576 facets (a plate with 3 x 3 holes, the Forms scene's box
  without 27 spheres, a mesh operand of many faces as the bunny) emits nothing and has no glowing object, with a
  warning; a mesh of too many faces at least glows. It could glow the same way, by the area of its fine facets
  (`formFacets` at 96 steps).
- `SceneCompiler` builds a form light's `FormLightGeometry` twice per change (`compileLight` and `emitterRadiance`,
  which asks for the emitting area again): 5 to 10 ms each for a CSG node, 35 to 100 ms for a layer.

### Resolution

- A CSG form light without a light's shape glows as a mesh of too many faces does: `glowingForm` (`light_compilation.h`,
  `GlowingForm`) compiles its form and takes the area of its facets of 96 steps (`formFacets`), placed as the light
  places it; the glowing object shows a point light's light spread over that area, the light itself emits nothing (no
  shadow rays: diffuse and glossy rays find the object, noisier than a light). `SceneCompiler` keeps the form per light
  (`glowForms`, the object borrows it) and replaces it with the light's changes. The warning tells the two cases apart;
  a CSG form that isn't finite, a mesh operand that isn't closed and a layer of more than 64 operands still emit nothing
  and have no object.
- `SceneCompiler::setEmitterMaterial` takes a form light's radiance from the area its compiled light or its glowing form
  has (`areaEmitterRadiance`); only a mesh of too many faces still goes through `emitterRadiance`, which fails fast
  there.
- Tests: `light_compilation_test` (the glowing form's area, its radiance, with the size, none for other forms and
  endless ones), `SceneCompiler_test` (the default layer's object glows without being the light's emitter, changes in
  place, becomes a light with fewer holes). Cornell box, Lighting and Showcase render byte-identical; the Form Lights
  scene with the default layer of 16 holes in a niche shows it glowing, the niche lit by the diffuse rays alone.

## Costs, bounds and coincident surfaces

### 1. The CSG node

- A mesh operand counts its nearest test's costs (`Mesh::getIndividualIntersectionCosts()`), but its spans take 2.2 to
  2.4 times as long for coherent rays, 1.3 to 1.6 times for incoherent ones (`mesh_benchmarks.cpp`).
- Balanced trees of 10^2 to 10^4 CSG nodes take 2.5 to 5 times their estimate (`csg_benchmarks.cpp`): merging longer
  span lists costs more than `CSGNode::MergeCosts`.

### 2. Found while doing the Boolean operations

- An intersection's bounds are the overlap of its operands' boxes, loose for curved operands: the lens of two unit
  spheres 1.6 apart is 1.2 across but bounded 2 high. The scene's KD-tree and the bottom anchor (`bottomLift`) take
  them; the Forms scene places its lens by its center.
- `csgFacets` keeps or drops surfaces that coincide (a cylinder standing on a box's face, two boxes sharing a face) by
  the rounding of its inside test: a light of such a form may count the shared face twice or not at all. The ray test
  has the same question answered by its events' order.
- `FormLightGeometry_test`'s reference counts the rays' crossings to tell what faces a point; rays that graze a thin
  sharp rim (a lens of two spheres, seen edge-on) cross twice within its step of 1e-4 and count double (7 % there). The
  visible part doesn't; the CSG tests avoid the lens.

### Resolution

- Costs: `Form::getSpanCosts` is what a form's spans cost, the nearest test's by default, `Mesh::SpanCostsRatio` = 1.8
  times that for a mesh (between the coherent and the incoherent rays' ratios). `CSGNode` adds
  `CSGNode::OperandCosts` = 30 per operand reached and `MergeCosts` = 130 (was 40), fitted to `csg_benchmarks.cpp`:
  the balanced trees of 10 to 10^4 nodes took 3 to 4 times their estimate at every size, now the estimate is 0.55 to
  1.6 times what the rays take. `CSGLayerOperand` counts its form's span costs too.
- Bounds: decided against tighter ones. Bounds from the facets (`csgFacets`) wouldn't be conservative (facets lie
  inside curved surfaces, a part between a facet's tried points may be missed), and a bound that cuts into the form
  shows as a clipped object, while a loose one only costs ray tests. The bottom anchor, where the looseness showed,
  goes by the facets: `bottomLift` takes the lowest point of `formFacets` at 48 steps for a CSG form with an
  intersection in it (never below the bounds). The Forms scene's lenses stand on the floor by their anchor (the image
  the same but for single pixels).
- Coincident surfaces, the ray test: crossings of two operands within `sameCrossing` (`merge_spans.h`: 64 eps of the
  distance + 1) count as one in `mergeSpans` and in the layer's sweep, so a hole whose ends lie in its plate's faces
  or boxes side by side leave no specks of spans where the two round apart (seen as ragged holes in a plate with
  cutouts as deep as itself).
- Coincident surfaces, the facets: `csgFacets` asks the form just beyond and just before a surface's point (1e-4 of
  the form's extent along the facet's normal; the own operand taken as it should be on each side) instead of the
  other operands at the point itself. The surface is the form's where the form lies on one side only, whatever the
  rounding at the point; where two operands have it facing the same way, the first one keeps it. Boxes side by side
  have 40 units of surface (not 48 or 32), a cylinder standing on a box no foot, a hole as deep as its plate no ends.
- The test reference: `FormLightGeometry_test::reference` tells what a point sees of a solid by the spans of the
  ray (`findSpans`: its entries ahead) instead of stepping from hit to hit; the lens is back among the CSG lights'
  cases and within the 2 % of the others.
- Tests: `merge_spans_test` (crossings apart by rounding, a thin part stays), `CSGLayer_test` (a hole as deep as its
  plate, 400 rays through it and 2000 from far away against a longer hole, layer and node), `csg_facets_test`
  (boxes side by side, overlapping, their overlap and difference, a cylinder on a box, a hole as deep, the same in a
  layer), `CSGNode_test` (a mesh operand's span costs), `form_compilation_test` (the lens's bottom, also within a
  union). Cornell box, Lighting and Showcase render byte-identical; the CSG benchmarks take the same cycles within
  their noise.

## Commits

- `b90a1da` feat: CSG nodes and layers, in scene files and the explorer
- `5b16b0c` feat: closed meshes and lathes in CSG forms, operand materials, CSG forms as form lights
- `4518551` feat: CSG form lights too fine for a light's facets glow, one light geometry per change
- `a59d2d2` fix: CSG cost estimates fitted to the benchmarks, coincident surfaces in the ray test and the facets, the
  bottom anchor of intersections

## Related backlog items

- `DONE/geometry-analytic-forms.md`: the forms that serve as operands; cut spheres and the death star are listed there.
- `DONE/object-explorer.md`: could show a CSG object's tree of operands.
- `DONE/geometry-csg-many-operands.md`: thousands of operands, positives minus cutouts front to back (Mostajabodaveh et
  al. 2017), repeated on grids in the scene model (a limited repetition of a layer's operands).
- `DONE/illumination-emissive-surfaces.md`: the form lights and their emitters (`ConvexEmitter`, `TubeEmitter`,
  `FacetEmitter`), which CSG forms light by.
