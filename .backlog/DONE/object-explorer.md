# Object explorer (done parts)

Carved out of `.backlog/object-explorer.md`. Editing objects and materials, adding and removing lights and objects,
and the follow-ups listed there stay open.

## Scope

### 1. The panel

- An ImGui window next to the others, e.g. "Scene (F5)", toggled like F1 to F4 (`OpenGLWindowsRaytracerUI.cpp`,
  `WindowsRaytracerUI.cpp` for the key).
- Objects: id (`SceneObject::getId`), form (sphere, box, plane, mesh with its face count), placement (scale, rotation,
  translation, from `TransformInfo`), bounding box, the light emitter flag (`ObjectShader::isLightEmitter`), the
  material channels' constant values where the shader is a `ConstMaterialShader`. Read-only to start with.
- Lights: index, shape (point, sphere, box), kind (RGB, blackbody, D65, illuminant A) and their properties. Lights have
  no names yet: show the emitter's id for area lights, or give `LightInfo` a name.
- The ambient light and the background as entries of their own. Every scene's ambient light is 0 since 2026-11-24
  (the user's decision): the stand-in for the interreflection without diffuse rays, and for the further bounces at
  their hits, is to be set per scene here (`DONE/rendering-diffuse-interreflection.md`).

### 2. Editing lights

- Position; brightness and colour: RGB emittance, or kind, temperature and brightness for the spectral kinds;
  attenuation factors (point and sphere lights); radius (sphere lights); half extents, rotation and emitting faces (box
  lights); the ambient light.
- Brightness of the spectral kinds: `LightInfo` keeps the normalized `intensity`, not the brightness the factories take
  (`LightInfo::blackbody` etc. divide by the photopic luminance). Changing the temperature at the same brightness needs
  that luminance (`photopicLuminance` in `LightInfo.cpp`, file-local today) or the brightness stored in `LightInfo`.
- Rotation of box lights: `LightInfo::orientation` is a matrix; the panel edits Euler angles in the order
  `ObjectGeometry` applies them (as `addBoxLight` built it), so `LightInfo` or the panel keeps the angles.
- Area lights and their emitters stay together: the light's position, size, rotation and radiance change the emitter
  object too (its placement and its emittance shader). The emitter links to its light
  (`ObjectShader::getEmittedLight`), and `Scene::translateLight` moves both and rebuilds the scene graph; size,
  rotation and radiance need the same (the emitter's scale, rotation and emittance shader).

### 3. Applying changes safely

- Scene changes go through `Raytracer::enqueueWork` (root `CLAUDE.md`, Threading Model). Rapid enqueues overwrite each
  other and only the last runs: a slider drag must enqueue the whole edited state (e.g. the light's full copy), not
  one property per call, or edits get lost.
- Light spectra are rebuilt per frame (`createSpectralContexts` in `Raytracer.cpp`), so emittance, kind and
  temperature apply on the next render. Moving or resizing an emitter object changes the scene's bounding volumes:
  rebuild the scene graph (`Scene::buildSceneGraph`) in the same work item.
- Adding and removing lights is out of scope for a first version: the per-light shadow caches
  (`PerLightShadowCache`) and the spectral contexts follow the light count.

### 4. Nice to have

- Copy a light as scene code (`ImGui::SetClipboardText`), to paste a tuned light into the scene file.
- Select in the explorer, and let Light and Object mode drag the selection instead of the last light or object
  (`object-picking.md` covers selecting by clicking into the image).
- Reset a light to the scene's values.

## Decisions (2026-11-29, the user's)

- UX-centric, not a debugger: two models. The UX scene model (`sources/scenemodel`: names, colours as picked, Euler
  angles, brightness, notes) compiles into the technical one (`LightInfo`, `SceneObject`, shaders); no UX data in the
  technical model (no `LightInfo::name`, no stored angles or brightness there).
- Colours are picked in sRGB, linear sRGB, XYZ, xyY, HSV, a blackbody temperature or a CIE illuminant (D65, A) and
  converted to what the object needs (an RGB emittance or the light's `EmitterKind`; emitters get the spectrum's RGB).
- Resizing a sphere or box light keeps the light it gives (its power); brightness 1 lights a white surface facing a
  point light at distance 1 to white, box lights emit a point light's light over their glowing faces.
- Scene code is replaced by JSON scene files (`data/scenes/*.json`, `scene.schema.json`, Boost.JSON); Reset is a reload
  of the file, "copy as scene code" is Save / Save As. Procedural and Meshes stay in code, building the UX model.
- Selection in the explorer drives Light and Object mode.

### Resolution

- The scene model (`sources/scenemodel`, `SceneModel` and its parts) is plain data the UI edits on its thread
  (`SceneSession` in raytracerui). Names, notes, picked colours, Euler angles and brightness live there; `LightInfo`
  got nothing. `SceneCompiler::apply` turns the model into the `Scene` on the worker: a rebuild where the structure
  changed (objects, names, forms, materials, texture transforms, light types), otherwise the lights in place (the
  emitters keep pointing at them, their placement and emittance shaders follow), placements, the ambient light and the
  background, with the scene graph rebuilt where something moved. Each commit enqueues the whole model, so a commit
  that replaces a pending one loses nothing.
- Brightness in the model's units (`LightModel`, `light_compilation.h`): pi times it is a point or sphere light's
  intensity and a directional light's irradiance; a box light's radiance is 4 pi times it over the glowing area. The
  spectral kinds take it through `LightInfo::blackbody` etc. as before, so the temperature changes at the same
  brightness. The attenuation factors were gone already (inverse square only).
- The F5 panel (`SceneExplorer`): environment (ambient colour and brightness, background colour), lights (name, type,
  position or azimuth and elevation, angular radius, colour, brightness, radius, size, rotation, glowing faces) and the
  objects, read-only (form, faces and bounds from the compiler, placement, material and channel overrides, texture
  transform); Open, Reload (the reset), Save, Save As. The colour picker (`color_picker.h`) keeps the colour in the
  space it was picked in; switching spaces converts it (`color_conversion.h`).
- The six code scenes became scene files in `data/scenes` (with `scene.schema.json`); Procedural and Meshes build the
  model in code. Renders stay within one 8-bit step of the code scenes (Shading: up to 5 steps in 80 pixels, from the
  rounded brightness values), Forms byte-identical, the Cornell box's ray counters unchanged.
- Light and Object mode drag the explorer's selection, else the last light or object, through the model.
- Tests: `tests/scenemodel.native-test` (colour conversions, light units and power kept on resize, material types,
  scene files read and written, round trips of every file in `data/scenes`, the compiler's rebuilds and updates).

## Commits

- `5c721b0` feat: scene explorer (F5) over a UX scene model and JSON scene files
