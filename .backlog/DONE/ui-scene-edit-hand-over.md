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

#### Resolution

Measured in the Procedural scene (8000 objects, 343 lights; release build, 21 edits each, the median and the least;
a temporary test of `raytracerui.native-test` that timed `SceneSession::commit()`, the work it handed over and
`drawSelectionOverlay` at 1024 x 1024, not kept):

| Edit                    | `commit()` on the UI thread | The work on the render thread |
|-------------------------|-----------------------------|-------------------------------|
| an object's roughness   | 4.3 ms (3.4)                | 7.2 ms (4.1)                  |
| an object's translation | 3.2 ms (3.0)                | 5.5 ms (4.4)                  |
| a light's position      | 3.2 ms (2.9)                | 3.9 ms (3.7)                  |
| none                    | 3.8 ms (3.0)                | 5.7 ms (3.9)                  |

The work with no edit at all takes what the edits take: the comparison, the infos and statistics published anew
and the model before released, about 0.5 microseconds per object each way. The overlay's frame in Object mode
takes 1.4 ms (1.0; 41920 vertices), 0.4 ms (0.3) of it the copy of the objects' infos; in Light mode 0.05 ms.

The scene's preview takes 3.8 s (512 x 512, 32 threads): the hand-over and its work are 0.2 to 0.3 % of the render
they come before, and the UI thread's 3 to 4 ms per edit and 1.4 ms per paint stay within a frame of 16.7 ms. No
visible cost: closed as not worth it, as the scope says. None of the candidates below was built; they stand as
they were, for a scene of far more objects whose preview is still fast (the costs grow with the objects, a
preview's time with what the rays see).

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
