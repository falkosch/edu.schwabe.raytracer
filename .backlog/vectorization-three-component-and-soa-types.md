# Three-component vector types and SoA types

## Motivation

`v_f32_3` exists: three float32 components in one SSE register, the fourth lane unspecified, with the function set of
a float type over exactly x, y and z. `Float3` is its alias in single precision, and the scene model's vectors are
`Float3` instead of a `std::array` (which existed only for an `==` that yields a bool). Its mask type `v_i32_3`,
`v_f32_2` for the scene model's two-component vectors, `v_f64_3`, the double-precision SoA types, `v_f32_3x4` and
`v_f64_3x4`, `v_ui64_8` and the high-precision build are done (`DONE/vectorization-three-component-and-soa-types.md`).

The `FloatN` aliases give the component count, and `VECTORIZATION_HIGH_PRECISION` only switches the components to
double: `Float3` must be a three-component type in both precisions.

## Scope

### SoA types

Done in single precision (2026-11-30): `v_f32_3x8` (eight `v_f32_3` in three `v_f32_8`, the former
`raytracer::Vectors8`) next to `v_f32_4x4`, both with the lane-wise function set and the aos conversions described in
`sources/vectorization/CLAUDE.md` ("SoA types"), aliases `Float3x8` and `Float4x4`; in double precision as well
(`DONE/vectorization-three-component-and-soa-types.md`). Open:

- **Other shapes** as callers need them: `v_f32_4x8` (homogeneous points or `Float4`s 8 at a time; `v_f32_3x4` and
  `v_f64_3x4` are done). Each its own type with the same file set, names and tests.
- **`v_f32_4x4`'s older parts:** its compound assignment operators return by value, it has bitwise and modulo
  operators that `v_f32_3x8` leaves out, and no scale per lane (its soa and aos vector types are the same type, so
  the overloads would be ambiguous in meaning). Align the two once a caller of `v_f32_4x4` shows which way.
- **Masks:** the SoA types have no comparisons or `select` yet; the samples' code compares the soa vectors it gets
  from `dot`. Lane-wise `select(mask, a, b)` on the types would shorten `v_f32_3x8`'s `refractEta`, which selects
  per soa vector (`DONE/simd-scalar-hot-paths.md`, `traceRoughTransmission`).

## Key files

- `sources/vectorization/include/vectorization/v_f32_3x8/`, `v_f32_4x4/` and their sources and tests -- the SoA types
- `sources/vectorization/include/vectorization/v_f32_3/`, `sources/vectorization/src/vectorization/v_f32_3/`,
  `tests/vectorization.native-test/src/vectorization/v_f32_3/` -- the reference for the new types
- `sources/vectorization/include/vectorization/v_f32_3/type.h` -- `VectorBoolType`
- `sources/vectorization/include/vectorization/api_type_definitions.h` -- `Int3_*`, `UInt3_*`
- `sources/vectorization/include/vectorization/conversions/complex.h` -- the cross-type `convert<>`
- `sources/vectorization/CMakeLists.txt`, `tests/vectorization.native-test/CMakeLists.txt` -- every file is listed
- `sources/vectorization/CLAUDE.md` -- "3-component types", the type tables and the function set
- `.backlog/DONE/implement-planned-vector-types.md` -- the per-type file set and the other types
