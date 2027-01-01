# Open points of the code review of 2026-12-29

## Motivation

A review of the whole project on 2026-12-29 had 84 findings. All were checked against the source, 78 fixed. This file
keeps what is left: findings that cost little or that no scene shows, one decision about the UI, and what the fixes'
verification didn't reach. The ids are the review's, the line numbers those after the fixes.

## Scope (still open)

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
