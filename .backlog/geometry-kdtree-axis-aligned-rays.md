# Axis-aligned rays in a KD-tree's split plane

## Motivation

A ray that runs along an axis and lies exactly in a KD-tree node's splitting plane can miss geometry it hits: found
with the loft mesh of the spots' housings (`Mesh::buildLoftMesh`, 2026-12-02). The ray from (3, 0, 0) along -x hits
the loft of a disc of radius 0.5 (y = -1) and a square of half size 1 (y = 1) at 2.25 without a KD-tree, misses it
through the mesh's tree (`WideKDTreeTraverser`, `BruteForceSAHKDTreeBalancer`), and hits it again when tilted by
1e-4. Probably the slab test of a child box whose face lies in the ray's plane: (bound - origin) / direction is 0 / 0
there, a NaN that the comparisons drop (not investigated yet).

It happens in renders, too: in the fast preview of the Meshes scene, one of 1.3 M any-hit queries, with a direction
component of 0, misses an object through the scene's tree that testing every object hits (leaves of up to 2 objects;
none of 12 to 15 M each in Cornell box, Lighting and Showcase; 2026-12-02).

Axis-aligned rays are rare in renders (camera rays, reflections), but common in tests and the benchmarks' ray set, and
symmetric meshes split at their axes.

## Scope

- Reproduce in a test of the traversers (naive and wide) and of the box tests (`overlappedLanes`,
  `AxisAlignedBoundingBox::nearestIntersection`); find where the NaN arises and keep the ray in the node (a ray in a
  boundary plane belongs to both children).
- The loft test (`Mesh_test::loftOfADiscAndASquareIsTheirConvexHull`) casts off the axes for now; cast along them once
  this is fixed.
- The three default renders: byte-identical unless a primary or secondary ray lies exactly in a split plane.

## Related backlog items

- `fp-fast-ieee-compliance.md`: NaN and infinity arithmetic under `/fp:fast`
