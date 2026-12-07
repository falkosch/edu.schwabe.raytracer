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

## Resolution

- `computeSphereIntersectionCoefficients` (`BoundingSphere.cpp`) takes the center's squared distance from the ray as
  `|oc - s d|^2` (one `negativeMultiplyAdd` and a dot product), and the origin's from the center, for a sphere behind
  the ray, as that plus `s^2`: no second dot product.
- The roots stay `s - q` and `s + q`. With a direction of length 1 the stable form gains nothing: `s - q` cancels
  only where the origin lies at the surface, and there `c = |oc|^2 - r^2` cancels just the same (either is off by
  about eps times the radius); far away `s` is much larger than `q`, and the root is as exact as its distance.
- Tests (`BoundingSphere_test.cpp`): 1024 rays from all around towards a unit sphere 2000 away and a sphere of radius
  0.0025 from 3.5 away, from its middle to 1.2 radii out, against the same rays' crossings in double precision: hit
  or missed beyond a thousandth of the radius from the rim, either crossing on the sphere within a thousandth of the
  radius. Both fail with the old difference.
- CSG benchmarks: of the six models with rays that hit the layer elsewhere than the nodes (1 to 11 of 4096 rays each)
  one ray is left, in the plate with 1025 spheres cut out: 3.94363 in the layer, 3.98323 in the nodes. In double
  precision the ray enters the plate's top at 3.943630 and a cutout 2.7e-5 later, at 3.943658: about `sameCrossing`
  (3.8e-5 there) apart, one surface to the nodes and two to the layer, by the placements' rounding. No sphere is
  missed or hit where it isn't.
- Timings (`intersection_benchmarks.cpp`, one run each, cycles): the sphere's test 14.4 before, 16.8 after; the
  sphere with its record 79.8 and 82.3; the death star 190 and 199 (placed 195 and 201).
  `Sphere::getIndividualIntersectionCosts` (17.6) stays.
- Renders (cornell-box, lighting, showcase; durations 0.61, 0.40 and 0.65 s before, 0.60, 0.38 and 0.64 s after, the
  cores as busy; 9145, 4435 and 4357 irradiance records either way):
    - Cornell box: 253 pixels differ, one by more than 2 of 255; the counters within 1e-5 (the root `CLAUDE.md`'s
      baseline follows).
    - Lighting: 1366 pixels differ, one by more than 2. 5300 fewer shadow rays find an occluder in the scene (31264 of
      15.0 M instead of 36555): false hits on the lights' small spheres, each of which had also left its sphere in
      the shadow cache, so the cache is tried 5.35 M times instead of 6.87 M and hits as often (1.30 M).
    - Showcase: 1016 pixels differ, 129 by more than 2, at the glass spheres' rims (grazing paths through the glass);
      the cache is tried 3.49 M times instead of 4.03 M.
- `clang-release`: its tests pass, and the three renders are byte-identical to MSVC's, with the same counters.

## Related backlog items

- `DONE/geometry-csg-many-operands.md`: the benchmarks and the brute-force check that found it.
- `DONE/geometry-analytic-forms.md`: `closestApproach` and the curved forms' precision.

## Commits

- `b3968c95` fix: the sphere's test keeps its digits on small spheres far away
