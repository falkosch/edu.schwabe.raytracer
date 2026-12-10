# A tube light's outline without the sort

## Motivation

A tube light seen from its side lights by its outline (`SpotLightPatch::shapeOutline`): the caps' polygons of
`DiscEdges` = 32 corners each, projected from the hit onto the plane through the axis facing it, and the convex hull
of their 64 points (`convexHull` in `SpotLightPatch.cpp`: Andrew's monotone chain, the points sorted along the axis by
`std::sort` over an index array, then one point at a time). It runs per hit and tube light (`samplePatchLight`), at
the hits of diffuse rays too: the Lamps scene has 12 tubes, Light Shapes 2. A sampling profile (`/Z7`, `/DEBUG`,
2026-12-10; the shares of the render's busy samples, inclusive):

| Scene                      | samplePatchLight | shapeOutline | convexHull | its sort |
|----------------------------|------------------|--------------|------------|----------|
| Lamps, 10 previews         | 78.8 %           | 64.2 %       | 41.9 %     | 25.6 %   |
| Lamps, full render         | 83.8 %           | 58.9 %       | 39.1 %     | 22.3 %   |
| Light Shapes, 10 previews  | 87.9 %           | 56.8 %       | 30.8 %     | 18.5 %   |

(Light Shapes' `shapeOutline` includes its discs, whose polygon is cheap; its hull is the two tubes'.) The rest of
`shapeOutline`, 18 to 26 %, is the projection of all 64 corners and `measure` of the hull's polygon (about half the
corners: the far side of each cap and two bridges).

The sort is what the geometry doesn't need: each cap's corners lie in order around a convex polygon, and so do their
projections (a central projection from a point keeps a convex polygon convex and its corners' order where all of it
lies in front of the point, which holds here: the hit is farther from the axis than the radius, else the cap's path
takes it).

## Scope

1. **The hull of two convex polygons.** Take the two projected caps as the convex polygons they are: the two bridges
   between them (their common outer tangents: Toussaint's rotating calipers, or the support of each corner's edge
   against the other polygon's corners 8 at a time), and the corners from one bridge to the other in each cap's
   order, gathered by an index vector (`aroundLanes`). Or, closer to the current code, Andrew's chain over the caps'
   monotone chains merged instead of sorted. The same corners as now, so the images stay byte-identical (where the
   hull's corners are the same; collinear and coincident corners need care, `turnsLeft` drops them).
2. **The bridges from the geometry.** Seen from a point at the distance d from the axis, a cylinder's silhouette
   lines are its generators at the angles +-acos(r / d) from the direction toward the point, in both caps alike.
   The hull's corners are the caps' corners between those angles on each cap's far side, so the arcs' first and last
   corners come from the angle (the corners nearest it, checked against the hull of the 32-gons: a corner just past
   the angle can still be on it) without a search, and only the kept corners need projecting. A variant takes the
   tangent points themselves as corners (the cylinder's exact outline, not the 32-gons'): closer to the exact light,
   but it changes the images; measure it against a fine reference.
3. Whatever remains of `shapeOutline` (the projections, `measure`) by the *Scalar code in vectorized code* patterns of
   `CLAUDE.md`, after 1 or 2.

### Resolution

Items 1 and 2 together (`tubeHull` in `SpotLightPatch.cpp`): corner i of both caps projects to the same t, at s that
differ by the tube's length scaled alike (both caps' corners lie at the same height over the point's plane, corner by
corner), cap 1's at the greater s. So every corner that isn't on cap 0's arc from its lowest corner by its least s to
its highest, or on cap 1's from its lowest by its greatest s to its highest, lies between two that are, at its t. The
arcs' ends are each cap's extreme corners in t, found in lanes (the extremes of 4 blocks, the corners equal to them as
the bits of a mask), the way around each cap by the turn of three of its corners; a Graham scan over the two arcs,
from cap 0's corner of the least s (of those the least t, Andrew's first corner), drops the corners that don't turn
left: those on the bridges between the caps (collinear where both caps' extremes are the same corner) and within
rounding of them. So the polygon is the monotone chain's, in its order, but where a corner lies within rounding of a
bridge: both hulls compared at every hit, 280 of the Light Shapes full render's 22.9 million differ, their areas within
2e-8, 1 of the Lamps full render's 149 million. The exact outline (the tangent points as corners) isn't taken: it would
change the images, and the 32-gons light within 1 % of the cylinder (`aTubeLightsAsItsSilhouette`).

That comparison found 51 hulls in the Lamps full render that differed by up to their whole area, both wrong: points on
the partitions on the extensions of the tubes' axes, beyond a cap and 1.0001 to 1.003 radii from the axis. The caps'
polygons have the disc's area, so their corners lie 1.0032 radii from the axis, and from such a point the corners
facing it lie behind it and projected to the wrong side of the plane (s = 328 between its neighbours' -53 and -37);
the side's hull took the point only from 1.0001 radii on. Now a point within the corners' reach takes the cap that it
sees (the side it sees edge-on), and one beside the tube there lies within the caps' prism, as on the tube, and gets no
light. `beyondACapAtTheRadiusItLightsAsTheCap` (the Lamps scene's tube, points 0.05 to 1.5 beyond the cap, 1.0005 to
1.003 radii from the axis): without the change 1.45 instead of the surface integral's 0.224.

Against the build before: the Cornell box, Lighting, Showcase and the Light Shapes preview byte-identical with the same
counters; the Light Shapes full render 6 pixels within 2/255 (points within the corners' reach as well: the hull alone
left it byte-identical); the Lamps preview 160 pixels, up to 30/255, the full render 24, up to 8/255: the partitions at
the tubes' ends without the yellow-green specks that the corners behind the points lit.

Item 3: what remains of `shapeOutline` is `measure` (25 to 29 % of the Lamps scene's renders; its triangles, centroid
and Lambert's sum 8 corners at a time, the cost of a polygon of about 34 corners) and the projections (4 %), both in
lanes already; nothing of the patterns is left there.

The build before against the build after (the hull, before the change at the cap's reach, which takes a few hits
another way), the medians of 9 alternating previews and 3 full renders, CPU time of the `Pass trace` line:

| Scene        | Preview                  | Full render            |
|--------------|--------------------------|------------------------|
| Lamps        | 0.631 (31.4 s to 19.8 s) | 0.645 (481 s to 311 s) |
| Light Shapes | 0.827                    | 0.769                  |
| Cornell box  | 0.978                    |                        |
| Lighting     | 1.008                    |                        |
| Showcase     | 0.997                    |                        |

The profile after (shares of the busy samples; before in parentheses):

| Scene                      | shapeOutline    | the hull        |
|----------------------------|-----------------|-----------------|
| Lamps, 10 previews         | 45.5 % (64.2 %) | 11.8 % (41.9 %) |
| Lamps, full render         | 38.7 % (58.9 %) | 8.9 % (39.1 %)  |
| Light Shapes, 10 previews  | 29.1 % (56.8 %) | 4.4 % (30.8 %)  |

In CPU time the hull takes a sixth of the monotone chain's (Lamps: 2.3 s of a preview's 19.8 against 13.2 s of 31.4).

## Tests

- The new outline against `convexHull`'s for points all around tubes of several proportions (thin and long, short
  and wide, points near the axis' extension and near the surface): the same corners in the same order, or within
  rounding of the same area and form factor
- `ShapeLightGeometry_test`'s `aTubeLightsAsItsSilhouette` and `shadowRaysEndWhereTheyEnterTheTube` pass as they are

### Resolution

`ShapeLightGeometry_test`'s `aTubesOutlineIsTheHullOfItsCaps`: four tubes (radius 0.02 to 0.4, half-length 0.1 to
1.5) seen from points beside them and beyond their caps, near and far, the whole tube above the horizon: the outline
is convex and counterclockwise from its corner of the least u, its corners are the caps' projected corners (computed in
double precision in the test) and it holds all of them. `beyondACapAtTheRadiusItLightsAsTheCap` for the points within
the reach of the caps' corners.

## Checks

- The three check renders (`CLAUDE.md`, *Rendering a scene*): no tube lights, byte-identical.
- The performance review (`CLAUDE.md`): Lamps and Light Shapes, previews and full renders, against the build before:
  the shares of `shapeOutline` and `convexHull`, the render times, paired runs; their images byte-identical for
  scope item 1, compared within rounding (and against a fine reference, for the exact outline) otherwise.

## Key files

- `sources/raytracing/src/raytracing/shading/SpotLightPatch.cpp` — `shapeOutline`, `convexHull`, `measure`
- `sources/raytracing/include/raytracing/shading/LightPolygon.h` — `DiscEdges`, `MaxVertices`
- `tests/raytracing.native-test/src/raytracing/shading/ShapeLightGeometry_test.cpp`

## Commits

- `e6c9349` perf: a tube light's outline without sorting its caps' corners: each cap's arc in its own order, scanned
  for left turns (the Lamps scene in 37 % less CPU time)
- `ca21888` fix: points beyond a tube's cap within its polygon corners' reach of the axis take the cap (corners behind
  them lit the Lamps scene's partitions up to 6.5 times too bright)
