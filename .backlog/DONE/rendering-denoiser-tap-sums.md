# The denoiser's weighted sums in lanes

## Motivation

`ATrousDenoiser::gatherTaps` computes a pixel's taps and their weights 8 at a time ("The denoiser's taps" in
`.backlog/DONE/simd-lane-buffers-filled-by-scalars.md`), but what the passes do with them is still one tap at a
time, in loops over the valid lanes' bits (the code review of 2026-12-22, `code-review.md`, D3):

- `filterPass`, per pixel and pass (5 passes of 25 taps): the colours' sum (`multiplyAdd(weight, color, sum)`) and
  the weights' (a `Float4(1, tapWeight * w(color), 0, 0)` built per tap), then the same loop again for the spectra
  and a third time for the excess and its spectra, each reading `taps.weights[block][lane]` and
  `taps.indices[block][lane]` lane by lane.
- `estimateVariance`, per pixel (48 taps): `Float4(1, l, l * l, 0)` built per tap for the moments, with the scalar
  search for the two brightest neighbours in the same loop.
- `filterPass`'s 3 x 3 Gaussian of the variance: nine scalar taps with a branch each (`inside`, `seesSurface`) per
  pixel and pass, a `Float4` built per tap.

That item kept the sums tap by tap on purpose: the check renders stayed byte-identical, and the other rounding was
"accepted 2026-12-08 but not needed". The denoising is 0.034 to 0.05 s of a preview (6 to 13 % of its wall time,
about 0.7 s of CPU), and one thread on one core takes 0.26 to 0.27 s for it (that item's measurement).

## Scope

### 1. Measure

- A sampling profile of the denoising pass in the three check scenes and Dispersion (an excess layer in every
  pixel's taps): the shares of `gatherTaps`, the sums' loops and the Gaussian. The sums are worth the work only if
  they are a large part beside the gathers and the `exp`.

### 2. Candidates

- The weights' sum and the variance's as horizontal sums of `taps.weights[block]` and of its square times the
  gathered `w` (two gathers less per tap than the colours need); the moments of `estimateVariance` the same way
  from the gathered luminances.
- The colours' sums per channel from gathers of the pixels' components (`Float3x8`), the spectra's per bin: 8 gathers
  per block for the spectra, which may lose against 8 loads of `Float8`s per valid tap; measure both.
- The variance's Gaussian as a prepass per filter pass (separable: rows, then columns, with the pixels' surface
  flags as weights), or its nine taps as one block of gathers.
- The two brightest neighbours from the 3 x 3 block's lanes (a maximum, the mask of its lane, a second maximum).

### 3. Constraints

- The sums in lanes add in another order: the previews of all scenes change within rounding (full renders aren't
  denoised). Compare the three check renders within rounding (the largest difference of an 8-bit channel, the
  means), say so, and take new baselines; MSVC and clang-cl must still agree byte for byte.
- A variant that isn't faster doesn't go in: the old and the new variant side by side in a temporary test, the
  denoising pass with one thread and with all (`--pass-load`), alternating runs.
- `ATrousDenoiserTest` passes in the three presets.

## Key files

- `sources/raytracing/src/raytracing/ATrousDenoiser.cpp` (`filterPass`, `estimateVariance`, `contextGuide`, which
  sums in lanes already)
- `tests/raytracing.native-test/src/raytracing/ATrousDenoiser_test.cpp`
