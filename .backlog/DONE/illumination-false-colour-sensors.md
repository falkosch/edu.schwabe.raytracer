# Sensors for invisible light: false colour images of near infrared, ultraviolet and heat (done parts)

Carved out of `.backlog/illumination-false-colour-sensors.md`. The look of an image intensifier (its noise, halos and
round field of view), measured skin, paints and water, and fog in the thermal camera's image stay there.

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
