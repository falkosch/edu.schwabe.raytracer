# More light types

## Motivation

The scene model has four light types (`scenemodel::LightType`): point, sphere, box and directional. There are no
spot lights: a theatre spot (a position, an aim, a cone with a soft edge) can only be faked with a box light glowing
from one face, which spreads its light over the hemisphere instead of a cone.

Directional lights have no position, only a direction towards the light (`LightModel::direction`), so they don't show
in the image and can't be picked there: the explorer (F5) selects them (decided with object picking,
`DONE/object-picking.md`). With a start position (an anchor in the scene, e.g. where the sun's direction is drawn
from), a directional light would get a box around that anchor and pick like a point light.

## Proposed improvement

- Spot lights: position, aim (a look-at point or direction), cone angle and the width of its soft edge, falloff by
  the inverse square of the distance like point lights; a variant with a radius for soft shadows (a disc facing the
  aim, sampled like the sphere light's cap). Scene model, scene files (`scene.schema.json`), explorer, compiler
  (`LightInfo`, `SceneShader::sampleLighting`, many-light sampling), picking (a box around the position, the cone's
  outline as an overlay).
- An anchor for directional lights: a position in the scene model (UX data: not in `LightInfo`) that the overlay draws
  the light's box and direction at, and that picks it like a point light's box.
- Further candidates to weigh: disc and tube lights (area lights of other shapes), IES profiles for spots, an
  environment image as a light (importance-sampled sky instead of only the background).

## Related backlog items

- `DONE/object-picking.md`: picking lights by their glowing objects and point lights by their boxes
- `illumination-non-thermal-emitters.md`: emitter spectra beyond blackbody and the CIE illuminants
