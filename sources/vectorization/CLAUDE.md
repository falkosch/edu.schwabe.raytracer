# Vectorization Library

SIMD wrapper library over SSE4.2/AVX2/FMA intrinsics based on a 3-tier architecture:

1. **Basic tier:** compiler identification, platform targeting, intrinsic wrapper functions, aligned memory allocation.
   Free functions overloaded for scalar types (`int`, `float`, `double`, ...) and packed types (`__m128`, `__m128d`,
   `__m128i`, `__m256`, `__m256d`, `__m256i`).

2. **Mid-tier:** C++ type wrappers with fixed component count and precision. Delegates to basic-tier via `.components`.

3. **API tier:** precision-free aliases (`Float4`, `Int4`, `MFloat4x4`, etc.). Default single precision (e.g.
   `Float4` -> `v_f32_4`). Define `VECTORIZATION_HIGH_PRECISION` to switch to double ("High precision" below).

| Tier       | Paths                                                                                                                                                                        |
|------------|------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| Basic tier | `architecture/`, `functions/`, `accessors/`, `blends/`, `selects/`, `swizzles/`, `swizzled_blends/`, `constants/`, `conversions/`                                            |
| Mid tier   | `v_f32_2/`, `v_f32_3/`, `v_f32_4/`, `v_f32_8/`, `v_f64_2/`, `v_f64_3/`, `v_f64_4/`, `v_f64_8/`, `v_i8_16/`, `v_i8_32/`, `v_i16_8/`, `v_i16_16/`, `v_i32_2/`, `v_i32_3/`, `v_i32_4/`, `v_i32_8/`, `v_i64_2/`, `v_i64_3/`, `v_i64_4/`, `v_i64_8/`, `v_ui8_16/`, `v_ui8_32/`, `v_ui16_8/`, `v_ui16_16/`, `v_ui32_2/`, `v_ui32_3/`, `v_ui32_4/`, `v_ui32_8/`, `v_ui64_2/`, `v_ui64_3/`, `v_ui64_4/`, `v_ui64_8/`, `v_f32_3x4/`, `v_f32_3x8/`, `v_f32_4x4/`, `v_f32_4x8/`, `v_f64_3x4/`, `v_f64_3x8/`, `v_f64_4x4/`, `v_f64_4x8/`, `m_f32_4x4/`, `m_i32_4x4/`, `m_ui32_4x4/`, `m_f64_4x4/`, `m_i64_4x4/`, `m_ui64_4x4/` |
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

| Type         | Packed type        | Description                                   |
|--------------|--------------------|-----------------------------------------------|
| `v_f32_2`    | `PackedFloat4_128` | 2 float32 components, upper lanes unspecified |
| `v_f32_3`    | `PackedFloat4_128` | 3 float32 components, fourth lane unspecified |
| `v_f32_4`    | `PackedFloat4_128` | 4-wide float32 vector                         |
| `v_f32_8`    | `PackedFloat8_256` | 8-wide float32 vector                         |
| `v_f64_2`    | `PackedFloat2_128` | 2-wide float64 vector                         |
| `v_f64_3`    | `v_f64_4`'s        | 3 float64 components, fourth lane unspecified |
| `v_f64_4`    | `PackedFloat4_256` | 4-wide float64 vector                         |
| `v_f64_8`    | 2x `v_f64_4`'s     | 8-wide float64 vector                         |
| `v_i8_16`    | `PackedInts_128`   | 16-wide signed int8                           |
| `v_i8_32`    | `PackedInts_256`   | 32-wide signed int8                           |
| `v_i16_8`    | `PackedInts_128`   | 8-wide signed int16                           |
| `v_i16_16`   | `PackedInts_256`   | 16-wide signed int16                          |
| `v_i32_2`    | `PackedInts_128`   | 2 signed int32 components (`v_f32_2`'s mask)  |
| `v_i32_3`    | `PackedInts_128`   | 3 signed int32 components (`v_f32_3`'s mask)  |
| `v_i32_4`    | `PackedInts_128`   | 4-wide signed int32                           |
| `v_i32_8`    | `PackedInts_256`   | 8-wide signed int32                           |
| `v_i64_2`    | `PackedInts_128`   | 2-wide signed int64                           |
| `v_i64_3`    | `v_i64_4`'s        | 3 signed int64 components (`v_f64_3`'s mask)  |
| `v_i64_4`    | `PackedInts_256`   | 4-wide signed int64                           |
| `v_i64_8`    | 2x `v_i64_4`'s     | 8-wide signed int64                           |
| `v_ui8_16`   | `PackedInts_128`   | 16-wide unsigned int8                         |
| `v_ui8_32`   | `PackedInts_256`   | 32-wide unsigned int8                         |
| `v_ui16_8`   | `PackedInts_128`   | 8-wide unsigned int16                         |
| `v_ui16_16`  | `PackedInts_256`   | 16-wide unsigned int16                        |
| `v_ui32_2`   | `PackedInts_128`   | 2 unsigned int32 components                   |
| `v_ui32_3`   | `PackedInts_128`   | 3 unsigned int32 components                   |
| `v_ui32_4`   | `PackedInts_128`   | 4-wide unsigned int32                         |
| `v_ui32_8`   | `PackedInts_256`   | 8-wide unsigned int32                         |
| `v_ui64_2`   | `PackedInts_128`   | 2-wide unsigned int64                         |
| `v_ui64_3`   | `v_ui64_4`'s       | 3 unsigned int64 components                   |
| `v_ui64_4`   | `PackedInts_256`   | 4-wide unsigned int64                         |
| `v_ui64_8`   | 2x `v_ui64_4`'s    | 8-wide unsigned int64                         |
| `m_f32_4x4`  | 4x `v_f32_4`       | 4x4 float32 matrix                            |
| `m_i32_4x4`  | 4x `v_i32_4`       | 4x4 signed int32 matrix                       |
| `m_ui32_4x4` | 4x `v_ui32_4`      | 4x4 unsigned int32 matrix                     |
| `m_f64_4x4`  | 4x `v_f64_4`       | 4x4 float64 matrix                            |
| `m_i64_4x4`  | 4x `v_i64_4`       | 4x4 signed int64 matrix                       |
| `m_ui64_4x4` | 4x `v_ui64_4`      | 4x4 unsigned int64 matrix                     |

### 3-component types

`v_f32_3` (`Float3` in single precision) keeps three components in one SSE register. The register's fourth lane is
unspecified: constructors and operations may leave anything there (also NaN or infinity), no operation lets it
influence a result, and no code or test may rely on it.

- Its functions carry no `3` suffix: `dot`, `length`, `min`, `horizontalSum`, `argmax`, `anyTrue`, `normalize`,
  `cross`, ... handle exactly x, y and z (they are what the `3` variants are on `v_f32_4`, and delegate to them).
- Its mask type (`VectorBoolType`) is `v_i32_3`, whose `allTrue`, `anyTrue`, `allFalse` and `anyFalse` test three
  lanes: `allTrue(a == b)` is the equality of two vectors. `select`, `blendMasked`, `swizzledBlendMasked`, `refract`
  (its culling orientation) and `isNaN` take or return it.
- `v_f32_3(const float*)` and `store(v, float*)` read and write exactly three floats and need no alignment; `&v[0]`
  points at three contiguous floats.
- No implicit conversion from or to `v_f32_4`. `convert<v_f32_3>(v4)` drops w, `convert<v_f32_4>(v3)` sets w to 0,
  `convert<v_f32_4>(v3, w)` sets it to w (`conversions/complex.h`). `translate`, `scale` and `rotate` of `m_f32_4x4`
  take a `v_f32_3` as well.
- Swizzles have three letters (`xxx` ... `zzz`, `swizzle<X, Y, Z>`), blends three selectors (`blend<bool, bool,
  bool>`), swizzled blends three of each; the constants are `v_f32_4`'s without `OneW` and the masks that name W.

`v_f64_3` (`Float3_64`, `Float3` in high precision) is the same in double precision, in a `v_f64_4`'s packed type (one
AVX register, a pair of SSE registers below AVX): its mask type is `v_i64_3`, it reads and writes exactly three doubles,
converts to and from `v_f64_4` and `v_f32_3`, and `m_f64_4x4`'s `translate`, `scale` and `rotate` take it.

The integer 3-component types `v_i32_3`, `v_ui32_3` (`Int3_32`, `UInt3_32`; the 8- and 16-bit `Int3`/`UInt3` aliases
stand in for them) and `v_i64_3`, `v_ui64_3` (`Int3_64`, `UInt3_64`) are `v_i32_4`'s and `v_i64_4`'s over three lanes
in the same register(s): the "All types" functions and the signed ones' `isNegative` and `abs`, shifts by a count or by
either signedness, `/` and `%` (of 64 bits one lane at a time, never the fourth), `{x, y, z}` on a stream.
`convert<>` takes them from and to their four-lane types (dropping w, or with w = 0 or the given w), between the
signedness (the bits) and between `v_f32_3` and `v_i32_3` (to the nearest, ties to even) or `v_ui32_3`, `v_f64_3` and
`v_i64_3`.

### 2-component types

`v_f32_2` (`Float2` in single precision; `v_f64_2` in high precision) keeps two components in the lower half of an SSE
register, the upper two lanes unspecified, as `v_f32_3` keeps its fourth: the "All types" and "Float types" functions
over x and y (no `cross`), the horizontal ones by swapping x and y (`min(v, yx(v))`, `v + yx(v)`), two-letter swizzles
(`xx`, `yx`, `yy`, `swizzle<X, Y>`), `blend<bool, bool>`, swizzled blends (`x_y`, ...), `sin`, `cos`, `atan2`, `log`,
`exp` and `pow` of `v_f32_4`. Its mask type is `v_i32_2` (`Int2_32`; `v_ui32_2` is `UInt2_32`), whose `allTrue` and
friends test two lanes. `v_f32_2(const float*)` and `store(v, float*)` read and write exactly two floats, unaligned.
`convert<v_f32_2>` drops the other components of a `v_f32_3` or `v_f32_4`, `convert<v_f32_4>(v2)` and
`convert<v_f32_3>(v2)` set them to 0; there is no implicit conversion.

### 64-bit types with 8 lanes

`v_f64_8` (`Float8_64`, `Float8` in high precision) and its mask type `v_i64_8` (`Int8_64`) have the API of `v_f32_8`
and `v_i32_8`; `v_ui64_8` (`UInt8_64`) is `v_i64_8` unsigned, without its negation, `isNegative` and `abs`. AVX-512
isn't targeted, so they are pairs of `v_f64_4`, `v_i64_4` and `v_ui64_4` at every intrinsics level:

- `PackedType` is always the struct `{lo, hi}`; the basic tier has no functions for it. Each operation is the halves'
  operation on `lowerHalf(v)` and `upperHalf(v)`, put together by the constructor `(lower, upper)`, so it has no
  intrinsics or guards of its own.
- Swizzles permute both halves by the same indices within the half, like `v_f32_8`.
- `v_f64_8` shifts by a count or by a `v_i64_8`. `v_ui64_8` compares, shifts, takes `min` and `max` and divides
  unsigned; its `distance` is `length(max(a, b) - min(a, b))`. Neither integer type converts to the other yet.

### 8-bit and 16-bit integer types

`v_i8_16`, `v_i8_32`, `v_i16_8`, `v_i16_16` and their unsigned counterparts (`Int16_8`, `Int32_8`, `Int8_16`,
`Int16_16`, `UInt16_8`, ...: the components, then their bits) have the function set of the integer types.

- Their packed types carry no element type, so the basic-tier functions for them name the lanes' width: `shiftLeft8`,
  `multiply8`, `divideSigned16`, `component8`, `replaceComponent16`, `blend8`, `swizzle16`, `broadcast8`, ...
- Everything wraps around to the lane's type, also `horizontalSum`, `dot`, `length` and `distance`: widen the vector
  first where that matters. `convert` widens `v_i8_16` to `v_i16_16` and `v_i16_8` to `v_i32_8` (unsigned ones alike)
  and narrows back by dropping the upper half of the bits, without saturation.
- `/` truncates towards zero. The lowest signed value divided by -1 is itself, a lane divided by 0 is 0 and its
  remainder the dividend; no operand traps. The quotients come from float32 divisions, which are exact for 16 bits.
- `isNegative` returns one bit per lane as an `Int_32`, whatever the lanes' width.
- `blend` and the swizzles take one argument per lane. The 256-bit types swizzle both halves by the same indices within
  the half, like `v_i32_8`; `broadcastComponent<Index>` reaches all lanes. `lowerHalf(v)`, `upperHalf(v)` and the
  constructor `(lower, upper)` take the vectors apart and put them together.

### Integer matrices

`m_i32_4x4` (`MInt4x4`) and `m_ui32_4x4` (`MUInt4x4`) have `m_f32_4x4`'s constructors, accessors and operators, but only
`transpose`, `translate` and `scale` of its functions. `translate(matrix, t)` is `matrix` times the translation.
`m_i64_4x4` and `m_ui64_4x4` (`MInt4x4` and `MUInt4x4` in high precision) are the same with 64-bit elements, which wrap
around to 64 bits.

### High precision

With `VECTORIZATION_HIGH_PRECISION` (the `high-precision` preset) the API aliases name the 64-bit types: `Float` is
`Float_64`, `Float2` `v_f64_2`, `Float3` `v_f64_3`, `Float4` `v_f64_4`, `Float8` `v_f64_8`, `Float3x4` `v_f64_3x4`,
`Float3x8` `v_f64_3x8`, `Float4x4` `v_f64_4x4`, `Float4x8` `v_f64_4x8`, `MFloat4x4` `m_f64_4x4`, `Int4` and `Int8`
`v_i64_4` and `v_i64_8`, `UInt2`, `UInt4` and `UInt8` `v_ui64_2`, `v_ui64_4` and `v_ui64_8`, `MInt4x4` and `MUInt4x4`
`m_i64_4x4` and `m_ui64_4x4` (`api_type_definitions_test.cpp` checks either set). Each 64-bit type has its 32-bit
counterpart's API, so that code written against the aliases compiles in both precisions:


- `m_f64_4x4` is `m_f32_4x4` in double precision, `v_f64_3x4`, `v_f64_3x8`, `v_f64_4x4` and `v_f64_4x8` are the SoA
  types' (see "SoA types"). The tests of a 64-bit type are its 32-bit counterpart's, ported.
- `Float2` and `Float4` are `v_f32_2` and `v_f32_4` in single precision, `v_f64_2` and `v_f64_4` in high precision:
  pass one for the other with `convert<Float4>` (z and w 0) / `convert<Float2>` (x and y). `Int2` and `UInt2` are
  `v_i32_2` and `v_ui32_2`, or `v_i64_2` and `v_ui64_2`. There is no `Float1` or `Int1`: a scalar is `Float` or `Int`.
- The conversions between 64-bit integers and doubles are exact for magnitudes below 2^51 only (no instruction converts
  them before AVX-512).
- A float literal is a double in high precision that is a little off its decimal (`0.02f < 0.02`): code with the
  aliases writes its literals without a fixed type, `static_cast<Float>(0.02)` or a constant function (root
  `CLAUDE.md`, Development Rules).
- Tests that draw random values draw floats (`std::uniform_real_distribution<float>`), so that both precisions test the
  same fixtures, and cast them to `Float`. Expected values and tolerances are `Float`s too: `Assert::AreEqual` compares
  values of one type only.

## Development guidelines

- New operations MUST be added at both the basic and mid-tiers.
- C++ wrapper types SHOULD be exposed via alias types in the API tier.
- Inside `vectorization/`, compilation units MUST use narrow includes and SHOULD NOT use aggregator headers.
- A vector of p components offers swizzles of at most p letters, never more (no `xxxx` of a `v_f32_3`, no `xyz` of
  a `v_f32_2`). Those of a type that keeps its components in a wider register are that register's swizzle with
  the unused lanes left unspecified: `xxx(v3)` is `xxxx` of `v3.components`. A broadcast into more lanes converts
  first (`xxxx(convert<Float4>(v3))`). Wider types (`v_f32_8`, ...) swizzle each 4-lane half.
- `swizzledBlend` swizzles both vectors alike, then takes each component from a (false) or from b (true). The 8-lane
  types take four indices for both halves and a selector per lane.
- `OneX` to `OneW` of the 8-lane types set that component in both halves.
- The constant functions make their vectors with `packedConstant<PackedType, Value, lanes...>()`
  (`constants/packed_constant.h`), new ones too: by instructions in registers, not by loads from memory. The compilers
  evaluate intrinsics of constants and turn the instructions into loads; the header says what keeps them from it. Check
  the machine code after changing it. Lanes of 8 or 16 bits in 256 bits with a flag per lane are two 128-bit halves
  joined (the 256-bit shifts that set 32-bit lanes can't tell them apart).
- Lanes cross the halves of an 8-lane vector through `lowerHalf(v)`, `upperHalf(v)` and the constructor
  `(lower, upper)` (`v_f32_8`, `v_f64_8` and the 256-bit integer types have them): swizzle and blend the halves, then
  join them.
- Two halves are joined with `joinHalves(lower, upper)` (`architecture/compiler_intrinsics.h`), never with
  `_mm256_set_*`, `_mm256_setr_*`, `_mm256_insertf128_*` or `_mm256_permute2f128_*`: where the lower half is zero, MSVC
  can take the result for the zero vector. One half twice and vectors of constants are safe. Check changes to
  `joinHalves` with `join_halves_test.cpp`.
- Helpers that only their source file uses go into an anonymous namespace.
- `v_f32_8(Uninitialized{})` and `v_f64_8(Uninitialized{})` leave their lanes as they are in memory, where the default
  constructor zeroes them: only for blocks whose every lane is written before it is read (work arrays filled per
  call, where the zeroing showed in a measurement).
- Constructors that convert a packed type to its wrapper are implicit on purpose: `explicit(false)`.

### SoA types

`v_f32_3x8`, `v_f32_3x4`, `v_f32_4x4` and `v_f32_4x8` are structures of arrays of a fixed size: one soa vector per
component (`soaX`, `soaY`, `soaZ`, `soaW`), lane i of them holding vector i. The name gives the components of a vector
times the vectors (lanes): `v_f32_3x8` is eight `v_f32_3` in three `v_f32_8`, `v_f32_3x4` four `v_f32_3` in three
`v_f32_4`, `v_f32_4x4` four `v_f32_4` in four `v_f32_4`, `v_f32_4x8` eight `v_f32_4` (homogeneous points, colors) in
four `v_f32_8`. API aliases: `Float3x8`, `Float3x4`, `Float4x4`, `Float4x8`. `v_f64_3x8`, `v_f64_3x4`, `v_f64_4x4` and
`v_f64_4x8` are the same in double precision (`Float3x8_64`, ...; `Float3x8`, ... in high precision), transposed by
`v_f64_4x4`'s `transpose`. The types with four lanes have one `v_f32_4` or `v_f64_4` per component (the SSE 4.2 level's
and the AVX level's width): one `transpose` converts all their lanes; those with eight lanes take one per half.

- **Members:** `SOAVectorType`, `AOSVectorType`, `VectorBoolType` (the soa vector type's mask: one per lane),
  `SIZE_SOA` (lanes), `SIZE_AOS` (components), `SIZE`.
- **Construction:** from the soa vectors, from one aos vector (broadcast into every lane), from `SIZE_SOA` aos
  vectors (`vectors[i]` into lane i), from `SIZE` values in soa order; `store(src, AOSVectorType*)` gives the lanes
  back as aos vectors. The conversions go through `v_f32_4x4`'s `transpose`, without scalar construction.
- **Accessors:** `aos<Index>` reads or writes a lane's vector, `soa<Index>` a component's soa vector; the
  three-component types' `aos(v, lane)` reads the lane of an index known at run time (a loop over the lanes).
- **Functions** take each lane's aos vector as one vector: `dot`, `length`, `rlength`, `distance` return a soa
  vector (one value per lane), `normalize`, `reflect`, `multiplyAdd`, `mix` (and the three-component types' `cross`
  and `refractEta`, with the ratio of the refraction indices per lane and the zero vector in the lanes that reflect
  totally) the type. `transpose` is the 4x4 types' own.
- Don't fill a soa vector through memory in smaller pieces than it is read in (floats or halves stored, the whole
  vector loaded): the store can't be forwarded to the load, and the stall costs more than the lanes gain. Build it
  in registers: `v_f32_8(lower, upper)` joins two `v_f32_4` halves.
- **Operators** are component-wise (`+`, `-`, `*`, `/` and their assignments, which return the target; no bitwise or
  modulo operators). A soa vector is a scale per lane (`v * scale`, `v / divisor` with one reciprocal per lane,
  `multiplyAdd(a, scale, c)`, `mix(a, b, factor)`; `multiplyAdd` and `mix` also per component), an aos vector the
  one vector of `dot(a, aosVector)`; each lane's row vector (x, y, z, 0), or (x, y, z, w), times an `m_f32_4x4` is
  `v * matrix`. The 4x4 types' soa and aos vector types are both `v_f32_4` (`v_f64_4`): there the function, not the
  type, tells which a `v_f32_4` is.
- **Masks:** `a == b` and `a != b` compare each lane's vectors as a whole (equal in all components; `!=` also where
  one is NaN) and give a `VectorBoolType`, as the soa vector type's comparisons do (`dot(a, b) < zero`).
  `select(mask, onTrue, onFalse)` (`selects.h`) takes each lane's vector by its lane of the mask, whatever its
  components.
- New SoA types follow the same file set (`api.h`, `type.h`, `accessors.h`, `constants.h`, `functions.h`,
  `operators.h`, `selects.h`), names and tests; a new width or precision gets its own type, not a template parameter.

### Third-party dependencies

- `3rdparty/sse_mathfun.h` — SSE float32 transcendentals (sin, cos, exp, log)
- `3rdparty/avx_mathfun.h` — AVX float32 transcendentals (8-lane variants)
- On top of them in the mid-tier (`functions_trigonometry.h` of `v_f32_3`, `v_f32_4`, `v_f32_8`; written with the
  types' own operations, so they have no code per intrinsics level):
    - `sin`, `cos` and `sincos` of `v_f32_4` and `v_f32_8` reduce their argument through a 32-bit integer: right up to
      2^31 pi / 4 = 1.69e9, beyond that no number to rely on (the 64-bit ones take any).
    - `log` gives negative infinity for 0, infinity for infinity and NaN below 0 (denormalized numbers count as the
      smallest normal one); `exp` is infinite from 88.38 on, a little before the scalar one, and 0 below -87.68 (no
      denormalized results). NaN stays NaN in both. The original library gave NaN for `log(0)` and 2.4e38 for the
      largest exponents.
    - `pow(v, exponent)` is `exp(exponent * log(v))` lane-wise: 0 to a positive power is 0, to the power 0 it is 1,
      to a negative one infinite; a negative base gives NaN whatever the exponent (unlike `std::pow`), and so do 1 to
      an infinite power (infinity times the logarithm 0) and NaN to the power 0, which are `std::pow`'s 1. For a single
      value the scalar `pow` is twice as fast: the vector one pays with three or more lanes in use.
    - `cbrt(v)` (`v_f32_4` and `v_f32_8`) is the cube root of either sign, within 2e-7 for 0 and from 1e-24 to 1e28: a
      third of the bits and two of Halley's steps, at half the cost of `pow(v, 1 / 3)`.
    - `atan2(x, y)` is the angle of the point (x, y) in (-pi, pi] (Cephes' `atanf` polynomial after one division, within
      2e-7); (0, 0) gives 0, a negative zero counts as zero. All of the library's `atan2`, scalar and vector, take x
      first, unlike `std::atan2(y, x)`: swap the arguments when a call changes from one to the other. For the angle of
      a slope y / x with x > 0, that is `atan2(One<Float8>(), slope)`.
- `v_f64_4` and `v_f64_8` have `cbrt` (within 5e-16, relative, from 1e-300 to 1e300) and `atan2` (Cephes' `atan`, within
  1e-15; `v_f64_2` and `v_f64_3` too) as well, with the same semantics. The other transcendentals of the float64 types
  fall back to scalar `<cmath>`.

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
- To test the AVX and SSE 4.2 levels, configure a throwaway build directory from the `release` preset and replace
  `/arch:AVX2` in its generated `build.ninja` with `/arch:AVX` or `/arch:SSE4.2`: MSVC keeps the highest `/arch` it is
  given, so an added flag (or `_CL_`) doesn't lower it. With clang-cl (the `clang-release` preset) it is `/arch:AVX` or
  `/clang:-msse4.2` (it ignores `/arch:SSE4.2`). Unlike MSVC, clang rejects an intrinsic the level doesn't have.
- `_mm_set_ss` and `_mm_set_sd` may come with garbage in the upper lanes: MSVC 14.52 at `/arch:SSE4.2` with LTCG
  passes the register of a vector's lane on as it is, upper lane included. Use only their lowest lane, or
  `std::bit_cast` the scalar (`bitCount` of a float counted too many bits).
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
    - Basic tier: definitions of functions and constants with 256-bit packed types (and their tests) MUST be guarded
      with `#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX`. Their declarations aren't: using one below AVX is
      a linker error.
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
- `lzcnt`, `tzcnt` and the BMI instructions need the AVX2 level: older CPUs run `lzcnt` as `bsr`, with another result
  and without a fault (`highestLane`).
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
- The vector, matrix and SoA types carry `[[nodiscard]]` themselves (`struct [[nodiscard]] v_f32_4`), so a function that
  returns one by value doesn't repeat it. Every function that returns a scalar, a packed type, a template parameter or a
  reference to a component has it on its declaration, each explicit specialization too (MSVC doesn't take it over from
  the primary template). Not the assignments (`=`, `+=`, ...) and the stream operators.
- Packed-type parameters are `const`; scalars are by value.
- 3-component variants use a `3` suffix: `dot3()`, `length3()`, `normalize3()`.
- Vector-result variants use a `v` suffix: `dotv()` returns a broadcast vector, `dot()` extracts a scalar.
- Suffixes combine: `dot3v()` returns broadcast vector of scalar returned by `dot3()`.
- Parameter names: `v` for a single vector, `a`, `b`, `c` for operands, `lower`/`upper` for bounds.

### Function set of the vector types

Every mid-tier vector type (matrices excluded) implements, with tests in its `functions_test.cpp` (`v_f32_4`'s
multiply-add family in `fma_functions_test.cpp`):

- **All types:** `min`, `minv`, `max`, `maxv`, `horizontalSum`, `horizontalSumv`, `dot`, `dotv`, `length`,
  `lengthv`, `distance`, `distancev`, `multiplyAdd`, `multiplySub`, `multiplyAddSub`, `multiplySubAdd`,
  `negativeMultiplyAdd`, `negativeMultiplySub`, `addSubtract`, `sqr`, `modulo`, `clamp`, `argmin`, `argmax`,
  `anyTrue`, `anyFalse`, `allTrue`, `allFalse`
- **Float types:** `rlength`, `rlengthv`, `normalize`, `reflect`, `refractEta`, `refract`, `mix`, `isNegative`,
  `isNaN`, `sqrt`, `reciprocal`, `rsqrt`, `ceil`, `floor`, `round`, `fract`, `abs`
- **Float and signed integer types of 4 and 8 lanes** (`v_f32_4`, `v_f32_8`, `v_f64_4`, `v_f64_8`, `v_i32_4`,
  `v_i32_8`, `v_i64_4`, `v_i64_8`): `gather(values, indices)`, the table's element `values[indices[i]]` in lane i, by
  the signed integer vector of the type's lanes (`v_i32_4`, `v_i32_8`, `v_i64_4`, `v_i64_8`;
  `gather(table, convert<Int8>(places))` with the aliases). One instruction at the AVX2 level, a load per lane into
  registers below it; every index must be an element of the table
- **Signed integer types:** `isNegative`, `abs`
- **4-component types:** `oneW`, `zeroW` and the `3` variants of `min`, `max`, `horizontalSum`, `dot`, `length`,
  `distance` (each also with `v`), `argmin`, `argmax`, `anyTrue`, `anyFalse`, `allTrue`, `allFalse`; float ones also
  `rlength3`, `rlength3v`, `normalize3`, `cross3`, `mapOrthogonal`, `mapSpherical`
- **3-component types:** the "All types" and "Float types" sets over x, y and z, without a suffix, and `cross`;
  none of the 4-component functions (see "3-component types" above); the integer ones the "All types" set
- **2-component types:** the "All types" and "Float types" sets over x and y, without `cross` (see "2-component
  types" above)

Shared semantics:

- `v` variants broadcast the result to all lanes (of a 3- or 2-component type: to its components): one reduction,
  then a broadcast, so every lane holds the same bits, for NaN and zeros of either sign too (`minv` and `maxv` of
  `v_f32_8` and `v_f64_4` reduced each lane with the operands in another order, and the lanes differed there).
- Integer `length` and `distance` are Manhattan lengths; `distance` of the unsigned and of the 8- and 16-bit types
  subtracts the smaller from the larger component, so that the differences don't wrap around.
- The integer multiply-add family, `dot` and `horizontalSum` wrap around on overflow.
- Alternating operations subtract in even and add in odd lanes (`addSubtract`, `multiplyAddSub`); `multiplySubAdd`
  is the reverse.
- Integer `modulo` truncates like `%` (result has the sign of `a`) and is the type's `%`: the vectors' doesn't trap
  either; float `modulo` floors (sign of `b`).
- Integer `/` truncates towards zero, and no operand traps: a lane divided by 0 is 0 and its remainder the dividend,
  the lowest signed value divided by -1 is itself. 8-, 16- and 32-bit lanes divide as floats or doubles, 64-bit lanes
  one at a time (`divideLane`); the scalar `divide` and `modulo` trap as the scalar operators do.
- `convert` of a float to an integer type rounds to the nearest, ties to even, scalar and vector, signed and unsigned.
- `argmin`/`argmax` return the highest index among equal extrema.
- `isNegative` returns one bit per lane (three or two bits for a 3- or 2-component type).
- `anyTrue` and friends are bitwise on integer types (`allTrue` needs every bit set) and test the sign bit on float
  types.
- `select` by a vector mask, integer or float, takes a lane that is 0 (or -0) as false and any other as true;
  `blendMasked` goes by the lanes' highest bit, also of integers (the basic tier's `blendMasked16`, `blendMasked32` and
  `blendMasked64`; its `blendMasked` goes byte by byte; the scalars' by the highest bit of the whole mask, integers
  too, which were blended bit by bit). Comparison masks mean the same to both.
- `swizzledBlend2x2` of any four indices takes the first two from the first vector and the others from the second
  (its general case blended by the wrong lanes' flags and didn't compile; the named ones were right).
- `sign` of a NaN is 1 with its sign, at any width.
- `refract` takes the ratio for entering in the first and for leaving in the second component of `eta`.
- Integer types call intrinsics in the mid-tier: `__m128i`/`__m256i` carry no element type for basic-tier overloads.
  No AVX-512 intrinsics (`_mm_min_epi64`, `_mm_abs_epi64`, `_mm_mullo_epi64`); emulate them.
