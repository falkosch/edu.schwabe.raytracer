# Environment light: controls, HDR images, a physical sky, portals

## Motivation

An environment image lights the scene as a light (`DONE/illumination-light-types.md`). Its rotation, brightness, HDR
images, the physical sky, the sun in an image and the portals (by the brightness seen through them, outlined, picked
and dragged in Light mode) are done (`DONE/illumination-environment-light.md`). Two questions are noted, no work is
planned for them.

## Open questions

- The ambient light (the stand-in for the further bounces) stays a value of its own; it could follow the environment's
  mean radiance.
- A colour background with a directional light's properties (the user's idea, 2026-12-09): a direction, an angular size
  and a brightness in the lights' units, a sun with the colour as the sky around it, or the colour lighting as an
  environment light (shadow rays, weighed against the diffuse and glossy rays, the explorer's readout). Noted only: a
  real sky box gets complicated fast (the user).

## Related backlog items

- `DONE/illumination-environment-light.md`: everything built
- `DONE/illumination-light-types.md`: the environment light and its sampler
- `DONE/rendering-texture-minification.md`: filtered lookups, also for environment images
- `illumination-polarized-spectral.md`: the polarized sky, an extension of the physical sky (done part 3)
