# Scalar code in vectorized hot paths (done parts)

Carved out of `.backlog/simd-scalar-hot-paths.md`. Open there: the survey's findings, the box light's faces, the
irradiance cache's records, the scalar chains per emitter and point light, a vector `pow`.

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

## Commits

- `53ce098` feat(vectorization): add v_f32_3 behind Float3 and the SoA type v_f32_3x8
- `1f283da` feat(raytracing): compute the samples of a hit 8 at a time in SIMD lanes
