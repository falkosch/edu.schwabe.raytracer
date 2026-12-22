# Scene edits: hand over what changed, not the whole model

## Motivation

Every edit in the explorer, every frame of a drag in Object or Light mode, hands the whole scene model to the render
thread: `SceneSession::submit()` copies `current` into a `shared_ptr<const SceneModel>` on the UI thread, and
`SceneCompiler::apply` compares every light and every object of it with the model applied before
(`model.objects[index] != applied->objects[index]`: names, notes, forms with their operands and profiles, materials
with their channels and measured spectra) to find the one that changed. For the catalog's scenes of tens of objects
that is nothing. The Procedural scene has 8000 objects and 343 lights: a drag of one slider copies and compares all
of them 30 to 60 times a second, on the UI thread and on the render thread, before each preview. Found by the code
review of 2026-12-22 (`code-review.md`, S2; the compiler's own second copy of the model is gone since then: it keeps
the shared model it is handed).

The panels pay the same way for what they read back: `drawSelectionOverlay` copies all objects' or lights' infos
(`SceneSession::objectInfos()`, `lightInfos()`, under a mutex, a `shared_ptr` per mesh's tree) on every paint in
Object and Light mode.

## Scope

### 1. Measure first

- The Procedural scene: the UI thread's time in `submit()` and the render thread's in `apply` per edit of one
  object's material and of one light (`QueryPerformanceCounter` around them, logged), against the preview's render
  time. The frame time of the overlay in Object mode. Without a visible cost there, close this item as not worth it.

### 2. Candidates

- Objects and lights as `shared_ptr<const ObjectModel>` / `LightModel` in the model (copy on write per element): a
  hand-over copies 8000 pointers instead of 8000 objects, and `apply` compares pointers before it compares values
  (what the UI didn't touch is the same pointer).
- Or the session names what it edited (an object's index, a light's, the environment) with the hand-over, and
  `apply` looks only there. Edits that replace each other in the queue must add up (the hand-over that replaces a
  pending one carries both sets), which is where the whole-model hand-over is simple and safe today.
- The infos: a revision counter beside them (advanced by `apply` when an info changes), the overlay and the picker
  keeping their copy until it moves.

### 3. Constraints

- A hand-over that replaces a pending one still loses nothing (`sources/raytracerui/CLAUDE.md`, `SceneSession`).
- The UI thread still reads and edits only its own model; the render thread still compiles from an immutable one.
- `SceneSession`'s and `SceneCompiler`'s tests pass unchanged; a new test edits one object of many and checks that
  the others' compiled objects aren't touched (their shaders' addresses stay).

## Key files

- `sources/raytracerui/src/SceneSession.cpp` (`submit`, `Worker::run`), `include/SceneSession.h`
- `sources/scenemodel/src/scenemodel/SceneCompiler.cpp` (`apply`, `sameStructure`, `objectInfos`),
  `include/scenemodel/SceneModel.h`
- `sources/raytracerui/src/selection_overlay.cpp`, `ScenePicker.cpp`
