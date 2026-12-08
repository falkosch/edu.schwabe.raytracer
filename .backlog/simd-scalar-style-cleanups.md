# Scalar code in vectorized code: the style leftovers

## Motivation

`DONE/simd-scalar-hot-paths.md` moved the samples, lights, records and noise of the raytracer into SIMD lanes and
went through a survey of the scalar code left in vectorized paths. What it didn't take is here: code that extracts
components and builds vectors from them again, or chooses by scalar branches, where a rewrite is a matter of style
(no scalar fallbacks where vector operations exist), not of time. That item's lesson holds for all of it: rewriting
one dependent chain gains little or nothing (`sampleGGXNormal`: 34.3 against 33.3 ns), removing long-latency
operations and filling lanes with independent work does. So none of this is urgent, and a rewrite that measures
slower doesn't go in.

The chains rewritten 2026-12-07 and 2026-12-08 (the albedo tables' lookups, the spheres' and sphere lights' angles,
the mesh's any-hit, the directional lights' constants) are in `DONE/simd-scalar-style-cleanups.md`, with their
measurements; the patterns they stand for are rules in the root `CLAUDE.md` ("Scalar code in vectorized code:
patterns to look out for"). The box lights' nearest and representative points are there too: no chain is
left to rewrite, and what follows is measured and stays as it is unless a variant wins.

## Scope

### 1. Measured, and not worth lanes as they are

- `spectral::limitPeak` as a `select` (2026-12-07): 1.4 to 2.1 ns per ray against the branch's 0.6 to 1.0 ns without
  a clamp (the default) and 1.6 to 2.4 ns against 1.2 to 1.7 ns with one: the select takes the division for every
  ray. Taken back; a form without the division (the clamp as a factor that is 1 for most rays) would have to round
  like `s * (limit / peak)`.
- `primitives::outOfReach(const RayCast&, Float)` as two scalar compares (`t != t || t >= maxDistance`) against its
  broadcasts and movemask (2026-12-07): 0.43 to 0.56 ns against 0.47 to 0.67 ns as local copies, within the noise;
  the compiler inlines either. Left as it is.
- `SubSampleSpread::displayValue`: one value per sub-sample; the vector `pow` takes 18 ns for it, the scalar one
  9.6 ns. Lanes would need a pixel's sub-samples together.
- `Bitmap(const Image&)`: 0.2 to 1.2 ns per pixel (parallel), under a third of a millisecond per 512 x 512 frame;
  three scalar conversions per pixel through a virtual `operator[]`.
- The display's `color::agx`: 38 ns per pixel on one thread, parallel in the UI's loop (under a millisecond per
  frame). Two pixels per `Float8` and the sigmoid in Horner form would halve it and round differently: every
  rendered image's bytes move once.
- `spectral::rgbToSpectrum` (Smits): 4.4 to 5.4 ns per call with random colours; its branch tree predicts well on a
  scene's few colours, and a branch-free form weighs all six bases.
- `WideKDTreeTraverser::findNearestIntersection`'s insertion sort of the hit lanes: over the hit lanes' bits only,
  coherent rays took 23 % more cycles and incoherent ones 2 to 8 % fewer (`DONE/simd-scalar-hot-paths.md`). A
  variant has to win on both, by the mesh benchmark.
- `AdaptiveRounds::roundsOf` (2026-12-08): 9.6 to 10.4 ns per pixel on one thread, 2.5 ms for a 512 x 512 frame
  before it is divided among the threads; 3 x 3 neighbours with a branch each, the pixel's own left out and the
  image's edges clamped. The 8 neighbours gathered into a `Float8` (their places and which are inside by a table
  over the edges the pixel lies on): 9.6 to 10.3 ns against 9.6 to 11.5 ns in that run, the same rounds for every
  pixel of the test, but the sum adds in another order. Adding all nine and subtracting the pixel's own would cancel
  where the pixel's error dominates.
- `NoiseGeneratorMap::sample`: one virtual call per octave. The octaves in lanes need a generator interface for 8
  points (`noise3` takes 10 ns for Perlin, 47 ns for Simplex since the corners are in lanes).
- `BoxLightFaces`' clipping at the horizon (`clipAtHorizon`, 2026-12-08): 7 to 8 ns per face one corner after the
  other. With the four edges' crossings and the four corners as 8 candidates in lanes, gathered into their places by
  a table over the corners' sides, and the corners from the face's own coordinates: 16 to 18 ns (the gathers read
  what was just stored; the library has no permutation of a register's lanes by an index vector, which could bring it
  to about the scalar loop's time, not below).
- The angular environment projections (`angularMapCoordinates`, `allSkyFisheyeCoordinates`, 2026-12-08): one `acos`
  per direction, 7.8 to 8.2 ns for the angular map; with the vector `atan2` of the angle's cosine and sine and the
  rest in lanes 8.7 to 9.7 ns. The all-sky fisheye is the same case and not measured on its own.
- `pointLightIncidence`'s branch around `sphereIrradiance`: most hits see the whole sphere, and a select would take
  the cut sphere's 14 ns (`DONE/simd-scalar-style-cleanups.md`) for every hit.

### 2. Constraints

- Only the vectorization library's operations, which carry their SSE 4.2, AVX and AVX2 versions; new operations go into
  the library at both tiers (`sources/vectorization/CLAUDE.md`).
- `--glossy-samples=0 --area-light-rays=0 --diffuse-samples=0` (Whitted) stays byte-identical where the
  rewritten code is on its path; compare the renders of all test scenes, Whitted and default (Cornell box ray counters
  too). Without `--diffuse-samples=0`, the diffuse rays and the denoiser are on the path. Given up for the box
  lights and the point lights (2026-11-30, their lanes round differently): there Whitted compares within rounding,
  apart from single pixels at the edges of hard shadows; the noise generators round differently since 2026-12-01.
- Measure each rewrite: a temporary micro-benchmark in the test DLL (removed afterwards) and the render times. A
  rewrite that gains nothing can still stay for the style; note it.
- Benchmark the variants as local copies in one translation unit (a library call adds about 1 ns), take the best of
  several rounds, alternate their order and repeat the run: the variant measured first came out up to 1.5 ns faster,
  more than the differences between the variants. Use every result in a checksum, or the compiler drops the work.
- Lanes filled from memory must not load what was just stored in smaller pieces (floats or halves written, the whole
  vector read): the store can't be forwarded, and the stall cost more than the lanes gained
  (`DONE/simd-scalar-hot-paths.md`, the box light). Build the vector from registers instead.
- A vector function for one value loses: the vector `pow` takes twice the scalar one's time for a single value.
- Conventions: explicit broadcasts (`xxxx`), constant functions (`Zero<Float4>()`), frames as `MFloat4x4` rows.

## Key files

- `.backlog/DONE/simd-scalar-hot-paths.md` -- what was done, the measurements and their method
- `sources/raytracing/src/raytracing/shading/brdf/VisibleNormalSampler.cpp`, `shading/BoxLightFaces.cpp`,
  `shading/PointLightLanes.cpp`, `common/noise/PerlinNoiseGenerator.cpp`,
  `sources/vectorization/src/vectorization/v_f32_3x8/` -- the done examples
- `sources/raytracing/src/raytracing/shading/SceneShader.cpp`, `Raytracer.cpp`, `shading/spectral/`,
  `sources/primitives/src/primitives/` -- the chains
