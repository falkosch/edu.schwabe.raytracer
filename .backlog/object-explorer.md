# Object explorer

## Motivation

The UI shows only counts of a scene's content (Metrics panel, "Scene Info": objects, lights, faces, KD-tree). Lights
are tuned by editing the scene files and rebuilding: the light and shading scenes' balance (key, softbox, sphere light,
fill, ambient, `LIGHT_SCALE`) took many such rounds. The only way to change a light at runtime is Light mode (key 3),
which moves the last light along z with its emitter (`Scene::translateLight`,
`DONE/rendering-physical-material-model.md`, section 9).

Goal: an explorer panel that lists the scene's objects and lights and lets the user change the lights' properties, with
the image re-rendering as they change.

The panel (F5) over the scene model and the JSON scene files is done, and so are its follow-ups (objects and materials
edited, lights and objects added and removed, the camera in scene files, the ambient light per scene, Scene Info and
the balancers through the session, the schema validated): `DONE/object-explorer.md` (scope, decisions, resolution).
What stays open:

## Open points

- No test clicks the panel's widgets: `tests/raytracerui.native-test` draws it in every catalog scene but Meshes with
  each light and object selected, checks that drawing alone edits nothing, and follows the session's edits between
  frames; the editors' drags, combos and buttons are tried by hand only. vcpkg's imgui port has a `test-engine`
  feature in versions after the baseline's 1.90.2 (Dear ImGui Test Engine, under its own license).
- Notes (`description`) show in the panel but are edited in the scene files only.
- A mesh KD-tree balancer picked in the Config panel rebuilds the meshes loaded at the time; meshes loaded later
  (another scene opened, a mesh object added) keep the default balancer.

## Key files

- `sources/raytracerui/src/OpenGLWindowsRaytracerUI.cpp` (panels, "Scene Info"), `WindowsRaytracerUI.cpp` (keys, drag
  modes)
- `sources/raytracing/include/raytracing/shading/LightInfo.h`, `src/raytracing/shading/LightInfo.cpp`
- `sources/raytracing/include/raytracing/scene/SceneObject.h`, `geometry/ObjectGeometry.h`, `geometry/TransformInfo.h`
- `sources/raytracing/src/raytracing/Raytracer.cpp` (`enqueueWork`, spectral contexts per frame)
- `sources/scenemodel/` (UX model, `scene_json.cpp`, `SceneCompiler.cpp`, `light_compilation.cpp`,
  `color_conversion.cpp`), `data/scenes/`
- `sources/raytracerui/src/SceneSession.cpp`, `SceneExplorer.cpp`, `color_picker.cpp`
- `tests/raytracerui.native-test/` (the panel without a window), `tests/scenemodel.native-test/src/scenemodel/
  scene_schema_test.cpp` (jsoncons)

## Related backlog items

- `object-picking.md`: selecting objects and lights by clicking into the image
- `DONE/rendering-physical-material-model.md`: Light mode moves area lights with their emitters (section 9)
