# Spectra where a colour is picked

## Sequencing

- **Type:** extension
- **Level:** 2 (unpolarized spectral)
- **Depends on:** nothing
- **Blocks:** nothing; `DONE/illumination-metal-ior-data.md` and `DONE/illumination-non-thermal-emitters.md` bring
  measured data of their own kinds and could share the tables' format and loader (the lamps' are compiled in)

## Motivation

The renderer is spectral (8 hero wavelengths per path), but every colour of a scene is authored in three numbers. The
scene model's `Color` is picked in a colour space (sRGB, linear sRGB, XYZ, xyY, HSV, blackbody, D65, A) and compiled
to linear sRGB; the raytracer's material channels and lights carry RGB and upsample it per hit by sigmoid spectra
(`SpectralContext::reflectanceFromRGB`, `fromRGB`, `absorptionLengthsFromRGB`, `meanFreePathsFromRGB`). A spectrum
that three numbers don't describe can't be entered: a measured reflectance (a pigment, a colour checker's patch), a
dye's or water's absorption, a filter's transmittance, a narrow band. Two colours that look the same under D65 and
differ under another light (metamers) are the same colour here.

Where the user picks a colour, a spectral scheme should be one of the choices.

Options 1 to 3 and their open points are done (below): measured spectra wherever a colour is picked, parametric
spectra, Jakob and Hanika's sigmoid spectra in place of Smits' basis with sample budgets by visibility, and lamps,
narrow bands and measured emissions as the colours of emissive materials, the ambient light and the background.

## What there is to build on

- `scenemodel::Color` with its `ColorSpace` and the scene files' colour syntax (`{"srgb": [...]}`,
  `{"blackbody": 5500}`, ...); the scene explorer's `colorRows`
- Lights already keep a spectrum apart from RGB where they are thermal (`EmitterKind`, `EmitterSPD`), a spot's gel a
  reflectance spectrum
- `SpectralContext`: built once per subsample and frame, it could hold the spectra of the scene's constants at its
  wavelengths, as it holds the lights'
- Absorption as "a colour after a distance" and scattering as "a distance times a tint"
  (`DONE/rendering-subsurface-scattering.md`): with a spectral colour both are spectral without further work

## Options

1. **A tabulated spectrum as a colour kind:** `ColorSpace::Spectrum`, values by wavelength (`{"spectrum": {"380":
   0.05, "400": 0.07, ...}}` or a start, a step and values), linear between them, constant beyond the ends; and named
   files (`{"spectrum": "data/spectra/macbeth-13.csv"}`). The explorer shows the curve and a swatch of its colour
   under D65.

### Resolution

- **The colour kind.** `ColorSpace::Spectrum`, its table in `Color::spectrum` (`scenemodel::SpectrumTable`: the
  file's name, the first wavelength, the step, the values; linear between them, held beyond, `at` 8 wavelengths at a
  time; shared by the colours that copy it, compared by content). Scene files: `{"spectrum": "cie-tcs09"}`, a file of
  `data/spectra` by its name without the extension, read from the working directory once per scene file
  (`spectrum_file.h`: a wavelength in nm and a value per line, separated by a comma, a semicolon or white space, `#`
  comments; the wavelengths increasing and evenly spaced, else an error with the line), or `{"spectrum": {"start": nm,
  "step": nm, "values": [...]}}` (the step needed for two values or more). The keyed form by wavelength wasn't built:
  measurements come evenly spaced, and a start and a step say the same. The writer writes a file's name, else the
  table; `scene.schema.json` has both forms.
- **Data.** No ColorChecker: its spectra aren't free to pass on. The CIE's 14 test colour samples of the colour
  rendering index (CIE 13.3:1995, the CIE's dataset DOI 10.25039/CIE.DS.wuiuu9cz under CC BY-SA 4.0: 360 to 830 nm
  every 5 nm) are `data/spectra/cie-tcs01.csv` to `cie-tcs14.csv`, each with its Munsell notation, its name and its
  source in the header (split from the dataset's `CIE_srf_cri.csv`, whose columns summed as the dataset's).
- **What a spectrum means per use** (the design question). A material's diffusion, reflectance, specular and
  translucency take the table as a reflectance: `CumulativeSpectrum::measured`, the table as it is by its integral,
  each wavelength the mean over its tent as the lamps' spectra (`DONE/illumination-non-thermal-emitters.md`), so a
  narrow feature keeps its integral; held beyond the table, not scaled. An emittance and a light's colour emit D65
  through it, as an RGB emittance is D65 through its reflectance (`spectral::rgbToIlluminant`): the emittance at the
  luminance of its colour, a light's colour at luminance 1 (`LightInfo::banded`: the brightness sets the amount). A
  gel lets its transmittance pass (`LightInfo::gelSpectrum`, in `SpectralContext::emittanceOf`; the glowing object
  shows it, `Raytracer::trace`), its RGB `gel` its colour for the rest (the spot's on-axis brightness).
- **The way to the hit** (the design question). The channels keep RGB shaders; the scene keeps the measured spectra
  (`SceneShader::addColorSpectrum`, once per table and use: `SceneCompiler::colorSpectrumIndex`; anew with a rebuild),
  and each `SpectralContext` their means over its tents (`colorSpectra`, built per frame with the light spectra). A
  channel names its spectrum (`ObjectShader::ChannelSpectrum`): alone it is the channel; in a product with other
  factors (a texture, noise, an RGB constant) it multiplies their RGB upsampled. A product's constant spectra multiply
  into one table every nm. The constant's shader samples the spectrum's colour, for what takes RGB: the denoiser's
  albedo (`sampleDiffusion`, also a product's: its RGB times the spectra's colour). Shadow rays through transmissive
  objects take the spectra too (`ObjectShader::reflectanceAt`, `diffusionAt`). Milk glass keeps a measured colour as
  one, times the cloudiness (`typeChannel`: a product).
- **The colour of a spectrum** (the design question). Its XYZ under D65 (`spectrumXYZ`: every nm against the CIE 1931
  colour matching functions; its own luminance, 1 for a reflectance of 1, unlike the spectral spaces' luminance 1),
  linear sRGB for what takes RGB and the swatches. A colour picked in another space and converted becomes the
  reflectance spectrum Smits' upsampling gives it (`reflectanceSpectrumOf`: every 10 nm from 380 to 780 nm, within
  [0, 1]; a colour brighter than white as its proportions, scaled), written into the scene.
- **The explorer.** `colorRows`' Spectrum: a combo of the files of `data/spectra` (listed once; "(in the scene)" for a
  table written into the scene), the curve from 380 to 780 nm (`ImGui::PlotLines`, 0 to 1 or the highest value), the
  colour under D65 (x, y, Y) and the table's extent, the swatch after the space's combo. The values aren't edited
  there.
- **The Lamps scene.** Its patches are TCS09 (strong red), TCS13 (complexion), TCS10 (strong yellow), TCS11 (strong
  green), TCS05 (light bluish green), TCS12 (strong blue), TCS08 (light reddish purple) and a flat white of 0.9 instead
  of the ColorChecker's sRGB values: the four whites of its top row show them differently (metamerism of measured
  reflectances, not of Smits' smooth spectra).
- **Tests.** raytracing: `measured` keeps a table and holds it, the context's colour spectra, a measured gel, `shade`
  with a spectrum alone and in a product. scenemodel: tables, files (columns, comments, errors, the TCS files), the
  conversions, `Color`'s comparison, the spectra as reflectances and light, reading, writing and rejecting them, the
  schema, a light's and a gel's spectrum, the compiler's indices (once per table and use, a product, an emittance,
  anew after a rebuild), milk glass.

### Measurements

- The check scenes' previews (Cornell box, Lighting, Showcase) stay byte-identical, with the same counters.
- Render times against the state before (`f6719f7`), 9 alternating rounds with all threads, the medians' ratios of
  CPU time: Cornell box 1.026, Lighting 1.000, Showcase 0.971, Lamps with its former patches 0.988: within the
  scatter. Both builds at once, one thread each pinned to a P-core of its own, swapped every round (8 rounds): the
  Cornell box 1.013 +- 0.013.
- Profile (a release build with debug information, previews): `ObjectShader::shade` with its channels 5.8 % of the
  busy samples in the Cornell box, 5.1 % in the Showcase, 1.0 % in Lamps (0.8 % with the RGB patches); the measured
  spectra's code (`SpectralContext::colorSpectrum`, the contexts' colour spectra, `reflectanceAt`, `diffusionAt`) took
  none of the samples, in a full render of Lamps either.
- Lamps with the measured patches against the RGB ones, the same build: 1.011 +- 0.013 CPU (pinned pairs, 8 rounds;
  1.033 with all threads, 9 rounds). The measured patches trace 1.2 to 1.3 % more rays (secondary rays 3321472
  against 3277388, shadow rays 5864103 against 5794073, node visits 37.9 M against 37.4 M, the same irradiance
  records): the diffuse and glossy rays' budgets follow what the patches reflect. That is the cost, not the spectra.

## Open points of option 1, done since

- **Editing a table's values in the explorer:** it picks files and shows the curve.
- **The scene's colour spectra after in-place edits:** an edited material adds its tables (once per table and use)
  without the compiler removing those no material names any more, until the next rebuild; trying many files grows the
  list (each context computes every spectrum's means once per frame).

### Resolution

- **Names.** Each spectrum file's first comment line before its values names it (`spectrumLabel`,
  `spectrumFileLabel`): the TCS files begin with "TCS09 strong red" and the like, the CIE's colour names, their Munsell
  notation and source in the lines after. The explorer's combo lists the files by these names (the file's name is the
  item's id and what the scene file keeps).
- **Editing.** The curve is a bar per value from 380 to 780 nm (`raytracerui::SpectrumBars`: a step wide around its
  wavelength, the ends' bars reaching to the range's ends, as the table holds its ends' values; one value one bar over
  the range). A click sets the bar under the cursor to the height there, a drag every bar along the cursor's way since
  the frame before, at the way's height at each bar's middle, to thousandths; the scale (1, or the highest value) stays
  while the button is held, values beyond the range stay as they are. An edited table is the scene's own (no file's
  name; written into the scene file), and each frame's edit commits, so the image follows the drag.
- **The scene's colour spectra.** The compiler counts the channels that hold each table (`SceneCompiler::holdSpectra`,
  per object, after its materials are compiled: the new ones first, so a table both hold stays); one that none holds
  frees its index, which the next new table takes (`SceneShader::setColorSpectrum`) before the list grows. A dragged
  curve takes two indices in turn (`SceneCompiler_test`'s `editedSpectraReuseTheIndicesTheyFree`: eight edits of one of
  two objects' tables, three spectra: the other's and two in turn).
- **Tests.** `spectrum_file_test` (labels), `SpectrumBars_test` (bars, edges, positions), `SceneExplorer_test` (a file
  picked by its label; a press at 420 nm a quarter up dragged to 620 nm three quarters up sets 420, 520 and 620 nm to
  0.25, 0.5 and 0.75 and leaves the rest), `SceneCompiler_test` (the indices reused).

## Absorption and scattering by wavelength (an open point of option 1)

- **Absorption and scattering.** A measured colour as a dielectric's absorption colour or a scattering tint is taken
  as its colour under D65: `absorptionLengths()` and `scatteringLengths()` are lengths per linear sRGB channel, which
  the raytracer upsamples (`absorptionLengthsFromRGB`, `meanFreePathsFromRGB`). "Spectral without further work" (What
  there is to build on) needs lengths by wavelength in the context, as the colour spectra are.

### Resolution

- **At the hit.** `ObjectShader::Material` has two more channel spectra: `transmittanceSpectrum`, the colour white
  light has after the distance in the transmittance constant's w, whose lengths per wavelength
  `SpectralContext::absorptionLengthsOf` gives (-distance / ln, within [0, 1] first: 0 opaque, 1 clear; the RGB path
  ends in the same function, its images byte-identical), and `subsurfaceSpectrum`, a tint that the distance in the
  subsurface constant's w scales to the mean free paths. The camera's rays (`shade`) and the shadow rays through
  transmissive objects (`ObjectShader::absorptionLengthsAt`, in place of the RGB lengths upsampled) take them alike. The
  constants keep the RGB lengths for what takes RGB (`mayTransmit`, the shadow rays' test whether an occluder
  transmits).
- **The compiler.** A dielectric's measured absorption colour and a scattering material's measured tint (milk glass's
  too), where the channel isn't overridden, go to the scene's colour spectra as reflectances (the table as it is), held
  and freed with the others (`holdSpectra`). An override's lengths stay RGB.
- **Tests.** `SpectralContext_test`'s `absorptionLengthsOfATransmittanceSpectrum` (the lengths, opaque, clear, a grey
  as the RGB path gives it), `SceneCompiler_test`'s `measuredAbsorptionAndScatteringTakeTheirSpectra` (a colour from
  0.25 at 400 nm to 0.81 at 700 nm after 2, a tint from 0.5 to 1 over 0.1: the lengths per wavelength for shade() and
  the shadow rays, the mean free paths; back to RGB colours, the RGB lengths).
- **Cost.** The check renders are byte-identical, their counters the same; a branch per transmittance and subsurface
  channel. Paired CPU times of previews against the state before (pinned, one thread each): Showcase 1.001 +- 0.009
  (12 rounds), Scattering 1.011 +- 0.011 and Materials 1.002 +- 0.015 (8 rounds each), within the noise.

## The other colours that took only a measured spectrum's colour (an open point of option 1)

- **Colours that take only a measured spectrum's colour:** the background's colour, the ambient light, the sky's
  ground, a spot's reflector (the hull's reflectance per bounce).

### Resolution

- **The background and the ambient light** take the light of D65 through a measured colour, as an emittance does: one
  of the scene's colour spectra (`colorSpectrumIndex(table, true)`), which every context computes once. The background
  is a `ColorSpectrumBackgroundShader` (the context's spectrum by its index, from every direction), at its colour's
  luminance as the RGB background; the ambient light the spectrum times its brightness per the colour's luminance
  (`SceneShader::setAmbientLight(rgb, index, scale)`, taken in `createSpectralContext`), its RGB kept for what takes
  RGB.
  The compiler's holders (`holdSpectra`) are the objects' materials, the ambient light and the background
  (`ambientSpectra`, `backgroundSpectra`), so that an index nothing holds goes to the next table. A lamp's or a narrow
  band's colour stays its RGB there, as in the material channels.
- **The sky's ground:** a measured reflectance's mean over each of the model's bands' tents (half-width 40 nm, the
  bands' spacing: the tents of the model's linear interpolation between them), within [0, 1]
  (`SkyShader::groundAlbedo(const CumulativeSpectrum&)`, the RGB's Smits reflectance at the bands' wavelengths beside
  it, `groundAlbedo(const Float4&)`); a sky compares its model's band albedos to be the same (`shows`).
- **A spot's reflector:** `SpotLightGeometry::hullSpectrum` (a measured reflectance, `reflectanceSpectrum`), whose
  means over the tents within [0, 1] the hull's bounces take (`SpectralContext::hullReflectanceOf`, at the three
  places that upsampled `hullReflectance`: the shadow rays' patch, the glossy rays' light point and the opening's glow);
  `hullReflectance` stays its colour, for the luminaire's readouts and whether there is a mirror at all.
- **Tests.** `SpectralContext_test`'s `aMeasuredReflectorReflectsByItsSpectrum`, `SceneShader_test`'s
  `ambientLightOfAColourSpectrumIsItsMeansTimesTheScale`, `ColorSpectrumBackgroundShader_test`, `SkyShader_test`'s
  `aMeasuredGroundTakesItsMeansOverTheBands` (a flat table, a ramp at 560 and 600 nm, one above 1; the sky of the bands,
  `shows`), `SceneCompiler_test`'s `measuredAmbientBackgroundGroundAndReflectorTakeTheirSpectra` (the four from a
  table, one colour spectrum for the ambient light and the background; RGB again frees it for the next table).
- **Cost.** The check renders, Spot Reflectors and Clear Sky are byte-identical, their counters the same. A measured
  reflector costs what an RGB one does (Spot Reflectors with one: 1.002 +- 0.004 against RGB, paired, 6 rounds).
  Paired CPU times of previews against the state before (pinned, one thread each): Spot Reflectors 1.003 +- 0.004 (18
  rounds), Clear Sky 1.008 +- 0.010 and Lighting 1.001 +- 0.010 (8 rounds each), within the noise.

## A light's own measured emission (an open point of option 1)

- **A light's own spectrum from a file:** a measured emission (W per nm, a lamp's data sheet) rather than D65 through
  a reflectance; the lamps' spectra are compiled in (`DONE/illumination-non-thermal-emitters.md`).

### Resolution

- **A colour space of its own,** `ColorSpace::Emission` (`Color::ofEmission`), with the measured spectrum's
  `SpectrumTable`: a light's spectral power by wavelength, linear between its values and 0 beyond them (as the CIE's
  tables), at luminance 1 as the other spectral spaces. A light of it emits the table as it is
  (`emissionSpectrum`: `CumulativeSpectrum::ofTable`, `LightInfo::banded`; one value the same power at every
  wavelength), its glowing object in the spectrum as a lamp's. What isn't a light takes its colour, as it takes a
  lamp's (the open point below, done since).
- **Files:** `data/emissions/*.csv` in the spectra's format (`spectrum_file.h`: `EmissionsDirectory`, the loader, the
  listing and the labels by a directory): the CIE's daylight illuminants D50 (ISO/CIE 11664-2:2022, 300 to 830 nm
  every nm), D55 and D75 (CIE 015:2018, 300 to 780 nm every 5 nm), from the CIE's datasets under CC BY-SA 4.0, their
  sources in the headers. Scene files: `{"emission": "cie-d50"}` or `{"emission": {"start", "step", "values"}}`, the
  schema's alternative beside the spectrum's.
- **Conversions:** an emission's colour is its own XYZ at luminance 1 (`emissionXYZ`); a colour picked as one becomes
  its light every 5 nm from 380 to 780 nm, its highest value 1 (`emissionSpectrumOf`: a blackbody's, D65's and A's
  spectra, a lamp's and a band's means over each value's tent, a measured spectrum's D65 through it, another colour's
  D65 through its reflectance spectrum).
- **The explorer:** the Emission space lists the files of `data/emissions` by their labels ("D50 daylight, about
  5000 K") and edits the curve as a spectrum's; its readout is the chromaticity and, for whites, the correlated colour
  temperature, kept per table. The colours' summaries name a measured spectrum or emission (they named none before).
- **Tests.** `spectrum_file_test`'s `readsTheEmissionFilesOfTheDataDirectory` (the three files, their extents and
  their chromaticities within 0.001 of CIE 015:2018's table 2), `spectrum_compilation_test`'s
  `emissionIsTheTableAtLuminanceOne`, `color_conversion_test`'s `emissionsHaveTheirColourAtLuminanceOne` (the
  equal-energy white; six colours converted, their chromaticity within 0.003), `light_compilation_test`'s
  `measuredEmissionsCompile`, `scene_json_test`'s `readsAndWritesMeasuredEmissions`, and the explorer's light editors
  (`SceneExplorer_test`: a spectrum picked as an emission, then the D50 file).
- **Cost.** Nothing in the raytracing library changed: a light of an emission takes the lamps' banded spectra, no new
  work per sample. The check renders and Lamps are byte-identical to the state before; Lamps with D50 in place of its
  4000 K blackbody shows that niche a little cooler.

## Option 2

2. **Parametric spectra:** a Gaussian band (centre, width), a sum of them, a cut-on or cut-off edge, for filters and
   narrow emitters without a table.

### Resolution

- **The shape.** `SpectrumShape`: `SpectralBand`s (a peak and a full width at half maximum in nm, at least 2 nm, and
  a height) summed, 1 without bands, times `SpectralEdge`s (logistic steps from the value below to the value above,
  halfway at their wavelength, a tenth to nine tenths of the step over their width; 0 a sharp step), at least 0;
  `at` 8 wavelengths at a time. A cut-on edge is a long-pass filter, a cut-off edge a short-pass one, both a band-pass;
  bands an RGB LED's three. A line stays the narrow band colour's (`ColorSpace::NarrowBand`, exact as a step of the
  integral): a table every nm resolves a band of 2 nm (its integral within 1e-5), not a line.
- **No new colour space.** A shape is a source of the measured spectrum's and emission's table, as a file is
  (`SpectrumTable::shape`, `SpectrumTable::ofShape`: its values every nm from 380 to 780 nm), so every use of a
  measured spectrum takes it unchanged: a reflectance, a gel's transmittance, an absorption colour, a light's D65
  through it, an emission's power.
- **Scene files:** `{"spectrum": {"bands": [...], "edges": [...]}}` and the same for `"emission"`; a band
  `{"peak", "width", "height"}`, an edge `{"wavelength", "width", "below", "above"}` (the height, below and above 1,
  0 and 1 by default); `{}` is 1 everywhere. The writer writes the shape in place of the values; the schema has the
  third form beside the file and the table.
- **The explorer:** *Bands and edges* heads the files' combo of either space (a cut-on edge for a spectrum, a band for
  an emission to start with); a row per band and edge with *Remove*, *Add band*, *Add edge*. A curve edited with the
  mouse is the scene's own table, without the shape.
- **Tests.** `SpectrumShape_test` (bands at their peak and half their width away, the least width; edges at their
  halfway point, a tenth and nine tenths, beyond; a sharp step; a band-pass filter; a band through an edge; equality
  by every member), `SpectrumTable_test`'s `aShapeIsTabulatedEveryNanometre`, `scene_json_test`'s
  `readsAndWritesParametricSpectra` (bands, edges, `{}`, the round trip written the same), `scene_schema_test` (the
  writer's emissions and shapes accepted, ten wrong ones rejected by both), the explorer's light editors (a parametric
  emission: its peak typed, an edge added, the band removed).
- **Cost.** Nothing in the raytracing library changed: a shape compiles as a table does.

## Option 3

3. **A better upsampling for RGB colours** (Jakob and Hanika 2019, sigmoid spectra; smooth and bounded for every
   sRGB colour) in place of Smits' seven basis spectra: no new input, but saturated colours get plausible spectra.
   Independent of 1 and 2.

### Resolution

- **The model.** A reflectance is S(c0 t^2 + c1 t + c2), S(x) = 1/2 + x / (2 sqrt(1 + x^2)), t the wavelength over the
  renderer's visible range (380 to 780 nm, not the paper's 360 to 830). `spectral::sigmoidSpectrum` evaluates it 8
  wavelengths at a time in a form that keeps its digits where it is dark (the tail 1/2 / (r (r + |x|)), r = sqrt(1 +
  x^2), on the side of the sign of x): the subtraction 1/2 - |x| / (2r) lost them for saturated colours.
- **The tables.** `spectral::SigmoidTable`: three tables, one per channel that is the largest (the paper's Algorithm
  2), 64^3 nodes each of `Float4` coefficients (12.6 MB): that channel's value on the nodes smoothstep(smoothstep(k /
  63)), the two others per it in even steps. Computed on their first use (as a scene's materials are set, or at the
  first render, beside the specular albedo tables), not shipped: fitted to the renderer's own colour matching functions
  and D65, in double precision. Each node by Levenberg-Marquardt on the CIE76 difference with analytic derivatives (as
  Mitsuba's `rgb2spec_opt`), until it is below 0.01 (`rgb2spec_opt` goes to 1e-6, which took 2.5 times as long for no
  difference that shows), the colours by Simpson's rule at 2.5 nm (the tables' 5 nm kinks on its nodes), each node
  started from the three before it along the brightness, extrapolated, from the node 64 / 5 up and then down. 0.07 s
  on 32 threads (1 s of CPU), the same on every compiler and for any number of threads (columns of nodes, dynamically
  scheduled, each a sweep of its own). Resolution 64 by measurement: a colour's spectrum through the renderer's
  sampling (4000 random colours, a third of them saturated) has a CIE76 difference of 0.06 on average, 0.33 for 99 %
  of them, at most 1.15 (a saturated red between nodes); 32 nodes gave 0.15, 1.0 and 3.6. A node's own spectrum
  through the renderer's sampling differs by 0.025 on average, at most 0.25 (the renderer's quadrature against the
  fit's).
- **The lookup.** `SigmoidTable::coefficients`: the table of the largest channel (`argmax3`, ties to the highest
  index), the channels rotated to it by selects, the brightness's interval by two comparisons (with the last nodes of
  the 8 blocks of 8, then with the nodes of the block after those below it) and their bits counted, the cell's indices
  in integer lanes, trilinear between the nodes (`mix`): 10 ns (14.6 with a comparison per block and the indices
  converted one by one: the table's addresses waited for the count).
- **The uses** (`RGBUpsampling.h`, per set of wavelengths `upsamplingAt`, the context's `upsampling`):
  `rgbToReflectance` (diffusion, reflectance, specular, translucency, the absorption's transmittance, a gel, a sky's
  ground, a gobo's colour: the channels clamped to [0, 1]), `rgbToUnbounded` (mean free paths: as pbrt-v4, the colour
  per twice its largest channel, upsampled and scaled back) and `rgbToIlluminant` (lights, emittances, backgrounds,
  the ambient light: the unbounded spectrum times D65, scaled so that white has luminance 1). Greys are flat without
  the tables, white exactly 1. Smits' basis is gone (`smits.h`, `smits.cpp` and their tests).
- **Prepared colours.** A colour that stays the same is upsampled once, as it is set: its coefficients and in w its
  spectrum's scale (`spectral::reflectanceColour`, `unboundedColour`; a grey the coefficients 0, whose sigmoid is 1/2
  at every wavelength, and twice its value), whose spectrum `colourSpectrum` evaluates in 2 ns, bit for bit what
  `rgbToReflectance` or `rgbToUnbounded` give for the RGB (`SpectralContext::fromColour`, `lightFromColour`). A
  material's constant channels are prepared (`ObjectShader::PreparedChannels`, by the channels' setters, `setMaterial`
  and `setOperandMaterials`: the reflectances, the emittance as a light, the mean free paths, the absorption's
  transmittance by `SpectralContext::absorptionColourOf`), and the RGB background's colour (`RGBBackgroundShader`).
  Textures and the gobos' colours, which differ per hit or sample, take the lookup.
- **What changed besides.** A light's colour displays as its RGB (Smits' spectra under D65 only about: the Cornell
  box's warm white light was a little less red and more blue than its RGB). A coloured gobo's colour is now each
  channel's transmission, upsampled per its peak channel (`GoboTransmission`, `goboShare`; the scene model's
  `goboColorPerPeak`): its peak and its colour apart had been upsampled as a product, which a nonlinear upsampling
  doesn't keep (3 % off in `SceneShader_test`). Grey paths through the scattering group in `Raytracer_test` are as
  long as their RGB says (Smits' greys were 6 % longer): the test's ratio threshold went from 1.3 to 1.2.
- **Tests.** `SigmoidTable_test` (every node within 0.02 of its colour, the brightness nodes, lookups at nodes, the
  spectra within [0, 1]) and `RGBUpsampling_test` (the normalized wavelengths, flat greys, primaries and secondaries,
  reflectances within [0, 1] over a grid, colours under D65: white within 0.005, 200 random colours within 0.002, the
  unbounded scaling, white light and coloured lights displaying as their RGB, prepared colours giving the same spectra
  bit for bit); `SpectralContext_test`'s prepared absorption colours, reflectances, mean free paths and lights, and
  `ObjectShader_test`'s `constantChannelsShadeAsTheirValues` (each channel set alone, an operand's material, an opaque
  transmittance). `SpectralContext_test` and `SpotLightGeometry_test` ported; `SceneShader_test` passes as it was (its
  coloured gobo by the channels' transmissions). MSVC and clang-cl render the check scenes byte-identically.
- **Cost.** An upsampling takes 12 ns (the lookup 10, the spectrum 2) where Smits' took 2.5, a prepared colour 2 ns;
  the tables 0.07 s once. The CPU time of the trace against the state before (both builds at once, one thread each
  pinned to a P-core of its own, swapped every round, 10 rounds): the Cornell box 0.98 (± 0.011: its constant colours
  prepared, faster than Smits'), Scattering 1.024 (± 0.011), Spot Projections 1.045 (± 0.012), the Showcase 1.060 (±
  0.009); the first version, without prepared colours and with the slower lookup, took 0.98, 1.047, 1.039 and 1.051.
  Spot Projections traces the same rays: its time is the gobos' colours, a lookup per sample. Scattering traces 1 %
  more rays, the Showcase 3 to 13 % more (secondary rays +4 %, shadow rays +3 %, object shadow rays +13 %, nodes
  visited +3 %), at the same image (mean colours within 0.1 of 255): the sample budgets and cutoffs read a spectrum's
  largest value at the context's wavelengths (`spectralMax`: the glossy and diffuse rays, the subsurface samples), and
  a near grey's sigmoid spectrum rises at the ends of the range, where the colour matching functions don't hold it
  down. The Showcase's marble, linear [0.75, 0.70, 0.69], reaches 0.86 at 779 nm (Smits' 0.75), the floor's [0.03,
  0.03, 0.035] 0.043 at 380 nm (0.035), the backdrop's [0.08, 0.085, 0.1] 0.118 (0.099): without the marble texture
  its object shadow rays were 3 % more, not 13. Since weighed by visibility (below).

## Sample budgets by visibility (an open point of option 3)

- **Sample budgets that read a spectrum's largest value:** `spectralMax` over the context's 8 wavelengths decides the
  glossy and diffuse rays, the subsurface samples and the cutoffs of dim rays and lights. A near grey's sigmoid
  spectrum rises at the ends of the visible range, where the colour matching functions don't hold it down, so the
  budgets spend rays on light the eye barely sees: the Showcase traces 3 to 13 % more rays than with Smits' spectra
  and takes 6 % more CPU time, at the same image (`DONE/illumination-spectral-colours.md`, option 3's cost). A budget
  that weighs the wavelengths by what they add to the pixel (the spectrum times the context's luminance weights, or
  its colour's luminance) would spend them where they show; it changes every scene's samples, so it needs the noise
  measured against the time.

### Resolution

- **Three weightings compared** (a temporary switch, the Showcase and the Cornell box, against the largest value):
  the largest value weighed by the colour matching functions' sum per its largest at the context's wavelengths (z-bar's
  peak dominates the sum: the gold bunny's F0 [1, 0.78, 0.34] counted 0.71 of its peak, 8 % more noise there),
  the spectrum's luminance (y-bar alone: the Cornell box's red wall 11.5 % noisier) and the largest value weighed by
  the largest of the three functions, each per its own peak. Paired CPU times (8 rounds) and the noise between two
  seeds, undenoised, against the largest value:

  | Weighting                | Showcase CPU | noise  | gold bunny | Cornell box CPU | noise  | red wall |
  |--------------------------|--------------|--------|------------|-----------------|--------|----------|
  | the functions' sum       | -6.7 %       | +2.1 % | +8.1 %     | -2.3 %          | +0.7 % | +2.0 %   |
  | luminance                | -7.1 %       | +1.3 % | +4.6 %     | -3.4 %          | +2.5 % | +11.5 %  |
  | each function per peak   | -5.0 %       | +0.8 % | +2.4 %     | -0.8 %          | 0      | +0.5 %   |
  | Smits' spectra, before   | -3.8 %       | +0.2 % | +0.6 %     | -1.7 %          | 0      | +0.5 %   |

  The last, chosen: `spectral::visibilityAt` (the largest of x-bar, y-bar and z-bar, each per its table's peak: 1 at
  the peaks, about 0.01 at 700 nm and 0.004 at 380), per the context's most visible wavelength
  (`SpectralContext::visibility`, at most 1, 1 in a lane), and `SpectralContext::visibleMax`, a spectrum's largest
  value weighed by it: a flat spectrum's value. The glossy rays (`reflectionWeightOf`), the diffuse rays
  (`diffuseRaysOf`, `traceDiffuseReflection`), the subsurface samples (the profile's and the walks'), the translucent
  rays and the transmission's weight read it in place of `spectralMax`; the tests for a reflectance at all (> 0) and
  the lights' cutoffs keep the largest value.
- **Tests.** `cmf_test`'s `visibilityIsEachFunctionPerItsPeak` (1 at the three peaks, within [0, 1], its values at 700
  and 380 nm), `SpectralContext_test`'s `visibleMaxWeighsTheWavelengthsByVisibility` (1 in a lane, a flat spectrum's
  value, a spectrum from 730 nm on below 0.01, the marble's sigmoid spectrum, whose peak reaches 0.84, within 0.68 to
  0.78).
- **Cost.** Paired CPU times against the largest value (8 rounds): the Showcase 0.949 (± 0.007), the Cornell box 0.991
  (± 0.015), Scattering 0.962 (± 0.013), Materials 0.947 (± 0.011); Lighting, of greys, renders byte-identically. The
  noise between two seeds: the Cornell box +0.1 %, the Showcase and Scattering +0.8 %, Materials +3.1 %; the mean
  colours within 0.11 of 255. A profile of the Showcase's full render (3175 samples): `visibleMax` 0.31 % of the
  busy samples with what it calls, none of its own (the product and the horizontal maximum inlined).

## Lamps and narrow bands as colours of what isn't a light (an open point of option 1)

- **Lamps and narrow bands as colours of what isn't a light:** an emissive material's, the ambient light's and the
  background's colour picked as a lamp or a narrow band takes its RGB (measured spectra take theirs since option 1);
  only lights emit a lamp's or a band's spectrum (`LightInfo::banded`).

### Resolution

- **Their own spectra.** An emissive material's, the ambient light's and a colour background's colour picked as a lamp,
  a narrow band or a measured emission (which took its RGB as well) emits that spectrum at luminance 1, as the colour
  has it. The compiler adds it to the scene's colour spectra as light, once per colour it comes from
  (`SceneCompiler::colorSpectrumIndex(const Color&, bool)`; `CompiledSpectrum::source`, a measured table as
  `Color::ofSpectrum`, compared by content; `emittedSpectrum` gives the colour, `compiledSpectrum` the spectrum:
  `lampSpectrum`, `CumulativeSpectrum::narrowBand`, `emissionSpectrum`). An emittance channel of such a constant is the
  spectrum alone (`ChannelSpectrum`, its shader the colour, for what takes RGB), the ambient light the spectrum times
  its brightness (`setAmbientLight`), the background a `ColorSpectrumBackgroundShader`. A reflectance takes the
  colour's RGB as before, and so does a lamp among a product's factors (a texture times a lamp: the lamp's RGB).
- **Brightness** (the user's choice of three: a brightness on emissive materials and the background's for a colour
  background, luminance 1 alone, or scaled through products). `MaterialModel::brightness` (emissive; 1 by default, 0
  or more; `"brightness"` in scene files, written where it isn't 1; the explorer's Brightness row under Glow) scales
  the emittance, an overridden one too (`compileMaterial`: a constant's value, still prepared once; a spectrum alone by
  `ChannelSpectrum::scale`; another shader by a factor). A colour background takes `BackgroundModel::brightness`
  (`{"color": ..., "brightness": 2}`, its row under Colour; before, only images and skies had one): the RGB
  background's colour times it, `ColorSpectrumBackgroundShader`'s `scale`. The scenes have neither: their images stay.
- **As light in the contexts.** `SceneShader::addColorSpectrum` and `setColorSpectrum` take whether a spectrum is
  light and keep its luminance (`getColorLightLuminances`, by `CumulativeSpectrum::xyz`); `SpectralContext` counts
  these as it counts the banded lights: in the clamp's weights (a line clamped as white of its luminance) and in the
  line concentration (the irradiance records' contexts kept apart in previews, the denoiser's contexts, adaptive
  sampling's paired errors). D65 through a measured colour, light before, counts now too.
- **Tests.** `SceneCompiler_test`'s `emitterColoursOfWhatIsntALightEmitTheirSpectra` (neon at brightness 3, a laser,
  F11 as the ambient light at 0.5, a measured emission as the background at 2: their means at a full render's stratum,
  light of luminance 1, the clamp's weights and the line concentration; an RGB glow's constant times its brightness;
  a lamp as a reflectance by its colour; an RGB background times its brightness; freed indices reused),
  `scene_json_test`'s `emissiveMaterialsAndColourBackgroundsKeepTheirBrightness` (read, written where not 1, read
  back) and the rejected values (a negative brightness, a brightness beside an image or a sky or alone),
  `MaterialModel_test`'s `differsByBrightness`, `SceneShader_test`'s `colourSpectraOfLightCountAsBandedLights`,
  `ObjectShader_test`'s `aChannelsMeasuredSpectrumShadesIt` (an emittance alone times its scale),
  `ColorSpectrumBackgroundShader_test`'s `everyDirectionShowsTheColourSpectrumTimesTheScale`.
- **Checks.** The Cornell box, Lighting, the Showcase and Lamps render byte-identically, with the same counters. A
  Lamps scene whose twelve tubes are emissive panels (brightness 20) against the same panels in their RGB (a product
  of the colour and 20, which the build before renders byte-identically): the patches change under the lamps as under
  the Lamps scene's lights (sodium makes them shades of orange, mercury sets them apart); without the firefly clamp
  the full renders' walls agree within a display step where the colours are RGB in both, and differ in hue where a
  lamp's RGB lies outside sRGB (sodium, mercury). With the clamp (4), which takes the panels' radiance down on every
  diffuse ray, the lines lower its weights for all rays (as banded lights do): the niches of RGB colours were up to 17
  % brighter in display values (the blackbody's 69 against 59).
- **Previews.** Emissive objects light others only through diffuse rays, and the records limit each ray to 16 times
  their mean (`DONE/illumination-emissive-surfaces.md`): against a reference (7 x 7 samples, no records, not adaptive, no
  clamp) the previews' walls were 0 to 43 % dark with the spectra (the laser's niche 43 %: its records' contexts kept
  apart, 32 rays each, limited against their own mean), 16 to 41 % with the RGB colours; full renders 2 to 9 % and 4
  to 8 %.
- **Cost.** Paired CPU times (8 rounds): the Showcase 0.994 (± 0.007), the Cornell box 0.998 (± 0.008) against the
  build before; the panels in their spectra against their RGB 1.030 (± 0.020), the lines' contexts kept apart. A
  profile of that scene's full render (325 busy samples): `channelEmittance` 1.8 % with what it calls, five of its six
  samples the RGB niches' sigmoid spectra; the spectrum's lookup and scale one, the contexts' loop over the colour
  spectra none.

## Design questions

- The channels carry RGB (`MaterialShader` returns a `Float4`, textures are RGB images). A spectral constant needs
  another way to the hit: a shader kind that gives the spectrum at the context's wavelengths (`ConstSpectrumShader`,
  sampled with the `SpectralContext`), or the constants' spectra precomputed in the context per material channel.
  Textures stay RGB; a product of a texture and a spectral constant (the overrides' factors) multiplies the upsampled
  texture by the spectrum
- What a spectrum means per use: a reflectance or transmittance within [0, 1], a light's power per wavelength (its
  brightness stays the light's own parameter: normalize the spectrum to luminance 1), absorption or scattering
  coefficients by wavelength as they are measured (per length, without a reference distance)
- The denoiser's albedo guide, the object index pass and the UI's swatches need the colour of a spectrum (its XYZ
  under D65, to linear sRGB, out-of-gamut values clipped for display only)
- The interpolation between a table's wavelengths and the 8 hero wavelengths a step of 50 nm apart: narrow bands
  alias unless the tables are integrated over the strata of a pixel's subsamples

## Related backlog items

- `DONE/illumination-metal-ior-data.md`: n and k by wavelength for metals, tables of the same kind
- `DONE/illumination-non-thermal-emitters.md`: emitters' spectra that aren't thermal (the CIE's lamp tables,
  `spectral::CumulativeSpectrum`)
- `illumination-dispersion-refraction.md`: an index of refraction by wavelength
- `DONE/rendering-subsurface-scattering.md`: absorption and scattering as a distance and a colour
## Commits

- `8733533b` feat: measured spectra as colours: tables by wavelength from data/spectra or the scene, for reflectances, emittances, lights and gels, their curves edited in the explorer
- `86a74636` feat: measured spectra wherever a colour goes: absorption and scattering by wavelength, backgrounds, the ambient light, a sky's ground and a spot's reflector, and a light's measured emission (the CIE's D50, D55 and D75 in data/emissions)
- `5e821c48` feat: parametric spectra: Gaussian bands and logistic edges as a colour's spectrum or emission (an emitter's bands, a filter's cut-on and cut-off edges), in scene files and the explorer
- `2a6440c4` feat: RGB colours upsampled to Jakob and Hanika's sigmoid spectra in place of Smits' basis (tables fitted to the renderer's own CMFs and D65 at first use, constant colours prepared once, a light displayed as its RGB, a coloured gobo's channels upsampled per its peak)
- `f427dff7` feat: sample budgets weigh a reflectance's wavelengths by their visibility (each colour matching function per its own peak): the sigmoid spectra's rise at the ends of the visible range no longer buys rays the eye doesn't see
- `e91e7d1d` feat: lamps, narrow bands and measured emissions as the colours of emissive materials, the ambient light and the background glow in their spectra (emissive materials and colour backgrounds get a brightness; such spectra count as banded lights for the clamp and the line contexts)
