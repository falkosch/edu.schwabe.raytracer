# Primitives Library

Ray-casting geometric primitives with SIMD-accelerated intersection tests. Static library depending on `vectorization`.

## Types

| Type                     | Purpose                                                                         |
|--------------------------|---------------------------------------------------------------------------------|
| `Ray`                    | Origin + direction + precomputed reciprocal direction                           |
| `RayCast`                | Ray + culling mask + origin IDs (self-occlusion) + max distance (+ a width, + the ids of the objects it is inside of, `insideIds`, for whoever tests objects: the forms' tests don't read them) |
| `AxisAlignedBoundingBox` | Min/max AABB with ray-box slab test (Geimer & Mueller), box-box overlap         |
| `BoundingSphere`         | Center (XYZ) + radius (W) with geometric ray-sphere test                        |
| `Facet`                  | 3-vertex triangle; Havel et al. ray-triangle test via precomputed plane normals |
| `FacetEdges`             | Edge vectors (v1-v0, v2-v0); Moeller-Trumbore ray-triangle test                 |
| `FacetLanes`             | Lane vector of the facet block test (`Float8`): one lane per facet              |
| `FacetNormalsBlock`      | Plane normals of `FacetLanes::SIZE` facets, component-wise; Havel block test    |
| `FacetBlockRay`          | Ray origin and direction, each component broadcast to all lanes                 |
| `FacetBlockTest`         | Block test result: Havel determinants per lane and the bit mask of hit lanes    |
| `SplittingPlane`         | Normal + signed distance; used for KD-tree spatial partitioning                 |

## Key APIs

All intersection functions follow the pattern:

- `bool overlaps(rayCast, shape)` -- boolean hit test
- `Float nearestIntersection(rayCast, shape, originId)` -- returns distance or max-float on miss (a ray that starts
  inside a sphere or box leaves it: the exit ahead)

`AxisAlignedBoundingBox` additionally provides: `extendBy`, `clamp`, `transform` (Arvo's Graphics Gems method),
`surfaceArea`, `center`, `halfLengths`, and `overlapsWithin(rayCast, box, reach)`: the ray's test with a reach of the
caller's (a longer one, for a test before another that must not miss by rounding what the ray reaches).

The sphere's test takes the center's squared distance from the ray from the vector between them (`oc - s d`, Haines et
al. 2019), not as `|oc|^2 - s^2`, which loses its digits where the sphere is small for its distance (a thousandth of it
across: 0.06 of the squared radius in single precision, false hits and missed ones at the rim).

`crossings(ray, box)` and `crossings(ray, sphere)` give the distances where the ray's line enters and leaves the shape,
whether behind its start or ahead, without culling or reach: the span a CSG operand has (raytracing's `findSpans`). A
box's x > y where the line misses it; a sphere's are negative infinity where the line misses it or it lies behind.

`RayCast` provides culling helpers (`backfaceCulled`, `frontfaceCulled`, `notCulled`, `cullingOrientation`) and
self-occlusion detection via `originIds`: a ray that starts on a shape (the shape's id is the second of them) doesn't
meet it there, by the shape and not by an epsilon. It never meets a plane again, a box or sphere only where it leaves it
on the far side. A ray may have a `width` that grows by its `spread` (`hasWidth`, `widthAt`; 0 by default): no test
here takes it, raytracing's cutouts do (how much of the ray a leaf's card covers).

The slab tests take each slab's near and far plane by the sign of the direction and order the operands of `min` and
`max` so that a NaN is dropped: a ray in the plane of a box's face (0 * infinity) meets the box. Keep the order;
`KDTreeWideNode.cpp` (raytracing) does the same per lane.

The solids' spans do the same for a ray along a pair of planes, one in a cap's or a face's plane too: it is between
the planes everywhere or nowhere (`CappedConeGeometry`, `RoundedCylinderGeometry`, `RoundBoxGeometry`,
`SlabSolidGeometry`: the pair's lanes are set to -infinity and infinity, or the other way round, in a branch that
other rays skip). By a nudged or clamped reciprocal such a ray entered or left at its closest approach: half of its
chord, and its reverse the other half. `assertSameSpanBothWays` (the tests' `geometry_ray_checks.h`) checks it.

Triangle intersection returns `Float4{u, v, distance}` (barycentric coordinates).

`intersectionsHavel(block, ray, maxDistance, candidates, cullBack, cullFront)` runs `nearestIntersectionHavel`'s steps
for all facets of a `FacetNormalsBlock` at once and returns a `FacetBlockTest`; `texCoordsAndDistance(test, lane)`
gives a lane's `Float4{u, v, distance, distance}`. Its dot products are explicit FMA chains, so results can differ from
the single-facet test in the last bits. `Mesh` (raytracing) packs its KD-tree leaves into these blocks.

## Analytic forms

`<Form>Geometry` holds the parameters of an analytic solid in its canonical pose (around the origin, the axis along y,
from -1 to 1) as its test needs them, precomputed by its constructor: `DiscGeometry`, `CappedConeGeometry`,
`RoundConeGeometry`, `RoundBoxGeometry`, `RoundedCylinderGeometry`, `TruncatedPyramidGeometry`, `SlabSolidGeometry`
(up to four pairs of parallel planes: prisms, a wedge, an octahedron; built from its faces' corners, which it keeps
with the faces' normals and its bounds: `faces`, two per slab, up to 6 corners each, one by one as `Float4` and in
`Float8` lanes with their edges for the distance), `QuarticSphereGeometry`, `TorusGeometry`,
`CappedTorusGeometry`, `LinkGeometry`, `GoursatGeometry`, `LatheGeometry`. raytracing's forms hold one each and add
the hit record, texture coordinates and CSG span lists (its `CLAUDE.md` describes the shapes and their tests' costs).
Free functions beside each:

- `nearestIntersection(rayCast, geometry, originId)` -- the distance (the ray's `maxDistance` on a miss), with the
  surface hit where the shape has several (`Hit`)
- `crossings(ray, geometry)` -- where the ray's line enters and leaves the shape, without culling or reach: a span
  (x > y where it misses) for the convex ones, lanes of entries and exits for those a ray may cross twice (these take
  the ray cast and the origin id, as the lanes come with the ray's own start)
- `normalAt(geometry, point)` -- the outward unit normal at a point of the surface (the slab solid's by the face)
- `bounding(geometry)` -- the bounding box
- `signedDistance(geometry, point)` -- the distance of a point (its w ignored) from the surface, negative inside; also
  for `AxisAlignedBoundingBox` and `BoundingSphere`. Vectorized after https://iquilezles.org/articles/distfunctions/
  and the forms' tests' references

The distances are exact for the box, the sphere, the disc (never negative: it has no inside), the capped cone, the
round cone, the round box, the rounded cylinder, the torus, the capped torus, the link, the lathe (in the meridian
plane from its closed profile's edges, even-odd; a loop over them) and the slab solid (inside the largest of its
planes' distances; outside the least distance from a face's polygon, its plane's beside the face, else its nearest
edge's, a face's edges in lanes: `udTriangle` and `udQuad` of the article for convex polygons). The others are bounds,
0 on the surface only and never farther than it, so steps of their size along a ray don't pass it:

- `TruncatedPyramidGeometry`: the largest of the planes' distances, exact inside and beside a face, too short beyond
  an edge or a corner (the geometry holds the planes, not the corners that an exact distance takes)
- `QuarticSphereGeometry`: the 4-norm less 1, whose slope is 1 along the axes and down to 0.76 along the diagonals
- `GoursatGeometry`: the surface's function per its greatest slope in the box from -1 to 1 (at the box's nearest point
  for points beyond it), and at least the box's distance there

The tests (`tests/primitives.native-test`, `geometry_ray_checks.h`) step along some hundred rays per shape by the
distance and compare the crossings with `nearestIntersection` (from outside and inside, either face culled and none,
on from the hits), the convex solids' `crossings` and `normalAt` (against the distance's gradient). They take the
distance in the API's precision, with the gradient's offset and tolerance by its epsilon (1e-3 in single precision).
The sphere's test gives a ray that starts inside it the entry behind its start (a negative distance) unless front
faces are culled, as the forms' tests pin it: the checks leave those rays out.

Shared by them: `closestApproach(ray)` (the tests count their distances from where the ray is nearest to the origin,
so far origins keep their digits), `ConvexCrossing` / `seenCrossing` (which end of a convex solid's span a ray sees, by
culling, reach and its own origin), `DepressedQuartic` (a quartic's entries and exits by its extrema and bracketed
steps, not in closed form), `torusCrossings`, and `tube_crossing.h` (the crossing a ray hits of a tube it may enter
several times).

## Typedefs

`FacetTexCoords4` and `FacetNormals` are aliases for `Facet`, documenting semantic usage (texture coordinates
vs. precomputed plane normals).
