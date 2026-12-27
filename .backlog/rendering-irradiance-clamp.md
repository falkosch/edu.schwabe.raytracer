# Irradiance records leave holes beside small geometry

## Motivation

Found with the Space Station scene (`DONE/scene-catalog-review.md`, step 6): its corridor of panels with gaps and raised
frames takes 120 s of CPU time as a preview, and its full render has grain on the floor and the lower panels. 105 of the
130 s that it took before its dark parts became black are diffuse rays. On most of the panels the irradiance records
don't cover the pixels, not even at the finest grid of 4 pixels, so these trace up to 16 rays of their own.

## The cause

`IrradianceCache::clampByNeighbours` limits each record's radius by its neighbours', `R_i <= R_j + |x_i - x_j|` (Krivanek
et al. 2006), so that a record in a seam, whose rays pass through the other surface, can't spread: that light would leak
out of corners. The least radius is 1.5 pixels of validity, 15 pixels at the accuracy of 0.1. So around a record with the
least radius the others are valid by 1.5 pixels plus a tenth of their distance: they reach the finest grid's cap of 8
pixels only 65 pixels away. Where gaps, frames or edges lie closer together than that, nothing between them does.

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

| Variant                                           | Station CPU | Records | Grain              | Interior CPU | Records |
|---------------------------------------------------|-------------|---------|--------------------|--------------|---------|
| as it is                                          | 131 s       | 13411   | 8.1 / 7.0 / 19.0   | 87 to 89 s   | 10329   |
| no clamp                                          | 73 s        | 6633    | 5.9 / 2.6 / 13.6   | -            | -       |
| the cap per the cosine to the ray (grazing views) | 130 s       | 13411   | 8.1 / 7.0 / 19.0   | 88 s         | 10329   |
| neighbours behind the record's plane don't count  | 125 s       | 12895   | 7.4 / 6.2 / 16.0   | 84 s         | 9311    |
| the same, only further behind it (a slope of 0.1) | 128 s       | 13197   | 8.0 / 6.3 / 18.3   | -            | -       |

The fourth skips a neighbour whose direction from the record lies more than a slope of 0.02 below its tangent plane,
`dot(x_j - x_i, n_i) < -0.02 |x_i - x_j|`: what lies there can't be seen from the record. It is right by itself and took
5 % off both scenes, but isn't the main part. No leaks were looked for in any of them.

## To try

None of these has been tried:

- The clamp by what is really near: a neighbour's distance to its nearest hit in place of its harmonic mean, or without
  the least radius of 1.5 pixels, which makes a seam of a centimeter count as one of 15 pixels.
- The clamp only by neighbours whose small radius comes from geometry in front of the record's plane.
- Gradients of the irradiance (Ward and Heckbert 1992; Krivanek et al. 2005), which let records reach further at the
  same error.
- A grid of 2 pixels for the pixels that the one of 4 leaves open, or the records' interpolation as the estimate there
  and rays for the difference only.

## Done when

- The station's preview takes no more CPU time than the Interior scene's, and the grain on its panels is gone.
- No light leaks: the corners of the Cornell box and a room with a thin wall between light and dark against references
  without records (`--irradiance-caching=0`, many samples), `neighboursClampTheRadius` in `IrradianceCache_test`
  adjusted to what the clamp then says.
- Images, noise and times of the check scenes, Interior and Halloween before and after (paired runs): they all change.
