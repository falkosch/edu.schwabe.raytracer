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
model, the Forms scene; closed meshes as operands, the node's cost estimate, the lathe, the decision against a
ray-marched form, per-operand materials and CSG forms as form lights too (`DONE/geometry-csg-modeling.md`).

## Scope

### 1. The CSG node

- A mesh operand counts its nearest test's costs (`Mesh::getIndividualIntersectionCosts()`), but its spans take 2.2 to
  2.4 times as long for coherent rays, 1.3 to 1.6 times for incoherent ones (`mesh_benchmarks.cpp`).
- Balanced trees of 10^2 to 10^4 CSG nodes take 2.5 to 5 times their estimate (`csg_benchmarks.cpp`): merging longer
  span lists costs more than `CSGNode::MergeCosts`.

### 2. Found while doing the Boolean operations

- An intersection's bounds are the overlap of its operands' boxes, loose for curved operands: the lens of two unit
  spheres 1.6 apart is 1.2 across but bounded 2 high. The scene's KD-tree and the bottom anchor (`bottomLift`) take
  them; the Forms scene places its lens by its center.
- A CSG form light whose surface doesn't fit a light's 576 facets (a plate with 3 x 3 holes, the Forms scene's box
  without 27 spheres, a mesh operand of many faces as the bunny) emits nothing and has no glowing object, with a
  warning; a mesh of too many faces at least glows. It could glow the same way, by the area of its fine facets
  (`formFacets` at 96 steps).
- `csgFacets` keeps or drops surfaces that coincide (a cylinder standing on a box's face, two boxes sharing a face) by
  the rounding of its inside test: a light of such a form may count the shared face twice or not at all. The ray test
  has the same question answered by its events' order.
- `SceneCompiler` builds a form light's `FormLightGeometry` twice per change (`compileLight` and `emitterRadiance`,
  which asks for the emitting area again): 5 to 10 ms each for a CSG node, 35 to 100 ms for a layer.
- `FormLightGeometry_test`'s reference counts the rays' crossings to tell what faces a point; rays that graze a thin
  sharp rim (a lens of two spheres, seen edge-on) cross twice within its step of 1e-4 and count double (7 % there). The
  visible part doesn't; the CSG tests avoid the lens.

## Related backlog items

- `DONE/geometry-analytic-forms.md`: the forms that serve as operands; cut spheres and the death star are listed there.
- `DONE/object-explorer.md`: could show a CSG object's tree of operands.
- `DONE/geometry-csg-many-operands.md`: thousands of operands, positives minus cutouts front to back (Mostajabodaveh et
  al. 2017), repeated on grids in the scene model (a limited repetition of a layer's operands).
- `DONE/illumination-emissive-surfaces.md`: the form lights and their emitters (`ConvexEmitter`, `TubeEmitter`,
  `FacetEmitter`), which CSG forms light by.
