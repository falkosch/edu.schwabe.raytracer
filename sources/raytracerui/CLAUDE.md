# Raytracer UI

Win32+OpenGL+ImGui executable. Depends on `scenemodel`, `raytracing` and `logging`. All but `main.cpp` builds as the
static library `raytracerui-core`, which the executable and `tests/raytracerui.native-test` link.

## Class hierarchy

```
MessageLoopBasedUI (abstract, Windows message loop)
    └── RaytracerUI (abstract, rendering parameters + observer pattern)
            └── WindowsRaytracerUI (Win32 window, keyboard/mouse input)
                    └── OpenGLWindowsRaytracerUI (OpenGL texture display, ImGui overlay)
```

- `SceneSession` -- the scene the UI shows and edits, on the UI thread: its `scenemodel::SceneModel`, its source (a
  scene file or a scene built in code), unsaved edits, the explorer's selection, the KD-tree balancers
  (`TreeBalancerChoice`, `createBalancer`). `commit()` and `setTreeBalancers()` hand the whole model and both balancers
  to its work queue (`Raytracer::enqueueWork`, a `std::function` so the tests run the work themselves), so a hand-over
  that replaces a pending one loses nothing. The work applies a changed mesh balancer (`Resources::setMeshTreeBalancer`:
  the meshes loaded so far and later), compiles the model (`SceneCompiler`), applies a changed scene balancer and
  publishes the `SceneStatistics` (the Metrics panel's Scene Info) under a mutex. `markEdited()` marks edits the image
  doesn't show (notes) without handing anything over. `commit(true)` is for an edit that others follow at once (a drag
  in the explorer or the window): landscapes get rough meshes (`SceneCompiler::apply`'s `quick`), and `settle()`, called
  when no mouse button is down any more, hands the model over once more for the full ones, only if there was one.
  `addLight`, `addObject`, `duplicateSelection`, `removeSelection`
  edit, select and commit; `generation()` counts the scenes opened and reloaded (the UI moves the view to the model's
  camera where it changes), `layout()` the edits that number lights or objects anew (opened, reloaded, added,
  duplicated, removed), `compiledLayout()` the layout compiled last (each hand-over carries it). `objectInfo`,
  `lightInfo(s)` pass the compiler's infos on (faces, bounds, a mesh's KD-tree; a light's glowing object). `main.cpp`
  owns it (after the `Raytracer`, before the camera is set up and the UI) and compiles the start scene before the first
  render.
- Picking: `ScenePicker` maps the cursor to what the image shows there (the frame's `PassIndexMap`, decoded by
  `scenemodel/pass_index.h`, used only while the model keeps the frame's layout; sphere, box, spot, disc, tube and form
  lights and photometric lights with an opening by their glowing objects) or to the box of a point light, of a
  photometric light without an opening or of a directional light's anchor (the
  nearest first, before the image), by the mode: Object mode objects and fogs, Light mode lights, Camera mode none. A
  fog (`SelectionKind::Fog`) has no surface in the image: Object mode picks it by the handle at its middle
  (`fogHandle`, a cube 20 pixels wide), the nearest one before anything in the image, and where the image shows no
  object by its box (`fogBox`, the compiler's `fogInfos`), the first that the cursor's ray meets; one that is
  everywhere can't be picked in the window, only in the explorer. Light
  mode picks a background's portals too (`SelectionKind::Portal`, those of an environment light: an image's,
  a sky's, or a colour's that lights as one), which the image doesn't show: where the cursor points at no light, the
  first rectangle its ray passes through (`ScreenProjection::rayThrough`, `portalCrossing`), from either side.
  `ScreenProjection` projects the world onto the window with the camera's frustum, as the raytracer casts its rays (the
  image stretched over the window, row 0 at the bottom), cuts edges off at the near plane and finds the image pixel
  under the cursor. `selection_box.h` gives an object's box (its compiled bounds; none for planes), a light's (its
  glowing object's bounds, or a cube that shows `PointLightBoxPixels` = 20 pixels wide around a point light or a
  directional light's anchor; none for directional lights without one), `drawSelectionOverlay` draws the edges of the
  mode's objects or lights into ImGui's background draw list (behind the panels): every one faintly (the nearest first,
  up to 60000 vertices: the OpenGL 2 backend doesn't split draw lists beyond 16-bit indices), the hovered one light
  blue, the selection orange, in Object mode the fogs' boxes and handles too, a hovered or selected spotlight with its
  beam (the shutter in its tilted plane, the barn doors' opening, and at the target's distance the outlines of the field
  and the beam, through a lens as its focus has them), a directional light with its direction (an arrow of 80 pixels
  from where the light comes from to its anchor); in Light mode the portals' rectangles too (`portalCorners`), a hovered
  or selected one with a line from its middle to the side it faces, the room's (`portalNormal`); nothing in Camera mode
- `SceneExplorer` -- the F5 panel: one tree in a table of two columns (the labels in a resizable column fitted to the
  longest label at a material's depth, the values filling the rest). The scene's notes, environment (camera: position,
  look-at point, field of view, *Use current view*, *Back to it*, its *Lens* (a tick; the f-number, the focus *At the
  look-at point* or a *Focus distance*, *Focus on a click*: the next left click in the view, in any mode, sets the
  distance to what the image shows there, by the render's depth map (`WindowsRaytracerUI::focusAt`), the sensor's width
  in millimetres, *Blades* with their number, *Diffraction*, and the focal length and the opening that these come to as
  a readout; an edit renders the view through it without moving the view, `Changes::lens`), the sensor with the wavelengths it sees and, for one
  of a single channel, its palette, *Automatic gain*, or a thermal camera's temperatures (*Automatic* or the coldest and
  the warmest), and for an image intensifier or a thermal camera *Device's look* with what its data sheet tells and, for
  a tube, *White at*, the illuminance that stands for white, by which it counts its photons; *Heat*, with a thermal
  camera alone: the air's and an open sky's temperature, the wind, *White at*, the air's daily range (under a physical
  sky), its humidity and the air's pressure (what has no effect without air is hidden); *Units per metre*, with a
  thermal camera, a lens, a sky with air or waves on water;
  ambient light (its colour and brightness, or *From background*:
  the background's mean radiance times a share, with its brightness as a readout); background color and brightness (and
  *Environment light*: whether it lights as an image and a sky do), environment image (its rotation and brightness) or
  sky (*Air*; the latitude, the day of the year, the solar time, the axial tilt and north; with air the turbidity and
  the ground's colour; *Sun*: brightness (0: none), temperature, radius, distance and the planet's own orbit (*Year*,
  *Year from*, its ellipse); *Further suns* and *Moons and
  planets*: lists of nodes with *Remove* and *Add sun*, *Add moon*, *Add planet* (one like Saturn), each with its orbit,
  size and surface (an orbit's *Nearest at* only where it has an *Eccentricity*); where each stands, how wide it looks,
  how far away it is, a body's phase and how much of it lies in the planet's shadow are readouts, `celestialPlaces`,
  also in the nodes' summaries; with air *Clouds*: a list of layers with *Add cumulus* and *Add cirrus*, each with its
  kind (another starts with its defaults), seed, cover and, above 0, base height, thickness, size, how far light gets in
  them, *Rain* (*Falling ice* from cirrus) and wind, and how much of the sun's light passes them, *Sunlight*, as a
  readout; *Stars*: their seed with *Another*, brightness, *Galaxy* and, with one, its tilt, node and middle, the
  starlight as a readout; with air *Airglow*; the brightness;
  without air *Environment light*), with the light it gives a white surface facing up (and a sky's illuminance in lux),
  and an environment light's portals (*Portals*: each with its name, position, rotation and size and *Remove*; *Add
  portal* puts one at the camera's look-at point; a click on a portal's label selects it, *Duplicate* and *Delete* take
  it, and a portal picked in the window opens its node)), the fogs (*Fog*: each with its
  name, distance, colour, anisotropy, shape, falloff height and wisps, and what these bring: a box's or an ellipsoid's
  position, rotation, size and softness, a form's position, rotation, scale, softness (hidden for a form without bounds)
  and the form itself (an operand's rows, without materials), the base height, the wisps' size and seed; *Remove* and
  *Add fog*; a click on a fog's label selects it, *Duplicate* and *Delete* take it, and a fog picked in the window opens
  its node), then the lights and objects, each a node whose children are its properties: a light's name, notes, type,
  position or direction (and a directional light's anchor and, with an angular radius, whether it shows its disc), a
  spot's target, emitter, shutter, roll, length, beam and field angles (editable where both outlines have one shape,
  also with a lens: they set the sizes at the length; where the shapes differ, the shutter tilts or barn doors cut the
  beam, notes tell where it goes to each side, `scenemodel::spotAngles`), lens and focus, barn doors (opening,
  distance), tilt, filter, gobo (an image of `data/gobos`, its plane and rotation), reflector and its reflectance,
  housing and its on-axis brightness (with the bounces and the gobo), a photometric light's target, roll, profile (the
  files of `data/ies`) and opening (none, the profile's with the scene's units per metre and a note of what the file
  gives, or a rectangle's or an ellipse's size), color, brightness, gel and its color (any light's), radius, length,
  two-sided, size, rotation, glowing faces; an object's name, notes, form (the mesh files of `data/meshes`, OFF files by
  their names and OBJ and glTF files with their extension, whose materials "File's materials" lists by their names: each
  as the file describes it, its values shown but not editable, or ticked "Replaced" with a material of the scene's, with
  a note of the cutouts and the normal map the mesh took from it (they stay with a replacement); a lathe's profile (its
  points dragged, added and removed) and smoothing, a CSG form's operation and its operands' forms (closed meshes among
  them, the bunny to start with), placements and own materials (ticked, one starts from the material around it), a CSG
  layer's positives and cutouts, each with its form, placement, material and grid (count and spacing per axis), added
  and removed, a landscape's seed, sides, hills, erosion and resolution with its lowest and highest point, its time and
  memory as readouts, and its clearings by their shapes, the objects among them picked by name (renaming an object
  renames it there), its cuts
  likewise (a form with its placement, grid and walls' material, or the box around objects with its margin), and its
  plants ("Plants": each kind's seed, density, spacing, sizes, variants, share of dead ones,
  limits by height and slope, form, material and leaves' material, with how many stand there, are dead, broken and
  uprooted; the storm that went over all of them; the material of the earth in the pits), a tree's kind (`TreePreset`:
  takes the shape, the bark and the leaves, keeps the seed and the condition), seed, trunk, crown, levels of branches
  and leaves with its time, memory and parts as readouts, its condition ("Condition": shade, drought, the years it has
  been dead and takes to rot, those that moss takes to cover it, its fungi per metre, a storm's wind, direction and age,
  anchorage and
  strength with the winds that fell it and what became of it as readouts; rows that change nothing are hidden), its
  leaves' material beside its own ("Leaves' material": the tree's until it is edited; those of withered leaves, broken
  wood, the roots' earth and the fungi where it has them), faces and bounds from `SceneCompiler::objectInfos`),
  placement, material
  (type, parameters: an emissive one's brightness, a translucent one's translucency, or with *Transmitted colour* a colour of its own for what passes in the
  slider's place, and its *Sheen* with a *Roughness* once it has one, a dielectric's dispersion (none, by
  its Abbe number or a named glass: the glass's index and Abbe number as readouts in place of the index's and the Abbe
  number's drags; with an Abbe number, each of the two drags bounded by the other where Cauchy's law keeps every visible
  index above 0, typed values clamped too), its film's thickness in nanometres and, with one, the film's index and
  channel, its absorption colour (`colorRows`) and distance, its cloudiness with its colour above 0, the scattering
  distance and tint (`colorRows`), the scattering method where it scatters and the anisotropy with a random walk;
  sliders span a parameter's whole valid range, and a row that can't have an effect is hidden: the roughness without a
  specular lobe, the anisotropy with the profile, the absorption distance of a white absorption colour, the scattering
  tint without a scattering distance; *Water waves* (a tick; the wind, where it comes from, how far it has blown
  over the water or, without a tick, as far as that reaches, the time, a seed) or the *Bump height* (0: none) and with
  one the *Bump* channel, a solid noise until it is overridden; channel overrides down to the factors of products, with
  the images of `data/textures`, a *Solid noise* (its size per axis, *Along branches* or the axes, shape, octaves,
  detail and seed), and to *Layers by place*, listed from the top as they
  lie: each with its channel and, above the lowest, the heights and slopes it lies between, their blends, its cover and
  patches, *Raise* and *Remove layer*; *Add layer* puts one on top; *Beyond the visible*, its level in the near infrared
  and the ultraviolet or a measured spectrum, and with a thermal camera its substance and thickness, its emissivity,
  whether heat passes it, what glows its efficacy, and a mesh's or an operand's material a temperature of its own), its
  temperature with its conductance and a map (a thermal camera's; a light has an efficacy and a temperature there, a fog
  its droplets' size; what isn't given is a readout of what it comes to) and texture transform. A form light's form is
  any of them but the plane, a CSG form's operands without materials there, a tube path's points dragged, added and
  removed with its radius; a box, disc, tube or form light's images (the files of `data/textures` or none: a box's per
  glowing face, with the mode, distribute or filter, and the image rotation) and a box, disc or tube light's honeycomb
  with its cut-off angle; the falloff of the glow of these four towards the edge; a photometric opening's height (an
  ellipsoid's size along the axis) and glow. A click on a node's label selects and opens it, its arrow opens and closes
  it; a selection made by *Add light*, *Add object* (in the middle of the view, at the camera's look-at distance),
  *Duplicate* or *Delete* opens its node and scrolls there. The closed nodes of a list draw through `ImGuiListClipper`
  (the Procedural scene's 629 lights and 10000 objects stay fast), the open ones in full. Open, Reload (discards edits),
  Save, Save As. Open, the Config panel's scene list and closing the window ask before they drop unsaved edits
  (`DiscardPrompt`: a modal *Unsaved edits* with *Discard edits* and *Cancel*, which keeps what was asked for until it
  is answered; `WindowsRaytracerUI::confirmClose` for `WM_CLOSE`; not with `--exit-after-render`, and not Reload, which
  says what it does). A typed value (Ctrl + click) stays within its row's bounds (`dragRow` and `sliderRow` clamp by
  default): the bounds are the value's domain, which the reader of scene files checks, so a row without a domain takes
  `-FLT_MAX` and `FLT_MAX` (angles), and one whose slider shows less than the domain clamps by itself (the field of
  view). Each object keeps its own open tree nodes; the channels open where the material overrides one. Notes
  are word-wrapped boxes as high as their text (up to eight lines); typing marks the scene edited without rendering it.
  Drawing alone never edits the model (the tests check it; Dear ImGui Test Engine drives its buttons, combos, drags,
  sliders, checkboxes and text fields there)
- `PaintGate` -- one frame of the window at a time: a paint that a frame's own panel causes (a file dialog runs the
  window's messages) is refused, and the window painted again after the frame (`OpenGLWindowsRaytracerUI::repaint`)
- `property_row.h` -- the table's rows (`propertyRow`: the label, then the value's column), combos as wide as their
  longest entry (`comboWidth`), buttons and checkboxes that wrap where the column ends (`sameLineIfFits`)
- `colorRows` (`color_picker.h`) -- a color in the space it was picked in, as rows: the space's combo with the swatch
  after it, then its values; picking another space converts it (`scenemodel::convertColor`). A light's color hides the
  luminance values (its brightness sets them). A lamp is a combo of the lamps by their names (`lampLabel`: "F2 cool
  white fluorescent", the CIE's types) with its chromaticity and, for whites, its correlated colour temperature as a
  readout; a narrow band its peak and width in nm (0 for a line); a measured spectrum a combo of the files of
  `data/spectra` (listed once, by their first comment lines: "TCS09 strong red"; "(in the scene)" for values written
  into the scene file, such as a colour picked in another space and converted: its reflectance spectrum), its curve from
  380 to 780 nm as a bar per value (`SpectrumBars`: a step wide, the ends' bars to the range's ends; 0 at the bottom, 1
  or the highest value at the top, kept while the button is held), which a click sets to the height under the cursor and
  a drag along its way since the frame before, to thousandths (an edited table is the scene's own, written into the
  scene file), and its colour under D65 (xy, Y); a measured emission the same rows over the files of `data/emissions`
  ("D50 daylight, about 5000 K"; a colour picked in another space becomes its light, `scenemodel::emissionSpectrumOf`)
  with its chromaticity and, for whites, its correlated colour temperature, kept per table. Both combos start with
  *Bands and edges*, a parametric spectrum (a filter's cut-on edge, an emitter's band to start with): a row per band
  (peak, width, height) and per edge (wavelength, width, the values below and above), each with *Remove*, and *Add
  band*, *Add edge*; a curve edited by the mouse is the scene's own table, without the shape
- `LogPanel` -- the F4 panel's content: *Clear* and the log's display buffer, a row per line of a message, coloured by
  its level, drawn through `ImGuiListClipper` (only the rows in view), scrolling along while the view is at the end. It
  keeps its rows and takes a new snapshot only when the buffer's `revision()` changed (a copy of up to 10000 lines per
  frame before)

## Configuration (main.cpp)

| Constant                     | Release       | Debug |
|------------------------------|---------------|-------|
| `FAST_PREVIEW_SIZE`          | 512x512       | 64x64 |
| `MAX_TRACE_DEPTH`            | 31            | 0     |
| `TILE_SIZE`                  | 8             | 8     |
| `SUPER_SAMPLING`             | 0             | 0     |
| `FULL_RENDER_SUPER_SAMPLING` | 2 (3x3)       | 0     |
| `GLOSSY_SAMPLES`             | 32            | 32    |
| `AREA_LIGHT_RAYS`            | 32            | 32    |
| `AREA_LIGHT_FIRST_RAYS`      | 9             | 9     |
| `DIFFUSE_SAMPLES`            | 32            | 32    |
| `SUBSURFACE_SAMPLES`         | 32            | 32    |
| `MANY_LIGHT_SAMPLES`         | 32            | 32    |
| `FOG_SAMPLES`                | 8             | 8     |
| `DOF_PRIMARY_RAYS`          | 32            | 32    |
| `CAUSTIC_PHOTONS`            | 131072        | 131072 |
| `GLOSSY_CLAMP`               | 4             | 4     |
| `REGULARIZE_PATHS`           | on            | on    |
| `ADAPTIVE_ROUNDS`            | 3             | 3     |
| `ADAPTIVE_THRESHOLD`         | 2/255         | 2/255 |
| `IRRADIANCE_CACHING`         | on            | on    |
| `TEXTURE_FILTERING`          | on            | on    |
| `DENOISE`                    | on            | on    |
| `FULL_RENDER_DENOISE`        | off           | off   |
| `CULLING_ORIENTATION`        | -1 (backface) | -1    |

A fast preview takes the window's aspect ratio within `FAST_PREVIEW_SIZE` (`previewResolution`: a 1024 x 768 window's
preview is 512 x 384, a window that fits its own size), a full render the window's size; the window stretches the image
over its client area.

## Scenes (`include/tests/`, `src/tests/`)

`SceneCatalog.cpp` lists every scene with its group, command-line id, dropdown label and source: a scene file in `data/`
(`data/scenes/<id>.json`, described by `data/scenes/scene.schema.json`) or a function that builds the scene model in
code. The dropdown (`sceneCombo`, the groups' headings above their scenes) and `--scene=<id>` both use it. A new scene
goes to its group, each group in one piece; the Cornell box stays the first, the default. Scenes are scene files unless
they are generated: write new ones as JSON (the explorer's "Save As" writes any scene as one). What a scene is for and
how it shows it: `.backlog/DONE/scene-catalog-review.md`.

Measurements in the documentation and in comments name the scenes as they were called then: Lighting is Light Colors
now, Shading is Textures, Showcase is Studio, Lamps is Color Rendering; Clear Sky and the Outdoors scene of chalk, gold
and glass under an image of a sky became today's Outdoors; Procedural was a grid of 8000 marble spheres and boxes with
343 point lights.

### Reference

- `cornell-box` (`scenes/cornell-box.json`) -- default; Cornell box lit by a warm white box light set into the ceiling
  (bottom face only), the glowing front wall of Goral et al. 1984 and their interreflection (diffuse rays), with a
  mirror and a rough mirror sphere, a noise-textured box and a glass teapot; ceiling and back wall reflect 0.84, the
  floor 0.54 (the side walls fully saturated red and green). Open towards the camera, which looks through the front wall
  of a white paper enclosure (6 high, top and bottom wings of reflectance 0.8 reaching to the box): a box light glowing
  white from its inner face (it reflects nothing, as every light's glowing box). Both lights 0.8 stops below their own
  tuning (the ceiling light's alone, Goral's emission 1.27 as the radiance), so that together they light the box as
  brightly as the front wall alone. The start camera sees through the wall from inside its thickness, back faces culled
- `studio` (`scenes/studio.json`) -- a studio, one of the check scenes: glass dragon, gold bunny, chrome sphere on
  marble, diamond, lit by a round softbox (a sphere light) and a rectangular fill softbox (a box light emitting from its
  front face)

### Showcases

- `space-station` (`scenes/space-station.json`) -- the inside of a space station above the Earth's night side: an
  octagonal corridor of white panels with dark gaps, bent once at a bellows of black rubber, with nobody in it. The low
  sun comes through the large window beside the camera and lies hard on the ceiling. Three skylights ahead, in the
  ceiling and its slopes, their hoods black and wide so that one sees out aslant, and a second large window in the
  right wall beside the camera look away from the sun: at the stars (3e6 times as bright as beside the day's sky), whose
  galaxy the place and the time lay along all of these windows. Most of the lamps (tube lights in
  troughs, LED-B5) are off, red beacons (a narrow band; a spot with a mirrored hull) turn at the far end in a thin haze,
  a screen (a box light with an image) reports the damage, one panel hangs open with its cables out, and a wrench and
  drops of water float past it. Three rooms branch off the corridor's rear leg, each behind a round hatch: on its left
  the control room (open; two seats, a console, a window of its own and a wall display that shows through the hatch in
  the start view), on its right the laboratory (nearly open; a glove box with samples, glasses with coloured liquids),
  at its end the storage room (half open; crates under straps and a net, one adrift). The end behind the camera is a
  closed airlock. A closed hull lies around all of it, so that the station is airtight; a truss carries its wing. The
  windows' panes have a film against
  reflections (of magnesium fluoride, 105 nm); behind it the station's wing with its solar arrays, the planet (a sphere
  of radius 1000 with NASA's Blue Marble as its diffusion and Black Marble as its emittance, turned so that Sicily lies
  in the window's lower part, at night), its air (an ellipsoid of blue fog) and generated stars (the background, a
  sky without air: no light, so no hit sends shadow rays to it). The corridor's inside is one mesh with a material per
  part (`station_interior.obj`, 184000 facets): the boxes of several meshes overlapped, and rays had to enter each of
  them. Each room is a mesh too (49000 to 59000 facets) and the hull another; joined into one with the corridor, rays
  took 2 to 8 % longer.
  What is dark is black: a surface without a diffuse colour takes no irradiance records, whose small radii in gaps and
  beside frames shrink the panels' (8 % of the time). The haze's boxes end at the walls: the sun would light a haze
  outside the window. 9.6 s as a preview (252 s CPU; 6.7 s and 175 s before the rooms and the hull, on the same busy
  machine: a fifth of the time is the rooms' 7 lights, a tenth the hull). Written by `tools/make_station_models.py`,
  `make_station_textures.py` and `make_station_scene.py`; what the models share (panels, hatches, materials) is
  `station_kit.py`, the rooms are `station_control_room.py`, `station_lab.py` and `station_storage.py`: each builds its
  mesh and images in its own frame and tells its lights and glasses
- `interior` (`scenes/interior.json`) -- a dark living room in the woods: a glass front (panes of glass along the left
  wall and the back wall's left part) to a forest that a seed generates (a landscape of 70 x 70 whose clearing keeps the
  room's place level, with 3157 plants on it: pines, firs, young firs, shrubs and ferns, of 14 trees in all, 0.36 GB)
  in a thin haze (two fog boxes outside the glass) under a hazy physical sky, weathered boards hanging over an open fire
  (emissive lathe flames over a tube light), a long black bench with a television, a wall of boards and dark tiles under
  a grazing strip, a table of polished black marble, two leather sofas, two armchairs, an ottoman, pillows, a side
  table, two vases and a potted plant (OBJ models of Poly Haven, CC0, in their files' materials and images) on a rug, a
  floor lamp (a spot with a brass-lined housing on a tripod) and five downlights (photometric, with openings) in a
  ceiling slot. 85 objects, 8 lights, written by `tools/make_interior_scene.py`; its textures (`wood_planks`,
  `wood_floor_dark`, `marble_black`, `rug_grey`: `tools/make_interior_textures.py`) and models
  (`tools/make_interior_models.py`, in Blender) are in `data/`. The test scene for portals: the sky comes in through the
  glass alone, and the background has two, the left wall's glass and the back wall's left part. They lower the noise of
  the sky's light on the floor and the walls by the glass (the floor's 21 % to 16.5 % in the denoised preview) for 13 %
  more CPU time (their shadow rays pass the glass into the forest), and 3 % more for their tables of the sky's
  brightness, which gain nothing here (trees hide the sky). These numbers are of its former forest, 260 firs of one OBJ
  mesh on a plane; with this one it takes 6.1 s for 4.8 s as a preview (160 s CPU for 130 s), 107 s for 89 s as a full
  render, at the same noise: the sky's light and the flames', which only diffuse rays find, and the needles, finer than
  a pixel
- `halloween` (`scenes/halloween.json`) -- a Cornell box on Halloween night: a china bunny on a thin pedestal, bound by
  two taut loops of links around its body with a padlock, chained to the walls and to an iron ball, picked out by narrow
  spots; a neon sign (one mesh light), candles and a lantern (round cones as flames), a jack-o'-lantern lit from inside,
  a glowing brew (a disc light), a moon projected by a gobo, a ghost that lets light through, a spider lifting its top
  hat. Three fogs: a thin haze in the whole box (1/e over 16) in which the spots' beams and the moon's shaft show, a
  mist with wisps over the floor (a falloff height of 0.1) and an ellipsoid of steam over the cauldron. Its 15 lights
  take their time (4.5 s for the preview, 58 s for a full render, 14 and 17 % more CPU time than without the fog); its
  meshes were modeled for it with Blender.

### Geometry

- `forms` (`scenes/forms.json`) -- every form type with the checker texture: on a bench the sphere (analytic and mesh),
  the quartic sphere, the round box and the box, on shelves above it the cylinder, the rounded cylinder, the capsule,
  the round cone and the disc, then the torus, the capped torus, the link, Goursat's surface and a box frame (a mesh),
  then the pyramid, the wedge, the prisms and the octahedron, on the floor an ellipsoid, a tilted cube and the cone
  (analytic and mesh), under the bench CSG forms: a glass lens (two spheres intersected), a death star (a sphere without
  another, its crater in a red material of its own), a box with a hole (without a cylinder) and a sphere cut by a plane,
  in front on the floor a CSG layer (a box without 3 x 3 x 3 overlapping spheres), a bunny with a tunnel (a closed mesh
  without a cylinder) and a vase (a lathe); each object (but the planes) in a pair with a twin on its right whose
  diffuse color is its world-space surface normal (the `normals` channel)
- `meshes` (`meshesScene`, code) -- 33 meshes of `data/meshes` in a grid (not the box frame and Halloween's); loading
  takes about 10 s
- `procedural` (`proceduralScene`, code) -- a city at night that a seed generates, 628 point lights and 10040 objects:
  `CityPlan` cuts the ground by streets into blocks, these into lots and parks, and sets the street lamps and the trees
  (at a least distance); `CityBuilder` raises a house, flats or a tower on each lot by a few rules, highest around four
  centers, and adds cars and signs, all in a haze under a moon. The windows are two images
  (`tools/make_city_textures.py`: what glows and the wall around it) of which each wall shows a part of its own.
  `proceduralScene(seed)` gives other cities (the catalog's is seed 6, for its view), the same one for a seed with every
  compiler: `raytracer::SeededRandom`'s numbers are integer hashes (24 bits scaled exactly), each part of the city takes
  a sequence of its own, and two numbers never go into one call's arguments (the compilers evaluate them in different
  orders). The stress test for many objects and point lights

### Materials

- `materials` (`scenes/materials.json`) -- chart of subsurface scattering (marble, jade, wax, skin, milk), metal
  roughness, every refraction index, plastics and metals, Perlin and Simplex noise by octaves, and the measured metals
  (silver, aluminium, gold, copper, iron); in its corners bumps (smooth, ridged and stretched like bark, one octave on
  gold: hammered) and a ball in layers: snow above a height, grass in patches where it isn't too steep, bare rock
- `textures` (`scenes/textures.json`) -- what an image does to a surface, six pairs of the same object twice: the
  Earth's map decoded from sRGB and taken as linear; a polished gold ball and one that the map makes rough where the
  land is; a checker as it is and scaled, turned and shifted; marble and marble times a blue; a slab without and with a
  normal map (`relief_slab.obj`); a leaf's image on a card and cut out by its opacity (`leaf_card_uncut.obj`,
  `leaf_card.obj`). ESO's Paranal night sky as the environment (all-sky fisheye), a sphere light low on the left
  (relief) and a softbox
- `scattering` (`scenes/scattering.json`) -- light through objects, a lamp behind the row: jade by the reflectance
  profile and by a random walk, a thin wax slab half before the jade ball, whose shadow shows in it, two touching jade
  pieces (one scattering group) and, between them and the lamp, a wax slab three times as thick, milk glass and a paper
  screen with a sphere's shadow from behind (thin translucency)
- `dispersion` (`scenes/dispersion.json`) -- white light taken apart by glass, in a dim room 4.6 wide (walls, a satin
  floor, two weak softboxes at the side walls beside the camera), seen from its front end, so that the side walls and
  the ceiling are in the frame: they catch the coloured light that the cut stones and the prisms' faces scatter. Three
  prisms on tilted plates, each in the beam of a spot at the ceiling above the camera (a point emitter behind a slit
  along the prism's edge): dense flint (SF11) and a large one of SF11 throw wide spectra on white screens behind them,
  crown glass (N-BK7) a narrow one on the floor; by photons. Each is turned so that its spot's beam passes at the least
  deviation. Nothing glows but the lights: no slits to look at through the prisms (the lamps' spectra, a filament's, an
  LED's, mercury's and neon's, were such strips). Dense flint
  leaves little choice: a beam steeper than about 30 degrees is reflected totally inside it, so the spots hang at the
  front wall, and the prisms lean by 18 to 26 degrees. The slits of light are 0.13 wide at the prisms: a narrower one
  gets no photons, as the photons' first guess samples the light at points of the prism's box. In front a diamond, a
  ball and a crystal column of flint under spots of their own
- `thin-films` (`scenes/thin-films.json`, written by `tools/make_thin_films_scene.py`) -- interference, on open ground
  (a landscape) under a physical sky, against the light: the sun is low behind the ridge at the back, so the bubbles
  stand before its shaded slope and the ponds mirror the bright sky above it (before a sunlit slope the bubbles, which
  reflect a tenth of the sky, hardly show; ponds that mirror a hill are black). 170 soap bubbles (spheres of the ior 1
  under a film, radii 0.03 to 0.45) along a way from the front left away from the camera, round to the right and back
  towards it, rising: their films even, drained to the bottom (`soap_film.png`), stirred (a solid noise) or both (their
  product), 250 to 1800 nm of soap water or a mixture of a higher index. Five ponds, hollows of the landscape
  (clearings by outlines) with a slab of dark water in each that reaches under the ground around it, with oil of
  another index, thickness and pattern on each (solid noise in the film channel; one with streaks, one on rippled
  water). No light but the sky's

### Light Color

- `light-colors` (`scenes/light-colors.json`) -- how light mixes and what a colour temperature is: a red, a green and a
  blue spot on one wall, their pools overlapping to yellow, magenta, cyan and white, and a white figure before them
  whose three shadows are cyan, magenta and yellow where the other two lights still fall; below it five niches with a
  white ball under 1900 K, illuminant A, 4000 K, D65 and 10000 K. One of the check scenes
- `color-rendering` (`scenes/color-rendering.json`) -- a cabinet of twelve niches over the same eight colour patches
  (seven of the CIE's test colour samples, measured reflectances of `data/spectra`: TCS09, 13, 10, 11, 05, 12 and 08,
  and a flat white of 0.9), each lit by one lamp (a tube light under its top, glowing in the lamp's spectrum): whites of
  about 4000 K whose spectra differ (a blackbody, F2, F11, LED-B3: the patches change between them, metamerism), gas
  discharges (low and high pressure sodium, mercury, neon), a green LED, a green laser, red, green and blue LEDs mixed
  to white (LED-RGB1) and tungsten through a blue gel. In each niche a figure in
  the red and a ball in the blue (TCS09, TCS12) shade each other and the floor

### Light Sources

- `light-shapes` (`scenes/light-shapes.json`) -- six lights of the same power and colour, each of another shape, over
  the same grille of thin rods in a bay of its own: a point, a small and a large sphere, a disc and a panel (both
  glowing from both sides) and a tube. The shape is read from the grille's shadow: sharp under the point, gone under the
  large sphere, and under the tube sharp for the rods along it only
- `light-textures` (`scenes/light-textures.json`) -- lights with images, each in a bay of its own in a dark room: a
  screen with a test card (the image distributes the light) beside a white wall and over a polished floor, a striped
  tube with a honeycomb of 45 degrees in a corner, a globe with the Earth at night (a filter) beside a white ball, a
  light box with a slide of leaves (a filter) and a panel of a few stars (`star_field`: its shadow rays go to the
  stars), each before the same card
- `form-lights` (`scenes/form-lights.json`) -- a cabinet of 24 niches with a form light in each, every form but the
  plane, the box frame for the meshes, in the bottom row a lathe (a vase) and CSG forms (the death star, a box with a
  hole, a CSG layer: a plate with 2 x 2 holes). Each niche has an arrangement of its own that the form asks for: a
  chess figure through the ring, a chain with the link in it, a rod through the box's hole, a spiky ball in the frame, a
  teapot under the lampshade, silhouettes before the sphere, the screen and the prism, chrome balls before the box and
  the plate. The flat-sided and CSG lights fall off towards their edges, so that their faces and holes show
- `mesh-lights` (`scenes/mesh-lights.json`) -- fine meshes as lights, each on a stage of its own with what only a light
  of its shape lights that way: a heptoroid (35840 facets) with rods through its seven holes, which throw no shadow, a
  skull (15372) before brushed metal, a ghost (8256) whose hem lights the steps below it, a dragon (100400) in a cage;
  above them a neon pulse line, a tube along a path (one light of seven strokes). The meshes' glow falls off towards
  their edges, so that they show their relief
- `neon` (`scenes/neon.json`) -- a neon sign of form lights (capsules, a capped torus, a link) over a wet floor, with
  chrome, brushed metal, lacquer and gold in front of it and a ring lamp that shows in their highlights

### Spots

- `spots` (`scenes/spots.json`) -- spotlights as pools on a wall: a point emitter (a hard edge), a disc emitter (a soft
  edge), rolled rectangles and a honeycomb; a wash on the floor (a disc emitter wider than its square shutter) with a
  chrome ball in it that mirrors its glowing opening, and a warm key spot on a sphere with its shadow. The soft edge,
  the rectangles and the wash show their housings (a capped cone, a truncated pyramid, a loft mesh).
- `spot-optics` (`scenes/spot-optics.json`) -- what stands between a spot's lamp and the wall, in nine niches in a thin
  haze: a lens in focus, out of focus, and with a point emitter in its focus (a parallel beam); a rectangular gate
  rolled by 15 degrees, barn doors, a shutter tilted by 30 degrees; a window gobo in the gate, a breakup in a point
  emitter's shutter through a green gel, dots slightly out of focus through a red one
- `spot-projections` (`scenes/spot-projections.json`) -- a dark gallery of gobos in several sizes and on several
  surfaces: a stained-glass rose, large and sharp, and the moon, small, on the wall; the rose in a mirrored tube with a
  lens as a kaleidoscope in a recess; a window across a chair; leaves out of focus over a side table; a colour slide on a
  ball; on the floor two equal projectors from the sides, the left one sharp in a band only, the right one all over, its
  lens tilted (Scheimpflug). `leaves` and `sunset` are written by `tools/make_gobos.py`
- `spot-reflectors` (`scenes/spot-reflectors.json`) -- the same lamp, as bright, in four hulls, in a haze, a figure in
  each beam: black (the direct cone alone), a mirrored cone (traced bounces: a wide ring around it), a mirrored pyramid
  (mirror images), a gold-lined loft from a disc to a square. The mirrors reflect 60 %, so that each bounce shows as a
  dimmer ring: with 90 % all of the pool is as bright as its middle

### Photometric Lights

- `photometric` (`scenes/photometric.json`) -- a showroom of four bays between partitions under a ceiling, one luminaire
  of the IES profiles of `data/ies` doing its job in each, the colors alternating between warm and cool (2700 K, 6500 K,
  2000 K, a pale blue; gray housings show where they hang: the lights themselves have no body): a downlight's pool on
  the floor (accent, a sphere's shadow in it), a batwing's even light over the floor (general light: 1 / cos^3 up to 40
  degrees), a wall washer in the ceiling lighting the back wall from the top down, and a floodlight of type B on the
  floor throwing its light up the wall (facade), its lamp dimmed by its tilt
- `luminaires` (`scenes/luminaires.json`) -- what a luminaire's size adds to its profile: a ceiling panel of 1.2 m by
  0.3 m, a pendant with direct and indirect light and a bollard, a luminous cylinder (`panel.ies`, `pendant.ies`,
  `bollard.ies`), each twice over the same figure and chrome ball: in the back row as a point (hard shadows, nothing but
  a highlight in the ball), in front with its file's opening (soft shadows, the lamp in the ball)

### Sky & Air

- `outdoors` (`scenes/outdoors.json`) -- a terrace above the sea under a physical sky (Hosek and Wilkie, spectral) and
  its sun, a directional light of the sun's size and spectrum: nothing else lights it. A September afternoon at 43
  degrees north (day 255, 16:36, brightness 3), the view to the north-west, the sun low on the left: the balustrade's
  long shadows over the slabs, a gold and a glass ball, a glazed amphora, plants, and a young tree in a pot on the
  right that a seed grows, with measured leaves and their sheen (`leaf-broadleaf-body`, `-transmittance`). Its background's time, day and
  latitude are the scene's controls: a sundial tells the sky's hour (its gnomon parallel to the planet's axis, its lines
  drawn for 43 degrees; the shadow's edge lies on the hour's line but for the equation of time), at 18:06 the light is
  red. 214 objects, written by `tools/make_outdoors_scene.py`; 1.4 s as a preview (1.0 s without the tree). It took the place of two scenes of
  the same five objects, one under this sky (Clear Sky), one under an image of it (`textures/sunny_sky.hdr`, which tests
  still use)
- `alien-sky` (`scenes/alien-sky.json`) -- everything a sky can show in one view: dusk on the moon of a ringed gas
  giant, with a white sun (7500 K) and an orange one (3700 K) that circles it, both just above the horizon on the left,
  the giant 14 degrees wide with rings of 33, two small moons in other phases, the first stars; standing stones and a
  slab in a lake between hills, a landscape of 240 x 240 that a seed generates (512 x 512 cells, eroded: 0.4 s to
  load), with two clearings for the lake's bed, on which the stones stand: the lake itself and an arm of it towards the
  suns, which go down in the gap. Sand lies on the hills' level parts, bare rock on their slopes, by layers; the stones
  are weathered, with bumps and paler patches, sand on their ledges and at their feet, the sand with ripples. The lake
  is a plane at the height 0 through the hills, of water (a dielectric of water's index, dark after 0.01: its bed lies
  0.06 below, and no light gets there, so the waves' nets of light aren't built: dark after 0.1 they took 50000
  patches of waves, 4.9 GB, in a window of 2194 x 1163 pixels, 18 s a preview for 12; no diffuse colour, so that the
  preview's denoiser follows what it mirrors, `PixelFeatures`: a trace of blue smeared the suns) with the waves of a
  wind of 1 m/s over 100 m: the sky's light in streaks, the stones' reflections broken. It was a black mirror that
  showed the giant once more (12.5 s of CPU time as a preview; 32 s with the water and its waves). Two layers
  of clouds stand in the suns' last light, veils of ice 8 km up and small heaps lit from below, set so that the giant
  and its reflection stay free. The orbits put them there at day 262, 17:41 (45 degrees south, axial tilt 28): an hour
  later the suns are down and the stars are out, two hours later the giant stands on the horizon. The layers'
  brightnesses are a photographer's: the moons 12, the giant 2, the stars 5e5, under an exposure of 4. 1.3 s as a
  preview
- `fog-shapes` (`scenes/fog-shapes.json`) -- fogs in the shape of solids, each with a light and an object of its own: a
  box without a ball (a CSG form) with a solid ball in the hollow, whose shadow falls into the fog; a ghost (a closed
  mesh) with an ember inside; a ring with a thin beam through its hole and a rod through it; a pierced cube (a CSG
  layer) with a lamp at its centre; in the middle smoke in a hollow glass ball, in which the beam from above shows; a
  thin haze everywhere

### Camera

- `lens` (`scenes/lens.json`) -- a gold bunny on a mirroring table among fairy lights at night, 0.6 m before a 35 mm
  camera with an f/4 lens of six blades that is focused on it, in metres: five lamps of 2 mm beside the bunny, in
  focus, with the six rays that the blades' edges bend their light into (and the lanterns' small images in a chrome
  ball), 22 lanterns of 5 cm 2 to 9 m behind it, blurred into discs of the opening's shape, the farther the brighter,
  so that the discs are alike. Written by `tools/make_lens_scene.py`. 2.1 s as a preview, whose
  discs are speckled: a ray finds a lantern by its share of the blur
- `portrait` (`scenes/portrait.json`) -- a very shallow depth of field, as a portrait lens has it: a glazed dragon on
  a table, 0.7 m before a 35 mm camera with about 75 mm at f/2.8 and seven blades, focused on its head; the head and
  the neck fill the frame, the wings and the body leave it and blur. Behind it a bright living room, 2 to 5 m away,
  as a blur of many things (up to 46 pixels wide in a preview): a shelf full of books, vases, bowls and figures with
  a string of 12 small lamps (heptagons), an armchair, a side table, plants, pictures, a floor lamp; daylight from a
  window at the left. 312 objects, 16 lights, in metres, written by `tools/make_portrait_scene.py`. 8.2 s as a
  preview (4.8 s with `--dof-primary-rays=0`)

### Sensors

Scenes that a device sees (`CameraModel::sensor`); the explorer's camera, or `--sensor=<name>`, switches it, back to the
eye too. Written by `tools/make_sensor_scenes.py`, their surfaces the measured `usgs-*` spectra, skin the `nist-skin`,
the pond's water `water-1m`. With `--sensor=thermal` the first two show heat as well: the sun warms the garden's
cushions and dry grass at once and its stones and bricks late, leaves cool themselves, and at night the clear sky cools
the yard below the air while the house loses its warmth. Night Yard and Thermal Kitchen show their devices' look, too

- `night-yard` (`scenes/night-yard.json`) -- a yard by night through an image intensifier of generation 3: a thin
  moon and the night sky, so dim (white is 0.05 lux) that the dark parts flicker with single photons, a street lamp far
  away in the tube's halo, and above the door an illuminator of 850 nm, a spot that only the sensors see (to the eye the
  yard is nearly black). Grass, a cedar fence and leaves are bright, a rubber bin is black, and in the fence's shadow
  someone crouches in black fleece, whose dye lets the near infrared through. 682 objects
- `infrared-garden` (`scenes/infrared-garden.json`) -- a garden in the sun in colour infrared: what lives is red (leaves
  reflect the near infrared), a fern of plastic isn't, dry grass is pale, the pond dark, green paint blue. 490 objects
- `thermal-kitchen` (`scenes/thermal-kitchen.json`) -- a kitchen through a thermal camera, 16 to 40 degrees: the pipes
  under the floor and a hand's print on the wall (patterns, `floor_heating.png`, `handprint.png`), a rabbit that a glass
  pane hides and another that a black film of polyethylene doesn't (to the eye the other way round), two of Leslie's
  cubes at 60 degrees whose metal sides look cold, a panel of polished steel that shows the cook's back, hot tea, ice
  water. Two thirds of the time that it takes to the eye

### All scenes

Opening a scene (the dropdown, `--scene`, the explorer's Open and Reload) moves the view to its camera
(`scenemodel::CameraModel`; the field of view comes with it), R and the Config panel's Reset Camera move it back; scenes
without a camera in their file have the start camera they were composed for (from `[0, 0, 3.2]` at the origin, 45
degrees). Their lights' brightness is the scene model's (`scenemodel::LightModel`): a point light of brightness 1 lights
a white surface facing it at the distance 1 to white; sphere and box lights emit as much light as a point light of their
brightness, so resizing them keeps the light. Point and sphere lights fall off as the inverse square of the distance;
the Forms and Meshes scenes' key and fill are directional lights (no falloff). No scene has an ambient light: what
lights a scene are its lights, its background and what glows in it, and one bounce of interreflection by diffuse rays.
The ambient light stays a setting of scene files and the explorer (0 by default), the stand-in for the light that no
diffuse rays gather: all interreflection in Whitted renders, the further bounces otherwise; it may follow the
background. Until 2026-12-26 each scene
had one, tuned so that a Whitted render was as bright as the default one: without it the Cornell box is 14 % darker,
Halloween 11 %, the dark spot and showroom scenes up to 20 %, the others 0 to 9 % (their mean display-linear luminance).

## Command line

The arguments are split as every program's (a quoted path with blanks is one) and in UTF-8, the process's code page by
its manifest (`src/raytracerui.manifest`), so files have any names. A number that doesn't read (`OptionReader`: a count
from 0 to 2^32 - 1, 0 or 1, a finite number), another scene, sensor or key than there is: the log says what the option
takes, and `--exit-after-render` doesn't render. Exit codes: 0, 1 where a file of the first image isn't saved, 2 for an
option's value, 3 after an abort.

- `--scene=<id>` -- start with that scene instead of the Cornell box; `--scene=<path>.json` opens a scene file (the
  app exits with code 2 when the start scene doesn't read, the log says why)
- `--sensor=<name>` -- see the start scene with another sensor than its own (`scenemodel::SensorNames`: `observer`,
  `silicon`, `infrared`, `color-infrared`, `color-infrared-film`, `intensifier-2`, `intensifier-3`, `ultraviolet`,
  `thermal`)
- `--exit-after-render` -- render without showing the window (it stays hidden) and exit once the first image is
  saved as `ray-traced.png`, e.g. `raytracerui.exe --scene=halloween --exit-after-render` from `data/` to render a
  scene without interaction. Failed asserts then print to stderr instead of opening a dialog
- `--camera-moves=<n>` -- with `--exit-after-render`: n more previews before the exit, each after a step of the
  camera to the side (the A key), the last one saved. They keep the irradiance records of the render before them, as
  the window's changes of the view do (W, A, S, D, Space, C and the rotating drag, R, G and H, a resize, the Config
  panel's field of view, exposure, tile size and Reset Camera, the explorer's camera:
  `RaytracerUI::triggerCameraPreview`, `RaytraceParameters::keepIrradianceRecords`; every other request, an edit of
  the scene or of a setting of the rendering, a full render too, starts the records anew).
  `--keep-records=0` makes each start anew: the two logs' `Duration` lines after the first tell what the kept records
  save, the two images what they change. `--camera-key=<w|s|a|d|space|c>` steps by another key (forward with w)
- `--save-hdr=<file>` -- save the first image also scene-referred, besides `ray-traced.png`: as a `.pfm`, `.hdr`
  (Radiance RGBE) or `.exr` file (32-bit floats) by the extension (`saveImageFile`), so that test renders compare in
  float. The shown map before the exposure and the view transform: for the image the render's sRGB-linear one
- `--save-spectral=<file>.exr` -- save the first image's spectra besides `ray-traced.png`
  (`SpectralImage::saveAsEXR`): 8 bins of 50 nm in the spectral OpenEXR layout of Fichet, Pacanowski and Wilkie 2021
  (channels `S0.405nm` to `S0.755nm`, beside the render's sRGB-linear R, G and B), 32-bit floats
  (`RaytracerUI::setFirstImageSpectralFile`; the UI's renders all keep their spectra, see Image pipeline)
- `--full-render` -- the first image is a full render (like Enter) instead of a fast preview
- `--exposure=<stops>` -- scale the displayed image by 2^stops (also a slider in the Config panel)
- `--max-trace-depth=<n>` -- replace `MAX_TRACE_DEPTH`, e.g. to trace reflections in a debug build
- `--glossy-samples=<n>`, `--area-light-rays=<n>` -- replace `GLOSSY_SAMPLES` and `AREA_LIGHT_RAYS`, the most
  reflection rays per glossy hit and shadow rays per area light, sphere or box (distribution ray tracing; also sliders
  in the Config panel). 0 for both and `--diffuse-samples=0` is Whitted ray tracing: mirror reflections and hard
  shadows
- `--area-light-first-rays=<n>` -- replace `AREA_LIGHT_FIRST_RAYS`: in previews an area light whose first n shadow
  rays at a hit all reach it or all don't takes no more there (penumbrae and highlights keep all, as spots with a
  gobo, a honeycomb or a mirrored hull, lights with an image or a honeycomb and the environment do; 0 for all rays
  everywhere: the previews of before; a Config slider, *all* at its right end). Full renders always take all
- `--diffuse-samples=<n>` -- replace `DIFFUSE_SAMPLES`, the most rays a diffuse hit gathers the light of other surfaces
  with (one bounce of interreflection, in place of the ambient light; 0 for none; a Config slider)
- `--subsurface-samples=<n>` -- replace `SUBSURFACE_SAMPLES`, the most points around a hit on a subsurface material at
  which it gathers the light that enters (in fours; 0 for none: Lambert's diffusion; a Config slider)
- `--dispersion-rays=<n>` -- replace `DISPERSION_RAYS` (8), the most rays a refraction of a dispersive glass splits into
  where its wavelengths spread apart by more than a pixel (up to one per wavelength of a context, 8; 1 for one ray by
  their mean index: no rainbow; a Config slider)
- `--many-light-samples=<n>` -- replace `MANY_LIGHT_SAMPLES`, the most point lights a diffuse ray's hit traces shadow
  rays to: with more, it picks that many by their light (the Procedural scene's 628; 0 for all; a Config slider, *all*
  at its right end)
- `--heat-bounces=<n>` -- replace `HEAT_BOUNCES` (1), the most rays in a row that the hits of a thermal camera's
  diffuse rays send on: heat that gets around by way of several surfaces (0 for one bounce, as light has; more for
  rooms of bare metal, at more rays; a Config slider, *Heat Bounces*, only with the thermal camera)
- `--fog-samples=<n>` -- replace `FOG_SAMPLES`, the most samples of the lights' light that a scene's fog scatters
  towards a ray, a shadow ray each (0 for an estimate without shadows, the fastest: beams without shafts and gobos'
  patterns; a Config slider, *Fog Points*, only in scenes with fog)
- `--dof-primary-rays=<n>` -- replace `DOF_PRIMARY_RAYS`, the most primary rays that a pixel takes where the scene
  camera's lens blurs it, one per two pixels of the blur's diameter, in previews and full renders alike (0 for the
  pinhole's image, sharp all over and the fastest; a Config slider, *DoF Primary Rays*, only with a lens). The
  super-sampling is the anti-aliasing alone: a pixel takes a primary ray per sub-sample at least, and those of its
  blur in whole rounds over its sub-samples (with 3 x 3 sub-samples and 32: 9, 18 or 27)
- `--caustic-photons=<n>` -- replace `CAUSTIC_PHOTONS`, how many photons the lights send at glass and mirrors for the
  light that these throw on diffuse surfaces (a lens's focus, a mirror's patch, a prism's rainbow; 0 for none: glass
  shadows as if it didn't bend the light; a Config slider, *Caustic Photons*, in thousands, up to 4 million: with
  single photons, half of the logarithmic slider's way lay below 2000, too few for any caustic). More of them make
  finer caustics (four times as many, half the blur) and a longer pass before the image. A full render takes 4 times as
  many
- `--irradiance-caching=<0|1>` -- replace `IRRADIANCE_CACHING`: diffuse hits interpolate records of the irradiance
  instead of tracing diffuse rays (faster where diffuse rays dominate and smoother; a Config checkbox)
- `--texture-filtering=<0|1>` -- replace `TEXTURE_FILTERING`: textures and the environment are filtered over what each
  ray stands for (mip levels, `RayCone`) instead of sampled at its point, where minified ones alias (a Config checkbox)
- `--denoise=<0|1>`, `--full-render-denoise=<0|1>` -- replace `DENOISE` and `FULL_RENDER_DENOISE`: denoise fast
  previews and full renders, guided by the normals, depth and albedo of the pixels' surfaces (full renders would
  lose glossy detail; Config checkboxes). Whitted ray tracing isn't denoised
- `--glossy-clamp=<x>` -- replace `GLOSSY_CLAMP`, the most radiance one glossy reflection ray or diffuse ray adds
  (against fireflies; 0 for no limit; a Config slider). Biased: 4 halves the noise and darkens caustics and glossy
  reflections of lights (measured 2026-11-25: up to 6 percentage points more than unclamped, the Showcase's glass
  dragon; `.backlog/DONE/rendering-physical-material-model.md`, section 11); without it, they speckle
- `--pass-load` -- log how busy the threads were in each pass of a render (`PassLoad`'s `Pass ...` lines: the
  threads' busy times, imbalance, tail, cores busy by CPU time), for the CPU load check of a change; also a Config
  checkbox (Log Pass Load). With it, each frame also logs its fixed parts in milliseconds: `Frame buffers` (the
  output buffers taken), `Frame maps` (the maps scaled, where the render does), `Frame output` (the view transform
  on the worker) and the window's `Frame period: ... ms, shown in ... ms` (from one finished frame on the texture
  to the next, and the UI thread's part of it): what a held camera key's frame rate is made of
- `--regularize-paths=<0|1>` -- replace `REGULARIZE_PATHS`: after a glossy reflection or a diffuse ray, mirrors don't
  show area lights' emissive objects either, also behind glass (less glitter and fewer caustic speckles, but that light
  goes missing; a Config checkbox)
- `--super-sampling=<n>` -- replace `SUPER_SAMPLING_FACTOR`, (n+1)x(n+1) samples per pixel (a full render takes at
  least `FULL_RENDER_SUPER_SAMPLING`), e.g. `--full-render --super-sampling=7 --irradiance-caching=0` for a reference
  image
- `--tile-size=<n>` -- replace `TILE_SIZE`, the pixels per side of the image tiles the threads take one at a time (also
  a slider in the Config panel; 8 measured best, `.backlog/DONE/rendering-image-tiles.md`). The image doesn't
  depend on it, the shadow cache's counters do (each tile starts with a fresh one)
- `--seed=<n>` -- another sample pattern of the distribution ray tracing (0 is the default): renders with two seeds
  measure the noise
- `--visibility-cutoff=<x>` -- replace `VISIBILITY_CUTOFF` (1/512), the least share of the pixel for which rays and
  lights are still traced; smaller values measure what the cutoff loses
- `--adaptive-rounds=<n>`, `--adaptive-threshold=<x>` -- replace `ADAPTIVE_ROUNDS` and `ADAPTIVE_THRESHOLD`: a pixel
  of at least 2 x 2 subsamples (a full render) takes up to n further rounds of subsamples where the standard error
  of its neighbors' means exceeds x in display values (1/255 is about one 8-bit step), as many as bring it below x;
  0 rounds is off (also sliders in the Config panel, the threshold in 8-bit steps, the smallest at the right). Whitted
  ray tracing doesn't sample adaptively

The Config panel's sliders of what a render costs have the fastest render at their left end and the best at their right
one, without exception: 0 at the left never means "all" and never takes longer than 1. Where 0 stands for all in the
parameters, `sliderUpToAll` shows it as *all* at the right end; where less is slower, the range is reversed. A setting
of 0 that turns out slower than 1 is a defect of what 0 does, not something to explain.

## Controls

- **WASD/Space/C**: camera movement; **right-drag**: rotation
- **Q**: cycle culling; **E**: cycle the display mode (image/timing/depth/spectral, without rendering again); **R**:
  reset the camera to the scene's
- **G/H**: halve / double the tile size (1 to 128 pixels); **J/K**: super-sampling; **T**: toggle fast preview
- **1/2/3**: interaction mode (Camera/Object/Light; Object mode's right-drag moves the explorer's selected object or
  fog, else the last object, along z, its left-drag scales it (a fog that is everywhere has no place and no size: a
  drag does nothing); Light mode's right-drag moves the selected light, else the last one,
  along z with its glowing object, a directional light's anchor, or the selected portal; all three edit the scene
  model and commit it, `SceneSession`); **Enter**: full-quality render (at least `FULL_RENDER_SUPER_SAMPLING`)
- **Hover / left click**: Object mode outlines every object's and every fog's box, Light mode every light's and every
  portal's
  rectangle; the one under the cursor
  is highlighted, a click (the cursor moved at most 3 pixels, `CLICK_TOLERANCE`; further, Object mode's left-drag
  scales) selects it, or nothing, as the explorer's selection (its node opens). Camera mode neither outlines, hovers nor
  selects. Panels in front take precedence: nothing behind them is hovered or picked. The Metrics panel's Selection
  shows the selected one's form, faces, bounds and a mesh's KD-tree, or a light's type and position (a spot's target,
  a directional light's anchor) and its glowing object's faces and bounds, or a portal's size, middle and the
  direction it faces
- **F1-F5**: toggle ImGui panels (Controls, Metrics, Config, Log, Scene explorer)

## Image pipeline

HDR output (sRGB-linear from the spectral pipeline, denoised by the raytracer where `DENOISE` asks) → exposure → AgX
tone map (its output is already encoded for the display; colors brighter than white keep a tint up to 8 times its
luminance, `color::agx`, by rows, whose pixels below white go two per vector: 0.3 ms for a preview's 1.05; computed
by the worker thread before it hands the render over, `RaytracerUI::prepareOutput`,
on the render's own threads and into a display image of the renders before that nobody shows any more: on the UI
thread its loop ran on a second team of threads that stood in the next render's way, and a Whitted preview's frames
took 23 ms for 15, `.backlog/DONE/rendering-frame-output-costs.md`; the UI thread computes it itself only where the
display mode or the exposure changed since, `showRenderedOutput`) → OpenGL texture (`GL_FLOAT`: `floatPixels` hands
over the image's own pixels, or with
`VECTORIZATION_HIGH_PRECISION`, whose pixels are doubles, a copy narrowed to floats).
Display modes (`DisplayMode`, E or the Config panel's combo): the tone-mapped image, the timing heatmap, the depth
map (the renders' maps are as measured, `RaytraceParameters::rawMaps`: a map mode shows and saves a copy scaled to
[0, 1] per channel, `shownOutputOf`, so the frames that show the image don't pay for it) and the spectral image (its
bins' colours, `SpectralImage::colours`: each bin constant over its 50 nm, as a spectral
OpenEXR reader shows the file; exposed and tone-mapped as the image). The image of a sensor (`setSensorDisplay`,
`DisplaySettings`: the camera's, applied by `applySceneSensor` as a scene opens and as the camera is edited) shows
another way: one of a single channel in its palette after AgX's curve (`color::showSignal`), with automatic gain scaled
first so that its brightest hundredth is white; a thermal camera's as temperatures (`color::showTemperatures`), its
palette over the camera's range or the image's own (`color::automaticSpan`), without exposure (its slider is hidden).
The device around a sensor of one channel (`setDeviceLook`, the camera's compiled by `applySceneDevice`, again with each
edit of the scene, as its light tells a tube's photons) comes before gain, range and palette (`deviceImage`, in the
displayed image's own pixels), with the noise of the render's run, so that a repaint keeps it and each frame has its
own. It is in what shows and in the PNG alone: the scene-linear output (`--save-hdr`, Save As), the temperature at the
cursor and the tiles of a running render are the sensor's.
Unticking the explorer's *Automatic* keeps the range shown. The Metrics panel's *Temperatures* shows that palette with
its ends' degrees, and beside the cursor stands the apparent temperature of what it points at (`temperatureAt`: a
blackbody's that looks alike, so polished metal reads as what it mirrors). While tiles show, gain and range go by the
finished ones (`finishedPixels`). A change of palette, gain or range repaints without rendering, one of the sensor
renders. `--save-hdr` saves the sensor's signal as linear RGB, before gain and palette, a thermal camera's per a
blackbody of 300 K. Every render keeps all four outputs (`RaytracerUI::renderedImage`, `renderedTimingMap`,
`renderedDepthMap`, `renderedSpectra`; the UI's parameters ask for the spectra, `RaytraceParameters::spectralOutput`:
the denoising pass takes 8 to 13 % longer, about 5 ms of a 512 x 512 preview, the trace no longer within 0.3 %): a
change of the mode shows the last render's other output without rendering again (`setDisplayMode`, `showRenderedOutput`,
`outputChanged`: the window repaints, the OpenGL window uploads the texture). A running render shows its tiles in the
image view only.

The Config panel's Save As saves what the display mode shows (`RaytracerUI::saveShownOutput`) at the render's own
resolution, whatever the window's size: a fast preview's (the window's aspect ratio within `FAST_PREVIEW_SIZE`), a full
render's. The 8-bit bitmap of the shown output is built when it is asked for (`RaytracerUI::shownBitmap`: these files,
the first image, the GDI window's paint), not per render. The image or a map by the extension (`saveImageFile`,
`imageFileFormat`), PNG and BMP as shown (8 bits, the
image exposed and tone-mapped), PFM, Radiance HDR and OpenEXR (half or 32-bit floats, by the filter picked) before the
exposure and the view transform (`RaytracerUI::outputSceneLinear`: the image scene-referred, sRGB-linear; a viewer
applies its own exposure and view transform); the spectral image as a spectral OpenEXR file only (its one filter; 32-bit
floats, the bins beside the render's sRGB-linear R, G and B, `SpectralImage::saveAsEXR`), other extensions refused.

## Process

`main.cpp` opts the process out of Windows' power throttling (`keepFullExecutionSpeed`): without a foreground window
(`--exit-after-render`, or the app behind another window) Windows otherwise confines the render's threads to the
efficiency cores after about two seconds, and the performance cores idle (full renders took 1.2 to 1.8 times as long).

## Progressive display

A render shows its tiles while it runs when the last renders of its kind were slow: `RenderDurations` averages the
render times of the fast previews and of the full renders (each render weighs half as much as the one after it), and
a kind whose average exceeds 0.5 s (`SlowRenderSeconds`) is progressive; without a render of the kind so far a full
render is, a preview isn't. Quick previews keep appearing whole, so that they don't flicker while the camera moves.
`RaytracerUI::triggerRaytracing` decides it per request (it makes the render `cancellable`, which its
`RenderProgress` tells the window; only the image view shows tiles, not the maps). `WindowsRaytracerUI` runs a timer
from a request until that run is done (`PROGRESS_TIMER_ID`, 30 times a second, none for a hidden window);
`OpenGLWindowsRaytracerUI::onRenderProgress`
reads `Raytracer::getProgress()` and `showRenderedTiles` uploads the tiles rendered or refined since the last tick
(tone-mapped as the finished image will be) over the image shown before, stretched and dimmed to 80 %
(`UNFINISHED_DIM`). The tiles come in a spiral from the center; a preview's tiles are not denoised yet, but without the
checker that their pixels' wavelengths make of saturated light (the raytracer's `evenPixelContexts`). The finished
image replaces the texture as before. The Metrics panel shows the running render's pass and its share done.

The same slow kinds of renders are cancellable (`RaytraceParameters::cancellable`): a newer request stops them at
their next tile. Their finished tiles stay: `mergedImage` holds what the window shows so far, undimmed (the last
finished image with the tiles of running and canceled renders over it), and the next render that shows its tiles
starts over it, dimmed, until a finished image replaces it. A fast preview that follows a canceled render renders
the middle of its image (a quarter of its tiles, `RaytraceParameters::centerFirst`) before a newer request can stop
it, and the window shows those tiles: while a camera key is held and the previews are slow, the middle of the view
follows, the rest when the movement stops. Full renders stop at once. Quick previews always finish, so the whole
view follows a held camera key, but for one that has taken longer than `SlowRenderSeconds`
(`RaytraceParameters::cancellableAfter`): the first after a setting that makes them slow, millions of caustic photons
for example, stops for a newer request too. The photons themselves stop for any request but a camera move's, which needs
the same ones. Closing the window stops any render at its next tile (`Raytracer::stop` in the UI's destructor): the app
exits at once, also during a full render.

## Thread safety

Render results are marshaled from worker to UI thread via `pendingMutex` + `WM_RENDER_COMPLETE` message, with the
output as the window shows it (`ShownOutput`; the worker reads the display mode and the exposure, atomics, for it).
While a
render runs, the UI thread reads its `RenderProgress` (atomics) and, in the image the worker still writes to, only the
pixels of tiles counted as rendered. The worker's
`notifyUpdate` also takes the session's `compiledLayout()` (the model it rendered: it compiles the next one only
after), so that the picker uses the frame's pass index map only while the model keeps that layout.
Scene mutations use `Raytracer::enqueueWork()` to serialize with rendering. The UI thread reads and edits only the scene
model (`SceneSession`); the raytracer's scene changes in the worker's `SceneCompiler::apply` and balancer changes,
whose object infos (faces, bounds) and statistics the panels read under mutexes. The UI never touches the raytracer's
`Scene`.
