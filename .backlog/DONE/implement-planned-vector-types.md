# Implement planned vector types declared in conversions/complex.h

## Motivation

The vector wrapper types that `conversions/complex.h` listed as commented-out includes represented the intended scope of
the library.

## Implemented types

### 256-bit integer vectors (32/64-bit lanes)

- `v_ui32_8` — 8x uint32, 256-bit
- `v_i32_8` — 8x int32, 256-bit
- `v_ui64_4` — 4x uint64, 256-bit
- `v_i64_2` — 2x int64, 128-bit
- `v_i64_4` — 4x int64, 256-bit

### Double-precision float vectors

- `v_f64_2` — 2x float64, 128-bit
- `v_f64_4` — 4x float64, 256-bit

### 256-bit float vector

- `v_f32_8` — 8x float32, 256-bit

### 8-bit integer vectors

- `v_ui8_16` — 16x uint8, 128-bit
- `v_ui8_32` — 32x uint8, 256-bit
- `v_i8_16` — 16x int8, 128-bit
- `v_i8_32` — 32x int8, 256-bit

### 16-bit integer vectors

- `v_ui16_8` — 8x uint16, 128-bit
- `v_ui16_16` — 16x uint16, 256-bit
- `v_i16_8` — 8x int16, 128-bit
- `v_i16_16` — 16x int16, 256-bit

### Integer matrices

- `m_ui32_4x4` — 4x4 uint32 matrix
- `m_i32_4x4` — 4x4 int32 matrix

## Completed prerequisites

- **256i basic-tier infrastructure**: `component_256i`, `replace_component_256i`, `blend_256i`, `swizzle_256i`,
  `swizzled_blend_256i`, `swizzled_blend_masked_256i` — all with AVX2-native + AVX-fallback paths
- **Basic-tier `PackedFloat8_256` + `PackedFloat4_256` functions**: All 18 previously-declared-but-unimplemented
  overloads (abs, ceil, clamp, copysign, divide, floor, fract, isNaN, max, min, mix, modulo, reciprocal, round,
  rsqrt, sign, sqr, sqrt) now have implementations
- **`v_i32_8`**: Full 8×int32 wrapper type with three-tier SSE/AVX/AVX2 support and tests (prerequisite for
  `v_f32_8`'s `VectorBoolType`)
- **`v_ui32_8`**: Full 8×uint32 wrapper type with three-tier SSE/AVX/AVX2 support and tests. Unsigned min/max
  (`_mm256_min_epu32`/`_mm256_max_epu32`), logical right shift (`_mm256_srlv_epi32`), no sign-dependent functions.
- **3rd-party transcendentals** for `v_f32_8`: `3rdparty/avx_mathfun.h` (`sin256_ps`/`cos256_ps`/`sincos256_ps`/
  `log256_ps`/`exp256_ps`) enabled in `v_f32_8`'s `functions_trigonometry.cpp`.

## Type-specific notes (float types, as implemented)

### Float types (`v_f32_8`, `v_f64_2`, `v_f64_4`)

- `functions_trigonometry.{h,cpp}` wraps `sin`/`cos`/`sincos`/`sin3`/`cos3`/`log`/`log3`/`exp`/`exp3`/`pow`/`pow3`
  mirroring the patterns recently added/extended for `v_f32_4` (commit `fb1a16a` and follow-up).
- **SIMD transcendentals available:** `v_f32_8` via `avx_mathfun.h` — genuine 8-lane speedup. Enable the
  currently-commented AVX include in `functions_trigonometry.cpp`.
- **No SIMD transcendentals:** `v_f64_2` / `v_f64_4` — `sse_mathfun` / `avx_mathfun` ship float32 only. Fall back to
  scalar per-lane (`std::sin(x0), std::sin(x1), ...`). Still implement for API symmetry, but no perf win versus the
  scalar `<cmath>` calls.
- **`special_values_test.cpp`:** the `v_f32_4` test covers NaN propagation, ±inf handling, denormals, and
  signed-zero. Mirror for each new float type, documenting any intentional deviations (sse_mathfun / avx_mathfun
  have known edge-case differences — see `functions_trigonometry_test.cpp::computesLogEdgeCases`).
- **`sincos` API shape:** returns two out-params (`void sincos(const v_f32_4 &v, v_f32_4 &outSin, v_f32_4 &outCos)`).
  Keep the same signature for new float types.
- **`*3` variants:** 3-component forms (e.g. `sin3`) compute the op on X/Y/Z and preserve W — for 256-bit float types
  (`v_f32_8`, `v_f64_4`) decide whether to extend to a 7-component variant that preserves the last lane, or keep the
  W-preserves-lane-4 semantic for 4-lane-like usage. Default: keep the `*3` function and add `*7` for
  `v_f32_8` / `*3` for `v_f64_4` matching the lane count.

### Integer types

- 256-bit variants (`v_i32_8`, `v_ui32_8`, `v_i64_4`, `v_ui64_4`) depended on the then-missing 256i helper headers
  (`component_256i.h` etc.) — see `unused-256bit-integer-infrastructure.md`.

## Scope estimate (completed tiers)

| Tier                              | Types                                        | Status       |
|-----------------------------------|----------------------------------------------|--------------|
| Reuses existing width helpers     | `v_f32_8`, `v_f64_2`, `v_f64_4`              | **ALL DONE** |
| Needs 256i helpers first          | `v_i32_8`, `v_ui32_8`, `v_i64_4`, `v_ui64_4` | **ALL DONE** |
| Needs 128i swizzle/swizzled-blend | `v_i64_2`                                    | **DONE**     |

## Implementation order (completed steps)

1. **`v_i32_8`** — **DONE.** Full three-tier SSE/AVX/AVX2 implementation with tests. Prerequisite for `v_f32_8`.
2. **`v_ui32_8`** — **DONE.** Unsigned counterpart to `v_i32_8` with tests. Three-tier SSE/AVX/AVX2, reduced
   function surface (no `isNegative`, `abs`, unary `-`; unsigned min/max/shift).
3. **`v_f32_8`** — **DONE.** Full 2-tier AVX/SSE implementation with 8-lane SIMD trig via `avx_mathfun`,
   99 tests, `Float8`/`Float8_32` aliases. Includes horizontal reductions (dot, length, normalize, distance),
   element-wise ops, FMA variants, and trigonometry. No `*3` partial-lane variants.
4. **`v_f64_2` / `v_f64_4`** — **DONE.** 2-wide and 4-wide float64 vectors with full operation surface
   (accessors, blends, swizzles, selects, conversions, functions, trigonometry via scalar fallback). API aliases
   `Float1_64`/`Float2_64` -> `v_f64_2`, `Float3_64`/`Float4_64` -> `v_f64_4`.
5. **`v_i64_2` / `v_i64_4` / `v_ui64_4`** — **DONE.** 64-bit integer vectors implemented with full operation
   surface. `v_i64_2` (2-wide signed), `v_i64_4` (4-wide signed), `v_ui64_4` (4-wide unsigned). API aliases
   `Int1_64`..`Int4_64` -> `v_i64_4`, `UInt3_64`/`UInt4_64` -> `v_ui64_4`.

## 8/16-bit types, integer matrices and leftovers

### Still missing (prerequisites for specific types)

- `swizzle_128i.h`, `swizzled_blend_*_128i.h` — needed for 128i wrapper types
- `mask_{all,none,x,...}` specializations for new packed types (e.g. `PackedInts_128` for int types,
  `PackedFloat*` variants that don't match existing)
- 8-bit and 16-bit width helpers have **no** cross-cutting headers today — much bigger undertaking

### Leftovers from the completed types

- `conversions/complex.h` still has `v_ui32_8.h` and `v_i32_8.h` commented out, although both types exist.
- `v_f64_2` / `v_f64_4` have no `special_values_test.cpp` yet (the float-type convention below asks for one).

### Integer types (all `v_i*`, `v_ui*`)

- No `functions_trigonometry.{h,cpp}` — integers have no transcendentals.
- No `special_values_test.cpp` — denormal/NaN/inf don't apply; edge cases (overflow, sign extension) go into
  the per-category tests (`operators_test.cpp`, `conversions_test.cpp`).
- Shift operators (`<<`, `>>`) need per-type tests if the wrapper exposes them (see `v_i32_4/operators.cpp`).

### Matrix types (`m_ui32_4x4`, `m_i32_4x4`)

- Per the current `m_f32_4x4` pattern, matrices need 5 header/source/test file sets: `type`, `accessors`,
  `constants`, `functions`, `operators`. No `swizzles`/`swizzled_blends`/`selects`/`blends`/`conversions` on matrices.
- Integer matrices need a **reduced** `functions.h` — inverse / rotate / ortho / perspectiveFov / unproject don't
  make sense on integer matrices. Plausible surface: `transpose`, `translate`, `scale`, maybe `+`/`*`.
- The v_f32_4x4 SOA analogue may or may not be wanted for integers — scope decision per type.

### Tests per type (explicit file list for non-float type)

Using `v_i32_4` as reference (integer — no trig, no special_values):

```
{type}/
    accessors_test.cpp
    blends_test.cpp
    constants_test.cpp
    conversions_test.cpp   (omit if no cross-type conversions defined)
    functions_test.cpp
    operators_test.cpp
    selects_test.cpp
    swizzled_blends_test.cpp
    swizzles_test.cpp
    type_test.cpp
```

For float types, add `functions_trigonometry_test.cpp` and `special_values_test.cpp` (12 files total, matching
`v_f32_4`).

Cross-cutting test files (non-type-specific) may also need to grow:

- `swizzled_blend_masked_{width}{suffix}_test.cpp` — if a new width introduces new masked-blend paths
- `select_{width}{suffix}_test.cpp` — similar
- Per-width `component_*_test.cpp` under `accessors/` if a new integer width introduces new extract/insert paths

### Scope estimate (8/16-bit types, integer matrices)

Rough sizing based on the `v_f32_4` reference (12 headers + 11 sources + 12 tests ≈ **35 files per type**,
call it **~1500–2500 LOC** including tests and boilerplate per type):

| Tier                                         | Types              | Status          |
|----------------------------------------------|--------------------|-----------------|
| Needs entirely new 8/16-bit category helpers | `v_{i,ui}{8,16}_*` | ~50+ files each |
| Matrix types                                 | `m_{i,ui}32_4x4`   | ~25 files each  |

### Suggested implementation order

1. **16-bit and 8-bit types** — most specialized, least urgent. These require entirely new cross-cutting helper
   headers (there are no `blend_128_16`/`swizzle_128_8` files today) and would roughly double the per-type effort.
2. **Integer matrices (`m_ui32_4x4`, `m_i32_4x4`)** — only after the underlying integer vector types are solid.
   API aliases are commented out in `api_type_definitions.h`.

### Resolution

- **Basic tier:** the packed integers carry no element type, so the new functions name the lanes' width, like
  `shiftLeft32` before them: `component8/16`, `replaceComponent8/16`, `blend8/16` (new `blend_128i.h`), `swizzle8/16`
  and `broadcast8/16` (new `swizzle_128i.h`), `shiftLeft/RightLogical/RightArithmetic8/16`, `multiply8`,
  `divideSigned/Unsigned8/16`, `narrowTo8/16`. `blendMasked` of `PackedInts_256` got its AVX version.
- **Types:** `v_{i,ui}8_16`, `v_{i,ui}8_32`, `v_{i,ui}16_8`, `v_{i,ui}16_16` with the file set of `v_i32_8` (integer
  types have no `selects.h` or `conversions.h`, contrary to the table below) and the function set of the
  integer types. The 8- and 16-bit division goes through float32; it was compared with the scalar one for all pairs of
  16-bit operands. Semantics: `sources/vectorization/CLAUDE.md`, "8-bit and 16-bit integer types".
- **Conversions:** 8 to 16 and 16 to 32 bits and back (wrapping), `v_i32_8` to and from `v_f32_8`. `complex.h`
  includes all integer types and matrices now.
- **Matrices:** `m_i32_4x4`, `m_ui32_4x4` with `transpose`, `translate`, `scale`, the sum and the products; `OneX`,
  `OneY` and `OneZ` for their row types. Aliases `MInt4x4`, `MUInt4x4`; no SoA analogues.
- **API aliases:** `Int16_8`, `Int32_8`, `Int8_16`, `Int16_16`, `Int8_32` and their unsigned counterparts (components,
  then bits).
- **Tests:** the new types compare every operation with a scalar reference, for all pairs of 8-bit operands and for
  pairs of extremes and powers of two of 16-bit ones (`include/lanes.h`). `v_f64_2` and `v_f64_4` have their
  `special_values_test.cpp`. The vectorization tests also pass at the AVX and SSE 4.2 levels (MSVC).

## `v_f64_8`, the gaps and the remaining notes

### 64-bit float, 8 lanes (deferred)

Deferred on 2026-11-21: high precision isn't built today.

- `v_f64_8` — 8x float64, the high-precision counterpart of `v_f32_8`. The `FloatN` aliases give the component
  count, and `VECTORIZATION_HIGH_PRECISION` only switches the components to double, so `Float8` must map to
  `Float8_64` = `v_f64_8` there. Today `Float8` exists only in single precision, although the raytracing library uses
  it (spectral code: `cmf.h`, `blackbody.h`, `illuminants.h`, `complex_ior.h`, `metal_ior.h`, `EmitterSPD.h`; the
  KD-tree's `KDTreeWideLanes`; primitives' `FacetLanes` of the mesh block test and `outOfReach(RayCast, Float8)`), so
  a high-precision build can't compile.
- 512 bits: with AVX2 that is two `PackedFloat4_256`. There is no `PackedTypes<Float_64, 8>` specialization and no
  two-register wrapper in the library yet; AVX-512 (`__m512d`) isn't targeted (`/arch:AVX2`).

### Resolution

- **`v_f64_8`** with the file set and the API of `v_f32_8`, and **`v_i64_8`** as its mask type with those of `v_i32_8`:
  pairs of `v_f64_4` and `v_i64_4` (`struct {lo, hi}`) at every intrinsics level. Each operation is the halves', so
  they have no intrinsics of their own, no `PackedTypes` specialization and no basic-tier functions. Unsigned masks
  have no caller, so there is no `v_ui64_8`. Semantics: `sources/vectorization/CLAUDE.md`, "64-bit types with 8 lanes".
- **`cbrt` and `atan2`** existed for float32 only, but callers of `Float8` use them: `v_f64_4` has them vectorized
  (Halley's steps; Cephes' rational `atan`), within 5e-16 (relative) and 1e-15 of the scalar ones.
- **Conversions:** `v_f32_4` and `v_f32_8` to double precision and back, 32-bit integers to double precision.
- **Aliases:** `Float8_64`, `Int8_64`, and `Float8` = `Float8_64` with `VECTORIZATION_HIGH_PRECISION`. High precision
  still doesn't compile: `m_f64_4x4`, `m_i64_4x4`, `m_ui64_4x4` and the double SoA types are missing (see
  `DONE/vectorization-three-component-and-soa-types.md`). With stand-in declarations of the matrices, the headers do.
- **Tests:** compared with scalar references lane by lane, like the 8/16-bit types.

### Gaps found while implementing the 8/16-bit types

- **`translate` of `m_f32_4x4` is only right for the identity.** It puts `[translation, 1] * matrix` into the last
  column instead of `matrix * [translation, 1]`: translating by (1, 2, 3) and then by (10, 20, 30) moves the origin to
  (10, 20, 30) with w = 141, not to (11, 22, 33) with w = 1. The callers (`ObjectGeometry.cpp`, `ObjectShader.cpp`)
  only translate the identity. `m_i32_4x4` and `m_ui32_4x4` multiply the right way round.
- **AVX level:** seven basic-tier files use AVX2 intrinsics without a guard, so a CPU without AVX2 can't run them and
  clang doesn't compile them with `/arch:AVX` (MSVC does): `component_256i.cpp` and `swizzle_256i.cpp`
  (`_mm256_permute2x128_si256`), `replace_component_256{d,i,s}.cpp` and `selects_256{d,s}.cpp`
  (`_mm256_cmpeq_epi32/64`).
- **`select` by a vector mask differs between the widths:** `v_f32_4` and `v_f64_2` take every lane that isn't 0 as
  true, `v_f32_8` and `v_f64_4` every lane whose sign bit is set. Comparison masks mean the same for both, other masks
  (for example 42) don't.
- **`conversions/complex.h`** still has the include of `v_f32_4x4.h` commented out, although the type exists. No
  conversion uses it.

### Resolution of the gaps

- `translate` of `m_f32_4x4` is the matrix times the translation. The identity's, which is all the renderer uses, is
  the same as before.
- The seven files have AVX versions: the comparisons go through the new `compareEqual32` and `compareEqual64`, which
  take the 128-bit halves below AVX2, the lane swaps through `_mm256_permute2f128_si256`. clang-cl compiles the library
  with `/arch:AVX`.
- `select` of `v_f32_8` and `v_f64_4` takes every lane that isn't 0 as true, like `v_f32_4` and `v_f64_2`.
- `conversions/complex.h` includes `v_f32_4x4.h`.

### SOA-of-vector types

- `v_f32_4x4` exists as the SOA analogue to the 4-lane float vector. Now that `v_f32_8`, `v_f64_2`, `v_f64_4`
  exist, decide whether a matching `v_{type}_{N}x{N}` SOA wrapper is also needed, or whether the raytracer can rely
  on ad-hoc SOA at call sites.

Decided: no wrapper per vector type. The SoA types come as callers need them, each its own type: `v_f32_3x8` is the one
that the raytracer needed so far. Further shapes and double precision are in
`DONE/vectorization-three-component-and-soa-types.md`.

## Existing infrastructure (readiness)

Most of the low-level plumbing is already in place, which lowers the cost of adding a type:

- **`PackedTypes<T, N>` specializations** in `architecture/meta_packed_types.h` exist for **all** planned types'
  underlying native primitives (e.g. `PackedTypes<Float_32, 8>::Type = PackedFloat8_256`,
  `PackedTypes<UInt_8, 16>::Type = PackedInts_128`). A new wrapper type consumes these — no native-type work needed.
- **Cross-cutting category headers** already exist for all widths:
    - `accessors/` — `component_{128d,128i,128s,256d,256i,256s}.h`,
      `replace_component_{128d,128i,128s,256d,256i,256s}.h`
    - `blends/` — `blend_{128d,128s,256d,256i,256s}.h`,
      `blend_masked_{128d,128i,128s,256d,256i,256s,scalar}.h`
    - `swizzles/` — `swizzle_{128d,128s,256d,256i,256s}.h`
    - `swizzled_blends/` — full `swizzled_blend_*` and `swizzled_blend_masked_*` set for float widths and 256i
    - `selects/` — `selects_{128d,128i,128s,256d,256i,256s,generic,scalar}.h`
    - `constants/masks/` — `mask_{all,none,x,y,z,w,xy,yz,zw,xyz,yzw,xyzw}.h` with specializations for
      `PackedFloat{2,4}_128`, `PackedFloat{4,8}_256`

## Per-type file set (template based on current `v_f32_4`)

Using `v_f32_4` as the reference, each new type needs:

### Headers (`sources/vectorization/include/vectorization/{type}/`)

| File                       | Required for                            |
|----------------------------|-----------------------------------------|
| `type.h`                   | all                                     |
| `api.h`                    | all (umbrella include)                  |
| `accessors.h`              | all                                     |
| `blends.h`                 | all                                     |
| `constants.h`              | all                                     |
| `conversions.h`            | all                                     |
| `functions.h`              | all                                     |
| `functions_trigonometry.h` | float types only                        |
| `operators.h`              | all                                     |
| `selects.h`                | all                                     |
| `swizzled_blends.h`        | all                                     |
| `swizzles.h`               | all                                     |

### Sources (`sources/vectorization/src/vectorization/{type}/`)

One `.cpp` per header above **except** `api.h` (header-only). Gated implementations (e.g. AVX2-only paths) need
`#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2` guards; follow the patterns already in the 256-bit
sources.

### Tests (`tests/vectorization.native-test/src/vectorization/{type}/`)

One `*_test.cpp` per header — float types additionally get a `special_values_test.cpp` (NaN / ±inf / denormal /
signed-zero behaviour) that does not apply to integer types. The current `v_f32_4` test set is 12 files and is the
reference count.

### CMakeLists.txt registration

Every new header/source/test must be listed explicitly in the corresponding `CMakeLists.txt` — there is no
glob. For matrix-type additions, remember to register both `m_*` and `v_*_4x4` (SOA) variants if both apply.

### `conversions/complex.h` updates

For each new type:

- Uncomment the corresponding `#include "vectorization/{type}.h"` line.
- Add the cross-type `convert<>` template specializations (e.g. `v_f32_4 → v_f32_8`, `v_i32_4 → v_i32_8`).

## Related backlog items

- **`DONE/soa-mesh-layout.md` / `DONE/simd-batch-triangle-test.md`** — much more attractive now that `v_f32_8` exists
  (process 8 triangles per ray in one SIMD op instead of 4).

## Related backlog items (completed and removed)

- **`unused-256bit-integer-infrastructure.md`** — All 256i infrastructure, `v_i32_8`, and `v_ui32_8` are implemented
  with full test suites.
- **`header-only-pch-migration.md`** — PCH added to all targets; header-only migration not needed (LTCG handles
  cross-library inlining).

## Commits

- `ab82daf` feat(vectorization): add 256-bit basic-tier functions, 256i infrastructure, and v_i32_8 wrapper type
- `139cd4b` feat(vectorization): add v_ui32_8 wrapper type, fix unsigned comparisons, add tests
- `7e9fe68` feat(vectorization): add v_f32_8 wrapper type with 8-lane SIMD trig and tests
- `61aa27f` feat(vectorization): add v_i64_2, v_i64_4, v_ui64_4, v_f64_2, v_f64_4 wrapper types
- `cdc4b86` feat: vector types for both precisions, strict floating point, high-precision build
