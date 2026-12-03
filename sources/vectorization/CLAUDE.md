# Vectorization Library

SIMD wrapper library over SSE4.2/AVX2/FMA intrinsics based on a 3-tier architecture:

1. **Basic tier:** compiler identification, platform targeting, intrinsic wrapper functions, aligned memory allocation.
   Free functions overloaded for scalar types (`int`, `float`, `double`, ...) and packed types (`__m128`, `__m128d`,
   `__m128i`, `__m256`, `__m256d`, `__m256i`).

2. **Mid-tier:** C++ type wrappers with fixed component count and precision. Delegates to basic-tier via `.components`.

3. **API tier:** precision-free aliases (`Float4`, `Int4`, `MFloat4x4`, etc.). Default single precision (e.g.
   `Float4` -> `v_f32_4`). Define `VECTORIZATION_HIGH_PRECISION` to switch to double.

| Tier       | Paths                                                                                                                                                                        |
|------------|------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| Basic tier | `architecture/`, `functions/`, `accessors/`, `blends/`, `selects/`, `swizzles/`, `swizzled_blends/`, `constants/`, `conversions/`                                            |
| Mid tier   | `v_f32_3/`, `v_f32_4/`, `v_f32_8/`, `v_f64_2/`, `v_f64_4/`, `v_i32_4/`, `v_i32_8/`, `v_i64_2/`, `v_i64_4/`, `v_ui32_4/`, `v_ui32_8/`, `v_ui64_2/`, `v_ui64_4/`, `v_f32_3x8/`, `v_f32_4x4/`, `m_f32_4x4/` |
| API tier   | `api_type_definitions.h`                                                                                                                                                     |

Consumers CAN broad-include via `#include <vectorization.h>`.

### Packed types

| Alias              | Underlying | Width   | Element       |
|--------------------|------------|---------|---------------|
| `PackedFloat4_128` | `__m128`   | 128-bit | 4x `Float_32` |
| `PackedFloat2_128` | `__m128d`  | 128-bit | 2x `Float_64` |
| `PackedInts_128`   | `__m128i`  | 128-bit | integers      |
| `PackedFloat8_256` | `__m256`   | 256-bit | 8x `Float_32` |
| `PackedFloat4_256` | `__m256d`  | 256-bit | 4x `Float_64` |
| `PackedInts_256`   | `__m256i`  | 256-bit | integers      |

### Mid-tier vector types

| Type        | Packed type        | Description                                   |
|-------------|--------------------|-----------------------------------------------|
| `v_f32_3`   | `PackedFloat4_128` | 3 float32 components, fourth lane unspecified |
| `v_f32_4`   | `PackedFloat4_128` | 4-wide float32 vector                         |
| `v_f32_8`   | `PackedFloat8_256` | 8-wide float32 vector                         |
| `v_f64_2`   | `PackedFloat2_128` | 2-wide float64 vector                         |
| `v_f64_4`   | `PackedFloat4_256` | 4-wide float64 vector                         |
| `v_i32_4`   | `PackedInts_128`   | 4-wide signed int32                           |
| `v_i32_8`   | `PackedInts_256`   | 8-wide signed int32                           |
| `v_i64_2`   | `PackedInts_128`   | 2-wide signed int64                           |
| `v_i64_4`   | `PackedInts_256`   | 4-wide signed int64                           |
| `v_ui32_4`  | `PackedInts_128`   | 4-wide unsigned int32                         |
| `v_ui32_8`  | `PackedInts_256`   | 8-wide unsigned int32                         |
| `v_ui64_2`  | `PackedInts_128`   | 2-wide unsigned int64                         |
| `v_ui64_4`  | `PackedInts_256`   | 4-wide unsigned int64                         |
| `m_f32_4x4` | 4x `v_f32_4`       | 4x4 float32 matrix                            |

### 3-component types

`v_f32_3` (`Float3` in single precision) keeps three components in one SSE register. The register's fourth lane is
unspecified: constructors and operations may leave anything there (also NaN or infinity), no operation lets it
influence a result, and no code or test may rely on it.

- Its functions carry no `3` suffix: `dot`, `length`, `min`, `horizontalSum`, `argmax`, `anyTrue`, `normalize`,
  `cross`, ... handle exactly x, y and z (they are what the `3` variants are on `v_f32_4`, and delegate to them).
- Its mask type (`VectorBoolType`) is `v_i32_4` for now: only the first three lanes mean something. Evaluate
  comparisons with `allTrue3`, `anyTrue3`, `allFalse3`, `anyFalse3` (`allTrue3(a == b)` is the equality of two
  vectors), never with `allTrue` and friends.
- `v_f32_3(const float*)` and `store(v, float*)` read and write exactly three floats and need no alignment; `&v[0]`
  points at three contiguous floats.
- No implicit conversion from or to `v_f32_4`. `convert<v_f32_3>(v4)` drops w, `convert<v_f32_4>(v3)` sets w to 0,
  `convert<v_f32_4>(v3, w)` sets it to w (`conversions/complex.h`). `translate`, `scale` and `rotate` of `m_f32_4x4`
  take a `v_f32_3` as well.
- Swizzles have three letters (`xxx` ... `zzz`, `swizzle<X, Y, Z>`), blends three selectors (`blend<bool, bool,
  bool>`), swizzled blends three of each; the constants are `v_f32_4`'s without `OneW` and the masks that name W.

## Development guidelines

- New operations MUST be added at both the basic and mid-tiers.
- C++ wrapper types SHOULD be exposed via alias types in the API tier.
- Inside `vectorization/`, compilation units MUST use narrow includes and SHOULD NOT use aggregator headers.

### SoA types

`v_f32_3x8` and `v_f32_4x4` are structures of arrays of a fixed size: one soa vector per component (`soaX`, `soaY`,
`soaZ`, `soaW`), lane i of them holding vector i. The name gives the components of a vector times the vectors (lanes):
`v_f32_3x8` is eight `v_f32_3` in three `v_f32_8`, `v_f32_4x4` four `v_f32_4` in four `v_f32_4`. API aliases:
`Float3x8`, `Float4x4`.

- **Members:** `SOAVectorType`, `AOSVectorType`, `SIZE_SOA` (lanes), `SIZE_AOS` (components), `SIZE`.
- **Construction:** from the soa vectors, from one aos vector (broadcast into every lane), from `SIZE_SOA` aos
  vectors (`vectors[i]` into lane i), from `SIZE` values in soa order; `store(src, AOSVectorType*)` gives the lanes
  back as aos vectors. The conversions go through `v_f32_4x4`'s `transpose`, without scalar construction.
- **Accessors:** `aos<Index>` reads or writes a lane's vector, `soa<Index>` a component's soa vector.
- **Functions** take each lane's aos vector as one vector: `dot`, `length`, `rlength`, `distance` return a soa
  vector (one value per lane), `normalize`, `reflect`, `multiplyAdd`, `mix` (and `v_f32_3x8`'s `cross` and
  `refractEta`, with the ratio of the refraction indices per lane and the zero vector in the lanes that reflect
  totally) the type.
- Don't fill a soa vector through memory in smaller pieces than it is read in (floats or halves stored, the whole
  vector loaded): the store can't be forwarded to the load, and the stall costs more than the lanes gain. Build it
  in registers: `v_f32_8(lower, upper)` joins two `v_f32_4` halves.
- **Operators** are component-wise. `v_f32_3x8` also takes a soa vector as a scale per lane (`v * scale`,
  `v / divisor` with one reciprocal per lane, `multiplyAdd(a, scale, c)`, `mix(a, b, factor)`, `dot(a, aosVector)`)
  and multiplies each lane's row vector (x, y, z, 0) with an `m_f32_4x4` (`v * matrix`). `v_f32_4x4` has no such
  overloads: its soa and aos vector types are both `v_f32_4`, so a scale per lane is a `v_f32_4x4` of it.
- New SoA types follow the same file set (`api.h`, `type.h`, `accessors.h`, `constants.h`, `functions.h`,
  `operators.h`), names and tests; a new width or precision gets its own type, not a template parameter.

### Third-party dependencies

- `3rdparty/sse_mathfun.h` — SSE float32 transcendentals (sin, cos, exp, log)
- `3rdparty/avx_mathfun.h` — AVX float32 transcendentals (8-lane variants)
- On top of them in the mid tier (`functions_trigonometry.h` of `v_f32_3`, `v_f32_4`, `v_f32_8`; written with the
  types' own operations, so they have no code per intrinsics level):
    - `pow(v, exponent)` is `exp(exponent * log(v))` lane-wise: 0 to a positive power is 0, to the power 0 it is 1,
      to a negative one infinite; a negative base gives NaN whatever the exponent (unlike `std::pow`). For a single
      value the scalar `pow` is twice as fast: the vector one pays with three or more lanes in use.
    - `cbrt(v)` (`v_f32_4` and `v_f32_8`) is the cube root of either sign, within 2e-7 for 0 and from 1e-24 to 1e28: a
      third of the bits and two of Halley's steps, at half the cost of `pow(v, 1 / 3)`.
    - `atan2(x, y)` is the angle of the point (x, y) in (-pi, pi], in the scalar `atan2`'s argument order (Cephes'
      `atanf` polynomial after one division, within 2e-7); (0, 0) gives 0, a negative zero counts as zero.
- No SIMD transcendentals for float64; those types fall back to scalar `<cmath>`.

### File naming and granularity

- One function category per file: `min.h`, `max.h`, `divide.h`, `sqrt.h`, etc.
- Width suffixes on packed-type files: `_128s` (4xf32), `_128d` (2xf64), `_128i` (integer), `_256s` (8xf32),
  `_256d` (4xf64), `_256i` (integer).
- Type-specific files use category names: `accessors.h`, `blends.h`, `constants.h`, `functions.h`, `operators.h`,
  `selects.h`, `swizzles.h`, `swizzled_blends.h`.
- Aggregator headers (`functions.h`, `accessors.h` at the top level) include all sub-headers.

### Intrinsics level and conditional compilation

- `VECTORIZATION_INTRINSICS_LEVEL` defaults to `VECTORIZATION_SSE4` (4) in `compiler_definitions.h`.
- **Auto-bumps** when the compiler defines `__AVX__`, `__AVX2__`, or `__AVX512F__`. With MSVC's `/arch:SSE4.2` the
  effective level stays `VECTORIZATION_SSE4`; with clang-cl's `/arch:AVX2` or GCC's `-march=native` (on AVX2 CPUs) it
  becomes `VECTORIZATION_AVX2` (6).
- Guard higher-level intrinsics with:
    ```cpp
    #if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
      // AVX2 intrinsics
    #elif VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
      // AVX intrinsics
    #else
      // SSE4.2 fallback
    #endif
    ```
    - Basic tier: Code using AVX-native packed types (e.g. `__m256`, `PackedFloat8_256`) MUST guard AVX2 intrinsics:
        ```cpp
        #if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
          // AVX2 intrinsics
        #else
          // AVX intrinsics fallback
        #endif
        ```
    - Mid-tier: 256-bit C++ wrapper types MUST guard using AVX packed types and fall back to a pair of 128-bit halves:
        ```cpp
        using HalfPackedType = PackedTypes<ValueType, HALF_SIZE>::Type;

        #if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
            using PackedType = PackedTypes<ValueType, SIZE>::Type;
        #else
            struct PackedType {
                HalfPackedType lo;
                HalfPackedType hi;
            };
        #endif
        ```
- FMA intrinsics (outside the `multiplyAdd`/`multiplySub` wrapper functions) MUST be guarded with:
    ```cpp
    #if VECTORIZATION_FMA
      // FMA intrinsics
    #else
      // chained non-FMA intrinsics fallback
    #endif
    ```

### Function signature conventions

- All functions are free functions in the `vectorization` namespace.
- All are `noexcept`.
- Packed-type parameters are `const`; scalars are by value.
- 3-component variants use a `3` suffix: `dot3()`, `length3()`, `normalize3()`.
- Vector-result variants use a `v` suffix: `dotv()` returns a broadcast vector, `dot()` extracts a scalar.
- Suffixes combine: `dot3v()` returns broadcast vector of scalar returned by `dot3()`.
- Parameter names: `v` for a single vector, `a`, `b`, `c` for operands, `lower`/`upper` for bounds.

### Function set of the vector types

Every mid-tier vector type (`m_f32_4x4` excluded) implements, with tests in its `functions_test.cpp` (`v_f32_4`'s
multiply-add family in `fma_functions_test.cpp`):

- **All types:** `min`, `minv`, `max`, `maxv`, `horizontalSum`, `horizontalSumv`, `dot`, `dotv`, `length`,
  `lengthv`, `distance`, `distancev`, `multiplyAdd`, `multiplySub`, `multiplyAddSub`, `multiplySubAdd`,
  `negativeMultiplyAdd`, `negativeMultiplySub`, `addSubtract`, `sqr`, `modulo`, `clamp`, `argmin`, `argmax`,
  `anyTrue`, `anyFalse`, `allTrue`, `allFalse`
- **Float types:** `rlength`, `rlengthv`, `normalize`, `reflect`, `refractEta`, `refract`, `mix`, `isNegative`,
  `isNaN`, `sqrt`, `reciprocal`, `rsqrt`, `ceil`, `floor`, `round`, `fract`, `abs`
- **Signed integer types:** `isNegative`, `abs`
- **4-component types:** `oneW`, `zeroW` and the `3` variants of `min`, `max`, `horizontalSum`, `dot`, `length`,
  `distance` (each also with `v`), `argmin`, `argmax`, `anyTrue`, `anyFalse`, `allTrue`, `allFalse`; float ones also
  `rlength3`, `rlength3v`, `normalize3`, `cross3`, `mapOrthogonal`, `mapSpherical`
- **3-component types:** the "All types" and "Float types" sets over x, y and z, without a suffix, and `cross`;
  none of the 4-component functions (see "3-component types" above)

Shared semantics:

- `v` variants broadcast the result to all lanes (of a 3-component type: to its three components).
- Integer `length` and `distance` are Manhattan lengths; unsigned `distance` subtracts the smaller from the larger
  component, so it doesn't wrap around.
- The integer multiply-add family, `dot` and `horizontalSum` wrap around on overflow.
- Alternating operations subtract in even and add in odd lanes (`addSubtract`, `multiplyAddSub`); `multiplySubAdd`
  is the reverse.
- Integer `modulo` truncates like `%` (result has the sign of `a`); float `modulo` floors (sign of `b`).
- `argmin`/`argmax` return the highest index among equal extrema.
- `isNegative` returns one bit per lane (three bits for a 3-component type).
- `anyTrue` and friends are bitwise on integer types (`allTrue` needs every bit set) and test the sign bit on float
  types.
- `refract` takes the ratio for entering in the first and for leaving in the second component of `eta`.
- Integer types call intrinsics in the mid tier: `__m128i`/`__m256i` carry no element type for basic-tier overloads.
  No AVX-512 intrinsics (`_mm_min_epi64`, `_mm_abs_epi64`, `_mm_mullo_epi64`); emulate them.
