# Render time: where it goes and what to cut

## Motivation

After the image tiles (`DONE/rendering-image-tiles.md`) the threads are busy and evenly loaded: what is left is the work
itself. A ray costs about 1.3 microseconds of CPU time even in the Cornell box with its 13 objects (16.8 million rays
in about 23 CPU seconds), a Whitted render of the same image takes about a tenth of the time: the time is mostly in
the shading and the sampling, not in the traversal.

## Where the time goes

Fast previews (512 x 512, 32 threads, `--pass-load`, medians of 3, 2026-11-30), with one feature switched off at a
time: the difference to the default render is roughly what the feature costs (the features overlap, the shares
don't add up to 100 %).

| Render                             | Cornell box | Lighting | Showcase |
|------------------------------------|-------------|----------|----------|
| Default                            | 1.16 s      | 0.48 s   | 1.17 s   |
| `--area-light-rays=0`              | 1.09 s      | 0.34 s   | 0.65 s   |
| `--diffuse-samples=0`              | 0.58 s      | 0.30 s   | 0.73 s   |
| `--irradiance-caching=0`           | 1.09 s      | 0.58 s   | 0.87 s   |
| `--glossy-samples=0`               | 1.19 s      | 0.46 s   | 0.88 s   |
| `--denoise=0`                      | 1.16 s      | 0.37 s   | 0.94 s   |
| `--max-trace-depth=1`              | 1.23 s      | 0.48 s   | 0.70 s   |
| Whitted (the three samples at 0)   | 0.13 s      | 0.08 s   | 0.17 s   |

Passes of the default render: the finest level of irradiance records 0.31 / 0.08 / 0.15 s (all levels of the Cornell
box about 0.45 s), the first round 0.52 / 0.20 / 0.72 s, the denoising 0.10 s in each.

- **Area lights' shadow rays** (up to 16 per hit and box or sphere light): the first round falls from 0.52 to
  0.31 s, 0.20 to 0.07 s and 0.72 to 0.27 s without them. The largest share in the Lighting scene (30 % of the
  render) and the Showcase (44 %).
- **Diffuse interreflection**, the irradiance records included: half of the Cornell box's render, 38 % of the
  other two. The records pass alone is about 40 % of a Cornell box preview.
- **The denoiser**: a fixed 0.1 s per preview, 9 to 20 % of it.
- **Glossy rays**: 24 % of the Showcase (gold, chrome, rough glass), nothing measurable in the other two.
- The single-run times scatter by about 10 % (the Cornell box without its denoiser or its glossy rays isn't
  slower): shares below that are noise.

A sampling profiler wasn't available (no administrator rights for ETW, no debug symbols in the release build): the
numbers above attribute by feature, not by function.

## Constraint

Full renders keep their image: byte-identical or within floating-point rounding. Only the fast preview may trade
image for time (other noise, coarser approximations), and then against a noise comparison
(`DONE/rendering-distribution-noise.md` has the method). Each change is checked as the root `CLAUDE.md` asks (render
time, counters, CPU load with `--pass-load`, render result of the three scenes).

## Candidates

### 1. Profile inside the app

- Finer time counters behind `--pass-load` (`StatisticsCookie` has the intersection and shading ticks already):
  shadow-ray traversal, the area lights' sampling and BRDF terms, the diffuse rays, the records' interpolation,
  the spectral conversions, per thread and summed.
- Or a real profile: debug symbols in the release build (`/Zi`, `/DEBUG`) and one elevated run of a sampling
  profiler (`VSDiagnostics.exe` or `xperf`, both installed).
- Result: the functions and their shares for the three scenes, preview and full render; the other candidates' order
  follows from it.

### 2. Area lights' shadow rays

- The same rays cheaper: done (`DONE/simd-scalar-hot-paths.md`): their points, directions, cosines, densities and
  BRDF terms come 8 at a time in `Float8` lanes, 6 times faster per sample, and the render times didn't move: the
  rays' traversal is what costs.
- Fewer rays, previews only: an adaptive count (a few rays first, the rest only where they disagree: penumbrae),
  or fewer at the hits of diffuse and glossy rays. Changes the noise: compare it.

### 3. Irradiance records kept between frames

- The records are world-space and don't depend on the view: keep the cache while only the camera moves, and trace
  records only where the new view's grids aren't covered. Most of the records pass (up to 40 % of a Cornell box
  preview) would go from every preview after the first.
- To settle: what invalidates the cache (any scene edit, the sample counts, the seed), the records' hero wavelengths
  per sub-sample set (a full render after previews has other sets), and that the first frame after an invalidation
  equals today's (the regression counters hold for it). A frame with kept records isn't byte-identical to one
  rendered from scratch: previews only, or full renders start from scratch.

### 4. Denoiser

- Its taps in lanes: done (`DONE/simd-scalar-hot-paths.md`): 8 taps' weights per `exp`, the pass takes 35 to 38 %
  less (0.05 to 0.06 s of a preview).
- It weighs most where previews are fast already (20 % of the Lighting scene's).

## Related backlog items

- `DONE/rendering-image-tiles.md`: the scheduling, `PassLoad` and `--pass-load`, the method for comparing builds
  (medians of alternating runs in one batch)
- `DONE/simd-scalar-hot-paths.md`, `DONE/simd-scalar-style-cleanups.md`: scalar chains in the shading and the
  denoiser, with the lesson of `sampleGGXNormal` (rewriting a dependent chain gains little, lanes of independent
  work do) and the measurements of the samples in lanes
- `DONE/rendering-distribution-noise.md`: the noise measurements for sampling changes
- `DONE/mesh-traversal-benchmark.md`: the traversal's own benchmark
