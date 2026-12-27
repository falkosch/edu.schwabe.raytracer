# Test scenes that show what they are for

## Motivation

Asked for on 2026-12-26, with the README's new pictures: many scenes of the catalog have a feature in them, but don't
show it. Lights stand side by side and their light blends together; the objects in it cast shadows that a point light
would cast too; a light's geometry isn't used (a ring with nothing going through its hole). Every such scene is to be
arranged so that its feature is seen at first glance. The ambient light, which isn't physical, goes from all scenes.

Halloween and Interior set the level. Forms, Materials & Noise, Meshes, Scattering, Neon and Photometric are almost
perfect and only get small changes. The new showcase becomes a space station. The scene list is regrouped, so that
closely related scenes stand together.

## What the review found

Previews of all scenes at 512 x 512 (2026-12-26, `10b47d98`), looked at one by one:

- **Too bright, too white.** Light Shapes, Light Textures, Luminaires and Lighting light a floor and a wall that reflect
  80 %: the light of every source spreads over everything. Light Shapes' mean display-linear luminance is 0.47,
  Halloween's 0.06.
- **Pools overlap.** Spot Reflectors' four spots are 0.8 apart and the larger pools about 2 wide. Spot Projections'
  kaleidoscope covers the whole wall, the rose beside it too. Spot Optics has its window, breakup and dots in one heap.
- **The comparison isn't one.** Spot Reflectors gives the black hull the brightness 1.2 and the mirrored ones 0.5: that
  a mirror adds light can't be seen. Outdoors and Clear Sky are the same five objects under two skies that look alike.
- **Lights without depth.** A surface that glows evenly is a flat silhouette from every side: Mesh Lights' dragon of
  100400 facets could be cut out of paper.
- **Objects that aren't part of it.** A sphere, a box and a chrome ball stand in most light scenes, whatever these show.

What the ambient light contributes (the display-linear mean of previews without it; Procedural and Meshes, built in
code, not measured):

| Scene            | Mean without | Pixels nearly black (below 16 of 255) |
|------------------|--------------|---------------------------------------|
| Photometric      | -20.3 %      | 0 to 51 %                             |
| Spots            | -18.6 %      | 0 to 59 %                             |
| Cornell box      | -13.9 %      | 2 to 2 %                              |
| Halloween        | -11.1 %      | 0 to 6 %                              |
| Spot Optics      | -11.0 %      | 0 to 58 %                             |
| Spot Projections | -8.9 %       | 0 to 30 %                             |
| Lighting         | -8.6 %       | 0 to 0 %                              |
| Fog Shapes       | -6.1 %       | 0 to 0 %                              |
| Spot Reflectors  | -5.6 %       | 1 to 37 %                             |
| Form Lights      | -3.9 %       | 0 to 0 %                              |
| Luminaires       | -3.4 %       | 0 to 0 %                              |
| Forms            | -3.3 %       | 1 to 1 %                              |
| all others       | 0 to -2.7 %  | within 0.4 points                     |

Photometric gains by it: the four bays stand out of the dark instead of a grey haze over all. So the brightness above is
the lights' and the walls', not the ambient light's.

## Rules for every scene

1. **One subject**, named by the scene's title and by the first sentence of its description.
2. **Comparisons change one thing**: the same object, power, distance and colour in each bay, only the subject differs.
3. **Lights keep apart**: a bay, a niche, a partition or enough distance for each. Overlap only where it is the subject
   (colour mixing).
4. **Receivers and occluders fit the light**: near it, shaped for its effect, through its holes, inside it.
5. **Walls reflect 20 to 40 %** where a light's shape is judged. A glowing surface that shows its image or its form
   stays below about twice white, so that the view transform doesn't bleach it.
6. **No ambient light.** Where a scene needs a fill, it gets a real light.
7. **The counter-render**: the scene once more with its subject taken out (a point light of the same power in place of
   the form, no hull mirror, no dispersion). If the two pictures aren't different at first glance, the scene isn't done.
   Both pictures go into this item.
8. **Cost**: a preview takes no more CPU time than today's (Form Lights 84 s, Mesh Lights 38 s, Light Textures 20 s,
   Procedural 86 s on a busy machine), the space station no more than Interior's (83 s).

## The ambient light

- Every scene file loses its `ambient` entry, `procedural_scene.cpp` and `meshes_scene.cpp` their brightness; the
  default is 0 already.
- It stood in for two things: the light of the second and further bounces (at the hits of diffuse rays), and all
  indirect light in Whitted renders. Both get darker. In closed, bright rooms that is light that really is there: 14 %
  in the Cornell box.
- Lights and exposure of the almost perfect scenes are adjusted only where a picture lost something.
- Ward's fixed points in `sources/raytracerui/CLAUDE.md` (*Each scene's ambient light ...*) go; the sections of the root
  and the raytracing `CLAUDE.md` that call it the stand-in stay true for scenes of the user's.
- Not part of this item: tracing further bounces. Diffuse rays' hits could read the irradiance records near them, where
  the camera sees that place. An item of its own if the Cornell box is too dark without.

## Features the scenes need

### A glow that is brighter at its middle (Mesh Lights, Form Lights)

The light bulb effect: the radiance of a glowing surface falls off towards its edge as seen from the viewer:

```
L(theta) = L0 (n + 2) / 2 cos^n(theta)
```

Theta is the angle to the surface's normal, n = 0 today's even glow, and the power stays the same for every n. With n
from 1 to 2 a mesh shows its relief in its own light, and near surfaces are lit more by the facets that face them.

- `LightSurface::factorsAt` already gives each shadow ray a factor by its direction (honeycombs) for box, disc and tube
  lights: the falloff is another factor there, and for form lights, whose surfaces take images but no honeycomb.
- The glowing object shows it (`surfaceEmittance`), the glossy rays' weights take the same radiance
  (`SceneShader::surfaceShare`), the fog's `LightFluence` too, and the cutoffs `radianceBound()` = (n + 2) / 2.
- The ratio estimator loses its exactness, as with a honeycomb: measure the noise of Mesh Lights for n = 0, 1, 2.
- Scene file and explorer: a light's `falloff` (0 and up), shown for lights with a surface.
- Tests: the power over all directions for several n; a disc's irradiance against the integral; n = 0 byte-identical.

### Thin films: oil on water, soap bubbles (Dispersion)

Why there is no oil today: its colours aren't dispersion but interference, the light reflected at the film's top and at
its bottom adding up or cancelling out by the wavelength. The renderer has no such reflectance. The wave optics items
(`illumination-wave-optics-enabler.md`, `illumination-wave-optics.md`) plan it with phases carried along every ray and
advise a small item instead; a spectral renderer needs no more than this one:

- The reflectance of one film per wavelength and polarisation, both averaged (Airy's sum for real indices, r01 and r12
  the Fresnel amplitudes at its two sides, n1 and t its index and thickness). What isn't reflected is transmitted:

  ```
  R = (r01^2 + r12^2 + 2 r01 r12 cos d) / (1 + r01^2 r12^2 + 2 r01 r12 cos d),  d = 4 pi n1 t cos(theta1) / lambda
  ```

- A third kind of lobe in `SpecularFresnel` beside `opaque` and `dielectricInterface`: highlights, reflections and
  refractions then take it alike. It has no angular part that is the same at every wavelength; `dispersiveInterface` has
  the way for that (`angularTerms` keep the cosines). The albedo tables take the interface without the film.
- Material: `film` with an index and a thickness in nanometres, the thickness times a channel (an image or noise: the
  bands of an oil patch are its thickness). A soap bubble is a sphere of index 1 with a film of 1.33.
- Films up to about 2 micrometres: at 550 nm and an index of 1.5 the colour repeats every 50 nm there, against strata of
  5.6 nm in a full render.
- Tests: a thickness of 0 is the bare interface; a quarter wave of index sqrt(n2) reflects nothing at its wavelength;
  reflected and transmitted light add up to 1; a swept thickness against the formula in double precision.
- Reference to read first: Belcour and Barla 2017, *A Practical Extension to Microfacet Theory for the Modeling of
  Varying Iridescence* (rough surfaces; their prefiltering for RGB isn't needed here).

## The scenes

### Showcase: a space station (new, `space-station`)

After the picture of the request: the inside of a station as the ISS has it, but cleaner, futuristic and tense, no
horror. There: a corridor of white equipment walls with blue handrails, on the left a window with rounded corners onto
the Earth's limb and a solar array, hard patches of sunlight falling in, tube lamps along the ceiling's edges, and at
the far end red alarm lamps around a dark round hatch.

Restyled for the renderer:

- **Shape**: an angled corridor (octagonal section, bent once, so that the far end is only half seen), smooth white
  panels with dark gaps, few and large details. The camera stands low and close to the window.
- **Outside**: a planet, a textured sphere lit by the sun, its night side with city lights, its air an ellipsoid of blue
  fog with a soft edge; the station's wing with solar panels (thin films would suit them); a star map as the background.
- **Light**: the sun as a directional light through the window, crisp on the panels; tubes and strips along the ceiling,
  half of them off; red beacons (spots with mirrored hulls) that sweep the end of the corridor in a thin haze; screens
  (box lights with images) and their glow on the wall beside them; a cold light from the half open hatch.
- **Material**: lacquered panels with normal maps, brushed measured metal, glass with a coating, rubber seals, a
  translucent warning cover, a floor polished enough to mirror the lamps.
- **Tension**: one panel open, its cables out, a tool floating in the light, nobody there.
- Features it shows: portals or window light, the sun's disc, fog and beams, mirrored hulls, textured lights, CSG (the
  hatch, the window's frame), normal maps, measured metals, dispersion or films at the glass, an image as emission.
- Built as Interior was: `tools/make_station_scene.py`, models in Blender, textures generated or CC0 and credited.

Today's Showcase stays as **Studio** (`studio`): it is one of the three check scenes (a glass dragon, metals, sphere and
box lights) with the renders of every change so far to compare with. It leaves the README's top.

### Procedural: a city at night (`procedural`)

Today a grid of alternating boxes and spheres. Instead a city that a seed generates: streets by dividing blocks
recursively, buildings by a small shape grammar (base, setbacks, roof with tanks and masts), windows lit by noise, parks
with trees scattered at a least distance, street lamps along the streets, a few coloured signs, a haze over it.

- Another seed gives another city; the same seed the same one on every compiler (integer hashes, no `std::` random
  distributions).
- It stays the stress test: at least 8000 objects and 343 point lights (`PointLightTree`), in code.

### Lighting becomes Light Colors (`light-colors`)

The subject: how the colours of light mix, and what a colour temperature is.

- The larger part: red, green and blue spots onto one white wall, their pools overlapping to yellow, cyan, magenta and
  white. A white figure in front (`chessfigure`) throws three shadows, in cyan, magenta and yellow.
- Below it five niches from 1900 K to 10000 K, one light and the same white object in each.
- The cyan bar and the orange sphere go (their shapes are Light Shapes' subject).

### Shading becomes Textures (`textures`)

The subject: what an image does to a surface, always a pair of the same object, with and without.

- Decoded from sRGB or taken as linear (the two globes); scaled, turned, shifted (three boxes); multiplied by a colour
  or another image; as roughness (fingerprints on a polished ball); as normals (a slab with and without its map: an OBJ
  file, as only these carry normal maps); as cutouts (a leaf card).
- Each pair on a plinth of its own, against the Paranal photo, which stays as the environment.
- The normals shown as colours go (Forms has them), so do the lights on the floor.

### Spot Reflectors (`spot-reflectors`)

- Four bays with the same emitter, shutter and **the same brightness**: black, a mirrored cone, a mirrored pyramid, the
  gold loft. In a thin haze, so that the beams show and not only their pools; each pool on a wall of its own.
- A figure in each beam. The spots hang so that the camera looks into the openings of at least two.
- The fog's estimate for a curved hull's bounces is 8 times too bright over all directions
  (`DONE/rendering-volumetric-fog.md`): this is the first scene that has them. If its beams are noisy, narrow it.

### Spot Projections (`spot-projections`)

- A dark gallery, six projections, each on a surface of its own and of another size: the rose sharp and large on the
  wall; the kaleidoscope on a wall alone; the window across a chair and the floor, as sunlight; the moon small; leaves
  (new) turned and out of focus over a figure; a colour slide on a sphere, which bends it.
- The pair of the parallel and the tilted lens stays, on the floor.
- New gobos: leaves, water ripples, a coloured slide (generated, as the present ones).

### Light Shapes (`light-shapes`)

- Five bays with the same power and colour: a point, a sphere, a disc, a long tube, a panel.
- In each the same lattice of thin rods, upright and lying, over a plain floor. A point draws it sharp, a disc softens
  it with the distance, the tube blurs the rods across it and leaves those along it sharp: the shape is read from the
  shadow.

### Luminaires (`luminaires`)

The subject: what a luminaire's size adds to its profile. Today it isn't seen, as nothing has it without the size.

- Two rows of three bays, the same profile above and below: above as a point, below with its opening (the panel, the
  pendant, the bollard), over the same figure on a polished plate. Above a hard shadow and no lamp in the plate, below a
  soft one and the lamp's mirror image; the pools on the walls the same.

### Light Textures (`light-textures`)

- The two ceiling softboxes go. The honeycomb shows on the striped tube and on the leaf panel.
- A dark room; each light close to what it lights, and dim enough that its image isn't bleached: the test card upright
  on a polished black floor beside a white wall that takes its colours; the leaf panel an arm's length from a screen;
  the tube in a corner, its stripes on both walls; the star panel over a sheet of paper; the night globe beside a white
  ball.

### Form Lights (`form-lights`)

- The cabinet stays. Every light's brightness times 0.67.
- Each niche gets a more complex mesh and an arrangement of its own in place of the same ball, stand and chrome ball,
  chosen by the light's form: a chess figure through the ring, a chain through the link, a rod with a skull through the
  box frame, a teapot under the lampshade, a comb before the cylinder, `heptoroid` before the panel, a chrome ball where
  the form itself is what counts. No two niches alike.

### Mesh Lights (`mesh-lights`)

- The falloff above, so that the meshes have relief.
- A mesh with holes as a light, with something through them: `heptoroid` or `eight`, a long thin rod through a hole, lit
  from all around, as no point and no panel light it.
- The dragon low over a floor of slats, a cage of thin bars around it; the skull close to a wall, its eye sockets dark
  in the light on it; the ghost above steps that its hem lights unevenly. The three balls go.
- Each on a stage of its own, partitions between them. The pulse line stays if it doesn't outshine the others.

### Fog Shapes (`fog-shapes`)

- Light and fog belong together, each fog in a colour of its own: the ghost with an ember inside; the pierced cube with
  a lamp at its centre, whose light comes out of the holes; a narrow beam through the ring's hole and a rod through the
  ring; a solid ball hovering in the hollow of the box, its shadow in the fog behind it; a thin beam that shows only in
  the smoke of the glass ball.
- The red ball, the blue cube and the two large side spots go; one weak light from behind keeps the outlines.

### Outdoors and Clear Sky become one (`outdoors`)

They differ in where the sky comes from (an HDR image, a physical model), which can't be seen. One scene under the
physical sky, whose place, date and time can be moved in the explorer:

- A terrace with a low sun: long shadows, plants and vases (Interior's models), a sundial as the thing to watch while
  the time changes, the glass and gold objects of today.
- `clear-sky` goes from the catalog. `sunny_sky.hdr` stays for the tests that use it; the explorer sets it as a
  background with two clicks.

### Lamps becomes Color Rendering (`color-rendering`)

- What happens there: the same colours under different lamps don't look the same. The arrangement stays.
- Each niche gets two objects in the patches' colours besides the panels, one of them under the lamp, so that its shadow
  falls over part of the patches (the filling light in it is the niche's own).

### Dispersion (`dispersion`)

- The two prisms stay, on a calmer floor.
- A prism as a spectroscope: slits of a blackbody, a white LED, mercury and neon one above the other: a band, a band
  with a gap, single lines.
- More forms: a cut diamond (a CSG form or a mesh), a glass ball, a crystal column, small bright lights behind them.
- An oil patch on wet asphalt and a soap bubble, with the thin films above.
- No rainbow on a wall: shadow rays pass glass straight, there are no caustics.

## Small changes to the almost perfect scenes

- **Scattering**: the leaf becomes one (the potted plant's leaf image as colour, translucency and cutout, on an OBJ
  card), its veins showing against the lamp. The wax slab moves in front of a jade ball and covers half of it; a second
  slab three times as thick stands beside it.
- **Forms, Materials & Noise, Meshes, Neon, Photometric, Cornell box, Halloween, Interior**: only the ambient light
  (Neon has none).
- **Spots and Spot Optics** (not in the request): the same overlap in Spot Optics; its nine beams get room. Spots as it
  is, without the ambient light.

## The scene list in groups

The dropdown lists the scenes in the order in which they were added: Forms and Meshes four places apart, the lights'
scenes between Procedural and Dispersion. Related scenes stand together instead, under a heading each, in the dropdown,
the README's gallery and the documentation alike:

| Group              | Scenes                                                                |
|--------------------|-----------------------------------------------------------------------|
| Reference          | Cornell Box (the default, first), Studio                              |
| Showcases          | Space Station, Interior, Halloween                                    |
| Geometry           | Forms, Meshes, Procedural                                             |
| Materials          | Materials & Noise, Textures, Scattering, Dispersion                   |
| Light Color        | Light Colors, Color Rendering                                         |
| Light Sources      | Light Shapes, Light Textures, Form Lights, Mesh Lights, Neon          |
| Spots              | Spots, Spot Optics, Spot Projections, Spot Reflectors                 |
| Photometric Lights | Photometric, Luminaires                                               |
| Sky & Air          | Outdoors, Fog Shapes                                                  |

- `SceneEntry` gets its group; the catalog's order is the list's. A test checks that each group is in one piece and the
  Cornell box is first.
- The headings can't be picked; the ids for `--scene=<id>` stay without a group.

## What else changes

- `SceneCatalog.cpp`: the new names and ids, 27 scenes stay 27 (a new showcase, one of the skies less).
  `SceneExplorer_test` opens `clear-sky` by its id and walks over the whole catalog.
- The check renders of the root `CLAUDE.md` are `cornell-box`, `lighting` and `showcase`: they become `cornell-box`,
  `light-colors` and `studio`, with new baselines (all three change with the ambient light).
- `CLAUDE.md` in the root, `sources/raytracerui`, `sources/raytracing` and the README name the scenes. Measurements that
  name an old scene keep its name and get a word that it was the scene before this item.
- README: the space station and Halloween at the top, the gallery's pictures and captions anew, and its sentence *Every
  predefined scene* made true or changed.
- Generated files stay small (no file above 50 MB), sources credited.

## Order of work

After each step the new pictures are looked at together, before the next one starts.

1. **Done** (see *Step 1*). The ambient light out, new names and ids, the list in groups, Studio, the merged Outdoors,
   new baselines.
2. **Done** (see *Step 2*). Scenes that only need arranging: Light Colors, Light Shapes, Luminaires, Light Textures,
   Spot Reflectors, Spot Projections, Spot Optics, Fog Shapes, Color Rendering, Textures, Scattering.
3. **Done** (see *Step 3*). The falloff of the glow, then Form Lights and Mesh Lights.
4. **Done** (see *Step 4*). Thin films, then Dispersion; the leaf out of Scattering.
5. **Done** (see *Step 5*). The procedural city.
6. **Done** (see *Step 6*). The space station.
7. **Done.** README, screenshots, documentation: every picture anew (2026-12-27), the gallery with Dispersion, Spot
   Projections, Outdoors and Fog Shapes too, still a selection; the space station's picture at its top, 1029 s at 1024 x
   1024 with 5 x 5 samples per pixel, Halloween's below it.

## Decided (2026-12-26)

1. **Today's Showcase** stays as Studio, one of the three check scenes.
2. **The ambient light** stays a setting of the scene files and the explorer, 0 by default; no predefined scene uses it.
3. **Names**: Lighting becomes Light Colors, Shading becomes Textures, Lamps becomes Color Rendering.
4. **No labels** in the comparison scenes: their arrangement has to explain them, the names are in the explorer and the
   README.

## Step 1: no ambient light, names, groups, Outdoors (2026-12-26)

- **Ambient light**: out of all scene files, `procedural_scene.cpp`, `meshes_scene.cpp` and `make_interior_scene.py`.
  No light was turned up in exchange: with the haze gone, Halloween, Spots and Photometric have more contrast, and the
  Cornell box (14 % darker) keeps its look. Procedural is 4.6 % darker, Meshes 0.3 %. The check scenes trace the same
  rays as before.
- **Groups**: `SceneEntry::group`, `sceneCombo` (all 26 scenes with their nine headings fit without scrolling).
  `SceneCatalog_test` holds that each group is in one piece, that each scene's file calls it as the dropdown does and
  that none has an ambient light; `scene_combo_test` picks from the list with the test engine.
- **Outdoors**: a terrace above the sea instead of the five objects (`tools/make_outdoors_scene.py`, 212 objects, 0.9 s
  and 9 s of CPU time as a preview, Clear Sky 4.5 s). Its counter-render is the same scene at another hour: at 9:00 the
  shadows are short and lie on the other side, at 18:06 the light is orange. The sundial is right: seen from above, the
  shadow's edge lies on the 9 and the 15 o'clock line at these hours, off by the equation of time (3.5 minutes that
  day).
- `clear-sky.json` is gone; `sunny_sky.hdr` stays for two tests.
- README: the new names and ids only. Its pictures and the gallery's order come with step 7.

New baselines of the check scenes (previews, MSVC release, SHA-1 of the PNG):

| Scene          | Image          | Before         |
|----------------|----------------|----------------|
| `cornell-box`  | `d2a3af4c918d` | `e8976416204b` |
| `light-colors` | `1227f2f441f7` | `35ff93da1b3d` |
| `studio`       | `300b62fa899e` | `1cb7eaf534de` |

## Step 2: the scenes that only needed arranging (2026-12-26)

Each picture: before (without the ambient light), now, and the counter-render, the same scene with its subject taken out
(white lights, points in place of the shapes, no openings, no images; black hulls, no gobos and mirrors, no lenses and
gels, no shaped fogs; one lamp for all niches, no textures, matte in place of scattering).

![Light Colors, Light Shapes, Luminaires, Light Textures](scene-catalog-review/step2-1.jpg)
![Spot Reflectors, Spot Projections, Spot Optics, Fog Shapes](scene-catalog-review/step2-2.jpg)
![Color Rendering, Textures, Scattering](scene-catalog-review/step2-3.jpg)

Where a scene differs from its design above, and why:

- **Light Shapes**: six bays instead of five (a small and a large sphere), two rows seen from above, so that the shadows
  are seen whole. The disc and the panel glow from both sides: the light on the floor is then the others'.
- **Luminaires**: a chrome ball mirrors the lamps instead of a polished plate, whose mirror images lie outside the bay
  from this camera. The panel shows its dark back.
- **Spot Reflectors**: seen from above, so the openings aren't looked into; the beams show in the haze instead. The
  mirrors reflect 60 %, not 90: with 90 % all of the pool is as bright as its middle, and a cone's looks like a
  pyramid's. The two still look much alike, as the pyramid's squares blur into each other. The beams of the curved hulls
  aren't noisy, the fog's estimate stays as it is.
- **Spot Projections**: a side table under the leaves instead of a figure (a white rabbit there looked translucent: the
  spot was too bright and its light between the objects too noisy), no water ripples (nothing in the gallery to throw
  them on). `leaves` and `sunset` come from `tools/make_gobos.py`.
- **Light Textures**: no honeycomb on the slide of leaves. A narrow one projects the picture onto a page, but in
  streaks, and leaves the panel black for the camera. The stars throw no shadows that can be told apart: each has a
  thirteenth of the light.
- **Textures**: the land and sea of the globe's map as roughness instead of fingerprints, for which there is no image;
  six pairs, so two boxes instead of three for the transform. The leaf card and the slab come from
  `tools/make_texture_cards.py`.
- **Scattering**: the thick wax slab stands between the lamp and the two jade pieces instead of beside the thin one: it
  glows in a deeper yellow, and the jade before it is darker.
- **Color Rendering**: the objects' shadows fall on each other and the floor, not on the patches: what shades a patch
  from the lamp above it hides it from the camera too.

CPU time of a preview (seconds, single runs beside other renders). Rule 8 holds for two of the eleven; the haze and the
fogs' own lights are what Spot Reflectors, Spot Optics and Fog Shapes gained:

| Scene            | Before | Now  | Scene              | Before | Now  |
|------------------|--------|------|--------------------|--------|------|
| Light Colors     | 4.1    | 6.5  | Spot Optics        | 3.7    | 10.2 |
| Light Shapes     | 6.7    | 9.5  | Fog Shapes         | 14.0   | 31.1 |
| Luminaires       | 26.0   | 12.7 | Color Rendering    | 18.3   | 22.8 |
| Light Textures   | 19.5   | 12.0 | Textures           | 5.3    | 10.1 |
| Spot Reflectors  | 17.2   | 41.5 | Scattering         | 6.4    | 8.0  |
| Spot Projections | 5.7    | 8.0  |                    |        |      |

New baseline of the check scene `light-colors`: `cdc13679311a` (before `1227f2f441f7`); `cornell-box` and `studio` as in
step 1. Light Colors, Light Textures, Spot Projections, Textures and Scattering are byte-identical with MSVC and
clang-cl. All 77 tests of `raytracerui` and 289 of `scenemodel` pass; no code changed.

## Step 3: the falloff of the glow, Form Lights, Mesh Lights (2026-12-26)

Each picture: before (without the ambient light), now, and the counter-render with point lights of the same power in
place of the shapes.

![Form Lights, Mesh Lights](scene-catalog-review/step3-1.jpg)

The new Mesh Lights with a falloff of 0, 1 and 2:

![The falloff 0, 1 and 2](scene-catalog-review/step3-2.jpg)

**The falloff** (`LightSurface::falloff`, a light's `falloff` in the scene file and the explorer, for box, disc, tube
and form lights) is built as designed: a factor per shadow ray, the same in the glowing object, in the glossy rays'
weights and in the fog, the bound (n + 2) / 2. Tests: the power over all directions, a disc's irradiance against its
integral, a sphere's (the same for every n straight below it), a fine mesh against its analytic form, the first rays'
decision, the scene file, the schema and the explorer's row. On the way:

- A lane without a sample asked for a ray without a direction, which as no number went through all facets of a mesh: the
  first preview of Mesh Lights with a falloff was stopped after more than 1300 s of CPU time. Textured mesh lights had
  the same path.
- All 8 lanes of a block were asked for where a hit of a diffuse ray samples one or two (24 lights with a falloff: 118 s
  of CPU time, now 107), and a light with a surface always took all its shadow rays, also where it is hidden (96 s).
- Glossy rays that hit a textured ring or mesh light didn't see its image in their weights, and the cutoffs didn't know
  the images' brightest values. Both are fixed; no catalog scene's picture changed by it.

Where the scenes differ from their design above:

- **Form Lights**: a spiky ball in the box frame and the skull beside the disc, whose light from the side shows its
  sockets; nothing before the panel but the chair, `heptoroid` is a light in Mesh Lights now. The flat-sided and CSG
  lights and Goursat's surface have a falloff of 1, so that their faces and holes show; the round ones look the same
  with and without it.
- **Mesh Lights**: rods through all seven holes of the heptoroid. They throw no shadow, where a point light throws a fan
  of them. The skull stands before brushed metal instead of a wall: its light on a matte wall is too even for the
  sockets to show. The falloff is 2 on the meshes and none on the pulse line, which lights nothing but the partitions'
  edges.

A preview's CPU time (seconds, single runs, scattering by about a tenth) and its noise between two seeds with one
falloff on all lights:

| Scene       | Before | Now      | Falloff 0    | Falloff 1    | Falloff 2    |
|-------------|--------|----------|--------------|--------------|--------------|
| Form Lights | 78     | 78 to 87 | 78 s, 2.4 %  | 89 s, 2.6 %  | 95 s, 3.0 %  |
| Mesh Lights | 37     | 36 to 39 | 31 s, 2.3 %  | 41 s, 2.5 %  | 41 s, 2.8 %  |

Full renders, where no light stops its shadow rays early, pay more: Mesh Lights 609 s of CPU time even and 972 s with a
falloff of 2 on all lights, Form Lights 1047 s even and 1148 s as it is now. The ray test per sample could go for the
meshes' lights, whose samples know their facet, if its smoothed normal were kept with it.

Paired runs of scenes without a falloff against the state before (CPU time, one thread each): Cornell Box 1.004, Light
Colors 0.997, Studio 0.991, Light Shapes 0.999, Light Textures 0.981, Neon 1.005 (standard errors 0.006 to 0.016). The
check scenes and Light Textures keep their images (`cornell-box d2a3af4c918d`, `light-colors cdc13679311a`, `studio
300b62fa899e`, `light-textures 5ad7475fd4f8`), and MSVC and clang-cl render the check scenes and the two new ones
byte-identically (`form-lights 3031f2b8867c`, `mesh-lights 760e10b4bc1c`). All tests pass: `raytracing` 1392,
`scenemodel` 291 (both in high precision too), `raytracerui` 77.

## Step 4: thin films, Dispersion (2026-12-26)

Before, now, and the counter-render: the same scene with glass that doesn't disperse and without the films.

![Dispersion](scene-catalog-review/step4-1.jpg)

Scattering before and now, without the leaf:

![Scattering](scene-catalog-review/step4-2.jpg)

**The films** (`shading::filmReflectance`, `SpecularFresnel::filmed`, `ObjectShader::filmAt`; a dielectric's `film` in the
scene file, three rows in the explorer) are built as designed, with these differences:

- The formula is the characteristic matrix of a layer (Born and Wolf 1.6), the same sum in real numbers: one cosine and
  two divisions per wavelength, no phase shifts to keep track of, and it stays right where light tunnels through a film
  of a lower index than both its sides'. Within 2e-4 of Airy's complex sum in double precision for 8 stacks from 0 to
  2000 nm.
- It is no third kind of lobe but a cover over the dielectric interface, dispersive or not. The albedos aren't the bare
  interface's alone: what the film reflects more of a smooth surface is added, so that filmed milk glass reflects all
  its light and no more (white furnace within 1.5 %). Rough filmed glass loses 3 to 6 % of the light at a roughness of
  0.7, whose compensation is the bare interface's.
- Shadow rays pass filmed glass by the film's reflectance too.
- Belcour and Barla's paper couldn't be read: its PDF and its HAL page refuse automated access. Read instead: the glTF
  extension KHR_materials_iridescence, which implements it, and Byrnes, *Multilayer optical calculations* (arXiv
  1603.02720).

**The scene** differs from its design above:

- The prisms stand upright, leaning back across the view, and bend it sideways: lying, they looked up into the window
  that the oil needs above the view. The slits of the spectroscope are one above the other, as planned.
- The patch of oil lies on dark water, not on wet asphalt: a ray inside glass or water meets only faces it sees from
  behind, so it passes a floor within the water. That was so before; clear water over a floor needs a gap under it.
- It has no lights but glowing objects. The two windows are so large that the diffuse rays find them without noise, and
  as box lights they took a third more CPU time.
- The stones and the films' thickness come from `tools/make_dispersion_models.py`.

A preview takes 8 s of CPU time for 5 before, a full render 139 s for 85: more than the rule allows, for four times as
much glass (the counter-render's 5 s are the same scene without what it shows).

Cost elsewhere: paired runs against the state before, Cornell Box 1.004, Studio 1.005, the old Dispersion scene 1.003
(standard errors 0.004 to 0.005). Two things had cost more at first: the film's fields in every hit's shading data (2 %
of the Cornell box), now asked for at transmissive hits only, and the lobe's share of the ambient light, worked out also
where there is none (a tenth of a scene of filmed glass). A film on every glass of a scene now takes 7 % more CPU time.

The images without films are byte-identical to step 3's (`cornell-box`, `light-colors`, `studio`, `form-lights`,
`mesh-lights`, `light-textures`), and MSVC and clang-cl agree on the new ones (`dispersion 993440d4046e`, `scattering
ae36a963c5d0`). All tests pass: `shading` 103, `raytracing` 1398, `scenemodel` 295 (all three in high precision too),
`raytracerui` 77.

## Step 5: the procedural city (2026-12-27)

Before, now, and the counter-render: the same rules with every random number a half, so that all that the seed decides
is gone.

![Procedural](scene-catalog-review/step5-1.jpg)

Two other seeds from the same camera, and the catalog's city (seed 6) from above:

![Other seeds and the plan](scene-catalog-review/step5-2.jpg)

**The city** is built as designed (`CityPlan`: the ground cut by streets, the blocks cut into lots, some of them parks,
the lamps and the trees; `CityBuilder`: the buildings by their height, the roofs, cars and signs; `CityRandom`: integer
hashes). What came out differently:

- The windows are two images (`tools/make_city_textures.py`), not noise: noise gives blotches, windows need edges. Each
  wall shows a part of its own of them.
- With cuts near the middle and blocks of one size the plan looked like a grid again. The cuts now lie anywhere from a
  third to two thirds, three blocks of ten stay large, large blocks are more often parks, and the heights rise around
  four centers instead of one.
- A moon (a directional light) besides the haze: without it the haze beyond the last street is black, a hard edge along
  the horizon.
- The lamps' lights hang a little below their heads. Right below them, the heads kept the light from everything above:
  no glow over the roofs, and black ones.
- The compilers evaluate two random numbers among one call's arguments in different orders, so each goes into a
  variable first. MSVC and clang-cl then build the same city.

10040 objects and 628 point lights (8000 and 343 before); other seeds 9600 to 10300 and 570 to 660.

**The haze of so many lights** needed a change in the engine: every ray took a row of strata for every light, half of a
preview's time. Now a ray takes those that may show in its pixel, and some of the faint others as much brighter
(`ShownLights`, `sources/raytracing/CLAUDE.md`, Fog). Half the CPU time, the same light and the same noise.

**Cost**: a preview takes 64 to 78 s of CPU time for 85 to 90 before, a full render 853 s for 1043 (a busy machine).
Paired runs against the state before: Halloween 0.989 (standard error 0.002), Fog Shapes 0.992 (0.017), Cornell Box
1.021 (0.019, the median 1.002).

A few single bright pixels at the horizon, the far asphalt's reflections, are there with a row for every light and
without the haze, too: 4 in the full render.

The other images are byte-identical to step 4's (`cornell-box`, `light-colors`, `studio`, `halloween`, `fog-shapes`),
and MSVC and clang-cl agree on the new one (`procedural 2a03bb8f9e83`). All tests pass: `raytracing` 1401 and
`raytracerui` 88 with MSVC, clang-cl and in high precision, `scenemodel` 295 with MSVC and in high precision.
`theTilesOfARunningFrameHaveTheFogsLight` failed once on a busy machine, as it took the image's first tile to be among
the first four done; it waits for that tile now.

## Step 6: the space station (2026-12-27)

Now, and the counter-render: the same station without what it shows (no haze and no air around the planet, no city
lights, no film on the window, a blank screen, the beacon without its mirror, plain plastic in place of the measured
metals, RGB in place of the lamps' and the beacons' spectra).

![Space Station](scene-catalog-review/step6-1.jpg)

**The scene** is built as designed: the octagonal corridor with its bend, the sun through the window, one panel open and
its cables out, a wrench adrift, red beacons in a haze. `tools/make_station_models.py`, `make_station_textures.py` and
`make_station_scene.py` write it. What came out differently:

- The models are written by a script with numpy, not in Blender. All of the inside is one mesh with a material per part:
  the boxes of several meshes overlapped, and rays had to enter each of them.
- The panels are matte. Lacquer and a polished floor took a third of the time; the window's frame and the
  lamps' plates kept the lacquer.
- The stars are an image on a glowing wall far away, not the background: an environment takes shadow rays at every hit.
- The haze ends at the walls: outside the window the sun lights it, a grey veil over the planet.
- The planet's images are NASA's (Blue Marble, Black Marble), with clouds of the script's own. The planet is turned so
  that Sicily lies in the window's lower part, at night.
- No normal maps, no CSG, no portal, no translucent cover: the details are geometry, and there is no sky to let in.

**Cost**: a preview takes 119 to 122 s of CPU time (5.3 to 5.6 s), a full render 2629 s (114 s). The preview is above
this item's limit, the Interior scene's (84 to 89 s on the same day). The first version took 327 s. 105 of the 130 s
that it still took before the last change are the diffuse rays: the irradiance records leave holes on the panels, where
every pixel traces rays of its own, which is also the grain on the floor in full renders.

**Why the records leave holes**: each record's radius is at most a neighbour's plus the distance to it
(`IrradianceCache::clampByNeighbours`), so that light doesn't leak out of corners. A corridor of panels with gaps and
raised frames has small radii everywhere, and they shrink those of the panels between them (median 0.96 to 0.25).
Previews without denoising, single runs:

| Variant                                                 | Space Station | Interior |
|---------------------------------------------------------|---------------|----------|
| as it is                                                | 131 s         | 88 s     |
| without the clamp (light may leak in corners)           | 73 s          | -        |
| neighbours behind a record's plane don't clamp it       | 125 s         | 84 s     |
| a larger cap at grazing angles                          | 130 s         | 88 s     |
| no diffuse colour on gaps, frames and rubber (built in) | 122 s         | -        |

A better clamp could nearly halve this scene's time and take much of its grain away, but it changes the images of all
scenes: an item of its own, `.backlog/rendering-irradiance-clamp.md`.

## Commits

- `903472f1` docs(backlog): scene catalog review: what each test scene is for and how it is to show it, no ambient
  light, the list in groups, a space station as the new showcase
- `44821414` feat: scenes without ambient light, listed in groups: Studio, Light Colors, Textures and Color Rendering by
  their new names, Outdoors a terrace with a sundial under the physical sky in place of the two sky scenes
- `c33c6523` docs(backlog): scene catalog review, step 1: the ambient light out, the names and groups, Outdoors and the
  check scenes' new baselines
- `be3ac55a` feat: eleven scenes rearranged around one subject each: colours that mix, shapes read from a grille's
  shadow, luminaires with and without their size, projections in a gallery, fogs with lights of their own, textures in
  pairs
- `59a2f319` docs(backlog): scene catalog review, step 2: the scenes that only needed arranging, their counter-renders
  and what they cost
- `2faedf06` feat: a glow that falls off towards the edge on box, disc, tube and form lights, so that meshes as lights
  show their relief; Form Lights with an arrangement of its own in every niche, Mesh Lights on stages, each with what
  only a light of its shape lights that way
- `d6d2d361` docs(backlog): scene catalog review, step 3: the falloff of the glow, Form Lights and Mesh Lights, their
  counter-renders and what they cost
- `c1d64edf` feat: thin films on dielectrics (oil on water, soap bubbles) by the interference of the light their two
  sides reflect; Dispersion rebuilt with a spectroscope, cut stones, a soap bubble and oil on a puddle; the leaf out of
  Scattering
- `4b08730b` docs(backlog): scene catalog review, step 4: thin films and Dispersion, their counter-renders and what they
  cost
- `c320bd6e` feat: Procedural is a city at night that a seed generates, in a haze; fogs of many lights take rows only
  for the lights that show
- `4fedef78` docs: README: new screenshots of every scene without the ambient light, the gallery with Dispersion, Spot
  Projections, Outdoors and Fog Shapes; its features, presets, options and controls brought up to date, credits for the
  CIE's spectra and the sky model
- `1abd91ff` docs(backlog): scene catalog review, step 5: the procedural city, its counter-render and what it costs; the
  README up to date with steps 1 to 5
- `e8a176d3` feat: Space Station, a new showcase: a corridor above the Earth's night side, lit by the low sun through
  its window, a few lamps and red beacons in a haze; its models, images and scene written by scripts
- `e293bc5d` docs(backlog): the irradiance records' holes beside small geometry as an item of their own: what the clamp
  by the neighbours costs the space station, what was tried
- `0810f14c` docs(backlog): scene catalog review, step 6: the space station, its counter-render and what it costs
- `da604beb` docs: README: the Space Station at the top, at 1024 x 1024
