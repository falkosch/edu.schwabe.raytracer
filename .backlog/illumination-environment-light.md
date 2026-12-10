# Environment light: controls, HDR images, a physical sky, portals

## Motivation

An environment image lights the scene as a light (`DONE/illumination-light-types.md`): `EnvironmentSampler` picks the
shadow rays' directions by the image's brightness, weighed against the diffuse and glossy rays. Its rotation,
brightness, HDR images and the physical sky are done (`DONE/illumination-environment-light.md`). What the environment
can be is still limited:

- A sun in an HDR image is far noisier than a directional light of its size.
- In an interior lit through a window, most of the shadow rays to the environment end at the walls.

Goal: skies that light a scene as outdoors or through a window, set up by a few values. The parts build on each other in
this order, and each is useful alone.

## Scope

### 1. A sun in an image

- The noise check of the HDR images (`DONE/illumination-environment-light.md`, part 2): in the Outdoors scene, the
  sun of its image is 4 to 10 times as noisy as a directional light of its size and light (undenoised previews; twice
  as noisy denoised), the means the same. Cause: the sampler picks the sun's cells by their share of the whole sphere's
  luminance (about half there), so how many of the 16 shadow rays reach the sun depends on the sample sequence, and
  its light with it; the directional light's ratio estimator is exact (the lit fraction times its irradiance). About
  half of the rays also go below a floor's horizon (the image's ground), where they light nothing.
- Candidates:
    - The sun found in the image (compact cells far brighter than the rest) and sampled apart: a fixed share of the
      rays to it, the others to the remaining cells (stratified by the two parts: each direction's density stays one
      function, so `environmentWeight` and the rays that find the background keep working), its part lit by the lit
      fraction times its irradiance, as a directional light is.
    - Or the sun taken out of the image into a directional light that shows its disc, as the physical sky's sun is
      (done part 3), its cells left as the sky around it.
- Measure against the Outdoors scene with the sky without its disc and a directional light (the table in the done
  file).

### 2. Portals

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

- A sun in an image: the means of many seeds the same as before, the noise lower.
- Portals: the mean of many seeds with and without them is the same, inside and outside the room, the variance lower.

## Open questions

- The ambient light (the stand-in for the further bounces) stays a value of its own; it could follow the environment's
  mean radiance.
- A colour background with a directional light's properties (the user's idea, 2026-12-09): a direction, an angular size
  and a brightness in the lights' units, a sun with the colour as the sky around it, or the colour lighting as an
  environment light (shadow rays, weighed against the diffuse and glossy rays, the explorer's readout). Noted only: a
  real sky box gets complicated fast (the user).

## Related backlog items

- `DONE/illumination-light-types.md`: the environment light and its sampler
- `DONE/raytracing-hdr-export-formats.md`: reading and writing `.hdr` and OpenEXR
- `rendering-texture-minification.md`: filtered lookups, also for environment images
- `illumination-polarized-spectral.md`: the polarized sky, an extension of the physical sky (done part 3)
- `DONE/illumination-environment-light.md`: the rotation, the brightness, HDR images, the noise check
- `DONE/illumination-spectral-docs.md`: the note on upsampled environment images, which the sky doesn't need

## Key files

- `sources/raytracing/include/raytracing/shading/shaders/EnvironmentShader.h`, `environment_coordinates.h`
- `sources/raytracing/include/raytracing/shading/EnvironmentSampler.h`
- `sources/raytracing/src/raytracing/shading/SceneShader.cpp` (`sampleEnvironmentLight`, `environmentWeight`),
  `sources/raytracing/src/raytracing/Raytracer.cpp` (the rays that find the background)
- `sources/scenemodel/include/scenemodel/BackgroundModel.h`, `BackgroundKind.h`,
  `sources/scenemodel/src/scenemodel/SceneCompiler.cpp` (`setBackground`), `scene_json.cpp`
- `sources/raytracerui/src/SceneExplorer.cpp` (`drawEnvironment`), `data/scenes/scene.schema.json`
