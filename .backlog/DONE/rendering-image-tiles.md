# Image tiles instead of ray packets

## Motivation

`RaytraceParameters::rayPacketSize` (`RAY_PACKET_SIZE` = 15 in `main.cpp`, the Config panel's "Ray Packet Size",
G/H) was meant to trace rays together for the CPU caches and the shadow cache. It doesn't, and changing it shows no
effect:

- A packet is already a tile of the image: (n + 1) / (super-sampling + 1) pixels per side (`RaytracerPackets`,
  `calculatePacketLengths`), 16 x 16 pixels in the fast preview, 5 x 5 at the full render's 3 x 3 sub-samples. Each
  packet is one iteration of the first round's OpenMP loop in `Raytracer::trace`.
- Nothing is packed: `constructPackedRaytracesList` fills a vector of `Raytrace`s (`PackedRaytrace`) per packet, then
  each one is traced alone. No ray shares a traversal with another.
- The shadow cache (`PerLightShadowCache` in `RaytracerCache`) belongs to the worker thread, not to the packet, and
  carries over from packet to packet: the packet size can't affect it.
- The first round schedules the packets `schedule(static, 1)`: round-robin, fixed in advance. On the i9-14900KF's
  8 performance and 16 efficiency cores (32 threads) and with tiles of uneven cost (glass, meshes, background), the
  slowest thread decides when the pass ends. The adaptive rounds already take `schedule(dynamic, 1)`.

Modern renderers hand screen tiles (buckets) to their workers instead. The setting becomes the tile size.

## Status (2026-11-30)

Steps 0 to 6 are implemented and measured, each with its result below, and the two points found under step 1 are
settled (the thread-count dependence fixed, the shadow cache measured and kept). The held camera key with slow
previews was judged good enough (2026-11-30): no further work on how slow renders feel; the render time itself is
`DONE/rendering-performance.md`. The two exact-comparison tests that fail in the `clang-release` build (below) are
`DONE/tests-clang-release-exact-comparisons.md`. The unmodified build against the result of steps 0 to 4, medians of 5
alternating runs in one batch (below-normal priority, no window), images byte-identical:

| Scene       | Preview          | Full render        |
|-------------|------------------|--------------------|
| Cornell box | 1.17 -> 0.97 s   | 21.27 -> 10.73 s   |
| Lighting    | 0.52 -> 0.43 s   | 3.46 -> 2.72 s     |
| Showcase    | 1.69 -> 0.99 s   | 25.36 -> 15.26 s   |

The full renders gain mostly from the process no longer being throttled to the efficiency cores (step 0), the
previews from the dynamic scheduling of tiles and records (step 2). First round: imbalance 1.00 to 1.01, tails of
1 to 34 ms (from 1.13 to 1.88 and 0.08 to 1.4 s); 25 to 26 cores busy by CPU time (from 11 to 20), all 32 logical
processors at 100 % in the per-core view.

Decided after the steps (2026-11-30, asked): the center-first rule of step 6 holds for fast previews only
(`RaytraceParameters::centerFirst`; a full render stops at once, also after a cancelled preview); the `Pass` lines
are logged only with `--pass-load` or the Config panel's Log Pass Load (`RaytraceBaseParameters::logPassLoad`: the
check renders of a change add the option); the process opts out of the power throttling always, not only without a
window.

Checked after the steps (2026-11-30):

- The other presets: `debug` builds and passes all five test suites (2770 tests); `clang-release` builds, and two
  tests fail in code this item doesn't touch, both exact comparisons: `rotateByQuarterTurnsIsExact`
  (vectorization, `m_f32_4x4`: "Expected 1, Actual 1", a last bit) and
  `allSkyFisheyeRadiusIsLinearInTheAngleToTheZenith` (raytracing, `environment_coordinates`: 0.499912 for 0.5).
  Not compared with a clang build of the commit before: `DONE/tests-clang-release-exact-comparisons.md`.
- In the window, 784 x 1141 pixels (Cornell box): the Metrics panel shows "Rendering: first round 48 %" while the
  full render runs and "Rendering: done" after it; the full render's tiles show at that size; a right-drag (camera
  rotation) with slow previews stops the first preview 3 ms after the next request, the following one shows the
  middle quarter of the rotated view over the dimmed old one before it stops, and the last one finishes.

## Verification of every change

Each step below is one change, verified on its own against the step before it, with all four:

- **Render result:** the three check renders (`cornell-box`, `lighting`, `showcase`, root `CLAUDE.md`) and their full
  renders (`--full-render`: this item asks for it, the tile size depends on the super-sampling so far) byte-identical
  to the step before. Sampling hashes pixel and sub-sample (`Raytrace::seed`), so no step may change a pixel; one that
  does has a bug.
- **Metrics:** the ray counters, the KD-tree counters and the irradiance records in `data/raytracer.log` identical to
  the step before, unless the step names the counters it changes and why (then the regression block in the root
  `CLAUDE.md` gets the new numbers).
- **Render time:** the `Duration` lines (preview and full render) of the three scenes, the median of 5 alternating
  runs (old, new, old, new, ...) in one batch, on a machine at rest (other load shifts them: compare only within a
  batch), the old build in a throwaway worktree with a short build directory.
- **CPU load:** how busy the threads are in each pass: per thread the time it works and the time it waits at the
  pass's end (instrumentation from step 0), the imbalance (the busiest thread's time over the mean), the tail (from
  the first thread waiting to the last one done), and the process's CPU time over the wall time of `trace()` (cores
  busy on average). For a longer view, the per-core load (`Get-Counter '\Processor(*)\% Processor Time'`) during a
  full render: performance and efficiency cores alike busy until the end.

Record each step's numbers in this file (a table per step: scene, preview and full render, time, imbalance, tail,
cores busy, counters changed), so that the next step compares against them.

## Steps

### 0. Instrumentation and baseline

- Per thread and pass (irradiance records per level, first round, adaptive rounds, denoising): the time in the pass's
  loop and the time waiting at its end, logged after the render with the thread count (min, mean, max and the tail
  per pass); the process CPU time (`GetProcessTimes`) over the wall time of `trace()`.
- The baseline of all four checks with the current code, for the three scenes, preview and full render.
- Verify: the instrumentation changes neither image nor counters; its own cost on the render time.

**Result (2026-11-30).** `PassLoad` (raytracing) logs a line per pass: `Pass first round: 0.6769s, 32 threads busy
0.35/0.49/0.68s (min/mean/max), imbalance 1.44, tail 0.36s, 20.4 cores busy (13.9s CPU)`; the loops are `nowait`
with an explicit barrier after the thread's time is taken. Images and preview counters identical to the unmodified
build, its cost within the noise (previews 1.40 / 0.70 / 1.73 s unmodified, 1.44 / 0.67 / 1.67 s instrumented).

Two findings beyond the plan:

- **Windows throttled the render to the efficiency cores.** A process without a foreground window (as with
  `--exit-after-render`, or the app behind another window) counts as background work: after about two seconds its
  32 threads crowded on the 16 efficiency cores at 100 %, the performance cores' 16 threads idled at about 20 %
  (per-core load, `Win32_PerfFormattedData_PerfOS_Processor`), 10 to 12 cores busy, at below-normal and normal
  priority alike. `main.cpp` now opts out (`keepFullExecutionSpeed`: `SetProcessInformation`,
  `ProcessPowerThrottling`, execution speed never throttled): all 32 at 100 %, about 22 cores busy by CPU time.
  Full renders: Cornell box 23.1 -> 12.7 s, Lighting 4.8 -> 3.9 s, Showcase 25.6 -> 16.0 s; previews end before
  the throttling starts (1.40 -> 1.42 s, 0.70 -> 0.67 s, 1.73 -> 1.52 s). Image and counters unchanged.
- **The full renders' counters already vary from run to run** (shadow rays, object shadow rays, KD-tree nodes, by
  some tens to thousands): the adaptive rounds are scheduled dynamically and each thread's shadow cache carries
  over. Previews (no adaptive rounds) are deterministic. Step 1 fixes it.

Baseline for the steps (instrumented, full execution speed; medians of 5 alternating runs, below-normal priority;
imbalance and tail of the first round, cores busy over `trace()`):

| Scene       | Render  | Time    | First round | Imbalance | Tail   | Cores busy |
|-------------|---------|---------|-------------|-----------|--------|------------|
| Cornell box | preview | 1.42 s  | 0.68 s      | 1.44      | 0.36 s | 20.4       |
| Cornell box | full    | 12.70 s | 5.17 s      | 1.17      | 1.39 s | 21.7       |
| Lighting    | preview | 0.67 s  | 0.26 s      | 1.23      | 0.11 s | 19.1       |
| Lighting    | full    | 3.86 s  | 2.26 s      | 1.15      | 0.64 s | 19.8       |
| Showcase    | preview | 1.52 s  | 1.02 s      | 1.82      | 0.73 s | 19.1       |
| Showcase    | full    | 15.96 s | 6.54 s      | 1.16      | 1.75 s | 22.6       |

The irradiance records (`schedule(static, 16)`) are as uneven: the finest level's imbalance is 1.37 / 1.41 / 1.43
in the previews (tails 0.17 / 0.06 / 0.11 s of 0.33 / 0.11 / 0.19 s), 1.16 to 1.18 in the full renders (Cornell
box: tail 0.63 s of 2.51 s); the coarse levels up to 3.6 (a few milliseconds). The adaptive rounds (dynamic) are
even: imbalance 1.00 to 1.03.

### 1. A fresh shadow cache per tile

- Reset `RaytracerCache::shadowCache` at the start of each packet (still `schedule(static, 1)`). Each tile then
  traces the same way whichever thread takes it, and the counters no longer depend on the thread count (today they
  do: a thread's cache comes from its previous packets).
- Expected: the image identical; the counters that the cache shortcuts change once (find out which: KD-tree nodes
  visited, object shadow rays, ...), all others identical; the render time about the same (one cold cache per tile).
- Verify also: the counters equal at 1, 8 and 32 threads (`OMP_NUM_THREADS`).

**Result (2026-11-30).** `RaytracerCache::resetShadowCache()` at the start of each tile in the first round and in
the adaptive rounds, and of each chunk of 16 irradiance records (`RecordsChunk`). Images byte-identical; the
counters of the full renders no longer vary over 5 runs. Changed counters (the cache's: scene shadow rays, object
shadow rays, KD-tree nodes; the showcase's root overlap misses), all others identical:

| Scene, render     | shadowRays              | objectShadowRays                     | kdTree nodesVisited       |
|-------------------|-------------------------|--------------------------------------|---------------------------|
| Cornell, preview  | 12154801 -> 12156413    | 13516718 -> 11633134                 | 26034803 -> 26036415      |
| Cornell, full     | ~148195200 -> 148209738 | 166077382 -> 140667361               | ~343114500 -> 343129016   |
| Lighting, preview | 15002187 -> 15005343    | 14015095 -> 8190916                  | 10232943 -> 10236099      |
| Lighting, full    | ~136370400 -> 136399958 | 142743124 -> 72669445                | ~92999300 -> 93028877     |
| Showcase, preview | 13231475 -> 13233171    | 13177142 -> 6728039                  | 89214220 -> 89045972      |
| Showcase, full    | ~181856200 -> 181871919 | 187961957 -> 115507041               | ~1822914000 -> 1820229806 |

The missed object shadow rays fall by the same numbers (the cache's hits stay: Cornell box preview 12046176 ->
10164204, Lighting 12701956 -> 6880933, Showcase 12834120 -> 6386713).

Render time unchanged within the noise (medians of 5, before -> after): 1.41 -> 1.35 s, 11.53 -> 11.26 s (Cornell
box preview, full), 0.53 -> 0.51 s, 3.17 -> 3.39 s (Lighting), 1.69 -> 1.65 s, 15.85 -> 15.98 s (Showcase);
imbalance, tail and cores busy as in the baseline (static scheduling still).

Thread counts: the Lighting scene's counters and image are identical at 1, 8 and 32 threads (preview) and at 8 and
32 (full). Cornell box and Showcase are not, and weren't before this step: their images and secondary rays differ
between 1, 8 and 32 threads in the unmodified build too (preview: 4386324 / 4386338 / 4386228 secondary rays in
the Cornell box). Both have meshes, Lighting has none: see the open point below.

Open points found here (not part of this item's steps):

- **Mesh scenes depend on the thread count.** Probably the mesh loading: `facets.cpp` sums the vertex normals in
  per-thread lists (`threadNormals`, `omp_get_max_threads`), the KD-tree balancer splits the geometry per thread
  (`KDTreeBalancer.cpp`): the order of the sums or of the leaves' geometry changes with the thread count. Find which,
  and make it independent (then the regression counters hold on any machine).

  **Fixed (2026-11-30).** It was the vertex normals: `computeNormals` summed each vertex's weighted facet normals in
  one list per thread and added the lists, so the order of the additions, and the normals' last bits, changed with
  the number of threads. Now the facets' weighted normals are computed in parallel and summed on one thread in the
  facets' order (the KD-tree balancer's per-thread lists keep the geometry's order: static chunks, merged by thread).
  Images and all counters of the three previews are identical at 1, 8 and 32 threads. The 32-thread images changed
  once, to what one thread rendered before: 478 pixels of the Cornell box (the glass teapot, by at most 17 of 255)
  and 3561 of the Showcase (the glass dragon and gold bunny, at most 110: single paths that flip), secondary rays
  4386228 -> 4386324 and 3475602 -> 3475369. The mesh loading isn't slower (the sums are 3 additions per facet).
- **The shadow cache mostly misses.** Its test of the last occluder hit in 9 % of its tries in the Lighting preview
  (1.3 of 14.0 million; 16 % of 8.2 million with the per-tile reset, the same 1.3 million hits), 11 % in the
  Cornell box, 3 % in the Showcase: each miss is an extra object test before the scene's any-hit query. Measure
  the render time without it, or with an entry dropped when it misses.

  **Measured (2026-11-30): the cache stays as it is.** Three variants in one batch, medians of 5 alternating runs,
  images byte-identical in all: the cache / no cache / an entry dropped when it misses. Cornell box 1.06 / 1.09 /
  1.08 s (preview) and 11.26 / 11.65 / 11.60 s (full); Lighting 0.49 / 0.51 / 0.48 s and 2.86 / 2.95 / 2.94 s;
  Showcase 1.03 / 1.05 / 1.09 s and 14.53 / 14.68 / 14.57 s. Without the cache every shadow ray goes through the
  scene's any-hit query (Cornell box, full: 166.1 instead of 148.2 million), which costs more than the cache's
  misses (143.7 million object tests, 17.9 million hits); dropping missed entries loses most of the hits (7.8
  million) for fewer tries (29.2 million). The differences are 1 to 3 %, at the edge of the noise, and no variant
  beats the cache.

### 2. Dynamic scheduling of the tiles

- The first round's loop over packets `schedule(dynamic, 1)`, as the adaptive rounds'. With step 1, the counters
  stay deterministic.
- Expected: image and counters identical to step 1; the imbalance and the tail of the first round shrink, the cores
  busy rise, the render time drops. Probably the largest gain of this item.
- Verify also: counters identical over 5 runs (no dependence on which thread takes which tile).

**Result (2026-11-30).** Two changes, measured one after the other in one batch (medians of 5 alternating runs):
(a) the first round's tiles `schedule(dynamic, 1)`; (b) beyond the plan, the irradiance records' chunks
`schedule(dynamic, RecordsChunk)` too (their baseline imbalance was as bad as the first round's, and step 1's reset
per chunk keeps them deterministic: the slots are written by index, a level sees only the coarser levels). Images
and counters identical to step 1 in all 5 runs of both.

| Scene, render     | Time: step 1, (a), (b) | First round: imbalance, tail  | Finest records: imbalance, tail |
|-------------------|------------------------|-------------------------------|---------------------------------|
| Cornell, preview  | 1.25, 1.14, 1.07 s     | 1.37, 0.30 s -> 1.02, 0.015 s | 1.27, 0.12 s -> 1.05, 0.017 s   |
| Cornell, full     | 11.20, 10.70, 10.47 s  | 1.13, 1.05 s -> 1.00, 0.006 s | 1.13, 0.61 s -> 1.00, 0.015 s   |
| Lighting, preview | 0.52, 0.49, 0.46 s     | 1.21, 0.08 s -> 1.01, 0.005 s | 1.41, 0.05 s -> 1.10, 0.008 s   |
| Lighting, full    | 3.00, 2.93, 2.89 s     | 1.13, 0.37 s -> 1.00, 0.002 s | 1.18, 0.19 s -> 1.01, 0.008 s   |
| Showcase, preview | 1.41, 1.04, 0.98 s     | 1.88, 0.69 s -> 1.01, 0.007 s | 1.40, 0.10 s -> 1.04, 0.005 s   |
| Showcase, full    | 14.78, 14.10, 13.59 s  | 1.12, 1.41 s -> 1.00, 0.003 s | 1.18, 0.37 s -> 1.00, 0.001 s   |

Cores busy over `trace()`, step 1 -> (b): 23.5 -> 24.1, 24.8 -> 25.7 (Cornell box preview, full), 23.5 -> 24.1,
25.0 -> 24.4 (Lighting), 19.2 -> 26.0, 24.2 -> 26.0 (Showcase).

The previews gain most (the Showcase's 30 %: its dragon and bunny tiles cost many times the background's); the
full renders 4 to 8 %. What is left of the imbalance: the adaptive rounds' tail in the Showcase (0.25 s of 6.4 s,
single expensive tiles at the end) and the coarse record levels (milliseconds).

### 3. Tile size in pixels

- The setting counts pixels per side, independent of the super-sampling: `rayPacketSize` -> `tileSize`,
  `RAY_PACKET_SIZE` -> `TILE_SIZE`, the Config panel's slider "Tile Size", G/H, `sources/raytracerui/CLAUDE.md`
  (constants table, keys), the root `CLAUDE.md`, the README.
- Measure 8, 16, 32 and 64 pixels (at 512 x 512: 4096 to 64 tiles for 32 threads), preview and full render; pick the
  default by the render time and the tail. The irradiance records (`schedule(static, 16)` over a level's pixels)
  stay as they are; measure their imbalance with the rest.
- Expected: image and counters identical (step 1's per-tile reset makes the counters depend on the tiles: a
  different tile size may change the cache-dependent counters; then name them and update the regression block).

**Result (2026-11-30).** `RaytraceParameters::tileSize` in pixels (at least 1), `TILE_SIZE`, `--tile-size=<n>` (new,
for these measurements), the Config panel's "Tile Size" (1 to 128), G/H halve and double it. With the tiles of
before (16 pixels in the preview, 5 in the full render) images and counters are identical to step 2. Every tile
size gives the same images; the shadow cache's counters change with it (below). Medians of 5 alternating runs:

| Scene, render        | 5 px (before) | 8 px    | 16 px             | 32 px   | 64 px   |
|----------------------|---------------|---------|-------------------|---------|---------|
| Cornell box, preview |               | 0.97 s  | 1.03 s (before)   | 1.03 s  | 1.09 s  |
| Cornell box, full    | 10.32 s       | 11.00 s | 10.55 s           | 11.53 s | 12.37 s |
| Lighting, preview    |               | 0.42 s  | 0.42 s (before)   | 0.44 s  | 0.47 s  |
| Lighting, full       | 2.60 s        | 2.64 s  | 2.65 s            | 2.75 s  | 3.03 s  |
| Showcase, preview    |               | 0.97 s  | 0.95 s (before)   | 1.09 s  | 1.50 s  |
| Showcase, full       | 13.80 s       | 13.72 s | 14.37 s           | 18.74 s | 32.49 s |

Tails (first round / adaptive rounds) of the full Showcase: 0.02 / 0.53 s at 8 pixels, 0.06 / 1.29 s at 16,
1.34 / 7.92 s at 32, 6.49 / 20.16 s at 64 (64 tiles for 32 threads: 6 cores busy in the adaptive rounds); the
previews' first round: imbalance 1.00 to 1.01 at 8, 1.01 to 1.03 at 16, 1.05 to 1.26 at 32, 1.20 to 2.06 at 64.
Small tiles win: the scheduling costs nothing measurable down to 5 pixels, large tiles leave threads idle at the
end. **`TILE_SIZE` = 8**: as fast as 16 in the previews, as fast as the old 5 in the full renders within the noise
(the Cornell box's 11.00 s has one slow batch: 10.35 to 11.16 s), the smallest tails.

Counters at 8 pixels against step 1 (the tiles of before), previews: Cornell box shadowRays 12156413 -> 12159050,
objectShadowRays 11633134 (10164204) -> 10908707 (9442414), nodesVisited 26036415 -> 26039052; Lighting 15005343 ->
15009532, 8190916 (6880933) -> 6868363 (5562569), 10236099 -> 10240288; Showcase 13233171 -> 13234858, 6728039
(6386713) -> 4714268 (4374629), 89045972 -> 88722881 (rootOverlapMisses 30066454 -> 29708182). The fewer pixels a
tile has, the fewer tries of the shadow cache, with the same hits.

### 4. Rays generated in the tile loop; `trace()` split by passes

- The first round generates each pixel's primary rays where it traces them: `constructPackedRaytracesList` and
  `PackedRaytrace` go, and with them an allocation per tile.
- `RaytracerPackets` is mostly the pixels' and sub-samples' ray geometry (camera plane, super-sampling steps,
  `setupRayOfSampleInPixel`, `samplePixel`): split it into that and the tiling (tile count, start and size of a
  tile), one type per file; `Camera_test.cpp` and `ScreenProjection_test.cpp` name it in comments.
- `Raytracer::trace()` into one function per pass (irradiance records, first round, adaptive rounds, denoising), the
  two pixel passes over one tile loop. The barriers between the passes stay: the record levels see only the coarser
  levels, the adaptive rounds need the neighbours' first-round spread.
- `workerLoop` stays as it is (it allocates the maps, runs the pending work, times `trace()`).
- Expected: image and counters identical, the render time the same or lower.

**Result (2026-11-30).** `RaytracerPackets` became `PixelRays` (the rays' geometry) and `ImageTiles` (count, start
and extent of a tile; `ImageTiles_test.cpp`); `PackedRaytrace` and `constructPackedRaytracesList` are gone.
`Raytracer::trace()` runs `traceIrradianceRecords`, `tracePixels` (one parallel region: `forEachTile` with
`traceFirstRound`, the barrier, `forEachTile` with `traceFurtherRounds` and `refinePixel`) and `denoise` over a
`Raytracer::Frame` (what the passes share). Images and counters identical to step 3 at 8 pixels in all 5 runs, the
render time the same (step 3 -> step 4, medians of 5): 0.98 -> 0.98 s, 10.31 -> 10.27 s (Cornell box), 0.43 ->
0.42 s, 2.69 -> 2.70 s (Lighting), 1.52 -> 1.52 s, 16.01 -> 14.32 s (Showcase; that batch ran under other load, both
slower than in step 3's). The five test suites pass (2759 tests).

### 5. Progressive display: the UI shows the tiles of the running render

- After each finished tile, the UI can update and show the partial result of the render that is still running: the
  tiles done so far over the previous image (or over black after a resize or a scene change).
- The worker hands the tiles over, the UI thread draws them: a notification per finished tile (or per few, throttled
  to the display's rate: at 16 pixels, 512 x 512 has 1024 tiles) marshalled like `WM_RENDER_COMPLETE`; the UI reads
  the image the worker still writes to, only the tiles reported as done.
- The tiles in the order of a spiral from the center, so that the middle of the image shows first.
- To decide: what the passes show. The first round's tiles are not denoised (the preview's denoiser runs over the
  whole image at the end) and not refined (the adaptive rounds come after every tile's first round): show the first
  round's tiles as they are, then the refined tiles, then the denoised image; and the exposure / view transform of a
  partial image the same as the finished one's.
- Verify: the finished render byte-identical with the same counters; the render time with and without the updates
  (their cost on the worker); the UI shows no torn or stale tiles; `--exit-after-render` unchanged (no window).

**Decisions (2026-11-30, asked).** Which renders show their tiles is decided by their render time, not by their
kind: a render does when the average of the last renders of its kind (fast previews, full renders) exceeds 0.5 s.
The unfinished tiles show the image shown before at 80 % of its brightness (first 90 %, too subtle in the window).
The pass and its share done show in the Metrics panel only, nothing over the image. A slow preview shows its raw
tiles before the denoised image (asked again after seeing it: kept). Cancelling stays a step of its own (step 6).

**Result (2026-11-30).**

- Raytracer: the tiles go to the threads in the order of a spiral from the center tile (`ImageTiles::spiralTile`).
  `RenderProgress` (one per run, `Raytracer::getProgress()`) holds the pass, the share of its items done (records,
  tiles) and per tile how often it was rendered (once by the first round, again when the further rounds refine
  it), counted after the tile's pixels are written. The worker notifies nobody: an atomic increment per tile and
  record.
- UI: `RenderDurations` averages the render times per kind (each render weighs half as much as the one after it;
  without a render of the kind a full render counts as slow, a preview doesn't). A timer (`PROGRESS_TIMER_ID`, 30
  times a second, from a render's request until the run requested last is done; none for a hidden window) looks
  at the progress: for the run requested last, if it shows its tiles, `showRenderedTiles` sets up the image shown
  before, stretched and dimmed (`UNFINISHED_DIM` = 0.8), tone-maps the tiles rendered or refined since the last
  look as the finished image will show them (exposure, AgX) and uploads the rectangle they span
  (`glTexSubImage2D`). Only the image view (not the timing or depth map). The denoiser's pass shows nothing new;
  the finished image replaces the texture as before. A finished stale render that replaces the texture meanwhile
  makes the running one set its tiles up again over it. The Metrics panel shows "Rendering: first round 43 %".
- Seen in the window (screenshots of a run with Enter after the preview, and of a slow preview): the preview dims
  while the records are traced, the full render's tiles then grow as a square from the center over it, the further
  rounds refine them in place; a slow preview (Showcase, 0.9 s) shows its undenoised tiles, speckles included,
  before the denoised image replaces them. No torn tiles in the captures. Not tried: camera moves during a
  progressive render (stale runs), other resolutions than 512 x 512, the Metrics line (the panel was collapsed).
- Image and counters byte-identical to step 4 in 5 runs (the spiral order changes neither, each tile having its own
  shadow cache), and the render time the same: 1.00 -> 1.01 s, 10.77 -> 10.85 s (Cornell box preview, full), 0.46
  -> 0.45 s, 2.82 -> 2.81 s (Lighting), 0.99 -> 1.00 s, 15.01 -> 14.26 s (Showcase). The Showcase's adaptive
  rounds lose their tail with the spiral (0.58 -> 0.08 s, imbalance 1.06 -> 1.01): its expensive tiles lie in the
  middle and no longer come last. With the window and the tile updates the full Cornell box took 9.58 s, no
  slower than without a window. `--exit-after-render` starts no timer. The five test suites pass (2767 tests:
  `RenderProgress_test`, `RenderDurations_test`, the spiral in `ImageTiles_test`).

### 6. Cancelling

- Check the run id between tiles: a render that a newer request (a camera move) makes stale stops at the next tile
  instead of finishing. The worker then starts the new one; `running.state` already marks a stale result.
- Verify: an uncancelled render byte-identical with the same counters; the time from a camera move to the start of
  the new render; with step 5, no tiles of the cancelled render over the new one.

**Decisions (2026-11-30, asked).** Cancelling every stale render would freeze the view while a camera key is held (a
request every 16 ms: no preview would ever finish). So a newer request cancels only the slow renders, by step 5's
criterion (the kind's average over 0.5 s): quick previews finish and show as before, slow previews and full renders
stop, and the view then updates when the movement stops. After a cancel the window stays as it is (the cancelled
render's tiles over the dimmed image) until the next render replaces it.

**Result (2026-11-30).**

- `RaytraceParameters::cancellable`: a newer request (`Raytracer::trigger`) stops the render at its next tile or
  irradiance record (`Raytracer::Frame::cancelled()` compares the run with the newest requested one; the loops'
  remaining iterations do nothing), the passes after it are left, `trace()` returns false, and the worker neither
  times it as a render nor hands it to the observer: an unfinished image is never shown or saved. The log says
  `Raytrace 2 cancelled after 2.550503s, 0.007875s after the newer request`. The UI sets the flag with the same
  `RenderDurations::expectsSlowRender` that makes a render progressive; cancelled renders don't count in the
  averages.
- Time to react, in the window (Cornell box, Enter, another request 2.5 s into the full render, in its records
  pass): cancelled 7.9 ms after the request, the next render started 3 ms later (11 ms from the key to the new
  render; before, the rest of the full render, here about 7 s). The preview then rendered and showed as usual.
- Uncancelled renders: images and counters byte-identical to step 5 in 3 runs, the render time the same (step 5
  -> step 6, medians of 3): 1.07 -> 1.04 s, 11.05 -> 10.89 s (Cornell box preview, full), 0.45 -> 0.48 s, 2.85 ->
  2.92 s (Lighting), 1.00 -> 0.99 s, 13.62 -> 13.58 s (Showcase).
- Tests (`Raytracer_test`): a newer request stops a cancellable render (the observer gets only the second run), a
  render that isn't cancellable finishes before the newer one (both delivered). The five suites pass (2769 tests).
- Not tried by hand: holding a camera key in a scene whose previews are slow (the view should stay, dimmed, and
  update when the key is released), and whether that feels better than slow previews that finish.

**Defect found by trying it (2026-11-30), fixed.** A cancelled render's tiles vanished: the next render set its
backdrop up from the last finished image, so that after a camera move the old view came back as if nothing had
moved. Now the window keeps what it shows as `mergedImage` (not dimmed: the last finished image with the tiles of
running and cancelled renders over it); the next render that shows its tiles starts over it, dimmed, and a finished
image replaces it. Seen in the window: a full render cancelled 3.1 s into its first round keeps its tiles under the
following preview's.

A render cancelled before its first tile (in the records pass, about the first 40 % of a render) adds nothing to
the merged image. With slow previews and a held camera key (a request every 16 ms) every preview was cancelled that
early, and the view stood still until the key was released.

**Decision (2026-11-30, asked): the center first.** A render that follows a cancelled one can't be stopped before
it rendered a quarter of its tiles (`ProtectedTilesShare`: the first of the spiral, the middle of the image); a
single cancel stays immediate. The window shows the tiles of every slow render now, also of one that a newer
request waits behind (`RenderProgress::cancellable()` instead of the run requested last). Result: with the A key
held in the Cornell box (log of a run in the window), the first render stopped 3 ms after the newer request, the
next ones ran 0.53 and 0.35 s (records and the middle quarter of the tiles) before they stopped, 8 to 24 ms after
that share was done. `Raytracer_test`: of three requests in a row the second renders at least a quarter of its
tiles and not all, only the third is delivered. Uncancelled renders byte-identical with the same counters and
times. The five test suites pass (2770 tests). Seen in the window (W held in the Cornell box, captures every few
100 ms): the middle square of the view shows the new position, raw tiles first, about twice a second, while the
rest keeps the old view, dimmed: a picture in a picture until the key is released and a preview finishes.

## Not worth it

Real SIMD ray packets (4 or 8 coherent rays through the KD-tree at once, Wald et al. 2001): in the Cornell box,
262144 of about 17 million rays are primary rays (2026-11-30: secondary 4.4 M, shadow 12.2 M); the incoherent
shadow and diffuse rays dominate, and the SIMD already works within one ray (`FacetBlockTest`, eight facets at once;
the eight-wide KD-tree traversal).

## Related backlog items

- `DONE/rendering-performance.md`: where the render time goes now, and the candidates to cut it
- `DONE/tests-clang-release-exact-comparisons.md`: the two tests that fail in the `clang-release` build
- `DONE/rendering-diffuse-interreflection.md`: the irradiance cache's levels and the adaptive rounds
- `DONE/mesh-traversal-benchmark.md`: the method for comparing render variants and their noise

## Commits

- `159387e` fix(raytracing): sum the vertex normals independently of the thread count
- `d862e42` feat: render in image tiles on all cores, with progress and cancelling
- `78d50b3` feat(raytracerui): show a slow render's tiles while it runs, cancel stale ones
