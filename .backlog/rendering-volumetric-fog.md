# Volumetric fog: what it leaves out

The fog itself is done (`DONE/rendering-volumetric-fog.md`): single scattering of every light's light towards the
camera's, mirror and glossy rays, with shadows. These points stay open; none of them is needed by a scene yet.

## Open questions

- Whether the fog's light should come back to surfaces at all (the halo that lights its surroundings): diffuse rays
  would need in-scattering at their hits' distances, at 16 to 256 rays per hit the most expensive place. Now they take
  the ambient light's part alone.
- Emissive objects that are no lights (Halloween's spider's and coffin's eyes) get no halo: they have no shadow rays.
- The neon sign is one mesh light of 568 facets: a point of it is one of 8 candidates by what they bring, but its place
  on the ray goes by the sign's middle (`FogLight::center`). Not measured by itself; equi-angular distances to the
  nearest tube's axis could help where its halo is brightest.
- The environment's light in a fog ignores the portals: a room lit by the sky through a window would have a noisy
  shaft.
- A fog in the shape of a form has a hard edge: a soft one needs the distance to the form's surface, which the forms
  don't tell. A ray takes at most 32 parts of it, what lies beyond them is left out.
- The picks along a ray know nothing of the fog between a point and the light: a dense fog's side away from the light
  is noisier than its lit side (the samples near the lit side bring hundreds of times the others' light). The fog's
  transmittance towards the lights at the strata's middles would tell, at the price of 8 to 16 more of them per light
  and ray, which forms make expensive.
- The transmittance of uneven fog by 8 places per ray is a little biased.
- Fogs can't be selected or dragged in the window, only edited in the explorer.

## Related backlog items

- `DONE/rendering-volumetric-fog.md`: the fog, its measurements and what was tried
- `DONE/illumination-environment-light.md`: the portals
