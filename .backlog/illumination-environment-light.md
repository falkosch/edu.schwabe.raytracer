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
- The test scene is there: Interior (`interior`, a living room with a glass front to a forest under the physical sky,
  with a fire, a floor lamp and downlights inside). Its noise without portals, between two seeds (the luminance's
  deviation per its mean, compressed as l / (1 + l)): 40 % in undenoised previews and 16 % denoised, the Clear Sky
  scene's 1.75 % and 0.4 %; the full render (57 s) is grainy. Of the preview's 52 M shadow rays 40 M are blocked. Not
  all of that noise is the sky's: the flames are emissive objects, which only diffuse rays find, and the firs'
  needles are finer than a pixel (with lathes as trees and round boxes as sofas, before `DONE/scene-textured-models.md`:
  45 % and 12 %, 38 s). Portals for it: the glass of the left wall and of the back wall's left part.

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
