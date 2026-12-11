# Spectra where a colour is picked (done parts)

Carved out of `.backlog/illumination-spectral-colours.md`. Option 3 stays open there, and lamps and narrow bands as
colours of what isn't a light.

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
  lamp's (the open point below).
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

## Commits

- `8733533b` feat: measured spectra as colours: tables by wavelength from data/spectra or the scene, for reflectances, emittances, lights and gels, their curves edited in the explorer
- `86a74636` feat: measured spectra wherever a colour goes: absorption and scattering by wavelength, backgrounds, the ambient light, a sky's ground and a spot's reflector, and a light's measured emission (the CIE's D50, D55 and D75 in data/emissions)
- `5e821c48` feat: parametric spectra: Gaussian bands and logistic edges as a colour's spectrum or emission (an emitter's bands, a filter's cut-on and cut-off edges), in scene files and the explorer
