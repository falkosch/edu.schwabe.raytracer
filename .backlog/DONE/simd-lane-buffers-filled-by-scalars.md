# Lane buffers, kind C: arrays filled by scalars and loaded as vectors

The whole item, moved in three parts.

## Scope

Paths under `sources/`; the count of declarations in parentheses.

### 1. Computed in lanes, or built in registers (no library addition)

- `primitives/src/primitives/TruncatedPyramidGeometry.cpp:52` `distances` (1): two halves stored and loaded as
  one: `Float8(first.row3, second.row3)`.
- `scenemodel/src/scenemodel/SceneCompiler.cpp:175` `laneIndices` (1): `Float8(0, 1, 2, 3, 4, 5, 6, 7)`.
- A `select` in the loop that already broadcasts each table entry, in place of the lookups per lane after it:
    - `raytracing/src/raytracing/shading/PhotometricProfile.cpp:107-108` `lows`, `highs` (2): `m = values >=
      Float8(angles[i]); lows = select(m, Float8(angles[i]), lows); highs = select(m, Float8(angles[i + 1]),
      highs)`.
    - `raytracing/src/raytracing/shading/BoxLightFaces.cpp:459-460` `starts`, `areas` (2), in the loop at 452.
    - `raytracing/src/raytracing/shading/SpotLightPatch.cpp:1219-1224` `starts`, `areas`, `firstsU`, `firstsV`,
      `secondsU`, `secondsV` (6), in the loop at 1212: six selects per triangle for up to 70 triangles may cost
      more than 8 lookups. Measure; else the constructor from 8 scalars, or a gather.
- `raytracing/src/raytracing/shading/SpotLightPatch.cpp:956-959` `endsU`, `endsV` (2 of the 4): `select(corners,
  Float8(u + first) - Float8(centerU), zero)`, no buffer.
- `primitives/src/primitives/SlabSolidGeometry.cpp:72-73` `lowestHeights`, `highestHeights` (2, XMM): four `dot3`,
  one per slab: transpose the four corners and normals and sum the products of their rows. Rounds differently from
  `dot3` (see the constraints).

### 2. Written into the vector, not into an array (no library addition)

The scalars come one by one (a record, a light, a piece by its index); they go into the lane of the vector or of the
block's member: `block.lengths[lane] = spot.length`.

- `raytracing/src/raytracing/shading/PointLightLanes.cpp:35, 39-44` `emittanceSums`, `lengths`, `shutterHalfU`,
  `shutterHalfV`, `honeycombSlopes`, `spotFlags`, `discFlags` (7): `Block()` zeroes its members already, the
  zeroing loop goes.
- `primitives/src/primitives/LatheGeometry.cpp:293-298` `lowHeights`, `highHeights`, `outerOffsets`, `outerSlopes`,
  `innerOffsets`, `innerSlopes` (6): or the cones' coefficients in lanes, `slopes = (toX - fromX) / (toY - fromY);
  offsets = fromX - slopes * fromY`, the inner cone by a `select`.
- `raytracing/src/raytracing/IrradianceCache.cpp:41, 202` `laneRadii` (2).
- `raytracing/src/raytracing/shading/FacetEmitter.cpp:282` `areas` (1).
- `scenemodel/src/scenemodel/spot_angles.cpp:34-35` `Bounds::offsets`, `slopes` (2, XMM): members `Float4`.

Writing a lane of a vector in memory and loading the whole vector is the same store as before: where it is on a hot
path, measure it against building the vector in registers.

### 3. Waiting for a gather

- `raytracing/src/raytracing/shading/EnvironmentSampler.cpp:64, 185, 186, 199-201, 227` `bounds`, `rowLow`,
  `rowHigh`, `cellLow`, `cellHigh`, `cellDensities` twice (7): lookups in `rowStarts`, `cellStarts` and `densities`
  by an index per lane. Until then the constructor from 8 scalars, built in registers.
- `raytracing/src/raytracing/shading/PhotometricProfile.cpp:313` `corners[4][8]` (1).
- `raytracing/src/raytracing/shading/FacetEmitter.cpp:387-388` `within`, `areasPerShare` (2): after a binary search
  per lane; the division and the ternary in lanes, `select(light > zero, (places - startAt) / light, zero)`.

### 5. Library additions

- A gather (`Float8` from a `Float*` by integer lanes: `vgatherdps` at AVX2, lane by lane at AVX and SSE 4.2),
  which `simd-scalar-style-cleanups.md`, section 3, asks for too.

### Resolution

- Section 1 as sketched, but:
    - `PhotometricProfile`'s `intervals`: the selects per angle made the Photometric scene's render 10 % slower
      (4.840 (5.196) s against 4.376 (4.626) s, measured as below). The interval ends are gathered instead.
    - `SlabSolidGeometry`: the four `dot3` stay and write the lanes of `lowest` and `highest`. The transposed sums
      would round differently and move every prism's, wedge's and octahedron's planes, for code that runs once per
      form.
    - `SpotLightPatch`'s edge ends: `endsAround` loads the corners `u` and `v` themselves (aligned, a block of them)
      in both loops; `startsU` and `startsV` stay (the open section 2).
    - `BoxLightFaces::samplePoints` and `SpotLightPatch::sampleOwn`: the selects, measured not slower.
- Section 2 as sketched: the lanes of the blocks' members, of `Float8`s declared before the loop, and `Bounds`'s
  `Float4` members. `LatheGeometry` keeps its `cone` lambda, which writes the lanes.
- The gather: `gather(values, indices)` at the basic tier (`functions/gather.h`: `vgatherdps`, `vgatherqpd` at the
  AVX2 level, a load per lane into registers below it) and for `v_f32_4`, `v_f32_8`, `v_f64_4`, `v_f64_8` by their
  signed integer vectors, with `convert<v_i64_8>(v_f64_8)` for the indices in high precision. The call sites keep
  their indices as whole numbers in `Float8` lanes (below 2^24) and convert them: `EnvironmentSampler` (`intervalOf`'s
  bisection, `sample`, `density`), `PhotometricProfile` (`intervals`, the four corners).
- `FacetEmitter::sample`: the binary search per lane stays and writes the lanes of three `Float8`; the divisions
  and the ternaries are one `select` each.

### Verification

- The six test DLLs in `release`, `high-precision` and `clang-release`: 3780 / 128 / 93 / 975 / 178 / 40 passed
  (10 new tests of the gather and the conversion). The vectorization tests at the AVX level (3780) and the SSE 4.2
  level (3553, without the basic tier's 256-bit tests), MSVC, in throwaway build directories.
- Renders before and after, release: byte-identical PNGs, the same ray and KD-tree counters and irradiance records.
  Sections 1 and 2: `cornell-box`, `lighting`, `showcase`, `forms` (each also with `--glossy-samples=0
  --area-light-rays=0 --diffuse-samples=0`), `spots`, `spot-optics`, `light-shapes`, `form-lights`, `photometric`.
  The gather's call sites: `cornell-box`, `lighting`, `showcase`, `shading`, `photometric`, `form-lights`.
- Render times, `OMP_NUM_THREADS=1`, pinned to one core, below normal priority, 7 runs each in alternating order,
  the least (median) `Duration` in seconds. Sections 1 and 2 against `8d763f29`:

  | Scene          | Before        | After         |
  |----------------|---------------|---------------|
  | `cornell-box`  | 6.780 (7.156) | 6.611 (6.949) |
  | `spots`        | 2.100 (2.229) | 2.046 (2.258) |
  | `light-shapes` | 7.642 (7.701) | 7.396 (7.452) |
  | `photometric`  | 4.446 (4.621) | 4.410 (4.594) |

  (`photometric` with the lookups built by the constructor from 8 scalars, the state before the gather.) The
  gather's call sites against that state:

  | Scene         | Before        | After         |
  |---------------|---------------|---------------|
  | `shading`     | 3.709 (4.186) | 3.706 (4.077) |
  | `photometric` | 4.581 (4.754) | 4.310 (4.488) |

  Nothing slower; the runs spread by 2 to 15 %, so only `photometric`'s 6 % with the gather may be a gain.
- The gather's AVX and SSE 4.2 paths with clang-cl too (`/arch:AVX`, `/clang:-msse4.2`), after the commits below:
  3780 and 3553 tests passed.
- `SpotLightPatch.cpp`'s arrays of section 4 are `LaneBlocks` since `fac070c0`
  (`DONE/simd-lane-buffers-block-tables.md`); how they are filled is open.
- `BoxLightFaces.cpp`'s 16 arrays are `LaneBlocks` too (`771d6aed`; zeroed as before, how they are filled is open):
  `cornell-box`, `lighting` and `showcase` byte-identical with equal counters, their render times within the
  runs' spread (least -1.5 to +1.2 %), the tests in three presets. No aligned float array is left outside the
  library but the denoiser's taps.

### The denoiser's taps

- `raytracing/src/raytracing/ATrousDenoiser.cpp:62-67` `cosines`, `depthDifferences`, `expectedDepthDifferences`,
  `albedoDifferences`, `luminanceDifferences`, `kernels` (6): scalars per tap from pixels looked up by index;
  `Float8` blocks at least, in lanes with the 8 taps' pixels as `Float4x8` (which rounds differently).

Resolved (`0af3ff63`), the rounding accepted 2026-12-08 but not needed: a window's taps come in blocks of 8 lanes
(`ATrousDenoiser::Window`: offsets, kernel weights, which lanes are taps; one per pass), and `gatherTaps` gathers
their pixels' normals, depths, albedos and luminances by their indices, computes the guides' terms and the weights
per block and masks the taps outside the image or without a surface, where `addTap` packed the others. Each term
keeps the order of its scalar form (the normals' dot product as `dot3` sums it, the expected depth difference
without an FMA) and the weighted sums stay tap by tap in the window's order, so `cornell-box`, `lighting` and
`showcase` are byte-identical, with MSVC and clang-cl. The denoising pass with one thread on one core, 5
alternating runs, the least (median): Lighting 0.320 (0.327) -> 0.256 (0.272) s, Showcase 0.332 (0.350) -> 0.274
(0.281) s; with 32 threads about 50 ms either way. The tests in three presets.

### The benchmarks

`benchmarks --only=intersections` and `--only=meshes` of `9e1591df` (before the lane buffers' commits) against
`f6b8b804`, alternating. Meshes, the median of 5 runs' best core cycles per ray: within 2 % for every query of both
meshes (teapot nearest coherent 167.0 -> 168.1, dragon 223.8 -> 220.8), hits and checksums equal. Intersections, 10
runs that spread by 20 to 60 % that day: the changed geometries (truncated pyramid, slab solids, lathe) between
-3.8 and +4.5 % by the median and -4.2 and +0.3 % by the least, the others between -7.6 and +3.7 %: no difference
to tell.

## The polygons' neighbouring corners

- `raytracing/src/raytracing/shading/SpotLightPatch.cpp` (15): `aroundLanes` copies a polygon's corners rotated by
  a count into 164-166 `previousSides`, `previousU`, `previousV`, 764-767 `EdgeLanes::startsU`, `startsV`, `edgesU`,
  `edgesV`, 909-912 `secondsU`, `secondsV`, `thirdsU`, `thirdsV`, 956-957 `startsU`, `startsV`: the blocks shifted
  by one or two lanes with the carry from the block before. 184-185 `clippedU`, `clippedV`: the output of the
  clipping, a compaction.
- `raytracing/src/raytracing/shading/BoxLightFaces.cpp:242-257` (16): the triangles' and edges' corners
  (`firstsX` ... `endsY`) and the faces' constants repeated per edge (`triangleScales`, `centerDotCenters`,
  `centerDotUs`, `centerDotVs`, `uDotUs`, `vDotVs`). A block per face: the constants as broadcasts, the corners as
  the polygon's lanes shifted by one and two. `LocalPolygon` and `clipAtHorizon` are scalar (the open clipping of
  `simd-scalar-style-cleanups.md`), and unpacked faces take up to 3 blocks instead of 2.

### Library additions

- A lane shift or rotation with carry across a sequence of `Float8` blocks, or an unaligned load.
- A compaction (the lanes of a mask packed to the front).

### Resolution

Neither library addition was needed: the corners a number of places on, around the polygon's count, are a `gather`
by an index vector.

- `aroundLanes` computes the indices in `Int8` lanes (`i + offset`, less the count from the count on, 0 in the lanes
  past the corners) and gathers the values from the blocks (`LaneBlocks::data()`, with a test), 8 at a time, in
  place of a loop that copied them one by one.
- `BoxLightFaces` keeps each face's polygon in a block of its own (`LocalPolygon`: two `Float8`, a corner per lane;
  a clipped rectangle has at most 5): the triangles' and edges' corners are its lanes one and two places on and one
  back, gathered; the faces' constants are broadcasts; the areas and edge terms a `Float8` per face. The 16
  `LaneBlocks` and three `Float3` arrays are gone, and the box's corners per face come from `aos(corners, lane)`.
- The clipping's output stays a scalar walk. Its corners gathered 8 at a time instead (a convex polygon's corners
  inside the line are one run with a crossing at either end, so each corner of the result lies a fixed number of
  places on) gained nothing: 6.17 s against 6.14 s for Light Shapes, 1.84 s against 1.81 s for Spots; few polygons
  cross a line. Taken back, with the numbers in a comment.

### Measurements

Process CPU time of a preview on one pinned thread, the least of 5 to 6 alternating rounds, seconds:

| Scene          | Before | `aroundLanes` gathers | Box light's blocks per face |
|----------------|--------|-----------------------|-----------------------------|
| `light-shapes` | 7.08   | 6.14 (-13 %)          |                             |
| `spots`        | 1.98   | 1.89 (-5 %)           |                             |
| `cornell-box`  | 6.20   |                       | 5.83 (-6 %)                 |
| `showcase`     | 7.20   |                       | 7.16                        |

Byte-identical previews and equal counters in ten scenes; all six test DLLs in the three presets.

## Commits

- `94fbcfea` feat(vectorization): gather, a table's elements by an index per lane
- `01078141` refactor: lane arrays filled by scalars are built as vectors
- `771d6aed` refactor: the box light's triangle and edge lanes are Float8 blocks
- `0af3ff63` refactor: the denoiser's taps are gathered into lanes
- `e43e434c` refactor: lane buffers become vector code; the albedo tables, angles and the box light's points in
  lanes
