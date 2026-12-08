# Lane buffers, kind B: scalar loops over stored lanes

The whole item, moved in two parts.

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
- Only the buffer goes, the loop keeps its order of additions: `BoxLightFaces.cpp:306, 325` `areas`, `edgeTerms`
  (sums per face; `Float8` blocks read `[i / 8][i % 8]`), `FacetEmitter.cpp:314` `light` (a running sum into
  `View::starts`, cut lanes patched: `light[lane] = clippedLight(...)`).

### 3. Scalar walks that stay, without their buffers

- `raytracing/src/raytracing/geometry/forms/tube_spans.cpp:28` `distances[16]`: a filter of the finite crossings,
  an insertion sort (an entry before an exit at the same distance) and a walk over the states. Read the lanes of the
  two `Float8` by the bits of `isNegative(crossings < Infinity<Float8>())`; a sort in lanes would need a sorting
  network and a compaction.
- `shading/src/shading/RandomWalkMedium.cpp:80` `picks`: a running sum with an early exit: `lanePicks[lane]`. A
  prefix sum in lanes changes the order of additions and may pick another wavelength.

### Resolution

- `BoxLightFaces`: `heights` and the light's `halfExtents` stay `Float4`s. One mask over the axes,
  `~(abs(heights) <= halfExtents) & (yzxw(halfExtents) > zero) & (zxyw(halfExtents) > zero)` (the complement of the
  old test, not `>`: the same for NaN), and the sides `heights > zero`, both as bits; the emitting faces' bits stay
  a scalar test per axis. `areas` and `edgeTerms` are `Float8` blocks read `[i / 8][i % 8]`.
- `Raytracer::traceSubsurface`: `inAxisLanes` builds each coordinate's `Float8` from the lower halves of the three
  sequences' points: `xy_xy(first, second)`, then `swizzledBlend2x2<0, 1, 0, 2>` and `<2, 3, 1, 3>` with the
  normal's points as the halves. `points` and `xis` are gone.
- `FormLightGeometry`'s `escapingArea`: the facets' indices (`min(floor(places), count - 1)`), the roots and the
  two edges' weights in lanes, the facets one by one. `floor` equals the truncation of the non-negative places, and
  the products are the scalar ones.
- `FacetEmitter::viewFrom`: `light` is a `Float8`, the cut lanes written by `light[lane]`.
- `tube_spans.cpp`: the walk reads `crossings[lane]` and `moreCrossings[lane - Lanes]` in the old order (by the
  lane's index, not by a mask's bits: the order of the insertion sort stays).
- `RandomWalkMedium::pickLane` reads `lanePicks[lane]`.

### Verification

- The six test DLLs in `release`, `high-precision` and `clang-release`: 3770 / 128 / 93 / 975 / 178 / 40 passed.
- Renders of the build before (`c4186b25`) and after, release: `cornell-box`, `lighting`, `showcase` (each also
  with `--glossy-samples=0 --area-light-rays=0 --diffuse-samples=0`), `spots`, `light-shapes`, `scattering`,
  `form-lights`: byte-identical PNGs, the same ray and KD-tree counters and irradiance records.
- Render times of the two builds, `OMP_NUM_THREADS=1`, pinned to one core, below normal priority, 7 runs each in
  alternating order, the least (median) `Duration` in seconds:

  | Scene         | Before          | After           |
  |---------------|-----------------|-----------------|
  | `cornell-box` | 6.671 (6.904)   | 6.590 (6.802)   |
  | `showcase`    | 7.631 (7.756)   | 7.529 (7.737)   |
  | `scattering`  | 4.688 (4.905)   | 4.598 (4.664)   |
  | `form-lights` | 46.698 (47.449) | 46.206 (47.407) |

  1 to 2 % less, within the runs' spread (2 to 15 %): not slower, no gain claimed.

### The convex hull's input

- `raytracing/src/raytracing/shading/SpotLightPatch.cpp:1323-1324` `alongs`, `acrosses` (64 each): the input of
  `convexHull` (an index sort and a chain walk): `Float8` blocks read `[i / 8][i % 8]`. `convexHull` takes
  `const Float*` and its sort and chain read both arrays by index: it goes with the polygon type of
  `simd-lane-buffers-block-tables.md`.

Resolved with the corner arrays (`DONE/simd-lane-buffers-block-tables.md`): `alongs` and `acrosses` are
`LaneBlocks<2 * DiscEdges>`, which `convexHull` takes and reads by index.

### The library's shifts

- `vectorization/src/vectorization/functions/shift.cpp:12, 64, 117, 118` `va`, `vb`: the SSE 4.2 fallback of the
  32-bit shifts by a count per lane stores both operands and shifts scalars. Four shifts by a count register
  (`_mm_sll_epi32`, `_mm_srl_epi32`, `_mm_sra_epi32`, each with one lane's count in the low quadword) merged by
  `_mm_blend_epi16`, or the scheme the file has for 16-bit lanes (the count clamped, shifts by 1, 2, 4, 8, 16
  blended by the count's bits). The 64-bit fallbacks in the file (171, 223, 273-274, 293) are the same pattern;
  the AVX level keeps its split into halves.

Resolved: the 64-bit shifts by a count per lane are vector code. Below AVX2 one shift per lane's count (the low
quadword of the count's register), blended; the arithmetic ones, which have no instruction before AVX-512, the
logical shift with the sign filled in (`(x ^ m) - m`, m the sign bit where the shift put it, the counts clamped to
63), per lane and by one count, at every level (256 bits at once with AVX2). The 32-bit fallbacks stay scalar, with
the measurement in a comment: four blended shifts are slower than the stored lanes' scalar shifts.

Cycles per call, stored lanes against vector code (MSVC 19.52, i9-14900KF, a temporary test in the test DLL, the
best of 9 x 3 rounds in alternating order, equal checksums):

| Shift                      | AVX2          | AVX           | SSE 4.2       |
|----------------------------|---------------|---------------|---------------|
| 64 bits left, per lane     | (instruction) | 13.30 -> 1.52 | 14.02 -> 1.66 |
| 64 bits arithmetic, lanes  | 12.15 -> 2.55 | 11.31 -> 4.22 | 13.32 -> 4.38 |
| 64 bits arithmetic, one    | 12.38 -> 1.69 | 11.74 -> 1.63 | 14.26 -> 2.05 |
| 32 bits left, per lane     | (instruction) | 1.68 -> 4.06  | 2.05 -> 4.13  |
| 32 bits arithmetic, lanes  | (instruction) | 1.83 -> 3.99  | 2.05 -> 4.24  |

The 32-bit rows are the variant that didn't go in. Two tests compare every per-lane shift with the scalar shifts
for counts of 0, within the width, the width, beyond it and negative. The vectorization tests at AVX (3785) and
SSE 4.2 (3557) with MSVC and clang-cl (throwaway builds, their flags checked after the configure: a build that
configures anew is back at AVX2), all six test DLLs in `release`, `high-precision` and `clang-release`.

## The mesh's nearest lane

- `raytracing/src/raytracing/geometry/forms/meshes/Mesh.cpp:183` `distances`: the nearest hit lane by scalar
  compares over the hit bits, the first of equal ones. `d = select(hitMask, detT / determinant,
  Infinity<Float8>())`, then `std::countr_zero(isNegative(d == minv(d)))` (not `argmin`, which takes the highest
  equal lane). `FacetBlockTest::hits` is a bit mask: `intersectionsHavel` has to give the lane mask too, or the
  library a mask from bits. `DONE/simd-scalar-hot-paths.md` measured this loop: use the mesh benchmark. The buffer
  is gone (`distances` is the `Float8`, read `distances[lane]`); the scalar search over the hit bits stays.

### Resolution

Measured and not taken: with the vector minimum (the hit lanes selected, `minv`, the first equal lane from the
mask's bits) the mesh benchmark took 190 instead of 173 core cycles per ray for the teapot's coherent nearest hits
(+9.9 %) and 234 instead of 225 for the dragon's (+3.8 %), the median of 7 alternating runs' best. A block has as a
rule one hit lane, which the loop over the hit bits finds in one step. `nearestHitInBlocks` keeps the scalar search,
with the numbers in a comment; the root `CLAUDE.md` names the case.

## Commits

- `8d763f29` refactor: scalar loops over stored lanes read the vectors
- `fac070c0` refactor: tables read in blocks are arrays of Float8 blocks
- `7d846cb4` refactor(vectorization): the 64-bit shifts by a count per lane are vector code
- `e43e434c` refactor: lane buffers become vector code; the albedo tables, angles and the box light's points in
  lanes
