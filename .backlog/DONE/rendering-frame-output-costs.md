# The fixed costs of a frame's outputs

## Motivation

A render pays for its outputs whatever it shows, and a quick preview (a Whitted preview while the camera moves: a few
milliseconds of tracing) pays the same as a full render. Found by the code review of 2026-12-22 (`code-review.md`,
S3 and D2); none of it is measured yet but the denoiser's buffers.

- `Raytracer::workerLoop` allocates and zeroes the image, the depth map, the timing map, the pass index map and,
  where asked, the spectral image anew for every render (16 MB at 512 x 512 in single precision with the spectra,
  each page touched for the first time by the render), and the UI lets go of the last render's at the same rate.
- After the trace, `normalizeEachChannel` runs over the timing map and the depth map (a pass for the range, a pass
  to scale; the depth map a third to replace the background's infinity), also for a cancelled render whose image
  nobody gets, and also when the display mode shows the image (the maps are only seen after E or in Save As).
- `RaytracerUI::showRenderedOutput` exposes and tone-maps the shown output into `outputHDR` and then converts that
  into an 8-bit `Bitmap` (`output`), which only the saved PNG / BMP and the GDI window (not the OpenGL one) read.
  Both loops run on the UI thread, one pixel at a time, per finished render and per change of the exposure.
- Each pixel reads the cycle counter twice for the timing map (`QueryPerformanceCounter` in `tracePixels`).
- A denoised preview builds its denoiser anew (`Raytracer::denoise`: `ATrousDenoiser(guides, albedos)`), and both
  allocate, zero and copy their buffers on one thread while the others wait: the constructor's gradients and reaches
  (24 bytes per pixel), `denoise`'s layers in and out (the colours 16 bytes each, the spectra 32 for the filtered
  ones, the luminance, the limited luminances, the context guide), and with one limited pixel the excess, its spectra
  and where it is, in and out (104 bytes more). Measured for 512 x 512 pixels with spectra (a temporary test, release,
  15 rounds, the least and the median): the constructor 1.9 and 2.1 ms, 1.4 and 1.5 of them its buffers; `denoise`'s
  own buffers 5.9 and 6.2 ms of a denoising of 33.4 and 36.5 (with the copy of the spectra, 8 MB, which is gone
  since: the spectra are moved in and out); the excess's 5.6 and 6.0 ms more of 46.7 and 50.8 with a limited pixel in
  every 30th. About a fifth to a quarter of the denoising, on one thread of 32.

## Scope

### 1. Measure

- The time from the last tile to the image on screen (the `Duration` line against the trace's own time, the UI
  thread's time in `onRenderComplete` / `showRenderedOutput`) for a Whitted preview and a default preview of the
  Cornell box, at 512 x 512 and at a full window's size. The share of page faults and `memset` in a sampling profile
  of a held camera key.

### 2. Candidates, by what the measurement shows

- Keep the frame's buffers between renders of the same size: a pool of two sets (the one the UI shows and the one
  being rendered), cleared only where a render needs zeros (the sums of sub-samples).
- Normalize the maps when they are shown or saved (`showRenderedOutput` for the timing and depth modes,
  `saveShownOutput`), not after every render; skip it for cancelled renders.
- Build the 8-bit `Bitmap` when it is asked for (`saveAsPNG`, the GDI paint), not per render.
- Expose and tone-map in parallel and 8 pixels at a time (`color::agx` over `Float8` lanes), as the denoiser's
  passes are scheduled.
- The denoiser's buffers kept between frames of one size (a workspace the `Raytracer` owns and hands to the
  denoiser), without the zeros that every pixel overwrites (`filtered`, the luminance: `resize` of a vector zeroes
  them); the excess's zeros written by the threads that find the limited pixels. The denoising pass's time
  (`--pass-load`) and a test that times these parts apart, as the one above did, tell what it gains.

### 3. Constraints

- The saved images and the maps stay byte-identical (`ray-traced.png`, `--save-hdr`, `--save-spectral`, the display
  modes); the progressive display keeps reading the running render's image (`RenderProgress`, the tiles counted as
  rendered).
- The UI's tests of the outputs (`RaytracerUI_test`) pass.

## Key files

- `sources/raytracing/src/raytracing/Raytracer.cpp` (`workerLoop`, `tracePixels`, `denoise`), `RaytraceOutput`
- `sources/raytracing/src/raytracing/ATrousDenoiser.cpp` (the constructor, `denoise`, `estimateVariance`)
- `sources/raytracerui/src/RaytracerUI.cpp` (`showRenderedOutput`, `saveShownOutput`),
  `WindowsRaytracerUI.cpp` (the GDI paint), `OpenGLWindowsRaytracerUI.cpp` (`uploadTexture`)
- `sources/raytracing/src/raytracing/common/HDRImage.cpp` (`normalizeEachChannel`), `Bitmap.cpp`

### Resolution

Measured with temporary timers around the parts (removed again), the Cornell box as a Whitted preview of 512 x 512
(`--glossy-samples=0 --area-light-rays=0 --diffuse-samples=0 --subsurface-samples=0`) over 40 camera moves
(`--camera-moves=40`), the medians of the frames after the fifth, release, 32 threads; a frame's period is the time
between two renders' `Duration` lines:

| Part                                                    | Before       | After   |
|---------------------------------------------------------|--------------|---------|
| The frame's period                                      | 22 to 24 ms  | 13 to 15 |
| The trace's first round (the pixels)                    | 10 to 11     | 10 to 11 |
| The output buffers, allocated and zeroed (`workerLoop`) | 3.8 to 4.2   | 0.5     |
| The two maps' normalization                             | 2.1 to 2.6   | 0.35    |
| The view transform (`color::agx` per pixel)             | 3.2 to 3.8   | 1.45    |
| Its display image, allocated                            | in the above | 0       |
| The 8-bit bitmap                                        | 0.25         | none    |
| The rest of the UI thread's `notifyUpdate`              | 0.7 to 1.2   | 0.01    |
| The texture's upload                                    | 0.4 to 0.5   | as before |

A default preview's frames (the same moves, denoised): 144 to 149 ms before, 137 to 142 after; single runs scatter by
as much as the 7 ms the parts add up to.

- **The view transform on the render's threads.** The UI thread exposed and tone-mapped each finished image in a
  parallel loop of its own: a second team of 31 threads beside the render's, which kept spinning after its loop
  while the next render ran on the same cores. With the teams sleeping between their loops
  (`OMP_WAIT_POLICY=PASSIVE`, an experiment) the period was 19 to 22 ms for 23, the normalization 1.45 ms for 2.1.
  Now the worker computes what the window shows before it hands the render over (`RaytracerUI::prepareOutput`,
  called by `OpenGLWindowsRaytracerUI::notifyUpdate`; `ShownOutput`, `shownOutputOf`): the UI thread takes it
  where the display mode and the exposure are still the ones it was made for (`preparedOutput`,
  `showRenderedOutput`), and computes it itself as before otherwise (a change of the mode or the exposure without
  a render). `displayMode` and `exposure` are atomics for it. The loop goes over chunks of 1024 pixels to the next
  free thread: with equal shares per thread it took 2.7 ms on the worker, the efficiency cores' shares last, in
  chunks 1.5.
- **The output buffers are kept** (`Raytracer::outputSets`, `takeOutputBuffers`): a render takes a set of the
  renders before that nobody else holds any more (no observer, no progress, no render: the shared pointers' counts),
  zeroed by the render's threads in one loop, or new buffers where there is none. Sets of the running render's
  resolution only, at most four, and none above 1024 x 1024 pixels, so that a full render's memory is released as
  before; two or three sets go round while the camera moves. Not "cleared only where a render needs zeros": all
  five are zeroed, 0.5 ms. The UI thread no longer releases 16 to 22 MB per frame either (1 ms of its
  `notifyUpdate`). The display images the same way (`RaytracerUI::displayImages`, the worker's; no zeros: every
  pixel is written).
- **The normalization's cost was subnormal numbers**, not its passes: with the background in view, the depth map's
  fourth channel (no depth: a missed ray's reach as it is) spans 3.4e38, its scale 1 / range is subnormal, and every
  pixel's product took a microcode assist: 2.1 to 2.6 ms for the two maps on 32 threads, 10 ms on one, 0.3 ms in the
  first frames, before the camera had moved the background into view. `HDRImage::normalizeEachChannel` maps a
  channel whose scale is subnormal to 0 now; the three channels that are saved and shown are scaled as before.
  A render that was stopped doesn't normalize its maps. Normalizing only when a map is shown or saved isn't built:
  0.35 ms per frame is left to gain.
- **The 8-bit bitmap is built when it is asked for** (`RaytracerUI::shownBitmap`: the saved PNG and BMP files, the
  first image, the GDI window's paint), not per render.
- **Not built: the cycle counter for the timing map** in place of `QueryPerformanceCounter` (twice per pixel): the
  first round took 11.6 ms with either (three alternating runs of 40 frames each).
- No subnormal numbers in the view transform (the loop with flush-to-zero and denormals-are-zero set took as long).
- Not measured: a full window's size (the app has no option for it, and renders above 1024 x 1024 pixels don't
  take the kept buffers), and no sampling profile of a held camera key (the timers named the parts).
- Tests: `Raytracer_test` (`aRenderTakesTheBuffersOfOneThatNobodyHoldsAnyMore`: the third render takes the first
  one's image again, the same pixels), `HDRImage_test`
  (`normalizeEachChannelMapsAChannelOfASubnormalScaleToZero`); `RaytracerUI_test` asks for the bitmap. 1219
  raytracing, 264 scenemodel and 61 UI tests pass in the release, high-precision and clang-release builds.
- `ray-traced.png`, `--save-hdr` (PFM) and `--save-spectral` byte-identical against the build before, with the ray
  counters: Cornell box, Lighting and Showcase as previews, the Cornell box after 6 camera moves (default and
  Whitted: the reused buffers), the Showcase after 3, Lighting as a full render; MSVC and clang-cl byte-identical
  in these. The depth map's fourth channel, which no file and no display reads, is 0 where it was subnormal.

### Resolution: the denoiser's buffers and the view transform in lanes

- **The denoiser's buffers are kept** (`ATrousDenoiser::Workspace`, `createWorkspace`, the constructor's third
  argument; `Raytracer::denoiserWorkspace`): the gradients and reaches, the layers in and out with their excess, the
  luminances, the limited luminances, the pixel contexts, the context guide and the smoothed variance's blocks. A
  denoiser takes them as the one before left them where the size is the same (a vector's `resize` and `assign`
  then allocate nothing): every pass writes every pixel of the layers it filters, and what a frame doesn't write
  is emptied first (the excess, the spectra, the guide). The reaches are zeroed by the constructor's threads.
  Without a workspace a denoiser has its own, as before (the tests). Frames above 1024 x 1024 pixels don't take
  the kept one. The frame's sums for the denoiser alike (`Raytracer::frameImages`, `frameImage`: the guides, the
  albedos and the moments, zeroed on the render's threads; 1.5 ms per frame before).
  The denoising pass of a default preview of the Cornell box (512 x 512, `--pass-load`, the medians of 35 frames
  after camera moves, four alternating runs each): 33.8 to 35.6 ms before, 20.9 to 21.9 after, more than the
  buffers' 6 to 8 ms on one thread measured before: the pages of new memory were also first touched by all the
  passes' threads at once. The frame's period 121 to 133 ms before, 108 to 121 after (the first round scatters).
  The first frame of a process gains nothing (its buffers are new).
- **The view transform shares its vectors** (`color::agx`): the colour and the grey of its brightest channel go
  through `agxBase` in the halves of one `Float8` (one logarithm and one polynomial for two), and the logarithms of
  the brightest channel and of the luminance are one call. The power stays the `Float4` one (in double precision
  it is `std::pow` per lane, not the exponential of a logarithm). Bit for bit the transform before, over 2 million
  colours (log-uniform from 1e-8 to 1e4, zeros, negatives, greys; a temporary test with the old code as the
  reference, the best of 10 alternating rounds): MSVC 55.2 ns per pixel before, 48.4 after, clang-cl 66.3 and
  44.4, double precision 121.3 and 116.1. About 0.2 ms of a preview's frame; two pixels per vector isn't built
  (the matrices and the power are per pixel).
- Tests: `ATrousDenoiser_test` (`aWorkspaceOfTheFramesBeforeGivesTheSameImages`: a frame with a limited pixel and
  spectra, one with pixel contexts and neither, the first again, each as with a workspace of its own). 1220
  raytracing, 264 scenemodel and 61 UI tests pass in the release, high-precision and clang-release builds.
- `ray-traced.png`, `--save-hdr` and `--save-spectral` byte-identical against the build before, with the ray
  counters: Cornell box, Lighting and Showcase as previews, the Cornell box after 6 camera moves, the Showcase,
  Dispersion and Lamps after 3 (limited pixels, pixel contexts), the Showcase at `--exposure=1.5`, Lighting as a
  denoised full render, Neon as a full render; MSVC and clang-cl byte-identical in these.

### Resolution: the parts left of a quick frame

By the frame budget of fluid rendering (a Whitted preview's 8 to 10 ms), what the parts above left was a sixth of a
frame. Measured by lines the pass load now logs per frame (`Frame buffers`, `Frame maps`, `Frame output`, and the
window's `Frame period: ..., shown in ...`), the medians after 8 frames of 60 camera moves, the build before and
after alternating (Cornell box, Whitted preview, 512 x 512):

| Part                              | Before  | After   |
|-----------------------------------|---------|---------|
| The buffers zeroed                | 0.45 ms | 0       |
| The maps scaled                   | 0.30 ms | 0       |
| The view transform                | 1.06 ms | 0.28 ms |
| The UI thread's part (the upload) | 0.44 ms | 0.44 ms |
| The frame's period                | 9.4 ms  | 8.2 ms  |

- **No pass of zeros**: the first round starts each pixel's sums at 0 where it writes them next (the image, the
  spectra, the pass index, the denoiser's guides, albedos and moments), `takeOutputBuffers` and `frameImage` hand
  the buffers on as they are. Against the pass, by a temporary switch in one build (6 alternating runs of 80
  moves): the period 3.86 ms with the pass, 3.46 without, the first round no slower (2.68 and 2.50 ms); default
  previews 108 and 105 ms.
- **The maps as measured** (`RaytraceParameters::rawMaps`, the UI's; off in the library): a display mode that shows
  a map scales a copy (`RaytracerUI::shownOutputOf`, into a display image), which is also what Save As saves.
- **The view transform by rows** (`color::agx(colours, displayed, count, scale)`): two pixels below white in every
  channel, whose hue share is 0, are the transform alone and go through it in the halves of one vector, without
  the grey's transform, the power and the second logarithm. Bit for bit the single colours' (4 million colours
  with values around 1, zeros, negatives, infinities and no numbers; a temporary test, the best of 10 alternating
  rounds): below white 48.4 ns per pixel before, 10.2 after (clang-cl 39.8 and 8.3, double precision 121 and 31),
  mixed colours 46.3 and 45.5. An image brighter than white all over gains nothing.
- Not built: the texture's pixels replaced in place (`glTexSubImage2D` for `glTexImage2D`): the UI thread's part
  0.41 to 0.43 ms either way.
- Tests: `view_transform_test` (`agxOfARowIsEachColoursOwn`), `RaytracerUI_test` (the map modes show and save
  scaled copies, the render's maps stay). 1221 raytracing, 264 scenemodel and 61 UI tests pass in the release,
  high-precision and clang-release builds.
- `ray-traced.png`, `--save-hdr` and `--save-spectral` byte-identical against the build before, with the ray
  counters: Cornell box, Lighting and Showcase as previews, the Cornell box after 6 camera moves (default and
  Whitted), the Showcase after 3 at `--exposure=1.5`, Dispersion and Lamps after 3, Neon after 2 at
  `--exposure=-2`, Lighting as a denoised full render, Neon as a full render; MSVC and clang-cl byte-identical in
  these. Default previews' render times as before (6 alternating pairs in each order: 67.9 and 68.9 ms).

## Commits

- `ff52a5c8` refactor: a frame's fixed output costs: the view transform on the render's threads (RaytracerUI::prepareOutput: the UI thread's second team stood in the next render's way), the output buffers and display images of renders before taken again (Raytracer::takeOutputBuffers), the 8-bit bitmap on demand (shownBitmap), no subnormal scale in normalizeEachChannel (the depth map's fourth channel: microcode assists), no normalization of stopped renders; a Whitted preview's frames 13 to 15 ms for 22 to 24, saved images and counters byte-identical
- `b84654af` refactor: the denoiser's buffers kept between frames (ATrousDenoiser::Workspace, the raytracer's; the frame's guide sums alike, Raytracer::frameImages): a preview's denoising pass 21 to 22 ms for 34 to 36; color::agx with its two transforms and two logarithms in shared Float8 vectors, bit for bit, 12 % faster with MSVC and 33 % with clang-cl; images, spectra and counters byte-identical
- `63b82b46` refactor: a quick frame's fixed parts: no pass of zeros over the reused buffers (the first round starts each pixel's sums where it writes them), the maps as measured for the UI (RaytraceParameters::rawMaps, a map mode scales a copy), color::agx by rows (two pixels below white share a vector, 10 ns for 48, bit for bit), the parts logged per frame with the pass load; a Whitted preview's frames 8.2 ms for 9.4, images, spectra and counters byte-identical
