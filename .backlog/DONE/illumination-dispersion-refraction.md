# Dispersion at refractive surfaces (done parts)

Carved out of `.backlog/illumination-dispersion-refraction.md`. The dispersion of rough interfaces (option B within
rough transmission's samples) stays open there.

## Sequencing

- **Type:** extension
- **Level:** 2 (unpolarized spectral)
- **Depends on:** Level 2 unpolarized spectral pipeline (shipped)
- **Blocks:** nothing

## Motivation

A hit's indices of refraction are one `Float4` for all 8 wavelengths (`SurfaceShading::refractionEta`, from
`RefractionIndices::refractionEta` of the material's ior), so `refract` in `Raytracer::trace` gives one direction,
`traceTransmission` traces one ray and `traceRoughTransmission` refracts all lanes through each sampled microfacet
alike; the dielectric Fresnel takes the same indices at every wavelength. Glass refracts but never disperses.

The acceptance criterion from the original unpolarized-spectral implementation — *"A glass prism scene shows visible
color separation (rainbow)"* — is unmet.

## What dispersion can show here

Shadow rays pass transmissive objects along the straight chord (`SceneShader`: no caustics), and the glossy and diffuse
rays don't count an area light's emitter (its light is the shadow rays'). The rainbow a prism casts on a wall is a
caustic: none of the options below brings it. Dispersion shows where camera, mirror and glossy rays pass the glass: a
light, a bright line or the environment seen through a prism, a diamond's fire, colour fringes at the edges of what
lies behind thick glass.

## Options

### A. Split into single-wavelength rays (deterministic, costly)

At a refraction whose lanes' directions spread by more than a threshold (about a pixel's footprint), trace 8 child
rays, one per lane with its own direction, each carrying its lane only; elsewhere one ray as today (thin panes of
ordinary glass shift the wavelengths by less than a pixel).

- **Pro:** deterministic, no colour noise, Whitted renders and previews disperse correctly.
- **Con:** 8 times the rays on the affected paths. A child carries one lane and refracts with its index alone, so the
  fan-out happens once per path, not at every interface; but each child shades all 8 lanes at its hits and keeps one.
- **Mitigation:** the threshold; the visibility cutoff divided among the children.

## Scope (when implemented)

- Dispersion per material: the scene model's dielectric keeps its index (as n_d at 587.6 nm, so that the scene files
  keep their look) and gains an Abbe number or a named glass (BK7, flint F2, dense flint SF11, water, diamond:
  Sellmeier coefficients compiled in; a Cauchy fit from n_d and the Abbe number for the others). No dispersion by
  default: the existing scenes stay as they are. `MaterialModel`, `scene.schema.json`, the explorer's material rows.
- The technical model: the indices per wavelength at the hit (`Float8` at the context's wavelengths), from the
  material's dispersion (`ObjectShader::Material`, not an RGB channel); the dielectric Fresnel per lane.
- `Raytracer::trace` and `traceTransmission`: the lanes' directions, the split or the kept lane; a ray's spectrum with
  one lane (the others zero) accumulates into its parent's transmitted light at its lane.
- The shadow rays through glass stay straight.

## Tests

- BK7's Sellmeier index at 656.3 nm (C line) lower than at 486.1 nm (F line), the Abbe number (n_d - 1) / (n_F - n_C)
  64.17 within 0.5 %.
- A prism seen against a white slit (an emitter strip, or a bright line in the background) spreads it into a band whose
  chromaticities differ measurably from one edge to the other.
- The three check scenes byte-identical without dispersion; the Cornell box with a dispersive teapot within 1.3 times
  the render time.

## Acceptance criteria

- A white line seen through a glass prism splits into a rainbow.
- No regression in scenes without dispersion.

## Resolution

Option A for smooth interfaces, with lane groups instead of single-wavelength rays: a refraction whose first and last
refracting lanes spread apart by more than a pixel's angle splits into as many groups of neighbouring lanes as the
spread holds that angle (up to 8, one per lane), each refracted by its lanes' mean index; rough interfaces refract by
the d line's index (see the open item).

- **Indices** (`spectral::Dispersion`, `spectral/Dispersion.h`, `spectral/glass.h`): n(lambda) = n_d + (n_d - 1)
  curve(lambda), n_d the index the material already had (`SurfaceShading::refractionEta`, at the d line, 587.5618 nm:
  the scene files keep their look). Named glasses by their Sellmeier equations (SCHOTT's N-BK7, F2 and SF11, water by
  Daimon and Masumura 2007, diamond by Peter 1923), the curve relative to the glass's own n_d (`(n_S - n_S,d) / (n_S,d
  - 1)`), so that another index keeps the glass's Abbe number; the others by Cauchy's two terms from an Abbe number,
  the 1 / lambda^2 term scaled so that (n_d - 1) / (n_F - n_C) is V. `ObjectShader::shade` gives the hit's indices at
  the context's wavelengths (`SurfaceShading::refractionIndices`, `dispersive`; `ObjectShader::Material::dispersion`,
  `setDispersion`).
- **Fresnel per lane** (`SpecularFresnel::dispersiveInterface`, `shading`'s `fresnelReflectance` of 8 cosines and 8
  pairs of index ratios): each wavelength reflects by its own indices, totally where its index asks for it (a lane's
  total reflection goes to the mirror reflection). The albedo tables and the samples' angular terms take the d line's.
  `trace` reports a total internal reflection only where no lane of the ray refracts.
- **Lane groups** (`Raytracer::traceDispersedTransmission`): the chord between the first and last refracting lane's
  directions (`refractEta` of 8 lanes) against `RaytracerCache::dispersionThreshold` (2 tan(fov / 2) / height, one
  pixel's angle); `ceil(chord / threshold)` groups, at most the lanes. A group carries its lanes (`Raytrace::lanes`): a
  later interface splits only what it spreads apart, and its total reflection counts only them. The groups share the
  transmission's visibility index and importance by their lanes' visibility (`SpectralContext::visibility`), the one
  that sees the most takes the denoiser's guides, each lane takes its group's light and absorption (`select` by the
  group's lanes). Paths after a diffuse surface (`diffuseBounce`) don't split. Shadow rays stay straight.
- **The law's domain**: Cauchy's law at a small Abbe number gives the long wavelengths a negative index (above an
  index of 1; the short ones below it), where the Fresnel reflectance exceeds 1: an Abbe number of 0.1 at 1.5168
  never finished (found in the explorer, whose drag went down to `FLT_MIN`). The trace depth held (31 levels, each
  spawn checks it); the paths gained light at every reflection inside the prism (importances above 1 at the mirror
  reflections, refractions and diffuse gates, counted per cutoff test), so the visibility cutoff never ended them,
  until they reached infinity and NaN, which passed `share < cutoff`, and `clamp` gave a NaN sample count its upper
  bound: 16 glossy rays per hit, level after level. Depth 12 still rendered in 0.34 s, the default 31 not in 30 s.
  `Dispersion::keepsIndicesPositive` (every index from 380 to 780 nm above 0, by `indexRange`: the bounds on n_d
  each law keeps from its curve at the range's ends, computed when it is built: two comparisons per hit),
  `leastAbbeNumber(n_d)` ((n_d - 1) 0.656 / n_d above 1, (1 - n_d) 2.110 / n_d below it: 0.2236 at 1.5168) and
  `indexRangeOf(V)` give the bound; `MaterialModel::dispersion()` gives none at or below it, the reader rejects it
  (`expected a number above 0.223557 for the ior 1.5168`), the explorer bounds the Abbe number's and the index's drags
  by each other (typed values clamped), and `ObjectShader::shade` doesn't disperse a hit outside the domain (the
  library's own guard: a prism at 0.1 renders as one without dispersion, ray for ray). The cutoff tests take NaN as
  below them (`belowCutoff`; with it alone, 0.1 rendered in 0.79 s). At the least Abbe number the crown prism of the
  Dispersion scene renders in 0.34 s (preview) and 9.5 s (full render).
- **`dispersionRays`** (`RaytraceBaseParameters`, `--dispersion-rays=<n>`, a Config slider of 1 to 8): the most rays a
  dispersed refraction splits into, so that every kind of spawned ray has a setting for its count (8 by default:
  the images as before). 1 (or 0) is one ray by the lanes' mean index: the test prism's 28672 secondary rays, as
  without dispersion, and its line 2 pixels wide; 2 takes 49152, 8 98304.
- **Scene model**: a dielectric's `glass` (whose index replaces `ior`, `effectiveIor()`) or `abbeNumber`
  (`MaterialModel::dispersion()`), the JSON keys `"glass"` (`"bk7"`, `"f2"`, `"sf11"`, `"water"`, `"diamond"`) and
  `"abbeNumber"`, the schema, the explorer's Dispersion combo (none, by its Abbe number, the five glasses; the glass's
  index and Abbe number as readouts, the Abbe number's drag otherwise).
- **Scene** `data/scenes/dispersion.json` (catalog id `dispersion`): equilateral prisms of N-BK7 and SF11 lying on
  their sides at their least deviation (the placement from a trace of the d line through the entry face's middle),
  each before a white slit above the view: two rainbows, red at the top, the flint's much wider; the checkered floor
  through the flint prism with coloured fringes; the slits' reflections white on the faces.

### Acceptance

- BK7: n_C < n_F, V_d 64.17 within 0.5 % (`DispersionTest`; also every glass's catalog n_d within 5e-4 and V_d within
  0.5 %, the d line's index whatever the curve, indices falling with the wavelength, Cauchy reproducing n_d and V for
  V 20 to 90 and n_d 1.33 to 2.4, a glass at another index keeping its V).
- A prism against a white slit (`RaytracerTest::aPrismSpreadsAWhiteSlitIntoARainbow`, Whitted, 64 x 64 pixels over 4
  degrees): without dispersion the slit is one white line 2 pixels wide (x within 0.01 across it); N-BK7 spreads it
  into a band of 9 from violet (x 0.15, y 0.02) to red (x 0.73, y 0.27). The Dispersion scene shows both rainbows in
  previews and Whitted renders.
- The three check scenes byte-identical, their counters unchanged (release, previews).
- All test DLLs pass in release and high precision.

### Checks and cost

- No regression without dispersion: paired runs against the commit before (`860c474d`), one thread each, pinned,
  swapped, 8 rounds; CPU time new / base: Cornell box 0.992 (median 0.992), Lighting 1.002 (1.000), Showcase 1.002
  (1.000). The added per-hit work (the dispersion's branch in `shade`, the Fresnel's flag, `Raytrace::lanes`) doesn't
  show.
- The Cornell box with its glass teapot (`Pass trace` CPU of three previews; secondary rays):

  | Teapot                    | CPU (s)               | Secondary rays   |
  |---------------------------|-----------------------|------------------|
  | n_d 1.5168, no dispersion | 9.375, 9.438, 9.297   | 4356170          |
  | N-BK7                     | 9.250, 8.906, 9.625   | 4431563 (+1.7 %) |
  | SF11                      | 10.453, 9.766, 10.078 | 4709864 (+8.1 %) |

  N-BK7 within the noise, SF11 +8 %: well within the 1.3 times the item allowed; the cost is the split rays (the
  teapot's spout and handle show colour fringes with SF11).
- The Dispersion scene against the same prisms without dispersion (`data/scenes/dispersion.json` with each glass's
  n_d as its `ior`; three runs each, `Pass trace` CPU): previews 3.81, 3.92, 4.20 s against 3.23, 3.06, 2.95 (+29 %),
  3.34 M secondary rays against 1.72 M (+94 %); full renders 70.7, 73.5, 73.3 s against 50.3, 51.0, 52.3 (+42 %),
  87.9 M against 48.0 M (+83 %); preview durations 0.18 to 0.21 s against 0.16, full renders 2.8 s against 2.0. The
  flint prism spreads the lanes over 9.5 degrees (N-BK7's 1.6), its first face by 1.4 against a pixel's 0.07: each
  ray through it splits into 8 groups there. The cost is those rays (each shades all 8 lanes at its hits and keeps its
  own); the split's own arithmetic (8 refractions in lanes, the groups' sums) is small beside them.
- Option B for smooth interfaces wasn't built: it would put colour noise behind all dispersive glass and can't serve
  Whitted renders, where option A's cost stayed this low.

## Key files

- `sources/raytracing/include/raytracing/shading/spectral/Dispersion.h`, `glass.h`, `src/.../Dispersion.cpp` — the
  indices per wavelength, the named glasses
- `sources/shading/src/shading/fresnel_reflectance.cpp` — the reflectance of 8 cosines by 8 pairs of index ratios
- `sources/raytracing/src/raytracing/shading/brdf/SpecularFresnel.cpp` — `dispersiveInterface`
- `sources/raytracing/src/raytracing/Raytracer.cpp` — `trace` (the lanes' total reflection),
  `traceTransmission`, `traceDispersedTransmission`
- `sources/raytracing/include/raytracing/shading/Raytrace.h` (`lanes`), `SurfaceShading.h`, `ObjectShader.h`,
  `RaytracerCache.h` (`dispersionThreshold`)
- `sources/scenemodel/src/scenemodel/MaterialModel.cpp`, `scene_json.cpp`, `SceneCompiler.cpp`,
  `data/scenes/scene.schema.json`, `sources/raytracerui/src/SceneExplorer.cpp`
- `data/scenes/dispersion.json`, `sources/raytracerui/src/tests/SceneCatalog.cpp`
- Tests: `Dispersion_test.cpp`, `fresnel_reflectance_test.cpp`, `Raytracer_test.cpp`, `MaterialModel_test.cpp`,
  `scene_json_test.cpp`, `SceneCompiler_test.cpp`, `SceneExplorer_test.cpp`

## Commits

- `c910bbad` feat: dispersion: a dielectric's index per wavelength (named glasses by their Sellmeier equations:
  N-BK7, F2, SF11, water, diamond; others by Cauchy's law of an Abbe number), the Fresnel reflectance per wavelength,
  a mirror refraction split into groups of wavelengths where they spread apart by more than a pixel (up to
  --dispersion-rays, 8), straight shadow rays; the Dispersion scene (prisms of crown and flint glass); Cauchy's law
  kept to indices above 0 (the scene model, the reader, the explorer's bounded drags, the shader's own guard) and
  the visibility cutoffs taking NaN as below them, so that a prism of too small an Abbe number no longer renders
  without end
