# Lane buffers, kind D: tables and members read in blocks

## Motivation

Of the 233 aligned scalar buffers surveyed 2026-12-07 (`simd-lane-buffers-read-by-index.md` has the survey and the
other kinds), 19 are tables or members of a variable length that are read in blocks of 8 and written by scalars and
by blocks. They belong in arrays of `Float8` blocks; 17 of them are one refactoring, a polygon type for
`SpotLightPatch`. The replacements are sketches that weren't compiled: check each site.

## Scope

`DONE/simd-lane-buffers-block-tables.md` has what is done: the 19 buffers are arrays of `Float8` blocks. Open:

- The polygon type itself: `SpotLightPatch.cpp`'s functions still pass a polygon as two `CornerLanes` and a count
  (`CornerLanes& u, CornerLanes& v, ASizeT count`, about 15 signatures). One type for the three, with the count
  returned in it; no buffer depends on it.
- The polygons' own arrays (`u`, `v`, windows, walls, images, parts, the clip's output) are zeroed when they are
  built, since their writers set only the corners there are and block loads read the last block's other lanes. A
  writer that fills whole blocks (`rectanglePolygon` as one `Float8`) would let them start uninitialized too.

## Constraints

- Those of `simd-lane-buffers-read-by-index.md`. The spot lights' patch is per hit and light (5000 to 20000 cycles
  for the form lights' outlines): measure it before and after, and compare the Spots, Spot Optics and Light Shapes
  scenes besides the three check renders.
- A vector of `Float8` needs the aligned allocator (`AlignedAllocator`).

## Key files

- `sources/raytracing/include/raytracing/shading/SpotLightPatch.h`,
  `sources/raytracing/src/raytracing/shading/SpotLightPatch.cpp`
- `sources/raytracing/src/raytracing/geometry/forms/meshes/Mesh.cpp`
