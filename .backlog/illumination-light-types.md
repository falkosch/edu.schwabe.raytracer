# More light types

## Motivation

The scene model has five light types (`scenemodel::LightType`): point, sphere, box, directional and spot. The spot
lights (their design, shading, glowing opening and housing) and the anchor for directional lights are done
(`DONE/illumination-light-types.md`); the spots' extensions and the further light types stay open here.

## Spot lights: extensions, not planned yet

- A thin lens in the shutter plane (profile spots: focal length and focus, sharp projected shutter edges, defocus as
  the soft edge); it breaks the overlap shortcut, so those spots sample. A lens needs only new optional keys in the
  scene files.
- Colour gels (a spectral filter in the shutter), gobos (a transmission texture in the shutter plane), barn doors (a
  second rectangular opening beyond the shutter), a reflective hull, shutters not parallel to the emitter.

## Further improvements

- Further candidates to weigh: disc and tube lights (area lights of other shapes), IES profiles for spots, an
  environment image as a light (importance-sampled sky instead of only the background).

## Related backlog items

- `DONE/object-picking.md`: picking lights by their glowing objects and point lights by their boxes
- `geometry-analytic-forms.md`: the spots' opening and housing are its disc and capped cone, not yet model forms
- `illumination-non-thermal-emitters.md`: emitter spectra beyond blackbody and the CIE illuminants
