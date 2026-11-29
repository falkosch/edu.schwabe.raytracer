# Object explorer (done parts)

Carved out of `.backlog/object-explorer.md`. A test that clicks the panel's widgets, editing notes in the panel and the
mesh balancer of meshes loaded later stay open there.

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

## Follow-ups (open points, moved 2026-11-29)

- No automated test drives the panel (renders run hidden, without ImGui).
- Objects are read-only in the panel (Object mode drags still move and scale them); materials aren't editable.
- Adding and removing lights and objects: the compiler rebuilds the scene for any other light count, the panel has no
  buttons for it.
- The ambient light per scene: the explorer edits it and Save keeps it, the scenes' values are still to be tuned.
- Scene files hold no camera (the dropdown doesn't move it).
- The Metrics panel's Scene Info and the KD-tree balancer settings still read and change the raytracer's scene from
  the UI thread; a balancer change enqueued over a pending model commit delays that commit to the next one.
- `Scene::translateLight` has no caller in the UI anymore (Light mode edits the model).
- `scene.schema.json` hasn't been checked with a JSON Schema validator; the reader enforces the same rules.

### Resolution

- Decisions (2026-11-29, the user's): scene files have a camera, opening a scene moves the view to it and a button
  stores the view; the explorer edits materials down to the channels; the ambient light is tuned by comparing renders;
  a test draws the panel without a window; the schema is checked with jsoncons (pure C++; Apache Avro, suggested
  first, validates Avro schemas, not JSON Schema).
- Objects: name, form (sphere, box and its texture mapping, plane, mesh of `data/meshes` and its fit), placement
  (scale kept away from 0, rotation, translation, anchor), material type and its parameters, channel overrides
  (constant, a texture of `data/textures` with its decoding and wrap, noise with its kind, octaves and seed, normals,
  products with their factors; the roughness's constants as one value), texture transform. Each object keeps its own
  open tree nodes, the channels open where the material overrides one. `SceneCompiler` changes materials and texture
  transforms in place (the object's shaders recompiled, the inner shaders of products per object, replaced after the
  shaders that sample them); names and forms still rebuild.
- *Add light* (point, sphere, a softbox facing down, a directional light from above the camera) and *Add object*
  (sphere, box, a floor, a mesh) in the middle of the view at the camera's look-at distance, *Duplicate* (after the
  original, "<name> copy"), *Delete* (the selection moves on): `SceneSession::addLight`, `addObject`,
  `duplicateSelection`, `removeSelection`.
- The camera (`scenemodel::CameraModel`: position, look-at point, field of view; no roll): `"camera"` in the scene
  files (left out at the start camera, from [0, 0, 3.2] at the origin, 45 degrees), `compileCamera` gives the view
  matrix (the start camera's exactly: renders byte-identical), `cameraOfView` stores a view. `main.cpp` sets the view
  up from the start scene; opening and reloading a scene (`SceneSession::generation`) and R move the view there. The
  explorer edits it, *Use current view* stores the view, *Back to it* returns. `PERSPECTIVE_FOV` and
  `CAMERA_INIT_TRANSLATION` are gone.
- The ambient light (white) at Ward's fixed point per scene: the brightness where a Whitted render
  (`--glossy-samples=0 --sphere-light-samples=0 --diffuse-samples=0`, all indirect light the ambient's) and the default
  render (one bounce of diffuse rays, the ambient at their hits) agree in mean display-linear luminance, found from
  renders at 0 and 0.05 and checked at the value (the means within 0.15 %, Procedural 0.8 %): Cornell box 0.066, Forms
  0.044, Lighting 0.027, Shading 0.058, Materials 0.065, Showcase 0.027, Procedural 0.0012, Meshes 0.0093 (the last
  two in code). The Cornell box's mean display-linear luminance 0.094 -> 0.124; the ray counters and the irradiance
  records stayed the same in all three check renders.
- `SceneSession` hands its work to a `WorkQueue` (`Raytracer::enqueueWork` in the app, the tests run it themselves):
  each hand-over carries the model and both KD-tree balancers (`TreeBalancerChoice`, `createBalancer`), the work
  applies the balancers that changed and publishes `SceneStatistics` under a mutex. The Metrics panel's Scene Info
  shows them; the UI no longer holds the raytracer's `Scene`.
- `Scene::translateLight` and its three tests (`Scene_test.cpp`) are gone; `SceneCompilerTest::updatesLightsInPlace`
  covers an emitter moving with its light.
- `scene_schema_test` (jsoncons 1.9, test-only): `scene.schema.json` passes the draft 2020-12 meta-schema and
  compiles, every scene file and the writer's output of one of each kind pass the schema, and 24 inputs the reader
  rejects fail the schema too. It found two gaps, now closed in the schema: a scale of 0 and noise seeds above 2^30.
- `raytracerui` builds as `raytracerui-core` (all but `main.cpp`) and the executable; `tests/raytracerui.native-test`
  draws the panel in an ImGui context without a window (every catalog scene but Meshes, each light and object
  selected; drawing alone edits nothing) and follows `SceneSession`'s edits between frames, also in the Debug build
  (ImGui's asserts on).
- Layout (the user's review, 2026-11-29: labels cut off at the right, swatches before the colour combos, combos wider
  than their entries, the properties below the tree): one tree in a two-column table, the labels left in a resizable
  column fitted to the longest label at a material's depth, the values filling the rest; each light and object a node
  whose children are its properties (a click on its label selects and opens it); combos as wide as their longest entry;
  the swatch after the colour space's combo; buttons and checkboxes wrap where the column ends. Checked at 360 to 700
  pixels wide by rasterizing the panel's draw data in software (a test removed again).
- clang-cl: linking Boost.JSON (built with MSVC by vcpkg) failed since `5c721b0`; `scene_json.cpp` undefines
  `BOOST_JSON_NO_DESTROY` so clang-cl declares the default memory resource as the library defines it.

## Commits

- `5c721b0` feat: scene explorer (F5) over a UX scene model and JSON scene files
- `c2e52ac` feat: edit objects, materials and the camera in the scene explorer (F5)
