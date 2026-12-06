# Primitives Library

Ray-casting geometric primitives with SIMD-accelerated intersection tests. Static library depending on `vectorization`.

## Types

| Type                     | Purpose                                                                         |
|--------------------------|---------------------------------------------------------------------------------|
| `Ray`                    | Origin + direction + precomputed reciprocal direction                           |
| `RayCast`                | Ray + culling mask + origin IDs (self-occlusion) + max distance                 |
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
- `Float nearestIntersection(rayCast, shape, originId)` -- returns distance or max-float on miss

`AxisAlignedBoundingBox` additionally provides: `extendBy`, `clamp`, `transform` (Arvo's Graphics Gems method),
`surfaceArea`, `center`, `halfLengths`.

The sphere's test takes the center's squared distance from the ray from the vector between them (`oc - s d`, Haines et
al. 2019), not as `|oc|^2 - s^2`, which loses its digits where the sphere is small for its distance (a thousandth of it
across: 0.06 of the squared radius in single precision, false hits and missed ones at the rim).

`crossings(ray, box)` and `crossings(ray, sphere)` give the distances where the ray's line enters and leaves the shape,
whether behind its start or ahead, without culling or reach: the span a CSG operand has (raytracing's `findSpans`). A
box's x > y where the line misses it; a sphere's are negative infinity where the line misses it or it lies behind.

`RayCast` provides culling helpers (`backfaceCulled`, `frontfaceCulled`, `notCulled`, `cullingOrientation`) and
self-occlusion detection via `originIds`: a ray that starts on a shape (the shape's id is the second of them) doesn't
meet it there, by the shape and not by an epsilon. It never meets a plane again, a box or sphere only where it leaves it
on the far side.

The slab tests take each slab's near and far plane by the sign of the direction and order the operands of `min` and
`max` so that a NaN is dropped: a ray in the plane of a box's face (0 * infinity) meets the box. Keep the order;
`KDTreeWideNode.cpp` (raytracing) does the same per lane.

Triangle intersection returns `Float4{u, v, distance}` (barycentric coordinates).

`intersectionsHavel(block, ray, maxDistance, candidates, cullBack, cullFront)` runs `nearestIntersectionHavel`'s steps
for all facets of a `FacetNormalsBlock` at once and returns a `FacetBlockTest`; `texCoordsAndDistance(test, lane)`
gives a lane's `Float4{u, v, distance, distance}`. Its dot products are explicit FMA chains, so results can differ from
the single-facet test in the last bits. `Mesh` (raytracing) packs its KD-tree leaves into these blocks.

## Typedefs

`FacetTexCoords4` and `FacetNormals` are aliases for `Facet`, documenting semantic usage (texture coordinates
vs. precomputed plane normals).
