# Object picking (done parts)

Carved out of `.backlog/object-picking.md`. Selecting objects and lights by clicking into the image stays open there.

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

## Commits

- `5c721b0` feat: scene explorer (F5) over a UX scene model and JSON scene files
