# The fixed costs of a frame's outputs

## Motivation

A render pays for its outputs whatever it shows. The output buffers, the maps' normalization, the view transform and
the 8-bit bitmap are done (`DONE/rendering-frame-output-costs.md`: a Whitted preview's frames while the camera moves
take 13 to 15 ms for 22 to 24). Open, found by the code review of 2026-12-22 (`code-review.md`, D2):

- A denoised preview builds its denoiser anew (`Raytracer::denoise`: `ATrousDenoiser(guides, albedos)`), and both
  allocate, zero and copy their buffers on one thread while the others wait: the constructor's gradients and reaches
  (24 bytes per pixel), `denoise`'s layers in and out (the colours 16 bytes each, the spectra 32 for the filtered
  ones, the luminance, the limited luminances, the context guide), and with one limited pixel the excess, its spectra
  and where it is, in and out (104 bytes more). Measured for 512 x 512 pixels with spectra (a temporary test, release,
  15 rounds, the least and the median): the constructor 1.9 and 2.1 ms, 1.4 and 1.5 of them its buffers; `denoise`'s
  own buffers 5.9 and 6.2 ms of a denoising of 33.4 and 36.5 (with the copy of the spectra, 8 MB, which is gone
  since: the spectra are moved in and out); the excess's 5.6 and 6.0 ms more of 46.7 and 50.8 with a limited pixel in
  every 30th. About a fifth to a quarter of the denoising, on one thread of 32.

And what the view transform still takes: 1.5 ms of a 512 x 512 preview's frame on the render's threads, a pixel at a
time (`RaytracerUI::shownOutputOf`, `color::agx`: four logarithms and a power per pixel, two of the logarithms of a
value that is the same in every lane).

## Scope

### 1. Candidates

- Expose and tone-map 8 lanes at a time (`color::agx` over `Float8` lanes: the two pixels of a block, or a pixel's
  two `agxBase` and its broadcast logarithms in one vector), bit for bit what the `Float4` one gives (a test over
  the lanes; `log256_ps` against `log_ps`, and in double precision).
- The denoiser's buffers kept between frames of one size (a workspace the `Raytracer` owns and hands to the
  denoiser), without the zeros that every pixel overwrites (`filtered`, the luminance: `resize` of a vector zeroes
  them); the excess's zeros written by the threads that find the limited pixels. The denoising pass's time
  (`--pass-load`) and a test that times these parts apart, as the one above did, tell what it gains.
- The frame's parts at a full window's size (the measurements so far are a preview's 512 x 512: the app has no
  option for the window's size, and full renders don't take the reused buffers).

### 2. Constraints

- The saved images and the maps stay byte-identical (`ray-traced.png`, `--save-hdr`, `--save-spectral`, the display
  modes); the progressive display keeps reading the running render's image (`RenderProgress`, the tiles counted as
  rendered).
- The UI's tests of the outputs (`RaytracerUI_test`) pass.

## Key files

- `sources/raytracing/src/raytracing/Raytracer.cpp` (`denoise`)
- `sources/raytracing/src/raytracing/ATrousDenoiser.cpp` (the constructor, `denoise`, `estimateVariance`)
- `sources/raytracerui/src/RaytracerUI.cpp` (`shownOutputOf`),
  `sources/raytracing/src/raytracing/shading/color/view_transform.cpp`
