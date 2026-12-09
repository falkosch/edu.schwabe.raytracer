# Render time: where it goes and what to cut (done parts)

Carved out of `.backlog/rendering-performance.md`. The candidates that the profile ranks stay open there: the object
tests that remain, the box lights' set-up per hit, fewer shadow rays in previews, what the kept irradiance records
leave open.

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
`rendering-runtime-support-costs.md` (our own, over `dbghelp`: `SuspendThread`, `StackWalkEx`, inline frames), with
two changes for renders of half a second. It stops the process while the symbols load (`NtSuspendProcess`; the first
version loaded them while the preview ran and saw 15 samples of it), and it keeps the stacks as addresses and names
them after the process has ended. Each sample's whole stack is written out, and a script attributes a sample to the
first frame from the leaf up that matches a list of functions: shares that add up to 100 %, where the switched-off
features of the open file's table overlap. The release build with `/Z7` and `/DEBUG` (the flags patched into a
throwaway build directory's `build.ninja`). A stack walk of 32 threads takes about 60 ms, so a preview gives about 55
samples of working threads: 60 previews and 3 full renders per scene, 800 to 3700 samples each.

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
adaptive rounds take 26 / 1 / 43 %. (Lighting's previews gave too few samples of its records pass: the pass table of
the open file has it at 0.08 of 0.48 s. A full render's run renders a preview first: the denoiser's samples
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
`rendering-runtime-support-costs.md`.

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

## Commits

- `27cf6eb1` perf: a ray is tested against an object's box or plane before it is brought into the object's space
- `22856fea` perf: previews after a camera move keep the irradiance records
- `3310dafb` perf: previews stop an area light's shadow rays where the first ones agree
