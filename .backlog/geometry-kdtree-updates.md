# Updating KD-trees for deforming meshes

## Motivation

The scene-level tree follows moved objects without a full build, and full builds are 7 to 16 times as fast for meshes:
`DONE/geometry-kdtree-updates.md` has the evaluated options, the resolution and the measurements. Open are deforming
meshes.

Rigid motion doesn't touch a mesh's own KD-tree: it lives in model space, and rays are transformed into it. Deforming
meshes (skinning, morph targets, cloth) would need their trees updated per frame, which a full rebuild can't do at
frame rate (dragon2: 0.31 G cycles on 32 threads, about 0.1 s).

## Deforming meshes

Refit-capable mesh trees (BVH or BIH), or per-frame rebuilds with the faster builder. Only once deformable meshes exist.

- The flat KD-tree itself can be refitted: the traversers test its boxes, not split planes (`DynamicKDTree` relies on
  that). A facet that straddles splits is in several leaves, though, whose clipped boxes would have to grow to the whole
  facet.
- A BVH partitions objects: refitting the boxes bottom-up keeps it valid in O(n), and its quality degrades only with
  the growing overlap of the boxes. That is the standard tool for animation: Wald, Boulos and Shirley 2007, "Ray
  Tracing Deformable Scenes Using Dynamic Bounding Volume Hierarchies"; Kopta et al. 2012, "Fast, Effective BVH
  Updates for Animated Scenes" (refit plus tree rotations).
- The bounding interval hierarchy keeps KD-like split planes but can be refitted (Wächter and Keller 2006, "Instant Ray
  Tracing: The Bounding Interval Hierarchy").
- Faster rebuilds: binned SAH with parallel subtree construction (Shevtsov, Soupikov and Kapustin 2007, "Highly Parallel
  Fast KD-tree Construction for Interactive Ray Tracing of Dynamic Scenes"); an approximated SAH (Hunt, Mark and Stoll
  2006, "Fast kd-tree Construction with an Adaptive Error-Bounded Heuristic").

Requirement: an updated tree finds the same nearest and any hits as a fresh build (only `nodesVisited` may differ).

## Related backlog items

- `DONE/geometry-kdtree-updates.md`: the scene-level updates, the faster builds, the leaf sizes
- `DONE/flat-array-kdtree-nodes.md`: the flat layout, the wide nodes, the build time split
- `DONE/kdtree-leaf-packed-facets.md`: mesh leaves

## Key files

- `sources/raytracing/src/raytracing/geometry/partitioning/KDTreeBalancer.cpp` (`buildParameters`, `build`)
- `sources/raytracing/src/raytracing/geometry/partitioning/DynamicKDTree.cpp`
- `sources/raytracing/include/raytracing/geometry/partitioning/KDTreeRoot.h` (flat arrays, `buildWideNodes`)
