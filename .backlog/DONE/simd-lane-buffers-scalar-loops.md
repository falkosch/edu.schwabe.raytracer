# Lane buffers, kind B: scalar loops over stored lanes (done parts)

Carved out of `.backlog/simd-lane-buffers-scalar-loops.md`. Open there: the library's shift fallbacks, the mesh's
nearest lane as a vector minimum and the convex hull's input.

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

## Commits

- `8d763f29` refactor: scalar loops over stored lanes read the vectors
- `fac070c0` refactor: tables read in blocks are arrays of Float8 blocks
