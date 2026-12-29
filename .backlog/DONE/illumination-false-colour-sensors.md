# Sensors for invisible light: false colour images of near infrared, ultraviolet and heat

## What the pipeline assumes today

- **The range:** `wavelengths.h`'s constants, read by about 20 sources: hero sampling (`wavelengthsAt`,
  `wrapToVisible`), the strata of `pixelContext`, `SpectralContext::bandwidth`, the irradiance cache's
  `shiftWavelengths` (linear between lanes 50 nm apart), `CumulativeSpectrum::meanAt`'s band ends, the luminance
  normalizations of the lamps and of the RGB lights' D65 (`upsamplingAt`), the sigmoid spectra's normalized
  wavelength, the sky's bands, the colour conversions.
- **The observer:** `spectrumToXYZ` with the context's CMF weights, then `xyzToDisplayRGB` and AgX. Adaptive sampling
  measures the display luminance (`SubSampleSpread`), the denoiser's albedo is the diffusion's RGB, the firefly clamp's
  weights are per D65 (`SpectralContext::clampWeights`).
- **The tables hold their end values beyond their range** (`tableCoordinates` clamps):
    - the CMF and D65 are tabulated from 380 to 780 nm; the CIE defines the CMF from 360 to 830 nm, D65 from 300 to
      830;
    - the sigmoid spectra (`SigmoidTable`) are fitted over 380 to 780 nm: beyond it a material's reflectance is its
      sigmoid's polynomial extrapolated, which nothing constrains;
    - the sky model's 11 bands from 320 to 720 nm, held beyond 720 nm.

  The CIE's lamp tables are 0 beyond 380 to 780 nm, the atomic lines reach from 360 to 830 nm (sodium's near infrared
  pair at 818 and 819 nm is in `lampSpectrum` already, invisible), `CumulativeSpectrum` covers 330 to 833.5 nm.
  Blackbodies (Planck) are defined everywhere.
- **Materials are RGB colours, upsampled:** nothing says how a leaf, skin, water or black paint reflects at 850 nm. A
  leaf reflects about 50 % there and 5 % of red light, many black dyes are bright in the near infrared, water absorbs
  it. Metals' n and k are tabulated from 380 to 780 nm only (`DONE/illumination-metal-ior-data.md`).

## Design

One sensor per render: it sets the wavelength range of the frame's contexts and the response that replaces the
observer. The default sensor is the observer, and its renders stay byte-identical.

### Phase 1: the range and the sensor

- **A `WavelengthRange`** (its start and width; 8 lanes a width / 8 apart) per frame, in the `SpectralContext` and
  wherever the constants are read now: hero sampling, strata, bandwidth, the band ends, the irradiance cache's shift.
  The visible range stays a constant for the observer, so that its code folds as before (measure the three regression
  renders' time).
- **A sensor** (`SensorResponse`): 1 to 3 channels, each a tabulated response over the range, built into per-context
  weights as the XYZ context is (`spectrumToSignal` in `spectrumToXYZ`'s place). The observer is the sensor of the CIE
  functions.
- **The display:**
    - for 2 or 3 channels, a matrix to display RGB: colour infrared shows the near infrared, red and green as red,
      green and blue; any sensor's channels as chosen primaries;
    - for one channel, a palette: green phosphor (P43), white phosphor (P45), grey, iron, rainbow, white-hot,
      black-hot;
    - the exposure as now, or automatic gain (level and span from the image's percentiles, as the devices do);
    - a palette after a tone curve, not after AgX: AgX desaturates bright colours, and a palette is the output.

  The PNG gets the display, `--save-hdr` the signal.
- **The estimators per the signal:** adaptive sampling and the clamp's weights per the sensor's luminance (the channel
  sum, or the palette's luminance); the denoiser's albedo per the sensor's channels (the reflectance weighed by the
  responses) where they differ from RGB.
- **Tables beyond the visible:**
    - the CMF from 360 to 830 nm and D65 from 300 to 830 nm (the CIE's full tables);
    - beyond each table's range 0 or an explicit extension, not its end value;
    - `CumulativeSpectrum` over the widest range a sensor has (300 to 1100 nm: 1600 entries at 0.5 nm; check its
      build time and memory).
- **Sensors to start**, their responses from datasheets and normalized (the devices' curves are approximate: check
  them against published ones):
    - the observer;
    - a silicon camera without its infrared cut (350 to 1100 nm);
    - an infrared filter (720 nm long pass on silicon, one channel);
    - colour infrared (green, red, near infrared);
    - image intensifiers of generation 2 (multialkali, about 400 to 900 nm) and 3 (gallium arsenide, about 500 to
      900 nm), on a green or a white phosphor;
    - ultraviolet (about 320 to 390 nm: a UV pass filter on a converted sensor).

### Resolution

- **The range**: `spectral::WavelengthRange` (`SpectralContext::range`), the visible one by default, in the contexts'
  hero wavelengths, strata and tents, the irradiance records' shift and the photons' merging. The constants stay for the
  observer.
- **The sensor**: `SensorResponse` and `SignalContext` (`signalOf`, `displayOf`, `brightnessOf`), one path for the
  observer and the sensors in place of `spectrumToXYZ`: the observer is `SignalContext::ofObserver`, and its images stay
  byte-identical. A flat spectrum of 1 has the signal 1 in every channel.
- **The sensors** (`Sensor`, `builtInSensor`): silicon (a photodiode by silicon's absorption, Green 2008), that behind
  Kodak's Wratten 89B and 18A, colour infrared by Landsat's bands and by Kodak's EIR film behind a Wratten 12, the
  multialkali and gallium arsenide photocathodes of Hamamatsu's data sheet TII0007E, 310 to 1100 nm. The film came on
  top of the list above; both intensifiers show in either phosphor (P43 for generation 2, P45 for 3 by default).
- **The display**: `showSignal` (one channel through AgX's curve, then the palette: six of them), `automaticGain` (all
  but a hundredth of the pixels below white), chosen in the camera model (`CameraModel::sensor`, `palette`,
  `automaticGain`), in scene files and in the explorer; `--sensor=<name>`. A palette change repaints without rendering.
- **The tables**: the CIE functions from 360 to 830 nm and D65 from 300 to 830 nm; `CumulativeSpectrum` from 300 to
  1103.5 nm (26 KB each); a sigmoid spectrum holds its value at the ends of the visible range, where its polynomial ran
  on before.
- `--save-hdr` saves the signal, `--save-spectral` the 8 bins under their own wavelengths.

### Phase 2: materials and lights beyond the visible

- **A material's reflectance beyond the visible:**
    - by default the visible reflectance continued, as now;
    - an override in the near infrared (a level, blended in from the red end over a red edge: vegetation's 680 to
      750 nm) and in the ultraviolet;
    - or a preset spectrum from a library of measurements (vegetation, skin, water, snow, concrete, asphalt, fabrics,
      paints): the USGS Spectral Library version 7 (0.2 to 200 µm) and the ECOSTRESS library (0.35 to 15.4 µm) are
      public.

  The transmittance alike: glass transmits the near infrared and is opaque below about 300 nm.
- **Lights:**
    - infrared and ultraviolet illuminators as narrow bands (850 and 940 nm, 365 and 395 nm). The band colour exists;
      `CumulativeSpectrum` needs the range. A light's band peak may then lie outside the visible: its glowing object
      is black to the observer and seen by the sensors. The conversion of a colour into a band stays in the visible
      (a hue);
    - the sun beyond 720 nm, where Hosek and Wilkie stop: the ASTM G173 reference spectrum (280 to 4000 nm), or Planck
      at 5778 K times the atmosphere's transmission;
    - the night sky: moonlight (the sun times the Moon's reflectance), starlight and airglow (strongest in the near
      infrared; Leinert et al. 1998).
- **Scenes:** a night yard lit by the Moon and an infrared illuminator, seen by eye and through an intensifier; a
  garden in colour infrared.

### Resolution

- **Materials**: `BeyondVisibleModel` (a level per side, or a measured spectrum), which becomes another colour spectrum
  of the material's channel (`ObjectShader::ChannelSpectrum::beyond`), blended in from 680 to 750 nm and from 420 to
  380 nm. It takes the diffusion, a metal's F0 or a dielectric's absorption colour. Measured metals have their n and k
  from 300 to 1100 nm.
- **Measurements**: 14 reflectances of the USGS library to 1100 nm (`data/spectra/usgs-*.csv`: grass, needles, a leaf,
  woods, brick, concrete, asphalt, snow, fabrics), by `tools/make_measured_spectra.py`.
- **Lights**: a band beyond the visible has the power of a flat spectrum of luminance 1, as there is no luminance to
  scale it to. The sun and the sky go on by ASTM G173-03 (`daylight_beyond.h`). The night:
  `data/emissions/moonlight.csv` (the sun's times the Moon's reflectance, Kieffer and Stone 2005) and `night-sky.csv`
  (Patat 2003; the J band by Cuby et al. 2000) in place of Leinert et al.'s compilation.
- **Scenes**: Night Yard and Infrared Garden (`tools/make_sensor_scenes.py`).

### Phase 3: heat (thermal infrared, 8 to 14 µm)

A thermal camera sees what objects emit by their temperature, not reflected light: the same tracer with other sources.

- **Every surface emits:** the radiance is the emissivity times Planck's B(T) over the sensor's band, plus what the
  surface reflects (1 - emissivity). Objects get a temperature (in the scene model in °C, a texture for patterns) and
  an emissivity: most non-metals 0.9 to 0.98, polished metals 0.02 to 0.1, mirrors of their surroundings (a thermal
  camera sees a person in a steel door). No heat transfer: the temperatures are given.
- **The paths:** the primary hit's own emission is most of the image, the reflections come by the glossy and diffuse
  rays (no light sampling: every surface is a source).
- **Per band:**
    - roughness relative to the wavelength: a surface smooth by the Rayleigh criterion (RMS height below
      λ / (8 cos θ)) at 10 µm is a mirror there, though rough in the visible;
    - transmission: glass and water are opaque at 10 µm, germanium and some plastics (polyethylene) transparent.
- **The background:** the clear sky's apparent temperature (tens of degrees below the air's at the zenith), the
  ground's.
- **Lights** as objects at their temperatures: a bulb's glass at 100 to 200 °C, not its 2800 K filament (the glass
  blocks it).
- **The display:** a palette of the apparent temperature (level and span in °C, or automatic), and a point's
  temperature as a readout in the UI.
- **A test:** an enclosure at one temperature looks uniform whatever its emissivities (Kirchhoff: a cavity is a
  blackbody).

### Resolution

- `Sensor::Thermal`, 8 to 14 micrometres; `shading/heat/` (`HeatContext`, `HeatProperties`, `HeatSurroundings`,
  `ObjectTemperature`, `TemperatureScale`, `heatRoughness`), `ObjectShader::shadeHeat`, and branches in `Raytracer.cpp`
  where a path would look for lights. No light sampling, photons, fog or clamp.
- **What a surface emits** is one less what its lobes reflect towards the ray, by the albedos that the paths take
  (`emittedShare`), so Kirchhoff's law holds at every angle and roughness, not just for the emissivity along the normal.
- **The rays carry the difference to the air's heat**, the pixel gets the air's back. With the whole heat the
  reflections' noise was 1 to 3 K at the edges of leaves and round things, in scenes that have one temperature
  throughout; now such a scene has none. An enclosure of 57 degrees in air as warm reads within 0.01 K, in air of 20
  degrees within 0.25 K of what its walls' last bounce leaves.
- **Roughness**: Bennett and Porteus' share of the mirror reflection at 10 micrometres instead of the hard criterion:
  a roughness of 0.1 counts as 0.03 there, 0.2 as 0.16, so brushed metal mirrors heat.
- **The model**: temperatures in degrees Celsius with patterns (`TemperatureModel`), emissivities by the material's type
  or its own (`MaterialHeatModel`), the air and an open sky (`HeatModel`), lamps by their glass
  (`LightModel::temperature`).
- **The display**: `showTemperatures` over a range in degrees or the image's own (`automaticSpan`), its scale in the
  Metrics panel, and the temperature beside the cursor.
- **Scene**: Thermal Kitchen; the two other sensor scenes have temperatures too.

## The energy balance

The thermal camera of phase 3 saw temperatures that were given: the sun warmed nothing, a lamp had 50 °C whatever its
power, and fog was clear to it. A render also showed three things that looked wrong.

- **A pattern over the Cornell box in warm air** was a defect: a preview's pixels take 8 sets of wavelengths by turns,
  and each set read a warm plate as another temperature, 1.4 K apart at 50 °C. Heat has one set of wavelengths for all
  pixels now.
- **A dip in the brightness near -74 °C of air** was the automatic range: both lights had a fixed 50 °C, so in cold air
  they stretched the palette until the box fell into its dark end. With lamps that warm by their power the image's mean
  luminance falls evenly from 45 to -120 °C.
- **The image "getting hotter" near the front wall** as well: that wall is a light, had 50 °C, and the range followed it
  into the view. It has 20.2 °C in air of 20 °C now. *Automatic* still follows what is in view; unticked it keeps the
  range shown.

### Resolution

- **The balance** (`SurfaceBalance`, `SurfaceHeat`): what a surface takes up of light and of its own power it loses to
  the air, by heat radiation and, with a conductance, inwards; its steady state, per hit. Convection 2.8 W/(m² K) and 3
  more per m/s of wind (Watmuff et al. 1977, whose terms leave the radiation out, as Palyvos 2008 discusses).
- **The light it absorbs** (`Raytracer::absorbedLight`): the lights, the sky and the sun at each hit through a flat
  sensor from 350 to 1100 nm, with the infrared beyond (`LightInfo::infrared`), in watts by the lux that white stands
  for (`HeatModel::whiteIlluminance`).
- **Heat radiation from warmer surroundings** warms too (`warmthOf`): the share that the air doesn't take is sent back,
  as a diffusion.
- **Lamps** by their efficacy (`lamp_heat.h`, the shares of light, infrared and heat after the US Department of Energy's
  "Thermal Management of White LEDs"): heat isn't computed from the brightness alone, a candle of 0.3 lm/W heats 300
  times as much per light as an LED.
- **Temperatures by image or noise** for objects as before, and for the parts that a mesh's material or a CSG operand's
  covers (`MaterialHeatModel::temperature`), each held, or inside behind a conductance.
- **Fog** takes of the heat what its droplets do (`FogModel::dropletSize`, van de Hulst's anomalous diffraction) and is
  as warm as the air. **The sun's disc** shows in smooth mirrors.
- **The explorer** hid the temperature of box and sphere lights (it asked for the number of their faces, which is 0 for
  these forms): the Cornell box's two lights had no such row. Fixed, with a test.
- **Scenes**: the Infrared Garden's and the Night Yard's temperatures follow from the sun, the clear sky and the house's
  walls; the kitchen's lamps from their power.

### Measurements

- The observer's check scenes are byte-identical to `bcd5586c` with the same counters; paired runs of previews (6
  rounds, one thread each), CPU time per that commit's: Cornell box 1.010 (standard error 0.011), Light Colors 0.997
  (0.013), Studio 1.000 (0.005).
- A thermal preview takes 0.4 to 0.75 of the time of the same scene's own sensor (means of 3 runs: Cornell box 0.48 s
  for 0.85, Thermal Kitchen 0.44 for 0.89, Infrared Garden 0.89 for 1.73, Night Yard 0.88 for 1.98, Outdoors 0.69 for
  0.93, Halloween 4.5 for 9.8), a third before it asked for the light. Halloween's took 8.3 s while every hit of a
  diffuse ray took the lights' light, 3.7 with one of four, four times as strong.
- Not done: a sampling profile of the thermal camera's renders.
- `release`, `clang-release` and `high-precision` pass (raytracing 1534, scenemodel 334, raytracerui 94).

## What the heat left out

The temperatures follow from an energy balance per hit ("The energy balance", above). What it simplifies, by how much
it may show:

- **Thermal inertia:** the balance is the steady state. Stone in the evening still has the afternoon's sun, a shadow
  that has just moved stays warm. It needs a history (the sun's way over the day, a material's heat capacity and
  conductivity), at least the ground's phase lag.
- **Conduction along the surface and through it:** each point settles by itself, so a shadow's edge is as sharp as in
  the light, metal, which would even it out over centimetres, isn't different from cloth, and the unlit side of a leaf
  or a sheet stays cool.
- **Light by way of other surfaces** (the diffuse interreflection) doesn't warm; in a white room that is up to as much
  as the lamps' own. A gel's and a lampshade's absorbed light doesn't warm them.
- **More than one diffuse bounce of heat:** what the hits of diffuse rays reflect is the air's. It shows on surfaces of
  low emissivity alone (rough metal).
- **Emissivities by the wavelength and the direction:** one number per material, flat over 8 to 14 µm. Quartz has a
  band at 9 µm, glass too; the ECOSTRESS library has measured ones (Measured surfaces, above).
- **The air on the way:** water vapour takes about a tenth over 100 m.
- **The camera:** its noise (about 0.05 K), its resolution (160 to 640 pixels) and its lens's blur.
- **Convection** is one number for all surfaces: hot ones facing up lose more than ones facing down, small ones more
  than large ones, and warm air rising from a candle or a heater warms nothing.

### Resolution

- **Inertia and conduction** (`HeatConduction`, `Raytracer::absorbedLight`): a surface's temperature is the mean of what
  it took up before, weighed by its step response (Carslaw and Jaeger 1959), and the heat has spread sideways by a
  normal distribution whose variance grows with the time. So each sample of the light is a time, a point beside the hit
  and, in a thin sheet, a side. By what things are made of (`scenemodel::Substance`, 28 of them with conductivity, heat
  capacity, emissivity and thickness).
- **Thin walls** lose heat on both sides, so they warm less than before: beside objects held at 60 °C (air 20 °C) the
  Cornell box's left wall, 0.6 mm of plaster as it is modelled, is at 27.6 °C, for 33.7 °C where the back lost nothing.
  With a wall 17 cm thick it is at 33.3 °C as foam (33.4 °C by the conductances) and at 31.4 °C as plaster (31.2 °C).
  A `thickness` larger than the form is what counts, so a thin form can stand for a thick wall: the walls as 20 cm of
  brick give 30.8 °C.
- **The day** (`SkyCourse`, `Daylight`): under a physical sky the light and the air's temperature are those of the hours
  before; stone in the evening has the noon's sun.
- **Light by way of other surfaces:** a diffuse ray per sample.
- **Convection** by the surface's tilt and its difference from the air (Walton 1983, as
  [EnergyPlus](https://bigladdersoftware.com/epx/docs/8-9/engineering-reference/inside-heat-balance.html) has the TARP
  algorithm), 3 W/(m² K) more per m/s of wind.
- **The air on the way** by its water vapour (`HeatContext::passedByAir`: the formula of FLIR's cameras, as
  [Thermimage](https://raw.githubusercontent.com/gtatters/Thermimage/master/R/raw2temp.R) has it; Minkina and Dudzik
  2009), by the scene's units per metre.
- **The camera's** noise, resolution and blur: "The devices' own look", below.
- **Emissivities by the direction** (`HeatReflection`): metals emit up to three times as much to the sides, what isn't a
  metal less (its lobe's Fresnel curve, as before). What a surface loses in all follows: a polished metal a third more.
- **Not built: emissivities by the wavelength.** One camera sees the band's mean alone, and so far a lone number per
  material is that mean. Computed for a plate at 20 °C with the spectral reflectance of fused silica (0 to 0.47 over the
  band, a strong one, by [Franta et al. 2016](https://doi.org/10.1117/12.2227580)) against its mean: mirroring a sky of
  -40 °C 0.3 K apart, something at 37 °C 0.25 K, at 80 °C 1.2 K; for water below 0.1 K. A camera that splits the band
  would need it.
- A gel's absorbed light, further diffuse bounces of heat and warm air that rises: "What the heat leaves out" below.

## What the heat leaves out

The temperatures follow from an energy balance per hit ("The energy balance" and "What the heat left out" above). What
it still simplifies:

- **A gel's and a lampshade's absorbed light** doesn't warm them.
- **More than one diffuse bounce of heat:** what the hits of diffuse rays reflect is the air's. It shows on surfaces of
  low emissivity alone (rough metal).
- **Warm air rising** from a candle or a heater warms nothing: the air has one temperature everywhere.

### Resolution

- **What a fixture keeps** warms the lamp (`scenemodel::fixtureShare`, in `lampPower` beside what the body keeps:
  `LampHeat::radiatedWattsPerLumen`, a filament's infrared with it). A gel's share is a radiometer's reading of the
  light with and without it (`SpectralContext::emittanceOf`): dyed gels pass the near infrared, so a blue one takes a
  fifth of a filament's power and more of a daylight colour's. A spot's hull and honeycomb take what 2048 rays from the
  emitter's points through the shutter's outline don't get out (a mirror lining sends on its reflectance per bounce), a
  softbox's honeycomb by its slope (0.8 at 45 degrees). A lampshade is an object of its own: the light it absorbs
  warmed it already (`absorbedLight`).
- **Further bounces** (`Raytracer::traceHeatBounce`): a hit of a diffuse ray sends one ray on by chance, its diffuse
  albedo with what it sends back of the heat it takes up, through a sheet's far side by its translucency, up to
  `RaytraceBaseParameters::heatBounces` rays in a row (`Raytrace::heatBounce`; `--heat-bounces=<n>`, the Config
  panel's *Heat Bounces* with the thermal camera; 0 in the library, 1 in the app). A wall among walls that are held at
  nothing reads the one held wall's 330 K without air, whatever they emit (`heatGetsAroundByWayOfWhatIsNotHeld`: 329.8
  and 329.2 K with 24 for emissivities of 1 and 0.3; 321 and 297 K with none).
- **Warm air** (`HeatPlumes`, `HeatPlume`, `PlumeAir`; `SceneCompiler::setPlumes`): a plume above each object held
  above the air's temperature (by what its surface gives the air), each lamp's glowing object and each point light, by
  Heskestad's fits of the excess and the speed on the axis above a virtual origin, a normal distribution to the sides
  (half at 0.12 z), never warmer than its source. A fire's origin (1.02 D below) is that of a plume that necks in; what
  is only warm starts as wide as it is (D / 0.48 below). A candle of 40 W: 10 K and 0.45 m/s half a metre above it, 3 K
  at a metre. A hit in a plume whose source it sees (one any-hit ray: a shelf shields what is above it) has faster and
  warmer air in its balance (`warmByAir`, `SurfaceBalance::convected`): 0.2 to 2 K on a wall above a candle
  (`warmAirWarmsWhatStandsInIt`). Only in still air, not for held surfaces; 8 plumes per block in lanes, a branch for
  hits outside all of them. The camera doesn't see the air itself, and the air's flow around things stays out of scope.
- Checks: `cornell-box`, `light-colors` and `studio` are byte-identical for the observer, with the same counters, their
  CPU time over 8 alternating runs each within the noise (0.989, 1.017 and 0.996 of that before; 15.9, 10.3 and 19.4
  s before and after). Thermal previews by the bounces (CPU time and the noise between two seeds without the
  denoiser, per those with none):

  | Heat bounces | Cornell box | Thermal Kitchen | Halloween (time) |
  |---|---|---|---|
  | 0 | 1, 1 | 1, 1 | 6.7 s |
  | 1 (the app's) | 1.31, 1.10 | 1.22, 1.16 | 9.2 s |
  | 2 | 1.53, 1.15 | 1.28, 1.18 | 10.7 s |
  | 4 | 1.74, 1.15 | 1.27, 1.19 | 12.9 s |
  | 64 | 1.86, 1.16 | 1.26, 1.19 | 14.3 s |

  A first variant sent half of the rays on, each twice as heavy, without a limit: 1.2 times the time, but 1.5 times
  the noise (blotches on Halloween's walls, where heavy rays find the small flames); a count costs no noise. The
  plumes' and the fixtures' cost isn't measurable (0 bounces against the commit before: within the noise).
- `release`, `clang-release` and `high-precision` pass (raytracing 1583, scenemodel 352, raytracerui 96).

## The devices' own look

- **The intensifier's look** (optional, a post process): its noise (scintillation: the photon count's), the halo
  around bright lights, the round field of view.

### Resolution

- **A post process on the greys** (`shading/device/`, `deviceImage` with a `DeviceLook`), before gain and palette, in
  what shows and in the PNG; the scene-linear output and the temperature at the cursor stay the sensor's.
- **By data sheets** (`scenemodel::DeviceModel`, `compileDevice`): the tube's signal to noise tells how many photons it
  counts at 0.108 mlx on 0.2 mm behind a filter of 10 Hz, the scene's lux through an f/1.2 objective how many a pixel
  gets (the objective is an assumption). Defaults: a signal to noise of 25, 64 lp/mm, a halo of 0.8 mm on a field of
  17.5 mm, which the sheets of [Photonis](https://cdn.shopify.com/s/files/1/3019/2174/files/184-7386A0.pdf) have; the
  [test's conditions](https://wydawnictwo.pan.pl/index.php/mms/article/download/1035/848/4096) also tell that a sixth of
  the electrons land in the halo.
- **The halo** is a disc whose size depends on no brightness, as
  [Allison et al.](https://percept.eecs.yorku.ca/papers/Allison-%20Psychophysics%20of%20Night%20Vision%20Device%20Halo.pdf)
  measured it: electrons that bounce off the channel plate and fall back within twice the gap.
- **The thermal camera:** 320 pixels on the longer side and 50 mK, as
  [common detectors](https://pmc.ncbi.nlm.nih.gov/articles/PMC4721776/table/array2) have, a lens blur of 0.4 of its
  pixels (assumed).
- The Night Yard (now a thin moon and a street lamp, white at 0.05 lux: the dark parts flicker) and the Thermal Kitchen
  show it.

## Measured surfaces

- **Skin, paints and water**, which the USGS files taken so far lack: the sensor scenes give their near infrared as a
  level by hand (skin 0.6, a red ball's paint 0.75, the pond 0.002). The ECOSTRESS library (0.35 to 15.4 µm) has paints
  and water, and thermal emissivities as well, which are per material type now.

### Resolution

- **Skin:** [NIST's reference data](https://doi.org/10.18434/M38597) of 100 people (`nist-skin`, and the ten lightest's
  and darkest's means): these two reflect 0.64 and 0.56 at 850 nm, where the eye sees them far apart.
- **Paints:** a red vinyl toy, a blue tarpaulin and light grey paint on aluminium of the USGS library, which has them.
- **Water:** what a metre lets through (`water-1m`), from Segelstein's index, as an absorption colour: 0.55 at 700 nm,
  0.01 at 850.
- **Not ECOSTRESS:** its library is given out by an order form that asks who one is. Water's thermal emissivity (0.987
  along the normal) follows from the same index.
- The figure's face, the red balls and the pond take them. The garden's pond is 5 cm deep and absorbs as a metre does.

## The second part: checks and costs

- The observer's `cornell-box`, `light-colors` and `studio` stay byte-identical, with the same counters. Paired runs
  against `5b9376e2` (one thread each, 8 pairs), the CPU time per that commit's: 0.998 (standard error 0.006), 0.996
  (0.003) and 1.000 (0.004).
- Thermal previews take more CPU time than with the steady state (paired, 3 pairs): Cornell box 1.67, Outdoors 1.34,
  Infrared Garden 1.36, Thermal Kitchen 1.44. That is what the change buys: samples of the light by time, place and
  side, each with shadow rays and a diffuse ray. Previews with all threads: 0.64, 0.74, 0.95 and 0.47 s, the observer's
  0.66, 0.72, 1.18 and 0.69 s.
- A sampling profile of these four: the rays take most of the time, no function of the heat more than 1.5 %. Cube roots
  (`std::cbrt` of the convection) were 2.1 and 2.6 % in the garden and on the terrace, now 1.2 and 1.6: near the air's
  temperature the losses take a constant, with byte-identical images.
- The devices' look takes 3 ms (Night Yard) and 5 ms (Thermal Kitchen) per frame on the worker thread, nothing without
  one.
- `release`, `clang-release` and `high-precision` pass (raytracing 1575, scenemodel 348, raytracerui 96).

## Acceptance criteria

- The observer's renders are byte-identical, with the same counters; the three regression renders' time unchanged
  within noise.
- A sensor whose one channel is y-bar gives the luminance of the normal render (within the range's sampling).
- An 850 nm illuminator adds exactly 0 to the observer's image and lights the near infrared one.
- Phase 3: the isothermal enclosure shows one temperature within the noise; a blackbody plate at T reads T.

### Resolution

- `cornell-box`, `light-colors` and `studio` are byte-identical to the commit before (`bcd5586c`), with the same
  counters. Paired runs on one thread each, the CPU time per that commit's: 1.004 (standard error 0.004, 24 pairs),
  1.000 (0.005, 6 pairs) and 1.003 (0.006, 6 pairs).
- `Raytracer_test`: `aSensorOfTheLuminanceGivesTheLuminance`, `anInfraredIlluminatorLightsTheSensorsImageAlone` (exactly
  0 for the observer), `aBlackbodyReadsItsTemperature` (within 0.05 K, the mean of a pixel's sub-samples; single ones
  were up to 1.4 K apart, see The energy balance), `anEnclosureOfOneTemperatureLooksEven`.
- `release`, `clang-release` and `high-precision` pass (raytracing 1514, scenemodel 323, raytracerui 93).

## Out of scope

- Fluorescence and phosphorescence: light re-emitted at longer wavelengths, a material's matrix of wavelengths in and
  out, which the hero lanes would have to share. A separate item, which needs the range per render.
- Heat transfer between objects that touch, and the air's flow.
- The mid infrared (3 to 5 µm, cooled cameras), beyond what the same model gives with another band.

## Alternatives

- **16 lanes** (the visible 8 and 8 for the sensor) in one render: fused images (a thermal overlay on the visible, as
  modern night vision has), at twice the cost per ray and with every lane type doubled. One range per render first;
  fusion composes two renders.
- **A post process on the RGB image** (a palette of its luminance): no information beyond the visible, an
  illuminator at 850 nm stays invisible, leaves aren't bright. Not an emulation.

## Key files

- `sources/raytracing/include/raytracing/shading/spectral/wavelengths.h`: the range's constants
- `sources/raytracing/include/raytracing/shading/SpectralContext.h`, `src/raytracing/shading/SpectralContext.cpp`: the
  range per frame, the sensor's weights in place of the XYZ context
- `sources/raytracing/src/raytracing/shading/spectral/cmf.cpp`, `illuminants.cpp`, `RGBUpsampling.cpp`,
  `SigmoidTable.cpp`, `table_lookup.cpp`: the tables and their ends
- `sources/raytracing/include/raytracing/shading/spectral/CumulativeSpectrum.h`: its range
- `sources/raytracing/src/raytracing/Raytracer.cpp`: `spectrumToXYZ` and `xyzToDisplayRGB` per sub-sample, adaptive
  sampling's luminance, the albedo guide
- `sources/raytracing/include/raytracing/shading/color/view_transform.h`: the palettes beside AgX
- `sources/scenemodel`: the sensor (the camera model's, which a scene file may set and the UI switches; not in
  `LightInfo`), materials' reflectance beyond the visible, objects' temperature and emissivity
- `sources/raytracerui`: the sensor's choice, its display options, the temperature readout

## Related backlog items

- `DONE/illumination-spectral-output-formats.md`: the 8-channel image could hold a sensor's bins too.
- `DONE/illumination-metal-ior-data.md`: metals' n and k, tabulated from 380 to 780 nm; the sensors want them beyond.
- `DONE/illumination-environment-light.md`: the sky's spectrum beyond 720 nm.
- `DONE/illumination-non-thermal-emitters.md`: the lamps' integrals, `CumulativeSpectrum`'s range.

## Commits

- `5b9376e2` feat(raytracing): sensors for infrared, ultraviolet and heat in place of the eye, in false colours, with
  temperatures from light, lamps' power, air, wind and sky
- `20adb8a9` feat(raytracing): heat that stays, spreads and gets through what things are made of, over the day, the
  sensors' devices with their noise, halos and pixels, and measured skin, vinyl, tarpaulin and water
- `05dabfab` docs: README: the scenes as other sensors see them, nine screenshots in night vision, colour infrared and
  heat
- `a12d5353` feat(raytracing): heat that a lamp's gel, honeycomb and hull keep, further bounces of heat as a count and warm
  air that rises in plumes
