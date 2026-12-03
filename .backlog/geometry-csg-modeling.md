# CSG and other modeling operations

## Motivation

An object is one form (sphere, box, plane, mesh, and the forms of `DONE/geometry-analytic-forms.md`) placed by a
transform. Shapes like a lens (the intersection of two spheres), a hollow glass sphere, a box with a hole, a sphere
cut by a plane or iq's death star need a mesh made elsewhere, with faceted silhouettes and interpolated normals.
Overlapping transmissive objects show their inner surfaces, because each object refracts on its own.

Inigo Quilez's distance function article (https://iquilezles.org/articles/distfunctions/) lists the operations that
model with distance functions: union, subtraction, intersection and xor, their smooth variants, rounding, onion
shells, elongation, revolution and extrusion of 2D shapes, symmetry, repetition, displacement, twist and bend.

Goal: Boolean combinations of solids (CSG) on the analytic intersection path, exact like the forms themselves, and a
decision which of the other operations fit a raytracer that doesn't march rays.

## Scope

### 1. Spans along the ray

- CSG by ray classification (Roth 1982): each operand returns the parts of the ray inside its solid as spans (entry
  and exit with their intersection data); union, intersection and difference merge the span lists; the result's
  first boundary in (0, `maxDistance`] is the hit.
- A query on forms next to `findNearestIntersection`, e.g. `findSpans(rayCast, spansOut)`. Convex forms give at most
  one span (sphere, box, cylinder, cone, capsule); a plane gives a half-space (a span to infinity on one side); a
  torus up to two; a mesh any number.
- Meshes as operands need closed, consistently oriented meshes (entries on front faces, exits on back faces) and all
  hits along the ray, not only the nearest: the mesh traversal collects them through the KD-tree, sorted by t.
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
- One material per CSG object to start with. Per-operand materials (the death star's cut face in the subtracted
  sphere's material) later: `FacetIntersection::node` already names the hit form.
- `getIndividualIntersectionCosts()`: the operands' costs plus the merge, for the SAH; measure a node in
  `intersection_benchmarks.cpp`.

### 3. The other operations

- Union: two scene objects already form a union. As a CSG node it matters inside an intersection or difference, and
  for transmissive objects whose inner surfaces must vanish.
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

### 4. Order and checks

- Order: Boolean operations on sphere, box and plane (half-space); then the forms of
  `DONE/geometry-analytic-forms.md` as operands; then meshes; then the lathe.
- Unit tests: span merging per operation on hand-written spans (empty, touching, nested, origin inside), and per form
  that the first span's entry equals `findNearestIntersection`.
- Forms scene: a glass lens (sphere intersection sphere), a death star (sphere minus sphere), a box minus a cylinder,
  a sphere cut by a plane, each with its normal-coloured twin. The three default renders stay byte-identical as long
  as no other scene uses CSG.

## Related backlog items

- `DONE/geometry-analytic-forms.md`: the forms that serve as operands; cut spheres and the death star are listed there.
- `DONE/object-explorer.md`: could show a CSG object's tree of operands.
