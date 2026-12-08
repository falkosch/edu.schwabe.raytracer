# Lane buffers, kind B: scalar loops over stored lanes

## Motivation

Of the 233 aligned scalar buffers surveyed 2026-12-07 (`simd-lane-buffers-read-by-index.md` has the survey and the
other kinds), 17 hold a vector that was stored so that a scalar loop can compare, sum, search or sort its lanes:
work that is vector code itself, or whose buffer at least isn't needed. The replacements are sketches that weren't
compiled: check each site. `DONE/simd-lane-buffers-scalar-loops.md` has the sites that are done; open are the
library's shifts, the mesh's nearest lane and the convex hull's input.

## Scope

Paths under `sources/`.

### 1. Without a library addition

- `vectorization/src/vectorization/functions/shift.cpp:12, 64, 117, 118` `va`, `vb`: the SSE 4.2 fallback of the
  32-bit shifts by a count per lane stores both operands and shifts scalars. Four shifts by a count register
  (`_mm_sll_epi32`, `_mm_srl_epi32`, `_mm_sra_epi32`, each with one lane's count in the low quadword) merged by
  `_mm_blend_epi16`, or the scheme the file has for 16-bit lanes (the count clamped, shifts by 1, 2, 4, 8, 16
  blended by the count's bits). The 64-bit fallbacks in the file (171, 223, 273-274, 293) are the same pattern;
  the AVX level keeps its split into halves.

### 2. With one

- `raytracing/src/raytracing/geometry/forms/meshes/Mesh.cpp:183` `distances`: the nearest hit lane by scalar
  compares over the hit bits, the first of equal ones. `d = select(hitMask, detT / determinant,
  Infinity<Float8>())`, then `std::countr_zero(isNegative(d == minv(d)))` (not `argmin`, which takes the highest
  equal lane). `FacetBlockTest::hits` is a bit mask: `intersectionsHavel` has to give the lane mask too, or the
  library a mask from bits. `DONE/simd-scalar-hot-paths.md` measured this loop: use the mesh benchmark. The buffer
  is gone (`distances` is the `Float8`, read `distances[lane]`); the scalar search over the hit bits stays.

### 3. Scalar walks that stay, without their buffers

- `raytracing/src/raytracing/shading/SpotLightPatch.cpp:1323-1324` `alongs`, `acrosses` (64 each): the input of
  `convexHull` (an index sort and a chain walk): `Float8` blocks read `[i / 8][i % 8]`. `convexHull` takes
  `const Float*` and its sort and chain read both arrays by index: it goes with the polygon type of
  `simd-lane-buffers-block-tables.md`.

## Open points

- `shift.cpp`'s fallbacks compile only below the AVX2 level, which no preset builds: a change there needs a build of
  the SSE 4.2 and AVX levels to compile and test it.

## Constraints

- Those of `simd-lane-buffers-read-by-index.md`: byte-identical renders where the order of operations stays,
  measured, nothing slower.
- A sum per face by `horizontalSum`, or a prefix sum in lanes, rounds differently: only where that is accepted.
- `shift.cpp` is the library: all three intrinsics levels, with the tests of the shifts' edge counts (32 and more).

## Key files

- `sources/raytracing/src/raytracing/geometry/forms/meshes/Mesh.cpp`,
  `sources/primitives/src/primitives/FacetBlockTest.cpp`, `sources/raytracing/src/raytracing/shading/SpotLightPatch.cpp`
- `sources/vectorization/src/vectorization/functions/shift.cpp`
