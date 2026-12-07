# MSVC 14.52 / VS 2026 18.12 build-system follow-ups

## Motivation

The MSVC 14.52 toolchain is adopted (C++23, CMake presets, IPO/LTCG, matching CRT, warning-free MSVC and clang-cl
builds, all tests passing), `/Zc:cmath-` is pinned and the SSA optimizer is on again; see
`DONE/msvc-14-52-toolchain-modernization.md`. This file keeps the follow-ups that are still open.

## Scope (still open)

### 1. constexpr `<cmath>` (`/Zc:cmath`)

Pinned off (`/Zc:cmath-`), see `DONE/msvc-14-52-toolchain-modernization.md`. Re-evaluate if constexpr `<cmath>`
becomes useful or the LLVM-libc runtime gets faster.

### 2. clang-cl (secondary)

MSVC is the focus. For clang-cl, keep it compiling and spot-check performance, without chasing every difference.

- Performance spot check (2026-11-19, MSVC with `/d2SSAOptimizer-` and `/Ob2` vs clang-cl ThinLTO, min / median):
  Cornell box render 51.8 / 67.2 ms vs 35.5 / 53.9 ms. Cycles/intersection: AABBx2 13.51 / 14.28 vs
  6.89 / 7.75, AABB 10.68 / 15.04 vs 9.63 / 9.71, BoundingSphere 22.92 / 27.68 vs 19.36 / 25.72,
  SplittingPlane 10.88 / 12.58 vs 8.06 / 9.40, Mesh facet 49.96 / 64.06 vs 37.14 / 46.94.

- The test DLLs and `raytracerui.exe` still need `libomp.dll` (`VC/Tools/Llvm/x64/bin`) on `PATH`.
- Open (found 2026-11-29): `EnvironmentCoordinatesTest::allSkyFisheyeRadiusIsLinearInTheAngleToTheZenith` fails under
  `clang-release` ("zenith in the center: v", 0.499912 for 0.5); MSVC passes. Not analyzed.

### 3. LTCG reuses a clobbered zero register (found 2026-12-07)

With `/GL` and `/LTCG`, MSVC 19.52 can take a register that an inlined copy of a function zeroed
(`_mm256_setzero_pd`) as still zero in the next inlined copy, after overwriting it in between. Seen in the
`high-precision` build: `signedDistance(CappedTorusGeometry, point)`, inlined twice into a test, blended the offset
from the tube's circle with the point instead of with zero in its z and w lanes (0.78 for a point on a half torus's
rim, 0 expected). In the second copy:

```
vandnpd   ymm1, ymm9, ymm8      ; |point|
vblendpd  ymm0, ymm8, ymm1, 1   ; overwrites ymm0, the first copy's zero
...
vsubpd    ymm1, ymm6, ymm7      ; the distance from the circle
vblendpd  ymm1, ymm0, ymm1, 1   ; meant: its x into zero
```

- The source is right: the function gives 0 out of line (`__declspec(noinline)`), with its intermediates recorded, with
  clang-cl and in single precision.
- No switch cures it. In the project it showed with the SSA optimizer on and went away with `/d2SSAOptimizer-`; the
  repro below is right with the SSA optimizer on and wrong with it off. Other spellings of the same expression
  (`-Float4(c)` for `Float4(-c)`, `z + c r > 0` for `z > -c r`) only move the registers.
- `/d2SSAOptimizer-` is no way out for another reason: the `high-precision` build with it ends the renders of the
  Cornell box, the Showcase and Forms without a message (Lighting and Form Lights render as with the optimizer on,
  byte-identical). Not looked into.
- State: `signedDistance` of the capped torus is written as `z + c r > 0`, with which all presets pass. That is luck
  of the register allocation, not a fix; the same can hit any code that LTCG inlines more than once. The single
  precision build renders byte-identical to clang-cl's, so nothing shows there.
- Decided 2026-12-07: the `high-precision` preset keeps `/GL`, the capped torus's `signedDistance` stays as it is,
  no report to Microsoft for now.
- Open: try the repro again on newer toolsets; report it with the repro if it is still wrong there.

Repro (`cl /O2 /GL /arch:AVX2 /fp:precise /d2SSAOptimizer- lib.cpp main.cpp /link /LTCG` prints `-0.25 0.780776`;
without `/GL`, with `/Od` or without `/d2SSAOptimizer-` it prints `-0.25 0`):

```cpp
// lib.cpp
#include <immintrin.h>
struct Torus { double tubeRadius, halfAngle, endSine, endCosine; };
static __m256d dot3v(__m256d a, __m256d b) noexcept {
    const __m256d p = _mm256_mul_pd(a, b);
    return _mm256_add_pd(_mm256_add_pd(_mm256_permute4x64_pd(p, 0x00), _mm256_permute4x64_pd(p, 0x55)),
        _mm256_permute4x64_pd(p, 0xAA));
}
__m256d across() noexcept { return _mm256_setr_pd(1.0, 0.0, 1.0, 0.0); }
double signedDistance(const Torus& torus, const __m256d& point) noexcept {
    const __m256d majorRadius = _mm256_set1_pd(1.0 - torus.tubeRadius);
    const __m256d pa = _mm256_mul_pd(point, across());
    const __m256d fromAxis = _mm256_sqrt_pd(dot3v(pa, pa));
    const __m256d fromCircle = _mm256_blend_pd(_mm256_blend_pd(_mm256_setzero_pd(), _mm256_sub_pd(fromAxis,
        majorRadius), 1), point, 2);
    const __m256d end = _mm256_mul_pd(majorRadius, _mm256_setr_pd(torus.endSine, 0.0, -torus.endCosine, 0.0));
    const __m256d absPoint = _mm256_andnot_pd(_mm256_set1_pd(-0.0), point);
    const __m256d fromEnd = _mm256_blend_pd(_mm256_sub_pd(_mm256_blend_pd(point, absPoint, 1), end),
        _mm256_setzero_pd(), 8);
    const __m256d beyond = _mm256_cmp_pd(_mm256_permute4x64_pd(point, 0xAA), _mm256_mul_pd(fromAxis,
        _mm256_set1_pd(-torus.endCosine)), _CMP_GT_OQ);
    const __m256d picked = _mm256_blendv_pd(fromCircle, fromEnd, beyond);
    return _mm256_cvtsd_f64(_mm256_sqrt_pd(dot3v(picked, picked))) - torus.tubeRadius;
}
// main.cpp
#include <immintrin.h>
#include <cstdio>
#include <cmath>
struct Torus { double tubeRadius, halfAngle, endSine, endCosine; };
double signedDistance(const Torus& torus, const __m256d& point) noexcept;
int main() {
    volatile double tube = 0.25, z = -1.0, half = 1.5707963267948966;
    const double h = half;
    const Torus torus{tube, h, std::sin(h), std::cos(h)};
    const double a = signedDistance(torus, _mm256_setr_pd(0.0, 0.0, -0.75, 1.0));
    const double b = signedDistance(torus, _mm256_setr_pd(0.0, 0.0, z, 1.0));
    std::printf("%g %g (expected -0.25 0)\n", a, b);
}
```

## Out of scope

- `/feature:APX`, AVX10.2 codegen (depends on hardware; would go with an intrinsics-level bump in `vectorization`).
- ARM64 / ARM64EC.

## Key files

- `CMakeLists.txt` (root compiler / linker flag setup)
- `tests/*/src/test_module.cpp`, `tests/vectorization.native-test/include/opaque.h`
