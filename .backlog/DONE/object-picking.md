# Object picking

## Motivation

The interaction modes (Object/Light) affect the scene explorer's selection (F5, `SceneSession::selection`), else the
last object or light in the scene. Users should be able to click to select a specific scene object or light, then drag
to manipulate it.

## Motivation (Object mode's drags)

Found with Light mode's fix (`DONE/rendering-physical-material-model.md`, section 9): Object mode's drags
(`DragTypes::Object`, `DragTypes::Scale` in `WindowsRaytracerUI.cpp`) change the last object on the UI thread while
the worker renders, and don't rebuild the scene graph, so an object dragged out of the culling tree's bounds vanishes.
Move them to `Raytracer::enqueueWork` like Light mode (`Scene::translateLight`: the whole offset per work item, the
rebuild in the same item).

### Resolution

Object and Light mode's drags edit the scene model (`SceneSession`) and commit the whole of it; `SceneCompiler::apply`
moves or scales the object on the worker and rebuilds the scene graph in the same work item
(`DONE/object-explorer.md`).

## Proposed improvement (done part)

- Drag operations apply to the selected object/light instead of always the last one

### Resolution

The selection is the scene explorer's (F5, `SceneSession::selection`): Light and Object mode drag it, else the last
light or object.

## Proposed improvement (picking in the image)

- Ray-cast from the clicked screen pixel through the scene using the camera's view frustum
- Find the nearest intersection and identify the hit `SceneObject`
- Store the selected object/light index and highlight it visually (e.g., in the metrics panel)
- For light selection, pick the light nearest to the intersection point
- Show detailed per-object info in the metrics panel for the selected object (e.g., mesh KD-tree depth/node count, face
  count, bounding box size)

### Decisions (2026-11-29, the user's)

- Pick in the render instead of casting a ray on the UI thread (which never touches the raytracer's `Scene`): the
  primary rays leave an id of the object they hit per pixel, a click looks it up in the image shown.
- Object mode shows the edges of every object's axis-aligned bounding box projected onto the window; hovering an
  object highlights its edges, a left click selects it and shows its edges in the active colour. Panels in front take
  precedence: nothing behind them is hovered or picked.
- Light mode does the same for the lights: sphere and box lights by their glowing objects, point lights by a
  representative box about 20 pixels wide on the screen at any distance. A surface that isn't a light picks nothing in
  Light mode (in place of the light nearest to the hit).
- Camera mode doesn't interact with objects and lights: no boxes, no hover, no selection. Object and Light mode stay
  apart (merging them was left open): each picks only its own kind, so a point light's box inside an object or a
  glowing object inside a box don't compete, and the faint boxes stay fewer.
- Directional lights have no position: the explorer selects them. More light types (spot lights; a directional light
  with an anchor, which would get a box around it) are planned in `illumination-light-types.md` (done:
  `DONE/illumination-light-types.md`).

### Resolution

- raytracing: `RaytraceOutput::passIndexMap` (`PassIndexMap`, the image's resolution) holds per pixel the pass index of
  the object its primary ray hits first (`SceneObject::getPassIndex`, 0 for none, as an object index pass): the middle
  sub-sample of the first round writes it through `Raytrace::passIndex`, which only that primary ray carries. The
  worker loop takes the pending work and the render request under one lock: a request made while the work ran used to
  render without the work enqueued before it and leave that work pending until the next request.
- scenemodel: a rebuild numbers the objects (`pass_index.h`: 1 + the model object's index, `LightPassIndexFlag` with the
  light's index for a glowing object); `CompiledObjectInfo` gained a mesh's KD-tree nodes and depth, `lightInfos()` and
  `objectInfo` / `lightInfo` publish the glowing objects' bounds and single entries.
- raytracerui: `SceneSession::layout()` counts the edits that number lights or objects anew, `compiledLayout()` follows
  with the work; the window takes the frame's map with the layout compiled for it (in `notifyUpdate` on the worker),
  and `ScenePicker` reads the map only while the model keeps that layout (else only point lights' boxes pick until the
  next frame). `ScreenProjection` projects with the camera's frustum as the rays leave it (the image stretched over the
  window), `selection_box.h` gives the boxes (compiled bounds; a cube of `PointLightBoxPixels` around a point light;
  none for planes and directional lights), `drawSelectionOverlay` draws the edges of the mode's objects or lights into
  ImGui's background draw list: every one faintly (the nearest first, up to 60000 vertices, as the OpenGL 2 backend
  doesn't split draw lists beyond 16-bit indices: the Procedural scene's 8000 boxes would take 380000), the hovered one
  light blue, the selection orange; nothing in Camera mode. `WindowsRaytracerUI` hovers on mouse moves (not while
  dragging, cleared when the cursor leaves the window or moves onto a panel), selects on a left click in Object and
  Light mode (at most `CLICK_TOLERANCE` = 3 pixels of movement; further, Object mode's left-drag scales from the press
  on), and picks again after a new image or a mode change. The Metrics panel's Selection shows an object's form, faces,
  bounds (size and center) and a mesh's KD-tree, or a light's type, position and glowing object; the Controls panel
  lists the click.
- Tests: `RaytracerTest::passIndexMapNamesTheObjectThatEachPixelSees`; `SceneCompilerTest`'s pass indices and the
  glowing objects' bounds; `SceneSessionTest`'s layout and compiled infos (the teapot's KD-tree); `ScreenProjectionTest`
  (a point shows in the pixel whose ray passes it, cut-off edges); `ScenePickerTest` on a rendered map (each mode, a
  point light's box, an image of another layout); `SelectionOverlayTest` (what each mode outlines, 2000 boxes within
  the draw list's vertices, the point lights' boxes 20 pixels wide at any distance); `WindowsRaytracerUITest` sends
  mouse and key messages to a hidden window (hover, click, a click on nothing, Light mode, Camera mode leaving the
  selection, a drag that scales instead of selecting). All 2755 tests pass in Release. The three check renders (Cornell
  box, Lighting, Showcase) are byte-identical to the commit before, with the same ray counters.

## Open points (checked 2026-11-30)

- Not tried in the app yet: the boxes over the OpenGL image (where the objects show, the colours, the faint boxes of
  Object and Light mode), hovering and clicking with the mouse, the explorer opening the picked node, the Metrics
  panel's Selection. The tests pick in a rendered map and send mouse messages to a hidden window without OpenGL.
- No test covers the panels' precedence: `OpenGLWindowsRaytracerUI::forwardInputMessage` clears the hover while ImGui
  wants the mouse, and the overlay draws no hovered box then.

### Resolution

The user tried it in the app (2026-11-30): boxes, hovering and picking work; over a panel in front nothing is hovered
or picked, as intended. That manual check covers the panels' precedence; no automated test was added for it (it would
need a hidden OpenGL window in the test host).

## Commits

- `5c721b0` feat: scene explorer (F5) over a UX scene model and JSON scene files
- `70b66be` feat: pick objects and lights in the image (Object and Light mode)
