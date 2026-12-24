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

## Resolution

Decided with the user: `Resources` stays the owner and is told by the scene's build what is used (a sweep; the forms
and shaders keep their plain pointers), and it keeps what the scene before used until the next one is built.

- Each entry of the four maps (now private) keeps the scene that fetched it last. `beginScene()` says that another
  scene is opened or reloaded (`SceneSession`'s worker, by `generation()`); the first build after it
  (`SceneCompiler::rebuild` between `startBuild()` and `finishBuild()`) releases what neither it nor the scene before
  fetched, and logs how many. Edits, also those that rebuild, are no other scene and release nothing. The three
  built-in meshes stay. Without `beginScene` (the tests' and the benchmarks' compilers) nothing is released.
- `rebuild` clears the scene's objects before `startBuild` and fetches everything again before `finishBuild`, so no
  form or shader points at what goes. `setMeshTreeBalancer` goes over the meshes held, as before.
- Failed loads, one rule: the failure is kept for its scene (an empty mesh, no texture, gobo or profile: loaded and
  logged once, where a missing texture or gobo was read again by every channel or light), forgotten by the next
  scene's `startBuild` and tried again; `retriesLoads()` makes `SceneCompiler::apply` rebuild then also where the
  structure stayed, so Reload picks up a fixed file.

Measured (a temporary test, removed again: a `SceneCompiler` opening the catalog's 26 scenes in turn, release build,
the process's private bytes after each; 50 MB before the first):

| | before | after |
|---|---|---|
| after the last scene (Dispersion) | 578 MB, 61 meshes, 27 textures | 105 MB, 3 meshes, 1 texture |
| the most (Interior) | 587 MB | 429 MB |
| after Meshes | 261 MB | 227 MB |
| Meshes, the Cornell box, Meshes again | 0.65 s, 0.00 s, 0.00 s | 0.67 s, 0.00 s, 0.00 s |
| Meshes after 19 other scenes | 0.00 s (still held) | 0.67 s (loaded again) |

Checks: the previews of the Cornell box, Lighting, Showcase, Meshes and Interior byte-identical with equal counters;
1229 raytracing, 266 scenemodel and 64 raytracerui tests in release, high-precision and clang-release. Nothing per
ray changed. Tests: `ResourcesTest::releasesWhatTheLastTwoScenesDontUse`, `triesFailedLoadsAgainWithTheNextScene`,
`SceneSessionTest::theSecondSceneAfterItReleasesAScenesFiles`.

Not done: a budget of bytes (two scenes' files are the bound); a file fixed on disk is picked up by Reload or
another scene, not by an edit.

## Commits

- `32a8e84e` fix: Resources lets go of what the last two scenes don't use: each mesh, texture, gobo and profile keeps the scene that fetched it last; SceneSession tells of another scene (opened, reloaded: beginScene), and SceneCompiler::rebuild fetches all its files between startBuild and finishBuild, which releases what neither that scene nor the one before fetched (the built-in meshes stay; edits release nothing). A file that didn't load is kept as that for its scene (read and logged once) and tried again by the next scene's build, also where the structure stayed (retriesLoads): Reload picks up a fixed file. The maps are private, counts() tells how many are held. The catalog's 26 scenes opened in turn: 105 MB of private bytes at the end instead of 578; images and counters byte-identical
