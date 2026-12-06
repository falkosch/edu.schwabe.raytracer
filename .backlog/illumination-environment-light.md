# Environment light: controls, HDR images, a physical sky, portals

## Motivation

An environment image lights the scene as a light (`DONE/illumination-light-types.md`): `EnvironmentSampler` picks the
shadow rays' directions by the image's brightness, weighed against the diffuse and glossy rays. What the image can be is
limited:

- `BackgroundModel` has a texture, a projection and the horizon's radius, but no rotation and no brightness: a sky can't
  be turned towards the scene or balanced against the lights.
- Scenes load 8-bit images only (`Resources::getPPM`). A sun or a window in such an image is clipped at 1: it lights
  thousands of times too weakly and casts no shadows. `HDRImage::loadPFM` exists, nothing calls it outside the tests.
- A sky by the sun's position needs an image of that very sky plus a directional light placed by hand.
- In an interior lit through a window, most of the shadow rays to the environment end at the walls.

Goal: skies that light a scene as outdoors or through a window, set up by a few values. The parts build on each other in
this order, and each is useful alone.

## Scope

### 1. Rotation and brightness

- `BackgroundModel`, the scene files (`scene.schema.json`, left out at their defaults), the explorer's Environment
  group: a rotation in degrees (about y at least; all three angles for a tilted panorama) and a brightness that
  multiplies the image's radiance.
- `EnvironmentShader` turns the direction into the image's frame before `environmentCoordinates`. The sampler stays in
  that frame, its sampled directions turned back and its density looked up with turned directions: dragging the rotation
  or the brightness then doesn't rebuild the grid (about 30 ms for a large image). The densities don't depend on the
  brightness.
- Today every change of the background builds a new `EnvironmentShader` (`SceneCompiler::setBackground`): update the
  existing one where only these two change.

### 2. HDR images

- `Resources` loads PFM (`HDRImage::loadPFM`) and Radiance `.hdr` (`HDRImage::loadHDR` from
  `DONE/raytracing-hdr-export-formats.md`, its reading half) for backgrounds, OpenEXR (`HDRImage::loadEXR`, from there
  too). The name in a scene file gets its extension for these (`"sky.hdr"`); a name without one stays a `.ppm`, so
  that the existing files keep their meaning. The explorer lists them all (`SceneExplorer`'s
  `listDirectory("textures", ".ppm")`).
- They are scene-linear: no sRGB decoding. Infinite, negative and NaN texels are clamped on loading.
- Materials can take them too (an emittance map), the same lookup.
- Check the noise with a sun in the image: 0.53 degrees across, 6 texels of a 4096 x 2048 map, 3 cells of the sampler's
  finest grid (2048 columns).
- Large images don't belong in the repository: a small generated one (a soft sky with a sun) for the tests and a test
  scene, as the gobos and IES profiles are.

### 3. A physical sky with its sun

- A new `BackgroundKind::Sky`: the sun's elevation and azimuth, the turbidity (haze), the ground's colour (its albedo
  brightens the sky, and it fills the lower hemisphere) and a brightness.
- The model: Hosek and Wilkie 2012, "An Analytic Model for Full Spectral Sky-Dome Radiance", and their solar radiance
  function (2013) for the sun: small tables compiled in. Wilkie et al. 2021, "A Fitted Radiance and Attenuation Model
  for Realistic Atmospheres" (https://cgg.mff.cuni.cz/publications/skymodel-2021/), adds the sky after sunset, the
  observer's altitude and polarisation, but loads a data file (a smaller one for ground level): a later step.
- Spectral by itself: evaluated at the context's wavelengths, not upsampled from RGB as images are. The 2012 model ends
  at 720 nm, the renderer at 780: hold or extrapolate the end, where the eye hardly sees.
- The sky without the sun is smooth: the sampler's coarsest grid does. The sun is a directional light with its angular
  radius (0.27 degrees) and spectrum, derived from the sky's values so that the two always match.
- The sun's disc must show in the background, in mirrors and to glossy rays, weighed against its shadow rays.
  Directional lights have no emitter so far (`LightInfo::direction`).
- `SceneShader::environment()` returns an `EnvironmentShader`: images and the sky need a common type (the radiance
  towards a direction, the sampler).
- Units: the model's absolute radiances are far from the lights' brightness. Brightness 1 should light a white surface
  facing up to white by the sun and the sky together, keeping their ratio.

### 4. Portals

- Rectangles in windows and doors (position, rotation, size) that tell the shadow rays where the environment comes in.
  They are invisible and change only the noise, never the mean.
- First version: sample the portal's visible polygon (`BoxLightFaces` clips a rectangle at the horizon) and combine it
  with the sampler's directions by multiple importance sampling, so that a missing or misplaced portal stays correct.
- Then Bitterli, Novak and Jarosz 2015, "Portal-Masked Environment Map Sampling"
  (https://cs.dartmouth.edu/~wjarosz/publications/bitterli15portal.html): the environment re-parametrized per portal, so
  that the part seen through it is an axis-aligned rectangle of one summed-area table; samples follow the brightness
  within the window.
- `environmentWeight` and the rays that find the background (`Raytracer`) need the combined density.
- Needs a test scene first: none of the scenes is an interior lit by an environment. Measure the noise without portals
  there (`DONE/rendering-distribution-noise.md` has the method) before deciding on this part.

## Tests

- Rotation: the rotated environment gives what the unrotated one gives in a scene turned the other way (radiance,
  irradiance, density); the defaults leave the Shading scene's image and counters as they are.
- HDR: a small sun in an image lights a surface as a directional light of the same irradiance and size does, by the
  irradiance and by the shadow's penumbra.
- Sky: radiances against the authors' reference code for a few directions, turbidities and wavelengths; the sky's
  irradiance by the sampler against a numeric integral; the sun's disc against its directional light.
- Portals: the mean of many seeds with and without them is the same, inside and outside the room, the variance lower.

## Open questions

- Brightness of images: a plain factor, or normalized as the lights' is (1 lights a white surface facing up to white)?
  HDR files come in arbitrary scales, which speaks for the normalized one; a plain factor keeps an LDR image looking as
  it is. Perhaps a factor with a readout of the light it gives.
- The ambient light (the stand-in for the further bounces) stays a value of its own; it could follow the environment's
  mean radiance.

## Related backlog items

- `DONE/illumination-light-types.md`: the environment light and its sampler
- `DONE/raytracing-hdr-export-formats.md`: reading and writing `.hdr` and OpenEXR
- `rendering-texture-minification.md`: filtered lookups, also for environment images
- `illumination-polarized-spectral.md`: the polarized sky, an extension of part 3
- `illumination-spectral-docs.md`: the note on upsampled environment images, which the sky doesn't need

## Key files

- `sources/raytracing/include/raytracing/shading/shaders/EnvironmentShader.h`, `environment_coordinates.h`
- `sources/raytracing/include/raytracing/shading/EnvironmentSampler.h`
- `sources/raytracing/src/raytracing/shading/SceneShader.cpp` (`sampleEnvironmentLight`, `environmentWeight`),
  `sources/raytracing/src/raytracing/Raytracer.cpp` (the rays that find the background)
- `sources/raytracing/src/raytracing/scene/Resources.cpp`
- `sources/scenemodel/include/scenemodel/BackgroundModel.h`, `BackgroundKind.h`,
  `sources/scenemodel/src/scenemodel/SceneCompiler.cpp` (`setBackground`), `scene_json.cpp`
- `sources/raytracerui/src/SceneExplorer.cpp` (`drawEnvironment`), `data/scenes/scene.schema.json`
