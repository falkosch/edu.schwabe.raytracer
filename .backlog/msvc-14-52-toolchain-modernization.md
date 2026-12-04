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

## Out of scope

- `/feature:APX`, AVX10.2 codegen (depends on hardware; would go with an intrinsics-level bump in `vectorization`).
- ARM64 / ARM64EC.

## Key files

- `CMakeLists.txt` (root compiler / linker flag setup)
- `tests/*/src/test_module.cpp`, `tests/vectorization.native-test/include/opaque.h`
