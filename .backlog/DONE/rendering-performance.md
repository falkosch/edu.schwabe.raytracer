# Render time: where it goes and what to cut

## Motivation

After the image tiles (`DONE/rendering-image-tiles.md`) the threads are busy and evenly loaded: what is left is the work
itself. A ray costs about 1.3 microseconds of CPU time even in the Cornell box with its 13 objects (16.8 million rays
in about 23 CPU seconds), a Whitted render of the same image takes about a tenth of the time: the time is mostly in
the shading and the sampling, not in the traversal.

The profile is done (section 1, 2026-12-09) and says otherwise: 53 to 75 % of a render is the scene's tree and the
tests of its objects, a third to a half the shadow rays' alone. Its first consequence is done too: `SceneObject` tests
a ray against the object's box or plane before it brings it into the object's space (full renders 9 to 14 % faster,
images byte-identical). The times below are from before that.
Previews after a move of the camera keep the irradiance records of the render before them (section 2: 20 to 40 %
less time per moved frame).

## Where the time goes

Fast previews (512 x 512, 32 threads, `--pass-load`, medians of 3, 2026-11-30), with one feature switched off at a
time: the difference to the default render is roughly what the feature costs (the features overlap, the shares
don't add up to 100 %).

| Render                             | Cornell box | Lighting | Showcase |
|------------------------------------|-------------|----------|----------|
| Default                            | 1.16 s      | 0.48 s   | 1.17 s   |
| `--area-light-rays=0`              | 1.09 s      | 0.34 s   | 0.65 s   |
| `--diffuse-samples=0`              | 0.58 s      | 0.30 s   | 0.73 s   |
| `--irradiance-caching=0`           | 1.09 s      | 0.58 s   | 0.87 s   |
| `--glossy-samples=0`               | 1.19 s      | 0.46 s   | 0.88 s   |
| `--denoise=0`                      | 1.16 s      | 0.37 s   | 0.94 s   |
| `--max-trace-depth=1`              | 1.23 s      | 0.48 s   | 0.70 s   |
| Whitted (the three samples at 0)   | 0.13 s      | 0.08 s   | 0.17 s   |

Passes of the default render: the finest level of irradiance records 0.31 / 0.08 / 0.15 s (all levels of the Cornell
box about 0.45 s), the first round 0.52 / 0.20 / 0.72 s, the denoising 0.10 s in each.

- **Area lights' shadow rays** (up to 16 per hit and box or sphere light): the first round falls from 0.52 to
  0.31 s, 0.20 to 0.07 s and 0.72 to 0.27 s without them. The largest share in the Lighting scene (30 % of the
  render) and the Showcase (44 %).
- **Diffuse interreflection**, the irradiance records included: half of the Cornell box's render, 38 % of the
  other two. The records pass alone is about 40 % of a Cornell box preview.
- **The denoiser**: a fixed 0.1 s per preview, 9 to 20 % of it.
- **Glossy rays**: 24 % of the Showcase (gold, chrome, rough glass), nothing measurable in the other two.
- The single-run times scatter by about 10 % (the Cornell box without its denoiser or its glossy rays isn't
  slower): shares below that are noise.

The numbers above attribute by feature; section 1 has them by function (a sampling profile of
the three scenes, previews and full renders) and the method.

## Constraint

Full renders keep their image: byte-identical or within floating-point rounding. Only the fast preview may trade
image for time (other noise, coarser approximations), and then against a noise comparison
(`DONE/rendering-distribution-noise.md` has the method). Each change is checked as the root `CLAUDE.md` asks (render
time, counters, CPU load with `--pass-load`, render result of the three scenes).

## 1. Profile inside the app

- Finer time counters behind `--pass-load` (`StatisticsCookie` has the intersection and shading ticks already):
  shadow-ray traversal, the area lights' sampling and BRDF terms, the diffuse rays, the records' interpolation,
  the spectral conversions, per thread and summed.
- Or a real profile: debug symbols in the release build (`/Zi`, `/DEBUG`) and one elevated run of a sampling
  profiler (`VSDiagnostics.exe` or `xperf`, both installed).
- Result: the functions and their shares for the three scenes, preview and full render; the other candidates' order
  follows from it.

### Resolution

A real profile, without administrator rights (2026-12-09, `804dda59`): the sampler of
`DONE/rendering-runtime-support-costs.md` (our own, over `dbghelp`: `SuspendThread`, `StackWalkEx`, inline frames), with
two changes for renders of half a second. It stops the process while the symbols load (`NtSuspendProcess`; the first
version loaded them while the preview ran and saw 15 samples of it), and it keeps the stacks as addresses and names
them after the process has ended. Each sample's whole stack is written out, and a script attributes a sample to the
first frame from the leaf up that matches a list of functions: shares that add up to 100 %, where the switched-off
features of the table under *Where the time goes* overlap. The release build with `/Z7` and `/DEBUG` (the flags
patched into a throwaway build directory's `build.ninja`). A stack walk of 32 threads takes about 60 ms, so a
preview gives about 55 samples of working threads: 60 previews and 3 full renders per scene, 800 to 3700 samples
each.

Shares of the working threads' samples, by the kind of work (previews / full renders):

| Work                                               | Cornell box | Lighting  | Showcase  |
|----------------------------------------------------|-------------|-----------|-----------|
| Shadow rays: the scene's tree and the object tests | 34 / 37 %   | 51 / 57 % | 33 / 31 % |
| Nearest hits: the tree and the object tests        | 19 / 22 %   | 3 / 6 %   | 28 / 37 % |
| Box lights: faces, form factors, sample points     | 19 / 21 %   | 8 / 12 %  | 5 / 5 %   |
| Sphere, point and the other lights' sampling       | 4 / 4 %     | 8 / 13 %  | 7 / 8 %   |
| The denoiser                                       | 6 / -       | 20 / 2 %  | 10 / 1 %  |
| The hit's set-up (`Raytracer::trace`), `shade`     | 9 / 8 %     | 3 / 4 %   | 5 / 6 %   |
| Glossy, diffuse, transmitted rays: samples, sums   | 4 / 4 %     | 1 / 1 %   | 5 / 5 %   |
| The records' interpolation                         | 2 / 1 %     | 2 / 1 %   | 2 / 1 %   |
| Shadow cache, transmissive occluders, the rest     | 3 / 3 %     | 4 / 4 %   | 5 / 6 %   |

By the ray a sample's work belongs to (previews): shadow rays 37 / 53 / 48 %, the hits of diffuse rays 35 / 9 / 10 %,
of glossy and mirror rays 12 / 0 / 18 %, of transmitted rays 4 / 0 / 7 %, of primary rays 6 / 17 / 5 %. By the pass
(previews): the records 39 / 1 / 19 %, the first round 54 / 78 / 71 %, the denoising 6 / 20 / 10 %; in full renders the
adaptive rounds take 26 / 1 / 43 %. (Lighting's previews gave too few samples of its records pass: the passes under
*Where the time goes* have it at 0.08 of 0.48 s. A full render's run renders a preview first: the denoiser's samples
there.)

The time is in the traversal after all, not in the shading or the sampling: 53 to 75 % of a render is the scene's
tree and the tests of its objects, and the shadow rays' part alone is a third to a half. The motivation's comparison
with a Whitted render (a tenth of the time) counts rays, not what a ray costs. Inside the shadow rays' traversal
(previews, shares of the whole render):

| Part                                             | Cornell box | Lighting | Showcase |
|--------------------------------------------------|-------------|----------|----------|
| The ray brought into the object's space          | 11.5 %      | 16.5 %   | 10.0 %   |
| The form's test                                  | 6.6 %       | 13.1 %   | 5.5 %    |
| `SceneObject`'s call, the hit record's copy      | 4.8 %       | 7.4 %    | 3.7 %    |
| The scene tree: its boxes, stack and leaf loops  | 8.0 %       | 10.7 %   | 8.5 %    |
| A mesh's tree and facets                         | 2.7 %       | 2.8 %    | 5.4 %    |

`toObjectSpace` is three products with the matrix, a far point, two square roots and two divisions (the direction
normalized, its reciprocal, the reach as a distance): a chain of about 60 cycles before the form's test can start, and
it ran for every object a ray came by. Of the object tests that the shadow rays' traversal and the shadow cache's
tries made, the ray missed the object's own bounding box in 71 % (Cornell box: 43.3 of 60.8 M tests in a preview;
2.5 M hit), 34 % (Lighting: 16.4 of 48.1 M) and 59 % (Showcase: 35.4 of 59.6 M), and in 54 / 52 / 50 % of the nearest
queries' tests. The causes: a leaf of the scene's tree holds two objects under one box (`DynamicKDTree::MaxLeafSize`),
which for two walls of the Cornell box is the whole room; the shadow cache tries its occluder without any box; and
planes, which have no box, are tested by every ray that the tree's objects let pass (Lighting: two planes, 30 of the
48 M tests).

### Tests in world space before the form's (done)

`SceneObject` tests a ray before it brings it into the object's space:

- against the object's bounding box (`missesBounding`, `primitives::overlapsWithin`),
- a plane's object by the heights of the ray's two ends above the plane, the plane's equation brought into world
  space: both on one side, no test,
- and a ray that starts on its plane leaves at once (`leavesOwnPlane`: the plane's own answer, `SplittingPlane`'s
  `nearestIntersection`, before the transformation instead of after it).

The form's test rounds differently from a test in world space. With the plain box, the Cornell box's preview differed
in 99 pixels (4 by more than 2 of 255, one by 85) and Lighting's in 93: a few hits along the boxes' faces and edges
were lost. So the box gets a margin (a thousandth of its largest extent and 64 eps of its coordinates), the plane's
sides a clearance, and the reach is taken a thousandth longer (one of Neon's 42 M shadow rays ended on its occluder).
With the margins all 18 catalog scenes render byte-identical previews, with the same ray and node counters; the three
check scenes' full renders weren't compared byte by byte (the same code path). `rootOverlapMisses` falls where meshes
are (Showcase 12.7 to 3.4 M): it counts the meshes' roots too, which the objects' boxes now spare.

Medians of alternating runs in one batch (below-normal priority, 32 threads; wall time and CPU time of the trace):

| Render                  | Before           | After            | Wall   | CPU    |
|-------------------------|------------------|------------------|--------|--------|
| Cornell box, preview    | 0.505 s, 11.0 s  | 0.487 s, 10.2 s  | -4 %   | -8 %   |
| Lighting, preview       | 0.301 s, 5.7 s   | 0.260 s, 5.1 s   | -14 %  | -12 %  |
| Showcase, preview       | 0.613 s, 12.6 s  | 0.526 s, 11.6 s  | -14 %  | -8 %   |
| Cornell box, full       | 4.93 s, 118.8 s  | 4.49 s, 105.0 s  | -9 %   | -12 %  |
| Lighting, full          | 1.55 s, 38.1 s   | 1.33 s, 30.8 s   | -14 %  | -19 %  |
| Showcase, full          | 6.97 s, 174.3 s  | 6.33 s, 156.3 s  | -9 %   | -10 %  |
| Neon, preview           | 2.29 s, 55.0 s   | 2.04 s, 50.9 s   | -11 %  | -7 %   |
| Form Lights, preview    | 3.99 s, 94.3 s   | 3.84 s, 92.8 s   | -4 %   | -2 %   |
| Procedural, preview     | 4.16 s, 102.4 s  | 4.23 s, 102.3 s  | +2 %   | 0 %    |

(Previews 9 rounds, full renders and the last three scenes 3; the previews' wall times scatter by about 5 % between
batches, a second batch had the Cornell box's preview at -9 % wall with the box test alone. Procedural's 8000 spheres
lie one to a box nearly everywhere: nothing to gain, nothing lost.) The passes' imbalance and tail are as before
(1.00 to 1.02, 1 to 2 ms).

In the full renders' profile the ray's way into the object's space fell from 16.7 to 7.9 % (Cornell box), 22.8 to
6.4 % (Lighting) and 12.1 to 5.1 % (Showcase) of the render, shadow rays and nearest hits together.

`SceneObjectTest::testsBeforeTheFormChangeNoHit` compares a sphere's, a box's and a plane's object with one that
sends every ray to its form (4000 rays each from around and from the surface, of every reach and culling: the same
distances, points and normals to the bit); `AxisAlignedBoundingBoxTest::overlapsWithinAReachOfItsOwn`.

The measuring tools aren't in the repository: the sampler and its scripts were scratch files, as for
`DONE/rendering-runtime-support-costs.md`.

## 2. Irradiance records kept between frames

- The records are world-space and don't depend on the view: keep the cache while only the camera moves, and trace
  records only where the new view's grids aren't covered. Most of the records pass (up to 40 % of a Cornell box
  preview) would go from every preview after the first.
- To settle: what invalidates the cache (any scene edit, the sample counts, the seed), the records' hero wavelengths
  per sub-sample set (a full render after previews has other sets), and that the first frame after an invalidation
  equals today's (the regression counters hold for it). A frame with kept records isn't byte-identical to one
  rendered from scratch: previews only, or full renders start from scratch.

### Resolution

Done for the previews after a move of the camera (2026-12-09):

- The request says it: `RaytraceParameters::keepIrradianceRecords`, set by the UI where nothing but the camera
  changed (`RaytracerUI::triggerCameraPreview`: the keys W, A, S, D, Space, C and the rotating drag). The raytracer
  doesn't try to find out what changed: every other request starts the records anew, and so does one that was
  replaced before it rendered (`Raytracer::recordsStale`, set by `trigger`), work on the scene (`enqueueWork`),
  another number of contexts or sets (a full render after previews) and more than 200000 records
  (`MaxKeptRecords`). A single render and every full render are what they were: the three check scenes' previews
  are byte-identical to before, with the same counters.
- The hero wavelengths follow from the number of sub-samples and contexts per sub-sample alone, so the next frame's
  contexts have those of the kept records (`IrradianceCache::fits`, `setContexts`).
- The levels run as before, from the coarse grid to the fine one; a pixel the kept records cover traces its primary
  ray and no diffuse rays. The new records merge into the grids there are (`addLevel`'s `merge`: a grid whose cells
  are 1 to 4 times the record's validity radius, else a new grid), so a query doesn't read more cells with every
  frame, and the neighbours' clamp takes the new records against all and the earlier ones against the new only.

`--camera-moves=<n>` renders n more previews before `--exit-after-render` exits, each a step of the camera to the
side, and saves the last; `--keep-records=0` starts each anew. The frames after the first, medians of 5 alternating
runs of 4 moves (wall time, CPU time of the trace):

| Preview     | Anew             | Kept            | Wall  | CPU   | Records after 4 moves |
|-------------|------------------|-----------------|-------|-------|-----------------------|
| Cornell box | 0.439 s, 10.05 s | 0.263 s, 6.02 s | -40 % | -40 % | 9145 to 13800         |
| Lighting    | 0.204 s, 4.94 s  | 0.159 s, 3.66 s | -22 % | -26 % | 4435 to 5486          |
| Showcase    | 0.481 s, 11.42 s | 0.376 s, 9.09 s | -22 % | -20 % | 4357 to 5688          |

A moved frame adds 150 to 1400 records where a new render traces 4300 to 9100, and its secondary rays fall to 0.2 to
0.5 of a new render's (Cornell box 4.3 to 1.3 M). Over 60 moves the Cornell box's records grow to 23000 and the
frames don't get slower. The fifth image against the one rendered anew: the same to the eye; 2 to 60 % of the pixels
differ in a bit, 154 (Showcase) to 5664 (Cornell box) of 262144 by more than 2 of 255, at most 39: other records,
other interpolation.

`IrradianceCacheTest` (`recordsOfALaterFrameMergeIntoTheGrids`, `aLaterFramesRecordClampsTheEarlierOnes`,
`fitsAFrameOfItsContexts`) and `RaytracerTest::aRenderKeepsTheRecordsOfTheOneBeforeItWhereItsRequestSaysSo`.

## 3. Fewer shadow rays to area lights in previews

From the open item's candidate 1: "Fewer rays, previews only: an adaptive count (a few rays first, the rest only
where they disagree: penumbrae), or fewer at the hits of diffuse and glossy rays. Changes the noise: compare it."

### Resolution

`RaytraceBaseParameters::areaLightFirstRays` (0 in the library; the app's previews 4, `AREA_LIGHT_FIRST_RAYS`,
`--area-light-first-rays=<n>`, a Config slider; its full renders 0): a sphere or box light whose first so many shadow
rays at a hit all reach it, or all don't, takes no more there (`ShadowAgreement`, `sampleSphereLight`,
`sampleBoxLight`). The ratio estimator gives a wholly seen or hidden light the same irradiance from 4 rays as from
16; a penumbra's rays disagree and it keeps all; a highlight takes its mean over the rays taken. A ray through a
transmissive object agrees with none. What is lost: a shadow's edge that the first rays all miss.

Previews, medians of 9 alternating runs (wall time, CPU time of the trace), and the noise as the RMS difference of
two seeds' undenoised images in 8-bit steps:

| Preview     | Shadow rays      | Wall             | CPU              | Noise, 16 rays | first 8 | first 4 |
|-------------|------------------|------------------|------------------|----------------|---------|---------|
| Cornell box | 11.92 to 7.69 M  | 0.432 to 0.403 s | 10.00 to 9.08 s  | 5.73           | 5.88    | 6.28    |
| Lighting    | 15.01 to 9.17 M  | 0.220 to 0.194 s | 4.95 to 4.19 s   | 1.31           | 1.32    | 1.33    |
| Showcase    | 12.52 to 6.17 M  | 0.462 to 0.417 s | 10.97 to 9.86 s  | 7.31           | 7.34    | 7.41    |

7 to 12 % less time for 1 to 10 % more noise before the denoiser. With 8 first rays the gain is 5 to 7 %, the
noise 0.5 to 3 % more: 4 taken. The denoised previews against those before: the same to the eye; 5320 (Lighting)
to 93382 (Cornell box) of 262144 pixels differ, 15 to 2906 by more than 2 of 255, at most 41. Secondary rays and
irradiance records as before. `--area-light-first-rays=0` and the full renders are byte-identical to before.

`SceneShaderTest::anAreaLightsFirstRaysDecideWhereTheyAgree`.

## 4. Area lights' shadow rays

- The same rays cheaper: done (`DONE/simd-scalar-hot-paths.md`): their points, directions, cosines, densities and
  BRDF terms come 8 at a time in `Float8` lanes, 6 times faster per sample, and the render times didn't move: the
  rays' traversal is what costs.
- Fewer rays, previews only: done for sphere and box lights (section 3): a light
  whose first 4 rays agree takes no more at that hit.
- Open: the same for the other sampled lights (spots, discs, tubes, form lights, the environment: their samplers
  have loops of their own, `samplePatchLight`, `sampleSurfaceLight`, `sampleEnvironmentLight`), which the three
  check scenes don't hold; measure with Spots, Light Shapes, Form Lights and Shading. And full renders: the first
  rays decide wrongly where a small occluder hides less than a quarter of the light, so there only with a
  measurement of what the adaptive rounds make of it.

### Resolution

Done for disc, tube and form lights and the spots without gobo, honeycomb and mirrored hull (`samplePatchLight`,
`sampleSurfaceLight`: the same `firstSamples` as sphere and box lights), and for none of them where the hit takes a
highlight from the light: the highlight's BRDF differs from ray to ray, so first rays that agree on the shadow don't
agree on the highlight (with the highlights from 4 rays the Cornell box's undenoised noise was 9.6 % above all rays',
the Showcase's 1.4 %; without, 5 % and 0). A gobo's and a honeycomb's transmission and the mirror images' bounces
differ by the point as well: those spots take all their rays, the traced bounces too. So does the environment: its
samples differ by its brightness, and their weights against the diffuse and glossy rays by the densities.

Full renders: not taken. The first rays decide wrongly where a small occluder hides less than a quarter of the light,
which changes the image, and full renders keep theirs (the constraint).

Previews against all 16 rays, CPU time of the trace (medians of 9 alternating runs, 5 for the last four scenes), the
noise as in section 3:

| Preview      | Shadow rays                    | CPU    | Noise, 16 rays | first 4 |
|--------------|--------------------------------|--------|----------------|---------|
| Cornell box  | 11.92 to 7.99 M                | -7 %   | 5.73           | 6.02    |
| Lighting     | 15.01 to 9.17 M                | -11 %  | 1.31           | 1.33    |
| Showcase     | 12.52 to 7.92 M                | -5 %   | 7.31           | 7.31    |
| Spots        | 1.86 to 0.77 M                 | +3 %   | 1.94           | 1.94    |
| Light Shapes | 14.4 to 5.3 M                  | -10 %  | 3.40           | 3.88    |
| Form Lights  | 124 to 80 M object shadow rays | -11 %  | 5.33           | 5.65    |
| Neon         | 41.9 to 32.2 M                 | -8 %   | 10.64          | 10.65   |

(Spots: a render of 0.17 s, within the noise; Form Lights' wall time -26 %, Neon's -15 %.) The highlights' rays cost
the sphere and box lights of section 3 2 to 4 % of the time they had saved. Light Shapes pays most: its large lights
cast wide penumbrae, and where the first rays all miss a part of one, the hit takes 4 rays; its undenoised image per
CPU time is noisier than with all rays (variance times time 1.18). Its denoised preview is the same to the eye (3950
pixels by more than 2 of 255, at most 21). Spot Optics: 1.31 to 0.56 M shadow rays, 25 pixels differ by at most 1.

`SceneShaderTest::shapeLightsFirstRaysDecideWhereTheyAgreeWithoutAHighlight` (a disc and a box's form light: 4 rays
light as 16; a glossy floor takes all 16).

## 5. Denoiser

- Its taps in lanes: done (`DONE/simd-scalar-hot-paths.md`): 8 taps' weights per `exp`, the pass takes 35 to 38 %
  less (0.05 to 0.06 s of a preview).
- It weighs most where previews are fast already (20 % of the Lighting scene's).

### Resolution

The a-trous passes' and the variance estimate's loops over the rows give 4 rows at a time to the next free thread
(`schedule(dynamic, 4)`) instead of an equal share to each: the threads aren't alike (the i9-14900KF's efficiency
cores, the other processes), and at the end of each of the 5 passes the fast ones waited for the slow. Images
byte-identical. The pass in previews, medians of 9 alternating runs: 0.059 to 0.034 s (Cornell box), 0.065 to 0.039 s
(Lighting), 0.072 to 0.039 s (Showcase), its CPU time 0.98 to 0.58 s (Cornell box): 40 to 45 % less, 6 to 13 % of
the previews' wall time.

## 6. The object tests that remain

From the profile after the tests in world space (full renders, shares of the render; section 1 has the
method):

- The ray's way into the object's space is still 5 to 8 % (three products with the matrix, two square roots, two
  divisions per object the ray's box test lets through). An object placed without stretching (a rotation, a
  translation, one scale for all axes) needs no root and one division less: the direction's length and the reach
  scale by a constant. Within rounding, not byte-identical: compare the renders.
  Measured (2026-12-09, for placements whose axes keep one length and their right angles within 16 eps): 2 to 3 %
  less wall and CPU time in the previews of the Cornell box, Lighting, the Showcase, Neon and Procedural (medians
  of 11 alternating runs, 3 for the last two). The images differ by more than their last bit where a ray's other
  rounding decides what it hits: the Showcase's preview in 6080 pixels, 807 by more than 2 of 255 (up to 174: glass,
  mesh edges, the records' places), Materials in 58, Meshes in 51, the Cornell box in 11, ten scenes in none. Not
  taken: a new baseline for every scene for 2 %.
- `SceneObject`'s own part (the call, the copy of the hit record per test, the reach): 4 to 13 % (Lighting, whose
  planes most rays still reach). The form could write into the caller's record, or get the copy only on a hit.
- The shadow cache's occluder is tested twice where its try misses (86 % of the Cornell box's tries): by the try,
  then by the traversal that follows. Measured (2026-12-09, the traversal's leaf loop leaving the occluder out by a
  pointer in the hit record): no gain. CPU time of the previews +1 % (Cornell box), +1 % (Lighting), 0 % (Showcase),
  -5 % (Neon, 3 rounds), medians of 11 alternating runs, within their noise; images byte-identical. The box test
  made the second test cheap. Not taken.
- The scene tree itself (boxes, stack, leaf loops) is 16 to 24 %, a mesh's tree and facets 8 % (Cornell box) to 22 %
  (Showcase): `DONE/mesh-traversal-benchmark.md` has the meshes' own benchmark.

### Resolution

- `SceneObject`'s own part: measured (2026-12-09) with the form writing into the caller's hit record instead of the
  copy per test: CPU time of the previews -2 % (Cornell box), +2 % (Lighting), +2 % (Showcase), medians of 9
  alternating runs, images byte-identical. No gain: not taken.
- The scene tree: measured (2026-12-09) with leaves of one object (`DynamicKDTree::MaxLeafSize` 1 instead of 2): CPU
  time of the previews -3 % (Cornell box), -1 % (Lighting), -4 % (Showcase), medians of 9 alternating runs; node
  visits +4 % (Cornell box 58.4 to 60.7 M). The images change where two objects are hit at the same distance (the
  first one tested has the hit): along the Cornell box's edges where its walls meet, 97 pixels, 4 by more than 2 of
  255, up to 85; Lighting 96 pixels by at most 2; the Showcase none. Another object, not another rounding: full
  renders would change too (the constraint). Not taken. The meshes' trees have their own benchmark
  (`DONE/mesh-traversal-benchmark.md`).

## 7. The box lights' set-up per hit

`BoxLightFaces` (the faces a hit sees, clipped at its horizon, their form factors and the sample points) and
`sampleBoxLight` around it are 18 to 24 % of the Cornell box's renders (two box lights, at every hit, the diffuse
rays' included), 6 to 16 % of Lighting's and 5 to 6 % of the Showcase's, without their shadow rays. In lanes already
(`DONE/simd-scalar-hot-paths.md`): what is left is to do less of it. At the hits of diffuse rays (a third of the
Cornell box's samples belong to them) a cheaper estimate may do: the far-field form factor from a few faces away on,
or fewer faces. Changes the image there: compare the noise.

Measured 2026-12-09, by the full renders' samples: the `BoxLightFaces` constructor 12.9 % (Cornell box) and 10.3 %
(Lighting), `sampleBoxLight` itself 7.1 % and 2.7 %, `samplePoints` 2.9 % and 1.6 %. A bound before the faces are
built (the light too dim for the cutoff, or below the horizon) saves little: of a preview's calls

| Preview     | Calls  | No face seen | Dropped by the cutoff after building |
|-------------|--------|--------------|--------------------------------------|
| Cornell box | 7.21 M | 1.28 M       | 0.30 M                               |
| Lighting    | 0.98 M | 0.05 M       | 0.19 M                               |
| Showcase    | 1.99 M | 0.38 M       | 0.40 M                               |

so a conservative bound on the form factor would skip 4 % (Cornell box) to 20 % of the set-ups, about 1 % of a
render: not taken. What remains is the cheaper estimate at the hits of diffuse rays (6.32 M of the Cornell box's
calls), which changes the image.

### Resolution

Measured (2026-12-09): the `BoxLightFaces` constructor is 9 % of a Cornell box preview (13.7 % of a full render),
spread over its arithmetic (the corners, the clipping, the edges' `atan2`), all in lanes already. A cheaper estimate
at the hits of diffuse rays (a plain Monte Carlo estimate from points of the faces, without the clipping and the form
factor) would save about 3 % of a preview at most, and give up the exact form factor, which lights a wholly seen
light without noise (in previews from 4 rays, section 3): not taken.

## 8. Kept irradiance records: what they leave open

- A kept record keeps the radius of the view it was made in (at least 1.5 of that view's pixels, capped by that
  view's grid). After a move towards a surface its records are coarser than a new render's there. Not seen in the
  check scenes' sideways steps; to judge with a move into a corner, and if it shows: drop the kept records whose
  least radius is more than a few of the new view's pixels at their place.
- Other requests that leave the scene alone could keep the records too: a new window size, the exposure, the display
  mode, the field of view.
- The kept frames' images depend on the frames before them: nothing to compare byte by byte. The tests check the
  counters only.

### Resolution

- The move towards a surface: 24 steps forward into the Cornell box (`--camera-key=w --camera-moves=24`: the
  previews step by the W key), the last frame with the records kept (27368, 27190 of them from the frames before)
  against one rendered anew (5667): the same to the eye, the mean within 0.01 %, the differences the interpolation's
  blotches all over the image, 7871 pixels by more than 2 of 255, at most 28. The kept coarser records don't show:
  none dropped. 0.205 instead of 0.342 s.
- The other requests that leave the scene alone keep the records too (`RaytracerUI::triggerCameraPreview`): the
  window's R, E, G and H and a resize, the Config panel's field of view, exposure, display mode, tile size and Reset
  Camera, the explorer's camera. An edit of the scene or of a setting of the rendering starts anew.
- `RaytracerTest::aRenderWithKeptRecordsLooksLikeOneFromScratch`: a frame after a step of the camera with the records
  kept against one rendered anew, the mean within 2 %, the pixels' differences within 5 % of their sum, by fewer
  diffuse rays.

## Related backlog items

- `DONE/rendering-runtime-support-costs.md`: the small costs the first profile found (casts, heap, copies, hashing)
- `DONE/rendering-image-tiles.md`: the scheduling, `PassLoad` and `--pass-load`, the method for comparing builds
  (medians of alternating runs in one batch)
- `DONE/simd-scalar-hot-paths.md`, `DONE/simd-scalar-style-cleanups.md`: scalar chains in the shading and the
  denoiser, with the lesson of `sampleGGXNormal` (rewriting a dependent chain gains little, lanes of independent
  work do) and the measurements of the samples in lanes
- `DONE/rendering-distribution-noise.md`: the noise measurements for sampling changes
- `DONE/mesh-traversal-benchmark.md`: the traversal's own benchmark

## Commits

- `27cf6eb1` perf: a ray is tested against an object's box or plane before it is brought into the object's space
- `22856fea` perf: previews after a camera move keep the irradiance records
- `3310dafb` perf: previews stop an area light's shadow rays where the first ones agree
- `3340c96f` perf: the denoiser's row loops take 4 rows at a time to the next free thread
- `1b53108d` perf: previews stop the shadow rays of disc, tube, form and spot lights where the first ones agree
- `e28ba10c` perf(raytracerui): every change of the view keeps the irradiance records
