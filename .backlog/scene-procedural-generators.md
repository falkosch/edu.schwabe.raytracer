# Live procedural generators: trees, landscapes and skies from a seed

## Motivation

Trees, landscapes and skies that a random seed and a few parameters generate, live:

- when the scene is loaded, from the parameters in the scene file, into memory; or
- for each ray, as Perlin and Simplex noise are for each hit today.

Not by a script that generates the data once and stores it in the scene file, as `tools/make_outdoors_scene.py` writes
`outdoors.json` (219 KB). Another seed there means running a script; here it is a number in the scene explorer.

Done: the common parts that skies need, the stars, the Space Station's stars as its background, moons, planets and
several suns with their eclipses, the Alien Sky scene, bumps from noise and channels by height, slope and noise,
landscapes as a mesh with erosion and level clearings, the Alien Sky scene's ground among them, trees, plants on
landscapes, objects that stand on the ground and the Interior scene's forest, clouds with their shadows, and dead and
storm-damaged trees with the pits they leave, moss and crowns that dry out (`DONE/scene-procedural-generators.md`).

## What there is to build on

- **A seed that gives the same result with every compiler:** `SeededRandom` (raytracing, the Procedural scene): integer
  hashes, a sequence of its own per part of the city, and `shading::deriveSeeds`, 8 hashes at a time. The std library's
  distributions differ between compilers.
- **Noise per hit:** `NoiseGeneratorMap` (Perlin, Simplex, up to 8 octaves), one point at a time and as a grey only.
  `SolidNoiseShader`: up to 8 octaves with their gradient at once on any form, faded by the ray's width; `BumpShader`:
  bumps from any channel as a height; `LayeredShader`: channels over each other by height, slope and patches.
  `WispNoise` is a table built from a seed in half a millisecond, 8 points per lookup: a scene with a mist took 118 s
  of CPU time with it and 200 s with the materials' generators.
- **Meshes in memory:** a mesh with materials per facet, cutouts, normal maps and tangents (`setUpModel`, for OBJ and
  glTF files), shared by all objects that name it. 175 bytes per facet; the fir's 157402 facets load in 0.3 s.
- **Landscapes:** `LandscapeModel`, `generateLandscape`, kept by their parameters (`Resources::getLandscape`), with the
  clearings' heights and the time as readouts (`CompiledLandscapeInfo`).
- **Trees and plants:** `TreeModel`, `growTree`, `PlantsModel`, `placePlants`; `Anchor::Ground`.
- **Skies:** `SkyShader` (Hosek and Wilkie, with the sun as a directional light that shows its disc), the sun's place by
  latitude, day, time and axial tilt (`sunPosition`), `EnvironmentLight` with its sampler, and
  `BackgroundQuery::spread`, the angle over which a ray filters the background. Stars behind the air or without air
  (`StarsModel`, `sky::StarField`), several suns, moons and planets by their orbits (`celestialPlaces`,
  `sky::CelestialBody`). Clouds before it (`CloudsModel`, `CloudedSkyShader`). The sky has no twilight.

## Common to all three

- **Scene file:** the generator's kind, its seed and its parameters, nothing generated. Saving writes these back. The
  UX model holds them (`FormModel`, `BackgroundModel`); the raytracer gets meshes, forms and shaders as before.
- **Seed:** Each part (a branch, a cell of the sky) hashes its own number, so that a changed parameter doesn't reshuffle
  everything else. What decides the structure (how many branches, which cell has a star) comes from integers.
- **Kept by parameters:** what a build generates is held like a file's mesh (`Resources`), by its parameters in place of
  a file name, shared by equal objects, released by the same rule. An edit generates only what it changes, in the
  render's work queue (`enqueueWork`), where the last of several quick edits wins.
- **Explorer:** the seed with a button for another one (`seedRow`); every valid value allowed; controls without effect
  hidden; the result's size (facets, memory, time to generate) as a readout.
- **Time to generate:** goal, below 100 ms for a tree or a sky, so that dragging a slider stays fluid. A landscape with
  erosion may take longer: a coarser one while dragging, the full one after it.

## Trees

Done: a form of its own, with presets, on its own or as plants on a landscape. What could follow:

- **Bark along the branches:** its solid noise lies in the object's space, so its grooves run along the trunk and
  across the branches. The mesh has texture coordinates along and around each of them; the noise would have to take
  those.
- **A forest's trees at the same time:** each uses all threads for its KD-tree alone and grows after the one before it.
  The Interior's 50 take 1.6 s of its loading.
- **Mushrooms** on old trunks: a form of their own that grows out of the bark.
- **Storms by place:** every tree of a landscape gets the same wind but for gusts. Real ones fell swathes, more at the
  edges of a wood and behind a gap, where nothing shelters a tree any more.
- **Assumptions, as no measurements were found:** where a trunk breaks (a tenth to half of its height), how fast moss
  covers dead wood (`mossYears`, 40 by default) and how long a pit shows bare earth (6 years).
- **Glowing plants** light no fog, and warm ones have no plume: they take no part in what looks at each object of the
  model.

## Landscapes

Done as a closed mesh: heights from a seed, erosion, detail per hit by the material's bumps and layers. Snow line and
vegetation limit are the material's layers, the water is an object of its own.

- **As a form of its own**, where the mesh's memory or time limits it (512 x 512 cells: 93 MB and 0.38 s, 1024 x 1024:
  364 MB and 1.5 s, of which the heights take 0.1 and 0.4 s): the heights (4 MB for 1024 x 1024) with a
  maximum mipmap over them that a ray descends through (Tevs et al. 2008). As a solid, it could be cut by CSG and bound
  a fog.
- **While dragging:** a coarser one, the full one after it, where 0.4 s and more per edit are too slow. The hills stay
  where they are on a coarser grid, the rivers don't: its valleys run elsewhere.
- **Bumps and heat:** a thermal camera shows stones with fine bumps as noise under a low sun (Alien Sky): each point
  takes the sun by its bumped normal, but a pebble's lit and unlit side don't differ in temperature like that.
- **Dark triangles under a low sun:** a facet that faces away from the sun lies in its own shadow, while the smoothed
  normals around it still show light. It shows on hills seen from a few cells away, on a finer grid in smaller
  triangles, and on any coarse smooth mesh. The shadow rays could start from the smoothed surface instead of the facet.
- **Water:** a transmissive plane at the water level; its waves are bumps (a `BumpShader`). Alien Sky's is a black
  mirror.

## Generated and prepared parts together

A generated landscape has to leave room for a house that was modelled by hand, also after its seed changes, without
anyone checking for overlaps.

What CSG forms do today: the operands are part of the CSG form, solids placed in its space; a form can't name another
object of the scene. Taking the landscape and subtracting the house with its interior would mean:

- the house twice, since what is subtracted doesn't show, only the cut it leaves;
- rooms full of earth, since the walls are subtracted and not the air between them;
- closed solids only, without their files' materials, which a mesh loses as an operand.

So the house stays what it is, objects of the scene beside the landscape, and the landscape gets **clearings**: simple
volumes that say where it must not be. This stays flat: no nesting, however much stands in the house. Those that level
the ground are done: a rectangle, a disc, an outline or named objects, which they follow.

- **Cut:** the exact volume is taken out, for cellars, tunnels and houses built into a slope. Any solid form will do.
  The scene compiler builds a `CSGLayer` with the landscape as its one positive and the cuts as its cutouts, side by
  side. Rays pay for this: a closed mesh as an operand costs about 1.8 times its nearest hit (`Mesh::SpanCostsRatio`).

## Skies

What a ray sees that leaves the scene, evaluated by its direction, in layers from the back: stars, planets, suns
and moons, air, clouds (done). Each layer is optional: without air it is space.

- **Light on the scene:** suns and bright moons are directional lights, dimmed by the clouds before them; the rest goes
  through the `EnvironmentSampler`. A sky without air is no light unless it says so; one with air takes shadow rays at
  every hit also at night, however dark it is.
- **Behind glass** the denoiser smooths what an environment image shows, as every pixel there has the pane's guides;
  clouds, stars, moons and planets have their light in the guides (`Shader::showsPoints`).
- **Clouds for the thermal camera:** they warm the sky's temperature and take their share of the day's sun as a whole;
  the camera sees an even sky, not the clouds, and the ground doesn't know where their shadows were.
- **Clouds from above or inside:** all rays start at the ground, so a camera can't fly into a layer or over it. Hills
  higher than a layer's base don't reach into it.
- **More kinds:** rain (a fog under a cloud's base), a thunderstorm's anvil, fibres that hang down from cirrus.
- **Night:** a full moon gives about 2.1e-3 W/m^2, the sun 1.3e3 (Jensen et al. 2000): 19 stops. Hosek and Wilkie's
  model ends at the horizon, and below it the sky is only dimmed. The starlit ground shows black: the model's ground
  reflects the sky's and the sun's light, not the stars'. The air glows by itself too, brighter than the stars together.
- **Heat without air:** a sky without air counts as a room for the thermal camera. In space a surface radiates to 3 K
  and loses nothing to the air.
- **The planet's own orbit** is the Earth's ellipse in every scene (`sunPosition`), and the first sun's distance stays
  the same over the year: its light doesn't change by the Earth's 7 %. An orbit of its own would be a period, an
  eccentricity and where it comes nearest, as the moons and further suns have them.

## Scenes

- **Alien Sky** (`alien-sky`) is done: suns, moons, a ringed planet, stars, clouds, hills and the lake.
- **Outdoors** stays as it is, the reference for the clear sky.

## Order

Next: cuts, and the landscape as a form of its own if the measurements ask for it.

## Checks

- The same seed gives the same mesh and heights with MSVC and clang-cl (a checksum in the tests); another seed
  gives others; a saved and reloaded scene is the same.
- Landscapes as a form: its hits against those of the mesh. Skies: the sampler's light against an integral over all
  directions.
- Clearings: over many seeds, no ground inside a cut and no plant in it.
- Scenes without generators stay byte-identical, with the three check renders.
- Performance review as in the root `CLAUDE.md`: noise 8 points at a time, no virtual call per octave, what is constant
  per frame computed there.

## Decided (2026-12-28)

- **Exposure at night:** physical by default, with a brightness per layer, as lights have one.
- **Generated and prepared parts** must fit together without overlaps, and the scenes above get the generators.

## Sources

Found by search; read them before the design of each part.

- Galin et al. 2019, "A Review of Digital Terrain Modeling":
  https://www.cs.purdue.edu/homes/bbenes/papers/Galin19CGF.pdf
- Cordonnier et al. 2016, "Large Scale Terrain Generation from Tectonic Uplift and Fluvial Erosion":
  https://www.cs.purdue.edu/homes/bbenes/papers/Cordonier16CGF.pdf
- Tevs, Ihrke and Seidel 2008, "Maximum Mipmaps for Fast, Accurate, and Scalable Dynamic Height Field Rendering":
  https://pure.mpg.de/pubman/item/item_1325622_5/component/file_3590464/i3d08.pdf
- Jensen et al. 2001, "A Physically-Based Night Sky Model":
  https://graphics.cs.yale.edu/sites/default/files/nightsky.pdf, and its report of 2000, "Night Rendering":
  https://users.cs.utah.edu/docs/techreports/2000/pdf/UUCS-00-016.pdf

## Related backlog items

- `DONE/illumination-environment-light.md`: the physical sky, the sun's place and the sampler; a colour background as a
  light with a sun of its own (part 9)
- `DONE/rendering-volumetric-fog.md`: marching through wisps, `WispNoise`
- `DONE/scene-textured-models.md`: meshes with materials, cutouts and normal maps
- `illumination-polarized-spectral.md`: the polarized sky, which would build on the same background
