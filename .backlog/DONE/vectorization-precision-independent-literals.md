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

### Resolution

- **The sources and tests** of every library but `vectorization` (which needed nothing) have no literal, `Float{0.4f}`
  or `float` left that meets an alias. What is left are ImGui's and OpenGL's floats, the random distributions of the
  tests and benchmarks, and the PFM files' data. The suffixed integers in the sources all meet fixed-width types.
- **How values are written:**
    - A value with a constant function uses it (`One<Float>()`, `OneHalf<Float>()`, `Half<Float8>()`), named constants
      too, which are then `const`, not `constexpr`.
    - Other values are the decimal cast to the alias. Variables initialized with a cast or a constant function are
      `auto` (clang-tidy's `modernize-use-auto` finds nothing).
    - Tables go through `floatArray({...})` (`raytracing/common/float_array.h`), colour matrices through
      `colorMatrix({...})` (`raytracing/shading/color/color_matrix.h`).
    - `RGBS` has the constant functions `Zero`, `One` and `Half` in place of `RGBS::black()` and `RGBS::white()`.
- **The bounds of the explorer's proportions** are `Float`s: it clamped the model's values to ImGui's floats.
- **`tests/include/mixed_precision_assert.h`** wasn't needed anymore and is removed.
- **Initialization order:** `Goursat::MinHollowness` is no longer `constexpr`, and `scene_json.cpp`'s copy of it was
  still 0 in the clang-cl release build (two failing tests). It now reads the bounds where it uses them. No other
  static is initialized from another file's run-time constant (checked by the object files' dynamic initializers).
- **The rule** in the root `CLAUDE.md` says all this.

Verified 2026-12-04:

- **Builds and tests:** all four presets build and pass their tests (`vectorization` 3769, `primitives` 69, `raytracing`
  899, `scenemodel` 132, `raytracerui` 33). clang-cl in high precision with `-Wdouble-promotion` has no promotion
  warning left (14019 before) but five in `vectorization` and its tests, intended conversions between fixed-precision
  types. Its four other, older warnings are fixed too: an unused function in `SceneExplorer.cpp`, an unused variable in
  `SceneShader.cpp`, and the member order in `SpotLightPatch.cpp`'s two constructors, one of which left `form`
  uninitialized.
- **`.clang-tidy`:** without `AnalyzeTemporaryDtors`, a key current versions reject.
- **Single precision:** the three check renders and their counters are byte-identical to before.
- **High precision:** the renders changed a little, in two of the three scenes towards single precision. Mean absolute
  differences (of 255):

  | Scene         | Before to after | Single to before | Single to after |
  |---------------|----------------:|-----------------:|----------------:|
  | `cornell-box` |          0.0180 |           0.0374 |          0.0356 |
  | `lighting`    |          0.0002 |           0.0023 |          0.0024 |
  | `showcase`    |          0.0325 |           0.1152 |          0.1103 |

- **Render times** (least of 3 runs, before and after): single precision 1.054 and 1.051 s (`cornell-box`), 0.373 and
  0.398 s (`lighting`), 0.745 and 0.742 s (`showcase`); high precision 1.660 and 1.645 s, 0.611 and 0.549 s, 1.102 and
  1.084 s. The differences are within the runs' spread.

## Commits

- `ecbcdd8` refactor: the raytracer's literals without a fixed precision
- `f610051` refactor: the scene model's literals without a fixed precision
- `818144d` refactor: the UI's literals without a fixed precision
- `88b0b80` refactor: the benchmarks' literals without a fixed precision
- `0bc574f` test: primitives' literals without a fixed precision
- `3fdce6a` docs: the rule on literals without a fixed precision
