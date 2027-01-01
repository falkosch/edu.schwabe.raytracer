# A camera with a real lens: depth of field, and the stars around bright lights

## Motivation

The camera is a pinhole: everything is sharp from the lens to the horizon, and the sun is a clean white disc. A real
lens has an opening, and both things that make a picture look photographed come from it: what isn't in focus blurs into
discs of the opening's shape, and light that passes its edge is bent, which draws rays and a glow around the sun, lamps
and their reflections. One physical cause, the aperture, gives both.

## Part 1: depth of field

- **Controls by cause:** the f-number, the focus distance, the sensor's width (36 mm by default) and the number of
  aperture blades. The field of view and the sensor's width give the focal length, that and the f-number the opening.
  `unitsPerMeter` turns it into the scene's units.
- **Focus:** on the look-at point by default, or by a click on an object (the pass index map and the depths are there).
- **Off** is the default and costs nothing. Every existing scene stays as it is, byte for byte.
- **Rays** (Cook 1986, 5.2): the point in focus along the pinhole's ray, then a ray to it from a point on the opening.
  The opening's points come from the sample sequence, warped to the blades' polygon by a map without jumps
  (`rendering-sample-patterns.md`, step 1). They must not go in step with the place in the pixel.

What takes care:

- **Previews have one ray per pixel.** A strongly blurred background is then nothing but noise, and the denoiser's
  guides (normals, depths, albedos) are as noisy as the image. Try: more rays only for pixels whose first hit lies out
  of focus, by the size of its blur. If that is too slow, previews show the pinhole's image with a note.
- **The ray cones** that filter textures start at a point today. Out of focus they have the lens' width, which also
  makes their lookups cheaper.
- **Irradiance records** lie where the pinhole looks. The lens sees a little around corners: such hits trace their own
  rays, as uncovered ones do now.
- Outlines, picking, fog and clouds by the camera's ray: they stay with the pinhole.
- An adaptive round is worth most here: blurred bright spots are the noisiest thing a lens makes.

## Part 2: the light that the opening's edge bends

For an image of 512 pixels over 45 degrees, at 550 nm (calculated from the Airy pattern's envelope):

| Opening | light beyond 1 pixel | beyond 10 pixels | beyond 100 pixels |
|---------|----------------------|------------------|-------------------|
| 2 mm    | 3.6 %                | 0.36 %           | 0.036 %           |
| 5 mm    | 1.5 %                | 0.15 %           | 0.015 %           |
| 25 mm   | 0.3 %                | 0.03 %           | 0.003 %           |

So it only shows around things far brighter than white: with 5 mm, a lamp whose pixels add up to 4000 times white adds
1 % of white at 10 pixels. The sun, its reflections, lasers and welding arcs do that; a desk lamp doesn't. That is right
so, and no knob should exaggerate it: a smaller opening makes it larger, as on a real camera.

- **By a filter over the finished image**, before the tone curve: the pattern that the opening's shape gives, from the
  Fourier transform of the polygon, its size growing with the wavelength (red reaches further than violet). Six blades
  give six rays, seven give fourteen. `HaloKernel` does the like for the image intensifier in 3 to 5 ms.
- It needs the image per wavelength band, not only XYZ. `--save-spectral` keeps 8 bins already. Or compute the pattern's
  XYZ weights for white light and accept a small error for coloured lamps. Compare both once.
- **The check:** Freniere et al. (1999) bend each ray that passes an edge at the distance d by a random angle with the
  deviation arctan(1 / (2 d k)), k = 2 pi / wavelength. It matches the envelope over many orders of magnitude. As rays
  in a renderer it would be pure noise, as a test of the filter it is ideal.
- Not in it: ghosts and flare between the lens' glasses. They need the lens' design.

## Not for this item

Motion blur. It needs objects and the camera at two times, and so does animation. It belongs with that, and the sample
sequence then gets the time as one more number.

## Steps

1. Part 1 for full renders, in Studio with the dragon in focus. Noise with 9 and more sub-samples.
2. Part 1 in previews: the attempt above, with its price.
3. Part 2 as a filter with a round opening, against Airy's formula. Then the blades.
4. A scene that shows both: the Space Station's window with the sun, or lamps at night out of focus.

## Done when

- A point out of focus blurs to the diameter of the thin lens formula within 2 %, in the shape of the blades.
- The filter keeps the image's light within 0.1 %, and its envelope is Airy's within 10 % from 2 to 100 pixels.
- With both off, images and times are unchanged.
- UX data (f-number, focus) only in `scenemodel`; schema, explorer, tests, guidance, README with credits and a picture.

## Sources

- Cook 1986, "Stochastic Sampling in Computer Graphics", https://doi.org/10.1145/7529.8927
  (`.documents/sampling/cook-1986-stochastic-sampling.pdf`)
- Freniere et al. 1999, "Edge diffraction in Monte Carlo ray tracing", SPIE 3780
  (`.documents/wave-optics/freniere-1999-edge-diffraction-ray-bending.pdf`)

## Related backlog items

- `illumination-wave-optics-enabler.md`: section 4 has a stub for the aperture's diffraction, out of scope there. This
  item is its place
- `DONE/illumination-false-colour-sensors.md`: the devices' look, the halo's filter
- `rendering-sample-patterns.md`, `rendering-full-render-denoising.md`: they lower the lens' noise

## Key files

- `sources/raytracing/src/raytracing/PixelRays.cpp`: the camera's rays
- `sources/raytracing/include/raytracing/shading/device/`: `DeviceLook.h`, `HaloKernel.h`, `SignalPlane.h`
- `sources/scenemodel/include/scenemodel/CameraModel.h`, `data/scenes/scene.schema.json`
