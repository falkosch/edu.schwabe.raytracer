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

The Boolean operations on sphere, box, plane and the other analytic forms are done: spans, the CSG node, the scene
model, the Forms scene (`DONE/geometry-csg-modeling.md`).

## Scope

### 1. Spans along the ray

- Meshes as operands need closed, consistently oriented meshes (entries on front faces, exits on back faces) and all
  hits along the ray, not only the nearest: the mesh traversal collects them through the KD-tree, sorted by t.

### 2. The CSG node

- One material per CSG object to start with. Per-operand materials (the death star's cut face in the subtracted
  sphere's material) later: `FacetIntersection::node` already names the hit form.
- `CSGNode::getIndividualIntersectionCosts()` sums all its operands' costs, as if every ray tested them all; the nodes
  skip the operands whose bounds the ray misses. A balanced tree of 10^4 unions of spheres estimates 576000 cycles
  where its rays take 2500 to 4000 (`csg_benchmarks.cpp`, `DONE/geometry-csg-many-operands.md`), so that the scene's
  SAH keeps it from sharing a leaf with anything. Weigh each operand by the share of the node's rays that reach its
  bounds (their surface areas, as a tree's SAH cost does).

### 3. The other operations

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

### 5. CSG form lights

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

### 6. Found while doing the Boolean operations

- An intersection's bounds are the overlap of its operands' boxes, loose for curved operands: the lens of two unit
  spheres 1.6 apart is 1.2 across but bounded 2 high. The scene's KD-tree and the bottom anchor (`bottomLift`) take
  them; the Forms scene places its lens by its center.
- CSG forms aren't form lights (`FormLightGeometry` has no emitter for them; the reader and the explorer leave them
  out, as the plane): section 5.
- The Forms scene's ambient light (0.049, Ward's fixed point, `sources/raytracerui/CLAUDE.md`) was measured before its
  CSG objects.

## Related backlog items

- `DONE/geometry-analytic-forms.md`: the forms that serve as operands; cut spheres and the death star are listed there.
- `DONE/object-explorer.md`: could show a CSG object's tree of operands.
- `DONE/geometry-csg-many-operands.md`: thousands of operands, positives minus cutouts front to back (Mostajabodaveh et
  al. 2017), repeated on grids in the scene model (a limited repetition of a layer's operands).
- `DONE/illumination-emissive-surfaces.md`: the form lights and their emitters (`ConvexEmitter`, `TubeEmitter`,
  `FacetEmitter`), which a CSG form light joins.
