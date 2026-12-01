# Three-component vector types and SoA types

## Motivation

`v_f32_3` exists: three float32 components in one SSE register, the fourth lane unspecified, with the function set of
a float type over exactly x, y and z. `Float3` is its alias in single precision, and the scene model's vectors are
`Float3` instead of a `std::array` (which existed only for an `==` that yields a bool). What the type still leans on
are four-component stand-ins: its mask type is `v_i32_4`, and under `VECTORIZATION_HIGH_PRECISION` `Float3` is still
a four-component vector. The scene model's two-component `Vector2` is still a `std::array`, for want of a `v_f32_2`.

The `FloatN` aliases give the component count, and `VECTORIZATION_HIGH_PRECISION` only switches the components to
double: `Float3` must be a three-component type in both precisions.

## Scope

### `v_f64_3`

- Three float64 components in one `PackedFloat4_256` (below AVX: a pair of `PackedFloat2_128`, like `v_f64_4`), the
  fourth lane unspecified, with the semantics of `v_f32_3`: no operation lets the fourth lane influence a result.
- The file set of `v_f32_3` (`api.h`, `type.h`, `accessors.h`, `blends.h`, `constants.h`, `conversions.h`,
  `functions.h`, `functions_trigonometry.h`, `operators.h`, `selects.h`, `swizzles.h`, `swizzled_blends.h`, sources
  and tests, `special_values_test.cpp` included), the conversions from and to `v_f64_4` (`convert<>` in
  `conversions/complex.h`) and the three AVX levels (`sources/vectorization/CLAUDE.md`).
- `Float3_64 = v_f64_3` in `api_type_definitions.h` (today `v_f64_4`), so that `Float3` maps to it in high
  precision. High precision isn't built today (`Float8` has no double counterpart either, see
  `implement-planned-vector-types.md`), so this is verified by its tests only.
- `m_f64_4x4` doesn't exist: the `translate`, `scale` and `rotate` overloads for a three-component vector have no
  double counterpart until it does.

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

### Smaller points

- `v_f32_3` has no four-letter swizzles into `v_f32_4` (`xxxx(v3)`): a broadcast into four lanes goes through
  `convert<Float4>` today. Add them if a caller needs one.
- `Float1` is still a four-component stand-in (`v_f32_4`).

### SoA types

Done in single precision (2026-11-30): `v_f32_3x8` (eight `v_f32_3` in three `v_f32_8`, the former
`raytracer::Vectors8`) next to `v_f32_4x4`, both with the lane-wise function set and the aos conversions described in
`sources/vectorization/CLAUDE.md` ("SoA types"), aliases `Float3x8` and `Float4x4`. Open:

- **Double precision:** `v_f64_3x8` needs `v_f64_8`, which is deferred (`implement-planned-vector-types.md`: two
  `PackedFloat4_256`), and `v_f64_3`; `v_f64_4x4` needs only `v_f64_4`. Until then `Float3x8` and `Float4x4` exist
  only without `VECTORIZATION_HIGH_PRECISION`, like `Float8`, and the raytracing library's samples in lanes
  (`DONE/simd-scalar-hot-paths.md`) don't compile in high precision.
- **Other shapes** as callers need them: `v_f32_4x8` (homogeneous points or `Float4`s 8 at a time), `v_f32_3x4` (the
  SSE 4.2 level's natural width; `v_f32_3x8` runs there on `v_f32_8`'s two 128-bit halves). Each its own type with
  the same file set, names and tests.
- **`v_f32_4x4`'s older parts:** its compound assignment operators return by value, it has bitwise and modulo
  operators that `v_f32_3x8` leaves out, and no scale per lane (its soa and aos vector types are the same type, so
  the overloads would be ambiguous in meaning). Align the two once a caller of `v_f32_4x4` shows which way.
- **Masks:** the SoA types have no comparisons or `select` yet; the samples' code compares the soa vectors it gets
  from `dot`. Lane-wise `select(mask, a, b)` on the types would shorten `v_f32_3x8`'s `refractEta`, which selects
  per soa vector (`DONE/simd-scalar-hot-paths.md`, `traceRoughTransmission`).
- **`conversions/complex.h`** still has `v_f32_4x4.h` commented out.

## Key files

- `sources/vectorization/include/vectorization/v_f32_3x8/`, `v_f32_4x4/` and their sources and tests -- the SoA types
- `sources/vectorization/include/vectorization/v_f32_3/`, `sources/vectorization/src/vectorization/v_f32_3/`,
  `tests/vectorization.native-test/src/vectorization/v_f32_3/` -- the reference for the new types
- `sources/vectorization/include/vectorization/v_f32_3/type.h` -- `VectorBoolType`
- `sources/vectorization/include/vectorization/api_type_definitions.h` -- `Float3_64`, `Int3_*`, `UInt3_*`
- `sources/vectorization/include/vectorization/conversions/complex.h` -- the cross-type `convert<>`
- `sources/vectorization/CMakeLists.txt`, `tests/vectorization.native-test/CMakeLists.txt` -- every file is listed
- `sources/vectorization/CLAUDE.md` -- "3-component types", the type tables and the function set
- `.backlog/implement-planned-vector-types.md` -- the per-type file set and the other planned types
