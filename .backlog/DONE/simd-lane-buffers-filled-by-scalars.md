# Lane buffers, kind C: arrays filled by scalars and loaded as vectors (done parts)

Carved out of `.backlog/simd-lane-buffers-filled-by-scalars.md`. Open there: the denoiser's taps, the polygons'
neighbouring corners (a lane shift across blocks, a compaction) and those two library additions.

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

## Commits

- `94fbcfea` feat(vectorization): gather, a table's elements by an index per lane
- `01078141` refactor: lane arrays filled by scalars are built as vectors
- `771d6aed` refactor: the box light's triangle and edge lanes are Float8 blocks
