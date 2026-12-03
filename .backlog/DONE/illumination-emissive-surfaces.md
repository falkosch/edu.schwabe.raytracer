# Emissive surfaces: textured lights, photometric lights with a size, lights of every form, mesh lights (done parts)

Carved out of `.backlog/illumination-emissive-surfaces.md`. The textured lights, the photometric lights with a size and
the lights of finer meshes stay open there.

## Lights of every form

A light type `"type": "form"` takes any form of an object but the plane (`FormModel`: the same names, parameters and
schema), a position, a rotation and a scale per axis. Colour and brightness as for the other area lights: a point
light's light spread over the glowing area. The existing types stay beside it, with their own geometry.
`LightInfo::form` (`FormLightGeometry`) holds the form and its matrix; how it lights depends on the form:

- **Convex** (sphere, disc, cylinder, cone, capsule, round cone, round box, rounded cylinder, quartic sphere): the
  outline's exact form factor through `SpotLightPatch`, as disc and tube lights. Instead of projected circles joined to
  a hull, as planned, the outline is the points that lie farthest out in 32 directions as seen from the hit
  (`ConvexEmitter::supportPoints`): one way for all forms, which also holds for points close to the surface and any
  scale.
- **Rings** (torus, capped torus, link): points of the tube's surface on the side facing the hit (`TubeEmitter`), by the
  angle the tube is seen under and the distance to its center line. The planned rays to the convex outline that count
  only where they hit the form waste most of them on a thin ring and have no outline for a point in the ring's hole.
- **Flat-sided** (box, pyramid, wedge, octahedron, prisms, the mesh box frame): each facet's exact form factor
  (`FacetEmitter`, 8 at a time, up to 576), which also does for small meshes of any shape. A finer mesh only glows (part
  4 of the open item).
- **Goursat's surface:** neither convex nor a tube. 288 facets between points of it (576 where it is open,
  `goursatFacets`) stand for it as a `FacetEmitter`, scaled to the surface's area; the shadow rays through their points
  end at the surface itself. Within 3 % of a traced reference mostly, 7 % at worst, 4000 to 9000 cycles per hit. Glowing
  only, without shadow rays, was far too noisy.
- **Areas:** integrated once per light for any scale (0.2 to 1 ms): a convex form's mean outline (Cauchy), the others'
  surface times the share of its light that doesn't meet the form again, Goursat's surface by the share of lines that
  meet it.
- **The same for all:** the highlight from the shadow rays, weighed against the glossy rays; Whitted renders from one
  ray and a representative point; the glowing object made by the compiler from the light's own form.
- **Cost:** 5000 to 10000 cycles per hit for an outline (less than the tube light's), 7000 to 20000 for a ring, about a
  third of an outline's for facets. Too much for the hits of diffuse rays in scenes with many lights, most of them
  hidden: a ray into the light's middle tells first, and hidden ones are sampled only at a quarter of the hits, four
  times as bright (`SceneShader::shapeLightWeight`, with more than 4 lights; also for disc and tube lights). 16 form
  lights: 5.5 -> 2.7 s (20 of them now 3.5 s), 16 tube lights: 9.1 -> 4.1 s, the same mean, 3 to 5 % more noise.
- **The explorer:** the type Form with the object's form rows, scale and rotation; a sphere, box, disc or tube light
  that becomes one keeps its shape.
- **Scenes:** Form Lights (`form-lights`: a cabinet with 20 of them, 3.5 s, 41 s as a full render) and Neon (`neon`: a
  sign over a wet floor, 3 s and 42 s).

Checks: the irradiance, samples and densities of every form against traced references for two placements, the highlight
against the integrated BRDF, a cylinder as the tube light, a box as the box light, a sphere's exact form factor. The
Cornell box, Lighting, Showcase and Light Shapes render as before it (byte-identical).

## Commits

- `1be92db` feat: analytic forms, as objects and as lights
