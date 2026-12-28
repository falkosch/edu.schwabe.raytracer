# Sensors for invisible light: false colour images of near infrared, ultraviolet and heat

## Sequencing

- **Type:** feature
- **Level:** 2 (unpolarized spectral)
- **Depends on:** Level 2 unpolarized spectral pipeline (shipped); the lamps' integrated spectra
  (`DONE/illumination-non-thermal-emitters.md`) for infrared and ultraviolet illuminators
- **Blocks:** fluorescence (not filed yet): light absorbed in the ultraviolet and emitted in the visible needs the
  wavelengths below 380 nm that phase 1 opens

## Motivation

The image is what a human observer sees. Every path ends in XYZ through the CIE 1931 colour matching functions, so the
renderer samples only 380 to 780 nm (`spectral::LAMBDA_MIN`, `LAMBDA_MAX`: compile-time constants), where they are
above 0, and the colour conversions search narrow bands only there. Light outside that range has no colour, but
imaging devices see it and make it visible:

- a night-vision device's image intensifier amplifies near infrared starlight and moonlight onto a green phosphor;
- an infrared camera without its filter shows foliage white and the sky dark;
- colour infrared film and satellites show the near infrared as red;
- a thermal camera shows the heat that objects emit as a palette of temperatures;
- an ultraviolet photo shows the nectar guides of flowers, and sunscreen black.

A spectral renderer can emulate them the way the devices work: a sensor whose response covers other wavelengths takes
the place of the observer, and its signal is mapped to display colours (false colour). The scene stays the same, the
camera changes. An infrared illuminator (850 or 940 nm) is dark in the normal image and floods the night-vision one.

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
- **The intensifier's look** (optional, a post process): its noise (scintillation: the photon count's), the halo
  around bright lights, the round field of view.
- **Scenes:** a night yard lit by the Moon and an infrared illuminator, seen by eye and through an intensifier; a
  garden in colour infrared.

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

## Acceptance criteria

- The observer's renders are byte-identical, with the same counters; the three regression renders' time unchanged
  within noise.
- A sensor whose one channel is y-bar gives the luminance of the normal render (within the range's sampling).
- An 850 nm illuminator adds exactly 0 to the observer's image and lights the near infrared one.
- Phase 3: the isothermal enclosure shows one temperature within the noise; a blackbody plate at T reads T.

## Alternatives

- **16 lanes** (the visible 8 and 8 for the sensor) in one render: fused images (a thermal overlay on the visible, as
  modern night vision has), at twice the cost per ray and with every lane type doubled. One range per render first;
  fusion composes two renders.
- **A post process on the RGB image** (a palette of its luminance): no information beyond the visible, an
  illuminator at 850 nm stays invisible, leaves aren't bright. Not an emulation.

## Out of scope

- Fluorescence and phosphorescence: light re-emitted at longer wavelengths, a material's matrix of wavelengths in and
  out, which the hero lanes would have to share. A separate item, which needs phase 1's range.
- Heat transfer, the sun's warming, a thermal camera's lens and detector noise beyond a palette.
- The mid infrared (3 to 5 µm, cooled cameras), beyond what the same model gives with another band.

## Related backlog items

- `DONE/illumination-spectral-output-formats.md`: the 8-channel image could hold a sensor's bins too.
- `DONE/illumination-metal-ior-data.md`: metals' n and k, tabulated from 380 to 780 nm; the sensors want them beyond.
- `DONE/illumination-environment-light.md`: the sky's spectrum beyond 720 nm.
- `DONE/illumination-non-thermal-emitters.md`: the lamps' integrals, `CumulativeSpectrum`'s range.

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
