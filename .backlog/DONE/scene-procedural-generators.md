# Live procedural generators: trees, landscapes and skies from a seed

## Motivation

Trees, landscapes and skies that a random seed and a few parameters generate, live:

- when the scene is loaded, from the parameters in the scene file, into memory; or
- for each ray, as Perlin and Simplex noise are for each hit today.

Not by a script that generates the data once and stores it in the scene file, as `tools/make_outdoors_scene.py` writes
`outdoors.json` (219 KB). Another seed there means running a script; here it is a number in the scene explorer.

The parts follow in the order in which they were done, then what they have in common, the decisions and the limits.

## Common parts and stars; the Space Station's stars (step 1)

- **Seed:** `CityRandom` moves to a library that the scene model can use. Each part (a branch, a cell of the sky) hashes
  its own number, so that a changed parameter doesn't reshuffle everything else. What decides the structure (how many
  branches, which cell has a star) comes from integers.
- **Stars:** a grid of cells of equal solid angle; each cell's hash gives its stars: place, brightness, temperature
  (blackbody). More and fainter ones along a band for a galaxy. A star is smaller than a pixel: it is spread over the
  ray's filter angle, so that it neither flickers nor depends on the resolution. The denoiser leaves pixels without a
  surface alone, so stars stay sharp.
- The stars turn about the celestial pole with the time and the latitude.
- **Space Station:** the generated stars as its background, without air, in place of the image on the glowing wall. The
  planet stays the sphere with NASA's maps. The stars must take no shadow rays there.

### Resolution

- **Seeds:** `CityRandom` is `raytracer::SeededRandom` (`common/SeededRandom.h`), the city unchanged.
  `shading::deriveSeeds` hashes 8 numbers at a time. The explorer's `seedRow` has a button *Another*, also for the
  wisps' and the noise's seeds.
- **The model:** `StarsModel` in `BackgroundModel::stars`: seed, brightness, how much the stars gather in a galaxy's
  band and how that lies in the sky. `BackgroundModel::air`: without it a sky is space, without a sun, and a light only
  where it says so. In a scene file `"sky": {"air": false, "stars": {"seed": 4, "brightness": 1e6}}`; nothing generated
  is written. `starOrientation` turns the stars by the latitude, north and the sidereal time (`siderealTime`).
- **The stars** (`sky::StarField`): 24 magnitudes, a grid of cells for each, no image and no list. A ray asks four cells
  per magnitude, 8 magnitudes at a time. The magnitudes whose stars lie closer than the ray is wide show as the glow
  they add up to, with clouds of stars and of dust in it.
- **How many:** the Yale Bright Star Catalogue to magnitude 6.5 (its counts and its colours), then Megill and Roach's
  integrated starlight by magnitude and galactic latitude (1961, table 7). The fit is within 11 % (rms). All stars
  together give 0.35 mlx on a surface facing up.
- **Physical by default:** beside a day's sky of brightness 1 the stars are as faint as outdoors. They show from a
  brightness of 1e5 to 1e6 on (the Space Station's 1e6).
- **Without noise:** rays that gather light for a surface take the glow alone. A single star would be a hit in a
  million, with all of its light.

### Found on the way

- **Stars behind glass vanished in previews.** The denoiser leaves pixels without a surface alone, but a pane is one,
  and every pixel behind it has the pane's guides: each star was the outlier that the denoiser spreads. Now the stars'
  light stands in for the albedo there (`Shader::showsPoints`, `PixelFeatures`). A test renders both ways: without the
  guide the star keeps less than half of its light, with it more than 80 %.
- **Coarse rays lost 4 % of the light**, as the clouds' smallest parts fade with the ray's width and an exponential's
  mean isn't the exponential of the mean. The faded parts leave half their variance.

### Checks

- **Tests:** a seed's fingerprint (light and colours) is the same with MSVC, clang-cl and in high precision, another
  seed's differs; the previews of three star skies are byte-identical with both compilers. A star's light is the same at
  every resolution within 3 %. The galaxy's middle and pole and the celestial pole stand where their coordinates say, at
  five places and times. A saved and reloaded scene is the same; the schema rejects what the reader rejects.
- **Scenes without generators:** Cornell Box, Light Colors, Studio, Outdoors and Interior are byte-identical.
- **Space Station**, previews at 512 x 512, three seeds, before and after:

  | What                          | Image on a wall | Generated stars |
  |-------------------------------|-----------------|-----------------|
  | CPU time                      | 255.1 s         | 250.6 s         |
  | Noise between seeds (of 255)  | 4.78            | 4.77            |
  | Shadow rays                   | 53.22 M         | 53.11 M         |

  142 pixels differ by more than 8 of 255, all of them in the window, where stars show now.
- **Time per ray** that finds the sky (16.8 M rays, CPU time without tracing): the stars 0.7 us, the physical sky alone
  0.7 us, both 0.9 us, an image 0.15 us.
- **Time to generate** a star field: 5.5 ms. Turning or brightening it generates nothing.
- **Sky scenes without stars:** Outdoors takes 0.99 of its time before (median of 8 paired runs, one thread), Interior
  the same within the scatter.

### Sources

- The Bright Star Catalogue, 5th edition: http://tdc-www.harvard.edu/catalogs/bsc5.dat.gz
- Megill and Roach 1961, "The Integrated Starlight over the Sky", NBS Technical Note 106:
  https://nvlpubs.nist.gov/nistpubs/Legacy/TN/nbstechnicalnote106.pdf
- Jensen et al. 2001, "A Physically-Based Night Sky Model":
  https://graphics.cs.yale.edu/sites/default/files/nightsky.pdf

## Moons, planets and several suns; the Alien Sky scene (step 2)

- **Moons and planets:** discs with a surface from noise (maria, craters, bands), a phase and a dark side from the sun's
  direction, optionally rings. Several of each.
- **Suns:** several, each a directional light as the sky's sun is now, with a temperature and an angular size.
- **Placed by cause,** as the sun is: distance, radius, orbital period and inclination give a moon's place, angular size
  and phase, which are readouts.
- **Moon discs:** `LightInfo::showsDisc` shows an evenly bright disc; a moon needs its pattern and phase there.
- **A new scene, Alien Sky** (`alien-sky`, in the group Sky & Air): everything the sky can show in one view. Dusk over a
  small generated landscape with water: two suns of different colours near the horizon, two moons in different phases, a
  planet with rings, the first stars, and clouds lit from below. Moving its time shows day and night. Another planet, as
  no hour on Earth shows all of it at once. (Its ground a plane at first; the landscape and the clouds stay open.)

### Resolution

- **The model:** `BackgroundModel::sun` (temperature, radius, distance, brightness), `suns` (further ones around the
  first) and `bodies` (`CelestialBodyModel`: what it circles, its orbit, radius, rock or gas, colour, seed, axis, day,
  rings). `celestialPlaces` puts them where their orbits and the time say, seen from the ground. In a scene file
  `"sky": {"sun": {...}, "suns": [...], "bodies": [...]}`; nothing generated is written.
- **Several suns:** a sky model for each, scaled by the star's light per the Sun's, added up under one sampler (Wilkie
  and Hosek 2013). A sun is a blackbody: its light follows from its temperature, radius and distance.
- **Moons and planets** (`sky::CelestialBody`): balls that a ray meets, their surface from noise down to the ray's
  width, no image. Rock reflects as the Moon does (Lommel and Seeliger's law, Hapke's and Schoenberg's terms as in
  Jensen et al. 2001), gas as clouds (Lambert), rings scatter once and throw shadows. Suns light them, and the planet's
  reflected light (earthshine).
- **Their light:** each sun and each bright moon is a directional light. A moon before a sun takes its light away by the
  share of the disc that it covers, and hides the disc. Mirrors show a moon as it is, not a highlight.
- **Without air** the suns and moons light the scene too. A sky without a sun needs `"sun": {"brightness": 0}`: the
  Space Station has it, its own sun is a light of the scene.
- **Explorer:** *Sun*, *Further suns* and *Moons and planets*, with height, bearing, width and phase as readouts.
- **Alien Sky:** the moon of a ringed gas giant, day 262, 17:42: a white and an orange sun, the giant 16 % lit,
  two moons 11 and 27 % lit, the first stars, standing stones and a pool on a plane. Recomposed on 2026-12-30: 45
  degrees south, 17:41, the giant's whole rings over a lake that mirrors them, the suns, the moons and the stars.

### Found on the way

- **The rings were blurred along their long axis** in previews: one width of the ray stood for all directions. Now it is
  the exact one across the rings.
- **A thin shadow of the rings on the planet broke into dashes:** depths were averaged over a pixel where the light that
  passes has to be.

### Checks

- **Tests:** MSVC, clang-cl and high precision pass all six suites. Among the new ones: the sky of two suns against the
  sum of the models' integrals, the sampler against it, the full Moon's light 14 magnitudes below the Sun's, a body's
  light against the integral over its disc, its light at every resolution, eclipses, places against the sun's own path
  and phases, a saved and reloaded scene, the schema against the reader.
- **Compilers:** Alien Sky's preview is byte-identical with MSVC and clang-cl.
- **Scenes without them:** Cornell Box, Light Colors, Studio, Outdoors, Interior and Space Station are byte-identical,
  with the same ray counters.
- **Behind glass** the planet, its rings and the stars stay sharp in previews.
- **Time of the other scenes:** 1.008 of the time before for Outdoors, 1.005 for Light Colors (means of 4 paired runs,
  one thread, single runs 0.97 to 1.04).
- **Alien Sky, CPU time** of a full render at 512 x 512 (means of 3):

  | Sky                                 | CPU time | Rays tested against objects for shadows |
  |-------------------------------------|----------|-----------------------------------------|
  | One sun                             | 20.9 s   | 41.5 M                                  |
  | One sun, stars                      | 26.6 s   | 41.5 M                                  |
  | Two suns, stars                     | 33.0 s   | 58.8 M                                  |
  | Two suns, stars, two moons, a giant | 39.1 s   | 69.5 M                                  |

  In a sampling profile the bodies' surfaces and rings take 0.2 % and the search for them 0.4 %; what they cost is the
  shadow rays to their lights. The two sky models take 15 %, the air before the stars 6 % and more in its powers.
- **Time to generate:** moving the time takes 8 ms (two sky models, three bodies' light, the sampler).

### Sources

- Wilkie and Hosek 2013, "Predicting Sky Dome Appearance on Earth-like Extrasolar Worlds":
  https://cgg.mff.cuni.cz/projects/SkylightModelling/sccg_2013_alien_sun_preprint.pdf
- Jensen et al. 2001, "A Physically-Based Night Sky Model":
  https://graphics.cs.yale.edu/sites/default/files/nightsky.pdf, and its report of 2000, "Night Rendering":
  https://users.cs.utah.edu/docs/techreports/2000/pdf/UUCS-00-016.pdf

## Eclipses, elliptical orbits and the further suns' day (after step 2)

- **Heat:** Of several suns the first one's light alone takes its course over the last day (`SkyCourse`), the others
  count as they are now.
- **Eclipses:** a moon before a sun takes its light away (done), the planet's shadow on its moons isn't computed, nor
  one sun before another.
- **Orbits** are circles.

### Resolution

- **The planet's shadow on its moons** (`sky::BodyShadow`): the share of the sun's disc that the planet leaves each
  point of the moon, so umbra and penumbra come from the sizes and distances. Where the sky has air, it bends light
  into the shadow, red as an evening's: a ray is bent as the air's density falls with its height, focused towards the
  shadow's middle, and loses what the air takes on its way. Other moons and planets throw shadows too, without air.
  The explorer's phase readout tells how much of a moon lies in the planet's shadow.
- **What is nearer hides what is farther:** each sun, moon and planet knows its distance. A nearer sun hides another
  one's disc and takes its light by the share that it covers, for the scene and for the moons.
- **Elliptical orbits:** `"eccentricity"` (0 to below 1) and `"nearest"` (degrees along the orbit) in a scene file,
  *Eccentricity* and *Nearest at* in the explorer, by Kepler's equation (`trueAnomaly`, for the planet's own orbit
  too). The Moon's by default (0.0549), a circle for a further sun. A moon that always shows one side librates.
- **The further suns' day:** `SkyCourse` takes all suns every half an hour of the last 24, their skies' sum and a
  shadow ray to each that is up.

### Found on the way

- **A planet beyond a sun hid it,** as any body did that stood in its direction. The distances decide now.
- **A moon without an eccentricity in its scene file has the Moon's now:** Alien Sky's three bodies say 0, so that the
  scene keeps its image.
- **A full moon near the plane of the planet's orbit is dark now** where it was bright: it is eclipsed.

### Checks

- **Tests:** MSVC, clang-cl and high precision pass all six suites. Among the new ones: the covered share of two discs
  against counted points, the light in the Earth's shadow against Mallama's table B.1 (within 1.2 magnitudes from the
  middle to near the edge, in green, red and near infrared, of 7 to 15), Kepler's equation up to an eccentricity of
  0.999999, nearest and farthest distance and the libration, a lunar eclipse with and without air, two suns in line
  either way, a planet before and beyond a sun, two suns' day against the sum of each one's.
- **In blue** (440 nm) the light in the shadow's middle comes out 2 to 5 magnitudes darker than in the table (22), whose
  blue is a broad filter's.
- **Unchanged scenes:** Cornell Box, Light Colors, Studio, Outdoors, Interior and Space Station are byte-identical, with
  the same ray counters, as are Alien Sky (preview and full render) and Outdoors and Interior through the thermal
  camera. MSVC and clang-cl give the same bytes for Alien Sky and a lunar eclipse.
- **Time:** 1.002 of the time before for Outdoors, 1.007 for Light Colors, 1.008 for Outdoors through the thermal camera
  (means of 4 paired runs, one thread, single runs 0.97 to 1.05: no measurable change). Alien Sky's full render takes
  40 s of CPU time as before.
- **What more suns cost the thermal camera:** Outdoors with a second sun takes 182 s of CPU time for a full render in
  place of 161 s (single runs).
- **Time to generate:** moving Alien Sky's time takes 7 ms, the suns' places over the day 0.2 ms of it.

### Sources

- Mallama 2022, "Lunar Eclipse Phenomena: Modeled and Explained": https://arxiv.org/pdf/2112.08966

## Bumps from noise and the channel by height and slope (after the skies)

- **Materials by place:** a new kind of channel that picks between colours by height, slope and noise (rock, scree,
  grass, snow). Useful for other objects too.
- **Bumps from noise:** a normal map evaluated per hit, for any form. Bark, rock and snow need it.
- Measure the noise per hit against a table.

### Resolution

- **Bumps** (`BumpShader`, Blinn's method): the hit's normal turns by the slope of a height, which any other shader
  gives: a noise, an image, a product, layers. The outline stays smooth, and the surface doesn't shade itself. They bend
  mirrored and refracted rays, highlights, caustics and the light that enters wax too. The normal is a channel of the
  material (`ObjectShader::Material::normal`), sampled in one place (`ObjectShader::bendNormal`). In a scene file
  `"bumpHeight"` and the channel `"bump"`, in the explorer *Bump height* and the *Bump* channel. A height below 0 turns
  ridges into cracks.
- **Solid noise** (`SolidNoiseShader`, `{"solidNoise": {"size", "shape", "octaves", "detail", "seed"}}`): a channel of
  its own, for colours and roughness too, and the bumps' default. It lies in the object's space, in lengths of the
  scene, so no form needs texture coordinates and it turns with the object. A size per axis makes grooves (bark).
- **Layers** (`LayeredShader`, `LayerPlace`): a channel is a list of channels, each above the lowest with the heights
  and slopes it lies between, how these blend, and a share of the surface in patches. In a scene file `{"layers":
  [...]}` in place of a colour or a texture, *Layers by place* in the explorer. The slope is that of the surface with
  its bumps.
- **The noise** (`OctaveNoise`, `gradientNoise`): up to 8 octaves with their gradient in the lanes of one evaluation,
  from integer hashes. An octave fades as its features get as small as the ray is wide (`FacetIntersection::width`).
- **Scenes:** four samples in the corners of Materials & Noise; Alien Sky's stones are weathered, with sand on their
  ledges and at their feet, and its sand has ripples. The lake stays still.

### Found on the way

- **First as a part of the material** (`Relief`: a height and a noise of its own), with its code beside the shaders:
  replaced before it was committed, as it could take neither an image nor layers and gave the material properties that
  belong to a shader.
- **Slopes too small for a pixel aren't counted as roughness:** tried and removed. Against 15 x 15 sub-samples (a far
  lake, stones, lacquer) the error rose from 13.0 to 15.7 in the preview and from 7.2 to 12.2 in the full render, and
  the lake's horizon was too dark.
- **Patches covered too much where their share was small:** the share is now taken through the noise's own distribution.

### Checks

- **Tests:** MSVC, clang-cl and high precision pass all six suites (6259 tests each). Among the new ones: the noise's
  gradient against differences, its spread, the faded noise against the mean over a disc, the bumps of a noise and of an
  image by their own slope against those by their samples (on a CSG form too), the bent normal against that of the
  raised surface, no mirrored ray below the surface, the patches' share, a saved and reloaded scene, the schema against
  the reader, the explorer's rows.
- **Scenes without them:** Cornell Box, Light Colors, Studio, Outdoors, Textures, Interior, Halloween, Forms and
  Scattering are byte-identical, with the same counters. MSVC and clang-cl give the same bytes for Alien Sky, Materials
  & Noise, a scene of bumpy sand, bark, gold, glass, wax and water, and one with each kind of channel as bumps.
- **Their time:** the medians of 8 alternating previews are 0.992 (Cornell Box), 0.981 (Light Colors), 1.023 (Studio)
  and 0.983 (Textures) of the CPU time before; 6 paired runs of one thread gave a mean of 0.998 for Studio: no
  measurable change.
- **Bumps by channel**, the CPU time of a preview of eight balls that fill half of the image (and the irradiance
  records): none 10.8 s (7172), noise over the texture coordinates 11.8 s (7217), an image 13.0 s (7968), a solid noise
  13.2 s (10008), a product of two images 14.4 s (8097).
- **The noise against a table** of its gradients (64^3, 4 MB), ns per point at random places / at places beside each
  other:

  | Octaves | Noise   | Table   |
  |---------|---------|---------|
  | 1       | as 4    | 32 / 17 |
  | 4       | 69 / 74 | 50 / 32 |
  | 8       | 68 / 72 | 77 / 52 |

  The noise computes all eight lanes whatever the number of octaves. The table is faster but for 8 octaves at random
  places, but it repeats, needs its 4 MB per seed and shows its cells from close up. The noise and the bumps are 7 % of
  the full render where every surface is bumpy, 0.3 % in Alien Sky: the noise stayed.
- **What bumps cost:** in the bumpy scene of sand, bark and the others the full render takes 195 s of CPU time for
  126 s without them, mostly by the irradiance cache, which takes 1.5 times the records on normals that change. Alien
  Sky's full render takes 58 s for 53 s, Materials & Noise 135 s for 130 s (means of 2). Measured before the bumps
  became a shader: since then the previews of the first two take 1.03 and 1.00 times as long, and look the same.

### Sources

- Blinn 1978, "Simulation of Wrinkled Surfaces"; Perlin 2002, "Improving Noise"
- Bowling et al. 2009, "A logistic approximation to the cumulative normal distribution"

## Landscapes as a mesh, with erosion and level clearings; the Alien Sky scene's ground (after the bumps)

- **Heights at load:** a grid of heights from a seed: noise octaves, ridges, warped coordinates, then erosion. Erosion
  depends on what lies around each point, so it can't be computed per ray. Cordonnier et al. (2016) erode by the stream
  power equation, at interactive rates by their account.
- **Detail per hit:** what is finer than the grid comes from noise at the hit, as a bump of the normal and as colour
  (`BumpShader`, `LayeredShader`).
- **Parameters by cause:** seed, extent, relief height, roughness, how long and how strongly it eroded, water level,
  snow line, vegetation limit.
- **First as a mesh**, which needs no new form: 512 x 512 heights are 0.5 M facets and 92 MB, 1024 x 1024 are 2.1 M and
  367 MB. With sides and a bottom it is a closed mesh, so a CSG form can take it.
- **Clearings, where:** a box, a disc or an outline placed in the scene, or named objects, whose common box (with a
  margin) is the clearing. The landscape refers to them by name and doesn't contain them. Move the house, and its
  clearing moves along.
- **Clearings, level** (the default): the ground is brought to a height within the clearing and blends into the slope
  around it over a given width, as a building site is levelled. It is part of generating the heights, so rays pay
  nothing for it, and the ground meets the walls without a gap or a cliff.
- **Alien Sky:** a small generated landscape with water in place of its ground.

### Resolution

- **The form** `landscape` (`LandscapeModel`; *Landscape* in the explorer): seed, sides, height, the hills' distance,
  roughness, ridges, warp, a shore, erosion, the steepest slope, depth, resolution, clearings. The scene file holds
  these alone. The ground's lowest and highest point, its clearings' heights, faces, memory and time are readouts. As an
  object, a light, a fog or a CSG operand.
- **How long and how strongly it eroded is one number:** in the stream power law only their product counts, and it has
  no unit: a landscape wears down alike at any size.
- **No water level, snow line and vegetation limit in it:** the last two are layers of its material, the water is an
  object of its own.
- **The ground** (`generateLandscape`): `raiseRelief`, then `RiverErosion`, 12 implicit steps of the stream power law
  along the rivers (Braun and Willett's order), whose lakes run over at their lowest pass and silt up, then
  `levelClearings`. The grid's points lie off its lines, or the rivers would follow them.
- **It stands by its sea** (y = 0), whatever its anchor: another seed or a clearing would lift and sink it otherwise.
- **Clearings by objects** follow them and keep their names when an object is renamed in the explorer. They are the
  convex outline of the objects' boxes, not a common box: a house that stands askew levels no more than it needs.
- **Kept by its parameters** (`Resources::getLandscape`), shared by equal ones. An edit of the clearings alone takes
  over the ground; an edit in place frees what it replaces.
- **Alien Sky:** hills of 240 x 240 around the lake, an arm of which reaches between them to the horizon, where both
  suns go down. The stones stand on the lake's bed, a clearing. The ringed planet and its mirror image stay whole.

### Found on the way

- **Passes between lakes took most of the time** (82 of 191 ms at 512 x 512, 214000 of them): of those between two lakes
  only the lowest counts, kept per block of rows: 5 ms.
- **The grids were aligned as single floats** and loaded as vectors: MSVC's build ran, clang-cl's crashed.
  `AlignedAllocator` takes a least alignment now.

### Checks

- **Tests:** MSVC, clang-cl and high precision pass all six suites (6294 tests each). Among the new ones: the ground's
  checksum, the same with MSVC and clang-cl and with any number of threads, another seed's ground, no ground above a
  clearing over many seeds and turns, a clearing that follows its object, slopes no steeper than they may be, a closed
  mesh, every extreme value, a saved and reloaded scene, the schema against the reader, in-place edits, the explorer's
  rows.
- **Scenes without them:** Cornell Box, Light Colors, Studio, Outdoors and Materials & Noise are byte-identical, with
  the same counters. MSVC and clang-cl give the same bytes for Alien Sky.
- **Their time:** the medians of 5 alternating previews are 1.004 (Cornell Box), 1.002 (Light Colors) and 1.027 (Studio)
  of the CPU time before; 6 paired runs of one thread gave a mean of 1.004 for Studio: no measurable change.
- **Time to generate**, the ground / with its mesh and KD-tree: 256 x 256 cells 35 ms / 0.14 s, 512 x 512 104 ms /
  0.38 s, 1024 x 1024 409 ms / 1.5 s. The mesh takes most of it, so a form of its own would cut the time of an edit to
  a third or a quarter.
- **Alien Sky** loads in 0.4 s more, and its preview takes 12.8 s of CPU time for 7.0 s (0.49 s for
  0.26 s): hills where there was a level plane.
- **A landscape as a light** builds a tree over its facets at every rebuild, as any fine mesh does: 0.24 s for 256 x 256
  cells.

### Sources

- Galin et al. 2019, "A Review of Digital Terrain Modeling"
- Cordonnier et al. 2016, "Large Scale Terrain Generation from Tectonic Uplift and Fluvial Erosion"
- Braun and Willett 2013, "A very efficient O(n), implicit and parallel method to solve the stream power equation
  governing fluvial incision and landscape evolution"

## Trees, plants on a landscape and the `ground` anchor; the Interior scene's forest (after the landscapes)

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
- **Bark:** noise per hit, with bumps (a `BumpShader` over a solid noise, ridged and longer along the branch).
- **A forest:** a few seeds, each mesh shared by many trees with their own turn and scale, as the 260 firs share one.
  Where they stand is the landscape's (*Generated and prepared parts together*).
- **Plants on the landscape:** kinds of trees with a density, a least distance and limits by height and slope, placed
  from the seed, each on the ground and outside the clearings (its crown too, by its radius). Stored places won't do:
  another seed moves the ground from under them.
- **Prepared objects on the landscape:** an anchor `ground` in an object's placement: x and z from the scene file, the
  height from the landscape. For a bench, a fence or a tree set by hand.
- **In the explorer** the landscape is one object with its plants; a click on a tree selects the landscape.
- **Interior:** the landscape and the trees outside the glass in place of the ground plane, the 260 firs with their
  trunks and the undergrowth (592 of its 676 objects). The room is prepared and stays as it is; its box is a level
  clearing at the height of today's ground, 0.6 below the floor.

### Resolution

- **The form** `tree` (`TreeModel`; *Tree* in the explorer) by Weber and Penn's levels: seed, trunk (height, radius,
  flare, how many, lean, forks, bend, wobble), crown, any number of levels of branches, leaves, detail. Six presets:
  broadleaf, conifer, birch, bush, and also fern and grass. A preset is where to start from, not a value in the file. As
  an object, a light or a plant; it has no inside, so no fog and no CSG operand.
- **Growth** (`growTree`, `treeFacets`): 8 stems at a time, each with a seed by that of what carries it and its number
  there: another count, angle or leaf leaves the rest as it was, and fallen leaves move none of those that stay.
  Branches begin on the middle line of what carries them, so there is no gap.
- **Season:** the share of the leaves that is there, and the leaves' material, which is one of its own beside the bark.
- **Needles as facets, not as cards with a mask.** For 360000 rays through a conifer (nearest / any hit; the
  rays that hit coherent / incoherent):

  | Needles                  | Facets | Memory    | Coherent, ms | Incoherent, ms | Rays that hit     |
  |--------------------------|--------|-----------|--------------|----------------|-------------------|
  | One facet each           | 140083 | 28.3 MB   | 4.41 / 3.81  | 12.51 / 10.68  | 64121 / 70936     |
  | Two crossed cards a twig | 69104  | 12.6 MB   | 5.05 / 4.39  | 12.21 / 10.60  | 77462 / 101522    |
  | One card a twig          | 65568  | not noted | 3.26 / 3.02  | 7.39 / 6.39    | 35080 / not noted |

  Cards that cover as much take as long, look flat from close up and need a generated mask. The single card is faster
  because rays miss it.
- **Bark:** a solid noise, ridged and longer along the trunk. Its grooves don't follow the branches (open).
- **Plants** (`PlantsModel`, `placePlants`): a landscape's object has a list of kinds, each any finite form with its
  materials, a seed, how many different trees, density, spacing, sizes, limits by height and slope. Places come from
  the squares of the landscape: a larger one, other limits or another kind at the end of the list leave the plants
  where they are. Each keeps its spacing to all before it, and its crown out of the clearings.
- **The anchor** `ground` (`Anchor::Ground`): the object's bottom, as high above the ground as y says; it follows
  another seed of the landscape. The highest ground under its foot counts, so nothing sinks in at its uphill side.
- **Interior:** the landscape with five kinds of plants (3157 pines, firs, young firs, shrubs and ferns of 14 different
  meshes) in place of the plane and 591 objects: 85 objects, and 79 KB for 484 KB. The haze that the far firs' paler
  colours stood for is two boxes of fog outside the glass.

### Found on the way

- **Two kinds of the same seed** sought the same places, so the second hardly grew (66 of 87 stones missing under 64
  bushes). The n-th kind of a seed has places of its own now.
- **A bare variant has no leaves' material:** the numbers of a mesh's materials are taken per variant.

### Checks

- **Tests:** MSVC, clang-cl and high precision pass all six suites (6337 tests each). Among the new ones: the trees'
  and the places' checksums, the same with MSVC and clang-cl and with any number of threads, no facet without area,
  bounds that hold the tree, every extreme value, presets that differ, plants beside the clearings and apart from each
  other over many seeds, on the ground, within their limits, objects on the ground after another seed, a saved and
  reloaded scene, the schema against the reader, in-place edits, the explorer's rows.
- **Scenes without them:** Cornell Box, Light Colors and Studio are byte-identical, with the same counters. 5 paired
  runs of one thread gave a mean of 1.010 for the Cornell Box (single ones 0.98 to 1.03): no measurable change, and no
  code that runs per ray changed. MSVC and clang-cl give the same bytes for the Interior.
- **Time to grow**, with the mesh and its KD-tree (goal: below 100 ms):

  | Preset    | Time  | Branches | Leaves | Facets | Memory  |
  |-----------|-------|----------|--------|--------|---------|
  | Broadleaf | 67 ms | 1040     | 24058  | 132240 | 25.3 MB |
  | Conifer   | 80 ms | 1869     | 117055 | 179087 | 36.9 MB |
  | Birch     | 31 ms | 677      | 12640  | 74064  | 14.1 MB |
  | Bush      | 19 ms | 205      | 3755   | 45332  | 8.4 MB  |
  | Fern      | 18 ms | 688      | 6510   | 46816  | 8.8 MB  |
  | Grass     | 4 ms  | 80       | 426    | 6666   | 1.2 MB  |

- **Many plants:** 99601 tufts of grass are placed in 10 ms and render as a preview in 0.36 s (8.3 s of CPU time);
  1048576, the most, in 0.11 s and 1.4 s, load in 3.8 s and take about 1.6 KB each.
- **The Interior before and after:** its preview takes 6.1 s for 4.8 s, its full render 107 s for 89 s (2882 s of CPU
  time for 2327 s): the trees are finer, and far more of them stand there. The haze is 5 % of the preview, the shrubs
  and ferns another 5 %. Its noise between two seeds is the same (3.5 for 3.6 of 255 in the whole image, 8.6 for 8.7 in
  the forest, 1.1 for 1.4 on the ceiling), its memory 1.33 GB for 1.25 GB at the peak. The room is a little darker
  (55.4 for 58.7 of 255 in the mean): a forest floor in the shade throws less light in than the bare plane did.

### Sources

- Weber and Penn 1995, "Creation and Rendering of Realistic Trees"

## Clouds: thin and thick layers, their shadows; the Alien Sky scene's (after the trees)

- **Clouds:** thin layers at a height (cirrus) by noise in the direction, and thick ones (cumulus) by marching through a
  density of Perlin and Worley noise (Schneider and Vos 2015, Hillaire 2016). Parameters: seed, cover, kind, base
  height, thickness, density, wind. Two consequences of how the renderer works:
    - The background isn't denoised, so the marching must be free of noise by itself.
    - Marching per ray is too expensive for the many diffuse and shadow rays. These take a coarse map of the sky, built
      at load; the camera's and mirrors' rays march. Shadow rays and diffuse rays must see the same map, since they are
      weighed against each other.
- **Light on the scene:** suns and bright moons are directional lights, to be dimmed by the clouds before them; the rest
  goes through the `EnvironmentSampler`.
- **Behind glass** the denoiser smooths what the sky shows, as every pixel there has the pane's guides: clouds need
  their light in the guides, as the stars, moons and planets have it (`Shader::showsPoints`).
- **Alien Sky:** clouds lit from below.

### Resolution

- **In the scene:** `CloudsModel`, a list in a sky with air: kind (cirrus, altocumulus, stratocumulus, cumulus), seed,
  cover, base height, thickness, size, how far light gets in a cloud, the wind's speed and where it comes from. The
  time of day carries them along.
- **A sky of its own** (`CloudedSkyShader` around a `SkyShader`): a clear sky runs the code it ran before. What a ray
  sees is worked out in `sky::Clouds`, 8 points at a time, without noise.
- **One map for all rays that gather light** (`sky::CloudMap`): shadow, diffuse and glossy rays and the sampler.
- **Shadows** (`LightShade`): how much of a directional light arrives, over a plane across it, as a property of the
  light. Surfaces, fog and caustics take it, so there are beams between the clouds' shadows in a haze.
- **The clouds' light:** turned once or a few times by phase functions, the rest by a slab whose numbers come from a
  Monte Carlo of the same clouds. High clouds glow after sunset, as the sun still reaches them.

### Found on the way

- **Too bright by 2.2:** the clouds' sun had the sky's exposure twice. The images looked plausible; the test that adds
  up the light on the ground found it (more light under broken clouds than under a clear sky, on average).
- **The cover was off by up to 0.1**, and changed with the wind: the threshold came from too small a part of the noise,
  at places that the wind moved. It comes from the clouds' own space now.
- **Marbled patches** in thick clouds came from too few steps towards the light.

### Checks

- **Tests:** MSVC, clang-cl and high precision pass all six suites (6357 tests each). Among the new ones: the cover of
  each kind within 0.03, clouds that vanish in even light, no more light below than arrives over many places, the map
  against the rays (1 %), the sampler's light against an integral over all directions (2 %), the depth towards a light
  against a fine sum, the shade's map, the fog's light, a saved and reloaded scene, the schema against the reader,
  edits in place, the explorer's rows. Extreme values (sizes from a millimetre to 10000 km, 20 layers) and five sensors
  render without errors. MSVC and clang-cl give the same bytes for skies with clouds.
- **Scenes without clouds:** Cornell Box, Light Colors, Studio, Halloween, Fog Shapes, Outdoors, Space Station and
  Interior are byte-identical, the ray counters too. 4 paired runs of one thread each: 0.988, 0.992, 1.004 for the check
  scenes and 0.999 for Outdoors (single ones 0.95 to 1.05): no measurable change.
- **Alien Sky** with clouds and without: 12.5 s of CPU time for 12.3 s as a preview, 111 s for 113 s in full. The
  clouds are 30 % of the full render's samples, but shadow and diffuse rays read the map now, where they summed up three
  skies' models before. An overcast sky of stratocumulus over the whole view: 18.6 s for the preview.
- **Time to build** (goal: below 100 ms): 5 to 6 ms with a thin layer, 38 to 53 ms with a thick one and a sun, about 95
  ms in Alien Sky (two layers, two suns and the planet), the noises of a new seed another 10 ms.

### Sources

- Schneider and Vos 2015, "The Real-time Volumetric Cloudscapes of Horizon Zero Dawn":
  https://www.slideshare.net/guerrillagames/the-realtime-volumetric-cloudscapes-of-horizon-zero-dawn
- Hillaire 2016, "Physically Based Sky, Atmosphere and Cloud Rendering in Frostbite":
  https://media.contentapi.ea.com/content/dam/eacom/frostbite/files/s2016_pbs_frostbite_sky_clouds.pdf

## Dead and storm-damaged trees; the Interior scene's forest (after the clouds)

The generated forest looked artificially clean: every tree alive, upright and whole. A wood has dead branches in the
shade below the crowns, dead trees in every stage of decay, stumps, and trunks that a storm left lying.

- **By cause:** a tree has the years since it died and a storm, not a list of what is broken. What it lost follows.
- **Own module:** the damage is a step between the skeleton and its facets, so that growing stays as it is.
- **On a landscape:** a share of dead trees per kind, one storm for all of them; what falls lies on the ground, beside
  the others and out of the clearings.
- **Shared meshes:** the damages come in steps, as each state of a variant is a mesh of its own.

### Resolution

- **In the scene:** `TreeModel::condition` (shade, years dead, years to rot, storm, anchorage, strength),
  `PlantsModel::dead`, a landscape's `ObjectModel::storm`.
- **Decay:** the share of the wood's density that is lost, a smooth step over the years (Peytavie et al. 2024). Its
  stages are theirs: leaves, twigs, branches, stubs, the trunk, a stump.
- **Storm:** the wind that uproots a tree and the one that breaks it, by its shape alone: a pine of 15 m with a trunk of
  30 cm is torn out at 18 m/s and breaks at 27 m/s on average ground. The weaker of the two decides. In a wood, ground,
  rot in the heart and gusts differ from tree to tree, so that a storm fells some and leaves the others.
- **What fell** lies downwind, up to 35 degrees off where something stands in its way. A broken trunk hangs from its
  stump for some years or lies beside it; an uprooted one lifts a plate of roots and earth. Its crown rests on its
  branches, two fifths of which broke.
- **Materials:** broken wood (pale, then grey), the roots' earth, withered leaves, each replaceable in the scene.
- **The Interior's forest:** a tenth of its pines and firs dead, and a storm of 17 m/s 14 years ago.

### Found on the way

- **Twigs beside their branches:** a broken branch had its rings spread anew over what was left, which cut off its
  bends; twigs stood up to 1.7 of its radii beside it. A piece keeps the rings of its stem now.
- **One mesh per break:** with a break height per tree nearly every broken pine had a mesh of its own. All of a variant
  break at one height now.

### Checks

- **Tests:** MSVC, clang-cl and high precision pass all six suites (6382 tests each). Among the new ones: no part comes
  back while a tree rots, what is left stands on what carries it, falls on level and sloping ground, facets and
  materials of breaks and root plates, falls beside trunks and out of clearings, the winds against the equations by
  hand, a wood after a storm (all of it downwind, on the ground, off the house), dead ones in every stage, a storm over
  the compiled plants and back, the scene file, the schema and the explorer's rows. Whole trees keep their checksums.
- **Scenes without them:** Cornell Box, Light Colors and Studio are byte-identical, with the same counters. No code that
  runs per ray changed. MSVC and clang-cl give the same bytes for the Interior.
- **The Interior before and after:** its preview takes the same CPU time (166 for 165 s, three runs each), its trees
  50 meshes for 14, 620 MB for 347 MB and 1.6 s for 0.8 s to grow, its memory 1.62 GB for 1.33 GB at the peak. Of its
  3157 plants 32 are dead, 17 broken and 54 uprooted.

### Sources

- Peytavie et al. 2024, "DeadWood: Including Disturbance and Decay in the Depiction of Digital Nature":
  https://people.cs.uct.ac.za/~jgain/wp-content/papercite-data/pdf/peytavie2024.pdf
- Krišāns et al. 2020, birches pulled over (how many break, how many are uprooted):
  https://www.mdpi.com/1999-4907/11/11/1143, and 2022, the root plates of spruces:
  https://www.mdpi.com/2071-1050/14/12/7332
- The breaking and overturning moments of ForestGALES, as the package fgr documents them:
  https://rdrr.io/github/tom-locatelli/fgr/f/vignettes/Critical_Resistive_Moments.Rmd

## Pits, moss, crowns that dry out and single trees that fall (after the dead trees)

What dead and storm-damaged trees left open:

- **What a fallen tree leaves:** no pit where its roots were torn out of the ground, and no moss on old trunks.
- **Dieback from the top:** a living tree whose crown dries out from its tips. Only the shade below took branches of a
  living one.
- **A single tree on a landscape** fell over level ground: only plants knew the slope and what stands around them.

### Resolution

- **Pits:** half an ellipsoid as wide as the root plate and narrower along the fall, with a mound of what crumbled off
  the plate (Norman et al. 1995). A pit is about as small as a cell of the ground, so the cells it reaches are divided
  finer, closed against their neighbours. Fresh ones show bare earth, a material of the landscape's mesh ("earth").
- **Moss:** a layer over the colour and the bumps of dead wood and earth where they face up, in patches that spread over
  the years (`mossYears`). It is the materials' `ChannelKind::Layers`, no property of its own on the material.
- **Drought:** `TreeConditionModel::drought`, the share of water a crown lacks. It dries out from the top, where water
  has the farthest to go: bare tips, withered leaves below them, then living ones. In a wood it hits some harder.
- **A single tree** on a landscape's ground falls as the plants do: along the slope, beside other trunks, out of
  clearings, with a pit; the plants keep off it. It may lie over the landscape's edge, which plants may not.
- **The Interior's forest:** drought for its pines (0.1) and firs (0.07); its storm's 54 uprooted trees left pits.

### Found on the way

- **Order:** pits change the ground, the ground says how trees fall, and falls say where pits are. Everything falls on
  the ground without pits; these are dug last, and what stands in them is set down onto the new ground.

### Checks

- **Tests:** MSVC, clang-cl and high precision pass all six suites (6403 tests each). Among the new ones: a pit's volume
  against the ellipsoid's and its mound's against half of it, the ground closed around pits at five resolutions, plants
  set down in them, crowns that dry out from the top, a drought's uneven toll among a kind's variants, moss over bark
  and smooth wood, a single tree along a slope, beside a trunk, held by others and over the edge, the scene file, the
  schema and the explorer's rows.
- **Scenes without them:** Cornell Box, Light Colors, Studio and Alien Sky are byte-identical, with the same counters.
  MSVC and clang-cl give the same bytes for the Interior.
- **The Interior before and after:** its preview takes 157 for 165 s of CPU time (three runs each), as dried crowns have
  fewer leaves; its 50 trees take 550 for 620 MB and 1.7 for 1.8 s to grow, its memory at the peak is 1.56 for 1.62 GB.
  The pits add 79312 facets (14 MB) to its ground of 134144.
- **What moss costs:** 2 to 3 % of a full render whose image a mossy trunk fills (five runs each).

### Sources

- Norman, Schaetzl and Small 1995, "Effects of slope angle on mass movement by tree uprooting", Geomorphology 14: 189
  pits and mounds; from Denny and Goodlett 1956, that about half of the soil moves downslope
- Pacific Northwest Plant Disease Management Handbook, drought injury of firs and of cedars:
  https://pnwhandbooks.org/plantdisease/host-disease/fir-true-abies-spp-drought-injury and
  https://pnwhandbooks.org/plantdisease/host-disease/cedar-all-kinds-drought-injury

## Windows to the stars in the Space Station (after the trees)

The station's skylights showed little of its generated galaxy. A window beside the camera and skylights in the bay above
it look at the sky now, and the sky is turned so that the galaxy's band runs along them (`tools/make_station_models.py`,
`tools/make_station_scene.py`). Its preview takes 9.4 s for 9.1 to 9.4 s.

## Cuts into landscapes; no dark triangles under a low sun (after the station's windows)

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
- **Dark triangles under a low sun:** a facet that faces away from the sun lies in its own shadow, while the smoothed
  normals around it still show light. It shows on hills seen from a few cells away, on a finer grid in smaller
  triangles, and on any coarse smooth mesh. The shadow rays could start from the smoothed surface instead of the facet.

### Resolution

- **Cuts** (`LandscapeModel::cuts`, `raytracer::CutMesh`): any finite solid, repeated on a grid if asked, or the upright
  box around named objects, which it follows. The walls have the ground's material or one of their own. Plants keep off
  the openings, objects on the ground stand on a cut's floor. Not a `CSGLayer` with the mesh as its positive, which
  would take all of the mesh's spans: a ray takes the mesh's nearest hit, and the next one only where that lies in a
  cut.
- **Dark triangles:** the shadow rays of meshes and lathes start from the curved surface that the smoothed normals tell
  of (Hanika 2021), by half of his offset, which is exact on a sphere.

### Checks

- A hill of 299520 facets with a pit, a cellar and a tunnel takes 19 % more CPU time than without them, 1 % where trees
  stand on it. The three check scenes were byte-identical with and without the code for cuts.
- Shadow rays from the curved surface: 33 pixels of Cornell Box, 21 of Light Colors and 222 of Studio differ by more
  than 8 of 255, at 1.009, 0.998 and 0.986 of the CPU time. Bare hills take 8 % more (19 % more shadow rays: facets in
  their own shadow needed none).

### Sources

- Hanika 2021, "Hacking the Shadow Terminator": https://jo.dreggn.org/home/2021_terminator.pdf

## Bark along branches, a forest at once, fungi, storms by place, glowing plants (after the cuts)

- **Bark along the branches:** its solid noise lies in the object's space, so its grooves run along the trunk and
  across the branches. The mesh has texture coordinates along and around each of them; the noise would have to take
  those.
- **A forest's trees at the same time:** each uses all threads for its KD-tree alone and grows after the one before it.
  The Interior's 50 take 1.6 s of its loading.
- **Mushrooms** on old trunks: a form of their own that grows out of the bark.
- **Storms by place:** every tree of a landscape gets the same wind but for gusts. Real ones fell swathes, more at the
  edges of a wood and behind a gap, where nothing shelters a tree any more.
- **Glowing plants** light no fog, and warm ones have no plume: they take no part in what looks at each object of the
  model.

### Resolution

- **Bark:** `TubeNoiseShader`, the solid noise wound around each stem by its texture coordinates; a solid noise with a
  `tubeRadius` in the scene. The presets and the Interior's trees use it.
- **At once:** `Resources::growTrees`, a tree per thread from 6 trees on. The Interior loads 0.65 s sooner.
- **Fungi:** level half-round shelves in groups on dead trunks, by how far they have rotted
  (`TreeConditionModel::fungi`, per metre of trunk), with a material of their own.
- **Storms:** `WoodShelter`, ForestGALES' edge and gap factors. The storm goes from tree to tree downwind, and one that
  falls shelters no other. Behind a gap 23 % of a test's trees fall, deep in the wood 8 %. The Interior's storm uproots
  58 trees for 54 and needed no other wind.
- **Glowing plants** light the fog. Warm ones: nothing to do, a plant has no temperature of its own.

### Sources

- The package fgr's edge and gap factors: https://rdrr.io/github/tom-locatelli/fgr/src/R/edge_gap_factor.R,
  https://rdrr.io/github/tom-locatelli/fgr/src/R/edge_gap_gust_factor.R and
  https://rdrr.io/github/tom-locatelli/fgr/src/R/max_gap_factor.R, after Gardiner, Peltola and Kellomäki 2000 and Hale
  et al. 2015

## The planet's own orbit, heat without air, twilight and the night (after the trees' rest)

- **Night:** a full moon gives about 2.1e-3 W/m^2, the sun 1.3e3 (Jensen et al. 2000): 19 stops. Hosek and Wilkie's
  model ends at the horizon, and below it the sky is only dimmed. The starlit ground shows black: the model's ground
  reflects the sky's and the sun's light, not the stars'. The air glows by itself too, brighter than the stars together.
- **Heat without air:** a sky without air counts as a room for the thermal camera. In space a surface radiates to 3 K
  and loses nothing to the air.
- **The planet's own orbit** is the Earth's ellipse in every scene (`sunPosition`), and the first sun's distance stays
  the same over the year: its light doesn't change by the Earth's 7 %. An orbit of its own would be a period, an
  eccentricity and where it comes nearest, as the moons and further suns have them.

### Resolution

- **Orbit:** the first sun has an `OrbitModel` as the others do; its period is the year. The Earth's by default, so the
  sun's light is 3.4 % stronger in January and as much weaker in July, also in the older scenes.
- **Heat without air:** `HeatModel::pressure`; thin air takes less heat, none takes none. Space has 2.7 K all around.
  The Space Station's scene says that its rooms have air and that its walls are insulated: without that the window's
  frame was 5 K colder than the walls, and seams and lamp housings were colder still.
- **Twilight** (`sky::Twilight`): the zenith as measured on Paranal, spread over the sky by single scattering with the
  Earth's shadow and the ozone: blue above, an orange arch where the sun went down.
- **The air's glow** (`sky::airglow`, `BackgroundModel::airglow`), 22 magnitudes per square arcsecond at the zenith, and
  a ground that the stars and it light.

### Checks

- Alien Sky and Outdoors take as long as before (13.44 and 13.48 s, 17.03 and 17.06 s of CPU time); a night's preview
  2.98 and 3.28 s, one at dusk 3.05 and 3.48 s.

### Sources

- Patat, Ugolnikov and Postylyakov 2006, "UBVRI Twilight Sky Brightness at ESO-Paranal":
  https://arxiv.org/abs/astro-ph/0604128; Ougolnikov and Maslov 2002 (the share that has scattered once); the constants
  of Bruneton's precomputed atmospheric scattering, 2017
- Masana et al., GAMBONS: https://arxiv.org/pdf/2101.01500 (van Rhijn's function after Leinert et al. 1998); Patat 2003,
  Cuby et al. 2000, Willmer 2018
- Fixsen 2009, the temperature of the cosmic microwave background

## Clouds for the thermal camera, from above and inside, rain and thunderstorms (after the night)

- **Clouds for the thermal camera:** they warm the sky's temperature and take their share of the day's sun as a whole;
  the camera sees an even sky, not the clouds, and the ground doesn't know where their shadows were.
- **Clouds from above or inside:** all rays start at the ground, so a camera can't fly into a layer or over it. Hills
  higher than a layer's base don't reach into it.
- **More kinds:** rain (a fog under a cloud's base), a thunderstorm's anvil, fibres that hang down from cirrus.

### Resolution

- **Thermal camera:** clouds are black bodies as cold as the air at their height, half as deep as for light. Surfaces
  remember where their shadows were (`CloudWarmth`, `CloudCourse`).
- **From above and inside:** every ray starts where it does (`sky::AirPath`), over a round planet. Clouds before a hill
  hide it, the ground from above lies behind the air and the clouds.
- **More kinds:** cumulonimbus with anvils, and what falls from any kind (`CloudsModel::rain`, `sky::Precipitation`):
  rain, snow, virga that the air takes up on its way, the hooks of cirrus. Part of the clouds, not a fog.

### Found on the way

- **Cameras far from the origin** had blocky shadows and edges: a pixel's step got lost in the digits of the frustum's
  corners. These are seen from the camera now, so every image changes by rounding.
- **Arcs in the rain** came from steps, a last point and light depths across the clouds' base: what falls is a part of
  the way of its own.

### Checks

- Alien Sky from the ground: the same picture; its CPU time grew by 1 to 2 % with the ways from above.
- Rain over a view costs a quarter more there (3.8 and 4.75 s). A thermal preview under clouds takes 4.2 for 2.7 s.

### Sources

- Garnier et al. 2015: https://amt.copernicus.org/articles/8/2759/2015/; Shaw and Nugent 2013:
  https://www.montana.edu/jshaw/documents/Physics_IRCloudImaging_EJP2013.pdf; ITU-R P.835
- Montero-Martínez and García-García 2025, on Marshall and Palmer 1948 and Atlas 1953:
  https://scielo.org.mx/j/atm/a/PgTvDyPxczk3vbRSX37fkSq/?lang=en
- Takemi 1999, on Kessler's evaporation by Klemp and Wilhelmson 1978:
  https://www.jstage.jst.go.jp/article/jmsj1965/77/2/77_2_387/_article

## Landscapes while dragging, bumps and heat, water; no form of their own (after the clouds)

- **As a form of its own**, where the mesh's memory or time limits it (512 x 512 cells: 93 MB and 0.38 s, 1024 x 1024:
  364 MB and 1.5 s, of which the heights take 0.1 and 0.4 s): the heights (4 MB for 1024 x 1024) with a
  maximum mipmap over them that a ray descends through (Tevs et al. 2008). As a solid, it could be cut by CSG and bound
  a fog.
- **While dragging:** a coarser one, the full one after it, where 0.4 s and more per edit are too slow. The hills stay
  where they are on a coarser grid, the rivers don't: its valleys run elsewhere.
- **Bumps and heat:** a thermal camera shows stones with fine bumps as noise under a low sun (Alien Sky): each point
  takes the sun by its bumped normal, but a pebble's lit and unlit side don't differ in temperature like that.
- **Water:** a transmissive plane at the water level; its waves are bumps (a `BumpShader`). Alien Sky's is a black
  mirror.

### Resolution

- **While dragging:** the same heights and rivers, a mesh of every n-th grid point, at most 128 cells a side; the full
  one when the mouse button is released. 512 x 512 cells: 0.18 s per step for 0.49; with a clearing moved 0.02 s.
- **Bumps and heat:** the samples of heat walk along the smooth surface and see the bumps filtered over how far they
  walked. Pebbles are one temperature (1.1 K apart), boulders keep a warm and a cold side.
- **Water:** nothing to build (then; waves by the wind came with the last part). A `dielectric` plane with an absorption
  and a solid noise as its bumps shows waves at the price of flat water; `sources/scenemodel/CLAUDE.md` has the values.
- **A form of its own: decided against** (2026-12-31). Four times the facets take 9 and 16 % more CPU time (a bare
  hill's preview: 13.0 s with 256 x 256 cells, 14.2 with 512, 16.4 with 1024), so there is little to win for the rays.
  It would save memory (23, 94 and 364 MB), as Dick et al. 2009 have it for maximum mipmaps, but pits are finer than the
  cells and can't be heights. Tevs et al. 2008 couldn't be read (the server refuses).

### Sources

- Dick, Krüger and Westermann 2009, "GPU Ray-Casting for Scalable Terrain Rendering":
  https://www.cs.cit.tum.de/fileadmin/w00cfj/cg/Research/Publications/2009/GPU_Ray-Casting/EG09AreasTerrain.pdf

### Checks of all parts since the station's windows together

- **Tests:** MSVC, clang-cl and high precision pass all six suites (6482 tests each).
- **CPU time before and after** (previews, 6 E-cores, two or three runs each): Cornell Box 13.7 and 13.5 s, Light Colors
  9.4 and 9.2, Studio 17.1 and 17.0, Outdoors 17.3 and 17.4, Procedural 92.6 and 93.1, the Interior's former scene file
  160.6 and 161.2 (165 to 168 with its new bark), the Space Station 243.7 and 242.3.
- **Images:** the same to the eye; every one changes by rounding (the camera's corners), at coarse meshes by the shadow
  rays' start, Interior by other trees that the storm felled.

## Haze before surfaces, light of glowing parts, moons' heat, faster drags, water with waves (after the clouds' rest)

What the parts before had left open.

- **Haze:** far surfaces fade into the sky's air as the background does, and clouds, air and fog lie before each other
  as they do. An endless ground meets the horizon. Paired runs: 1 to 2 % more CPU time for Outdoors and Alien Sky.
- **Glowing parts** of a mesh or a CSG form light the fog, each glowing material by a light of its own facets.
- **Moons and planets** shine by their own heat for the thermal camera: the sunlit Moon 390 K, its night about 100.
- **Drags of large landscapes:** the rivers run in parallel, by blocks of the grid. Heights of 1024 x 1024 cells take
  0.2 s for 0.48; a step of a drag 0.09 s (512 cells) and 0.27 (1024) for 0.18 and 0.65.
- **Water with waves:** a channel for bumps (`ChannelKind::Waves`) by the wind, where it comes from, how far it has
  blown over the water, a time and a seed. A sum of about 240 sines from the spectrum of Elfouhaily et al. 1997; what of
  them is finer than a pixel is roughness. The slopes lie within a quarter of Cox and Munk's, the heights of a lake
  within 0.1 m of JONSWAP's. Outdoors' sea has them under 7 m/s; Alien Sky's lake stays still, for its mirror (0.7 m/s
  already blur the planet).
- **Found with them, older faults:** rays inside glass or water saw only the far sides of what lies in there, so a
  pool's floor or a cork in a bottle's neck was missing, and light leaked in at the edges of window panes; an endless
  water plane kept the sun from the ground below it, a sun's light on what lies in a pool was taken as if the water had
  no end. The scene's units per metre, by which clouds, haze and waves go, showed with the thermal camera alone.
- **Tried and left out:** photons for what lies in water. A pool's floor then shows their noise (131072 photons), and
  the net of light only faintly with 2 million.

### Checks

- **Tests:** MSVC, clang-cl and high precision pass all six suites (6510 tests each).
- **CPU time, new over old** (previews in pairs, 6 rounds, 3 for Procedural, the median): Cornell Box 1.02, Light Colors
  1.00, Studio 1.01, Outdoors with its former sea 1.01, Alien Sky 1.01, Procedural 1.01. Single runs scatter by 5 %.
- **Images:** 15 of 22 scenes compared are pixel for pixel the same, Studio and Thermal Kitchen but for 0.05 and 0.5 %
  of their pixels. The others change by the haze (Infrared Garden's and the Interior's far ground) and by what lies in
  or touches glass (Dispersion's puddle, the Interior's panes, Halloween's bottle, the edges of the Space Station's
  windows).

### Sources

- Elfouhaily, Chapron, Katsaros and Vandemark 1997, "A unified directional spectrum for long and short wind-driven
  waves": https://archimer.ifremer.fr/doc/00091/20226
- Cox and Munk 1954, "Measurement of the Roughness of the Sea Surface from Photographs of the Sun's Glitter":
  https://data-ww3.ifremer.fr/BIB/Cox_Munk_JOSA1954.pdf
- Bruneton, Neyret and Holzschuch 2010, "Real-time Realistic Ocean Lighting using Seamless Transitions from Geometry to
  BRDF" (abstract and slides): https://evasion.inrialpes.fr/Publications/2010/BNH10
- Hayne et al. 2017, "Global Regolith Thermophysical Properties of the Moon from the Diviner Lunar Radiometer
  Experiment"

## Waves that stand up, the net of light, lamps' light through the air, a camera under water (after the haze)

The three things that the part before had left open, and what showed with them.

- **Waves that stand up:** the large waves of a level top (a plane's, a box's, a disc's) are its form (`WavyForm`), with
  crests sharpened by the water's own circling (Nouguier et al. 2009), so the water's outline, the shore and what
  floats in it follow them. The ripples stay normals and roughness. Where the waves crowd the water, whitecaps
  (`WaterFoam`, `FoamShader`: a shader in the diffusion and specular channels), as much as was counted at sea by the
  wind.
- **The net of light:** how much of a lamp's light the waves gather at each point in the water (`CausticNets`), by the
  slopes of a patch of water laid down at the depth (Yuksel and Keyser 2009). No noise: nothing is drawn at random.
  Against the light counted beam by beam the correlation is 0.96 to 0.99, the contrast 0.42 for 0.42, 0.62 for 0.59,
  0.65 for 0.68 and, 1.3 m deep, 0.36 for 0.44.
- **Lamps' light through the air:** the sky's haze and clouds dim a lamp by the way its light goes, for surfaces and in
  fog. Not the suns', whose light has passed the air already.
- **A camera under water** (or in a block of glass) sees the walls, the ground and what lies in there, through the
  water's colour, and the surface from below with its total reflection (`ViewMedium`). The water was as good as not
  there for it.
- **Tried and left out:** photons for the net (noise, see the part before); narrower cones behind waves, for a sharper
  net through ripples: hardly any gain for 45 % more CPU time; coarser cells for waves too short for a tile: half of
  the net's contrast in a deep pool.
- **A slowdown found by the review:** Cornell Box, without any water, took 2.7 % more CPU time. The linker no longer
  inlined three small functions of every object's test (`SceneObject::missesBounding`, `primitives::toObjectSpace`, the
  box's `nearestIntersection`), as code elsewhere had grown. `ARCH_INLINE_CALLS` marks their calls and
  `SceneShader::throughAir`'s, which every shadow ray runs: 0.9 % are left (+- 0.2).

### Checks

- **Tests:** MSVC, clang-cl and high precision pass all six suites (6530 tests each).
- **Images:** pixel for pixel the same as before this part, but for Outdoors (its sea has waves), Infrared Garden and
  the Interior (1 % of their pixels by at most 13 of 255: diffuse rays see the haze before far surfaces now; the
  lamps' light through the air is 3 pixels of the Interior's by one level).
- **CPU time, new over old** (previews in pairs, the median): Cornell Box 1.01, Light Colors 1.01, Studio 1.00, Alien
  Sky 1.00, Infrared Garden 1.02, Outdoors 1.19, pools with waves 1.24 to 1.32: what the waves and the net cost.
- **Measuring 1 %:** four builds at once, one thread each on a core of another cluster of E-cores, turned every round,
  one of them the baseline's copy as a control. 14 to 24 rounds give +- 0.2 to 0.4 %; six threads per build gave ratios
  from 0.98 to 1.03 for the same two builds and led to two wrong culprits. The profiles of both states side by side
  found the right one.

### Sources

- Nouguier, Guérin and Chapron 2009, ""Choppy wave" model for nonlinear gravity waves":
  https://archimer.ifremer.fr/doc/00000/6832/
- Dupuy and Bruneton 2012, "Real-time Animation and Rendering of Ocean Whitecaps":
  https://liris.cnrs.fr/Documents/Liris-5812.pdf
- Callaghan et al. 2008, how much of the sea whitecaps cover, as Albert et al. 2016 have it:
  https://acp.copernicus.org/articles/16/13725/2016/acp-16-13725-2016.pdf
- Monahan et al. 1986, how long they last
- Yuksel and Keyser 2009, "Fast Real-time Caustics from Height Fields":
  https://www.cemyuksel.com/research/heightfield_caustics/fastcaustics.pdf

## Limits

- **Assumptions, as no measurements were found:** where a trunk breaks (a tenth to half of its height), how fast moss
  covers dead wood (`mossYears`, 40 by default) and how long a pit shows bare earth (6 years).
- **More assumptions:** the fungi's sizes and numbers, how far snow and ice crystals fall, how the wind falls with the
  height below a cloud, an anvil's shape.
- **Heights of 1024 x 1024 cells** take 0.27 s per step of a drag, above the goal of 0.1.
- **Haze:** the first 20 m around a ray's start don't count, as nothing tells a room's air from the sky's.
- **Waves** are a height over the still water: foam shows where they break, but none curls over, and none runs up a
  beach. On a tilted top, a mesh or a CSG form they stay bumps. Shadow and diffuse rays see the large ones alone.
- **The net of light** comes from lamps and suns above the water, not from the sky's light, and only one surface bends
  it: a glass over a pool throws none of its own onto the floor.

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
  `sky::CelestialBody`). Clouds before it (`CloudsModel`, `CloudedSkyShader`).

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

## Skies

What a ray sees that leaves the scene, evaluated by its direction, in layers from the back: stars, planets, suns
and moons, air, clouds (done). Each layer is optional: without air it is space.

- **Light on the scene:** suns and bright moons are directional lights, dimmed by the clouds before them; the rest goes
  through the `EnvironmentSampler`. A sky without air is no light unless it says so; one with air takes shadow rays at
  every hit also at night, however dark it is.
- **Behind glass** the denoiser smooths what an environment image shows, as every pixel there has the pane's guides;
  clouds, stars, moons and planets have their light in the guides (`Shader::showsPoints`).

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

- `illumination-environment-light.md`: the physical sky, the sun's place and the sampler; a colour background as a
  light with a sun of its own (part 9)
- `rendering-volumetric-fog.md`: marching through wisps, `WispNoise`
- `scene-textured-models.md`: meshes with materials, cutouts and normal maps
- `../illumination-polarized-spectral.md`: the polarized sky, which would build on the same background

## Commits

- `998f7886` fix(raytracing): the sun in a mirror or behind glass stays as small as it is in previews
- `3a4ab0a7` feat: skies with stars that a seed generates, with air or without
- `1e2c72c5` feat: skies with moons, planets and several suns, placed by their orbits; the Alien Sky scene
- `c3dd3345` feat: eclipses of moons and suns, elliptical orbits, and every sun's day for the thermal camera
- `e7bc6c31` feat(scenes): Alien Sky over a still lake that mirrors the ringed planet
- `8f34b703` feat: bumps from any shader, solid noise and channels in layers
- `b7847edf` feat: landscapes and trees that a seed generates, with plants on them
- `6d3668b5` feat: clouds that a seed generates in a sky's air, with their shadows
- `6f08f806` feat: dead and storm-damaged trees, with pits, moss and dried out crowns
- `ad3b4080` feat(scenes): windows to the stars in the Space Station
- `e8582e91` fix(raytracing): a camera far from the origin sees sharp edges and shadows
- `a0882cbf` feat(ui): Dispersion Rays says that one ray doesn't split
- `a2d0a1a8` feat: landscapes with cuts, skies by night and in rain, water with waves
- `82201ac1` perf: the hot calls that the linker left out of line are inlined again
- `fa41e811` fix(scenes): the Space Station's walls keep the cold of space out
