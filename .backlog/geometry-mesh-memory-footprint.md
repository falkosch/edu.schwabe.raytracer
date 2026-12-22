# Mesh memory footprint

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

### 2. Candidates

- `planeNormals` beside `leafPlaneNormalBlocks`: with the object SAH (each facet in one leaf) the blocks could be the
  only copy, `refit` and `setTreeBalancer` writing them from the corners.
- `texCoords` and `smoothNormals` as two components and three components (`Float2`, `Float3`) instead of `Float4`
  per corner, or per vertex with the facet's indices where the mesh shares them (the loader smooths per shared
  vertex already). Check what the hit's interpolation costs with a gather against the three loads of today.
- `flatNormals` from `planeNormals`' first plane (the same normal, scaled).
- One record per facet for what a hit reads (corners, normals, texture coordinates side by side) instead of four
  arrays.

### 3. Constraints

- The mesh benchmarks' cycles per ray (`mesh_benchmarks.cpp`, teapot and dragon, coherent and incoherent, nearest
  and any hit, spans) don't get worse; the three check renders stay byte-identical (the Showcase and the Cornell
  box's teapot are meshes).
- `deform`, `setTreeBalancer`, `isClosed`, `findSpans` and the form lights keep working: their tests pass.
- The performance review of `CLAUDE.md` applies.

## Key files

- `sources/raytracing/include/raytracing/geometry/forms/meshes/Mesh.h`,
  `sources/raytracing/src/raytracing/geometry/forms/meshes/Mesh.cpp`, `facets.cpp`
- `sources/primitives` (`FacetLanes`, `FacetNormalsBlock`, `Facet`, `FacetNormals`)
- `sources/benchmarks/src/mesh_benchmarks.cpp`, `allocation_counter.cpp`
