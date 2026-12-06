# Analytic forms and their intersection tests

Moved from `.backlog/geometry-analytic-forms.md`.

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
  self-occlusion per root (`selfOcclusion(rayCast, originId)`), `maxDistance` (`outOfReach`). The object-space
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
- Box frame: flat-sided and not convex, so a small mesh, which is exact (an OFF file; it can also be 12 boxes).
- Octahedron, pyramid, hexagonal and triangular prism, wedge: forms of their own (planned as meshes first; as forms they
  cost a fifth to a third of those, see the Resolution).
- Sphere 4 (the quartic sphere) and Goursat's surface, from the intersectors article: forms.
- Vesica segment, rhombus: not planned.

### 3. Scenes and checks

- Unit tests per form in `tests/raytracing.native-test/src/raytracing/geometry/forms/<Form>_test.cpp`, modelled on
  `Sphere_test.cpp`: hits from outside and from inside (culling flipped), misses, grazing and tangent rays, rays along
  the axis, side against caps, unit outward normals, a secondary ray starting on the surface (self-occlusion), a
  scaled object (direction not normalized).
- The Forms scene (`data/scenes/forms.json`) shows every form type next to its normal-coloured twin: add the new forms
  there, the analytic cone beside the cone mesh like the analytic and mesh spheres. Update its line and screenshot in
  `README.md` (`docs/screenshots/forms.png`).
- The three default renders (`cornell-box`, `lighting`, `showcase`) stay byte-identical as long as no scene uses a new
  form.

## Related backlog items

- `geometry-csg-modeling.md`: combinations of forms; cut spheres and the death star (done:
  `DONE/geometry-csg-modeling.md`).
- `rendering-texture-minification.md`: ray differentials need dP/du and dP/dv per form, the new ones included.
- `DONE/object-explorer.md`: lists the form of each object; the new forms need their names there.

## Resolution

**Forms** (`geometry/forms/`, one free function each, the axis along y, from -1 to 1; costs as the benchmarks measure
them, in cycles per test over rays in all directions through the bounds, the sphere's 17.8):

| Form                    | Parameters               | Cost | How                                                       |
|-------------------------|--------------------------|-----:|-----------------------------------------------------------|
| `Disc`                  | none                     |  6.9 | as before                                                 |
| `CappedCone` (cylinder) | the two radii            |   46 | the overlap of the side's and the caps' intervals         |
| `TruncatedPyramid`      | the two half sizes       |   27 | as before                                                 |
| `RoundCone` (capsule)   | the two spheres' radii   |   54 | the three quadratics in lanes, the side between its seams |
| `RoundBox`              | half extents, rounding   |   83 | the core's squared distance is piecewise quadratic        |
| `RoundedCylinder`       | radius, rounding         |   88 | the sharp one's crossings, at the rims moved in           |
| `Torus`                 | the tube's radius        |  217 | see below                                                 |
| `CappedTorus`           | the tube's radius, angle |  248 | the torus' crossings within the angle, two spheres        |
| `Link`                  | half width, tube radius  |  310 | two tori, two cylinders                                   |
| `HexagonalPrism`        | none                     |   27 | `SlabSolid`: pairs of parallel planes, one per lane       |
| `TriangularPrism`       | none                     |   25 | `SlabSolid`                                               |
| `Wedge`                 | none                     |   25 | `SlabSolid`                                               |
| `Octahedron`            | none                     |   20 | `SlabSolid`                                               |
| `QuarticSphere`         | none                     |  185 | convex along the ray: Halley's steps to either side       |
| `Goursat`               | the hollowness           |  242 | the torus' way, on its own quartic                        |

- The convex ones find the interval in which the ray is inside; `ConvexCrossing` picks the crossing the ray sees, the
  same for all. The capped cone takes 46 cycles that way instead of 58 with four candidates, the truncated pyramid
  27 instead of 20.
- The quartics of the torus and Goursat's surface (`DepressedQuartic`) aren't solved in closed form, which is
  ill-conditioned in single precision. The derivative is a cubic without a square term, whose roots (the new `cbrt`, or
  a third of an angle by polynomials) say how many crossings there are and between which distances each lies. Halley's
  steps kept within these and a last one on the surface itself bring the points to within 5e-6 of it.
- Goursat's surface x^4 + y^4 + z^4 + a (x^2 + y^2 + z^2) + b = 0 has one parameter, as its size comes from the scale:
  the hollowness, from -1 (round) over 0 (the quartic sphere) and 0.45 (a frame with a hole in each face, the default)
  to 0.9 (eight parts in the corners).
- Distances count from the ray's nearest point to the origin, for directions of any length (`closestApproach`).
- With the hit record, a form takes less time than its mesh in a test of random rays: the cone 102 against 299 cycles
  (64 segments), the capsule 161 against 371, the rounded cylinder 188 against 309, the torus 330 against 530 (64 x 32
  quads) or 450 (32 x 16), the hexagonal prism 39 against 208, the triangular prism 39 against 133, the octahedron 29
  against 159 (the meshes of the flat-sided ones are exact, but a KD-tree and facet blocks cost more than a few planes).
- The tests stay with their forms: none is a bounding volume.

**Model** (`scenemodel`): `FormKind` has disc, cylinder, cone, capsule, round cone, round box, rounded cylinder, torus,
capped torus, link, pyramid, wedge, triangular and hexagonal prism, octahedron, quartic sphere and Goursat's surface
next to sphere, box, plane and mesh; `FormModel` their proportions, as whole sizes and degrees, with defaults per kind
(`FormModel::of`); `compileForm` makes the raytracer's form. Scene files name a kind alone (`"form": "torus"`) or with
parameters (`{"type": "torus", "tubeRadius": 0.2}`); reader, writer and schema check the ranges. The explorer adds every
kind and has rows for the parameters.

**The intersectors article** (https://iquilezles.org/articles/intersectors/): the first round took the list of forms
from the distance function article alone and made meshes of the octahedron and the prisms. Then its 18 shapes were gone
through one by one; 14 were covered, the hexagonal prism, the wedge, Sphere 4 and Goursat's surface became forms, and
the octahedron and the triangular prism with them:

| Article                                                  | Here                                              |
|----------------------------------------------------------|---------------------------------------------------|
| Sphere, Ellipsoid                                        | `Sphere`, scaled                                  |
| Box, Rounded Box, Plane, Torus                           | `Box`, `RoundBox`, `Plane`, `Torus`               |
| Disk, Ellipse                                            | `Disc`, scaled                                    |
| Triangle                                                 | the meshes' facets                                |
| Capped Cylinder, Capped Cone, Cylinder (infinite)        | `CappedCone`; the infinite one as a very long one |
| Capsule, Rounded Cone                                    | `RoundCone`                                       |
| Hexagonal Prism, Wedge                                   | `HexagonalPrism`, `Wedge`                         |
| Sphere 4, Goursat                                        | `QuarticSphere`, `Goursat`                        |

The article solves the quartics in closed form; here they are bracketed and narrowed (above). Only the box frame is a
mesh (`data/meshes/box_frame.off`, in `data.zip`, its vertices per face, which keeps the edges sharp).

**Scenes and checks**: the Forms scene shows every form beside its normal-coloured twin, the analytic cone beside the
cone mesh; its ambient light is at Ward's fixed point again (0.049). All but the plane are lights too
(`DONE/illumination-emissive-surfaces.md`). `cornell-box`, `lighting` and `showcase` are byte-identical with the same
counters. The unit tests check each form's hits against its signed distance function (`form_ray_checks.h`), next to hits
from outside and inside, misses, grazing rays, rays along the axis and from the surface. `cone.off` stays for the Meshes
scene and the comparison.

## Commits

- `1be92db` feat: analytic forms, as objects and as lights
