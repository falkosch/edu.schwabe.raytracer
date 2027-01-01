# Better places for the samples we already take

## Motivation

The number of rays is what a render pays for; where they go is free. The papers on sampling (Cook 1986, Veach and Guibas
1995, Mitchell 1996, Ramamoorthi et al. 2012) confirm most of what the renderer does: shifted sequences, area lights by
their area, the power heuristic between shadow and glossy rays. They also point at a few places where rays are wasted.
Each step below is small, stands alone and adds no rays.

## Step 1: light points without jumps (the largest gain)

A shadow ray's place on a box, disc, tube or spot light comes from two numbers of a well spread sequence. The first one
picks a triangle of the light's outline **and**, stretched again, the distance from the triangle's corner. So the map
jumps at every triangle's border, and points that were evenly spread no longer are:

- `BoxLightFaces::samplePoints`: two triangles per rectangle
- `SpotLightPatch::samplePoints`: a fan from corner 0, about 32 corners for a disc

Simulated: a light half hidden by a straight edge at a random angle, the error of the lit share in percent (two programs
written apart agree within a tenth; these are the second one's, 6000 edges, no cosine, no denoiser):

| Map                                    | Rectangle, 9 rays | 32 rays | Disc, 9 rays | 32 rays |
|----------------------------------------|-------------------|---------|--------------|---------|
| today                                  | 10.8              | 4.7     | 9.3          | 4.2     |
| the two numbers swapped                | 7.9               | 3.5     | 8.0          | 3.5     |
| straight (rectangle) or polar (disc)   | 7.8               | 3.3     | 7.0          | 3.1     |

- **Swapped:** the first number runs along the outline (the triangle and the place on its outer edge), the root of the
  second is the distance from the corner. No cost, works for outlines cut by the horizon as well. It lowers the variance
  by a factor of 1.8 on rectangles and 1.4 on discs: today's noise with about a quarter to a third fewer rays.
- **Polar for discs** that lie wholly above the horizon: another 1.3. Only if step 1's render shows it.
- All maps keep areas, so the densities and the weights against the glossy rays stay as they are.
- Look at the other maps with the same eyes: `TubeEmitter`, form lights by facets, the portals.
- Not worth it: another pattern per light shape (Ramamoorthi et al.: one shift for linear and round lights, a jitter per
  cell for squares). Our shifted sequence lies between the two on squares (5.9 % against 7.9 and 5.0 %, simulated).

## Step 2: shadow rays that only serve a highlight

On a pure metal every light point above the horizon gets a shadow ray, also where the highlight's lobe is nearly 0 or
the glossy rays have nearly all the weight: `sampleLighting` isn't told that the surface has no diffusion.

- Count first: the share of shadow rays whose weighted value is below 1 % of the light's, in Studio, Materials and the
  Space Station. Below 5 % of all shadow rays: stop.
- Then leave them out by Veach and Guibas' cutoff heuristic (their appendix A: with an alpha of 0.1 and two strategies
  the largest part of the variance is at most 1.1 times that of the best weights). The glossy side must use the same
  rule, or light goes missing.

## Step 3: scrambled Sobol points for the records' rays

A record's 256 or 512 rays follow the additive R2 sequence. For smooth integrands scrambled nets do better: their error
falls about as n^-1.5, and their variance is at most e times that of random points (Owen's chapter in the course of
2003, p. 80-88). 256 and 512 are powers of two, as these nets want it. The photons went this way already
(`shading::scrambledSobolPoint`).

- Measure the records' own variance with both sequences at about 100 points of the Cornell Box, the Space Station and
  the Interior. Hits with sharp borders in view gain less.
- It needs a version for 8 points at a time. If the records go (`rendering-irradiance-caching.md`), skip this step.

## Step 4: the photons' first choice, and photons that miss

- A photon's first choice between reflection and refraction is a hash of its number, beside six dimensions of the Sobol
  sequence. Make it the seventh (the sequence has eight).
- Photons start on the caster's **box** and miss a round form inside it: a sphere covers 45 to 79 % of its box, seen
  from the light. Count the misses per scene. Where they are many, start on the form's own bounds or on cells that the
  first photons found it in. SOLFAST (Roccia et al. 2012) starts on the mirror itself, with 9 to 17 times less deviation
  than tools that start in a plane before it.

## Step 5: the wavelengths' order within a pixel

In a full render the sub-sample's row in the pixel fixes which third of the wavelengths it takes, alike in all pixels.
Cook (1986, 5.1) warns of exactly that. Measured at a white card's edge (512 x 512, 9 sub-samples): the upper edge's
pixels 1.5 grey levels too blue, the lower edge's 2.3 too yellow, 5 at most, the vertical edges below 0.2. Nobody sees
that in a still, but it costs nothing to mend: a table that gives the sub-samples their strata in the order of a magic
square (7 0 5 / 2 4 6 / 3 8 1). Simulated, it halves the largest error.

- It also changes which photon contexts a sub-sample reads: compare a dispersion scene.

## Done when

- Step 1 is in, and each of the others is in or written down as not worth it, with its number.
- The noise between two seeds in the penumbrae of the Cornell Box, Light Shapes, Spots and Studio is measured before and
  after, previews without the denoiser and full renders. The means stay within 0.5 %.
- If step 1 holds what it promises: the rays per area light lowered until the noise is today's, and the time saved.
- The performance review is done. All images change: the README's screenshots of the area light scenes are new only
  where a difference shows.

## Sources

- Ramamoorthi, Anderson, Meyer and Nowrouzezahrai 2012, "A Theory of Monte Carlo Visibility Sampling",
  https://doi.org/10.1145/2231816.2231819 (`.documents/sampling/ramamoorthi-2012-visibility-sampling-soft-shadows.pdf`)
- Veach and Guibas 1995, "Optimally Combining Sampling Techniques for Monte Carlo Rendering",
  https://doi.org/10.1145/218380.218498 (`.documents/sampling/veach-1995-multiple-importance-sampling.pdf`)
- Mitchell 1996, "Consequences of Stratified Sampling in Graphics", https://doi.org/10.1145/237170.237265
  (`.documents/sampling/mitchell-1996-stratified-sampling-consequences.pdf`). Going from 9 to 32 rays lowers a
  penumbra's variance about 6.7 times, not 3.6: fewer rays cost more than the root says
- Cook 1986, "Stochastic Sampling in Computer Graphics", https://doi.org/10.1145/7529.8927
  (`.documents/sampling/cook-1986-stochastic-sampling.pdf`)
- Jensen et al. 2003, "Monte Carlo Ray Tracing", SIGGRAPH course 44, with Owen's chapter on quasi-Monte Carlo
  (`.documents/global-illumination/jensen-2003-monte-carlo-ray-tracing-course.pdf`)
- Keller 2006, "Myths of Computer Graphics", in the MCQMC 2004 proceedings, p. 217
  (`.documents/sampling/niederreiter-2006-mcqmc-2004-proceedings.pdf`)
- Roccia et al. 2012, "SOLFAST, a Ray-Tracing Monte-Carlo software for solar concentrating facilities",
  https://doi.org/10.1088/1742-6596/369/1/012029 (`.documents/other-fields/roccia-2012-solfast-solar-concentrators.pdf`)

## Related backlog items

- `rendering-lights-behind-rough-glass.md`: a sampling strategy that is missing altogether
- `rendering-path-guiding.md`: where the diffuse rays go
- `rendering-full-render-denoising.md`: which pixels get more samples
- `DONE/rendering-distribution-noise.md`: how noise is measured, today's sequences

## Key files

- `sources/raytracing/src/raytracing/shading/BoxLightFaces.cpp`, `SpotLightPatch.cpp`: `samplePoints`
- `sources/raytracing/src/raytracing/shading/SceneShader.cpp`: the area lights' shadow rays
- `sources/shading/src/shading/sampling.cpp`, `scrambledSobolPoint`
- `sources/raytracing/src/raytracing/shading/caustics/CausticPhotonTracer.cpp` (`send`, `sendOn`), `CausticCaster.cpp`
- `sources/raytracing/src/raytracing/PixelRays.cpp`, `Raytracer.cpp` (the spectral contexts per stratum)
