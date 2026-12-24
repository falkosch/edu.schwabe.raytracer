# Resources: let go of what no scene uses

## Motivation

`Resources` loads meshes, textures, gobos and photometric profiles once and keeps them in four maps for the app's
lifetime (`meshes`, `textures`, `profiles`, `gobos`). Nothing is ever erased: after the Meshes scene (33 meshes, about
1.3 million facets, each kept with its KD-tree) every other scene opened in the same run still holds them, and so do
the environment images (`sunny_sky.hdr`, the all-sky photo) of the scenes that had them. A session that browses the
catalog ends with all of `data/` in memory. Found by the code review of 2026-12-22 (`code-review.md`, M2).

Failed loads are cached too, and not alike: a mesh that doesn't load stays as a mesh without faces and a profile as
`nullptr`, both until the app exits (a file fixed on disk needs a restart), while a gobo that doesn't load is tried
again by each light that names it.

## Scope

### 1. Ownership

- Meshes are borrowed by raw pointer: `SceneCompiler::createObject` hands `resources->getMesh(...)` to
  `SceneObject::setForm(const Form*)`, CSG operands borrow them (`meshLookup()`), form lights read their facets.
  Textures go into `HDRImageShader` and `EnvironmentShader` as `HDRImage*`. Gobos and profiles are `shared_ptr`
  already.
- Either `Resources` hands out `shared_ptr<const Mesh>` / `shared_ptr<const HDRImage>` and keeps `weak_ptr`s (what
  no object holds any more goes by itself), or it stays the owner and `SceneCompiler` tells it after `rebuild()` and
  after an object's form or material changed which names the scene still uses (a sweep). The first is the smaller
  risk of a dangling pointer; the second keeps the pointers in the hot paths as they are. Decide by what the forms
  and shaders need to change.
- A mesh is mutable (`Mesh::deform`, `setTreeBalancer`): `Resources::setMeshTreeBalancer` goes over all loaded
  meshes and must keep working.

### 2. When to let go

- Not at once: Reload, and switching between two scenes back and forth, would load the same files again (the Meshes
  scene takes seconds). Keep what the last scene used until the next one is compiled, or a budget of bytes with the
  least recently used going first.
- Everything runs on the render thread (`SceneCompiler::apply` in the work queue): no render reads a resource while
  it goes.

### 3. Failed loads

- One rule for the four kinds: a failed load is logged once per scene compile and tried again at the next compile
  (the explorer's Reload then picks up a fixed file), not kept as an empty mesh or a null profile forever.

### 4. Measure

- The process's private bytes after opening the catalog's scenes one after the other, before and after; the time to
  open Meshes, another scene, and Meshes again.

## Constraints

- Renders stay byte-identical; no cost per ray (the pointers the forms and shaders read stay plain pointers).
- Tests: a resource that no scene names any more is released (its `weak_ptr` expires, or the map has no entry); one
  that two objects share is loaded once; a load that failed is tried again by the next compile.

## Key files

- `sources/raytracing/include/raytracing/scene/Resources.h`, `sources/raytracing/src/raytracing/scene/Resources.cpp`
- `sources/scenemodel/src/scenemodel/SceneCompiler.cpp` (`createObject`, `meshLookup`, `compiledLight`,
  `compileChannel`, the background)
- `sources/raytracing/include/raytracing/scene/SceneObject.h` (`setForm`, owned and borrowed forms)
- `sources/raytracing/src/raytracing/geometry/forms/csg/CSGLayerOperand.cpp`, `CSGOperand` (borrowed meshes)
