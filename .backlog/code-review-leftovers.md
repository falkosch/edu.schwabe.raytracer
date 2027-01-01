# Open points of the code review of 2026-12-29

## Motivation

A review of the whole project on 2026-12-29 had 84 findings; they and a second reading of what it had left out are in
`.backlog/DONE/code-review-leftovers.md`. This file keeps what that second reading found and nobody needs today: no
scene shows any of it.

## Scope (still open)

### 1. Rays in the plane of a cap

A ray that lies exactly in the plane of a cylinder's cap, a rounded cylinder's or a round box's face gets half of its
chord as its span, and its reverse the other half (`CappedConeGeometry.cpp:73`, `RoundedCylinderGeometry.cpp:85`,
`RoundBoxGeometry.cpp:73`: the cap's lane lands at the closest approach). `sources/primitives/CLAUDE.md` says that a
ray in the plane of a box's face meets the box. A light or a camera at exactly a cylinder's top's height, or a CSG
inside test, can have such a ray.

- The same lines divide by `Nudge + dy`, which is 0 for `dy == -1e-12`.

### 2. Latent

- `addTubeSpans` (`tube_spans.cpp:42`) sorts an entry before an exit at the same distance, and would drop the second
  of two spans that touch there. No form gives such spans today.
- The sliver test of `form_facets.cpp` (`addFacing`) would drop the sides of a revolved form thinner than 1e-5 of its
  height.
- `pow(1, infinity)` and `pow(NaN, 0)` of the vector types are NaN, `std::pow`'s 1: what `exp(exponent * log(v))`
  gives. Not documented.
- The 8-lane 64-bit types have no `swizzledBlendMasked`, `v_i32_8` and `v_ui32_8` do: code that used it with `Int8`
  wouldn't build in high precision. Nothing uses it.

### 3. Decisions to look at again when a scene asks for it

- CSG hits that ask for a footprint search their bound again (G7), and `CausticPairs` has an entry per caster and
  light (F3): the reasons not to build them are in the done file.
- The spectral contexts are built anew per frame, by the threads (R7: 13 ms of the Procedural scene's frames, 8 ms of
  Halloween's). Kept between frames they would cost nothing where the view alone changed: what of a context depends
  on the frame would have to be split from the lights' set-up first. Not looked into.

### 4. Not read

The data tables, most headers, `Mesh::findSpans`' watertight test and the machine code beyond `packedConstant`'s.
