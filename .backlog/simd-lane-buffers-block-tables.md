# Lane buffers, kind D: tables and members read in blocks

## Motivation

Of the 233 aligned scalar buffers surveyed 2026-12-07 (`simd-lane-buffers-read-by-index.md` has the survey and the
other kinds), 19 are tables or members of a variable length that are read in blocks of 8 and written by scalars and
by blocks. They belong in arrays of `Float8` blocks; 17 of them are one refactoring, a polygon type for
`SpotLightPatch`. The replacements are sketches that weren't compiled: check each site.

## Scope

Paths under `sources/raytracing/`.

### 1. A polygon of `Float8` blocks for `SpotLightPatch` (17)

A polygon in the shutter's plane is two float arrays of `MaxVertices` and a count, passed as
`Float (&)[MaxVertices]` through the whole file. A small type instead: `Float8 u[MaxVertices / 8]`, `v` alike, and
the count; a scalar read is `u[i / 8][i % 8]`, a rectangle `u[0] = Float8(u0, u1, u1, u0, 0, 0, 0, 0)`, a copy an
assignment (the `std::copy_n` calls go).

- `include/raytracing/shading/SpotLightPatch.h:50-51` the members `u`, `v`.
- `src/raytracing/shading/SpotLightPatch.cpp:846-847` `windowU`, `windowV`; 1066-1067 `Window::u`, `v`; 1098-1099
  `wallU`, `wallV`; 1122-1123 `imageU`, `imageV`; 1127-1128 `partU`, `partV`: filled by `rectanglePolygon`,
  `projectFromPoint`, `clip` and copies, read by `clip` and `clipByPolygon` in blocks and by scalars.
- `SpotLightPatch.cpp:146` `sides`: a value per corner, in blocks and by scalars.
- `SpotLightPatch.cpp:71-72` `DiscCorners::u`, `v` (32 each): a constant table, computed once in double.
- `SpotLightPatch.h:125-126` `triangleStarts`, `triangleAreas`: the areas stored by blocks, the starts a scalar
  running sum whose order stays (`triangleAreas[i / 8][i % 8]`).

`clip` writes a compaction and `aroundLanes` a rotation of the corners: their buffers are kind C
(`simd-lane-buffers-filled-by-scalars.md`, section 4) and wait for the library; the polygon type comes first.

### 2. The meshes' angles (2)

- `src/raytracing/geometry/forms/meshes/Mesh.cpp:1051, 1066` `blockAngles`, `block`: `atan2` of 8 values stored and
  copied into a `std::vector<Float>`, later copied out, loaded, changed, stored and copied back. A vector of
  `Float8` blocks: `blocks[b] = atan2(...)`, `blocks[b] = select(relative < zero, relative + fullTurn, relative)`;
  the scalar readers (1060, 1077, 1118, 1133) take `[i / 8][i % 8]`. The lanes beyond the count hold anything. At
  setup, not per ray.

## Constraints

- Those of `simd-lane-buffers-read-by-index.md`. The spot lights' patch is per hit and light (5000 to 20000 cycles
  for the form lights' outlines): measure it before and after, and compare the Spots, Spot Optics and Light Shapes
  scenes besides the three check renders.
- A vector of `Float8` needs the aligned allocator (`AlignedAllocator`).

## Key files

- `sources/raytracing/include/raytracing/shading/SpotLightPatch.h`,
  `sources/raytracing/src/raytracing/shading/SpotLightPatch.cpp`
- `sources/raytracing/src/raytracing/geometry/forms/meshes/Mesh.cpp`
