# Sensors for invisible light: false colour images of near infrared, ultraviolet and heat

## Sequencing

- **Type:** feature
- **Level:** 2 (unpolarized spectral)
- **Depends on:** Level 2 unpolarized spectral pipeline (shipped); the lamps' integrated spectra
  (`DONE/illumination-non-thermal-emitters.md`) for infrared and ultraviolet illuminators
- **Blocks:** fluorescence (not filed yet): light absorbed in the ultraviolet and emitted in the visible needs the
  wavelengths below 380 nm, which a range per render opened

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

The sensors, the materials and lights beyond the visible and the thermal camera are done:
`DONE/illumination-false-colour-sensors.md`. What is left is below.

## Design

### The intensifier's look

- **The intensifier's look** (optional, a post process): its noise (scintillation: the photon count's), the halo
  around bright lights, the round field of view.

### Measured surfaces

- **Skin, paints and water**, which the USGS files taken so far lack: the sensor scenes give their near infrared as a
  level by hand (skin 0.6, a red ball's paint 0.75, the pond 0.002). The ECOSTRESS library (0.35 to 15.4 µm) has paints
  and water, and thermal emissivities as well, which are per material type now.

### What the heat leaves out

The temperatures follow from an energy balance per hit (`DONE/illumination-false-colour-sensors.md`, "The energy
balance"). What it simplifies, by how much it may show:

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

## Out of scope

- Fluorescence and phosphorescence: light re-emitted at longer wavelengths, a material's matrix of wavelengths in and
  out, which the hero lanes would have to share. A separate item, which needs the range per render.
- Heat transfer between objects that touch, and the air's flow.
- The mid infrared (3 to 5 µm, cooled cameras), beyond what the same model gives with another band.

## Related backlog items

- `DONE/illumination-false-colour-sensors.md`: the sensors, what they see and how their images show.
- `DONE/rendering-volumetric-fog.md`: the fog, of which the thermal camera sees what its droplets take of the heat.

## Key files

- `sources/raytracing/src/raytracing/shading/color/show_signal.cpp`, `automatic_gain.cpp`: a single channel's display,
  where the intensifier's look would come before the palette
- `sources/raytracerui/src/RaytracerUI.cpp`: `showPixels`, `prepareOutput`
- `sources/scenemodel/include/scenemodel/CameraModel.h`: the sensor's display settings
- `tools/make_measured_spectra.py`: the measured reflectances
- `sources/raytracing/include/raytracing/shading/heat/HeatContext.h`: the heat a ray finds
- `sources/raytracing/include/raytracing/shading/heat/SurfaceBalance.h`: what a surface's temperature settles at
- `sources/raytracing/src/raytracing/Raytracer.cpp`: `absorbedLight`, `warmthOf`
