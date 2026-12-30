# Live procedural generators: trees, landscapes and skies from a seed (done parts)

Carved out of `.backlog/scene-procedural-generators.md`. Clouds, landscapes and trees stay open there.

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

## Commits

- `998f7886` fix(raytracing): the sun in a mirror or behind glass stays as small as it is in previews
- `3a4ab0a7` feat: skies with stars that a seed generates, with air or without
- `1e2c72c5` feat: skies with moons, planets and several suns, placed by their orbits; the Alien Sky scene
- `c3dd3345` feat: eclipses of moons and suns, elliptical orbits, and every sun's day for the thermal camera
- `e7bc6c31` feat(scenes): Alien Sky over a still lake that mirrors the ringed planet
- `8f34b703` feat: bumps from any shader, solid noise and channels in layers
