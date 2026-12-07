# Scalar code in vectorized code: the style leftovers (done parts)

Carved out of `.backlog/simd-scalar-style-cleanups.md`. Open there: the box lights' clipping and highlight without
samples, the directional lights' constants, `anyHitInBlocks`, and what waits for gathers, `acos` and `asin`.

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

## Commits

- `9e1591df` refactor: scalar code in vectorized code becomes vector code
