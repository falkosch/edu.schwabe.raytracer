# Live procedural generators: trees, landscapes and skies from a seed (done parts)

Carved out of `.backlog/scene-procedural-generators.md`. Cuts into landscapes and landscapes as a form of their own stay
open there.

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
