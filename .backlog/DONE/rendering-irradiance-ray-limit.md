# Irradiance records are too dark where few rays carry the light

## Motivation

Found while the records' clamp was measured (`rendering-irradiance-clamp.md`): in the Space Station scene, surfaces
that are lit indirectly alone come out about 10 % too dark with irradiance records. In its full render the panels show
the border between the pixels that take records (smooth, darker) and those that trace their own rays (grainy, brighter).

## Measurements

Renders with records against the same without (`--irradiance-caching=0`), both with `--full-render --diffuse-samples=32
--super-sampling=4 --adaptive-rounds=0` at 512 x 512: the light of the pixels, sorted by the reference's luminance into
fifths, clipped at white:

| Scene         | darkest fifth | 2nd      | 3rd      | 4th     | brightest |
|---------------|---------------|----------|----------|---------|-----------|
| Space Station | -3.1 %        | -14.8 %  | -12.7 %  | -11.2 % | -0.9 %    |
| Interior      | -0.6 %        | -2.7 %   | -1.8 %   | -1.5 %  | 0.0 %     |
| Cornell box   | -0.5 %        | -0.3 %   | -0.4 %   | -0.9 %  | -0.3 %    |

With the clamp as it was before: the station -2.6, -13.4, -11.2, -9.8 and -0.6 %, the others the same within 0.2. Light
Colors loses nearly all of the light in its black background, which is 0.0004 of white. The reference isn't free of
bias either: `glossyClamp` limits each of its rays.

## The likely cause, not verified

`RecordOutlierFactor` (`Raytracer.cpp`): a record limits each of its rays to 16 times their mean radiance, twice, so
that a rare bright path (a highlight or a caustic) doesn't spread over the record's area as a blotch. Light that comes
from a small bright part of the view, fewer than 1 in 16 of the rays, loses what is above the limit: in the station the
patch of sunlight on the ceiling, seen from the lower panels and the floor. The pixels' own rays don't have this limit.

## To try

None of these has been tried:

- First the cause: the station with the factor at 64 and without the limit.
- The limit by what is expected rather than by the record's own mean: `glossyClamp` alone, as for the pixels' rays.
- More rays for the records whose limit takes much of their light, instead of the limit.
- The light above the limit spread over the neighbouring records (as the denoiser does with single bright pixels, its
  `excess` layer), so that it isn't lost.

## Done when

- The station's fifths lie within 3 % of the reference, the other scenes' no worse than now.
- No blotches come back: the Cornell box with 1 diffuse ray, the glossy clamp off and the path regularization on
  (`rendering-distribution-noise.md`, the smeared previews of 2026-11-24), and the station's soft spots no
  stronger than now (`rendering-irradiance-clamp/station-spots.jpg`).
- Images, noise and times of the check scenes, the station and Interior before and after.

## Resolution (2026-12-27)

`RecordOutlierFactor` is 64 instead of 16: paths that at least 1 in 64 of a record's rays take stay whole. The cause was
the likely one. The fifths as above:

| Scene         | limit | darkest fifth | 2nd     | 3rd     | 4th     | brightest |
|---------------|-------|---------------|---------|---------|---------|-----------|
| Space Station | 16    | -3.1 %        | -14.8 % | -12.7 % | -11.2 % | -0.9 %    |
|               | 32    | +0.2 %        | -5.3 %  | -1.1 %  | -2.5 %  | -0.2 %    |
|               | 64    | +2.5 %        | +0.3 %  | +1.3 %  | -1.4 %  | -0.1 %    |
|               | none  | +3.3 %        | +1.5 %  | +1.6 %  | -1.3 %  | -0.1 %    |
| Cornell box   | 16    | -0.5 %        | -0.3 %  | -0.4 %  | -0.9 %  | -0.3 %    |
|               | 64    | 0.0 %         | +0.1 %  | +0.2 %  | -0.1 %  | -0.1 %    |
| Interior      | 16    | -0.6 %        | -2.7 %  | -1.8 %  | -1.5 %  | 0.0 %     |
|               | 32    | +3.2 %        | +0.4 %  | -0.3 %  | -0.8 %  | 0.0 %     |
|               | 64    | +5.9 %        | +1.1 %  | +0.3 %  | -0.6 %  | 0.0 %     |

Fifths by the reference's own luminance are biased: the pixels that its noise makes dark count as dark ones, so the
darkest fifth of any other render looks too bright. By the luminance of another render (the one before both changes):

| Scene         | limit | darkest fifth | 2nd     | 3rd     | 4th     | brightest |
|---------------|-------|---------------|---------|---------|---------|-----------|
| Space Station | 16    | -9.5 %        | -19.0 % | -14.3 % | -8.3 %  | -0.7 %    |
|               | 32    | -4.7 %        | -7.5 %  | -2.0 %  | -0.9 %  | -0.1 %    |
|               | 64    | -1.0 %        | -1.3 %  | 0.0 %   | 0.0 %   | 0.0 %     |
| Interior      | 16    | -6.3 %        | -3.8 %  | -2.1 %  | -1.0 %  | 0.0 %     |
|               | 32    | -2.5 %        | -0.7 %  | -0.5 %  | -0.3 %  | 0.0 %     |
|               | 64    | +0.6 %        | -0.1 %  | +0.1 %  | -0.1 %  | 0.0 %     |

- Blotches: the smeared setup of 2026-11-24 has the same noise with every limit, without one too (broad, 3 seeds: 0.62 to
  0.63 %): the path regularization takes those paths. Without it, limits of 64 and more show faint specks there on the
  ceiling and the walls (broad noise 0.85 % at 16, 0.93 at 32, 1.14 at 64, 1.26 without).
- Previews' broad noise, median, at 16 and 64: Space Station 3.34 and 3.23 %, Cornell box 0.74 and 0.91 %, Interior 2.14
  and 2.17 %, Halloween 1.23 and 1.26 %, Studio 0.17 and 0.31 %, Light Colors 0.01 and 0.06 %. The station's soft spots
  stay as they were.
- Rays, records and counters are the same, the times too within their noise: the station's full render 2151 and 2121 s of
  CPU time, Interior's 1415 and 1415 s.
- The border on the station's panels is gone (`rendering-irradiance-ray-limit/station-full-render.jpg`). In the Spot
  Projections scene, whose light comes from small bright images on the walls, the picture's mean rises by 5 of 255 (with
  the app's new defaults, 32 rays each, in the same comparison).

Tests: the 1402 raytracing tests, in single and double precision; none of them checks the limit itself.

### Left: shadows in the indirect light have teeth

The station's handrail and panel edges throw shadows in the light that comes from the patch of sunlight. In full renders
their edges are teeth of a record's width (`rendering-irradiance-ray-limit/indirect-shadows.jpg`). It takes two changes:
since the clamp counts how much of the view the neighbours fill (`rendering-irradiance-clamp.md`), records reach over
such an edge where the pixels traced their own rays before, and with the limit of 64 the patch's light, and so its
shadow, is there in full. Without records the edge is smooth. The gradients of the irradiance that that item names as not
tried would be a way, or a smaller radius where the rays' light comes from few directions.

## Commits

- `b55c4fec` docs(backlog): the item, with the clamp's
- `2e78c683` fix: each ray limited to 64 times the records' mean, not 16
