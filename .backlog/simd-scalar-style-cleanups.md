# Scalar code in vectorized code: the style leftovers

## Motivation

`DONE/simd-scalar-hot-paths.md` moved the samples, lights, records and noise of the raytracer into SIMD lanes and
went through a survey of the scalar code left in vectorized paths. What it didn't take is here: code that extracts
components and builds vectors from them again, or chooses by scalar branches, where a rewrite is a matter of style
(no scalar fallbacks where vector operations exist), not of time. That item's lesson holds for all of it: rewriting
one dependent chain gains little or nothing (`sampleGGXNormal`: 34.3 against 33.3 ns), removing long-latency
operations and filling lanes with independent work does. So none of this is urgent, and a rewrite that measures
slower doesn't go in.

## Scope

### 1. Chains to rewrite with selects, swizzles and blends

Read from the code 2026-11-30, not measured. By how often they run:

- Per sample: `spectral::limitPeak` (a scalar compare and branch per glossy and diffuse ray; a `select`).
- Per shadow ray: `interfaceTransmission` / `transmitShadowRay` (take `x()` of a broadcast cosine and broadcast it
  again).
- Per ray or hit:
    - `primitives::outOfReach(const RayCast&, Float)`: a scalar test through broadcasts and a movemask, out of line,
      at every intersection test.
    - `BoundingSphere::nearestIntersection`: scalar compares extracted one at a time.
    - `Box::faceCoordinates`, `BoxFacesShader::sample`, the environment projections' non-angular parts
      (`environment_coordinates.cpp`), `spectral::shiftWavelengths` (lanes stored and rebuilt: a permute),
      `spectrumToXYZ` (three horizontal sums and scalar products).
    - `Raytracer.cpp`: `traceGlossyReflection`'s and `traceRoughTransmission`'s side by a scalar ternary
      (`traceDiffuseReflection` has the `select`); a scalar `log` of the timing per sub-sample of which the last one
      is kept; `traceTransmission`'s `exp(-min / spectralMax(...))`, in effect a step function (check the intent).
    - `Mesh`'s `anyHitInBlocks`: `texCoordsAndDistance` per hit lane (as a rule the first lane hits; the nearest
      query's loop takes one division per block).
- Per hit and light:
    - `pointLightIncidence` for sphere lights without samples and directional lights, which have no lane in
      `PointLightLanes` (a square root that is a `min`, a broadcast distance taken as a scalar), and
      `addPointLight`'s scalar highlight for them.
    - The directional lights' `std::sin` and `std::cos` of the angular radius per hit (constants of the light).
    - `SphereLightCap`'s constructor (`rlength3v` once).
    - `BoxLightFaces`' clipping (scalar, 29 of the constructor's 110 ns; the axes are constant per light),
      `nearestPoint` and `representativePoint` (the box lights' highlight without samples: the 3 faces in lanes).
    - `computeLitSphereFraction` (two `asin`, `cos`, `sin`).
- Per pixel and frame: `Raytracer::denoise`'s depth (`w / x` of a broadcast), `refinePixel`'s shift,
  `AdaptiveRounds::roundsOf` (3 x 3 neighbours with a branch each).

### 2. Measured, and not worth lanes as they are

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
- `NoiseGeneratorMap::sample`: one virtual call per octave. The octaves in lanes need a generator interface for 8
  points (`noise3` takes 10 ns for Perlin, 47 ns for Simplex since the corners are in lanes).

### 3. Blocked on the library

- `SpecularAlbedo`'s lookups per cosine (`diffuseShare` per shadow sample, `directionalAlbedo`): scalar grid
  positions and four table reads per call; the 8 cosines of a block are in a `Float8` already. Lanes need gathers
  (AVX2 `vgatherdps`, with AVX and SSE 4.2 versions that read lane by lane).
- `Sphere`'s `mapSpherical`, the angular environment projections, `sphereIrradiance`'s angles: no vector `acos` or
  `asin` (the vector `atan2` exists).

### 4. Constraints

- Only the vectorization library's operations, which carry their SSE 4.2, AVX and AVX2 versions; new operations go into
  the library at both tiers (`sources/vectorization/CLAUDE.md`).
- `--glossy-samples=0 --sphere-light-samples=0 --diffuse-samples=0` (Whitted) stays byte-identical where the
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
