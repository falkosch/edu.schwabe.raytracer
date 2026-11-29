# Updating KD-trees for moving objects and animated scenes

## Motivation

Any move of an object or of an area light's glowing object rebuilds the whole scene-level KD-tree:
`SceneCompiler::apply` places the object and then calls `Scene::buildSceneGraph()`. That build runs the scene's
balancer (BruteForceSAH by default) over all finite objects, then flattens the tree and builds the wide nodes. The SAH
split search is nearly all of the build time: it sorts the node's geometry by its bounds at every node
(`SAHKDTreeBalancer::sweepFindBestSplit`; `DONE/flat-array-kdtree-nodes.md`, "Build time split"). During a drag this
happens once per frame (`Raytracer::enqueueWork` keeps only the latest model).

Known build times, from the logs' `Built KD-tree` lines:

| Tree              |     Elements | TSC cycles |
|-------------------|-------------:|-----------:|
| Cornell box scene |   10 objects |     ~4,000 |
| teapot mesh       |   1452 faces |    34-39 M |
| bunny_high mesh   |  69663 faces |      2.3 G |
| dragon2 mesh      | 100400 faces |      4.6 G |

The scene level of the Procedural scene (8000 objects) is not measured yet; a drag there rebuilds all of it per frame.

Rigid motion doesn't touch a mesh's own KD-tree: it lives in model space, and rays are transformed into it. Deforming
meshes (skinning, morph targets, cloth) would need their trees updated per frame, which a full rebuild can't do at
frame rate (dragon2: 4.6 G cycles, about 1.6 s).

Goal: interactive drags and, later, animated scenes (objects moving over time, keyframes) without rebuilding whole
trees per frame, without rendering a stale tree, and without losing traversal speed.

## Why KD-trees are harder to update than BVHs

- A KD-tree partitions space: its split planes are fixed positions, and an object that straddles a plane is referenced
  in every leaf it overlaps (`KDTreeRoot::leafGeometry`). Moving an object means removing its references from the
  leaves it left and inserting them into the leaves it entered. The planes don't follow the objects, so the tree's
  quality decays as objects move away from the positions it was split for.
- A BVH partitions objects: refitting the boxes bottom-up keeps it valid in O(n), and its quality degrades only with
  the growing overlap of the boxes. That is the standard tool for animation: Wald, Boulos and Shirley 2007, "Ray
  Tracing Deformable Scenes Using Dynamic Bounding Volume Hierarchies"; Kopta et al. 2012, "Fast, Effective BVH
  Updates for Animated Scenes" (refit plus tree rotations).
- The flat arrays (`DONE/flat-array-kdtree-nodes.md`: inner nodes depth-first, leaves as ranges into `leafGeometry`,
  `wideNodes` built from them) don't allow insertion in place: an incremental update needs slack per leaf, or a
  pointer tree kept between frames and flattened before each render (flattening is about 1 % of a build), followed by
  `buildWideNodes()`.

## Options to evaluate

1. **Measure first.** Scene-level rebuild time per drag frame for the Procedural, Showcase and Meshes scenes, and its
   share of a fast preview. This decides how urgent the rest is.
2. **Incremental KD-tree update** (scene level). Per moved object: traverse with its old bounds and remove its
   references, traverse with the new bounds and insert them. Split leaves that grow past the leaf limit locally with
   the balancer, collapse subtrees that run empty. Track the tree's SAH cost and rebuild fully once it grows past a
   threshold (e.g. 20-30 % over a fresh build).
3. **Two-level scene: static and moving objects.** Static objects stay in the full SAH tree. Moving objects (the
   dragged one, animated ones) go into a small separate structure, tested like the infinite objects are today, or a
   small tree rebuilt per frame. They merge back into the static tree when they stop. Cheap and robust where few
   objects move among many (interactive editing, most animations).
4. **Faster full rebuilds.** Presorted event lists for an O(N log N) SAH build instead of sorting at every node (Wald
   and Havran 2006, "On building fast kd-Trees for Ray Tracing, and on doing that in O(N log N)"); binned SAH with
   parallel subtree construction (Shevtsov, Soupikov and Kapustin 2007, "Highly Parallel Fast KD-tree Construction for
   Interactive Ray Tracing of Dynamic Scenes"); an approximated SAH (Hunt, Mark and Stoll 2006, "Fast kd-tree
   Construction with an Adaptive Error-Bounded Heuristic").
5. **A refittable hierarchy at the scene level**, with KD-trees kept for meshes: a BVH (refit and rotations, rebuilt
   every n frames; fast rebuilds: Lauterbach et al. 2009 "Fast BVH Construction on GPUs", Karras 2012 "Maximizing
   Parallelism in the Construction of BVHs, Octrees, and k-d Trees"), or the bounding interval hierarchy, which keeps
   KD-like split planes but can be refitted (Wächter and Keller 2006, "Instant Ray Tracing: The Bounding Interval
   Hierarchy"). Needs its own node layout and wide traversal next to `WideKDTreeTraverser`.
6. **Deforming meshes**: refit-capable mesh trees (BVH or BIH), or per-frame rebuilds with option 4. Only once
   deformable meshes exist.

## Requirements

- Same hits: an updated tree finds the same nearest and any hits as a fresh build (only `nodesVisited` may differ).
  Test it as the traverser tests do, with random rays against both trees after a series of moves.
- Updates run in the work item on the render worker, as the rebuilds do now. The compiler gets the whole model, so it
  has to find what moved: `apply` already compares each object's placement (its `moved` flag becomes a list of moved
  objects and emitters).
- The balancer choice keeps working (Config panel); a balancer change still rebuilds fully.
- A benchmark in `sources/benchmarks`: move k of n objects, then update versus rebuild, and the traversal cost after m
  updates versus a fresh build.

## Related backlog items

- `DONE/flat-array-kdtree-nodes.md`: the flat layout, the wide nodes, the build time split
- `DONE/kdtree-leaf-packed-facets.md`: mesh leaves
- `DONE/object-explorer.md`, `DONE/object-picking.md`: drags commit the model, the compiler rebuilds the scene graph

## Key files

- `sources/scenemodel/src/scenemodel/SceneCompiler.cpp` (`apply`: `moved` → `buildSceneGraph`)
- `sources/raytracing/src/raytracing/scene/Scene.cpp` (`buildSceneGraph`)
- `sources/raytracing/src/raytracing/geometry/partitioning/KDTreeBalancer.cpp` (`build`, `sort`)
- `sources/raytracing/src/raytracing/geometry/partitioning/treebalancer/SAHKDTreeBalancer.cpp`
- `sources/raytracing/include/raytracing/geometry/partitioning/KDTreeRoot.h` (flat arrays, `buildWideNodes`)
- `sources/raytracing/include/raytracing/geometry/partitioning/treetraverser/WideKDTreeTraverser.h`
