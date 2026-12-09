# Runtime support on the render paths: casts, heap, copies, hashing

## Motivation

Checked casts in the scene's and the mesh's leaf loops and at the shaded hit cost 15 to 27 % of a render's CPU time
(`5e63cad8`, `e43e434c`: `dynamic_cast` there is an assert plus `static_cast` now; Cornell box 5.80 to 4.56 s on one
core, Lighting 3.08 to 2.23 s). A profile of all 18 catalog scenes afterwards looked for more of that kind: code that
reads as the safe or tidy choice and pays for it per ray or hit. It found no second case of that size, but several
small ones, most of them on paths only some scenes take.

## The profile (2026-12-08)

Full renders (`--full-render`) of a release build with debug information, call stacks of all threads sampled about
every millisecond (a sampler of our own over `dbghelp`: `SuspendThread`, `StackWalkEx`, inline frames; waiting
threads left out). One run per scene. Procedural, Form Lights, Neon, Halloween and the Cornell box have 6000 to 11000
samples, Spots and Spot Optics about 260 (2 to 4 samples per percentage below: indicative only).

Shares of a scene's busy samples:

- `SceneShader::environment()`, a `dynamic_cast` of the background shader at every hit (called by `sampleLighting`,
  the glossy and the diffuse rays): Materials 2.0 %, Scattering 1.7 %, the spot scenes 1.2 to 1.6 %, Cornell box
  0.9 %, Forms 0.7 %, Procedural and Showcase 0.6 %, the others 0.5 % and less.
- `SpotLightPatch::addImages`, two `std::vector<Window>` per hit and light and copies of `LightPolygon`: Spot
  Reflectors 4.6 % (`memcpy` 2.0, heap 2.2, `memset` 0.4: `LightPolygon`'s constructor).
- The copy of `PointLightLanes::Incidence` (about 290 bytes) per block of 8 lights (`SceneShader.cpp`,
  `incidences = lightLanes.incidence(...)`): Procedural 2.4 %.
- `transmissiveShader` (`SceneShader.cpp`), a cast and a sample of the transmittance per occluded shadow ray:
  Procedural 1.9 % (the cast alone 0.4 %), Cornell box and Halloween 0.4 %, Showcase 0.35 %.
- The hit's own light (`ownLight` in `sampleLighting`), a cast, then a linear search over the lights: Spot
  Projections 1.8 %, Spot Optics 1.2 %, Spots 0.8 %.
- The `unordered_map` lookup per query of the irradiance cache (`IrradianceCache::interpolate`): Cornell box 1.0 %,
  Procedural 0.7 %, Forms 0.6 %, the others 0.3 to 0.5 %.

Not in the samples: `mediumMaterialOf`, `scatteringGroupOf`, the cast to `SceneObject` for the pass index,
`FacetEmitter`'s vector of facets, locks, and the heap on any render path but `addImages`. The Meshes scene spends
its start in `Mesh::loadFromOffFile` (`iostream`) and the trees' build: start-up, not rendering.

## Scope

### 1. The environment's pointer

`SceneShader::environment()` returns a member that is set where the background shader is (the cast once per
background, not per hit). The cheapest of the lot, and on nearly every scene's path.

### 2. `addImages`' buffers

No heap per hit and light: the windows in buffers that outlive the call (fixed arrays by `Walls`, or buffers the
caller keeps per thread), and no zero-filled `LightPolygon` where every lane in use is written anyway.

### 3. The others, by their share

- The incidence block written in place (an out parameter, or the lanes computed where they are read) instead of
  returned and copied.
- The hit's own light as an index the object's shader keeps, set when the scene is built, in place of the cast and
  the search.
- `transmissiveShader`: whether an object transmits at all as a flag per object, so that opaque occluders skip the
  cast and the sample.
- The irradiance cache's cells: an open-addressing table or a sorted array of keys in place of `unordered_map`.

## Acceptance criteria

- Each change measured against the state before (CPU time on one pinned core, the least and the median of
  alternating rounds, in the scenes of its row above and the three check scenes); one that gains nothing doesn't go
  in.
- Images byte-identical and counters equal in the catalog's scenes: none of this changes what is computed.
- The tests pass in `release`, `high-precision`, `clang-release` and `debug`.

## Resolution (2026-12-09)

All six are in: each gained in the scenes of its row, none lost in the check scenes. After each change the 18 catalog
scenes rendered byte-identical images with the same counters as before the first.

### The measurement

- Paired runs: the build before a change and the build after it render the same scene at the same time, each on one
  thread (`OMP_NUM_THREADS=1`) pinned to a P-core of its own (swapped every round), below normal priority, 10 rounds a
  scene (Procedural 6, about 50 s a run). Per round the ratio of the two CPU times (the `Pass trace` line's, in steps
  of 15.6 ms). The machine carried other load, which both runs of a pair share: two runs of the same build gave
  geometric means of 1.007 over 8 rounds, single rounds 0.95 to 1.10. Changes below 1 % are told by their profile.
- The tables give the median CPU time of the build before (A) and after (B), the geometric mean, the median and the
  range of the ratios B / A, and for changes 5 and 6 the least times (the earlier rounds didn't record them).
- Shares: the sampler of the profile above, full renders of a release build with `/Z7` and `/DEBUG`, one run a scene
  for Procedural (about 10000 busy samples), 2 to 4 for the others.

### 1. The environment's pointer

`SceneShader::backgroundEnvironment`, cast in `setBackgroundShader`; `environment()` returns it.

| Scene       | A       | B       | Geomean | Median | Range        |
|-------------|---------|---------|---------|--------|--------------|
| Materials   | 1.766 s | 1.750 s | 0.993   | 1.000  | 0.914..1.044 |
| Scattering  | 2.891 s | 2.844 s | 0.989   | 0.978  | 0.947..1.054 |
| Spots       | 1.078 s | 1.094 s | 0.994   | 1.000  | 0.909..1.045 |
| Cornell box | 3.828 s | 3.812 s | 0.984   | 0.972  | 0.961..1.029 |
| Lighting    | 1.438 s | 1.438 s | 0.990   | 1.000  | 0.932..1.045 |
| Showcase    | 4.906 s | 4.859 s | 0.989   | 0.985  | 0.952..1.028 |

### 2. `addImages`' buffers

- The windows of a mirrored hull's bounces in two arrays on the stack, swapped per bounce: `Walls * (Walls - 1)`
  windows each, as many as the second bounce has (the last bounce keeps none; a `static_assert` that there are at most
  3), in place of two `std::vector<Window>` per call.
- `LightPolygon(Uninitialized)`: a polygon whose lanes stay as they are, for the windows, the clipped parts and the
  child patches (their triangles' starts and areas too); `copyCorners` copies the blocks the corners take, not the
  whole polygon.
- A patch reserves its images with its first one, not before every `addImages` (the patches without images
  allocated 8 for none).

Spot Reflectors' profile: the heap under the patches 2.44 % of the render before, 0.23 % after, `memcpy` 2.03 and
0.17 %, `memset` 0.56 and 0 %, `addImages` with all it calls 28.3 and 25.3 %.

| Scene                     | A       | B       | Geomean | Median | Range        |
|---------------------------|---------|---------|---------|--------|--------------|
| Spot Reflectors (buffers) | 9.109 s | 8.906 s | 0.967   | 0.965  | 0.936..0.998 |
| Spot Reflectors (reserve) | 8.953 s | 8.812 s | 0.990   | 0.995  | 0.965..1.010 |
| Cornell box               | 3.859 s | 3.875 s | 0.998   | 0.996  | 0.957..1.047 |
| Lighting                  | 1.422 s | 1.406 s | 1.007   | 0.979  | 0.947..1.092 |
| Showcase                  | 4.734 s | 4.719 s | 0.999   | 0.994  | 0.964..1.033 |

### 3. The incidence in place

`PointLightLanes::incidence` writes into the caller's `Incidence` (an out parameter): `sampleLighting`'s block and
`pickWeights`' own. Procedural's profile: `memcpy` under `sampleLighting` 2.21 % before, none after.

| Scene       | A        | B        | Geomean | Median | Range        |
|-------------|----------|----------|---------|--------|--------------|
| Procedural  | 51.016 s | 49.469 s | 0.967   | 0.952  | 0.943..1.006 |
| Cornell box | 3.719 s  | 3.828 s  | 1.017   | 1.000  | 0.987..1.051 |
| Lighting    | 1.391 s  | 1.391 s  | 0.993   | 0.977  | 0.946..1.045 |
| Showcase    | 4.719 s  | 4.703 s  | 1.000   | 1.000  | 0.977..1.020 |

### 4. The hit's own light

Not an index that the object's shader keeps: that would have to follow every edit of the lights (added, deleted,
reordered by the scene compiler). The hit's object is its `ObjectShader` (an assert and a `static_cast`, as in
`5e63cad8`), whose `getEmittedLight()` the spots in a block's lanes (the bits of `spotLanes`) and the lights one by one
are compared with by pointer. Profile: the cast under `sampleLighting` 1.04 % of Spot Projections and 1.57 % of Spot
Optics before, none after.

| Scene            | A       | B       | Geomean | Median | Range        |
|------------------|---------|---------|---------|--------|--------------|
| Spot Projections | 1.750 s | 1.703 s | 0.985   | 0.973  | 0.955..1.036 |
| Spot Optics      | 0.938 s | 0.906 s | 0.984   | 0.966  | 0.916..1.049 |
| Spots            | 1.047 s | 1.000 s | 0.966   | 0.970  | 0.897..1.045 |
| Cornell box      | 3.797 s | 3.766 s | 0.997   | 0.996  | 0.967..1.024 |
| Lighting         | 1.406 s | 1.422 s | 1.006   | 0.989  | 0.967..1.063 |
| Showcase         | 4.812 s | 4.719 s | 0.999   | 0.993  | 0.964..1.036 |

### 5. Opaque occluders

`ObjectShader::mayTransmit()`: whether any material of the object (its own and its operands') has a transmittance
other than a constant without absorption lengths (a `ConstShader` with x, y and z at 0: a cast once, where the
channel is set), kept by `setTransmittanceShader`, `setMaterial` and `setOperandMaterials`. `transmissiveShader`
asserts the occluder's shader, casts it statically and asks the flag before it samples the transmittance.
Procedural's profile: `transmissiveShader` 2.04 % before (the cast 1.10, the sample 0.87), 0.05 % after.

| Scene       | A        | B        | Geomean | Median | Range        | Least A  | Least B  |
|-------------|----------|----------|---------|--------|--------------|----------|----------|
| Procedural  | 48.203 s | 46.531 s | 0.976   | 0.980  | 0.955..0.989 | 46.562 s | 45.875 s |
| Halloween   | 47.734 s | 47.531 s | 0.995   | 0.992  | 0.976..1.006 | 46.469 s | 46.219 s |
| Cornell box | 3.594 s  | 3.562 s  | 0.991   | 0.987  | 0.962..1.018 | 3.500 s  | 3.531 s  |
| Lighting    | 1.344 s  | 1.328 s  | 1.001   | 0.988  | 0.943..1.060 | 1.297 s  | 1.297 s  |
| Showcase    | 4.562 s  | 4.531 s  | 0.991   | 0.993  | 0.965..1.024 | 4.484 s  | 4.328 s  |

### 6. The irradiance cache's cells

Each level keeps its cells by their keys in an open-addressing table besides the map (`Level::slots`, `index`,
`find`): a power of two of slots, at least 8 and twice the cells, Fibonacci hashing, linear probing; a slot holds the
key and the cell's lanes and count. The map stays where records are placed (and merged into later); the tables are
built anew after each `addLevel`, for all levels of the set. Procedural's profile: `IrradianceCache::interpolate`
1.12 % before, 0.69 % after, its lookup 0.63 and 0.33 %; the Cornell box's lookup (3 runs) 0.67 and 0.42 %.

The first version built a level's table before the level went into the set's vector. MSVC's `unordered_map` moves
with `noexcept(false)`, so that vector grows by copying its levels, and the copies' tables pointed into the freed
lanes of the originals: 17 of the 18 catalog scenes crashed. The tables are built last now, and a comment says why.

| Scene       | A        | B        | Geomean | Median | Range        | Least A  | Least B  |
|-------------|----------|----------|---------|--------|--------------|----------|----------|
| Procedural  | 46.141 s | 45.281 s | 0.987   | 0.982  | 0.972..1.001 | 45.609 s | 44.406 s |
| Cornell box | 3.656 s  | 3.625 s  | 0.997   | 0.992  | 0.971..1.022 | 3.547 s  | 3.594 s  |
| Forms       | 3.922 s  | 3.906 s  | 0.995   | 1.000  | 0.919..1.032 | 3.750 s  | 3.766 s  |
| Lighting    | 1.375 s  | 1.391 s  | 0.997   | 0.989  | 0.939..1.069 | 1.328 s  | 1.312 s  |
| Showcase    | 4.609 s  | 4.578 s  | 1.000   | 0.994  | 0.980..1.058 | 4.406 s  | 4.438 s  |

### All six together

The baseline (`4ddfa1da`) against the final state, the same images and counters in all 18 scenes; 10 rounds a scene,
Procedural and Halloween 6.

| Scene            | A        | B        | Geomean | Median | Range        | Least A  | Least B  |
|------------------|----------|----------|---------|--------|--------------|----------|----------|
| Cornell box      | 3.750 s  | 3.641 s  | 0.974   | 0.970  | 0.943..1.017 | 3.625 s  | 3.500 s  |
| Lighting         | 1.375 s  | 1.359 s  | 0.989   | 0.988  | 0.943..1.024 | 1.312 s  | 1.312 s  |
| Showcase         | 4.797 s  | 4.703 s  | 0.985   | 0.984  | 0.942..1.020 | 4.578 s  | 4.562 s  |
| Materials        | 1.688 s  | 1.594 s  | 0.955   | 0.946  | 0.919..1.000 | 1.594 s  | 1.562 s  |
| Scattering       | 2.781 s  | 2.719 s  | 0.979   | 0.983  | 0.944..1.000 | 2.719 s  | 2.625 s  |
| Forms            | 3.875 s  | 3.812 s  | 0.980   | 0.978  | 0.933..1.008 | 3.812 s  | 3.688 s  |
| Spots            | 1.047 s  | 1.000 s  | 0.966   | 0.954  | 0.928..1.030 | 0.984 s  | 0.984 s  |
| Spot Optics      | 0.969 s  | 0.922 s  | 0.956   | 0.950  | 0.920..1.000 | 0.906 s  | 0.859 s  |
| Spot Projections | 1.688 s  | 1.641 s  | 0.974   | 0.972  | 0.925..1.019 | 1.625 s  | 1.609 s  |
| Spot Reflectors  | 8.938 s  | 8.594 s  | 0.960   | 0.962  | 0.940..0.984 | 8.625 s  | 8.328 s  |
| Procedural       | 48.641 s | 46.062 s | 0.936   | 0.933  | 0.913..0.952 | 48.406 s | 45.375 s |
| Halloween        | 48.703 s | 48.469 s | 0.989   | 0.984  | 0.970..1.010 | 47.453 s | 46.469 s |

Procedural's profile, before and after: the copies of the incidence 2.21 % and none, `transmissiveShader` 2.05 and
0.06 %, the checked casts 1.66 % and none, `environment()` 0.68 % and none, `IrradianceCache::interpolate` 1.14 and
0.69 %.

### Tests

- `ObjectShaderTest`: an object without a transmittance doesn't transmit, a constant does with absorption lengths
  only, any other shader may, an operand's material may.
- `IrradianceCacheTest::eachOfManyCellsFindsItsRecords`: 64 records in as many cells, more than a level's least
  table holds; each query finds its record's cell, the points between them none.
- `PointLightLanesTest` takes the incidence through the out parameter.

The measuring tools aren't in the repository: the sampler, the paired runs and their scripts were scratch files.

## Commits

- `70fc9f5b` perf: the scene shader keeps its background as an environment instead of a checked cast per hit
- `3279292b` perf: a mirrored spot hull's windows in stack buffers, its polygons without zero-filled lanes
- `62925951` perf: the point lights' incidence written into the caller's block instead of returned and copied
- `784c03d2` perf: a hit's own spot light by its shader's light pointer, without a checked cast and a search
- `1743aa39` perf: opaque occluders block shadow rays without a checked cast and a transmittance sample
- `81064a5c` perf: the irradiance cache's queries find their cells in an open-addressing table
