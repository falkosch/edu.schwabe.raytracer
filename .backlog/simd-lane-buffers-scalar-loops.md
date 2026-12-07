# Lane buffers, kind B: scalar loops over stored lanes

## Motivation

Of the 233 aligned scalar buffers surveyed 2026-12-07 (`simd-lane-buffers-read-by-index.md` has the survey and the
other kinds), 17 hold a vector that was stored so that a scalar loop can compare, sum, search or sort its lanes:
work that is vector code itself, or whose buffer at least isn't needed. The replacements are sketches that weren't
compiled: check each site.

## Scope

Paths under `sources/`.

### 1. Without a library addition

- `raytracing/src/raytracing/shading/BoxLightFaces.cpp:161, 163` `heights`, `halfExtents` (XMM): comparisons per
  axis in a loop over three axes. Masks instead: `beyond = abs(h) > e`, `sized = (yzxw(e) > zero) & (zxyw(e) >
  zero)`, the faces from `isNegative(beyond & sized)` and the emitting faces' bits; later reads `h[axis]`.
- `raytracing/src/raytracing/Raytracer.cpp:1771` `points[3][2][8]`: six `Float8` stored and permuted by the
  constant `AxisRows = {2, 2, 0, 1, 2, 2, 0, 1}` into `xis` (kind C, line 1778, which goes with it): a fixed
  permutation of the vectors' halves by swizzled blends and `Float8(lower, upper)`.
- `raytracing/src/raytracing/shading/FormLightGeometry.cpp:111-112` `placesX`, `placesY`: scalar arithmetic per
  lane with a `std::sqrt`: `place = xiX * Float8(count); root = sqrt(clamp(place - floor(place), zero, one))`; the
  facet's lookup by index stays per lane.
- `vectorization/src/vectorization/functions/shift.cpp:12, 64, 117, 118` `va`, `vb`: the SSE 4.2 fallback of the
  32-bit shifts by a count per lane stores both operands and shifts scalars. Four shifts by a count register
  (`_mm_sll_epi32`, `_mm_srl_epi32`, `_mm_sra_epi32`, each with one lane's count in the low quadword) merged by
  `_mm_blend_epi16`, or the scheme the file has for 16-bit lanes (the count clamped, shifts by 1, 2, 4, 8, 16
  blended by the count's bits). The 64-bit fallbacks in the file (171, 223, 273-274, 293) are the same pattern;
  the AVX level keeps its split into halves.
- Only the buffer goes, the loop keeps its order of additions: `BoxLightFaces.cpp:306, 325` `areas`, `edgeTerms`
  (sums per face; `Float8` blocks read `[i / 8][i % 8]`), `FacetEmitter.cpp:314` `light` (a running sum into
  `View::starts`, cut lanes patched: `light[lane] = clippedLight(...)`).

### 2. With one

- `raytracing/src/raytracing/geometry/forms/meshes/Mesh.cpp:183` `distances`: the nearest hit lane by scalar
  compares over the hit bits, the first of equal ones. `d = select(hitMask, detT / determinant,
  Infinity<Float8>())`, then `std::countr_zero(isNegative(d == minv(d)))` (not `argmin`, which takes the highest
  equal lane). `FacetBlockTest::hits` is a bit mask: `intersectionsHavel` has to give the lane mask too, or the
  library a mask from bits. `DONE/simd-scalar-hot-paths.md` measured this loop: use the mesh benchmark.

### 3. Scalar walks that stay, without their buffers

- `raytracing/src/raytracing/geometry/forms/tube_spans.cpp:28` `distances[16]`: a filter of the finite crossings,
  an insertion sort (an entry before an exit at the same distance) and a walk over the states. Read the lanes of the
  two `Float8` by the bits of `isNegative(crossings < Infinity<Float8>())`; a sort in lanes would need a sorting
  network and a compaction.
- `raytracing/src/raytracing/shading/SpotLightPatch.cpp:1326-1327` `alongs`, `acrosses` (64 each): the input of
  `convexHull` (an index sort and a chain walk): `Float8` blocks read `[i / 8][i % 8]`.
- `shading/src/shading/RandomWalkMedium.cpp:80` `picks`: a running sum with an early exit: `lanePicks[lane]`. A
  prefix sum in lanes changes the order of additions and may pick another wavelength.

## Constraints

- Those of `simd-lane-buffers-read-by-index.md`: byte-identical renders where the order of operations stays,
  measured, nothing slower.
- A sum per face by `horizontalSum`, or a prefix sum in lanes, rounds differently: only where that is accepted.
- `shift.cpp` is the library: all three intrinsics levels, with the tests of the shifts' edge counts (32 and more).

## Key files

- `sources/raytracing/src/raytracing/shading/BoxLightFaces.cpp`, `geometry/forms/meshes/Mesh.cpp`,
  `sources/primitives/src/primitives/FacetBlockTest.cpp`
- `sources/vectorization/src/vectorization/functions/shift.cpp`
