# Shading Library

The wavelength-independent BSDF math below the raytracer: the lobes' terms, their samplers and tables. Static library
depending on `vectorization`; namespace `shading`. raytracing links it and keeps everything spectral and all traversal
(its `SpecularFresnel`, `applyBRDF()`; `raytracer` and `raytracer::brdf` see the namespace by using-directives).

## Lobes

- `Lobe` -- the interface of a BSDF's lobe or a phase function around a hit's normal and view direction, without what
  depends on the wavelength (its colour, its Fresnel reflectance: raytracing's `SpecularFresnel` weighs the lanes'
  results): `evaluate()` (the value times the cosine for 8 directions the light comes from), `density()` (per solid
  angle, as `sample()` gives them) and `sample()` (8 directions for 8 points of the unit square, `LobeSamples`: the
  directions, their weights value times cosine per density, their densities and the cosines the Fresnel reflectance
  takes). The raytracer composes lobes by these alone: a ray per sampled direction, weighed; a light's shadow rays
  against them by the densities. For the lights' highlights, `value()` is the lobe without the cosine for light
  from a source of a size (`spread`, the sine of its angular radius: a lobe narrower than the source widens to it,
  Karis 2013, and `spreadNormalization()` keeps its energy for a source seen as a point), `fresnelCosines()` the
  cosines the Fresnel reflectance takes at given directions. A new lobe (sheen, a clear coat, anisotropic GGX,
  Oren-Nayar) is a class of it
- `LambertLobe` -- 1 / pi over the hemisphere of its normal, by `sampleLambert()`: the diffuse reflection, and around
  the opposite normal the diffuse transmission of a thin translucent surface
- `GGXReflectionLobe` -- D G / (4 NoV NoL), by the visible normals (`VisibleNormalSampler`): the weights G2 / G1(V),
  the densities `pdfGGX()`; 0 for a half vector below the surface
- `GGXRefractionLobe` -- the refraction through the same microfacets (Walter et al. 2007) for a ratio of the indices:
  the weights G2 / G1(V) too, the zero vector for a microfacet that reflects totally, the density with the
  refraction's Jacobian. `sample` and `densities` also take a ratio per lane, a dispersive interface's wavelengths:
  samples each refracted by its own ratio, and one direction's density for each ratio through a microfacet of its own
  (0 where the ratio doesn't refract into it) with the cosines their Fresnel reflectances take (raytracing's spectral
  multiple importance sampling)
- `HenyeyGreensteinLobe` -- the phase function of a medium around the direction the light travels in, its directions
  the ones it goes on in, sampled exactly; `sample(xi)` gives one direction (a random walk's steps follow from one
  another)
- `RandomWalkMedium` -- a random walk's medium per wavelength (8 lanes): sigma_t = 1 / mean free path, sigma_s from
  the albedo the surface shows by van de Hulst's inversion (with the anisotropy by the similarity relation, as Cycles:
  a thick flat medium reflects that albedo within 1 %, `RandomWalkMedium_test`), `sampleDistance()` by one wavelength's
  extinction picked by the throughput, `scatteringWeight()` and `boundaryWeight()` for the others (single-sample
  multiple importance sampling over the wavelengths; `pickLane()` picks it), `reduced()` the isotropic medium after
  `SimilarityBounces` (the medium itself where it is isotropic). Long walks go through Russian roulette: after
  `RouletteBounces` (1024) and after four times as many each time, half of them go on, twice as heavy
  (`RandomWalk::step`). Of the walks in a thick white medium one in sqrt(n) is left after n bounces, so every round
  costs as many steps as the walks up to the first, and a thick flat medium reflects its albedo up to white (0.99:
  0.991, 1: 0.996; given up at 1024 bounces it was 0.956, at 256 0.917). `MaxBounces` (1024 * 4^6) ends the rest
- `DwivediGuide` -- the densities that guide a walk's steps along an axis in an isotropic medium (Dwivedi 1982, as
  Krivanek and d'Eon 2014, Meng et al. 2016): per wavelength the diffusion length nu in mean free paths (van de
  Hulst's fit to the dispersion relation, within 2 %), `sampleCosine()` (the density 1 / ((nu - mu) ln((nu + 1) /
  (nu - 1)))), `extinction()` (stretched: sigma_t (1 - mu / nu)), `density()` of a step at all wavelengths,
  `slowestDecay()` (the least sigma_t / nu: how light falls off with the depth)
- `RandomWalk` -- one walk's state, step by step (`step()` gives a direction and a distance, its owner follows them
  through the object and answers `scatter()` or `cross()`), `throughput()` at the end. Kinds: unguided, near (guided
  back to the surface it entered through) and far (guided into the depth, to the surface on the other side), a share
  of the scatterings by the guide, the others by the medium (`NearGuidedShare` 0.5, `FarGuidedShare` 0.95, a mixture
  density per step). Near and far walks of a hit weigh each other by the balance heuristic over the whole walks
  (the far walks' share of the hit's walks is given), so they add up as walks of one kind: slabs reflect and
  transmit as with unguided walks within 1.5 %, and 4 far walks of 16 bring the light through 10 mean free paths
  with less than half the variance (`RandomWalkMedium_test`). Guiding doesn't shorten the walks of a nearly white
  medium (nu is large: its guide is nearly isotropic)

The tests check the lobes through the interface (`lobe_checks.h`): the samples' weights and densities against
`evaluate()` and `density()`, the densities' integral over the sphere.

## Functions and types

- `henyeyGreenstein()` (`henyey_greenstein.h`) -- Henyey and Greenstein's phase function for 8 cosines, an anisotropy
  per lane: the lobe's and the fog's
- `ggxD()` -- Trowbridge-Reitz normal distribution
- `ggxG_smith()` -- Smith height-correlated geometry term
- `ggxV_smith()` -- Smith height-correlated visibility term (G / 4NoVNoL, with NoV * NoL canceled)
- `evaluateGGX()` -- full microfacet BRDF (D * G * F / 4NoVNoL)
- `evaluateGGX_DG()` -- BRDF without Fresnel (D * G / 4NoVNoL), from precomputed NoV, NoL, NoH
- `schlickFresnelSpectral()` -- per-wavelength Schlick approximation on Spectrum
- `fresnelReflectance()` (`fresnel_reflectance.h`) -- the reflectance at a dielectric interface by the exact Fresnel
  equations for unpolarized light (the mean of Rs and Rp; 0 for equal indices), from the eta layout of
  `RefractionIndices::refractionEta`; 1 for a total internal reflection. The overloads of an incident direction and a
  (microfacet) normal, or of the cosine alone, decide on the total reflection themselves; one of 8 cosines takes a pair
  of index ratios per lane (a dispersive interface at a context's 8 wavelengths: some lanes may reflect totally)
- `filmReflectance()` (`film_reflectance.h`) -- the reflectance of a dielectric interface under a thin film without
  absorption, unpolarized, 8 wavelengths at once: the light that the film's two sides reflect interferes. Airy's sum in
  real numbers (the characteristic matrix of a layer, Born and Wolf 1.6): one cosine and one division per polarisation;
  the bare interface at a thickness of 0, 1 for a total reflection; a film of an index below both media's lets light
  tunnel through (the hyperbolic cosine). Within 2e-4 of the complex sum in double precision
- `conductorReflectance()` (`conductor_reflectance.h`) -- a conductor's reflectance from vacuum by the exact Fresnel
  equations of its complex index n + ik (unpolarized, Born and Wolf's real form as pbrt's FrConductor), a wavelength per
  lane: the measured metals' tables
- `SpecularAlbedo` -- tables of the GGX lobe's directional albedo E(mu, alpha) and its cosine-weighted mean (single
  scattering; the means of the compensated lobes): for Schlick's Fresnel (E_1 of F = 1, E_5 of the (1 - cos)^5 term and
  E_6 of a measured metal's edge term cos (1 - cos)^6, with the mean of E_6 (1 - E_1) / E_1 for its compensation) and
  for dielectric interfaces from either side (reflected and transmitted), computed once in parallel by VNDF samples
  (`Raytracer::trace` builds them before its parallel regions), 32 cosines by 32 roughness by 16 index ratios.
  `schlick`, `schlickEdge` and `dielectric` also take 8 cosines at once (a block of shadow samples: the entries
  gathered, Schlick's in 14 ns against 32 to 50 ns one by one, the same values)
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
  `stratifiedIndex`): the same on every compiler. `sequencePoints1D` is a third variable beside a 2D sequence's
  points of the same indices (the golden ratio's sequence, shifted by a seed): two 2D sequences of different seeds
  are each other's shifted, so a coordinate of a second one follows the first (a light tree's pick did: its
  samples lay along lines of the facets)
- `scrambled_sobol_point.h` -- `scrambledSobolPoint(seed, index)`: a point of Sobol's sequence in 8 dimensions, one per
  lane (Joe and Kuo's direction numbers), Owen scrambled by a hash: where a sample needs more than three variables
  that don't follow each other (the photons' starts)
- `ApertureShape` -- the opening of a camera's lens: a circle of the radius 1, or from three blades on the regular
  polygon with its corners on it. `point(xi)` maps two uniform numbers evenly onto it and without jumps (Shirley and
  Chiu's concentric map for a radius and an angle; in a polygon the angle runs evenly along the outline, and the
  point lies the radius's share of the way from the middle to the outline's point there: area-preserving, no
  trigonometry per point). The primary rays' origins, and the shape whose far field raytracing's `DiffractionKernel`
  takes
