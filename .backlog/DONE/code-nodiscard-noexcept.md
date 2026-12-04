# `[[nodiscard]]` and `noexcept` for the functions that compute values

## Motivation

CLion (clang-tidy's `modernize-use-nodiscard`) reports "Function '...' should be marked [[nodiscard]]" nearly
everywhere: no function in the repository has the attribute. Almost all of them only compute a value, so a call that
drops the result is a mistake (`normalize3(v);` in place of `v = normalize3(v);`), and the compiler could say so.

Many functions that compute numbers or vectors also lack `noexcept`. The vectorization library and `primitives` have it
as a rule, the other libraries only in part.

Functions in the libraries' headers, counted 2026-12-04 by a regex (roughly right, no parser):

| Library         | Return a value | `[[nodiscard]]` | `noexcept` | `const` members |
|-----------------|---------------:|----------------:|-----------:|----------------:|
| `vectorization` |           7121 |               0 |       7064 |              78 |
| `primitives`    |             61 |               0 |         61 |               0 |
| `raytracing`    |            677 |               0 |        299 |             422 |
| `scenemodel`    |             83 |               0 |          1 |              25 |
| `raytracerui`   |             80 |               0 |          3 |              42 |
| `logging`       |              8 |               0 |          0 |               2 |
| `benchmarks`    |              9 |               0 |          0 |               2 |

## Scope

### 1. `[[nodiscard]]`

- **Mark** every function whose result is the reason to call it: free functions, static and `const` member functions,
  the operators that return a new value (`+`, `*`, `==`, ...), the constant functions (`Zero<T>()`), factories. On the
  declaration in the header; functions that are only in a `.cpp` file (anonymous namespaces) too.
- **Don't mark** functions called for their effect, whose result is a by-product: compound assignments (`+=`), `trigger`
  (the run's id), the explorer's rows (`dragRow` returns whether the value changed), setters that return `*this`. Where
  the result reports a failure (`Bitmap::saveAsPNG`, loading functions), mark it and handle the result at the calls.
- Overrides don't inherit the attribute: mark the virtual function and each override.
- `modernize-use-nodiscard` reports 358 functions in the sources (2026-12-04: `raytracing` 319, `raytracerui` 32,
  `scenemodel` 7), only `const` member functions, without operators and those that take non-const references or
  pointers. The free functions, most of the code, need a pass of their own (a script over the headers, checked by the
  compilers' unused-result warnings).
- **Vectorization:** 7121 declarations with one more attribute each make the headers harder to read. Try the attribute
  on the types first (`struct [[nodiscard]] v_f32_4`): it covers every function that returns the type by value, and not
  the compound assignments, which return references. Only the functions that return scalars (`x()`, `dot3()`,
  `allTrue()`) are then left to mark. Check that MSVC, clang-cl and CLion's inspection all accept it, and decide the
  same for `RGBS`, `Ray`, `AxisAlignedBoundingBox` and the like.

### 2. `noexcept`

- **Mark** the functions that compute numbers, vectors, colours, spectra and intersections from their arguments and
  members: the forms' intersection tests and bounds (`getBounding`, `getIndividualIntersectionCosts`, `overlaps`), the
  shaders' samples, the noise generators, `PixelRays`, `KDTreeNode`'s and `KDTreeRoot`'s queries, the getters.
- A virtual function that becomes `noexcept` needs it on every override, the tests' included.
- **Don't mark** functions that allocate, read files, start threads, lock, or call a `std::function` or other code that
  may throw: loading, building trees, `SceneCompiler`, reading and writing JSON (`scenemodel` is compiled with
  exceptions, and a throw out of a `noexcept` function ends the process).
- Don't expect faster renders: exceptions are off in all but the targets that opt in. The gain is the statement itself,
  less unwinding code in the targets with exceptions, and moves where `std::vector` grows (`noexcept` move
  constructors: check the types that declare their own).

### 3. Keep it that way

- Add the rule to the root `CLAUDE.md` (Development Rules), and a line on `[[nodiscard]]` to the function signature
  conventions in `sources/vectorization/CLAUDE.md` (which has `noexcept`).
- Add `modernize-use-nodiscard` to `.clang-tidy`, with `modernize-use-auto` (followed since
  `DONE/vectorization-precision-independent-literals.md`).

### Out of scope

- Other clang-tidy checks, and the tests' own helper functions.

## Verification

- All presets build without new warnings (MSVC C4834, clang `-Wunused-result`) and pass their tests. Look at each
  dropped result the attribute finds: it is a bug, or the function shouldn't be marked. No `(void)` casts to silence
  one without a reason.
- `clang-tidy --checks=-*,modernize-use-nodiscard` finds nothing in the sources, or only functions left out on purpose.
- The three check renders (`cornell-box`, `lighting`, `showcase`) and their counters stay byte-identical, and the render
  times as they are.

## Key files

- `sources/vectorization/include/vectorization/*/type.h` -- the vector types
- `sources/raytracing/include/raytracing/geometry/partitioning/GeometryNode.h`, `geometry/forms/Form.h` -- the virtual
  functions with the most overrides
- `sources/scenemodel/CMakeLists.txt` -- exceptions on
- `.clang-tidy`, `CLAUDE.md`, `sources/vectorization/CLAUDE.md` -- the checks and the rules

### Resolution

Functions of the sources (headers and `.cpp` files, counted with libclang; "by the type": they return a marked type by
value):

| Library         | Return a value | By the type | Own `[[nodiscard]]` | Left out | `noexcept` before | after | of all |
|-----------------|---------------:|------------:|--------------------:|---------:|------------------:|------:|-------:|
| `vectorization` |           6917 |        3936 |                2897 |       84 |              7362 |  7370 |   7400 |
| `primitives`    |             61 |          44 |                  17 |        0 |                81 |    81 |     81 |
| `raytracing`    |            811 |         271 |                 530 |       10 |               419 |   960 |   1103 |
| `scenemodel`    |            199 |          35 |                 162 |        2 |                 3 |    99 |    226 |
| `raytracerui`   |            126 |           8 |                  76 |       42 |                 3 |    59 |    199 |
| `logging`       |              6 |           0 |                   5 |        1 |                 0 |     2 |     22 |
| `benchmarks`    |             38 |           0 |                  37 |        1 |                 0 |    25 |     51 |

- **`[[nodiscard]]` on the types** that are values in themselves: the vectorization library's 46 vectors, matrices and
  structures of arrays, `primitives`' 9 types, `RGBS` and `Spectrum`. MSVC (C4834), clang-cl and CLion accept it.
    - clang-tidy's check doesn't look through aliases: 91 `const` members that return `Float4`, `Size2`,
      `SpectralVector` and the like have the attribute as well.
    - MSVC doesn't take the attribute over from a template to its explicit specializations (clang does): they have
      their own.
- **Left out:** assignments and stream operators, `main`, `WinMain` and the window procedures, `Raytracer::trigger`, the
  explorer's `draw...` functions and rows, `Mesh::deform`, `DynamicKDTree::update`, and `SceneSession::open`, `save` and
  the like (`lastError()` keeps the failure).
- **`noexcept`** for what calls only `noexcept` functions, each other, or functions of the standard library that don't
  throw, found by going through the calls. Virtual functions only where every override qualifies, the tests' included.
    - `SceneShader`'s samples of the environment light grew the shadow cache where it was too small, so that no shader's
      `sample()` qualified. `RaytracerCache` reserves the slot, so an assertion is there instead.
    - No type outside `vectorization` declares a move constructor of its own.
- **Dropped results:** none was a bug.
    - `DynamicKDTree` now asserts that it removed the geometry it moves.
    - Five calls are only for their effect and have a `(void)` with the reason: `KDTreeBalancer`'s splits (a node may
      stay a leaf), the table of albedos built before the threads start, the pixels traced for the record, and the
      benchmarks' two counting passes.
    - About 60 calls in the tests, most of which looked at a hit's normal or texture coordinates without checking that
      the ray hits: `nearestHit()` (`form_ray_checks.h`) asserts it and returns the hit. Three have a `(void)` with the
      reason.
- **The rules** are in the root `CLAUDE.md` (Development Rules) and `sources/vectorization/CLAUDE.md`, and
  `.clang-tidy` has `modernize-use-nodiscard` and `modernize-use-auto`.

Verified 2026-12-04:

- All four presets build without warnings and pass their tests (`vectorization` 3769, `primitives` 69, `raytracing` 899,
  `scenemodel` 132, `raytracerui` 33). clang-cl builds the high precision without new warnings, too.
- `modernize-use-nodiscard` and `modernize-use-auto` find nothing in the sources.
- The three check renders and their counters are byte-identical in single and in high precision.
- Render times (medians of 5 runs, before and after): single precision 1.031 and 1.002 s (`cornell-box`), 0.360 and
  0.349 s (`lighting`), 0.721 and 0.716 s (`showcase`); high precision 0.575 and 0.556 s (`lighting`), 1.055 and 1.058 s
  (`showcase`), and 1.560 and 1.544 s (`cornell-box`, 20 runs: 5 had shown a difference that was noise).

## Commits

- `c1c7495` refactor: [[nodiscard]] and noexcept in the benchmarks
- `d5fce0c` refactor: [[nodiscard]] and noexcept in the UI
- `cb2873d` refactor: [[nodiscard]] and noexcept in the scene model
- `4c65ab0` refactor: [[nodiscard]] and noexcept in the raytracer
- `38e7569` refactor: [[nodiscard]] on primitives' types and functions
- `91ed418` refactor: [[nodiscard]] on the vectorization library's types and functions
- `11d9c4c` refactor: [[nodiscard]] and noexcept in the logging library
- `8b64103` docs: the rules on [[nodiscard]] and noexcept
