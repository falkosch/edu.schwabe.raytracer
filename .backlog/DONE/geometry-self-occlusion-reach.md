# Self-occlusion offset that depends on the ray's reach

Moved from `.backlog/geometry-self-occlusion-reach.md`.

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

## Resolution

Done 2026-12-02. There is no offset any more: a ray starts at the hit's object-space vertex, and only the ray's own
object leaves out the place where it starts, exactly and not by an epsilon (`transformRayCastToObjectSpace`).

- A mesh leaves out the origin's facet, a plane is never met again, a sphere or box only where the ray leaves it on the
  far side (`BoundingSphere`, `SplittingPlane`, `AxisAlignedBoundingBox`; the two with a far side tell a start on it by
  the middle between entry and exit, which isn't ahead then). The other forms, which the scenes use for opaque housings
  and emitters only, are as before.
- Other objects get no origin: two objects that share a mesh or form left out the same facet or form of each other.
- Tests: `SceneObject_test` (the far side of a mesh and of a sphere and box at any reach, an object that shares the
  origin's mesh, the order of the objects); all failed before.

**Surfaces seen from inside.** Most of the rays that the offset moved were shadow rays, not the glossy or refracted ones
the item is about: 1.43 of 1.62 M in Showcase start on the inside of glass and go to a light outside. The offset put
their origin behind the surface, so that sphere, box and plane stopped them, by accident. `SceneShader::sampleLighting`
now says it: a surface seen from inside its object gets no light from outside (by the geometric normal; by the smoothed
one, the silhouettes of smooth meshes lose a little light). That also saves the shadow rays and removes false highlights
inside the glass dragon (`SceneShaderTest::surfacesSeenFromInsideGetNoLightFromOutside`).

**Checked against testing every object** without a tree, the object a ray starts on included, in the scene's and in the
reversed order (fast previews of Cornell box, Lighting, Showcase and Meshes; 14.0 M nearest and 40.5 M any-hit queries):
no difference in a distance or an object, no missed and no additional hit.

**Renders** (together with `DONE/geometry-kdtree-axis-aligned-rays.md`; the durations are medians of 5 alternating
runs):

| Scene       | Pixels that differ | by more than 2 | at most | Shadow rays      | Nodes visited   | Duration         |
|-------------|-------------------:|---------------:|--------:|------------------|-----------------|------------------|
| Cornell box |               1148 |              7 |     101 | 12.16 to 11.92 M | 43.1 to 41.4 M  | 1.114 to 1.092 s |
| Lighting    |                  0 |              0 |       0 | 15.01 M          | 20.5 M          | 0.411 to 0.378 s |
| Showcase    |               3914 |            406 |     119 | 13.24 to 12.25 M | 122.1 to 99.8 M | 0.862 to 0.782 s |

The pixels that differ lie in the glass teapot and the glass dragon; the images look the same. Lighting's duration is
within its noise.

## Related backlog items

- `DONE/geometry-kdtree-updates.md`: how the order of the leaves shows in the images
- `DONE/geometry-kdtree-axis-aligned-rays.md`: a cause of missed hits in the trees

## Commits

- `21a938b` fix: rays hit the same at any reach and order of the objects, also in split planes
