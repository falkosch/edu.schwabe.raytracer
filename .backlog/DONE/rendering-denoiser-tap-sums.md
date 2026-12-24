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

## Resolution

### 1. Measured

No sampling profile: cycle counters around the parts (`__rdtsc`, temporary, one thread), previews of the three check
scenes and Dispersion, about 1000 M cycles per image for the denoiser with the counters' own 35 M per part in the
passes. The taps' gathers and weights (`gatherTaps`) are half: 380 to 430 M in the passes, 115 to 135 M in the
variance's estimate. The colours' and weights' sums 155 to 210 M, the variance's Gaussian 100 M, the spectra's sums
75 to 85 M, the excess 45 to 95 M, the moments of `estimateVariance` 40 to 50 M.

### 2. What went in

- **The variance's Gaussian** is a prepass per filter pass (`ATrousDenoiser::smoothVariance`, `Smoothing`):
  separable, along the rows 8 pixels at a time (the pixels before and after by gathers, with the pixels' surface
  flags as weights), then along the columns, whose blocks lie one below the other, with the root and the division
  8 at a time; the passes read the scale per pixel. 100 M to 8 to 10 M.
- **The weights' sum and the variance's** in lanes (`filterPass`: the blocks' weights summed, their squares times one
  gather of the variances per block), **the colours** tap by tap into a sum per block (one sum over all taps is a
  chain of 25 FMAs): 155 to 210 M to 120 to 200 M.
- **The moments of `estimateVariance`** in lanes from one gather of the luminances per block, the three sums by a
  transpose; the two brightest neighbours stay a loop, over the bits of the 3 x 3 block's lanes that are on the
  surface (at most 8): 40 to 50 M to 21 to 30 M.

### 3. What didn't

- The colours' sums by gathers of the channels (three more gathers per block, no loop over the taps): a tenth longer
  than the sum per block (132 to 234 M against 118 to 211 M), as the item expected of the spectra's 8.
- The spectra's sums per block: 78 to 98 M against 73 to 85 M, nothing gained; they keep their one sum. Gathers per
  bin weren't tried after the colours' lost.
- The two brightest neighbours as maxima over lanes: not built; the loop runs over a few bits.

### 4. Checks

- The denoising pass, old and new build side by side (6 rounds, alternating; medians). One thread each on a P-core
  of its own: Cornell box 0.326 s to 0.291 s (0.89), Lighting 0.331 to 0.309 (0.93), Showcase 0.333 to 0.308 (0.93),
  Dispersion 0.343 to 0.306 (0.89). All threads: 0.048 to 0.047 (0.99), 0.052 to 0.050 (0.98), 0.048 to 0.047
  (0.99), 0.049 to 0.051 (1.04): within the runs' scatter, the pass isn't bound by these sums there. The renders'
  durations as before.
- The previews change within rounding, as the sums add in another order: against the build before, the largest
  difference of an 8-bit channel is 1, in 16 (Cornell box), 38 (Lighting) and 17 (Showcase) of 262144 pixels, the
  channels' means the same to four decimals; the ray counters and the irradiance records unchanged. MSVC and
  clang-cl agree byte for byte in the three scenes.
- 1217 raytracing tests (`ATrousDenoiserTest` among them) pass in the release, high-precision and clang-release
  builds.

## Commits

- `a592ddee` refactor: the denoiser's sums in lanes: the variance's 3 x 3 Gaussian as a separable prepass per pass (smoothVariance), the weights' and the variance's sums and the moments of estimateVariance from the blocks' lanes, the colours tap by tap into a sum per block; the denoising pass 7 to 11 % faster on one thread, as before with all; previews within one 8-bit step in a few pixels, MSVC and clang-cl byte-identical
