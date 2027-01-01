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
