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
