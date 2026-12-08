# Lane buffers, kind B: scalar loops over stored lanes

## Motivation

Of the 233 aligned scalar buffers surveyed 2026-12-07 (`simd-lane-buffers-read-by-index.md` has the survey and the
other kinds), 17 hold a vector that was stored so that a scalar loop can compare, sum, search or sort its lanes:
work that is vector code itself, or whose buffer at least isn't needed. The replacements are sketches that weren't
compiled: check each site. `DONE/simd-lane-buffers-scalar-loops.md` has the sites that are done; open is the
mesh's nearest lane.

## Scope

Paths under `sources/`.

### With a library addition

- `raytracing/src/raytracing/geometry/forms/meshes/Mesh.cpp:183` `distances`: the nearest hit lane by scalar
  compares over the hit bits, the first of equal ones. `d = select(hitMask, detT / determinant,
  Infinity<Float8>())`, then `std::countr_zero(isNegative(d == minv(d)))` (not `argmin`, which takes the highest
  equal lane). `FacetBlockTest::hits` is a bit mask: `intersectionsHavel` has to give the lane mask too, or the
  library a mask from bits. `DONE/simd-scalar-hot-paths.md` measured this loop: use the mesh benchmark. The buffer
  is gone (`distances` is the `Float8`, read `distances[lane]`); the scalar search over the hit bits stays.

## Constraints

- Those of `simd-lane-buffers-read-by-index.md`: byte-identical renders where the order of operations stays,
  measured, nothing slower.
- A sum per face by `horizontalSum`, or a prefix sum in lanes, rounds differently: only where that is accepted.

## Key files

- `sources/raytracing/src/raytracing/geometry/forms/meshes/Mesh.cpp`,
  `sources/primitives/src/primitives/FacetBlockTest.cpp`
