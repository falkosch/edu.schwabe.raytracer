# MSVC 14.52 / VS 2026 18.13 build-system follow-ups

## Motivation

The MSVC 14.52 toolchain is adopted (C++23, CMake presets, IPO/LTCG, matching CRT, warning-free MSVC and clang-cl
builds, all tests passing), `/Zc:cmath-` is pinned, the SSA optimizer is on again and clang-cl is checked; see
`DONE/msvc-14-52-toolchain-modernization.md`. This file keeps the follow-ups that are still open: both wait for a newer
MSVC, nothing can be done with 19.52.37032 (VS 18.13.2, the newest release on 2026-12-28).

## Scope (still open)

### 1. constexpr `<cmath>` (`/Zc:cmath`)

Pinned off (`/Zc:cmath-`), see `DONE/msvc-14-52-toolchain-modernization.md`. Re-evaluate if constexpr `<cmath>`
becomes useful or the LLVM-libc runtime gets faster.

Checked again on 2026-12-28 (19.52.37032, `/O2 /fp:precise /arch:AVX2 /MT`, one P-core, median of 12 alternating runs):
with `/Zc:cmath` `pow` takes 1.97 times as long, `exp` 1.64, `log` 1.26, `acos` and `atan2` 1.18, but `cos` 0.83, `tan`
0.71 and `sin` 0.59. No `constexpr` in the sources calls a `<cmath>` function. It stays pinned.

### 2. MSVC takes a vector with a zero lower half for the zero vector (found 2026-12-07, cause 2026-12-28)

MSVC 19.52 can use a 256-bit vector whose lower half is literally zero and whose upper half isn't constant
(`_mm256_setr_pd(0, 0, z, 1)`: a `vxorpd`, then a `vinsertf128` into it) where the same function needs the all-zero
vector. Still so in 19.52.37032 (VS 18.13.2, whose release notes since 18.13.0 name no code generation fix). With
`cl /O2 /arch:AVX2` the last line of this prints `0 0 5 1` instead of `0 0 0 0`:

```cpp
#include <immintrin.h>
#include <cstdio>

volatile double v = 5;

__declspec(noinline) void print(const __m256d& a) {
    alignas(32) double x[4];
    _mm256_store_pd(x, a);
    std::printf("%g %g %g %g\n", x[0], x[1], x[2], x[3]);
}

int main() {
    const __m256d b0 = _mm256_setr_pd(0, 0, v, 1);
    const __m256d a1 = _mm256_setr_pd(v, 0, 0, 1);
    const __m256d b1 = _mm256_setr_pd(0, 0, 0, 0);
    print(b0);
    print(a1);
    print(b1);
}
```

- It needs neither `/GL` nor inlining (this item used to blame LTCG): those only bring the two vectors into one
  function. `/O1`, `/O2`, `/arch:AVX`, `/fp:strict`, the SSA optimizer on or off and the project's flags all print the
  wrong line; `/Od` and clang-cl print the right one.
- Where it was seen: the `high-precision` build, `signedDistance(CappedTorusGeometry, point)` inlined twice into a
  test (0.78 for a point on a half torus's rim, 0 expected), whose point `Float4(0, 0, z, 1)` has the zero lower half.
  It is written as `z + c r > 0` now, with which all presets pass: luck of the register allocation, not a fix.
- Single precision can be hit too, in 256-bit vectors (`Float8`; `Float4` is 128 bits wide there). No render shows it:
  MSVC and clang-cl render byte-identical images.
- `/d2SSAOptimizer-` is no way out: more cases go wrong with it (`DONE/`), and the `high-precision` build with it ends
  the renders of the Cornell box, the Showcase and Forms without a message (not looked into).

The library joins all halves by a blend now (`joinHalves`), chosen and measured in
`DONE/msvc-14-52-toolchain-modernization.md`. It avoids what triggers the bug, not the bug.

- Open: try the repro again on newer toolsets, and make `joinHalves` an insert again once it is fixed.

## Out of scope

- `/feature:APX`, AVX10.2 codegen (depends on hardware; would go with an intrinsics-level bump in `vectorization`).
- ARM64 / ARM64EC.

## Key files

- `CMakeLists.txt` (root compiler / linker flag setup)
- `tests/*/src/test_module.cpp`, `tests/vectorization.native-test/include/opaque.h`
