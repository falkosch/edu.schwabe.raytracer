# MSVC 14.52 / VS 2026 18.12 build-system follow-ups (done parts)

Carved out of `.backlog/msvc-14-52-toolchain-modernization.md`. The open clang-cl points and a later look at
`/Zc:cmath` stay there.

## Toolchain adoption

Visual Studio 2026 18.12 (MSVC Build Tools 14.52, `cl` 19.52.37025) is installed. These changes are already done:

- `/std:c++23` for MSVC ≥ 19.52. CMake ≤ 4.4.2 would otherwise pass `-std:c++latest` (C++26 draft).
- `/Zc:__cplusplus /Zc:preprocessor` for MSVC.
- `cmake_minimum_required(VERSION 4.0...4.3)`. The runtime library, debug info format and runtime checks now come from
  CMake's abstractions (CMP0091/0141/0184). The `/W`/`/MD` regex hacks are gone. Module scanning is off
  (`CMAKE_CXX_SCAN_FOR_MODULES`).
- `CMAKE_MSVC_RUNTIME_LIBRARY` matches the vcpkg triplet: `/MT`/`/MTd` for `*-static`, which fixes the old `/MD` vs.
  static-vcpkg CRT mix.
- `CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE` replaces the hand-written `/GL` + `/LTCG`. MSVC now also runs
  `lib /LTCG` on the static libraries. clang-cl, which ignored `/GL`, now gets ThinLTO with lld-link.
- `CMakePresets.json` (`debug`, `release`, `clang-release`) replaces `CMakeSettings.json`. The MinGW configuration was
  dropped: it hard-coded `C:/msys64` (not installed) and GCC 7.3, which can't build C++23, and the CppUnitTest tests
  are MSVC-only anyway.
- The redundant `/O2` and the unused `catch2` vcpkg dependency are gone. clang-cl compiles without warnings. All three
  presets build with 0 warnings.
- The test host crashes and Debug aborts are fixed (OpenMP runtime pinned, asserts to stderr, 518 test buffers
  aligned, several test and library bugs; see `c7353c9`, `46e61b6`).
- The `/fp:fast` special-value tests (`negativeZeroArithmetic` etc.) ran their arithmetic on compile-time constants,
  so they tested the compiler's constant folding. Their operands now go through `opaque()`
  (`tests/vectorization.native-test/include/opaque.h`), so the SIMD instructions really execute.
- clang-cl: all tests pass.
  - The bitwise-operator tests compare bit patterns (mask lanes are NaNs).
  - `computesExp` allows 4 ε (`exp_ps` is 2 ULP off `std::exp` with clang, 1 ULP with MSVC).
  - The sphere-normal test has a tolerance.
  - `wrapToVisible()`/`wavelengthsAt()` fold boundary results back into [380, 780). Reassociation used to leave
    780 at 780.
  - `blackbody()` works in nanometers. In meters, λ⁵ ≈ 1e-32 and the (1e-9)⁵ factor are at the edge of the float
    range under reassociation.
  - The blackbody ratio test takes its temperatures at runtime. With every input constant, clang's folding fails it.
- Result: 1858/61/384 tests pass in MSVC Debug, MSVC Release and clang-cl Release. The MSVC Release render differs
  from 11fd329 in 5 pixels by 1/255 (blackbody constants now derived in double).

## constexpr `<cmath>` / LLVM-libc math runtime (`/Zc:cmath`): done, pinned off

In 14.52, `/std:c++23 /Zc:cmath` enables P0533R9 (constexpr `<cmath>`) and the LLVM-libc based math runtime. It is
opt-in for now, but Microsoft says `/std:c++23` should imply `/Zc:cmath` in a future release.

- `cl` accepts `/Zc:cmath` and `/Zc:cmath-`. With `/Zc:cmath`, `constexpr std::floor/fmod/copysign/fmin` compile;
  without it or with `/Zc:cmath-` they don't. `sqrt`/`exp`/`sin` are not constexpr in C++23 either way. The project
  doesn't use constexpr `<cmath>`.
- Scalar float functions, standalone (`/O2 /fp:fast /arch:AVX2 /MT`, no auto-vectorization, 1M inputs; ns/call):

  | function | `/Zc:cmath-` (current) | `/Zc:cmath` |
  |---|---|---|
  | exp | 2.07 | 7.46 |
  | log | 2.16 | 2.71 |
  | pow | 6.23 | 9.35 |
  | sin | 6.96 | 8.62 |
  | cos | 6.65 | 9.92 |
  | tan | 5.30 | 9.39 |
  | acos | 8.23 | 8.09 |
  | atan2 | 15.06 | 14.83 |
  | sqrt | 0.63 | 0.63 |

  Accuracy is the same in both modes: 0 ULP against the double result rounded to float (`pow` at most 1 ULP).
- The project with `/Zc:cmath`: all tests pass and the Cornell box render is bit-identical. Render time and the
  intersection benchmarks show no difference beyond the noise, as the hot paths use the vectorized
  `sse_mathfun`/`avx_mathfun` code, not `<cmath>`. Scalar `<cmath>` is reached through the vectorization scalar wrappers,
  `v_f64_4`, `v_f32_4::pow` (tone mapping), texture-coordinate generation and HDR loading. Build time is unchanged.
- Decided and applied 2026-11-19: `/Zc:cmath-` is pinned for MSVC (root `CMakeLists.txt`). It keeps the faster
  current runtime when the default flips, and nothing in the project needs constexpr `<cmath>`. Re-evaluate if
  constexpr `<cmath>` becomes useful or the LLVM-libc runtime gets faster.

## The SSA optimizer: on again

### Findings (2026-11-19)

#### Build times (clean Release build, compile and link measured separately)

615 objects, Ninja, 32 logical cores:

| Variant | compile | link phase | `raytracerui.exe` link | `benchmarks.exe` link |
|---|---|---|---|---|
| A: `/d2SSAOptimizer-`, `/Ob2` (current) | 10.3 s | 9.7 s | 3.3 s | 3.3 s |
| B: SSA on, `/Ob2` | 10.5 s | 10.8 s | 3.3 s | 3.2 s |
| C: SSA on, `/Ob3` | 14.0 s | 12.3 s | 10.5 s | 5.7 s |
| D: `/d2SSAOptimizer-`, `/Ob3` | 13.3 s | 12.8 s | 11.3 s | 5.2 s |

The 14.50 LTCG link stall that `/d2SSAOptimizer-` was introduced for is gone in 14.52. `/Ob3` triples the exe link
time.

#### Benchmarks (`benchmarks.exe`, cycles/intersection, min / median of 6 interleaved runs)

| Benchmark | A | B | C |
|---|---|---|---|
| AABBx2 overlaps | 10.04 / 10.62 | 9.98 / 10.79 | 9.78 / 10.40 |
| AABB | 9.76 / 10.73 | 9.34 / 10.00 | 9.52 / 9.85 |
| BoundingSphere | 19.83 / 20.68 | 19.00 / 20.04 | 18.85 / 19.80 |
| SplittingPlane | 9.70 / 10.22 | 9.84 / 11.00 | 9.67 / 10.26 |
| Mesh facet | 44.01 / 46.02 | 42.66 / 43.92 | 41.46 / 43.35 |

Cornell box render, 512×512 (min / median of 6): A 50.5 / 61.8 ms, B 44.5 / 56.0 ms, C 43.2 / 48.7 ms.

D (`/d2SSAOptimizer-` + `/Ob3`) was only measured in a first, noisier batch of 3 runs, where A had:

| Benchmark | A | D |
|---|---|---|
| AABBx2 overlaps | 10.08 / 11.18 | 10.52 / 11.93 |
| AABB | 9.68 / 10.51 | 9.82 / 11.53 |
| BoundingSphere | 19.48 / 24.63 | 24.20 / 27.18 |
| SplittingPlane | 9.51 / 10.79 | 12.65 / 14.23 |
| Mesh facet | 45.25 / 51.43 | 45.34 / 45.36 |

D's render time was not measured.

#### `/d2SSAOptimizer-` stays: MSVC 14.52 miscompiles with the SSA optimizer

With `/GL` + `/fp:fast` and the SSA optimizer on, `(x * c) * c` evaluates to 0 when `c` is a float constant built
from integer bits (`_mm_castsi128_ps`), as the vectorization library builds `Two<…>()`, `Half<…>()`, `One<…>()` and
others. A float-literal constant (`_mm_set1_ps(2.0f)`) is fine, and so is `x * (c * c)`. `(x * One) * One` happened
to work. Without LTCG, with `/d2SSAOptimizer-`, or with `/fp:precise` the result is correct. Repro (two TUs,
`cl /O2 /GL /arch:AVX2 /fp:fast lib.cpp main.cpp && link /LTCG lib.obj main.obj`):

```cpp
// lib.cpp
#include <immintrin.h>
__m128 two() noexcept { return _mm_castsi128_ps(_mm_set1_epi32(0x40000000)); }
// main.cpp
#include <immintrin.h>
#include <cstdio>
__m128 two() noexcept;
int main() {
    volatile float vx = 1.19209290e-07f;
    const __m128 x = _mm_set1_ps(vx);
    std::printf("%g\n", _mm_cvtss_f32(_mm_mul_ps(_mm_mul_ps(x, two()), two())));  // prints 0, expected 4.76837e-07
}
```

In the test suite this zeroed the `computesExp` tolerance (`Epsilon * Two * Two`). With the SSA optimizer on, the
render differed in 0.93 % of the pixels. In a standalone repro the same optimizer also rewrote a machine-epsilon
loop like the one in `epsilon.cpp`, `while (f + 1 != 1)`, into `while (f != 0)` (allowed under `/fp:fast`), which
measures 1.4e-45 instead of 1.19e-07. In the library LTCG then folded `Epsilon` inconsistently with its runtime
value. The startup measurement stays (the hardware epsilon is not guaranteed to be `numeric_limits`), which is
another reason to keep the SSA optimizer off.

### Re-enable the SSA optimizer later

Decided 2026-11-19: the SSA optimizer stays off. It would be worth about 1–4 % on the micro-benchmarks and about
10 % render time. Possible later:

- Since 2026-12-04 the build uses `/fp:precise` (`DONE/fp-fast-ieee-compliance.md`), with which the repro above is
  correct and the machine-epsilon loop may not be rewritten. So turning it on may just need the test suite, the render
  diff and the timings again.
- Re-run the repro above on newer MSVC versions.
- Build the float constants from float literals instead of integer bit patterns, then re-run the test suite and
  the render diff with the SSA optimizer on. The machine-epsilon measurement would need a look as well.

`/Ob3` is not applied either (decided 2026-11-19). With the SSA optimizer on it adds 0–3 %. With it off, which is
the current setting, it was not faster (D above, 3 runs only). It also raises compile time by about 30 % and the
`raytracerui.exe` link from 3.3 s to 11.3 s. If the SSA optimizer is ever re-enabled, measure `/Ob3` again: 6
interleaved runs plus render time.

### Resolution (2026-12-04)

The SSA optimizer is on again: `/d2SSAOptimizer-` is gone from the root `CMakeLists.txt`. The build uses `/fp:precise`
now (`fp-fast-ieee-compliance.md`), which is what it takes: with `cl` 19.52.37029, the repro above and a
machine-epsilon loop like the library's still go wrong with `/fp:fast`, and both are right with `/fp:precise`, with
`/Ob2` and `/Ob3`.

- All tests pass. All 17 catalog scenes render byte-identical to the build without it, with equal ray counters, so also
  to clang-cl's.
- Trace pass of the preview, seconds, median of 9 runs in rotating order:

  | Scene | A: off, `/Ob2` | B: on, `/Ob2` | C: on, `/Ob3` | D: off, `/Ob3` |
  |---|---|---|---|---|
  | `cornell-box` | 1.095 | 1.018 | 1.032 | 1.099 |
  | `lighting` | 0.363 | 0.344 | 0.344 | 0.355 |
  | `showcase` | 0.760 | 0.697 | 0.689 | 0.741 |

- Benchmarks, cycles/intersection, min / median of 6 interleaved runs (with B, the forms that aren't
  listed are between 8 % faster and 5 % slower than with A):

  | Benchmark | A | B | C | D |
  |---|---|---|---|---|
  | AABBx2 overlaps | 13.77 / 14.55 | 12.15 / 12.33 | 12.00 / 12.84 | 13.67 / 14.32 |
  | AABB | 12.53 / 13.55 | 11.66 / 12.20 | 11.98 / 12.39 | 12.55 / 13.05 |
  | BoundingSphere | 15.55 / 16.43 | 15.22 / 15.91 | 15.30 / 15.85 | 15.70 / 16.29 |
  | SplittingPlane | 8.22 / 8.54 | 7.95 / 8.09 | 7.88 / 8.23 | 8.08 / 8.49 |
  | Disc | 6.44 / 6.55 | 4.49 / 4.64 | 4.45 / 4.71 | 5.37 / 5.53 |
  | CappedCone | 42.72 / 43.87 | 41.88 / 42.68 | 24.61 / 26.03 | 29.29 / 29.99 |
  | TruncatedPyramid | 23.92 / 24.74 | 19.36 / 20.05 | 18.75 / 19.32 | 23.67 / 24.81 |
  | Mesh facet | 25.98 / 27.58 | 22.07 / 23.02 | 20.34 / 21.39 | 21.45 / 22.60 |

- `raytracerui.exe` links in about 7.3 s instead of 6.7 s (7.7 s with `/Ob3`).
- `/Ob3` stays out: it helps some intersections (the cone by 40 %), but no render beyond the noise.

## Commits

- `7a8504a` feat(build): adopt MSVC 14.52 toolchain and CMake presets
- `bc553dc` fix(build): restore warning-free clang-cl build and drop redundant flags
- `46e61b6` fix(raytracing, vectorization): align spectral Float8 buffers and fix 256-bit lane asserts
- `c7353c9` fix(tests): resolve test host crashes and Debug aborts
- `eee6a08` build(msvc): pin /Zc:cmath- and document why the SSA optimizer stays off
- `bf0dfe0` fix(raytracing): keep spectral wrap in range and compute blackbody in nanometers
- `668837b` test: make IEEE special-value and compiler-sensitive tests robust
- `cdc4b86` feat: vector types for both precisions, strict floating point, high-precision build
