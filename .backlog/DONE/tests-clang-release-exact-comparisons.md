# Two exact comparisons fail in the clang-release tests

## Motivation

The `clang-release` preset builds, but two tests fail there (2026-11-30, found while checking the other presets for
`DONE/rendering-image-tiles.md`; the `release` and `debug` presets pass all tests):

- `rotateByQuarterTurnsIsExact` (`tests/vectorization.native-test`, `m_f32_4x4/functions_test.cpp`): "Expected:<1>
  Actual:<1> - y", a difference in the last bit of a rotation by a multiple of 90 degrees. `50521b5` made these
  rotations exact for MSVC.
- `allSkyFisheyeRadiusIsLinearInTheAngleToTheZenith` (`tests/raytracing.native-test`,
  `shading/shaders/environment_coordinates_test.cpp`): "Expected:<0.5> Actual:<0.499912> - zenith in the center: v".

Both compare exactly, in code the image tiles work didn't touch (the vectorization library is unchanged by it).
Whether they failed before wasn't checked: no clang build of an earlier commit was made.

## Scope

- Find since when they fail: build `clang-release` at `2667445` (before the image tiles) and at `50521b5`'s parent.
- `rotateByQuarterTurnsIsExact`: which operation rounds differently under clang-cl (`-ffp-contract=fast`,
  `-fassociative-math`, `-freciprocal-math`: a fused or reassociated product in the rotation's sine and cosine);
  make the quarter turns exact there too, as `50521b5` did for MSVC.
- `allSkyFisheyeRadiusIsLinearInTheAngleToTheZenith`: 0.499912 is off by 9e-5, more than a last bit: the angle's
  computation (`acos`, `atan2` near the zenith) under clang's flags; fix the computation or give the test the
  tolerance the projection really has.

### Resolution

Both had one cause, `normalize3` (`v / sqrt(dot3(v, v))`, `v_f32_4/functions.cpp`): under `-freciprocal-math` LLVM
turns a division by a square root into an rsqrt estimate (`vrsqrtss` / `vrsqrtps`) with one Newton-Raphson step,
off in the last bit. A probe with the project's clang flags gave `normalize3(1, 0, 0)` = 0.99999994 and
`normalize3(1, 1, 0)` one bit below `sqrt(0.5)`. MSVC doesn't substitute estimates, and the vectorization library's
approximations are opt-in (`VECTORIZATION_APPROXIMATIONS`, off).

- Since when: since the tests were written, so no builds of earlier commits. `normalize3`'s division is from 2019,
  the clang flags from `0a46f81` (2026-04-25), the tests from `c0cb94e` (2026-11-23) and `50521b5` (2026-11-25).
- `rotateByQuarterTurnsIsExact`: the quarter turns were exact under clang too (quarter turns -1 and 1, remainder 0,
  its cosine 1 and sine 0); the axis `normalize3(1, 0, 0)` wasn't. The rotated z axis's y was that axis's x,
  0.99999994, and the matrix's x on the diagonal its square, 1 - 2 ulp.
- `allSkyFisheyeRadiusIsLinearInTheAngleToTheZenith`: the test's `normalize3(0, 1, 0)` gave y = 0.99999994, and
  `acos(0.99999994)` is 3.45e-4: 0.4 * 3.45e-4 / (pi / 2) = 8.8e-5 from the center, the 0.499912. The projection
  computes right. `acos(y)` turns the last bit of y at the zenith into 3.45e-4 radians (`atan2` of the horizontal
  length and y wouldn't); that is 8.8e-5 of the image's width, left as it is.
- Fix: no reciprocal estimates, `-mrecip=none`, in the root `CMakeLists.txt` for clang-cl (`/clang:-mrecip=none`)
  and for clang's GCC-style frontend (not built here). GCC uses `rsqrtss` only with `-funsafe-math-optimizations`,
  `-ffinite-math-only` and `-fno-trapping-math`, which the project doesn't set.
- The flag must reach every compile unit: with ThinLTO a function keeps the attributes of the unit it was compiled
  in. The probe built with `-mrecip=none` against the library built without it had an exact `normalize3` (inlined
  into the probe) but still the inexact `rotate` (not inlined).
- Also fixed: `selection_overlay_test.cpp` (`tests/raytracerui.native-test`) didn't compile with clang since
  `53ce098`: it assigned `{x, y, z}` to a `Float3`, whose three-component constructor is explicit (MSVC accepts it).
- Tests: `clang-release` passes all five suites but `sequencePointsInLanesAreTheSequencesPoints` (open); `release`
  passes all of them (3060 tests), its binaries unchanged.

Renders (2026-12-01): `clang-release` before and after, the three check scenes, fast preview, `--pass-load`, 3
alternating runs each in one batch (below-normal priority, no window), plus one MSVC `release` render as reference.
Images and counters are the same in every run of a build.

| Scene       | Duration before | Duration after | Pixels changed | Irradiance records (before / after / MSVC) |
|-------------|-----------------|----------------|----------------|--------------------------------------------|
| cornell-box | 0.862 s         | 0.850 s        | 1.89 %         | 9110 / 9117 / 9145                         |
| lighting    | 0.310 s         | 0.320 s        | 0.84 %         | 4437 / 4435 / 4435                         |
| showcase    | 0.809 s         | 0.849 s        | 3.97 %         | 4367 / 4357 / 4357                         |

- Durations are medians; the differences are within the batch's spread (showcase after: 0.822 to 0.967 s), cores
  busy unchanged (22 to 25).
- Changed pixels are scattered (sample decisions that a last bit flips), the images' means (0 to 255) within 0.01.
  After is closer to MSVC in all three scenes (pixels differing from MSVC: 4.21 to 4.05 %, 0.99 to 0.61 %, 5.89 to
  5.72 %).
- The ray and KD-tree counters move by less than 1 %, but the lighting scene's `objectShadowRays` grow by 5 %, from
  6390663 to 6722613, towards MSVC's 6840133.

## A sequence comparison fails in the clang-release tests

Found while verifying the fix above, and fixed after it.

### Motivation

The `clang-release` preset builds, but tests fail there that the `release` and `debug` presets pass. The two exact
comparisons found first are fixed (LLVM's rsqrt estimates, off with `-mrecip=none`); see above. One more fails
(2026-12-01, found while verifying that fix, independent of it: the code has no division and no square root):

- `sequencePointsInLanesAreTheSequencesPoints` (`tests/raytracing.native-test`, `shading/sampling_test.cpp`, from
  `1f283da`): "Expected:<0.669434> Actual:<0.669373> - y". The two are 6.1e-5 apart, one last bit of the R2 step
  times the index before `fract` (about 570 at the index 1000, where a float's last bit is 6.1e-5).

`sequencePoints2D` (`shading/sampling.cpp`) computes `fract(offset + R2 * (first + lane))` in eight lanes,
`sequencePoint2D` `fract(offset + R2 * index)` for one point. Under clang's `-fassociative-math` and
`-ffp-contract=fast` the two may round differently (e.g. `R2 * first + R2 * lane`, a product fused into the sum);
MSVC keeps the written order. Not checked yet which one differs. The test's 1e-6 is finer than either computation's
precision at that index.

### Scope

- Find which variant rounds differently under clang (disassembly).
- Make both compute the same point whatever the compiler does: R2 in integers (the steps in 0.32 fixed point, the
  sum wrapping at 2^32, the upper 24 bits converted exactly to [0, 1)), which also keeps 24 bits of the fraction at
  any index where the float sum loses one per doubling of the index; or explicit `multiplyAdd` in both. Either moves
  the sample positions: render checks as in the root `CLAUDE.md`.
- Or give the test the tolerance the computation has (the last bit of `R2 * index`).

### Resolution

The R2 sequence sums in integers: 0.32 fixed point, `R2X` = `0xc13fa9a9` and `R2Y` = `0x91e10da5` (both odd, so 2^32
indices take every value once), the sum of the offset and R2 times the index wrapping around at 2^32, its upper 24
bits converted exactly and scaled by 2^-24. Both variants compute the same integers, so the lanes are the scalar
points bit for bit on every compiler; which float variant rounded differently under clang wasn't checked, both are
gone.

- `sequenceOffset2D` returns the 32-bit hashes (`UInt4_32`; z and w 0, lowbias32 of 0 is 0), `sequencePoint2D` and
  `sequencePoints2D` take them (`shading/sampling.h`). At the index 0 the point is the former float offset bit for
  bit: the two uses of the offset as a uniform value (`SceneShader`'s point light picks, the denoiser test's noise)
  take `x(sequencePoint2D(seed, 0))`, the same values. `Raytracer`'s grid shifts take `Zero<UInt4_32>()`.
- Precision: the float sums kept one bit less per doubling of the index, 11 bits at the index 9000 (36 sub-samples of
  a full render times 256 diffuse samples: steps of 4.9e-4 against the points' 1/256), none at 2^24. Now 24 bits at
  any index.
- Vectorization library: `convert<v_f32_8>(const v_ui32_8 &)` (`conversions/complex.h`; the basic tier's
  `_mm256_cvtepu32_ps`, the steps of `_mm_cvtepu32_ps` in 256 bits with AVX2, by halves with AVX, the mid tier by
  halves at SSE 4.2) and `v_ui32_8`'s half broadcast (`HalfVectorType` = `v_ui32_4`, constructors from a half, as
  `v_f32_8`'s), for `UInt8_32(xxxx(offset))`. The changed files compile warning-free at all three levels (clang-cl
  and MSVC with AVX, MSVC with SSE 4.2; clang-cl at SSE 4.2 rejects the 256-bit functions of
  `compiler_intrinsics.cpp`, `_mm256_popcnt_si256` already before).
- Tests: `sequencePointsInLanesAreTheSequencesPoints` compares exactly, also at 2^20 and across the wrap at 2^32;
  `sequencePointsKeepTheirStepAtLargeIndices` (consecutive points R2 apart within 1e-7 at the indices 9000, 2^20,
  2^24 and 2^32 - 2); `sequenceOffsetIsTheScalarHashOfTheSeed` checks the integer offset and its point at 0;
  `v_ui32_8_ConversionsTest`, `convertsPacked8UInt_32ToFloat32LikeTheHalves`, the half broadcast constructors. All
  five suites pass in `release` and `clang-release` (3067 tests).
- Not changed: `pixelContext`'s R2 dither over the pixel coordinates (`Raytracer.cpp`, floats).

Renders (2026-12-01): MSVC `release` before and after, the three check scenes, fast preview, `--pass-load`, 3
alternating runs each in one batch (below-normal priority, no window). Images and counters are the same in every
run of a build. The Cornell box's counters in the root `CLAUDE.md` are the new ones.

| Scene       | Duration before | Duration after | Pixels changed | Irradiance records |
|-------------|-----------------|----------------|----------------|--------------------|
| cornell-box | 1.078 s         | 1.061 s        | 1.98 %         | 9145, unchanged    |
| lighting    | 0.406 s         | 0.406 s        | 0.43 %         | 4435, unchanged    |
| showcase    | 1.126 s         | 0.983 s        | 1.83 %         | 4357, unchanged    |

- Durations are medians, within the batch's spread (Cornell box before: 0.998 to 1.183 s); cores busy 21 to 26 on
  both sides, the first round's imbalance 1.00 to 1.01.
- Changed pixels are scattered, the images' means (0 to 255) within 0.005; by more than 8: 2 pixels in the Cornell
  box, none in the lighting scene, 80 in the showcase (at most 137).
- The ray and KD-tree counters move by less than 0.1 %, `objectShadowRays` by +0.5 % (lighting) and -0.7 %
  (showcase).

## Related backlog items

- `fp-fast-ieee-compliance.md`: MSVC's `/fp:fast` and what it breaks; the clang flags are its counterpart
- `DONE/rendering-image-tiles.md`: where the first failures were found

## Commits

- `788904c` fix(build): no reciprocal estimates under clang, so normalize3 stays exact
- `d572cf6` feat(vectorization): convert v_ui32_8 to v_f32_8, v_ui32_8 from a broadcast half
- `196987a` fix(raytracing): sum the R2 sequence in 0.32 fixed point
