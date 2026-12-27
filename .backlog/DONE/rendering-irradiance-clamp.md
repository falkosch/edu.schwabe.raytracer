# Irradiance records leave holes beside small geometry

## Motivation

Found with the Space Station scene (`DONE/scene-catalog-review.md`, step 6): its corridor of panels with gaps and raised
frames takes 120 s of CPU time as a preview, and its full render has grain on the floor and the lower panels. 105 of the
130 s that it took before its dark parts became black are diffuse rays. On most of the panels the irradiance records
don't cover the pixels, not even at the finest grid of 4 pixels, so these trace up to 16 rays of their own.

## The cause

`IrradianceCache::clampByNeighbours` limits each record's radius by its neighbours', `R_i <= R_j + |x_i - x_j|`
(Krivanek et al. 2006), so that a record in a seam, whose rays pass through the other surface, can't spread: that light
would leak out of corners. The least radius is 1.5 pixels of validity, 15 pixels at the accuracy of 0.1. So around a
record with the least radius the others are valid by 1.5 pixels plus a tenth of their distance: they reach the finest
grid's cap of 8 pixels only 65 pixels away. Where gaps, frames or edges lie closer together than that, nothing between
them does.

The station's records at its preview (512 x 512), those on the panels' wide faces:

|                                       | Median radius | Share of the cap (mean) | Below half of the cap |
|---------------------------------------|---------------|-------------------------|-----------------------|
| not clamped                           | 0.96          | 0.66                    | 39 %                  |
| clamped                               | 0.25          | 0.28                    | 91 %                  |
| clamped, no records on gaps           | 0.26          | 0.28                    | 90 %                  |
| ... nor on frames, edges, lamp trays  | 0.28          | 0.31                    | 87 %                  |

The small radii aren't only in the gaps: the panels' own records beside a frame that rises 2.8 cm have them too.

## What was tried

Previews without denoising, single runs on a busy machine; the grain is the root mean square of what a Gaussian of 2
pixels takes away, of 255, on a lower left panel, a lower right one and the floor:

| Variant                                           | Station CPU | Records | Grain            | Interior    | Records |
|---------------------------------------------------|-------------|---------|------------------|-------------|---------|
| as it is                                          | 131 s       | 13411   | 8.1 / 7.0 / 19.0 | 87 to 89 s  | 10329   |
| no clamp                                          | 73 s        | 6633    | 5.9 / 2.6 / 13.6 | -           | -       |
| the cap per the cosine to the ray (grazing views) | 130 s       | 13411   | 8.1 / 7.0 / 19.0 | 88 s        | 10329   |
| neighbours behind the record's plane don't count  | 125 s       | 12895   | 7.4 / 6.2 / 16.0 | 84 s        | 9311    |
| the same, only further behind it (a slope of 0.1) | 128 s       | 13197   | 8.0 / 6.3 / 18.3 | -           | -       |

The fourth skips a neighbour whose direction from the record lies more than a slope of 0.02 below its tangent plane,
`dot(x_j - x_i, n_i) < -0.02 |x_i - x_j|`: what lies there can't be seen from the record. It is right by itself and took
5 % off both scenes, but isn't the main part. No leaks were looked for in any of them.

## Resolution

2026-12-27. Of the list to try, the clamp without the least radius, with a bound that knows how much of the view the
near geometry fills:

`R_i <= (R_j + d) (1 + d / R_j)`, d = |x_i - x_j|

Krivanek et al. derive `R_i <= R_j + d` for the distance to the nearest surface ("fully justified when using the minimum
ray length"), and take it for the harmonic mean as a heuristic. The harmonic mean also tells how much of the view the
near surface fills: all of it at the record j, R_j away, and about `R_j / (R_j + d)` of it seen from the record i (an
edge's share). Close to j both bounds are the same; 5 R_j away the new one is 6 times as large. R_j is the neighbour's
own radius (`IrradianceRecord::radius`), not the clamped one (`clampedRadius`) and without the least radius
(`minRadius`): 89 % of the records that clamped the panels' had the least radius, and lay about 11 pixels away.

What was tried, the station's preview without denoising (single runs, busy machine, the state before 110 to 113 s and
10599 records):

| Variant                                                             | CPU          | Records       |
|---------------------------------------------------------------------|--------------|---------------|
| the paper's bound, only within 8 to 1 times the neighbour's radius  | 111 to 103 s | 10525 to 8919 |
| the finest level again after the clamp, for the pixels it uncovered | 114 s        | 11037         |
| ... on a grid of 2 pixels                                           | 243 s        | 33733         |
| the rays' distances at least 5 or 15 pixels in the mean             | 110, 95 s    | 10448, 8981   |
| `(R_j + d) (1 + d / R_j)^p`, p = 1 (**taken**)                      | 89 s         | 7371          |
| ... p = 2, p = 3                                                    | 77, 71 s     | 5746, 4979    |
| ... p = 1 to 3 without the neighbours behind the record's plane     | 85 to 67 s   | 6783 to 4839  |

(The first took the clamped radii of the coarser levels on to the next, which passes a small radius on beyond its
range; its numbers are the better for it.)

### Leaks

`rendering-irradiance-clamp/leaks.json`: a bright and a dark room, the wall between them 8 mm thick and 4 mm above the
floor, with steps, a sill, frames and tiles. The error of renders with records (`--full-render --diffuse-samples=32
--super-sampling=4 --adaptive-rounds=0`) against one with `--irradiance-caching=0`, blurred by 2 pixels; the 99th
percentile:

| Region                     | before | p = 1 | p = 2 | p = 3 | p = 1, not behind |
|----------------------------|--------|-------|-------|-------|-------------------|
| dark floor beside the wall | 1 %    | 1 %   | 1 %   | 4 %   | 6 %               |
| dark back wall             | 4 %    | 4 %   | 4 %   | 5 %   | 7 %               |
| sill and frames            | 1 %    | 1 %   | 3 %   | 9 %   | 12 %              |
| lit ceiling                | 1 %    | 4 %   | 4 %   | 4 %   | 4 %               |

So leaving out the neighbours behind the plane isn't right by itself, as the section above has it: it lets light
through. With p = 2 a halo of up to 16 % lies along the ceiling light's rim, with p = 1 none. The ceiling's error with
p = 1 are bands, at most 5 %: wide records blended without a gradient, as there were before where records are wide.

### Times

Previews as the app renders them, 4 alternating rounds of both builds, medians and the mean ratio:

| Scene         | CPU before | after   | Ratio             | Records        | Secondary rays     |
|---------------|------------|---------|-------------------|----------------|--------------------|
| Cornell box   | 13.8 s     | 7.9 s   | 0.562 +- 0.025    | 9145 -> 6488   | 4342489 -> 3018065 |
| Light Colors  | 7.7 s      | 6.0 s   | 0.785 +- 0.024    | 6700 -> 5685   | 2277526 -> 1936178 |
| Studio        | 15.2 s     | 9.8 s   | 0.652 +- 0.010    | 4371 -> 2647   | 3526689 -> 2720540 |
| Space Station | 118.6 s    | 91.4 s  | 0.770 +- 0.002    | 10599 -> 7371  | 7171917 -> 5242279 |
| Interior      | 94.4 s     | 71.3 s  | 0.753 +- 0.011    | 10330 -> 6623  | 6085015 -> 4610600 |
| Halloween     | 132.6 s    | 106.8 s | 0.804 +- 0.005    | 12834 -> 9751  | 6100502 -> 4766340 |

Full renders as the app's, two seeds each: Space Station 2612 to 2087 s, Cornell box 167 to 78 s.

### Noise

The deviation between seeds (3 for previews, 2 for full renders) per the mean, the median over the image; "broad" is
blurred by 3 pixels, what the denoiser leaves:

| Image                                  | before | after  |
|----------------------------------------|--------|--------|
| Space Station, preview, broad          | 2.69 % | 3.34 % |
| Cornell box, preview, broad            | 0.64 % | 0.74 % |
| Halloween, preview, broad              | 1.09 % | 1.23 % |
| Interior, preview, broad               | 2.14 % | 2.14 % |
| Studio, preview, broad                 | 0.19 % | 0.17 % |
| Space Station, full render, broad      | 0.74 % | 0.83 % |
| Space Station, full render, per pixel  | 5.60 % | 5.02 % |
| Cornell box, full render, broad        | 0.16 % | 0.17 % |
| Cornell box, full render, per pixel    | 0.61 % | 0.51 % |

On the station's two lower panels and its floor the broad noise of previews rises from 3 to 4 % to 6 to 8 % (the root
mean square): fewer records carry the light there, and each one's own noise shows as a soft spot
(`rendering-irradiance-clamp/station-spots.jpg`, `station-preview.jpg`; the full render, `station-full-render.jpg`, has
none; `previews.jpg` the Cornell box, Studio and Halloween). The user took the rule with these spots and bands.

### What "Done when" asked for and isn't reached

- The station's preview takes less than Interior's did (94 s), but not less than Interior's takes now (71 s).
- Some of the grain is left: the floor's and the panels' beside the frames.
- Surfaces lit indirectly alone are about 10 % too dark in the station, before and after: not the clamp, see
  `../rendering-irradiance-ray-limit.md`.

Tests: `neighboursClampTheRadius`, `aLaterFramesRecordClampsTheEarlierOnes` (adjusted), `aGapBoundsOnlyWhatIsBesideIt`
(new) in `IrradianceCache_test`.

## Not tried

- Gradients of the irradiance (Ward and Heckbert 1992; Krivanek et al. 2005): they would take the bands, and let
  records reach further at the same error.
- The records' interpolation as the estimate where the grid of 4 leaves pixels open, and rays for the difference only.

## Commits

- `e293bc5d` docs(backlog): the irradiance records' holes beside small geometry as an item of their own: what the clamp
  by the neighbours costs the space station, what was tried
- `65550a81` feat: irradiance records reach further beside small geometry: the neighbours' clamp counts how much of the
  view that geometry fills; previews take 20 to 44 % less CPU time
