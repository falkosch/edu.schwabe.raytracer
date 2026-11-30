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

## Related backlog items

- `fp-fast-ieee-compliance.md`: MSVC's `/fp:fast` and what it breaks; the clang flags are its counterpart
- `DONE/rendering-image-tiles.md`: where the failures were found
