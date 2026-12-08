# Runtime support on the render paths: casts, heap, copies, hashing

## Motivation

Checked casts in the scene's and the mesh's leaf loops and at the shaded hit cost 15 to 27 % of a render's CPU time
(`5e63cad8`, `e43e434c`: `dynamic_cast` there is an assert plus `static_cast` now; Cornell box 5.80 to 4.56 s on one core,
Lighting 3.08 to 2.23 s). A profile of all 18 catalog scenes afterwards looked for more of that kind: code that reads
as the safe or tidy choice and pays for it per ray or hit. It found no second case of that size, but several small
ones, most of them on paths only some scenes take.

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
