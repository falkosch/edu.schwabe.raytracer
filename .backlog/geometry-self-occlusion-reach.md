# Self-occlusion offset that depends on the ray's reach

## Motivation

A ray that starts on an object and faces into it (`transformRayCastToObjectSpace` in `SceneObject.cpp`) gets its origin
moved back from its far point, by a fraction of the ray's reach: `SelfOcclusionEpsilon` (1/512) times 1 to 3, so 0.2 to
0.6 % of it. The reach is whatever is left when the object's turn comes:

- Reflected, refracted and diffuse rays start with an unlimited reach (the largest float). Where the object is tested
  first, the moved origin is about 1e36 away, where the intersection has no precision left, and the ray misses its own
  object.
- Where another object was hit before, the reach is short and the offset small, and the ray can hit its own object.

So what such a ray hits depends on the order in which the objects are tested, that is on the scene's tree. Found while
choosing the leaf size of scene-level trees (`DONE/geometry-kdtree-updates.md`, 2026-12-02): testing the objects in the
scene's order instead of the tree's (leaves of up to 2 objects), 24 of 4.9 M nearest queries of Cornell box's fast
preview and 39 of 5.5 M of Showcase's met another object. All of the logged ones start on one of the two objects, with
an unlimited reach. In Showcase this shows in 18 pixels that differ by more than 2 of 255 between leaf sizes of 2 and
16. Which of the two results is right isn't known for each: a ray that faces into the surface it starts on may come from
a smoothed normal, and then should miss the surface next to its origin, but not the far side of its object.

## Scope

- Make the offset independent of the reach: by the origin's magnitude and the object's size, or with the reach limited
  to the object's extent (the far side of its bounds) before the offset.
- Test it: a ray from a mesh's surface into the mesh finds the same with an unlimited reach as with a finite one, and
  whichever object is tested first.
- The three default renders change where such rays were wrong (glass and glossy meshes); compare them by eye and by the
  counters, and take the new baseline into `CLAUDE.md`.

## Related backlog items

- `DONE/geometry-kdtree-updates.md`: how the order of the leaves shows in the images
- `geometry-kdtree-axis-aligned-rays.md`: a cause of missed hits in the trees
