# Object explorer

## Motivation

The UI shows only counts of a scene's content (Metrics panel, "Scene Info": objects, lights, faces, KD-tree). Lights
are tuned by editing the scene files and rebuilding: the light and shading scenes' balance (key, softbox, sphere light,
fill, ambient, `LIGHT_SCALE`) took many such rounds. The only way to change a light at runtime is Light mode (key 3),
which moves the last light along z with its emitter (`Scene::translateLight`,
`DONE/rendering-physical-material-model.md`, section 9).

Goal: an explorer panel that lists the scene's objects and lights and lets the user change the lights' properties, with
the image re-rendering as they change.

The panel (F5) over the scene model and the JSON scene files is done: `DONE/object-explorer.md` (scope, decisions,
resolution). What stays open:

## Open points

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

## Key files

- `sources/raytracerui/src/OpenGLWindowsRaytracerUI.cpp` (panels, "Scene Info"), `WindowsRaytracerUI.cpp` (keys, drag
  modes)
- `sources/raytracing/include/raytracing/shading/LightInfo.h`, `src/raytracing/shading/LightInfo.cpp`
- `sources/raytracing/include/raytracing/scene/SceneObject.h`, `geometry/ObjectGeometry.h`, `geometry/TransformInfo.h`
- `sources/raytracing/src/raytracing/Raytracer.cpp` (`enqueueWork`, spectral contexts per frame)
- `sources/scenemodel/` (UX model, `scene_json.cpp`, `SceneCompiler.cpp`, `light_compilation.cpp`,
  `color_conversion.cpp`), `data/scenes/`
- `sources/raytracerui/src/SceneSession.cpp`, `SceneExplorer.cpp`, `color_picker.cpp`

## Related backlog items

- `object-picking.md`: selecting objects and lights by clicking into the image
- `DONE/rendering-physical-material-model.md`: Light mode moves area lights with their emitters (section 9)
