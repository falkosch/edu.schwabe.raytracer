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

## Sources

- Hosek and Wilkie 2013, "Adding a Solar-Radiance Function to the Hosek-Wilkie Skylight Model": the data in the code

## Related backlog items

- `DONE/illumination-environment-light.md`: the sun's mean, and why
- `DONE/illumination-camera-lens.md`: the other thing that makes a visible sun look real

## Key files

- `sources/raytracing/src/raytracing/shading/SpectralContext.cpp` (`discRadiance`), `Raytracer.cpp` (its call)
- `sources/raytracing/src/raytracing/shading/sky/HosekWilkieSky.cpp`, `hosek_wilkie_data.cpp`
