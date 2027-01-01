# Light that walks from one material into the next

## Motivation

A random walk below a surface ends in the dark where a part of another material begins inside the object
(`Raytracer::traceSubsurfaceWalk`: `if (within) break;`). So the core of a candle, bone under skin, or a fruit's stone
swallows all light, and a dark seam shows around it. Fang (2010) walks photons through a head of four layers, each with
its own properties, which is the right picture: at the border the walk goes on with the next material's.

## Is it worth it?

Step 1 decides that. No scene in the catalog is known to show the fault. **Stop** after it if no scene does and none is
wanted.

## Steps

1. Look for it: Scattering, Interior, Studio with their CSG parts and touching objects. Then a test scene: a ball of
   milk with a ball of coloured wax inside, against a reference where the outer one is thin.
2. At the border take the next part's medium and guide, and go on. Keep the walk's throughput as it is: with the same
   refraction index on both sides nothing reflects there. Other indices: ignored, and said so.
3. The guide (Dwivedi) steers towards the surface where the light came in. In an inner part that is still the way out,
   but its slope belongs to the other medium: fall back to even directions there first, and measure.
4. An opaque part inside (bone, a wick) reflects by its own diffuse colour instead of ending the walk.

## Done when

- Two parts of the same medium look like one, within the noise.
- An inner part matches the reference within 3 %.
- Scattering without inner parts keeps its image and its time.

## Sources

- Fang 2010, "Mesh-based Monte Carlo method using fast ray-tracing in Pluecker coordinates", Biomedical Optics Express
  1(1), 165-175
  (`.documents/participating-media/fang-2010-mesh-based-photon-migration-pluecker.pdf`)

## Related backlog items

- `DONE/rendering-subsurface-profile-source.md`: the profile checked against Christensen and Burley's memo
- `DONE/rendering-subsurface-scattering.md`: the walk, its guide, where it ends

## Key files

- `sources/raytracing/src/raytracing/Raytracer.cpp`: `traceSubsurfaceWalk`, `mediumCrossing`
- `sources/shading/include/shading/`: `RandomWalk.h`, `DwivediGuide.h`
