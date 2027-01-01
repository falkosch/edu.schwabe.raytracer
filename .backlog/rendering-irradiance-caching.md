# The indirect light as a whole, in place of further repairs of the irradiance cache

## Motivation

Diffuse interreflection comes from irradiance records (Ward et al. 1988). Since 2026-11-24 each flaw they showed got a
repair of its own, and each repair moved the error to another place:

| Repair                                 | took away                      | and left                                 |
|----------------------------------------|--------------------------------|------------------------------------------|
| radii clamped by the neighbours'       | patches of light at seams      | holes beside small geometry, grain, time |
| rays limited to 16 times their mean    | blotches of rare bright paths  | up to 19 % too dark (Space Station)      |
| the clamp counts the share of the view | holes, 20 to 44 % CPU time     | soft spots (6 to 8 %), bands (5 %)       |
| the limit at 64 times the mean         | the darkness (1.3 % left)      | teeth at the edges of indirect shadows   |
| radii bounded by the gradient (tried)  | the teeth                      | 10 to 20 % more CPU time in that view    |

(`DONE/rendering-distribution-noise.md`, `DONE/rendering-irradiance-clamp.md`,
`DONE/rendering-irradiance-ray-limit.md`; the last row: *The last repair* below.) The next repair would do the same.
This item looks at the whole: what the indirect light needs, which method gives it, and what of today's can go.

## Why the repairs don't end

1. **A record forgets where its light came from.** 256 or 512 rays with direction, distance and radiance become one
   irradiance and one harmonic mean distance. How far the record holds is then guessed from the distance alone. A rail
   in front of a small bright patch takes few rays and most of the light: the distance says far, the light says near.
2. **It has no slope.** Records are blended as constants, so wide ones show as bands.
3. **It stands alone.** Its noise is spread over its area and never compared with its neighbours'; fewer and wider
   records make stronger spots.
4. **Two estimators lie side by side.** Pixels without full coverage trace up to 32 rays of their own. Noise, bias and
   limits differ between the two, so every flaw shows as a border.
5. **Ten constants set by hand** hold it together: the accuracy, the normals' weight, the full coverage, the least and
   the largest radius in pixels, the grids, the rays per record, their limit, the clamp's form, the tolerance behind a
   record. Each was fitted to the scene that showed a flaw.
6. **It belongs to a still scene.** A camera move keeps the records, any edit or moved object starts them anew
   (`keepIrradianceRecords`), so animations would flicker by other records per frame.
7. **One bounce.** What lies beyond it is black, as no scene has an ambient light any more.

## What the records save

Known so far, with the app's defaults of 2026-12-27 (32 diffuse rays), CPU time:

| Render                                              | with records | without | saved |
|-----------------------------------------------------|--------------|---------|-------|
| Space Station, full render, 512 x 512               | 3612 s       | 4801 s  | 25 %  |
| its handrail close up, full render, 256 x 256       | 886 s        | 1418 s  | 38 %  |

Without records there are no teeth, bands, spots or leaks, and the noise of nine sub-samples of 32 rays. The other
scenes and the previews, where the records should save the most, aren't measured with these defaults.

## Step 1: one yardstick for all scenes

A script in `tools/` that renders and compares, so that no method is judged by the scene that made it necessary:

- **Scenes**: Cornell box, Light Colors, Studio, Space Station, its handrail close up, Interior, Halloween, Spot
  Projections, and the light leak scene (`DONE/rendering-irradiance-clamp/leaks.json`). Previews and full renders.
- **References** without records, of many samples, once per scene.
- **Numbers**: the light per fifth of brightness, the pixels sorted by a render that is neither of the two compared
  (else the darkest fifth looks too bright); the error after a small blur (median, 95th and 99th percentile: teeth,
  bands, spots, leaks); the noise between seeds, per pixel and broad; CPU and wall time.
- **In motion**: ten frames with a moving camera and ten with a moving object, the change from frame to frame where
  nothing moved.
- Today's state and the renders without records are the first two rows. They also show whether full renders need
  records at all.

## Step 2: the candidates

**A. Full renders without records.** Nothing to build. Unbiased but for the glossy clamp; 25 % of the station's time is
the price known so far.

**B. Records whose reach comes from the light** (Schwarzhaupt, Jensen and Jarosz 2012). The hits of neighbouring rays
become a mesh of triangles, a snapshot of the surroundings; how its triangles' share of the view changes as the point
moves gives the irradiance's gradient and Hessian, occlusion included. The Hessian sets the radius, an ellipse, by a
relative error; the gradient goes into the interpolation. In place of the harmonic mean, the clamp, the largest radius
and most constants: the paper needs a least radius of a pixel and no neighbour clamping, and shows the case at hand,
indirect shadows that the old measure misses. Answers causes 1, 2 and most of 5. Open: they take 4096 rays per record,
here it is 512, and nothing in the paper tells how noisy the Hessian is then; causes 3, 4, 6 and 7 stay.

**C. A few diffuse rays per pixel, filtered as a layer of their own** (Mehta et al. 2013). No records: every pixel
traces some rays, and the irradiance, apart from the albedo and the direct light, is filtered over a width that follows
from the nearest hit distance and the pixel's size. The fog's light already goes this way (`PrimaryFog`), and the
denoiser has the guides. One estimator for all pixels, no levels that wait for each other, nothing to keep between
frames. Answers causes 1 to 5, and 6 as far as noise goes. Open: they take 56 to 63 rays per pixel, 5 to 7 times fewer
than unfiltered for the same error, which is more than a preview traces today (about 23 secondary rays per pixel in the
Cornell box); contact shadows are blurred, as the width has a least distance (2 % of the scene).

Kontkanen, Räsänen and Keller (2004) did the same against this very kind of cache, with irradiance gradients: about five
times faster at a like quality (5531 s for 29830 s, 15.7 for 137 million samples; 15267 s for 79672 s in a second
scene). Their width comes from Ward's measure (the harmonic mean distance and the normals), 10 to 60 pixels, and a pixel
gets more samples where its filter covers few. What stays is noise of low frequency, which flickers in motion unless it
is filtered over time as well. For the filter the albedo must be divided out first, and the diffuse light kept apart
from the highlights: both have a noise and a width of their own.

**D. Probes that keep the radiance per direction** (Lumen's final gather; AMD's GI-1.0, 2023). Each probe holds 8 x 8
directions with radiance and hit distance; neighbours are filtered per direction, only where their hits agree, so that
small occluders stay; pixels integrate the probes around them; the next rays go where the light was. Made for motion,
and the probes could give further bounces. Could answer all seven causes, but is by far the most to build, and its
published results rest on many frames of history that a single image doesn't have. Only if B and C both fail the
yardstick, or when animations come.

**E. Gradients between pixels, for full renders** (Kettunen et al. 2015). Beside each pixel's indirect light its
difference to four neighbours is sampled, by the same rays moved over by a pixel. Differences are nearly free of noise
where light is smooth. The image is then solved from both (Poisson, in the L1 norm so that it stays free of blotches).
5 to 12 times less squared error in the same time, with samples that cost 2.5 times as much; worse on glossy surfaces.

- It fits a full render without records (A): all pixels have the same sub-pixel offsets, so the neighbours' rays are
  there already, and a moved ray only needs a shadow ray to its hit. Calculated per diffuse ray: 1.5 times the cost in
  the Interior, 2.9 times in the Cornell Box.
- That shadow ray is the reuse of hits in `rendering-path-guiding.md`: measure both in one go.
- Open: their rays are random, ours stratified, so there is less to win; neighbours need the same wavelengths, one
  common clamp and the same number of rounds. The solver must add in a fixed order.

Beside any of them: **rays towards the light**. All of these are noisy where one ray in 60 finds the patch of sunlight.
Coarse records or the first rays of neighbouring pixels know its direction; a part of the rays could go there, weighed
by multiple importance sampling. That would take the limit on bright rays away (cause 3's largest part). An item of its
own now: `rendering-path-guiding.md`.

Not in the list: adaptive caching by the difference between neighbouring records (Krivanek et al. 2006): for irradiance
its authors found 1.3 times fewer records and times like the plain cache's, as sharp features are rare there.

## Step 3: decide, then build one

- B and C as prototypes behind a switch, each measured with the yardstick and nothing else, at equal CPU time. No
  tuning to single scenes: what needs a new constant for a scene has failed.
- One wins for previews; for full renders A or the same one. The user decides with the table and the pictures.
- The loser and all that the winner makes unnecessary go: the clamp, the limit, the levels, their settings and tests.

Expected: A for full renders. For previews B is the smaller step with published results for this very flaw, C the
simpler renderer; the measurements have to tell.

## The last repair, as a fallback

Tried on 2026-12-27, not in the code: Ward and Heckbert's translational gradient (1992) from the record's own rays (each
with its two nearest neighbours of the sample sequence: 151 and 200 places on, for 512 rays), and the radius at most the
irradiance per the gradient's length. That is a test of the Radiance system which Krivanek et al. (2006, section 5.1)
recommend beside their clamp; only the clamp was built here. The panel around the handrail against a render without
records, blurred by 1.2 pixels (`rendering-irradiance-caching/handrail.jpg`):

| Variant                           | CPU time | Records | Median error | 95 %  | 99 %   | Teeth   |
|-----------------------------------|----------|---------|--------------|-------|--------|---------|
| as it is                          | 886 s    | 17356   | 1.4 %        | 7.5 % | 14.3 % | yes     |
| the gradient in the interpolation | 884 s    | 17356   | 1.4 %        | 6.6 % | 9.9 %  | weaker  |
| the radius bounded by it          | 1064 s   | 21504   | 0.9 %        | 5.1 % | 8.0 %  | none    |
| bounded by twice that             | 974 s    | 18788   | 1.1 %        | 5.9 % | 8.9 %  | none    |

For when the teeth have to go before this item is done; only this one view was measured. In the picture: as it is, the
radius bounded by the gradient, without records.

## Done when

- The yardstick's table has today's state, the renders without records and the prototypes, and one method is chosen.
- That method shows no teeth, bands, spots, blotches or leaks in any of the scenes, previews and full renders; the light
  per fifth stays within 2 % of the references.
- Previews take no more CPU time than today, full renders at most a third more.
- Nothing flickers where nothing moves, with a moving camera and with a moving object, or what is left of it is
  measured and named.
- What the method replaces is gone from the code, the settings, the tests and the `CLAUDE.md` files.
- README pictures anew where they change, the Space Station's first.

## Sources

Read for this item in the parts quoted above, not from end to end:

- Schwarzhaupt, Jensen, Jarosz 2012, *Practical Hessian-Based Error Control for Irradiance Caching*:
  https://studios.disneyresearch.com/2012/11/01/practical-hessian-based-error-control-for-irradiance-caching/
- Krivanek, Bouatouch, Pattanaik, Zara 2006, *Making Radiance and Irradiance Caching Practical: Adaptive Caching and
  Neighbor Clamping*: https://cgg.mff.cuni.cz/~jaroslav/papers/2006-egsr/2006-egsr-krivanek-rcadapt-fin-electronic.pdf
- Mehta, Wang, Ramamoorthi, Durand 2013, *Axis-Aligned Filtering for Interactive Physically-Based Diffuse Indirect
  Lighting*: https://cseweb.ucsd.edu/~ravir/filtering_GI_final.pdf
- AMD 2023, *GI-1.0*: https://arxiv.org/abs/2310.19855 (as a summary). It builds on Wright 2021, *Radiance Caching for
  Real-Time Global Illumination* (Lumen), https://advances.realtimerendering.com/s2021/index.html, whose slides are
  still to be read before D
- Kontkanen, Räsänen, Keller 2006, *Irradiance Filtering for Monte Carlo Ray Tracing*, in the MCQMC 2004 proceedings,
  p. 259 (`.documents/sampling/niederreiter-2006-mcqmc-2004-proceedings.pdf`)
- Kettunen, Manzi, Aittala, Lehtinen, Durand, Zwicker 2015, *Gradient-Domain Path Tracing*:
  https://doi.org/10.1145/2766997
  (`.documents/adaptive-sampling-denoising/kettunen-2015-gradient-domain-path-tracing.pdf`)
- Ward, Heckbert 1992, *Irradiance Gradients*: by the two papers above, not read itself

## Related backlog items

- `rendering-tracing-modes.md`: a path tracer as the reference for step 1, and the records in a mode of their own
- `rendering-path-guiding.md`: rays towards the light, by what earlier rays found; it needs step 1's yardstick too
- `rendering-further-bounces.md`: cause 7, whichever method wins here
- `rendering-full-render-denoising.md`: the other way to fewer samples in full renders
- `DONE/rendering-irradiance-clamp.md`, `DONE/rendering-irradiance-ray-limit.md`: the last two repairs, their methods of
  measuring and their pictures
- `DONE/rendering-distribution-noise.md`: the cache's first version and what it replaced
- `DONE/rendering-performance.md`: the records kept between frames
- `DONE/scene-catalog-review.md`: no ambient light, further bounces left out
- `DONE/rendering-emitters-behind-glass.md`: light focused by glass and mirrors, which photons bring now

## Key files

- `sources/raytracing/src/raytracing/IrradianceCache.cpp`, `IrradianceRecord.h`: records, clamp, interpolation
- `sources/raytracing/src/raytracing/Raytracer.cpp`: `traceDiffuseReflection` (a record's rays and their limit, the
  blend with the pixel's own), the levels before the first round, `keepIrradianceRecords`
- `sources/raytracing/include/raytracing/shading/fog/`, `ATrousDenoiser`: a layer filtered by itself, for C
- `tests/raytracing.native-test/src/raytracing/IrradianceCache_test.cpp`
