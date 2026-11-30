# Scalar code in vectorized hot paths

## Motivation

Much of the per-ray and per-sample code works on `Float4` but drops to scalars on the way: it extracts components
(`x()`, `y()`, `dot3`, `length3`) only to build a vector from them again, chooses vectors by scalar ternaries, and
calls scalar `sqrt`, `cos`, `sin` or `atan2` where the library has vector versions. `brdf::sampleGGXNormal` was such a
case and is rewritten (2026-11-24): the tangent frames as `MFloat4x4` rows (`frame * v` takes a vector into the frame,
`v * frame` back out), `select` instead of the branches, blends and swizzles (`xy_zw`, `yxwz`, `blend<...>`) instead of
scalar construction, the redundant last `normalize3` dropped (the frame is orthonormal). Results within 2e-6 of the
scalar version, images byte-identical where the sampler isn't used (Whitted) and otherwise apart by rounding.

The measurement is the lesson for the rest (temporary micro-benchmark in the test DLL, release, 2^22 calls per round,
the best of 7 rounds over 4 passes in alternating order): the scalar version takes 29.7 to 30.4 ns per call, the vector
version 26.4 to 27.0 ns as a local copy in the benchmark and 27.7 to 28.2 ns called from the library. The gain comes
mostly from the dropped normalization: a first measurement of the vector rewrite alone (the mean of the rounds, one
order) found 34.3 ns against the scalar 33.3 ns. The function is one dependent chain of square roots, divisions and
`sincos`, and the scalar operations already ran in SIMD registers: rewriting a chain gains little, removing
long-latency operations does, and real throughput needs independent work in lanes (several samples at once, as
`deriveSeeds` hashes 8 seeds at once). Later fused multiply-adds (`negativeMultiplyAdd`) and a folded constant
(`Two * Pi`) changed nothing measurable. The style goal stays: no scalar fallbacks where vector operations exist.

The samples of a hit in lanes (glossy, diffuse and shadow rays), the tangent frame, the denoiser's taps and the
smaller revisits are done: `DONE/simd-scalar-hot-paths.md`, with the types to build on (`Float3x8`,
`VisibleNormalSampler`, `tangentFrame`, the `Float8` overloads of the BRDF terms) and the measurements: 5 to 7
times faster per sample, the denoising pass a third faster, the render times unchanged (the rays' traversal
dominates them).

## Scope

### 1. Survey

Surveyed 2026-11-30 (`raytracing`, `primitives`, `raytracerui`'s per-pixel code) for components extracted and put
back into a vector, scalar conditions choosing vectors, scalar transcendentals and square roots, and loops over
independent items that could fill lanes. The findings by how often they run, with the gain to expect; they are a
reading of the code, not measured: check each before acting on it. The library has no vector `acos`, `asin`, `atan`
or `atan2`, so `Sphere`'s `mapSpherical`, the angular environment projections and `sphereIrradiance`'s angles stay
scalar without new library functions. Clean: `Facet` (Havel), the facet block test, the boxes' ray tests,
`SplittingPlane`.

Per sample:

- `SpecularFresnel::directionalAlbedo` (opaque) looks up `tables.schlick` twice with the same arguments (once
  through `multipleScattering`); per shadow sample through `diffuseShare`. A shorter chain.
- `SpecularAlbedo`'s lookups (`schlick`, `dielectric`): scalar grid positions per axis and call; roughness and index
  are fixed per hit, the 8 cosines of a block are in a `Float8` already. Lanes with gathers.
- `SpecularFresnel::reflectance` / `fresnelReflectance`: one cosine broadcast to every lane; a `Float8` overload for
  the 8 cosines the loops have (`halfVectorCosines`, `microfacetCosines`). Lanes for the angular part (the spectral
  part is 8 wavelengths wide already).
- `spectral::limitPeak`: a scalar compare and branch per glossy and diffuse ray; a `select`.
- `SceneShader::lightPointDensity` rebuilds a `SphereLightCap` or a whole `BoxLightFaces` and `pointLightIncidence`
  per glossy ray that finds an emitter, and `weighedEmitterHighlight` recomputes the caller's `viewMasking` and
  `compensation`: hoist per hit and light.

Per shadow ray:

- `interfaceTransmission` / `transmitShadowRay`: take `x()` of a broadcast cosine and broadcast it again. Style.

Per ray or hit:

- `WideKDTreeTraverser::findNearestIntersection`: a scalar insertion sort of the hit lanes per wide node (1 to 3
  lanes hit as a rule). Fewer branches; measure with the mesh benchmarks.
- `Mesh::nearestHitInBlocks` with `texCoordsAndDistance` (`FacetBlockTest.cpp`): a division and five lane
  extractions per hit lane; the distances of a block in one `Float8` division, u and v for the nearest lane only.
- `primitives::outOfReach(const RayCast&, Float)`: a scalar test through broadcasts and a movemask, out of line, at
  every intersection test.
- `BoundingSphere::nearestIntersection`: scalar compares extracted one at a time.
- `spectral::rgbToSpectrum` (Smits): a branch tree on the extracted r, g, b, five times per hit; min, mid and max by
  vector `min` and `max`, the bases by `select`.
- `PerlinNoiseGenerator::noise3`, `SimplexNoiseGenerator::noise3`, `NoiseGeneratorMap::sample`: a `Float4` rebuilt
  per corner, scalar mixes, one virtual call per octave; the 8 corners (Perlin) or the octaves in lanes.
- `Box::faceCoordinates`, `BoxFacesShader::sample`, the environment projections' non-angular parts
  (`environment_coordinates.cpp`), `spectral::shiftWavelengths` (lanes stored and rebuilt: a permute),
  `spectrumToXYZ` (three horizontal sums and scalar products): selects, swizzles and blends. Style, shorter chains.
- `Raytracer.cpp`: `traceGlossyReflection`'s and `traceRoughTransmission`'s side by a scalar ternary
  (`traceDiffuseReflection` has the `select`); a scalar `log` of the timing per sub-sample of which the last one is
  kept; `traceTransmission`'s `exp(-min / spectralMax(...))`, in effect a step function (check the intent).

Per hit and light:

- `SceneShader::sampleLighting`'s light loops: one light at a time, twice when picking; 8 lights' directions,
  distances and cosines in lanes from positions kept component-wise (the many-light scenes: Procedural's 343).
- `pointLightIncidence` (a square root that is a `min`, a broadcast distance taken as a scalar; called up to four
  times per hit and light), the directional lights' `std::sin` and `std::cos` of the angular radius per hit
  (constants of the light), `SphereLightCap`'s constructor (`rlength3v` once), `BoxLightFaces`' constructor (the
  three heights as one matrix product, the axes constant per light), `computeLitSphereFraction` (two `asin`, `cos`,
  `sin`: on Whitted's path), the box lights' highlight without samples (`representativePoint`, `nearestOnFace`: the
  3 faces in lanes; on Whitted's path).

Per pixel and frame:

- `Bitmap(const Image&)` (three scalar conversions per pixel through a virtual `operator[]`) and the display's
  `color::agx` per pixel (two pixels per `Float8`; its sigmoid in Horner form).
- `Raytracer::denoise`'s depth (`w / x` of a broadcast), `refinePixel`'s shift, `AdaptiveRounds::roundsOf` (3 x 3
  neighbours with a branch each). Style.
- `IrradianceCache::clampByNeighbours`: O(n^2) over the records, a minimum that fits 8 neighbours per step.

### 2. Definitive revisits

Left of the revisits found while rewriting `sampleGGXNormal`:

1. **`BoxLightFaces`**: per hit and box light, `clipAtHorizon` (a `dot3` per corner) and
   `polygonProjectedSolidAngle` (`normalize3`, `cross3`, `length3` and a scalar `atan2` per edge); the 4 edges of a
   face fit 4 lanes per component. `SceneShader::lightPointDensity`'s face matching (`dot3` per face) likewise.
    - The corners' heights could be one matrix product (`MFloat4x4(corners) * normal`), the up to 15 edges of the
      three faces two blocks of `Float3x8`.
    - The form factor is on Whitted's path (`sampleBoxLight` without samples), and the library has only a scalar
      `atan2`: a vector one (both tiers, `sources/vectorization/CLAUDE.md`) rounds differently, so Whitted's
      byte-identity has to be given up for it (compare within rounding instead), or the edges' angles stay scalar.
    - `BoxLightFaces::samplePoints` walks to each lane's triangle one by one (`triangleAt`): prefix sums of the
      triangles' areas and compares in lanes would replace the walk.
2. **Scalar BRDF chains**: `weighedEmitterHighlight` (per glossy ray that finds an emitter) and the point light
   highlight in `SceneShader::sampleLighting` (per hit and light) feed scalar BRDF terms from `dot3` chains. The
   `Float8` overloads of the terms exist now; lanes need several emitters or lights per hit (the lights of a hit 8 at
   a time, their shadow rays one by one).
3. **`SubSampleSpread::displayValue`**: a scalar `pow` per sub-sample. The library's `pow(Float4)` calls the scalar
   one per component: a real one (`exp(exponent * log(v))` on the third-party `exp` and `log`, both tiers, with the
   edge cases 0 and negative bases) would also serve `pow3` and the view transforms.
4. **`IrradianceCache::interpolate`** (`DONE/rendering-distribution-noise.md`, section 8): the error estimate per
   record (`dot3`, two square roots, a division), 8 records of a cell in lanes (their positions, normals and radii
   component-wise per cell, or gathered into `Float3x8`). The default renders change within rounding.
5. **`Raytracer::traceRoughTransmission`**: its microfacet normals come in lanes, the refraction (`refractEta`), its
   cosines and the masking still per ray; `Float3x8` versions of the refraction and the checks would take them along.

### 3. Constraints

- Only the vectorization library's operations, which carry their SSE 4.2, AVX and AVX2 versions; new operations go into
  the library at both tiers (`sources/vectorization/CLAUDE.md`).
- `--glossy-samples=0 --sphere-light-samples=0 --diffuse-samples=0` (Whitted) stays byte-identical where the
  rewritten code is on its path; compare the renders of all test scenes, Whitted and default (Cornell box ray counters
  too). Without `--diffuse-samples=0`, the diffuse rays and the denoiser are on the path.
- Measure each rewrite: a temporary micro-benchmark in the test DLL (removed afterwards) and the render times. A
  rewrite that gains nothing can still stay for the style; note it.
- Benchmark the variants as local copies in one translation unit (a library call adds about 1 ns), take the best of
  several rounds, alternate their order and repeat the run: the variant measured first came out up to 1.5 ns faster,
  more than the differences between the variants. Use every result in a checksum, or the compiler drops the work.
- Conventions: explicit broadcasts (`xxxx`), constant functions (`Zero<Float4>()`), frames as `MFloat4x4` rows.

## Key files

- `sources/raytracing/src/raytracing/shading/brdf/VisibleNormalSampler.cpp`,
  `sources/vectorization/src/vectorization/v_f32_3x8/` (the done examples)
- `sources/raytracing/src/raytracing/shading/BoxLightFaces.cpp`, `SceneShader.cpp` (`sampleLighting`,
  `lightPointDensity`)
- `sources/raytracing/src/raytracing/Raytracer.cpp` (`weighedEmitterHighlight`, `traceRoughTransmission`)
- `sources/raytracing/src/raytracing/IrradianceCache.cpp`, `SubSampleSpread.cpp`
- `sources/primitives/src/primitives/`
