# Glass within glass: what is left

## Motivation

A ray knows the objects it is inside of since `DONE/rendering-nested-glass.md` (`RayMedia`): it enters glass within
its glass by the two indices, and the outer one absorbs again behind the inner one, for the camera's rays, the shadow
rays' chords and the photons. Found on the way, none of them built:

## Open points

1. **What a surface reflects back into a medium isn't absorbed on that way.** Only a refracted ray's way is
   (`Raytracer::traceTransmission`'s `absorbing`): after a total reflection inside glass, or off an inner object's
   surface, the ray's way costs nothing. It was so before glass within glass. Mending it changes every image with
   tinted glass (the three check scenes' too): the absorption would go where the ray is traced (`Raytracer::trace`,
   by `Raytrace::media`'s innermost) instead of where it is refracted.
2. **A shadow ray that starts inside an object** (a stone in a pond, an inner object's surface) takes the
   transmissive objects between it and the surface as objects in air: their indices against air, and the outer
   object's absorption only from the last of them on (`SceneShader::transmitShadowRay`'s first branch).
3. **Shadow rays know two levels.** An object within an object within the one the chord passes counts as the middle
   one's medium (`SceneShader::findOpaqueInside`'s `coveredUntil`).
4. **Solids that overlap** without one being inside the other: the one entered last is the medium. Schmidt and Budge
   (2002) give each a priority, so that a liquid can be modelled a little larger than its glass's hollow. Until then
   a liquid must lie inside its glass's solid (a glass modelled as one solid with the liquid in it), or touch nothing.
5. **An object that isn't closed** (a single sheet as a pane) has an inside without an end: what lies behind it is
   entered from within it, by the two indices, and it absorbs up to the next hit. Thin glass as a material of its
   own would be the mend (refract in and out at one surface).
6. **The camera's own medium** (`ViewMedium::enter`) has the d line's index at all wavelengths: a dispersive inner
   object seen from inside dispersive water refracts by the water's one index.
7. **No catalog scene shows it.** A scene with a drink with ice would need a screenshot.

## Related backlog items

- `DONE/rendering-nested-glass.md`: what is built, the test scene and its pictures
- `rendering-tracing-modes.md`: takes apart the hit's function, in which point 1 would be mended
- `rendering-lights-behind-rough-glass.md`: the other gap of the transmission paths
