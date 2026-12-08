# Lane buffers, kind D: tables and members read in blocks

The whole item, moved in two parts.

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

### Resolution

- `LaneBlocks<Size>` (`raytracing/common/LaneBlocks.h`): an array of `Float8` blocks with `block(first)` for 8
  lanes and `[i]` for one, so that the scalar walks keep their indices. `SpotLightPatch::CornerLanes` is
  `LaneBlocks<MaxVertices>`: the members `u`, `v`, `triangleStarts`, `triangleAreas`, the windows, walls, images
  and parts, `sides`, `DiscCorners` (`LaneBlocks<DiscEdges>`); the `std::copy_n` calls are assignments. The file's
  kind-C arrays (`aroundLanes`' outputs, `EdgeLanes`, the clip's output) and the tube outline's `alongs` and
  `acrosses` (kind B; `convexHull` takes them) are `LaneBlocks` as well: the file has no aligned float array left
  but the constant `Indices`.
- A `Float8`'s default constructor zeroes it, which the float arrays weren't: zeroing every array took 2 to 4 % of
  the Light Shapes scene's render (least +0.8 % and +2.2 %, median +3.9 % and +4.1 % in two runs). `Float8` and
  `LaneBlocks` take `Uninitialized{}` (`481f2478`): the 16 work arrays whose every lane is written before it is
  read use it (`sides` and `previous...` in `clip`, `EdgeLanes`, `measure`'s neighbours, `alongs`, `acrosses`).
  Checked by a release build that filled them with NaN: the ten scenes below rendered byte-identical. Debug builds
  keep that fill.
- The meshes' angles: `AngleBlocks`, a vector of `Float8` with the aligned allocator, read through `angleOf`.

### Verification

- The six test DLLs in `release`, `high-precision` and `clang-release`: 3780 / 128 / 93 / 975 / 178 / 40 passed;
  the vectorization tests again with the two tests of the uninitialized constructors (3782). The `debug` preset
  isn't configured here: its NaN fill is the code of the release check.
- Renders before and after, release: `cornell-box`, `lighting`, `showcase`, `spots`, `spot-optics`,
  `spot-reflectors`, `spot-projections`, `light-shapes`, `form-lights`, `neon`: byte-identical PNGs, the same ray
  and KD-tree counters and irradiance records.
- Render times against the build before, `OMP_NUM_THREADS=1`, pinned to one core, below normal priority, 7 runs
  each in alternating order, the least (median) `Duration` in seconds:

  | Scene             | Before          | After           |
  |-------------------|-----------------|-----------------|
  | `spots`           | 2.179 (2.206)   | 2.124 (2.193)   |
  | `light-shapes`    | 7.743 (7.806)   | 7.729 (7.813)   |
  | `spot-reflectors` | 9.843 (10.285)  | 9.896 (10.267)  |

  No difference beyond the runs' spread.

## The polygon type

- The polygon type itself: `SpotLightPatch.cpp`'s functions still pass a polygon as two `CornerLanes` and a count
  (`CornerLanes& u, CornerLanes& v, ASizeT count`, about 15 signatures). One type for the three, with the count
  returned in it; no buffer depends on it.
- The polygons' own arrays (`u`, `v`, windows, walls, images, parts, the clip's output) are zeroed when they are
  built, since their writers set only the corners there are and block loads read the last block's other lanes. A
  writer that fills whole blocks (`rectanglePolygon` as one `Float8`) would let them start uninitialized too.

### Resolution

- `LightPolygon` (`raytracing/shading/LightPolygon.h`): the corners' `u` and `v` in blocks of 8 and `vertexCount`,
  with `DiscEdges`, `MaxVertices` and `CornerLanes`. `SpotLightPatch` derives from it (the patch is its polygon;
  `patch.vertexCount`, `u` and `v` stay what they were for the shader, the scene model and the tests). The 12
  helpers that build and clip a polygon (`discPolygon`, `rectanglePolygon`, `clip`, `lens`, `discInRectangle`,
  `outlinePolygon`, `parallelPolygon`, `clipByShutter`, `shutterSeeingEmitter`, `tiltedPolygon`, `projectFromPoint`,
  `clipByPolygon`, `convexHull`) take a `LightPolygon&` and set its count; `EdgeLanes`, the mirror images' windows,
  walls and parts and the patch of a part take one polygon each.
- Uninitialized polygons: measured as an upper bound (every polygon array of the patch left uninitialized, which
  isn't correct as it is) and not pursued: 6.27 s against 6.23 s for Light Shapes, 1.92 s against 1.92 s for Spots,
  9.55 s against 9.66 s for Spot Reflectors. Zeroing them costs nothing that shows.

### Verification

Byte-identical previews and equal counters in ten scenes. Process CPU time on one pinned thread, seconds, the least
(the median) of two runs of 5 and 8 alternating rounds:

| Scene             | Before                      | `LightPolygon`              |
|-------------------|-----------------------------|-----------------------------|
| `spots`           | 1.906 (1.984)               | 1.906 (1.938)               |
| `light-shapes`    | 6.453 (6.562), 6.047 (6.188) | 6.500 (6.641), 6.156 (6.234) |
| `spot-reflectors` | 9.750 (9.953), 9.578 (9.906) | 10.062 (10.344), 9.438 (10.047) |

Light Shapes came out 0.7 to 1.8 % slower in both runs, Spot Reflectors 3 % slower in one and 1.5 % faster by the
least in the other; a build's own rounds spread by 5 %. No difference that the measurement can tell.

## Commits

- `481f2478` feat(vectorization): Float8 blocks that are left uninitialized
- `fac070c0` refactor: tables read in blocks are arrays of Float8 blocks
- `e43e434c` refactor: lane buffers become vector code; the albedo tables, angles and the box light's points in
  lanes
