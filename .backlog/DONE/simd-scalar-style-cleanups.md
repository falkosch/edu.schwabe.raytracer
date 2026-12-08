# Scalar code in vectorized code: the style leftovers

The whole item, moved in four parts. Its last part (section 4) is what was measured and stays scalar, with the
numbers a new variant has to beat, and the item's constraints.

## 1. Chains to rewrite with selects, swizzles and blends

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
- Per hit and light:
    - `pointLightIncidence` for sphere lights without samples and directional lights, which have no lane in
      `PointLightLanes` (a square root that is a `min`, a broadcast distance taken as a scalar).
    - `SphereLightCap`'s constructor (`rlength3v` once).
    - `computeLitSphereFraction` (two `asin`, `cos`, `sin`).
- Per pixel and frame: `Raytracer::denoise`'s depth (`w / x` of a broadcast), `refinePixel`'s shift.

### Resolution

Worked through 2026-12-07. The patterns behind the findings are rules in the root `CLAUDE.md` ("Scalar code in
vectorized code: patterns to look out for"), one instruction per pattern:

- **Extract and rebuild**:
    - `spectral::shiftWavelengths` permutes the lanes across the halves (`lowerHalf`, `upperHalf`, new for
      `v_f32_8`, swizzles and blends of the halves, `Float8(lower, upper)`) and selects the direction.
    - `fisheyeDomeCoordinates` and `mirrorBallCoordinates` blend their lanes and take a vector of signs; the angular
      projections wait for `acos`.
    - `refinePixel`'s shift stays in broadcasts (`xxxx`, `yyyy`).
- **Broadcast round trip**:
    - `interfaceTransmission` takes the cosine as the `Float4` it is (`smoothedNdotI`, `dot3v`).
    - `SphereLightCap`'s constructor and `computeLitSphereFraction` keep the distance as `length3v`.
    - `pointLightIncidence` takes the sphere's sine as `min(radius / distance, MaxSphereSin)` in lanes instead of the
      root of the clamped square. The branch around `sphereIrradiance` stays (its `acos` and `atan` are scalar).
- **Scalar choice of a vector**:
    - `traceGlossyReflection`, `traceRoughTransmission` and `traceTranslucency` select their normals' side
      (`smoothedNdotI < 0`, `convert<Float4::VectorBoolType>(leavingMaterial)`) instead of multiplying with 1 or -1.
    - `Box`'s `faceCoordinates` clamps, flips and picks its coordinates by masks of the normal.
- **Mask lanes tested one by one**:
    - The sphere's coefficients (`BoundingSphere.cpp`) combine their three conditions into one mask and test it
      once.
    - `BoxFacesShader::sample` takes the face's axis and side from the bits of two comparisons.
- **Horizontal reductions one by one**: `spectral::spectrumToXYZ` sums X, Y and Z in the lanes of one vector (the
  halves' sums as the rows of a `Float4x4`, a `transpose`), in `horizontalSum`'s order.
- **Long-latency scalar operations**:
    - `halfAngleSum` (`shading/half_angle_sum.h`) gives `computeLitSphereFraction` the cosine and sine of half the
      sum of two angles from their sines: the angles' cosines as one square root of a `Float4`, the sum's cosine
      and sine from one product, the half angle's larger term by a root and the other by a division (no
      cancellation for a sphere just above the horizon). No `asin`, `cos` or `sin`.
    - `traceTransmission`'s bound of the transmitted share is the step it was: a `select` on the largest absorption
      length (the `exp` of -FLT_MIN over it gave 1 for every length above about 1e-36, and 0 for 0).
    - The timing map takes one logarithm per pixel, of its last sub-sample as before, not one per sub-sample.
- **Found done**: `Raytracer::denoise`'s depth is `ATrousDenoiser::meanGuides` by now, in vectors.
- **Taken back, measured**: `limitPeak` as a `select` is slower than its branch; `outOfReach(const RayCast&, Float)`
  as scalar compares is no faster than its broadcasts. Both are in the open item's section 2.

### Measurements

Micro-benchmark (temporary, in the test DLL, release; the variants as local copies in one translation unit, 2^22
calls per round over 1024 random inputs, the best of 7 rounds, 4 passes in alternating order, two runs; every
result in a checksum, equal between the variants):

| ns per call                                        | before       | after        |
|----------------------------------------------------|--------------|--------------|
| `limitPeak`, without a clamp (taken back)          | 0.59 to 1.03 | 1.37 to 2.09 |
| `limitPeak`, with a clamp (taken back)             | 1.16 to 1.73 | 1.55 to 2.35 |
| `shiftWavelengths`                                 | 2.17 to 2.96 | 1.70 to 2.23 |
| `spectrumToXYZ`                                    | 2.48 to 4.40 | 1.90 to 2.71 |
| `Box`'s `faceCoordinates`                          | 1.92 to 3.04 | 2.10 to 3.02 |
| the sphere light's middle (`halfAngleSum`)         | 12.9 to 21.6 | 4.10 to 5.50 |
| `BoxFacesShader`'s face                            | 1.56 to 3.79 | 1.39 to 2.14 |
| `outOfReach(const RayCast&, Float)` (not changed)  | 0.47 to 0.78 | 0.43 to 0.88 |

`faceCoordinates` gains nothing (its branches on random faces, which a scene's predict better) and stays for the
style. The other chains (the sides, the cosines and distances kept as broadcasts, the sphere's mask, the dome and
the mirror ball) are the same operations per lane and weren't timed one by one.

Renders (fast preview 512 x 512, below normal priority, 5 alternating runs per build; before is the tree without
these changes):

| Scene (seconds) | Duration, before | after         | Trace CPU, before | after         |
|-----------------|------------------|---------------|-------------------|---------------|
| cornell-box     | 0.575 (0.667)    | 0.605 (0.664) | 13.89 (14.42)     | 13.91 (14.64) |
| lighting        | 0.333 (0.374)    | 0.373 (0.379) | 7.70 (8.02)       | 7.08 (7.81)   |
| showcase        | 0.622 (0.682)    | 0.641 (0.647) | 15.44 (15.97)     | 13.70 (15.22) |

The minimum of the runs with their median in parentheses: within the noise, as the item expected.

- Images: byte-identical in all three scenes, default and Whitted (`--glossy-samples=0 --area-light-rays=0
  --diffuse-samples=0`). `spectrumToXYZ` keeps `horizontalSum`'s order of additions, the rewrites add no FMA, and the
  sphere lights' new rounding (the half angle, the sine without the root) moved no pixel of these scenes.
- Counters: the same ray, KD-tree and record counts in all six renders.
- CPU load: unchanged (the first round's imbalance 1.00 to 1.01, 21 to 26 cores busy).
- Tests: `half_angle_sum_test` (against `asin`, `cos` and `sin` over the angles' range, a small sum's sine, a
  negative sum, both angles at a quarter turn), `halvesHoldTheirLanes` (`v_f32_8`'s accessors); the forms', shaders',
  spectral and lights' tests unchanged. All pass in `release`, `high-precision` and `clang-release`.

## 2. The chains of 2026-12-08

- Per ray or hit:
    - `Mesh`'s `anyHitInBlocks`: `texCoordsAndDistance` per hit lane (as a rule the first lane hits; the nearest
      query's loop takes one division per block).
- Per hit and light:
    - The directional lights' `std::sin` and `std::cos` of the angular radius per hit (constants of the light, which
      need a place per frame: `LightInfo::angularRadius` is a plain member that the scene model sets).

Blocked on the library until the gather existed (`94fbcfea`, `DONE/simd-lane-buffers-filled-by-scalars.md`):

- `SpecularAlbedo`'s lookups per cosine (`diffuseShare` per shadow sample, `directionalAlbedo`): scalar grid
  positions and four table reads per call; the 8 cosines of a block are in a `Float8` already. Lanes need gathers
  (AVX2 `vgatherdps`, with AVX and SSE 4.2 versions that read lane by lane).
- `Sphere`'s `mapSpherical`, the angular environment projections, `sphereIrradiance`'s angles (and with them the
  scalar branch around it in `pointLightIncidence`): no vector `acos` or `asin` (the vector `atan2` exists).
- `AdaptiveRounds::roundsOf` (per pixel and frame: 3 x 3 neighbours with a branch each, the pixel's own left out and
  the image's edges clamped): 8 neighbours in a `Float8` need a gather too, or a store of the errors with a border.
  Adding all nine and subtracting the pixel's own would cancel where the pixel's error dominates.

### Resolution

- `anyHitInBlocks` divides once per block (`detT / determinant < maxDistance` in lanes, the hit bits of the lanes
  within reach, the first of them): the mesh benchmark's any-hit queries between -0.3 and -1.1 % by the median of 7
  runs, within its noise, the checksums equal. Kept for the style.
- `LightInfo::setAngularRadius` keeps the radius with its sine and cosine (`angularRadius()`,
  `angularRadiusSine()`, `angularRadiusCosine()`, with a test); the shader's three sites read them.
- `SpecularAlbedo::schlick` and `dielectric` take 8 cosines (`Float8`): the grid positions in lanes, the entries
  gathered and mixed in the order of the lookup of one cosine, so the values are the same (tests compare them
  lane by lane, at the table's ends, beyond them and for a lane that holds no number). `SpecularFresnel::albedoTerms`
  gives a block's values and `directionalAlbedoOf` a lane's albedo per wavelength; the shader's six sample loops take
  the diffuse share of a block of shadow samples from them (`diffuseShareTerms`, `diffuseShareOf`). Byte-identical
  previews.
- Two angles are two lanes of one vector `atan2`, `acos(c)` as the angle of the point `(c, sqrt(1 - c^2))`:
  `sphereIrradiance` (Snyder's formula), `mapSpherical` (`v_f32_4`, `v_f64_4`) and the latitude-longitude
  environment projection. They round differently: of the ten scenes' previews 11 channel values of the Cornell box
  and 5 of Lighting moved by one step of 255, the others are byte-identical, the counters equal.
- `AdaptiveRounds::roundsOf` is measured and stays (section 4).

### Measurements

A temporary test of the test DLL, local copies, every result in a checksum, two to four alternating runs:

| Code                                     | Before, ns       | After, ns |
|------------------------------------------|------------------|-----------|
| `schlick` for 8 cosines                  | 32 to 50         | 13 to 15  |
| `sphereIrradiance`'s two angles          | 29 to 31         | 14        |
| `AdaptiveRounds::roundsOf`, per pixel    | 9.6 to 10.4      | (stays)   |

The first of the lanes' runs took 62 ns (the tables' pages untouched). The dielectric table's lanes and
`mapSpherical` aren't measured on their own. Process CPU time of a preview on one pinned thread, the least (the
median) of 5 to 6 alternating rounds, seconds:

| Scene         | Before        | Schlick's lanes, sphere irradiance | With the dielectric's, `mapSpherical` |
|---------------|---------------|------------------------------------|---------------------------------------|
| `cornell-box` | 6.203 (6.281) | 6.047 (6.328)                      | 5.922 (6.062) -> 5.875 (5.984)        |
| `lighting`    | 3.422 (3.531) | 3.234 (3.438)                      | 3.125 (3.234) -> 3.234 (3.250)        |
| `showcase`    | 7.484 (7.828) | 7.641 (7.734)                      | 7.719 (7.750) -> 7.578 (7.703)        |

The last column's pairs are a run of their own (before -> after). Within the rounds' spread but for Lighting's
first step (-3 to -5 %). All six test DLLs in `release`, `high-precision` and `clang-release` (3789, 128, 94, 988,
178, 41 tests); clang's previews equal to MSVC's in six scenes. The vectorization tests at AVX (3789) and SSE 4.2
(3561) with MSVC and clang-cl, in throwaway builds.

## 3. The last chains (2026-12-08)

### Chains to rewrite with selects, swizzles and blends

Read from the code 2026-11-30, not measured. By how often they run:

- Per hit and light:
    - `addPointLight`'s scalar highlight for sphere lights without samples and directional lights, which have no
      lane in `PointLightLanes`.
    - `BoxLightFaces`' clipping (scalar, 29 of the constructor's 110 ns; the axes are constant per light),
      `nearestPoint` and `representativePoint` (the box lights' highlight without samples: the 3 faces in lanes).

### One angle per call

- The angular environment projections (`angularMapCoordinates`, `allSkyFisheyeCoordinates`): one `acos` per
  direction. The vector `atan2` took 14 ns for the two angles that `std::acos` and `std::atan` took 31 ns for
  (`DONE/simd-scalar-style-cleanups.md`): for one angle that is no gain to expect, and it isn't measured.
- `pointLightIncidence`'s scalar branch around `sphereIrradiance`.

### Resolution

- `BoxLightFaces::nearestPoint`: a face's edges in the lanes of a `Float3x8` (the lanes past them from the first
  corner to itself), the sides of the perpendicular's foot, the edges' nearest points and their distances at once,
  the nearest by the lanes' minimum. Where two candidates are equally near, the first edge's is taken, not the first
  corner.
- `BoxLightFaces::representativePoint`: the face's coordinates along U and V in two lanes (`MFloat4x4 * v`, one
  division), the three lengths of the ray that runs away as one root; the branch between the two rays stays.
- `addPointLight`'s highlight for sphere lights without samples and directional lights was vector code already:
  `highlightFrom` takes lane 0 of the lobe's value and Fresnel cosine for 8 directions (`1dc76d80`). What is scalar
  there is the choice of the spread, one value per light.
- The clipping, the angular projections and `pointLightIncidence`'s branch are measured and stay (section 4), each
  with its numbers in a comment.

### Measurements

A temporary test of the test DLL, local copies, every result in a checksum, three alternating runs, the best of 15
rounds each; faces of a box seen from 4096 random points (facing them, with any normal, and in front of a face):

| Code                                  | Before, ns  | After, ns      |
|---------------------------------------|-------------|----------------|
| nearest point of a face, beside it    | 30 to 43    | 12.5 to 18     |
| nearest point of a face, in front     | 11 to 12    | 7 to 8         |
| representative point of a face        | 7.4 to 11.2 | 5.7 to 9.3     |
| clipping a face at the horizon        | 7 to 8      | (16 to 18)     |
| angular map's coordinates             | 7.8 to 8.2  | (8.7 to 9.7)   |
| `AdaptiveRounds::roundsOf`, per pixel | 9.6 to 11.5 | (9.6 to 10.3)  |

In brackets: not taken. Both points are on the path without shadow rays only (`--area-light-rays=0`). The 18
scenes' previews, default and Whitted, and three full renders against the build before: byte-identical with equal
counters but the Whitted Showcase, where 2 channel values moved by one step of 255.

## 4. What is measured and stays (2026-12-08)

### Measured, and not worth lanes as they are

- `spectral::limitPeak` as a `select` (2026-12-07): 1.4 to 2.1 ns per ray against the branch's 0.6 to 1.0 ns without
  a clamp (the default) and 1.6 to 2.4 ns against 1.2 to 1.7 ns with one: the select takes the division for every
  ray. Taken back; a form without the division (the clamp as a factor that is 1 for most rays) would have to round
  like `s * (limit / peak)`.
- `primitives::outOfReach(const RayCast&, Float)` as two scalar compares (`t != t || t >= maxDistance`) against its
  broadcasts and movemask (2026-12-07): 0.43 to 0.56 ns against 0.47 to 0.67 ns as local copies, within the noise;
  the compiler inlines either. Left as it is.
- `SubSampleSpread::displayValue`: one value per sub-sample; the vector `pow` takes 18 ns for it, the scalar one
  9.6 ns. Lanes would need a pixel's sub-samples together. Tried 2026-12-08, the luminances kept in a `Float8` and
  one `pow` per 8 of them (and before the error is read), per pixel: 61 to 65 ns against 40 to 42 ns for 2 x 2
  sub-samples, 115 to 119 ns against 88 to 90 ns for 3 x 3 (the default), 121 to 127 ns against 150 to 154 ns for
  4 x 4, 225 to 230 ns against 239 to 245 ns for 5 x 5; the errors differ by up to 1e-4 of their value (2 x 2:
  4e-3). Slower at the default: stays.
- `Bitmap(const Image&)`: 0.2 to 1.2 ns per pixel (parallel), under a third of a millisecond per 512 x 512 frame;
  three scalar conversions per pixel through a virtual `operator[]`.
- The display's `color::agx`: 38 ns per pixel on one thread, parallel in the UI's loop (under a millisecond per
  frame). Two pixels per `Float8` and the sigmoid in Horner form would halve it and round differently: every
  rendered image's bytes move once.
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
  points (`noise3` takes 10 ns for Perlin, 47 ns for Simplex since the corners are in lanes). Tried 2026-12-08 for
  Perlin's: a point per lane, the cell's 8 corners one after the other, the permutations and the gradients'
  components gathered (30 gathers): 65 to 67 ns for 8 octaves against 70 to 75 ns one by one, so slower for the
  maps of 4 octaves, and the values differ in their last bits. Taken back.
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

### Constraints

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

### Resolution

- `spectral::rgbToSpectrum` (Smits) had a tree of branches over the six orders of the channels (4.4 to 5.4 ns per
  call with random colours, measured 2026-12-07). Now the channels are sorted in lanes (`min`, `max`), the weights
  are their differences, and the secondary colour and the primary come from two tables by the bits of one
  comparison (`rgb <= yzxw(rgb)`): the same values, lane for lane, for 3 x 4096 colours of the temporary test. 2.3
  to 2.7 ns against 4.9 to 7.8 ns for random colours and for a palette of six, 2.6 to 2.8 ns against 2.2 to 2.3 ns
  where a quarter of the calls is black or grey (which the branches predict). 1 to 3 % of the samples of a full
  render were in it (Materials 2.9 %, Cornell box 1.1 %, Showcase 0.8 %); the previews' CPU time on one core is
  within the rounds' spread (Cornell box 4.89 (5.06) -> 4.66 (5.00) s, Lighting 2.48 (2.61) -> 2.47 (2.56),
  Materials 2.31 (2.39) -> 2.31 (2.41), Showcase 6.52 (6.66) -> 6.58 (6.78); the least and the median of 5).
  The 18 scenes' previews, default and Whitted, and three full renders are byte-identical with equal counters.
- The sub-samples' display values and the noise maps' octaves were tried in lanes and stay as they were (above).
- Everything else in the list above is a decision with its measurement: nothing of the item is left to rewrite. A
  new variant of one of them is a new item, with the list's numbers as its baseline.

## Commits

- `9e1591df` refactor: scalar code in vectorized code becomes vector code
- `e43e434c` refactor: lane buffers become vector code; the albedo tables, angles and the box light's points in
  lanes
- `f11611fd` perf: rgbToSpectrum sorts the channels in lanes and looks its spectra up by their order
