# MSVC 14.52 / VS 2026 18.12 build-system follow-ups (done parts)

Carved out of `.backlog/msvc-14-52-toolchain-modernization.md`. A later look at `/Zc:cmath` and at MSVC's zero
vector bug on newer toolsets stays there.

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

## clang-cl: the OpenMP runtime and the fisheye test

- The test DLLs and `raytracerui.exe` still need `libomp.dll` (`VC/Tools/Llvm/x64/bin`) on `PATH`.
- Open (found 2026-11-29): `EnvironmentCoordinatesTest::allSkyFisheyeRadiusIsLinearInTheAngleToTheZenith` fails under
  `clang-release` ("zenith in the center: v", 0.499912 for 0.5); MSVC passes. Not analyzed.

### Resolution

- `copy_openmp_runtime()` in the root `CMakeLists.txt` copies `libomp.dll` next to the executables and test DLLs
  (`rendering-test-scene-findings.md`).
- The test failed by `normalize3`'s reciprocal estimate under clang; with `-mrecip=none` it passes, checked again
  2026-12-28 (`tests-clang-release-exact-comparisons.md`).

## clang-cl (secondary)

MSVC is the focus. For clang-cl, keep it compiling and spot-check performance, without chasing every difference.

- Performance spot check (2026-11-19, MSVC with `/d2SSAOptimizer-` and `/Ob2` vs clang-cl ThinLTO, min / median):
  Cornell box render 51.8 / 67.2 ms vs 35.5 / 53.9 ms. Cycles/intersection: AABBx2 13.51 / 14.28 vs
  6.89 / 7.75, AABB 10.68 / 15.04 vs 9.63 / 9.71, BoundingSphere 22.92 / 27.68 vs 19.36 / 25.72,
  SplittingPlane 10.88 / 12.58 vs 8.06 / 9.40, Mesh facet 49.96 / 64.06 vs 37.14 / 46.94.

### Resolution (2026-12-28)

Full builds had 78 clang warnings again, from work since the item above. 75 were aggregates of `Color` and
`SpectrumTable` whose last member had no initializer (`{}` now), three were unused: a constant in
`PhotometricProfile.cpp`, a member of `SkyShader` and a lambda's capture in a test. `clang-release` builds without
warnings now and passes all tests.

Its images of the Cornell box, Forms, Studio, Textures and Light Colors are byte-identical to MSVC's. Previews with all
threads, 4 alternating rounds, against MSVC (and MSVC against itself): CPU time 0.787 (1.019), wall time 0.91 to 0.96
by scene. The gap isn't followed up: MSVC is the focus.

## A zero lower half taken for the zero vector: the halves are blended

The bug, its repro and what is still to do (newer toolsets) stay in the open item.

Workarounds, measured 2026-12-28 on generated functions (8 to 22 random AVX operations, blends with zero and partly
constant arguments among them, each called 2 or 3 times; wrong results against `/Od`):

| Variant                                  | Doubles, `/O2` | Doubles, SSA off | Floats, `/O2` | Floats, SSA off |
|------------------------------------------|----------------|------------------|---------------|-----------------|
| as it is                                 | 6 of 17000     | 99 of 18000      | 1 of 19000    | 5 of 12000      |
| `__declspec(noinline)`                   | 5 of 8000      | 9 of 8000        | 0 of 2000     | 0 of 2000       |
| zeros as `_mm256_set1_pd(0)`, inlined    | 0 of 8000      | 0 of 13000       | 0 of 14000    | 0 of 7000       |
| zeros as `_mm256_set1_pd(0)`, `noinline` | 3 of 5000      | 3 of 5000        | -             | -               |
| halves joined by a blend, inlined        | 0 of 10000     | 0 of 10000       | 0 of 5000     | 0 of 5000       |
| halves joined by a blend, `noinline`     | 0 of 5000      | 0 of 5000        | -             | -               |
| no vector with a zero lower half         | 0 of 5000      | 0 of 5000        | -             | 0 of 5000       |
| clang-cl                                 | 0 of 5000      | -                | -             | -               |

- Joined by a blend: `_mm256_blend_pd(lower, _mm256_permute4x64_pd(upper, 0x44), 12)` in place of `_mm256_set_pd` and
  `_mm256_set_m128`, in the constructors of `v_f64_4` and `v_f32_8`. One instruction more than the `vinsertf128`, and
  the compiler doesn't fold a vector of constants into one load any more. `_mm256_set_m128` and `_mm256_insertf128`
  are hit more often than `_mm256_setr_pd` (7 against 1 of the same 5000).
- `Zero<...>()` as `_mm256_set1_pd(0)` alone leaves the zeros that the compiler finds itself (`Float4(0, 0, 0, 0)`),
  and vectors joined by `_mm256_insertf128_pd` (5 of 5000 wrong with it, doubles, `/O2`, inlined).
- `/Od` or `#pragma optimize("", off)` on a function helps that function only.
- Decided 2026-12-07: the `high-precision` preset keeps `/GL`, the capped torus's `signedDistance` stays as it is.

### Resolution (2026-12-28)

`joinHalves(lower, upper)` (`architecture/compiler_intrinsics.h`) blends the halves with MSVC and inserts the upper one
with the other compilers. Everything in the library that joins two different halves uses it: the constructors, the
replaced components and the divisions of 8- and 16-bit lanes, the 3-component types read from memory, the AVX versions
of the integer operations. Operations that swap or copy halves (`zwxy`, `xyxy`, `zwzw`, `minv`, `maxv`,
`horizontalSumv`, the swizzles by eight indices) use `_mm256_permute4x64_*` and `_mm256_permutevar8x32_*` with AVX2 in
place of `_mm256_permute2f128_*`.

- The integer vectors are hit too: `_mm256_set_epi64x` in 2 and `_mm256_insertf128_si256` in 1 of 10000 functions with
  `/O2`, `_mm256_set_epi64x` in 829 and `_mm256_set_epi32` in 277 with `/d2SSAOptimizer-`; blended none.
- Generated functions (3 to 6 vectors of zeros, ones and a value, printed, a quarter of them as sums) through the
  library's constructors, with the flags of `release` and `/LTCG`, wrong results of 16000 per type:

  | Constructor | Before | After |
  |---|---|---|
  | `v_f64_4` | 33 | 0 |
  | `v_f32_8` from components | 3 | 0 |
  | `v_f32_8` from halves | 5 | 0 |
  | `v_i64_4` | 3 | 0 |
  | `v_ui64_4` | 1 | 0 |
  | `v_i32_8`, `v_ui32_8` | 0 | 0 |

- The other operations the same way (swizzles, reductions, replaced components, divisions, 3-component loads): 1 of
  37800 before (`v_i16_16`), none after; 7 of 10800 before with `/d2SSAOptimizer-`, none after. The swizzles never went
  wrong, before or after.
- AVX without AVX2 has no `_mm256_permute4x64_pd`. Taking the upper half from memory (`_mm256_broadcast_pd`) gave 0
  wrong of 42000; `_mm256_permute2f128_pd` and `_mm256_insertf128_pd` of the upper half with itself gave 21 of 16800
  each, the plain insert 7.
- `join_halves_test.cpp` keeps generated functions that went wrong before, by their seeds: with the old constructors
  linked into the test DLL both of its tests fail. It covers doubles and 64-bit integers; no function of its form went
  wrong for `v_f32_8` (5100 seeds).
- MSVC still makes inserts of its own where it merges two stores of 16 bytes side by side. One in `raytracerui.exe`
  has a zero lower half; it is only stored.
- Cost, CPU time with all threads, against the state before (and the state before against itself), over the Cornell
  box, Forms, Studio, Textures and Light Colors: `release` 1.004 (1.008), `high-precision` 0.958 (1.001), faster since a
  swizzle of `v_f64_4` across the halves is one instruction now instead of four.
- The Cornell box, Light Colors and Studio are byte-identical to before with MSVC, clang-cl and in `high-precision`.

## Commits

- `7a8504a` feat(build): adopt MSVC 14.52 toolchain and CMake presets
- `bc553dc` fix(build): restore warning-free clang-cl build and drop redundant flags
- `46e61b6` fix(raytracing, vectorization): align spectral Float8 buffers and fix 256-bit lane asserts
- `c7353c9` fix(tests): resolve test host crashes and Debug aborts
- `eee6a08` build(msvc): pin /Zc:cmath- and document why the SSA optimizer stays off
- `bf0dfe0` fix(raytracing): keep spectral wrap in range and compute blackbody in nanometers
- `668837b` test: make IEEE special-value and compiler-sensitive tests robust
- `cdc4b86` feat: vector types for both precisions, strict floating point, high-precision build
- `1a0eb92` feat(raytracing): fix the test scene findings and add distribution ray tracing
- `788904c` fix(build): no reciprocal estimates under clang, so normalize3 stays exact
- `f5e600a` fix(vectorization): join halves by a blend with MSVC, which took vectors with a zero lower half for the zero
  vector (joinHalves), swap and copy halves with one instruction, and tests that fail without it
- `0ee3d50` feat(vectorization): all constants by instructions in registers (packedConstant), also where the compilers
  made loads of them, and OneX to OneW for all vector types
- `cb7df7b` fix(build): restore the warning-free clang-cl build
