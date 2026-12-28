# Live procedural generators: trees, landscapes and skies from a seed

## Motivation

Trees, landscapes and skies that a random seed and a few parameters generate, live:

- when the scene is loaded, from the parameters in the scene file, into memory; or
- for each ray, as Perlin and Simplex noise are for each hit today.

Not by a script that generates the data once and stores it in the scene file, as the scenes do it now:
`tools/make_interior_scene.py` writes each of the Interior scene's 260 firs with its place, turn and colour into
`interior.json` (484 KB), `tools/make_outdoors_scene.py` writes `outdoors.json` (219 KB), and the Space Station's stars
are an image (`star_map.png`). Another seed there means running a script; here it is a number in the scene explorer.

## What there is to build on

- **A seed that gives the same result with every compiler:** `CityRandom` (raytracerui, the Procedural scene): integer
  hashes, a sequence of its own per part of the city. The std library's distributions differ between compilers.
- **Noise per hit:** `NoiseGeneratorMap` (Perlin, Simplex, up to 8 octaves), one point at a time and as a grey only: no
  colours by height or slope, no bumps. `WispNoise` is a table built from a seed in half a millisecond, 8 points per
  lookup: a scene with a mist took 118 s of CPU time with it and 200 s with the materials' generators.
- **Meshes in memory:** a mesh with materials per facet, cutouts, normal maps and tangents (`setUpModel`, for OBJ and
  glTF files), shared by all objects that name it. 175 bytes per facet; the fir's 157402 facets load in 0.3 s.
- **Leaves:** thin translucency, and cutouts for leaves as cards.
- **Skies:** `SkyShader` (Hosek and Wilkie, with the sun as a directional light that shows its disc), the sun's place by
  latitude, day, time and axial tilt (`sunPosition`), `EnvironmentLight` with its sampler, and
  `BackgroundQuery::spread`, the angle over which a ray filters the background. The sky has no twilight, no night, no
  moon and no clouds.

## Common to all three

- **Scene file:** the generator's kind, its seed and its parameters, nothing generated. Saving writes these back. The
  UX model holds them (`FormModel`, `BackgroundModel`); the raytracer gets meshes, forms and shaders as before.
- **Seed:** `CityRandom` moves to a library that the scene model can use. Each part (a branch, a cell of the sky) hashes
  its own number, so that a changed parameter doesn't reshuffle everything else. What decides the structure (how many
  branches, which cell has a star) comes from integers.
- **Kept by parameters:** what a build generates is held like a file's mesh (`Resources`), by its parameters in place of
  a file name, shared by equal objects, released by the same rule. An edit generates only what it changes, in the
  render's work queue (`enqueueWork`), where the last of several quick edits wins.
- **Explorer:** the seed with a button for another one; every valid value allowed; controls without effect hidden;
  the result's size (facets, memory, time to generate) as a readout.
- **Time to generate:** goal, below 100 ms for a tree or a sky, so that dragging a slider stays fluid. A landscape with
  erosion may take longer: a coarser one while dragging, the full one after it.

## Trees

A new form, `tree`, generated into a mesh with two materials, bark and leaves.

- **Method:** Weber and Penn (1995): lengths, angles, curvatures and their variations per level of branching. The
  parameters are what a user wants to tune, and the work grows with the result only. Space colonization (Runions et al.
  2007: branches grow towards points in a crown's volume) is the second choice, for crowns that fill a given shape.
- **Parameters:** seed, height, trunk radius, crown shape, levels, branches per level, branching angle, bend, gravity or
  light pull, leaf size, shape and density, season (leaf colour, bare). Presets for a broadleaf, a conifer, a birch, a
  bush.
- **Branches:** tubes of a few sides, fewer the thinner; smooth normals; texture coordinates along and around them.
- **Leaves:** a few facets per leaf from its shape's parameters. No image is needed, and rays skip the cutout's lookup.
  Compare with cards with a generated opacity mask, which take fewer facets for needles.
- **Bark:** noise per hit, with bumps (below).
- **A forest:** a few seeds, each mesh shared by many trees with their own turn and scale, as the 260 firs share one.
  Where they stand is the landscape's (*Generated and prepared parts together*).

## Landscapes

- **Heights at load:** a grid of heights from a seed: noise octaves, ridges, warped coordinates, then erosion. Erosion
  depends on what lies around each point, so it can't be computed per ray. Cordonnier et al. (2016) erode by the stream
  power equation, at interactive rates by their account.
- **Detail per hit:** what is finer than the grid comes from noise at the hit, as a bump of the normal and as colour.
- **Parameters by cause:** seed, extent, relief height, roughness, how long and how strongly it eroded, water level,
  snow line, vegetation limit.
- **First as a mesh**, which needs no new form: 512 x 512 heights are 0.5 M facets and 92 MB, 1024 x 1024 are 2.1 M and
  367 MB. With sides and a bottom it is a closed mesh, so a CSG form can take it.
- **Then as a form of its own**, where the mesh's memory or time limits it: the heights (4 MB for 1024 x 1024) with a
  maximum mipmap over them that a ray descends through (Tevs et al. 2008). As a solid, it could be cut by CSG and bound
  a fog.
- **Materials by place:** a new kind of channel that picks between colours by height, slope and noise (rock, scree,
  grass, snow). Useful for other objects too.
- **Bumps from noise:** a normal map evaluated per hit, for any form. Bark, rock and snow need it.
- **Water:** a transmissive plane at the water level; its waves are such a bump.

## Generated and prepared parts together

A generated landscape has to leave room for a house that was modelled by hand, also after its seed changes, without
anyone checking for overlaps.

What CSG forms do today: the operands are part of the CSG form, solids placed in its space; a form can't name another
object of the scene. Taking the landscape and subtracting the house with its interior would mean:

- the house twice, since what is subtracted doesn't show, only the cut it leaves;
- rooms full of earth, since the walls are subtracted and not the air between them;
- closed solids only, without their files' materials, which a mesh loses as an operand.

So the house stays what it is, objects of the scene beside the landscape, and the landscape gets **clearings**: simple
volumes that say where it must not be. This stays flat: no nesting, however much stands in the house.

- **Where:** a box, a disc or an outline placed in the scene, or named objects, whose common box (with a margin) is the
  clearing. The landscape refers to them by name and doesn't contain them. Move the house, and its clearing moves along.
- **Level** (the default): the ground is brought to a height within the clearing and blends into the slope around it
  over a given width, as a building site is levelled. It is part of generating the heights, so rays pay nothing for it,
  and the ground meets the walls without a gap or a cliff.
- **Cut:** the exact volume is taken out, for cellars, tunnels and houses built into a slope. Any solid form will do.
  The scene compiler builds a `CSGLayer` with the landscape as its one positive and the cuts as its cutouts, side by
  side. Rays pay for this: a closed mesh as an operand costs about 1.8 times its nearest hit (`Mesh::SpanCostsRatio`).
- **Plants on the landscape:** kinds of trees with a density, a least distance and limits by height and slope, placed
  from the seed, each on the ground and outside the clearings (its crown too, by its radius). Stored places won't do:
  another seed moves the ground from under them.
- **Prepared objects on the landscape:** an anchor `ground` in an object's placement: x and z from the scene file, the
  height from the landscape. For a bench, a fence or a tree set by hand.
- **In the explorer** the landscape is one object with its plants; a click on a tree selects the landscape.

## Skies

What a ray sees that leaves the scene, evaluated by its direction, in layers from the back: stars, planets, suns and
moons, air, clouds. Each layer is optional: without air it is space.

- **Stars:** a grid of cells of equal solid angle; each cell's hash gives its stars: place, brightness, temperature
  (blackbody). More and fainter ones along a band for a galaxy. A star is smaller than a pixel: it is spread over the
  ray's filter angle, so that it neither flickers nor depends on the resolution. The denoiser leaves pixels without a
  surface alone, so stars stay sharp.
- **Moons and planets:** discs with a surface from noise (maria, craters, bands), a phase and a dark side from the sun's
  direction, optionally rings. Several of each.
- **Suns:** several, each a directional light as the sky's sun is now, with a temperature and an angular size.
- **Placed by cause,** as the sun is: distance, radius, orbital period and inclination give a moon's place, angular size
  and phase, which are readouts. The stars turn about the celestial pole with the time and the latitude.
- **Clouds:** thin layers at a height (cirrus) by noise in the direction, and thick ones (cumulus) by marching through a
  density of Perlin and Worley noise (Schneider and Vos 2015, Hillaire 2016). Parameters: seed, cover, kind, base
  height, thickness, density, wind. Two consequences of how the renderer works:
    - The background isn't denoised, so the marching must be free of noise by itself.
    - Marching per ray is too expensive for the many diffuse and shadow rays. These take a coarse map of the sky, built
      at load; the camera's and mirrors' rays march. Shadow rays and diffuse rays must see the same map, since they are
      weighed against each other.
- **Light on the scene:** suns and bright moons as directional lights, dimmed by the clouds before them; the rest
  through the `EnvironmentSampler`. A sky too dark to matter takes no shadow rays: the Space Station has its stars on a
  glowing wall because an environment takes shadow rays at every hit.
- **Moon discs:** `LightInfo::showsDisc` shows an evenly bright disc; a moon needs its pattern and phase there.
- **Night:** a full moon gives about 2.1e-3 W/m^2, the sun 1.3e3 (Jensen et al. 2000): 19 stops. Hosek and Wilkie's
  model ends at the horizon, and below it the sky is only dimmed.

## Scenes

- **Space Station:** the generated stars as its background, without air, in place of the image on the glowing wall. The
  planet stays the sphere with NASA's maps. The stars must take no shadow rays there.
- **Interior:** the landscape and the trees outside the glass in place of the ground plane, the 260 firs with their
  trunks and the undergrowth (592 of its 676 objects). The room is prepared and stays as it is; its box is a level
  clearing at the height of today's ground, 0.6 below the floor.
- **A new scene, Alien Sky** (`alien-sky`, in the group Sky & Air): everything the sky can show in one view. Dusk over a
  small generated landscape with water: two suns of different colours near the horizon, two moons in different phases, a
  planet with rings, the first stars, and clouds lit from below. Moving its time shows day and night. Another planet, as
  no hour on Earth shows all of it at once.
- **Outdoors** stays as it is, the reference for the clear sky.

## Order

1. Common parts and stars; the Space Station's stars.
2. Moons, planets and several suns; the Alien Sky scene, its ground a plane at first.
3. Bumps from noise and the channel by height and slope.
4. Landscapes as a mesh, with level clearings, then with erosion; the Alien Sky scene's ground.
5. Trees, plants on the landscape and the `ground` anchor; the Interior scene.
6. Clouds: thin layers, then thick ones, then their shadows on the landscape; in the Alien Sky scene.
7. Cuts, and the landscape as a form of its own if the measurements ask for it.

Each step is a piece of work of its own.

## Checks

- The same seed gives the same mesh, heights and stars with MSVC and clang-cl (a checksum in the tests); another seed
  gives others; a saved and reloaded scene is the same.
- Trees: no facet without area, no gap where branches meet, bounds that hold the tree. Landscapes: hits of the form
  against those of its mesh. Skies: the sampler's light against an integral over all directions; a star's light the same
  at every resolution.
- Clearings: over many seeds, no ground above a level clearing's height within it, none inside a cut, no plant in
  either; a clearing by name follows its object.
- Scenes without generators stay byte-identical, with the three check renders. The Space Station and the Interior
  change: look at them before and after, and compare their time and noise.
- Performance review as in the root `CLAUDE.md`: noise 8 points at a time, no virtual call per octave, what is constant
  per frame computed there. Measure the noise per hit against a table.

## Decided (2026-12-28)

- **Exposure at night:** physical by default, with a brightness per layer, as lights have one.
- **Generated and prepared parts** must fit together without overlaps, and the scenes above get the generators.

## Sources

Found by search; read them before the design of each part.

- Weber and Penn 1995, "Creation and Rendering of Realistic Trees":
  https://courses.cs.duke.edu/fall02/cps124/resources/p119-weber.pdf
- Runions, Lane and Prusinkiewicz 2007, "Modeling Trees with a Space Colonization Algorithm":
  https://algorithmicbotany.org/papers/colonization.egwnp2007.html
- Galin et al. 2019, "A Review of Digital Terrain Modeling":
  https://www.cs.purdue.edu/homes/bbenes/papers/Galin19CGF.pdf
- Cordonnier et al. 2016, "Large Scale Terrain Generation from Tectonic Uplift and Fluvial Erosion":
  https://www.cs.purdue.edu/homes/bbenes/papers/Cordonier16CGF.pdf
- Tevs, Ihrke and Seidel 2008, "Maximum Mipmaps for Fast, Accurate, and Scalable Dynamic Height Field Rendering":
  https://pure.mpg.de/pubman/item/item_1325622_5/component/file_3590464/i3d08.pdf
- Jensen et al. 2001, "A Physically-Based Night Sky Model":
  https://graphics.cs.yale.edu/sites/default/files/nightsky.pdf, and its report of 2000, "Night Rendering":
  https://users.cs.utah.edu/docs/techreports/2000/pdf/UUCS-00-016.pdf
- Schneider and Vos 2015, "The Real-time Volumetric Cloudscapes of Horizon Zero Dawn":
  https://www.slideshare.net/guerrillagames/the-realtime-volumetric-cloudscapes-of-horizon-zero-dawn
- Hillaire 2016, "Physically Based Sky, Atmosphere and Cloud Rendering in Frostbite":
  https://media.contentapi.ea.com/content/dam/eacom/frostbite/files/s2016_pbs_frostbite_sky_clouds.pdf

## Related backlog items

- `illumination-environment-light.md`: a colour background with a sun of its own, noted there as an idea; the suns here
  would cover it
- `DONE/illumination-environment-light.md`: the physical sky, the sun's place and the sampler
- `DONE/rendering-volumetric-fog.md`: marching through wisps, `WispNoise`
- `DONE/scene-textured-models.md`: meshes with materials, cutouts and normal maps
- `illumination-polarized-spectral.md`: the polarized sky, which would build on the same background
