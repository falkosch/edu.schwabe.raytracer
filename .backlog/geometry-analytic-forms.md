# Analytic forms and their intersection tests

## Motivation

The forms are `Sphere`, `Box`, `Plane` and `Mesh` (`geometry/forms/`). The object transform (`TransformInfo`: scale,
rotation, translation, applied by `ObjectGeometry`) turns spheres into ellipsoids and boxes into oriented boxes, as
the Forms scene's ellipsoid and tilted cube show. Every other shape needs a mesh: the cone in the Forms and Meshes
scenes is `meshes/cone.off` (849 bytes), with a faceted silhouette, interpolated normals and a KD-tree traversal plus
facet tests per ray where one quadratic would do.

Compared with Inigo Quilez's catalogue of distance functions (https://iquilezles.org/articles/distfunctions/), 6 of
its 34 forms are covered: sphere, box, plane, ellipsoid (exact here, a bound there), triangle and quad (mesh facets).
Distance functions serve ray marching; this raytracer intersects analytically, so the matching source for the tests
is his ray intersector article (https://iquilezles.org/articles/intersectors/).

Goal: analytic forms for the common curved shapes, with exact normals and texture coordinates, at a lower cost per
ray than a mesh of the same shape.

Status (2026-12-02): the spot lights' openings and housings brought the disc (#9) and the capped cone (#2) as
raytracing forms (`Disc`, `CappedCone`, and `TruncatedPyramid` for rectangles), with their free-function tests in SIMD
lanes, unit tests and measured costs (`DONE/illumination-light-types.md`). Still open for them: model forms
(`FormKind`, scene files, the explorer), the Forms scene, replacing `cone.off`, and the capped cone's cost (53 cycles
per test against the sphere's 17.8, measured in stages: its coefficients 16, the root and the division 20, the
candidates' tests 20; the latency of the square root, the division and the lane selection is what remains).

## Scope

### 1. What every new form provides

- A `Form` subclass in `geometry/forms/`, one type per file. A canonical pose in model space (centred at the origin,
  the axis along y, unit size), placed by the object's transform: iq's "vertical" and "arbitrary" variants (capsule,
  capped cylinder, capped cone, round cone) are one form each.
- Parameters only for what a non-uniform scale can't express without distorting the shape: the ratio of the radii
  (torus, capped and round cone), the rounding radius (round box, rounded cylinder), the radius against the length
  (capsule).
- `findNearestIntersection` and `findAnyIntersection` honour the `RayCast` as `BoundingSphere::nearestIntersection`
  does: back- and front-face culling (refracted rays inside a transmissive object see only back faces),
  self-occlusion per root (`selfOcclusion(rayCast, originId, t)`), `maxDistance` (`outOfReach`). The object-space
  direction is not normalized (`SceneObject::findNearestIntersection` keeps t): the tests must not assume |d| = 1.
- `FacetIntersection`: outward unit normals (`msSurfaceNormal`, `smoothedNormal`), `texCoords` from a mapping per
  form (cylindrical for the side of cylinders, cones and capsules, planar or polar on the caps, toroidal for the
  torus: u around the main axis, v around the tube), `node`.
- `getBounding()` as tight as the shape allows (the scene's KD-tree and SAH use it).
- `getIndividualIntersectionCosts()` measured: add the test to `sources/benchmarks/src/intersection_benchmarks.cpp`
  next to box, sphere and plane, and take its cycles.
- The closed-form test as a free function that tests can call without a scene. `primitives` holds the tests that
  double as bounding volumes (`BoundingSphere`, `AxisAlignedBoundingBox`, `SplittingPlane`); decide whether the new
  ones go there or stay with their forms.
- SSE 4.2, AVX and AVX2 levels keep working (root `CLAUDE.md`, Intrinsics levels).
- Numerics under `/fp:fast`: quadratics in the cancellation-free form (q = -(b + sign(b) sqrt(D)) / 2, t0 = q / a,
  t1 = c / q); the torus quartic is ill-conditioned far from the torus: start the ray at its bounding sphere's entry
  before solving (as iq does), then add the offset back to t.

### 2. Forms, in order of value

| # | Form (iq's names)                                  | Test                                                     |
|---|----------------------------------------------------|----------------------------------------------------------|
| 1 | Capped cylinder (Vertical / Arbitrary Capped Cyl.) | quadratic for the side, two cap planes                   |
| 2 | Capped cone, cone as r2 = 0 (Cone, Capped Cone)    | quadratic for the side, cap planes; replaces `cone.off`  |
| 3 | Capsule (Capsule / Line)                           | cylinder side plus two sphere caps                       |
| 4 | Round cone (Round Cone)                            | tangent cone plus two spheres of different radii         |
| 5 | Round box (Round Box)                              | faces, edge cylinders, corner spheres (iq's intersector) |
| 6 | Torus (Torus)                                      | quartic                                                  |
| 7 | Capped torus, link (Capped Torus, Link)            | quartic with an angle limit; torus halves plus cylinders |
| 8 | Rounded cylinder (Rounded Cylinder)                | cylinder, caps and torus edges (quartic)                 |
| 9 | Disk (intersectors article only)                   | plane plus radius; caps on their own, flat emitters      |

- Infinite cylinder and infinite cone: only if a scene needs them; they are infinite like `Plane` (`isInfinite`).
- Cut sphere, cut hollow sphere, solid angle, death star: a sphere cut by a plane, a cone or another sphere; they
  follow from CSG (`geometry-csg-modeling.md`). Cut sphere and solid angle are cheap enough as forms of their own if
  CSG comes later.
- Octahedron, pyramid, hexagonal and triangular prism, box frame: flat-sided, so a small mesh is exact (an octahedron
  is one 8-facet block test). Add OFF files (or generate them) instead of forms; a box frame can also be 12 boxes.
- Vesica segment, rhombus: not planned.

### 3. Scenes and checks

- Unit tests per form in `tests/raytracing.native-test/src/raytracing/geometry/forms/<Form>_test.cpp`, modelled on
  `Sphere_test.cpp`: hits from outside and from inside (culling flipped), misses, grazing and tangent rays, rays along
  the axis, side against caps, unit outward normals, a secondary ray starting on the surface (self-occlusion), a
  scaled object (direction not normalized).
- The Forms scene (`data/scenes/forms.json`) shows every form type next to its normal-coloured twin: add the new forms there,
  the analytic cone beside the cone mesh like the analytic and mesh spheres. Update its line and screenshot in
  `README.md` (`docs/screenshots/forms.png`).
- The three default renders (`cornell-box`, `lighting`, `showcase`) stay byte-identical as long as no scene uses a new
  form.

## Related backlog items

- `geometry-csg-modeling.md`: combinations of forms; cut spheres and the death star.
- `rendering-texture-minification.md`: ray differentials need dP/du and dP/dv per form, the new ones included.
- `DONE/object-explorer.md`: lists the form of each object; the new forms need their names there.
