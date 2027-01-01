# Tracing modes: Whitted, distribution ray tracing, path tracing

## Motivation

The raytracer has one way to trace, and it is a mixture. What it is depends on some twenty numbers:

- By default it is **distribution ray tracing** (Cook 1984): each hit splits into up to 32 rays per effect, the light
  takes one diffuse bounce, and irradiance records and photons help out.
- With four of the numbers at 0 it is **Whitted's** classic ray tracing: one mirror ray, one refracted ray, hard
  shadows.
- **Path tracing** (Kajiya 1986), one ray per hit and all bounces, isn't there.

A mode should be a choice with a name, and each mode code of its own that one can read from top to bottom. A new one
(path tracing first) should be a new file, not another condition in the old ones.

What the mixture costs today, found while writing this (2027-01-01):

- **The documented switch to Whitted doesn't work.** `CLAUDE.md` names three options to set to 0, but the subsurface
  samples count too (`isDistributed`). With the three, the Cornell Box still sends its photons and runs the denoiser:
  2.6 s of CPU time instead of 0.5 s with all four.
- `Raytracer.cpp` has 4820 lines, the function for a single hit (`traceSurface`) 427.
- About eight of the 21 members of `Raytrace` only say how today's mode shares the light among its rays
  (`visibilityIndex`, `glossy`, `diffuseBounce`, `heatBounce`, `causticPath`, `bent`, `weighsEmitters`, `lightShare`).
- All settings are one flat struct (`RaytraceBaseParameters`, `RaytraceParameters`), whatever the mode. A new number has
  to be added in seven places: declaration, constructor, `RaytraceConfiguration::operator=`, and in the app the default,
  the option, the copy in `main.cpp` and the Config panel.
- `RaytracerUI::triggerRaytracing` turns a preview's settings into a full render's field by field, and `absorbedLight`
  changes the settings in the thread's cache while it traces and puts them back.
- There is no reference. Every measurement of the darkness or the noise compares the renderer with itself at more
  samples. What it leaves out in principle, such as the second bounce, never shows.

## The modes

| Mode         | Rays at a hit                 | Diffuse bounces         | Before the pixels | For                     |
|--------------|-------------------------------|-------------------------|-------------------|-------------------------|
| Whitted      | one mirror, one refracted ray | none, the ambient light | nothing           | speed, clean images     |
| Distribution | up to 32 per effect           | one                     | photons, records  | previews, full renders  |
| Path tracing | one, picked by chance         | all, by roulette        | nothing           | references, final image |

Jensen's course (p. 96) writes the light's ways from the eye E to the lamp L as E S* (D|G) L for Whitted and
E (D|G|S)+ (D|G) L for path tracing. A test can check a mode by such ways.

**Path tracing won't be faster here.** Tried with today's engine at one ray of each kind per hit, no records, 16
sub-samples, against the default preview, both without the denoiser (noise between two seeds in grey levels, CPU time
on 6 E-cores):

| Scene        | default: noise, time | one ray per hit: noise, time | time for the same noise |
|--------------|----------------------|------------------------------|-------------------------|
| Cornell Box  | 2.06, 13.5 s         | 4.00, 25.5 s                 | about 7 times           |
| Light Colors | 2.82, 8.3 s          | 6.06, 14.3 s                 | about 8 times           |

That is a rough stand-in: it still has one bounce, and its hits still split into one ray per effect. So the default
stays distribution ray tracing. The path tracer is worth it for what it shows: all bounces, no records, no bias. It is
also the ground on which Müller's path guiding and gradient-domain rendering were built.

## The design

Three parts that are one class today:

1. **`Raytracer`** keeps the worker thread, the requests, the cancelling and the buffers. It knows no mode.
2. **The frame** (rounds of sub-samples, tiles, adaptive rounds, denoiser, output) asks the mode what it needs:
   preparing passes, whether it samples at all, whether it may be denoised.
3. **The mode**, one class per file behind one small interface: prepare a frame, trace a primary ray. `WhittedTracer`,
   `DistributionTracer`, `PathTracer`.

Shared by all modes, as functions and types of their own instead of members of one class:

- **The hit, up to its light:** the intersection, normal and texture footprint, the surface's channels, the glow of a
  lamp's body, the Fresnel reflectance with its film, the diffuse base. That is the first half of `traceSurface`.
- **The light at a hit** (`SceneShader::sampleLighting`), the lobes (`shading`), cutouts, fog, air, the walk below a
  surface.
- **Heat:** what a thermal camera sees of a surface. It is a matter of the sensor, not of the mode. It goes out of the
  hit's function into a type of its own.

Rules for it:

- **The mode is called through a pointer once per image tile,** never per ray or hit. Inside a mode the calls are
  direct.
- `Raytrace` keeps what every ray needs. What a mode notes on its rays is the mode's own.
- Whether a lamp found by a ray counts is decided in one place per mode. This is where light was counted twice before
  (`DONE/rendering-emitters-behind-glass.md`).
- No `thread_local`: a mode's data per thread is set up with the `RaytracerCache` and passed down.
- No mode without a use: bidirectional path tracing and Metropolis sampling stay out, as the photons bring what they are
  best at. The interface should only not stand in their way.

## The settings

A render has the settings of its mode and no others, and the UI shows exactly those.

- **`FrameRequest`**: camera, resolution, sensor, observer, tiles, cancelling, which outputs to keep. No quality
  settings.
- **`SharedSettings`**: trace depth, sub-samples per pixel, cutoff, seed, texture filtering, culling, dispersion rays.
- **`WhittedSettings`**: starts empty. Zeros no longer mean "Whitted".
- **`DistributionSettings`**: glossy, area light, diffuse, subsurface and fog rays, many-light picks, photons,
  irradiance records, clamp, path regularization, heat bounces.
- **`PathSettings`**: lamps per hit, bounce limit, where roulette starts, an optional clamp. Added with the path tracer,
  not before.
- **`NoiseSettings`**: adaptive rounds, threshold, denoiser. A part of the distribution and the path settings, since
  both are noisy.

A request carries the shared settings and a `std::variant` of the modes'. The variant also says which mode it is, so the
two can't disagree. It is opened once per image tile, never per ray. `RaytraceConfiguration` contains the request and
the output instead of inheriting both, so the copying by hand goes.

**The UI:**

- *Tracing* comes first in the Config panel, then the shared controls, then the mode's. Each mode's controls are a
  function in a file of their own.
- The UI keeps one set per mode, so values are still there after switching away and back.
- Controls that do nothing are hidden, by sensor and scene too (heat bounces, fog points). Far left stays the fastest.
- Each settings type derives its own full render values (more photons, all shadow rays), in place of the list in
  `RaytracerUI`.
- Option names stay. An option that the chosen `--tracing` mode doesn't have ends the app with an error instead of being
  ignored: ignored settings are how the broken switch went unnoticed.

**To decide before step 1** (open, the user's call):

- **Previews and full renders:** one set per mode, from which the full render is derived, as today (suggested)? Or two
  sets per mode: more control, twice the sliders.
- **Scene files:** keep these settings out of them, as today (suggested)? They belong to the render, not to the scene.

## Steps

Each step up to 4 leaves the images of Whitted and distribution renders **byte-identical**, with MSVC and clang-cl.

### 1. The settings and the choice

Each of these is a commit of its own:

1. Split the structs and remove the copying. Behaviour unchanged.
2. `--tracing=whitted|distribution` and the *Tracing* choice. The mode replaces `isDistributed`, and Whitted no longer
   needs zeros. This mends the switch. The guidance in both `CLAUDE.md` files names the option in place of the zeros.
3. Split the Config panel and the option parsing by settings type.
4. Pass `absorbedLight` its ray counts as arguments.

This step is worth it alone.

### 2. The hit

Take `traceSurface` apart: the shared first half, then heat, then what the mode does with the hit. No new behaviour.

### 3. The frame

Take the frame's passes out of `Raytracer`. The photons, the records and their keeping between frames go to the
distribution mode, which alone uses them.

### 4. Two modes in their own files

`DistributionTracer` takes the functions that split rays. `WhittedTracer` is written anew, short, on the shared parts.

### 5. The path tracer

This shows whether the cut was right. **If it needs a condition on the mode in shared code, the cut is wrong: move it
before going on.**

- One way on per hit, picked by how much each lobe reflects. Shadow rays to one or a few lamps, weighed against that way
  by the power heuristic. Roulette by the light that is left, in place of the cutoffs.
- No clamp, no regularization, no records: nothing that takes light away. They stay choices, off by default.
- **Glass with dispersion:** a ray carries 8 wavelengths. Where they part, it goes on with a group of them, picked by
  chance.
- **Point lights through glass and mirrors:** no path can find them. Either photons for these alone, or the light is
  missing and the log says so.
- **The ambient light:** it stands for bounces that aren't traced. With all of them traced it is left out.
- **The picture grows:** rounds of samples until the user stops it or the wanted number is reached, shown after each.
  *Samples per Pixel* is its main control, far left the fastest.
- **A thermal camera** comes last. Until then the mode isn't offered with it, instead of quietly rendering another.

### 6. The reference

- A white furnace (a closed room of one brightness and albedo) and two facing plates, whose light is known by formula.
- The scenes of `rendering-path-guiding.md`: path traced images as references for the items below, with their CPU time.
- Where distribution and path tracing differ beyond the missing bounces, one of the two is wrong. Find out which.

## Done when

- Three modes, each in its own files. No condition on the mode outside of the choice itself.
- Whitted and distribution renders are byte-identical to today's, all tests pass, `high-precision` builds.
- UI tests show that each mode has only its own controls and keeps its values when the mode changes and comes back.
- A new setting of a mode is added in its struct, its panel and its option, nowhere else.
- Paired runs of Cornell Box, Studio, Space Station and Halloween: at most 1 % more CPU time than before, Whitted
  previews too, which take under 25 ms on all cores and feel each fixed cost.
- The path tracer is within 1 % of the formulas of step 6 and of the distribution mode's direct light.
- No file of the new structure has more than 1500 lines.
- Guidance and README describe the modes, with credits.

## Risks

- **Speed.** Whether the linker inlines small hot functions depends on what lies around them (2.7 % of the Cornell Box
  once, `CLAUDE.md`, *Performance review*). Compare profiles after each step, not at the end.
- **Everything moves.** Other items touch `Raytracer.cpp` as well, and parallel sessions may. Do steps 2 to 4 in one go,
  with none of them under way, and commit each.
- **Two truths.** Three modes mean each new effect asks three questions. Shared parts must stay the rule, so that most
  effects are written once.

## Order among the items

- **Step 1** at any time, once its two open decisions are made.
- **Steps 2 to 4** before `rendering-further-bounces.md`, `rendering-path-guiding.md` and the choice in
  `rendering-irradiance-caching.md`: all three change exactly this code.
- **Steps 5 and 6** give those three their reference, which each of them would otherwise build for itself.

## Sources

- Jensen et al. 2003, "Monte Carlo Ray Tracing", SIGGRAPH course 44, p. 95-119: the ways of light per method, path
  tracing, roulette, the number of rays per hit
  (`.documents/global-illumination/jensen-2003-monte-carlo-ray-tracing-course.pdf`)
- Veach and Guibas 1995, https://doi.org/10.1145/218380.218498: weighing lamps against lobes
  (`.documents/sampling/veach-1995-multiple-importance-sampling.pdf`)

Still to read, before step 5:

- Whitted 1980, "An Improved Illumination Model for Shaded Display", https://doi.org/10.1145/358876.358882
- Cook, Porter and Carpenter 1984, "Distributed Ray Tracing", https://doi.org/10.1145/800031.808590
- Kajiya 1986, "The Rendering Equation", https://doi.org/10.1145/15922.15902
- Pharr, Jakob and Humphreys, "Physically Based Rendering", 4th edition, https://pbr-book.org: how its integrators share
  their parts, and its spectral path tracer

## Related backlog items

- `rendering-further-bounces.md`: more bounces in the distribution mode; the path tracer is its step 1
- `rendering-irradiance-caching.md`, `rendering-path-guiding.md`: the first bounce; both need references
- `rendering-lights-behind-rough-glass.md`, `rendering-sample-patterns.md`: they serve all modes
- `DONE/illumination-false-colour-sensors.md`: heat, whose branches run through the hit today

## Key files

- `sources/raytracing/src/raytracing/Raytracer.cpp`, `include/raytracing/Raytracer.h`, `RaytracerCache.h`
- `sources/raytracing/include/raytracing/shading/Raytrace.h`, `RaytraceBaseParameters.h`
- `sources/raytracing/include/raytracing/RaytraceParameters.h`, `RaytraceConfiguration.h`
- `sources/raytracing/src/raytracing/shading/SceneShader.cpp`: `sampleLighting`
- `sources/raytracerui/src/OpenGLWindowsRaytracerUI.cpp` (the Config panel), `main.cpp` (the options),
  `RaytracerUI.cpp` (`triggerRaytracing`)
- `tests/raytracing.native-test/src/raytracing/Raytracer_test.cpp`: 113 tests. Their settings (some
  300 lines) move to the new structs, their expected values stay untouched
