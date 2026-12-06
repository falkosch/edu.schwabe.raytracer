# The sphere's test loses its digits on small spheres far away

## Motivation

`primitives::BoundingSphere`'s test (`computeSphereIntersectionCoefficients`, the geometric method of Real-Time
Rendering 3), which `Sphere` and its spans take, computes the squared distance of the center from the ray as
`|oc|^2 - s^2` (`oc` from the origin to the center, `s` its projection on the direction). That difference cancels where
the sphere is small for its distance: in the sphere's own space (radius 1) a sphere a thousandth of its distance across
has `|oc|^2` of about 10^6, whose last bit in single precision is 0.06 of the squared radius.

Found by the CSG layer's benchmarks (`DONE/geometry-csg-many-operands.md`, `csg_benchmarks.cpp`): of 4096 rays from 3
to 4 away, up to 15 hit spheres of radius 0.0025 to 0.025 elsewhere in a layer than in a tree of CSG nodes or in a
layer whose operands keep matrices (the placements round differently). A brute-force check in double precision (all
operands' spans and the counting rule) found either side wrong:

- a false hit two radii before a sphere (a layer of 10^5 spheres on a plate: 3.2119 where the ray enters at 3.2174);
- a grazing hit missed (a layer of 10^4: 3.6928 where the ray enters at 3.6713, CSG nodes 3.6730);
- a hit 0.06 before any sphere (CSG nodes over 1025 spheres: 3.0615 where the ray enters at 3.1222).

Scene objects meet it too: an object-space sphere scaled small and far from the camera (a 1 cm ball 5 m away, 1/500).
The curved forms count their distances from the ray's nearest point to the origin (`closestApproach`) and keep their
precision; the sphere doesn't.

## Scope

- The center's squared distance from the ray as `|oc - s d|^2` (Haines, Guenther and Akenine-Moeller: "Precision
  Improvements for Ray/Sphere Intersection", Ray Tracing Gems, 2019, chapter 7), or from `closestApproach`; the nearer
  root by the stable form where the other one cancels (`c / q`).
- Time the sphere's test (`intersection_benchmarks.cpp`: 17.8 cycles) and the death star before and after.
- Checks: the CSG benchmarks report no ray that hits the layer elsewhere than the nodes (or only where the operands'
  placements differ in rounding); a test of a small sphere far away against its distance in double precision. The
  default renders change in the last bits wherever a sphere is hit: compare the images and counters with those before.

## Related backlog items

- `DONE/geometry-csg-many-operands.md`: the benchmarks and the brute-force check that found it.
- `DONE/geometry-analytic-forms.md`: `closestApproach` and the curved forms' precision.
