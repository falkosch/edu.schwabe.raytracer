# Lane buffers, kind C: arrays filled by scalars and loaded as vectors

## Motivation

Of the 233 aligned scalar buffers surveyed 2026-12-07 (`simd-lane-buffers-read-by-index.md` has the survey and the
other kinds), 82 are filled float by float (from scalars, table lookups or other arrays) and then loaded as whole
vectors. Beyond the style this is the store that can't be forwarded to its load, which
`DONE/simd-scalar-hot-paths.md` measured in the box light (20 ns for gathering the vertices). About half of them go
with what the library has; the rest wait for a gather, a lane shift across blocks or a compaction. The replacements
are sketches that weren't compiled: check each site. `DONE/simd-lane-buffers-filled-by-scalars.md` has the sites
that are done and the gather; open are the denoiser's taps and what waits for a lane shift or a compaction.

## Scope

Paths under `sources/`; the count of declarations in parentheses.

### 1. With the gather

- `raytracing/src/raytracing/ATrousDenoiser.cpp:62-67` `cosines`, `depthDifferences`, `expectedDepthDifferences`,
  `albedoDifferences`, `luminanceDifferences`, `kernels` (6): scalars per tap from pixels looked up by index;
  `Float8` blocks at least, in lanes with the 8 taps' pixels as `Float4x8` (which rounds differently).

### 2. Waiting for a lane shift across blocks, or a compaction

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

### 3. Library additions

- A lane shift or rotation with carry across a sequence of `Float8` blocks, or an unaligned load.
- A compaction (the lanes of a mask packed to the front).

## Constraints

- Those of `simd-lane-buffers-read-by-index.md`: measured, nothing slower.
- Rounding: the denoiser's terms in lanes change the previews. Decide per site, compare within rounding and say so.
- New operations at all three intrinsics levels, with tests (`sources/vectorization/CLAUDE.md`).

## Open points

- The gather's AVX and SSE 4.2 paths were built and tested with MSVC only. clang-cl rejects an intrinsic its level
  doesn't have: build those levels with it too (`sources/vectorization/CLAUDE.md`, "Intrinsics level").

## Key files

- `sources/raytracing/src/raytracing/shading/SpotLightPatch.cpp`, `BoxLightFaces.cpp`,
  `sources/raytracing/src/raytracing/ATrousDenoiser.cpp`
- `.backlog/DONE/simd-scalar-hot-paths.md` -- the store that isn't forwarded, measured
