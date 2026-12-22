# Dispersion at refractive surfaces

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

## Rough interfaces

### Why this isn't trivial

The 8 wavelengths of a context lie 50 nm apart and share one path. Where they refract apart, either the path splits
or all but one wavelength drop. The renderer has changed since this item was written:

- Previews (one sub-sample) take 8 hero strata across neighbouring pixels (`pixelContext`) and are denoised; full
  renders take 3 x 3 sub-samples and up to 3 adaptive rounds, each sub-sample its own hero (9 to 36 contexts per
  pixel). Whitted renders keep one fixed context of 8 wavelengths: no noise to hide anything in.
- The hero wavelength always lies in the first stratum (380 to 430 nm: the strata divide one step, `DELTA_LAMBDA`).
  Keeping "the hero lane" at a dispersive event would keep violet only: a lane kept must be picked per sample.
- Rough glass already traces several refracted rays per hit (`traceRoughTransmission`, VNDF samples).

### Options

#### B. Keep one lane per ray (hero-wavelength sampling's own answer)

At a dispersive refraction, keep one lane, weighed 8 times (the other wavelengths' paths have zero density), as
hero-wavelength sampling does at dispersive events (Wilkie et al. 2014). The lane comes from the pixel's sample
sequence, stratified over its sub-samples and the preview's pixel contexts.

- **Pro:** no extra rays; natural for rough glass, whose sampled rays could each take another lane.
- **Con:** colour noise behind all dispersive glass, also where the dispersion itself is too small to see; Whitted
  renders can't use it.

### Recommended approach

**B** within rough transmission's samples, if its rays are many enough to stratify the lanes: or lane groups over the
samples (each microfacet ray refracting a group of neighbouring lanes by their mean index, the groups taking the
samples in turn: no extra rays, each lane estimated by fewer of them), only where the lanes spread apart by more than
a pixel at the smooth normal (as option A's threshold). Measure the colour noise on a rough SF11 prism before deciding.

### Measurements (rough interfaces)

Rough interfaces refract through each microfacet by the d line's index, with the Fresnel per lane at the smooth
surface's level; Whitted renders (no glossy samples) refract them as mirrors and disperse.

- The rough path begins where the refracted lobe is wider than a mirror's, roughness |1 - eta| / 2 > 0.02
  (`refractedLobeRoughness`): glass of n_d 1.5168 from roughness 0.117 entering, 0.077 leaving. Its lobe there blurs
  by about 2.3 degrees.
- Its rays at full visibility (16 glossy samples, fewer as the visibility falls along the path): roughness 0.12: 2
  entering / 2 leaving; 0.2: 3 / 4; 0.3: 4 / 5; 0.5: 6 / 9; 0.75: 9 / 13. Fewer than the 8 lanes up to roughness 0.5
  to 0.75.
- The spread of one interface (405 to 755 nm): N-BK7 0.37 degrees entering at 45 degrees, 0.81 leaving at 30 degrees
  inside; SF11 1.01 and 4.99. The lobe's blur exceeds N-BK7's spread, but not dense flint's at steep exits: a slightly
  rough SF11 prism would show blurred colours that the previews and full renders don't.

### Tests

- A rough SF11 prism (roughness 0.15) against a white slit: the band's chromaticities differ from edge to edge in a
  full render, as for the smooth prism, and its colour noise between two seeds stays within a stated bound.
- The three check scenes byte-identical; rough glass without dispersion unchanged.

### Resolution

Neither option of the recommendation: spectral multiple importance sampling (Wilkie et al. 2014), which needs no
groups. A rough interface (`Raytracer::traceRoughTransmission`) refracts each sample through its VNDF microfacet by
one lane's index (`GGXRefractionLobe::sample(xiX, xiY, etas)`: the lanes the ray carries are the strategies, which
the samples take in turn from one of the pixel's sample sequence on, `DispersionStrategySeed`, so that its sub-samples
take them alike), and every lane takes each sample by the balance heuristic over the lanes' refractions: its density
of the direction per the lanes' mean (`GGXRefractionLobe::densities`: each lane's microfacet, 0 where its index
doesn't refract into the direction) times the sample's masking weight G2 / G1(V) (the same for all), with what its
own microfacet's Fresnel reflectance leaves (`SpecularFresnel::reflectanceAt`). The rays carry all their lanes on, as
many rays as without dispersion; paths after a diffuse bounce refract by the d line's index, as the mirror refraction.

Measured on a rough prism of SF11 (both faces rough, the layout of the smooth prism test scaled: a white slit 0.02
wide 66.3 degrees to the right, a view of 20 degrees at 512 x 512), full renders of two seeds, the band's rows; noise
as the root mean square of the 4 x 4 blocks' differences between the seeds per sqrt 2, relative to the mean
luminance (colour: the opponents X / Xn - Y and Z / Zn - Y); the reference 10 x 10 sub-samples of a lane per ray, the
band's chromaticity in eighths of its width, the render times single runs of the two seeds:

| variant (roughness 0.15) | colour noise | luminance noise | band x, left to right | render time |
|---|---|---|---|---|
| reference (a lane per ray, 10 x 10) | | | 0.304 to 0.334 | |
| d line's index (before) | 0.013 | 0.225 | 0.313 flat | 8.8 to 9.2 s |
| a lane per ray (option B) | 0.566 | 0.337 | 0.305 to 0.333 | 7.6 to 8.1 s |
| groups by spread, the threshold the refracted lobe's roughness | 0.282 | 0.298 | 0.308 to 0.322 | 7.7 to 8.3 s |
| the same, at least a ray per group | 0.224 | 0.259 | 0.310 to 0.321 | 8.1 to 8.2 s |
| spectral MIS | 0.029 | 0.239 | 0.300 to 0.329 | 8.2 to 8.3 s |

At roughness 0.1 (reference 0.297 to 0.345): a lane per ray 0.552 colour noise, spectral MIS 0.054 (0.294 to 0.337).
Groups by their mean index lose half to two thirds of the colours' spread (each group's lanes leave by one
direction); groups by the pixel's threshold are a lane per ray at SF11's spread (8 groups). A lane per ray first had
its rays' importance at its lane's share, not times the lanes: the cutoffs ended its paths early, 30 % fewer rays.

Spectral MIS is 0.005 bluer in x and y than the reference and 2 % brighter at SF11, also without the visibility
cutoff; on the same prism of N-BK7 it agrees within 0.0024 and 0.4 %. The difference is the smooth normal's total
reflection: a ray of one violet lane, near its critical angle at the exit (30 degrees inside, violet's 33),
reflects as a mirror, a ray of all lanes refracts through the microfacets that let violet through (see the open
item).

### Acceptance (rough interfaces)

- A rough SF11 prism (roughness 0.15) against a white slit (`RaytracerTest::aRoughDenseFlintPrismBlursTheRainbow`, 64
  x 64 pixels, 3 x 3 sub-samples): the band's x 0.301, 0.311, 0.320 and 0.327 by quarters, 0.313 without dispersion;
  its colour noise between two seeds 0.071 of its luminance (`aRoughDenseFlintPrismsColoursHaveLittleNoise`, the
  bound 0.12; 0.032 without dispersion).
- Full renders show the blurred rainbow: at roughness 0.06 (the entry rough, the exit a mirror splitting by option A)
  a rainbow from blue to red, at 0.1 and 0.15 a gradient from bluish to reddish (the blur wider than the spread).
  Previews show it too, dimmed by the denoiser (the open item).
- The lobe's samples and densities of 8 ratios are each ratio's own (`GGXRefractionLobeTest`), `reflectanceAt` each
  wavelength's reflectance at its cosine (`SpecularFresnelTest`).
- The three check scenes, the Dispersion scene and a rough prism without dispersion (preview and full render)
  byte-identical to `42d8e435`, their counters unchanged. All test DLLs pass in release and high precision.

### Checks and cost (rough interfaces)

- Previews, paired runs against `42d8e435` (one thread each, pinned, swapped, 8 rounds), CPU time new / base: the
  rough SF11 prism 1.030, the Dispersion scene with its flint prism at roughness 0.15 0.992, the Showcase 0.995.
- Full renders, three runs each, CPU time of the full pass: the rough SF11 prism 217.7 s against 205.3 (+6.0 %, 1.8 %
  more secondary rays), the Dispersion scene with the rough flint prism 117.2 against 116.3 (+0.8 %).
- Profile (the rough SF11 prism, full render, about 1500 busy samples): `GGXRefractionLobe::densities` 1.4 %, about a
  third of `fresnelReflectance`'s 2.6 %, `horizontalSumv` 0.2 %: the lanes' densities and Fresnel reflectances per
  sample, what the change buys.

## A group's importance by its own lanes

A full render with a prism of Abbe number 1 (the Dispersion scene's flint prism at n_d 1.785) was slow to show its
tiles. The rays' sample budgets and cutoffs read a reflectance by its visible largest value over all 8 lanes; inside
such a prism the violet lanes (index 3.4) reflect totally where the others refract out, so a group of the others
reflected with the violet's weight 1, at full importance up to the trace depth, its own light a few percent per
reflection, and at every reflection its lanes' exits were traced at full importance too. `visibleMaxOf`
(`Raytracer.cpp`) reads it over the lanes the ray carries, per white light's value over them; a ray of all lanes
(every ray without dispersion) takes `visibleMax` as before.

- The camera close to that prism (512 x 512, full render): 1.83 G secondary rays instead of 0.40 G, 50.5 s instead of
  13.2; the preview 1.66 s instead of 0.51. The same view of SF11: 215 M rays, now 211 M, 7 s. The image the same but
  3 % less green in the prism's upper half, what the cutoff now drops of the groups' many reflections (with a cutoff 16
  times smaller, the fixed render is brighter than either: the cutoff dropped light before too, elsewhere).
- `RaytracerTest::aGroupInsideAPrismReflectsByItsOwnLanes` (Whitted, the prism of `prismRender` at Abbe number 1):
  133864 rays against 98304 of N-BK7, 244488 before.
- The three check scenes byte-identical, their counters unchanged; the Dispersion scene 2.6 % fewer secondary rays,
  its image within rounding (0.03 of 255 on average). Paired runs, CPU time new / base: Cornell box 0.987, Dispersion
  0.992.
- The record pass before the tiles took 0.1 to 0.6 s in every view and window size tried (up to 1600 x 900): the
  wait before the first tiles wasn't reproduced as such; the renders themselves were 4 to 6 times as long.

## Open points of the rough interfaces' checks

### The denoiser dims rough glass in previews

Previews of a white slit seen through rough glass (the rough SF11 prism of the done item, roughness 0.15, four
seeds) lose 77 % of its light to the denoiser, with dispersion and without alike (Y 0.0584 undenoised, 0.0131
denoised; without dispersion 0.0587 and 0.0136), their colour kept. The smooth Dispersion scene keeps its light
(0.1368 and 0.1343). At roughness 0.06 (the entry rough, the exit a mirror whose groups option A splits) the denoised
preview is also purple: x 0.297, y 0.248 and Y 0.052, undenoised 0.327, 0.335 and 0.126, the full render 0.326,
0.345 and 0.125. Few of a preview's rays through rough glass find a small source; the denoiser's outlier limit (a
pixel brighter than its surface's mean around it by more than 2.5 deviations, `ATrousDenoiser`) takes them as rare
bright paths, and with option A's groups behind a rough face the pixels of the green groups, the brightest, the
most. A blurred rainbow of a slightly rough dense flint prism shows in previews, but dim and, behind a mirror exit,
purple.

#### Resolution

The light above the limit stays in the image. A limited pixel keeps its neighbours' mean (not the limit: the few
pixels left at the limit lost a tenth of a slit's light to the luminance weights), and what that takes off is a layer
of its own (`ATrousDenoiser::Layers::excess`, with its spectra), which the passes filter by the image's weights, at
the pixels that have any of it among their taps, and which `denoise` adds to the image again: the weights compare the
image's luminance, which is without that light, so it spreads over its surface as the image's noise does. The
exception for peaks takes the second brightest pixel beside (a line one pixel wide, a highlight's peak): by the
brightest alone, two bright pixels that happened to lie next to each other stayed, as specks all over the band.

Previews at 512 x 512, four seeds, the band's box (the limit dropped 85 % of the light there):

| Prism                         | Undenoised Y (x, y)     | Before Y (x, y)         | Now Y (x, y)            |
|-------------------------------|-------------------------|-------------------------|-------------------------|
| SF11, roughness 0.15          | 0.0381 (0.3191, 0.3282) | 0.0059                  | 0.0364 (0.3190, 0.3360) |
| SF11, roughness 0.06          | 0.0751 (0.3290, 0.3393) | 0.0225 (0.290, 0.225)   | 0.0659 (0.3295, 0.3573) |
| n 1.78472, no dispersion, 0.15 | 0.0374                  | 0.0058                  | 0.0355 (0.3128, 0.3288) |

95, 88 and 95 % of the light stay. The band at 0.06 runs from blue over white to orange as the full render's (x
0.3288, y 0.3490 there: the preview's y +0.008); single pixels of saturated colour remain in it. Other scenes'
previews look the same, base against now (two seeds; noise of the compressed luminance between them, mean Y):

| Scene       | Noise before | Noise now | Mean Y before | Mean Y now |
|-------------|--------------|-----------|---------------|------------|
| Cornell box | 0.0236       | 0.0234    | 0.15645       | 0.15656    |
| Lighting    | 0.0060       | 0.0060    | 0.15488       | 0.15488    |
| Showcase    | 0.0924       | 0.0924    | 0.07748       | 0.07761    |
| Scattering  | 0.0204       | 0.0198    | 5.26861       | 5.26905    |
| Dispersion  | 0.0257       | 0.0258    | 0.13426       | 0.13454    |

A highlight one pixel small is no longer dimmed: it becomes a faint glow over its surface.

Costs, by paired runs against the state before (both builds at once, one thread each on a P-core of its own,
swapped every round, 6 rounds, CPU times): the denoising pass +11 % (Cornell box), +15 % (Showcase), +8 %
(Scattering), +33 % behind the rough prism, where every pixel has such light among its taps; the whole render +0.2
to +2 % in the means, within the rounds' scatter (0.88 to 1.10). Ray counters and irradiance records unchanged. No
sampling profile was taken: the pass's own CPU time is the changed part.

Variants that lost:

- The light above the limit spread over the 7 x 7 neighbours by the guides' weights before the passes: 76 % kept,
  but as squares, which the luminance weights kept.
- The limit applied only to the luminance that the first pass compares, the colours as they came: 59 % and specks.
- The layer filtered by weights without the luminance's (a second exponential per 8 taps): 98 and 93 % kept, 3 to
  5 % more, for about twice the added time (the pass +15 to +26 %, the prism's +33 %).

### The reflection's Fresnel near the lanes' critical angles

A rough dispersive interface's reflection and highlights take the d line's Fresnel per microfacet (`angularTerms`,
`reflectanceOf`: `traceGlossyReflection`, `SceneShader::sampleLighting`), and the smooth normal's total reflection
test turns the interface into a mirror only where all of a ray's lanes reflect totally (`Raytracer::trace`). A lane
past its critical angle at a microfacet transmits nothing there but reflects the d line's reflectance, less than all.
Behind the rough SF11 prism (the exit at 30 degrees inside, violet's critical angle 33) the band is 0.005 bluer in x
and y and 2 % brighter than with a lane per ray, whose violet rays met the smooth test alone and reflected as
mirrors; on N-BK7, whose critical angle lies far away, both agree within 0.0024 and 0.4 %. Per lane: the
reflectance of each wavelength's microfacet in the glossy rays and highlights (`reflectanceAt` of the samples'
cosines), the total reflection per lane at the smooth normal.

#### Resolution

The glossy reflection and the highlights take each wavelength's reflectance at their microfacets:
`SpecularFresnel::angularTerms` keep a dispersive interface's cosines (`AngularTerms::cosines`, `AngularTerm::cosine`),
and `reflectanceOf` takes the indices per wavelength there, so a wavelength past its critical angle at a microfacet
reflects all. Without dispersion nothing changes: the previews of the Cornell box, Lighting, Showcase, Dispersion and
the plain rough prism are byte-identical to the build with the denoiser's change alone. Behind the rough SF11 prism
the band barely moves (full render: x 0.3190, y 0.3359, Y 0.03783; before 0.3190, 0.3360, 0.03782; colour noise 0.0397
of the luminance for 0.0396; 0.02 % more secondary rays): what the band differs by from a lane per ray is the
smooth normal's test, not the microfacets' reflectance.

The total reflection per lane at the smooth normal was built, measured and not kept. With it the band matched a
lane per ray (x 0.304 to 0.334 across it by eighths, Y -1.9 %, x +0.0044, y +0.0048), but its colour noise doubled
(0.084 of the luminance for 0.040, full renders at 512 x 512), and `aRoughDenseFlintPrismBlursTheRainbow` and
`aRoughDenseFlintPrismsColoursHaveLittleNoise` failed: a hard edge per wavelength where the microfacets give a soft
one. A ray all of whose lanes reflect totally at the smooth normal reflects as a mirror, as before; while one
refracts there, all pass the microfacets that let them through. The band stays 0.005 bluer and 2 % brighter than
with a lane per ray.

### Checks

- A slightly rough dense flint prism shows a blurred rainbow in previews and full renders. Done: see the table
  (previews) and the done rough interfaces (full renders).
- No regression for rough glass without dispersion. Done: the plain prism keeps 95 % of its light in previews
  (16 % before), its full renders and the check scenes' counters are unchanged.
- Tests: `ATrousDenoiser_test.cpp` (`sparseBrightPixelsKeepTheirLightAndColour`, a single bright pixel's light
  stays), `Raytracer_test.cpp` (`aPreviewOfARoughPrismKeepsTheSlitsLight`), `SpecularFresnel_test.cpp`
  (`angularTermsOfADispersiveInterfaceGiveEachWavelengthsReflectance`); all six test DLLs pass in `release`,
  `high-precision` and `clang-release` (5392 tests each), and clang-cl renders the three check scenes byte-identical
  to MSVC.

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
- Rough interfaces: `sources/raytracing/src/raytracing/Raytracer.cpp` (`traceRoughTransmission`),
  `sources/shading/src/shading/GGXRefractionLobe.cpp` (`sample` of 8 ratios, `densities`),
  `sources/raytracing/src/raytracing/shading/brdf/SpecularFresnel.cpp` (`reflectanceAt`); tests
  `GGXRefractionLobe_test.cpp`, `SpecularFresnel_test.cpp`, `Raytracer_test.cpp`

- The denoiser's excess layer: `sources/raytracing/src/raytracing/ATrousDenoiser.cpp`, `include/raytracing/
  ATrousDenoiser.h` (`estimateVariance`, `filterPass`, `Layers`); the samples' Fresnel per wavelength:
  `SpecularFresnel.cpp` (`angularTerms`, `reflectanceOf`)

## Commits

- `c910bbad` feat: dispersion: a dielectric's index per wavelength (named glasses by their Sellmeier equations:
  N-BK7, F2, SF11, water, diamond; others by Cauchy's law of an Abbe number), the Fresnel reflectance per wavelength,
  a mirror refraction split into groups of wavelengths where they spread apart by more than a pixel (up to
  --dispersion-rays, 8), straight shadow rays; the Dispersion scene (prisms of crown and flint glass); Cauchy's law
  kept to indices above 0 (the scene model, the reader, the explorer's bounded drags, the shader's own guard) and
  the visibility cutoffs taking NaN as below them, so that a prism of too small an Abbe number no longer renders
  without end
- `2d804c4b` feat: rough dispersion: a rough dispersive interface refracts each sample by one lane's index in turn, and
  every lane weighs it by its own density of the direction per the lanes' mean (spectral multiple importance sampling,
  Wilkie et al. 2014) with its own microfacet's Fresnel reflectance: a blurred rainbow behind slightly rough dense
  flint, a twentieth of the colour noise of a lane per ray, no more rays (GGXRefractionLobe's samples and densities of 8
  index ratios, SpecularFresnel::reflectanceAt)
- `b1665457` fix: a dispersed group's sample budgets and cutoffs read reflectances over its own lanes (visibleMaxOf):
  inside a prism of Abbe number 1 the groups reflected at full importance by a violet lane's total reflection, up to the
  trace depth (4.6 times the rays; a close-up's full render 50 s, now 13)
- `9292c0da` fix: the denoiser keeps the light of the pixels it limits: a limited pixel keeps its neighbours' mean, and
  its light above that is a layer of its own (ATrousDenoiser::Layers::excess, with its spectra), filtered by the image's
  weights and added to the image again; the peaks' exception takes the second brightest pixel beside. A preview of a
  white slit through rough glass lost 85 % of its light and turned purple behind a dispersing prism; now 88 to 95 % stay
  (the denoising pass 8 to 15 % more time)
- `6da6b919` feat: a rough dispersive interface's glossy reflection and highlights take each wavelength's Fresnel
  reflectance at their microfacets (SpecularFresnel::angularTerms keep the cosines, reflectanceOf takes the indices per
  wavelength): a wavelength past its critical angle at a microfacet reflects all there; scenes without dispersion render
  byte-identical
- `ba978284` docs: the denoiser's excess layer and the samples' Fresnel per wavelength in the raytracing library's
  CLAUDE.md (measurements, the variants that lost, the smooth normal's total reflection per lane not built in)
