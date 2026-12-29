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

The sensors, the materials and lights beyond the visible, measured surfaces, the thermal camera with its energy balance
and the devices' own look are done: `DONE/illumination-false-colour-sensors.md`. What is left is below.

## Design

### What the heat leaves out

The temperatures follow from an energy balance per hit (`DONE/illumination-false-colour-sensors.md`, "The energy
balance" and "What the heat left out"). What it still simplifies:

- **A gel's and a lampshade's absorbed light** doesn't warm them.
- **More than one diffuse bounce of heat:** what the hits of diffuse rays reflect is the air's. It shows on surfaces of
  low emissivity alone (rough metal).
- **Warm air rising** from a candle or a heater warms nothing: the air has one temperature everywhere.

## Out of scope

- Fluorescence and phosphorescence: light re-emitted at longer wavelengths, a material's matrix of wavelengths in and
  out, which the hero lanes would have to share. A separate item, which needs the range per render.
- Heat transfer between objects that touch, and the air's flow.
- The mid infrared (3 to 5 µm, cooled cameras), beyond what the same model gives with another band.

## Related backlog items

- `DONE/illumination-false-colour-sensors.md`: the sensors, what they see and how their images show.
- `DONE/rendering-volumetric-fog.md`: the fog, of which the thermal camera sees what its droplets take of the heat.

## Key files

- `sources/raytracing/include/raytracing/shading/heat/HeatContext.h`: the heat a ray finds
- `sources/raytracing/include/raytracing/shading/heat/SurfaceBalance.h`: what a surface's temperature settles at
- `sources/raytracing/src/raytracing/Raytracer.cpp`: `absorbedLight`, `warmthOf`
