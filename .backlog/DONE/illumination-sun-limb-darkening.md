# The sun's disc is darker and redder at its rim

## Motivation

The sun's disc is drawn evenly bright. The real one falls off towards its rim, more so in blue: its middle is 1.37 times
as bright as the mean at 400 nm and 1.19 times at 680 nm, and at the very rim 12 and 36 % of the middle are left. It
shows wherever the disc covers more than a few pixels: a low sun through haze, a sun seen from near by, a large sun in a
scene without air, eclipses.

The data is compiled in already (`HosekWilkieLimbDarkening`, a polynomial per band). Only its mean over the disc is used
(`meanLimbDarkening`).

## Steps

1. `SpectralContext::discRadiance` gets the direction's place on the disc: multiply by the polynomial over its mean at
   the pixel's 8 wavelengths. The mean light of the disc, and with it all shadow rays' light, stays the same.
2. The same curve for a sun that the camera sees without air, and for other suns. A star of another temperature has
   another curve: take the sun's for all, and say so.
3. Try it once in the soft shadows: a shadow ray to the disc's rim brings less. Expected 2 to 3 % in the penumbra, so
   probably not worth a second lookup. An eclipse's crescent is the case to look at.

## Done when

- The visible disc's mean is unchanged within 0.5 %, and its profile matches the polynomial at five radii.
- Outdoors, Alien Sky and the Space Station with their suns in view: pictures before and after. The time doesn't change.

### Resolution

- A sky's suns, with and without air, are `LightInfo::limbDarkened`: `SpectralContext::discRadiance` multiplies the
  disc's mean radiance by the polynomial at the direction's place on the disc, per wavelength, over its mean over the
  disc's solid angle (`HosekWilkieSky::limbDarkening`: also exact for a large disc). The Sun's curve for every star. A
  scene's own directional light with a disc and a thermal camera's sun stay even.
- A direction lies in a disc by its chord to the middle (`Disc::chordSquared`): by the cosine of the angle, in single
  precision, the disc was up to 1 % too large or small, and the darkened disc's sum 0.2 to 0.6 % below the even one's.
- Close-ups of the suns (copies of the scenes aimed at them, a field of view of 1 to 1.5 degrees, scene-referred
  images): the disc's sum 1.0006 (Outdoors), 1.0003 (Alien Sky), 1.0000 (Space Station, whose sun has the brightness 0
  in the scene: 1 in the copy) and 0.9998 (Alien Sky's sun at ten times its radius) of the even disc's; the profile
  at 0, 0.25, 0.5, 0.75 and 0.95 of the radius 1.25, 1.23, 1.16, 1.01 and 0.71 of the mean in green, 1.33 to 0.63 in
  blue, 1.21 to 0.75 in red. `SkyShader_test` checks the mean within 0.5 % (a sun of 0.25 and one of 20 degrees) and
  the profile at five radii against the polynomial at 400 and 600 nm.
- The scenes as they are don't have their suns in view (Alien Sky's orange sun is below the horizon): Cornell box,
  Light Colors, Studio, Outdoors, Alien Sky and the Space Station render the same bytes with the same counters, in the
  same CPU time (15.0 to 15.4 s for 14.8, 9.2 to 9.9 for 9.6, 18.6 to 21.4 for 18.5, 32.0 to 36.9 for 31.3, 30.0 to
  31.1 for 30.2, 252 for 254, on a busy machine).
- Step 3, tried: the cone's shadow rays weighed by the darkening at their points, over the weights' sum (without that
  an unshadowed hit has the weights' noise, 0.8 % on 77 % of the pixels). Outdoors, undenoised: 4 % of the pixels
  differ, by 1.5 % on average, 107 by more than 5 %, at most 5 of 255. Not built in.
- An eclipse is where it counts: the crescent is the disc's rim, so by its area it has too much light (a moon as large
  as the sun, 0.5 radii apart: 0.89 of the area's share at 560 nm; 0.1 apart: 0.66, 0.52 at 400 nm and 0.72 at 680).
  The scene model's shown share of a sun (`shownShare`, 256 points of the disc) weighs each point by the darkening at
  560 nm: the light and the crescent that shows agree. One share for all wavelengths: the crescent's light isn't
  redder than the sun's. The suns' share for a moon or a planet (`shareForBody`, `BodyShadow`) is still the area's.

## Sources

- Hosek and Wilkie 2013, "Adding a Solar-Radiance Function to the Hosek-Wilkie Skylight Model": the data in the code

## Related backlog items

- `DONE/illumination-environment-light.md`: the sun's mean, and why
- `DONE/illumination-camera-lens.md`: the other thing that makes a visible sun look real

## Key files

- `sources/raytracing/src/raytracing/shading/SpectralContext.cpp` (`discRadiance`), `Raytracer.cpp` (its call)
- `sources/raytracing/src/raytracing/shading/sky/HosekWilkieSky.cpp`, `hosek_wilkie_data.cpp`

## Commits

- `e143255a` feat(raytracing): the suns' discs are limb darkened, an eclipse's crescent by its light
