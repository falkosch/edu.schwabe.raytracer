# Lane buffers, kind A: vectors stored to read single lanes

## Motivation

A survey of 2026-12-07 found 233 scalar buffers declared as `alignas(YMM_ALIGNMENT) Float name[N];` (also
`XMM_ALIGNMENT`, `UInt_32`, `Int_32`) in 31 files. Data belongs in the vectorization library's types, not in float
arrays that vectors are stored into or loaded from. The survey sorted them into five kinds, one item each:

- A, 113: a vector is stored only so that `buffer[lane]` can be read later (this item)
- B, 17: `simd-lane-buffers-scalar-loops.md`
- C, 82: `simd-lane-buffers-filled-by-scalars.md`
- D, 19: `simd-lane-buffers-block-tables.md`
- E, 2: `DONE/simd-lane-buffers-scalar-by-nature.md`

The 113 buffers of kind A are gone: `DONE/simd-lane-buffers-read-by-index.md` has the replacements, the sites and the
measurements; 120 declarations remain, the other four items'. Open here is what stands beside them.

The survey is a reading of the code, its replacements are sketches that weren't compiled: check each site before
changing it. Find the buffers with `alignas\((YMM|XMM)_ALIGNMENT\) (Float|UInt_32|Int_32) \w+\[`; the other items'
line numbers have moved by the lines removed here.

## Scope

### 1. Beside them: `Float3 directions[8]`

The sample loops also store their `Float3x8` into `Float3` arrays. `Float3x8` has no lane accessor for a runtime
index (`aos<Index>` is a compile-time one): with `aos(v, lane)` in the library, those arrays go too.

`SpotLightPatch::shutterDistance` still fills a `Float3 lanes[8]` with one direction: the broadcast constructor, as
`EnvironmentSampler::density(const Float4&)` has it by now.

### 2. The spot hull's wall normals

`SpotHull.cpp` looks each lane's wall normal up by `nearestPlanes[lane]` after its plane loop. A `select` of the
walls' normals in that loop (`wallNormals = select(nearer, Float3x8(normal), wallNormals)`, starting from the first
plane's) needs neither the indices nor the `Float3 laneNormals[8]`: three selects per plane against a lookup per
lane, to be measured.

## Constraints

- No change of an image's bytes: the arithmetic after a lane's read stays as written. Compare the three check
  renders, default and Whitted (`--glossy-samples=0 --area-light-rays=0 --diffuse-samples=0`), and the counters.
- `v[lane]` returns a reference, so the vector still goes to the stack: the gain is the second copy and the style.
  Measure a loop or two all the same (the method in `DONE/simd-scalar-style-cleanups.md`); nothing may get slower.

## Key files

- `sources/vectorization/include/vectorization/v_f32_3x8/accessors.h` -- `aos<Index>`
- `sources/raytracing/src/raytracing/shading/SceneShader.cpp`, `Raytracer.cpp` -- the sample loops' `Float3` arrays
- `sources/raytracing/src/raytracing/shading/SpotHull.cpp` -- the plane loop
- `.backlog/DONE/simd-scalar-style-cleanups.md` -- the measuring method
