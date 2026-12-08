# Scalar code in vectorized hot paths

The whole item, moved in three parts. What it left open, scalar code that is a matter of style and the findings that
measured as not worth lanes, is `.backlog/DONE/simd-scalar-style-cleanups.md`, with the item's constraints.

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

## Definitive revisits

Found while rewriting `sampleGGXNormal`:

1. **Glossy samples in lanes**: `Raytracer::traceGlossyReflection` takes its VNDF samples one after another, each
   through `sampleGGXNormal`, the masking (`smithG1`), the microfacet's Fresnel and the direction checks; 8 at a time
   in `Float8` lanes would be the throughput gain (the rays themselves stay one by one).
   `traceRoughTransmission` and `traceDiffuseReflection` (the diffuse rays) the same.
2. **Shadow rays' highlights in lanes**: `SceneShader::sampleSphereLight` and `sampleBoxLight` evaluate per shadow ray
   the direction, half vector, cosines, `evaluateGGX_DG`, `glossyRayPdf` and `powerHeuristic` as scalars. The points
   (`SphereLightCap::samplePoint`, `BoxLightFaces::samplePoint`) and the BRDF terms could go 8 at a time, the shadow
   rays one by one.
3. **`SphereLightCap::samplePoint`**: scalar radius, angle, `cos` and `sin`, then `u * (r cos) + v * (r sin)`; a vector
   `sincos` and a frame product as in `sampleGGXNormal`. `computeLitSphereFraction` (the Whitted path) calls it with
   xi = 0: changed rounding there breaks Whitted's byte-identity, so give the cap's center (center - w * radius) its
   own path. `solidAnglePdf` is a `dot3` chain with a scalar result, low priority.
4. **`sampleGGXNormal`'s tangent frame** (Duff et al. 2017, "Building an Orthonormal Basis, Revisited"): branch-free,
   one division instead of `normalize3(cross3(...))`, a shorter chain. It turns the frame about the normal, so default
   renders get other sample patterns (the same distribution): compare the noise, not the bytes.
6. **Scalar BRDF chains**: `glossyRayPdf`, `weighedEmitterHighlight` and the point light highlight in
   `SceneShader::sampleLighting` feed scalar BRDF terms from `dot3` chains; with 1. and 2. they move into lanes.
   (Done: `glossyRayPdf`. The other two stay open.)
7. **`SubSampleSpread::displayValue`**: the luminance as three scalar products (one `dotv` with a constant) and a scalar
   `pow` per sub-sample (the library has no vector `pow` yet). (Done: the luminance. The `pow` stays open.)
8. **`RaytracerPackets::setupRayOfSampleInPixel`**: an integer division and modulo per sub-sample for its grid offset,
   which could be computed once per sub-sample index and frame.
9. **`ATrousDenoiser`'s taps and `IrradianceCache::interpolate`** (`DONE/rendering-distribution-noise.md`, section
   8): per pixel and pass, 25 taps each with a scalar weight (`dot3`, `max3`, divisions and the normals' power) and an
   `exp` of a broadcast `Float4`; 4 taps' exponents in one `Float4` would take one `exp` per 4 taps. The cache's
   error estimates per record likewise, 4 records in lanes. The denoiser takes about 0.1 s of a 512 x 512 preview.
   (Done: the denoiser. The cache's records stay open.)

### Resolution

Implemented 2026-11-30. The samples of a hit are computed 8 at a time, their rays traced one by one:

- **`Float3x8`** (the vectorization library's `v_f32_3x8`; first written as `raytracer::Vectors8`, then moved and
  generalized next to `v_f32_4x4`): 8 vectors component-wise (`Float8` soaX, soaY, soaZ) with the operations the
  samples need (sums, scales, `dot`, `normalize`, `multiplyAdd`, `v * frame`); it converts to and from 8 `Float3`s
  by a `transpose`, without scalar construction. `Float3` is the new three-component `v_f32_3`.
- **`sequencePoints2D`** (`sampling.h`): 8 consecutive points of the R2 sequence in lanes.
- **`brdf::VisibleNormalSampler`**: what `sampleGGXNormal` computes from N, V and alpha alone (the tangent frame, the
  stretched view direction, the frame around it) once per hit; `sample` for one xi (the former code) or 8 in lanes.
  `sampleGGXNormal` calls it.
- **`Float8` overloads** of `ggxD`, `ggxG_smith`, `ggxV_smith`, `evaluateGGX_DG`, `smithG1`, `pdfGGX`,
  `sampleLambert`, `powerHeuristic`, `SphereLightCap::samplePoints` and `solidAnglePdf`,
  `BoxLightFaces::samplePoints` (the triangle walk stays scalar per lane, `triangleAt`; the square roots, weights and
  everything after the points in lanes).
- **The loops**: `traceGlossyReflection` (normals, mirrored directions, the three cosines, the masking G2 / G1),
  `traceDiffuseReflection` (directions, the geometric cosine), `traceRoughTransmission` (the normals; the refraction
  and its masking stay per ray), `sampleSphereLight` and `sampleBoxLight` (points, directions, distances, cosines,
  densities, half vectors, `evaluateGGX_DG`, the glossy rays' density and the power heuristic), and
  `computeLitConeFraction` (the directional lights' cone, found on the way). Per ray remain the trace, the spectral
  Fresnel term (8 wavelengths in lanes already) and the table lookups (`diffuseShare`).
- **`SphereLightCap::samplePoint`** with `sincos`, blends and a frame product; `centerPoint()` for the Whitted path.
- **`tangentFrame`** (`shading/tangent_frame.h`, Duff et al. 2017, with `select` for the sign): one division, no
  normalization; used by `VisibleNormalSampler`, `sampleLambert`, `SphereLightCap` and the directional lights' cone.
- **`ATrousDenoiser`**: a pixel's taps are gathered (`Taps`, `addTap`: the cosine, depth, albedo and luminance
  differences and the kernel weight per tap), then `Taps::computeWeights` takes the normals' power, the divisions
  and the `exp` 8 taps at a time: 4 `exp` calls per pixel and pass instead of 25 (7 instead of 49 for the variance).
- **`SubSampleSpread::displayValue`**: the luminance as one `dot3` with the weights.
- **`PixelRays`** (the former `RaytracerPackets`): `sampleCoordinates`, each sub-sample's grid offset once per frame.

### Measurements

Micro-benchmark (temporary, in the test DLL, release; 2^19 blocks of 8 samples per round, the best of 7 rounds, 4
passes in alternating order; every result in a checksum, equal between the variants), per sample:

| Samples of a hit (ns per sample)                    | one by one   | frames per hit | 8 in lanes |
|-----------------------------------------------------|--------------|----------------|------------|
| glossy: normal, mirrored direction, cosines, masking | 47.4 to 49.0 | 31.7 to 33.1   | 7.3 to 7.4 |
| diffuse: direction, cosine                          | 18.5 to 19.5 |                | 3.3 to 3.5 |
| sphere light: point, density, BRDF terms, heuristic | 36.6 to 37.3 |                | 5.7 to 6.8 |

"Frames per hit" has the samples one by one, but what depends on the hit alone computed once (`VisibleNormalSampler`).
The variants call the library (no local copies: a call's 1 ns doesn't matter against these differences).

Renders (fast preview 512 x 512, 32 threads, below normal priority, 7 alternating runs per build; base is `2e95416`):

| Scene (seconds) | Duration, base  | final           | Denoising, base | final | Trace CPU, base | final |
|-----------------|-----------------|-----------------|-----------------|-------|-----------------|-------|
| cornell-box     | 0.988 (1.040)   | 0.997 (1.140)   | 0.079           | 0.049 | 23.53           | 23.55 |
| lighting        | 0.417 (0.455)   | 0.405 (0.420)   | 0.081           | 0.050 | 9.33            | 8.97  |
| showcase        | 0.995 (1.043)   | 0.956 (1.079)   | 0.091           | 0.059 | 22.94           | 21.89 |

The minimum of the runs, the durations with their median in parentheses.

- The denoising pass takes 35 to 38 % less. The render times stay within their noise: the samples' arithmetic was
  5 to 7 times slower than now, but a small share of a render, which the rays' traversal dominates
  (`rendering-performance.md`, section 1, asks for the profile).
- Counters (cornell-box, base to final): 9146 to 9145 records, secondary rays 4386324 to 4385495, shadow rays
  12159040 to 12157360, KD-tree nodes visited 26040222 to 26026680; the other scenes within 0.5 % as well. The
  samples' rounding moves single rays across a cutoff or an edge.
- Images: Whitted (`--glossy-samples=0 --sphere-light-samples=0 --diffuse-samples=0`) byte-identical in all three
  scenes at every step. With the diffuse rays left on (the item's two options), the denoiser and the diffuse rays
  are on the path and the images are apart by rounding (at most 1/255 in under 0.01 % of the channels for the
  denoiser's taps alone). The lanes with the old frame against base, default renders without denoising: RMS
  difference 0.07 (cornell-box), 0.03 (lighting) and 0.92 (showcase: single pixels of the dragon's glossy
  reflections, whose rays hit other facets) of 255.
- Noise of the new tangent frame (default renders, `--denoise=0`, `--seed=0` against `--seed=1`: the RMS difference
  / sqrt(2), of 255): cornell-box 4.071 (base), 4.071 (lanes, old frame), 4.060 (final); lighting 0.935, 0.935, 0.930;
  showcase 5.083, 5.079, 5.085. Other sample patterns, the same noise.
- CPU load: unchanged (the first round's imbalance 1.00 to 1.01 and 22 to 26 cores busy, before and after).
- Tests: the lanes against the single samples (`v_f32_3x8`'s tests in the vectorization tests,
  `VisibleNormalSampler_test`, `tangent_frame_test`
  and methods in `ggx_test`, `sample_lambert_test`, `sampling_test`, `power_heuristic_test`, `SphereLightCap_test`,
  `BoxLightFaces_test`).

Lessons, beyond the item's: hoisting what depends on the hit alone out of the samples' loop gave a third of the
glossy samples' time before any lane (the frames were rebuilt per sample); and "Whitted" for the byte comparison
must turn the diffuse rays off too, or the denoiser and `sampleLambert` are on its path.

## Definitive revisits, second part

Left of the revisits after the first part:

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

### Resolution

Implemented 2026-11-30:

- **`BoxLightFaces`** (1): the constructor takes the point's heights along the box's three axes by one matrix
  product (the axes as the rows of a matrix), the box's 8 corners and their heights over the horizon in one
  `Float3x8` (a face picks its 4 by their lanes; the clipping itself stays scalar), the areas of all faces'
  triangles and the terms of all faces' edges 8 at a time. The edges' ends aren't normalized anymore: their cross
  and dot products carry the same lengths, which the new vector `atan2` doesn't mind. `samplePoints` finds each
  lane's triangle by comparing its share with where the triangles begin in the total area (kept per face set), and
  computes the points in `Float3x8`. `lightPointDensity` matches a face by one product with the face's frame.
  Whitted's byte-identity is given up for the box lights, as the item allowed (see the measurements).
- **Scalar BRDF chains** (2): `weighedEmitterHighlight` takes the ray's Fresnel reflectance, masking and density
  from its block's lanes (`traceGlossyReflection` adds the densities, `pdfGGX` for 8) instead of deriving them again
  from N, V and L. The picks among many point lights (`manyLightSamples`, at the hits of diffuse rays) take the
  lights' weights 8 at a time: `PointLightLanes` (in the `SpectralContext`, built per frame) keeps the plain point
  lights' positions component-wise with their emittance summed over the wavelengths, for both passes over the
  lights. The lights that are shaded take the same lanes (`PointLightLanes::incidence`: directions, distances,
  cosines, whether they light the hit) and their highlights' terms from them (half vectors, `evaluateGGX_DG` for 8
  lights; `addPointLight` gets them as a `PointLightHighlight`), their shadow rays one by one. Sphere lights without
  samples and directional lights keep `pointLightIncidence` and the scalar terms. This is on Whitted's path: its
  byte-identity is given up for the point lights too (decided 2026-11-30).
- **Vector `pow`** (3): `pow(v, exponent)` of `v_f32_4`, `v_f32_8` and `v_f32_3` (and `pow3`) is
  `exp(exponent * log(v))` on the third-party `exp` and `log`, built on the types' own operations (both tiers by
  that); a base of 0 gives 0, 1 or infinity by the exponent's sign, a negative base NaN (also for integer exponents,
  unlike `std::pow`). It serves `srgbEncode`, `srgbDecode` and `HDRImage`'s compression. `displayValue` keeps the
  scalar `pow`: for the one value of a sub-sample the vector one takes twice as long.
- **`IrradianceCache::interpolate`** (4): a cell keeps its records' points, normals and valid radii component-wise
  in blocks of 8 (`RecordLanes`), read again after each level's clamp; a query computes 8 error estimates and weights
  at once and adds up the valid lanes' records as before, in the same order.
- **`traceRoughTransmission`** (5): the refractions (`refractEta` of `Float3x8`, new in the library, with the zero
  vector in the lanes that reflect totally), their cosines, whether they cross the surface and the masking in lanes.
- **Library, found on the way**: `Float3x8`'s constructor from 8 vectors stored its halves and loaded them as one
  vector, which the store can't be forwarded to; `v_f32_8` has a constructor from two halves for it now. Vector
  `atan2(x, y)` for `v_f32_4`, `v_f32_8`, `v_f32_3` (Cephes' `atanf` polynomial, one division, within 2e-7).

### Measurements

Micro-benchmarks (temporary, in the test DLL, release; the best of 7 or 9 rounds, two runs; every result in a
checksum). Old and new are the library's functions before and after, or local copies where the code is inside
`Raytracer.cpp`:

| ns                                                              | before         | after          |
|-----------------------------------------------------------------|----------------|----------------|
| `BoxLightFaces`' constructor, per hit                           | 172 to 176     | 110 to 113     |
| the constructor and 16 `samplePoints`, per hit                  | 322 to 338     | 145 to 153     |
| `IrradianceCache::interpolate`, 1024 records in 2 levels        | 105 to 109     | 84 to 88       |
| `IrradianceCache::interpolate`, 8192 records in 2 levels        | 306 to 339     | 202 to 219     |
| rough transmission: refraction, cosines, masking, per sample    | 7.1 to 8.2     | 3.3 to 3.6     |
| emitter highlight: the ray's terms, per emitter found           | 18.9 to 20.7   | 2.6 to 4.7     |
| `displayValue` with the scalar and with the vector `pow`        | 9.5 to 9.9     | 18.1 to 18.5   |

- The box light's lanes were no faster at first (156 to 178 ns for the constructor): timing its stages showed 36 ns
  for the triangles' areas and 55 ns for the edges, most of it the stall of `Float3x8`'s constructor. With the
  constructor from two halves the stages take 8 and 20 ns; what remains is the faces' choice (14 ns with the
  benchmark's loop), the corners (9 ns), the scalar clipping (29 ns) and gathering the vertices (20 ns).
- Procedural (343 point lights, 16 picks at the hits of diffuse rays; 512 x 512, two alternating runs per step): the
  trace's CPU time 269 and 273 s before, 224 and 232 s with the picks' weights in lanes (durations 11.9 and 12.8 s
  against 10.6 and 12.3 s, with other work on the machine), then 199 and 202 s with the shaded lights' incidence and
  highlights in lanes (durations 10.1 and 10.2 s against 9.1 and 9.2 s). The image is apart by at most 1/255 at
  each step.

Renders (fast preview 512 x 512, below normal priority, 5 alternating runs per build; before is the first part's
final build):

| Scene (seconds) | Duration, before | after           | Trace CPU, before | after |
|-----------------|------------------|-----------------|-------------------|-------|
| cornell-box     | 1.137 (1.216)    | 1.044 (1.207)   | 24.36             | 23.48 |
| lighting        | 0.452 (0.550)    | 0.398 (0.481)   | 8.92              | 8.22  |
| showcase        | 0.946 (1.140)    | 1.008 (1.064)   | 22.66             | 22.55 |

The minimum of the runs, the durations with their median in parentheses: within their noise, as in the first part.
The point lights of a hit in lanes, measured after these, left the three scenes' times where they were (5
alternating runs: durations 1.02 to 1.05, 0.43 to 0.42 and 1.00 to 1.12 s, medians 1.19 to 1.20, 0.46 to 0.45 and
1.17 to 1.15 s): they have few point lights.

- Counters (cornell-box): 9145 records as before, secondary rays 4385495 to 4385494, shadow rays 12157360 to
  12157357, KD-tree nodes visited 26026680 to 26026665; the other scenes as close.
- Images, default: apart by at most 1/255 in under 0.01 % of the channels in all three scenes.
- Images, Whitted (`--glossy-samples=0 --sphere-light-samples=0 --diffuse-samples=0`): byte-identical with the
  vector `pow`, the cache's lanes and the refractions in lanes. With the box light's lanes, the scenes with box
  lights differ: 65 pixels of the Cornell box and 40 of Lighting, by up to 13/255 (the one hard shadow ray per face
  at the edge of its shadow, seen directly and in mirrors; 1/255 in the Showcase); the ray counters by under 0.3 %.
  With the point lights in lanes, Lighting and the Showcase move again (at most 1/255 and 4/255); the Cornell box,
  which has no point lights, keeps its bytes and counters.
- CPU load: unchanged (the first round's imbalance 1.01, 22 to 27 cores busy).
- Tests: `pow` against `std::pow` and at its edges, `atan2` around the circle, `refractEta` of `Float3x8` against
  the single vectors, the constructor from two halves (vectorization tests); a cell with more records than lanes
  (`IrradianceCache_test`), `PointLightLanes_test`; `BoxLightFaces_test` and `SceneShader_test`'s picks unchanged.

## Survey

Surveyed 2026-11-30 (`raytracing`, `primitives`, `raytracerui`'s per-pixel code) for components extracted and put
back into a vector, scalar conditions choosing vectors, scalar transcendentals and square roots, and loops over
independent items that could fill lanes. The findings by how often they run, with the gain to expect; they are a
reading of the code, not measured: check each before acting on it. The library has a vector `atan2` now
(2026-11-30), but no vector `acos` or `asin`: `Sphere`'s `mapSpherical`, the angular environment projections and
`sphereIrradiance`'s angles stay scalar without them. Clean: `Facet` (Havel), the facet block test, the boxes' ray
tests, `SplittingPlane`.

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
  per glossy ray that finds an emitter: hoist per hit and light.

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

- `SceneShader::addPointLight`: `multipleScattering`'s table lookup per light (the same for every light of a hit).
- `pointLightIncidence` for sphere lights without samples and directional lights, which have no lane in
  `PointLightLanes` (a square root that is a `min`, a broadcast distance taken as a scalar; called up to four
  times per hit and light), the directional lights' `std::sin` and `std::cos` of the angular radius per hit
  (constants of the light), `SphereLightCap`'s constructor (`rlength3v` once), `BoxLightFaces`' clipping (scalar,
  a quarter of its constructor; the axes constant per light), `computeLitSphereFraction` (two `asin`, `cos`,
  `sin`: on Whitted's path), the box lights' highlight without samples (`representativePoint`, `nearestOnFace`: the
  3 faces in lanes; on Whitted's path).

Per pixel and frame:

- `Bitmap(const Image&)` (three scalar conversions per pixel through a virtual `operator[]`) and the display's
  `color::agx` per pixel (two pixels per `Float8`; its sigmoid in Horner form).
- `Raytracer::denoise`'s depth (`w / x` of a broadcast), `refinePixel`'s shift, `AdaptiveRounds::roundsOf` (3 x 3
  neighbours with a branch each). Style.
- `IrradianceCache::clampByNeighbours`: O(n^2) over the records, a minimum that fits 8 neighbours per step.

### Resolution

Worked through 2026-12-01, the findings that promised a gain first, then those of single scenes; each measured:

- **`lightPointDensity`**: `SceneShader::lightPointSampler` builds what depends on the light and the hit alone (the
  cap or the faces, the radiance, whether the shadow rays sample the light there), `lightPointDensity(sampler,
  toPoint)` the rest; `traceGlossyReflection` keeps the sampler of the light its rays found last. The faces were
  built per glossy ray that found the emitter (about 110 ns each).
- **`SpecularFresnel`**: `angularTerms` gives the reflectance's angular part for 8 cosines (Schlick's (1 - cos)^5 or
  the dielectric's Fresnel reflectance, `fresnelReflectance` for a `Float8`), `reflectanceOf` the reflectance per
  wavelength of one of them. The glossy rays, the refractions, the area lights' shadow rays and the point lights
  take their terms from their block. The same operations per lane: the images kept their bytes.
- **Table lookups**: the opaque `directionalAlbedo` takes one lookup instead of two; `sampleLighting` looks the
  multiple scattering's compensation up once per hit for its point lights (`addPointLight` gets it). The lookups
  per cosine (`diffuseShare` per shadow sample) stay: lanes of them need gathers, which the library doesn't have
  (in the style item).
- **`Mesh::nearestHitInBlocks`**: the distances of a block's lanes in one division, the nearest hit lane by scalar
  compares, u and v for that lane only. No gain to measure (below); kept for the simpler loop.
- **`WideKDTreeTraverser`'s sort**: tried over the hit lanes' bits only (with and without a shortcut for one hit
  lane) and taken back: coherent rays got slower, incoherent ones faster (below). The loop over all 8 lanes with
  its branch per lane predicts better than a loop whose length follows the hits.
- **`IrradianceCache::clampByNeighbours`**: the records' points and radii component-wise per call, 8 neighbours per
  step as a running minimum of R_j + |x_i - x_j| (the same minimum the conditions took).
- **Noise**: `PerlinNoiseGenerator::noise3` takes the cell and the offsets as vectors and the 8 corners in two
  groups of 4 lanes (their gradients component-wise by a `Float4x4` transpose, one chain of dot products per group,
  the interpolation by vector `mix`). `SimplexNoiseGenerator::noise3` hashes each corner with the 8 bits in lanes
  (`shuffle`, the same integers) and takes the four corners' kernels in lanes (`kernels` in place of `K`).
  `NoiseGeneratorMap`'s octaves still call the generator one by one.
- **Not done, measured**: `Bitmap(const Image&)` (0.2 to 1.2 ns per pixel, parallel: under a third of a millisecond
  per 512 x 512 frame), the display's `agx` (38 ns per pixel on one thread, parallel in the UI: under a millisecond
  per frame, and another rounding would move every image's bytes), `rgbToSpectrum` (4.4 to 5.4 ns with random
  colours, whose branches predict worse than a scene's). They are in the style item.

### Measurements

Micro-benchmarks (temporary, in the test DLL, release; the best of 9 rounds, two runs), per call:

| ns                              | before       | after        |
|---------------------------------|--------------|--------------|
| `PerlinNoiseGenerator::noise3`  | 22.7 to 24.2 | 10.2 to 10.7 |
| `SimplexNoiseGenerator::noise3` | 94.1 to 95.8 | 47.4 to 47.9 |

The simplex's hash in lanes alone gave 83.3 to 83.9 ns; its sum over 2^20 points kept every digit, with the kernels
in lanes it differs in the seventh.

Mesh benchmark (`benchmarks --only=meshes --repetitions=9`, the median "best" core cycles per ray over 7 alternating
runs; the checksums equal in all variants):

| cycles per ray             | before | leaf loop | + sort over hit bits |
|----------------------------|--------|-----------|----------------------|
| teapot, nearest coherent   | 238.9  | 240.4     | 294.8                |
| teapot, nearest incoherent | 595.3  | 592.5     | 547.1                |
| dragon, nearest coherent   | 257.7  | 259.0     | 296.6                |
| dragon, nearest incoherent | 544.2  | 540.2     | 536.0                |

The any-hit queries, whose code didn't change, moved by up to 4 % between the variants: the noise.

- `clampByNeighbours`: from the last records pass to the cache's log line (the last level's clamp and cells) 17 ms
  before and 10 ms after in the Cornell box (9145 records), 5 and 3 ms in the Showcase; one render each.
- Renders (fast preview 512 x 512, 5 alternating runs, the minimum with the median in parentheses), before these
  changes and after: cornell-box 1.141 (1.150) and 1.093 (1.156) s, lighting 0.421 (0.447) and 0.435 (0.462) s,
  showcase 1.109 (1.152) and 1.079 (1.129) s; Materials (the noise) 0.34 to 0.38 s either way. Within the noise:
  none of this is where a render's time goes.
- Images and counters: byte-identical after the sampler, the Fresnel terms and the lookups, Whitted and default.
  The clamp and the noise move default and Whitted images by at most 1/255 in under 0.01 % of the channels (the
  Cornell box has a noise texture); the Cornell box's counters stay.
- Tests: `angularTermsOfEightCosinesGiveTheirReflectances`, `eightCosinesReflectAsEachAlone`; the noise
  generators', the cache's and `lightPointDensity`'s tests unchanged.

## Commits

- `53ce098` feat(vectorization): add v_f32_3 behind Float3 and the SoA type v_f32_3x8
- `1f283da` feat(raytracing): compute the samples of a hit 8 at a time in SIMD lanes
- `23f8678` feat(vectorization): vector pow and atan2, refractEta for v_f32_3x8, v_f32_8 from two halves
- `b7cda35` feat(raytracing): box lights, irradiance records, refractions, point lights and noise in SIMD lanes
