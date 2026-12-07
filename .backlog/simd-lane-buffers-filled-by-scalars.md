# Lane buffers, kind C: arrays filled by scalars and loaded as vectors

## Motivation

Of the 233 aligned scalar buffers surveyed 2026-12-07 (`simd-lane-buffers-read-by-index.md` has the survey and the
other kinds), 82 are filled float by float (from scalars, table lookups or other arrays) and then loaded as whole
vectors. Beyond the style this is the store that can't be forwarded to its load, which
`DONE/simd-scalar-hot-paths.md` measured in the box light (20 ns for gathering the vertices). About half of them go
with what the library has; the rest wait for a gather, a lane shift across blocks or a compaction. The replacements
are sketches that weren't compiled: check each site.

## Scope

Paths under `sources/`; the count of declarations in parentheses.

### 1. Computed in lanes, or built in registers (no library addition)

- `primitives/src/primitives/TruncatedPyramidGeometry.cpp:52` `distances` (1): two halves stored and loaded as
  one: `Float8(first.row3, second.row3)`.
- `scenemodel/src/scenemodel/SceneCompiler.cpp:175` `laneIndices` (1): `Float8(0, 1, 2, 3, 4, 5, 6, 7)`.
- `raytracing/src/raytracing/Raytracer.cpp:1778` `xis[2][8]` (1): goes with the permutation of `points`
  (`simd-lane-buffers-scalar-loops.md`).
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
- `raytracing/src/raytracing/ATrousDenoiser.cpp:62-67` `cosines`, `depthDifferences`, `expectedDepthDifferences`,
  `albedoDifferences`, `luminanceDifferences`, `kernels` (6): scalars per tap from pixels looked up by index;
  `Float8` blocks at least, in lanes with the 8 taps' pixels as `Float4x8` (which rounds differently).

### 4. Waiting for a lane shift across blocks, or a compaction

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

### 5. Library additions

- A gather (`Float8` from a `Float*` by integer lanes: `vgatherdps` at AVX2, lane by lane at AVX and SSE 4.2),
  which `simd-scalar-style-cleanups.md`, section 3, asks for too.
- A lane shift or rotation with carry across a sequence of `Float8` blocks, or an unaligned load.
- A compaction (the lanes of a mask packed to the front).

## Constraints

- Those of `simd-lane-buffers-read-by-index.md`: measured, nothing slower.
- Rounding: `SlabSolidGeometry`'s products in lanes can differ from `dot3` in the last bit, which moves the planes
  of every prism, wedge and octahedron and with them Whitted's bytes; the denoiser's terms in lanes change the
  previews. Decide per site, compare within rounding and say so.
- New operations at all three intrinsics levels, with tests (`sources/vectorization/CLAUDE.md`).

## Key files

- `sources/raytracing/src/raytracing/shading/SpotLightPatch.cpp`, `BoxLightFaces.cpp`, `EnvironmentSampler.cpp`,
  `PointLightLanes.cpp`, `sources/raytracing/src/raytracing/ATrousDenoiser.cpp`
- `sources/primitives/src/primitives/LatheGeometry.cpp`, `SlabSolidGeometry.cpp`
- `.backlog/DONE/simd-scalar-hot-paths.md` -- the store that isn't forwarded, measured
