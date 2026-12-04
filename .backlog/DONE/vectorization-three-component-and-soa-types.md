# Three-component vector types and SoA types

## Scope

### `v_f64_3`

- Three float64 components in one `PackedFloat4_256` (below AVX: a pair of `PackedFloat2_128`, like `v_f64_4`), the
  fourth lane unspecified, with the semantics of `v_f32_3`: no operation lets the fourth lane influence a result.
- The file set of `v_f32_3` (`api.h`, `type.h`, `accessors.h`, `blends.h`, `constants.h`, `conversions.h`,
  `functions.h`, `functions_trigonometry.h`, `operators.h`, `selects.h`, `swizzles.h`, `swizzled_blends.h`, sources
  and tests, `special_values_test.cpp` included), the conversions from and to `v_f64_4` (`convert<>` in
  `conversions/complex.h`) and the three AVX levels (`sources/vectorization/CLAUDE.md`).
- `Float3_64 = v_f64_3` in `api_type_definitions.h` (today `v_f64_4`), so that `Float3` maps to it in high
  precision. High precision isn't built today, so this is verified by its tests only.
- `m_f64_4x4` doesn't exist: the `translate`, `scale` and `rotate` overloads for a three-component vector have no
  double counterpart until it does. Nor do `m_i64_4x4` and `m_ui64_4x4`: the matrix aliases in
  `api_type_definitions.h` name all three, so its high-precision block doesn't compile without them.

### SoA types

- **Double precision:** `v_f64_3x8` needs `v_f64_3` (`v_f64_8` exists); `v_f64_4x4` needs only `v_f64_4`. Until then
  `Float3x8` and `Float4x4` exist only without `VECTORIZATION_HIGH_PRECISION`, and the raytracing library's samples in
  lanes (`DONE/simd-scalar-hot-paths.md`) don't compile in high precision.

### Resolution

- **The types:** `v_f64_3` has `v_f32_3`'s file set, API and tests in `v_f64_4`'s packed type, `v_i64_4` as its mask
  type; it reads and writes exactly three doubles (`_mm_loadu_pd` and `_mm_load_sd` below AVX), converts to and from
  `v_f64_4` and `v_f32_3`, and shifts by 32-bit counts as well (an `int` literal was ambiguous between the 64-bit
  ones). `m_f64_4x4` has `m_f32_4x4`'s API (`translate`, `scale` and `rotate` with a `v_f64_3` too), `m_i64_4x4` and
  `m_ui64_4x4` the 32-bit integer matrices', `v_f64_3x8` and `v_f64_4x4` the single-precision SoA types'. Each one's
  tests are its 32-bit counterpart's, ported.
- **The API the 64-bit types lacked** where the code written against the aliases uses it: `v_f64_4`'s `x1` to `x4`,
  `replaceComponent`, `x_yzw`, the masks and `OneX` to `OneW`, the two- and three-value and pointer constructors,
  `axisAlignedNormal3`, `log3`, `exp3`, `pow3`, `sin3`, `cos3`; the masks, constants, `/`, `%`, `<=`, `>=` and
  compound operators of `v_i64_4` and `v_ui64_4`; `swizzledBlend2x2` and its short forms. `v_f64_4`'s `swizzledBlend`
  swizzled only `b`: it swizzles both, like the 32-bit ones. The conversions `convert<v_i64_4>(bool)` and
  `(bool, bool)` (and unsigned), between `v_ui64_2` and `v_f64_2`/`v_f64_4`, and of an `Int_64` to the narrow
  integers. The ported tests cover them.
- **The build:** the `high-precision` preset (`release` with `VECTORIZATION_HIGH_PRECISION`, `build-high-precision`)
  builds without errors or warnings. The libraries' fixes are identical in single precision: `Float2` and `Float4`
  passed for each other go through `convert<>`, float literals met by doubles are `Float`s, ImGui gets its floats by
  casts. `ggx.h`'s `MirrorRoughness` is `static_cast<Float>(0.02)`: as `0.02f` it is less than a scene file's 0.02 in
  double precision, which rendered the Showcase's chrome and diamond rough.
- **The tests** pass in every preset (vectorization 3366, primitives 69, raytracing 895, scenemodel 124, raytracerui
  33). The precisions' own assertions are behind `VECTORIZATION_HIGH_PRECISION` (`api_type_definitions_test.cpp`
  checks either set of aliases), random fixtures are drawn as floats so that both precisions test the same scenes,
  and `tests/include/mixed_precision_assert.h` lets `Assert::AreEqual` compare a `Float` with a float literal.
- **The intrinsics levels:** the vectorization tests also pass at the AVX and SSE 4.2 levels (a `release` build with
  `/arch:AVX2` replaced in its `build.ninja`: MSVC keeps the highest `/arch` it is given). Below AVX
  `convert<v_ui64_4>(bool)` returned `v_i64_4`'s packed type, a struct of its own there; and the masks' tests counted
  384 bits in four lanes of 64: MSVC 14.52 at `/arch:SSE4.2` with LTCG left the upper lane of `_mm_set_sd(x)` as it
  was in the register of the vector's lane x came from, and `bitCount` of a double counted both lanes. It counts the
  scalar's bits now (`std::bit_cast`), the tests count lane by lane (`laneBitCount`, the packed type of a 256-bit
  type being a pair of halves below AVX).
- **Renders:** in single precision `cornell-box`, `lighting` and `showcase` are byte-identical to before, with the
  same counters. In high precision they look the same; the mean difference to single precision is 0.037 (Cornell
  box), 0.002 (Lighting) and 0.115 (Showcase) of 255, and they take 1.63 s, 0.58 s and 0.99 s against 1.00 s, 0.40 s
  and 0.67 s. The Cornell box's scene tree differs: the wings' boxes start exactly at 1 in double precision.

## Scope: the mask types and two components

### `v_i32_3` and `v_ui32_3`

- The integer and bool companions of `v_f32_3`: three int32 lanes in one `PackedInts_128`, the fourth unspecified.
- `v_i32_3` becomes `v_f32_3::VectorBoolType` (today `v_i32_4`): comparisons of `v_f32_3` return it, and its
  `allTrue`, `anyTrue`, `allFalse`, `anyFalse` test three lanes. Then `allTrue(a == b)` is the equality of two
  three-component vectors, and the callers' `allTrue3(...)` on `v_f32_3` masks go: the scene model's `operator==`
  (`CameraModel.cpp`, `Color.cpp`, `LightModel.cpp`, `MaterialModel.cpp`, `PlacementModel.cpp`), `SceneCompiler.cpp`,
  `scene_json.cpp`, `light_compilation.cpp`, `SceneExplorer.cpp`, `WindowsRaytracerUI.cpp` and the tests.
- `blendMasked`, `select`, `swizzledBlendMasked`, `refract` (its culling orientation) and `isNaN` of `v_f32_3` take
  or return the new mask type.
- `Int3_32`, `UInt3_32` (and the 8- and 16-bit `Int3`/`UInt3` aliases that stand in for them) in
  `api_type_definitions.h`; `convert<>` between `v_f32_3`, `v_i32_3` and `v_ui32_3`.
- The 64-bit companions (`v_i64_3`, `v_ui64_3`) come with `v_f64_3`.

### `v_f32_2` and the scene model's `Vector2`

- `scenemodel::Vector2` (`Vector2.h`, used by `TextureTransformModel`: a texture's offset and scale) is still a
  `std::array<Float, 2>`, for the same reason `Vector3` was: an `==` that yields a bool. A `std::array` isn't meant
  to be the project's vector type.
- `v_f32_2`: two float32 components in one SSE register, the upper two lanes unspecified, with the semantics, file
  set, function set (over exactly x and y; no `cross`) and tests of `v_f32_3`; two-letter swizzles, `blend<bool,
  bool>`, `convert<>` from and to `v_f32_3` and `v_f32_4`.
- `Float2_32 = v_f32_2` in `api_type_definitions.h` (today `v_f32_4`); fix what uses `Float2` as a four-component
  vector. `Float2_64` is `v_f64_2` already, which has exactly two components.
- Its mask type with `v_i32_3`'s (a `v_i32_2`, or `v_i32_4` and `allTrue2`-style tests in the meantime: decide with
  the section above).
- Then `TextureTransformModel` holds `Float2`, `Vector2.h` goes, the model's `operator==` is written by hand over
  every member as in `PlacementModel.cpp` (with a test that changes each member), and `scene_json.cpp` converts at
  its boundary as it does for `Float3`. The compiled scene and the renders must stay byte-identical.

### Resolution (the mask types and `v_f32_2`)

- **The three-lane integer types:** `v_i32_3`, `v_ui32_3`, `v_i64_3` and `v_ui64_3` keep their lanes in the register(s)
  of `v_i32_4` and `v_i64_4`, with the "All types" functions over three lanes (the four-lane types' `3` variants for
  the horizontal ones), the signed ones' `isNegative` and `abs`, shifts by a count or by either signedness, and `/` and
  `%` one lane at a time, so that the fourth lane is never divided. Each has the file set (type, accessors, blends,
  constants, conversions, functions, operators, swizzles, swizzled blends) and its tests, the fourth lane filled with
  values that no result may see. `v_f32_3`'s mask type is `v_i32_3`, `v_f64_3`'s `v_i64_3`: the 39 `allTrue3` and
  `anyTrue3` calls on `Float3` masks in 13 files are `allTrue` and `anyTrue` (the calls on `Float4` masks stay).
  `Int3_*` and `UInt3_*` name them; `convert<>` takes them from and to their four-lane types, between the
  signednesses and between `v_f32_3` and `v_i32_3` (nearest, ties to even) or `v_ui32_3`, `v_f64_3` and `v_i64_3`.
- **The two-lane types:** `v_f32_2` has `v_f32_3`'s file set and function set over x and y (the horizontal functions
  swap x and y, `any`/`all` and `isNegative` mask two bits), its mask type is `v_i32_2`, `v_ui32_2` its unsigned
  companion; their tests fill the upper lanes the same way. `Float2_32` is `v_f32_2`, `Int2_8` to `Int2_32` `v_i32_2`,
  `UInt2_8` to `UInt2_32` `v_ui32_2`, and `Int2_64` `v_i64_2` (it was `v_i64_4`). `convert<v_f32_4>(v2)` sets z and w
  to 0 where it was the identity: the seven conversions of a `Float2` to a `Float4` in the sources (`TruncatedPyramid`,
  `Mesh::buildLoftMesh`, `ObjectShader::updateTextureMatrix`, a tilted spot's housing), found by a build with the
  conversion deleted, read only x and y or had 0 there already. New conversions where the UI needed them:
  `convert<v_f32_2>(v_ui64_2)` (its `Size2` on x64) and `convert<v_f64_2>(v_i64_2)` (its `Int2` in high precision).
- **The scene model:** `Vector2` held more than a texture's scale and translation: a pyramid's sides, a spot outline's
  size, the barn doors' opening, the shutter's tilt and `SpotAngles`. They are all `Float2`, and `Vector2.h` is gone.
  `SpotModel`, `SpotOutlineModel`, `SpotBarnDoorsModel` and `TextureTransformModel` compare every member by hand
  through structured bindings, as `PlacementModel.cpp` does, each with a test that changes every member; `FormModel`
  compares its sides with `allTrue`. `scene_json.cpp` reads them with `vector2` and writes them through `components`,
  as it does `Float3`; the explorer edits them with a `Float2` `dragRow` (the `std::array` one had no callers left).
- **Verification:** every preset (release, high-precision, debug, clang-release) builds without errors and passes its
  tests (vectorization 3607, primitives 69, raytracing 895, scenemodel 132, raytracerui 33); clang-release's four
  warnings were there before (`SceneExplorer.cpp`, `SceneShader.cpp`, `SpotLightPatch.cpp`). The vectorization tests
  pass at the AVX and SSE 4.2 levels too: below AVX the 64-bit three-lane types' signedness conversions copy the
  halves, whose `{lo, hi}` structs differ by type. In single precision `cornell-box`, `lighting` and `showcase` render
  byte-identical to before, with the same counters and times (0.97 s, 0.38 s, 0.63 s against 0.97 s, 0.35 s,
  0.68 s). In high precision they differ from single precision as before (mean 0.037, 0.002 and 0.115 of 255): a scene
  file test had set a rectangle's radius and a disc's size, which aren't written, to `0.02f` and `0.2f`, which read
  back as `SpotModel`'s defaults, now `static_cast<Float>(0.02)` and `0.2`.
- **Smaller points:** the four-letter swizzles of `v_f32_3` that the open file proposed are dropped: a vector of p
  components offers swizzles of at most p letters (`sources/vectorization/CLAUDE.md`, Development guidelines), and
  the three-component types' `xxx` ... `zzz` and `swizzle<X, Y, Z>` are their register's four-lane swizzle with the
  fourth lane unspecified. The two- and three-component types offer no longer ones (checked: two and three letters
  only). `Float1` and `Int1`, the four-lane stand-ins, went in the review of `api_type_definitions.h` (no code used
  them).

## Scope: `v_ui64_8`, `v_f64_3x4` and `v_f32_3x4`

The review of `api_type_definitions.h` gave `UInt8` a 64-bit type in high precision (`UInt8_64`), and the SoA types
a shape of four lanes in both precisions.

### Resolution

- **`v_ui64_8`** (`UInt8_64`, `UInt8` in high precision): `v_i64_8`'s file set and function set over two `v_ui64_4`,
  without the negation, `isNegative`, `abs` and `NegativeOne`. Comparisons, right shifts, `min`, `max`, `modulo`,
  `argmin` and `argmax` are unsigned because the halves' are; `length` is the sum of the lanes, `distance` the length
  of `max(a, b) - min(a, b)` (as `v_ui64_4`'s); `argmin` and `argmax` read the mask's lanes as `v_i64_8`'s signs
  (`std::bit_cast`, no intrinsics of its own). Its tests are `v_i64_8`'s with unsigned samples (above 2^63 among them,
  where a signed comparison would differ) and without the signed functions.
- **`v_f64_3x4`** (`Float3x4_64`) and **`v_f32_3x4`** (`Float3x4_32`; `Float3x4` names either): four `v_f64_3` in
  three `v_f64_4`, four `v_f32_3` in three `v_f32_4`, with the 3x8 types' API and tests at four lanes (the AVX level's
  width for doubles, the SSE 4.2 level's for floats). Their conversions from and to the aos vectors are one
  `transpose` of the 4x4 type each, without memory in between. `v_f32_3x4` is `v_f64_3x4` with the single-precision
  types, its tests with float literals, as `v_f32_3x8` and `v_f64_3x8` differ.
- `api_type_definitions_test.cpp` checks `Int8`, `UInt8` and `Float3x4` in both precisions and `Float3x4_32` and
  `Float3x4_64`, and no longer `Float1`.
- **Verification:** every preset (release, high-precision, debug, clang-release) builds without errors or new
  warnings and passes its tests (vectorization 3695, primitives 69, raytracing 895, scenemodel 132, raytracerui 33);
  the vectorization tests pass at the AVX and SSE 4.2 levels too. Nothing renders with the new types, so no renders.

## Scope: the other shapes, `v_f32_4x4`'s older parts and the masks

The last open points of the SoA types (2026-12-04):

- **Other shapes** as callers need them: `v_f32_4x8` (homogeneous points or `Float4`s 8 at a time; `v_f32_3x4` and
  `v_f64_3x4` are done). Each its own type with the same file set, names and tests.
- **`v_f32_4x4`'s older parts:** its compound assignment operators return by value, it has bitwise and modulo
  operators that `v_f32_3x8` leaves out, and no scale per lane (its soa and aos vector types are the same type, so
  the overloads would be ambiguous in meaning). Align the two once a caller of `v_f32_4x4` shows which way.
- **Masks:** the SoA types have no comparisons or `select` yet; the samples' code compares the soa vectors it gets
  from `dot`. Lane-wise `select(mask, a, b)` on the types would shorten `v_f32_3x8`'s `refractEta`, which selects
  per soa vector (`DONE/simd-scalar-hot-paths.md`, `traceRoughTransmission`).

### Resolution

- **`v_f32_4x8`** (`Float4x8_32`) and **`v_f64_4x8`** (`Float4x8_64`; `Float4x8` names either): eight `v_f32_4` in
  four `v_f32_8`, eight `v_f64_4` in four `v_f64_8`, with the 3x8 types' API over four components (without `cross` and
  `refractEta`). Their conversions from and to the aos vectors are a 4x4 type per half, whose constructor and `store`
  transpose. `v_f64_4x8` is `v_f32_4x8` with the double-precision types, its tests with double literals. No code uses
  them yet.
- **`v_f32_4x4` and `v_f64_4x4`** have the 3x8 types' operators and functions now, the 4x8 types' less `transpose`:
  the compound assignments return the target, the bitwise and modulo operators went (no code used them; their tests
  with them), and a `v_f32_4` (`v_f64_4`) is a soa vector in the overloads of a scale or factor per lane (`v * scale`,
  `v / divisor`, `multiplyAdd(a, scale, c)`, `mix(a, b, factor)`, `reflect(incident, normal, NdotI)`) and the aos
  vector in `dot(a, aosVector)`. `v * matrix` multiplies each lane's row vector with an `m_f32_4x4`. The function
  tells which a `v_f32_4` is, where the types can't. The three-component types got the per-component `mix` that the
  4x4 types had: the SoA types share one function set, apart from `transpose` (4x4) and `cross` and `refractEta`
  (three components).
- **Masks:** every SoA type has a `VectorBoolType` (its soa vector type's mask), `==` and `!=` over each lane's vectors
  as a whole (`!=` also where one is NaN), and `select(mask, onTrue, onFalse)` lane by lane (`selects.h`, now part of
  the SoA types' file set). The three-component types' `refractEta` selects the zero vector with it, and so do
  `SpotLightPatch::samplePoints` (the mirror images' points) and `TubeEmitter::sample` and `surfacePoints` (a part's
  samples), which selected per soa vector before. No comparisons per component: they would need SoA mask types, and
  no code asks for them.
- `api_type_definitions_test.cpp` checks `Float4x8` in both precisions and `Float4x8_32` and `Float4x8_64`.
- **Verification:** every preset (release, high-precision, debug, clang-release) builds without errors or new
  warnings and passes its tests (vectorization 3763, primitives 69, raytracing 895, scenemodel 132, raytracerui 33);
  the vectorization tests pass at the AVX and SSE 4.2 levels too. The raytracing code selects the same lanes as
  before, so no renders.

## Commits

- `cdc4b86` feat: vector types for both precisions, strict floating point, high-precision build
- `71a1d51` feat: eight-lane four-component SoA types, comparisons and select for all SoA types
