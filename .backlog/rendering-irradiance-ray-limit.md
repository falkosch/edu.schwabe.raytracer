# Irradiance records are too dark where few rays carry the light

## Motivation

Found while the records' clamp was measured (`DONE/rendering-irradiance-clamp.md`): in the Space Station scene, surfaces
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
  (`DONE/rendering-distribution-noise.md`, the smeared previews of 2026-11-24), and the station's soft spots no
  stronger than now (`DONE/rendering-irradiance-clamp/station-spots.jpg`).
- Images, noise and times of the check scenes, the station and Interior before and after.
