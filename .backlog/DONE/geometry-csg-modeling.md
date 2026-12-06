# CSG and other modeling operations (done parts)

Carved out of `.backlog/geometry-csg-modeling.md`. Meshes as operands, per-operand materials, the lathe and the
decision on a ray-marched form stay open there.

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
