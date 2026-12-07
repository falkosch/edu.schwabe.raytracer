# Shading Library

The wavelength-independent BSDF math below the raytracer: the lobes' terms, their samplers and tables. Static library
depending on `vectorization`; namespace `shading`. raytracing links it and keeps everything spectral and all traversal
(its `SpecularFresnel`, `applyBRDF()`; `raytracer` and `raytracer::brdf` see the namespace by using-directives).

## Functions and types

- `ggxD()` -- Trowbridge-Reitz normal distribution
- `ggxG_smith()` -- Smith height-correlated geometry term
- `ggxV_smith()` -- Smith height-correlated visibility term (G / 4NoVNoL, with NoV * NoL canceled)
- `evaluateGGX()` -- full microfacet BRDF (D * G * F / 4NoVNoL)
- `evaluateGGX_DG()` -- BRDF without Fresnel (D * G / 4NoVNoL), from precomputed NoV, NoL, NoH
- `schlickFresnelSpectral()` -- per-wavelength Schlick approximation on Spectrum
- `fresnelReflectance()` (`fresnel_reflectance.h`) -- the reflectance at a dielectric interface by the exact Fresnel
  equations for unpolarized light (the mean of Rs and Rp; 0 for equal indices), from the eta layout of
  `RefractionIndices::refractionEta`; 1 for a total internal reflection. The overloads of an incident direction and a
  (microfacet) normal, or of the cosine alone, decide on the total reflection themselves
- `SpecularAlbedo` -- tables of the GGX lobe's directional albedo E(mu, alpha) and its cosine-weighted mean (single
  scattering; the means of the compensated lobes): for Schlick's Fresnel (E_1 of F = 1 and E_5 of the (1 - cos)^5
  term) and for dielectric interfaces from either side (reflected and transmitted), computed once in parallel by VNDF
  samples (`Raytracer::trace` builds them before its parallel regions), 32 cosines by 32 roughness by 16 index
  ratios
- `BurleyProfile` -- the reflectance profile of subsurface scattering by normalized diffusion (Christensen and Burley
  2015): R(r) = (e^(-r / d) + e^(-r / (3 d))) / (8 pi d r) per wavelength, without the albedo (it integrates to 1 over
  the plane), the width d the mean free path per the scale s(A) = 1.9 - A + 3.5 (A - 0.8)^2 (their fit for light
  that enters diffusely, as Cycles takes it), cut at 16 widths and scaled to keep its integral, no width below 1 / 256
  of the widest. `evaluate()` per wavelength, `density()` their mean, `sampleRadii()` the quantiles of the mean
  profile (Newton's steps within a bracket, 8 radii in lanes; the closed form of one width as the start)
- `sampleLambert()` (`sample_lambert.h`) -- cosine-weighted directions (Malley's method, Shirley and Chiu's concentric
  mapping), for the diffuse rays
- `sampleGGX()` -- VNDF importance sampling (Heitz 2018), for the glossy reflections; `sampleGGXNormal()` its
  microfacet normal, for rough refraction; `pdfGGX()` the density of its directions, `smithG1()` Smith's masking
- `VisibleNormalSampler` -- what `sampleGGXNormal()` computes from N, V and alpha alone (the tangent frame, the
  stretched view direction and the surrounding frame), once per hit; `sample()` gives the microfacet normal of one xi
  or of 8 in lanes
- `ggxD()`, `ggxG_smith()`, `ggxV_smith()`, `evaluateGGX_DG()`, `smithG1()`, `pdfGGX()` and `sampleLambert()` have
  `Float8` overloads for 8 directions of one hit at once (results apart from the scalar ones by rounding)
- `tangentFrame()` (`tangent_frame.h`) -- the orthonormal frame around a normal as the rows of an `MFloat4x4`
  (branch-free, Duff et al. 2017), for the samplers (`VisibleNormalSampler`, `sampleLambert`, `SphereLightCap`, the
  directional lights' cone)
- `powerHeuristic()` (`power_heuristic.h`) -- the weight of a sampling strategy against another by the power
  heuristic, for multiple importance sampling; a `Float8` overload for 8 densities in lanes
- `sampling.h` -- seeds by integer hashes (`deriveSeed`, `deriveSeeds` in lanes) and the points of a low-discrepancy
  sequence shifted by a seed (`sequencePoint2D`, `sequenceOffset2D`, `sequencePoints2D` 8 at a time,
  `stratifiedIndex`): the same on every compiler
