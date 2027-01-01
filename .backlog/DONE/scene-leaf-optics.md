# Leaves that reflect and pass light as leaves do

## Motivation

A leaf against the sun is bright yellow-green, the same leaf from above is dark green with a white sheen. Ours has one
colour for both sides: a translucent material mixes the light from the near and the far side by one grey share and
multiplies both with one colour (`applyBRDF`). And it has no sheen, since the translucent type has no highlight.

What a leaf reflects and what it lets through differ by the wavelength (Disney et al. 2000 review the models). Forests,
the Infrared Garden and every plant preset would gain, mostly by data instead of code.

## What is there

- `diffusion` times the mix of both sides by `translucency`. The raytracer's translucency is **a spectrum already**;
  only the scene model makes it a grey.
- The presets' leaves (`tree_presets.cpp`): an RGB colour and a grey share of 0.2 to 0.5.
- Infrared Garden's grass: `usgs-lawn-grass` beyond the visible, 0.70 at 800 nm. That file measures a **lawn**, many
  blades over each other. With a share of 0.4 a single blade then reflects 0.42 and passes 0.28, and the grass of many
  blades counts the light between them a second time.
- The bright spot opposite the sun, which the models need a formula for, comes by itself here: the leaves are real
  geometry.

## Steps

### 1. The data

- Find spectra of **single** leaves, reflectance R and transmittance T from 400 to 1100 nm, whose license allows them in
  the repository. The PROSPECT model computes both from chlorophyll, water and dry matter. Its coefficients and their
  license are to be checked. Three kinds suffice: a fresh broadleaf, a needle, a dry leaf.
- Without such data the item ends with the sheen (step 3).

### 2. Both sides

- The raytracer's channels are set to diffusion = R + T and translucency = T / (R + T), per wavelength. No change to the
  render paths.
- In the scene model: a translucent material may name a transmitted colour or spectrum beside its colour. Without one it
  is what it is today. The grey share stays for paper and lampshades.
- R + T must stay below 1 at each wavelength: a warning in the log, as for the other channels.

### 3. The sheen

- A specular lobe over translucent materials, off by default: index 1.4 to 1.5, roughness 0.3 to 0.5 for leaves. The
  channels accept it (`ObjectShader`). The base below must be coupled to it on both sides, or light is counted twice.

### 4. Presets and scenes

- All plant presets, the Interior's forest, Halloween, Infrared Garden. Compare a sunlit crown from below and from above
  with photographs.

## Done when

- A single leaf lit from one side gives back R on the near and T on the far side within 1 %, at 8 wavelengths.
- A leaf in an even white surrounding never gets brighter than it.
- The grass in Infrared Garden has one source for a blade's R and T, named in the file.
- Render times within 2 %, as the channels are the same. README pictures of the changed scenes are new.

## Resolution

### 1. The data

- No measured set of single leaves with a licence for the repository was at hand but one (Hovi and Rautiainen's
  boreal leaves and needles, CC BY 4.0, DOI 10.17632/nvgjcn5nsx.1, not taken), so the spectra are computed: the leaf
  model PROSPECT-D (Féret et al. 2017; the plate model of Jacquemoud and Baret 1990), written anew in
  `tools/make_leaf_spectra.py` from the papers, with the specific absorption coefficients and the refraction index of
  the R package prospect at its tag v1.7.0, which is MIT (from 2.0 on the package is GPL-3). The coefficient file
  isn't in the repository: the tool takes it as its argument. Checked: the interface transmittance against a direct
  integration of Fresnel's equations (1e-11), the exponential integral against reference values.
- Five kinds, every 5 nm from 400 to 1100 nm, a reflectance and a transmittance file each
  (`data/spectra/leaf-*-reflectance.csv`, `-transmittance.csv`; and `-body.csv`, see the sheen): a fresh broadleaf (R / T at 550 nm 0.14 / 0.14, at
  800 nm 0.46 / 0.49), a young light one, a needle (0.16 / 0.05, 0.50 / 0.29), a blade of grass (0.13 / 0.11, 0.48 /
  0.48), a dry brown leaf. Their contents are assumptions within what the papers measured, named in each file.

### 2. Both sides

- `MaterialModel::transmitted` (an optional colour, `"transmitted"` in scene files, in the translucency's place),
  `twoSidedColors` (`two_sided_colors.h`): the diffusion R + T and the share T / (R + T), per linear sRGB channel or,
  with a spectrum among them, per nanometre; a warning once per pair where they add up to more than 1.
- One change to the raytracer after all: as two tables, the sum and the share, each averaged over a wavelength's
  tent, the product wasn't the mean of T (0.0017 of the light off at a leaf's red edge with a preview's tents, 11 %
  of its transmittance there). `ObjectShader::Material::translucencyWhole` names the sum's spectrum, the
  translucency's spectrum is T, and `shade` divides their means: a branch for such materials alone. Both sides are
  then exact: within a thousandth at the 8 wavelengths of the eye's and of a silicon camera's context, for all five
  kinds (`SceneCompiler_test::aLeafGivesBackWhatItReflectsAndLetsThroughWhatItTransmits`, `ObjectShader_test`).

### 3. The sheen

- `MaterialModel::sheen` (`"sheen"`, 0 by default), the specular channel's F0 with the material's roughness. Nothing
  in the render paths: the diffuse base is coupled to any specular lobe already, and the far side's lights enter by
  what the lobe leaves. A white translucent plate with a sheen in a white surrounding stays within 2 % of it, one
  that reflects 0.9 below it (`Raytracer_test::aGlossyTranslucentPlateIsNoBrighterThanItsWhiteSurrounding`).
- PROSPECT's reflectance holds the surface's part already (the model's 1 - t40, about 0.04 at every wavelength): a
  sheen over it counts the surface twice and washes a crown out. So each kind has a third file, `leaf-*-body.csv`,
  the reflectance below the surface (a fresh broadleaf's 0.0001 at 450 nm, 0.10 at 550): under a sheen of 0.04 at a
  roughness of 0.3 the leaves are dark green with white glints towards the sun.
- The broad-leaved presets (broadleaf, birch, bush, fern) and the Interior's shrubs and ferns have that sheen. Needles
  and blades of grass don't: its glossy rays cost a broadleaf's preview 21 to 24 % more CPU time (21.8 to 26.3 s from
  afar, 56.2 to 67.9 s close by), and they are thousands, small in an image.

### 4. Presets and scenes

- The presets (`tree_presets.cpp`: broadleaf and bush the fresh leaf, birch and fern the light one, conifer the
  needle, grass the blade; withered leaves the dry one), read from the working directory, a picked colour without
  the files. The Interior's forest (its file and `make_interior_scene.py`), the Sensors scenes' grass
  (`make_sensor_scenes.py`: Infrared Garden and Night Yard), whose blades' two sides are `leaf-grass-*` to the eye
  and the sensors alike; the lawn below them stays `usgs-lawn-grass`. Halloween has no plants.
- A broadleaf's crown with and against the light, old and new, side by side: a little darker and less yellow with
  the light, the same against it. No photographs were compared.

- Outdoors shows it: a young broadleaf in a pot on the terrace, its leaves `leaf-broadleaf-body` and
  `-transmittance` with the sheen (`make_outdoors_scene.py`). A preview takes 32.9 s of CPU time for 21.5 s (single
  runs): the tree and its glossy rays.

### Measurements

- Cornell box, Light Colors and Studio: byte-identical; their CPU times 1.007, 0.98 +- 0.01 (12 pairs) and 1.006 of
  those before (5 pairs).
- Interior: 170 to 173 s of CPU time for a preview, 175.6 s with its shrubs' and ferns' sheen (single runs), its
  image a shade more yellow in the forest.
- Infrared Garden: 30.4 to 32.7 s in colour infrared and 22.3 to 25.4 s to the eye (single runs). Not the code's: the
  blades were 0.062 in the green before, a lawn's darkness painted on each, and are 0.23 now (and 0.95 for 0.5 at
  800 nm), so more of their rays count. To the eye the lawn is three times as bright, in colour infrared crimson.

## Risks

- Open, and `rendering-further-bounces.md`'s: **in the near infrared one bounce isn't enough.** Leaves keep only a
  few percent there, so light goes through many of them. Crowns stay too dark inside until
  `rendering-further-bounces.md` is done.

## Sources

- Disney, Lewis and North 2000, "Monte Carlo ray tracing in optical canopy reflectance modelling", Remote Sensing
  Reviews (`.documents/vegetation/disney-2000-canopy-reflectance-review.pdf`)
- Kokaly et al. 2017, USGS Spectral Library Version 7, https://doi.org/10.3133/ds1035

## Related backlog items

- `rendering-further-bounces.md`
- `DONE/scene-procedural-generators.md`: the plants
- `DONE/illumination-false-colour-sensors.md`: colours beyond the visible

## Commits

- `d50d343a` feat(materials): leaves that reflect and let through what measured leaves do
