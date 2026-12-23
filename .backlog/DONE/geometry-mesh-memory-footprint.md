# Mesh memory footprint

A mesh takes 175 bytes per facet with the object SAH (347 before) and 349 where planes split the facets (531), in
two parts: sections 1 to 3 as the item stood first, section 4 its candidates left after them.

## Motivation

A loaded mesh keeps every stage of its set-up, per facet (single precision; twice that with
`VECTORIZATION_HIGH_PRECISION`):

| Member                                         | Bytes per facet       | Read by                                     |
|------------------------------------------------|-----------------------|---------------------------------------------|
| `facets` (three corners)                       | 48                    | hits (the vertex), `deform`, form lights    |
| `texCoords` (three `Float4`)                   | 48                    | hits                                        |
| `smoothNormals` (three `Float4`)               | 48                    | hits                                        |
| `planeNormals` (Havel's three planes)          | 48                    | `leafPlaneNormalBlocks`' source, `refit`    |
| `leafPlaneNormalBlocks` (the same, leaf order) | 48 to 150 (see below) | the leaf loops                              |
| `flatNormals`                                  | 16                    | hits, `computeNormals`                      |
| `weightedNormals` (three `Float4`)             | 48, deformed meshes   | `deform` only (freed after the set-up)      |
| `facetIndices`, `leafFacetIndices`             | 12 + 4 or more        | set-up, `deform`, the leaf loops            |
| the geometry nodes and the list of them        | 24 + 8                | the tree's build, hits (`node`)             |

Together about 300 bytes per facet plus the vertices and the tree (by the members' sizes, not measured): a mesh of
100000 facets takes about 30 MB, the Meshes scene's 33 meshes several hundred. Where planes split the facets (the
plane balancers), a facet lies in about three leaves and its planes are stored that often in
`leafPlaneNormalBlocks`. Found by the code review of 2026-12-22 (`code-review.md`, M5; its M3 and M4, the unused
`facetEdges`, 32 bytes per facet, and the nodes allocated one by one, are done).

Memory is also speed here: the leaf loops read the blocks, but each hit then reads `facets`, `texCoords`,
`smoothNormals` and `flatNormals` at the facet's index, four cache misses in arrays that are far apart.

## Scope

### 1. Measure first

- Bytes per facet by member for the meshes of `data/meshes` (`allocation_counter.cpp` in the benchmarks counts what
  `operator new` hands out), with the object SAH and with a plane balancer.
- Which members a render reads after the set-up, and which only `deform`, `setTreeBalancer` or the form lights
  (`formFacets`) read.

#### Resolution

`Mesh::getMemory()` (`MeshMemory`: the arrays' bytes by what they are for) and the benchmarks' `--only=memory`
(`mesh_memory_benchmarks.cpp`: each `--mesh`, OBJ files too, with the object SAH and with the brute force SAH's
planes; the bytes operator new handed out beside the members'). Before the change, bytes per facet:

| Mesh (facets)             | Balancer   | Leaves per facet | Allocated | Members | MB   |
|---------------------------|------------|------------------|-----------|---------|------|
| `teapot.off` (1452)       | object SAH | 1.0              | 334.1     | 349.0   | 0.5  |
| `teapot.off`              | planes     | 3.2              | 472.9     | 505.3   | 0.7  |
| `dragon2.off` (100400)    | object SAH | 1.0              | 330.8     | 346.8   | 31.7 |
| `dragon2.off`             | planes     | 3.5              | 494.7     | 530.7   | 47.4 |
| `fir_sapling.obj` (157402)| object SAH | 1.0              | 359.4     | 373.4   | 54.0 |
| `fir_sapling.obj`         | planes     | 3.0              | 489.9     | 519.7   | 73.5 |

(The members' sum is above the allocated bytes by the node lists, `nodes` and the tree's `leafGeometry`, 8 bytes per
facet and per leaf entry: their aligned allocator isn't operator new.) The dragon's 346.8 by member: the vertices and
their normals 16, `facetIndices` 16 (a `UInt3` is 16 bytes, not 12) and `facets` 48, what a hit reads 112
(`texCoords` 48, `smoothNormals` 48, `flatNormals` 16; 4 more for an OBJ file's material numbers), `planeNormals` 48,
the blocks 48 and `leafFacetIndices` 4 (165 to 182 with planes), the nodes 24 and their list 8, the tree 22.8 (76.6
with planes).

What reads which member after the set-up:

- A render: the tree and the blocks with `leafFacetIndices` (the leaf loops), per hit `texCoords`, `smoothNormals`,
  `flatNormals`, `nodes` (the hit's `node`) and `facetMaterials`. Not `facets` (the hit's point comes from the ray),
  not `planeNormals` (but in a mesh without a tree or a traverser, which tests facet by facet, and at a bound of a
  closed mesh's spans, `spanIntersection`), not the vertices' normals.
- `deform`: the vertices, `facetIndices`, `facets`, and all normals anew; the nodes (the tree's refit, through their
  facets).
- `setTreeBalancer`: `facets` (the nodes), `planeNormals` (the new blocks).
- The form lights and the scene model (`getFacets()`): `facets`. `findSpans`: `facets` for the watertight test near
  edges, `planeNormals` without a tree.

### 2. Candidates

- `planeNormals` beside `leafPlaneNormalBlocks`: with the object SAH (each facet in one leaf) the blocks could be the
  only copy, `refit` and `setTreeBalancer` writing them from the corners.
- `texCoords` and `smoothNormals` as two components and three components (`Float2`, `Float3`) instead of `Float4`
  per corner, or per vertex with the facet's indices where the mesh shares them (the loader smooths per shared
  vertex already). Check what the hit's interpolation costs with a gather against the three loads of today.
- `flatNormals` from `planeNormals`' first plane (the same normal, scaled).
- One record per facet for what a hit reads (corners, normals, texture coordinates side by side) instead of four
  arrays.

#### Resolution

- **One record per facet** (`FacetSurface`, 64 bytes, a cache line; 128 in double precision) in place of
  `texCoords`, `smoothNormals` and `flatNormals` (112): three `Float4` with a corner's smooth normal in x, y and z
  and its texture coordinate u in w, and one with the three v and the length of the facet's plane normal. `Float2`
  and `Float3` wouldn't have done it: they are stored as four components. The record holds the first corner's values
  and the other two's differences from them, the subtractions that `baryCenter` did per hit: the interpolation is
  two FMAs per vector, with the same bits.
- **The flat normal from the first plane**: the hit's lane of the block that the leaf's loop has just read (three
  values), divided by the length in the record: what `normalize3` of it gave. The hit's node is
  `&facetNodes[facet]`, without the list.
- **The planes in the blocks alone**, with any balancer: `planeNormals` is released after the set-up where the mesh
  has a tree and a traverser. `setTreeBalancer` computes them anew from the corners (`computePlanes`), a bound of
  the spans its facet's (`facetPlanes`: the same operations, the same bits); a mesh that tests facet by facet keeps
  them. A deformed mesh keeps them too (`deform` computes them every frame, and the blocks from them).
- **The set-up's other arrays** go the same way: the vertices' normals (16 bytes per vertex, read by nothing after
  it), the flat and smooth normals (`Mesh::setSurfaces`, which every builder ends with). `deform` writes the smooth
  normals into the records (`computeNormals`' `surfaces`), without an array or a pass of their own.

After the change, bytes per facet:

| Mesh              | Balancer   | Allocated | Members | MB   |
|-------------------|------------|-----------|---------|------|
| `teapot.off`      | object SAH | 229.9     | 245.0   | 0.3  |
| `teapot.off`      | planes     | 368.8     | 401.3   | 0.5  |
| `dragon2.off`     | object SAH | 226.8     | 242.8   | 21.7 |
| `dragon2.off`     | planes     | 390.7     | 426.7   | 37.4 |
| `fir_sapling.obj` | object SAH | 244.4     | 258.3   | 36.7 |
| `fir_sapling.obj` | planes     | 374.9     | 404.7   | 56.3 |

104 bytes per facet less (112 with an OBJ file's vertices): 30 % with the object SAH, 20 % with planes. The dragon's
242.8: the vertices 8, `facetIndices` and `facets` 64, the surfaces 64, the blocks and their indices 52, the nodes
32, the tree 22.8.

Not done: a record of 80 bytes with the flat normal in it (no division per hit) wasn't tried; the flat normals in
an array of their own beside the record (16 bytes more, two lines per hit) was no faster in the teapot and gave
half the dragon's gain.

### 3. Constraints

- The mesh benchmarks' cycles per ray (`mesh_benchmarks.cpp`, teapot and dragon, coherent and incoherent, nearest
  and any hit, spans) don't get worse; the three check renders stay byte-identical (the Showcase and the Cornell
  box's teapot are meshes).
- `deform`, `setTreeBalancer`, `isClosed`, `findSpans` and the form lights keep working: their tests pass.
- The performance review of `CLAUDE.md` applies.

#### Resolution

The mesh benchmarks, median "best" core cycles per ray of 7 alternating runs each (`--repetitions=31`; the
baseline's own medians scatter by 3 % between series, the teapot's nearest coherent 154 to 163):

| Query              | Teapot before | after | Dragon before | after |
|--------------------|---------------|-------|---------------|-------|
| nearest coherent   | 163.4         | 159.2 | 206.9         | 211.3 |
| any coherent       | 159.0         | 149.7 | 181.6         | 180.2 |
| spans coherent     | 373.5         | 371.1 | 580.0         | 580.8 |
| nearest incoherent | 450.2         | 446.0 | 410.6         | 391.0 |
| any incoherent     | 347.7         | 350.1 | 327.7         | 303.8 |
| spans incoherent   | 623.3         | 611.3 | 602.4         | 602.0 |

The dragon's incoherent rays, whose hits were four misses, take 5 to 7 % fewer cycles (-5.0 and -5.7 % in the
first series of the record, -4.8 and -7.3 % in this one); the others are within the scatter (the dragon's
nearest coherent -3.7 % in the first series, +2.1 % in the last). With the corners' values as they are in the record
(`baryCenter` subtracting per hit), the teapot's incoherent rays took 1 to 2 % more in two series; with the
differences stored, they don't. The hits and their checksums are the same.

The deformation benchmarks (`--only=deformations`, the median frame in M cycles, three alternating runs): with a pass
of its own that wrote the smooth normals into the records, the dragon's frames took 4.6 to 5.1 for 3.9 to 4.0; with
`computeNormals` writing them, bend 3.98 before and 4.10 after, noise 4.02 and 3.83, twist 4.06 and 4.12, wave 4.00
and 4.08, the teapot's 0.26 to 0.30 and 0.25 to 0.28. No ray hits something else than in a mesh with a new tree.

The Cornell box, Lighting and the Showcase are byte-identical with the same counters. Paired runs (both builds at
once, a thread each pinned to a P-core, swapped every round, 8 rounds; the CPU time of `Pass trace`, new per
before):

| Scene       | CPU time, new per before (min to max) | Before, s |
|-------------|---------------------------------------|-----------|
| Cornell box | 1.004 (0.957 to 1.038)                | 3.68      |
| Lighting    | 0.967 (0.946 to 1.033)                | 1.42      |
| Showcase    | 0.983 (0.959 to 1.014)                | 4.48      |
| Meshes      | 1.000 (0.935 to 1.050)                | 1.59      |
| Halloween   | 0.991 (0.984 to 1.003)                | 44.01     |
| Interior    | 0.991 (0.980 to 1.008)                | 37.08     |

All six images are byte-identical. No sampling profile was taken: the mesh benchmarks time the changed functions
(the leaf loops' hits) by themselves. The process's peak working set: the Meshes scene 398 MB before and 335 MB
after, the Interior scene 551 and 525 (its textures are most of it).

Tests: `Mesh_test`'s comparisons of a mesh with a tree against one that tests facet by facet (after loading, after
deformations, with other balancers, the leaves' blocks against the node loop) now compare the hits' surfaces too
(the flat normal bit for bit, the smooth normal and the texture coordinates within 1e-4), and
`meshWithATreeKeepsItsPlanesInItsLeavesAlone` checks what is kept and released (`getMemory()`), through
`setTreeBalancer` with planes, without a balancer, and after a deformation. All presets (release, clang-release,
high-precision) pass.

### 4. Further candidates

After the first part, 243 bytes per facet with the object SAH and 427 with planes:

- `facets` beside the vertices and `facetIndices` (64 bytes for what 16 tell): the corners are read by the nodes
  (the tree's build, its refit), `deform`, the spans' watertight test and `getFacets()` (form lights, the scene
  model's areas). The nodes could take their corners from the vertices by the indices; `getFacets()` would build
  them when asked.
- The nodes: a `MeshGeometryNode` per facet (a vtable pointer, the index, a pointer to the corners: 24 bytes), the
  list of pointers to them (8) and the tree's `leafGeometry` (8 per leaf entry), all for the balancers' and
  traversers' interface (`GeometryNode *`). A mesh's tree over facet indices would need none of them, and the hits'
  `node` (the origin's facet of the next ray) something else to name a facet by.
- `surfaces` per vertex with the facet's indices where the mesh shares its normals and texture coordinates (the
  loader smooths per shared vertex already; an OBJ file's are per corner, and a facet whose vertex normal lies more
  than 45 degrees off takes its flat one). Check what the hit's interpolation costs with a gather against the one
  cache line of today.
- The blocks where planes split the facets: 3 to 3.5 copies of a facet's planes (144 to 168 bytes). Blocks of
  indices into the planes per facet would be gathers in the leaf loops; the object SAH, the default, has one copy.
- A deformed mesh keeps what its normals are computed from between the frames (the vertices' normals, the flat and
  weighted normals, the planes: 112 bytes per facet and 16 per vertex).

#### Resolution

- **The corners from the vertices**: `facets` is gone (48 bytes). `facetCorners(vertices, indices)` gives a
  facet's corners where they are needed: the normals and planes (`computeNormals`, `computePlanes`), the texture
  coordinates, the watertight test, a span's bound, the nodes; `getFacets()` returns them by value (the form
  lights and the scene model's areas, once per light).
- **The nodes**: a `MeshGeometryNode` is 16 bytes, its vtable pointer and a pointer to the mesh's
  `MeshFacetSource` (the vertices, the indices and the nodes). Its index is its place among the nodes, its corners
  the vertices'. The list of pointers to the nodes is built for a tree's build (`listNodes`) and released after it
  where the mesh has a traverser; a mesh that tests facet by facet keeps it. `leafFacetIndices` is gone (4 bytes
  per leaf entry): an entry's facet is its node's place (`facetOfEntry`, read once per hit; kept, the benchmarks
  were within the same scatter: the dragon's incoherent rays -1.8 and -2.8 % against the first part with it, +1.1
  and -0.4 % without). The tree stays the balancers' and traversers' (`GeometryNode *`, 8 bytes per leaf entry in
  `leafGeometry`): a tree of the mesh's own over indices would be a second set of balancers and traversers for 8
  bytes more.
- **The surfaces per vertex: not built.** The values are per corner: a corner whose vertex normal lies more than
  45 degrees off its facet's takes the flat one, the spherical texture coordinates differ per facet at their seam,
  an OBJ file names both per corner. And a hit would read its facet's indices and three vertices' lines, far apart,
  for the one line of the first part, which gave the dragon's incoherent rays their 5 to 7 %: against the
  constraint.
- **The blocks where planes split the facets: as they are.** Indices into planes per facet would turn the leaf
  loops' nine loads per block into gathers, in the loop that takes most of a mesh's time; not measured. The object
  SAH, the default, has one copy, and the plane balancers' trees are slower by themselves (up to 27 % more cycles
  per ray, `sources/raytracing/CLAUDE.md`).
- **A deformed mesh keeps its arrays**: released after every frame (the vertices' normals, the flat and weighted
  normals, the planes), the dragon's median frame took 12.5 to 13.9 M cycles for 3.5 to 4.5 (three alternating
  runs; new pages every frame), the teapot's the same.

Bytes per facet now:

| Mesh              | Balancer   | Allocated | Members | MB   |
|-------------------|------------|-----------|---------|------|
| `teapot.off`      | object SAH | 169.8     | 177.0   | 0.2  |
| `teapot.off`      | planes     | 299.5     | 324.6   | 0.4  |
| `dragon2.off`     | object SAH | 166.8     | 174.8   | 16.0 |
| `dragon2.off`     | planes     | 320.7     | 348.7   | 30.7 |
| `fir_sapling.obj` | object SAH | 184.4     | 190.3   | 27.7 |
| `fir_sapling.obj` | planes     | 306.9     | 328.7   | 46.1 |

The dragon's 174.8: the surfaces 64, the blocks 48, the tree 22.8, the indices 16, the nodes 16, the vertices 8.
Half of what it was before the item (346.8), two thirds where planes split the facets.

The mesh benchmarks against the first part (7 alternating runs, `--repetitions=31`):

| Query              | Teapot before | after | Dragon before | after |
|--------------------|---------------|-------|---------------|-------|
| nearest coherent   | 155.8         | 158.8 | 210.3         | 209.6 |
| any coherent       | 152.6         | 157.1 | 177.2         | 177.8 |
| spans coherent     | 376.7         | 359.7 | 578.1         | 582.1 |
| nearest incoherent | 446.2         | 446.9 | 389.6         | 399.0 |
| any incoherent     | 344.5         | 350.6 | 308.9         | 311.4 |
| spans incoherent   | 617.5         | 620.6 | 602.8         | 612.4 |

Within the scatter of 3 % between series (a second series: -1.4 to +1.4 %). The tree's build takes the same (the
dragon's 117 M cycles; the nodes' corners come from the vertices there). The deformations' frames take a tenth
less, without the corners to write (the dragon's median frame in M cycles, three alternating runs: bend 3.97 to
4.82 before and 3.56 to 3.98 after, noise 3.78 to 4.03 and 3.65 to 4.05, twist 3.55 to 4.45 and 3.18 to 4.03, wave
3.72 to 4.18 and 3.33 to 3.55), no ray hits something else.

The Cornell box, Lighting and the Showcase byte-identical with the same counters. Paired runs against the first
part (8 rounds, as above):

| Scene       | CPU time, new per before (min to max) | Before, s |
|-------------|---------------------------------------|-----------|
| Cornell box | 1.013 (0.983 to 1.040)                | 3.70      |
| Lighting    | 0.989 (0.957 to 1.044)                | 1.43      |
| Showcase    | 0.984 (0.966 to 1.011)                | 4.48      |
| Meshes      | 0.976 (0.962 to 1.030)                | 1.60      |
| Halloween   | 0.998 (0.984 to 1.006)                | 45.03     |
| Interior    | 0.996 (0.985 to 1.013)                | 37.67     |

All six images byte-identical. The peak working set: the Meshes scene 296 MB (398 before the item), the Interior
scene 510 (551). No sampling profile, as above. All tests pass in release, clang-release and high-precision;
`meshWithATreeKeepsItsPlanesInItsLeavesAlone` also checks the indices, the nodes and the list of them.

## Key files

- `sources/raytracing/include/raytracing/geometry/forms/meshes/Mesh.h`, `FacetSurface.h`, `MeshMemory.h`,
  `MeshGeometryNode.h`, `MeshFacetSource.h`,
  `sources/raytracing/src/raytracing/geometry/forms/meshes/Mesh.cpp`, `FacetSurface.cpp`, `facets.cpp`
- `sources/benchmarks/src/mesh_memory_benchmarks.cpp`, `mesh_benchmarks.cpp`, `allocation_counter.cpp`

## Commits

- `fd24ca53` refactor: a mesh takes 243 bytes per facet instead of 347 (427 instead of 531 where planes split the
  facets): what a hit reads of its facet is one FacetSurface, a cache line (the first corner's smooth normal with its
  texture coordinate u in w and the other two corners' differences from it, the three v the same way, the length of
  the plane normal) in place of texCoords, smoothNormals and flatNormals; the flat normal is the first plane of the
  hit's lane in the leaf's block per that length, the node &facetNodes[facet]. The planes per facet are released after
  the set-up where the mesh has a tree and a traverser (the blocks are the only copy; setTreeBalancer and a span's
  bound compute them anew: computePlanes, facetPlanes), and so are the vertices' normals and the flat, smooth and
  weighted normals (Mesh::setSurfaces); deform writes the smooth normals into the surfaces (computeNormals' surfaces).
  Mesh::getMemory (MeshMemory) and the benchmarks' --only=memory (mesh_memory_benchmarks.cpp) measure the bytes per
  facet. The dragon's incoherent rays take 5 to 7 % fewer cycles, the other queries and the deformations are within
  the scatter; the Cornell box, Lighting, the Showcase, Meshes, Halloween and the Interior byte-identical, 0.97 to
  1.00 of the CPU time in paired runs; the Meshes scene's peak 335 MB for 398
- `4847e22f` refactor: a mesh takes 175 bytes per facet instead of 243 (349 instead of 427 where planes split the
  facets): the facets are the vertices and their indices alone (facetCorners; Mesh::facets is gone, getFacets() builds
  the corners when asked), a MeshGeometryNode is 16 bytes (a pointer to the mesh's MeshFacetSource: its vertices,
  indices and nodes; its index its place among the nodes, its corners the vertices'), the list of pointers to the
  nodes is built for a tree's build (listNodes) and kept only by a mesh that tests facet by facet, and a leaf entry's
  facet is its node's place (facetOfEntry) in place of leafFacetIndices. A deformation's frame takes a tenth less; the
  mesh benchmarks' rays within the scatter, the Cornell box, Lighting, the Showcase, Meshes, Halloween and the
  Interior byte-identical at 0.98 to 1.01 of the CPU time in paired runs; the Meshes scene's peak 296 MB for 335. A
  deformed mesh keeps its normals' arrays: released per frame, the dragon's frames took 3.5 times as long
