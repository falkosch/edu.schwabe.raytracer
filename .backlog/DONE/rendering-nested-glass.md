# Glass within glass

## Motivation

A ray inside a transmissive object knows one thing: that it is inside something. It culls front faces
(`SceneObject::cullingFor`), so all it meets are back faces, and the first back face is taken as the way out into air,
whichever object it belongs to. Glass within glass, an ice cube in a drink, a liquid in its glass, a bubble in water,
isn't what it should be:

- The inner object's surface refracts by its own index against air, not against the glass around it.
- After the inner object's back face the ray counts as outside, while it is still in the outer glass: the outer
  glass's absorption ends there, and its real exit is a back face met "from outside".
- The inner object is never entered: its front face is culled. Only its back face shows.

The photons of the caustics had the same model and know their medium since `.backlog/DONE/code-review-leftovers.md`
(F2: `CausticPhotonTracer`'s `Flight::medium`; a photon stays inside until it meets the back face of the object it
entered). That fixes their absorption, not the three points above.

## What is there

- The camera's rays: `Raytracer::trace`'s `leavingMaterial` (`frontfaceCulled(raytrace.rayCast) &&
  objectShader.mayTransmit()`), the three transmission paths (mirror, dispersed, rough), each of which sets the next
  ray's culling by whether it is inside.
- The shadow rays: `SceneShader::transmitShadowRay` and `findOpaqueInside`, which pass what lets light through inside a
  filled object "as if it weren't there" (`ObjectGeometry::isFilled`).
- The scenes work around it: the Dispersion scene's puddle absorbs all that enters, the Space Station's glasses with
  liquids are modelled as one solid each.

## Sketch

- A ray carries the media it is in: a small stack of objects (pbrt's and Schmidt and Budge's "Simple Nested
  Dielectrics in Ray Traced Images", 2002, with priorities where solids overlap), or at least the one it is in and the
  one around that.
- Inside, front faces count again for objects other than the ray's own: entering the inner object refracts by the
  ratio of the two indices, leaving it leads back into the outer one, whose absorption goes on.
- The shadow rays' straight chord through glass adds up the absorption of every medium along it.
- Costs: inside glass a ray no longer culls the front faces of other objects (more tests), and each transmission reads
  and writes the stack. Scenes without nested glass should render byte for byte as before.

## Verification

- A ball of clear glass in a ball of dark glass: the light behind both by the camera's rays, the shadow rays and the
  photons against the product of the two absorptions (the photons' test is `trace_caustics_test.cpp`'s
  `glassAroundGlassAbsorbsBehindTheInnerOneToo`).
- A bubble of air in water (index 1 in 1.33) looks like one: total reflection at its rim.
- The three check scenes byte-identical, the Dispersion and Space Station scenes as before.

## Resolution

Built as proposed: a ray carries the objects it is inside of.

- `RayMedium` (an object's id, its index against air at the d line and per wavelength, its absorption lengths) and
  `RayMedia` (up to 4 within each other, the innermost last; the ids in a `Size4`, one compare per object test).
  `Raytrace::media` points to the ray's, `RayCast::insideIds` to their ids.
- Culling (`SceneObject.cpp`'s `cullingFor`): a ray inside sees the back faces of the objects it is in and the front
  faces of all others. A ray without media keeps the rule it had.
- At a hit (`Raytracer::trace`, `RayMedia::meet`) the surface's indices are set against the medium on its other side,
  before the refraction and the Fresnel reflectance read them. `traceTransmission` gives the refracted rays their
  media (`beyond`) and what absorbs along their way (`absorbing`: the object entered, or the one around that left).
  Reflections, diffuse and glossy rays stay in the hit's media (`Raytrace::within`).
- Shadow rays (`SceneShader::findOpaqueInside`): the parts of an object's chord in transmissive objects inside it
  absorb by their own lengths and pass their surfaces by the two indices; the outer object absorbs over the rest.
- Photons (`CausticPhotonTracer::Flight::media`) the same way as the camera's rays.
- The camera's medium is its primary rays' first (`ViewMedium::enter`).

### Verification

- `RayMedia_test` (5), `RayCast_test` (`aRayKnowsTheObjectsItIsInsideOf`), `Raytracer_test`:
  `glassAroundGlassAbsorbsBehindTheInnerOneToo` (a block of an absorption length of 0.5 around a clear ball:
  exp(-1.2) of the light, and exp(-0.8) the other way round, within 0.01), `glassWithinGlassRefractsByTheTwoIndices`
  (a ball of the block's index is no surface, 0.96^2; a bubble of air met at 60 degrees reflects all; water in glass
  reflects 0.35 % per face), `aShadowRayThroughGlassInGlassTakesEachOnesAbsorption` (exp(-1) within 0.01).
- The photons' test expected 0.018, what a photon loses that is in the block all the way (2 deep). In the clear ball
  it is in the ball: 0.045 (at most exp(-2.8) = 0.061), now expected within 0.012.
- All tests pass: release 6627 (vectorization 3840, primitives 137, shading 113, raytracing 1927, scenemodel 495,
  raytracerui 115); high-precision and clang-release build, their primitives and raytracing tests pass.
- Previews against the build before, byte for byte: Cornell box, Light Colors, Studio (their counters and records
  too), Materials, Forms, Scattering, Outdoors, Portrait, Fog Shapes, Alien Sky, Infrared Garden, Interior, Lens,
  Meshes, Textures, Night Yard, Neon, Space Station. Halloween differs by 1 of 255 in single pixels, Thermal Kitchen by
  up to 3 in a patch of 30 x 46 pixels. Dispersion in 0.2 % of its pixels (glints in the crystal column's tip and at
  the spectroscope prism's lower edge): the two differ only together, less with the crystal 0.03 farther from the
  prism and not at all with 0.1, so its tip reaches into the prism, and rays in one now enter the other (overlapping
  solids, open point 4 of `../rendering-nested-glass.md`). The crystal stands 0.1 farther from the prism now (z 0.72),
  where both builds render the scene alike (Whitted, byte for byte), and the README's screenshot is new.
- `../rendering-nested-glass/nested.json` with `before.png` and `after.png` (previews): water and ice in a tumbler with
  a bubble, a clear core in dark glass (invisible now), a bubble in dark glass (a bubble now).

### Performance

Paired runs against the build before (one thread each on a P-core of its own, swapped per round, the `Pass trace`
CPU times' ratios): Cornell box 0.990 +- 0.013, Light Colors 1.007 +- 0.012, Studio 1.004 +- 0.014 (8 rounds each),
Dispersion 1.005 +- 0.014, Materials 0.998 +- 0.011 (6 rounds): nothing measurable. No profile was taken, as no scene
got slower.

### Left open

`../rendering-nested-glass.md`: absorption after a reflection inside a medium, shadow rays that start inside an
object, deeper nesting along a shadow ray, priorities for overlapping solids, open sheets, the view medium's
dispersion, a catalog scene that shows it.

## Commits

- `d3e111a1` feat(raytracing): glass within glass: a ray knows the objects it is in (camera rays, shadow rays,
  photons, the camera's medium)
