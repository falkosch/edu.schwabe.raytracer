# Rays sent where the light comes from: guiding with an SD-tree (Müller et al. 2017)

## Motivation

A diffuse hit sends its rays by the cosine alone. It doesn't know where the light is, and nothing that earlier rays
found out reaches the next ones. Where a small bright part of the view brings most of the light (the patch of sunlight
in the Space Station, a lit wall behind a door), one ray in 60 finds it, and the rest cost time and leave noise.

Müller et al. 2017 learn the incident light while they render, in an **SD-tree**: a binary tree over space, with a
quadtree over the directions in each leaf. New rays are sent by it. This item looks for an implementation of that idea
that gives this renderer **the same noise with fewer rays, and so in less time**.

It doesn't replace the KD-tree, which finds what a ray hits. It decides which rays are worth sending.

## What is at stake

CPU time of previews (512 x 512, 6 E-cores, one run each, 2026-12-31), by `--diffuse-samples`. With 32, the app's
default, a record takes 512 rays; with 8 it takes 256; with 0 there is no indirect light at all:

| Scene         | 32 rays | 8 rays        | 0 rays | the indirect light's share |
|---------------|---------|---------------|--------|----------------------------|
| Cornell Box   | 14.9 s  | 10.1 s (-32%) | 5.0 s  | 66 %                       |
| Light Colors  | 9.5 s   |               | 2.1 s  | 78 %                       |
| Studio        | 18.4 s  |               | 11.9 s | 35 %                       |
| Space Station | 261 s   | 184 s (-30%)  | 94 s   | 64 %                       |
| Halloween     | 222 s   | 138 s (-38%)  | 56 s   | 75 %                       |
| Interior      | 173 s   |               | 73 s   | 58 %                       |

So half as many rays per record and a quarter per pixel would save about a third, if guiding made up for their noise.
The rays' shadow rays are in these numbers. How much of an image's noise comes from the diffuse rays isn't measured yet
(step 1).

## The method in short

- **Tree:** each spatial leaf splits in the middle, x, y and z in turn, once it has seen `c * 2^(k / 2)` samples in
  iteration k (c = 12000). Its quadtree covers the whole sphere by (cos theta, phi), which keeps areas, and splits every
  quad with more than 1 % of the light. About 300 nodes of 5 bytes per quadtree, below 20 MB in all their scenes.
- **Sampling:** down the quadtree by the light in its quads. Half of the rays still follow the BSDF, and both are
  weighed by multiple importance sampling. So the result has no bias, however wrong the tree is.
- **Learning:** iterations of doubling sample counts, each guided by the tree of the one before.
- **Three improvements** (Müller 2019, chapter 10 of the course): iterations combined by their inverse variance, samples
  spread over neighbouring leaves and quads (c can then be 4000), and a share of guided rays that each leaf learns.
- **Where it loses:** it costs 10 to 20 % more per sample, so scenes with simple light came out slower than without. In
  their Bedroom the error was 0.0835 without guiding, 0.0922 with it, and 0.0766 with the learned share.

## What is different here

The paper's path tracer sends one ray per hit over many bounces. This renderer doesn't, which changes the design, mostly
in its favour:

1. **Many rays per hit.** A record sends 512, a pixel's hit up to 32. They share one descent through the spatial tree,
   and set-up per hit is affordable: the quads' light times the cosine to this hit's normal, 8 quads at a time. That is
   the product which the paper names as the next step, and no ray is lost below the horizon.
2. **The records' levels already are the iterations.** They run one after the other on grids of 32, 16, 8 and 4 pixels.
   The first has at most 256 records in a preview, which is 131072 rays: enough for about 30 leaves at c = 4000. The
   tree can be built between two levels, where the threads meet anyway.
3. **Lamps and the sky are taken already.** Shadow rays bring them, and a diffuse ray that hits a lamp counts nothing.
   The tree must learn the reflected light alone (the course says the same), else rays go to lamps for nothing.
4. **One bounce.** There are no long paths to guide, which is where the paper gains most.
5. **The image doesn't depend on the threads.** That is a rule here. Sums of floats in the order of the threads break
   it, and so does the course's learned share (Adam steps behind a spin lock). Sums must be integers in fixed point, or
   the samples kept per record and added in the records' order.
6. **A ray carries 8 wavelengths.** The tree needs one number per ray: their mean or `spectralMax`, to be decided.

## Which rays

| Rays                                                | Today                     | Guided                            |
|-----------------------------------------------------|---------------------------|-----------------------------------|
| a record's (256 or 512)                             | cosine                    | first: step 3                     |
| a pixel's own diffuse rays (up to 32)               | cosine                    | then: step 4                      |
| translucency's far side, subsurface entry points    | cosine, 1 to 32 rays      | the same call, if step 4 pays     |
| glossy reflection, rough refraction                 | visible normals           | later, if at all: needs the lobe  |
| shadow rays to lamps, the sky and through portals   | by brightness             | no: they have trees of their own  |
| photons, fog, the thermal camera's rays             | their own ways            | no                                |

## Steps

### 1. What can it win? Before anything is built

- **The noise's source:** the noise between two seeds with today's rays, and with 8 times the diffuse rays alone. What
  stays comes from other rays, and guiding can't touch it.
- **The best case:** at about 100 hits per scene, a quadtree from 65536 reference rays. From it the variance per ray by
  the cosine, by half and half, and by the quads times the cosine. Then the same from a tree that only had the 131072
  rays of the first level.
- **The other way:** the same variance when a hit takes over its neighbours' ray hits, and what such a hit costs beside
  a new ray (*Alternatives*, reuse). It needs the same stored rays.
- Scenes: the six above.
- **Decide here:** the tree, the reuse, or neither. If both need more than half of today's rays in the Space Station,
  Halloween and the Interior, write down the numbers and move this item to `DONE` as decided against.

### 2. The tree

- The directions' quadtree with sampling and density for 8 directions at a time goes into `shading`, beside
  `DwivediGuide`; the spatial tree and the learning into `raytracing`. One type per file, no `thread_local`: each OpenMP
  thread's buffers are set up early and passed down.
- Two forms of the quadtree to compare: the paper's, descended per sample, and a flat list of its leaves in `Float8`
  lanes, weighed by the hit's cosine.
- The sample sequence stays stratified: its points are warped through the tree, not replaced by random numbers.
- A third form to compare, after Lafortune and Willems (1995, 3.1): per hit, the stored light is read on a small grid in
  the **lobe's own unit square**, and the sample points are warped by that grid. The cosine is then in the density by
  itself, the strata stay whole, and glossy lobes go the same way. Their tree of 11000 to 86000 nodes lowered the RMS
  error by 20 to 25 % at equal samples, and didn't pay for itself in simple scenes.
- The spatial tree starts from the records' positions. The Space Station's planet has a radius of 1000 around a corridor
  2 wide: splitting the scene's bounds in the middle would take many levels to get there.
- Tests: the density integrates to 1, samples match it, the same tree for 1 and 32 threads and from MSVC and clang-cl,
  no light where the tree is empty.

### 3. The records' rays

- Each level after the first is guided by the levels before it. The guided and the cosine's rays get a fixed share each,
  so that both keep their strata.
- What takes the rays' density or counts them as even must take the new one, or it is wrong without a sign of it:
    - `LightShare::rayDensity` (the sky, shared with its shadow rays) and `RayCone::withLobeShare` (texture filtering)
    - the harmonic mean distance that sets a record's reach: weighed, or it shrinks to the bright spot's distance
    - the limit of outliers (`RecordOutlierFactor`) and `glossyClamp`: they must see the ray times its weight. The limit
      may be unnecessary then, and with it the light that it takes away
- **The densities as control variates** (Owen and Zhou 2000), as a safeguard. Both densities integrate to 1, so how far
  the rays' mean of the guide's density over the mixture's is from 1 is known error, and a part of the light's error
  goes with it. That part comes from the rays by least squares, for each of the 8 wavelengths. With the best factor and
  independent samples the variance is never above that of the cosine's rays alone: with a share of one half, a wrong
  tree costs at most the other half. It takes a few sums per ray. The factor from the same rays brings a bias of the
  order of 1 / n: to be measured, above all for a pixel's 32 rays.
- Then fewer rays per record (`RecordRaysPerDiffuseSample`), down to today's noise.

### 4. The pixels' rays

- The tree of all records guides the rays of hits that the records don't cover, of full renders and of their later
  rounds. Then fewer rays there too.
- Without records (a candidate of `rendering-irradiance-caching.md` for full renders) the tree learns from the first
  round's pixels instead. It must not depend on the records.

### 5. What to keep, what to try once

- Try each once and keep it only if it measures better: samples spread over neighbouring leaves (a jitter from an
  integer hash) and quads; the share of guided rays per leaf, picked from a few values after each level instead of
  learned step by step; the root of the squared light's mean as the target (Rath et al. 2020: 50 % faster in renders of
  more than ten minutes, no gain in short ones).
- **Between frames:** the tree may outlive an edit or a moved object. A stale tree only costs noise, never correctness,
  unlike stale records. Useful for animations.
- No new control unless it does something for the user. A command line option to turn guiding off, for the comparisons.

## Alternatives

**Boxes around bright patches.** UberBake (Seyb et al. 2020) sends gather rays to boxes around patches of light that it
knows from photons, beside even ones, weighed against each other. It is made for a patch of sunlight in a room, which is
the Space Station's case. If step 1 shows that a few such patches make up the gain, boxes around the brightest lit
surfaces may do without a tree.

**Reuse of the hits themselves.** The tree keeps the direction of the light that a ray found and traces a new ray there.
ReSTIR GI (Ouyang et al. 2021) keeps the ray's hit with its light, and neighbours take it over: one shadow ray to the
hit in place of a new ray and all of its hit's shading. In the slow scenes that shading asks for several shadow rays,
by the counters of the previews above:

| Scene                              | Cornell Box | Light Colors | Studio | Space Station | Halloween | Interior |
|------------------------------------|-------------|--------------|--------|---------------|-----------|----------|
| shadow rays asked per diffuse ray  | 1.1         | 1.0          | 0.7    | 2.8           | 4.1       | 7.4      |

- For it: no structure in space, and a room lit by the sun through a half-open door is among its scenes. It has 9 to 166
  times less squared error than path tracing in about the same time, with 1 or 2 rays per pixel.
- Against it: those numbers are for far fewer rays than ours and include reuse over many frames. Neighbours that share
  hits share their errors, which shows as blotches instead of noise. Hits with highlights look wrong from elsewhere.
- The weights near corners grow without bound, by the squared distance to the hit. Majercik et al. 2021 cut the
  geometry term at a bound b for the reused hits, and the point's own ray adds what the cut took, by the factor
  max(G - b, 0) / G (Kollig and Keller 2004). That works for the records' rays as well.

**Not for this item:**

- The probes of Majercik et al. 2021 (DDGI): they stand for the bounces after the first, which are left out here.
- Neural control variates (Müller et al. 2020): networks learn the reflected light, and rays only correct them. Over 2
  hours per image with two extra GPUs they beat path guiding in their scenes, but that is out of reach for previews of a
  second on a CPU. NVIDIA has patents on them (US 11,816,404 and US 12,374,102). Every independent claim names a neural
  network, so nothing here should use one for this. The control variates of step 3 are the older statistics.

## Done when

- At equal noise the previews of the Space Station, Halloween and the Interior take at least 25 % less CPU time, Cornell
  Box, Light Colors and Studio at most 2 % more. Measured in pairs, with the noise between seeds.
- The mean light per fifth of brightness stays within 1 % of a reference without guiding, and no pattern shows at the
  leaves' borders.
- Image and counters are the same for any number of threads.
- A full render of the Space Station is measured the same way.
- The three check renders and the performance review are done, `CLAUDE.md` is up to date, the README credits the method
  and its screenshots are new where they changed.

## Risks

- **The light may come from everywhere.** In Light Colors or Studio the cosine is nearly the best there is. The tree
  must then cost next to nothing, and the hits it can't help should skip it.
- **Two items change the same rays.** `rendering-irradiance-caching.md` may replace the records. Its step 1, the
  yardstick for all scenes, is needed here as well: build it first.
- **The authors' code is under the GPL 3.** Write from the paper, copy nothing.

## Sources

Read for this item in the parts used above:

- Müller, Gross and Novák 2017, "Practical Path Guiding for Efficient Light-Transport Simulation":
  https://studios.disneyresearch.com/?p=30284
  (`.documents/path-guiding/mueller-2017-practical-path-guiding-sd-tree.pdf`)
- Müller 2019, "Practical Path Guiding" in Production, chapter 10 of the course "Path Guiding in Production":
  https://cgg.mff.cuni.cz/~jaroslav/papers/2019-path-guiding-course/2019-vorba-path-guiding-course-notes.pdf. Its code,
  GPL 3: https://github.com/Tom94/practical-path-guiding
- Rath et al. 2020, "Variance-Aware Path Guiding":
  https://graphics.cg.uni-saarland.de/papers/rath-2020-siggraph-guiding-paper.pdf
- Dittebrandt, Hanika and Dachsbacher 2020, "Temporal Sample Reuse for Next Event Estimation and Path Guiding for
  Real-Time Path Tracing": https://cg.ivd.kit.edu/publications/2020/tsr_nee_pg_rtpt/paper.pdf. A quadtree in 32 to 128
  bits per leaf, from the last frame's samples. It loses the strata of its sample points, which they name as a flaw
- Seyb et al. 2020, "The Design and Evolution of the UberBake Light Baking System":
  https://cs.dartmouth.edu/~wjarosz/publications/seyb20uberbake.pdf
- Ouyang et al. 2021, "ReSTIR GI: Path Resampling for Real-Time Path Tracing":
  https://research.nvidia.com/publication/2021-06_restir-gi-path-resampling-real-time-path-tracing
- Majercik, Müller, Keller, Nowrouzezahrai and McGuire 2021, "Dynamic Diffuse Global Illumination Resampling", a talk of
  two pages: https://doi.org/10.1145/3450623.3464635
  (`.documents/global-illumination/majercik-2021-ddgi-resampling.pdf`)
- He and Owen 2014, "Optimal mixture weights in multiple importance sampling": https://arxiv.org/abs/1411.3954. It
  restates Owen and Zhou 2000, "Safe and Effective Importance Sampling", with the bound and its proof. The original
  wasn't read
- Müller, Rousselle, Keller and Novák 2020, "Neural Control Variates": https://arxiv.org/abs/2006.01524. Its patent
  application is `.documents/neural-rendering/mueller-2024-neural-control-variates-patent.pdf`, granted as US 12,374,102
- Lafortune and Willems 1995, "A 5D Tree to Reduce the Variance of Monte Carlo Ray Tracing", 6th Eurographics Workshop
  on Rendering (`.documents/path-guiding/lafortune-1995-5d-tree-variance-reduction.pdf`)

Still to read, before step 3:

- Silvennoinen and Sloan 2019, "Ray Guiding for Production Lightmap Baking", https://doi.org/10.1145/3355088.3365167.
  The closest to this item: a final gather with many rays per point, guided by what its neighbours found, with a filter
  against learning noise. Only the abstract was read; the server with the PDF dropped the connection.

## Related backlog items

- `rendering-tracing-modes.md`: a path tracer, which the paper's method was made for, and references for step 1
- `rendering-further-bounces.md`: more bounces make guiding worth more
- `rendering-irradiance-caching.md`: the indirect light as a whole. Its "rays towards the light", beside any of its
  candidates, is this item
- `DONE/rendering-irradiance-ray-limit.md`: what limiting the bright rays costs
- `DONE/rendering-distribution-noise.md`: how noise is measured
- `DONE/illumination-environment-light.md`: the sky's sampler and the portals
- `DONE/rendering-performance.md`, `DONE/rendering-runtime-support-costs.md`: paired runs, what a ray costs

## Key files

- `sources/raytracing/src/raytracing/Raytracer.cpp`: `traceDiffuseReflection` (a record's and a pixel's rays),
  `gatherIrradiance` (all others by a lobe), the records' levels ("records 32" to "records 4")
- `sources/raytracing/include/raytracing/IrradianceRecord.h`, `IrradianceCache.h`
- `sources/shading/include/shading/`: `Lobe.h`, `LambertLobe.h`, `power_heuristic.h`, `DwivediGuide.h`
