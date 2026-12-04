# Literals without a fixed precision in code with the API types

## Motivation

The API-tier aliases (`Float`, `Float2` to `Float8`, `Float3x8`, `Float4x4`, `MFloat4x4`, `Int`, `UInt`, `Int4`,
`UInt4`, `MInt4x4`, ...) switch to the 64-bit types with `VECTORIZATION_HIGH_PRECISION`. Code written with them must
not assume a fixed type for its literals: `0.02f` stays a float in either build, and as a double it is a little less
than 0.02. `brdf::MirrorRoughness` was `0.02f`, so in high precision a scene file's roughness of 0.02 counted as rough,
and the Showcase's chrome and diamond rendered rough (`DONE/vectorization-three-component-and-soa-types.md`, fixed as
`static_cast<Float>(0.02)`). A literal that is exact in float (`0.5f`, `2.f`) has the same value in both builds, but
it still ties the code to float: `std::max(x, 0.1f)` doesn't compile with a double `x`.

The rule is in the root `CLAUDE.md` (Development Rules): no `f` or `u` suffixes, no `Float{0.4f}` and no `float` where
a value meets the aliases. Write the constant functions (`Zero<Float>()`, `One<Float>()`, `Half<Float>()`,
`OneHalf<Float>()`, `Two<Float>()`, `Pi<Float>()`, `ReciprocalPi<Float>()`, `DegreeToRadian<Float>()`, ...; or those of
the vector types, `Half<Float4>()`), and otherwise the decimal as a double cast to the alias:
`static_cast<Float>(0.02)` (also in `constexpr` contexts, where the constant functions can't be called), vectors from
it (`Float4(static_cast<Float>(0.25))`). Integers that meet `Int` or `UInt` alike: `One<UInt>()`,
`static_cast<UInt>(3)`.

Size, counted 2026-12-04 by grep (`f`-suffixed literals, ImGui's and other APIs' included):

| Where                           | Literals | Files |
|---------------------------------|---------:|------:|
| `sources/raytracing`            |     1488 |    78 |
| `sources/scenemodel`            |      152 |    20 |
| `sources/raytracerui`           |      440 |    12 |
| `sources/benchmarks`            |      158 |     5 |
| `tests/primitives.native-test`  |      826 |    10 |
| `tests/raytracing.native-test`  |    10471 |    85 |
| `tests/scenemodel.native-test`  |     1455 |    15 |
| `tests/raytracerui.native-test` |      295 |     6 |

`Float{0.4f}`, the way literals were typed so far, comes 100 times outside the vectorization tests (the scenes built
in code, `SceneExplorer.cpp`, `WindowsRaytracerUI.cpp`, the high-precision build's fixes such as
`form_compilation.cpp`'s `Float{360.f}` and `scene_json_test.cpp`'s `Float{128.f} / Float{255.f}`). The `float`
keyword: 6 times in `sources/raytracing`, 51 in `sources/raytracerui` (mostly ImGui's), `static_cast<float>` 18 times
in `sources/raytracerui`; `u`-suffixed integers 53 times in `sources/raytracing`.

## Scope

### In scope

- Every literal that meets an API type, in the sources and in the tests: it initializes one, is compared with one,
  is passed as one or computes with one. That includes the tests' expected values and tolerances
  (`Assert::AreEqual(0.5f, x(...), 1e-5f)`) and the vectorization tests written with the aliases
  (`api_type_definitions_test.cpp`).
- `float` and `double` where they meet the aliases: variables, parameters, `static_cast<float>`. They fix the
  precision like a literal.
- Integer literals with suffixes (`1u`, `2ul`) that meet `Int`, `UInt` and their vectors.

### Out of scope

- Code written for a fixed precision: the vectorization library's own types (`Float_32`, `v_f32_4`, `v_f64_4`, ...)
  with their sources and tests, and data whose format is 32-bit floats (PFM, `HDRImage`'s file I/O).
- The std library where it doesn't meet the aliases (`std::uniform_real_distribution<float>` in the tests draws
  floats on purpose, so that both precisions test the same fixtures), Windows, OpenGL, ImGui (`ImVec2`, the widgets'
  `float`s) and Boost.JSON (doubles).

### Method

1. **Find them:**
    - Build with clang-cl in high precision, with `-Wdouble-promotion`, in a throwaway build directory (the
      `clang-release` preset with `-DVECTORIZATION_HIGH_PRECISION=ON`). The warning names every float that is widened
      to a `Float` implicitly: initializations, arithmetic, arguments, comparisons, `float` variables (checked
      2026-12-04).
    - It doesn't see braces and explicit casts (`Float{0.4f}`, `static_cast<Float>(0.4f)`), literals that meet a
      `float` parameter, or the integer suffixes: grep for those (`[0-9.]f\b`, `\bfloat\b`, `[0-9]u\b`) and judge each
      hit by the type it meets.
2. **Fix them** by the rule above, library by library, one commit each.
3. **The tests:** once their literals are typed by the aliases, check whether `tests/include/mixed_precision_assert.h`
   (which lets `Assert::AreEqual` compare a float literal with a `Float`) is still needed, and remove it if it isn't.

### Verification

- **Single precision:** the three check renders (`cornell-box`, `lighting`, `showcase`) and their counters stay
  byte-identical. `static_cast<float>(0.02)` is `0.02f` except where the double rounding differs (a decimal whose
  nearest double lies halfway between two floats): look into any render that changes.
- **High precision:** it builds without warnings, also with clang-cl and `-Wdouble-promotion`, and the tests pass. The
  renders may change, being nearer to the decimals now: compare them with the renders before, and with single
  precision (mean difference, as in `DONE/vectorization-three-component-and-soa-types.md`).
- All presets build and pass their tests.

## Key files

- `CLAUDE.md` -- the rule (Development Rules)
- `sources/vectorization/include/vectorization/constants/values/` -- the constant functions
- `sources/raytracing/include/raytracing/shading/brdf/ggx.h` -- `MirrorRoughness`, the case that showed it
- `sources/raytracerui/src/tests/` -- the scenes built in code (`Float{...f}` in bulk)
- `tests/include/mixed_precision_assert.h` -- the tests' workaround for float literals
- `.backlog/DONE/vectorization-three-component-and-soa-types.md` -- the high-precision build
