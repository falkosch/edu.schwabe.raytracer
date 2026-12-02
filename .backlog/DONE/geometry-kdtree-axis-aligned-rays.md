# Axis-aligned rays in a KD-tree's split plane

Moved from `.backlog/geometry-kdtree-axis-aligned-rays.md`.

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

## Resolution

Done 2026-12-02. It was the slab test: in a face's plane, (plane - origin) times the reciprocal direction is
0 * infinity, a NaN, for which `min` and `max` of the slab's two distances both returned the same operand. The near and
the far distance were the same infinity then, and the ray missed the box.

- The planes by which a ray enters and leaves a slab are picked by the sign of its direction instead. What is NaN then
  is the near or the far distance itself, and `max(x, -infinity)` and `min(x, infinity)` drop it: they return their
  second operand for a NaN. The plane belongs to the box, and a ray in a split plane to both children. All other rays
  get the same distances as before.
- `AxisAlignedBoundingBox.cpp`: `slabEntries`, `slabExits` for the test of one and of two boxes.
- `KDTreeWideNode`: the six planes are an array, `KDTreeWideRay` has the indices of the entry planes. The lane test
  takes 6 instead of 10 `min` and `max`.
- Tests: `AxisAlignedBoundingBox_test::raysInFacePlanesMeetTheBox`, `Traverser_test::raysInSplitPlanesFindTheBoxes`
  (naive and wide); `Mesh_test::loftOfADiscAndASquareIsTheirConvexHull` casts along the axes, too. They pass with MSVC
  (release and debug, `/fp:fast`) and clang-cl.
- The any-hit query in Meshes that missed its object finds it (the check against testing every object in
  `DONE/geometry-self-occlusion-reach.md`, which also has the renders).
- Cost (cycles, medians of 5 alternating runs): the test of one box 9.3 to 13.2, of two boxes 9.6 to 14.6, for the two
  blends. Renders don't show it, they test one box per ray and tree and the wide nodes from there on. Teapot and dragon:
  nearest hits -1 to +2 %, any hits +1 to +4 %, about the runs' noise, with the same hits.

## Related backlog items

- `DONE/geometry-self-occlusion-reach.md`: the other cause of hits that depended on the tree
- `fp-fast-ieee-compliance.md`: NaN and infinity arithmetic under `/fp:fast`

## Commits

- `21a938b` fix: rays hit the same at any reach and order of the objects, also in split planes
