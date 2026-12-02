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

## Key files

- `sources/raytracing/src/raytracing/geometry/partitioning/DynamicKDTree.cpp`
- `sources/raytracing/src/raytracing/geometry/partitioning/treebalancer/ObjectSAHKDTreeBalancer.cpp`
- `sources/raytracerui/src/main.cpp`
