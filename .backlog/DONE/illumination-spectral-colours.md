# Spectra where a colour is picked (done parts)

Carved out of `.backlog/illumination-spectral-colours.md`. Options 2 and 3 stay open there, and the uses of colours
that don't take a measured spectrum yet (absorption, scattering, backgrounds, ...).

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

## Commits

- `8733533b` feat: measured spectra as colours: tables by wavelength from data/spectra or the scene, for reflectances, emittances, lights and gels, their curves edited in the explorer
