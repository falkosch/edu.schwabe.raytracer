# Environment light: controls, HDR images, a physical sky, portals

## Motivation

An environment image lights the scene as a light (`DONE/illumination-light-types.md`): `EnvironmentSampler` picks the
shadow rays' directions by the image's brightness, weighed against the diffuse and glossy rays. Its rotation,
brightness, HDR images, the physical sky and the sun in an image (its cells sampled apart) are done
(`DONE/illumination-environment-light.md`). What the environment can be is still limited:

- In an interior lit through a window, most of the shadow rays to the environment end at the walls.

Goal: skies that light a scene as outdoors or through a window, set up by a few values.

## Scope

### 1. Portals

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

### 2. What the sun in an image left

Found while the sun's cells were taken apart (`DONE/illumination-environment-light.md`, part 4):

- A sun at a pole of the sampler's grid isn't found. The grid's rows have equal heights, so the top row reaches 5
  degrees from the zenith at 256 columns (2.5 at 1024), and a cell's directions (at least 4 x 2, one per texel of its
  width) lie 2.5 and 4.4 degrees from it: a sun of 0.1 degrees straight above in a 1024 x 512 map gets no weight, no
  samples and no light (a floor took 0.0031 of 1.0031; a sun of 5.7 degrees there lights as it should). Directions
  per texel of the cell's height too, or the pole's cells by their texels.
- The sunlit ground keeps 1.7 times the noise of a directional light's (0.79 against 0.46 of 255, undenoised
  previews): the samples of the rest go below a floor's horizon by half, as before.
- Single bright pixels on the brushed gold sphere's rim, from the sky's samples in its highlight at grazing angles
  (as before; one of 4.5 beside 0.4), which the denoiser now spreads into a glow instead of dropping
  (`DONE/illumination-dispersion-refraction.md`, the excess layer).

## Tests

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
