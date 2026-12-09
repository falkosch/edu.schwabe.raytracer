# Render time: where it goes and what to cut

## Motivation

After the image tiles (`DONE/rendering-image-tiles.md`) the threads are busy and evenly loaded: what is left is the work
itself. A ray costs about 1.3 microseconds of CPU time even in the Cornell box with its 13 objects (16.8 million rays
in about 23 CPU seconds), a Whitted render of the same image takes about a tenth of the time: the time is mostly in
the shading and the sampling, not in the traversal.

The profile is done (`DONE/rendering-performance.md`, 2026-12-09) and says otherwise: 53 to 75 % of a render is the
scene's tree and the tests of its objects, a third to a half the shadow rays' alone. Its first consequence is done
too: `SceneObject` tests a ray against the object's box or plane before it brings it into the object's space (full
renders 9 to 14 % faster, images byte-identical). The times below are from before that.
Previews after a move of the camera keep the irradiance records of the render before them (done too, there: 20 to
40 % less time per moved frame).

## Where the time goes

Fast previews (512 x 512, 32 threads, `--pass-load`, medians of 3, 2026-11-30), with one feature switched off at a
time: the difference to the default render is roughly what the feature costs (the features overlap, the shares
don't add up to 100 %).

| Render                             | Cornell box | Lighting | Showcase |
|------------------------------------|-------------|----------|----------|
| Default                            | 1.16 s      | 0.48 s   | 1.17 s   |
| `--area-light-rays=0`              | 1.09 s      | 0.34 s   | 0.65 s   |
| `--diffuse-samples=0`              | 0.58 s      | 0.30 s   | 0.73 s   |
| `--irradiance-caching=0`           | 1.09 s      | 0.58 s   | 0.87 s   |
| `--glossy-samples=0`               | 1.19 s      | 0.46 s   | 0.88 s   |
| `--denoise=0`                      | 1.16 s      | 0.37 s   | 0.94 s   |
| `--max-trace-depth=1`              | 1.23 s      | 0.48 s   | 0.70 s   |
| Whitted (the three samples at 0)   | 0.13 s      | 0.08 s   | 0.17 s   |

Passes of the default render: the finest level of irradiance records 0.31 / 0.08 / 0.15 s (all levels of the Cornell
box about 0.45 s), the first round 0.52 / 0.20 / 0.72 s, the denoising 0.10 s in each.

- **Area lights' shadow rays** (up to 16 per hit and box or sphere light): the first round falls from 0.52 to
  0.31 s, 0.20 to 0.07 s and 0.72 to 0.27 s without them. The largest share in the Lighting scene (30 % of the
  render) and the Showcase (44 %).
- **Diffuse interreflection**, the irradiance records included: half of the Cornell box's render, 38 % of the
  other two. The records pass alone is about 40 % of a Cornell box preview.
- **The denoiser**: a fixed 0.1 s per preview, 9 to 20 % of it.
- **Glossy rays**: 24 % of the Showcase (gold, chrome, rough glass), nothing measurable in the other two.
- The single-run times scatter by about 10 % (the Cornell box without its denoiser or its glossy rays isn't
  slower): shares below that are noise.

The numbers above attribute by feature; `DONE/rendering-performance.md` has them by function (a sampling profile of
the three scenes, previews and full renders) and the method.

## Constraint

Full renders keep their image: byte-identical or within floating-point rounding. Only the fast preview may trade
image for time (other noise, coarser approximations), and then against a noise comparison
(`DONE/rendering-distribution-noise.md` has the method). Each change is checked as the root `CLAUDE.md` asks (render
time, counters, CPU load with `--pass-load`, render result of the three scenes).

## Candidates

### 1. Area lights' shadow rays

- The same rays cheaper: done (`DONE/simd-scalar-hot-paths.md`): their points, directions, cosines, densities and
  BRDF terms come 8 at a time in `Float8` lanes, 6 times faster per sample, and the render times didn't move: the
  rays' traversal is what costs.
- Fewer rays, previews only: done for sphere and box lights (`DONE/rendering-performance.md`, section 3): a light
  whose first 4 rays agree takes no more at that hit.
- Open: the same for the other sampled lights (spots, discs, tubes, form lights, the environment: their samplers
  have loops of their own, `samplePatchLight`, `sampleSurfaceLight`, `sampleEnvironmentLight`), which the three
  check scenes don't hold; measure with Spots, Light Shapes, Form Lights and Shading. And full renders: the first
  rays decide wrongly where a small occluder hides less than a quarter of the light, so there only with a
  measurement of what the adaptive rounds make of it.

### 2. Denoiser

- Its taps in lanes: done (`DONE/simd-scalar-hot-paths.md`): 8 taps' weights per `exp`, the pass takes 35 to 38 %
  less (0.05 to 0.06 s of a preview).
- It weighs most where previews are fast already (20 % of the Lighting scene's).

### 3. The object tests that remain

From the profile after the tests in world space (full renders, shares of the render; `DONE/rendering-performance.md`
has the method):

- The ray's way into the object's space is still 5 to 8 % (three products with the matrix, two square roots, two
  divisions per object the ray's box test lets through). An object placed without stretching (a rotation, a
  translation, one scale for all axes) needs no root and one division less: the direction's length and the reach
  scale by a constant. Within rounding, not byte-identical: compare the renders.
  Measured (2026-12-09, for placements whose axes keep one length and their right angles within 16 eps): 2 to 3 %
  less wall and CPU time in the previews of the Cornell box, Lighting, the Showcase, Neon and Procedural (medians
  of 11 alternating runs, 3 for the last two). The images differ by more than their last bit where a ray's other
  rounding decides what it hits: the Showcase's preview in 6080 pixels, 807 by more than 2 of 255 (up to 174: glass,
  mesh edges, the records' places), Materials in 58, Meshes in 51, the Cornell box in 11, ten scenes in none. Not
  taken: a new baseline for every scene for 2 %.
- `SceneObject`'s own part (the call, the copy of the hit record per test, the reach): 4 to 13 % (Lighting, whose
  planes most rays still reach). The form could write into the caller's record, or get the copy only on a hit.
- The shadow cache's occluder is tested twice where its try misses (86 % of the Cornell box's tries): by the try,
  then by the traversal that follows. Measured (2026-12-09, the traversal's leaf loop leaving the occluder out by a
  pointer in the hit record): no gain. CPU time of the previews +1 % (Cornell box), +1 % (Lighting), 0 % (Showcase),
  -5 % (Neon, 3 rounds), medians of 11 alternating runs, within their noise; images byte-identical. The box test
  made the second test cheap. Not taken.
- The scene tree itself (boxes, stack, leaf loops) is 16 to 24 %, a mesh's tree and facets 8 % (Cornell box) to 22 %
  (Showcase): `DONE/mesh-traversal-benchmark.md` has the meshes' own benchmark.

### 4. The box lights' set-up per hit

`BoxLightFaces` (the faces a hit sees, clipped at its horizon, their form factors and the sample points) and
`sampleBoxLight` around it are 18 to 24 % of the Cornell box's renders (two box lights, at every hit, the diffuse
rays' included), 6 to 16 % of Lighting's and 5 to 6 % of the Showcase's, without their shadow rays. In lanes already
(`DONE/simd-scalar-hot-paths.md`): what is left is to do less of it. At the hits of diffuse rays (a third of the
Cornell box's samples belong to them) a cheaper estimate may do: the far-field form factor from a few faces away on,
or fewer faces. Changes the image there: compare the noise.

Measured 2026-12-09, by the full renders' samples: the `BoxLightFaces` constructor 12.9 % (Cornell box) and 10.3 %
(Lighting), `sampleBoxLight` itself 7.1 % and 2.7 %, `samplePoints` 2.9 % and 1.6 %. A bound before the faces are
built (the light too dim for the cutoff, or below the horizon) saves little: of a preview's calls

| Preview     | Calls  | No face seen | Dropped by the cutoff after building |
|-------------|--------|--------------|--------------------------------------|
| Cornell box | 7.21 M | 1.28 M       | 0.30 M                               |
| Lighting    | 0.98 M | 0.05 M       | 0.19 M                               |
| Showcase    | 1.99 M | 0.38 M       | 0.40 M                               |

so a conservative bound on the form factor would skip 4 % (Cornell box) to 20 % of the set-ups, about 1 % of a
render: not taken. What remains is the cheaper estimate at the hits of diffuse rays (6.32 M of the Cornell box's
calls), which changes the image.

### 5. Kept irradiance records: what they leave open

- A kept record keeps the radius of the view it was made in (at least 1.5 of that view's pixels, capped by that
  view's grid). After a move towards a surface its records are coarser than a new render's there. Not seen in the
  check scenes' sideways steps; to judge with a move into a corner, and if it shows: drop the kept records whose
  least radius is more than a few of the new view's pixels at their place.
- Other requests that leave the scene alone could keep the records too: a new window size, the exposure, the display
  mode, the field of view.
- The kept frames' images depend on the frames before them: nothing to compare byte by byte. The tests check the
  counters only.

## Related backlog items

- `DONE/rendering-performance.md`: the profile, its method, and the tests in world space before the form's
- `rendering-runtime-support-costs.md`: the small costs the first profile found (casts, heap, copies, hashing)
- `DONE/rendering-image-tiles.md`: the scheduling, `PassLoad` and `--pass-load`, the method for comparing builds
  (medians of alternating runs in one batch)
- `DONE/simd-scalar-hot-paths.md`, `DONE/simd-scalar-style-cleanups.md`: scalar chains in the shading and the
  denoiser, with the lesson of `sampleGGXNormal` (rewriting a dependent chain gains little, lanes of independent
  work do) and the measurements of the samples in lanes
- `DONE/rendering-distribution-noise.md`: the noise measurements for sampling changes
- `DONE/mesh-traversal-benchmark.md`: the traversal's own benchmark
