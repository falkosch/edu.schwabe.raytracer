# Scene Model

Static library: the scene as the user sees and edits it (the UX model), its scene files, and the compiler into the
raytracer's scene (the technical model). Depends on `raytracing` and Boost.JSON (vcpkg). Namespace `scenemodel`.

Keep the two models apart: names, colours as picked, Euler angles, brightness units and notes live here, never in
`LightInfo`, `SceneObject` or the shaders. The model is plain data (`std::array` vectors, defaulted `operator==`), so
the compiler can diff two models.

## Model (`include/scenemodel/`)

- `SceneModel` -- name, description, `BackgroundModel` (a colour or an environment image), `AmbientLightModel`,
  `LightModel`s, `ObjectModel`s
- `Color` -- a colour as picked: its `ColorSpace` (sRGB, linear sRGB, XYZ, xyY, HSV, blackbody, D65, A) and its values
  there. `color_conversion.h` converts between them (the raytracer's sRGB/XYZ matrices; the spectral spaces integrate
  their spectrum against the CIE 1931 colour matching functions, at luminance 1; `correlatedColorTemperature` finds the
  nearest blackbody in CIE 1960 uv)
- `LightModel` -- point, sphere, box or directional light; colour (only its chromaticity counts) and brightness: a
  point or sphere light of brightness 1 lights a white surface facing it at the distance 1 to white, a directional one
  everywhere, a box light emits a point light's light spread over its glowing faces. Resizing keeps the light
- `ObjectModel` -- `FormModel` (sphere, box with its texture mapping, plane, mesh fitted to a size), `PlacementModel`
  (scale, rotation in degrees, translation of the center or of the bottom: `Anchor`), `MaterialModel`,
  `TextureTransformModel`
- `MaterialModel` -- a `MaterialType` (matte, plastic, metal, dielectric, emissive) sets the channels from its
  parameters (`typeChannel`); `ChannelModel` overrides replace them (constant, texture, noise, normals, product)

## Scene files (`scene_json.h`, `scene_file.h`)

`data/scenes/*.json`, described by `data/scenes/scene.schema.json`. The reader allows comments and trailing commas,
rejects unknown keys and reports the first error with its path (`lights[2].color: ...`). The writer leaves out
defaults, puts what fits in 120 columns on one line, writes floats at their shortest (they read back the same) and
8-bit sRGB colours as `#rrggbb`; reading what it wrote gives the same model, and writing that again the same text.
Boost.JSON's reader opts the library into exceptions (`/EHsc`); only its non-throwing overloads are used.

## Compiler (`SceneCompiler`, `light_compilation.h`)

`SceneCompiler::apply(model)` brings the raytracer's `Scene` to the model on the worker thread (`Raytracer::
enqueueWork`) or before rendering starts. A model whose structure differs from the last one (objects, names, forms,
materials, texture transforms, light types) rebuilds the scene: the glowing objects of sphere and box lights first, in
the lights' order, then the objects (as the former code scenes did, so their KD-trees and ray counts stayed the same).
Otherwise it updates lights (in place: the emitters keep pointing at them), placements, the ambient light and the
background, and rebuilds the scene graph only where something moved. Inner shaders of products and the noise
generators live in the compiler. `compileLight` and `emitterRadiance` turn a `LightModel` into a `LightInfo` (spectral
colours keep their `EmitterKind`) and the radiance its emitter shows.

## Tests

`tests/scenemodel.native-test`: colour conversions, light compilation (units, power kept on resize), material types,
reading, writing and round trips (also of every file in `data/scenes`), the compiler's rebuilds and in-place updates.
