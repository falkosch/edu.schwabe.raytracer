# Environment light: controls, HDR images, a physical sky, portals

## Motivation

An environment image lights the scene as a light (`DONE/illumination-light-types.md`): `EnvironmentSampler` picks the
shadow rays' directions by the image's brightness, weighed against the diffuse and glossy rays. Its rotation,
brightness, HDR images, the physical sky, the sun in an image (its cells sampled apart) and portals (half of a hit's
shadow rays evenly through the rectangles in a room's openings) are done (`DONE/illumination-environment-light.md`).
What the environment can be is still limited:

- In an interior lit through a window, the shadow rays through its portal don't follow the brightness seen there.

Goal: skies that light a scene as outdoors or through a window, set up by a few values.

## Scope

### 1. Portals

- The rectangles and their even samples are done (`DONE/illumination-environment-light.md`, part 7: `PortalView` in
  the rectified coordinates of the paper below).
- Then Bitterli, Novak and Jarosz 2015, "Portal-Masked Environment Map Sampling"
  (https://cs.dartmouth.edu/~wjarosz/publications/bitterli15portal.html): the environment re-parametrized per portal, so
  that the part seen through it is an axis-aligned rectangle of one summed-area table; samples follow the brightness
  within the window.
- The test scene is there: Interior (`interior`, a living room with a glass front to a forest under the physical sky,
  with a fire, a floor lamp and downlights inside). Its noise without portals, between two seeds (the luminance's
  deviation per its mean, compressed as l / (1 + l)): 40 % in undenoised previews and 16 % denoised, the Clear Sky
  scene's 1.75 % and 0.4 %; the full render (57 s) is grainy. Not
  all of that noise is the sky's: the flames are emissive objects, which only diffuse rays find, and the firs'
  needles are finer than a pixel (with lathes as trees and round boxes as sofas, before `DONE/scene-textured-models.md`:
  45 % and 12 %, 38 s). Portals for it: the glass of the left wall and of the back wall's left part. With them, and
  with the sky's light through glass counted once (`DONE/illumination-environment-light.md`, part 6): 38 % and 16 %,
  39 % and 16 % without them; the full render takes 68 s.
- What the table can gain there is bounded: the sky's light alone, undenoised, the room's regions keep 80 to 160 % of
  noise with the portals (190 to 300 % without; the tables in `DONE/illumination-environment-light.md`, part 7), since
  a ray through the glass ends at a fir or the ground as often as it finds the sky, which the brightness seen through
  a portal doesn't know. A scene with open windows to a sky with its sun in an image would show it better.
- A hit outside a room that lies in front of a portal sends half its samples through it too: the Interior scene's
  forest has 19.8 % of noise for 17.8 % (the sky's light alone, undenoised; 10.5 % denoised either way), a floor
  under a white sky with a portal above it 4.5 % for 0.6 %. A portal's depth (the room behind it as a box), or the
  share by the portals' part of the hit's hemisphere, would spare them.
- The explorer lists the portals; Light mode's overlay doesn't outline them, and they can't be picked or dragged.

## Tests

- Portals by the brightness: a sun seen through a window lights the room as without the portal, and with less noise
  than by even directions through it.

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
- `DONE/illumination-environment-light.md`: the rotation, the brightness, HDR images, the noise check, the
  background's share along refractions, the portals' even samples
- `DONE/rendering-emitters-behind-glass.md`: area lights seen through glass by diffuse rays, counted once too;
  `rendering-emitters-behind-glass.md`: the light a lens focuses
- `DONE/illumination-spectral-docs.md`: the note on upsampled environment images, which the sky doesn't need

## Key files

- `sources/raytracing/include/raytracing/shading/shaders/EnvironmentShader.h`, `environment_coordinates.h`
- `sources/raytracing/include/raytracing/shading/EnvironmentSampler.h`, `EnvironmentPortals.h`, `PortalView.h`,
  `LightShare.h`
- `sources/raytracing/src/raytracing/shading/SceneShader.cpp` (`sampleEnvironmentLight`, `environmentWeight`),
  `sources/raytracing/src/raytracing/Raytracer.cpp` (the rays that find the background)
- `sources/scenemodel/include/scenemodel/BackgroundModel.h`, `BackgroundKind.h`,
  `sources/scenemodel/src/scenemodel/SceneCompiler.cpp` (`setBackground`), `scene_json.cpp`
- `sources/raytracerui/src/SceneExplorer.cpp` (`drawEnvironment`), `data/scenes/scene.schema.json`
