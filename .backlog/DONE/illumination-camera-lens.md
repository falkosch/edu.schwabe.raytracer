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

## Resolution

Both parts are built, off by default (`RaytraceParameters::lens`, a scene's `camera.lens`): a scene without a lens
renders byte for byte what it did (Cornell box, Light Colors, Studio: images and counters identical) in the same time
(paired runs, one thread each: 0.996, 0.994 and 1.001 of the CPU time, errors 0.01 to 0.02).
`sources/raytracing/CLAUDE.md`, Rendering pipeline 15, has the details.

**Part 1**

- `scenemodel::LensModel` (f-number, focus distance or the look-at point's, sensor width, blades, diffraction),
  `compileLens` into the raytracer's `ThinLens` by `unitsPerMeter`; the explorer's rows with the focal length and the
  opening as a readout, *Focus on a click* by the render's depth map (`WindowsRaytracerUI::focusAt`).
- Rays after Cook: `PixelRays::rayThroughLens`, the opening's points by `shading::ApertureShape::point` (the concentric map,
  in a polygon along its outline: no jumps) of the pixel's R2 sequence, each pixel with an order of its own.
- A blur of 60 pixels is the thin lens formula's within 0.6 % for a round opening and 4, 6 and 8 blades, in the
  opening's shape (`Raytracer_test::aPointOutOfFocusBlursToTheThinLensFormulasDiameter`).
- Step 1, the Studio with its dragon in focus at f/2.8, 3 x 3 sub-samples: 15.1 s for the pinhole's 13.4 (18 % more
  CPU time, 23 % more primary rays by the adaptive rounds), 3.6 of 255 between two seeds for 2.4.
- Step 2, previews: a pinhole probe per pixel, then a primary ray per two pixels of the blur there, up to `dofPrimaryRays`
  (`--dof-primary-rays`, 8; the Config panel's *DoF Primary Rays*), two where all see the pinhole's surface. The same Studio: 0.81 s
  for the pinhole, 0.79 s with 1 ray (speckled edges), 1.47 s with 8 (35 s of CPU time for 19). 0 is the pinhole's
  preview byte for byte. What it doesn't solve: small bright things far out of focus stay speckles, as a ray finds
  them by their share of the blur's disc (the Lens scene's lanterns in a preview).
- The pass index map and the depth map stay the pinhole's (the probe), so outlines and picking do; the irradiance
  records too. Fog and clouds go along the primary rays, not the pinhole's: they blur as what lies behind them does.
  The ray cones have the lens's width.

**Part 2**

- `diffractImage` after the denoiser, `DiffractionKernel`: the opening's far field averaged over its fringes. Each
  edge a ray to both sides by the squared distance, a round opening a glow by the cube; the share beyond r pixels is
  P / (pi A k r), whatever the shape. No knob: the strength is the opening's, the sensor's and `unitsPerMeter`'s.
- Step 3: a round opening within 1 % of Airy's encircled light in frames of whole pixels from 2 to 100 pixels; 3, 4,
  5, 6, 7 and 8 blades show 6, 4, 10, 6, 14 and 8 rays; red reaches 755 / 405 as far as blue; the image keeps its
  light within 0.1 % (`DiffractionKernel_test`, `diffract_image_test`).
- Per band or XYZ: the filter takes the image's 8 bins where the render keeps its spectra (the UI's do), else X, Y
  and Z by their mean wavelengths. White light: the same beyond 4 pixels ((1281, 862.5, 666.1) both); a saturated red
  13 % short by XYZ.
- Freniere's bent rays fall off like the filter and hold sqrt(pi / 2) = 1.25 times its light (measured 1.24 to
  1.25): their deviation has no phases, so no fringes to average over. A check of the falloff, not of the amount.
- Time: 14 to 28 ms for a preview of 512 x 512 (the Lens scene, the Studio at f/2.8, f/8 and f/22), more than
  `HaloKernel`'s 3 to 5 ms: up to nearly every pixel spreads light across the image. Sources take the shortest of
  four filters that reaches as far as their light shows (45 to 92 ms with one filter for all).
- A sensor's image without spectra isn't filtered, and a device's look has a blur of its own.

**Step 4**: the Lens scene (`data/scenes/lens.json`, `tools/make_lens_scene.py`, group Camera): a gold bunny among
fairy lights at f/4 with six blades. `docs/screenshots/lens.png`.

**After the first use** (a noisy blur in previews, and a second scene)

- The denoiser left the blur's noise: a blurred pixel's guides were the few surfaces its primary rays met.
  `smoothBlurredGuides` gives such a pixel the guides of the pixels within half its blur's radius. Previews against
  full renders: the Studio through a lens 6.9 to 6.4 of 255, the Lens scene 22.0 to 17.7.
- A blurred pixel's primary rays share the pixel's budget of shadow, glossy and diffuse rays
  (`Raytrace::visibilityIndex`); each had a whole pixel's. The Studio's lens preview 0.91 s for 1.47, the Portrait
  scene's 6.6 s for 29.
- The Portrait scene (`data/scenes/portrait.json`, `tools/make_portrait_scene.py`): a dragon's head in focus at
  f/2.8 before a bright room full of things. `docs/screenshots/portrait.png`.
- One rule for the blur's primary rays (`dofPrimaryRays`, `--dof-primary-rays`, 32; "lens rays" before, a name
  for what are primary rays): a pixel takes one per two pixels of its blur, in previews and full renders alike, at
  least its sub-samples and in whole rounds over them. The super-sampling is the anti-aliasing alone; a full render's
  blur took its 9 sub-samples' rays whatever the blur, and the setting counted in previews only.
  The stop at two rays where all of a pixel's rays see one surface (step 2) is gone: without it the previews are
  closer to the full renders (6.2, 15.7 and 4.1 of 255 for 6.6, 17.6 and 5.0: Studio, Lens, Portrait).
- A lens of a wide field of view blurs little, as a real one: 78 degrees on a 35 mm frame is 11 mm, and f/2.5
  focused at 16 m blurs the horizon by 0.2 pixels of 2194. The explorer doesn't say so; a readout of the
  background's blur in pixels would.

**Open**

- No sampling profile was taken: the paired runs above and the passes' times are the performance review.
- Previews of small bright lights far out of focus (above); `rendering-sample-patterns.md` and
  `rendering-full-render-denoising.md` are where that goes on.

## Commits

`441879bd` feat(raytracing): a camera's lens: depth of field, the opening's diffraction, the Lens and Portrait scenes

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
