# Full renders: a denoiser that knows where it is wrong, and samples where it can't help

## Motivation

A full render of the Space Station takes an hour of CPU time and still shows noise, because it isn't denoised by
default: the denoiser blurs reflections on metals (RMS error 2.97 without it, 4.26 with it), although it is better in 8
of 9 test crops (`DONE/rendering-distribution-noise.md`). One setting for the whole image is the flaw. If each pixel
picked how strongly it is filtered, full renders could be denoised and take fewer samples.

Published gains at equal time, with filters picked per pixel by two half images: 8.6 times less squared error at 32
samples per pixel, 2.4 times at 128 (Rousselle et al. 2012, against plain sampling).

## What is there

- `ATrousDenoiser`: five passes, guided by normals, depths and albedos. A neighbour's weight also falls with its
  difference in brightness, against 4 standard deviations of the noise.
- That deviation is filtered along as if neighbours were independent. After the first pass they aren't: calculated, the
  variance is 2.7 times too low after the second pass and about 30 times after the fourth.
- `SubSampleSpread`, `AdaptiveRounds`: up to three further rounds of samples where the sub-samples' spread shows. They
  look at the raw pixel, not at what the denoiser would leave.

## Step 1: two halves

- Keep the sub-samples of a full render in two sums, the even and the odd ones of each round (9 are 5 and 4).
- Filter each half with three strengths, one of them "not at all". A half's error is measured against the **other**
  half: the squared difference minus the other half's variance. No reference needed.
- Smooth the errors a little, take the best strength per pixel, blend between them, and add the two halves.
- Cost: 4 to 6 runs of a filter that takes about 0.05 to 0.1 s at 512 x 512. Nothing beside a full render, too much for
  a preview.
- **Watch:** the halves share the photons and the irradiance records, whose errors neither of them sees. Sub-samples are
  stratified, so their variance is estimated too high, which is the safe side. Lamps with lines have a spread by the
  wavelength that isn't noise (`pairedError`).
- **Stop** if the metals crop isn't better than undenoised, or a texture or a reflection loses detail that one can see.

## Step 2: fewer samples

- With step 1 in: how many sub-samples give today's undenoised error? 9 to 4 is the hope.
- If it holds, a denoised full render becomes the app's default (`FULL_RENDER_DENOISE`), for the user to decide.

## Step 3: samples where the denoiser is unsure

- Send small random changes, plus and minus one deviation per pixel, through the filter 8 at a time in `Float8` lanes.
  How far the result moves is what noise is left (Firmino et al. 2023). Estimated: 8 % more time.
- The next round goes where that, against the tone curve, is large. In their tests half the samples gave the same
  error (2.01 times), 1.92 times with the display's curve instead of 1.49.
- They warn of small details that the first round missed, and of pixels judged by their own samples: a bias of -0.3 to
  -0.6 % was seen here before, so a pixel's own value must stay out as today.

## Beside it, a small fault

The adaptive rounds judge noise at exposure 0. An image brightened by two stops shows noise in its dark parts that got
no further samples. The threshold should use the exposure at the start of the render. A later change of the exposure
still only repaints.

## Not for this item

- **Networks** (Yan et al. 2025 survey them): they need training data and a GPU, and invent detail.
- **NFOR and similar regressions** (Bitterli et al. 2016): better by a third than picking filters, at 5 times the time.
- **A guide for the irradiance alone**, albedo divided out before filtering: right, and part of candidate C of
  `rendering-irradiance-caching.md`.

## Done when

- Full renders of Cornell Box, Light Colors, Studio, Space Station, Halloween and Interior have less RMS error against a
  reference than today's undenoised ones **in every crop**, the metals too, at the same samples.
- The same error with fewer samples, and the time saved, stand here in a table.
- No blotches: the error after a small blur isn't higher than without the denoiser.

## Sources

- Zwicker et al. 2015, "Recent Advances in Adaptive Sampling and Reconstruction for Monte Carlo Rendering",
  https://doi.org/10.1111/cgf.12592
  (`.documents/adaptive-sampling-denoising/zwicker-2015-adaptive-sampling-reconstruction-survey.pdf`)
- Firmino, Frisvad and Jensen 2023, "Denoising-Aware Adaptive Sampling for Monte Carlo Ray Tracing",
  https://doi.org/10.1145/3588432.3591537
  (`.documents/adaptive-sampling-denoising/firmino-2023-denoising-aware-adaptive-sampling.pdf`)
- Rousselle, Knaus and Zwicker 2012, "Adaptive Rendering with Non-Local Means Filtering":
  https://visualcomp.ucsd.edu/classes/cse274/fa21/papers/a195-rousselle.pdf
- Bitterli et al. 2016, "Nonlinearly Weighted First-order Regression for Denoising Monte Carlo Renderings":
  https://cs.dartmouth.edu/~wjarosz/publications/bitterli16nonlinearly.html
- Yan et al. 2025, a survey of deep learning for path tracing, https://doi.org/10.1145/3768618
  (`.documents/neural-rendering/yan-2025-deep-learning-path-tracing-survey.pdf`)

## Related backlog items

- `DONE/rendering-distribution-noise.md`: today's denoiser, adaptive rounds and their measurements
- `rendering-irradiance-caching.md`: gradients between pixels, the other way to spend fewer samples in full renders
- `rendering-sample-patterns.md`: less noise per sample

## Key files

- `sources/raytracing/src/raytracing/ATrousDenoiser.cpp`, `SubSampleSpread.cpp`, `AdaptiveRounds.cpp`
- `sources/raytracing/src/raytracing/Raytracer.cpp`: the rounds
- `sources/raytracerui/src/main.cpp`: the defaults
