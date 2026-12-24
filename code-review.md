# Code review (2026-12-22)

Inline review of the sources for memory leaks, inefficient code and computations, speed and quality. Each finding
names what handles it: **subagent** (minor, fixed by the subagent's pass), **backlog** (bigger work or scope, a new
item in `.backlog/`), or **direct** (fixed after the subagent's pass). The Status column is filled in as the
findings are dealt with.

## Scope

Read in full or in their relevant parts: `logging` (all), `raytracerui` (`OpenGLWindowsRaytracerUI`, `RaytracerUI`,
`WindowsRaytracerUI`, `SceneSession`, parts of `SceneExplorer` and `selection_overlay`), `scenemodel`
(`SceneCompiler`), `raytracing` (`Raytracer.cpp` up to the subsurface passes, the start of `SceneShader.cpp`,
`Resources`, `Scene`, `SceneObject`, `Mesh`, `facets`, `CSGLayerOperand`, `Bitmap`, `HDRImage`, the PNG, EXR, PPM and
BMP readers and writers), the vectorization library's allocator, the root `CMakeLists.txt`. Searched by pattern over
all libraries but `vectorization`: raw `new` / `delete` / `malloc`, Win32, COM and OpenGL handles, `dynamic_cast`,
`std::function`, containers declared in functions, loops that copy their elements, heavy parameters by value.

Not reviewed: the `vectorization` library's 1100 files (but its allocator), the benchmarks, the tests, the forms'
intersection tests, the light samplers (`SpotLightPatch`, `BoxLightFaces`, emitters), `scene_json.cpp`.
`ATrousDenoiser` and `SpecularFresnel` were left out at first (another session was changing them) and reviewed
afterwards, in full with their call sites in `Raytracer.cpp` and `SceneShader.cpp`: the findings D1 to D5 and F1, F2.

No leak of the classic kind turned up: ownership is `std::unique_ptr` / `std::shared_ptr` nearly everywhere, the
three places with a raw `delete` (`CSGLayerOperand`, `Mesh`'s nodes) release what they own, tinyexr's buffers are
freed on every path, and the window, device context, GL context and timers are released. What grows without bound
are caches (M1, M2). The per-ray code is tuned and measured already (the backlog's performance items): the findings
there are few and small (S4).

## Findings

### Correctness and robustness

| Id | Severity | Finding | Handled by | Status |
|----|----------|---------|------------|--------|
| C1 | Medium | `savePNG` (`save_png.cpp`) calls `CoUninitialize()` while its `ComPtr`s (factory, stream, encoder, frame) are still alive: they are released after COM is gone, which is undefined (a crash once the codec DLL is unloaded). `loadPNG` does it right (`decodePNG` inside the initialized COM). Also nine copies of `if (comOwned) CoUninitialize();`. | subagent | fixed: the COM objects in an inner `encodePNG`, one `CoUninitialize()` after it |
| C2 | Medium | `Mesh::loadFromOffFile`: `readNextNonEmptyLineInOFF` loops forever at the end of a truncated file (`getline` fails, the line stays empty): the render thread hangs. Vertex indices aren't checked against the vertex count (`computeFacets` reads out of bounds for a corrupt file), the counts only by `assert`. | direct (with S1) | Fixed with S1. `parseOFF` (`parse_off.h`) refuses a text that ends early, counts that the text has no room for, facets that aren't triangles or name a vertex that isn't there, and vertices that aren't finite numbers; the loader logs the reason and returns the empty mesh. `ParseOffTest` (7 tests), `MeshTest::loadingAFileThatDoesntReadGivesAMeshWithoutFaces`. |
| C3 | Medium | High-precision build: `OpenGLWindowsRaytracerUI::uploadTexture` and `showRenderedTiles` hand `HDRImage`'s `Float4` pixels (four doubles there) to `glTexImage2D` / `glTexSubImage2D` as `GL_RGBA, GL_FLOAT`: the window shows garbage (the saved PNG goes through `Bitmap` and is right, which is why the tests don't see it). Found by reading, not run. | direct | Fixed: `floatPixels` (`float_pixels.h`) gives the three uploads floats, the image's own pixels in single precision, a narrowed copy in high precision. `FloatPixelsTest` (3 tests, both precisions). The window of a high-precision build wasn't looked at. |
| C4 | Low | `Bitmap::loadPPM`: a maximum value of 0 divides by zero; a truncated file isn't noticed (`file.read` unchecked: the rest of the image is zeros); a width or height of 0 or a header that doesn't parse isn't refused; 16-bit files (maximum above 255) load as black. | subagent | fixed: such files are refused with an error (also before the buffer is allocated); tests |
| C5 | Low | `Bitmap::init` allocates with `new T[n]` (uninitialized): the padding bytes of each scanline are never written, and `saveAsBMP` writes them to the file (bytes that change from run to run). | subagent | fixed: the buffer is value-initialized (`make_unique`); tests |
| C6 | Low | `Raytracer::getRunning()` copies `running` without the mutex while the worker writes it (a race), and nothing calls it; `Raytracer::requestUpdate()` is an empty function "kept for interface compatibility" with one caller. Dead code. | subagent | fixed: both removed, with the one call |
| C7 | Low | `computeFacets`, `computeNormals`, `computeNodes`, `removeDegenerateFacets` (`facets.cpp`) are `noexcept` and allocate (`resize`, `new`), against the rule for `noexcept` in `CLAUDE.md`. | direct (with M3, M4) | Fixed: `computeFacets`, `computeNormals` and `computeNodes` aren't `noexcept` any more. `removeDegenerateFacets` keeps it: it only erases (the finding was wrong there). |

### Memory

| Id | Severity | Finding | Handled by | Status |
|----|----------|---------|------------|--------|
| M1 | Medium | `SceneCompiler::noiseGenerators` only grows: a generator per (kind, seed) ever compiled, about 35 KB each for Perlin (four gradient tables of 514 `Float4` and the permutations), never erased, not even by `rebuild()`. Dragging a noise seed in the explorer leaves one per value it passed. | direct | Fixed: the noise shaders share and keep their generators (`NoiseGeneratorMap`'s constructor for a `shared_ptr`), the compiler finds them by `weak_ptr` and drops the entries of those that are gone. `SceneCompilerTest::noiseShadersKeepTheirGeneratorsWhileSeedsChange`, `NoiseGeneratorMapTest::keepsASharedGeneratorForAsLongAsItSamplesIt`. |
| M2 | Medium | `Resources` never lets go of anything: every mesh, texture, gobo and profile of every scene opened stays loaded until the app exits (the Meshes scene's 33 meshes after one visit). Scene objects and CSG operands borrow the meshes by raw pointer, so eviction needs shared ownership or a sweep by the compiler. Failed loads are cached too (an empty mesh, a null profile; gobos retry). | backlog: `resources-cache-eviction.md` | Done: `Resources` releases what the last two scenes don't use (told by `SceneSession` and `SceneCompiler::rebuild`), failed loads are tried again by the next scene. The catalog browsed: 105 MB at the end instead of 578 (`.backlog/DONE/resources-cache-eviction.md`). |
| M3 | Low | `Mesh::facetEdges` (32 bytes per facet) is computed by every `setupMesh` and `deform` and kept, and read only by commented-out code (the Moeller-Trumbore test). | direct | Fixed: the member, its computation and the two commented-out Moeller calls in `Mesh.cpp` that read it are gone. |
| M4 | Low | `computeNodes` allocates one `MeshGeometryNode` per facet with `new` (24 bytes plus the heap's header each, from a parallel loop that contends for the heap), and `Mesh` deletes them in loops at two places. One contiguous array of nodes would be a single allocation and no `delete`. | direct | Fixed: `Mesh::facetNodes`, one array that `nodes` points into; no `new`, no `delete`. |
| M5 | Low | A mesh keeps about 300 bytes per facet (350 before M3 and M4): the plane normals twice (`planeNormals` per facet and `leafPlaneNormalBlocks` in leaf order, 48 bytes each), `facets`, `texCoords` and `smoothNormals` as three `Float4` per facet each, the facet indices. What a static mesh needs after its tree is built is less. | backlog: `geometry-mesh-memory-footprint.md` | Done: 175 bytes per facet (one record per facet for the hits, the planes in the leaves' blocks alone, the set-up's arrays released, the corners from the vertices, nodes of 16 bytes without their list): `.backlog/DONE/geometry-mesh-memory-footprint.md`. |
| M6 | Low | The Log panel (F4) copies the whole display buffer every frame it is open (`DisplayBuffer::snapshot()`: up to 10000 strings) and submits every line to ImGui, visible or not. | subagent | fixed: `DisplayBuffer::revision()`; `LogPanel` keeps its rows until it changes and clips them; tests |
| M7 | Low | `SceneExplorer::drawObject` copies all objects' infos every frame for each open object node (`session.objectInfos()`, 8000 entries with a `shared_ptr` each in the Procedural scene) to read one; `SceneSession::objectInfo(index)` is there for that. | subagent | fixed: `objectInfo(index)`; the missing-mesh note by the compiled layout |

### Speed

| Id | Severity | Finding | Handled by | Status |
|----|----------|---------|------------|--------|
| S1 | Medium | `Mesh::loadFromOffFile` reads the file through `std::istreambuf_iterator` (a call per character), copies it into a `std::istringstream`, and builds one more `std::istringstream` per line (about a million for the large meshes) to parse three numbers with `operator>>`. `std::from_chars` over the buffer does the same without a stream. To be measured against the old loader. | direct | Fixed: one read of the file and `parseOFF` over the text with `std::from_chars`. The 49 meshes of `data/meshes` (22.5 MB, 355509 vertices, 695097 facets) parse bit for bit as the old loader did, in 126 ms instead of 1204 (9.5 times as fast), and read in 41 ms instead of 109 (best of 3 alternating rounds in a temporary test, removed again). |
| S2 | Low | Every scene edit copies the whole model twice: `SceneSession::submit()` (`make_shared<const SceneModel>(current)`, UI thread) and `SceneCompiler::apply` (`applied = model`, render thread). The compiler can keep the shared model it was handed. What stays (the UI thread's copy and the comparison of all objects per edit) is in the backlog. | direct; backlog: `ui-scene-edit-hand-over.md` | Fixed for the compiler's copy: `SceneCompiler::apply(std::shared_ptr<const SceneModel>)` keeps the model it is handed, and `SceneSession` hands it over. The rest measured and closed as not worth it (`.backlog/DONE/ui-scene-edit-hand-over.md`: 3 to 4 ms per edit on the UI thread and 4 to 7 on the render thread in the Procedural scene, whose preview takes 3.8 s). |
| S3 | Low | Fixed costs per render that a quick preview pays whether it needs them or not: five images allocated and zeroed anew (`workerLoop`: image, depth, timing, pass index, spectra; 16 to 24 MB at 512 x 512), `normalizeEachChannel` over the timing and depth maps (two passes each, also for cancelled renders), the 8-bit `Bitmap` of every finished image (`RaytracerUI::showRenderedOutput`: only the saved image and the GDI path read it), `HDRImage::operator[]` as a virtual call per pixel in those loops (`HDRImage` isn't `final`). Small against a default preview (0.4 s), not against a Whitted preview while the camera moves. | subagent (`final`); backlog: `DONE/rendering-frame-output-costs.md` | `HDRImage` is `final` now. Done: the buffers kept between renders, the view transform on the render's threads (the UI thread's second team stood in the next render's way), the bitmap on demand, and the normalization's real cost, subnormal products of the depth map's fourth channel; a Whitted preview's frames 13 to 15 ms for 22 to 24, the saved images byte-identical. The view transform shares its vectors now (bit for bit, 12 % faster with MSVC). |
| S4 | Low | Checked casts and searches per ray, each small: `dynamic_cast<const SceneObject*>` for the pass index of every pixel's middle sub-sample (`Raytracer::trace`), `dynamic_cast<const ObjectShader*>` in `scatteringGroupOf` (per subsurface hit) and `mediumMaterialOf` (per group member and crossing of a walk, with `getGroupMaterial`'s search on top), `SceneShader::lightIndexOf` (a linear search over the lights per hit on a lamp's glowing object). `CLAUDE.md` asks for the performance review for changes there. | backlog: `DONE/rendering-per-ray-lookups.md` | Done: the pass index with `ObjectGeometry`, the group's members with their materials, the light's index with the light; images byte-identical, the time within the noise of paired runs (0.99 to 1.00). |
| S5 | Low | `Bitmap::saveAsBMP` copies the headers and the whole pixel buffer into temporary vectors before writing them (`writeVariadicData`). | subagent | fixed: headers and buffer written as they are; a test of the file's bytes |
| S6 | Low | `Resources::loadPPM` looks the texture up under `file` after `cacheKey`, a key nothing is ever stored under there (`textures[file != cacheKey ? cacheKey : file]` is always `cacheKey`). | subagent | fixed: one lookup, stored under `cacheKey` as before |

### `ATrousDenoiser` and `SpecularFresnel`

| Id | Severity | Finding | Handled by | Status |
|----|----------|---------|------------|--------|
| D1 | Medium | The denoiser spreads a pixel that is no number: the luminance of a NaN or infinite pixel is NaN, so the weight of every pixel that taps it is NaN, and each of the five passes carries it on to the pixels whose taps reach those. One such pixel of a 512 x 512 image came out as a block of 125 x 125 NaN pixels, in the image and in the spectra (measured in a temporary test); undenoised it is one bad pixel. Nothing between the samples and the denoiser checks for it. | direct | Fixed: `denoise` sets the pixels whose colour or spectrum isn't finite to black before the passes and logs how many there were (`Denoiser : n pixels are no numbers`); `varianceOfMeans` takes their moments' variance as 0. `ATrousDenoiserTest::aPixelThatIsNoNumberDoesntSpread` (NaN and both infinities), `aSpectrumThatIsNoNumberDoesntSpread`, `aPixelThatIsNoNumberDoesntSpreadWithSubSampleMoments`. Where such a sample comes from is not looked for: the log line tells when one turns up. |
| D2 | Low | Every denoised frame allocates, zeroes and copies its buffers anew on one thread: the `ATrousDenoiser` object itself (`Raytracer::denoise` builds one per frame: gradients and reaches, 24 bytes per pixel), `denoise`'s layers in and out, the luminance, and with one limited pixel the excess layers (104 bytes per pixel more); `layers.spectra = spectra->pixels()` copied the render's spectra (8 MB at 512 x 512) only to move the filtered ones back. Measured (512 x 512 with spectra, a temporary test, 15 rounds, the least): the constructor's buffers 1.4 ms, `denoise`'s 5.9 ms of a denoising of 33.4 ms, the excess's 5.6 ms more of 46.7 ms. | direct (the copy); backlog: `rendering-frame-output-costs.md` | Fixed for the spectra: moved into the layers and back, no copy. Done: the buffers are a workspace the raytracer keeps (`ATrousDenoiser::Workspace`), the denoising pass of a preview 21 to 22 ms for 34 to 36 (`DONE/rendering-frame-output-costs.md`). |
| D3 | Low | The weights are computed 8 taps at a time (`gatherTaps`), the sums that use them one tap at a time: `filterPass`'s colours (a `Float4` of the variance term built per tap), its spectra and its excess in three loops over the valid lanes, `estimateVariance`'s moments (48 taps), and a scalar 3 x 3 Gaussian of the variance with a branch per tap, per pixel and pass. Sums in lanes add in another order: every preview changes within rounding, which the earlier item avoided on purpose (`DONE/simd-lane-buffers-filled-by-scalars.md`). | backlog: `DONE/rendering-denoiser-tap-sums.md` | Done: the Gaussian as a separable prepass, the weights' sums and the moments in lanes, the colours a sum per block; the pass 7 to 11 % faster on one thread, as before with all; previews within one 8-bit step in a few pixels. The colours' sums by gathers and the spectra's per block lost. |
| D4 | Low | `estimateVariance` takes a tap for a neighbour of the pixel by its offset in the pixel array (`rowOffset`): in images up to 4 pixels wide the last pixel of the row before (and the first of the row after) counts as one, so a bright pixel with one real bright neighbour had two and wasn't limited. No render is that narrow; the window's own offsets are at hand. | direct | Fixed: the neighbours are the taps whose window offsets are at most 1 (a mask of bits per block, built once per call). `ATrousDenoiserTest::aBrightPixelOfANarrowImageIsLimitedWhateverLiesAtTheOtherEndOfTheRowBefore` (seen failing with the old test). The check renders are byte-identical. |
| D5 | Low | Nothing checks that the albedos, the image, the moments and the spectra have the guides' resolution: `denoise` reads `count` pixels of each (`image.getData() + count`), beyond the end of a smaller one. `Raytracer::denoise` hands over matching ones. | direct | Fixed: asserts in the constructor and in `denoise`. |
| F1 | Low | What a hit knows is looked up again per light: `SceneShader::sampleLighting` computes `fresnel.reflects()` (two horizontal maxima) and `fresnel.multipleScattering(NoV, roughness)` (a table lookup and a division, about 5 ns), and each of the four area light functions computes both again; `Raytracer` looks the same table cell up for the diffuse coupling, the glossy reflection and the rough transmission. Small against an area light's samples; `SceneShader.cpp` is being changed by the other session. | backlog: `DONE/rendering-per-ray-lookups.md` | Partly done: `reflects()` a flag of the lobe, the compensation looked up once per hit for its lights; images byte-identical, previews within the noise of paired runs, full renders 0.2 to 1.3 % less CPU time. The lookups per hit in `Raytracer` measured and closed as not worth it: at most 0.12 % of a render (counted per render at 5 ns each). |
| F2 | Low | `SpecularFresnel` clamps its weight to `[0, 1]` and takes F0 as it is, and a measured spectrum as a channel isn't bounded anywhere (`parseSpectrum` refuses only what isn't finite, `ObjectShader::channelReflectance` takes the table without the clamp RGB colours get): a reflectance table in percent as a specular colour reflects more light than arrives, and such paths aren't cut (`sources/raytracing/CLAUDE.md`, 8). The same for a diffusion, a gel and an absorption colour. The tables in the repository lie within 0 and 1. Found by reading, not run. | backlog: `DONE/scene-measured-reflectance-bounds.md` | Done: a file outside the range doesn't read, other tables are clamped where they are compiled, `SpecularFresnel` clamps F0; images byte-identical. |

## Checked and left as it is

- `SceneObject::findNearestIntersection` / `findAnyIntersection` copy the hit record (`osIntersectionOut =
  intersectionOut`, 112 bytes) and `SceneShader::computeLitAreaFraction` copies the `SceneIntersection` per shadow
  ray: a few cycles against a traversal's hundreds, and measured before.
- `__rdtsc` three times per traced ray and `QueryPerformanceCounter` twice per pixel (the timing map): below 0.2 % of
  a render.
- `Logger` flushes stdout per line (`std::endl`) and writes the log file at exit: as `CLAUDE.md` describes it.
- `OpenGLWindowsRaytracerUI` doesn't delete its texture: the context's deletion frees it. `RegisterClassEx` runs per
  window (the tests' hidden ones): the second registration fails without harm.
- `PerlinNoiseGenerator` frees its permutations by hand: its `unique_ptr` members keep it from being copied.
- `drawSelectionOverlay` copies the infos of all objects or lights per frame in Object and Light mode: it needs them
  all; a revision counter could spare the copy (`.backlog/DONE/ui-scene-edit-hand-over.md`: 0.4 ms per paint with 8000 objects, left as it is).
- `SpecularFresnel`'s F82-tint curve (Schlick's less b cos (1 - cos)^6) isn't bounded by itself: for a conductor of
  little extinction (n 0.2, k 0.5) it reaches 1.017 between grazing and the edge (a scan of the exact equations over
  n 0.03 to 5 and k 0.5 to 9; within 0 and 1 from k 1.5 on). `opaque(weight, f0, f82)` is only called for the five
  measured metals, whose tables stay within 0 and 1 at every angle and wavelength: now a test
  (`MetalIORTest::edgedLobeReflectsNoMoreThanArrives`).
- `SpecularFresnel::albedoTerms` returns `terms` with only `first` set for a dielectric: the `Float8` members are
  zeroed by their default constructor. `reflectance` and `reflectanceAt` broadcast the cosine's four lanes to both
  halves (`Float8(Float4)` does). The lobe is passed by reference everywhere and kept by value in the hit's
  `BRDFParameters`.
- `SpecularFresnel::directionalAlbedo` and `multipleScattering` select around a division by E_1: both sides are
  needed for nearly every input, so a branch would gain nothing.
- The denoiser's passes are `schedule(dynamic, 4)` and its taps gathered 8 at a time, both measured before
  (`DONE/rendering-performance.md`, `DONE/simd-lane-buffers-filled-by-scalars.md`). `DepthSigma` is a runtime constant
  of 1 multiplied per block: nothing to gain.

## Verification

All fixes together in the working tree, beside another session's unfinished work on the environment light
(`EnvironmentSampler`, `SceneShader::sampleEnvironmentLight`), built in directories of their own.

- `release`: no warnings in the changed files. Tests: raytracing 1113 of 1113 (1093 before), scenemodel 234 of 234,
  raytracerui 57 of 57 (50 before).
- `high-precision`: scenemodel 234 of 234, raytracerui 57 of 57, raytracing 1115 of 1116:
  `SceneShaderTest::aSmallSunInTheEnvironmentLightsWithoutNoise` fails there, a test of the other session's unfinished
  work (it passes in `release`).
- `clang-release`: raytracing 1116 of 1116, scenemodel 234 of 234, raytracerui 57 of 57; no warnings in the changed
  code.
- The three check renders (`cornell-box`, `lighting`, `showcase`, the default configuration) against a build of the tree
  before the fixes: the PNGs are the same byte for byte, as are the ray and KD-tree counters and the irradiance records.
  CPU time of the trace over 3 alternating rounds: Cornell box 9.4 s for 9.1, Lighting 4.5 for 4.5, Showcase 10.2 for
  10.1, within the scatter of single runs (5 to 10 %). No fix changes what runs per ray, hit or sample, so no profile
  was taken.
- Not checked: the window of a high-precision build (C3: found and fixed by reading, the conversion itself is tested);
  `savePNG`'s failure paths (C1: the check renders save their PNGs through it).

The denoiser's fixes (D1, D2, D4, D5), on top of the above:

- Tests: raytracing 1121 of 1121 in `release`, `high-precision` and `clang-release` (five new ones of the denoiser,
  one of the metals' Fresnel curve; the other session's test passes in high precision now), raytracerui 57 of 57 and
  scenemodel 234 of 234 in `release`. No warnings in `ATrousDenoiser.cpp` with MSVC or clang-cl.
- The three check renders against the build before these fixes, 7 alternating rounds with `--pass-load`: the PNGs
  byte for byte the same, the counters and the irradiance records too. The denoising pass (the median of its
  `Pass denoising` times, while another build ran at low priority): Cornell box 54.1 to 52.5 ms, Lighting 59.1 to
  53.3, Showcase 60.4 to 54.2; single values scatter by 10 %, so: not slower (a pass over the pixels for the check,
  a copy of 8 MB less). The denoiser runs once per preview and not in full renders: no profile beyond that.
- Not checked: where a pixel that is no number would come from (none turned up in the check renders: the new log
  line didn't appear); F2 (read, not run).
