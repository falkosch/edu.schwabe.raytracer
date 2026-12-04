# /fp:fast IEEE compliance issues

## Motivation

The project compiles with `/fp:fast` (MSVC) and `-fassociative-math -freciprocal-math -fno-signed-zeros` (GCC/Clang)
for performance. These flags relax strict IEEE 754 compliance, which causes subtle issues:

- Sign of zero is not preserved across arithmetic (`-0 + 0` may produce `-0` instead of `+0`)
- Operation reordering may change results for edge cases (NaN propagation, infinity arithmetic)
- Tests that assert strict IEEE behavior are fragile — they may pass or fail depending on inlining,
  optimization level, and LTCG codegen

## Known issues (resolved)

- `v_f32_4_SpecialValuesTest::negativeZeroArithmetic` — asserts `-0 + 0 = +0` (IEEE 754 §6.3),
  fails when LTCG + `/d2SSAOptimizer-` changes codegen path

### Resolution

The special-value tests ran their arithmetic on compile-time constants, so they tested the compiler's `/fp:fast`
constant folding rather than the SIMD instructions. Fixed in `668837b` (test: make IEEE special-value and
compiler-sensitive tests robust):

- `opaque()` (`tests/vectorization.native-test/include/opaque.h`) routes test operands through volatile memory, so the
  instructions under test really execute. Used in the -0/inf/NaN arithmetic tests of `v_f32_4` and `v_f32_8`
  (`special_values_test.cpp`) and in the movemask and multiply tests.
- Bitwise-operator tests compare bit patterns (mask lanes are NaNs).
- `computesExp` allows 4 ε (`exp_ps` is 1 ULP off `std::exp` with MSVC, 2 ULP with clang-cl).
- The sphere-normal test compares with a tolerance.
- The blackbody ratio test takes its temperatures at runtime; clang-cl's folding of the all-constant expression
  failed it.

Runtime code fixed alongside in `bf0dfe0` (fix(raytracing): keep spectral wrap in range and compute blackbody in
nanometers):

- `wrapToVisible()`/`wavelengthsAt()` fold boundary results back into [380, 780); reassociation used to leave 780 at
  780.
- `blackbody()` works in nanometers; in meters, λ⁵ ≈ 1e-32 and the (1e-9)⁵ factor were at the edge of the float range
  under reassociation.

All tests pass in MSVC Debug, MSVC Release and clang-cl Release.

## Dot product findings (2026-11-21)

From a search for hand-written dot products and sums that mirror `dot3v` / `dotv` (`_mm_dp_ps`); the compiler
findings and the clang-cl check are further below.

- `v_f64_4::horizontalSumv` (and its `dotv`) now sums `(p0 + p1) + (p2 + p3)` like `v_f32_4`, whose
  high-precision counterpart it is; `SceneObject`'s orientation check uses `dot3v`, as a 4-component `dotv` of a
  direction with a negated normal (w = -0) could return -0 for a perpendicular ray. `v_f32_8::horizontalSumv` keeps
  its order `((p0 + p4) + (p3 + p7)) + ((p1 + p5) + (p2 + p6))`, which the spectral conversions depend on; its
  misleading variable names are fixed.
- Left as is: `v_f32_4::horizontalSum3v` returns `(x + y) + z` (may be -0, unlike `dot3v`; it is a sum, not a dot
  product); `m_f32_4x4` vector × matrix is an FMA chain while matrix × vector matches `dotv` (nothing compares them).
- The mesh block test's lane dot products are explicit `multiplyAdd` chains now (`DONE/simd-batch-triangle-test.md`).

## Scope

Audit tests and runtime code for assumptions that require strict IEEE compliance. For each case, decide:

1. **Relax the test** — if the strict behavior is not needed for correctness
2. **Guard with `#pragma float_control`** — if a specific function needs IEEE semantics
3. **Use bitwise operations** — if sign preservation matters (e.g. `copysign` instead of arithmetic)

## Findings (2026-11-21, dot product search)

A search for hand-written dot products and sums that mirror `dot3v` / `dotv` (`_mm_dp_ps`), in a two-file LTCG /
ThinLTO model with the project flags:

- `x + 0` is dropped by MSVC `/fp:fast` with LTCG, and even by `/fp:precise` in a single file; MSVC Debug keeps it
  (no cross-file inlining), so Debug and Release can differ. Don't rely on `+ 0` to turn -0 into +0.
- clang-cl's flags fuse `a * b + c` into FMAs and reorder sums; MSVC Release only keeps the written order because of
  `/d2SSAOptimizer-`. Code that must round in a fixed way should use `multiplyAdd` / `multiplySub` explicitly. Done for
  the mesh block test; that and the fixes of the search are in `DONE/fp-fast-ieee-compliance.md`.
- Open: run `MeshTest::leafBlocksMatchNodeLoop` and the mesh benchmark checksums under `clang-release`; the
  single-facet test's own `determinant - (detU + detV)` may be reordered there too.

### Resolution

The audit (2026-12-04) searched the runtime code for sums in a fixed order, indices from `floor` and NaN comparisons,
and compared the fast builds with strict ones (MSVC `/fp:precise`; clang-cl without reassociation, reciprocals,
contraction and with signed zeros) in the tests, the mesh benchmarks and all 17 catalog scenes. The fast flags cost
correctness in three places and bought no speed, so they are gone (see below), and the three need no code of their own:

- **`sin` and `cos` under clang-cl:** `-fassociative-math` summed up the three parts of pi / 4 that the range reductions
  of `sse_mathfun.h` / `avx_mathfun.h` subtract one by one. The error was 2.7e-6 up to an angle of 100 and 2.2e-4 up to
  8000 (strict: 7.7e-8), and next to pi the sine's relative accuracy was lost. `#pragma clang fp reassociate(off)`
  around the headers changed nothing, as the operations are in the compiler's intrinsics headers; only a flag for the
  whole file helps. Tests: `sinAndCosKeepTheirAccuracyAtLargeAngles`, `sinKeepsItsRelativeAccuracyNextToPi`.
- **`tableCoordinates` under clang-cl:** the distributed division `(wavelength - 380) / step` put the first wavelength
  of the Smits spectra's grid just below 0, so its lower index was -1 and the lookup read before the table (with a
  weight near 0). Test: `startsAtTheFirstEntryOfAGridWithAnInexactStep`.
- **Tests blind to NaN under MSVC:** with `/fp:fast`, also in Debug, `Assert::AreEqual(1.f, NaN)` (with a tolerance
  too) and `Assert::IsTrue(NaN < 1.f)` passed. No test turned out to have hidden a NaN. Test:
  `comparisonsInTestsSeeNaN`.

Looked at and left as it is:

- **NaN guards in the runtime code** (`!(x > 0)` and the like, unspecified for NaN under `/fp:fast`): they catch zeros;
  a temporary count of NaNs and infinities in the hits' surfaces, lighting and results found none in any catalog scene,
  with MSVC or clang-cl.
- **`clang-release`:** `MeshTest::leafBlocksMatchNodeLoop` passes. The mesh benchmark's checksums equalled MSVC's on the
  teapot; on the dragon, one of 69838 coherent hits was lost and at least one incoherent ray hit another facet (rounding
  at facet edges, as in `determinant - (detU + detV)`). Both strict builds equal MSVC's.
- The other differences between clang-cl's fast and strict images were pixels at edges: of objects and textures, some
  exactly on a pixel boundary (the outer edges of the Form Lights' shelf, the rooms' edges along the image's diagonals),
  and in refractions and reflections, most in the showcase's glass dragon.

## The fast flags dropped (2026-12-04)

MSVC compiles with `/fp:precise`, clang and GCC without `-fassociative-math`, `-freciprocal-math` and
`-fno-signed-zeros`, and with `-ffp-contract=off` (MSVC's `/fp:precise` doesn't fuse either). `-mrecip=none`, which had
kept `-freciprocal-math` from estimating reciprocal square roots, went with them.

Measured before the decision, the whole build strict against the fast one, trace pass of the preview, median of 7
alternating runs, wall / CPU seconds:

| Scene | MSVC fast | MSVC strict | clang-cl fast | clang-cl strict |
|---|---|---|---|---|
| `cornell-box` | 1.017 / 25.31 | 1.036 / 25.53 | 0.883 / 21.31 | 0.876 / 21.05 |
| `lighting` | 0.347 / 8.28 | 0.345 / 8.30 | 0.279 / 6.53 | 0.274 / 6.00 |
| `showcase` | 0.706 / 17.27 | 0.680 / 17.12 | 0.567 / 12.88 | 0.603 / 13.92 |

- The strict builds of both compilers render all 17 catalog scenes to byte-identical images, with equal ray counters in
  the three above: a clang build can check an MSVC build.
- MSVC's images changed by at most 3 of 255 levels, except for 8 pixels of the showcase. The Cornell box's counters (the
  regression baseline in `CLAUDE.md`) stay the same, those of `lighting` and `showcase` change slightly.
- Tests that had been relaxed for the fast flags are strict again: `testEqualsOperator` and `testNotEqualsOperator` check
  the NaN lanes, `hotterObjectPeaksAtShorterWavelength` takes constant temperatures. `opaque()` stays, also in the
  remaining arithmetic tests with infinities and -0 on constants: MSVC drops `x + 0` under `/fp:precise` too.

- `BlackbodyTest::hotterObjectPeaksAtShorterWavelength` used to fail under clang-cl when every input was a compile-time
  constant (from `msvc-14-52-toolchain-modernization.md`, the cause in clang's folding wasn't analyzed). It passes
  with constants now.
- `/fp:precise` warns about double constants in float arrays (C4305): `avx_mathfun.h`'s constants got the `f` suffix that
  `sse_mathfun.h`'s have, with the same values.

## Commits

- `32cf1df` fix(raytracing): use explicit broadcasts and FMA in the mesh block test
- `90f4065` fix: sum v_f64_4 like v_f32_4 and use dot3v for the orientation check
- `cdc4b86` feat: vector types for both precisions, strict floating point, high-precision build
