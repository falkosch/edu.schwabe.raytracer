# Object SAH for the scene's KD-tree

## Motivation

`ObjectSAHKDTreeBalancer` (each node whole in one leaf) became the meshes' default, see
`DONE/geometry-kdtree-updates.md`. The scene's tree is still built by `BruteForceSAHKDTreeBalancer`, which splits space.
The scene benchmark (`benchmarks --only=scenes`, 8000 objects, 100 updates each) with the two balancers, TSC cycles:

| Moved per frame | Update, M   | Build, M  | Cycles/ray updated | Cycles/ray built | Nodes/ray built |
|-----------------|------------:|----------:|-------------------:|-----------------:|----------------:|
| 1, drift        |  3.2 -> 1.2 |  69 -> 23 |       2144 -> 1564 |     2259 -> 1472 |    9.08 -> 7.64 |
| 1, jump         |  3.1 -> 1.1 |  69 -> 21 |       2441 -> 1555 |     2239 -> 1496 |    9.03 -> 7.63 |
| 1 %, drift      |  4.1 -> 1.6 |  63 -> 20 |       2450 -> 1637 |     2251 -> 1781 |    9.23 -> 8.30 |
| 1 %, jump       |  3.5 -> 1.7 |  62 -> 21 |       2177 -> 1706 |     2367 -> 1628 |    9.25 -> 8.18 |
| 10 %, drift     |  8.8 -> 6.2 |  57 -> 18 |       2249 -> 1796 |     2456 -> 1900 |    9.69 -> 9.37 |
| 10 %, jump      |  7.4 -> 5.9 |  58 -> 18 |       2242 -> 1901 |     2415 -> 1981 |    9.65 -> 9.32 |
| all, drift      |    49 -> 45 |  71 -> 18 |       2136 -> 1848 |     3404 -> 2312 |  13.73 -> 13.07 |
| all, jump       |    65 -> 52 |  77 -> 17 |       2091 -> 1905 |     3522 -> 2485 |  13.82 -> 13.06 |

## To do

- Make it the scene's default (`main.cpp`, `SceneSession`'s `TreeBalancerChoice`, the benchmark) and check the renders
  of small scenes: their objects overlap more than the benchmark's grid.
- With everything moving, an update would take 3 times as long as a build, though its tree is still the faster one.
  Decide whether `DynamicKDTree` should refit or build anew from some share of moved objects on
  (`KDTreeRoot::refit()` exists).
- `SceneCompiler`'s spot housings (`Mesh::buildLoftMesh`) still use the brute-force SAH balancer, too.

### Resolution

- The object SAH is the scene's default: `main.cpp`, `TreeBalancerChoice` (kind 6, what `SceneSession` builds scenes
  with and the Config panel shows), the scene benchmark and the fixtures of `raytracerui`'s tests; `SceneCompiler`'s
  loft housings take it too.
- Small scenes, 5 alternating renders each, median (duration, CPU time, KD-tree nodes visited):

  | Scene       | Brute-force SAH         | Object SAH              |
  |-------------|-------------------------|-------------------------|
  | Cornell box | 1.08 s, 23.8 s, 40.9 M  | 0.68 s, 14.8 s, 74.2 M  |
  | Lighting    | 0.39 s, 7.8 s, 20.5 M   | 0.37 s, 8.0 s, 20.5 M   |
  | Showcase    | 1.12 s, 15.9 s, 97.9 M  | 0.93 s, 16.2 s, 84.7 M  |

  The Cornell box's tree gets deeper (depth 8, 17 nodes, was 4 and 9) and its rays visit more nodes, but planes had
  split its walls into many leaves, where rays tested them again and again (14 M rays missed the root's box, now 10).
  Lighting's tree is the same (3 nodes), its image and counters too. Spots (loft housings) renders byte-identical.
- The images: Lighting byte-identical; Showcase differs in 3 pixels by one level; the Cornell box in the pixels along
  the edges where its walls meet (3585 pixels, 235 by more than 8 levels): rays through an edge hit both walls at
  exactly the same distance, and the wall tested first has the hit, which depends on the tree. Neither is more right;
  the counters differ accordingly (4387352 secondary rays, were 4385942).
- Updates: `DynamicKDTree::update` builds the tree anew where more than `RebuildMovedShare` (a quarter) of its
  geometry moved at once (by its boxes: geometry that stayed doesn't count). The scene benchmark with the object SAH,
  M cycles: an update of 1 % 1.7 to 2.0, of 10 % 5 to 7, of 25 % 12 to 13, of all 59 to 61 before and 18 to 19 now (a
  build takes 15 to 20), and the rays visit 13.07 nodes in the built tree, 14.2 to 14.9 in the one updated for all. No
  refit: a build is cheap enough and its tree doesn't degrade (the benchmark's 25 % scenarios are new).
- Tests: `DynamicKDTree_test` (`buildsAnewWhereMuchMovedAtOnce`; the tests of a tree that got too expensive or too
  deep move a fifth or a quarter at a time, so that they still reach those rules). Release and high-precision pass.

## Key files

- `sources/raytracing/src/raytracing/geometry/partitioning/DynamicKDTree.cpp`
- `sources/raytracing/src/raytracing/geometry/partitioning/treebalancer/ObjectSAHKDTreeBalancer.cpp`
- `sources/raytracerui/src/main.cpp`

## Commits

- `8683feb` feat: the object SAH builds the scene's KD-tree, built anew where much of the scene moved at once
