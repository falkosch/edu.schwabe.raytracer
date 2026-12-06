# Updating KD-trees for moving objects and animated scenes

Moved from `.backlog/geometry-kdtree-updates.md`. The scene's balancer followed in
`DONE/geometry-scene-tree-object-sah.md`.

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

## Requirements

- Same hits: an updated tree finds the same nearest and any hits as a fresh build (only `nodesVisited` may differ).
  Test it as the traverser tests do, with random rays against both trees after a series of moves.
- Updates run in the work item on the render worker, as the rebuilds do now. The compiler gets the whole model, so it
  has to find what moved: `apply` already compares each object's placement (its `moved` flag becomes a list of moved
  objects and emitters).
- The balancer choice keeps working (Config panel); a balancer change still rebuilds fully.
- A benchmark in `sources/benchmarks`: move k of n objects, then update versus rebuild, and the traversal cost after m
  updates versus a fresh build.

## Resolution

### 1. Measured first

Release build, i9-14900KF (TSC 3.187 GHz), the scene-level build before the change:

| Scene       | Finite objects | TSC cycles |   Time |
|-------------|---------------:|-----------:|-------:|
| Showcase    |              7 |       ~7 k |  ~2 us |
| Cornell box |             13 |       ~5 k |  ~2 us |
| Meshes      |             33 |     ~127 k | ~40 us |
| Procedural  |           8000 |     ~113 M | ~36 ms |

In Procedural that is 0.4 % of its fast preview (9.8 s). Today's scenes don't need updates; they are for scenes of many
objects that render fast, and for animations. The mesh trees' builds (seconds at load) were worth more.

### 4. Faster full builds (done)

- `SAHKDTreeBalancer` computes the geometry's boxes once per node, sorts indices by integer keys (`IndexedValue`,
  `sortByValue`: a stable LSD radix sort with 11-bit digits from 512 values on, `stable_sort` below) and sweeps them.
- `KDTreeBalancer::build` builds level by level, the nodes of a level in parallel (MSVC's OpenMP 2.0 has no tasks),
  small subtrees at once by one thread; below 1024 geometry nodes on one thread.
- The trees are the same as before, node by node: compared for 6 balancers, 5 meshes and 15 scenes (120 trees). They
  don't depend on the number of threads (`threadsBuildTheSameTreeTogether`).
- BruteForceSAH, TSC cycles:

  | Tree             | Before |  After | Speedup |
  |------------------|-------:|-------:|--------:|
  | teapot           |   35 M |  5.0 M |    6.9x |
  | chair            |  877 M |   68 M |   12.9x |
  | bunny_high       | 2.54 G | 0.18 G |   14.4x |
  | cup_fluted       | 2.69 G | 0.17 G |   16.2x |
  | dragon2          | 4.69 G | 0.31 G |   15.1x |
  | Procedural scene |  113 M |  ~30 M |   ~3.8x |

  With one thread the meshes build about 3 to 4 times as fast as before.
- The check renders (Cornell box, Lighting, Showcase) were byte-identical with the same counters (before the smaller
  leaves below); Showcase is loaded after 0.6 s instead of 2.7 s.
- Presorted event lists, binning and an approximated SAH weren't needed for this and would change the trees.

### 2. Incremental update (done)

"Why KD-trees are harder to update than BVHs" above is wrong in one point: the flat tree stores its children's boxes,
not the split planes, and the traversers test the boxes. So the tree stays valid when the boxes overlap and follows
moved objects like a bounding volume hierarchy.

- `DynamicKDTree` keeps the pointer tree between frames. Per moved object it removes the object's references (found by
  the box the tree knows), shrinks the boxes above, collapses leaves that ran empty and puts the object back, whole,
  where it raises the tree's SAH cost the least: as a leaf beside any node or into a leaf (branch and bound, Bittner et
  al. 2013, "Fast Insertion-Based Optimization of Bounding Volume Hierarchies"). Then it flattens the tree.
- The balancer builds anew where the cost exceeds 1.25 times that of the last build (`RebuildCostRatio`; absolute or per
  the root's area, whichever is larger), or where an insertion could exceed `KDTreeRoot::MaxDepth`.
- `SceneCompiler::apply` collects the moved objects and emitters and calls `Scene::updateSceneGraph(moved)`. A balancer
  change still builds anew.
- Tests: `DynamicKDTree_test` (random rays against testing every object after series of moves, naive and wide traversal,
  both triggers of a rebuild), `sort_by_value_test`, `SceneCompilerTest::sceneGraphFollowsMovedObjectsAndLights`.

`benchmarks --only=scenes` (8000 objects, leaves of up to 2 objects, 100 updates each, M TSC cycles; the rays
incoherent, nearest hits):

| Moved per frame | Update | Build | Nodes/ray updated | Nodes/ray built | Cycles/ray updated | Cycles/ray built |
|-----------------|-------:|------:|------------------:|----------------:|-------------------:|-----------------:|
| 1, drift        |    2.6 |    63 |              9.06 |            9.08 |               2202 |             2300 |
| 1, jump         |    3.0 |    64 |              9.07 |            9.03 |               2253 |             2132 |
| 1 %, drift      |    3.6 |    55 |              9.64 |            9.23 |               2375 |             2335 |
| 1 %, jump       |    3.2 |    56 |             10.05 |            9.25 |               2270 |             2244 |
| 10 %, drift     |    7.7 |    50 |             10.11 |            9.69 |               2137 |             2205 |
| 10 %, jump      |    7.8 |    48 |             10.43 |            9.65 |               2164 |             2360 |
| all, drift      |   42.0 |    65 |             14.49 |           13.73 |               1784 |             3291 |
| all, jump       |   46.4 |    70 |             14.98 |           13.82 |               1941 |             3613 |

- The rays hit the same in both trees. 4 of the 800 updates built the tree anew as its cost had grown too much.
- With everything moving, an update is still faster than a build on 32 threads, and its tree takes about 60 % of the
  cycles per ray. So no rule builds anew by the share of moved objects.
- 2 to 3 M cycles of each update don't depend on what moved: the cost's sum over the tree and its flattening.

### Smaller leaves in scene-level trees (done)

`KDTreeBalancer::buildParameters` stops at leaves of 16 geometry nodes, for meshes (blocks of 8 facets per test) and so
far for scenes alike. A scene's leaf tests its objects one by one, each with a ray transformed into the object's space,
so smaller leaves pay there. Duration of the fast preview (512x512, median of 9 alternating runs, 3 for Procedural and
Meshes, seconds) by the leaf size of scene-level trees only:

| Scene       |    16 |     8 |     4 |     2 |     1 |
|-------------|------:|------:|------:|------:|------:|
| Cornell box | 1.112 | 1.102 | 1.138 | 1.122 | 1.105 |
| Lighting    | 0.432 | 0.429 | 0.424 | 0.381 | 0.386 |
| Showcase    | 1.116 | 1.194 | 0.918 | 0.967 | 0.978 |
| Meshes      | 0.399 | 0.314 | 0.317 | 0.304 | 0.302 |
| Procedural  |  9.48 |  7.88 |  6.67 |  6.03 |  6.22 |

- `DynamicKDTree::MaxLeafSize` is 2: Procedural renders 36 % faster, Meshes 24 %, Showcase 13 %, Lighting 12 %, Cornell
  box the same within its noise. Leaves of 1 object render no faster, and the benchmark's tree takes 87 instead of 63 M
  cycles to build.
- The images: Lighting is byte-identical, Cornell box differs in 252 pixels by at most 2 of 255, Showcase in 146 pixels,
  18 of them by more than 2 (around the glass dragon). The cause is the order in which a ray meets the objects:
  `SceneObject` moves the origin of a ray that starts on it by a fraction of the ray's reach, which a hit on another
  object shortens (fixed since: `DONE/geometry-self-occlusion-reach.md`).
- Checked against testing all objects without a tree (Cornell box, Lighting, Showcase, Meshes; 14.5 M nearest and 41.7 M
  any-hit queries of the fast previews): apart from the object a ray starts on, every nearest hit is the same with
  leaves of 2 and of 16 objects. Of the any-hit queries, one axis-aligned ray in Meshes misses with leaves of 2
  (fixed since: `DONE/geometry-kdtree-axis-aligned-rays.md`).
- `nodesVisited` grows (Cornell box 26 to 43 M, its root was a single leaf); the new baseline is in `CLAUDE.md`.

### 3. Static and moving objects apart, 5. a refittable hierarchy (not needed)

An update costs about 4 % of a build where one object moves, and the tree keeps its quality, so a second structure for
moving objects, which every ray would test, has nothing left to gain. The updated KD-tree already is the refittable
hierarchy, with the layout and the traversers there are.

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

### Resolution

There was no deformable mesh, so this adds the engine's part: `Mesh::deform(positions)` takes new vertex positions and
brings the bounds, the normals and the KD-tree along. Nothing in the app moves vertices yet (skinning, morph targets).

**A refittable tree in the layout there is.** `ObjectSAHKDTreeBalancer` splits the facets at their boxes' centers
instead of space (Wald et al. 2007, with the exhaustive sweep over the three axes), each facet whole in one leaf. The
traversers test boxes, so nothing else changes. Plane-split trees can't be refitted: they hold each facet in 2.6 to 3.8
leaves, whose boxes would grow from the facet's parts to the whole, and rays take 1.2 to 7.6 times as long.

The new trees are the better ones at rest, too, so they are the meshes' default now (best core cycles/ray; nearest
coherent / any coherent / nearest incoherent / any incoherent):

| Mesh       | BruteForceSAH          | ObjectSAH             | Nodes          | Build, TSC cycles |
|------------|------------------------|-----------------------|----------------|-------------------|
| teapot     | 251 / 224 / 612 / 447  | 204 / 193 / 519 / 417 | 763 -> 261     | 11 M -> 4.2 M     |
| chair      | 279 / 233 / 603 / 450  | 210 / 200 / 458 / 400 | 13481 -> 4443  | 68 M -> 27 M      |
| bunny_high | 377 / 320 / 1196 / 870 | 331 / 311 / 872 / 718 | 29875 -> 12423 | 178 M -> 64 M     |
| dragon2    | 263 / 225 / 525 / 432  | 251 / 219 / 445 / 360 | 58427 -> 18261 | 321 M -> 114 M    |

(The builds as logged while the app loads, chair's from the benchmarks.) Leaves of 8, 12 and 16 facets take the same
time, leaves of 4 longer.

**When to build anew.** Measured with 7 deformations of 3 meshes by 7 amounts, refitted trees against new ones:

- The SAH cost per the root box's area tells where a deformation breaks the tree up: at 1.25 times that of the last
  build, rays take up to about 30 % longer than with a new tree. The absolute cost also grows as the mesh does, which
  costs nothing (scaled to twice the size: 4 times the cost, the same cycles); per the facets' box areas it hardly
  moves.
- The cost alone isn't enough. A tree built at the extreme gets cheaper as the mesh returns and can still be far worse
  than a new one (dragon2 crumpled and smoothed again: 0.21 times the cost, 8 times the cycles). So `deform` also builds
  anew after 32 refits, which spreads a build over as many frames.

**Frames** (`benchmarks --only=deformations`: 64 frames to the extreme and back, 4 motions; M TSC cycles per frame,
builds included in the mean):

| Mesh       | Median    | Mean       | New tree alone | New trees in 64 frames |
|------------|----------:|-----------:|---------------:|-----------------------:|
| teapot     | 0.33-0.36 |   0.4-0.5  |        2.6-3.7 |                    1-4 |
| chair      | 1.1-1.2   |   1.6-2.6  |          25-29 |                    1-4 |
| bunny_high | 2.9-3.3   |   4.7-6.8  |          67-78 |                    2-4 |
| dragon2    | 5.0-5.2   |   8.0-13.3 |         94-107 |                    2-6 |

A dragon2 frame takes 1.6 ms instead of about 0.1 s. Rays mostly take at most 10 % longer than in a new tree, 30 % at
worst. None of the 262144 rays per mesh and checkpoint hit something else. In the experiments with larger amounts, one
ray at chair (waves) hit a facet 2 ulp behind the one that a new tree and testing all facets find.

- Most of a frame went into two things besides the tree: the memory for the facets' weighted normals (allocated per
  frame, kept now) and the serial filling of the leaves' blocks (parallel and by transposing now); 14 to 5 M cycles.
- A frame that builds anew still takes a build (dragon2: 0.03 s). Tree rotations (Kopta et al. 2012) would avoid some.
- `Scene::updateSceneGraph` and `buildSceneGraph` take the bounds of the objects anew, so a deformed mesh's objects
  count as moved.
- Tests: `Balancer_test` (each node in one leaf, flat and coincident geometry, the same tree for any number of threads,
  `refit`, `cost`), `Mesh_test` (hits against testing every facet, when it refits and when it builds, normals, facets
  without area), `DynamicKDTreeTest::sceneGraphFollowsADeformedMesh`.
- The check renders (Cornell box, Lighting, Showcase) are byte-identical with the same counters but `nodesVisited`
  (Cornell box 41.4 to 40.9 M, Showcase 99.8 to 97.9 M); they take as long or up to 5 % less.
- Not needed: a bounding interval hierarchy, binned or approximated SAH.

## Commits

- `74c081c` feat: update the scene's KD-tree for moved objects, build trees faster
- `a1a7697` feat: deform meshes and refit their KD-trees
