# Lane buffers, kind A: vectors stored to read single lanes

The whole item, moved in two parts.

## Scope

### 1. The replacements

- **A lane by index**: declare the `Float8` (or `UInt8_32`) before the loop, assign it per block, read `v[lane]`.
- **Lane 0 of an 8-lane call for one value**: `x1(call(...))`, no buffer.
- **A scalar test per lane** (`if (NoLs[lane] <= 0 || geometricCosines[lane] <= 0) continue;`): the bits of one mask
  per block, `skipped = isNegative((NoL <= zero) | (cosines <= zero))`, then `if (skipped >> lane & 1) continue;`, as
  `traceRoughTransmission` keeps `transmitting`.
- **A loop over lanes that holds a flag** (`if (cut[lane] > 0)`): iterate the mask's bits,
  `for (auto bits = isNegative(mask); bits != 0; bits &= bits - 1)`.

### 2. The sites

Paths under `sources/`; the count of declarations in parentheses.

- `raytracing/src/raytracing/shading/SceneShader.cpp` (41):
    - 95-96 `values`, `cosines`: lane 0 of the lobe's 8-lane calls.
    - 387 `surfaceCosines`: a `> 0` test, mask bits.
    - 464-468, 992-995, 1324-1328, 1901-1905 `distances`, `NoLs`, `lightPdfs`, `irradianceWeights`,
      `diffuseWeights`, `fresnelTerms`, `highlightWeights`: per shadow ray, with tests that become mask bits.
    - 718 `laneWeights`: filled through `PointLightLanes::pickWeights(..., Float* weights)`; the function returns or
      fills a `Float8` instead.
    - 785-790 `laneDistances`, `laneShadowDistances`, `laneDiffuseIntensities`, `laneAttenuatedIntensities`,
      `laneValues`, `laneFresnelTerms`: keep the block's `incidences` alive and read its lanes.
    - 1561-1564 `weights`, `bounces`, `DGs`, `fresnelTerms`; 1658-1664 `shutterDistances`, `NoLs`,
      `irradianceWeights`, `transmissions`, `fresnelTerms`, `highlightWeights`, `sampleBounces` (captured by the
      `highlightTerms` lambda); 1791 `wayWeights`.
- `raytracing/src/raytracing/Raytracer.cpp` (17):
    - 1551, 1745, 2011, 2156, 2379 the seeds (`UInt_32`): `UInt8_32 seeds = deriveSeeds(...)`, `seeds[lane]`.
    - 1556-1559, 1562 `NoLs`, `geometricCosines`, `fresnelTerms`, `maskings`, `densities`; 1748 `lengths`;
      2158-2160 `geometricCosines`, `rayWeights`, `densities`; 2383 `geometricCosines`; 2623-2624 `fresnelTerms`,
      `maskings`.
- `raytracing/src/raytracing/shading/EnvironmentSampler.cpp` (7): 61, 62, 183, 197, 223, 224 index-valued vectors
  read as table indices; 244 `values`, lane 0 of `density` for one direction (the `Float3 lanes[8]` loop before it
  is the broadcast constructor).
- `primitives/src/primitives/LatheGeometry.cpp` (6): 369-374 `entries`, `exits`, `outerEntries`, `outerExits`,
  `innerEntries`, `innerExits`; the equality tests between them become bits of `isNegative(a == b)`.
- `raytracing/src/raytracing/shading/SpotLightGeometry.cpp` (6): 82-83 `lanesU`, `lanesV`; 129 `peaks` and 477-479
  `pathBounces`, `pathU`, `pathV` are lane 0.
- `raytracing/src/raytracing/shading/SpotLightPatch.cpp` (6): 170-171 `crossingsU`, `crossingsV` (blocks, read
  `[i / 8][i % 8]`); 1216 `lanesPassed`; 1280 `distances` (lane 0); 1511-1512 `lanesU`, `lanesV`.
- `raytracing/src/raytracing/shading/PhotometricProfile.cpp` (5): 105, 309, 310 by index; 340, 341 lane 0.
- `shading/src/shading/DwivediGuide.cpp` (4): 33-34, 46-47 copies of the members `lengths`, `logs`, `sigmaT`.
- `raytracing/src/raytracing/shading/FacetEmitter.cpp` (3): 352 `cut` (a flag per lane: mask bits), 380 `places`,
  459 `laneShares`.
- `raytracing/src/raytracing/shading/BoxLightFaces.cpp` (2): 196 `cornerHeights`, 456 `lanesPassed`.
- `raytracerui/src/selection_overlay.cpp` (2): 106-107 `alongU`, `alongV`; or the points in lanes,
  `multiplyAdd(Float4x8(u), alongU, multiplyAdd(Float4x8(v), alongV, Float4x8(center)))`.
- `scenemodel/src/scenemodel/SceneCompiler.cpp` (2): 187-188 `pointsU`, `pointsV`.
- `scenemodel/src/scenemodel/light_compilation.cpp` (2): 234-235 `weights`, `bounces`.
- One each: `ATrousDenoiser.cpp:68` `weights` (blocks), `IrradianceCache.cpp:152` `weights`,
  `SimplexNoiseGenerator.cpp:81` `skews`, `Mesh.cpp:696` `distances`, `FormLightGeometry.cpp:108` `pointAreas`,
  `PhotometricLightGeometry.cpp:31` `intensities` (lane 0), `SpotHull.cpp:209` `wallPlanes` (not needed at all: a
  `select` of the walls' normals in the plane loop before it), `BurleyProfile.cpp:63` `laneWidths`,
  `RandomWalk.cpp:89` and `RandomWalkMedium.cpp:109` `extinctions`.

### Resolution

Worked through 2026-12-07: all 113 buffers are gone, 120 of the survey's 233 declarations remain (the other four
items'). The pattern is a rule in the root `CLAUDE.md` ("Lane buffers", under "Scalar code in vectorized code:
patterns to look out for"). Every site was as the survey read it but two:

- `FormLightGeometry.cpp`'s `pointAreas` is filled by scalars for a facet emitter and by a vector for a tube: a
  `Float8` now, its lanes written through `operator[]` in the facets' branch.
- `SpotHull.cpp`'s `wallPlanes` reads `nearestPlanes[lane]`; the `select` of the normals in the plane loop is
  another computation (three selects per plane instead of a lookup per lane) and stays open.

By replacement:

- **A lane by index** (`v[lane]` of a `Float8` or `UInt8_32` declared before the loop, or of the block's own
  vector):
    - `SceneShader.cpp`: the sample loops of `sampleSphereLight`, `sampleEnvironmentLight`, `sampleBoxLight`,
      `samplePatchLight` (its direct part, its traced ways and the Whitted quadrature, which reads `ways.bounces`
      and a local `weights`) and `sampleSurfaceLight`; the `highlightTerms` lambda assigns the vectors it captures.
      The point lights' block keeps its `PointLightLanes::Incidence` (`incidences.distances[lane]`, ...,
      `incidences.pickWeights[lane]`) beside `laneValues` and `laneFresnelTerms`.
    - `PointLightLanes::pickWeights` fills a `Float8&` (its test reads the lanes of one).
    - `Raytracer.cpp`: the seeds of `traceGlossyReflection`, `traceSubsurface`, `traceSubsurfaceWalk`,
      `gatherIrradiance` and `traceDiffuseReflection` are `UInt8_32`s; the Fresnel terms, maskings, weights,
      densities and lengths `Float8`s.
    - Index-valued vectors read as table indices: `EnvironmentSampler.cpp` (`middle`, `tables`, `sampledRows`,
      `sampledColumns`, `atRows`, `atColumns`), `PhotometricProfile.cpp` (`passed`, `verticalStarts`,
      `horizontalStarts`), `SpotLightPatch::sampleOwn` and `BoxLightFaces::samplePoints` (`passed`),
      `SpotHull.cpp` (`nearestPlanes`), `SimplexNoiseGenerator::shuffle` (`skews`).
    - Members read directly: `DwivediGuide` (`lengths`, `logs`, `sigmaT`), `RandomWalk` and `RandomWalkMedium`
      (`sigmaT`), `BurleyProfile::sampleRadii` (`widths`).
    - Locals that were stored once: `LatheGeometry.cpp` (`blockEntries`, `blockExits`, `innerIn`, `innerOut`),
      `SpotLightGeometry.cpp` (`lanesU`, `lanesV`), `SpotLightPatch::representativePoint`'s `nearestU`, `nearestV`,
      `FacetEmitter.cpp` (`places`, `shares`), `BoxLightFaces.cpp` (`cornerHeights`), `selection_overlay.cpp`
      (`alongU`, `alongV`), `SceneCompiler.cpp` (`pointsU`, `pointsV`), `light_compilation.cpp` (`weights`,
      `ways.bounces`), `IrradianceCache.cpp` (`weights`), `Mesh.cpp` (`distance`).
    - Blocks: `SpotLightPatch.cpp`'s `crossingsU`, `crossingsV` and `ATrousDenoiser::Taps::weights` are arrays of
      `Float8` (`[i / Lanes][i % Lanes]`, the taps' through `Taps::weight(tap)`).
- **Lane 0 of an 8-lane call**: `x1(...)` in `highlightFrom`, `EnvironmentSampler::density(const Float4&)` (its
  direction by the broadcast constructor), `firstLane` and `openingView` (`SpotLightGeometry.cpp`),
  `SpotLightPatch::shutterDistance`, `PhotometricProfile::tiltFactor`, `PhotometricLightGeometry::factor`.
- **A scalar test per lane as a mask's bits**, each the comparison the scalar test made: `above`
  (`computeLitConeFraction`), `sampled` (the sphere light: `!(NoL > 0) || !(pdf > 0)` is the complement of
  `(NoL > 0) & (pdf > 0)`), `litLanes` (the environment), `weighted` (box, patch and surface lights:
  `irradianceWeights > 0`), `below` (`traceGlossyReflection`: `(NoL <= 0) | (cosine <= 0)`; `gatherIrradiance`,
  `traceDiffuseReflection`), `entersCone` and `leavesCone` (the lathe's `==`). `surfaceCosines`, `geometricCosines`,
  the glossy rays' `NoLs` and the lathe's `outerEntries` and `outerExits` existed for the tests alone and are gone
  without a vector. The patch light's second test (`transmissions[lane] > 0`) reads its lane, which the weight
  needs anyway.
- **A loop over a mask's bits**: `FacetEmitter::viewFrom`'s facets that the horizon cuts.

### Measurements

The application itself, built twice with MSVC (release): before is the tree without these changes (the same tree
but this item's 22 source files), after the tree with them. No micro-benchmark of single loops. Fast preview
512 x 512, one thread (`OMP_NUM_THREADS=1`) on one core, below normal priority, 7 runs per build in alternating
order, the log's `Duration` in seconds, the least of the runs with their median in parentheses:

| Scene        | before        | after         | least   | median  |
|--------------|---------------|---------------|---------|---------|
| cornell-box  | 6.600 (6.789) | 6.637 (6.828) | +0.6 %  | +0.6 %  |
| lighting     | 3.497 (3.625) | 3.456 (3.625) | -1.2 %  | 0.0 %   |
| showcase     | 7.401 (7.512) | 7.457 (7.673) | +0.8 %  | +2.1 %  |
| spots        | 2.161 (2.221) | 2.126 (2.217) | -1.6 %  | -0.2 %  |
| light-shapes | 7.854 (7.895) | 7.911 (8.008) | +0.7 %  | +1.4 %  |
| scattering   | 4.738 (5.057) | 4.713 (4.927) | -0.5 %  | -2.6 %  |

The runs of one build spread by 2 to 15 % (least to most), so no difference shows: the change is neither a gain nor
a loss in render time. The six images are byte-identical between the builds, the ray, KD-tree and record counts
the same.

Checks made when the change was written, not repeated since:

- Images: byte-identical in `cornell-box`, `lighting` and `showcase`, default and Whitted (`--glossy-samples=0
  --area-light-rays=0 --diffuse-samples=0`), and in the default renders of `spots`, `spot-optics`,
  `spot-reflectors`, `spot-projections`, `light-shapes`, `form-lights`, `neon`, `photometric`, `scattering`,
  `shading`, `forms`, `materials` and `halloween`.
- Counters: the same ray, KD-tree and record counts in all 19 renders.
- CPU load: unchanged (the first round's imbalance 1.00 to 1.01, 23 to 28 cores busy).
- Tests: unchanged but `PointLightLanes_test`'s `Float8` of weights; all pass in `release`, `high-precision` and
  `clang-release` (3770, 128, 93, 975, 178 and 40 tests).

## Tests

The tests' line coverage (clang-cl, `-fprofile-instr-generate -fcoverage-mapping`, a throwaway build; the five test
DLLs outside the library) of the lines that the commits of all five kinds changed: 20 of 484 instrumented lines ran
in no test (`Raytracer::gatherIrradiance`, the environment's and a mirrored hull's highlight, a black
environment's density in lanes, the overlay's disc outline). Each has a test now, as `LaneBlocks`,
`RandomWalkMedium::pickLane` and the 256-bit gathers by negative indices have directly: 0 of 484 missed.

## Beside the buffers

### 1. Beside them: `Float3 directions[8]`

The sample loops also store their `Float3x8` into `Float3` arrays. `Float3x8` has no lane accessor for a runtime
index (`aos<Index>` is a compile-time one): with `aos(v, lane)` in the library, those arrays go too.

`SpotLightPatch::shutterDistance` still fills a `Float3 lanes[8]` with one direction: the broadcast constructor, as
`EnvironmentSampler::density(const Float4&)` has it by now.

### 2. The spot hull's wall normals

`SpotHull.cpp` looks each lane's wall normal up by `nearestPlanes[lane]` after its plane loop. A `select` of the
walls' normals in that loop (`wallNormals = select(nearer, Float3x8(normal), wallNormals)`, starting from the first
plane's) needs neither the indices nor the `Float3 laneNormals[8]`: three selects per plane against a lookup per
lane, to be measured.

### Resolution

- `aos(const v_f32_3x8&, ASizeT lane)` (also `v_f32_3x4`, `v_f64_3x4`, `v_f64_3x8`) reads one lane's vector by an
  index at run time, with a test each. The `Float3` arrays of `Raytracer.cpp`, `SceneShader.cpp`,
  `EnvironmentSampler.cpp`, `FormLightGeometry.cpp` (its directions), `SpotHull.cpp` (the corners) and the scene
  model's `light_compilation.cpp` are the `Float3x8` itself, read `aos(directions, lane)`. `FormLightGeometry`'s
  `points` and `normals` stay arrays: one branch fills them lane by lane from a facet table.
- `SpotLightPatch::shutterDistance` broadcasts its direction (`Float3x8(convert<Float3>(direction))`).
- The wall normals are not selects: with three selects per plane the Spot Reflectors scene took 10.0 s of CPU on one
  core instead of 9.6. The loop selects the planes' indices as before, and the normals are gathered by them once
  after it (three `gather`s from the walls' `Float4` array, 9.44 s against the lookup per lane's 9.53 s). The
  root `CLAUDE.md` names the case.

### Measurements

Process CPU time of a preview on one pinned thread (the wall clock spread by 50 % that day), the least of 5 to 6
alternating rounds, seconds:

| Scene             | Before | Lane accessor | Selects | Gather |
|-------------------|--------|---------------|---------|--------|
| `spot-reflectors` | 9.62   | 9.53          | 10.02   | 9.44   |

The other scenes within the rounds' spread. Byte-identical previews and equal counters in ten scenes (the three
check renders, the five spot scenes, Form Lights, Neon); all six test DLLs in `release`, `high-precision` and
`clang-release`, clang's previews equal to MSVC's.

## Commits

- `156e7cef` refactor: lane buffers read by index stay vectors
- `6187b6fd` test: the lane buffers' rewrites that no test ran
- `e43e434c` refactor: lane buffers become vector code; the albedo tables, angles and the box light's points in
  lanes
