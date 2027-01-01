# Open points of the code review of 2026-12-29 (done parts)

Carved out of `.backlog/code-review-leftovers.md`. A few findings of the second reading that cost nothing today stay
open there.

## Motivation

A review of the whole project on 2026-12-29 had 84 findings. All were checked against the source, 78 fixed. This file
keeps what is left: findings that cost little or that no scene shows, one decision about the UI, and what the fixes'
verification didn't reach. The ids are the review's, the line numbers those after the fixes.

## Scope

### 1. Unsaved edits are dropped without asking (U11, a decision)

The explorer's Reload says that it discards edits. Its Open (`SceneExplorer.cpp:2298`), the Config panel's scene list
(`OpenGLWindowsRaytracerUI.cpp:658`) and closing the window (`WM_CLOSE`, `WindowsRaytracerUI.cpp:569`) drop an edited
model without a word.

- To decide: whether they ask first (`SceneSession::isDirty()` tells), name it as Reload does, or stay as they are.

### 2. Defects and logic gaps

- **Photons through nested glass (F2)**: a photon keeps one flag for inside and one set of absorption lengths, the last
  interface's (`CausticPhotonTracer.cpp:205`, `:412`). In glass within glass it counts as outside once it has left the
  inner one, and the outer glass absorbs nothing from there on. Needs a stack of media per photon.
- **A CSG node without operands (SM7)**: the writer writes an empty `"operands": []` (`scene_json.cpp:2841`), which the
  reader refuses. The explorer can't make one, a model built in code can.
- **64-bit integer division (V6)**: `/` and `%` of `v_i64_*` and `v_ui64_*` divide one lane at a time and trap at a
  divisor of 0, and at the lowest value by -1, in `noexcept` functions; lanes of 8 to 32 bits never trap (a divisor of
  0 gives 0). `Int4` is `v_i64_4` in high precision, so code with the aliases can trap there alone. Documented in
  `sources/vectorization/CLAUDE.md`.

### 3. Performance, small or not seen in a scene

- **Frame set-up (R7)**: every frame builds its 8 to 36 spectral contexts anew on one thread (`createSpectralContexts`,
  `Raytracer.cpp:1078`: the lights' spectra, the point lights' lanes and tree, the fog's context), also where only the
  view changed. Procedural builds 8 light trees and fog contexts per camera move. Counts most for quick frames.
  Measure the set-up's share of a moved frame first.
- **CSG hits that ask for a footprint (G7)**: `differentialsAt` (`CSGNode.cpp:335`, `CSGLayer.cpp:497`) searches the
  nearest bound again, 400 to 4000 cycles by the benchmarks' costs. Keeping the bound in the hit record would make that
  larger for every ray.
- **Caster and light pairs (F3)**: `CausticPairs` (`CausticPairs.cpp:81`, `learn` `:166`) has an entry for every caster
  with every light, and `learn` goes over all of them on one thread. Millions for thousands of glass objects under
  hundreds of lights; no scene has that.
- **glTF images (M4)**: `loadGltfImage` (`load_gltf_image.cpp:19`) opens and parses the file again for each image. A
  small part of a load, more for files with their buffers as data URIs.
- **Time stamps per surface (R6)**: four `__rdtsc()` (`Raytracer.cpp:2479` to `:2773`) for two numbers that the Metrics
  panel alone shows, under 1 % of a preview by estimate. `shadingTicks` counts the traces under `warmthOf` twice.
- **Benchmark timing (B4)**: `__rdtsc()` isn't serialized (`timing.cpp:32`, `:59`), which blurs short intervals. The
  timed loops are long against it.

### 4. What the fixes' verification didn't reach

- The changed vectorization code at the AVX and SSE 4.2 levels: `blendMasked16` to `blendMasked64`, the 32-bit
  divisions, `multiply64`, `exp` and `log`, `sign`, the unsigned conversions. The presets build AVX2 alone.
- A test of a paint within a paint, as the file dialogs' message loop causes it (U2, `repaint()`), and of the first
  render starting once the window is constructed (U9, `start()`). Both are fixed by reading.

### 5. What the review didn't read

- The tests.
- vectorization: the constants and `packedConstant`, most swizzle, blend and swizzled-blend templates, `v_f64_8` beyond
  its delegation, the second half of `v_f64_4/functions.cpp`, the third-party `cos` and `sincos`, `acos`, `tan`,
  `bitcount`, and the machine code.
- raytracing: `form_facets.cpp`, `goursat_facets.cpp`, `lathe_facets.cpp`, the round forms' and prisms' wrappers, the
  voxelization traverser, the plane balancers but the SAH ones, `HeatReflection.cpp`, `load_jpeg.cpp`, the data tables,
  most headers, and the heat plumes, which were being written then.
- scenemodel: `mesh_materials.cpp`, `spot_angles.cpp`, `lamp_heat.cpp`, `sun_position.cpp`, `metal_spectra.cpp`,
  `substance_properties.cpp` and the model headers.
- raytracerui: about three quarters of `SceneExplorer.cpp`, `color_picker.cpp`, the city's builders.

## Key files

- `sources/raytracerui/src/SceneExplorer.cpp`, `OpenGLWindowsRaytracerUI.cpp`, `WindowsRaytracerUI.cpp`
- `sources/raytracing/src/raytracing/Raytracer.cpp`, `shading/caustics/`, `geometry/forms/csg/`
- `sources/scenemodel/src/scenemodel/scene_json.cpp`
- `sources/vectorization/src/vectorization/v_i64_*/operators.cpp`

## Resolution

### 1. Unsaved edits (U11)

Decided: they ask first. `DiscardPrompt` is a modal *Unsaved edits* with *Discard edits* and *Cancel* that keeps what
was asked for until it is answered: the explorer's Open, the Config panel's scene list and `WM_CLOSE`
(`WindowsRaytracerUI::confirmClose`). Reload stays as it is, it says what it does; `--exit-after-render` never asks.

### 2. Defects

- **F2**: a photon knows the glass it is in (`CausticPhotonTracer`'s `Flight::medium`). Inside, rays meet back faces
  alone, and only the back face of the object it entered takes it outside. Behind a clear ball in a dark one: 0.018 of
  the light, as the product of the absorptions says, for 0.080 before (`glassAroundGlassAbsorbsBehindTheInnerOneToo`).
  No stack: the camera's and the shadow rays have the same one-medium model, with more to it than absorption
  (`.backlog/rendering-nested-glass.md`).
- **SM7**: the reader takes two operands or none, the schema too (`aCsgFormWithoutOperandsReadsBackAsWritten`).
- **V6**: 64-bit lanes divide by `divideLane`: a divisor of 0 gives 0, the lowest value by -1 itself, `%` is
  `a - a / b * b`, as the narrower lanes (`dividesByZeroWithoutATrap` for the six types).

### 3. Performance

- **R7**, measured first (`--pass-load` logs `Frame set-up`): 2.1 to 2.7 ms of the check scenes' previews, 17 ms of
  Halloween's, 65 ms of Procedural's. The contexts don't depend on each other, so the threads build them
  (`createSpectralContexts`): 1.7 to 1.9 ms, 8.1 ms and 13.2 ms, the images byte for byte. Keeping them between frames
  where only the view changed would save the rest; not built, and not looked into: what of a context depends on the
  frame would have to be split from the lights' set-up first.
- **G7**: not built. Only a CSG hit whose material takes a footprint pays the second search, of that object alone;
  keeping the bound would enlarge every ray's hit record.
- **F3**: not built. `learn` is a few linear passes of nanoseconds per pair, and the guess before it runs on all
  threads; a scene of thousands of glass objects under hundreds of lights would first need the lights culled per
  caster.
- **M4**: `loadGltfImage` keeps the file it read last (by name, size and time) until the build ends
  (`releaseGltfImageFile` in `Resources::finishBuild`).
- **R6**: three stamps per surface (the middle one shared), and the nested traces' ticks come off `shadingTicks`.
- **B4**: `timeStamp()` (`lfence`, `rdtsc`, `lfence`) in the benchmarks' timed loops.

### 4. Verification

- The vectorization tests at the AVX and the SSE 4.2 level (throwaway build directories, `/arch:AVX` and
  `/arch:SSE4.2` patched into their `build.ninja`): 3834 and 3601 tests pass (the AVX2 level: 3834).
- U2: the guard is a type of its own, `PaintGate`, with tests of a paint within a paint. U9:
  `theFirstRenderStartsWithStartNotWithTheConstructor`.

### 5. The second reading

Six readers took what the review had left out. Fixed:

- vectorization: `swizzledBlend2x2` of any four indices blended by the wrong lanes' flags and didn't compile (no test
  had it); `packedConstant` of 8- and 16-bit lanes with a flag per lane in 256 bits set 32-bit lanes (no constant
  function asks for it); the scalar integer `blendMasked` blended bit by bit, not by the highest bit. The range of the
  32-bit `sin` and `cos` (below 2^31 pi / 4) is documented.
- raytracing: `goursatFacets` left gaps: the octants' fans met the axes only where the meridians were a multiple of 3
  (`formFacets` asks for 4 to 48), and an open surface's outer and inner sheet ended in different points where a
  hole's rim crosses an octant's side. Now a meridian per axis and per crossing, rim points that are one point, and
  the winding by the fan's order (`theyLeaveNoGaps`: every edge run along once each way, five counts, seven
  hollownesses). The median balancer took the element after the median (two tests relied on it). A flame's plume was
  cut off at a twentieth of its axis's excess: the reach grows with the plume's width. `Mesh::getCoveredFacets` checks
  its material's bound.
- scenemodel: a filament's default efficacy was lumens per radiated watt, taken as per watt of the lamp: it radiated
  19 % less than Planck's law gives for its light. Thermal previews of the Thermal Kitchen and Halloween look the same.
- raytracerui: a typed value (Ctrl + click) went past its row's bounds in 30 rows, and the reader refused the saved
  scene: `dragRow` and `sliderRow` clamp by default, angles have no bounds (`keepsTypedValuesWithinTheirBounds`). The
  tree's kind, picked again, replaced the tree.
- tests: exact masks for `isNaN`, the signs of `multiplyAdd`'s zeros, `opaque()` for special values in 12 files,
  running maxima that a NaN passed in 4 tests, an assertion behind an `if`.

Read and found clean: the constants, the swizzle, blend and swizzled-blend templates of every type and the basic tier
under them, `v_f64_8`, `v_f64_4/functions.cpp`, the third-party `exp`, `log`, `cos` and `sincos`, `acos`, `tan`,
`bitcount`; `form_facets.cpp`, `lathe_facets.cpp`, `csg_facets.cpp`, the round forms' and prisms' wrappers and their
geometries' `crossings`, the voxelization traverser, the plane balancers, `HeatReflection.cpp`, `load_jpeg.cpp`;
`mesh_materials.cpp`, `spot_angles.cpp`, `sun_position.cpp`, `metal_spectra.cpp`, `substance_properties.cpp`, the
model headers; `SceneExplorer.cpp`, `color_picker.cpp`, the city's builders. `packedConstant`'s machine code for the
new case: shifts in registers, no load.

Checks: all six test DLLs in the `release`, `high-precision` and `clang-release` presets; the Cornell box, Light
Colors and Studio byte for byte as before with the same counters; Form Lights differs in 68 pixels by more than 10 of
255 (the Goursat light's facets).

## Commits

- `4fcc41dc` fix(vectorization): 64-bit integer divisions don't trap
- `a6a5fc37` fix(vectorization): swizzledBlend2x2 of any indices, narrow packed constants, scalar blendMasked by the
  highest bit
- `929d1e5f` test(vectorization): exact masks and signs, special values through opaque()
- `252a8b05` fix(raytracing): a photon in glass within glass stays in the outer glass
- `1f2997ca` fix(raytracing): Goursat's facets leave no gaps
- `bbd09fd0` fix(raytracing): a hot plume fades out before it is cut off
- `a0f24770` fix(raytracing): the median balancer splits at the median
- `3377b54f` perf(raytracing): a glTF file's images from one read of the file
- `def2eede` perf(raytracing): a frame's spectral contexts built by the threads, a time stamp less per surface
- `7f283e97` test(raytracing): maxima that a NaN passed, an assertion behind an if
- `64e2d4a5` fix(scenemodel): a CSG form without operands reads back
- `20569625` fix(scenemodel): a filament's efficacy per watt of its power
- `8b029cdd` feat(raytracerui): unsaved edits ask before they are dropped, typed values stay within their bounds
- `c838a197` fix(benchmarks): serialized time stamps
- `30693888` docs: the code review's fixes
